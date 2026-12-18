/*
 * Created by v1tr10l7 on 01.12.2026.
 * Copyright (c) 2024-2026, Szymon Zemke <v1tr10l7@proton.me>
 *
 * SPDX-License-Identifier: MIT
 */
using Coral.Managed.Interop;
using System.Runtime.InteropServices;

namespace Vortex
{
    [StructLayout(LayoutKind.Sequential)]
    internal struct ViewportData
    {
        public Vector2 Position;
        public uint Width;
        public uint Height;
        public Bool32 IsHovered;
        public Bool32 IsFocused;
    }

    public sealed unsafe class Viewport 
    {
        private readonly ulong m_Handle;
        private static Viewport? s_Main;

        private Viewport(ulong handle) => m_Handle = handle;

        public static Viewport Main
        {
            get
            {
                ulong handle;
                Native.Viewport_GetMain(&handle);
                if (handle == 0)
                    throw new InvalidOperationException("No main viewport");

                if (s_Main == null || s_Main.m_Handle != handle)
                    s_Main = new Viewport(handle);

                return s_Main;
            }
        }

        private ViewportData Data 
        {
            get
            {
                ViewportData data;
                Native.Viewport_GetData(m_Handle, &data);
                return data;
            }
        }

        public uint Width => Data.Width;
        public uint Height => Data.Height;
        public Vector2 Size { get { var d = Data; return new Vector2(d.Width, d.Height); } }
        public Vector2 Position => Data.Position;
        public float AspectRatio { get { var d = Data; return d.Height == 0 ? 1.0f :  (float)d.Width / d.Height; } }
        public bool IsHovered => Data.IsHovered;
        public bool IsFocused => Data.IsFocused;

        public Vector2 ScreenToViewport(Vector2 screenPosition) => screenPosition - Position;

        public bool Contains(Vector2 screen)
        {
            var d = Data;
            Vector2 local = screen - d.Position;
            return local.X >= 0 && local.Y >= 0 && local.X < d.Width && local.Y < d.Height;
        }
    }
}
