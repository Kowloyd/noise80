#include "Oversampler.h"

namespace noise80::dsp
{
void Oversampler2x::design (double transition) noexcept
{
    const double pi = 3.14159265358979323846;
    double k = std::tan ((1.0 - 2.0 * transition) * pi / 4.0);
    k *= k;
    const double kk = std::pow (1.0 - k * k, 0.25);
    const double e = 0.5 * (1.0 - kk) / (1.0 + kk), e4 = e * e * e * e;
    const double q = e * (1.0 + e4 * (2.0 + e4 * (15.0 + 150.0 * e4)));
    const int order = 2 * kCoefs + 1;
    float k1[kCoefs];
    for (int i = 0; i < kCoefs; ++i)
    {
        double num = 0.0, den = 0.5, sign = 1.0;
        for (int m = 0; m < 8; ++m, sign = -sign)
        {
            num += sign * std::pow (q, m * (m + 1)) * std::sin ((2 * m + 1) * (i + 1) * pi / order);
            if (m > 0) den += sign * std::pow (q, m * m) * std::cos (2 * m * (i + 1) * pi / order);
        }
        const double w = num * std::pow (q, 0.25) / den, w2 = w * w;
        const double x = std::sqrt ((1.0 - w2 * k) * (1.0 - w2 / k)) / (1.0 + w2);
        k1[i] = (float) ((1.0 - x) / (1.0 + x));
    }
    for (int i = 0; i < kCoefs; i += 2)
    {
        const float lanes[4] { k1[i], k1[i], k1[i + 1], k1[i + 1] };
        c[i / 2] = F4::load (lanes);
    }
}

void Oversampler2x::reset() noexcept { upState = {}; downState = {}; }

inline F4 Oversampler2x::run (Chain& s, F4 in) const noexcept
{
    for (int i = 0; i < kCoefs / 2; ++i)
    {
        const F4 out = c[i] * (in - s.y[i]) + s.x[i];
        s.x[i] = in;
        s.y[i] = out;
        in = out;
    }
    return in;
}

void Oversampler2x::up (const float* l, const float* r, float* ol, float* outR, int n) noexcept
{
    Chain s = upState;
    for (int i = 0; i < n; ++i)
    {
        float y[4];
        run (s, F4::pairs (l[i], r[i])).store (y);
        ol[2 * i] = y[0]; outR[2 * i] = y[1];
        ol[2 * i + 1] = y[2]; outR[2 * i + 1] = y[3];
    }
    upState = s;
}

void Oversampler2x::down (const float* l, const float* r, float* ol, float* outR, int n) noexcept
{
    Chain s = downState;
    for (int i = 0; i < n; ++i)
    {
        const float x[4] { l[2 * i + 1], r[2 * i + 1], l[2 * i], r[2 * i] };
        float y[4];
        run (s, F4::load (x)).store (y);
        ol[i] = 0.5f * (y[0] + y[2]);
        outR[i] = 0.5f * (y[1] + y[3]);
    }
    downState = s;
}
} // namespace noise80::dsp
