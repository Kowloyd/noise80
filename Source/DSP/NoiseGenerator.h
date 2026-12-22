#pragma once
#include "NoiseColor.h"
#include "Random.h"

namespace noise80::dsp
{
enum class NoiseType { white, pink, brown, blue, violet, tuned };
inline constexpr int kNumNoiseTypes = 6;

/** Stereo noise source: two independent streams, equal 20 Hz-20 kHz power for every type and sample rate.

    DENSITY thins the white excitation into separate grains before it is coloured. */
class NoiseGenerator
{
public:
    void prepare (double sampleRate) noexcept;
    void reset (uint64_t seed) noexcept;
    void setType (NoiseType) noexcept;
    void setDensity (float density01) noexcept;
    NoiseType getType() const noexcept { return type; }
    void process (float* left, float* right, int numSamples) noexcept;

    static float slopeOf (NoiseType) noexcept;   // dB/oct

private:
    float levelFor (NoiseType) const noexcept;
    double fs = 48000.0;
    NoiseType type = NoiseType::white;
    Random rng[2];
    SpectralTilt pinking;
    float levels[kNumNoiseTypes] {};
    float density = 1.0f, grainProb = 1.0f, grainGain = 1.0f;
    float brownA = 0.0f, dcA = 0.0f;
    float brown[2] {}, dc[2] {}, prev[2] {};
    // Above 88.2 kHz the source is band-limited so that ultrasonic energy cannot reach the nonlinear stages.
    bool bandLimit = false;
    float b0[2] {}, b1[2] {}, b2[2] {}, a1[2] {}, a2[2] {};
    F4 z[2][2];         // per section, lanes: left, right
};
} // namespace noise80::dsp
