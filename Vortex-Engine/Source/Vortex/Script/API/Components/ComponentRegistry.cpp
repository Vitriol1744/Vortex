/*
 * Created by v1tr10l7 on 19.12.2026.
 * Copyright (c) 2024-2026, Szymon Zemke <v1tr10l7@proton.me>
 *
 * SPDX-License-Identifier: MIT
 */
module;

#include <Vortex/Core/Types.hpp>
#include <Vortex/Scene/Actor.hpp>
#include <Vortex/Script/API/Export.hpp>


module Vortex.Script.API.Components.ComponentRegistry;

import Prism.Containers.Vector;

namespace Vortex::ScriptAPI
{
    static Vector<ComponentInfo> s_Components;

    u32 RegisterComponent(ComponentInfo info)
    {
        if (u32 existing = FindComponentID(info.Name)) return existing;
        s_Components.PushBack(info);
        return static_cast<u32>(s_Components.Size());
    }

    const ComponentInfo* FindComponent(u32 id)
    {
        if (id == 0 || id > s_Components.Size()) return nullptr;
        return &s_Components[id - 1];
    }
    u32 FindComponentID(StringView name)
    {
        for (usize i = 0; i < s_Components.Size(); ++i)
            if (s_Components[i].Name == name) return static_cast<u32>(i + 1);
        return 0;
    }
};

