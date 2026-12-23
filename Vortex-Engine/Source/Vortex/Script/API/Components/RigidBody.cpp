/*
 * Created by v1tr10l7 on 23.12.2026.
 * Copyright (c) 2024-2026, Szymon Zemke <v1tr10l7@proton.me>
 *
 * SPDX-License-Identifier: MIT
 */
#include <Vortex/Core/Math/Vector.hpp>
#include <Vortex/Scene/Actor.hpp>
#include <Vortex/Scene/Components.hpp>
#include <Vortex/Script/API/Export.hpp>
#include <Vortex/Script/Glue/ICall.hpp>

import Vortex.Reflection.Reflection;

namespace Vortex
{
    enum class ForceMode : i32 
    {
        eForce = 0,
        eImpulse = 1,
        eCount,
    };
    template <>
    struct EnumReflection<ForceMode>
    {
        static constexpr const char* Name = "Vortex.ForceMode";
    };

    namespace ScriptAPI
    {
        namespace 
        {
            Math::Vec3 GetLinearVelocity(ActorRef        actor)
            {
                VtICallGetComponent(RigidBodyComponent, rb, actor.ID, Math::Vec3{});
                return rb.LinearVelocity;
            }

            void SetLinearVelocity(ActorRef        actor, Math::Vec3 velocity)
            {
                VtICallGetComponent(RigidBodyComponent, rb, actor.ID, );
                rb.SetLinearVelocity(velocity);
            }

            void AddForce(ActorRef actor, Math::Vec3 force, ForceMode mode)
            {
                VtICallValidateEnum(mode, ForceMode::eCount, );
                VtICallGetComponent(RigidBodyComponent, rb, actor.ID, );
                if (mode == ForceMode::eImpulse) rb.AddImpulse(force);
                else rb.AddForce(force);
            }
        };

        void VT_SCRIPT_API_API RegisterRigidBody()
        {
            Reflection::RegisterEnum<ForceMode>({
                { "Force", ForceMode::eForce},
                { "Impulse", ForceMode::eImpulse},
            });

            Reflection::Register<&GetLinearVelocity>("RigidBodyComponent.GetLinearVelocity", {"actor"}, true);
            Reflection::Register<&SetLinearVelocity>("RigidBodyComponent.SetLinearVelocity", {"actor", "velocity"});
            Reflection::Register<&AddForce>("RigidBodyComponent.AddForce", {"actor", "force", "mode"});
        }
    };
};
