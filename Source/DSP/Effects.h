#pragma once
#include "Oversampler.h"
#include <vector>

namespace noise80::dsp
{
struct EffectParams
{
    bool on = true;                 // bypass for the whole section
    struct { bool on = false; float driveDb = 6.0f, mix = 0.5f; } saturation;
    struct { bool on = false; float rateHz = 0.6f, depth = 0.5f, mix = 0.5f; } chorus;
    struct { bool on = false; float timeMs = 420.0f; bool sync = false; float beats = 0.75f, feedback = 0.35f, tone = 0.5f, mix = 0.25f; } delay;
    struct { bool on = false; float size = 0.6f, damping = 0.4f, predelayMs = 20.0f, width = 1.0f, mix = 0.3f; } reverb;
};

/** Power-of-two circular buffer. Memory is allocated in prepare() only. */
class DelayLine
{
public:
    void allocate (int minimumLength);
    void clear() noexcept { std::fill (data.begin(), data.end(), 0.0f); pos = 0; }
    void push (float x) noexcept { data[(size_t) pos] = x; pos = (pos + 1) & mask; }
    /** delay >= 1: 1 is the sample pushed last. */
    float read (float delay) const noexcept
    {
        const int whole = (int) delay;
        const float f = delay - (float) whole;
        const float a = data[(size_t) ((pos - whole) & mask)], b = data[(size_t) ((pos - whole - 1) & mask)];
        return a + (b - a) * f;
    }
    /** Cubic Hermite: keeps the treble steady while the delay is modulated. delay >= 2. */
    float readSmooth (float delay) const noexcept;
    float readWhole (int delay) const noexcept { return data[(size_t) ((pos - delay) & mask)]; }

private:
    std::vector<float> data { 0.0f };
    int pos = 0, mask = 0;
};

/** Moves towards a target in blocks; the caller interpolates between before and after. */
struct BlockSmoother
{
    float value = 0.0f;
    float advance (float target, float coefficient) noexcept
    {
        value += (target - value) * coefficient;
        if (std::abs (target - value) < 1.0e-5f) value = target;
        return value;
    }
};

class Saturation
{
public:
    void reset() noexcept;
    void process (bool on, float driveDb, float mix, float smoothing, float* left, float* right, int n) noexcept;
private:
    Oversampler2x os;
    BlockSmoother presence, drive, blend;
};

/** Four modulated taps in the style of a bucket-brigade ensemble. Above about 4 Hz it turns into a
    rotary-like tremolo with amplitude movement, the way the CS-80 CHORUS/TREMOLO switch does. */
class Chorus
{
public:
    void prepare (double sampleRate);
    void reset() noexcept;
    void process (bool on, float rateHz, float depth, float mix, float smoothing, float* left, float* right, int n) noexcept;
private:
    double fs = 48000.0, phase = 0.0;
    DelayLine line[2];
    BlockSmoother amount;
    float lastDelay[2][2] {}, lastLevel[2] {}, lowpass[2] {}, lpA = 0.5f;
    bool fresh = true;
};

/** Two delay lines with cross feedback, so repeats spread sideways. Time changes glide like tape. */
class StereoDelay
{
public:
    static constexpr float kMaxSeconds = 2.0f, kMaxFeedback = 0.95f;
    void prepare (double sampleRate);
    void reset() noexcept;
    void process (bool on, float seconds, float feedback, float tone, float mix, float smoothing, float* left, float* right, int n) noexcept;
private:
    double fs = 48000.0;
    DelayLine line[2];
    BlockSmoother amount, feed;
    float time = 0.0f, low[2] {}, high[2] {}, glide = 0.001f, hpA = 0.01f;
    bool fresh = true;
};

/** Eight-line feedback delay network behind four diffusers per channel. */
class Reverb
{
public:
    static constexpr int kLines = 8, kDiffusers = 4;
    void prepare (double sampleRate);
    void reset() noexcept;
    void process (bool on, float size, float damping, float predelayMs, float width, float mix, float smoothing, float* left, float* right, int n) noexcept;
    static float decaySeconds (float size) noexcept { return 0.4f * std::pow (30.0f, clamp01 (size)); }
private:
    double fs = 48000.0;
    DelayLine line[kLines], diffuser[2][kDiffusers], pre[2];
    BlockSmoother amount, sizeNow, widthNow, preNow;
    float damp[kLines] {}, lastLength[kLines] {}, lowCut[2] {}, lowCutA = 0.01f;
    int diffuserLength[2][kDiffusers] {};
    double phase = 0.0;
    bool fresh = true;
};

/** Saturation, Chorus, Delay, Reverb and the section bypass. With everything off the signal passes bit for bit. */
class Effects
{
public:
    void prepare (double sampleRate);
    void reset() noexcept;
    /** numSamples <= kControlBlock. */
    void process (const EffectParams&, double bpm, float* left, float* right, int numSamples) noexcept;

private:
    void processUnits (const EffectParams&, double bpm, float smoothing, float* left, float* right, int numSamples) noexcept;
    double fs = 48000.0;
    Saturation saturation;
    Chorus chorus;
    StereoDelay delay;
    Reverb reverb;
    BlockSmoother presence;
    long quietSamples = 0;
    bool fresh = true, clean = true, hadSignal = false;
};
} // namespace noise80::dsp
