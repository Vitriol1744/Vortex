/*
 * Created by v1tr10l7 on 13.12.2026.
 * Copyright (c) 2024-2026, Szymon Zemke <v1tr10l7@proton.me>
 *
 * SPDX-License-Identifier: MIT
 */
module;

#include <Vortex/Core/Types.hpp>
#include <Vortex/Script/Export.hpp>

export module Vortex.Script.CoralBackend;

import Prism.Memory.Scope;
import Prism.String.String;
import Vortex.Script.ScriptBackend;

/*
 * The C# backend ("csharp"): runs scripts written in C# on .NET, through
 * Coral. Only the factory is exported: Coral, its types and the backend's
 * class stay inside CoralBackend.cpp, so nothing else depends on them.
 */
export extern "C++"
{
    namespace Vortex
    {
        struct CoralBackendSettings
        {
            /// Where Coral.Managed.dll and its runtime config are.
            String CoralDirectory   = "DotNet";
            /// The engine's C# API, which receives the internal calls.
            String CoreAssemblyPath = "DotNet/Vortex-ScriptCore.dll";
            /// The game's scripts. ScriptBackend::SetModulePath() changes it.
            String AppAssemblyPath  = "DotNet/Sandbox.dll";
        };

        /// Makes the C# backend, to hand to ScriptBackendRegistry::Register().
        VT_SCRIPT_API Scope<ScriptBackend>
        CreateCoralScriptBackend(const CoralBackendSettings& settings = {});
    } // namespace Vortex
}
