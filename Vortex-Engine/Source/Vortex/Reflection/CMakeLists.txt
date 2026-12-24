#
# Created by v1tr10l7 on 11.12.2026. Copyright (c) 2024-2026, Szymon Zemke
# <v1tr10l7@proton.me>
#
# SPDX-License-Identifier: MIT
#
set (MODULE_NAME Vortex-Reflection)
set (MODULE_TYPE STATIC)

set (SOURCES
    FieldStorage.cpp
    Reflection.cpp
)

vt_add_module(${MODULE_NAME}
    SOURCES ${SOURCES}
    TYPE ${MODULE_TYPE}
    PUBLIC_LIBS
      Vortex-Modules
      Vortex-Core
      Coral.Native
    DEFINITIONS_PUBLIC
      GLM_FORCE_RADIANS
      GLM_FORCE_DEPTH_ZERO_TO_ONE
      GLM_ENABLE_EXPERIMENTAL
)

target_sources(${MODULE_NAME} PUBLIC FILE_SET CXX_MODULES FILES
    FieldStorage.ixx
    Reflection.ixx
    ScriptClass.ixx
)
