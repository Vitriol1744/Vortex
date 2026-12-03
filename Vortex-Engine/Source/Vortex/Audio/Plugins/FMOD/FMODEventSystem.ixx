/*
 * Created by v1tr10l7 on 28.11.2026.
 * Copyright (c) 2024-2026, Szymon Zemke <v1tr10l7@proton.me>
 *
 * SPDX-License-Identifier: MIT
 */
module;

#include <Vortex/Core/Types.hpp>

export module Vortex.Audio.FMOD;

import Prism.Containers.Vector;
import Prism.Memory.Scope;
import Prism.String.StringView;
import Prism.Utility.PathView;
import Vortex.Audio.Backend;
import Vortex.Audio.EventSystem;

// FMOD's own declarations, so its headers stay in FMODEventSystem.cpp.
extern "C++"
{
    namespace FMOD
    {
        class System;
        namespace Studio
        {
            class System;
            class Bank;
            class Bus;
            class VCA;
            class EventDescription;
            class EventInstance;
        } // namespace Studio
    } // namespace FMOD
}

/**
 * IAudioEventSystem on FMOD Studio (fmod_studio.hpp). Built only with
 * VT_ENABLE_FMOD; see Plugins/FMOD/CMakeLists.txt for getting the SDK.
 *
 * Handles map naturally to FMOD objects: an AudioEventInstance can carry the
 * FMOD::Studio::EventInstance pointer, an AudioBankHandle the Bank pointer.
 */
export extern "C++"
{
    namespace Vortex
    {
        class FMODEventSystem final : public IAudioEventSystem
        {
          public:
            FMODEventSystem();
            ~FMODEventSystem() override;

            FMODEventSystem(const FMODEventSystem&)            = delete;
            FMODEventSystem& operator=(const FMODEventSystem&) = delete;

            StringView Name() const override;

            // Lifetime
            bool Initialize(const AudioEventSystemSettings& settings) override;
            void Shutdown() override;
            void Update() override;

            // Banks
            AudioBankHandle LoadBank(PathView path, bool loadSampleData) override;
            void UnloadBank(AudioBankHandle bank) override;
            bool IsBankLoaded(AudioBankHandle bank) const override;
            void UnloadAllBanks() override;

            // Events
            void PlayOneShot(StringView               eventPath,
                             const Audio3DAttributes* attributes) override;
            AudioEventInstance CreateInstance(StringView eventPath) override;
            void Start(AudioEventInstance instance) override;
            void Stop(AudioEventInstance instance, AudioStopMode mode) override;
            void Release(AudioEventInstance instance) override;
            void KeyOff(AudioEventInstance instance) override;

            bool IsValid(AudioEventInstance instance) const override;
            AudioEventState State(AudioEventInstance instance) const override;
            bool IsOneShot(StringView eventPath) const override;
            bool Is3D(StringView eventPath) const override;
            u32  Length(StringView eventPath) const override;

            void SetPaused(AudioEventInstance instance, bool paused) override;
            void SetVolume(AudioEventInstance instance, f32 volume) override;
            void SetPitch(AudioEventInstance instance, f32 pitch) override;
            void SetTimelinePosition(AudioEventInstance instance,
                                     u32                milliseconds) override;
            u32  TimelinePosition(AudioEventInstance instance) const override;
            void Set3DAttributes(AudioEventInstance       instance,
                                 const Audio3DAttributes& attributes) override;

            // Parameters
            void SetParameter(AudioEventInstance instance, StringView name,
                              f32 value) override;
            void SetParameterLabel(AudioEventInstance instance, StringView name,
                                   StringView label) override;
            f32  Parameter(AudioEventInstance instance,
                           StringView         name) const override;
            void SetGlobalParameter(StringView name, f32 value) override;
            f32  GlobalParameter(StringView name) const override;

            // Listeners
            void SetListenerCount(u32 count) override;
            void SetListenerAttributes(u32                      listener,
                                       const Audio3DAttributes& attributes) override;

            // Mixing
            void SetBusVolume(StringView busPath, f32 volume) override;
            f32  BusVolume(StringView busPath) const override;
            void SetBusPaused(StringView busPath, bool paused) override;
            void SetBusMuted(StringView busPath, bool muted) override;
            void StopAllEvents(StringView busPath, AudioStopMode mode) override;
            void SetVCAVolume(StringView vcaPath, f32 volume) override;
            f32  VCAVolume(StringView vcaPath) const override;
            AudioEventInstance StartSnapshot(StringView snapshotPath) override;
            void StopSnapshot(AudioEventInstance snapshot,
                              AudioStopMode      mode) override;

            // Output
            Vector<AudioDeviceInfo> OutputDevices() override;
            bool SetOutputDevice(u32 index) override;
            void Suspend() override;
            void Resume() override;

            // Diagnostics
            f32  CpuUsage() const override;
            u32  PlayingChannels() const override;

            /// For FMOD features the interface doesn't cover.
            FMOD::Studio::System* StudioSystem() const;
            FMOD::System*         CoreSystem() const;

          private:
            FMOD::Studio::System* m_Studio = nullptr;
            FMOD::System*         m_Core   = nullptr;
        };

        Scope<IAudioEventSystem> CreateFMODEventSystem();
    } // namespace Vortex
}
