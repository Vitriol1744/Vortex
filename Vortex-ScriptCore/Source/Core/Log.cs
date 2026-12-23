/*
 * Created by v1tr10l7 on 13.09.2026.
 * Copyright (c) 2024-2026, Szymon Zemke <v1tr10l7@proton.me>
 *
 * SPDX-License-Identifier: MIT
 */
namespace  Vortex
{
    public static class Log
    {
        internal enum LogLevel : int
        {
            Plain = 0,
            Debug = 1,
            Trace = 2,
            Info  = 3,
            Warn  = 4,
            Error = 5,
            Fatal = 6,
        }

        private static unsafe void Write(LogLevel level, string message)
        {
            Span<byte> utf8 = NativeStringView.Encode(message, stackalloc byte[NativeStringView.StackLimit]);
            fixed (byte* data = utf8)
                Native.Log_LogMessage(level, new NativeStringView(data, utf8.Length));
        }
        public static void Debug(string format, params object[] args) => Write(LogLevel.Debug, FormatUtils.Format(format, args));
        public static void Trace(string format, params object[] args) => Write(LogLevel.Trace, FormatUtils.Format(format, args));
        public static void Info(string format, params object[] args) => Write(LogLevel.Info, FormatUtils.Format(format, args));
        public static void Warn(string format, params object[] args) => Write(LogLevel.Warn, FormatUtils.Format(format, args));
        public static void Error(string format, params object[] args) => Write(LogLevel.Error, FormatUtils.Format(format, args));
        public static void Fatal(string format, params object[] args) => Write(LogLevel.Fatal, FormatUtils.Format(format, args));

        public static void Debug(object value) => Write(LogLevel.Debug, FormatUtils.Format(value));
        public static void Trace(object value) => Write(LogLevel.Trace, FormatUtils.Format(value));
        public static void Info(object value) => Write(LogLevel.Info, FormatUtils.Format(value));
        public static void Warn(object value) => Write(LogLevel.Warn, FormatUtils.Format(value));
        public static void Error(object value) => Write(LogLevel.Error, FormatUtils.Format(value));
        public static void Fatal(object value) => Write(LogLevel.Fatal, FormatUtils.Format(value));
    }
}
