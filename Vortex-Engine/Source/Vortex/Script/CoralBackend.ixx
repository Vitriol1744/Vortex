/*
 * Created by v1tr10l7 on 13.12.2026.
 * Copyright (c) 2024-2026, Szymon Zemke <v1tr10l7@proton.me>
 *
 * SPDX-License-Identifier: MIT
 */
module;

#include <filesystem>
#include <memory>

#include <Coral/HostInstance.hpp>

#include <Vortex/Core/Core.hpp>
#include <Vortex/Scene/Actor.hpp>
#include <Vortex/Scene/Scene.hpp>
#include <Vortex/Script/Export.hpp>
#include <Vortex/Script/ScriptInstance.hpp>

export module Vortex.Script.CoralBackend;

import Prism.Containers.Span;
import Prism.Containers.UnorderedMap;
import Prism.String.StringView;
import Vortex.Reflection.FieldStorage;
import Vortex.Reflection.Reflection;
import Vortex.Reflection.ScriptClass;
import Vortex.Script.ScriptBackend;

export extern "C++"
{
    namespace Vortex
    {
        /// Copies a string the managed side handed over, and frees it.
        String                  TakeString(Coral::String managed)
        {
            std::string text = managed;
            Coral::String::Free(managed);
            return String(text.c_str());
        }
        class ManagedFieldStorage final : public FieldStorage 
        {
            public: 
                explicit ManagedFieldStorage(const Coral::ManagedObject& object)
                    : m_Object(object) {}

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
                    Coral::String managed = Coral::String::New(std::string_view(text.Raw(), text.Size()));
                    m_Object.SetFieldValueRaw(Name(field), &managed);
                    Coral::String::Free(managed);
                    return true;
                }

                usize BoolSize() const override { return 4; }

            private:
                static std::string_view Name(const FieldInfo& field)
                {
                    return {field.Name.Raw(), field.Name.Size()};
                }

                const Coral::ManagedObject& m_Object;
        };

        bool ReadField(const Coral::ManagedObject& object, const FieldInfo& field, ScriptValue& out)
        {
            if (!object.IsValid()) return false;
            ManagedFieldStorage storage(object);
            return Reflection::ReadValue(storage, field, out);
        }
        bool WriteField(const Coral::ManagedObject& object, const FieldInfo& field, const ScriptValue& value)
        {
            if (!object.IsValid()) return false;
            ManagedFieldStorage storage(object);
            return Reflection::WriteValue(storage, field, value);
        }

        /// The C# backend: runs scripts written in C# on .NET, through
        /// Coral.
        ///
        /// Scripts come in two assemblies: Vortex-ScriptCore.dll (the
        /// engine's C# API: Actor, the components, InternalCalls) and the
        /// game's own assembly. Both are loaded into one load context, so
        /// they can be unloaded together for hot reload. Script classes are
        /// the game assembly's subclasses of Vortex.Actor.
        class VT_SCRIPT_API CoralScriptBackend : public ScriptBackend
        {
            public:
                /// "csharp".
                virtual StringView Name() const override
                {
                    return "csharp"_sv;
                }

                virtual bool Initialize() override;
                virtual void Shutdown() override;

                /// Loads the assemblies into the load context and makes the
                /// C# API callable. In order:
                ///   1. loads Vortex-ScriptCore;
                ///   2. registers the engine's internal calls on it and
                ///      uploads them (before any script code runs);
                ///   3. registers the component types;
                ///   4. loads the game assembly, if it has been built.
                /// Bumps Generation(), so Classes() is rebuilt on next use.
                /// Doesn't start .NET: the host instance must already be
                /// initialized.
                /// @return false if Vortex-ScriptCore can't be loaded. A
                ///         missing or broken game assembly isn't a failure:
                ///         the backend loads with no classes.
                virtual bool Load() override;

                /// Frees every instance (releasing its GC handle), clears the
                /// class list, then unloads the load context and runs the GC
                /// until .NET has actually freed the assemblies. Keeps .NET
                /// itself running, because it can't be restarted in the same
                /// process. Bumps Generation().
                virtual void Unload() override;

                /// True after Load() succeeded, even if no game assembly was
                /// found.
                virtual bool IsLoaded() const override
                {
                    return m_IsLoaded;
                }
                /// Bumped by every Load() and Unload().
                virtual u64 Generation() const override
                {
                    return m_Generation;
                }

                /// The game assembly's script classes, built from .NET
                /// reflection the first time it's asked for after each load.
                /// Classes are the game assembly's Vortex.Actor subclasses,
                /// sorted by full name. Fields are their public fields,
                /// except those every Actor has, with defaults read from a
                /// temporary instance whose OnCreate isn't called. Each entry
                /// has Backend = "csharp".
                /// Empty when no game assembly is loaded.
                virtual const Vector<ScriptClassInfo>& Classes() const override;

                /// Constructs the C# object through its Actor constructor,
                /// which takes the entity's id, so the script can reach its
                /// actor. Keeps it alive with a GC handle, stores it under a
                /// new handle, and returns that handle.
                /// @return 0 if the class isn't in the game assembly, or
                ///         isn't a Vortex.Actor subclass.
                virtual ScriptHandle Create(StringView className, Scene& scene, Entity entity) override;

                /// Releases the instance's GC handle and forgets it. .NET
                /// frees the object at its next collection, unless other
                /// scripts still reference it.
                virtual void Destroy(ScriptHandle handle) override;

                /// Calls the C# method matching @p event (OnCreate, OnUpdate
                /// with DeltaTime, OnCollision with Other, ...) on the
                /// instance. Should skip classes whose ScriptClassInfo says
                /// they don't handle the event, so that no interop call is
                /// made for nothing. A C# exception is reported through the exception callback
                /// and stops only that call.
                virtual void Dispatch(ScriptHandle handle, ScriptEvent event, const ScriptEventArgs& args) override;

                /// Reads the C# field by name. Bools are converted from the
                /// 32-bit value .NET marshals them as; strings are copied out
                /// of managed memory.
                virtual bool Field(ScriptHandle, const FieldInfo&, ScriptValue& out) const override;

                /// Writes the C# field by name, converting the same way as
                /// Field(). Doesn't call any C# code besides the assignment.
                virtual bool SetField(ScriptHandle, const FieldInfo&, const ScriptValue& value) override;


                //FIXME(v1tr10l7): public temporarily
            public:
                bool m_IsRuntimeInitialized = false;
                bool m_IsLoaded = false;
                u64 m_Generation = 0;

                // The .NET runtime, start once, stop once
                // it holds:
                // - the hostfxr library handle and a few function pointers from it;
                // - the path to Coral.Managed.dll
                // - a table of function pointers into Coral's c# side, used for load context, assembly, type, method and field operations
                //FIXME(v1tr10l7): should be made static
                Coral::HostInstance m_HostInstance;
                // The container of loaded assemblies that can be unloaded as a group,
                // in .NET you can't unload a single DLL, only a whole ALC
                //FIXME(v1tr10l7): split into 2 load contexts one for app and one for core
                Coral::AssemblyLoadContext m_LoadContext;
                // Vortex-ScriptCore.dll: the engine's C# API, which receives the internal calls
                Coral::ManagedAssembly* m_CoreAssembly;
                // The game's scripts; nullptr until they are built
                Coral::ManagedAssembly* m_AppAssembly;

                Vector<ScriptClassInfo> m_Classes;
                bool m_ClassesBuilt = false;

                Atomic<u64> m_NextHandle = 0;
                UnorderedMap<u64, ::Ref<ScriptInstance>> m_Instances;
                
                void BuildClasses();
        };
    };
};
