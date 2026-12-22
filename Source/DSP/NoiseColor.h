#pragma once
#include "Simd.h"

namespace noise80::dsp
{
/** Constant dB/octave spectral tilt.

    A chain of (s + wz) / (s + wp) sections with fixed, log-spaced poles. Only the zeros move,
    so changing the slope just changes a mix gain: the filter states stay valid and
    modulation cannot click or become unstable. 0 dB at 1 kHz. */
class SpectralTilt
{
public:
    static constexpr int kSections = 8;
    void prepare (double sampleRate, float lowHz, float highHz) noexcept;
    void reset() noexcept;
    void setSlope (float dbPerOctave) noexcept;
    float getSlope() const noexcept { return slope; }
    void process (float* left, float* right, int numSamples) noexcept;
    /** Power response for a pre-warped frequency tan (pi f / fs). */
    float powerAt (float warpedFrequency) const noexcept;

private:
    float a[kSections] {};          // TPT one-pole coefficient g / (1 + g)
    float warped[kSections] {};     // tan (pi f / fs)
    float mix[kSections] {};
    F4 state[kSections];            // lanes: left, right
    float spacing = 2.0f, refWarped = 0.0f, gain = 1.0f, lastGain = 1.0f, slope = 1000.0f;
};

/** COLOR control: -1..+1 maps to -9..+9 dB/oct, with loudness compensation for the chosen source. */
class NoiseColor
{
public:
    static constexpr float kMaxSlope = 9.0f, kFlatBelowHz = 50.0f;
    void prepare (double sampleRate) noexcept;
    void reset() noexcept { tilt.reset(); }
    /** sourceSlope: slope already present in the signal, whose own 20 Hz-20 kHz power is normalised. */
    void set (float color, float sourceSlopeDbPerOctave) noexcept;
    void process (float* left, float* right, int numSamples) noexcept;

    /** Expected spectral density at f relative to unit-RMS white noise (as amplitude). */
    float densityAt (float hz) const noexcept;
    static float slopeFor (float color) noexcept { return kMaxSlope * std::clamp (color, -1.0f, 1.0f); }

private:
    static constexpr int kGrid = 24;
    SpectralTilt tilt;
    float fs = 48000.0f, gridWarp[kGrid] {}, gridWeight[kGrid] {}, sourceWeight[kGrid] {};
    float colorSlope = 1000.0f, sourceSlope = 0.0f, gain = 1.0f, lastGain = 1.0f, sourceNorm = 1.0f;
};

} // namespace noise80::dsp
