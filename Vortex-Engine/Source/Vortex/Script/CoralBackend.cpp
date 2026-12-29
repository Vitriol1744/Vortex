/*
 * Created by v1tr10l7 on 14.12.2026.
 * Copyright (c) 2024-2026, Szymon Zemke <v1tr10l7@proton.me>
 *
 * SPDX-License-Identifier: MIT
 */
#include <algorithm>
#include <filesystem>
#include <string>
#include <string_view>
// Coral's headers use these without including them.
#include <unordered_map>
#include <vector>

#include <Coral/GC.hpp>
#include <Coral/HostInstance.hpp>
#include <Coral/String.hpp>

#include <Vortex/Core/Core.hpp>
#include <Vortex/Scene/Actor.hpp>
#include <Vortex/Scene/Scene.hpp>
#include <Vortex/Script/Export.hpp>

import Prism.Algorithm.Sort;
import Prism.Containers.Span;
import Prism.Containers.UnorderedMap;
import Prism.Containers.Vector;
import Prism.Memory.Memory;
import Prism.Memory.Scope;
import Prism.String.String;
import Prism.String.StringUtils;
import Prism.String.StringView;

import Vortex.Reflection.FieldStorage;
import Vortex.Reflection.Reflection;
import Vortex.Reflection.ScriptClass;
import Vortex.Script.CoralBackend;
import Vortex.Script.ScriptBackend;
import Vortex.Script.ScriptInstance;

namespace Vortex
{
    namespace stdfs = ::std::filesystem;

    namespace
    {
        void MessageCallback(std::string_view    message,
                             Coral::MessageLevel level)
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

        void ExceptionCallback(std::string_view inMessage)
        {
            VtCoreError("CoralBackend: Unhandled managed exception => {}",
                        inMessage);
        }

        /// Copies a string the managed side handed over, and frees it.
        String TakeString(Coral::String managed)
        {
            std::string text = managed;
            Coral::String::Free(managed);
            return String(text.c_str());
        }

        /// Field access on one managed object, for Reflection::ReadValue
        /// and WriteValue.
        class ManagedFieldStorage final : public FieldStorage
        {
          public:
            explicit ManagedFieldStorage(const Coral::ManagedObject& object)
                : m_Object(object)
            {
            }

            // Coral writes the managed field's own size, so it goes
            // through a buffer as big as the largest field we marshal
            // (Vector4): a size mismatch can't overrun the caller's
            bool ReadBytes(const FieldInfo& field, Span<u8> out) const override
            {
                if (out.Size() > 16) return false;
                alignas(8) u8 scratch[16]{};
                m_Object.GetFieldValueRaw(Name(field), scratch);
                Memory::Copy(out.Raw(), scratch, out.Size());
                return true;
            }
            bool WriteBytes(const FieldInfo& field, Span<const u8> in) override
            {
                if (in.Size() > 16) return false;
                alignas(8) u8 scratch[16]{};
                Memory::Copy(scratch, in.Raw(), in.Size());
                m_Object.SetFieldValueRaw(Name(field), scratch);
                return true;
            }
            bool ReadString(const FieldInfo& field, String& out) const override
            {
                Coral::String managed{};
                m_Object.GetFieldValueRaw(Name(field), &managed);
                out = TakeString(managed);
                return true;
            }
            bool WriteString(const FieldInfo& field, StringView text) override
            {
                Coral::String managed = Coral::String::New(
                    std::string_view(text.Raw(), text.Size()));
                m_Object.SetFieldValueRaw(Name(field), &managed);
                Coral::String::Free(managed);
                return true;
            }

            usize BoolSize() const override { return 4; }

          private:
            static std::string_view Name(const FieldInfo& field)
            { return {field.Name.Raw(), field.Name.Size()}; }

            const Coral::ManagedObject& m_Object;
        };

        bool ReadField(const Coral::ManagedObject& object,
                       const FieldInfo& field, ScriptValue& out)
        {
            if (!object.IsValid()) return false;
            ManagedFieldStorage storage(object);
            return Reflection::ReadValue(storage, field, out);
        }
        bool WriteField(const Coral::ManagedObject& object,
                        const FieldInfo& field, const ScriptValue& value)
        {
            if (!object.IsValid()) return false;
            ManagedFieldStorage storage(object);
            return Reflection::WriteValue(storage, field, value);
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
                if (typeName == StringView(mapping.Name)) return mapping.Kind;
            return ValueKind::eNone;
        }
        StringView NextPiece(StringView text, usize& pos)
        {
            usize end = pos;
            while (end < text.Size() && text[end] != '|') ++end;
            StringView piece = text.Substr(pos, end - pos);
            pos              = end + 1;
            return piece;
        }
        bool IsManagedEnum(const Coral::Type& type)
        {
            auto& base = const_cast<Coral::Type&>(type).GetBaseType();
            return base
                && TakeString(base.GetFullName()) == StringView("System.Enum");
        }

        /// The C# backend: runs scripts written in C# on .NET, through
        /// Coral.
        ///
        /// Scripts come in two assemblies: Vortex-ScriptCore.dll (the
        /// engine's C# API: Actor, the components, InternalCalls) and the
        /// game's own assembly. Both are loaded into one load context, so
        /// they can be unloaded together for hot reload. Script classes are
        /// the game assembly's subclasses of Vortex.Actor.
        class CoralScriptBackend final : public ScriptBackend
        {
          public:
            explicit CoralScriptBackend(const CoralBackendSettings& settings)
                : m_Settings(settings)
            {
            }

            /// "csharp".
            StringView Name() const override { return "csharp"_sv; }

            /// The game assembly. Takes effect on the next Load()/Reload().
            StringView ModulePath() const override
            { return m_Settings.AppAssemblyPath.View(); }
            void SetModulePath(StringView path) override
            { m_Settings.AppAssemblyPath = String(path); }

            /// Starts .NET. It can't be restarted in the same process, so
            /// this fails after a Shutdown().
            bool Initialize() override;
            /// Unloads, then stops .NET.
            void Shutdown() override;

            /// Loads the assemblies into the load context and makes the
            /// C# API callable. In order:
            ///   1. loads Vortex-ScriptCore;
            ///   2. loads the game assembly, if it has been built;
            ///   3. registers the engine's internal calls on Vortex-ScriptCore
            ///      and uploads them (before any script code runs).
            /// Bumps Generation(), so Classes() is rebuilt on next use.
            /// @return false if .NET isn't running or Vortex-ScriptCore can't
            ///         be loaded. A missing or broken game assembly isn't a
            ///         failure: the backend loads with no classes.
            bool Load() override;

            /// Frees every instance (releasing its GC handle), clears the
            /// class list, then unloads the load context and runs the GC
            /// until .NET has actually freed the assemblies. Keeps .NET
            /// itself running. Bumps Generation().
            void Unload() override;

            /// True after Load() succeeded, even if no game assembly was
            /// found.
            bool IsLoaded() const override { return m_IsLoaded; }
            /// Bumped by every Load() and Unload().
            u64  Generation() const override { return m_Generation; }

            /// The game assembly's script classes, built from .NET
            /// reflection the first time it's asked for after each load.
            /// Classes are the game assembly's Vortex.Actor subclasses,
            /// sorted by full name. Fields are their public fields,
            /// except those every Actor has, with defaults read from a
            /// temporary instance whose OnCreate isn't called. Each entry
            /// has Backend = "csharp".
            /// Empty when no game assembly is loaded.
            const Vector<ScriptClassInfo>& Classes() const override;

            /// Constructs the C# object through its Actor constructor,
            /// which takes the entity's id, so the script can reach its
            /// actor. Keeps it alive with a GC handle, stores it under a
            /// new handle, and returns that handle.
            /// @return 0 if not loaded, or if the class isn't in the game
            ///         assembly, isn't a Vortex.Actor subclass, or threw
            ///         while constructing.
            ScriptHandle Create(StringView className, Scene& scene,
                                Entity entity) override;

            /// Releases the instance's GC handle and forgets it. .NET
            /// frees the object at its next collection, unless other
            /// scripts still reference it.
            void         Destroy(ScriptHandle handle) override;

            /// Calls the C# method matching @p event (OnCreate, OnStart,
            /// OnUpdate with DeltaTime, OnDestroy) on the instance. Events
            /// the class doesn't override are skipped, so no interop call is
            /// made for nothing. A C# exception is reported through the
            /// exception callback and stops only that call.
            void         Dispatch(ScriptHandle handle, ScriptEvent event,
                                  const ScriptEventArgs& args) override;

            /// Reads the C# field by name. Bools are converted from the
            /// 32-bit value .NET marshals them as; strings are copied out
            /// of managed memory.
            bool         Field(ScriptHandle, const FieldInfo&,
                               ScriptValue& out) const override;

            /// Writes the C# field by name, converting the same way as
            /// Field(). Doesn't call any C# code besides the assignment.
            bool         SetField(ScriptHandle, const FieldInfo&,
                                  const ScriptValue& value) override;

          private:
            CoralBackendSettings            m_Settings;

            bool                            m_IsRuntimeInitialized = false;
            bool                            m_IsLoaded             = false;
            u64                             m_Generation           = 0;

            // The .NET runtime, started once and stopped once. It holds the
            // hostfxr library handle, the path to Coral.Managed.dll, and the
            // function pointers into Coral's C# side.
            Coral::HostInstance             m_HostInstance;
            // The loaded assemblies, unloadable only as a group: .NET can't
            // unload a single assembly, only a whole load context.
            // FIXME(v1tr10l7): split into 2 load contexts, one for app and
            // one for core
            Coral::AssemblyLoadContext      m_LoadContext;
            // Vortex-ScriptCore.dll: the engine's C# API, which receives the
            // internal calls
            Coral::ManagedAssembly*         m_CoreAssembly = nullptr;
            // The game's scripts; nullptr until they are built
            Coral::ManagedAssembly*         m_AppAssembly  = nullptr;

            mutable Vector<ScriptClassInfo> m_Classes;
            mutable bool                    m_ClassesBuilt = false;

            // Main thread only, like the rest of the backend.
            u64                             m_NextHandle   = 0;
            UnorderedMap<u64, Scope<ScriptInstance>> m_Instances;

            u32  RegisterManagedEnum(const String& fullName) const;
            u32  HandledEvents(const String& fullName) const;
            void BuildClasses() const;
        };

        bool CoralScriptBackend::Initialize()
        {
            static bool wasInitialized = false;

            VtCoreAssertMsg(
                !m_IsRuntimeInitialized,
                "CoralScriptBackend: .NET runtime already initialized");
            if (wasInitialized)
            {
                VtCoreWarn(
                    "CoralBackend: .NET can't be initialized again after "
                    "being shut down");
                return false;
            }

            VtCoreTrace("CoralBackend: Initializing...");

            // TODO(v1tr10l7): more settings: message filter, hot reload
            // on/off, load context name, assembly search paths
            Coral::HostSettings settings;
            settings.CoralDirectory
                = std::string(m_Settings.CoralDirectory.Raw());
            settings.MessageCallback   = MessageCallback;
            settings.ExceptionCallback = ExceptionCallback;

            auto status                = m_HostInstance.Initialize(settings);
            if (status != Coral::CoralInitStatus::Success)
            {
                VtCoreError(
                    "CoralBackend: Failed to initialize coral, error => {}",
                    StringUtils::ToString(status));
                return false;
            }

            return wasInitialized = m_IsRuntimeInitialized = true;
        }
        void CoralScriptBackend::Shutdown()
        {
            if (!m_IsRuntimeInitialized) return;
            VtCoreTrace("CoralBackend: Shutting down...");

            Unload();

            Coral::GC::Collect();
            Coral::GC::WaitForPendingFinalizers();
            m_HostInstance.Shutdown();
            m_IsRuntimeInitialized = false;
        }

        bool CoralScriptBackend::Load()
        {
            if (m_IsLoaded) return true;
            if (!m_IsRuntimeInitialized) return false;

            VtCoreTrace("CoralBackend: Loading assemblies...");
            m_LoadContext
                = m_HostInstance.CreateAssemblyLoadContext("VortexLoadContext");

            m_CoreAssembly = &m_LoadContext.LoadAssembly(
                m_Settings.CoreAssemblyPath.Raw());
            if (m_CoreAssembly->GetLoadStatus()
                != Coral::AssemblyLoadStatus::Success)
            {
                VtCoreError("CoralBackend: can't load `{}`",
                            m_Settings.CoreAssemblyPath);
                m_HostInstance.UnloadAssemblyLoadContext(m_LoadContext);
                m_LoadContext  = {};
                m_CoreAssembly = nullptr;
                return false;
            }

            m_AppAssembly = nullptr;
            if (stdfs::exists(stdfs::path(m_Settings.AppAssemblyPath.Raw())))
            {
                auto& app = m_LoadContext.LoadAssembly(
                    m_Settings.AppAssemblyPath.Raw());
                if (app.GetLoadStatus() == Coral::AssemblyLoadStatus::Success)
                    m_AppAssembly = &app;
                else
                    VtCoreErrorTag("Script",
                                   "Can't load the script assembly `{}`",
                                   m_Settings.AppAssemblyPath);
            }
            else
                VtCoreWarnTag("Script",
                              "No script assembly at `{}` (not built yet?)",
                              m_Settings.AppAssemblyPath);

            for (const auto& fn : Reflection::Functions())
            {
                if (!fn.NativeThunk) continue;
                std::string field = fn.Name.Raw();
                std::ranges::replace(field, '.', '_');

                m_CoreAssembly->AddInternalCall("Vortex.Native", field,
                                                fn.NativeThunk);
            }
            m_CoreAssembly->UploadInternalCalls();

            m_ClassesBuilt = false;
            ++m_Generation;
            return m_IsLoaded = true;
        }

        void CoralScriptBackend::Unload()
        {
            if (!m_IsLoaded) return;

            // Their GC handles would keep the load context alive.
            for (auto& entry : m_Instances)
                entry.Value->ManagedObject().Destroy();
            m_Instances.Clear();
            m_Classes.Clear();
            m_ClassesBuilt = false;

            m_HostInstance.UnloadAssemblyLoadContext(m_LoadContext);
            Coral::GC::Collect();
            Coral::GC::WaitForPendingFinalizers();

            m_LoadContext  = {};
            m_CoreAssembly = nullptr;
            m_AppAssembly  = nullptr;
            ++m_Generation;
            m_IsLoaded = false;
        }

        const Vector<ScriptClassInfo>& CoralScriptBackend::Classes() const
        {
            if (!m_ClassesBuilt) BuildClasses();
            return m_Classes;
        }

        ScriptHandle CoralScriptBackend::Create(StringView className, Scene&,
                                                Entity     entity)
        {
            if (!m_IsLoaded || !m_AppAssembly) return 0;

            auto& actorType  = m_CoreAssembly->GetLocalType("Vortex.Actor");
            auto& scriptType = m_AppAssembly->GetLocalType(className.Raw());
            if (!scriptType)
            {
                VtCoreError(
                    "CoralBackend: no class `{}` in the script assembly",
                    className);
                return 0;
            }
            if (!scriptType.IsSubclassOf(actorType))
            {
                VtCoreError(
                    "CoralBackend: `{}` doesn't derive from Vortex.Actor",
                    className);
                return 0;
            }

            auto instance
                = CreateScope<ScriptInstance>(scriptType, u64(entity));
            if (!instance->ManagedObject().IsValid())
                return 0; // constructor threw
            instance->Class     = FindClass(className);

            ScriptHandle handle = ++m_NextHandle;
            m_Instances[handle] = Move(instance);
            return handle;
        }

        void CoralScriptBackend::Destroy(ScriptHandle handle)
        {
            auto it = m_Instances.Find(handle);
            if (it == m_Instances.end()) return;

            it->Value->ManagedObject().Destroy();
            m_Instances.Erase(it);
        }

        void CoralScriptBackend::Dispatch(ScriptHandle           handle,
                                          ScriptEvent            event,
                                          const ScriptEventArgs& args)
        {
            auto it = m_Instances.Find(handle);
            if (it == m_Instances.end()) return;

            ScriptInstance& instance = *it->Value;
            if (instance.Class && !instance.Class->Handles(event)) return;

            switch (event)
            {
                case ScriptEvent::eCreate: instance.InvokeOnCreate(); break;
                case ScriptEvent::eStart: instance.InvokeOnStart(); break;
                case ScriptEvent::eUpdate:
                    instance.InvokeOnUpdate(args.DeltaTime);
                    break;
                case ScriptEvent::eDestroy: instance.InvokeOnDestroy(); break;

                default: break;
            }
        }

        bool CoralScriptBackend::Field(ScriptHandle     handle,
                                       const FieldInfo& field,
                                       ScriptValue&     out) const
        {
            auto it = m_Instances.Find(handle);
            if (it == m_Instances.end() || !it->Value) return false;
            return ReadField(it->Value->ManagedObject(), field, out);
        }

        bool CoralScriptBackend::SetField(ScriptHandle       handle,
                                          const FieldInfo&   field,
                                          const ScriptValue& value)
        {
            auto it = m_Instances.Find(handle);
            if (it == m_Instances.end() || !it->Value) return false;
            return WriteField(it->Value->ManagedObject(), field, value);
        }

        u32
        CoralScriptBackend::RegisterManagedEnum(const String& fullName) const
        {
            auto& helper
                = m_CoreAssembly->GetLocalType("Vortex.EnumReflection");
            if (!helper) return 0;

            Coral::String name = Coral::String::New(
                std::string_view(fullName.Raw(), fullName.Size()));
            Coral::String described
                = helper.InvokeStaticMethod<Coral::String>("Describe", name);
            Coral::String::Free(name);
            if (!described.Data()) return 0;
            String text = TakeString(described);
            if (text.Size() == 0) return 0;

            StringView view = text.View();
            usize      pos  = 0;
            EnumInfo   info;
            info.Name   = fullName;
            info.ID     = StructIdFromName(fullName.Raw());
            info.Size   = static_cast<u8>(ToNumber<i64>(NextPiece(view, pos)));
            info.Flags  = NextPiece(view, pos) == StringView("1");
            info.Signed = NextPiece(view, pos) == StringView("1");
            while (pos <= view.Size())
            {
                StringView entry = NextPiece(view, pos);
                usize      eq    = 0;
                while (eq < entry.Size() && entry[eq] != '=') ++eq;
                if (eq == entry.Size()) continue;
                info.Entries.PushBack({String(entry.Substr(0, eq)),
                                       ToNumber<i64>(entry.Substr(eq + 1))});
            }

            const u32 id = info.ID;
            Reflection::RegisterEnumInfo(Move(info));
            return id;
        }

        u32 CoralScriptBackend::HandledEvents(const String& fullName) const
        {
            auto& helper
                = m_CoreAssembly->GetLocalType("Vortex.ScriptReflection");
            // An older Vortex-ScriptCore without the helper: send everything,
            // as before HandledEvents existed.
            if (!helper) return ~0u;

            Coral::String name = Coral::String::New(
                std::string_view(fullName.Raw(), fullName.Size()));
            u32 mask = helper.InvokeStaticMethod<u32>("HandledEvents", name);
            Coral::String::Free(name);
            return mask;
        }

        void CoralScriptBackend::BuildClasses() const
        {
            if (!m_IsRuntimeInitialized || !m_IsLoaded) return;
            m_Classes.Clear();
            // Built (empty) even without a game assembly, so it isn't retried
            // on every call.
            m_ClassesBuilt = true;
            if (!m_AppAssembly) return;

            auto& actorType = m_CoreAssembly->GetLocalType("Vortex.Actor");
            if (!actorType) return;
            // Fields every actor has (its ID) aren't the script's own.
            Vector<String> actorFields;
            for (auto& field : actorType.GetFields())
                actorFields.PushBack(TakeString(field.GetName()));

            for (const Coral::Type& type : m_AppAssembly->GetLocalTypes())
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
                if (auto& base = const_cast<Coral::Type&>(type).GetBaseType();
                    base)
                    info.BaseName = TakeString(base.GetFullName());
                info.HandledEvents         = HandledEvents(info.FullName);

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
                    entry.TypeName = TakeString(field.GetType().GetFullName());
                    entry.Kind     = KindOfTypeName(entry.TypeName);
                    if (entry.Kind == ValueKind::eNone
                        && IsManagedEnum(field.GetType()))
                    {
                        entry.Struct = RegisterManagedEnum(entry.TypeName);
                        if (entry.Struct != 0) entry.Kind = ValueKind::eEnum;
                    }
                    if (!ReadField(probe, entry, entry.Default))
                        entry.Default = DefaultValue(entry.Kind, entry.Struct);
                    info.Fields.PushBack(Move(entry));
                }
                if (probe.IsValid()) probe.Destroy();
                m_Classes.PushBack(Move(info));
            }
            Prism::Sort(m_Classes.begin(), m_Classes.end(),
                        [](const ScriptClassInfo& a, const ScriptClassInfo& b)
                        { return a.FullName.Compare(b.FullName) < 0; });
        }
    } // namespace

    Scope<ScriptBackend>
    CreateCoralScriptBackend(const CoralBackendSettings& settings)
    { return CreateScope<CoralScriptBackend>(settings); }
} // namespace Vortex
