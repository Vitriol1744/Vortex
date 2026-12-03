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
        internal static delegate* unmanaged<NativeString, ulong> Scene_FindActorByTag;
        internal static delegate* unmanaged<NativeArray<ulong>> Scene_GetActors;
        internal static delegate* unmanaged<ulong, bool> Scene_IsActorValid;
        internal static delegate* unmanaged<NativeString, ulong> Scene_CreateActor;
        internal static delegate* unmanaged<ulong, void> Scene_DestroyActor;
        internal static delegate* unmanaged<ulong, void> Scene_DestroyAllChildren;
        internal static delegate* unmanaged<ulong, NativeArray<ulong>> Scene_GetChildrenIDs;
        internal static delegate* unmanaged<float, void> Scene_SetTimeScale;

        internal static delegate* unmanaged<ulong, ulong> Actor_GetParent;
        internal static delegate* unmanaged<ulong, ulong, void> Actor_SetParent;
        internal static delegate* unmanaged<ulong, NativeArray<ulong>> Actor_GetChildren;
        internal static delegate* unmanaged<ulong, ReflectionType, void> Actor_CreateComponent;
        internal static delegate* unmanaged<ulong, ReflectionType, bool> Actor_HasComponent;
        internal static delegate* unmanaged<ulong, ReflectionType, bool> Actor_RemoveComponent;
#pragma warning restore CS0649
    }
}
