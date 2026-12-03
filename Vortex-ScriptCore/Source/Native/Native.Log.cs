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
        internal static delegate* unmanaged<Log.LogLevel, NativeString, void> Log_LogMessage;
#pragma warning restore CS0649
    }
}
