// NOISE-80 phase 2: DSP tests without any framework. Usage: noise80_dsp_tests [group ...]
#include "TestChain.h"
#include "TestTools.h"
#include <atomic>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <new>

using namespace noise80::dsp;
using namespace tools;

static std::atomic<long> allocations { 0 };
static void* countedAlloc (std::size_t n) { ++allocations; if (void* p = std::malloc (n ? n : 1)) return p; throw std::bad_alloc(); }
void* operator new (std::size_t n) { return countedAlloc (n); }
void* operator new[] (std::size_t n) { return countedAlloc (n); }
void operator delete (void* p) noexcept { std::free (p); }
void operator delete[] (void* p) noexcept { std::free (p); }
void operator delete (void* p, std::size_t) noexcept { std::free (p); }
void operator delete[] (void* p, std::size_t) noexcept { std::free (p); }

namespace
{
const double rates[] = { 44100, 48000, 88200, 96000, 176400, 192000 };
const char* typeNames[] = { "white", "pink", "brown", "blue", "violet", "tuned" };
std::string rateName (double fs) { char b[32]; std::snprintf (b, sizeof b, " @%.1fk", fs / 1000); return b; }

template <typename F> std::pair<V, V> render (double fs, double seconds, F&& f)
{
    const size_t n = (size_t) (fs * seconds) / kControlBlock * kControlBlock;
    V l (n), r (n);
    for (size_t i = 0; i < n; i += kControlBlock) f (l.data() + i, r.data() + i, kControlBlock);
    return { std::move (l), std::move (r) };
}

std::pair<V, V> renderNoise (NoiseType t, double fs, double seconds, uint64_t seed = 5, float density = 1.0f)
{
    NoiseGenerator g; g.prepare (fs); g.setType (t); g.setDensity (density); g.reset (seed);
    return render (fs, seconds, [&] (float* l, float* r, int n) { g.process (l, r, n); });
}

std::pair<V, V> renderOsc (const NoiseOscillator::Params& p, double fs, float note, double seconds, uint64_t seed = 9)
{
    NoiseOscillator o; o.prepare (fs); o.noteOn (seed);
    return render (fs, seconds, [&] (float* l, float* r, int n) { o.process (p, midiToHz (note), l, r, n); });
}

NoiseOscillator::Params steady()
{
    NoiseOscillator::Params p;
    p.drift = 0; p.instability = 0; p.resonance = 0.9f;
    return p;
}

void noise()
{
    std::puts ("Noise sources");
    auto [a, b] = renderNoise (NoiseType::white, 48000, 20, 1);
    auto [c, d] = renderNoise (NoiseType::white, 48000, 20, 2);
    auto [a2, b2] = renderNoise (NoiseType::white, 48000, 20, 1);
    within ("same seed repeats exactly (difference)", (a == a2 && b == b2) ? 0 : 1, 0, 0);
    within ("left/right correlation", correlation (a, b), -0.01, 0.01);
    within ("voice/voice correlation", correlation (a, c), -0.01, 0.01);
    const double expected[] = { 0, -3.01, -6.02, 3.01, 6.02 };
    for (double fs : rates)
        for (int t = 0; t < 5; ++t)
        {
            auto x = renderNoise ((NoiseType) t, fs, 12).first;
            const Spectrum s (x, fs, 16384);
            const std::string n = std::string (typeNames[t]) + rateName (fs);
            within (n + " slope error dB/oct", s.slope (100, 10000) - expected[t], -0.5, 0.5);
            within (n + " level 20-20k dB", 10 * std::log10 (s.band (20, 20000)), -1.0, 1.0);
            within (n + " DC / RMS", std::abs (mean (x)) / rms (x), 0, 0.02);
        }
    auto grains = renderNoise (NoiseType::white, 48000, 10, 5, 0.0f).first;
    double hits = 0; for (float v : grains) hits += v != 0.0f;
    within ("density 0: grains per second", hits / 10, 50, 70);
}

void color()
{
    std::puts ("COLOR");
    for (double fs : { 44100.0, 48000.0, 192000.0 })
        for (float c : { -1.0f, -0.5f, 0.5f, 1.0f })
        {
            NoiseGenerator g; g.prepare (fs); g.setType (NoiseType::white); g.reset (3);
            NoiseColor k; k.prepare (fs); k.set (c, 0);
            auto x = render (fs, 12, [&] (float* l, float* r, int n) { g.process (l, r, n); k.process (l, r, n); }).first;
            x.erase (x.begin(), x.begin() + 4800);
            const Spectrum s (x, fs, 16384);
            char n[64]; std::snprintf (n, sizeof n, "color %+.1f%s", c, rateName (fs).c_str());
            within (std::string (n) + " slope error dB/oct", s.slope (100, 8000) - 9.0 * c, -0.8, 0.8);
            within (std::string (n) + " level dB", 10 * std::log10 (s.band (20, 20000)), -2.5, 2.5);
        }
}

void tonal()
{
    std::puts ("Tonal noise engine");
    for (double fs : rates)
        for (float note : { 36.0f, 48.0f, 60.0f, 72.0f, 84.0f })
        {
            auto x = renderOsc (steady(), fs, note, 20).first;
            const Spectrum s (x, fs, fs > 100000 ? (1u << 19) : fs > 80000 ? (1u << 18) : (1u << 17));
            char n[64]; std::snprintf (n, sizeof n, "MIDI %.0f pitch error, cents%s", note, rateName (fs).c_str());
            within (n, s.centsError (midiToHz (note), 60), -5, 5);
        }
    {   // C major chord: every note present, on pitch, and well above the gaps between them
        V sum;
        const float notes[] = { 48, 52, 55, 60 };
        for (int i = 0; i < 4; ++i)
        {
            auto x = renderOsc (steady(), 48000, notes[i], 30, 100 + (uint64_t) i).first;
            if (sum.empty()) sum.assign (x.size(), 0.0f);
            for (size_t j = 0; j < x.size(); ++j) sum[j] += x[j];
        }
        const Spectrum s (sum, 48000, 1u << 17);
        for (float n : notes)
        {
            const double f = midiToHz (n);
            within ("C major chord, note " + std::to_string ((int) n) + " error cents", s.centsError (f, 40), -5, 5);
        }
        within ("chord note / gap density, dB", 10 * std::log10 (s.band (162, 168) / 6 / (s.band (145, 155) / 10)), 20, 120);
    }
    {   // No oscillator: without noise the bank must die out
        NoiseOscillator o; o.prepare (48000); o.noteOn (4);
        const auto p = steady();
        auto x = render (48000, 2, [&] (float* l, float* r, int n) { o.process (p, 261.63f, l, r, n); }).first;
        o.setNoiseInput (0);
        auto y = render (48000, 12, [&] (float* l, float* r, int n) { o.process (p, 261.63f, l, r, n); }).first;
        within ("level 12 s after the noise is removed, dB", db (rms (V (y.end() - 4800, y.end())) / rms (x)), -400, -60);
    }
    {   // Key tracking in Experimental mode
        for (float key : { 0.0f, 0.5f, 1.0f })
        {
            auto p = steady(); p.mode = TonalMode::experimental; p.stability = 1; p.resonance = 0.95f; p.keyTracking = key;
            const Spectrum s (renderOsc (p, 48000, 72, 20).first, 48000, 1u << 17);
            const double f = 261.63 * std::exp2 (key);
            within ("experimental key tracking " + std::to_string (key).substr (0, 3) + " error cents", s.centsError (f, 60), -5, 5);
        }
        auto p = steady(); p.mode = TonalMode::experimental; p.stability = 0; p.ratio = RatioSet::bar; p.resonance = 0.95f; p.harmonicContent = 0.9f;
        const Spectrum s (renderOsc (p, 48000, 60, 20).first, 48000, 1u << 17);
        within ("bar ratio 2.756: partial over the empty 2nd harmonic, dB", 10 * std::log10 (s.band (710, 732) / s.band (513, 535)), 15, 120);
        auto t = steady(); t.tuningSemitones = 7;
        const Spectrum q (renderOsc (t, 48000, 60, 20).first, 48000, 1u << 17);
        within ("TUNING +7 semitones error cents", q.centsError (261.63 * std::exp2 (7 / 12.0), 60), -5, 5);
    }
    {
        double span[2];
        for (int i = 0; i < 2; ++i)
        {
            auto p = steady(); p.density = 0; p.harmonicContent = 0; p.leveling = i ? 0.6f : 0.0f; p.source = NoiseType::tuned; p.width = 1;
            span[i] = percentileSpanDb (renderOsc (p, 48000, 72, 60).first, 2400, 0.05, 0.95);
        }
        within ("single-partial level span without leveling, dB", span[0], 12, 24);
        within ("single-partial level span with 60 % leveling, dB", span[1], 3, 9);
    }
    {
        auto x = renderOsc (steady(), 48000, 48, 6).first;
        within ("level in first 50 ms vs steady, dB (no slow fill)", db (rms (V (x.begin(), x.begin() + 2400)) / rms (x)), -9, 9);
    }
}

/** Third-octave spectrum distance in dB. */
double spectralDistance (const V& a, const V& b)
{
    const Spectrum x (a, 48000, 16384), y (b, 48000, 16384);
    double s = 0; int n = 0;
    for (double f = 60; f < 16000; f *= 1.26, ++n) { const double d = 10 * std::log10 ((x.band (f, f * 1.26) + 1e-9) / (y.band (f, f * 1.26) + 1e-9)); s += d * d; }
    return std::sqrt (s / n);
}

/** Fourth-moment ratio: 3 for dense noise, higher for separate grains. */
double kurtosis (const V& x) { double a = 0, b = 0; for (float v : x) { const double q = (double) v * v; a += q; b += q * q; } return b * (double) x.size() / (a * a); }

double pitchWander (const V& x, double f)      // RMS frequency movement of one partial in cents, 100 ms frames
{
    const double w = 2 * 3.14159265358979 * f / 48000; std::complex<double> z1, z2; std::vector<double> d; double last = 0;
    const double a = std::exp (-2 * 3.14159265358979 * 12.0 / 48000);
    for (size_t i = 0; i < x.size(); ++i)
    {
        z1 = a * z1 + (1 - a) * std::polar (1.0, -w * (double) i) * (double) x[i]; z2 = a * z2 + (1 - a) * z1;
        if (i % 4800 == 4799) { const double ph = std::arg (z2); double e = ph - last; e -= 2 * 3.14159265358979 * std::round (e / (2 * 3.14159265358979)); last = ph; if (i > 20000) d.push_back (e / (2 * 3.14159265358979) * 10); }
    }
    double s = 0; for (double v : d) s += v * v;
    return 1200 * std::log2 (1 + std::sqrt (s / (double) d.size()) / f);
}

void sculpting()
{
    std::puts ("Noise Sculpting: every control is clearly audible");
    auto base = steady(); base.resonance = 0.5f; base.harmonicContent = 0.6f;
    const auto dist = [&] (auto set) { auto a = base, b = base; set (a, 0); set (b, 1); return spectralDistance (renderOsc (a, 48000, 57, 10).first, renderOsc (b, 48000, 57, 10).first); };
    within ("COLOR, spectrum distance dB", dist ([] (auto& p, int i) { p.color = i ? 1.f : -1.f; }), 6, 100);
    within ("CHARACTER organic-smooth dB", dist ([] (auto& p, int i) { p.character = i ? .333f : 0.f; }), 2, 100);
    within ("CHARACTER smooth-metallic dB", dist ([] (auto& p, int i) { p.character = i ? .667f : .333f; }), 2, 100);
    within ("RESONANCE dB", dist ([] (auto& p, int i) { p.resonance = i ? 1.f : 0.f; }), 5, 100);
    within ("TUNING dB", dist ([] (auto& p, int i) { p.tuningSemitones = i ? 12.f : 0.f; }), 2, 100);
    within ("KEY TRACKING, tonal, organic, C6 dB", [&] { auto a = base; a.character = 0; a.keyTracking = 0; auto b = a; b.keyTracking = 1;
        return spectralDistance (renderOsc (a, 48000, 84, 10).first, renderOsc (b, 48000, 84, 10).first); }(), 2, 100);
    within ("Harmonic Content dB", dist ([] (auto& p, int i) { p.resonance = .9f; p.harmonicContent = (float) i; }), 5, 100);
    within ("Harmonic Balance even-odd dB", dist ([] (auto& p, int i) { p.resonance = .9f; p.harmonicBalance = i ? 1.f : -1.f; }), 3, 100);
    {
        auto a = base; a.resonance = 0; a.density = 0; auto b = a; b.density = 1;
        within ("DENSITY 0, kurtosis (separate grains)", kurtosis (renderOsc (a, 48000, 60, 10).first), 12, 1e6);
        within ("DENSITY 1, kurtosis (continuous)", kurtosis (renderOsc (b, 48000, 60, 10).first), 1.5, 4);
        within ("DENSITY on the partials dB", dist ([] (auto& p, int i) { p.resonance = 1; p.harmonicContent = 1; p.density = (float) i; }), 4, 100);
    }
    {
        auto p = base; p.width = 0; auto m = renderOsc (p, 48000, 60, 10); p.width = 1; auto w = renderOsc (p, 48000, 60, 10);
        within ("WIDTH 0: L/R correlation", correlation (m.first, m.second), 0.999, 1.001);
        within ("WIDTH 1: L/R correlation", correlation (w.first, w.second), -0.25, 0.25);
    }
    {
        auto p = steady(); p.source = NoiseType::tuned; p.harmonicContent = 0; p.density = 0; p.stability = 1; p.resonance = 1; p.width = 1;
        const double calm = pitchWander (renderOsc (p, 48000, 72, 60).first, midiToHz (72));
        auto i = p; i.instability = 1; auto d = p; d.drift = 1;
        within ("INSTABILITY: pitch movement over rest, ratio", pitchWander (renderOsc (i, 48000, 72, 60).first, midiToHz (72)) / calm, 1.5, 100);
        auto q = base; q.resonance = 0; q.character = 0.333f; auto z = q; z.drift = 1;
        const auto slow = [] (const V& x) { std::vector<double> c; for (size_t s = 0; s + 48000 <= x.size(); s += 48000) { const Spectrum f (V (x.begin() + (long) s, x.begin() + (long) s + 48000), 48000, 16384); c.push_back (10 * std::log10 (f.band (2000, 8000) / f.band (100, 500))); }
            double m = 0, v = 0; for (double e : c) m += e / (double) c.size(); for (double e : c) v += (e - m) * (e - m) / (double) c.size(); return std::sqrt (v); };
        within ("DRIFT: slow colour movement, dB deviation", slow (renderOsc (z, 48000, 60, 60).first), 0.8, 20);
        within ("DRIFT off: colour stays put, dB deviation", slow (renderOsc (q, 48000, 60, 60).first), 0, 0.6);
    }
    {
        const auto level = [] (float intensity) { Patch p; p.osc = steady(); p.osc.intensity = intensity; p.amp.sustain = 1; p.amp.attack = 0; Chain c; c.start (48000, 60, 3, p);
            return render (48000, 8, [&] (float* l, float* r, int n) { c.process (p, l, r, n); }).first; };
        const auto a = level (0), b = level (0.3f), c = level (0.6f), d = level (1);
        within ("INTENSITY 0 is silent, peak", peak (a), 0, 1e-7);
        within ("INTENSITY .3 to .6, dB", db (rms (c) / rms (b)), 6, 20);
        within ("INTENSITY 1: crest factor drop vs .3, dB", db (peak (b) / rms (b)) - db (peak (d) / rms (d)), 3, 30);
    }
    {   // Harmonic distortion must separate AGGRESSIVE from METALLIC through the nonlinear stage
        const auto d1 = NoiseOscillator::driveFor (0.5f, 0), d2 = NoiseOscillator::driveFor (0.5f, 1);
        within ("CHARACTER aggressive: drive ratio", d2.gain / d1.gain, 2, 8);
    }
}

double toneGain (ResonantFilter::Params p, double fs, double hz, double amp = 0.005)
{
    ResonantFilter f; f.prepare (fs); size_t k = 0; V in;
    auto x = render (fs, 1.0, [&] (float* l, float* r, int n) { for (int i = 0; i < n; ++i, ++k) l[i] = r[i] = (float) (amp * std::sin (2 * 3.14159265358979 * hz * (double) k / fs)); f.process (p, l, r, n); }).first;
    return db (rms (V (x.begin() + (long) (fs / 2), x.end())) / (amp / std::sqrt (2.0)));
}

void filter()
{
    std::puts ("Oversampler and filters");
    {
        Oversampler2x o; const int n = 48000; V in (n), up (2 * n), upR (2 * n), out (n), outR (n);
        for (double hz : { 1000.0, 10000.0, 18000.0 })
        {
            for (int i = 0; i < n; ++i) in[(size_t) i] = (float) std::sin (2 * 3.14159265358979 * hz * i / 48000);
            o.reset(); o.up (in.data(), in.data(), up.data(), upR.data(), n);
            const Spectrum s (V (up.begin() + 2000, up.end()), 96000, 16384);
            within ("up: image rejection dB, " + std::to_string ((int) hz) + " Hz", 10 * std::log10 (s.band (48000 - hz - 100, 48000 - hz + 100) / s.band (hz - 100, hz + 100)), -300, -70);
            o.down (up.data(), upR.data(), out.data(), outR.data(), n);
            within ("up+down gain dB, " + std::to_string ((int) hz) + " Hz", db (rms (V (out.begin() + 1000, out.end())) * std::sqrt (2.0)), -0.2, 0.2);
        }
    }
    for (double fs : { 44100.0, 48000.0, 96000.0, 192000.0 })
    {
        ResonantFilter::Params p; p.saturation = 0;
        p.lpHz = 1000;
        within ("LP -3 dB at cutoff" + rateName (fs), toneGain (p, fs, 1000), -3.6, -2.4);
        within ("LP octave step 4k-8k dB" + rateName (fs), toneGain (p, fs, 8000) - toneGain (p, fs, 4000), -14.5, -11);
        p.lpHz = 20000; p.hpHz = 1000;
        within ("HP -3 dB at cutoff" + rateName (fs), toneGain (p, fs, 1000), -3.6, -2.4);
        within ("HP octave step 125-250 dB" + rateName (fs), toneGain (p, fs, 250) - toneGain (p, fs, 125), 11, 13);
        p.hpHz = 20; p.lpHz = 1000; p.lpResonance = 0.8f;
        within ("LP resonance peak dB (expected " + std::to_string (db (ResonantFilter::qFor (0.8f))).substr (0, 4) + ")" + rateName (fs), toneGain (p, fs, 1000) - db (ResonantFilter::qFor (0.8f)), -1.5, 1);
    }
    {
        ResonantFilter::Params p; p.saturation = 0; p.hpHz = 4000; p.lpHz = 250;
        const double serial = toneGain (p, 48000, 1000); p.routing = ResonantFilter::Routing::parallel;
        within ("serial vs parallel: HP 4k + LP 250, passband 10k dB", toneGain (p, 48000, 10000), -5, -1);
        within ("serial band stop at 1 kHz dB", serial, -80, -40);
    }
    within ("key tracking 100 %: C5 cutoff ratio", ResonantFilter::cutoffFor (1000, 0, 72, 1) / 1000, 1.999, 2.001);
    {   // No self-oscillation, no residue, no blow-up under violent modulation
        ResonantFilter f; f.prepare (48000); ResonantFilter::Params p; p.lpResonance = p.hpResonance = 1; p.lpHz = 800; p.hpHz = 800; Random r (3);
        render (48000, 1, [&] (float* l, float* q, int n) { for (int i = 0; i < n; ++i) l[i] = q[i] = r.bipolar(); f.process (p, l, q, n); });
        auto tail = render (48000, 3, [&] (float* l, float* q, int n) { for (int i = 0; i < n; ++i) l[i] = q[i] = 0; f.process (p, l, q, n); }).first;
        within ("full resonance, input off 2.9 s: residue dB", db (peak (V (tail.end() - 4800, tail.end()))), -400, -100);
        double pk = 0; bool ok = true;
        for (double fs : rates)
        {
            f.prepare (fs);
            auto x = render (fs, 5, [&] (float* l, float* q, int n) { p.lpHz = 20 * std::pow (1000.f, r.unipolar()); p.hpHz = 20 * std::pow (1000.f, r.unipolar()); p.lpResonance = r.unipolar(); p.hpResonance = r.unipolar(); p.saturation = r.unipolar(); p.driveGain = 6 * r.unipolar(); p.driveAsymmetry = r.unipolar();
                p.routing = r.unipolar() > .5f ? ResonantFilter::Routing::parallel : ResonantFilter::Routing::serial;
                for (int i = 0; i < n; ++i) l[i] = q[i] = 3 * r.bipolar(); f.process (p, l, q, n); }).first;
            pk = std::max (pk, peak (x)); ok = ok && finite (x);
        }
        within ("random modulation every block, all rates: peak", ok ? pk : 1e9, 0, 40);
    }
    {   // Aliasing: 5 kHz tone, driven hard. 7th harmonic (35 kHz) folds to 13 kHz without oversampling.
        ResonantFilter f; f.prepare (48000); ResonantFilter::Params p; p.driveGain = 2; size_t k = 0;
        auto x = render (48000, 4, [&] (float* l, float* r, int n) { for (int i = 0; i < n; ++i, ++k) l[i] = r[i] = (float) std::sin (2 * 3.14159265358979 * 5000.0 * (double) k / 48000); f.process (p, l, r, n); }).first;
        const Spectrum s (x, 48000, 16384);
        within ("aliasing at 13 kHz vs 5 kHz, drive 2, dB", 10 * std::log10 (s.band (12900, 13100) / s.band (4900, 5100)), -300, -60);
        p.driveAsymmetry = 0.45f; f.reset();
        x = render (48000, 4, [&] (float* l, float* r, int n) { for (int i = 0; i < n; ++i, ++k) l[i] = r[i] = (float) std::sin (2 * 3.14159265358979 * 500.0 * (double) k / 48000); f.process (p, l, r, n); }).first;
        x.erase (x.begin(), x.begin() + 48000);
        within ("asymmetric drive: DC / RMS after blocker", std::abs (mean (x)) / rms (x), 0, 0.002);
    }
}

void envelopes()
{
    std::puts ("Envelopes");
    const auto timeTo = [] (AmplitudeEnvelope& e, const AmplitudeEnvelope::Params& p, AmplitudeEnvelope::Stage s, int step) { double t = 0; while (e.getStage() == s && t < 100) { e.advance (p, step); t += step / 48000.0; } return t; };
    for (float t : { 0.01f, 1.0f, 20.0f })
    {
        AmplitudeEnvelope e; e.prepare (48000); AmplitudeEnvelope::Params p { t, t, 0.5f, t * 1.5f }; e.noteOn();
        within ("attack time / setting, " + std::to_string (t).substr (0, 5) + " s", timeTo (e, p, AmplitudeEnvelope::Stage::attack, 8) / t, 0.97, 1.03);
        within ("decay time / setting", timeTo (e, p, AmplitudeEnvelope::Stage::decay, 8) / t, 0.97, 1.03);
        within ("sustain level", e.getValue(), 0.499, 0.501);
        e.noteOff();
        within ("release time / setting (from half level)", timeTo (e, p, AmplitudeEnvelope::Stage::release, 8) / (t * 1.5), 0.85, 1.01);
        within ("silent and idle after release", e.isActive() ? 1 : e.getValue(), 0, 0);
    }
    {
        AmplitudeEnvelope e; e.prepare (48000); AmplitudeEnvelope::Params p { 0, 0, 0.7f, 0 }; V g (4800);
        e.noteOn(); e.process (p, g.data(), 2400); e.noteOff(); e.process (p, g.data() + 2400, 2400);
        double step = 0, last = 0; for (float v : g) { step = std::max (step, std::abs (v - last)); last = v; }
        within ("0 ms settings: largest step per sample", step, 0, 0.35);
        p = { 0.2f, 0.5f, 0.6f, 1.0f }; e.reset(); e.noteOn(); V h (48000); Random r (1); size_t i = 0; step = last = 0;
        while (i + 64 < h.size()) { if (r.unipolar() < .02f) e.noteOn(); if (r.unipolar() < .02f) e.noteOff(); e.process (p, h.data() + i, 64); i += 64; }
        for (size_t j = 0; j < i; ++j) { step = std::max (step, std::abs (h[j] - last)); last = h[j]; }
        within ("random retriggering: largest step per sample", step, 0, 0.003);
        AmplitudeEnvelope a, b; a.prepare (48000); b.prepare (48000); a.noteOn(); b.noteOn(); double diff = 0;
        for (int k = 0; k < 200; ++k) { a.advance (p, 480); for (int j = 0; j < 480; ++j) b.advance (p, 1); diff = std::max (diff, (double) std::abs (a.getValue() - b.getValue())); }
        within ("buffer-size independence, difference", diff, 0, 1e-5);
    }
    {
        FilterEnvelope e; e.prepare (48000); FilterEnvelope::Params p { 0.6f, 0.8f, 0.1f, 0.3f, 0.5f };
        e.noteOn (p, true); within ("filter envelope starts at -IL", e.getValue(), -0.601, -0.599);
        for (int i = 0; i < 480; ++i) e.advance (p, 10);
        within ("peak AL after A", e.getValue(), 0.78, 0.801);
        for (int i = 0; i < 1500; ++i) e.advance (p, 10);
        within ("settles on the panel cutoff after D", e.getValue(), -1e-6, 1e-6);
        e.noteOff(); for (int i = 0; i < 2500; ++i) e.advance (p, 10);
        within ("returns to -IL after R", e.getValue(), -0.601, -0.599);
        FilterEnvelope::Params zero { 0, 0, .1f, .1f, .1f }; e.noteOn (zero, true); double m = 0; for (int i = 0; i < 1000; ++i) m = std::max (m, (double) std::abs (e.advance (zero, 32)));
        within ("IL = AL = 0 has no effect", m, 0, 0);
    }
}

void lfo()
{
    std::puts ("LFO");
    for (float hz : { 0.005f, 1.0f, 60.0f })
    {
        LFO l; l.prepare (48000); l.noteOn (1); LFO::Params p; p.rateHz = hz; const int step = hz < 0.1f ? 480 : 8; const double secs = hz < 0.1f ? 1000 : 10;
        int cross = 0; float last = 0; for (double t = 0; t < secs; t += step / 48000.0) { const float v = l.advance (p, 120, step); if (last < 0 && v >= 0) ++cross; last = v; }
        within ("rate " + std::to_string (hz).substr (0, 5) + " Hz: cycles", cross, hz * secs - 1, hz * secs + 1);
    }
    LFO l; l.prepare (48000); LFO::Params p; p.rateHz = 2;
    for (int w = 0; w < 5; ++w) { p.wave = (LfoWave) w; l.noteOn (1); double lo = 9, hi = -9, m = 0; for (int i = 0; i < 3000; ++i) { const double v = l.advance (p, 120, 32); lo = std::min (lo, v); hi = std::max (hi, v); m += v / 3000; }
        within ("wave " + std::to_string (w) + " spans -1..1 (width)", hi - lo, 1.98, 2.0001); within ("wave " + std::to_string (w) + " mean", m, -0.02, 0.02); }
    p.wave = LfoWave::sampleAndHold; l.noteOn (1); int changes = 0; float last = 9; for (int i = 0; i < 15000; ++i) { const float v = l.advance (p, 120, 32); changes += v != last; last = v; }
    within ("S&H at 2 Hz for 10 s: steps", changes, 19, 21);
    p = {}; p.wave = LfoWave::square; p.rateHz = 0.005f; p.delaySeconds = 1; p.fadeSeconds = 2; l.noteOn (1); double at[3] {}; for (int i = 0; i < 6000; ++i) { const float v = l.advance (p, 120, 32); if (i == 1400) at[0] = v; if (i == 3000) at[1] = v; if (i == 5000) at[2] = v; }
    within ("during delay", at[0], 0, 0); within ("half-way through fade-in", at[1], 0.49, 0.51); within ("after fade-in", at[2], 1, 1);
    p = {}; p.sync = true; p.cycleBeats = 1; l.noteOn (1); int cross = 0; last = 0; for (int i = 0; i < 15000; ++i) { const float v = l.advance (p, 90, 32); if (last < 0 && v >= 0) ++cross; last = v; }
    within ("sync, 1 beat at 90 BPM for 10 s: cycles", cross, 14, 15);
    p.phaseDegrees = 90; l.setSongPosition (8, p); within ("phase 90 deg at a bar line", l.advance (p, 90, 32), 0.9999, 1);
}

void matrix()
{
    std::puts ("Modulation matrix");
    using M = ModulationMatrix; std::array<M::Slot, 8> s {}; M::Sources in {}; M::Destinations out {};
    in[(size_t) ModSource::velocity] = 0.75f; in[(size_t) ModSource::lfo] = -0.5f;
    s[0] = { ModSource::velocity, ModDestination::color, 0.4f, false }; s[1] = { ModSource::lfo, ModDestination::color, 0.4f, true };
    M::evaluate (s, in, out); within ("two slots add up", out[(size_t) ModDestination::color], 0.0999, 0.1001);
    s[1].bipolar = false; M::evaluate (s, in, out); within ("LFO as unipolar", out[(size_t) ModDestination::color], 0.3999, 0.4001);
    s[0].bipolar = true; M::evaluate (s, in, out); within ("velocity as bipolar", out[(size_t) ModDestination::color], 0.2999, 0.3001);
    for (auto& x : s) x = { ModSource::velocity, ModDestination::lpCutoff, 1, false };
    M::evaluate (s, in, out); within ("sum is clamped", out[(size_t) ModDestination::lpCutoff], 1, 1);
    int bad = 0;
    for (int a = 1; a < kNumModSources; ++a) for (int d = 1; d < kNumModDestinations; ++d)
    { M::Sources q {}; q[(size_t) a] = 1; std::array<M::Slot, 8> t {}; t[7] = { (ModSource) a, (ModDestination) d, -0.5f, M::isBipolar ((ModSource) a) }; M::evaluate (t, q, out);
      for (int k = 0; k < kNumModDestinations; ++k) bad += out[(size_t) k] != (k == d ? -0.5f : 0.0f); }
    within ("all 9 x 14 routes reach only their destination", bad, 0, 0);
    Patch p; p.osc = steady(); p.osc.resonance = 0.2f; p.filter.lpHz = 800; p.amp.attack = 0; p.amp.sustain = 1; p.lfo.rateHz = 1; p.lfo.wave = LfoWave::square;
    p.slots[0] = { ModSource::lfo, ModDestination::lpCutoff, 0.5f, true };
    Chain c; c.start (48000, 60, 2, p); auto x = render (48000, 1, [&] (float* l, float* r, int n) { c.process (p, l, r, n); }).first;
    const Spectrum hi (V (x.begin() + 2400, x.begin() + 23000), 48000, 8192), lo (V (x.begin() + 26400, x.begin() + 47000), 48000, 8192);
    within ("LFO opens the filter: 3-6 kHz difference dB", 10 * std::log10 (hi.band (3000, 6000) / lo.band (3000, 6000)), 15, 100);
}

Patch randomPatch (Random& r)
{
    Patch p; auto u = [&] { return r.unipolar(); };
    p.osc.source = (NoiseType) (r.next() % 6); p.osc.mode = (TonalMode) (r.next() % 2); p.osc.ratio = (RatioSet) (r.next() % 5);
    p.osc.color = r.bipolar(); p.osc.density = u(); p.osc.character = u(); p.osc.resonance = u(); p.osc.tuningSemitones = 24 * r.bipolar(); p.osc.keyTracking = u();
    p.osc.width = u(); p.osc.intensity = u(); p.osc.instability = u(); p.osc.drift = u(); p.osc.harmonicContent = u(); p.osc.harmonicBalance = r.bipolar(); p.osc.stability = u(); p.osc.inharmonicity = u(); p.osc.leveling = 0.8f * u();
    p.filter.hpHz = 20 * std::pow (100.f, u()); p.filter.lpHz = 200 * std::pow (100.f, u()); p.filter.hpResonance = u(); p.filter.lpResonance = u(); p.filter.saturation = u(); p.filter.routing = (ResonantFilter::Routing) (r.next() % 2);
    p.amp = { 0.3f * u(), 0.3f * u(), u(), 0.2f * u() }; p.filterEnv = { u(), u(), .2f * u(), .3f * u(), .3f * u() }; p.lpEnvOctaves = 8 * r.bipolar(); p.lpKey = u();
    p.lfo.wave = (LfoWave) (r.next() % 6); p.lfo.rateHz = 60 * u();
    for (auto& s : p.slots) s = { (ModSource) (r.next() % 10), (ModDestination) (r.next() % 15), r.bipolar(), u() > .5f };
    return p;
}

void realtime()
{
    std::puts ("Real-time safety, stability, CPU");
    ScopedFlushDenormals guard;
    Random r (77); double pk = 0, dcMax = 0, tail = 0; int bad = 0;
    for (int k = 0; k < 600; ++k)
    {
        const double fs = rates[k % 6]; auto p = randomPatch (r); Chain c; c.start (fs, (float) (r.next() % 128), (uint64_t) k, p);
        auto a = render (fs, 0.5, [&] (float* l, float* q, int n) { c.process (p, l, q, n); }); c.release();
        auto b = render (fs, 0.5, [&] (float* l, float* q, int n) { c.process (p, l, q, n); });
        bad += ! (finite (a.first) && finite (a.second) && finite (b.first)); pk = std::max (pk, peak (a.first));
        tail = std::max (tail, peak (V (b.first.end() - 1000, b.first.end()))); dcMax = std::max (dcMax, std::abs (mean (a.first)));
    }
    within ("600 random patches, all rates: NaN/Inf", bad, 0, 0);
    within ("600 random patches: highest peak", pk, 0, 12);
    within ("600 random patches: exact silence after release", tail, 0, 0);
    within ("600 random patches: largest mean over 0.5 s", dcMax, 0, 0.2);
    {
        Patch p; Chain c; c.start (48000, 60, 1, p); float l[kControlBlock], q[kControlBlock]; const long before = allocations.load();
        for (int k = 0; k < 2000; ++k) { p.osc.color = r.bipolar(); p.osc.source = (NoiseType) (r.next() % 6); c.process (p, l, q, kControlBlock); if (k == 1000) c.release(); if (k == 1500) c.osc.noteOn (5); }
        within ("memory allocations while processing", (double) (allocations.load() - before), 0, 0);
    }
    {   // Long-run stability of a full chain: 20 minutes
        Patch p; p.osc.drift = 1; p.osc.instability = 0.5f; p.amp.sustain = 1; Chain c; c.start (48000, 48, 1, p); double first = 0, last = 0; float l[kControlBlock], q[kControlBlock];
        const long blocks = 48000L * 1200 / kControlBlock; for (long k = 0; k < blocks; ++k) { c.process (p, l, q, kControlBlock); double e = 0; for (float v : l) e += v * v; if (k < blocks / 10) first += e; if (k >= blocks - blocks / 10) last += e; }
        within ("20 min note: level change last vs first 2 min, dB", 10 * std::log10 (last / first), -1.5, 1.5);
    }
    for (double fs : { 48000.0, 96000.0, 192000.0 })
    {
        Patch p; p.osc.density = 1; p.osc.source = NoiseType::pink; p.osc.character = 0.15f; p.osc.color = 0.2f; p.osc.resonance = 0.6f; p.amp.sustain = 1;
        p.slots[0] = { ModSource::lfo, ModDestination::color, 0.3f, true }; p.slots[1] = { ModSource::lfo, ModDestination::lpCutoff, 0.3f, true };
        std::vector<Chain> v (16); for (int i = 0; i < 16; ++i) v[(size_t) i].start (fs, (float) (48 + i), (uint64_t) i, p);
        float l[kControlBlock], q[kControlBlock]; const double secs = 4; const auto t = std::chrono::steady_clock::now();
        for (int k = 0; k < (int) (secs * fs) / kControlBlock; ++k) for (auto& c : v) c.process (p, l, q, kControlBlock);
        const double load = 100 * std::chrono::duration<double> (std::chrono::steady_clock::now() - t).count() / secs;
        std::printf ("  info  16 full layer-voices, 24 partials%s: %.1f %% of one core\n", rateName (fs).c_str(), load);
    }
}
} // namespace

int main (int argc, char** argv)
{
    const std::pair<const char*, void (*)()> groups[] = { { "noise", noise }, { "color", color }, { "tonal", tonal }, { "sculpting", sculpting },
        { "filter", filter }, { "envelopes", envelopes }, { "lfo", lfo }, { "matrix", matrix }, { "realtime", realtime } };
    bool ran = false;
    for (auto& g : groups)
    {
        bool want = argc < 2;
        for (int i = 1; i < argc; ++i) want = want || std::strcmp (argv[i], g.first) == 0;
        if (want) { g.second(); ran = true; }
    }
    if (! ran) { std::puts ("Unknown test group"); return 2; }
    std::printf ("%d checks, %d failed\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
