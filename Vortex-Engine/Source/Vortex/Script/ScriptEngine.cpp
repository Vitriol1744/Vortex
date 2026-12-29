/*
 * Created by v1tr10l7 on 24.05.2026.
 * Copyright (c) 2024-2026, Szymon Zemke <v1tr10l7@proton.me>
 *
 * SPDX-License-Identifier: MIT
 */
module;

#include <Vortex/Core/Core.hpp>
#include <Vortex/Script/API/Export.hpp>
#include <Vortex/Script/Export.hpp>

module Vortex.Script.ScriptEngine;

import Vortex.Reflection.Reflection;
import Vortex.Script.API.Host;
import Vortex.Script.CoralBackend;
import Vortex.Script.ScriptBackendRegistry;

// Defined in Vortex-ScriptApi
extern "C++"
{
    namespace Vortex::ScriptAPI
    {
        void VT_SCRIPT_API_API RegisterComponents();
        void VT_SCRIPT_API_API RegisterInput();
        void VT_SCRIPT_API_API RegisterLog();
        void VT_SCRIPT_API_API RegisterPhysics();
        void VT_SCRIPT_API_API RegisterRenderer2D();
        void VT_SCRIPT_API_API RegisterScene();
        void VT_SCRIPT_API_API RegisterViewport();
        void VT_SCRIPT_API_API RegisterWindow();
    } // namespace Vortex::ScriptAPI
}

namespace Vortex::ScriptEngine
{
    static bool        s_Initialized = false;

    void VT_SCRIPT_API Initialize()
    {
        VtCoreAssertMsg(!s_Initialized, "ScriptEngine already initialized");

        Reflection::ResetRegistrationErrors();
        ScriptAPI::RegisterComponents();
        ScriptAPI::RegisterInput();
        ScriptAPI::RegisterLog();
        ScriptAPI::RegisterPhysics();
        ScriptAPI::RegisterRenderer2D();
        ScriptAPI::RegisterScene();
        ScriptAPI::RegisterViewport();
        ScriptAPI::RegisterWindow();
        if (usize errors = Reflection::RegistrationErrors(); errors > 0)
            VtCoreError("Script API: {} binding errors, see above", errors);

        VtCoreTrace("ScriptEngine: Initializing...");
        // The one place that decides which backends exist.
        if (!ScriptBackendRegistry::Register(CreateCoralScriptBackend()))
            return;
        s_Initialized = true;

        ScriptBackendRegistry::LoadAll();
    }

    void VT_SCRIPT_API Shutdown()
    {
        if (!s_Initialized) return;
        VtCoreTrace("ScriptEngine: Shutting down...");

        ScriptBackendRegistry::Clear();
        s_Initialized = false;
    }

    bool VT_SCRIPT_API ReloadAssembly()
    {
        if (!ScriptBackendRegistry::ReloadAll())
        {
            VtCoreError("Script reload failed, see above");
            return false;
        }

        VtCoreInfo("Scripts reloaded");
        return true;
    }

    u64 VT_SCRIPT_API Generation()
    { return ScriptBackendRegistry::Generation(); }

    void VT_SCRIPT_API SetMainViewport(const ScriptViewportInfo& viewport)
    { ScriptAPI::SetMainViewport(viewport); }
    void VT_SCRIPT_API ResetMainViewport() { ScriptAPI::ResetMainViewport(); }

    ScriptViewportInfo VT_SCRIPT_API MainViewport()
    { return ScriptAPI::MainViewport(); }
} // namespace Vortex::ScriptEngine
