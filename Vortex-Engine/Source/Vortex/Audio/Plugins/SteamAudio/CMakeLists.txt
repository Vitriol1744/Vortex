#
# Created by v1tr10l7 on 28.11.2026. Copyright (c) 2024-2026, Szymon Zemke
# <v1tr10l7@proton.me>
#
# SPDX-License-Identifier: MIT
#
# Steam Audio (Apache-2.0): HRTF spatialization, occlusion, transmission,
# reflections and pathing. The prebuilt SDK release is downloaded into the
# build tree on the first configure, so no binaries live in the repository.
include(FetchContent)

set(VT_STEAM_AUDIO_VERSION 4.8.1)
FetchContent_Declare(steamaudio
    URL      https://github.com/ValveSoftware/steam-audio/releases/download/v${VT_STEAM_AUDIO_VERSION}/steamaudio_${VT_STEAM_AUDIO_VERSION}.zip
    URL_HASH SHA256=4a0aa5ec1176f38f0b0993a37c2259d9e86f27e22d5e24f83ec4c3cb9a1d5449
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)
# The zip has no CMakeLists.txt, so this only downloads and unpacks it.
message(STATUS "Steam Audio: ${VT_STEAM_AUDIO_VERSION} (downloads about 180 MB the first time)")
FetchContent_MakeAvailable(steamaudio)

# The zip has a top-level steamaudio/ directory.
set(STEAM_AUDIO_ROOT "${steamaudio_SOURCE_DIR}")
if(EXISTS "${STEAM_AUDIO_ROOT}/steamaudio/include/phonon.h")
  set(STEAM_AUDIO_ROOT "${STEAM_AUDIO_ROOT}/steamaudio")
endif()

if(WIN32)
  set(STEAM_AUDIO_LIB_DIR "${STEAM_AUDIO_ROOT}/lib/windows-x64")
  set(STEAM_AUDIO_LIBRARY "${STEAM_AUDIO_LIB_DIR}/phonon.dll")
  set(STEAM_AUDIO_IMPLIB  "${STEAM_AUDIO_LIB_DIR}/phonon.lib")
elseif(APPLE)
  set(STEAM_AUDIO_LIB_DIR "${STEAM_AUDIO_ROOT}/lib/osx")
  set(STEAM_AUDIO_LIBRARY "${STEAM_AUDIO_LIB_DIR}/libphonon.dylib")
elseif(ANDROID)
  set(STEAM_AUDIO_LIB_DIR "${STEAM_AUDIO_ROOT}/lib/android-armv8")
  set(STEAM_AUDIO_LIBRARY "${STEAM_AUDIO_LIB_DIR}/libphonon.so")
else()
  set(STEAM_AUDIO_LIB_DIR "${STEAM_AUDIO_ROOT}/lib/linux-x64")
  set(STEAM_AUDIO_LIBRARY "${STEAM_AUDIO_LIB_DIR}/libphonon.so")
endif()

if(NOT EXISTS "${STEAM_AUDIO_LIBRARY}")
  message(FATAL_ERROR "Steam Audio: no library at ${STEAM_AUDIO_LIBRARY}")
endif()

add_library(SteamAudio::phonon SHARED IMPORTED GLOBAL)
set_target_properties(SteamAudio::phonon PROPERTIES
    IMPORTED_LOCATION "${STEAM_AUDIO_LIBRARY}"
    INTERFACE_INCLUDE_DIRECTORIES "${STEAM_AUDIO_ROOT}/include"
)
if(STEAM_AUDIO_IMPLIB)
  set_target_properties(SteamAudio::phonon PROPERTIES
      IMPORTED_IMPLIB "${STEAM_AUDIO_IMPLIB}")
endif()

vt_add_module(Vortex-Audio-SteamAudio
    SOURCES
      SteamAudioAcoustics.cpp
      SteamAudioSpatializer.cpp
    TYPE STATIC
    PUBLIC_LIBS
      Vortex-Audio
    PRIVATE_LIBS
      SteamAudio::phonon
)
target_sources(Vortex-Audio-SteamAudio PUBLIC FILE_SET CXX_MODULES FILES
    SteamAudioAcoustics.ixx
    SteamAudioSpatializer.ixx
)
target_compile_definitions(Vortex-Audio-SteamAudio PUBLIC VT_AUDIO_STEAM_AUDIO=1)
message(STATUS "Audio: Steam Audio ${VT_STEAM_AUDIO_VERSION} (${STEAM_AUDIO_LIB_DIR})")
