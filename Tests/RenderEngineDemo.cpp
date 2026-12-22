// Plays short phrases through the complete phase 3 engine and writes a WAV file.
#include "Engine.h"
#include <cstdio>
#include <memory>
#include <vector>

using namespace noise80::dsp;

namespace
{
constexpr double fs = 48000.0;
struct Ev { double t; int status, d1, d2; };
using Song = std::vector<Ev>;

void chord (Song& s, double t, double length, std::initializer_list<int> notes, int velocity = 90)
{
    double strum = 0.0;
    for (int n : notes) { s.push_back ({ t + strum, 0x90, n, velocity }); s.push_back ({ t + length, 0x80, n, 0 }); strum += 0.03; }
}

template <typename Automate>
void phrase (std::vector<float>& out, EngineParams p, Song s, double seconds, Automate&& automate)
{
    std::sort (s.begin(), s.end(), [] (const Ev& a, const Ev& b) { return a.t < b.t; });
    auto e = std::make_unique<Engine>();
    e->prepare (fs);
    float l[256], r[256];
    size_t next = 0;
    std::vector<MidiEvent> ev;
    for (long pos = 0; pos < (long) (seconds * fs); pos += 256)
    {
        automate (p, (double) pos / fs);
        ev.clear();
        for (; next < s.size() && (long) (s[next].t * fs) < pos + 256; ++next)
            ev.push_back ({ (int) ((long) (s[next].t * fs) - pos), (uint8_t) s[next].status, (uint8_t) s[next].d1, (uint8_t) s[next].d2 });
        e->process (p, {}, ev.data(), (int) ev.size(), l, r, 256);
        for (int i = 0; i < 256; ++i) { out.push_back (l[i]); out.push_back (r[i]); }
    }
    out.insert (out.end(), 19200, 0.0f);
}
const auto still = [] (EngineParams&, double) {};

EngineParams padPatch()
{
    EngineParams p;
    auto& u = p.layer[upper]; auto& w = p.layer[lower];
    u.osc.source = NoiseType::pink; u.osc.resonance = 0.86f; u.osc.character = 0.3f; u.osc.drift = 0.3f; u.osc.width = 0.8f;
    u.lp = { 1500, 0.1f, 0.4f, 0.35f }; u.lpEnv = { 0.5f, 0.2f, 1.5f, 3, 3 }; u.amp = { 0.9f, 2, 0.85f, 2.5f }; u.pan = -0.15f;
    w = u; w.osc.source = NoiseType::white; w.osc.character = 0.05f; w.osc.resonance = 0.72f; w.osc.harmonicContent = 0.7f; w.osc.keyTracking = 0.2f;
    w.detuneCents = 5; w.feet = Feet::f4; w.volumeDb = -9; w.pan = 0.25f; w.amp.attack = 2.0f; w.lp.hz = 3500; w.osc.instability = 0.25f;
    return p;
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
    const auto mark = [&out] (const char* name) { std::printf ("%5.1f s  %s\n", (double) out.size() / 2 / fs, name); };

    mark ("UPPER + LOWER pad");
    { Song s; chord (s, 0, 4.4, { 45, 52, 60, 64, 71 }); chord (s, 4.5, 4.4, { 41, 53, 57, 64, 72 }); chord (s, 9, 5, { 48, 52, 55, 67, 74 }); auto p = padPatch(); p.global.volumeDb = 5; phrase (out, p, s, 17, still); }

    mark ("Polyphonic aftertouch: one note after another swells inside a held chord");
    {
        auto p = padPatch(); p.global.volumeDb = 5; for (auto& l : p.layer) { l.lp.hz = 650; l.aftertouch.cutoff = 0.65f; l.aftertouch.harmonics = 0.4f; l.aftertouch.intensity = 0.25f; l.amp.attack = 0.4f; }
        Song s; chord (s, 0, 9, { 48, 55, 63, 70 }, 80); const int notes[] = { 70, 63, 55, 48 };
        for (int k = 0; k < 4; ++k) for (int i = 0; i <= 60; ++i) s.push_back ({ 1.0 + 1.9 * k + i * 0.03, 0xA0, notes[k], (int) (127 * std::sin (kPi * (float) i / 60)) });
        phrase (out, p, s, 11.5, still);
    }

    mark ("Split: bass left, legato lead with portamento and ribbon right");
    {
        EngineParams p; auto& u = p.layer[upper]; auto& w = p.layer[lower]; p.global.playMode = PlayMode::split; p.global.splitNote = 56; p.global.voiceMode = VoiceMode::legato; p.global.portamento = 0.5f; p.global.volumeDb = 7;
        u.osc.harmonicContent = 0.75f; u.lp = { 2200, 0.3f, 0.5f, 0.3f }; u.lpEnv = { 0.3f, 0.5f, 0.15f, 0.8f, 0.4f }; u.amp = { 0.04f, 0.5f, 0.8f, 0.6f }; u.pan = 0.15f;
        w.osc.source = NoiseType::brown; w.osc.resonance = 0.88f; w.osc.stability = 0.9f; w.portamento = false; w.osc.harmonicContent = 0.6f; w.osc.intensity = 0.65f; w.lp = { 420, 0.35f, 0.4f, 0.4f }; w.lpEnv = { 0, 0.8f, 0, 0.35f, 0.2f }; w.amp = { 0, 0.6f, 0.4f, 0.25f }; w.volumeDb = 2;
        Song s; const int bass[] = { 33, 33, 45, 33, 29, 29, 41, 29, 36, 36, 48, 36, 31, 31, 43, 31 }; for (int i = 0; i < 16; ++i) { s.push_back ({ i * 0.5, 0x90, bass[i], 100 }); s.push_back ({ i * 0.5 + 0.4, 0x80, bass[i], 0 }); }
        const Ev lead[] = { { 0.5, 0, 69, 0 }, { 1.5, 0, 72, 0 }, { 2.0, 0, 76, 0 }, { 3.5, 0, 74, 0 }, { 4.0, 0, 72, 0 }, { 5.0, 0, 67, 0 }, { 6.0, 0, 71, 0 } }; for (size_t i = 0; i < 7; ++i) { s.push_back ({ lead[i].t, 0x90, lead[i].d1, 90 }); s.push_back ({ i < 6 ? lead[i + 1].t + 0.05 : 8.2, 0x80, lead[i].d1, 0 }); }
        for (int i = 0; i < 100; ++i) s.push_back ({ 6.6 + i * 0.015, 0xE0, 0, std::clamp (64 + (int) (40.0f * std::sin ((float) i * 0.55f) * (float) i / 100.0f), 0, 127) });
        phrase (out, p, s, 9.5, still);
    }

    mark ("Ring Modulation between the layers, AMOUNT automated");
    {
        auto p = padPatch(); p.layer[lower].feet = Feet::f5; p.layer[lower].volumeDb = 0; p.layer[lower].detuneCents = 0; p.global.volumeDb = -1; for (auto& l : p.layer) { l.osc.resonance = 0.95f; l.amp.attack = 0.02f; l.osc.harmonicContent = 0.35f; l.lp.hz = 4000; }
        p.global.ring = { true, 0, 1, 0, 0.01f, 1 }; Song s; chord (s, 0, 7, { 57, 64, 69 });
        phrase (out, p, s, 10, [] (EngineParams& q, double t) { q.global.ring.amount = 0.12f + 0.75f * clamp01 ((float) t / 6.5f); });
    }

    const char* path = argc > 1 ? argv[1] : "noise80_phase3_demo.wav";
    if (! writeWav (path, out)) { std::fprintf (stderr, "Cannot write %s\n", path); return 1; }
    float peak = 0; for (float v : out) peak = std::max (peak, std::abs (v));
    std::printf ("%s: %.1f s, peak %.2f\n", path, (double) out.size() / 2 / fs, peak);
    return 0;
}
