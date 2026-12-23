/*
 * Created by v1tr10l7 on 30.11.2026.
 * Copyright (c) 2024-2026, Szymon Zemke <v1tr10l7@proton.me>
 *
 * SPDX-License-Identifier: MIT
 */
namespace Vortex 
{
    public static unsafe class Renderer2D
    {
        public static void DrawQuad(Matrix4 transform, Vector4 color)
        {
            Native.Renderer2D_DrawQuad(&transform, color);
        }

        public static void DrawQuads(ReadOnlySpan<Matrix4> transforms, ReadOnlySpan<Vector4> colors)
        {
            if (transforms.Length != colors.Length) throw new ArgumentException("Length mismatch");
            if (transforms.IsEmpty) return;
            fixed (Matrix4* t = transforms) fixed (Vector4* c = colors)
                Native.Renderer2D_DrawQuads(new NativeSpan(t, transforms.Length),
                                            new NativeSpan(c, colors.Length));
        }
    }
}
