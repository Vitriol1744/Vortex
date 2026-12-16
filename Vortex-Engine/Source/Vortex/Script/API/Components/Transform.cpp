/*
 * Created by v1tr10l7 on 16.12.2026.
 * Copyright (c) 2024-2026, Szymon Zemke <v1tr10l7@proton.me>
 *
 * SPDX-License-Identifier: MIT
 */
module;

#include <Vortex/Core/Math/Vector.hpp>
#include <Vortex/Scene/Actor.hpp>
#include <Vortex/Scene/Components.hpp>
#include <Vortex/Script/API/Export.hpp>
#include <Vortex/Script/Glue/ICall.hpp>

module Vortex.Script.API.Components.Transform;

import Vortex.Reflection.Reflection;

namespace Vortex::ScriptAPI
{
    namespace 
    {
        /// Mirrors `Vortex.Transform` in Vortex-ScriptCore (Math/Transform.cs):
        /// three Vector3s, sequential. Euler rotation, in radians.
        struct TransformData
        {
            Math::Vec3 Translation{0.0f};
            Math::Vec3 Rotation{0.0f};
            Math::Vec3 Scale{1.0f};

            static constexpr const char* ReflectionName = "Transform";
        };
        static_assert(sizeof(TransformData) == 36,
                      "must match Vortex.Transform in C# (3 x Vector3)");

        Math::Vec3 GetTranslation(ActorRef        actor)
        {
            VtICallGetComponent(TransformComponent, tc, actor.ID, Math::Vec3{});
            return tc.Translation;
        }
        void SetTranslation(ActorRef actor, Math::Vec3 translation)
        {
            VtICallGetComponent(TransformComponent, tc, actor.ID, );
            tc.Translation = translation;
        }
        Math::Vec3 GetRotation(ActorRef        actor)
        {
            VtICallGetComponent(TransformComponent, tc, actor.ID, Math::Vec3{});
            return tc.RotationEuler();
        }
        void SetRotation(ActorRef        actor, Math::Vec3 rotation)
        {
            VtICallGetComponent(TransformComponent, tc, actor.ID, );
            tc.SetRotationEuler(rotation);
        }
        glm::quat GetRotationQuat(ActorRef        actor)
        {
            VtICallGetComponent(TransformComponent, tc, actor.ID, glm::identity<glm::quat>());
            return tc.Rotation;
        }
        void SetRotationQuat(ActorRef        actor, glm::quat rotation)
        {
            VtICallGetComponent(TransformComponent, tc, actor.ID, );
            tc.Rotation = rotation;
        }

        Math::Vec3 GetScale(ActorRef actor)
        {
            VtICallGetComponent(TransformComponent, tc, actor.ID, Math::Vec3{});
            return tc.Scale;
        }

        void SetScale(ActorRef actor, Math::Vec3 scale)
        {
            VtICallGetComponent(TransformComponent, tc, actor.ID, );
            tc.Scale = scale;
        }

        TransformData GetTransform(ActorRef actor)
        {
            VtICallGetComponent(TransformComponent, tc, actor.ID, TransformData{});
            return {tc.Translation, tc.RotationEuler(), tc.Scale};
        }
        void SetTransform(ActorRef actor, TransformData transform)
        {
            VtICallGetComponent(TransformComponent, tc, actor.ID, );
            tc.Translation = transform.Translation;
            tc.SetRotationEuler(transform.Rotation);
            tc.Scale = transform.Scale;
        }

    };

    bool VT_SCRIPT_API_API RegisterTransform()
    {
        Reflection::RegisterStruct<TransformData>({
            Reflection::Field(&TransformData::Translation, "Translation"),
            Reflection::Field(&TransformData::Rotation, "Rotation"),
            Reflection::Field(&TransformData::Scale, "Scale"),
        });
        Reflection::Register<&GetTranslation>("TransformComponent.GetTranslation", {"actor"}, true);
        Reflection::Register<&SetTranslation>("TransformComponent.SetTranslation", {"actor", "translation"});
        Reflection::Register<&GetRotation>("TransformComponent.GetRotation", {"actor"}, true);
        Reflection::Register<&SetRotation>("TransformComponent.SetRotation", {"actor", "rotation"});
        Reflection::Register<&GetRotationQuat>("TransformComponent.GetRotationQuat", {"actor"}, true);
        Reflection::Register<&SetRotationQuat>("TransformComponent.SetRotationQuat", {"actor", "rotation"});
        Reflection::Register<&GetScale>("TransformComponent.GetScale", {"actor"}, true);
        Reflection::Register<&SetScale>("TransformComponent.SetScale", {"actor", "scale"});

        // 36 bytes: crosses the C ABI as `const Transform*` (set) and
        // `Transform* out` (get), what Native.Components.cs already declares.
        Reflection::Register<&GetTransform>("TransformComponent.GetTransform", {"actor"}, true);
        Reflection::Register<&SetTransform>("TransformComponent.SetTransform", {"actor", "transform"});

        return true;
    }
};
