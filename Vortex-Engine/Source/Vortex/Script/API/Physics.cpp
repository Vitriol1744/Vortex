/*
 * Created by v1tr10l7 on 23.12.2026.
 * Copyright (c) 2024-2026, Szymon Zemke <v1tr10l7@proton.me>
 *
 * SPDX-License-Identifier: MIT
 */
#include <Vortex/Core/Math/Vector.hpp>
#include <Vortex/Scene/Scene.hpp>
#include <Vortex/Script/API/Export.hpp>
#include <Vortex/Script/Glue/ICall.hpp>

import Vortex.Physics;
import Vortex.Reflection.Reflection;

namespace Vortex::ScriptAPI
{
    namespace
    {
        /// Mirrors Vortex.RaycastHit (sequential layout, 40 bytes).
        struct ScriptRaycastHit
        {
            ActorRef   Actor{};
            Math::Vec3 Position{0.0f};
            Math::Vec3 Normal{0.0f};
            f32        Distance = 0.0f;

            static constexpr const char* ReflectionName = "RaycastHit";
        };
        static_assert(sizeof(ScriptRaycastHit) == 40,
                      "must match the layout of Vortex.RaycastHit");

        /// Mirrors Vortex.RaycastResult: the hit, and whether there was one.
        struct ScriptRaycastResult
        {
            ScriptRaycastHit Hit{};
            u32              Found = 0; // Coral Bool32

            static constexpr const char* ReflectionName = "RaycastResult";
        };
        static_assert(sizeof(ScriptRaycastResult) == 48,
                      "must match the layout of Vortex.RaycastResult");

        /// The closest hit within maxDistance, skipping `ignore` (pass the
        /// caster so it doesn't hit itself).
        ScriptRaycastResult Raycast(Math::Vec3 origin, Math::Vec3 direction,
                                    f32 maxDistance, ActorRef ignore)
        {
            ScriptRaycastResult result{};
            VtICallGetScene(scene, result);
            // A scene without physics (no physics engine) hits nothing.
            if (!scene->Physics()) return result;

            const f32  from[3] = {origin.x, origin.y, origin.z};
            const f32  dir[3]  = {direction.x, direction.y, direction.z};
            RaycastHit hit{};
            // entt ids are 32-bit: an invalid ActorRef becomes entt::null.
            if (!scene->Physics()->Raycast(from, dir, maxDistance, hit,
                                           static_cast<u32>(ignore.ID)))
                return result;

            result.Found        = 1;
            result.Hit.Actor    = ActorRef{hit.Entity};
            result.Hit.Position = {hit.Position[0], hit.Position[1], hit.Position[2]};
            result.Hit.Normal   = {hit.Normal[0], hit.Normal[1], hit.Normal[2]};
            result.Hit.Distance = hit.Distance;
            return result;
        }
    } // namespace

    void VT_SCRIPT_API_API RegisterPhysics()
    {
        Reflection::RegisterStruct<ScriptRaycastHit>({
            Reflection::Field(&ScriptRaycastHit::Actor, "Actor"),
            Reflection::Field(&ScriptRaycastHit::Position, "Position"),
            Reflection::Field(&ScriptRaycastHit::Normal, "Normal"),
            Reflection::Field(&ScriptRaycastHit::Distance, "Distance"),
        });
        Reflection::RegisterStruct<ScriptRaycastResult>({
            Reflection::Field(&ScriptRaycastResult::Hit, "Hit"),
            Reflection::Field(&ScriptRaycastResult::Found, "Found"),
        });

        Reflection::Register<&Raycast>("Physics.Raycast",
                                       {"origin", "direction", "maxDistance", "ignore"}, true);
    }
} // namespace Vortex::ScriptAPI
