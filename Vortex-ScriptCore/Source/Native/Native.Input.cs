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
        internal static delegate* unmanaged<KeyCode, bool*, void> Input_IsKeyPressed;
        internal static delegate* unmanaged<KeyCode, Bool32> Input_IsKeyHeld;
        internal static delegate* unmanaged<KeyCode, Bool32> Input_IsKeyDown;
        internal static delegate* unmanaged<KeyCode, bool*, void> Input_IsKeyReleased;
        internal static delegate* unmanaged<MouseCode, bool> Input_IsMouseButtonPressed;
        internal static delegate* unmanaged<MouseCode, bool> Input_IsMouseButtonHeld;
        internal static delegate* unmanaged<MouseCode, bool> Input_IsMouseButtonDown;
        internal static delegate* unmanaged<MouseCode, bool> Input_IsMouseButtonReleased;
        internal static delegate* unmanaged<Vector2*, void> Input_GetMousePosition;
        internal static delegate* unmanaged<CursorMode, void> Input_SetCursorMode;
        internal static delegate* unmanaged<CursorMode> Input_GetCursorMode;
#pragma warning restore CS0649
    }
}
