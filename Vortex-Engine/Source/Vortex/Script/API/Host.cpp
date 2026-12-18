/*
 * Created by v1tr10l7 on 18.12.2026.
 * Copyright (c) 2024-2026, Szymon Zemke <v1tr10l7@proton.me>
 *
 * SPDX-License-Identifier: MIT
 */
module;

#include <Vortex/Core/Types.hpp>
#include <Vortex/Renderer/RenderTargetWindow.hpp>
#include <Vortex/Script/API/Export.hpp>

module Vortex.Script.API.Host;

extern "C++" 
{
    namespace Vortex::ScriptAPI
    {
        namespace
        {
            RenderTargetWindow* s_MainWindow = nullptr;
            ScriptViewportInfo  s_MainViewport{};
            bool                s_HasMainViewport = false;

            u32 ClampSize(i32 size) { return static_cast<u32>(size > 0 ? size : 0); }
        };

        void SetMainWindow(RenderTargetWindow* window) { s_MainWindow = window; }
        RenderTargetWindow* MainWindow() { return s_MainWindow; }

        void SetMainViewport(const ScriptViewportInfo& viewport)
        {
            s_MainViewport    = viewport;
            s_HasMainViewport = true;
        }
        void ResetMainViewport() { s_HasMainViewport = false; }

        ScriptViewportInfo MainViewport()
        {
            if (s_HasMainViewport) return s_MainViewport;

            // No host override (a standalone game): the whole main window.
            ScriptViewportInfo viewport{};
            if (s_MainWindow) 
            {
                viewport.Width   = ClampSize(s_MainWindow->Width());
                viewport.Height  = ClampSize(s_MainWindow->Height());
                viewport.Focused = s_MainWindow->IsFocused();
                viewport.Hovered = viewport.Focused;
            }
            return viewport;
        }
    };
};
