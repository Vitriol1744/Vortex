/*
 * Created by v1tr10l7 on 28.11.2026.
 * Copyright (c) 2024-2026, Szymon Zemke <v1tr10l7@proton.me>
 *
 * SPDX-License-Identifier: MIT
 */
#include <Vortex/Core/Types.hpp>

import Prism.Utility.AtomicBuiltins;
import Vortex.Audio.Backend;
import Vortex.Audio.Clip;
import Vortex.Audio.DSP;
import Vortex.Audio.Mixer;
import Vortex.Audio.Spatializer;

namespace Vortex
{
    namespace
    {
        /// Ramp for gain changes and voice starts, in seconds.
        constexpr f32 kGainRamp = 0.002f;
    } // namespace

    bool AudioMixer::Initialize(const AudioStreamFormat& format, u32 maxVoices,
                                IAudioSpatializer* spatializer)
    {
        m_SampleRate  = format.SampleRate ? format.SampleRate : 48000;
        m_MaxVoices   = maxVoices < kMaxVoices ? maxVoices : kMaxVoices;
        m_Spatializer = spatializer;
        m_RampFrames  = static_cast<u32>(kGainRamp * m_SampleRate);

        m_Voices.Clear();
        m_Voices.Resize(m_MaxVoices);
        m_BusBuffers.Resize(kBusCount * kMaxBlockFrames * 2);
        m_VoiceBuffer.Resize(kMaxBlockFrames * 2);
        m_MonoBuffer.Resize(kMaxBlockFrames);
        for (auto& gain : m_BusGains) gain.Reset(1.0f);

        if (m_Spatializer
            && !m_Spatializer->Initialize(m_SampleRate, m_MaxVoices,
                                          kMaxBlockFrames))
            m_Spatializer = nullptr;
        return true;
    }

    void AudioMixer::Shutdown()
    {
        if (m_Spatializer) m_Spatializer->Shutdown();
        m_Spatializer = nullptr;
        m_Voices.Clear();
    }

    // Game thread --------------------------------------------------------

    bool AudioMixer::Send(const Command& command)
    {
        return m_Commands.Push(command);
    }

    bool AudioMixer::StartVoice(u32 slot, u32 generation,
                                const MixerVoiceStart& start)
    {
        Command command{CommandType::eStart, slot, generation};
        command.Start = start;
        return Send(command);
    }
    bool AudioMixer::StopVoice(u32 slot, u32 generation)
    {
        return Send({CommandType::eStop, slot, generation});
    }
    bool AudioMixer::SetVoiceGain(u32 slot, u32 generation, f32 gain)
    {
        return Send({CommandType::eGain, slot, generation, gain});
    }
    bool AudioMixer::SetVoicePitch(u32 slot, u32 generation, f32 pitch)
    {
        return Send({CommandType::ePitch, slot, generation, pitch});
    }
    bool AudioMixer::SetVoiceSpatial(u32 slot, u32 generation, f32 gain,
                                     const SpatialParams& params)
    {
        Command command{CommandType::eSpatial, slot, generation, gain};
        command.Start.Spatialization = params;
        return Send(command);
    }
    bool AudioMixer::SetBusGain(AudioBus bus, f32 gain)
    {
        return Send({CommandType::eBusGain, static_cast<u32>(bus), 0, gain});
    }

    bool AudioMixer::PopFinishedVoice(u32& slot, u32& generation)
    {
        FinishedVoice finished;
        if (!m_Finished.Pop(finished)) return false;
        slot       = finished.Slot;
        generation = finished.Generation;
        return true;
    }

    // Audio thread -------------------------------------------------------

    void AudioMixer::Finish(u32 slot)
    {
        Voice& voice = m_Voices[slot];
        if (!voice.Clip) return;
        // Two entries per slot, and AudioDevice drains it every update.
        m_Finished.Push({slot, voice.Generation});
        voice.Clip = nullptr;
    }

    void AudioMixer::ProcessCommands()
    {
        Command command;
        while (m_Commands.Pop(command))
        {
            if (command.Type == CommandType::eBusGain)
            {
                if (command.Slot < kBusCount)
                    m_BusGains[command.Slot].SetTarget(command.Value,
                                                       m_RampFrames);
                continue;
            }
            if (command.Slot >= m_MaxVoices) continue;
            Voice& voice = m_Voices[command.Slot];

            if (command.Type == CommandType::eStart)
            {
                // A stolen slot: report its old sound as finished first.
                Finish(command.Slot);
                const MixerVoiceStart& start = command.Start;
                if (!start.Clip || start.Clip->FrameCount() == 0)
                {
                    m_Finished.Push({command.Slot, command.Generation});
                    continue;
                }
                voice.Clip           = start.Clip;
                voice.Generation     = command.Generation;
                voice.Position       = 0.0;
                voice.Pitch          = start.Pitch;
                voice.Loop           = start.Loop;
                voice.Spatial        = start.Spatial;
                voice.Stopping       = false;
                voice.Bus            = start.Bus;
                voice.Spatialization = start.Spatialization;
                // Fade in over the ramp, so a start mid-waveform doesn't pop.
                voice.Gain.Reset(0.0f);
                voice.Gain.SetTarget(start.Gain, m_RampFrames);
                if (voice.Spatial && m_Spatializer)
                    m_Spatializer->OnVoiceStart(command.Slot,
                                                voice.Spatialization);
                continue;
            }

            if (!voice.Clip || voice.Generation != command.Generation) continue;
            switch (command.Type)
            {
                case CommandType::eStop:
                    voice.Stopping = true;
                    voice.Gain.SetTarget(
                        0.0f, static_cast<u32>(kStopFade * m_SampleRate));
                    break;
                case CommandType::eGain:
                    if (!voice.Stopping)
                        voice.Gain.SetTarget(command.Value, m_RampFrames);
                    break;
                case CommandType::ePitch: voice.Pitch = command.Value; break;
                case CommandType::eSpatial:
                    voice.Spatialization = command.Start.Spatialization;
                    if (!voice.Stopping)
                        voice.Gain.SetTarget(command.Value, m_RampFrames);
                    break;
                default: break;
            }
        }
    }

    f32* AudioMixer::Bus(AudioBus bus)
    {
        return m_BusBuffers.Raw()
             + static_cast<usize>(bus) * kMaxBlockFrames * 2;
    }

    bool AudioMixer::ReadVoice(Voice& voice, u32 frames)
    {
        const AudioClip& clip     = *voice.Clip;
        const f32*       samples  = clip.Samples();
        const u64        length   = clip.FrameCount();
        const u32        channels = clip.Channels();
        // Linear interpolation; enough for pitch shifts and rate mismatch.
        const f64        step = static_cast<f64>(clip.SampleRate())
                       / static_cast<f64>(m_SampleRate) * voice.Pitch;
        f32* out = m_VoiceBuffer.Raw();

        for (u32 i = 0; i < frames; ++i)
        {
            if (voice.Position >= static_cast<f64>(length))
            {
                if (!voice.Loop)
                {
                    DSP::Silence(out + 2 * i, 2 * (frames - i));
                    return false;
                }
                voice.Position -= static_cast<f64>(length);
            }
            u64 index = static_cast<u64>(voice.Position);
            f32 t     = static_cast<f32>(voice.Position - static_cast<f64>(index));
            u64 next  = index + 1 < length ? index + 1 : (voice.Loop ? 0 : index);

            const f32* a = samples + index * channels;
            const f32* b = samples + next * channels;
            f32 left  = a[0] + (b[0] - a[0]) * t;
            f32 right = channels > 1 ? a[1] + (b[1] - a[1]) * t : left;
            out[2 * i]     = left;
            out[2 * i + 1] = right;
            voice.Position += step;
        }
        return true;
    }

    void AudioMixer::RenderBlock(f32* output, u32 frames, u32 channels)
    {
        DSP::Silence(m_BusBuffers.Raw(), m_BusBuffers.Size());
        u32 active = 0;

        for (u32 slot = 0; slot < m_MaxVoices; ++slot)
        {
            Voice& voice = m_Voices[slot];
            if (!voice.Clip) continue;
            ++active;

            bool playing = ReadVoice(voice, frames);
            f32* source  = m_VoiceBuffer.Raw();
            for (u32 i = 0; i < frames; ++i)
            {
                f32 gain = voice.Gain.Next();
                source[2 * i] *= gain;
                source[2 * i + 1] *= gain;
            }

            f32* bus = Bus(voice.Bus);
            if (voice.Spatial && m_Spatializer)
            {
                f32* mono = m_MonoBuffer.Raw();
                for (u32 i = 0; i < frames; ++i)
                    mono[i] = 0.5f * (source[2 * i] + source[2 * i + 1]);
                m_Spatializer->Process(slot, voice.Spatialization, mono, bus,
                                       frames);
            }
            else DSP::MixInto(bus, source, 2 * frames, 1.0f);

            bool faded = voice.Stopping && !voice.Gain.IsSmoothing();
            if (!playing || faded) Finish(slot);
        }

        // Buses into master, with their gains.
        f32* master = Bus(AudioBus::eMaster);
        for (u32 b = 1; b < kBusCount; ++b)
        {
            const f32* bus = Bus(static_cast<AudioBus>(b));
            for (u32 i = 0; i < frames; ++i)
            {
                f32 gain = m_BusGains[b].Next();
                master[2 * i] += bus[2 * i] * gain;
                master[2 * i + 1] += bus[2 * i + 1] * gain;
            }
        }

        // Master gain and limiting, then into the device's channel layout.
        for (u32 i = 0; i < frames; ++i)
        {
            f32  gain  = m_BusGains[0].Next();
            f32  left  = DSP::SoftClip(master[2 * i] * gain);
            f32  right = DSP::SoftClip(master[2 * i + 1] * gain);
            f32* frame = output + static_cast<usize>(i) * channels;
            if (channels == 1)
            {
                frame[0] = 0.5f * (left + right);
                continue;
            }
            frame[0] = left;
            frame[1] = right;
            for (u32 c = 2; c < channels; ++c) frame[c] = 0.0f;
        }
        m_ActiveVoices.Store(active, MemoryOrder::eRelaxed);
    }

    void AudioMixer::Render(f32* output, u32 frames, u32 channels)
    {
        ProcessCommands();
        while (frames > 0)
        {
            u32 block = frames < kMaxBlockFrames ? frames : kMaxBlockFrames;
            RenderBlock(output, block, channels);
            output += static_cast<usize>(block) * channels;
            frames -= block;
        }
    }
} // namespace Vortex
