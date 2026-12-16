/*
 * Created by v1tr10l7 on 09.12.2026.
 * Copyright (c) 2024-2026, Szymon Zemke <v1tr10l7@proton.me>
 *
 * SPDX-License-Identifier: MIT
 */
#include <Vortex/Scene/Scene.hpp>

import Vortex.Scene.Prefab;

namespace Vortex
{
    Prefab::Prefab()
        : m_Scene(CreateRef<Scene>("Prefab"))
    {

    }
}; // namespace Vortex
