/*
 * Created by v1tr10l7 on 28.11.2026.
 * Copyright (c) 2024-2026, Szymon Zemke <v1tr10l7@proton.me>
 *
 * SPDX-License-Identifier: MIT
 */
#include <Vortex/Core/Types.hpp>

import Prism.Memory.Scope;
import Vortex.Audio.DSP;
import Vortex.Audio.Spatializer;

namespace Vortex
{
    namespace
    {
        /// Gain for a source directly behind the listener.
        constexpr f32 kBehindGain = 0.8f;
    } // namespace

    bool PanningSpatializer::Initialize(u32, u32 maxVoices, u32)
    {
        m_Voices.Clear();
        m_Voices.Resize(maxVoices);
        return true;
    }

    DSP::StereoGains PanningSpatializer::Gains(const SpatialParams& params)
    {
        // Direction[0] is already the sine of the azimuth.
        DSP::StereoGains gains = DSP::EqualPowerPan(params.Direction[0]);
        // Behind (+Z) fades toward kBehindGain: a cheap front/back cue.
        f32 behind = DSP::Clamp(params.Direction[2], 0.0f, 1.0f);
        f32 scale  = 1.0f + (kBehindGain - 1.0f) * behind;
        return {gains.Left * scale, gains.Right * scale};
    }

    void PanningSpatializer::OnVoiceStart(u32 voice, const SpatialParams& params)
    {
        if (voice >= m_Voices.Size()) return;
        DSP::StereoGains gains = Gains(params);
        m_Voices[voice].Left.Reset(gains.Left);
        m_Voices[voice].Right.Reset(gains.Right);
    }

    void PanningSpatializer::Process(u32 voice, const SpatialParams& params,
                                     const f32* monoInput, f32* stereoOutput,
                                     u32 frames)
    {
        if (voice >= m_Voices.Size()) return;
        VoiceState&      state = m_Voices[voice];
        DSP::StereoGains gains = Gains(params);
        // Re-aimed every block, so the ramp spans one block.
        state.Left.SetTarget(gains.Left, frames);
        state.Right.SetTarget(gains.Right, frames);
        for (u32 i = 0; i < frames; ++i)
        {
            stereoOutput[2 * i] += monoInput[i] * state.Left.Next();
            stereoOutput[2 * i + 1] += monoInput[i] * state.Right.Next();
        }
    }

    Scope<IAudioSpatializer> CreateDefaultSpatializer()
    {
        return CreateScope<PanningSpatializer>();
    }
} // namespace Vortex
