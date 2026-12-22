#include "NoiseSculpting.h"

namespace noise80::dsp
{
CharacterBlend CharacterBlend::from (float c) noexcept
{
    c = clamp01 (c) * 3.0f;
    CharacterBlend b;
    b.organic = clamp01 (1.0f - c);
    b.metallic = clamp01 (1.0f - std::abs (c - 2.0f));
    b.aggressive = clamp01 (c - 2.0f);
    return b;
}

void NoiseBody::prepare (double sampleRate) noexcept { fs = sampleRate; reset(); }

void NoiseBody::reset() noexcept
{
    for (int b = 0; b < kBands; ++b) s1[b] = s2[b] = F4();
    dry = 1.0f;
    for (auto& w : wet) w = 0.0f;
}

void NoiseBody::process (const CharacterBlend& blend, float track, const NoiseColor& colour,
                         float* left, float* right, int n) noexcept
{
    // Aggressive keeps part of the metal body so the end of the range does not lose its colour.
    const float metal = std::max (blend.metallic, 0.5f * blend.aggressive);
    const float amount = std::max (blend.organic, metal);
    bool ringing = amount > 0.0f;
    for (float w : wet) ringing = ringing || std::abs (w) > 1.0e-6f;
    if (! ringing) return;

    const bool useMetal = metal > blend.organic;
    static constexpr float metalHz[kBands] = { 523.0f, 1442.0f, 2827.0f };   // free-bar ratios
    static constexpr float metalGain[kBands] = { 0.8f, 0.7f, 0.6f };
    const float q = useMetal ? 28.0f : Formants::q;
    float g[kBands], k = 1.0f / q, a1[kBands], a2[kBands], target[kBands];
    for (int b = 0; b < kBands; ++b)
    {
        const float hz = std::clamp ((useMetal ? metalHz[b] : Formants::hz[b]) * track, 40.0f, std::min (18000.0f, (float) fs * 0.45f));
        g[b] = std::tan (kPi * hz / (float) fs);
        a1[b] = 1.0f / (1.0f + g[b] * (g[b] + k));
        a2[b] = g[b] * a1[b];
        // Normalise by the noise power that actually falls into the band, given the current colour.
        const float bandPower = 0.5f * kPi * hz / (q * 19980.0f);
        const float density = std::max (colour.densityAt (hz), 1.0e-3f);
        const float gain = std::min (40.0f, 0.8f / (density * std::sqrt (bandPower)));
        target[b] = amount * gain * (useMetal ? metalGain[b] : Formants::gain[b]);
    }
    const float inv = 1.0f / (float) n, dryTarget = 1.0f - 0.85f * amount;
    float d = dry, w[kBands];
    for (int b = 0; b < kBands; ++b) w[b] = wet[b];
    for (int i = 0; i < n; ++i)
    {
        const F4 x = F4::pair (left[i], right[i]);
        d += (dryTarget - dry) * inv;
        F4 y = x * F4 (d);
        for (int b = 0; b < kBands; ++b)
        {
            w[b] += (target[b] - wet[b]) * inv;
            const F4 v1 = F4 (a1[b]) * s1[b] + F4 (a2[b]) * (x - s2[b]);
            const F4 v2 = s2[b] + F4 (g[b]) * v1;
            s1[b] = v1 + v1 - s1[b];
            s2[b] = v2 + v2 - s2[b];
            y = y + F4 (w[b] * k) * v1;
        }
        float o[4];
        y.store (o);
        left[i] = o[0];
        right[i] = o[1];
    }
    dry = dryTarget;
    for (int b = 0; b < kBands; ++b) wet[b] = target[b];
}

void NoiseOscillator::prepare (double sampleRate) noexcept
{
    fs = sampleRate;
    generator.prepare (fs);
    colour.prepare (fs);
    body.prepare (fs);
    bank.prepare (fs);
    noteOn (1);
}

void NoiseOscillator::noteOn (uint64_t seed) noexcept
{
    generator.reset (seed);
    colour.reset();
    body.reset();
    bank.reset (seed);
    control.reseed (mixSeed (seed ^ 0xD21F7ull));
    for (int i = 0; i < 3; ++i) { driftSlow[i] = control.gaussian(); driftFast[i] = control.gaussian(); }
    first = true;
}

NoiseOscillator::Drive NoiseOscillator::driveFor (float intensity, float aggressive) noexcept
{
    // Quadratic from silence; about -12 dBFS RMS and still clean at 0.5, dense and compressed at 1.
    const float i = clamp01 (intensity);
    return { (0.9f * i * i + 1.1f * i * i * i * i) * (1.0f + 3.0f * aggressive), 0.45f * aggressive };
}

NoiseOscillator::Drive NoiseOscillator::process (const Params& p, float noteHz, float* left, float* right, int n) noexcept
{
    // DRIFT: three slow walks shared by the whole voice (pitch, colour, body), 0.03 Hz and 0.3 Hz.
    const float dt = (float) n / (float) fs;
    const float cs = std::exp (-2.0f * kPi * 0.03f * dt), cf = std::exp (-2.0f * kPi * 0.3f * dt);
    const float es = std::sqrt (1.0f - cs * cs), ef = std::sqrt (1.0f - cf * cf);
    float walk[3];
    for (int i = 0; i < 3; ++i)
    {
        driftSlow[i] = cs * driftSlow[i] + es * control.gaussian();
        driftFast[i] = cf * driftFast[i] + ef * control.gaussian();
        walk[i] = std::clamp (0.8f * driftSlow[i] + 0.6f * driftFast[i], -2.0f, 2.0f) * clamp01 (p.drift);
    }

    const bool tonal = p.mode == TonalMode::tonal;
    const auto blend = CharacterBlend::from (p.character);
    const float color = std::clamp (p.color + 0.16f * walk[1], -1.0f, 1.0f);
    const float sourceSlope = NoiseGenerator::slopeOf (p.source);

    // KEY TRACKING moves the body in Tonal mode; in Experimental mode it also releases the partials.
    const float key = clamp01 (p.keyTracking);
    const float bodyTrack = std::pow (noteHz / 261.63f, key) * std::exp2 (0.12f * walk[2]);
    const float trackedHz = tonal ? noteHz : 261.63f * std::pow (noteHz / 261.63f, key);

    TonalNoiseEngine::Params t;
    t.f0 = trackedHz * std::exp2 (p.tuningSemitones / 12.0f + (tonal ? 5.0f : 40.0f) * walk[0] / 1200.0f);
    t.mode = p.mode;
    t.ratio = p.ratio;
    t.resonance = p.resonance;
    t.stability = p.stability;
    t.density = p.density;
    t.harmonicContent = p.harmonicContent;
    t.harmonicBalance = p.harmonicBalance;
    t.inharmonicity = p.inharmonicity;
    t.metallic = std::max (blend.metallic, blend.aggressive * 0.5f);
    t.slopeDbPerOctave = sourceSlope * 0.5f + NoiseColor::slopeFor (color) * 0.6f;
    t.width = p.width;
    t.instability = p.instability;
    t.leveling = p.leveling;
    t.excitation = noiseInput;
    t.bandwidthScale = p.source == NoiseType::tuned ? 0.5f : 1.0f;
    t.formantAmount = blend.organic;
    t.formantRatio = bodyTrack;

    // RESONANCE: equal-power move from broadband to tonal. Tonal mode always keeps a breath of raw noise.
    const float angle = clamp01 (p.resonance) * kPi * 0.5f;
    float tonalTarget = std::sin (angle), broadTarget = std::cos (angle);
    if (tonal) broadTarget = std::max (broadTarget, 0.035f);
    if (p.source == NoiseType::tuned) { tonalTarget = 1.0f; broadTarget = 0.0f; }
    if (first) { tonalGain = tonalTarget; broadGain = broadTarget; }

    t.f0 = std::clamp (t.f0, 4.0f, 40000.0f);
    float bl[kControlBlock], br[kControlBlock];
    const bool needBroad = broadTarget > 1.0e-5f || broadGain > 1.0e-5f;
    const bool needTonal = tonalTarget > 1.0e-5f || tonalGain > 1.0e-5f;
    if (needBroad)
    {
        generator.setType (p.source);
        generator.setDensity (p.density);
        generator.process (bl, br, n);
        if (noiseInput != 1.0f) for (int i = 0; i < n; ++i) { bl[i] *= noiseInput; br[i] *= noiseInput; }
        colour.set (color, sourceSlope);
        colour.process (bl, br, n);
        body.process (blend, bodyTrack, colour, bl, br, n);
        const float a = (1.0f - clamp01 (p.width)) * kPi * 0.25f, ca = std::cos (a), sa = std::sin (a);
        for (int i = 0; i < n; ++i) { const float l = bl[i], r = br[i]; bl[i] = ca * l + sa * r; br[i] = ca * r + sa * l; }
    }
    if (needTonal) bank.process (t, left, right, n);
    else for (int i = 0; i < n; ++i) left[i] = right[i] = 0.0f;

    const float inv = 1.0f / (float) n, ts = (tonalTarget - tonalGain) * inv, bs = (broadTarget - broadGain) * inv;
    for (int i = 0; i < n; ++i)
    {
        tonalGain += ts;
        left[i] *= tonalGain;
        right[i] *= tonalGain;
        if (needBroad) { broadGain += bs; left[i] += bl[i] * broadGain; right[i] += br[i] * broadGain; }
    }
    tonalGain = tonalTarget;
    broadGain = broadTarget;
    first = false;
    return driveFor (p.intensity, blend.aggressive);
}
} // namespace noise80::dsp
