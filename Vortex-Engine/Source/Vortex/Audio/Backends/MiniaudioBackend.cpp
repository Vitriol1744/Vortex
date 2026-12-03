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
import Prism.Memory.Scope;
import Prism.String.String;
import Prism.String.StringView;
import Vortex.Audio.Backend;

namespace Vortex
{
    namespace
    {
        /// Device I/O through miniaudio's low-level ma_device. Its own engine
        /// and node graph are compiled out (MA_NO_ENGINE...): mixing is ours.
        class MiniaudioBackend final : public IAudioBackend
        {
          public:
            ~MiniaudioBackend() override { Shutdown(); }

            AudioBackendType Type() const override
            {
                return AudioBackendType::eMiniaudio;
            }

            bool Initialize() override
            {
                if (m_ContextReady) return true;
                if (ma_context_init(nullptr, 0, nullptr, &m_Context)
                    != MA_SUCCESS)
                {
                    VtCoreErrorTag("Audio", "miniaudio: no audio backend");
                    return false;
                }
                m_ContextReady = true;
                VtCoreInfoTag("Audio", "miniaudio {}: using {}",
                              MA_VERSION_STRING,
                              ma_get_backend_name(m_Context.backend));
                return true;
            }

            void Shutdown() override
            {
                CloseStream();
                if (!m_ContextReady) return;
                ma_context_uninit(&m_Context);
                m_ContextReady = false;
            }

            Vector<AudioDeviceInfo> EnumerateOutputDevices() override
            {
                if (!RefreshDevices()) return {};
                return ToDeviceInfos(m_OutputDevices);
            }
            Vector<AudioDeviceInfo> EnumerateInputDevices() override
            {
                if (!RefreshDevices()) return {};
                return ToDeviceInfos(m_InputDevices);
            }

            bool OpenStream(const AudioStreamParams& params,
                            IAudioRenderer&          renderer) override
            {
                if (!Initialize()) return false;
                CloseStream();

                ma_device_config config
                    = ma_device_config_init(ma_device_type_playback);

                config.playback.format     = ma_format_f32;
                config.playback.channels   = params.Channels;
                config.sampleRate          = params.SampleRate;
                config.periodSizeInFrames  = params.FramesPerBuffer;
                config.dataCallback        = &DataCallback;
                config.pUserData           = &renderer;
                // Denormals make quiet tails very slow to process.
                config.noDisableDenormals  = MA_FALSE;
                config.noPreSilencedOutputBuffer = MA_TRUE;

                // Looked up by name: indices shift as devices are plugged in.
                // ma_device_init copies the id, so pointing into the list is
                // fine.
                RefreshDevices();
                config.playback.pDeviceID
                    = FindDevice(m_OutputDevices, params.OutputDevice.View());
                if (!params.OutputDevice.Empty() && !config.playback.pDeviceID)
                    VtCoreWarnTag("Audio",
                                  "Output '{}' isn't connected; using the default",
                                  params.OutputDevice);

                if (ma_device_init(&m_Context, &config, &m_Device) != MA_SUCCESS)
                {
                    VtCoreErrorTag("Audio", "miniaudio: can't open the output device");
                    return false;
                }
                m_DeviceReady = true;
                VtCoreInfoTag("Audio", "Output '{}': {} Hz, {} channels, {} frames",
                              m_Device.playback.name, m_Device.sampleRate,
                              m_Device.playback.channels,
                              m_Device.playback.internalPeriodSizeInFrames);
                return true;
            }

            void CloseStream() override
            {
                if (!m_DeviceReady) return;
                ma_device_uninit(&m_Device);
                m_DeviceReady = false;
            }

            bool StartStream() override
            {
                return m_DeviceReady && ma_device_start(&m_Device) == MA_SUCCESS;
            }
            void StopStream() override
            {
                if (m_DeviceReady) ma_device_stop(&m_Device);
            }
            bool IsStreamRunning() const override
            {
                return m_DeviceReady && ma_device_is_started(&m_Device);
            }

            AudioStreamFormat StreamFormat() const override
            {
                if (!m_DeviceReady) return {};
                return {m_Device.sampleRate, m_Device.playback.channels,
                        m_Device.playback.internalPeriodSizeInFrames};
            }

          private:
            ma_context         m_Context{};
            ma_device          m_Device{};
            bool               m_ContextReady = false;
            bool               m_DeviceReady  = false;
            Vector<ma_device_info> m_OutputDevices;
            Vector<ma_device_info> m_InputDevices;

            /// Null (the system default) when `name` is empty or missing.
            static const ma_device_id* FindDevice(const Vector<ma_device_info>& devices,
                                                  StringView                    name)
            {
                if (name.Empty()) return nullptr;
                for (const auto& device : devices)
                    if (StringView(device.name) == name) return &device.id;
                return nullptr;
            }
            static Vector<AudioDeviceInfo>
            ToDeviceInfos(const Vector<ma_device_info>& devices)
            {
                Vector<AudioDeviceInfo> infos;
                for (usize i = 0; i < devices.Size(); ++i)
                {
                    AudioDeviceInfo info;
                    info.Name      = String(devices[i].name);
                    info.Index     = static_cast<u32>(i);
                    info.IsDefault = devices[i].isDefault;
                    infos.PushBack(Move(info));
                }
                return infos;
            }
            bool RefreshDevices()
            {
                if (!m_ContextReady) return false;
                ma_device_info* playback      = nullptr;
                ma_uint32       playbackCount = 0;
                ma_device_info* capture       = nullptr;
                ma_uint32       captureCount  = 0;
                if (ma_context_get_devices(&m_Context, &playback, &playbackCount,
                                           &capture, &captureCount)
                    != MA_SUCCESS)
                    return false;
                m_OutputDevices.Clear();
                m_InputDevices.Clear();
                for (ma_uint32 i = 0; i < playbackCount; ++i)
                    m_OutputDevices.PushBack(playback[i]);
                for (ma_uint32 i = 0; i < captureCount; ++i)
                    m_InputDevices.PushBack(capture[i]);
                return true;
            }

            static void DataCallback(ma_device* device, void* output,
                                     const void*, ma_uint32 frames)
            {
                auto* renderer = static_cast<IAudioRenderer*>(device->pUserData);
                renderer->Render(static_cast<f32*>(output), frames,
                                 device->playback.channels);
            }
        };
    } // namespace

    Scope<IAudioBackend> CreateMiniaudioBackend()
    {
        return CreateScope<MiniaudioBackend>();
    }
} // namespace Vortex
