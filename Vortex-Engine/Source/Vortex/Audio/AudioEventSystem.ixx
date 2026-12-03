/*
 * Created by v1tr10l7 on 28.11.2026.
 * Copyright (c) 2024-2026, Szymon Zemke <v1tr10l7@proton.me>
 *
 * SPDX-License-Identifier: MIT
 */
module;

#include <Vortex/Core/Types.hpp>

export module Vortex.Audio.EventSystem;

import Prism.Containers.Vector;
import Prism.String.StringView;
import Prism.Utility.PathView;
import Vortex.Audio.Backend;

/**
 * Data-driven audio at the level of middleware such as FMOD Studio or Wwise:
 * sound designers author events, parameters, buses and snapshots in their
 * tool and export banks; the game loads the banks and triggers events by
 * path ("event:/Weapons/Pistol").
 *
 *   events->LoadBank("assets/audio/Master.bank");
 *   AudioEventInstance shot = events->CreateInstance("event:/Weapons/Pistol");
 *   events->Set3DAttributes(shot, muzzle);
 *   events->Start(shot);
 *   events->Release(shot);   // frees itself once it finishes
 *   events->Update();        // every frame
 *
 * An implementation owns its own mixer and output, so it replaces
 * AudioDevice/AudioMixer/IAudioBackend rather than plugging in under them.
 */
export extern "C++"
{
    namespace Vortex
    {
        /// An opaque id from the implementation; 0 is "none".
        struct AudioBankHandle
        {
            u64            Value = 0;
            constexpr bool IsValid() const { return Value != 0; }
        };
        struct AudioEventInstance
        {
            u64            Value = 0;
            constexpr bool IsValid() const { return Value != 0; }
        };

        enum class AudioEventState : u8
        {
            eStopped,
            eStarting,
            ePlaying,
            /// Held at a sustain point until KeyOff.
            eSustaining,
            eStopping,
        };

        enum class AudioStopMode : u8
        {
            /// Lets the event play its authored release/fade.
            eAllowFadeOut,
            eImmediate,
        };

        /// Position and orientation of an event or listener, in meters, in
        /// the engine's world space (+Y up).
        struct Audio3DAttributes
        {
            f32 Position[3] = {0.0f, 0.0f, 0.0f};
            f32 Velocity[3] = {0.0f, 0.0f, 0.0f};
            f32 Forward[3]  = {0.0f, 0.0f, -1.0f};
            f32 Up[3]       = {0.0f, 1.0f, 0.0f};
        };

        struct AudioEventSystemSettings
        {
            /// Real voices mixed at once; the rest are virtualized.
            u32  MaxChannels     = 512;
            u32  SampleRate      = 48000;
            /// Lets the authoring tool connect to the running game to
            /// audition and profile (FMOD Live Update, Wwise profiler).
            bool LiveUpdate      = false;
            /// Write the middleware's own log to the engine log.
            bool VerboseLogging  = false;
            /// An index from OutputDevices(), or -1 for the default.
            i32  OutputDevice    = -1;
        };

        class IAudioEventSystem
        {
          public:
            virtual ~IAudioEventSystem() = default;

            virtual StringView Name() const = 0;

            // Lifetime -----------------------------------------------------

            virtual bool Initialize(const AudioEventSystemSettings& settings) = 0;
            virtual void Shutdown() = 0;
            /// Every frame, on the game thread.
            virtual void Update()   = 0;

            // Banks --------------------------------------------------------

            /// `loadSampleData` decodes non-streaming sounds up front instead
            /// of on first use.
            virtual AudioBankHandle LoadBank(PathView path,
                                             bool     loadSampleData = false)
                = 0;
            virtual void UnloadBank(AudioBankHandle bank)          = 0;
            virtual bool IsBankLoaded(AudioBankHandle bank) const  = 0;
            virtual void UnloadAllBanks()                          = 0;

            // Events -------------------------------------------------------

            /// Fire and forget, optionally positioned.
            virtual void PlayOneShot(StringView               eventPath,
                                     const Audio3DAttributes* attributes = nullptr)
                = 0;

            /// Invalid if the event isn't in a loaded bank.
            virtual AudioEventInstance CreateInstance(StringView eventPath) = 0;
            virtual void Start(AudioEventInstance instance) = 0;
            virtual void Stop(AudioEventInstance instance,
                              AudioStopMode      mode = AudioStopMode::eAllowFadeOut)
                = 0;
            /// The instance frees itself once stopped; the handle goes stale.
            virtual void Release(AudioEventInstance instance) = 0;
            /// Moves past a sustain point.
            virtual void KeyOff(AudioEventInstance instance)  = 0;

            virtual bool IsValid(AudioEventInstance instance) const = 0;
            virtual AudioEventState State(AudioEventInstance instance) const = 0;
            virtual bool IsOneShot(StringView eventPath) const = 0;
            virtual bool Is3D(StringView eventPath) const = 0;
            /// Length in milliseconds; 0 for looping or unknown.
            virtual u32  Length(StringView eventPath) const = 0;

            virtual void SetPaused(AudioEventInstance instance, bool paused) = 0;
            virtual void SetVolume(AudioEventInstance instance, f32 volume)  = 0;
            virtual void SetPitch(AudioEventInstance instance, f32 pitch)    = 0;
            virtual void SetTimelinePosition(AudioEventInstance instance,
                                             u32                milliseconds)
                = 0;
            virtual u32  TimelinePosition(AudioEventInstance instance) const = 0;
            virtual void Set3DAttributes(AudioEventInstance       instance,
                                         const Audio3DAttributes& attributes)
                = 0;

            // Parameters ---------------------------------------------------

            virtual void SetParameter(AudioEventInstance instance,
                                      StringView name, f32 value)
                = 0;
            /// For labeled parameters ("Surface" = "Gravel").
            virtual void SetParameterLabel(AudioEventInstance instance,
                                           StringView name, StringView label)
                = 0;
            virtual f32  Parameter(AudioEventInstance instance,
                                   StringView         name) const
                = 0;
            virtual void SetGlobalParameter(StringView name, f32 value) = 0;
            virtual f32  GlobalParameter(StringView name) const         = 0;

            // Listeners ----------------------------------------------------

            /// For split-screen; listener 0 always exists.
            virtual void SetListenerCount(u32 count) = 0;
            virtual void SetListenerAttributes(u32                      listener,
                                               const Audio3DAttributes& attributes)
                = 0;

            // Mixing -------------------------------------------------------

            /// Buses by path ("bus:/SFX"), VCAs by path ("vca:/Music").
            virtual void SetBusVolume(StringView busPath, f32 volume) = 0;
            virtual f32  BusVolume(StringView busPath) const          = 0;
            virtual void SetBusPaused(StringView busPath, bool paused) = 0;
            virtual void SetBusMuted(StringView busPath, bool muted)  = 0;
            virtual void StopAllEvents(StringView    busPath,
                                       AudioStopMode mode = AudioStopMode::eAllowFadeOut)
                = 0;
            virtual void SetVCAVolume(StringView vcaPath, f32 volume) = 0;
            virtual f32  VCAVolume(StringView vcaPath) const          = 0;

            /// Snapshots are mix states ("snapshot:/Underwater"), started and
            /// stopped like events.
            virtual AudioEventInstance StartSnapshot(StringView snapshotPath) = 0;
            virtual void StopSnapshot(AudioEventInstance snapshot,
                                      AudioStopMode mode = AudioStopMode::eAllowFadeOut)
                = 0;

            // Output -------------------------------------------------------

            virtual Vector<AudioDeviceInfo> OutputDevices() = 0;
            virtual bool SetOutputDevice(u32 index)          = 0;
            /// Pauses all output, e.g. when the window loses focus.
            virtual void Suspend()                           = 0;
            virtual void Resume()                            = 0;

            // Diagnostics --------------------------------------------------

            /// Mixer thread load, 0..100.
            virtual f32  CpuUsage() const      = 0;
            virtual u32  PlayingChannels() const = 0;
        };
    } // namespace Vortex
}
