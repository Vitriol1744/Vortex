#
# Created by v1tr10l7 on 11.07.2026. Copyright (c) 2024-2026, Szymon Zemke
# <v1tr10l7@proton.me>
#
# SPDX-License-Identifier: MIT
#
set (MODULE_NAME Vortex-Script)
set (MODULE_TYPE STATIC)

add_subdirectory(API)

set (SOURCES
  CoralBackend.cpp
  ScriptBackend.cpp
  ScriptBackendRegistry.cpp
  ScriptEngine.cpp
  Glue/ScriptGlue.cpp
)

vt_add_module(${MODULE_NAME}
    SOURCES ${SOURCES}
    TYPE ${MODULE_TYPE}
    PUBLIC_LIBS Vortex-Modules Vortex-Core Vortex-ScriptApi Vortex-Reflection Coral.Native Vortex-RHI Vortex-Renderer Vortex-Scene Vortex-Physics
)

target_sources(${MODULE_NAME} PUBLIC FILE_SET CXX_MODULES FILES
    CoralBackend.ixx
    ScriptBackend.ixx
    ScriptBackendRegistry.ixx
    ScriptFieldValue.ixx
    ScriptSceneSystem.ixx
)
