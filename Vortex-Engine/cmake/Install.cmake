#*
#* Created by v1tr10l7 on 05.12.2026.
#* Copyright (c) 2024-2026, Szymon Zemke <v1tr10l7@proton.me>
#*
#* SPDX-License-Identifier: MIT
#*

# vt_install_application(<target>
#     [ASSETS ALL | <assets/ subdirectory>...]
#     [DIRECTORIES <dir>...]
#     [FILES <file>...])
#
# Install rules for a self-contained, relocatable application directory, in
# the install component named after the target:
#
#   cmake --install build-release --component Nexus --prefix ~/vortex
#   (or ./build.sh release -t Nexus --install [--prefix ~/vortex])
#
#   <prefix>/<target>   RUNPATH $ORIGIN/lib
#   <prefix>/lib/       every shared library it loads from outside the system
#                       directories (the engine, Prism, assimp, imgui, fmt...),
#                       RUNPATH $ORIGIN
#   <prefix>/assets/    ASSETS: all of assets/, or only the given subdirectories
#   <prefix>/...        DIRECTORIES and FILES, copied to the top level
#
# Only these components are meant to be installed: the vendored libraries
# register install rules of their own (headers, CMake packages), which a plain
# `cmake --install` would copy too.
function(vt_install_application TARGET)
  cmake_parse_arguments(ARG "" "" "ASSETS;DIRECTORIES;FILES" ${ARGN})
  if(EMSCRIPTEN OR ANDROID)
    return()
  endif()

  if(WIN32)
    set(lib_dir .)   # DLLs are found next to the executable
  else()
    set(lib_dir lib)
    set_target_properties(${TARGET} PROPERTIES INSTALL_RPATH "$ORIGIN/lib")
  endif()

  # The prefix is laid out like an application bundle, not a Unix tree: the
  # executable at the top, its libraries in lib/. Refuse the system prefixes,
  # where that would scatter it (and a private libfmt) over /usr/local/lib.
  install(CODE "
    if(CMAKE_INSTALL_PREFIX MATCHES \"^/(usr|usr/local|opt)/?$\")
      message(FATAL_ERROR \"${TARGET} installs as a self-contained directory; \"
          \"pass --prefix <dir> (e.g. --prefix ~/vortex), not \${CMAKE_INSTALL_PREFIX}\")
    endif()
  " COMPONENT ${TARGET})

  install(TARGETS ${TARGET} RUNTIME DESTINATION . COMPONENT ${TARGET})

  # The shared libraries it loads, found the way the loader finds them (from
  # the build tree's executable, through its RUNPATH), direct or not. Done by
  # hand: install(RUNTIME_DEPENDENCIES) leaves out the project's own targets
  # (the engine, Prism, assimp, imgui...), expecting install(TARGETS) for each.
  install(CODE "
    set(_vt_target \"${TARGET}\")
    set(_vt_executable \"$<TARGET_FILE:${TARGET}>\")
    set(_vt_search \"${CMAKE_BINARY_DIR}/bin\")
    set(_vt_lib_dir \"${lib_dir}\")
  " COMPONENT ${TARGET})
  install(CODE [[
    file(GET_RUNTIME_DEPENDENCIES
        EXECUTABLES "${_vt_executable}"
        DIRECTORIES "${_vt_search}"
        RESOLVED_DEPENDENCIES_VAR _deps
        UNRESOLVED_DEPENDENCIES_VAR _missing
        # Windows API sets.
        PRE_EXCLUDE_REGEXES "^api-ms-" "^ext-ms-"
        # fmt is a system package on Linux (find_package), but not one every
        # distribution installs: ship it.
        POST_INCLUDE_REGEXES "libfmt"
        # Everything else from the system (libc, libstdc++, the Vulkan loader,
        # X11/Wayland, GTK, curl...) comes from the machine it runs on.
        POST_EXCLUDE_REGEXES "^/usr/" "^/lib" "^/opt/" "^/nix/"
            ".*[Ss]ystem32/.*\\.dll$")
    if(_missing)
      message(FATAL_ERROR "${_vt_target} needs libraries that can't be found: ${_missing}")
    endif()
    foreach(_dep IN LISTS _deps)
      file(INSTALL DESTINATION "${CMAKE_INSTALL_PREFIX}/${_vt_lib_dir}"
          TYPE SHARED_LIBRARY FOLLOW_SYMLINK_CHAIN FILES "${_dep}")
    endforeach()
  ]] COMPONENT ${TARGET})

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
    ]] COMPONENT ${TARGET})
  endif()

  # assets/ is loaded relative to the working directory: the application is
  # run from <prefix>.
  if(ARG_ASSETS STREQUAL "ALL")
    install(DIRECTORY ${CMAKE_SOURCE_DIR}/assets DESTINATION .
        COMPONENT ${TARGET})
  else()
    foreach(subdirectory IN LISTS ARG_ASSETS)
      install(DIRECTORY ${CMAKE_SOURCE_DIR}/assets/${subdirectory}
          DESTINATION assets COMPONENT ${TARGET})
    endforeach()
  endif()
  foreach(directory IN LISTS ARG_DIRECTORIES)
    install(DIRECTORY ${directory} DESTINATION . COMPONENT ${TARGET}
        PATTERN "*.pdb" EXCLUDE)
  endforeach()
  if(ARG_FILES)
    install(FILES ${ARG_FILES} DESTINATION . COMPONENT ${TARGET})
  endif()
endfunction()
