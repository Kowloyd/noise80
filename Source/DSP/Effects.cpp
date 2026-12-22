#include "Effects.h"

namespace noise80::dsp
{
//==============================================================================
void DelayLine::allocate (int minimumLength)
{
    int size = 16;
    while (size < minimumLength + 4) size *= 2;
    data.assign ((size_t) size, 0.0f);
    mask = size - 1;
    pos = 0;
}

float DelayLine::readSmooth (float delay) const noexcept
{
    const int whole = (int) delay;
    const float f = delay - (float) whole;
    const float ym = readWhole (whole - 1), y0 = readWhole (whole), y1 = readWhole (whole + 1), y2 = readWhole (whole + 2);
    const float c1 = 0.5f * (y1 - ym), c2 = ym - 2.5f * y0 + 2.0f * y1 - 0.5f * y2, c3 = 0.5f * (y2 - ym) + 1.5f * (y0 - y1);
    return ((c3 * f + c2) * f + c1) * f + y0;
}

//==============================================================================
void Saturation::reset() noexcept { os.reset(); presence = drive = blend = {}; }

void Saturation::process (bool on, float driveDb, float mix, float k, float* left, float* right, int n) noexcept
{
    if (! on && presence.value == 0.0f) return;
    if (presence.value == 0.0f) { os.reset(); drive.value = driveDb; blend.value = mix; }
    const float p0 = presence.value, p1 = presence.advance (on ? 1.0f : 0.0f, k);
    const float g0 = dbToGain (drive.value), g1 = dbToGain (drive.advance (driveDb, k));
    const float m0 = blend.value, m1 = blend.advance (clamp01 (mix), k);

    // Dry and wet are mixed inside the oversampled stage, so both see the same phase and cannot comb.
    float l[2 * kControlBlock], r[2 * kControlBlock], ol[kControlBlock], outR[kControlBlock];
    os.up (left, right, l, r, n);
    const float c0 = std::pow (g0, -0.6f), c1 = std::pow (g1, -0.6f), inv = 0.5f / (float) n;
    const F4 bias (0.1f), offset (softClip (0.1f));
    for (int i = 0; i < 2 * n; ++i)
    {
        const float t = (float) (i + 1) * inv;
        const F4 x = F4::pair (l[i], r[i]);
        const F4 wet = (softClip (x * F4 (lerp (g0, g1, t)) + bias) - offset) * F4 (lerp (c0, c1, t));
        float y[4];
        (x + (wet - x) * F4 (lerp (m0, m1, t))).store (y);
        l[i] = y[0];
        r[i] = y[1];
    }
    os.down (l, r, ol, outR, n);
    for (int i = 0; i < n; ++i)
    {
        const float p = lerp (p0, p1, (float) (i + 1) / (float) n);
        left[i] += (ol[i] - left[i]) * p;
        right[i] += (outR[i] - right[i]) * p;
    }
}

//==============================================================================
void Chorus::prepare (double sampleRate)
{
    fs = sampleRate;
    for (auto& l : line) l.allocate ((int) (0.03 * fs));
    lpA = 1.0f - (float) std::exp (-2.0 * kPi * 7500.0 / fs);
    reset();
}

void Chorus::reset() noexcept
{
    for (auto& l : line) l.clear();
    amount = {};
    lowpass[0] = lowpass[1] = 0.0f;
    phase = 0.0;
    fresh = true;
}

void Chorus::process (bool on, float rateHz, float depth, float mix, float k, float* left, float* right, int n) noexcept
{
    if (! on && amount.value == 0.0f) { if (! fresh) reset(); return; }
    const float a0 = amount.value, a1 = amount.advance (on ? clamp01 (mix) : 0.0f, k);
    depth = clamp01 (depth);
    rateHz = std::clamp (rateHz, 0.05f, 20.0f);
    phase += rateHz * n / fs;
    phase -= std::floor (phase);

    // Limiting the sweep above 1 Hz keeps the detuning musical instead of seasick.
    const float sweepMs = 4.0f * depth / std::max (1.0f, rateHz);
    const float tremolo = 0.6f * depth * clamp01 ((rateHz - 3.0f) / 4.0f);
    float delay[2][2], level[2];
    for (int c = 0; c < 2; ++c)
    {
        const float x = (float) phase + (c == 0 ? 0.0f : 0.25f);
        for (int t = 0; t < 2; ++t)
            delay[c][t] = (8.0f + 3.0f * (float) t + sweepMs * std::sin (2.0f * kPi * (x + 0.5f * (float) t))) * 0.001f * (float) fs;
        level[c] = 1.0f - tremolo * (0.5f + 0.5f * std::sin (2.0f * kPi * ((float) phase + (c == 0 ? 0.0f : 0.5f))));
        if (fresh) { lastLevel[c] = level[c]; for (int t = 0; t < 2; ++t) lastDelay[c][t] = delay[c][t]; }
    }
    fresh = false;

    float* const io[2] = { left, right };
    const float inv = 1.0f / (float) n;
    const float dry0 = std::cos (a0 * kPi * 0.5f), dry1 = std::cos (a1 * kPi * 0.5f), wet0 = std::sin (a0 * kPi * 0.5f), wet1 = std::sin (a1 * kPi * 0.5f);
    for (int c = 0; c < 2; ++c)
        for (int i = 0; i < n; ++i)
        {
            const float t = (float) (i + 1) * inv, x = io[c][i];
            line[c].push (x);
            const float taps = line[c].readSmooth (lerp (lastDelay[c][0], delay[c][0], t)) + line[c].readSmooth (lerp (lastDelay[c][1], delay[c][1], t));
            lowpass[c] += (0.7071f * taps - lowpass[c]) * lpA;
            const float a = lerp (a0, a1, t), am = 1.0f + (lerp (lastLevel[c], level[c], t) - 1.0f) * a;
            io[c][i] = (x * lerp (dry0, dry1, t) + lowpass[c] * lerp (wet0, wet1, t)) * am;
        }
    for (int c = 0; c < 2; ++c) { lastLevel[c] = level[c]; for (int t = 0; t < 2; ++t) lastDelay[c][t] = delay[c][t]; }
}

//==============================================================================
void StereoDelay::prepare (double sampleRate)
{
    fs = sampleRate;
    for (auto& l : line) l.allocate ((int) (kMaxSeconds * fs) + kControlBlock);
    glide = 1.0f - (float) std::exp (-1.0 / (0.09 * fs));
    hpA = 1.0f - (float) std::exp (-2.0 * kPi * 90.0 / fs);
    reset();
}

void StereoDelay::reset() noexcept
{
    for (auto& l : line) l.clear();
    amount = feed = {};
    for (int c = 0; c < 2; ++c) low[c] = high[c] = 0.0f;
    fresh = true;
}

void StereoDelay::process (bool on, float seconds, float feedback, float tone, float mix, float k, float* left, float* right, int n) noexcept
{
    if (! on && amount.value == 0.0f) { if (! fresh) reset(); return; }
    const float target = std::clamp (seconds, 0.001f, kMaxSeconds) * (float) fs;
    if (fresh) { time = target; feed.value = feedback; fresh = false; }
    const float a0 = amount.value, a1 = amount.advance (on ? clamp01 (mix) : 0.0f, k);
    const float f0 = feed.value, f1 = feed.advance (std::clamp (feedback, 0.0f, kMaxFeedback), k);
    const float lpA = 1.0f - std::exp (-2.0f * kPi * 700.0f * std::pow (24.0f, clamp01 (tone)) / (float) fs);
    constexpr float cross = 0.35f;
    const float inv = 1.0f / (float) n;
    for (int i = 0; i < n; ++i)
    {
        const float t = (float) (i + 1) * inv;
        time += (target - time) * glide;
        float wet[2] = { line[0].readSmooth (std::max (2.0f, time)), line[1].readSmooth (std::max (2.0f, time)) };
        for (int c = 0; c < 2; ++c)
        {
            low[c] += (wet[c] - low[c]) * lpA;
            high[c] += (low[c] - high[c]) * hpA;
            wet[c] = low[c] - high[c];
        }
        // Loop gain never exceeds 0.95 and the soft clip bounds it even while the parameters move.
        const float f = lerp (f0, f1, t);
        const float back[2] = { (1.0f - cross) * wet[0] + cross * wet[1], (1.0f - cross) * wet[1] + cross * wet[0] };
        line[0].push (2.0f * softClip (0.5f * (left[i] + f * back[0])));
        line[1].push (2.0f * softClip (0.5f * (right[i] + f * back[1])));
        // The dry signal keeps its level up to 50 % MIX and fades out only above that.
        const float a = lerp (a0, a1, t), dry = std::min (1.0f, 2.0f - 2.0f * a), w = std::min (1.0f, 2.0f * a);
        left[i] = left[i] * dry + wet[0] * w;
        right[i] = right[i] * dry + wet[1] * w;
    }
}

//==============================================================================
namespace
{
constexpr float lineMs[Reverb::kLines] = { 27.65f, 32.48f, 37.52f, 42.77f, 48.15f, 54.02f, 60.60f, 67.73f };
constexpr float diffuserMs[Reverb::kDiffusers] = { 2.23f, 2.96f, 5.77f, 7.90f };
}

void Reverb::prepare (double sampleRate)
{
    fs = sampleRate;
    for (int i = 0; i < kLines; ++i) line[i].allocate ((int) (lineMs[i] * 0.001 * fs) + 32);
    for (int c = 0; c < 2; ++c)
    {
        pre[c].allocate ((int) (0.2 * fs) + 8);
        for (int d = 0; d < kDiffusers; ++d)
        {
            diffuserLength[c][d] = (int) ((diffuserMs[d] + 0.31f * (float) c) * 0.001 * fs);
            diffuser[c][d].allocate (diffuserLength[c][d] + 1);
        }
    }
    lowCutA = 1.0f - (float) std::exp (-2.0 * kPi * 70.0 / fs);
    reset();
}

void Reverb::reset() noexcept
{
    for (auto& l : line) l.clear();
    for (int c = 0; c < 2; ++c) { pre[c].clear(); lowCut[c] = 0.0f; for (auto& d : diffuser[c]) d.clear(); }
    for (auto& d : damp) d = 0.0f;
    amount = {};
    phase = 0.0;
    fresh = true;
}

void Reverb::process (bool on, float size, float damping, float predelayMs, float width, float mix, float k, float* left, float* right, int n) noexcept
{
    if (! on && amount.value == 0.0f) { if (! fresh) reset(); return; }
    const float preTarget = std::clamp (predelayMs, 0.0f, 200.0f) * 0.001f * (float) fs + 1.0f;
    if (fresh) { sizeNow.value = size; widthNow.value = width; preNow.value = preTarget; }
    const float a0 = amount.value, a1 = amount.advance (on ? clamp01 (mix) : 0.0f, k);
    const float w0 = widthNow.value, w1 = widthNow.advance (clamp01 (width), k);
    const float p0 = preNow.value, p1 = preNow.advance (preTarget, k * 0.2f);
    // Room size moves the line lengths, so it glides slowly to avoid pitch swoops.
    const float s = sizeNow.advance (clamp01 (size), k * 0.1f), scale = 0.5f + 0.5f * s, t60 = decaySeconds (size);
    const float dampA = 1.0f - std::exp (-2.0f * kPi * 15000.0f * std::pow (0.08f, clamp01 (damping)) / (float) fs);

    phase += 0.31 * n / fs;
    phase -= std::floor (phase);
    float length[kLines], gain[kLines];
    for (int i = 0; i < kLines; ++i)
    {
        // Slow movement of a few samples breaks up metallic modes.
        length[i] = lineMs[i] * scale * 0.001f * (float) fs + 5.0f * std::sin (2.0f * kPi * ((float) phase + (float) i / (float) kLines)) + 6.0f;
        gain[i] = std::pow (10.0f, -3.0f * length[i] / ((float) fs * t60));
        if (fresh) lastLength[i] = length[i];
    }
    fresh = false;

    const float inv = 1.0f / (float) n;
    float* const io[2] = { left, right };
    for (int i = 0; i < n; ++i)
    {
        const float t = (float) (i + 1) * inv;
        float in[2];
        for (int c = 0; c < 2; ++c)
        {
            lowCut[c] += (io[c][i] - lowCut[c]) * lowCutA;
            pre[c].push (io[c][i] - lowCut[c]);
            float x = pre[c].read (lerp (p0, p1, t));
            for (int d = 0; d < kDiffusers; ++d)
            {
                const float z = diffuser[c][d].readWhole (diffuserLength[c][d]), v = x - 0.62f * z;
                diffuser[c][d].push (v);
                x = z + 0.62f * v;
            }
            in[c] = x;
        }

        float v[kLines];
        for (int l = 0; l < kLines; ++l)
        {
            const float z = line[l].read (lerp (lastLength[l], length[l], t));
            damp[l] += (z - damp[l]) * dampA;
            v[l] = damp[l];
        }
        const float wetL = 0.5f * (v[0] - v[2] + v[4] - v[6]), wetR = 0.5f * (v[1] - v[3] + v[5] - v[7]);

        // Orthogonal 8x8 Hadamard mix: energy-neutral, so the line gains alone set the decay.
        for (int step = 1; step < kLines; step *= 2)
            for (int a = 0; a < kLines; a += 2 * step)
                for (int b = a; b < a + step; ++b) { const float x = v[b], y = v[b + step]; v[b] = x + y; v[b + step] = x - y; }
        for (int l = 0; l < kLines; ++l) line[l].push (0.35355339f * v[l] * gain[l] + 0.5f * in[l & 1]);

        const float w = lerp (w0, w1, t), mid = 0.5f * (wetL + wetR), side = 0.5f * (wetL - wetR) * w;
        const float a = lerp (a0, a1, t), dry = std::min (1.0f, 2.0f - 2.0f * a), wet = std::min (1.0f, 2.0f * a);
        left[i] = left[i] * dry + (mid + side) * wet;
        right[i] = right[i] * dry + (mid - side) * wet;
    }
    for (int l = 0; l < kLines; ++l) lastLength[l] = length[l];
}

//==============================================================================
void Effects::prepare (double sampleRate)
{
    fs = sampleRate;
    chorus.prepare (fs);
    delay.prepare (fs);
    reverb.prepare (fs);
    reset();
}

void Effects::reset() noexcept
{
    saturation.reset();
    chorus.reset();
    delay.reset();
    reverb.reset();
    presence.value = 0.0f;
    quietSamples = 0;
    fresh = clean = true;
    hadSignal = false;
}

void Effects::processUnits (const EffectParams& p, double bpm, float k, float* left, float* right, int n) noexcept
{
    saturation.process (p.saturation.on, p.saturation.driveDb, p.saturation.mix, k, left, right, n);
    chorus.process (p.chorus.on, p.chorus.rateHz, p.chorus.depth, p.chorus.mix, k, left, right, n);
    const float seconds = p.delay.sync ? p.delay.beats * 60.0f / (float) std::clamp (bpm, 20.0, 999.0) : p.delay.timeMs * 0.001f;
    delay.process (p.delay.on, seconds, p.delay.feedback, p.delay.tone, p.delay.mix, k, left, right, n);
    reverb.process (p.reverb.on, p.reverb.size, p.reverb.damping, p.reverb.predelayMs, p.reverb.width, p.reverb.mix, k, left, right, n);
}

void Effects::process (const EffectParams& p, double bpm, float* left, float* right, int n) noexcept
{
    if (fresh) { presence.value = p.on ? 1.0f : 0.0f; fresh = false; }
    const bool any = p.saturation.on || p.chorus.on || p.delay.on || p.reverb.on;
    if (! p.on && presence.value == 0.0f)
    {
        if (! clean) { reset(); fresh = false; }
        return;
    }
    float peakIn = 0.0f;
    for (int i = 0; i < n; ++i) peakIn = std::max (peakIn, std::max (std::abs (left[i]), std::abs (right[i])));
    const bool afterSilence = ! hadSignal;
    hadSignal = peakIn > 0.0f;
    if (! any && clean) { presence.value = p.on ? 1.0f : 0.0f; return; }
    if (clean && peakIn == 0.0f) return;                        // asleep: no input, no tail
    if (clean && afterSilence)
    {
        // Waking up for a new note: put every effect at its setting at once, so the attack is not left dry.
        // Effects switched on while a sound is playing still fade in.
        float zeroL[kControlBlock] {}, zeroR[kControlBlock] {};
        presence.value = p.on ? 1.0f : 0.0f;
        processUnits (p, bpm, 1.0f, zeroL, zeroR, n);
    }
    clean = false;

    float dryL[kControlBlock], dryR[kControlBlock];
    std::copy (left, left + n, dryL);
    std::copy (right, right + n, dryR);
    const float k = 1.0f - std::exp (-(float) n / (0.012f * (float) fs));

    processUnits (p, bpm, k, left, right, n);

    const float e0 = presence.value, e1 = presence.advance (p.on ? 1.0f : 0.0f, k);
    float peakOut = 0.0f;
    for (int i = 0; i < n; ++i)
    {
        if (e0 < 1.0f || e1 < 1.0f)
        {
            const float e = lerp (e0, e1, (float) (i + 1) / (float) n);
            left[i] = dryL[i] + (left[i] - dryL[i]) * e;
            right[i] = dryR[i] + (right[i] - dryR[i]) * e;
        }
        peakOut = std::max (peakOut, std::max (std::abs (left[i]), std::abs (right[i])));
    }

    // Below -130 dB for longer than the longest delay means nothing is left in the buffers.
    quietSamples = peakIn == 0.0f && peakOut < 3.0e-7f ? quietSamples + n : 0;
    if ((double) quietSamples > (StereoDelay::kMaxSeconds + 0.5) * fs) { reset(); fresh = false; presence.value = p.on ? 1.0f : 0.0f; }
}
} // namespace noise80::dsp
