/*
 * Created by v1tr10l7 on 21.12.2026.
 * Copyright (c) 2024-2026, Szymon Zemke <v1tr10l7@proton.me>
 *
 * SPDX-License-Identifier: MIT
 */
using System.Globalization;
using System.Reflection;
using System.Runtime.InteropServices;
using System.Text;
using Coral.Managed.Interop;

namespace Vortex
{
    /// Describes a script's enum types to the engine's reflection. Called
    /// from native (C# backend) while building script classes.
    internal static class EnumReflection
    {
        /// "<size>|<flags 0/1>|<signed 0/1>|Name=Value|Name=Value...",
        /// or "" when the name isn't an enum. Never throws: an exception
        /// escaping into native code takes the process down.
        internal static NativeString Describe(NativeString typeName)
        {
            string? name = typeName;
            try
            {
                Type? type = Find(name);
                if (type is null || !type.IsEnum) return "";

                Type underlying = Enum.GetUnderlyingType(type);
                bool isSigned = underlying == typeof(sbyte) || underlying == typeof(short)
                             || underlying == typeof(int) || underlying == typeof(long);
                bool isFlags = type.IsDefined(typeof(FlagsAttribute), inherit: false);

                var text = new StringBuilder();
                text.Append(Marshal.SizeOf(underlying)).Append('|')
                    .Append(isFlags ? 1 : 0).Append('|')
                    .Append(isSigned ? 1 : 0);

                string[] names = Enum.GetNames(type);
                Array values = Enum.GetValuesAsUnderlyingType(type);
                for (int i = 0; i < names.Length; ++i)
                {
                    object raw = values.GetValue(i)!;
                    // ulong above long.MaxValue would throw in ToInt64.
                    long value = raw is ulong big ? unchecked((long)big)
                                                  : Convert.ToInt64(raw, CultureInfo.InvariantCulture);
                    text.Append('|').Append(names[i]).Append('=').Append(value.ToString(CultureInfo.InvariantCulture));
                }
                return text.ToString();
            }
            catch (Exception e)
            {
                Log.Error($"EnumReflection.Describe({name}): {e.Message}");
                return "";
            }
        }

        /// Finds a type by full name in any loaded assembly.
        internal static Type? Find(string? fullName)
        {
            if (string.IsNullOrEmpty(fullName)) return null;
            foreach (Assembly assembly in AppDomain.CurrentDomain.GetAssemblies())
                if (assembly.GetType(fullName) is Type type)
                    return type;
            return null;
        }
    }
}
