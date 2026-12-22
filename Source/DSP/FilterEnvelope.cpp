#include "FilterEnvelope.h"

namespace noise80::dsp
{
float FilterEnvelope::advance (const Params& p, int numSamples) noexcept
{
    const double il = clamp01 (p.initialLevel), al = clamp01 (p.attackLevel);
    double left = numSamples;
    for (int guard = 0; left > 0.0 && guard < 6; ++guard)
    {
        ExpSegment seg;
        bool done = false;
        switch (stage)
        {
            case Stage::idle: return (float) value;
            case Stage::attack:
                if (value >= al) { stage = Stage::decay; break; }
                seg.set (p.attack, il + al, al, 0.3, fs);
                left -= seg.advance (value, left, done);
                if (done) stage = Stage::decay;
                break;
            case Stage::decay:
                seg.set (p.decay, value < 0.0 ? 1.0 : -std::max (al, value), 0.0, 0.01, fs);
                left -= seg.advance (value, left, done);
                if (done) stage = Stage::hold;
                break;
            case Stage::hold: value = 0.0; left = 0.0; break;
            case Stage::release:
                seg.set (p.release, value > -il ? -(il + std::max (al, value)) : 1.0, -il, 0.01, fs);
                left -= seg.advance (value, left, done);
                if (done) stage = Stage::idle;
                break;
        }
    }
    return (float) value;
}
} // namespace noise80::dsp
