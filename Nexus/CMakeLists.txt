#
# Created by v1tr10l7 on 07.09.2024. Copyright (c) 2024-2024, Szymon Zemke
# <v1tr10l7@proton.me>
#
# SPDX-License-Identifier: MIT
#
cmake_minimum_required(VERSION 3.28)
project(Nexus)

# Nexus imports Prism's named modules. The C++ standard and the engine-wide
# definitions come from the top-level CMakeLists and Vortex-Config.
set(CMAKE_CXX_SCAN_FOR_MODULES ON)

set(SOURCES
    Source/Nexus/Commands.cpp
    Source/Nexus/EditorApplication.cpp
    Source/Nexus/EditorCamera.cpp
    Source/Nexus/EditorCommands.cpp
    Source/Nexus/EditorContext.cpp
    Source/Nexus/EditorLayer.cpp
    Source/Nexus/EditorPreferences.cpp
    Source/Nexus/EditorProject.cpp
    Source/Nexus/EditorResources.cpp
    Source/Nexus/SceneController.cpp
    Source/Nexus/ScriptBuildService.cpp
    Source/Nexus/TestScenes.cpp
    Source/Nexus/UI/EditorWindows.cpp
    Source/Nexus/UI/Inspector.cpp
    Source/Nexus/UI/MainMenuBar.cpp
    Source/Nexus/UI/Toolbar.cpp
    Source/Nexus/UI/WindowManager.cpp
    Source/Nexus/UI/Modals/NewProjectModal.cpp
    Source/Nexus/UI/Overlays/SettingsOverlay.cpp
    Source/Nexus/UI/Windows/ConsoleWindow.cpp
    Source/Nexus/UI/Windows/ContentBrowserWindow.cpp
    Source/Nexus/UI/Windows/GameViewportWindow.cpp
    Source/Nexus/UI/Windows/SceneHierarchyWindow.cpp
    Source/Nexus/UI/Windows/SceneViewportWindow.cpp
    Source/Nexus/UI/Windows/ToolWindows.cpp
)
add_executable(${PROJECT_NAME} ${SOURCES})
target_sources(${PROJECT_NAME} PRIVATE FILE_SET CXX_MODULES FILES
    Source/Nexus/Commands.ixx
    Source/Nexus/ProjectTemplates.ixx
    Source/Nexus/TestScenes.ixx
    Source/Nexus/UI/EditorWindow.ixx
    Source/Nexus/UI/Inspector.ixx
    Source/Nexus/UI/Windows/GameViewportWindow.ixx
)
target_include_directories(${PROJECT_NAME} PRIVATE Source)
# Vortex-Engine brings every engine module (and Prism, through Vortex-Core).
target_link_libraries(${PROJECT_NAME} PRIVATE Vortex-Engine)
target_compile_options(${PROJECT_NAME} PRIVATE -Wno-nontrivial-memcall)

# ------------------------------------------------------------------------------
# Web: Nexus.html/.js/.wasm plus Nexus.data, the files Nexus reads relative to
# its working directory, packed into Emscripten's in-memory filesystem at /
# (the cwd there). Nothing written at runtime survives a reload unless it's
# moved onto IDBFS.
# ------------------------------------------------------------------------------
if(EMSCRIPTEN)
  set(NEXUS_WEB_FILES assets DotNet editorPreferences.json imgui.ini)
  foreach(_file IN LISTS NEXUS_WEB_FILES)
    if(EXISTS "${CMAKE_SOURCE_DIR}/${_file}")
      target_link_options(${PROJECT_NAME} PRIVATE
          "SHELL:--preload-file ${CMAKE_SOURCE_DIR}/${_file}@/${_file}")
      set_property(TARGET ${PROJECT_NAME} APPEND PROPERTY LINK_DEPENDS
          "${CMAKE_SOURCE_DIR}/${_file}")
    endif()
  endforeach()
  target_link_options(${PROJECT_NAME} PRIVATE -lidbfs.js)
endif()

# ------------------------------------------------------------------------------
# Install: a self-contained, relocatable editor directory
#
#   cmake --install build-release --component Nexus --prefix ~/vortex
#   (or ./build.sh release --install [--prefix ~/vortex])
#
#   <prefix>/Nexus      RUNPATH $ORIGIN/lib
#   <prefix>/lib/       every shared library Nexus loads from outside the
#                       system directories (the engine, Prism, assimp, imgui,
#                       fmt...), RUNPATH $ORIGIN
#   <prefix>/assets/    \ loaded relative to the working directory: run Nexus
#   <prefix>/DotNet/    / from <prefix>
#
# Only the Nexus component is meant to be installed: the vendored libraries
# register install rules of their own (headers, CMake packages), which a plain
# `cmake --install` would copy too.
# ------------------------------------------------------------------------------
if(NOT EMSCRIPTEN AND NOT ANDROID)
  if(WIN32)
    set(_nexus_lib_dir .)   # DLLs are found next to the executable
  else()
    set(_nexus_lib_dir lib)
    set_target_properties(${PROJECT_NAME} PROPERTIES INSTALL_RPATH "$ORIGIN/lib")
  endif()

  # The prefix is laid out like an application bundle, not a Unix tree: Nexus
  # at the top, its libraries in lib/. Refuse the system prefixes, where that
  # would scatter it (and a private libfmt) over /usr/local/lib.
  install(CODE [[
    if(CMAKE_INSTALL_PREFIX MATCHES "^/(usr|usr/local|opt)/?$")
      message(FATAL_ERROR "Nexus installs as a self-contained directory; "
          "pass --prefix <dir> (e.g. --prefix ~/vortex), not ${CMAKE_INSTALL_PREFIX}")
    endif()
  ]] COMPONENT ${PROJECT_NAME})

  install(TARGETS ${PROJECT_NAME} RUNTIME DESTINATION . COMPONENT ${PROJECT_NAME})

  # The shared libraries Nexus loads, found the way the loader finds them
  # (from the build tree's Nexus, through its RUNPATH), direct or not. Done by
  # hand: install(RUNTIME_DEPENDENCIES) leaves out the project's own targets
  # (the engine, Prism, assimp, imgui...), expecting install(TARGETS) for each.
  install(CODE "
    set(_nexus_executable \"$<TARGET_FILE:${PROJECT_NAME}>\")
    set(_nexus_search \"${CMAKE_BINARY_DIR}/bin\")
    set(_nexus_lib_dir \"${_nexus_lib_dir}\")
  " COMPONENT ${PROJECT_NAME})
  install(CODE [[
    file(GET_RUNTIME_DEPENDENCIES
        EXECUTABLES "${_nexus_executable}"
        DIRECTORIES "${_nexus_search}"
        RESOLVED_DEPENDENCIES_VAR _deps
        UNRESOLVED_DEPENDENCIES_VAR _missing
        # Windows API sets.
        PRE_EXCLUDE_REGEXES "^api-ms-" "^ext-ms-"
        # fmt is a system package on Linux (find_package), but not one every
        # distribution installs: ship it.
        POST_INCLUDE_REGEXES "libfmt"
        # Everything else from the system (libc, libstdc++, the Vulkan loader,
        # X11/Wayland, GTK...) comes from the machine it runs on.
        POST_EXCLUDE_REGEXES "^/usr/" "^/lib" "^/opt/" "^/nix/"
            ".*[Ss]ystem32/.*\\.dll$")
    if(_missing)
      message(FATAL_ERROR "Nexus needs libraries that can't be found: ${_missing}")
    endif()
    foreach(_dep IN LISTS _deps)
      file(INSTALL DESTINATION "${CMAKE_INSTALL_PREFIX}/${_nexus_lib_dir}"
          TYPE SHARED_LIBRARY FOLLOW_SYMLINK_CHAIN FILES "${_dep}")
    endforeach()
  ]] COMPONENT ${PROJECT_NAME})

  # The libraries were copied as they were built, with RUNPATHs into the build
  # tree; point them at each other instead.
  if(NOT WIN32 AND NOT APPLE)
    install(CODE [[
      file(GLOB _libs "$ENV{DESTDIR}${CMAKE_INSTALL_PREFIX}/lib/*.so*")
      foreach(_lib IN LISTS _libs)
        if(IS_SYMLINK "${_lib}")
          continue()
        endif()
        # READ_ELF leaves a variable alone when the entry is missing: don't
        # let the previous library's answer stand.
        unset(_rpath)
        unset(_runpath)
        file(READ_ELF "${_lib}" RPATH _rpath RUNPATH _runpath)
        # RPATH_SET can only rewrite an entry that exists; a library without
        # one depends on nothing outside the system.
        if(_rpath OR _runpath)
          file(RPATH_SET FILE "${_lib}" NEW_RPATH "$ORIGIN")
        endif()
      endforeach()
    ]] COMPONENT ${PROJECT_NAME})
  endif()

  install(DIRECTORY ${CMAKE_SOURCE_DIR}/assets DESTINATION .
      COMPONENT ${PROJECT_NAME})
  install(DIRECTORY ${CMAKE_SOURCE_DIR}/DotNet DESTINATION .
      COMPONENT ${PROJECT_NAME}
      PATTERN "*.pdb" EXCLUDE)
  # ImGui reads the panel layout from imgui.ini in the working directory;
  # without one the editor starts with no viewport, hierarchy or inspector.
  install(FILES ${CMAKE_SOURCE_DIR}/imgui.ini DESTINATION .
      COMPONENT ${PROJECT_NAME})
endif()
