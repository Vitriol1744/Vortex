/*
 * Created by v1tr10l7 on 28.11.2026.
 * Copyright (c) 2024-2026, Szymon Zemke <v1tr10l7@proton.me>
 *
 * SPDX-License-Identifier: MIT
 */
module;

#include <Vortex/Core/Types.hpp>

export module Vortex.Audio.Spatializer;

import Prism.Containers.Vector;
import Prism.Memory.Scope;
import Prism.String.StringView;
import Vortex.Audio.DSP;

/**
 * Turns a positioned mono voice into the stereo mix, on the audio thread.
 * The default pans by direction; an HRTF plugin (Steam Audio, Resonance)
 * implements the same interface and replaces it.
 *
 * Distance attenuation is not the spatializer's job: AudioDevice applies it
 * to the voice gain on the game thread, as gameplay tuning.
 */
export extern "C++"
{
    namespace Vortex
    {
        /// Where a voice is, relative to the listener.
        struct SpatialParams
        {
            /// Unit vector from the listener to the source, in listener
            /// space: +X right, +Y up, -Z forward.
            f32 Direction[3] = {0.0f, 0.0f, -1.0f};
            f32 Distance     = 0.0f;
        };

        class IAudioSpatializer
        {
          public:
            virtual ~IAudioSpatializer() = default;

            virtual StringView Name() const = 0;

            /// Before the stream starts: allocate per-voice state here.
            virtual bool       Initialize(u32 sampleRate, u32 maxVoices,
                                          u32 maxBlockFrames)
            {
                return true;
            }
            virtual void Shutdown() {}

            /// A new sound starts in `voice`: drop its old filter state.
            virtual void OnVoiceStart(u32 voice, const SpatialParams& params)
            {
            }

            /// Audio thread. Adds `frames` of `monoInput`, placed by
            /// `params`, into the interleaved stereo `stereoOutput`.
            virtual void Process(u32 voice, const SpatialParams& params,
                                 const f32* monoInput, f32* stereoOutput,
                                 u32 frames)
                = 0;
        };

        /// Equal-power panning from the direction's left/right component,
        /// with a slight cut for sounds behind the listener. Gains are
        /// smoothed per voice so moving sources don't click.
        class PanningSpatializer final : public IAudioSpatializer
        {
          public:
            StringView Name() const override { return "Panning"; }
            bool       Initialize(u32 sampleRate, u32 maxVoices,
                                  u32 maxBlockFrames) override;
            void       OnVoiceStart(u32 voice, const SpatialParams& params) override;
            void       Process(u32 voice, const SpatialParams& params,
                               const f32* monoInput, f32* stereoOutput,
                               u32 frames) override;

          private:
            struct VoiceState
            {
                DSP::SmoothedValue Left;
                DSP::SmoothedValue Right;
            };
            Vector<VoiceState> m_Voices;

            static DSP::StereoGains Gains(const SpatialParams& params);
        };

        Scope<IAudioSpatializer> CreateDefaultSpatializer();
    } // namespace Vortex
}
