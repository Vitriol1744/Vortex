/*
 * Created by v1tr10l7 on 28.11.2026.
 * Copyright (c) 2024-2026, Szymon Zemke <v1tr10l7@proton.me>
 *
 * SPDX-License-Identifier: MIT
 */
module;

#include <Vortex/Core/Types.hpp>

export module Vortex.Audio.Backend;

import Prism.Containers.Vector;
import Prism.Memory.Scope;
import Prism.String.String;
import Prism.String.StringView;

/**
 * The platform layer: opens an output device, runs its audio thread, and asks
 * an IAudioRenderer (the mixer) for float buffers. Like Unreal's
 * IAudioMixerPlatformInterface, it does no mixing or DSP, so a new platform
 * (XAudio2, a console SDK) is one small class.
 *
 *   auto backend = CreateAudioBackend(AudioBackendType::eMiniaudio);
 *   backend->Initialize();
 *   backend->OpenStream(params, mixer);   // mixer : IAudioRenderer
 *   backend->StartStream();               // Render() now runs on its thread
 */
export extern "C++"
{
    namespace Vortex
    {
        enum class AudioBackendType : u8
        {
            /// Renders and discards on a timer thread: servers, tests,
            /// machines with no output device.
            eNull,
            /// miniaudio: WASAPI, CoreAudio, PipeWire/PulseAudio/ALSA, AAudio.
            eMiniaudio,
        };
        StringView ToString(AudioBackendType type);

        struct AudioDeviceInfo
        {
            /// What AudioStreamParams stores to pick this device.
            String Name;
            /// Position in its enumeration; changes as devices come and go.
            u32    Index     = 0;
            bool   IsDefault = false;
        };

        struct AudioStreamParams
        {
            u32 SampleRate      = 48000;
            /// Output channels. The mixer works in stereo and fills any
            /// channels past the second with silence.
            u32 Channels        = 2;
            /// Frames per Render() call; lower is less latency but more
            /// risk of dropouts. 0 lets the backend choose.
            u32    FramesPerBuffer = 480;
            /// AudioDeviceInfo::Name from EnumerateOutputDevices(); empty or
            /// not connected uses the system default.
            String OutputDevice{};
            /// AudioDeviceInfo::Name from EnumerateInputDevices(); empty uses
            /// the system default. Kept for capture, which isn't opened yet.
            String InputDevice{};
        };

        /// What the device actually opened with (it may differ from what
        /// was asked).
        struct AudioStreamFormat
        {
            u32 SampleRate      = 0;
            u32 Channels        = 0;
            u32 FramesPerBuffer = 0;
        };

        /// Produces audio on the backend's thread. Real-time: Render must
        /// not allocate, lock or do I/O.
        class IAudioRenderer
        {
          public:
            virtual ~IAudioRenderer() = default;

            /// Fills `frames` frames of interleaved float audio into `output`
            /// (`frames * channels` samples), all of them.
            virtual void Render(f32* output, u32 frames, u32 channels) = 0;
        };

        class IAudioBackend
        {
          public:
            virtual ~IAudioBackend() = default;

            virtual AudioBackendType        Type() const = 0;
            virtual bool                    Initialize() = 0;
            virtual void                    Shutdown()   = 0;

            /// Playback devices, for a settings menu.
            virtual Vector<AudioDeviceInfo> EnumerateOutputDevices() = 0;
            /// Capture devices (microphones), for a settings menu.
            virtual Vector<AudioDeviceInfo> EnumerateInputDevices()  = 0;

            /// `renderer` must outlive the stream.
            virtual bool OpenStream(const AudioStreamParams& params,
                                    IAudioRenderer&          renderer)
                = 0;
            virtual void              CloseStream()           = 0;
            virtual bool              StartStream()           = 0;
            virtual void              StopStream()            = 0;
            virtual bool              IsStreamRunning() const = 0;
            virtual AudioStreamFormat StreamFormat() const    = 0;
        };

        /// Null if `type` isn't available on this platform.
        Scope<IAudioBackend> CreateAudioBackend(AudioBackendType type);
    } // namespace Vortex
}
