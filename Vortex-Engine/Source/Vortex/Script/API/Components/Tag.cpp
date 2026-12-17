/*
 * Created by v1tr10l7 on 17.12.2026.
 * Copyright (c) 2024-2026, Szymon Zemke <v1tr10l7@proton.me>
 *
 * SPDX-License-Identifier: MIT
 */
#include <Vortex/Scene/Actor.hpp>
#include <Vortex/Scene/Components.hpp>
#include <Vortex/Script/API/Export.hpp>
#include <Vortex/Script/Glue/ICall.hpp>

import Vortex.Reflection.Reflection;

namespace Vortex::ScriptAPI
{
    namespace
    {
        String GetTag(ActorRef actor)
        {
            VtICallGetComponent(TagComponent, tag, actor.ID, String{});
            return tag.Name;
        }

        void SetTag(ActorRef actor, String name)
        {
            VtICallGetComponent(TagComponent, tag, actor.ID, );
            tag.Name = Move(name);
        }
    };

    void VT_SCRIPT_API_API RegisterTag()
    {
        Reflection::Register<&GetTag>("TagComponent.GetTag", {"actor"}, true);
        Reflection::Register<&SetTag>("TagComponent.SetTag", {"actor", "name"});
    }
};
