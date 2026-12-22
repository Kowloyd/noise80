#include "ResonantFilter.h"

namespace noise80::dsp
{
void ResonantFilter::prepare (double sampleRate) noexcept
{
    fs = sampleRate;
    oversample = fs < 80000.0;
    rate = oversample ? fs * 2.0 : fs;
    dcR = (float) std::exp (-2.0 * kPi * 4.0 / fs);
    reset();
}

void ResonantFilter::reset() noexcept
{
    state = {};
    for (int c = 0; c < 2; ++c) dcX[c] = dcY[c] = 0.0f;
    os.reset();
    first = true;
}

float ResonantFilter::cutoffFor (float baseHz, float octaves, float note, float key) noexcept
{
    return std::clamp (baseHz * std::exp2 (octaves + key * (note - 60.0f) / 12.0f), 20.0f, 20000.0f);
}

ResonantFilter::Coefs ResonantFilter::target (const Params& p) const noexcept
{
    const auto warp = [this] (float hz) { return std::tan (kPi * std::clamp (hz, 10.0f, std::min (20000.0f, (float) rate * 0.45f)) / (float) rate); };
    return { warp (p.hpHz), warp (p.lpHz), 1.0f / qFor (p.hpResonance), 1.0f / qFor (p.lpResonance),
             0.12f + 1.4f * clamp01 (p.saturation), p.routing == Routing::parallel ? 1.0f : 0.0f,
             p.driveGain, std::clamp (p.driveAsymmetry, 0.0f, 0.9f) };
}

void ResonantFilter::process (const Params& p, float* left, float* right, int n) noexcept
{
    const Coefs t = target (p);
    if (first) { now = t; first = false; }
    const int m = oversample ? n * 2 : n;
    const float inv = 1.0f / (float) m;
    const Coefs d { (t.gHp - now.gHp) * inv, (t.gLp - now.gLp) * inv, (t.kHp - now.kHp) * inv, (t.kLp - now.kLp) * inv,
                    (t.sat - now.sat) * inv, (t.routing - now.routing) * inv, (t.gain - now.gain) * inv, (t.asym - now.asym) * inv };

    float bl[2 * kControlBlock], br[2 * kControlBlock];
    if (oversample) os.up (left, right, bl, br, n);
    else { std::copy (left, left + n, bl); std::copy (right, right + n, br); }

    Coefs k = now;
    State s = state;
    const F4 two (2.0f), blend (0.7071f);
    for (int start = 0; start < m; start += 4)
    {
        // Coefficients move every 4 samples; the drive gain, which acts directly on the signal, every sample.
        const int len = std::min (4, m - start);
        const float h = (float) len;
        k.gHp += d.gHp * h; k.gLp += d.gLp * h; k.kHp += d.kHp * h; k.kLp += d.kLp * h;
        k.sat += d.sat * h; k.routing += d.routing * h; k.asym += d.asym * h;
        const F4 gh (k.gHp), gl (k.gLp), kh (k.kHp), sat (k.sat), invSat (1.0f / k.sat), route (k.routing), asym (k.asym);
        const F4 offset (softClip (k.asym));
        const F4 ah (1.0f / (1.0f + k.gHp * (k.gHp + k.kHp))), al (1.0f / (1.0f + k.gLp * (k.gLp + k.kLp)));
        for (int i = start; i < start + len; ++i)
        {
            k.gain += d.gain;
            // Input stage: asymmetric soft clip, offset removed so that silence stays at zero.
            const F4 x = softClip (F4::pair (bl[i], br[i]) * F4 (k.gain) + asym) - offset;

            // High-pass. The band-pass state is soft-limited: strong resonance compresses instead of exploding.
            const F4 hv1 = ah * (s.h1 + gh * (x - s.h2));
            const F4 hv2 = s.h2 + gh * hv1;
            s.h1 = softClip ((two * hv1 - s.h1) * sat) * invSat;
            s.h2 = two * hv2 - s.h2;
            const F4 high = x - kh * hv1 - hv2;

            // Low-pass: fed by the high-pass (serial) or by the input (parallel).
            const F4 in = high + (x - high) * route;
            const F4 lv1 = al * (s.l1 + gl * (in - s.l2));
            const F4 lv2 = s.l2 + gl * lv1;
            s.l1 = softClip ((two * lv1 - s.l1) * sat) * invSat;
            s.l2 = two * lv2 - s.l2;

            float y[4];
            (lv2 + ((lv2 + high) * blend - lv2) * route).store (y);
            bl[i] = y[0];
            br[i] = y[1];
        }
    }
    state = s;
    now = t;

    if (oversample) os.down (bl, br, left, right, n);
    else { std::copy (bl, bl + n, left); std::copy (br, br + n, right); }

    float* const io[2] = { left, right };
    for (int c = 0; c < 2; ++c)
        for (int i = 0; i < n; ++i)
        {
            const float x = io[c][i], y = x - dcX[c] + dcR * dcY[c];
            dcX[c] = x; dcY[c] = y; io[c][i] = y;
        }
}
} // namespace noise80::dsp
