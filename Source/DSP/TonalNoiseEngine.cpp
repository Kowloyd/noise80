#include "TonalNoiseEngine.h"

namespace noise80::dsp
{
namespace
{
// Bell strike-tone partials (prime, tierce, quint, nominal ...), extended upwards by the usual ~1.33 / 1.25 spacing.
constexpr float bellRatios[TonalNoiseEngine::kMaxPartials] = {
    1.0f, 1.2f, 1.5f, 2.0f, 2.5f, 2.67f, 3.0f, 4.0f, 4.17f, 5.33f, 5.43f, 6.67f,
    6.8f, 8.0f, 8.33f, 9.6f, 10.3f, 11.6f, 12.4f, 13.8f, 14.9f, 16.2f, 17.6f, 19.1f };
// Circular membrane / plate modes: Bessel zeros over the first zero.
constexpr float plateRatios[TonalNoiseEngine::kMaxPartials] = {
    1.0f, 1.593f, 2.136f, 2.296f, 2.653f, 2.918f, 3.156f, 3.501f, 3.600f, 3.652f, 4.060f, 4.154f,
    4.230f, 4.601f, 4.610f, 4.832f, 4.903f, 5.084f, 5.131f, 5.412f, 5.540f, 5.553f, 5.651f, 5.977f };

float ratioOf (RatioSet set, int i) noexcept
{
    const float k = (float) (i + 1);
    switch (set)
    {
        case RatioSet::bar:   { const float m = (2.0f * k + 1.0f) / 3.0112f; return i == 0 ? 1.0f : m * m; }
        case RatioSet::plate: return plateRatios[i];
        case RatioSet::bell:  return bellRatios[i];
        case RatioSet::scattered:
        {
            if (i == 0) return 1.0f;
            Random r ((uint64_t) i * 7919u + 80u);      // fixed scatter: the same preset always sounds the same
            return k * std::exp2 (0.42f * r.bipolar());
        }
        case RatioSet::harmonic: break;
    }
    return k;
}
} // namespace

float TonalNoiseEngine::partialRatio (const Params& p, int i) noexcept
{
    const float k = (float) (i + 1);
    const bool tonal = p.mode == TonalMode::tonal;
    float r = k;
    if (! tonal && p.ratio != RatioSet::harmonic)
    {
        const float s = clamp01 (p.stability);
        r = std::exp (s * std::log (k) + (1.0f - s) * std::log (ratioOf (p.ratio, i)));
    }
    const float stretch = stretchFor (p);
    return r * std::sqrt ((1.0f + stretch * k * k) / (1.0f + stretch));
}

float TonalNoiseEngine::stretchFor (const Params& p) noexcept
{
    // Stiff-string stretch, tied to partial 1 so the note itself never moves.
    return p.mode == TonalMode::tonal ? 0.0009f * clamp01 (p.inharmonicity) + 0.0004f * clamp01 (p.metallic)
                                      : 0.02f * clamp01 (p.inharmonicity) + 0.006f * clamp01 (p.metallic);
}

float TonalNoiseEngine::fundamentalBandwidth (const Params& p) noexcept
{
    float b = 60.0f * std::pow (0.35f / 60.0f, clamp01 (p.resonance));
    if (p.mode == TonalMode::tonal)
    {
        // Measured short-term deviation is about 6.6 cents * sqrt(B) at 262 Hz and scales with 1/f.
        // The cap keeps it at 30 cents (stability 0) down to 6 cents (stability 1) for any note.
        const float cents = lerp (30.0f, 6.0f, clamp01 (p.stability));
        const float root = cents * p.f0 / (261.63f * 6.62f);
        b = std::min (b, std::clamp (root * root, 0.12f, 40.0f));
    }
    return std::max (0.1f, b * p.bandwidthScale);
}

void TonalNoiseEngine::prepare (double sampleRate) noexcept
{
    fs = sampleRate;
    for (int i = 0; i < kMaxPartials; ++i) indexLog[i] = std::log2 ((float) (i + 1));
    wobbleBlock = 0;
    cachedStretch = -1.0f;
    cachedSet = RatioSet::harmonic;
    for (int i = 0; i < kMaxPartials; ++i) ratioLog[i] = indexLog[i];
    reset (1);
}

void TonalNoiseEngine::reset (uint64_t seed) noexcept
{
    control.reseed (mixSeed (seed ^ 0xC0117201ull));
    for (int c = 0; c < 2; ++c)
        for (int i = 0; i < kMaxPartials; ++i)
        {
            noise[c][i] = control.next() | 1u;
            // Start in the stationary state: narrow resonances would otherwise need seconds to fill.
            re[c][i] = control.gaussian() * 0.70711f;
            im[c][i] = control.gaussian() * 0.70711f;
            gain[c][i] = gainStep[c][i] = 0.0f;
        }
    for (int i = 0; i < kMaxPartials; ++i)
    {
        wobblePitch[i] = control.gaussian();
        wobbleLevel[i] = control.gaussian();
    }
    first = true;
}

void TonalNoiseEngine::updateTargets (const Params& p, int n) noexcept
{
    // Runs for every voice and control block. The loops are kept branch-free so they vectorise.
    const bool tonal = p.mode == TonalMode::tonal;
    const float rate = (float) fs;

    const RatioSet set = tonal ? RatioSet::harmonic : p.ratio;
    if (set != cachedSet)
    {
        cachedSet = set;
        for (int i = 0; i < kMaxPartials; ++i) ratioLog[i] = std::log2 (ratioOf (set, i));
    }
    const float stretch = stretchFor (p);
    if (stretch != cachedStretch)
    {
        cachedStretch = stretch;
        for (int i = 0; i < kMaxPartials; ++i)
        {
            const float k = (float) (i + 1);
            stretchLog[i] = 0.5f * std::log2 ((1.0f + stretch * k * k) / (1.0f + stretch));
        }
    }

    // INSTABILITY: one smoothed random walk per partial, 2 Hz (low partials) to 15 Hz (high ones).
    const float inst = clamp01 (p.instability);
    if (inst > 0.0f)
    {
        if (n != wobbleBlock)
        {
            wobbleBlock = n;
            for (int i = 0; i < kMaxPartials; ++i)
            {
                wobbleKeep[i] = std::exp (-2.0f * kPi * (2.0f + 13.0f * (float) i / (kMaxPartials - 1)) * (float) n / rate);
                wobbleFeed[i] = std::sqrt (1.0f - wobbleKeep[i] * wobbleKeep[i]);
            }
        }
        for (int i = 0; i < kMaxPartials; ++i)
        {
            wobblePitch[i] = wobbleKeep[i] * wobblePitch[i] + wobbleFeed[i] * control.white();
            wobbleLevel[i] = wobbleKeep[i] * wobbleLevel[i] + wobbleFeed[i] * control.white();
        }
    }

    const float count = lerp (2.0f, (float) kMaxPartials, clamp01 (p.density));
    const float ampSlope = lerp (3.2f, 0.35f, clamp01 (p.harmonicContent)) - 0.35f * p.metallic;
    const float tiltExp = std::clamp (p.slopeDbPerOctave, -12.0f, 12.0f) / 6.0206f;
    const float b1 = fundamentalBandwidth (p), spread = 0.6f + 0.7f * p.width;
    const float top = std::min (19000.0f, rate * 0.45f), topScale = 5.0f / top, maxHz = rate * 0.49f;
    const float s = tonal ? 1.0f : clamp01 (p.stability);
    const float f0Log = std::log2 (p.f0), b1Log = std::log2 (b1);
    const float instOct = inst * (tonal ? 18.0f : 90.0f) / 1200.0f, instGain = inst * 5.0f / 6.0206f;
    const float evenGain = 1.0f - clamp01 (p.harmonicBalance), oddGain = 1.0f - clamp01 (-p.harmonicBalance);
    const float level = std::clamp (p.leveling, 0.0f, 0.8f);

    alignas (32) float hz[kMaxPartials], shape[kMaxPartials], rLog[kMaxPartials];
    for (int i = 0; i < kMaxPartials; ++i) rLog[i] = s * indexLog[i] + (1.0f - s) * ratioLog[i] + stretchLog[i];
    for (int i = 0; i < kMaxPartials; ++i)
        hz[i] = fastExp2 (f0Log + rLog[i] + instOct * std::clamp (wobblePitch[i], -2.5f, 2.5f));
    for (int i = 0; i < kMaxPartials; ++i)
        shape[i] = fastExp2 (tiltExp * rLog[i] - ampSlope * indexLog[i])
                 * clamp01 (count - (float) i)                       // partials fade in, never pop
                 * clamp01 ((top - hz[i]) * topScale);               // and fade out before Nyquist
    for (int i = 1; i < kMaxPartials; ++i) shape[i] *= (i & 1) ? evenGain : oddGain;
    if (p.formantAmount > 0.0f)
    {
        const float amount = p.formantAmount * 0.9f;
        float inv[Formants::count];
        for (int j = 0; j < Formants::count; ++j) inv[j] = 1.0f / (Formants::hz[j] * p.formantRatio);
        for (int i = 0; i < kMaxPartials; ++i)
        {
            float g = 0.12f;
            for (int j = 0; j < Formants::count; ++j)
            {
                const float x = hz[i] * inv[j], d = Formants::q * 0.5f * (x - 1.0f / x);
                g += Formants::gain[j] / std::sqrt (1.0f + d * d);
            }
            shape[i] *= 1.0f + (g - 1.0f) * amount;
        }
    }
    float power = 0.0f;
    int highest = 0;
    for (int i = 0; i < kMaxPartials; ++i) { power += shape[i] * shape[i]; if (shape[i] > 1.0e-5f) highest = i; }

    // Resonator coefficients. exp(-x) as a Pade quotient N/D gives 1 - exp(-2x) = x (2 + x^2/6) / D^2 without
    // cancellation, and the half-angle form keeps |rotation| exact, which matters for sub-hertz bandwidths.
    for (int i = 0; i < kMaxPartials; ++i)
    {
        const float f = std::min (hz[i], maxHz);
        const float band = std::min (fastExp2 (b1Log + spread * indexLog[i]), 0.25f * f + 1.0f);
        const float x = kPi * band / rate, x2 = x * x * (1.0f / 12.0f);
        const float den = 1.0f / (1.0f + 0.5f * x + x2), rad = (1.0f - 0.5f * x + x2) * den;
        const float h = kPi * f / rate, q = h * h;
        const float sh = h * (1.0f + q * (-1.6666667e-1f + q * (8.3333333e-3f + q * (-1.9841270e-4f + q * (2.7557319e-6f - q * 2.5052108e-8f)))));
        const float ch = std::sqrt (std::max (0.0f, 1.0f - sh * sh));
        rotRe[i] = rad * (1.0f - 2.0f * sh * sh);
        rotIm[i] = rad * 2.0f * sh * ch;
        // Per component, for 16-bit uniform noise.
        inject[i] = den * std::sqrt (x * (1.0f + x * x * (1.0f / 12.0f))) * (1.7320508f / 32768.0f);
    }

    // Leveling changes the mean power of a Rayleigh-distributed envelope by Gamma(2 - level).
    if (level != cachedLevel) { cachedLevel = level; levelNorm = 1.41421356f / std::sqrt (std::tgamma (2.0f - level)); }
    const float norm = levelNorm / std::sqrt (std::max (power, 1.0e-12f)), inv = 1.0f / (float) n;
    for (int c = 0; c < 2; ++c)
    {
        alignas (32) float target[kMaxPartials];
        for (int i = 0; i < kMaxPartials; ++i)
        {
            const float m2 = re[c][i] * re[c][i] + im[c][i] * im[c][i] + 1.0e-3f;
            target[i] = shape[i] * norm * fastExp2 (instGain * std::clamp (wobbleLevel[i], -2.5f, 2.0f) - 0.5f * level * fastLog2 (m2));
        }
        if (first) for (int i = 0; i < kMaxPartials; ++i) gain[c][i] = target[i];
        for (int i = 0; i < kMaxPartials; ++i) gainStep[c][i] = (target[i] - gain[c][i]) * inv;
    }
    const int groups = highest / kLanes + 1;
    // Keep a group running for one more block so its gains can ramp to zero.
    activeGroups = first ? groups : std::max (groups, activeGroups - 1);

    const float angle = (1.0f - clamp01 (p.width)) * kPi * 0.25f;
    mixA = std::cos (angle);
    mixB = std::sin (angle);
    first = false;
}

void TonalNoiseEngine::process (const Params& p, float* left, float* right, int n) noexcept
{
    updateTargets (p, n);
    float* const outs[2] = { left, right };
    const float ex = p.excitation;

    for (int c = 0; c < 2; ++c)
    {
        float* const out = outs[c];
        for (int i = 0; i < n; ++i) out[i] = 0.0f;
        for (int o = 0; o < activeGroups * kLanes; o += 4)
        {
            F4 x = F4::load (re[c] + o), y = F4::load (im[c] + o), g = F4::load (gain[c] + o);
            NoiseLanes s = NoiseLanes::load (noise[c] + o);
            const F4 cr = F4::load (rotRe + o), ci = F4::load (rotIm + o), step = F4::load (gainStep[c] + o);
            const F4 in = F4::load (inject + o) * F4 (ex);
            for (int i = 0; i < n; ++i)
            {
                F4 n1, n2;
                s.next (n1, n2);
                const F4 nx = cr * x - ci * y + in * n1;
                y = cr * y + ci * x + in * n2;
                x = nx;
                g = g + step;
                out[i] += (nx * g).sum();
            }
            x.store (re[c] + o); y.store (im[c] + o); g.store (gain[c] + o); s.store (noise[c] + o);
        }
    }
    for (int i = 0; i < n; ++i)
    {
        const float l = left[i], r = right[i];
        left[i] = mixA * l + mixB * r;
        right[i] = mixA * r + mixB * l;
    }
}
} // namespace noise80::dsp
