/*
 * Created by v1tr10l7 on 24.05.2026.
 * Copyright (c) 2024-2026, Szymon Zemke <v1tr10l7@proton.me>
 *
 * SPDX-License-Identifier: MIT
 */
import Prism.Algorithm.Sort;
import Prism.Containers.UnorderedMap;
import Prism.String.StringUtils;
import Prism.Utility.PathView;
#include <Vortex/Core/Core.hpp>
#include <Vortex/Renderer/Renderer2D.hpp>
#include <Vortex/Renderer/RenderTargetWindow.hpp>
#include <Vortex/Scene/Actor.hpp>
#include <Vortex/Scene/Components.hpp>
#include <Vortex/Script/Glue/ICall.hpp>
#include <Vortex/Script/Glue/ScriptGlue.hpp>
#include <Vortex/Script/ScriptEngine.hpp>
#include <Vortex/Script/ScriptInstance.hpp>
#include <Vortex/Window/Input/Keyboard.hpp>

#include <filesystem>
#include <limits>
#include <string_view>

#include <Coral/Array.hpp>
#include <Coral/Attribute.hpp>
#include <Coral/GC.hpp>
#include <Coral/HostInstance.hpp>
#include <Coral/String.hpp>
#include <Coral/TypeCache.hpp>

import Vortex.Physics;


namespace Vortex
{
    using stdstr_view = ::std::string_view;
    namespace stdfs   = ::std::filesystem;
    namespace ScriptEngine
    {
        namespace
        {
            bool                       s_Initialized = false;
            Coral::HostInstance        s_HostInstance;
            Coral::AssemblyLoadContext s_LoadContext;

            inline constexpr PathView  s_CoreAssemblyPath
                = "DotNet/Vortex-ScriptCore.dll";
            /// The game's scripts; a project sets its own (SetAppAssemblyPath).
            String                  s_AppAssemblyPath = "DotNet/Sandbox.dll";

            Coral::ManagedAssembly* s_CoreAssembly    = nullptr;
            Coral::ManagedAssembly* s_AppAssembly     = nullptr;

            /// Set by the host (SetMainViewport); otherwise the main window.
            ScriptViewportInfo      s_MainViewport{};
            bool                    s_HasMainViewport = false;
            UnorderedMap<u64, ::Ref<ScriptInstance>> s_EntityInstances;

            UnorderedMap<Coral::TypeId, std::function<void(Actor&)>>
                s_CreateComponentFuncs;
            UnorderedMap<Coral::TypeId, std::function<bool(Actor&)>>
                s_HasComponentFuncs;
            UnorderedMap<Coral::TypeId, std::function<void(Actor&)>>
                 s_RemoveComponentFuncs;

            // Reflection (built lazily after each load).
            u64                     s_Generation    = 0;
            bool                    s_ClassesBuilt  = false;
            Vector<ScriptClassInfo> s_Classes;

            /// Copies a string the managed side handed over, and frees it.
            String TakeString(Coral::String managed)
            {
                std::string text = managed;
                Coral::String::Free(managed);
                return String(text.c_str());
            }

            ScriptFieldType FieldTypeOf(StringView typeName)
            {
                struct Mapping
                {
                    const char*     Name;
                    ScriptFieldType Type;
                };
                constexpr Mapping kTypes[] = {
                    {"System.Boolean", ScriptFieldType::eBool},
                    {"System.Int32", ScriptFieldType::eInt32},
                    {"System.UInt32", ScriptFieldType::eUInt32},
                    {"System.Int64", ScriptFieldType::eInt64},
                    {"System.Single", ScriptFieldType::eFloat},
                    {"System.Double", ScriptFieldType::eDouble},
                    {"System.String", ScriptFieldType::eString},
                    {"Vortex.Vector2", ScriptFieldType::eVector2},
                    {"Vortex.Vector3", ScriptFieldType::eVector3},
                    {"Vortex.Vector4", ScriptFieldType::eVector4},
                };
                for (const auto& mapping : kTypes)
                    if (typeName == StringView(mapping.Name)) return mapping.Type;
                return ScriptFieldType::eNone;
            }

            bool ReadField(const Coral::ManagedObject& object, const ScriptFieldInfo& field,
                           void* value, String* text)
            {
                if (!object.IsValid() || field.Type == ScriptFieldType::eNone) return false;
                std::string_view name(field.Name.Raw(), field.Name.Size());
                if (field.Type == ScriptFieldType::eString)
                {
                    Coral::String managed{};
                    object.GetFieldValueRaw(name, &managed);
                    String copy = TakeString(managed);
                    if (text) *text = Move(copy);
                    return true;
                }
                alignas(8) u8 buffer[16]{};
                object.GetFieldValueRaw(name, buffer);
                std::memcpy(value, buffer, ScriptFieldSize(field.Type));
                return true;
            }
            bool WriteField(const Coral::ManagedObject& object, StringView name,
                            ScriptFieldType type, const void* value, StringView text)
            {
                if (!object.IsValid() || type == ScriptFieldType::eNone) return false;
                std::string_view fieldName(name.Raw(), name.Size());
                if (type == ScriptFieldType::eString)
                {
                    Coral::String managed
                        = Coral::String::New(std::string_view(text.Raw(), text.Size()));
                    object.SetFieldValueRaw(fieldName, &managed);
                    Coral::String::Free(managed);
                    return true;
                }
                alignas(8) u8 buffer[16]{};
                std::memcpy(buffer, value, ScriptFieldSize(type));
                object.SetFieldValueRaw(fieldName, buffer);
                return true;
            }

            void BuildClasses()
            {
                s_Classes.Clear();
                s_ClassesBuilt = true;
                if (!s_Initialized || !s_AppAssembly || !s_CoreAssembly) return;

                auto& actorType = s_CoreAssembly->GetLocalType("Vortex.Actor");
                if (!actorType) return;
                // Fields every actor has (its ID) aren't the script's own.
                Vector<String> actorFields;
                for (auto& field : actorType.GetFields())
                    actorFields.PushBack(TakeString(field.GetName()));

                for (const Coral::Type& type : s_AppAssembly->GetLocalTypes())
                {
                    if (!type || !type.IsSubclassOf(actorType)) continue;

                    ScriptClassInfo info;
                    info.FullName = TakeString(type.GetFullName());
                    StringView full = info.FullName.View();
                    usize      dot  = full.Size();
                    while (dot > 0 && full[dot - 1] != '.') --dot;
                    info.Namespace = dot > 0 ? String(full.Substr(0, dot - 1)) : String{};
                    info.Name      = String(full.Substr(dot));
                    if (auto& base = const_cast<Coral::Type&>(type).GetBaseType(); base)
                        info.BaseName = TakeString(base.GetFullName());

                    // One throwaway instance tells the field initializers'
                    // values (OnCreate isn't called).
                    Coral::ManagedObject probe = type.CreateInstance();
                    for (auto& field : type.GetFields())
                    {
                        if (field.GetAccessibility() != Coral::TypeAccessibility::Public)
                            continue;
                        ScriptFieldInfo entry;
                        entry.Name = TakeString(field.GetName());
                        bool inherited = false;
                        for (const auto& name : actorFields)
                            inherited = inherited || name == entry.Name;
                        if (inherited) continue;
                        entry.TypeName = TakeString(field.GetType().GetFullName());
                        entry.Type     = FieldTypeOf(entry.TypeName);
                        ReadField(probe, entry, entry.Default, &entry.DefaultText);
                        info.Fields.PushBack(Move(entry));
                    }
                    if (probe.IsValid()) probe.Destroy();
                    s_Classes.PushBack(Move(info));
                }
                Prism::Sort(s_Classes.begin(), s_Classes.end(),
                            [](const ScriptClassInfo& a, const ScriptClassInfo& b)
                            { return a.FullName.Compare(b.FullName) < 0; });
            }

            void MessageCallback(stdstr_view message, Coral::MessageLevel level)
            {
                switch (level)
                {
                    case Coral::MessageLevel::Trace:
                        VtCoreTrace("Coral: {}", message);
                        break;
                    case Coral::MessageLevel::Info:
                        VtCoreInfo("Coral: {}", message);
                        break;
                    case Coral::MessageLevel::Warning:
                        VtCoreWarn("Coral: {}", message);
                        break;
                    case Coral::MessageLevel::Error:
                        VtCoreError("Coral: {}", message);
                        break;

                    default:
                        VtCoreError("Coral: Unknown log level, payload => {}",
                                    message);
                }
            }

            void ExceptionCallback(stdstr_view inMessage)
            {
                VtCoreError("ScriptEngine: Unhandled native exception => {}",
                            inMessage);
            }

            struct Transform
            {
                glm::vec3 Translation = glm::vec3(0.0f);
                glm::vec3 Rotation    = glm::vec3(0.0f);
                glm::vec3 Scale       = glm::vec3(1.0f);
            };

            // Actor ID parameters are u64: C# passes a ulong.

            void Actor_CreateComponent(u64                   entityID,
                                       Coral::ReflectionType componentType)
            {
                VtICallGetActor(actor, entityID, );
                Coral::Type& type = componentType;
                VtICallValidateVoid(type, "invalid component type");

                // Adding a component the actor already has is a no-op.
                if (auto it = s_HasComponentFuncs.Find(type.GetTypeId());
                    it != s_HasComponentFuncs.end() && it->Value(actor))
                    return;

                auto it = s_CreateComponentFuncs.Find(type.GetTypeId());
                VtICallValidateVoid(it != s_CreateComponentFuncs.end(),
                                    "component type isn't registered with the engine");
                it->Value(actor);
            }

            bool Actor_HasComponent(u64                   entityID,
                                    Coral::ReflectionType componentType)
            {
                VtICallGetActor(actor, entityID, false);
                Coral::Type& type = componentType;
                VtICallValidate(type, false, "invalid component type");

                auto it = s_HasComponentFuncs.Find(type.GetTypeId());
                VtICallValidate(it != s_HasComponentFuncs.end(), false,
                                "component type isn't registered with the engine");
                return it->Value(actor);
            }

            bool Actor_RemoveComponent(u64                   entityID,
                                       Coral::ReflectionType componentType)
            {
                VtICallGetActor(actor, entityID, false);
                Coral::Type& type = componentType;
                VtICallValidate(type, false, "invalid component type");

                // Removing a component the actor doesn't have returns false.
                if (auto it = s_HasComponentFuncs.Find(type.GetTypeId());
                    it == s_HasComponentFuncs.end() || !it->Value(actor))
                    return false;

                auto it = s_RemoveComponentFuncs.Find(type.GetTypeId());
                VtICallValidate(it != s_RemoveComponentFuncs.end(), false,
                                "component type isn't registered with the engine");
                it->Value(actor);
                return true;
            }

            Coral::String TagComponent_GetTag(u64 entityID)
            {
                VtICallGetComponent(TagComponent, tag, entityID, {});
                return Coral::String::New(tag.Name.Raw());
            }

            void TagComponent_SetTag(u64 entityID, Coral::String inTag)
            {
                VtICallGetComponent(TagComponent, tag, entityID, );
                VtICallValidatePointerVoid(inTag.Data());
                tag.Name = inTag.Data();
            }

            // Scene ---------------------------------------------------------

            /// What FindActorByTag returns for "no such actor" (Vortex.Scene
            /// checks for it): ID 0 is a valid actor.
            constexpr u64 kNoActor = ~0ull;

            u64 Scene_FindActorByTag(Coral::String inTag)
            {
                VtICallValidatePointer(inTag.Data(), kNoActor);
                VtICallGetScene(scene, kNoActor);
                StringView wanted = inTag.Data();
                for (auto entity : scene->Registry().view<TagComponent>())
                    if (scene->Registry().get<TagComponent>(entity).Name.View()
                        == wanted)
                        return static_cast<u64>(entity);
                return kNoActor;
            }

            bool Scene_IsActorValid(u64 entityID)
            {
                // Not VtICallGetActor: an invalid ID is an answer here, not
                // a script bug worth logging.
                Scene* scene = Scene::Active();
                if (!scene || entityID > std::numeric_limits<u32>::max())
                    return false;
                return scene->Registry().valid(static_cast<entt::entity>(entityID));
            }

            // CameraComponent -----------------------------------------------

            /// Mirrors Vortex.CameraData (Components.cs) field for field.
            struct CameraData
            {
                u32 Projection; // ProjectionType
                f32 FieldOfView;
                f32 PerspectiveNear;
                f32 PerspectiveFar;
                f32 OrthographicSize;
                f32 OrthographicNear;
                f32 OrthographicFar;
                u32 Primary;          // Coral Bool32
                u32 FixedAspectRatio; // Coral Bool32
                f32 AspectRatio;
            };
            static_assert(sizeof(CameraData) == 40,
                          "must match the layout of Vortex.CameraData");

            void CameraComponent_GetData(u64 entityID, CameraData* outData)
            {
                VtICallValidatePointerVoid(outData);
                VtICallGetComponent(CameraComponent, camera, entityID, );
                outData->Projection       = static_cast<u32>(camera.Projection);
                outData->FieldOfView      = camera.FieldOfView;
                outData->PerspectiveNear  = camera.PerspectiveNear;
                outData->PerspectiveFar   = camera.PerspectiveFar;
                outData->OrthographicSize = camera.OrthographicSize;
                outData->OrthographicNear = camera.OrthographicNear;
                outData->OrthographicFar  = camera.OrthographicFar;
                outData->Primary          = camera.Primary ? 1u : 0u;
                outData->FixedAspectRatio = camera.FixedAspectRatio ? 1u : 0u;
                outData->AspectRatio      = camera.AspectRatio;
            }

            void CameraComponent_SetData(u64 entityID, const CameraData* inData)
            {
                VtICallValidatePointerVoid(inData);
                VtICallValidateEnum(inData->Projection, 2, );
                VtICallValidateVoid(inData->FieldOfView > 0.0f && inData->FieldOfView < 180.0f,
                                    "field of view {} is outside (0, 180)",
                                    inData->FieldOfView);
                VtICallValidateVoid(inData->OrthographicSize > 0.0f,
                                    "orthographic size {} isn't positive",
                                    inData->OrthographicSize);
                VtICallValidateVoid(inData->AspectRatio > 0.0f,
                                    "aspect ratio {} isn't positive", inData->AspectRatio);
                VtICallGetComponent(CameraComponent, camera, entityID, );
                camera.Projection       = static_cast<ProjectionType>(inData->Projection);
                camera.FieldOfView      = inData->FieldOfView;
                camera.PerspectiveNear  = inData->PerspectiveNear;
                camera.PerspectiveFar   = inData->PerspectiveFar;
                camera.OrthographicSize = inData->OrthographicSize;
                camera.OrthographicNear = inData->OrthographicNear;
                camera.OrthographicFar  = inData->OrthographicFar;
                camera.Primary          = inData->Primary != 0;
                camera.FixedAspectRatio = inData->FixedAspectRatio != 0;
                camera.AspectRatio      = inData->AspectRatio;
            }

            void TransformComponent_SetTranslation(u64       entityID,
                                                   glm::vec3 inTranslation);

            void TransformComponent_SetRotation(u64        entityID,
                                                glm::vec3* inRotation);

            void TransformComponent_GetTransform(u64        entityID,
                                                 Transform* outTransform)
            {
                VtICallValidatePointerVoid(outTransform);
                VtICallGetComponent(TransformComponent, tc, entityID, );
                outTransform->Translation = tc.Translation;
                outTransform->Rotation    = tc.RotationEuler();
                outTransform->Scale       = tc.Scale;
            }

            void TransformComponent_SetTransform(u64        entityID,
                                                 Transform* inTransform)
            {
                VtICallValidatePointerVoid(inTransform);
                VtICallGetComponent(TransformComponent, tc, entityID, );
                // call TransformComponent_Set... methods so that
                // SetTransform(transform) behaves the same way as setting
                // individual components.
                TransformComponent_SetTranslation(entityID,
                                                  inTransform->Translation);
                TransformComponent_SetRotation(entityID,
                                               &inTransform->Rotation);
                tc.Scale = inTransform->Scale;
            }

            void TransformComponent_GetTranslation(u64        entityID,
                                                   glm::vec3* outTranslation)
            {
                VtICallValidatePointerVoid(outTranslation);
                VtICallGetComponent(TransformComponent, tc, entityID, );
                *outTranslation = tc.Translation;
            }

            void TransformComponent_SetTranslation(u64       entityID,
                                                   glm::vec3 inTranslation)
            {
                VtICallGetComponent(TransformComponent, tc, entityID, );
                tc.Translation = inTranslation;
            }

            void TransformComponent_GetRotation(u64        entityID,
                                                glm::vec3* outRotation)
            {
                VtICallValidatePointerVoid(outRotation);
                VtICallGetComponent(TransformComponent, tc, entityID, );
                *outRotation = tc.RotationEuler();
            }

            void TransformComponent_SetRotation(u64        entityID,
                                                glm::vec3* inRotation)
            {
                VtICallValidatePointerVoid(inRotation);
                VtICallGetComponent(TransformComponent, tc, entityID, );
                tc.SetRotationEuler(*inRotation);
            }

            void TransformComponent_GetRotationQuat(u64        entityID,
                                                    glm::quat* outRotation)
            {
                VtICallValidatePointerVoid(outRotation);
                VtICallGetComponent(TransformComponent, tc, entityID, );
                *outRotation = tc.Rotation;
            }

            void TransformComponent_SetRotationQuat(u64        entityID,
                                                    glm::quat* inRotation)
            {
                VtICallValidatePointerVoid(inRotation);
                VtICallGetComponent(TransformComponent, tc, entityID, );
                tc.Rotation = *inRotation;
            }

            void TransformComponent_GetScale(u64 entityID, glm::vec3* outScale)
            {
                VtICallValidatePointerVoid(outScale);
                VtICallGetComponent(TransformComponent, tc, entityID, );
                *outScale = tc.Scale;
            }

            void TransformComponent_SetScale(u64 entityID, glm::vec3* inScale)
            {
                VtICallValidatePointerVoid(inScale);
                VtICallGetComponent(TransformComponent, tc, entityID, );
                tc.Scale = *inScale;
            }

            u64 Window_GetMain()
            {
                Application* app = Application::Get();
                VtICallValidatePointer(app, 0);
                return reinterpret_cast<u64>(&app->Window());
            }
            u64 Window_GetWidth(u64 handle)
            {
                auto* window = reinterpret_cast<RenderTargetWindow*>(handle);
                VtICallValidatePointer(window, 0);
                return window->Width();
            }
            u64 Window_GetHeight(u64 handle)
            {
                auto* window = reinterpret_cast<RenderTargetWindow*>(handle);
                VtICallValidatePointer(window, 0);
                return window->Height();
            }

            /// Mirrors Vortex.ViewportData (Vortex-ScriptCore/Source/Renderer/
            /// Viewport.cs) field for field.
            struct ViewportData
            {
                f32 X;
                f32 Y;
                u32 Width;
                u32 Height;
                u32 IsHovered; // Coral Bool32
                u32 IsFocused; // Coral Bool32
            };
            static_assert(sizeof(ViewportData) == 24,
                          "must match the layout of Vortex.ViewportData");

            /// There's only one viewport so far: its handle is the address of
            /// the engine-owned record, stable for the engine's lifetime.
            u64 MainViewportHandle()
            {
                return reinterpret_cast<u64>(&s_MainViewport);
            }

            u64 Viewport_GetMain() { return MainViewportHandle(); }
            void Viewport_GetData(u64 handle, ViewportData* outData)
            {
                VtICallValidatePointerVoid(outData);
                VtICallValidateVoid(handle == MainViewportHandle(),
                                    "unknown viewport handle {}", handle);

                ScriptViewportInfo viewport = MainViewport();
                outData->X            = viewport.X;
                outData->Y            = viewport.Y;
                outData->Width        = viewport.Width;
                outData->Height       = viewport.Height;
                outData->IsHovered    = viewport.Hovered ? 1u : 0u;
                outData->IsFocused    = viewport.Focused ? 1u : 0u;
            }

            void Renderer2D_DrawQuads(const glm::mat4* transforms, const glm::vec4* colors, i32 count)
            {
                VtICallValidateVoid(count >= 0, "negative count {}", count);
                if (count == 0) return;
                VtICallValidatePointerVoid(transforms);
                VtICallValidatePointerVoid(colors);
                // Kept on the scene until it's rendered (a batch made here
                // would be dropped): every view draws them with the sprites.
                VtICallGetScene(scene, );
                for (i32 i = 0; i < count; i++)
                    scene->SubmitQuad(transforms[i], colors[i]);
            }

            // Physics -------------------------------------------------------

            /// Mirrors Vortex.ForceMode.
            enum class ForceMode : i32
            {
                eForce   = 0,
                eImpulse = 1,
                eCount,
            };

            /// Mirrors Vortex.RaycastHit (Pack = 4).
#pragma pack(push, 4)
            struct ManagedRaycastHit
            {
                u64       ActorID;
                glm::vec3 Position;
                glm::vec3 Normal;
                f32       Distance;
            };
#pragma pack(pop)
            static_assert(sizeof(ManagedRaycastHit) == 36);

            void RigidBodyComponent_GetLinearVelocity(u64        entityID,
                                                      glm::vec3* outVelocity)
            {
                VtICallValidatePointerVoid(outVelocity);
                *outVelocity = glm::vec3(0.0f);
                VtICallGetComponent(RigidBodyComponent, rb, entityID, );
                *outVelocity = rb.LinearVelocity;
            }

            void RigidBodyComponent_SetLinearVelocity(u64        entityID,
                                                      glm::vec3* inVelocity)
            {
                VtICallValidatePointerVoid(inVelocity);
                VtICallGetComponent(RigidBodyComponent, rb, entityID, );
                rb.SetLinearVelocity(*inVelocity);
            }

            void RigidBodyComponent_AddForce(u64 entityID, glm::vec3* inForce,
                                             ForceMode mode)
            {
                VtICallValidatePointerVoid(inForce);
                VtICallValidateEnum(mode, ForceMode::eCount, );
                VtICallGetComponent(RigidBodyComponent, rb, entityID, );
                if (mode == ForceMode::eImpulse) rb.AddImpulse(*inForce);
                else rb.AddForce(*inForce);
            }

            void Physics_Raycast(glm::vec3* inOrigin, glm::vec3* inDirection,
                                 f32 maxDistance, u64 ignoredActor,
                                 ManagedRaycastHit* outHit, bool* outResult)
            {
                VtICallValidatePointerVoid(outResult);
                *outResult = false;
                VtICallValidatePointerVoid(inOrigin);
                VtICallValidatePointerVoid(inDirection);
                VtICallGetScene(scene, );
                // A scene without physics (no physics engine) hits nothing.
                if (!scene->Physics()) return;

                RaycastHit hit{};
                f32 origin[3]    = {inOrigin->x, inOrigin->y, inOrigin->z};
                f32 direction[3] = {inDirection->x, inDirection->y, inDirection->z};
                if (!scene->Physics()->Raycast(origin, direction, maxDistance, hit,
                                               static_cast<u32>(ignoredActor)))
                    return;

                *outResult = true;
                // outHit is optional: null when the script only wants a bool.
                if (!outHit) return;
                outHit->ActorID  = hit.Entity;
                outHit->Position = {hit.Position[0], hit.Position[1], hit.Position[2]};
                outHit->Normal   = {hit.Normal[0], hit.Normal[1], hit.Normal[2]};
                outHit->Distance = hit.Distance;
            }
            /// Lets Actor.Has/Create/RemoveComponent<T>() reach component T
            /// through its managed type.
            template <typename T>
            void RegisterComponent(StringView managedName)
            {
                auto& type = s_CoreAssembly->GetLocalType(managedName.Raw());
                if (!type)
                {
                    VtCoreWarn("ScriptEngine: no managed component type '{}'",
                               managedName);
                    return;
                }
                auto id                    = type.GetTypeId();
                s_HasComponentFuncs[id]    = [](Actor& actor)
                { return actor.HasComponent<T>(); };
                s_CreateComponentFuncs[id] = [](Actor& actor)
                {
                    if (!actor.HasComponent<T>()) actor.AddComponent<T>();
                };
                s_RemoveComponentFuncs[id] = [](Actor& actor)
                { actor.RemoveComponent<T>(); };
            }

            void RegisterComponents()
            {
                s_HasComponentFuncs.Clear();
                s_CreateComponentFuncs.Clear();
                s_RemoveComponentFuncs.Clear();
                RegisterComponent<TagComponent>("Vortex.TagComponent");
                RegisterComponent<TransformComponent>("Vortex.TransformComponent");
                RegisterComponent<CameraComponent>("Vortex.CameraComponent");
                RegisterComponent<RigidBodyComponent>("Vortex.RigidBodyComponent");
                RegisterComponent<BoxColliderComponent>("Vortex.BoxColliderComponent");
                RegisterComponent<SphereColliderComponent>(
                    "Vortex.SphereColliderComponent");
            }
        } // namespace
        void VT_SCRIPT_API Initialize()
        {
            VtCoreAssertMsg(!s_Initialized, "ScriptEngine already initialized");

            VtCoreTrace("ScriptEngine: Initializing...");
            Coral::HostSettings settings;
            // TODO(v1tr10l7): Configurable path?
            settings.CoralDirectory
                = (stdfs::current_path() / "DotNet").string();
            settings.MessageCallback   = MessageCallback;
            settings.ExceptionCallback = ExceptionCallback;
            auto status                = s_HostInstance.Initialize(settings);

            if (status != Coral::CoralInitStatus::Success)
            {
                VtCoreError("Failed to initialize coral, error => {}",
                            StringUtils::ToString(status));
                return;
            }

            s_LoadContext
                = s_HostInstance.CreateAssemblyLoadContext("VortexLoadContext");

            constexpr StringView coreAssemblyPath
                = "DotNet/Vortex-ScriptCore.dll";
            s_CoreAssembly
                = &s_LoadContext.LoadAssembly(coreAssemblyPath.Raw());
            // No app assembly yet (a project whose scripts were never built)
            // is fine: the engine runs without scripts until a build loads one.
            s_AppAssembly = nullptr;
            if (stdfs::exists(stdfs::path(s_AppAssemblyPath.Raw())))
            {
                auto& app = s_LoadContext.LoadAssembly(s_AppAssemblyPath.Raw());
                if (app.GetLoadStatus() == Coral::AssemblyLoadStatus::Success)
                    s_AppAssembly = &app;
                else
                    VtCoreErrorTag("Script", "Can't load the script assembly '{}'",
                                   s_AppAssemblyPath);
            }
            else
                VtCoreWarnTag("Script", "No script assembly at '{}' (not built yet?)",
                              s_AppAssemblyPath);
            ScriptGlue::RegisterAll(*s_CoreAssembly);

            VtICallRegister(*s_CoreAssembly, Actor_CreateComponent);
            VtICallRegister(*s_CoreAssembly, Actor_HasComponent);
            VtICallRegister(*s_CoreAssembly, Actor_RemoveComponent);
            VtICallRegister(*s_CoreAssembly, TagComponent_GetTag);
            VtICallRegister(*s_CoreAssembly, TagComponent_SetTag);
            VtICallRegister(*s_CoreAssembly, Scene_FindActorByTag);
            VtICallRegister(*s_CoreAssembly, Scene_IsActorValid);
            VtICallRegister(*s_CoreAssembly, CameraComponent_GetData);
            VtICallRegister(*s_CoreAssembly, CameraComponent_SetData);
            VtICallRegister(*s_CoreAssembly, TransformComponent_GetTransform);
            VtICallRegister(*s_CoreAssembly, TransformComponent_SetTransform);
            VtICallRegister(*s_CoreAssembly, TransformComponent_GetTranslation);
            VtICallRegister(*s_CoreAssembly, TransformComponent_SetTranslation);
            VtICallRegister(*s_CoreAssembly, TransformComponent_GetRotation);
            VtICallRegister(*s_CoreAssembly, TransformComponent_SetRotation);
            VtICallRegister(*s_CoreAssembly, TransformComponent_GetScale);
            VtICallRegister(*s_CoreAssembly, TransformComponent_SetScale);
            VtICallRegister(*s_CoreAssembly, TransformComponent_GetRotationQuat);
            VtICallRegister(*s_CoreAssembly, TransformComponent_SetRotationQuat);

            VtICallRegister(*s_CoreAssembly, Window_GetMain);
            VtICallRegister(*s_CoreAssembly, Window_GetWidth);
            VtICallRegister(*s_CoreAssembly, Window_GetHeight);
            VtICallRegister(*s_CoreAssembly, Viewport_GetMain);
            VtICallRegister(*s_CoreAssembly, Viewport_GetData);

            VtICallRegister(*s_CoreAssembly, Renderer2D_DrawQuads);
            VtICallRegister(*s_CoreAssembly, RigidBodyComponent_GetLinearVelocity);
            VtICallRegister(*s_CoreAssembly, RigidBodyComponent_SetLinearVelocity);
            VtICallRegister(*s_CoreAssembly, RigidBodyComponent_AddForce);
            VtICallRegister(*s_CoreAssembly, Physics_Raycast);
            s_CoreAssembly->UploadInternalCalls();
            RegisterComponents();
            s_Initialized  = true;
            s_ClassesBuilt = false;
            ++s_Generation;
        }

        void VT_SCRIPT_API Shutdown()
        {
            if (!s_Initialized) return;
            VtCoreTrace("ScriptEngine: Shutting down...");

            s_HostInstance.UnloadAssemblyLoadContext(s_LoadContext);
            Coral::GC::Collect();
            Coral::GC::WaitForPendingFinalizers();

            s_LoadContext = {};
            s_HostInstance.Shutdown();
            s_Initialized  = false;
            s_CoreAssembly = nullptr;
            s_AppAssembly  = nullptr;
            s_Classes.Clear();
            s_ClassesBuilt = false;
            ++s_Generation;
        }

        bool VT_SCRIPT_API ReloadAssembly()
        {
            VtCoreInfo("Reloading script assembly: {}", s_AppAssemblyPath);

            ClearScriptInstances();
            Shutdown();
            Initialize();

            // TODO(v1tr10l7): Restore Script Instances

            VtCoreInfo("Assembly reloaded successfully.");
            return true;
        }

        void VT_SCRIPT_API AddInternalCall(StringView internalClass,
                                           StringView internalCall, void* func)
        {
            auto& coreAssembly = *s_CoreAssembly;
            coreAssembly.AddInternalCall(internalClass.Raw(),
                                         internalCall.Raw(), func);
        }

        void VT_SCRIPT_API OnCreateEntity(u64 entityID, StringView className)
        {
            if (!s_Initialized || !s_AppAssembly || !s_CoreAssembly) return;
            auto& appAssembly  = *s_AppAssembly;
            auto& coreAssembly = *s_CoreAssembly;

            auto& scriptType   = appAssembly.GetLocalType(className.Raw());
            auto& actorType    = coreAssembly.GetLocalType("Vortex.Actor");

            // 2. Perform subclass verification
            if (!scriptType.IsSubclassOf(actorType))
            {
                VtCoreError("Class {} does not derive from Vortex.Actor",
                            className);
                return;
            }

            auto instance = CreateRef<ScriptInstance>(scriptType, entityID);
            s_EntityInstances[entityID] = instance;

            instance->InvokeOnCreate();
        }
        void VT_SCRIPT_API OnCreateEntity(u64 entityID, const ScriptComponent& script)
        {
            if (!s_Initialized || !s_AppAssembly || !s_CoreAssembly) return;
            auto& scriptType = s_AppAssembly->GetLocalType(script.ClassName.Raw());
            auto& actorType  = s_CoreAssembly->GetLocalType("Vortex.Actor");
            if (!scriptType || !scriptType.IsSubclassOf(actorType))
            {
                VtCoreError("Class {} does not derive from Vortex.Actor",
                            script.ClassName);
                return;
            }

            auto instance = CreateRef<ScriptInstance>(scriptType, entityID);
            s_EntityInstances[entityID] = instance;
            // Edited fields, if the class still has them with the same type.
            if (const auto* info = FindClass(script.ClassName))
            {
                for (const auto& value : script.Fields)
                {
                    for (const auto& field : info->Fields)
                    {
                        if (field.Name != value.Name || field.Type != value.Type) continue;
                        WriteField(instance->ManagedObject(), field.Name, field.Type,
                                   value.Data, value.Text);
                    }
                }
            }
            instance->InvokeOnCreate();
        }

        void VT_SCRIPT_API OnUpdateEntity(u64 entityID, Timestep ts)
        {
            auto it = s_EntityInstances.Find(entityID);
            if (it != s_EntityInstances.end())
            {
                if (it->Value) it->Value->InvokeOnUpdate(ts);
            }
        }

        void VT_SCRIPT_API OnUpdateRuntime(float deltaTime)
        {
            for (auto& [entityID, instance] : s_EntityInstances)
            {
                if (instance) instance->InvokeOnUpdate(deltaTime);
            }
        }

        void VT_SCRIPT_API OnDestroyEntity(u64 entityID)
        {
            auto it = s_EntityInstances.Find(entityID);
            if (it != s_EntityInstances.end())
            {
                if (it->Value)
                {
                    it->Value->InvokeOnDestroy();
                    it->Value->ManagedObject().Destroy();
                }
                s_EntityInstances.Erase(it);
            }
        }

        void VT_SCRIPT_API ClearScriptInstances()
        {
            for (auto& [id, instance] : s_EntityInstances)
            {
                if (instance)
                {
                    instance->InvokeOnDestroy();
                    instance->ManagedObject().Destroy();
                }
            }
            s_EntityInstances.Clear();
        }

        void VT_SCRIPT_API SetMainViewport(const ScriptViewportInfo& viewport)
        {
            s_MainViewport    = viewport;
            s_HasMainViewport = true;
        }
        void VT_SCRIPT_API ResetMainViewport() { s_HasMainViewport = false; }

        ScriptViewportInfo VT_SCRIPT_API MainViewport()
        {
            if (s_HasMainViewport) return s_MainViewport;

            // No host override (a standalone game): the whole main window.
            ScriptViewportInfo viewport{};
            if (Application* app = Application::Get())
            {
                auto& window     = app->Window();
                i32   width      = window.Width();
                i32   height     = window.Height();
                viewport.Width   = static_cast<u32>(width > 0 ? width : 0);
                viewport.Height  = static_cast<u32>(height > 0 ? height : 0);
                viewport.Focused = window.IsFocused();
                viewport.Hovered = viewport.Focused;
            }
            return viewport;
        }

        bool VT_SCRIPT_API IsLoaded()
        {
            return s_Initialized && s_AppAssembly != nullptr;
        }
        StringView VT_SCRIPT_API AppAssemblyPath() { return s_AppAssemblyPath.View(); }
        void VT_SCRIPT_API SetAppAssemblyPath(StringView path)
        {
            s_AppAssemblyPath = String(path);
        }
        u64 VT_SCRIPT_API Generation() { return s_Generation; }

        const Vector<ScriptClassInfo>& VT_SCRIPT_API Classes()
        {
            if (!s_ClassesBuilt) BuildClasses();
            return s_Classes;
        }
        const ScriptClassInfo* VT_SCRIPT_API FindClass(StringView fullName)
        {
            for (const auto& info : Classes())
                if (info.FullName == fullName) return &info;
            return nullptr;
        }

        bool VT_SCRIPT_API HasInstance(u64 entityID)
        {
            auto it = s_EntityInstances.Find(entityID);
            return it != s_EntityInstances.end() && it->Value;
        }
        bool VT_SCRIPT_API GetInstanceField(u64 entityID, const ScriptFieldInfo& field,
                                            void* value, String* text)
        {
            auto it = s_EntityInstances.Find(entityID);
            if (it == s_EntityInstances.end() || !it->Value) return false;
            return ReadField(it->Value->ManagedObject(), field, value, text);
        }
        bool VT_SCRIPT_API SetInstanceField(u64 entityID, const ScriptFieldInfo& field,
                                            const void* value, StringView text)
        {
            auto it = s_EntityInstances.Find(entityID);
            if (it == s_EntityInstances.end() || !it->Value) return false;
            return WriteField(it->Value->ManagedObject(), field.Name, field.Type, value,
                              text);
        }
    }; // namespace ScriptEngine
}; // namespace Vortex
