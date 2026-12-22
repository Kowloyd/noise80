// Renders a few phrases straight from the DSP core to a WAV file, without a plugin host.
#include "TestChain.h"
#include <cstdio>
#include <cstring>

using namespace noise80::dsp;

namespace
{
constexpr double fs = 48000.0;
struct Note { float pitch; double start, length; float velocity = 0.8f; };

void addPhrase (std::vector<float>& out, const Patch& p, const std::vector<Note>& notes, double seconds, float gain)
{
    const size_t offset = out.size();
    const size_t frames = (size_t) (seconds * fs) / kControlBlock * kControlBlock;
    std::vector<float> mix (frames * 2, 0.0f);
    uint64_t seed = 11;
    for (const auto& n : notes)
    {
        Chain c;
        c.velocity = n.velocity;
        c.start (fs, n.pitch, ++seed, p);
        bool held = true;
        float l[kControlBlock], r[kControlBlock];
        for (size_t i = (size_t) (n.start * fs) / kControlBlock * kControlBlock; i < frames && (held || c.amp.isActive()); i += kControlBlock)
        {
            if (held && (double) i / fs >= n.start + n.length) { c.release(); held = false; }
            c.process (p, l, r, kControlBlock);
            for (int k = 0; k < kControlBlock; ++k) { mix[2 * (i + (size_t) k)] += l[k] * n.velocity; mix[2 * (i + (size_t) k) + 1] += r[k] * n.velocity; }
        }
    }
    float peak = 1.0e-6f;
    for (float v : mix) peak = std::max (peak, std::abs (v));
    for (float& v : mix) v *= gain / peak;
    out.resize (offset + mix.size() + 24000);
    std::copy (mix.begin(), mix.end(), out.begin() + (long) offset);
}

bool writeWav (const char* path, const std::vector<float>& x)
{
    std::FILE* f = std::fopen (path, "wb");
    if (f == nullptr) return false;
    const auto u32 = [f] (uint32_t v) { for (int i = 0; i < 4; ++i) std::fputc ((int) (v >> (8 * i)) & 255, f); };
    const auto u16 = [f] (uint32_t v) { for (int i = 0; i < 2; ++i) std::fputc ((int) (v >> (8 * i)) & 255, f); };
    const uint32_t bytes = (uint32_t) x.size() * 2;
    std::fputs ("RIFF", f); u32 (36 + bytes); std::fputs ("WAVEfmt ", f); u32 (16); u16 (1); u16 (2);
    u32 ((uint32_t) fs); u32 ((uint32_t) fs * 4); u16 (4); u16 (16); std::fputs ("data", f); u32 (bytes);
    for (float v : x) u16 ((uint32_t) (uint16_t) (int16_t) std::lrint (std::clamp (v, -1.0f, 1.0f) * 32767.0f));
    return std::fclose (f) == 0;
}
} // namespace

int main (int argc, char** argv)
{
    std::vector<float> out;
    const std::vector<Note> chords = { { 48, 0, 6 }, { 55, .1, 6 }, { 64, .2, 6 }, { 72, .3, 6 }, { 45, 6.5, 6 }, { 52, 6.6, 6 }, { 60, 6.7, 6 }, { 69, 6.8, 6 } };

    Patch pad;                                      // 1. warm tonal pad
    pad.osc.source = NoiseType::pink; pad.osc.resonance = 0.86f; pad.osc.character = 0.3f; pad.osc.drift = 0.35f; pad.osc.width = 0.8f;
    pad.filter.lpHz = 1400; pad.lpKey = 0.4f; pad.lpEnvOctaves = 2; pad.filterEnv = { 0.5f, 0.3f, 2.0f, 3.0f, 3.0f };
    pad.amp = { 1.2f, 2.0f, 0.85f, 3.0f };
    addPhrase (out, pad, chords, 16.5, 0.7f);

    Patch choir;                                    // 2. breathy, vocal
    choir.osc.source = NoiseType::white; choir.osc.resonance = 0.68f; choir.osc.character = 0.0f; choir.osc.keyTracking = 0.15f;
    choir.osc.harmonicContent = 0.85f; choir.osc.instability = 0.35f; choir.osc.stability = 0.6f; choir.osc.width = 0.9f;
    choir.filter.lpHz = 5000; choir.filter.hpHz = 120; choir.amp = { 0.6f, 1, 0.9f, 2.0f };
    addPhrase (out, choir, { { 57, 0, 5 }, { 64, 0, 5 }, { 69, 1, 4 }, { 72, 2, 3 } }, 8, 0.65f);

    Patch metal;                                    // 3. struck metal
    metal.osc.mode = TonalMode::experimental; metal.osc.ratio = RatioSet::bell; metal.osc.stability = 0.1f; metal.osc.character = 0.67f;
    metal.osc.resonance = 0.95f; metal.osc.harmonicContent = 0.85f; metal.osc.color = 0.3f; metal.osc.density = 1; metal.osc.drift = 0.1f;
    metal.lpEnvOctaves = 3; metal.filter.lpHz = 2500; metal.filterEnv = { 0, 1, 0, 1.2f, 1 }; metal.amp = { 0, 3.0f, 0, 2.5f };
    addPhrase (out, metal, { { 60, 0, 3 }, { 67, .6, 3 }, { 74, 1.2, 3 }, { 79, 1.8, 3 }, { 72, 3, 3 } }, 7, 0.6f);

    Patch grains;                                   // 4. separate grains that fill up into noise
    grains.osc.source = NoiseType::white; grains.osc.color = -0.2f; grains.osc.density = 0; grains.osc.resonance = 0.12f; grains.osc.character = 0.333f;
    grains.osc.mode = TonalMode::experimental; grains.osc.intensity = 0.45f; grains.osc.width = 1; grains.amp = { 0.1f, 1, 1, 1 };
    grains.lfo.wave = LfoWave::saw; grains.lfo.rateHz = 0.16f; grains.slots[0] = { ModSource::lfo, ModDestination::density, 0.8f, false };
    grains.filter.lpHz = 9000;
    addPhrase (out, grains, { { 50, 0, 6 } }, 7, 0.6f);

    Patch rage;                                     // 5. aggressive low drone
    rage.osc.source = NoiseType::brown; rage.osc.character = 1; rage.osc.intensity = 0.85f; rage.osc.resonance = 0.8f; rage.osc.harmonicContent = 0.9f;
    rage.osc.instability = 0.5f; rage.filter.lpHz = 700; rage.filter.lpResonance = 0.65f; rage.filter.saturation = 0.8f;
    rage.lfo.rateHz = 0.15f; rage.slots[0] = { ModSource::lfo, ModDestination::lpCutoff, 0.35f, true }; rage.amp = { 0.8f, 1, 1, 2 };
    addPhrase (out, rage, { { 33, 0, 7 }, { 40, 0, 7 } }, 9.5, 0.7f);

    const char* path = argc > 1 ? argv[1] : "noise80_phase2_demo.wav";
    if (! writeWav (path, out)) { std::fprintf (stderr, "Cannot write %s\n", path); return 1; }
    std::printf ("%s: %.1f s\n", path, (double) out.size() / 2 / fs);
    return 0;
}
