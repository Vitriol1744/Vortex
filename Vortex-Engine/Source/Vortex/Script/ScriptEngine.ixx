/*
 * Created by v1tr10l7 on 24.05.2026.
 * Copyright (c) 2024-2026, Szymon Zemke <v1tr10l7@proton.me>
 *
 * SPDX-License-Identifier: MIT
 */
module;

#include <Vortex/Core/Types.hpp>
#include <Vortex/Script/Export.hpp>

export module Vortex.Script.ScriptEngine;

// MainViewport()/SetMainViewport() take ScriptViewportInfo.
export import Vortex.Script.API.Host;

export namespace Vortex
{
    namespace ScriptEngine
    {
        /// Registers the script API bindings and the backends, then loads
        /// them.
        void VT_SCRIPT_API Initialize();
        /// Unloads and destroys every backend. Call after every scene has
        /// stopped playing.
        void VT_SCRIPT_API Shutdown();

        /// Reloads every backend's scripts. False if any failed, or if a
        /// scene is playing (nothing is reloaded then).
        bool VT_SCRIPT_API ReloadAssembly();

        /// Changes on every (re)load, so callers can drop cached data.
        u64 VT_SCRIPT_API  Generation();

        /// Sets the viewport scripts see as Vortex.Viewport.Main. The editor
        /// sets it from its game view every frame; without a call (or after
        /// ResetMainViewport) it is the whole main window.
        void VT_SCRIPT_API SetMainViewport(const ScriptViewportInfo& viewport);
        void VT_SCRIPT_API ResetMainViewport();
        /// The viewport scripts currently see.
        ScriptViewportInfo VT_SCRIPT_API MainViewport();
    } // namespace ScriptEngine
} // namespace Vortex
