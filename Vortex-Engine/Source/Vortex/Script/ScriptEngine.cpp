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
        struct LiveInstance
        {
            ScriptBackend* Backend = nullptr;
            ScriptHandle Handle = 0;
        };

        namespace
        {
            bool                      s_Initialized = false;

            /// The game's scripts; a project sets its own (SetAppAssemblyPath).
            String                  s_AppAssemblyPath = "DotNet/Sandbox.dll";

            Coral::ManagedAssembly* s_CoreAssembly    = nullptr;
            Coral::ManagedAssembly* s_AppAssembly     = nullptr;

            // Reflection (built lazily after each load).
            u64                     s_Generation   = 0;

            UnorderedMap<u64, LiveInstance> s_LiveInstances;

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

            void BuildClasses()
            {
                auto backend = reinterpret_cast<CoralScriptBackend*>(ScriptBackendRegistry::Find("csharp"));
                backend->m_Classes.Clear();
                backend->m_ClassesBuilt = true;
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
                    backend->m_Classes.PushBack(Move(info));
                }
                Prism::Sort(
                    backend->m_Classes.begin(), backend->m_Classes.end(),
                    [](const ScriptClassInfo& a, const ScriptClassInfo& b)
                    { return a.FullName.Compare(b.FullName) < 0; });
            }
        } // namespace

        bool VT_SCRIPT_API Load();
        void VT_SCRIPT_API Unload();

        void VT_SCRIPT_API Initialize()
        {
            VtCoreAssertMsg(!s_Initialized, "ScriptEngine already initialized");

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


            VtCoreTrace("ScriptEngine: Initializing...");
            auto backend = ScriptBackendRegistry::Register(
                CreateScope<CoralScriptBackend>());
            if (!backend) return;
            backend->Initialize();
            s_Initialized = true;

            Load();
        }

        void VT_SCRIPT_API Shutdown()
        {
            if (!s_Initialized) return;
            VtCoreTrace("ScriptEngine: Shutting down...");

            s_CoreAssembly = s_AppAssembly = nullptr;
            s_LiveInstances.Clear();
            ScriptBackendRegistry::Clear();
            s_Initialized = false;
        }
        bool Load()
        {
            //TODO(v1tr10l7): reload all backends
            auto coralBackend = reinterpret_cast<CoralScriptBackend*>(
                ScriptBackendRegistry::Find("csharp"));
            auto loaded = coralBackend->Load();
            if (!loaded) return false;
            s_CoreAssembly = coralBackend->m_CoreAssembly;
            s_AppAssembly = coralBackend->m_AppAssembly;

            for (const auto& fn : Reflection::Functions())
            {
                if (!fn.NativeThunk) continue;
                std::string field = fn.Name.Raw();
                std::ranges::replace(field, '.', '_');

                s_CoreAssembly->AddInternalCall("Vortex.Native", field, fn.NativeThunk);
            }

            s_CoreAssembly->UploadInternalCalls();
            coralBackend->m_ClassesBuilt = false;

            return loaded;
        }
        void Unload()
        {
            auto coralBackend = reinterpret_cast<CoralScriptBackend*>(
                ScriptBackendRegistry::Find("csharp"));
            coralBackend->Unload();

            s_CoreAssembly              = nullptr;
            s_AppAssembly               = nullptr;
            coralBackend->m_Classes.Clear();
            coralBackend->m_ClassesBuilt = false;
            s_LiveInstances.Clear();
        }

        bool VT_SCRIPT_API ReloadAssembly()
        {
            VtCoreInfo("Reloading script assembly: {}", s_AppAssemblyPath);

            Unload();
            Load();

            // TODO(v1tr10l7): Restore Script Instances

            VtCoreInfo("Assembly reloaded successfully.");
            return true;
        }

        void VT_SCRIPT_API RegisterInstance(u64 entity, ScriptBackend* backend, ScriptHandle handle)
        {
            s_LiveInstances[entity] = {backend, handle};
        }
        void VT_SCRIPT_API ClearInstances()
        {
            s_LiveInstances.Clear();
        }

        void VT_SCRIPT_API AddInternalCall(StringView internalClass,
                                           StringView internalCall, void* func)
        {
            auto& coreAssembly = *s_CoreAssembly;
            coreAssembly.AddInternalCall(internalClass.Raw(),
                                         internalCall.Raw(), func);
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
        u64 VT_SCRIPT_API Generation() 
        { 
            auto backend = reinterpret_cast<CoralScriptBackend*>(ScriptBackendRegistry::Find("csharp"));
            return backend->Generation(); 
        }

        const Vector<ScriptClassInfo>& VT_SCRIPT_API Classes()
        {
            auto backend = reinterpret_cast<CoralScriptBackend*>(ScriptBackendRegistry::Find("csharp"));
            if (!backend->m_ClassesBuilt) BuildClasses();
            return backend->Classes();
        }
        const ScriptClassInfo* VT_SCRIPT_API FindClass(StringView fullName)
        {
            for (const auto& info : Classes())
                if (info.FullName == fullName) return &info;
            return nullptr;
        }

        bool VT_SCRIPT_API HasInstance(u64 entityID)
        {
            return s_LiveInstances.Find(entityID) != s_LiveInstances.end();
        }
        bool VT_SCRIPT_API GetInstanceField(u64              entityID,
                                            const FieldInfo& field,
                                            ScriptValue&     out)
        {
            auto it = s_LiveInstances.Find(entityID);
            if (it == s_LiveInstances.end()) return false;

            return it->Value.Backend->Field(it->Value.Handle, field, out);
        }
        bool VT_SCRIPT_API SetInstanceField(u64                entityID,
                                            const FieldInfo&   field,
                                            const ScriptValue& value)
        {
            auto it = s_LiveInstances.Find(entityID);
            if (it == s_LiveInstances.end()) return false;

            return it->Value.Backend->SetField(it->Value.Handle, field, value);
        }
    }; // namespace ScriptEngine
}; // namespace Vortex
