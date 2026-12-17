/*
 * Created by v1tr10l7 on 17.12.2026.
 * Copyright (c) 2024-2026, Szymon Zemke <v1tr10l7@proton.me>
 *
 * SPDX-License-Identifier: MIT
 */
#include <Vortex/Scene/Actor.hpp>
#include <Vortex/Scene/Components.hpp>
#include <Vortex/Scene/Scene.hpp>
#include <Vortex/Script/API/Export.hpp>

import Prism.Core.Limits;
import Vortex.Reflection.Reflection;

namespace Vortex::ScriptAPI
{
    namespace 
    {
        
        ActorRef           FindActorByTag(String tag)
        {
            auto scene = Scene::Active();
            if (!scene || tag.Empty()) return {};

            auto& registry = scene->Registry();
            for (auto entity : registry.view<TagComponent>())
                if (registry.get<TagComponent>(entity).Name.View()
                    == tag.View())
                    return ActorRef{static_cast<u64>(entity)};

            return {};
        }

        bool IsActorValid(ActorRef actor)
        {
            if (!actor.IsValid()) return false;

            // Not VtICallGetActor: an invalid ID is an answer here, not
            // a script bug worth logging.
            auto scene = Scene::Active();
            if (!scene || actor.ID > Prism::NumericLimits<u32>::Max())
                return false;
            return scene->Registry().valid(
                static_cast<entt::entity>(actor.ID));
        }
    };

    void VT_SCRIPT_API_API RegisterScene()
    {
        Reflection::Register<&FindActorByTag>("Scene.FindActorByTag", {"tag"}, true);
        Reflection::Register<&IsActorValid>("Scene.IsActorValid", {"actor"}, true);
    }
};
