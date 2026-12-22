#pragma once
#include "Simd.h"
#include "Random.h"

namespace noise80::dsp
{
enum class TonalMode { tonal, experimental };
enum class RatioSet { harmonic, bar, plate, bell, scattered };
inline constexpr int kNumRatioSets = 5;

/** Bank of complex one-pole resonators, each fed by its own noise.

        z[n] = a e^{jw} z[n-1] + sqrt(1 - a^2) w[n]

    A resonator only narrows noise around a frequency. It has no energy source: with the noise
    removed it rings down and stops. Bandwidth in Hz sets how "pitched" the result is. */
class TonalNoiseEngine
{
public:
    static constexpr int kMaxPartials = 24, kLanes = 8;

    struct Params
    {
        float f0 = 261.63f;             // resonant fundamental after tracking, tuning, glide and bend
        TonalMode mode = TonalMode::tonal;
        RatioSet ratio = RatioSet::harmonic;
        float resonance = 0.7f;         // 0..1, bandwidth
        float stability = 0.8f;         // 0..1
        float density = 0.6f;           // 0..1, number of partials
        float harmonicContent = 0.5f;   // 0..1, level of upper partials
        float harmonicBalance = 0.0f;   // -1 even only .. +1 odd only
        float inharmonicity = 0.0f;     // 0..1, stretch
        float metallic = 0.0f;          // 0..1, from CHARACTER
        float slopeDbPerOctave = 0.0f;  // source + COLOR
        float width = 0.5f;             // 0..1
        float instability = 0.0f;       // 0..1
        float leveling = 0.6f;          // 0..0.8
        float excitation = 1.0f;        // gain of the noise that feeds the resonators
        float bandwidthScale = 1.0f;    // < 1 for the TUNED source
        float formantAmount = 0.0f;     // 0..1, organic body
        float formantRatio = 1.0f;      // shift of the formants
    };

    void prepare (double sampleRate) noexcept;
    void reset (uint64_t seed) noexcept;
    /** Adds nothing: overwrites left/right with a signal of about unit RMS. numSamples <= kControlBlock. */
    void process (const Params&, float* left, float* right, int numSamples) noexcept;

    /** Exposed so the GUI and the tests use the same numbers as the audio path. */
    static float partialRatio (const Params&, int index) noexcept;
    static float stretchFor (const Params&) noexcept;
    static float fundamentalBandwidth (const Params&) noexcept;

private:
    void updateTargets (const Params&, int numSamples) noexcept;
    double fs = 48000.0;
    int activeGroups = 3;
    bool first = true;
    Random control;
    alignas (32) float re[2][kMaxPartials] {}, im[2][kMaxPartials] {};
    alignas (32) float rotRe[kMaxPartials] {}, rotIm[kMaxPartials] {}, inject[kMaxPartials] {};
    alignas (32) float gain[2][kMaxPartials] {}, gainStep[2][kMaxPartials] {};
    alignas (32) uint32_t noise[2][kMaxPartials] {};
    alignas (32) float wobblePitch[kMaxPartials] {}, wobbleLevel[kMaxPartials] {}, wobbleKeep[kMaxPartials] {}, wobbleFeed[kMaxPartials] {};
    alignas (32) float ratioLog[kMaxPartials] {}, stretchLog[kMaxPartials] {}, indexLog[kMaxPartials] {};
    int wobbleBlock = 0;                    // block length the wobble coefficients were made for
    RatioSet cachedSet = RatioSet::harmonic;
    float cachedStretch = -1.0f, cachedLevel = -1.0f, levelNorm = 1.0f;
    float mixA = 1.0f, mixB = 0.0f;
};

/** Formant response shared by the resonant and broadband paths. */
struct Formants
{
    static constexpr int count = 3;
    static constexpr float hz[count] = { 620.0f, 1180.0f, 2600.0f };
    static constexpr float gain[count] = { 1.0f, 0.7f, 0.4f };
    static constexpr float q = 5.0f;
};
} // namespace noise80::dsp
