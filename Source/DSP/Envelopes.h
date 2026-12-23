#pragma once
#include "DspCommon.h"

namespace noise80::dsp
{
/** Exponential ramp that reaches its end value exactly after the given time.
    Evaluated in closed form, so results do not depend on the buffer size. */
class ExpSegment
{
public:
    /** curve: how far beyond the end the exponential aims, relative to the full span. Small = more curved. */
    void set (double seconds, double fullSpan, double end, double curve, double sampleRate) noexcept
    {
        const double n = std::max (seconds, 0.0005) * sampleRate;     // 0 ms means a 0.5 ms ramp: no click
        end_ = end;
        target = end + (fullSpan >= 0.0 ? 1.0 : -1.0) * std::max (std::abs (fullSpan), 1.0e-6) * curve;
        rate = std::log (curve / (1.0 + curve)) / n;                  // per sample, negative
    }
    /** Moves value by up to n samples; returns the number of samples used. Sets done when the end is reached. */
    double advance (double& value, double n, bool& done) const noexcept
    {
        const double from = value - target, to = end_ - target;
        done = false;
        if (std::abs (from) < 1.0e-12 || to / from >= 1.0 || to / from <= 0.0) { value = end_; done = true; return 0.0; }
        const double need = std::log (to / from) / rate;
        if (need <= n) { value = end_; done = true; return need; }
        value = target + from * std::exp (rate * n);
        return n;
    }
private:
    double end_ = 0, target = 0, rate = -1;
};
} // namespace noise80::dsp
