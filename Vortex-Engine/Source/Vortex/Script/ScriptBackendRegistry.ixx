/*
 * Created by v1tr10l7 on 14.12.2026.
 * Copyright (c) 2024-2026, Szymon Zemke <v1tr10l7@proton.me>
 *
 * SPDX-License-Identifier: MIT
 */
module;

#include <Vortex/Core/Types.hpp>
#include <Vortex/Script/Export.hpp>

export module Vortex.Script.ScriptBackendRegistry;

import Prism.Containers.Span;
import Prism.Memory.Scope;
import Prism.String.StringView;
// Callers of Find()/All() use the interface, so they get it with this module.
export import Vortex.Script.ScriptBackend;

/*
 * The script backends the engine knows (C#, later native C++ and
 * blueprints), owned here and found by ScriptBackend::Name(). Main thread
 * only. Storage lives in ScriptBackendRegistry.cpp, so every library sees
 * the same registry.
 *
 * Backends own the instances that playing scenes hold handles to, so
 * anything that destroys or unloads a backend (Unregister, UnloadAll, Clear,
 * replacing one in Register) refuses, logging an error, while a scene plays.
 */
export extern "C++"
{
    namespace Vortex
    {
        namespace ScriptBackendRegistry
        {
            /// Takes ownership. A backend with the same Name() is unloaded and
            /// replaced. Null on failure (no backend, empty name, or a
            /// replacement while a scene plays).
            VT_SCRIPT_API ScriptBackend* Register(Scope<ScriptBackend> backend);
            /// Unloads and destroys it. False if absent or a scene plays.
            VT_SCRIPT_API bool           Unregister(StringView name);
            /// Unloads and destroys every backend, last registered first.
            VT_SCRIPT_API void           Clear();

            /// Null if no backend has that name.
            VT_SCRIPT_API ScriptBackend* Find(StringView name);
            /// In registration order.
            VT_SCRIPT_API Span<const Scope<ScriptBackend>> All();

            /// Loads every backend that isn't loaded yet. False if any
            /// failed; the others stay loaded.
            VT_SCRIPT_API bool LoadAll();
            /// Unloads every loaded backend, last registered first.
            VT_SCRIPT_API void UnloadAll();
            /// Reloads every backend, false if any failed.
            /// or if a scene is playing
            VT_SCRIPT_API bool                             ReloadAll();

            /// Changes whenever a backend is added, removed or (re)loaded,
            /// so the editor can cache class lists against it.
            VT_SCRIPT_API u64  Generation();
        } // namespace ScriptBackendRegistry
    } // namespace Vortex
}
