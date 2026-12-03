#
# Created by v1tr10l7 on 28.11.2026. Copyright (c) 2024-2026, Szymon Zemke
# <v1tr10l7@proton.me>
#
# SPDX-License-Identifier: MIT
#
# Audio (Vortex.Audio). Layered like Unreal's audio mixer:
#
#   Vortex.Audio              AudioEngine API, AudioSource         game thread
#   Vortex.Audio.Device       voices, priorities, attenuation      game thread
#   Vortex.Audio.Mixer        voices -> buses -> output            audio thread
#   Vortex.Audio.Spatializer  IAudioSpatializer (panning, HRTF)    audio thread
#   Vortex.Audio.Backend      IAudioBackend: device I/O only       audio thread
#   Vortex.Audio.Clip         decoded PCM
#   Vortex.Audio.DSP          gain, panning, smoothing, filters
#
# miniaudio is used for device I/O and file decoding only, and stays private:
# its header only appears in the implementation files.
set (MODULE_NAME Vortex-Audio)
set (MODULE_TYPE STATIC)

set (SOURCES
  Audio.cpp
  AudioBackend.cpp
  AudioClip.cpp
  AudioDevice.cpp
  AudioMixer.cpp
  AudioSpatializer.cpp
  Backends/MiniaudioBackend.cpp
  Backends/MiniaudioImpl.c
  Backends/NullBackend.cpp
)

vt_add_module(${MODULE_NAME}
    SOURCES ${SOURCES}
    TYPE ${MODULE_TYPE}
    PUBLIC_LIBS
      Vortex-Modules
      Vortex-Core
    PRIVATE_INCLUDES
      ${VENDOR_DIR}/miniaudio
    # miniaudio's high-level engine, node graph and resource manager are
    # replaced by Vortex's own mixer. Every file including miniaudio.h must
    # see the same set.
    DEFINITIONS_PRIVATE
      MA_NO_ENGINE
      MA_NO_NODE_GRAPH
      MA_NO_RESOURCE_MANAGER
      MA_NO_GENERATION
)
target_sources(${MODULE_NAME} PUBLIC FILE_SET CXX_MODULES FILES
    Audio.ixx
    AudioAcoustics.ixx
    AudioBackend.ixx
    AudioClip.ixx
    AudioDevice.ixx
    AudioDSP.ixx
    AudioEventSystem.ixx
    AudioMixer.ixx
    AudioSpatializer.ixx
)

if(EMSCRIPTEN)
  # miniaudio's Web Audio backend. Without the AudioWorklet it falls back to
  # the deprecated ScriptProcessorNode; the worklet needs Wasm Workers.
  option(VT_WEB_AUDIO_WORKLET "Run miniaudio on an AudioWorklet" ON)
  if(VT_WEB_AUDIO_WORKLET)
    target_compile_definitions(${MODULE_NAME} PRIVATE MA_ENABLE_AUDIO_WORKLETS)
    target_link_options(${MODULE_NAME} INTERFACE -sAUDIO_WORKLET=1 -sWASM_WORKERS=1)
  endif()
elseif(UNIX AND NOT APPLE AND NOT ANDROID)
  # miniaudio loads its Linux backends (PipeWire, PulseAudio, ALSA, JACK)
  # with dlopen.
  target_link_libraries(${MODULE_NAME} PRIVATE ${CMAKE_DL_LIBS} pthread m)
endif()

# Optional plugins. Each is its own target, linked into Vortex-Engine when
# enabled, and defines VT_AUDIO_FMOD / VT_AUDIO_STEAM_AUDIO for its users.
option(VT_ENABLE_FMOD "Build the FMOD Studio event system (SDK not included)" OFF)
option(VT_ENABLE_STEAM_AUDIO "Build the Steam Audio spatializer and acoustics" OFF)

if(VT_ENABLE_FMOD)
  add_subdirectory(Plugins/FMOD)
endif()
if(VT_ENABLE_STEAM_AUDIO)
  add_subdirectory(Plugins/SteamAudio)
endif()
