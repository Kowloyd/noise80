#pragma once
#include "Oversampler.h"

namespace noise80::dsp
{
/** Multiplies the UPPER signal by the LOWER signal. There is no carrier oscillator: both inputs are noise.
    AMOUNT drives the two inputs into the product, from faint sidebands to dense, hard switching.
    MIX crossfades from the two layers to the product. */
class RingModulator
{
public:
    void prepare (double sampleRate) noexcept { fs = (float) sampleRate; dcR = (float) std::exp (-2.0 * kPi * 8.0 / sampleRate); reset(); }
    void reset() noexcept;
    /** For a new note: start at this MIX instead of fading in. */
    void startAt (float mix) noexcept { mixNow = clamp01 (mix); }
    /** True while there is anything to do, including the fade after switching off. */
    bool isNeeded (bool on) const noexcept { return on || mixNow > 0.0f; }
    /** Scales the layers in place by the dry part of MIX and writes the product to ringLeft/ringRight. */
    void process (float* upperLeft, float* upperRight, float* lowerLeft, float* lowerRight,
                  float* ringLeft, float* ringRight, float amount, float mix, int numSamples) noexcept;

private:
    Oversampler2x osUpper, osLower, osOut;
    float fs = 48000.0f, amountNow = 0.0f, mixNow = 0.0f, dcR = 0.999f, dcX[2] {}, dcY[2] {};
};
} // namespace noise80::dsp
