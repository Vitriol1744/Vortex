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
        internal static delegate* unmanaged<ulong, Vector3*, void> RigidBodyComponent_GetLinearVelocity;
        internal static delegate* unmanaged<ulong, Vector3*, void> RigidBodyComponent_SetLinearVelocity;
        internal static delegate* unmanaged<ulong, Vector3*, ForceMode, void> RigidBodyComponent_AddForce;

        internal static delegate* unmanaged<Vector3*, Vector3*, float, ulong, RaycastHit*, bool*, void> Physics_Raycast;
#pragma warning restore CS0649
    }
}
