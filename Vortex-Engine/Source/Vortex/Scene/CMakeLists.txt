#
# Created by v1tr10l7 on 17.09.2026. Copyright (c) 2024-2026, Szymon Zemke
# <v1tr10l7@proton.me>
#
# SPDX-License-Identifier: MIT
#
set (MODULE_NAME Vortex-Scene)
set (MODULE_TYPE STATIC)

set (SOURCES
  Actor.cpp
  Camera.cpp
  FirstPerson.cpp
  Prefab.cpp
  Scene.cpp
  SceneRenderer.cpp
  SceneSystem.cpp
)

vt_add_module(${MODULE_NAME}
    SOURCES ${SOURCES}
    TYPE ${MODULE_TYPE}
    PUBLIC_LIBS
      Vortex-Modules
      Vortex-Filesystem
      Vortex-Physics
      Vortex-Renderer
      nlohmann_json::nlohmann_json
    DEFINITIONS_PUBLIC
      GLM_FORCE_RADIANS
      GLM_FORCE_DEPTH_ZERO_TO_ONE
      GLM_ENABLE_EXPERIMENTAL
)

target_sources(Vortex-Scene PUBLIC FILE_SET CXX_MODULES FILES
    SceneSystem.ixx
    Prefab.ixx
)

# SYSTEM: entt's own warnings (e.g. the deprecated `operator"" _hs` spelling)
# mustn't fail our -Werror builds.
target_include_directories(${MODULE_NAME} SYSTEM PUBLIC
    ${VENDOR_DIR}/entt/single_include)
