/*
 * Created by v1tr10l7 on 01.12.2026.
 * Copyright (c) 2024-2026, Szymon Zemke <v1tr10l7@proton.me>
 *
 * SPDX-License-Identifier: MIT
 */
namespace Vortex
{
    public sealed unsafe class Window 
    {
        private readonly ulong m_Handle;
        private static Window? s_Main;

        private Window(ulong handle) => m_Handle = handle;

        public static Window Main 
        {
            get
            {
                if (s_Main == null)
                {
                    ulong handle;
                    Native.Window_GetMain(&handle);
                    if (handle == 0)
                        throw new InvalidOperationException("The engine has no main window yet.");
                    s_Main = new Window(handle);
                }
                return s_Main;
            }
        }

        public uint Width  { get { uint width;  Native.Window_GetWidth(m_Handle, &width);   return width;  } }
        public uint Height { get { uint height; Native.Window_GetHeight(m_Handle, &height); return height; } }
    }
}
