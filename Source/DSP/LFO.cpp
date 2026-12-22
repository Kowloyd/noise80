#include "LFO.h"

namespace noise80::dsp
{
void LFO::noteOn (uint64_t seed) noexcept
{
    rng.reseed (mixSeed (seed ^ 0x1F0ull));
    phase = elapsed = 0.0;
    held = rng.bipolar();
    heldCycle = 0;
}

void LFO::setSongPosition (double beats, const Params& p) noexcept
{
    if (p.sync) phase = std::max (0.0, beats) / std::max (0.03125, (double) p.cycleBeats);
}

float LFO::shape (LfoWave w, float x) noexcept
{
    switch (w)
    {
        case LfoWave::sine:       return std::sin (2.0f * kPi * x);
        case LfoWave::triangle:   return x < 0.25f ? 4.0f * x : x < 0.75f ? 2.0f - 4.0f * x : 4.0f * x - 4.0f;
        case LfoWave::saw:        return 2.0f * x - 1.0f;
        case LfoWave::reverseSaw: return 1.0f - 2.0f * x;
        case LfoWave::square:     return x < 0.5f ? 1.0f : -1.0f;
        case LfoWave::sampleAndHold: break;
    }
    return 0.0f;
}

float LFO::advance (const Params& p, double bpm, int n) noexcept
{
    const double pos = phase + p.phaseDegrees / 360.0;
    const double cycle = std::floor (pos);
    float v;
    if (p.wave == LfoWave::sampleAndHold)
    {
        if ((long long) cycle != heldCycle) { heldCycle = (long long) cycle; held = rng.bipolar(); }
        v = held;
    }
    else v = shape (p.wave, (float) (pos - cycle));

    float fade = 1.0f;
    if (elapsed < p.delaySeconds) fade = 0.0f;
    else if (p.fadeSeconds > 0.0f) fade = clamp01 ((float) (elapsed - p.delaySeconds) / p.fadeSeconds);

    const double hz = p.sync ? std::max (1.0, bpm) / 60.0 / std::max (0.03125, (double) p.cycleBeats)
                             : (double) std::clamp (p.rateHz, kMinHz, kMaxHz);
    phase += hz * n / fs;
    elapsed += n / fs;
    return v * fade * clamp01 (p.depth);
}
} // namespace noise80::dsp
