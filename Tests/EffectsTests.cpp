// NOISE-80 phase 4: effects and the parameter list. Usage: noise80_effects_tests [group [parameter_ids.txt]]
#include "Engine.h"
#include "Parameters/ParameterDefinitions.h"
#include "TestTools.h"
#include <cstring>
#include <fstream>
#include <memory>
#include <set>

using namespace noise80;
using namespace noise80::dsp;
using namespace tools;

namespace
{
constexpr double fs = 48000.0;
struct Audio { V l, r; };

/** Runs noise bursts or any other input through the effects. */
template <typename Input> Audio run (Effects& fx, const EffectParams& p, double seconds, Input&& input, double bpm = 120.0)
{
    const size_t n = (size_t) (seconds * fs) / kControlBlock * kControlBlock;
    Audio a { V (n), V (n) };
    for (size_t i = 0; i < n; ++i) { const auto s = input (i); a.l[i] = s.first; a.r[i] = s.second; }
    for (size_t i = 0; i < n; i += kControlBlock) fx.process (p, bpm, a.l.data() + i, a.r.data() + i, kControlBlock);
    return a;
}

const auto silence = [] (size_t) { return std::pair<float, float> { 0.0f, 0.0f }; };
const auto click = [] (size_t i) { return std::pair<float, float> { i == 4800 ? 1.0f : 0.0f, 0.0f }; };
auto noise (float level, uint64_t seed = 3)
{
    auto r = std::make_shared<Random> (seed);
    return [r, level] (size_t) { const float a = r->white() * level, b = r->white() * level; return std::pair<float, float> { a, b }; };
}
auto sine (double hz, float level) { return [hz, level] (size_t i) { const float v = level * (float) std::sin (2.0 * 3.14159265358979 * hz * (double) i / fs); return std::pair<float, float> { v, v }; }; }
V part (const V& x, double a, double b) { return V (x.begin() + (long) (a * fs), x.begin() + (long) (b * fs)); }

void units()
{
    std::puts ("Single effects");
    {
        Effects fx; fx.prepare (fs); const auto a = run (fx, {}, 1, noise (0.2f)); auto g = noise (0.2f); double d = 0;
        for (size_t i = 0; i < a.l.size(); ++i) { const auto s = g (i); d = std::max (d, (double) std::abs (s.first - a.l[i]) + std::abs (s.second - a.r[i])); }
        within ("all effects off: bit-exact pass through (difference)", d, 0, 0);
    }
    {
        Effects fx; EffectParams p; p.saturation = { true, 18, 1 }; fx.prepare (fs); const auto x = part (run (fx, p, 2, sine (1000, 0.4f)).l, .5, 2); const Spectrum s (x, fs, 16384);
        within ("saturation: 3rd harmonic dB", 10 * std::log10 (s.band (2950, 3050) / s.band (950, 1050)), -30, -5);
        fx.reset(); const auto y = part (run (fx, p, 2, sine (5000, 0.8f)).l, .5, 2); const Spectrum a (y, fs, 16384);
        within ("saturation: aliasing at 13 kHz dB", 10 * std::log10 (a.band (12900, 13100) / a.band (4900, 5100)), -300, -55);
        p.saturation.mix = 0; fx.reset(); const auto z = part (run (fx, p, 2, noise (0.2f)).l, .5, 2);
        within ("saturation MIX 0: level change dB", db (rms (z) / 0.2), -1.5, 0.3);          // the converter removes the top octave edge
    }
    {
        Effects fx; EffectParams p; p.chorus = { true, 0.8f, 0.7f, 0.5f }; fx.prepare (fs); const auto a = run (fx, p, 6, sine (440, 0.3f));
        within ("chorus: mono input becomes stereo, correlation", correlation (part (a.l, 1, 6), part (a.r, 1, 6)), -0.95, 0.98);
        const Spectrum s (part (a.l, 1, 6), fs, 65536); within ("chorus: detuning stays below 40 cents (peak 24 by design), dB outside", 10 * std::log10 ((s.band (300, 430) + s.band (450, 700)) / s.band (430, 450)), -300, -25);
        within ("chorus: level change dB", db (rms (part (a.l, 1, 6)) / (0.3 / std::sqrt (2.0))), -4, 3);
        p.chorus = { true, 7, 1, 1 }; fx.reset(); const auto t = run (fx, p, 3, noise (0.2f)); within ("fast chorus turns into tremolo: 20 ms level span dB", percentileSpanDb (part (t.l, 1, 3), 960, .1, .9), 3, 12);
    }
    {
        Effects fx; EffectParams p; p.delay = { true, 250, false, 1, 0.5f, 1, 0.5f }; fx.prepare (fs); const auto a = run (fx, p, 2, click);
        size_t at = 0; for (size_t i = 6000; i < 30000; ++i) if (std::abs (a.l[i]) > std::abs (a.l[at < 6000 ? 6000 : at])) at = i;
        within ("delay time, ms", ((double) at - 4800) / fs * 1000, 249, 251);
        within ("delay: repeats cross to the other side (peak)", peak (part (a.r, .55, .65)), 0.01, 1);
        p.delay.sync = true; p.delay.beats = 0.5f; fx.reset(); const auto b = run (fx, p, 2, click, 100); at = 6000; for (size_t i = 6000; i < 30000; ++i) if (std::abs (b.l[i]) > std::abs (b.l[at])) at = i;
        within ("delay sync: 1/8 at 100 BPM, ms", ((double) at - 4800) / fs * 1000, 299, 301);
        p.delay = { true, 40, false, 1, 0.95f, 1, 1 }; fx.reset(); const auto c = run (fx, p, 20, noise (0.7f)); within ("delay at 95 % feedback, loud noise for 20 s: peak", finite (c.l) ? peak (c.l) : 1e9, 0, 4);
        const auto d = run (fx, p, 20, silence); within ("delay at 95 % feedback dies out, dB after 20 s", db (rms (part (d.l, 19, 20)) / rms (c.l)), -400, -60);
    }
    for (float size : { 0.2f, 0.6f, 1.0f })
    {
        Effects fx; EffectParams p; p.reverb = { true, size, 0, 0, 1, 1 }; fx.prepare (fs); run (fx, p, 3, noise (0.2f)); const double t60 = Reverb::decaySeconds (size); const auto a = run (fx, p, t60 * .7 + .3, silence);
        const double first = db (rms (part (a.l, .05, .15))), later = db (rms (part (a.l, .05 + t60 * .5, .15 + t60 * .5))); char n[80]; std::snprintf (n, sizeof n, "reverb SIZE %.0f %%: decay time / %.1f s", size * 100, t60);
        within (n, 30.0 / (first - later), 0.75, 1.3);
    }
    {
        Effects fx; EffectParams p; p.reverb = { true, 0.6f, 0.3f, 100, 1, 1 }; fx.prepare (fs); auto a = run (fx, p, 1, click); size_t f = 0; while (f < a.l.size() && std::abs (a.l[f]) < 1e-4f) ++f;
        within ("reverb predelay 100 ms plus the first reflection, ms", ((double) f - 4800) / fs * 1000, 100, 145);
        p.reverb.predelayMs = 0; fx.reset(); a = run (fx, p, 4, noise (.2f)); within ("reverb WIDTH 100 %: L/R correlation", correlation (part (a.l, 1, 4), part (a.r, 1, 4)), -0.3, 0.3);
        p.reverb.width = 0; fx.reset(); a = run (fx, p, 4, noise (.2f)); within ("reverb WIDTH 0: L/R correlation", correlation (part (a.l, 1, 4), part (a.r, 1, 4)), 0.999, 1.001);
        p.reverb.width = 1; const auto tone = [&] (float damping) { p.reverb.damping = damping; fx.reset(); run (fx, p, 2, noise (.2f)); const auto t = run (fx, p, 1, silence); const Spectrum s (part (t.l, .3, 1), fs, 8192); return 10 * std::log10 (s.band (4000, 12000) / s.band (200, 1000)); };
        within ("reverb DAMPING darkens the tail, dB", tone (0) - tone (1), 10, 200);
    }
}

void chain()
{
    std::puts ("Effects section");
    EffectParams all; all.saturation.on = all.chorus.on = all.delay.on = all.reverb.on = true;
    {
        Effects fx; fx.prepare (fs); run (fx, all, 2, noise (.2f)); auto p = all; p.on = false; run (fx, p, .5, noise (.2f)); auto g = noise (.2f, 9); const auto a = run (fx, p, .5, noise (.2f, 9)); double d = 0;
        for (size_t i = 0; i < a.l.size(); ++i) d = std::max (d, (double) std::abs (g (i).first - a.l[i])); within ("section bypass: exact dry signal (difference)", d, 0, 0);
        fx.reset(); run (fx, all, 3, noise (.2f)); const auto t = run (fx, all, 40, silence); within ("tail ends in true silence", peak (part (t.l, 39, 40)), 0, 0);
    }
    {
        Effects fx; fx.prepare (fs); run (fx, all, 1, sine (300, .2f)); V joined; EffectParams p = all; size_t offset = 48000;
        for (int k = 0; k < 40; ++k)
        {
            p.on = k % 2 == 0; p.chorus.on = k % 3 != 0; p.delay.on = k % 5 != 0; p.reverb.on = k % 7 != 0; p.saturation.on = k % 4 != 0;
            const auto a = run (fx, p, .1, [offset] (size_t i) { const float v = .2f * (float) std::sin (2 * 3.14159265358979 * 300 * (double) (i + offset) / fs); return std::pair<float, float> { v, v }; });
            offset += a.l.size(); joined.insert (joined.end(), a.l.begin(), a.l.end());
        }
        fx.reset(); run (fx, {}, 1, sine (300, .2f)); EffectParams only; only.reverb = { true, .6f, .4f, 0, 1, 1 };
        const auto late = run (fx, only, .01, sine (300, .2f)); double step = 0; for (size_t i = 1; i < late.l.size(); ++i) step = std::max (step, (double) std::abs (late.l[i] - late.l[i - 1]));
        within ("effect switched on during a sound fades in: largest step", step, 0, 0.02);
        const Spectrum s (joined, fs, 8192); within ("switching every effect: energy above 8 kHz dB", 10 * std::log10 (s.band (8000, 20000) / s.band (100, 1000)), -300, -60);
    }
    {
        Random r (12); double pk = 0; int bad = 0;
        for (double rate : { 44100.0, 48000.0 }) for (int k = 0; k < 30; ++k)
        {
            Effects fx; fx.prepare (rate); EffectParams p;
            for (int b = 0; b < 8; ++b)
            {
                p.on = r.unipolar() > .1f; p.saturation = { r.unipolar() > .5f, 24 * r.unipolar(), r.unipolar() }; p.chorus = { r.unipolar() > .5f, 20 * r.unipolar(), r.unipolar(), r.unipolar() };
                p.delay = { r.unipolar() > .5f, 2000 * r.unipolar(), r.unipolar() > .5f, 4 * r.unipolar(), .95f * r.unipolar(), r.unipolar(), r.unipolar() }; p.reverb = { r.unipolar() > .5f, r.unipolar(), r.unipolar(), 200 * r.unipolar(), r.unipolar(), r.unipolar() };
                const auto a = run (fx, p, .25, noise (.3f, (uint64_t) (k * 8 + b)), 30 + 200 * r.unipolar()); bad += ! (finite (a.l) && finite (a.r)); pk = std::max ({ pk, peak (a.l), peak (a.r) });
            }
        }
        within ("480 random settings: NaN", bad, 0, 0); within ("480 random settings: peak", pk, 0, 12);
    }
}

void parameters (const char* idFile)
{
    std::puts ("Parameter list");
    const auto& all = parameterDefinitions(); std::set<std::string> ids, names; int bad = 0;
    for (const auto& d : all) { ids.insert (d.id); names.insert (d.name); bad += ! (d.minimum < d.maximum && d.defaultValue >= d.minimum && d.defaultValue <= d.maximum && d.centre >= d.minimum && d.centre < d.maximum && d.apply); }
    within ("number of parameters", (double) all.size(), 248, 248); within ("unique IDs", (double) ids.size(), 248, 248); within ("unique names", (double) names.size(), 248, 248); within ("ranges and defaults are valid (errors)", bad, 0, 0);
    if (idFile != nullptr)
    {
        std::ifstream f (idFile); std::string line; size_t i = 0; int wrong = 0; while (std::getline (f, line)) { while (! line.empty() && (line.back() == '\r' || line.back() == ' ')) line.pop_back(); if (line.empty()) continue; wrong += i >= all.size() || all[i].id != line; ++i; }
        within ("IDs in the frozen list", (double) i, 248, 1e6); within ("IDs that changed since the frozen list", wrong, 0, 0);
    }
    int lost = 0;
    for (const auto& d : all) for (float t : { 0.0f, 0.13f, 0.5f, 0.77f, 1.0f })
    {
        float v = d.minimum + t * (d.maximum - d.minimum), back = -1e9f; if (d.kind != ParameterKind::continuous) v = std::round (v);
        const bool ok = parseValue (d, formatValue (d, v), back); const float tolerance = std::max (0.011f * std::abs (v), d.unit == ParameterUnit::percent || d.unit == ParameterUnit::pan || d.unit == ParameterUnit::milliseconds || d.unit == ParameterUnit::degrees ? 0.51f : 0.051f);
        if (! ok || std::abs (back - v) > tolerance) { ++lost; std::printf ("        %s: %g -> '%s' -> %g\n", d.id.c_str(), v, formatValue (d, v).c_str(), back); }
    }
    within ("text shown to the user can be typed back (errors)", lost, 0, 0);
    {   // Every parameter must reach the engine: compare the structure before and after, field by field through its bytes
        int dead = 0;
        for (const auto& d : all)
        {
            auto a = std::make_unique<EngineParams> (defaultEngineParams()), b = std::make_unique<EngineParams> (defaultEngineParams());
            d.apply (*a, d.minimum); d.apply (*b, d.maximum);
            if (std::memcmp (a.get(), b.get(), sizeof (EngineParams)) == 0) { ++dead; std::printf ("        %s changes nothing\n", d.id.c_str()); }
        }
        within ("parameters without a function", dead, 0, 0);
    }
    {   // The initial sound plays, at a sensible level, and stops
        auto e = std::make_unique<Engine>(); e->prepare (fs); const auto p = defaultEngineParams(); V l (48000 * 4), r (l.size()); const MidiEvent on[] = { { 0, 0x90, 48, 100 }, { 0, 0x90, 55, 100 }, { 0, 0x90, 64, 100 } }, off[] = { { 0, 0xB0, 123, 0 } };
        e->process (p, {}, on, 3, l.data(), r.data(), (int) l.size()); within ("initial sound, 3-note chord: RMS dB", db (rms (V (l.begin() + 96000, l.end()))), -30, -9); within ("initial sound: peak", peak (l), 0.05, 0.981);
        for (int i = 0; i < 12; ++i) e->process (p, {}, off, i == 0, l.data(), r.data(), (int) l.size()); within ("initial sound: silent 44 s after release", peak (l), 0, 1e-9);
    }
}
} // namespace

int main (int argc, char** argv)
{
    const auto wanted = [&] (const char* g) { return argc < 2 || std::strcmp (argv[1], g) == 0; };
    bool ran = false;
    if (wanted ("units")) { units(); ran = true; }
    if (wanted ("chain")) { chain(); ran = true; }
    if (wanted ("parameters")) { parameters (argc > 2 ? argv[2] : nullptr); ran = true; }
    if (! ran) { std::puts ("Unknown test group"); return 2; }
    std::printf ("%d checks, %d failed\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
