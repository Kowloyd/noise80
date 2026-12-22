#include "NoiseColor.h"

namespace noise80::dsp
{
void SpectralTilt::prepare (double sampleRate, float lowHz, float highHz) noexcept
{
    const double top = std::min ((double) highHz, sampleRate * 0.36);
    const double ratio = std::pow (top / lowHz, 1.0 / (kSections - 1));
    spacing = (float) ratio;
    for (int i = 0; i < kSections; ++i)
    {
        const double g = std::tan (kPi * lowHz * std::pow (ratio, i) / sampleRate);
        warped[i] = (float) g;
        a[i] = (float) (g / (1.0 + g));
    }
    refWarped = (float) std::tan (kPi * 1000.0 / sampleRate);
    const float s = slope > 900.0f ? 0.0f : slope;
    slope = 1000.0f;
    setSlope (s);
    reset();
}

void SpectralTilt::reset() noexcept
{
    for (auto& s : state) s = F4();
    lastGain = gain;
}

void SpectralTilt::setSlope (float db) noexcept
{
    if (std::abs (db - slope) < 1.0e-4f) return;
    slope = db;
    // A slope of -6.02 dB/oct is one net pole per octave: the zero sits a full spacing above its pole.
    const float zeroRatio = std::pow (spacing, -db / 6.0206f);
    float mag2 = 1.0f;
    const float w2 = refWarped * refWarped;
    for (int i = 0; i < kSections; ++i)
    {
        mix[i] = zeroRatio - 1.0f;
        const float p = warped[i], z = p * zeroRatio;
        mag2 *= (w2 + z * z) / (w2 + p * p);
    }
    gain = 1.0f / std::sqrt (mag2);
}

float SpectralTilt::powerAt (float w) const noexcept
{
    const float w2 = w * w;
    float num = gain * gain, den = 1.0f;
    for (int i = 0; i < kSections; ++i)
    {
        const float p = warped[i], z = p * (mix[i] + 1.0f);
        num *= w2 + z * z;
        den *= w2 + p * p;
        if ((i & 3) == 3) { num /= den; den = 1.0f; }      // stay inside float range
    }
    return num;
}

void SpectralTilt::process (float* left, float* right, int n) noexcept
{
    const float step = (gain - lastGain) / (float) std::max (1, n);
    F4 st[kSections], ka[kSections], km[kSections];
    for (int k = 0; k < kSections; ++k) { st[k] = state[k]; ka[k] = F4 (a[k]); km[k] = F4 (mix[k]); }
    float g = lastGain;
    for (int i = 0; i < n; ++i)
    {
        // Gain first: it keeps the intermediate states in a sane range.
        g += step;
        F4 v = F4::pair (left[i], right[i]) * F4 (g);
        for (int k = 0; k < kSections; ++k)
        {
            const F4 d = (v - st[k]) * ka[k], lp = st[k] + d;
            st[k] = lp + d;
            v = v + km[k] * lp;
        }
        float y[4];
        v.store (y);
        left[i] = y[0];
        right[i] = y[1];
    }
    for (int k = 0; k < kSections; ++k) state[k] = st[k];
    lastGain = gain;
}

void NoiseColor::prepare (double sampleRate) noexcept
{
    fs = (float) sampleRate;
    tilt.prepare (sampleRate, kFlatBelowHz, 16000.0f);
    // Mid-point grid over log frequency, 20 Hz - 20 kHz. Weights are the bandwidth of each cell.
    const float ln = std::log (1000.0f) / (float) kGrid;
    for (int i = 0; i < kGrid; ++i)
    {
        const float f = 20.0f * std::exp (ln * ((float) i + 0.5f));
        gridWarp[i] = std::tan (kPi * f / fs);
        gridWeight[i] = f * ln;
    }
    colorSlope = 1000.0f;
    set (0.0f, 0.0f);
    lastGain = gain;
    reset();
}

void NoiseColor::set (float color, float srcSlope) noexcept
{
    const float s = slopeFor (color);
    if (std::abs (s - colorSlope) < 1.0e-3f && srcSlope == sourceSlope) return;
    if (srcSlope != sourceSlope || colorSlope > 900.0f)
    {
        float sum = 0.0f;
        const float ln = std::log (1000.0f) / (float) kGrid;
        for (int i = 0; i < kGrid; ++i)
        {
            const float f = 20.0f * std::exp (ln * ((float) i + 0.5f));
            sourceWeight[i] = gridWeight[i] * fastExp2 (srcSlope * std::log2 (f / 1000.0f) / 3.0103f);
            sum += sourceWeight[i];
        }
        for (auto& w : sourceWeight) w /= sum;
        sourceNorm = std::sqrt (19980.0f / sum);
    }
    colorSlope = s;
    sourceSlope = srcSlope;
    tilt.setSlope (s);
    float power = 0.0f;
    for (int i = 0; i < kGrid; ++i) power += sourceWeight[i] * tilt.powerAt (gridWarp[i]);
    gain = 1.0f / std::sqrt (power);
}

void NoiseColor::process (float* left, float* right, int n) noexcept
{
    const float step = (gain - lastGain) / (float) std::max (1, n);
    float g = lastGain;
    for (int i = 0; i < n; ++i) { g += step; left[i] *= g; right[i] *= g; }
    lastGain = gain;
    if (std::abs (colorSlope) > 1.0e-3f) tilt.process (left, right, n);
}

float NoiseColor::densityAt (float hz) const noexcept
{
    return gain * sourceNorm * fastExp2 (sourceSlope * fastLog2 (std::max (hz, 20.0f) * 0.001f) / 6.0206f)
         * std::sqrt (tilt.powerAt (std::tan (kPi * std::min (hz, fs * 0.45f) / fs)));
}
} // namespace noise80::dsp
