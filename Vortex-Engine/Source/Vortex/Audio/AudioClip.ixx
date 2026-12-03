/*
 * Created by v1tr10l7 on 28.11.2026.
 * Copyright (c) 2024-2026, Szymon Zemke <v1tr10l7@proton.me>
 *
 * SPDX-License-Identifier: MIT
 */
module;

#include <Vortex/Core/Types.hpp>

export module Vortex.Audio.Clip;

import Prism.Containers.Vector;
import Prism.Memory.Ref;
import Prism.Memory.RefCounted;
import Prism.String.String;
import Prism.String.StringView;
import Prism.Utility.PathView;

/**
 * A sound decoded to interleaved 32-bit float PCM, kept whole in memory.
 *
 *   auto clip = AudioClip::Load("assets/sounds/jump.wav");
 *
 * Load decodes WAV, FLAC and MP3. Clips are immutable once created, so the
 * audio thread can read them without locking. Long music should be streamed
 * instead (not implemented yet).
 */
export extern "C++"
{
    namespace Vortex
    {
        class AudioClip : public RefCounted<AudioClip>
        {
          public:
            /// Decodes `path`, keeping its sample rate and channel count.
            /// Null on failure.
            static ::Ref<AudioClip> Load(PathView path);
            /// Wraps already-decoded interleaved samples.
            static ::Ref<AudioClip> FromSamples(StringView    name,
                                                Vector<f32>&& samples,
                                                u32 channels, u32 sampleRate);

            AudioClip() = default;

            inline const String& Name() const { return m_Name; }
            /// Interleaved: frame i, channel c is Samples()[i * Channels() + c].
            inline const f32*    Samples() const { return m_Samples.Raw(); }
            inline u64           FrameCount() const { return m_FrameCount; }
            inline u32           Channels() const { return m_Channels; }
            inline u32           SampleRate() const { return m_SampleRate; }
            inline f32           Duration() const
            {
                return m_SampleRate ? static_cast<f32>(m_FrameCount)
                                          / static_cast<f32>(m_SampleRate)
                                    : 0.0f;
            }

          private:
            String      m_Name;
            Vector<f32> m_Samples;
            u64         m_FrameCount = 0;
            u32         m_Channels   = 0;
            u32         m_SampleRate = 0;
        };
    } // namespace Vortex
}
