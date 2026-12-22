#include "AmplitudeEnvelope.h"

namespace noise80::dsp
{
float AmplitudeEnvelope::advance (const Params& p, int numSamples) noexcept
{
    double left = numSamples;
    const double sustain = clamp01 (p.sustain);
    for (int guard = 0; left > 0.0 && guard < 6; ++guard)
    {
        ExpSegment seg;
        bool done = false;
        switch (stage)
        {
            case Stage::idle: value = 0.0; return 0.0f;
            case Stage::attack:
                seg.set (p.attack, 1.0, 1.0, 0.3, fs);
                left -= seg.advance (value, left, done);
                if (done) stage = Stage::decay;
                break;
            case Stage::decay:
                seg.set (p.decay, sustain - 1.0, sustain, 0.002, fs);
                left -= seg.advance (value, left, done);
                if (done) stage = Stage::sustain;
                break;
            case Stage::sustain:
                // Follows live changes of SUSTAIN with a 10 ms time constant.
                value = sustain + (value - sustain) * std::exp (-left / (0.01 * fs));
                left = 0.0;
                break;
            case Stage::release:
                seg.set (p.release, -1.0, 0.0, 0.001, fs);
                left -= seg.advance (value, left, done);
                if (done) stage = Stage::idle;
                break;
        }
    }
    return (float) value;
}

void AmplitudeEnvelope::process (const Params& p, float* gain, int n) noexcept
{
    // Fast segments are evaluated per sample; slow ones in steps of 8 with linear interpolation.
    const bool fast = (stage == Stage::attack && p.attack < 0.02f) || (stage == Stage::decay && p.decay < 0.05f)
                   || (stage == Stage::release && p.release < 0.05f);
    const int step = fast ? 1 : 8;
    for (int i = 0; i < n; i += step)
    {
        const int m = std::min (step, n - i);
        const float a = (float) value, b = advance (p, m);
        for (int j = 0; j < m; ++j) gain[i + j] = a + (b - a) * (float) (j + 1) / (float) m;
    }
}
} // namespace noise80::dsp
