#pragma once
#include "Simd.h"

namespace noise80::dsp
{
/** Stereo 2x up/down converter: two all-pass chains forming an elliptic half-band filter.
    Coefficients are derived from the elliptic nome (Valenzuela-Constantinides structure).
    Pass-band to 0.42 * base rate, a few samples of phase delay, no block latency. */
class Oversampler2x
{
public:
    static constexpr int kCoefs = 8;
    Oversampler2x() noexcept { design (0.04); }
    void reset() noexcept;
    void up (const float* left, const float* right, float* outLeft, float* outRight, int numIn) noexcept;    // writes 2 * numIn
    void down (const float* left, const float* right, float* outLeft, float* outRight, int numOut) noexcept; // reads 2 * numOut

private:
    // Lanes: left chain A, right chain A, left chain B, right chain B.
    struct Chain { F4 x[kCoefs / 2], y[kCoefs / 2]; };
    void design (double transition) noexcept;
    F4 run (Chain&, F4 in) const noexcept;
    F4 c[kCoefs / 2];
    Chain upState, downState;
};
} // namespace noise80::dsp
