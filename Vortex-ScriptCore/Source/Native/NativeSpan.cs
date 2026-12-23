/*
 * Created by v1tr10l7 on 23.12.2026.
 * Copyright (c) 2024-2026, Szymon Zemke <v1tr10l7@proton.me>
 *
 * SPDX-License-Identifier: MIT
 */
using System.Runtime.InteropServices;

namespace Vortex
{
    /// How a span of blittable values crosses the native ABI: a pointer to
    /// Count elements, borrowed by the engine for the call only. Mirrors
    /// `Vortex::Reflection::AbiSpan`. Pin the span with `fixed` and pass
    /// the pointer; the element type must match the C++ one exactly.
    [StructLayout(LayoutKind.Sequential)]
    internal unsafe struct NativeSpan
    {
        public void* Data;
        public ulong Count;

        public NativeSpan(void* data, int count)
        {
            Data = data;
            Count = (ulong)count;
        }
    }
}
