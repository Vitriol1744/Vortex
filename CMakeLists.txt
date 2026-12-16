#
# Created by v1tr10l7 on 17.07.2024. Copyright (c) 2024-2024, Szymon Zemke
# <v1tr10l7@proton.me>
#
# SPDX-License-Identifier: MIT
#
# 3.28: C++20 named modules without the experimental gate.
cmake_minimum_required(VERSION 3.28)
project(Vortex)

# `cmake --install` builds a self-contained editor directory (see
# Nexus/CMakeLists.txt); by default it goes next to the sources, in dist/.
if(CMAKE_INSTALL_PREFIX_INITIALIZED_TO_DEFAULT)
  set(CMAKE_INSTALL_PREFIX "${CMAKE_CURRENT_SOURCE_DIR}/dist" CACHE PATH
      "Where `cmake --install` puts the editor" FORCE)
endif()

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
# Executables go to the source tree's bin/, which Nexus and Horizon run from
# (assets/ is next to it). Debug keeps bin/; other configurations get
# bin/<Config>/ so a release build doesn't overwrite the debug one.
# The web build goes to bin/Web/ (bin/Web/<Config>/) instead.
if(EMSCRIPTEN)
  set(CMAKE_RUNTIME_OUTPUT_DIRECTORY
      "${CMAKE_CURRENT_SOURCE_DIR}/bin/Web$<$<NOT:$<CONFIG:Debug>>:/$<CONFIG>>")
else()
  set(CMAKE_RUNTIME_OUTPUT_DIRECTORY
      "${CMAKE_CURRENT_SOURCE_DIR}/bin$<$<NOT:$<CONFIG:Debug>>:/$<CONFIG>>")
endif()

# Enable Hot Reload for MSVC compilers if supported.
if(POLICY CMP0141)
  cmake_policy(SET CMP0141 NEW)
  set(CMAKE_MSVC_DEBUG_INFORMATION_FORMAT
      "$<IF:$<AND:$<C_COMPILER_ID:MSVC>,$<CXX_COMPILER_ID:MSVC>>,$<$<CONFIG:Debug,RelWithDebInfo>:EditAndContinue>,$<$<CONFIG:Debug,RelWithDebInfo>:ProgramDatabase>>"
  )
endif()

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Debug CACHE STRING "Choose the type of build." FORCE)
    set_property(CACHE CMAKE_BUILD_TYPE PROPERTY STRINGS "Debug" "Release" "RelWithDebInfo" "MinSizeRel")
endif()


# ------------------------------------------------------------------------------
# Options
# ------------------------------------------------------------------------------
# Debug and RelWithDebInfo builds are sanitized unless this is turned off.
# Not on the web by default: ASan under wasm needs several GB of memory.
if(EMSCRIPTEN)
    set(VT_ASAN_DEFAULT OFF)
else()
    set(VT_ASAN_DEFAULT ON)
endif()
option(VT_ENABLE_ASAN "Build Debug/RelWithDebInfo with AddressSanitizer" ${VT_ASAN_DEFAULT})
# Tracy profiling; off by default for Release and MinSizeRel, and on the web
# (the Tracy client needs a TCP listen socket, which browsers don't have).
if(EMSCRIPTEN OR CMAKE_BUILD_TYPE STREQUAL "Release" OR CMAKE_BUILD_TYPE STREQUAL "MinSizeRel")
    set(VT_PROFILING_DEFAULT OFF)
else()
    set(VT_PROFILING_DEFAULT ON)
endif()
option(VT_ENABLE_PROFILING "Build with the Tracy profiler client" ${VT_PROFILING_DEFAULT})
# Release and MinSizeRel normally define VT_DIST, which compiles out logging
# and Vulkan error checks (shipped games). Builds handed out for testing, like
# the nightly editor, keep them: they're defined VT_RELEASE instead.
option(VT_RELEASE_LOGGING "Keep logging and Vulkan error checks in Release/MinSizeRel" OFF)
option(VT_ENABLE_WARNINGS "Build Vortex's own target with -Wall -Wextra" ON)
option(VT_WARNINGS_AS_ERRORS "Treat warnings as errors in Vortex's own targets" OFF)

# ------------------------------------------------------------------------------
# Global Platform Detection
# ------------------------------------------------------------------------------
# Emscripten first: its toolchain also sets UNIX.
if(EMSCRIPTEN)
    set(VT_PLATFORM_DEFINE VT_PLATFORM_WEB)
elseif(WIN32)
    set(VT_PLATFORM_DEFINE VT_PLATFORM_WINDOWS)
elseif(ANDROID)
    set(VT_PLATFORM_DEFINE VT_PLATFORM_ANDROID)
elseif(APPLE)
    set(VT_PLATFORM_DEFINE VT_PLATFORM_MACOS)
elseif(UNIX)
    set(VT_PLATFORM_DEFINE VT_PLATFORM_LINUX)
endif()

# Global Interface Target for Engine-Wide Configuration. Every Vortex target
# (and Nexus/Horizon, through them) gets these; PRISM_USE_NAMESPACE comes from
# the prism target itself.
add_library(Vortex-Config INTERFACE)
target_compile_definitions(Vortex-Config INTERFACE
    ${VT_PLATFORM_DEFINE}
    $<$<CONFIG:Debug>:VT_DEBUG>
    $<$<CONFIG:RelWithDebInfo>:VT_RELEASE>
    $<$<AND:$<CONFIG:Release,MinSizeRel>,$<BOOL:${VT_RELEASE_LOGGING}>>:VT_RELEASE>
    $<$<AND:$<CONFIG:Release,MinSizeRel>,$<NOT:$<BOOL:${VT_RELEASE_LOGGING}>>>:VT_DIST>
    # TODO(v1tr10l7): Vortex doesn't build with assertions disabled yet, so
    # they're on in every configuration for now.
    VT_ENABLE_ASSERTIONS
    GLM_FORCE_RADIANS
    GLM_FORCE_DEPTH_ZERO_TO_ONE
    GLM_ENABLE_EXPERIMENTAL
)

# Warning flags for Vortex's own targets only. Linked PRIVATE, so they never
# reach dependencies or games that link to the engine.
add_library (Vortex-Warnings INTERFACE)
target_compile_options(Vortex-Warnings INTERFACE
    $<$<CXX_COMPILER_ID:MSVC>:
        $<$<BOOL:${VT_ENABLE_WARNINGS}>:/W4>
        $<$<BOOL:${VT_WARNINGS_AS_ERRORS}>:/WX>>
    $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:
        # Always fatal, whatever the options say: these are real bugs.
        -Werror=return-type
        $<$<BOOL:${VT_ENABLE_WARNINGS}>:
            -Wall
            -Wextra
            -Wno-nontrivial-memcall
            -Wno-uninitialized-const-pointer
            -Wno-nullability-completeness
            -Wno-nullability-extension
            -Wno-unknown-warning-option
            -Wno-unused-variable
            -Wno-unused-parameter
            -Wno-unused-function
            -Wno-missing-field-initializers
            -Wno-nested-anon-types
            -Wno-builtin-macro-redefined
            -Wno-unused-command-line-argument
            -Wno-deprecated-literal-operator
            -Wno-variadic-macros>
        $<$<BOOL:${VT_WARNINGS_AS_ERRORS}>:-Werror>>
)

# ------------------------------------------------------------------------------
# Web (Emscripten)
# ------------------------------------------------------------------------------
# Configure with emcmake (./build.sh web). Everything is linked statically into
# one .wasm; there is no Vulkan, X11/Wayland, PhysX GPU, or .NET runtime there.
if(EMSCRIPTEN)
  message(STATUS "Platform: Web (Emscripten ${EMSCRIPTEN_VERSION})")
  # Every object, the vendored libraries included, must be built with -pthread
  # (shared memory) and the same exception model, or wasm-ld refuses to link.
  # Prism already exports -fexceptions, so JS-based exceptions it is.
  add_compile_options(-pthread -fexceptions)
  add_link_options(-pthread -fexceptions)
  set(CMAKE_EXECUTABLE_SUFFIX ".html")

  option(VT_WEB_WEBGPU "Link Emscripten's WebGPU port (emdawnwebgpu)" OFF)
  set(VT_WEB_INITIAL_MEMORY "512MB" CACHE STRING "Initial wasm heap")
  set(VT_WEB_STACK_SIZE "8MB" CACHE STRING "Main thread stack (Emscripten's default is 64KB)")
  set(VT_WEB_THREAD_POOL "8" CACHE STRING "Web Workers started up front for std::thread")

  # Link settings for every executable linking the engine (Vortex-Config
  # reaches them through every Vortex module).
  target_link_options(Vortex-Config INTERFACE
      -sALLOW_MEMORY_GROWTH=1
      -sMAXIMUM_MEMORY=4GB
      -sINITIAL_MEMORY=${VT_WEB_INITIAL_MEMORY}
      -sSTACK_SIZE=${VT_WEB_STACK_SIZE}
      -sPTHREAD_POOL_SIZE=${VT_WEB_THREAD_POOL}
      -sFORCE_FILESYSTEM=1
      -sEXIT_RUNTIME=0
      $<$<CONFIG:Debug>:-sASSERTIONS=2>
      $<$<CONFIG:Debug,RelWithDebInfo>:-gsource-map>
      $<$<BOOL:${VT_WEB_WEBGPU}>:--use-port=emdawnwebgpu>
  )
  if(VT_WEB_WEBGPU)
    target_compile_options(Vortex-Config INTERFACE --use-port=emdawnwebgpu)
  endif()
endif()

add_subdirectory(Vortex-Engine)
if (NOT ANDROID)
  add_subdirectory(Nexus)
  # The launcher downloads and installs native releases (libcurl, processes,
  # the engines directory); it has no meaning inside a browser.
  if (NOT EMSCRIPTEN)
    add_subdirectory(Horizon)
  endif ()
  # add_subdirectory(Sandbox)
endif ()
