#
# Created by v1tr10l7 on 28.11.2026. Copyright (c) 2024-2026, Szymon Zemke
# <v1tr10l7@proton.me>
#
# SPDX-License-Identifier: MIT
#
# FMOD Studio (proprietary; free under FMOD's indie terms). Its SDK can't be
# redistributed, so it is never in the repository: download "FMOD Engine"
# for your platform from https://www.fmod.com/download (an account and the
# EULA are required) and unpack it into Vortex-Engine/vendor/fmod (ignored by
# git), or point FMOD_SDK_DIR at it:
#
#   vendor/fmod/api/core/inc/fmod.hpp
#   vendor/fmod/api/studio/inc/fmod_studio.hpp
set(FMOD_SDK_DIR "${VENDOR_DIR}/fmod" CACHE PATH "Unpacked FMOD Engine SDK")

if(NOT EXISTS "${FMOD_SDK_DIR}/api/studio/inc/fmod_studio.hpp")
  message(FATAL_ERROR
    "VT_ENABLE_FMOD is ON, but there is no FMOD SDK in '${FMOD_SDK_DIR}'.\n"
    "Download the FMOD Engine SDK from https://www.fmod.com/download, unpack "
    "it there (or set FMOD_SDK_DIR), or turn VT_ENABLE_FMOD off.")
endif()

if(WIN32)
  set(FMOD_ARCH x64)
elseif(APPLE)
  set(FMOD_ARCH "")
elseif(ANDROID)
  set(FMOD_ARCH ${ANDROID_ABI})
else()
  set(FMOD_ARCH x86_64)
endif()

# Debug links FMOD's logging build of each library (the "L" suffix).
function(vt_fmod_import TARGET COMPONENT NAME)
  set(LIB_DIR "${FMOD_SDK_DIR}/api/${COMPONENT}/lib/${FMOD_ARCH}")
  add_library(${TARGET} SHARED IMPORTED GLOBAL)
  set_target_properties(${TARGET} PROPERTIES
      INTERFACE_INCLUDE_DIRECTORIES "${FMOD_SDK_DIR}/api/${COMPONENT}/inc")
  foreach(CONFIG_SUFFIX IN ITEMS "" "L")
    if(CONFIG_SUFFIX STREQUAL "L")
      set(CONFIGS DEBUG)
    else()
      set(CONFIGS RELEASE RELWITHDEBINFO MINSIZEREL)
    endif()
    foreach(CONFIG IN LISTS CONFIGS)
      if(WIN32)
        set_target_properties(${TARGET} PROPERTIES
          IMPORTED_LOCATION_${CONFIG} "${LIB_DIR}/${NAME}${CONFIG_SUFFIX}.dll"
          IMPORTED_IMPLIB_${CONFIG}   "${LIB_DIR}/${NAME}${CONFIG_SUFFIX}_vc.lib")
      elseif(APPLE)
        set_target_properties(${TARGET} PROPERTIES
          IMPORTED_LOCATION_${CONFIG} "${LIB_DIR}/lib${NAME}${CONFIG_SUFFIX}.dylib")
      else()
        set_target_properties(${TARGET} PROPERTIES
          IMPORTED_LOCATION_${CONFIG} "${LIB_DIR}/lib${NAME}${CONFIG_SUFFIX}.so")
      endif()
    endforeach()
  endforeach()
  # For configurations not listed above.
  get_target_property(RELEASE_LOCATION ${TARGET} IMPORTED_LOCATION_RELEASE)
  set_target_properties(${TARGET} PROPERTIES IMPORTED_LOCATION "${RELEASE_LOCATION}")
  if(WIN32)
    get_target_property(RELEASE_IMPLIB ${TARGET} IMPORTED_IMPLIB_RELEASE)
    set_target_properties(${TARGET} PROPERTIES IMPORTED_IMPLIB "${RELEASE_IMPLIB}")
  endif()
endfunction()

vt_fmod_import(FMOD::core   core   fmod)
vt_fmod_import(FMOD::studio studio fmodstudio)
set_property(TARGET FMOD::studio APPEND PROPERTY INTERFACE_LINK_LIBRARIES FMOD::core)

vt_add_module(Vortex-Audio-FMOD
    SOURCES
      FMODEventSystem.cpp
    TYPE STATIC
    PUBLIC_LIBS
      Vortex-Audio
    PRIVATE_LIBS
      FMOD::studio
)
target_sources(Vortex-Audio-FMOD PUBLIC FILE_SET CXX_MODULES FILES
    FMODEventSystem.ixx
)
target_compile_definitions(Vortex-Audio-FMOD PUBLIC VT_AUDIO_FMOD=1)
message(STATUS "Audio: FMOD (${FMOD_SDK_DIR})")
