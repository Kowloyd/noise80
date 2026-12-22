#pragma once
#include "NoiseColor.h"
#include "NoiseGenerator.h"
#include "TonalNoiseEngine.h"

namespace noise80::dsp
{
/** CHARACTER 0..1 crossfades four anchors: organic, smooth, metallic, aggressive. */
struct CharacterBlend
{
    float organic = 0, metallic = 0, aggressive = 0;    // smooth is what remains
    static CharacterBlend from (float character01) noexcept;
};

/** Broadband-path body: three band-pass resonances (vocal formants or a struck-metal body). */
class NoiseBody
{
public:
    void prepare (double sampleRate) noexcept;
    void reset() noexcept;
    void process (const CharacterBlend&, float trackRatio, const NoiseColor&, float* left, float* right, int n) noexcept;

private:
    static constexpr int kBands = 3;
    double fs = 48000.0;
    F4 s1[kBands], s2[kBands];      // lanes: left, right
    float dry = 1.0f, wet[kBands] {};
};

/** Complete Noise Oscillator of one layer in one voice: source, sculpting and tonal bank.
    Output is linear. INTENSITY and the aggressive character are returned as drive settings for the
    oversampled nonlinear stage that opens ResonantFilter. */
class NoiseOscillator
{
public:
    struct Params
    {
        NoiseType source = NoiseType::pink;
        TonalMode mode = TonalMode::tonal;
        RatioSet ratio = RatioSet::harmonic;
        float color = 0.0f;             // -1..1
        float density = 0.8f, character = 0.33f, resonance = 0.75f;   // default: a clear note that is still audibly noise
        float tuningSemitones = 0.0f, keyTracking = 1.0f;
        float width = 0.6f, intensity = 0.5f, instability = 0.1f, drift = 0.2f;
        float harmonicContent = 0.5f, harmonicBalance = 0.0f, stability = 0.6f, inharmonicity = 0.0f;
        float leveling = 0.45f;
    };
    struct Drive { float gain = 1.0f, asymmetry = 0.0f; };

    void prepare (double sampleRate) noexcept;
    void noteOn (uint64_t seed) noexcept;
    /** noteHz: played pitch including glide and bend. numSamples <= kControlBlock. */
    Drive process (const Params&, float noteHz, float* left, float* right, int numSamples) noexcept;

    static Drive driveFor (float intensity, float aggressive) noexcept;
    /** Test hook: 0 silences every noise input, so anything still audible would be an oscillator. */
    void setNoiseInput (float gain) noexcept { noiseInput = gain; }

private:
    double fs = 48000.0;
    NoiseGenerator generator;
    NoiseColor colour;
    NoiseBody body;
    TonalNoiseEngine bank;
    Random control;
    float driftSlow[3] {}, driftFast[3] {};
    float broadGain = 0.0f, tonalGain = 0.0f, noiseInput = 1.0f;
    bool first = true;
};
} // namespace noise80::dsp
