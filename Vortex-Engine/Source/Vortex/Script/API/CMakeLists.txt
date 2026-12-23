#
# Created by v1tr10l7 on 11.07.2026. Copyright (c) 2024-2026, Szymon Zemke
# <v1tr10l7@proton.me>
#
# SPDX-License-Identifier: MIT
#
set (MODULE_NAME Vortex-ScriptApi)
set (MODULE_TYPE STATIC)

set (SOURCES
    Host.cpp
    Log.cpp
    Scene.cpp
    Viewport.cpp
    Window.cpp
    Components/Camera.cpp
    Components/ComponentRegistry.cpp
    Components/Components.cpp
    Components/RigidBody.cpp
    Components/Tag.cpp
    Components/Transform.cpp
)

vt_add_module(${MODULE_NAME}
    SOURCES ${SOURCES}
    TYPE ${MODULE_TYPE}
    PUBLIC_LIBS Vortex-Modules Vortex-Core Vortex-Reflection Vortex-Scene
)

target_sources(${MODULE_NAME} PUBLIC FILE_SET CXX_MODULES FILES
    Host.ixx
    Components/ComponentRegistry.ixx
)
