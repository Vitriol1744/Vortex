/*
 * Created by v1tr10l7 on 17.12.2026.
 * Copyright (c) 2024-2026, Szymon Zemke <v1tr10l7@proton.me>
 *
 * SPDX-License-Identifier: MIT
 */
using System.Runtime.InteropServices;
using System.Text;

namespace Vortex
{
    /// How a string crosses the native ABI: UTF-8, not null-terminated.
    /// Mirrors `Vortex::Reflection::AbiString`. A string returned by the
    /// engine points into a per-thread slot that the next string-returning
    /// call overwrites, so copy it right away (ToString does).
    [StructLayout(LayoutKind.Sequential)]
    internal unsafe struct NativeStringView
    {
        public byte* Data;
        public ulong Size;

        public NativeStringView(byte* data, int size)
        {
            Data = data;
            Size = (ulong)size;
        }

        public override string ToString()
            => Data == null || Size == 0 ? string.Empty : Encoding.UTF8.GetString(Data, (int)Size);

        /// Strings up to this many UTF-8 bytes are encoded on the stack.
        internal const int StackLimit = 256;

        /// UTF-8 bytes of `text`, in `buffer` when they fit, else in a new array.
        /// Pin the result with `fixed` and wrap it in a NativeStringView.
        internal static Span<byte> Encode(string? text, Span<byte> buffer)
        {
            text ??= string.Empty;
            int size = Encoding.UTF8.GetByteCount(text);
            Span<byte> utf8 = size <= buffer.Length ? buffer[..size] : new byte[size];
            Encoding.UTF8.GetBytes(text, utf8);
            return utf8;
        }
    }
}
