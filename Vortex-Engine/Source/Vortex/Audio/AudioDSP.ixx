/*
 * Created by v1tr10l7 on 28.11.2026.
 * Copyright (c) 2024-2026, Szymon Zemke <v1tr10l7@proton.me>
 *
 * SPDX-License-Identifier: MIT
 */
module;

#include <cmath>

#include <Vortex/Core/Types.hpp>

export module Vortex.Audio.DSP;

/**
 * Small DSP building blocks for the mixer and effects. Everything here is
 * real-time safe: no allocation, no locks, no I/O.
 *
 * Gains are linear amplitude unless a name says decibels. Panning goes from
 * -1 (left) to +1 (right).
 */
export extern "C++"
{
    namespace Vortex::DSP
    {
        inline constexpr f32 kPi        = 3.14159265358979323846f;
        /// Decibels reported for silence by GainToDecibels.
        inline constexpr f32 kSilenceDb = -144.0f;

        constexpr f32        Clamp(f32 value, f32 min, f32 max)
        {
            return value < min ? min : (value > max ? max : value);
        }

        inline f32 DecibelsToGain(f32 decibels)
        {
            return std::pow(10.0f, decibels / 20.0f);
        }
        inline f32 GainToDecibels(f32 gain)
        {
            return gain > 1e-8f ? 20.0f * std::log10(gain) : kSilenceDb;
        }

        struct StereoGains
        {
            f32 Left  = 1.0f;
            f32 Right = 1.0f;
        };

        /// Equal-power pan law: constant loudness across the field, -3 dB
        /// per side at the center.
        inline StereoGains EqualPowerPan(f32 pan)
        {
            f32 angle = (Clamp(pan, -1.0f, 1.0f) + 1.0f) * 0.25f * kPi;
            return {std::cos(angle), std::sin(angle)};
        }

        /// Equal-power crossfade at `t` in [0, 1]: no dip in the middle.
        inline void EqualPowerCrossfade(f32 t, f32& fadeOut, f32& fadeIn)
        {
            f32 angle = Clamp(t, 0.0f, 1.0f) * 0.5f * kPi;
            fadeOut   = std::cos(angle);
            fadeIn    = std::sin(angle);
        }

        /// Soft saturation that stays close to linear below about -6 dBFS:
        /// keeps a hot mix from hard-clipping.
        inline f32 SoftClip(f32 x)
        {
            if (x > 1.5f) return 1.0f;
            if (x < -1.5f) return -1.0f;
            return x - (4.0f / 27.0f) * x * x * x;
        }

        /// A parameter that ramps linearly to its target, so gain or pan
        /// changes don't click ("zipper noise").
        class SmoothedValue
        {
          public:
            constexpr SmoothedValue() = default;
            constexpr explicit SmoothedValue(f32 value)
                : m_Current(value)
                , m_Target(value)
            {
            }

            /// Jumps to `value` with no ramp.
            constexpr void Reset(f32 value)
            {
                m_Current   = value;
                m_Target    = value;
                m_Step      = 0.0f;
                m_Remaining = 0;
            }

            /// Ramps to `target` over `frames` samples.
            constexpr void SetTarget(f32 target, u32 frames)
            {
                m_Target = target;
                if (frames == 0 || target == m_Current)
                {
                    Reset(target);
                    return;
                }
                m_Step      = (target - m_Current) / static_cast<f32>(frames);
                m_Remaining = frames;
            }

            constexpr f32 Next()
            {
                if (m_Remaining == 0) return m_Current;
                if (--m_Remaining == 0) m_Current = m_Target;
                else m_Current += m_Step;
                return m_Current;
            }

            constexpr f32  Current() const { return m_Current; }
            constexpr f32  Target() const { return m_Target; }
            constexpr bool IsSmoothing() const { return m_Remaining != 0; }

          private:
            f32 m_Current   = 0.0f;
            f32 m_Target    = 0.0f;
            f32 m_Step      = 0.0f;
            u32 m_Remaining = 0;
        };

        /// Second-order IIR filter (transposed direct form II), with the
        /// coefficients from the RBJ Audio EQ Cookbook. A low-pass on a
        /// voice is also the usual cheap occlusion effect.
        class Biquad
        {
          public:
            void SetLowPass(f32 sampleRate, f32 cutoff, f32 q = 0.7071f)
            {
                f32 w0 = Omega(sampleRate, cutoff), cosW0 = std::cos(w0);
                f32 alpha = std::sin(w0) / (2.0f * q);
                SetCoefficients((1.0f - cosW0) * 0.5f, 1.0f - cosW0,
                                (1.0f - cosW0) * 0.5f, 1.0f + alpha,
                                -2.0f * cosW0, 1.0f - alpha);
            }
            void SetHighPass(f32 sampleRate, f32 cutoff, f32 q = 0.7071f)
            {
                f32 w0 = Omega(sampleRate, cutoff), cosW0 = std::cos(w0);
                f32 alpha = std::sin(w0) / (2.0f * q);
                SetCoefficients((1.0f + cosW0) * 0.5f, -(1.0f + cosW0),
                                (1.0f + cosW0) * 0.5f, 1.0f + alpha,
                                -2.0f * cosW0, 1.0f - alpha);
            }

            /// Clears the filter's memory, e.g. when a voice is reused.
            void Reset() { m_Z1 = m_Z2 = 0.0f; }

            f32  Process(f32 x)
            {
                f32 y = m_B0 * x + m_Z1;
                m_Z1  = m_B1 * x - m_A1 * y + m_Z2;
                m_Z2  = m_B2 * x - m_A2 * y;
                return y;
            }

          private:
            f32 m_B0 = 1.0f, m_B1 = 0.0f, m_B2 = 0.0f;
            f32 m_A1 = 0.0f, m_A2 = 0.0f;
            f32 m_Z1 = 0.0f, m_Z2 = 0.0f;

            static f32 Omega(f32 sampleRate, f32 cutoff)
            {
                return 2.0f * kPi
                     * Clamp(cutoff, 10.0f, sampleRate * 0.49f) / sampleRate;
            }
            void SetCoefficients(f32 b0, f32 b1, f32 b2, f32 a0, f32 a1,
                                 f32 a2)
            {
                m_B0 = b0 / a0;
                m_B1 = b1 / a0;
                m_B2 = b2 / a0;
                m_A1 = a1 / a0;
                m_A2 = a2 / a0;
            }
        };

        /// dst[i] += src[i] * gain
        inline void MixInto(f32* dst, const f32* src, usize count, f32 gain)
        {
            for (usize i = 0; i < count; ++i) dst[i] += src[i] * gain;
        }

        inline void Silence(f32* dst, usize count)
        {
            for (usize i = 0; i < count; ++i) dst[i] = 0.0f;
        }
    } // namespace Vortex::DSP
}
