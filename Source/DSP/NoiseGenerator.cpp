#include "NoiseGenerator.h"

namespace noise80::dsp
{
float NoiseGenerator::slopeOf (NoiseType t) noexcept
{
    switch (t)
    {
        case NoiseType::pink:   return -3.0103f;
        case NoiseType::brown:  return -6.0206f;
        case NoiseType::blue:   return  3.0103f;
        case NoiseType::violet: return  6.0206f;
        case NoiseType::white:
        case NoiseType::tuned:  break;
    }
    return 0.0f;
}

void NoiseGenerator::prepare (double sampleRate) noexcept
{
    fs = sampleRate;
    pinking.prepare (fs, 20.0f, 18000.0f);
    pinking.setSlope (-3.0103f);
    const double gb = std::tan (kPi * 20.0 / fs);
    brownA = (float) (gb / (1.0 + gb));
    dcA = (float) (1.0 - std::exp (-2.0 * kPi * 8.0 / fs));

    bandLimit = fs > 80000.0;
    const double q[2] = { 0.5411961, 1.3065630 };   // 4th-order Butterworth
    const double w = std::tan (kPi * std::min (22000.0, fs * 0.45) / fs);
    for (int s = 0; s < 2; ++s)
    {
        const double n = 1.0 / (1.0 + w / q[s] + w * w);
        b0[s] = (float) (w * w * n); b1[s] = 2.0f * b0[s]; b2[s] = b0[s];
        a1[s] = (float) (2.0 * (w * w - 1.0) * n);
        a2[s] = (float) ((1.0 - w / q[s] + w * w) * n);
    }
    setDensity (density);
    for (int t = 0; t < kNumNoiseTypes; ++t) levels[t] = levelFor ((NoiseType) t);
    reset (1);
}

void NoiseGenerator::reset (uint64_t seed) noexcept
{
    rng[0].reseed (mixSeed (seed ^ 0xA5A5A5A5ull));
    rng[1].reseed (mixSeed (seed ^ 0x5A5A5A5A00000000ull));
    pinking.reset();
    for (int c = 0; c < 2; ++c)
    {
        brown[c] = dc[c] = prev[c] = 0.0f;
        z[c][0] = z[c][1] = F4();
    }
}

void NoiseGenerator::setType (NoiseType t) noexcept { type = t; }

float NoiseGenerator::levelFor (NoiseType t) const noexcept
{
    // White of unit variance spreads over fs/2. Integrate the actual shaper response over 20 Hz - 20 kHz,
    // so every type holds the same audible power at every sample rate.
    constexpr int grid = 96;
    const double ln = std::log (1000.0) / grid, corner = std::tan (kPi * 20.0 / fs);
    double sum = 0.0;
    for (int i = 0; i < grid; ++i)
    {
        const double f = 20.0 * std::exp (ln * (i + 0.5)), w = std::tan (kPi * f / fs), diff = 2.0 * std::sin (kPi * f / fs);
        double p = 1.0;
        if (t == NoiseType::pink || t == NoiseType::blue) p *= pinking.powerAt ((float) w);
        if (t == NoiseType::brown) p *= corner * corner / (corner * corner + w * w) * f * f / (f * f + 64.0);
        if (t == NoiseType::blue || t == NoiseType::violet) p *= diff * diff;
        sum += p * f * ln;
    }
    return (float) std::sqrt (fs * 0.5 / sum);
}

void NoiseGenerator::setDensity (float d) noexcept
{
    density = clamp01 (d);
    // 60 grains/s at 0, continuous noise from 0.7 up. Defined in Hz, so it is sample-rate independent.
    const float rate = 60.0f * std::pow (44100.0f / 60.0f, density / 0.7f);
    grainProb = density >= 0.7f ? 1.0f : std::min (1.0f, rate / (float) fs);
    // Full power compensation would need peaks 28x the RMS; this keeps grains audible but bounded.
    grainGain = std::pow (grainProb, -0.3f);
}

void NoiseGenerator::process (float* left, float* right, int n) noexcept
{
    float* const out[2] = { left, right };
    const float level = levels[(int) type];
    for (int c = 0; c < 2; ++c)
    {
        float* const x = out[c];
        Random r = rng[c];
        if (grainProb >= 1.0f)
            for (int i = 0; i < n; ++i) x[i] = r.white() * level;
        else
        {
            const float g = level * grainGain;
            for (int i = 0; i < n; ++i) { const float w = r.white(); x[i] = r.unipolar() < grainProb ? w * g : 0.0f; }
        }
        rng[c] = r;
    }

    if (bandLimit)
        for (int i = 0; i < n; ++i)
        {
            F4 v = F4::pair (left[i], right[i]);
            for (int s = 0; s < 2; ++s)
            {
                const F4 y = F4 (b0[s]) * v + z[s][0];
                z[s][0] = F4 (b1[s]) * v - F4 (a1[s]) * y + z[s][1];
                z[s][1] = F4 (b2[s]) * v - F4 (a2[s]) * y;
                v = y;
            }
            float y[4];
            v.store (y);
            left[i] = y[0];
            right[i] = y[1];
        }

    if (type == NoiseType::pink || type == NoiseType::blue) pinking.process (left, right, n);

    if (type == NoiseType::brown)
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < n; ++i)
            {
                const float d = (out[c][i] - brown[c]) * brownA, lp = brown[c] + d;
                brown[c] = lp + d;
                dc[c] += dcA * (lp - dc[c]);
                out[c][i] = lp - dc[c];
            }

    if (type == NoiseType::blue || type == NoiseType::violet)
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < n; ++i) { const float v = out[c][i]; out[c][i] = v - prev[c]; prev[c] = v; }
}
} // namespace noise80::dsp
