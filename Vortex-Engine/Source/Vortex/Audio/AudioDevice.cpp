/*
 * Created by v1tr10l7 on 28.11.2026.
 * Copyright (c) 2024-2026, Szymon Zemke <v1tr10l7@proton.me>
 *
 * SPDX-License-Identifier: MIT
 */
#include <cmath>

#include <Vortex/Core/Log/Log.hpp>
#include <Vortex/Core/Types.hpp>

import Prism.Containers.Vector;
import Prism.Memory.Ref;
import Prism.Memory.Scope;
import Vortex.Audio.DSP;
import Vortex.Audio.Device;

namespace Vortex
{
    namespace
    {
        /// Handles pack the slot in the low bits and its generation above.
        constexpr u32 kSlotBits = 10;
        constexpr u32 kSlotMask = (1u << kSlotBits) - 1;
        static_assert(AudioMixer::kMaxVoices <= (1u << kSlotBits));

        constexpr SoundHandle MakeHandle(u32 slot, u32 generation)
        {
            return {slot | (generation << kSlotBits)};
        }

        f32 Dot(const f32 a[3], const f32 b[3])
        {
            return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
        }
        void Cross(const f32 a[3], const f32 b[3], f32 out[3])
        {
            out[0] = a[1] * b[2] - a[2] * b[1];
            out[1] = a[2] * b[0] - a[0] * b[2];
            out[2] = a[0] * b[1] - a[1] * b[0];
        }
        void Normalize(f32 v[3])
        {
            f32 length = std::sqrt(Dot(v, v));
            if (length < 1e-6f) return;
            v[0] /= length;
            v[1] /= length;
            v[2] /= length;
        }
    } // namespace

    f32 Attenuate(const AttenuationSettings& settings, f32 distance)
    {
        f32 minDistance = settings.MinDistance > 1e-3f ? settings.MinDistance : 1e-3f;
        f32 maxDistance = settings.MaxDistance > minDistance ? settings.MaxDistance
                                                             : minDistance;
        f32 d = DSP::Clamp(distance, minDistance, maxDistance);
        switch (settings.Model)
        {
            case AttenuationModel::eNone: return 1.0f;
            case AttenuationModel::eInverse:
                return minDistance
                     / (minDistance + settings.Rolloff * (d - minDistance));
            case AttenuationModel::eLinear:
                if (maxDistance <= minDistance) return 1.0f;
                return DSP::Clamp(1.0f
                                      - settings.Rolloff * (d - minDistance)
                                            / (maxDistance - minDistance),
                                  0.0f, 1.0f);
            case AttenuationModel::eExponential:
                return std::pow(d / minDistance, -settings.Rolloff);
        }
        return 1.0f;
    }

    AudioDevice::AudioDevice()
    {
        for (f32& volume : m_BusVolumes) volume = 1.0f;
    }
    AudioDevice::~AudioDevice() { Shutdown(); }

    bool AudioDevice::OpenBackend(AudioBackendType         type,
                                  const AudioStreamParams& stream)
    {
        m_Backend = CreateAudioBackend(type);
        if (m_Backend && m_Backend->Initialize()
            && m_Backend->OpenStream(stream, *m_Mixer))
            return true;
        m_Backend = nullptr;
        return false;
    }

    bool AudioDevice::Initialize(const AudioDeviceSettings& settings,
                                 Scope<IAudioSpatializer>   spatializer)
    {
        if (IsInitialized()) return true;
        m_Spatializer = spatializer ? Move(spatializer) : CreateDefaultSpatializer();
        m_Mixer       = CreateScope<AudioMixer>();

        if (!OpenBackend(settings.Backend, settings.Stream))
        {
            if (!settings.FallBackToNull
                || settings.Backend == AudioBackendType::eNull)
            {
                VtCoreErrorTag("Audio", "Can't open the {} audio backend",
                               ToString(settings.Backend));
                m_Mixer = nullptr;
                return false;
            }
            VtCoreWarnTag("Audio", "No audio output ({} failed); sounds are silent",
                          ToString(settings.Backend));
            OpenBackend(AudioBackendType::eNull, settings.Stream);
        }

        // The mixer is set up for what the device actually opened with,
        // before its thread starts calling Render.
        u32 maxVoices = settings.MaxVoices < AudioMixer::kMaxVoices
                          ? settings.MaxVoices
                          : AudioMixer::kMaxVoices;
        m_Mixer->Initialize(m_Backend->StreamFormat(), maxVoices,
                            m_Spatializer.Raw());
        m_Voices.Clear();
        m_Voices.Resize(m_Mixer->MaxVoices());
        for (u32 bus = 0; bus < static_cast<u32>(AudioBus::eCount); ++bus)
            m_Mixer->SetBusGain(static_cast<AudioBus>(bus), m_BusVolumes[bus]);

        if (!m_Backend->StartStream())
        {
            VtCoreErrorTag("Audio", "Can't start the audio stream");
            Shutdown();
            return false;
        }
        VtCoreInfoTag("Audio", "Audio ready: {}, {} voices, spatializer '{}'",
                      ToString(m_Backend->Type()), m_Mixer->MaxVoices(),
                      m_Spatializer->Name());
        return true;
    }

    void AudioDevice::Shutdown()
    {
        if (!m_Backend) return;
        // Stop the audio thread before freeing what it reads.
        m_Backend->StopStream();
        m_Backend->CloseStream();
        m_Backend->Shutdown();
        m_Backend = nullptr;
        if (m_Mixer) m_Mixer->Shutdown();
        m_Mixer = nullptr;
        m_Spatializer = nullptr;
        m_Voices.Clear();
        m_Retired.Clear();
        m_Playing = 0;
    }

    void AudioDevice::CollectFinished()
    {
        u32 slot = 0, generation = 0;
        while (m_Mixer->PopFinishedVoice(slot, generation))
        {
            if (slot >= m_Voices.Size()) continue;
            VoiceRecord& voice = m_Voices[slot];
            if (voice.Active && voice.Generation == generation)
            {
                voice.Active = false;
                voice.Clip   = nullptr;
                continue;
            }
            for (usize i = 0; i < m_Retired.Size(); ++i)
            {
                if (m_Retired[i].Slot != slot
                    || m_Retired[i].Generation != generation)
                    continue;
                m_Retired[i] = Move(m_Retired[m_Retired.Size() - 1]);
                m_Retired.PopBack();
                break;
            }
        }
    }

    void AudioDevice::Spatialize(const PlaySoundParams& params,
                                 SpatialParams& out, f32& gain) const
    {
        gain = params.Volume;
        if (!params.Spatial) return;

        // Listener basis: right = forward x up, then an orthogonal up.
        f32 forward[3] = {m_Listener.Forward[0], m_Listener.Forward[1],
                          m_Listener.Forward[2]};
        Normalize(forward);
        f32 right[3], up[3];
        Cross(forward, m_Listener.Up, right);
        Normalize(right);
        Cross(right, forward, up);

        f32 offset[3] = {params.Position[0] - m_Listener.Position[0],
                         params.Position[1] - m_Listener.Position[1],
                         params.Position[2] - m_Listener.Position[2]};
        f32 distance  = std::sqrt(Dot(offset, offset));
        out.Distance  = distance;
        if (distance > 1e-4f)
        {
            out.Direction[0] = Dot(offset, right) / distance;
            out.Direction[1] = Dot(offset, up) / distance;
            out.Direction[2] = -Dot(offset, forward) / distance;
        }
        else
        {
            // On top of the listener: straight ahead.
            out.Direction[0] = 0.0f;
            out.Direction[1] = 0.0f;
            out.Direction[2] = -1.0f;
        }
        gain *= Attenuate(params.Attenuation, distance);
    }

    void AudioDevice::SendSpatial(u32 slot, VoiceRecord& voice)
    {
        SpatialParams spatial;
        f32           gain;
        Spatialize(voice.Params, spatial, gain);
        m_Mixer->SetVoiceSpatial(slot, voice.Generation, gain, spatial);
    }

    void AudioDevice::Update()
    {
        if (!IsInitialized()) return;
        CollectFinished();

        m_Playing = 0;
        for (u32 slot = 0; slot < m_Voices.Size(); ++slot)
        {
            VoiceRecord& voice = m_Voices[slot];
            if (!voice.Active) continue;
            ++m_Playing;
            // The listener or the source may have moved.
            if (voice.Params.Spatial) SendSpatial(slot, voice);
        }
    }

    i32 AudioDevice::AllocateSlot(i32 priority)
    {
        i32 victim = -1;
        for (u32 slot = 0; slot < m_Voices.Size(); ++slot)
        {
            const VoiceRecord& voice = m_Voices[slot];
            if (!voice.Active) return static_cast<i32>(slot);
            if (voice.Params.Priority > priority) continue;
            if (victim < 0) victim = static_cast<i32>(slot);
            const VoiceRecord& current = m_Voices[victim];
            // Lowest priority first, then the oldest.
            if (voice.Params.Priority < current.Params.Priority
                || (voice.Params.Priority == current.Params.Priority
                    && voice.StartOrder < current.StartOrder))
                victim = static_cast<i32>(slot);
        }
        if (victim < 0) return -1;

        // The mixer may still read the stolen clip until it takes the
        // new start, so the clip waits in m_Retired.
        VoiceRecord& stolen = m_Voices[victim];
        m_Retired.PushBack({Move(stolen.Clip), static_cast<u32>(victim),
                            stolen.Generation});
        stolen.Active = false;
        return victim;
    }

    SoundHandle AudioDevice::Play(const ::Ref<AudioClip>& clip,
                                  const PlaySoundParams&  params)
    {
        if (!IsInitialized() || !clip) return {};
        CollectFinished();

        i32 slot = AllocateSlot(params.Priority);
        if (slot < 0) return {};

        VoiceRecord& voice = m_Voices[slot];
        voice.Clip         = clip;
        voice.Params       = params;
        voice.Generation   = (voice.Generation + 1) & (~0u >> kSlotBits);
        voice.StartOrder   = ++m_StartCounter;
        voice.Active       = true;

        MixerVoiceStart start;
        start.Clip    = voice.Clip.Raw();
        start.Pitch   = params.Pitch;
        start.Loop    = params.Loop;
        start.Bus     = params.Bus;
        start.Spatial = params.Spatial;
        Spatialize(params, start.Spatialization, start.Gain);

        if (!m_Mixer->StartVoice(slot, voice.Generation, start))
        {
            VtCoreWarnTag("Audio", "Mixer queue full, '{}' dropped",
                          clip->Name());
            voice.Active = false;
            voice.Clip   = nullptr;
            return {};
        }
        return MakeHandle(static_cast<u32>(slot), voice.Generation);
    }

    AudioDevice::VoiceRecord* AudioDevice::Find(SoundHandle sound)
    {
        if (!sound.IsValid()) return nullptr;
        u32 slot = sound.Value & kSlotMask;
        if (slot >= m_Voices.Size()) return nullptr;
        VoiceRecord& voice = m_Voices[slot];
        if (!voice.Active || voice.Generation != sound.Value >> kSlotBits)
            return nullptr;
        return &voice;
    }
    const AudioDevice::VoiceRecord* AudioDevice::Find(SoundHandle sound) const
    {
        return const_cast<AudioDevice*>(this)->Find(sound);
    }

    void AudioDevice::Stop(SoundHandle sound)
    {
        // The record stays active until the fade-out finishes.
        if (VoiceRecord* voice = Find(sound))
            m_Mixer->StopVoice(sound.Value & kSlotMask, voice->Generation);
    }

    void AudioDevice::StopAll()
    {
        for (u32 slot = 0; slot < m_Voices.Size(); ++slot)
            if (m_Voices[slot].Active)
                m_Mixer->StopVoice(slot, m_Voices[slot].Generation);
    }

    bool AudioDevice::IsPlaying(SoundHandle sound) const
    {
        return Find(sound) != nullptr;
    }

    void AudioDevice::SetVolume(SoundHandle sound, f32 volume)
    {
        VoiceRecord* voice = Find(sound);
        if (!voice) return;
        voice->Params.Volume = volume;
        u32 slot             = sound.Value & kSlotMask;
        if (voice->Params.Spatial) SendSpatial(slot, *voice);
        else m_Mixer->SetVoiceGain(slot, voice->Generation, volume);
    }

    void AudioDevice::SetPitch(SoundHandle sound, f32 pitch)
    {
        VoiceRecord* voice = Find(sound);
        if (!voice) return;
        voice->Params.Pitch = pitch;
        m_Mixer->SetVoicePitch(sound.Value & kSlotMask, voice->Generation, pitch);
    }

    void AudioDevice::SetPosition(SoundHandle sound, const f32 position[3])
    {
        VoiceRecord* voice = Find(sound);
        if (!voice) return;
        for (u32 i = 0; i < 3; ++i) voice->Params.Position[i] = position[i];
        // Sent with the next Update, together with listener changes.
    }

    void AudioDevice::SetBusVolume(AudioBus bus, f32 volume)
    {
        u32 index = static_cast<u32>(bus);
        if (index >= static_cast<u32>(AudioBus::eCount)) return;
        m_BusVolumes[index] = volume;
        if (m_Mixer) m_Mixer->SetBusGain(bus, volume);
    }

    f32 AudioDevice::BusVolume(AudioBus bus) const
    {
        u32 index = static_cast<u32>(bus);
        return index < static_cast<u32>(AudioBus::eCount) ? m_BusVolumes[index]
                                                         : 0.0f;
    }

    void AudioDevice::SetListener(const AudioListener& listener)
    {
        m_Listener = listener;
    }

    Vector<AudioDeviceInfo> AudioDevice::OutputDevices()
    {
        return m_Backend ? m_Backend->EnumerateOutputDevices()
                         : Vector<AudioDeviceInfo>{};
    }
    Vector<AudioDeviceInfo> AudioDevice::InputDevices()
    {
        return m_Backend ? m_Backend->EnumerateInputDevices()
                         : Vector<AudioDeviceInfo>{};
    }

    AudioStreamFormat AudioDevice::Format() const
    {
        return m_Backend ? m_Backend->StreamFormat() : AudioStreamFormat{};
    }

    AudioBackendType AudioDevice::BackendType() const
    {
        return m_Backend ? m_Backend->Type() : AudioBackendType::eNull;
    }
} // namespace Vortex
