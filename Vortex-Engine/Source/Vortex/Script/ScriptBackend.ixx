/*
 * Created by v1tr10l7 on 11.12.2026.
 * Copyright (c) 2024-2026, Szymon Zemke <v1tr10l7@proton.me>
 *
 * SPDX-License-Identifier: MIT
 */
module;

#include <Vortex/Core/Types.hpp>
#include <Vortex/Script/Export.hpp>
#include <Vortex/Scene/Actor.hpp>
#include <Vortex/Scene/Scene.hpp>

export module Vortex.Script.ScriptBackend;

import Prism.Containers.UnorderedMap;
import Vortex.Reflection.Reflection;
import Vortex.Reflection.ScriptClass;

export extern "C++"
{
    namespace Vortex
    {
        /// Opaque id of one script instance, issued by the backend that
        /// created it and meaningful only to that backend. 0 is never a
        /// valid handle: Create() returns it on failure.
        using ScriptHandle = u64;
        /// A script instance's field values by field name, as Snapshot()
        /// captures them and Restore() puts them back.
        using ScriptSnapshot = UnorderedMap<String, ScriptValue>;

        /// One scripting language or runtime (C#, native C++, blueprints).
        ///
        /// A backend owns its runtime, the classes it found, and every
        /// instance it created. The engine talks to it only through this
        /// interface: ScriptSceneSystem creates instances, sends them events
        /// and destroys them; the Inspector reads and writes their fields.
        /// Backends are owned by ScriptBackendRegistry, which keeps them
        /// alive from registration until Unregister() or Clear().
        ///
        /// Handles are valid from Create() until Destroy() or Unload(),
        /// whichever comes first.
        class VT_SCRIPT_API ScriptBackend
        {
            public:
                virtual ~ScriptBackend() = default;

                /// The backend's id, e.g. "csharp". ScriptComponent::Backend
                /// names it, and ScriptBackendRegistry::Find() looks it up.
                /// Must be unique among the registered backends and must not
                /// change for the backend's lifetime.
                virtual StringView Name() const = 0;

                virtual StringView ModulePath() const { return ""; }
                virtual void       SetModulePath(StringView path)
                { IgnoreUnused(path); }

                virtual bool Initialize() = 0;
                virtual void Shutdown() = 0;

                /// Starts the runtime and loads the scripts, so that Classes()
                /// describes them and Create() can make instances.
                /// Called by ScriptBackendRegistry::LoadAll(), never while a
                /// scene is playing. Must bump Generation() when it succeeds.
                /// @return false if nothing usable was loaded. The backend
                ///         stays registered, and IsLoaded() returns false.
                virtual bool Load() = 0;

                /// Releases everything Load() acquired: every live instance
                /// (their handles become invalid), the class list, and the
                /// loaded scripts. Must be safe to call when not loaded.
                /// Never called while a scene is playing.
                virtual void Unload() = 0;

                /// Whether Load() succeeded and Unload() hasn't been called
                /// since. Create() fails while this is false.
                virtual bool IsLoaded() const = 0;

                /// A counter bumped every time the loaded scripts change
                /// (load, unload, reload). Anything cached from Classes() or
                /// FindClass(), such as an editor's field list, is stale once
                /// this differs from the value seen when it was cached.
                virtual u64 Generation() const = 0;

                /// Every class this backend can instantiate, with its fields,
                /// methods and handled events. Empty while not loaded.
                /// The returned reference, and pointers into it, are valid
                /// until Generation() changes.
                virtual const Vector<ScriptClassInfo>& Classes() const = 0;

                /// Looks up a class in Classes() by its full name
                /// (e.g. "Sandbox.Player").
                /// @return nullptr if there is no such class. Otherwise the
                ///         pointer is valid until Generation() changes.
                const ScriptClassInfo* FindClass(StringView fullName) const;

                /// Makes a new instance of @p className attached to @p entity
                /// in @p scene. Only constructs it, with the class's default
                /// field values: no events are sent, not even eCreate. The
                /// caller applies saved field values with SetField(), then
                /// sends eCreate and eStart through Dispatch().
                /// @return the new instance's handle, or 0 if the backend
                ///         isn't loaded or the class doesn't exist or failed
                ///         to construct.
                virtual ScriptHandle Create(StringView className, Scene& scene, Entity entity) = 0;

                /// Frees the instance. It doesn't send eDestroy (the caller
                /// sends it first). The handle is invalid afterwards. Unknown
                /// or already destroyed handles are ignored.
                virtual void Destroy(ScriptHandle handle) = 0;

                /// Runs the instance's handler for @p event (OnUpdate,
                /// OnCollision, ...), passing whatever of @p args the event
                /// uses: DeltaTime for the update events, Other for collision
                /// and trigger events. Does nothing if the class doesn't
                /// handle the event or the handle is unknown. A script error
                /// inside the handler is reported by the backend and doesn't
                /// propagate to the caller.
                virtual void Dispatch(ScriptHandle handle, ScriptEvent event, const ScriptEventArgs& args) = 0;

                /// Reads the live value of @p field from the instance.
                /// @p field must come from the instance's own class in
                /// Classes() for the current Generation().
                /// @param[out] out the value, of kind field.Kind. Left
                ///                 unchanged on failure.
                /// @return false if the handle is unknown or the value can't
                ///         be read.
                virtual bool Field(ScriptHandle, const FieldInfo&, ScriptValue& out) const = 0;

                /// Writes @p value into @p field of the instance. Only stores
                /// the value: it doesn't send events or run setters' side
                /// effects beyond what the language does on assignment.
                /// @return false if the handle is unknown, or if
                ///         KindOf(value) isn't field.Kind (nothing is written
                ///         then).
                virtual bool SetField(ScriptHandle, const FieldInfo&, const ScriptValue& value) = 0;

                /// Captures every non-transient field of the instance by
                /// name, so the values can survive a reload (see Restore()).
                /// The default implementation reads each field of
                /// FindClass(@p className) with Field(). A backend overrides
                /// it only if it has a faster or more complete way, e.g. one
                /// that also keeps private state.
                /// @return an empty snapshot if the class is unknown.
                virtual ScriptSnapshot Snapshot(ScriptHandle, StringView className) const;

                /// Writes the values of a Snapshot() back into an instance,
                /// usually a new one made after a reload. Fields are matched
                /// by current name or a [FormerlySerializedAs] one. Skipped:
                ///   - values whose field no longer exists;
                ///   - transient fields;
                ///   - fields whose kind changed (those keep the class's
                ///     default).
                /// The default implementation uses SetField().
                virtual void           Restore(ScriptHandle, StringView className, const ScriptSnapshot&);

                /// Reloads the scripts, e.g. after they were rebuilt. Every
                /// live handle is invalid afterwards, and Generation()
                /// changes. The caller snapshots the instances it wants to
                /// keep first, and restores them into new instances
                /// afterwards. The default is Unload() then Load(). A backend
                /// overrides it when its runtime can't simply be stopped and
                /// started again: .NET, for example, keeps the runtime and
                /// only swaps the scripts.
                /// @return Load()'s result.
                virtual bool           Reload() { Unload(); return Load(); }
        };
    };
}
