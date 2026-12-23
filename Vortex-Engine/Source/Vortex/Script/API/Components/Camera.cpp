/*
 * Created by v1tr10l7 on 17.12.2026.
 * Copyright (c) 2024-2026, Szymon Zemke <v1tr10l7@proton.me>
 *
 * SPDX-License-Identifier: MIT
 */
#include <Vortex/Script/API/Export.hpp>
#include <Vortex/Script/Glue/ICall.hpp>
#include <Vortex/Scene/Camera.hpp>
#include <Vortex/Scene/Actor.hpp>
#include <Vortex/Scene/Components.hpp>

import Vortex.Reflection.Reflection;

namespace Vortex
{
    template <>
    struct EnumReflection<ProjectionType>
    {
        static constexpr const char* Name = "Vortex.ProjectionType";
    };
};

namespace Vortex::ScriptAPI
{
    namespace 
    {
        // Mirrors `Vortex.CameraData` in Vortex-ScriptCore (Scene/Components.cs)
        // field for field. 40 bytes, so it crosses the ABI as a pointer, which
        // is what the C# delegates already pass.
        //
        // Projection is a u32 (reflection has no enum kind), and the two flags
        // are u32 because C# uses Bool32, not 1-byte bool.
        // Defaults match CameraComponent: they become the reflected default 
        // (blueprints, inspector), and SetData rejects an all-zero camera.
        struct CameraData
        {
            ProjectionType Projection = ProjectionType::ePerspective;  
            f32 FieldOfView = 60.0f;
            f32 PerspectiveNear = 0.1f;
            f32 PerspectiveFar = 1000.0f;
            f32 OrthographicSize = 10.0f;
            f32 OrthographicNear = -100.0f;
            f32 OrthographicFar = 100.0f;
            u32 Primary = 1;          // Coral Bool32
            u32 FixedAspectRatio = 0; // Coral Bool32
            f32 AspectRatio = 16.0f / 9.0f;

            static constexpr const char* ReflectionName = "Camera";
        };
        static_assert(sizeof(ProjectionType) == 4);
        static_assert(sizeof(CameraData) == 40,
                      "must match the layout of Vortex.CameraData");

        CameraData GetData(ActorRef actor)
        {
            VtICallGetComponent(CameraComponent, camera, actor.ID, {});

            CameraData data;
            data.Projection       = camera.Projection;
            data.FieldOfView      = camera.FieldOfView;
            data.PerspectiveNear  = camera.PerspectiveNear;
            data.PerspectiveFar   = camera.PerspectiveFar;
            data.OrthographicSize = camera.OrthographicSize;
            data.OrthographicNear = camera.OrthographicNear;
            data.OrthographicFar  = camera.OrthographicFar;
            data.Primary          = camera.Primary ? 1u : 0u;
            data.FixedAspectRatio = camera.FixedAspectRatio ? 1u : 0u;
            data.AspectRatio      = camera.AspectRatio;

            return data;
        }

        void SetData(ActorRef actor, const CameraData data)
        {
            VtICallValidateVoid(Reflection::IsValidEnum(data.Projection), 
                    "projection {} is out of range", static_cast<i32>(data.Projection));
            VtICallValidateVoid(data.FieldOfView > 0.0f
                                    && data.FieldOfView < 180.0f,
                                "field of view {} is outside (0, 180)",
                                data.FieldOfView);
            VtICallValidateVoid(data.OrthographicSize > 0.0f,
                                "orthographic size {} isn't positive",
                                data.OrthographicSize);
            VtICallValidateVoid(data.AspectRatio > 0.0f,
                                "aspect ratio {} isn't positive",
                                data.AspectRatio);

            VtICallGetComponent(CameraComponent, camera, actor.ID, );
            camera.Projection = data.Projection;
            camera.FieldOfView      = data.FieldOfView;
            camera.PerspectiveNear  = data.PerspectiveNear;
            camera.PerspectiveFar   = data.PerspectiveFar;
            camera.OrthographicSize = data.OrthographicSize;
            camera.OrthographicNear = data.OrthographicNear;
            camera.OrthographicFar  = data.OrthographicFar;
            camera.Primary          = data.Primary != 0;
            camera.FixedAspectRatio = data.FixedAspectRatio != 0;
            camera.AspectRatio      = data.AspectRatio;
        }
    }

    void RegisterCamera()
    {
        Reflection::RegisterEnum<ProjectionType>({
            { "Orthographic", ProjectionType::eOrthographic},
            { "Perspective", ProjectionType::ePerspective},
        });
        Reflection::RegisterStruct<CameraData>({
            Reflection::Field(&CameraData::Projection, "Projection"),
            Reflection::Field(&CameraData::FieldOfView, "FieldOfView"),
            Reflection::Field(&CameraData::PerspectiveNear, "PerspectiveNear"),
            Reflection::Field(&CameraData::PerspectiveFar, "PerspectiveFar"),
            Reflection::Field(&CameraData::OrthographicSize, "OrthographicSize"),
            Reflection::Field(&CameraData::OrthographicNear, "OrthographicNear"),
            Reflection::Field(&CameraData::OrthographicFar, "OrthographicFar"),
            Reflection::Field(&CameraData::Primary, "Primary"),
            Reflection::Field(&CameraData::FixedAspectRatio, "FixedAspectRatio"),
            Reflection::Field(&CameraData::AspectRatio, "AspectRatio"),
        });

        Reflection::Register<&GetData>("CameraComponent.GetData", {"actor"}, true);
        Reflection::Register<&SetData>("CameraComponent.SetData", {"actor", "data"});
    }
};
