/*
 * Created by v1tr10l7 on 28.11.2026.
 * Copyright (c) 2024-2026, Szymon Zemke <v1tr10l7@proton.me>
 *
 * SPDX-License-Identifier: MIT
 */
module;

#include <Vortex/Core/Types.hpp>

export module Vortex.Audio;

import Prism.Memory.Ref;
export import Vortex.Audio.Acoustics;
export import Vortex.Audio.Backend;
export import Vortex.Audio.Clip;
export import Vortex.Audio.Device;
export import Vortex.Audio.DSP;
export import Vortex.Audio.EventSystem;
export import Vortex.Audio.Mixer;
export import Vortex.Audio.Spatializer;

/**
 * The engine-wide audio entry point, for gameplay code:
 *
 *   AudioEngine::Initialize();                      // once, at startup
 *   auto clip = AudioClip::Load("assets/sfx/door.wav");
 *   AudioEngine::Play(clip);                        // 2D, e.g. UI
 *   AudioEngine::PlayAt(clip, doorPosition);        // 3D
 *   AudioEngine::Update();                          // every frame
 *
 * It owns one AudioDevice. Code that needs more control (bus volumes, the
 * listener, device selection) goes through AudioEngine::Device().
 */
export extern "C++"
{
    namespace Vortex
    {
        /// What a scene actor needs to emit sound. Not registered with the
        /// scene yet: a system will start PlayOnStart sources and feed
        /// actor positions to SetPosition.
        struct AudioSource
        {
            ::Ref<AudioClip> Clip;
            PlaySoundParams  Params;
            bool             PlayOnStart = false;
            /// The sound this source is playing, if any.
            SoundHandle      Handle;
        };

        namespace AudioEngine
        {
            bool         Initialize(const AudioDeviceSettings& settings = {});
            void         Shutdown();
            bool         IsInitialized();
            void         Update();

            AudioDevice& Device();

            SoundHandle  Play(const ::Ref<AudioClip>& clip,
                              const PlaySoundParams&  params = {});
            /// Spatialized at `position`.
            SoundHandle  PlayAt(const ::Ref<AudioClip>& clip,
                                const f32 position[3],
                                PlaySoundParams params = {});
            void         Stop(SoundHandle sound);
        } // namespace AudioEngine
    } // namespace Vortex
}
