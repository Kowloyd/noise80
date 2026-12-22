#pragma once
#include "EngineParams.h"

namespace noise80::dsp
{
struct StereoGain { float left = 0.0f, right = 0.0f; };

/** All level laws in one place: layer volume, pan, UPPER/LOWER balance and keyboard scaling. */
struct LayerMixer
{
    /** Leaves room for 8 notes x 2 layers before the output limiter. */
    static constexpr float kVoiceHeadroom = 0.32f;

    /** Balance keeps both layers at full level in the centre, like the CS-80 MIX lever. */
    static float balanceGain (float balance, int layer) noexcept
    {
        const float away = layer == upper ? balance : -balance;
        return away <= 0.0f ? 1.0f : std::cos (std::min (1.0f, away) * kPi * 0.5f);
    }

    /** Grows smoothly away from middle C; full effect three octaves out. */
    static float keyboardCurve (float note, float low, float high) noexcept
    {
        const float x = std::clamp ((note - 60.0f) / 36.0f, -1.0f, 1.0f);
        return x < 0.0f ? low * x * x : high * x * x;
    }

    static StereoGain gain (float volumeDb, float pan, float balance, int layer) noexcept
    {
        const float g = (volumeDb <= -60.0f ? 0.0f : dbToGain (volumeDb)) * balanceGain (balance, layer) * kVoiceHeadroom;
        const float a = (std::clamp (pan, -1.0f, 1.0f) + 1.0f) * kPi * 0.25f;
        return { g * 1.41421356f * std::cos (a), g * 1.41421356f * std::sin (a) };
    }
};

/** Last-resort protection: untouched below the ceiling, never above it. Stereo linked. */
class OutputLimiter
{
public:
    static constexpr float kCeiling = 0.98f;
    void prepare (double sampleRate) noexcept { release = 1.0f - std::exp (-1.0f / (0.12f * (float) sampleRate)); reset(); }
    void reset() noexcept { gain = 1.0f; }
    void process (float* left, float* right, int n) noexcept
    {
        for (int i = 0; i < n; ++i)
        {
            const float peak = std::max (std::abs (left[i]), std::abs (right[i]));
            gain += (1.0f - gain) * release;
            if (peak * gain > kCeiling) gain = kCeiling / peak;
            left[i] *= gain;
            right[i] *= gain;
        }
    }
    float getGain() const noexcept { return gain; }
private:
    float gain = 1.0f, release = 0.001f;
};
} // namespace noise80::dsp
