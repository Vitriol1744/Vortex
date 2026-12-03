/*
 * Created by v1tr10l7 on 28.11.2026.
 * Copyright (c) 2024-2026, Szymon Zemke <v1tr10l7@proton.me>
 *
 * SPDX-License-Identifier: MIT
 */
#include <Vortex/Core/Types.hpp>

import Prism.Memory.Scope;
import Prism.String.StringView;
import Vortex.Audio.Backend;

namespace Vortex
{
    // Defined by each backend's file, so only this one knows them all.
    Scope<IAudioBackend> CreateNullAudioBackend();
    Scope<IAudioBackend> CreateMiniaudioBackend();

    StringView           ToString(AudioBackendType type)
    {
        switch (type)
        {
            case AudioBackendType::eNull: return "Null";
            case AudioBackendType::eMiniaudio: return "miniaudio";
        }
        return "Unknown";
    }

    Scope<IAudioBackend> CreateAudioBackend(AudioBackendType type)
    {
        switch (type)
        {
            case AudioBackendType::eNull: return CreateNullAudioBackend();
            case AudioBackendType::eMiniaudio: return CreateMiniaudioBackend();
        }
        return nullptr;
    }
} // namespace Vortex
