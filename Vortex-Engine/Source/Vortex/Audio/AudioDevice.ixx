/*
 * Created by v1tr10l7 on 28.11.2026.
 * Copyright (c) 2024-2026, Szymon Zemke <v1tr10l7@proton.me>
 *
 * SPDX-License-Identifier: MIT
 */
module;

#include <Vortex/Core/Types.hpp>

export module Vortex.Audio.Device;

import Prism.Containers.Vector;
import Prism.Memory.Ref;
import Prism.Memory.Scope;
export import Vortex.Audio.Backend;
export import Vortex.Audio.Clip;
export import Vortex.Audio.Mixer;
export import Vortex.Audio.Spatializer;

/**
 * The game-thread side of audio: owns the backend, the mixer and the
 * spatializer, and decides which sounds play.
 *
 *   AudioDevice device;
 *   device.Initialize({});
 *   SoundHandle shot = device.Play(clip, {.Spatial = true, .Position = {..}});
 *   device.SetListener(cameraListener);
 *   device.Update();   // every frame
 *
 * It keeps every playing clip alive until the mixer reports the voice
 * finished, applies distance attenuation, turns world positions into
 * listener-space directions, and steals the lowest-priority voice when all
 * are busy.
 */
export extern "C++"
{
    namespace Vortex
    {
        enum class AttenuationModel : u8
        {
            eNone,
            /// MinDistance / (MinDistance + Rolloff * (d - MinDistance))
            eInverse,
            /// Straight line from 1 at MinDistance to 0 at MaxDistance.
            eLinear,
            /// (d / MinDistance) ^ -Rolloff
            eExponential,
        };

        struct AttenuationSettings
        {
            AttenuationModel Model       = AttenuationModel::eInverse;
            /// Full volume up to here.
            f32              MinDistance = 1.0f;
            /// No further change past here.
            f32              MaxDistance = 100.0f;
            f32              Rolloff     = 1.0f;
        };

        /// Gain at `distance` meters.
        f32 Attenuate(const AttenuationSettings& settings, f32 distance);

        struct AudioListener
        {
            f32 Position[3] = {0.0f, 0.0f, 0.0f};
            f32 Forward[3]  = {0.0f, 0.0f, -1.0f};
            f32 Up[3]       = {0.0f, 1.0f, 0.0f};
        };

        struct PlaySoundParams
        {
            /// Linear gain.
            f32                 Volume   = 1.0f;
            /// Playback rate; 2 is an octave up.
            f32                 Pitch    = 1.0f;
            bool                Loop     = false;
            AudioBus            Bus      = AudioBus::eEffects;
            /// Higher keeps its voice when all are busy.
            i32                 Priority = 0;
            /// Positioned in the world (attenuated and spatialized).
            bool                Spatial  = false;
            f32                 Position[3] = {0.0f, 0.0f, 0.0f};
            AttenuationSettings Attenuation;
        };

        /// Refers to one playing sound. Goes stale (IsPlaying false) once
        /// the sound ends; a stale handle is safe to use.
        struct SoundHandle
        {
            u32                   Value = ~0u;
            constexpr bool        IsValid() const { return Value != ~0u; }
            constexpr friend bool operator==(SoundHandle, SoundHandle)
                = default;
        };

        struct AudioDeviceSettings
        {
            AudioBackendType  Backend   = AudioBackendType::eMiniaudio;
            AudioStreamParams Stream;
            u32               MaxVoices = 128;
            /// Use the Null backend when the chosen one can't open a device,
            /// so the game still runs.
            bool              FallBackToNull = true;
        };

        class AudioDevice : public NonCopyable<AudioDevice>
        {
          public:
            AudioDevice();
            ~AudioDevice();

            /// `spatializer` replaces the default panning one (e.g. HRTF).
            bool          Initialize(const AudioDeviceSettings&  settings,
                                     Scope<IAudioSpatializer>    spatializer
                                     = nullptr);
            void          Shutdown();
            inline bool   IsInitialized() const { return m_Backend != nullptr; }

            /// Every frame, on the game thread.
            void          Update();

            SoundHandle   Play(const ::Ref<AudioClip>& clip,
                               const PlaySoundParams&  params = {});
            void          Stop(SoundHandle sound);
            void          StopAll();
            bool          IsPlaying(SoundHandle sound) const;

            void          SetVolume(SoundHandle sound, f32 volume);
            void          SetPitch(SoundHandle sound, f32 pitch);
            void          SetPosition(SoundHandle sound, const f32 position[3]);

            void          SetBusVolume(AudioBus bus, f32 volume);
            f32           BusVolume(AudioBus bus) const;

            void                 SetListener(const AudioListener& listener);
            const AudioListener& Listener() const { return m_Listener; }

            Vector<AudioDeviceInfo>  OutputDevices();
            Vector<AudioDeviceInfo>  InputDevices();
            AudioStreamFormat        Format() const;
            AudioBackendType         BackendType() const;
            inline u32               PlayingVoices() const { return m_Playing; }

          private:
            struct VoiceRecord
            {
                ::Ref<AudioClip> Clip;
                PlaySoundParams  Params;
                u32              Generation = 0;
                /// When it started, to steal the oldest among equals.
                u64              StartOrder = 0;
                bool             Active     = false;
            };
            /// A clip whose slot was stolen, kept until the mixer lets go.
            struct RetiredClip
            {
                ::Ref<AudioClip> Clip;
                u32              Slot;
                u32              Generation;
            };

            Scope<IAudioBackend>     m_Backend;
            Scope<IAudioSpatializer> m_Spatializer;
            Scope<AudioMixer>        m_Mixer;
            Vector<VoiceRecord>      m_Voices;
            Vector<RetiredClip>      m_Retired;
            AudioListener            m_Listener;
            f32                      m_BusVolumes[static_cast<u32>(AudioBus::eCount)];
            u64                      m_StartCounter = 0;
            u32                      m_Playing      = 0;

            void          CollectFinished();
            VoiceRecord*  Find(SoundHandle sound);
            const VoiceRecord* Find(SoundHandle sound) const;
            i32           AllocateSlot(i32 priority);
            /// Listener-space direction and attenuated gain for a voice.
            void          Spatialize(const PlaySoundParams& params,
                                     SpatialParams& out, f32& gain) const;
            void          SendSpatial(u32 slot, VoiceRecord& voice);
            bool          OpenBackend(AudioBackendType type,
                                      const AudioStreamParams& stream);
        };
    } // namespace Vortex
}
