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
        internal static delegate* unmanaged<ulong*, void> Window_GetMain;
        internal static delegate* unmanaged<ulong, uint*, void> Window_GetWidth;
        internal static delegate* unmanaged<ulong, uint*, void> Window_GetHeight;

        internal static delegate* unmanaged<ulong*, void> Viewport_GetMain;
        internal static delegate* unmanaged<ulong, ViewportData*, void> Viewport_GetData;

        internal static delegate* unmanaged<Matrix4*, Vector4*, int, void> Renderer2D_DrawQuads;
        internal static delegate* unmanaged<Matrix4*, Vector4*, void> Renderer2D_DrawQuad;
#pragma warning restore CS0649
    }
}
