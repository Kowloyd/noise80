#pragma once
#include "Envelopes.h"

namespace noise80::dsp
{
/** IL-AL-A-D-R filter envelope: starts below the set cutoff, rises above it, settles on it,
    and falls back below it after release. Output -1..+1, where 0 is the cutoff set on the panel. */
class FilterEnvelope
{
public:
    struct Params { float initialLevel = 0, attackLevel = 0, attack = 0.01f, decay = 0.5f, release = 0.5f; };
    enum class Stage { idle, attack, decay, hold, release };

    void prepare (double sampleRate) noexcept { fs = sampleRate; reset(); }
    void reset() noexcept { value = 0.0; stage = Stage::idle; }
    /** fresh: a silent voice starts at -IL. A sounding voice continues from where it is. */
    void noteOn (const Params& p, bool fresh) noexcept { if (fresh || stage == Stage::idle) value = -(double) clamp01 (p.initialLevel); stage = Stage::attack; }
    void noteOff() noexcept { if (stage != Stage::idle) stage = Stage::release; }
    float advance (const Params&, int numSamples) noexcept;
    float getValue() const noexcept { return (float) value; }
    Stage getStage() const noexcept { return stage; }

private:
    double fs = 48000.0, value = 0.0;
    Stage stage = Stage::idle;
};
} // namespace noise80::dsp
