/*
 * Created by v1tr10l7 on 19.12.2026.
 * Copyright (c) 2024-2026, Szymon Zemke <v1tr10l7@proton.me>
 *
 * SPDX-License-Identifier: MIT
 */
#include <Vortex/Core/Core.hpp>
#include <Vortex/Script/API/Export.hpp>

import Vortex.Reflection.Reflection;

namespace Vortex
{
    template <>
    struct EnumReflection<Prism::LogLevel>
    {
        constexpr static const char* Name = "Vortex.Log+LogLevel";
    };
    namespace ScriptAPI
    {
        using Log::LogLevel;
        namespace 
        {
            void LogMessage(LogLevel level, String message)
            {
                switch (static_cast<LogLevel>(level))
                {
                    case LogLevel::eDebug:
                        VtDebugTag("Managed", "{}", message);
                        break;
                    case LogLevel::eTrace:
                        VtTraceTag("Managed", "{}", message);
                        break;
                    case LogLevel::eInfo:
                        VtInfoTag("Managed", "{}", message);
                        break;
                    case LogLevel::eWarn:
                        VtWarnTag("Managed", "{}", message);
                        break;
                    case LogLevel::eError:
                        VtErrorTag("Managed", "{}", message);
                        break;
                    case LogLevel::eFatal:
                        VtFatalTag("Managed", "{}", message);
                        break;
                    default: VtCoreInfo("[Managed] {}", message); break;
                }
            }
        };

        void VT_SCRIPT_API_API RegisterLog()
        {
            Reflection::RegisterEnum<LogLevel>({
                {"Plain", LogLevel::eNone},
                {"Debug",  LogLevel::eDebug},
                {"Trace", LogLevel::eTrace},
                {"Info", LogLevel::eInfo},
                {"Warn", LogLevel::eWarn},
                {"Error", LogLevel::eError},
                {"Fatal", LogLevel::eFatal},
            });

            Reflection::Register<&LogMessage>("Log.LogMessage", {"level", "message"});
        }
    };
};
