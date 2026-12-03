/*
 * Created by v1tr10l7 on 28.11.2026.
 * Copyright (c) 2024-2026, Szymon Zemke <v1tr10l7@proton.me>
 *
 * SPDX-License-Identifier: MIT
 */
module;

#include <Vortex/Core/Types.hpp>

export module Vortex.Audio.SteamAudio.Spatializer;

import Prism.Containers.Vector;
import Prism.Memory.Scope;
import Prism.String.StringView;
import Vortex.Audio.Acoustics;
import Vortex.Audio.Spatializer;
import Vortex.Audio.SteamAudio.Acoustics;

extern "C++"
{
    struct _IPLContext_t;
    struct _IPLHRTF_t;
    struct _IPLBinauralEffect_t;
    struct _IPLDirectEffect_t;
}

/**
 * IAudioSpatializer on Steam Audio: HRTF (binaural) rendering per voice,
 * plus the direct effect (distance, air absorption, occlusion, transmission)
 * when the voice is linked to an acoustics source.
 *
 *   auto acoustics   = CreateSteamAudioAcoustics();
 *   auto spatializer = CreateSteamAudioSpatializer(acoustics.Raw());
 *   device.Initialize(settings, Move(spatializer));
 *
 * Process runs on the audio thread: effects are created in Initialize for
 * every voice, never in Process.
 */
export extern "C++"
{
    namespace Vortex
    {
        class SteamAudioSpatializer final : public IAudioSpatializer
        {
          public:
            /// `acoustics` may be null (HRTF only); otherwise it must
            /// outlive the spatializer and be initialized first.
            explicit SteamAudioSpatializer(SteamAudioAcoustics* acoustics);
            ~SteamAudioSpatializer() override;

            SteamAudioSpatializer(const SteamAudioSpatializer&)            = delete;
            SteamAudioSpatializer& operator=(const SteamAudioSpatializer&) = delete;

            StringView Name() const override;
            bool       Initialize(u32 sampleRate, u32 maxVoices,
                                  u32 maxBlockFrames) override;
            void       Shutdown() override;
            void       OnVoiceStart(u32 voice, const SpatialParams& params) override;
            void       Process(u32 voice, const SpatialParams& params,
                               const f32* monoInput, f32* stereoOutput,
                               u32 frames) override;

            /// Game thread: take occlusion and transmission for `voice` from
            /// `source`'s simulation results (invalid to stop).
            void       LinkVoiceToSource(u32 voice, AcousticSourceHandle source);

          private:
            struct VoiceEffects
            {
                _IPLBinauralEffect_t* Binaural = nullptr;
                _IPLDirectEffect_t*   Direct   = nullptr;
                AcousticSourceHandle  Source;
            };

            SteamAudioAcoustics* m_Acoustics = nullptr;
            /// Shared with m_Acoustics, or our own when there is none.
            _IPLContext_t*       m_Context   = nullptr;
            _IPLHRTF_t*          m_HRTF      = nullptr;
            Vector<VoiceEffects> m_Voices;
            /// Deinterleaved scratch buffers, sized in Initialize.
            Vector<f32>          m_Scratch;
            u32                  m_SampleRate     = 0;
            u32                  m_MaxBlockFrames = 0;
        };

        Scope<IAudioSpatializer> CreateSteamAudioSpatializer(SteamAudioAcoustics* acoustics);
    } // namespace Vortex
}
