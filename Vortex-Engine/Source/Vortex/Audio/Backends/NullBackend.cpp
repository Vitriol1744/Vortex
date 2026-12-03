/*
 * Created by v1tr10l7 on 28.11.2026.
 * Copyright (c) 2024-2026, Szymon Zemke <v1tr10l7@proton.me>
 *
 * SPDX-License-Identifier: MIT
 */
#include <chrono>
#include <thread>

#include <Vortex/Core/Types.hpp>

import Prism.Containers.Vector;
import Prism.Memory.Scope;
import Prism.String.String;
import Prism.Utility.Atomic;
import Vortex.Audio.Backend;

namespace Vortex
{
    namespace
    {
        /// Keeps the mixer running at real-time speed with no device, so
        /// sounds still start, advance and finish (dedicated servers, tests,
        /// machines without audio hardware).
        class NullAudioBackend final : public IAudioBackend
        {
          public:
            ~NullAudioBackend() override { Shutdown(); }

            AudioBackendType Type() const override
            {
                return AudioBackendType::eNull;
            }
            bool Initialize() override { return true; }
            void Shutdown() override { CloseStream(); }

            Vector<AudioDeviceInfo> EnumerateOutputDevices() override
            {
                Vector<AudioDeviceInfo> devices;
                devices.PushBack({String("Null Output"), 0, true});
                return devices;
            }
            Vector<AudioDeviceInfo> EnumerateInputDevices() override
            {
                return {};
            }

            bool OpenStream(const AudioStreamParams& params,
                            IAudioRenderer&          renderer) override
            {
                CloseStream();
                m_Renderer = &renderer;
                m_Format   = {params.SampleRate ? params.SampleRate : 48000,
                              params.Channels ? params.Channels : 2,
                              params.FramesPerBuffer ? params.FramesPerBuffer
                                                     : 480};
                m_Buffer.Resize(m_Format.FramesPerBuffer * m_Format.Channels);
                return true;
            }

            void CloseStream() override
            {
                StopStream();
                m_Renderer = nullptr;
            }

            bool StartStream() override
            {
                if (!m_Renderer || m_Running.Load()) return m_Renderer;
                m_Running.Store(true);
                m_Thread = std::thread([this] { Run(); });
                return true;
            }

            void StopStream() override
            {
                if (!m_Running.Load()) return;
                m_Running.Store(false);
                if (m_Thread.joinable()) m_Thread.join();
            }

            bool IsStreamRunning() const override { return m_Running.Load(); }
            AudioStreamFormat StreamFormat() const override { return m_Format; }

          private:
            IAudioRenderer*   m_Renderer = nullptr;
            AudioStreamFormat m_Format;
            Vector<f32>       m_Buffer;
            Atomic<bool>      m_Running = false;
            std::thread       m_Thread;

            void              Run()
            {
                using Clock = std::chrono::steady_clock;
                auto period = std::chrono::duration_cast<Clock::duration>(
                    std::chrono::duration<f64>(
                        static_cast<f64>(m_Format.FramesPerBuffer)
                        / m_Format.SampleRate));
                auto next = Clock::now();
                while (m_Running.Load())
                {
                    m_Renderer->Render(m_Buffer.Raw(), m_Format.FramesPerBuffer,
                                       m_Format.Channels);
                    next += period;
                    std::this_thread::sleep_until(next);
                }
            }
        };
    } // namespace

    Scope<IAudioBackend> CreateNullAudioBackend()
    {
        return CreateScope<NullAudioBackend>();
    }
} // namespace Vortex
