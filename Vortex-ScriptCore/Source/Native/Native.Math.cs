/*
 * Created by v1tr10l7 on 13.09.2026.
 * Copyright (c) 2024-2026, Szymon Zemke <v1tr10l7@proton.me>
 *
 * SPDX-License-Identifier: MIT
 */
namespace Vortex
{
    internal static unsafe partial class Native
    {
#pragma warning disable CS0649
        internal static delegate* unmanaged<Vector3*, Vector3*, Vector3*, Matrix4*, void> Matrix4_LookAt;
        internal static delegate* unmanaged<Transform*, Transform*, Transform*, void> TransformMultiply_Native;
#pragma warning restore CS0649
    }
}
