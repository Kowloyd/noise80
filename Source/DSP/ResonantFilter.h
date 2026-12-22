#pragma once
#include "Oversampler.h"

namespace noise80::dsp
{
/** Per-voice nonlinear core: input drive, then HP and LP 12 dB/oct ZDF state-variable filters.
    Runs at 2x below 88.2 kHz and at 1x from there up. Resonance stops short of self-oscillation,
    because the filter must not become a second, non-noise sound source. */
class ResonantFilter
{
public:
    enum class Routing { serial, parallel };
    struct Params
    {
        float hpHz = 20.0f, lpHz = 20000.0f;            // after envelope, key tracking and modulation
        float hpResonance = 0.0f, lpResonance = 0.0f;   // 0..1
        float saturation = 0.2f;                        // 0..1
        Routing routing = Routing::serial;
        float driveGain = 1.0f, driveAsymmetry = 0.0f;  // from NoiseOscillator
    };

    void prepare (double sampleRate) noexcept;
    void reset() noexcept;
    void process (const Params&, float* left, float* right, int numSamples) noexcept;

    /** Base cutoff moved by an envelope/LFO amount in octaves and by key tracking. */
    static float cutoffFor (float baseHz, float octaves, float note, float keyTracking) noexcept;
    static float qFor (float resonance01) noexcept { return 0.7071f * std::pow (28.0f, clamp01 (resonance01)); }

private:
    struct Coefs { float gHp, gLp, kHp, kLp, sat, routing, gain, asym; };
    struct State { F4 h1, h2, l1, l2; };     // lanes: left, right
    Coefs target (const Params&) const noexcept;
    double fs = 48000.0, rate = 96000.0;
    bool oversample = true, first = true;
    float dcR = 0.999f;
    Coefs now {};
    State state;
    float dcX[2] {}, dcY[2] {};
    Oversampler2x os;
};
} // namespace noise80::dsp
