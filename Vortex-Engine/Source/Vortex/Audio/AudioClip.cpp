/*
 * Created by v1tr10l7 on 28.11.2026.
 * Copyright (c) 2024-2026, Szymon Zemke <v1tr10l7@proton.me>
 *
 * SPDX-License-Identifier: MIT
 */
#include <miniaudio.h>

#include <Vortex/Core/Log/Log.hpp>
#include <Vortex/Core/Types.hpp>

import Prism.Containers.Vector;
import Prism.Memory.Ref;
import Prism.String.String;
import Prism.Utility.Path;
import Prism.Utility.PathView;
import Vortex.Audio.Clip;

namespace Vortex
{
    ::Ref<AudioClip> AudioClip::Load(PathView path)
    {
        Path               filePath(path);
        // Decode to float, keeping the file's own channel count and rate.
        ma_decoder_config  config = ma_decoder_config_init(ma_format_f32, 0, 0);
        ma_decoder         decoder;
        if (ma_decoder_init_file(filePath.Raw(), &config, &decoder) != MA_SUCCESS)
        {
            VtCoreErrorTag("Audio", "Can't open the sound '{}'", path);
            return nullptr;
        }

        ma_format format;
        ma_uint32 channels = 0, sampleRate = 0;
        ma_decoder_get_data_format(&decoder, &format, &channels, &sampleRate,
                                   nullptr, 0);

        // The length is only an estimate for some formats (MP3), so read
        // until the decoder runs dry.
        ma_uint64 expected = 0;
        ma_decoder_get_length_in_pcm_frames(&decoder, &expected);

        Vector<f32> samples;
        constexpr ma_uint64 kChunkFrames = 16384;
        samples.Reserve(static_cast<usize>(
            (expected ? expected : kChunkFrames) * channels));
        Vector<f32> chunk(static_cast<usize>(kChunkFrames * channels));
        for (;;)
        {
            ma_uint64 read = 0;
            ma_result result = ma_decoder_read_pcm_frames(
                &decoder, chunk.Raw(), kChunkFrames, &read);
            for (usize i = 0; i < read * channels; ++i)
                samples.PushBack(chunk[i]);
            if (result != MA_SUCCESS || read < kChunkFrames) break;
        }
        ma_decoder_uninit(&decoder);

        if (samples.Size() == 0 || channels == 0)
        {
            VtCoreErrorTag("Audio", "The sound '{}' has no audio", path);
            return nullptr;
        }
        return FromSamples(filePath.BaseName(), Move(samples),
                           channels, sampleRate);
    }

    ::Ref<AudioClip> AudioClip::FromSamples(StringView name,
                                            Vector<f32>&& samples, u32 channels,
                                            u32 sampleRate)
    {
        if (channels == 0 || sampleRate == 0) return nullptr;
        auto clip          = CreateRef<AudioClip>();
        clip->m_Name       = String(name);
        clip->m_FrameCount = samples.Size() / channels;
        clip->m_Channels   = channels;
        clip->m_SampleRate = sampleRate;
        clip->m_Samples    = Move(samples);
        return clip;
    }
} // namespace Vortex
