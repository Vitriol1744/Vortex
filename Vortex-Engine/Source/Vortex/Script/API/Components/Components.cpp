/*
 * Created by v1tr10l7 on 17.12.2026.
 * Copyright (c) 2024-2026, Szymon Zemke <v1tr10l7@proton.me>
 *
 * SPDX-License-Identifier: MIT
 */
#include <Vortex/Core/Types.hpp>
#include <Vortex/Scene/Actor.hpp>
#include <Vortex/Scene/Components.hpp>
#include <Vortex/Scene/Scene.hpp>
#include <Vortex/Script/API/Export.hpp>
#include <Vortex/Script/Glue/ICall.hpp>

import Prism.String.Formatter;
import Vortex.Reflection.Reflection;
import Vortex.Script.API.Components.ComponentRegistry;

#define VtICallComponentOp(actor, type, op, ret) \
    VtICallGetActor(a, actor.ID, ret); \
    auto* info = FindComponent(type); \
    VtICallValidate(info, ret, "unknown component type"); \
    info->op(a);
#define VtICallComponentOpRet(actor, type, op, ret) \
    VtICallGetActor(a, actor.ID, ret); \
    auto* info = FindComponent(type); \
    VtICallValidate(info, ret, "unknown component type"); \
    return info->op(a);

namespace Vortex::ScriptAPI
{
    namespace 
    {
        u32 GetComponentTypeID(String name) { return FindComponentID(name); }
        bool HasComponent(ActorRef actor, u32 type)
        {
            VtICallComponentOpRet(actor, type, Has, false);
        }
        void CreateComponent(ActorRef actor, u32 type) 
        {
            VtICallComponentOp(actor, type, Add,);
        }
        void RemoveComponent(ActorRef actor, u32 type) 
        {
            VtICallComponentOp(actor, type, Remove,);
        }
    };

    void VT_SCRIPT_API_API RegisterCamera();
    void VT_SCRIPT_API_API RegisterRigidBody();
    void VT_SCRIPT_API_API RegisterTag();
    void VT_SCRIPT_API_API RegisterTransform();

    void VT_SCRIPT_API_API RegisterComponents()
    {
        RegisterComponent<TagComponent>("TagComponent");
        RegisterComponent<TransformComponent>("TransformComponent");
        RegisterComponent<CameraComponent>("CameraComponent");
        RegisterComponent<RigidBodyComponent>("RigidBodyComponent");
        RegisterComponent<BoxColliderComponent>("BoxColliderComponent");
        RegisterComponent<SphereColliderComponent>("SphereColliderComponent");

        Reflection::Register<&GetComponentTypeID>("Actor.GetComponentTypeID", {"name"}, true);
        Reflection::Register<&HasComponent>("Actor.HasComponent", {"actor", "type"}, true);
        Reflection::Register<&CreateComponent>("Actor.CreateComponent", {"actor", "type"});
        Reflection::Register<&RemoveComponent>("Actor.RemoveComponent", {"actor", "type"});

        RegisterCamera(); 
        RegisterRigidBody();
        RegisterTag(); 
        RegisterTransform();
    }
};
