#include "RingModulator.h"

namespace noise80::dsp
{
void RingModulator::reset() noexcept
{
    osUpper.reset(); osLower.reset(); osOut.reset();
    amountNow = mixNow = 0.0f;
    for (int c = 0; c < 2; ++c) dcX[c] = dcY[c] = 0.0f;
}

void RingModulator::process (float* ul, float* ur, float* ll, float* lr, float* outL, float* outR,
                             float amount, float mix, int n) noexcept
{
    float a[2][2 * kControlBlock], b[2][2 * kControlBlock];
    osUpper.up (ul, ur, a[0], a[1], n);
    osLower.up (ll, lr, b[0], b[1], n);

    const int m = 2 * n;
    const float target = clamp01 (amount), step = (target - amountNow) / (float) m;
    float k = amountNow;
    for (int i = 0; i < m; ++i)
    {
        k += step;
        const F4 drive (6.0f * k);
        // Nominal layer RMS is about 0.3, so the inputs start to clip at roughly half AMOUNT.
        const F4 y = softClip (F4::pair (a[0][i], a[1][i]) * drive) * softClip (F4::pair (b[0][i], b[1][i]) * drive);
        float v[4];
        y.store (v);
        a[0][i] = v[0];
        a[1][i] = v[1];
    }
    amountNow = target;
    osOut.down (a[0], a[1], outL, outR, n);

    // Switching the effect during a note takes about 15 ms, so it never clicks.
    const float wanted = clamp01 (mix), moved = mixNow + (wanted - mixNow) * (1.0f - std::exp (-(float) n / (0.006f * fs)));
    const float goal = std::abs (wanted - moved) < 1.0e-4f ? wanted : moved, dry0 = std::cos (mixNow * kPi * 0.5f), dry1 = std::cos (goal * kPi * 0.5f);
    const float wet0 = std::sin (mixNow * kPi * 0.5f), wet1 = std::sin (goal * kPi * 0.5f), inv = 1.0f / (float) n;
    float* const out[2] = { outL, outR };
    for (int i = 0; i < n; ++i)
    {
        const float t = (float) (i + 1) * inv, dry = lerp (dry0, dry1, t), wet = lerp (wet0, wet1, t);
        ul[i] *= dry; ur[i] *= dry; ll[i] *= dry; lr[i] *= dry;
        for (int c = 0; c < 2; ++c)
        {
            const float x = out[c][i], y = x - dcX[c] + dcR * dcY[c];
            dcX[c] = x; dcY[c] = y;
            out[c][i] = y * wet;
        }
    }
    mixNow = goal;
    if (goal == 0.0f) reset();          // the next use starts from clean filter states
}
} // namespace noise80::dsp
