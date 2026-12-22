#pragma once
#include "DspCommon.h"
#include "Random.h"

namespace noise80::dsp
{
enum class LfoWave { sine, triangle, saw, reverseSaw, square, sampleAndHold };
inline constexpr int kNumLfoWaves = 6;

class LFO
{
public:
    struct Params
    {
        LfoWave wave = LfoWave::sine;
        float rateHz = 0.3f, depth = 1.0f, phaseDegrees = 0.0f, delaySeconds = 0.0f, fadeSeconds = 0.0f;
        bool sync = false;
        float cycleBeats = 4.0f;    // length of one cycle in quarter notes when synced
    };
    static constexpr float kMinHz = 0.005f, kMaxHz = 60.0f;

    void prepare (double sampleRate) noexcept { fs = sampleRate; }
    void noteOn (uint64_t seed) noexcept;
    /** Locks a synced LFO to the song position (quarter notes) while the host is playing. */
    void setSongPosition (double beats, const Params&) noexcept;
    /** Value for the current block in -depth..+depth, then advances. */
    float advance (const Params&, double bpm, int numSamples) noexcept;
    static float shape (LfoWave, float phase01) noexcept;   // not valid for S&H

private:
    double fs = 48000.0, phase = 0.0, elapsed = 0.0;
    float held = 0.0f;
    long long heldCycle = 0;
    Random rng;
};
} // namespace noise80::dsp
