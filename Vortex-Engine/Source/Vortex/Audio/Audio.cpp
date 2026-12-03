/*
 * Created by v1tr10l7 on 28.11.2026.
 * Copyright (c) 2024-2026, Szymon Zemke <v1tr10l7@proton.me>
 *
 * SPDX-License-Identifier: MIT
 */
#include <Vortex/Core/Types.hpp>

import Prism.Memory.Ref;
import Prism.Memory.Scope;
import Vortex.Audio;

namespace Vortex::AudioEngine
{
    namespace
    {
        Scope<AudioDevice> s_Device;
    } // namespace

    bool Initialize(const AudioDeviceSettings& settings)
    {
        if (s_Device) return true;
        auto device = CreateScope<AudioDevice>();
        if (!device->Initialize(settings)) return false;
        s_Device = Move(device);

        return true;
    }

    void Shutdown() { s_Device = nullptr; }

    bool IsInitialized() { return static_cast<bool>(s_Device); }

    void Update()
    {
        if (s_Device) s_Device->Update();
    }

    AudioDevice& Device() { return *s_Device; }

    SoundHandle  Play(const ::Ref<AudioClip>& clip, const PlaySoundParams& params)
    {
        return s_Device ? s_Device->Play(clip, params) : SoundHandle{};
    }

    SoundHandle PlayAt(const ::Ref<AudioClip>& clip, const f32 position[3],
                       PlaySoundParams params)
    {
        params.Spatial = true;
        for (u32 i = 0; i < 3; ++i) params.Position[i] = position[i];
        return Play(clip, params);
    }

    void Stop(SoundHandle sound)
    {
        if (s_Device) s_Device->Stop(sound);
    }
} // namespace Vortex::AudioEngine
