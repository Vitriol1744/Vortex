/*
 * Created by v1tr10l7 on 19.12.2026.
 * Copyright (c) 2024-2026, Szymon Zemke <v1tr10l7@proton.me>
 *
 * SPDX-License-Identifier: MIT
 */
module;

#include <Vortex/Scene/Actor.hpp>
#include <Vortex/Script/API/Export.hpp>

export module Vortex.Script.API.Components.ComponentRegistry;

import Prism.String.StringView;

export namespace Vortex::ScriptAPI
{
    struct ComponentInfo
    {
        StringView Name;
        bool (*Has)(Actor&);
        void (*Add)(Actor&);
        void (*Remove)(Actor&);
    };

    VT_SCRIPT_API_API u32 RegisterComponent(ComponentInfo info);
    VT_SCRIPT_API_API const ComponentInfo* FindComponent(u32 id);
    VT_SCRIPT_API_API u32 FindComponentID(StringView name);

    template <typename T>
    u32 RegisterComponent(StringView name)
    {
        return RegisterComponent({
            name, 
            [](Actor& a) { return a.HasComponent<T>(); },
            [](Actor& a) { if (!a.HasComponent<T>()) a.AddComponent<T>(); },
            [](Actor& a) { a.RemoveComponent<T>(); },
        });
    }
};
