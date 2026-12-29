/*
 * Created by v1tr10l7 on 28.12.2026.
 * Copyright (c) 2024-2026, Szymon Zemke <v1tr10l7@proton.me>
 *
 * SPDX-License-Identifier: MIT
 */
using System.Reflection;
using Coral.Managed.Interop;

namespace Vortex
{
    /// Describes script classes to the engine's reflection. Called from
    /// native (C# backend) while building script classes.
    internal static class ScriptReflection
    {
        // Bit = (int)ScriptEvent in Vortex.Reflection.ScriptClass: keep the
        // same values.
        private static readonly (string Method, int Bit)[] s_Events =
        {
            ("OnCreate", 0),
            ("OnStart", 1),
            ("OnUpdate", 2),
            ("OnDestroy", 7),
        };

        /// Mask of the events the class overrides (1 << ScriptEvent), so
        /// the engine skips the others without an interop call. On failure
        /// every bit is set, so nothing is skipped by mistake. Never throws:
        /// an exception escaping into native code takes the process down.
        internal static uint HandledEvents(NativeString typeName)
        {
            string? name = typeName;
            try
            {
                Type? type = EnumReflection.Find(name);
                if (type is null) return uint.MaxValue;

                const BindingFlags flags = BindingFlags.Instance | BindingFlags.Public | BindingFlags.NonPublic;
                uint mask = 0;
                foreach (var (method, bit) in s_Events)
                    if (type.GetMethod(method, flags)?.DeclaringType != typeof(Actor))
                        mask |= 1u << bit;
                return mask;
            }
            catch (Exception e)
            {
                Log.Error($"ScriptReflection.HandledEvents({name}): {e.Message}");
                return uint.MaxValue;
            }
        }
    }
}
