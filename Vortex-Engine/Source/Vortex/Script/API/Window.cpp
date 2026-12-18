/*
 * Created by v1tr10l7 on 18.12.2026.
 * Copyright (c) 2024-2026, Szymon Zemke <v1tr10l7@proton.me>
 *
 * SPDX-License-Identifier: MIT
 */
#include <Vortex/Renderer/RenderTargetWindow.hpp>
#include <Vortex/Script/API/Export.hpp>
#include <Vortex/Script/Glue/ICall.hpp>

import Vortex.Reflection.Reflection;
import Vortex.Script.API.Host;

namespace Vortex::ScriptAPI
{
    namespace 
    {
        // Scripts get an id, never the window's address: a made-up number
        // is rejected instead of dereferenced
        constexpr u64 kMainWindow = 1;

        RenderTargetWindow* Find(u64 handle)
        {
            return handle == kMainWindow ? MainWindow() : nullptr;
        }
        u32 ClampSize(i32 size) { return static_cast<u32>(size > 0 ? size : 0); }

        u64 GetMain()
        {
            return MainWindow() ? kMainWindow : 0;
        }
        u32 GetWidth(u64 handle)
        {
            auto* window = Find(handle);
            VtICallValidate(window, 0u, "unknown window handle {}", handle);
            return ClampSize(window->Width());
        }
        u32 GetHeight(u64 handle)
        {
            auto* window = Find(handle);
            VtICallValidate(window, 0u, "unknown window handle {}", handle);
            return ClampSize(window->Height());
        }
    }

    void VT_SCRIPT_API_API RegisterWindow()
    {
        Reflection::Register<&GetMain>("Window.GetMain", {}, true);
        Reflection::Register<&GetWidth>("Window.GetWidth", {"handle"}, true);
        Reflection::Register<&GetHeight>("Window.GetHeight", {"handle"}, true);
    }
};
