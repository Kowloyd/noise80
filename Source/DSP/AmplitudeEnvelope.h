#pragma once
#include "Envelopes.h"

namespace noise80::dsp
{
/** ADSR. Retriggering continues from the current level, so repeated notes never click. */
class AmplitudeEnvelope
{
public:
    struct Params { float attack = 0.01f, decay = 0.5f, sustain = 0.8f, release = 0.5f; };  // seconds, 0..1
    enum class Stage { idle, attack, decay, sustain, release };

    void prepare (double sampleRate) noexcept { fs = sampleRate; reset(); }
    void reset() noexcept { value = 0.0; stage = Stage::idle; }
    void noteOn() noexcept { stage = Stage::attack; }
    void noteOff() noexcept { if (stage != Stage::idle) stage = Stage::release; }
    /** Advances by numSamples and returns the level at the end of the block. */
    float advance (const Params&, int numSamples) noexcept;
    /** Sample-accurate version used for the audio-rate amplifier. */
    void process (const Params&, float* gain, int numSamples) noexcept;
    bool isActive() const noexcept { return stage != Stage::idle; }
    Stage getStage() const noexcept { return stage; }
    float getValue() const noexcept { return (float) value; }

private:
    double fs = 48000.0, value = 0.0;
    Stage stage = Stage::idle;
};
} // namespace noise80::dsp
