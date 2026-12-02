#pragma once
#include <algorithm>
#include <cmath>

namespace nexgen::dsp
{
    constexpr float pi = 3.14159265358979f;

    // 4-point Hermite interpolation for sample playback.
    inline float hermite (float xm1, float x0, float x1, float x2, float t) noexcept
    {
        const float c1 = 0.5f * (x1 - xm1);
        const float c2 = xm1 - 2.5f * x0 + 2.0f * x1 - 0.5f * x2;
        const float c3 = 0.5f * (x2 - xm1) + 1.5f * (x0 - x1);
        return ((c3 * t + c2) * t + c1) * t + x0;
    }

    // Topology-preserving-transform state variable filter (12 dB/oct). Mode: 0 LP, 1 BP, 2 HP, 3 notch.
    struct SVF
    {
        float ic1eq = 0, ic2eq = 0, k = 2, a1 = 0, a2 = 0, a3 = 0;

        void reset() noexcept { ic1eq = ic2eq = 0; }

        void set (float cutoff, float resonance01, float sampleRate) noexcept
        {
            cutoff = std::clamp (cutoff, 20.0f, 0.45f * sampleRate);
            const float g = std::tan (pi * cutoff / sampleRate);
            k  = 2.0f - 1.94f * std::clamp (resonance01, 0.0f, 1.0f);
            a1 = 1.0f / (1.0f + g * (g + k));
            a2 = g * a1;
            a3 = g * a2;
        }

        float process (float v0, int mode) noexcept
        {
            const float v3 = v0 - ic2eq;
            const float v1 = a1 * ic1eq + a2 * v3;
            const float v2 = ic2eq + a2 * ic1eq + a3 * v3;
            ic1eq = 2.0f * v1 - ic1eq;
            ic2eq = 2.0f * v2 - ic2eq;
            if (mode == 0) return v2;
            if (mode == 1) return v1;
            if (mode == 3) return v0 - k * v1;      // notch
            return v0 - k * v1 - v2;
        }
    };

    struct OnePoleLP
    {
        float z = 0, a = 0;
        void reset() noexcept { z = 0; }
        void set (float cutoff, float sampleRate) noexcept { a = std::exp (-2.0f * pi * std::min (cutoff, 0.49f * sampleRate) / sampleRate); }
        float process (float x) noexcept { z = x + a * (z - x); return z; }
    };

    struct OnePoleHP
    {
        OnePoleLP lp;
        void reset() noexcept { lp.reset(); }
        void set (float cutoff, float sampleRate) noexcept { lp.set (cutoff, sampleRate); }
        float process (float x) noexcept { return x - lp.process (x); }
    };

    inline float saturate (float x, float drive) noexcept
    {
        // drive >= 1. Normalised so a full-scale signal stays near full scale.
        return std::tanh (x * drive) / std::tanh (drive);
    }

    inline float semitonesToRatio (float st) noexcept { return std::exp2 (st / 12.0f); }
}
