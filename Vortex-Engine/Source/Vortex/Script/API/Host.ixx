/*
 * Created by v1tr10l7 on 18.12.2026.
 * Copyright (c) 2024-2026, Szymon Zemke <v1tr10l7@proton.me>
 *
 * SPDX-License-Identifier: MIT
 */
module;

#include <Vortex/Core/Types.hpp>
#include <Vortex/Script/API/Export.hpp>

export module Vortex.Script.API.Host;

/*
 * What the script API needs from whoever hosts the engine (Application,
 * Nexus), handed in rather than reached for: ScriptApi sits below
 * Vortex-Engine and Vortex-Script and can't depend on either.
 */
export extern "C++"
{
    namespace Vortex
    {
        class RenderTargetWindow;

        /// The area the game is shown in, as scripts see it (Vortex.Viewport.Main).
        /// Position is in pixels relative to the main window's client area, the
        /// space mouse positions are reported in.
        struct ScriptViewportInfo
        {
            f32  X       = 0.0f;
            f32  Y       = 0.0f;
            u32  Width   = 0;
            u32  Height  = 0;
            bool Hovered = false;
            bool Focused = false;
        };

        namespace ScriptAPI
        {
            /// Set by Application once the main window exists; nullptr before
            /// it's destroyed. Not owned.
            VT_SCRIPT_API_API void                SetMainWindow(RenderTargetWindow* window);
            VT_SCRIPT_API_API RenderTargetWindow* MainWindow();

            /// Set by an editor that shows the game in a panel; until then (or
            /// after ResetMainViewport) it is the whole main window.
            VT_SCRIPT_API_API void               SetMainViewport(const ScriptViewportInfo& viewport); 

            VT_SCRIPT_API_API void               ResetMainViewport();
            /// The viewport scripts currently see.
            VT_SCRIPT_API_API ScriptViewportInfo MainViewport();

            /// Samples keys and buttons for Input.IsKeyDown/Released and
            /// friends: call once per frame, before scripts update.
            VT_SCRIPT_API_API void UpdateInputState();
            /// Takes the current state as both this frame and the last, so
            /// keys held when play starts don't read as just pressed.
            VT_SCRIPT_API_API void ResetInputState();
        };
    };
};
