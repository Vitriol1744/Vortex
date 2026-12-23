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
#include <Vortex/Renderer/RenderTargetWindow.hpp>
#include <Vortex/Scene/Actor.hpp>
#include <Vortex/Scene/Components.hpp>
#include <Vortex/Script/API/Export.hpp>
#include <Vortex/Script/ScriptEngine.hpp>
#include <Vortex/Script/ScriptInstance.hpp>

#include <algorithm>
#include <ranges>
#include <filesystem>
#include <limits>
#include <string_view>
#include <variant>

#include <Coral/Array.hpp>
#include <Coral/Attribute.hpp>
#include <Coral/GC.hpp>
#include <Coral/HostInstance.hpp>
#include <Coral/String.hpp>
#include <Coral/TypeCache.hpp>

import Vortex.Script.CoralBackend;
import Vortex.Script.ScriptBackendRegistry;
import Vortex.Script.ScriptFieldValue;
import Vortex.Script.API.Host;

namespace Vortex
{
    namespace ScriptAPI 
    {
        void VT_SCRIPT_API_API RegisterComponents();
        void VT_SCRIPT_API_API RegisterInput();
        void VT_SCRIPT_API_API RegisterLog();
        void VT_SCRIPT_API_API RegisterPhysics();
        void VT_SCRIPT_API_API RegisterRenderer2D();
        void VT_SCRIPT_API_API RegisterScene();
        void VT_SCRIPT_API_API RegisterViewport();
        void VT_SCRIPT_API_API RegisterWindow();
    };

    using stdstr_view = ::std::string_view;
    namespace stdfs   = ::std::filesystem;
    namespace ScriptEngine
    {
        namespace
        {
            bool                      s_Loaded      = false;
            bool                      s_Initialized = false;

            /// The game's scripts; a project sets its own (SetAppAssemblyPath).
            String                  s_AppAssemblyPath = "DotNet/Sandbox.dll";

            Coral::ManagedAssembly* s_CoreAssembly    = nullptr;
            Coral::ManagedAssembly* s_AppAssembly     = nullptr;

            UnorderedMap<u64, ::Ref<ScriptInstance>> s_EntityInstances;


            // Reflection (built lazily after each load).
            u64                     s_Generation   = 0;
            bool                    s_ClassesBuilt = false;
            Vector<ScriptClassInfo> s_Classes;

            /// Copies a string the managed side handed over, and frees it.
            String                  TakeString(Coral::String managed)
            {
                std::string text = managed;
                Coral::String::Free(managed);
                return String(text.c_str());
            }

            /// The reflection kind of a managed field type; eNone for types
            /// the C# backend can't marshal (shown read-only).
            ValueKind KindOfTypeName(StringView typeName)
            {
                struct Mapping
                {
                    const char* Name;
                    ValueKind   Kind;
                };
                constexpr Mapping kTypes[] = {
                    {"System.Boolean", ValueKind::eBool},
                    {"System.Int32", ValueKind::eInt32},
                    {"System.UInt32", ValueKind::eUInt32},
                    {"System.Int64", ValueKind::eInt64},
                    {"System.Single", ValueKind::eFloat},
                    {"System.Double", ValueKind::eDouble},
                    {"System.String", ValueKind::eString},
                    {"Vortex.Vector2", ValueKind::eVec2},
                    {"Vortex.Vector3", ValueKind::eVec3},
                    {"Vortex.Vector4", ValueKind::eVec4},
                };
                for (const auto& mapping : kTypes)
                    if (typeName == StringView(mapping.Name))
                        return mapping.Kind;
                return ValueKind::eNone;
            }
            bool IsManagedEnum(const Coral::Type& type)
            {
                auto& base = const_cast<Coral::Type&>(type).GetBaseType();
                return base && TakeString(base.GetFullName()) == StringView("System.Enum");
            }
            StringView NextPiece(StringView text, usize& pos)
            {
                usize end = pos;
                while (end < text.Size() && text[end] != '|') ++end;
                StringView piece = text.Substr(pos, end - pos);
                pos = end + 1;
                return piece;
            }
            u32 RegisterManagedEnum(const String& fullName)
            {
                auto& helper = s_CoreAssembly->GetLocalType("Vortex.EnumReflection");
                if (!helper) return 0;

                Coral::String name = Coral::String::New(std::string_view(fullName.Raw()));
                Coral::String described = helper.InvokeStaticMethod<Coral::String>("Describe", name);
                Coral::String::Free(name);
                if (!described.Data()) return 0;
                String text = TakeString(described);
                if (text.Size() == 0) return 0;

                StringView view = text.View();
                usize pos = 0;
                EnumInfo info;
                info.Name = fullName;
                info.ID = StructIdFromName(fullName.Raw());
                info.Size = static_cast<u8>(ToNumber<i64>(NextPiece(view, pos)));
                info.Flags = NextPiece(view, pos) == StringView("1");
                info.Signed = NextPiece(view, pos) == StringView("1");
                while (pos <= view.Size())
                {
                    StringView entry = NextPiece(view, pos);
                    usize eq = 0;
                    while (eq < entry.Size() && entry[eq] != '=') ++eq;
                    if (eq == entry.Size()) continue;
                    info.Entries.PushBack({String(entry.Substr(0, eq)), ToNumber<i64>(entry.Substr(eq + 1))});
                }

                const u32 id = info.ID;
                Reflection::RegisterEnumInfo(Move(info));
                return id;
            }

            /// A blittable field's bytes as T. The buffer is the largest
            /// field we marshal (Vector4), so a mismatched size can't overrun.
            template <typename T>
            T ReadRaw(const Coral::ManagedObject& object, std::string_view name)
            {
                static_assert(sizeof(T) <= 16);
                alignas(8) u8 buffer[16]{};
                object.GetFieldValueRaw(name, buffer);
                T value{};
                Memory::Copy(&value, buffer, sizeof(T));
                return value;
            }
            template <typename T>
            void WriteRaw(const Coral::ManagedObject& object,
                          std::string_view name, const T& value)
            {
                static_assert(sizeof(T) <= 16);
                alignas(8) u8 buffer[16]{};
                Memory::Copy(buffer, &value, sizeof(T));
                object.SetFieldValueRaw(name, buffer);
            }

            bool ReadField(const Coral::ManagedObject& object,
                           const FieldInfo& field, ScriptValue& out)
            {
                if (!object.IsValid()) return false;
                std::string_view name(field.Name.Raw(), field.Name.Size());
                switch (field.Kind)
                {
                    // Bools marshal as 32-bit.
                    case ValueKind::eBool:
                        out = ReadRaw<i32>(object, name) != 0;
                        return true;
                    case ValueKind::eInt32:
                        out = ReadRaw<i32>(object, name);
                        return true;
                    case ValueKind::eUInt32:
                        out = ReadRaw<u32>(object, name);
                        return true;
                    case ValueKind::eInt64:
                        out = ReadRaw<i64>(object, name);
                        return true;
                    case ValueKind::eFloat:
                        out = ReadRaw<f32>(object, name);
                        return true;
                    case ValueKind::eDouble:
                        out = ReadRaw<f64>(object, name);
                        return true;
                    case ValueKind::eVec2:
                        out = ReadRaw<Math::Vec2>(object, name);
                        return true;
                    case ValueKind::eVec3:
                        out = ReadRaw<Math::Vec3>(object, name);
                        return true;
                    case ValueKind::eVec4:
                        out = ReadRaw<Math::Vec4>(object, name);
                        return true;
                    case ValueKind::eString:
                    {
                        Coral::String managed{};
                        object.GetFieldValueRaw(name, &managed);
                        out = TakeString(managed);
                        return true;
                    }
                    case ValueKind::eEnum:
                    {
                        const EnumInfo* info = Reflection::FindEnum(field.Struct);
                        if (!info) return false;
                        alignas(8) u8 buffer[16]{};
                        object.GetFieldValueRaw(name, buffer);
                        out = EnumValue{info->ID, Reflection::LoadEnumBits(buffer, info->Size, info->Signed)};
                        return true;
                    }
                    default: return false;
                }
            }
            bool WriteField(const Coral::ManagedObject& object,
                            const FieldInfo& field, const ScriptValue& value)
            {
                if (!object.IsValid() || KindOf(value) != field.Kind)
                    return false;
                std::string_view name(field.Name.Raw(), field.Name.Size());
                switch (field.Kind)
                {
                    case ValueKind::eBool:
                        WriteRaw<i32>(object, name,
                                      std::get<bool>(value) ? 1 : 0);
                        return true;
                    case ValueKind::eInt32:
                        WriteRaw(object, name, std::get<i32>(value));
                        return true;
                    case ValueKind::eUInt32:
                        WriteRaw(object, name, std::get<u32>(value));
                        return true;
                    case ValueKind::eInt64:
                        WriteRaw(object, name, std::get<i64>(value));
                        return true;
                    case ValueKind::eFloat:
                        WriteRaw(object, name, std::get<f32>(value));
                        return true;
                    case ValueKind::eDouble:
                        WriteRaw(object, name, std::get<f64>(value));
                        return true;
                    case ValueKind::eVec2:
                        WriteRaw(object, name, std::get<Math::Vec2>(value));
                        return true;
                    case ValueKind::eVec3:
                        WriteRaw(object, name, std::get<Math::Vec3>(value));
                        return true;
                    case ValueKind::eVec4:
                        WriteRaw(object, name, std::get<Math::Vec4>(value));
                        return true;
                    case ValueKind::eString:
                    {
                        const String& text    = std::get<String>(value);
                        Coral::String managed = Coral::String::New(
                            std::string_view(text.Raw(), text.Size()));
                        object.SetFieldValueRaw(name, &managed);
                        Coral::String::Free(managed);
                        return true;
                    }
                    case ValueKind::eEnum:
                    {
                        const auto& v = std::get<EnumValue>(value);
                        const EnumInfo* info = Reflection::FindEnum(field.Struct);
                        if (!info || v.Type != info->ID) return false;

                        alignas(8) u8 buffer[16]{};
                        Reflection::StoreEnumBits(buffer, info->Size, v.Value);
                        object.SetFieldValueRaw(name, buffer);
                        return true;
                    }
                    default: return false;
                }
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
                    info.Backend    = "csharp";
                    info.FullName   = TakeString(type.GetFullName());
                    StringView full = info.FullName.View();
                    usize      dot  = full.Size();
                    while (dot > 0 && full[dot - 1] != '.') --dot;
                    info.Namespace
                        = dot > 0 ? String(full.Substr(0, dot - 1)) : String{};
                    info.Name = String(full.Substr(dot));
                    if (auto& base
                        = const_cast<Coral::Type&>(type).GetBaseType();
                        base)
                        info.BaseName = TakeString(base.GetFullName());

                    // One throwaway instance tells the field initializers'
                    // values (OnCreate isn't called).
                    Coral::ManagedObject probe = type.CreateInstance();
                    for (auto& field : type.GetFields())
                    {
                        if (field.GetAccessibility()
                            != Coral::TypeAccessibility::Public)
                            continue;
                        FieldInfo entry;
                        entry.Name     = TakeString(field.GetName());
                        bool inherited = false;
                        for (const auto& name : actorFields)
                            inherited = inherited || name == entry.Name;
                        if (inherited) continue;
                        entry.TypeName
                            = TakeString(field.GetType().GetFullName());
                        entry.Kind = KindOfTypeName(entry.TypeName);
                        if (entry.Kind == ValueKind::eNone && IsManagedEnum(field.GetType()))
                        {
                            entry.Struct = RegisterManagedEnum(entry.TypeName);
                            if (entry.Struct != 0) entry.Kind = ValueKind::eEnum;
                        }
                        if (!ReadField(probe, entry, entry.Default))
                            entry.Default = DefaultValue(entry.Kind, entry.Struct);
                        info.Fields.PushBack(Move(entry));
                    }
                    if (probe.IsValid()) probe.Destroy();
                    s_Classes.PushBack(Move(info));
                }
                Prism::Sort(
                    s_Classes.begin(), s_Classes.end(),
                    [](const ScriptClassInfo& a, const ScriptClassInfo& b)
                    { return a.FullName.Compare(b.FullName) < 0; });
            }

        } // namespace

        bool VT_SCRIPT_API Load();
        void VT_SCRIPT_API Unload();

        void VT_SCRIPT_API Initialize()
        {
            VtCoreAssertMsg(!s_Initialized, "ScriptEngine already initialized");

            VtCoreTrace("ScriptEngine: Initializing...");
            auto backend = ScriptBackendRegistry::Register(
                CreateScope<CoralScriptBackend>());
            backend->Initialize();
            s_Initialized = true;

            Load();
        }

        void VT_SCRIPT_API Shutdown()
        {
            if (!s_Initialized) return;
            VtCoreTrace("ScriptEngine: Shutting down...");

            Unload();
            ScriptBackendRegistry::Find("csharp")->Shutdown();
            s_Initialized = false;
        }
        bool Load()
        {
            if (s_Loaded) return false;
            auto coralBackend = reinterpret_cast<CoralScriptBackend*>(
                ScriptBackendRegistry::Find("csharp"));
            coralBackend->Load();
            s_CoreAssembly = coralBackend->m_CoreAssembly;
            s_AppAssembly = coralBackend->m_AppAssembly;

            Reflection::ResetRegistrationErrors();
            ScriptAPI::RegisterComponents();
            ScriptAPI::RegisterInput();
            ScriptAPI::RegisterLog();
            ScriptAPI::RegisterPhysics();
            ScriptAPI::RegisterRenderer2D();
            ScriptAPI::RegisterScene();
            ScriptAPI::RegisterViewport();
            ScriptAPI::RegisterWindow();
            if (usize errors = Reflection::RegistrationErrors(); errors > 0)
                VtCoreError("Script API: {} binding errors, see above", errors);

            for (const auto& fn : Reflection::Functions())
            {
                if (!fn.NativeThunk) continue;
                std::string field = fn.Name.Raw();
                std::ranges::replace(field, '.', '_');

                s_CoreAssembly->AddInternalCall("Vortex.Native", field, fn.NativeThunk);
            }

            s_CoreAssembly->UploadInternalCalls();
            s_Loaded       = true;
            s_ClassesBuilt = false;
            ++s_Generation;

            return s_Loaded;
        }
        void Unload()
        {
            if (!s_Loaded) return;

            auto coralBackend = reinterpret_cast<CoralScriptBackend*>(
                ScriptBackendRegistry::Find("csharp"));
            coralBackend->Unload();

            s_CoreAssembly              = nullptr;
            s_AppAssembly               = nullptr;
            s_Classes.Clear();
            s_ClassesBuilt = false;
            ++s_Generation;
            s_Loaded = false;
        }

        bool VT_SCRIPT_API ReloadAssembly()
        {
            VtCoreInfo("Reloading script assembly: {}", s_AppAssemblyPath);

            ClearScriptInstances();
            Unload();
            Load();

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
        void VT_SCRIPT_API OnCreateEntity(u64                    entityID,
                                          const ScriptComponent& script)
        {
            if (!s_Initialized || !s_AppAssembly || !s_CoreAssembly) return;
            auto& scriptType
                = s_AppAssembly->GetLocalType(script.ClassName.Raw());
            auto& actorType = s_CoreAssembly->GetLocalType("Vortex.Actor");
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
                for (const auto& saved : script.Fields)
                {
                    // WriteField skips a value whose kind is no longer the
                    // field's.
                    if (const FieldInfo* field = info->FindField(saved.Name))
                        WriteField(instance->ManagedObject(), *field,
                                   ToScriptValue(saved));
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
            ScriptAPI::SetMainViewport(viewport);
        }
        void VT_SCRIPT_API ResetMainViewport() { ScriptAPI::ResetMainViewport(); }

        ScriptViewportInfo VT_SCRIPT_API MainViewport()
        {
            return ScriptAPI::MainViewport();
        }

        bool VT_SCRIPT_API IsLoaded()
        { return s_Initialized && s_AppAssembly != nullptr; }
        StringView VT_SCRIPT_API AppAssemblyPath()
        { return s_AppAssemblyPath.View(); }
        void VT_SCRIPT_API SetAppAssemblyPath(StringView path)
        { s_AppAssemblyPath = String(path); }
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
        bool VT_SCRIPT_API GetInstanceField(u64              entityID,
                                            const FieldInfo& field,
                                            ScriptValue&     out)
        {
            auto it = s_EntityInstances.Find(entityID);
            if (it == s_EntityInstances.end() || !it->Value) return false;
            return ReadField(it->Value->ManagedObject(), field, out);
        }
        bool VT_SCRIPT_API SetInstanceField(u64                entityID,
                                            const FieldInfo&   field,
                                            const ScriptValue& value)
        {
            auto it = s_EntityInstances.Find(entityID);
            if (it == s_EntityInstances.end() || !it->Value) return false;
            return WriteField(it->Value->ManagedObject(), field, value);
        }
    }; // namespace ScriptEngine
}; // namespace Vortex
