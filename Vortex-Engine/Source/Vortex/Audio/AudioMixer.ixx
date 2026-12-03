/*
 * Created by v1tr10l7 on 28.11.2026.
 * Copyright (c) 2024-2026, Szymon Zemke <v1tr10l7@proton.me>
 *
 * SPDX-License-Identifier: MIT
 */
module;

#include <Vortex/Core/Types.hpp>

export module Vortex.Audio.Mixer;

import Prism.Containers.Vector;
import Prism.Utility.Atomic;
import Prism.Utility.AtomicBuiltins;
import Vortex.Audio.Backend;
import Vortex.Audio.Clip;
import Vortex.Audio.DSP;
import Vortex.Audio.Spatializer;

/**
 * The software mixer, running on the backend's audio thread:
 *
 *   voices (resample, gain, spatialize) -> buses (gain) -> master -> output
 *
 * The game thread drives it only through commands in a lock-free queue, and
 * hears back through a second queue when voices finish. Render never
 * allocates or locks. It works in stereo internally.
 *
 * Voices live in fixed slots chosen by the caller (AudioDevice). A slot's
 * generation tells a new sound from the one it replaced, so commands for a
 * sound that already ended are dropped.
 */
export extern "C++"
{
    namespace Vortex
    {
        enum class AudioBus : u8
        {
            eMaster,
            eMusic,
            eEffects,
            eVoice,
            eAmbient,
            eUI,
            eCount,
        };

        /// Single-producer, single-consumer ring of trivially copyable
        /// items, wait-free on both ends.
        template <typename T, usize Capacity>
        class SpscQueue
        {
            static_assert((Capacity & (Capacity - 1)) == 0,
                          "Capacity must be a power of two");

          public:
            bool Push(const T& item)
            {
                usize head = m_Head.Load(MemoryOrder::eRelaxed);
                if (head - m_Tail.Load(MemoryOrder::eAcquire) == Capacity)
                    return false;
                m_Items[head & (Capacity - 1)] = item;
                m_Head.Store(head + 1, MemoryOrder::eRelease);
                return true;
            }

            bool Pop(T& item)
            {
                usize tail = m_Tail.Load(MemoryOrder::eRelaxed);
                if (tail == m_Head.Load(MemoryOrder::eAcquire)) return false;
                item = m_Items[tail & (Capacity - 1)];
                m_Tail.Store(tail + 1, MemoryOrder::eRelease);
                return true;
            }

          private:
            T             m_Items[Capacity]{};
            // Apart, so the two threads don't share a cache line.
            alignas(64) Atomic<usize> m_Head = 0;
            alignas(64) Atomic<usize> m_Tail = 0;
        };

        struct MixerVoiceStart
        {
            /// Must stay alive until the voice is reported finished.
            const AudioClip* Clip    = nullptr;
            f32              Gain    = 1.0f;
            f32              Pitch   = 1.0f;
            bool             Loop    = false;
            AudioBus         Bus     = AudioBus::eEffects;
            /// Spatialized voices are mixed down to mono and placed by the
            /// spatializer; others keep their channels.
            bool             Spatial = false;
            SpatialParams    Spatialization;
        };

        class AudioMixer final : public IAudioRenderer
        {
          public:
            static constexpr u32 kMaxVoices      = 256;
            /// Render works in blocks of at most this many frames.
            static constexpr u32 kMaxBlockFrames = 512;
            /// Fade on stop, in seconds, to avoid a click.
            static constexpr f32 kStopFade       = 0.005f;

            AudioMixer()                             = default;
            AudioMixer(const AudioMixer&)            = delete;
            AudioMixer& operator=(const AudioMixer&) = delete;

            /// Before the stream starts. `spatializer` may be null (spatial
            /// voices then play centered) and must outlive the mixer.
            bool        Initialize(const AudioStreamFormat& format,
                                   u32 maxVoices, IAudioSpatializer* spatializer);
            void        Shutdown();

            // Game thread (the only producer). False if the queue is full.
            bool        StartVoice(u32 slot, u32 generation,
                                   const MixerVoiceStart& start);
            bool        StopVoice(u32 slot, u32 generation);
            bool        SetVoiceGain(u32 slot, u32 generation, f32 gain);
            bool        SetVoicePitch(u32 slot, u32 generation, f32 pitch);
            bool        SetVoiceSpatial(u32 slot, u32 generation, f32 gain,
                                        const SpatialParams& params);
            bool        SetBusGain(AudioBus bus, f32 gain);

            /// Game thread: the next voice that stopped or ran out.
            bool        PopFinishedVoice(u32& slot, u32& generation);

            inline u32  MaxVoices() const { return m_MaxVoices; }
            inline u32  SampleRate() const { return m_SampleRate; }
            /// Voices playing at the last Render.
            inline u32  ActiveVoices() const
            {
                return m_ActiveVoices.Load(MemoryOrder::eRelaxed);
            }

            /// Audio thread.
            void        Render(f32* output, u32 frames, u32 channels) override;

          private:
            enum class CommandType : u8
            {
                eStart,
                eStop,
                eGain,
                ePitch,
                eSpatial,
                eBusGain,
            };
            struct Command
            {
                CommandType     Type;
                u32             Slot       = 0;
                u32             Generation = 0;
                f32             Value      = 0.0f;
                MixerVoiceStart Start;
            };
            struct FinishedVoice
            {
                u32 Slot;
                u32 Generation;
            };

            struct Voice
            {
                const AudioClip*   Clip       = nullptr;
                u32                Generation = 0;
                f64                Position   = 0.0;
                f32                Pitch      = 1.0f;
                bool               Loop       = false;
                bool               Spatial    = false;
                bool               Stopping   = false;
                AudioBus           Bus        = AudioBus::eEffects;
                DSP::SmoothedValue Gain;
                SpatialParams      Spatialization;
            };

            static constexpr u32 kBusCount = static_cast<u32>(AudioBus::eCount);

            SpscQueue<Command, 4096>      m_Commands;
            SpscQueue<FinishedVoice, 512> m_Finished;

            Vector<Voice>                 m_Voices;
            /// Per bus, interleaved stereo, kMaxBlockFrames frames.
            Vector<f32>                   m_BusBuffers;
            Vector<f32>                   m_VoiceBuffer;
            Vector<f32>                   m_MonoBuffer;
            DSP::SmoothedValue            m_BusGains[kBusCount];
            IAudioSpatializer*            m_Spatializer  = nullptr;
            u32                           m_MaxVoices    = 0;
            u32                           m_SampleRate   = 0;
            u32                           m_RampFrames   = 0;
            Atomic<u32>                   m_ActiveVoices = 0;

            bool  Send(const Command& command);
            void  ProcessCommands();
            void  Finish(u32 slot);
            void  RenderBlock(f32* output, u32 frames, u32 channels);
            /// Reads `frames` resampled stereo frames from `voice` into
            /// m_VoiceBuffer; false once a one-shot runs out.
            bool  ReadVoice(Voice& voice, u32 frames);
            f32*  Bus(AudioBus bus);
        };
    } // namespace Vortex
}
