/*
 * Created by v1tr10l7 on 18.12.2026.
 * Copyright (c) 2024-2026, Szymon Zemke <v1tr10l7@proton.me>
 *
 * SPDX-License-Identifier: MIT
 */
#include <Vortex/Core/Math/Vector.hpp>
#include <Vortex/Script/API/Export.hpp>
#include <Vortex/Script/Glue/ICall.hpp>

import Vortex.Reflection.Reflection;
import Vortex.Script.API.Host;

namespace Vortex::ScriptAPI
{
    namespace 
    {
        // Mirrors `Vortex.ViewportData` in Vortex-ScriptCore
        // (Renderer/Viewport.cs) field for field
        struct ViewportData
        {
            Math::Vec2 Position{0.0f};
            u32 Width = 0;
            u32 Height = 0;
            u32 IsHovered = 0;
            u32 IsFocused = 0;

            static constexpr const char* ReflectionName = "ViewportData";
        };
        static_assert(sizeof(ViewportData) == 24, "must match the layout of Vortex.ViewportData");


        /// Only one viewport so far; an id rather than an address, like windows.
        constexpr u64 kMainViewport = 1;

        u64 GetMain() { return kMainViewport; }

        ViewportData GetData(u64 handle)
        {
            VtICallValidate(handle == kMainViewport, ViewportData{},
                "unknown viewport handle {}", handle);

            ScriptViewportInfo viewport = MainViewport();
            ViewportData       data;
            data.Position  = {viewport.X, viewport.Y};
            data.Width     = viewport.Width;
            data.Height    = viewport.Height;
            data.IsHovered = viewport.Hovered ? 1u : 0u;
            data.IsFocused = viewport.Focused ? 1u : 0u;
            return data;
        }
    };

    void VT_SCRIPT_API_API RegisterViewport()
    {
        Reflection::RegisterStruct<ViewportData>({
            Reflection::Field(&ViewportData::Position, "Position"),
            Reflection::Field(&ViewportData::Width, "Width"),
            Reflection::Field(&ViewportData::Height, "Height"),
            Reflection::Field(&ViewportData::IsHovered, "IsHovered"),
            Reflection::Field(&ViewportData::IsFocused, "IsFocused"),
        });

        Reflection::Register<&GetMain>("Viewport.GetMain", {}, true);
        Reflection::Register<&GetData>("Viewport.GetData", {"viewport"}, true);
    }
};
