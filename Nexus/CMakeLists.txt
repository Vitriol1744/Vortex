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
    Source/Nexus/UI/Windows/BlueprintEditorWindow.cpp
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
    Source/Nexus/UI/Windows/BlueprintEditorWindow.ixx
    Source/Nexus/UI/Windows/GameViewportWindow.ixx
)
target_include_directories(${PROJECT_NAME} PRIVATE Source)
# Vortex-Engine brings every engine module (and Prism, through Vortex-Core).
target_link_libraries(${PROJECT_NAME} PRIVATE Vortex-Engine Vortex-Warnings imgui-node-editor)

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

# Install: a self-contained editor directory (see cmake/Install.cmake)
# ------------------------------------------------------------------------------
# Nexus loads assets/ and DotNet/ relative to the working directory, and ImGui
# reads the panel layout from imgui.ini there; without one the editor starts
# with no viewport, hierarchy or inspector.
vt_install_application(${PROJECT_NAME}
    ASSETS ALL
    DIRECTORIES ${CMAKE_SOURCE_DIR}/DotNet
    FILES ${CMAKE_SOURCE_DIR}/imgui.ini)
