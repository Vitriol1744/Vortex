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
    ScriptEngine.ixx
    ScriptFieldValue.ixx
    ScriptInstance.ixx
    ScriptSceneSystem.ixx
)

# --- Vortex-ScriptCore (C#) ---------------------------------------------------
# The managed half of the bindings: its Native.* delegate signatures must match
# the thunks Vortex-Reflection generates, so build it with the engine instead
# of by hand. Output goes to DotNet/ (the csproj's OutputPath), where the
# engine loads it from.
option(VT_BUILD_SCRIPT_CORE "Build Vortex-ScriptCore.dll with dotnet as part of the engine" ON)
find_program(VT_DOTNET_EXE NAMES dotnet)

if (VT_BUILD_SCRIPT_CORE AND VT_DOTNET_EXE)
    set(SCRIPT_CORE_DIR ${CMAKE_SOURCE_DIR}/Vortex-ScriptCore)
    set(SCRIPT_CORE_OUT ${CMAKE_SOURCE_DIR}/DotNet)
    set(SCRIPT_CORE_DLL ${SCRIPT_CORE_OUT}/Vortex-ScriptCore.dll)

    file(GLOB_RECURSE SCRIPT_CORE_SOURCES CONFIGURE_DEPENDS ${SCRIPT_CORE_DIR}/Source/*.cs)

    # dotnet leaves the dll alone when nothing changed; the touch keeps it
    # newer than its inputs so the step doesn't rerun on every build.
    add_custom_command(
        OUTPUT ${SCRIPT_CORE_DLL}
        BYPRODUCTS ${SCRIPT_CORE_OUT}/Vortex-ScriptCore.pdb
                   ${SCRIPT_CORE_OUT}/Vortex-ScriptCore.deps.json
        COMMAND ${VT_DOTNET_EXE} build ${SCRIPT_CORE_DIR}/Vortex-ScriptCore.csproj
                -c $<IF:$<CONFIG:Debug>,Debug,Release> --nologo -v q
        COMMAND ${CMAKE_COMMAND} -E touch ${SCRIPT_CORE_DLL}
        DEPENDS ${SCRIPT_CORE_SOURCES}
                ${SCRIPT_CORE_DIR}/Vortex-ScriptCore.csproj
                ${SCRIPT_CORE_OUT}/Coral.Managed.dll
        WORKING_DIRECTORY ${SCRIPT_CORE_DIR}
        COMMENT "Building Vortex-ScriptCore (C#)"
        VERBATIM
    )
    add_custom_target(Vortex-ScriptCore-Managed DEPENDS ${SCRIPT_CORE_DLL})
    add_dependencies(${MODULE_NAME} Vortex-ScriptCore-Managed)
elseif (VT_BUILD_SCRIPT_CORE)
    message(WARNING "dotnet not found: Vortex-ScriptCore.dll won't be rebuilt, using the one in DotNet/")
endif ()
