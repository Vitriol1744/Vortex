/*
 * Created by v1tr10l7 on 13.09.2026.
 * Copyright (c) 2024-2026, Szymon Zemke <v1tr10l7@proton.me>
 *
 * SPDX-License-Identifier: MIT
 */
using Coral.Managed.Interop;

namespace Vortex
{
    internal static unsafe partial class Native
    {
#pragma warning disable CS0649
        internal static delegate* unmanaged<ulong, NativeStringView*, void> TagComponent_GetTag;
        internal static delegate* unmanaged<ulong, NativeStringView, void> TagComponent_SetTag;

        internal static delegate* unmanaged<ulong, CameraData*, void> CameraComponent_GetData;
        internal static delegate* unmanaged<ulong, CameraData*, void> CameraComponent_SetData;

        internal static delegate* unmanaged<ulong, Transform*, void> TransformComponent_GetTransform;
        internal static delegate* unmanaged<ulong, Transform*, void> TransformComponent_SetTransform;
        internal static delegate* unmanaged<ulong, Vector3*, void> TransformComponent_GetTranslation;
        internal static delegate* unmanaged<ulong, Vector3, void> TransformComponent_SetTranslation;
        internal static delegate* unmanaged<ulong, Vector3*, void> TransformComponent_GetRotation;
        internal static delegate* unmanaged<ulong, Vector3, void> TransformComponent_SetRotation;
        internal static delegate* unmanaged<ulong, Vector3*, void> TransformComponent_GetScale;
        internal static delegate* unmanaged<ulong, Vector3, void> TransformComponent_SetScale;
        // internal static delegate* unmanaged<ulong, Transform*, void> TransformComponent_GetWorldSpaceTransform;
        internal static delegate* unmanaged<ulong, Matrix4*, void> TransformComponent_GetTransformMatrix;
        internal static delegate* unmanaged<ulong, Matrix4*, void> TransformComponent_SetTransformMatrix;
        internal static delegate* unmanaged<ulong, Quaternion*, void> TransformComponent_GetRotationQuat;
        internal static delegate* unmanaged<ulong, Quaternion, void> TransformComponent_SetRotationQuat;
#pragma warning restore CS0649
    }
}
