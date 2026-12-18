/*
 * Created by v1tr10l7 on 17.12.2026.
 * Copyright (c) 2024-2026, Szymon Zemke <v1tr10l7@proton.me>
 *
 * SPDX-License-Identifier: MIT
 */
#include <Vortex/Script/API/Export.hpp>

namespace Vortex::ScriptAPI
{
    void VT_SCRIPT_API_API RegisterCamera();
    void VT_SCRIPT_API_API RegisterTag();
    void VT_SCRIPT_API_API RegisterTransform();

    void VT_SCRIPT_API_API RegisterComponents()
    {
        RegisterCamera(); 
        RegisterTag(); 
        RegisterTransform();
    }
};
