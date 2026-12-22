// NOISE-80 phase 3: polyphonic engine tests. Usage: noise80_engine_tests [group ...]
#include "Engine.h"
#include "TestTools.h"
#include <atomic>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <memory>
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
struct Ev { double t; int status, d1, d2; };
using Song = std::vector<Ev>;
struct Audio { V l, r; V cut (double fs, double a, double b) const { return V (l.begin() + (long) (a * fs), l.begin() + (long) (b * fs)); } };

struct Player
{
    std::unique_ptr<Engine> e = std::make_unique<Engine>();
    double fs; long pos = 0; Song song; size_t next = 0; HostTransport host;
    explicit Player (double rate = 48000, uint64_t seed = 80) : fs (rate) { e->prepare (fs, seed); }
    Audio run (const EngineParams& p, double seconds, int buffer = 256)
    {
        Audio a; const long n = std::lround (seconds * fs); a.l.resize ((size_t) n); a.r.resize ((size_t) n);
        std::vector<MidiEvent> ev;
        for (long i = 0; i < n; i += buffer)
        {
            const int m = (int) std::min<long> (buffer, n - i); ev.clear();
            for (; next < song.size() && std::lround (song[next].t * fs) < pos + m; ++next)
                ev.push_back ({ (int) (std::lround (song[next].t * fs) - pos), (uint8_t) song[next].status, (uint8_t) song[next].d1, (uint8_t) song[next].d2 });
            e->process (p, host, ev.data(), (int) ev.size(), a.l.data() + i, a.r.data() + i, m); pos += m;
        }
        return a;
    }
};

Audio play (const EngineParams& p, Song s, double seconds, double fs = 48000, int buffer = 256, uint64_t seed = 80)
{
    Player q (fs, seed); q.song = std::move (s); return q.run (p, seconds, buffer);
}

/** Clear, steady tone on UPPER only. */
EngineParams tone()
{
    EngineParams p;
    for (auto& l : p.layer)
    {
        l.osc.source = NoiseType::tuned; l.osc.drift = 0; l.osc.instability = 0; l.osc.stability = 1; l.osc.resonance = 0.95f;
        l.osc.harmonicContent = 0.3f; l.lp.hz = 12000; l.amp = { 0.005f, 0.1f, 1.0f, 0.1f }; l.velocityToAmp = 0;
    }
    p.layer[lower].on = false;
    return p;
}

double hz (double note) { return 440.0 * std::exp2 ((note - 69.0) / 12.0); }
double cents (const V& x, double f, double window = 60, double fs = 48000) { size_t n = 1; while (n * 2 <= x.size() && n < (1u << 18)) n *= 2; return Spectrum (x, fs, n).centsError (f, window); }
double bandDb (const V& x, double note, double fs = 48000) { const Spectrum s (x, fs, 16384); return 10 * std::log10 (s.band (hz (note) * 0.96, hz (note) * 1.04) + 1e-15); }
int notesOf (const Player& p) { return p.e->getVoices().countNotes(); }
bool sounding (const Player& p, int note) { for (const auto& v : p.e->getVoices().voices) if (v.countsAsNote() && v.note == note) return true; return false; }
const Voice* find (const Player& p, int note) { for (const auto& v : p.e->getVoices().voices) if (v.countsAsNote() && v.note == note) return &v; return nullptr; }

void voices()
{
    std::puts ("Voice allocation");
    auto p = tone();
    {
        Player q; for (int i = 0; i < 8; ++i) q.song.push_back ({ 0.01 * i, 0x90, 48 + i * 3, 100 });
        q.song.push_back ({ 0.5, 0x90, 62, 100 });
        q.run (p, 0.4); within ("8 notes sound", notesOf (q), 8, 8);
        q.run (p, 0.3); within ("9th note: still 8", notesOf (q), 8, 8);
        within ("new note plays", sounding (q, 62), 1, 1);
        within ("lowest and highest held notes survive", sounding (q, 48) && sounding (q, 69), 1, 1);
        within ("oldest inner note was taken", sounding (q, 51), 0, 0);
    }
    {
        auto r = p; r.layer[0].amp.release = 5; Player q; for (int i = 0; i < 8; ++i) q.song.push_back ({ 0.01 * i, 0x90, 48 + i, 100 });
        q.song.push_back ({ 0.3, 0x80, 52, 0 }); q.song.push_back ({ 0.5, 0x90, 80, 100 }); q.run (r, 0.7);
        within ("released note is taken before any held note", ! sounding (q, 52) && sounding (q, 49), 1, 1);
    }
    {
        Player q; q.song = { { 0, 0x90, 60, 100 }, { .2, 0x80, 60, 0 }, { .22, 0x90, 60, 100 }, { .4, 0xB0, 64, 127 }, { .5, 0x80, 60, 0 }, { .6, 0x90, 60, 100 } };
        q.run (p, 0.3); within ("repeated note reuses its voice", notesOf (q), 1, 1);
        q.run (p, 0.5); within ("repeated note on the pedal: one voice", notesOf (q), 1, 1);
    }
    {
        auto r = p; r.layer[0].amp.release = 0.3f; Player q; q.song = { { 0, 0x90, 60, 100 }, { .1, 0xB0, 64, 127 }, { .2, 0x80, 60, 0 }, { 1, 0xB0, 64, 0 } };
        q.run (r, 0.9); within ("pedal holds the note", find (q, 60) && find (q, 60)->state == Voice::State::pedal, 1, 1);
        q.run (r, 0.6); within ("pedal up releases it", notesOf (q), 0, 0);
    }
    {
        auto r = p; r.layer[0].amp.release = 10; Player a; a.song = { { 0, 0x90, 60, 100 }, { .2, 0x80, 60, 0 }, { .4, 0x90, 67, 100 } };
        a.run (r, 0.6); within ("SUSTAIN I: old tail keeps ringing", sounding (a, 60), 1, 1);
        r.global.sustainMode = SustainMode::lastChord; Player b; b.song = a.song; b.run (r, 0.6); within ("SUSTAIN II: next note ends it", sounding (b, 60), 0, 0);
    }
    {
        Player q; for (int i = 0; i < 6; ++i) q.song.push_back ({ 0, 0x90, 50 + i, 90 }); q.song.push_back ({ .2, 0xB0, 123, 0 });
        q.run (p, 0.5); within ("All Notes Off", notesOf (q), 0, 0);
    }
    {   // Stealing must not click: dark tone, listen above 6 kHz
        auto r = p; r.layer[0].osc.harmonicContent = 0; r.layer[0].lp.hz = 600; r.layer[0].amp = { .05f, .1f, 1, .3f }; Song s;
        for (int i = 0; i < 80; ++i) s.push_back ({ 0.05 * i, 0x90, 45 + (i * 7) % 24, 100 });
        const auto a = play (r, s, 4.2); const Spectrum f (a.cut (48000, 0.6, 4), 48000, 8192);
        within ("72 steals: energy above 6 kHz vs signal, dB", 10 * std::log10 (f.band (6000, 20000) / f.band (50, 1000)), -300, -65);
    }
    {
        Player q; auto a = p; a.layer[0].osc.source = NoiseType::white; a.layer[0].osc.resonance = 0; a.layer[0].osc.width = 1;
        const auto x = play (a, { { 0, 0x90, 60, 100 } }, 5), y = play (a, { { 0, 0x90, 60, 100 } }, 5, 48000, 256, 81);
        within ("different instances are uncorrelated", correlation (x.l, y.l), -0.02, 0.02);
        Song two { { 0, 0x90, 60, 100 }, { 0, 0x90, 64, 100 } }; const auto both = play (a, two, 5);
        within ("two voices add as power (no correlation), dB", db (rms (both.l) / rms (x.l)), 2.5, 3.5);
    }
}

void layers()
{
    std::puts ("Layers, Split, levels");
    const Song c { { 0, 0x90, 60, 100 } };
    {
        auto p = tone(); p.layer[1] = p.layer[0]; p.layer[1].feet = Feet::f4;
        const auto both = play (p, c, 3); const V x = both.cut (48000, .5, 3);
        within ("Layer: UPPER at 8', dB over floor", bandDb (x, 60) - bandDb (x, 66), 25, 200);
        within ("Layer: LOWER at 4', dB over floor", bandDb (x, 72) - bandDb (x, 66), 25, 200);
        auto u = p, l = p; u.layer[1].on = false; l.layer[0].on = false; const auto a = play (u, c, 3), b = play (l, c, 3);
        double d = 0; for (size_t i = 0; i < both.l.size(); ++i) d = std::max (d, (double) std::abs (both.l[i] - a.l[i] - b.l[i]));
        within ("layers are independent: both = UPPER + LOWER (difference)", d, 0, 1e-5);
        auto m = p; m.global.balance = -1; const auto e = play (m, c, 3); d = 0; for (size_t i = 0; i < e.l.size(); ++i) d = std::max (d, (double) std::abs (e.l[i] - a.l[i]));
        within ("balance fully to UPPER removes LOWER (difference)", d, 0, 1e-5);
    }
    {
        auto p = tone(); p.layer[1].on = true; p.layer[1].feet = Feet::f4; p.global.playMode = PlayMode::split; p.global.splitNote = 60;
        const auto x = play (p, { { 0, 0x90, 60, 100 } }, 2.5).cut (48000, .5, 2.5), y = play (p, { { 0, 0x90, 59, 100 } }, 2.5).cut (48000, .5, 2.5);
        within ("Split: C4 plays UPPER (8') only", bandDb (x, 60) - bandDb (x, 72), 5, 200);
        within ("Split: B3 plays LOWER (4') only", bandDb (y, 71) - bandDb (y, 59), 25, 200);
        Player q; for (int i = 0; i < 12; ++i) q.song.push_back ({ 0.01 * i, 0x90, 54 + i, 100 }); q.run (p, .5); within ("Split: both zones share 8 notes", notesOf (q), 8, 8);
    }
    const double expected[] = { -12, 0, 7.0196, 12, 19.0196, 24 };
    for (int f = 0; f < 6; ++f) { auto p = tone(); p.layer[0].feet = (Feet) f; within ("FEET position " + std::to_string (f) + ", cents", cents (play (p, c, 6).cut (48000, .4, 6), hz (60 + expected[f])), -5, 5); }
    { auto p = tone(); p.layer[0].detuneCents = 40; within ("layer DETUNE +40, cents", cents (play (p, c, 6).cut (48000, .4, 6), hz (60.4)), -5, 5); }
    { auto p = tone(); p.global.tuneCents = -50; within ("master TUNE -50, cents", cents (play (p, c, 6).cut (48000, .4, 6), hz (59.5)), -5, 5); }
    {
        auto p = tone(); const double ref = rms (play (p, c, 3).l); p.layer[0].volumeDb = -12; within ("layer VOLUME -12 dB", db (rms (play (p, c, 3).l) / ref), -12.1, -11.9);
        p = tone(); p.layer[0].pan = -1; auto a = play (p, c, 2); within ("PAN left: right channel dB", db (rms (a.r) / rms (a.l)), -400, -100);
        p = tone(); p.layer[0].velocityToAmp = 1; const double loud = rms (play (p, { { 0, 0x90, 60, 127 } }, 3).l), soft = rms (play (p, { { 0, 0x90, 60, 64 } }, 3).l); within ("velocity 64 vs 127, dB", db (soft / loud), -12.4, -11.4);
        p = tone(); p.global.keyLevelHighDb = -12; const double hi = rms (play (p, { { 0, 0x90, 96, 100 } }, 3).l); p.global.keyLevelHighDb = 0; within ("KEYBOARD LEVEL HIGH -12 dB at C7", db (hi / rms (play (p, { { 0, 0x90, 96, 100 } }, 3).l)), -12.1, -11.9);
        p = tone(); p.layer[0].osc.source = NoiseType::white; p.layer[0].osc.resonance = 0; p.layer[0].lp.hz = 1000; const auto dark = play (p, c, 3); p.global.brilliance = 1; const auto bright = play (p, c, 3);
        within ("BRILLIANCE +100 %: 4-8 kHz gain dB", 10 * std::log10 (Spectrum (bright.l, 48000, 8192).band (4000, 8000) / Spectrum (dark.l, 48000, 8192).band (4000, 8000)), 15, 60);
    }
    {   // Parameter jumps
        auto p = tone(); p.layer[0].osc.harmonicContent = 0; p.layer[0].lp.hz = 800; Player q; q.song = c; q.run (p, 1); V all;
        for (int i = 0; i < 40; ++i) { p.layer[0].volumeDb = i % 2 ? 0.f : -18.f; p.layer[0].pan = i % 3 ? .5f : -.5f; p.global.balance = i % 4 ? 0.f : .5f; const auto a = q.run (p, .1); all.insert (all.end(), a.l.begin(), a.l.end()); }
        const Spectrum f (all, 48000, 8192); within ("volume/pan/balance jumps: energy above 6 kHz, dB", 10 * std::log10 (f.band (6000, 20000) / f.band (50, 1000)), -300, -65);
        Player z; z.song = c; auto s = tone(); s.layer[1].on = true; z.run (s, 1); s.layer[0].on = s.layer[1].on = false; const auto off = z.run (s, .2); within ("both layers off: silence, no hanging note", peak (V (off.l.end() - 2000, off.l.end())) + notesOf (z), 0, 1e-6);
    }
}

void expression()
{
    std::puts ("MIDI expression");
    {
        auto p = tone(); p.layer[0].lp.hz = 700; p.layer[0].lp.keyTracking = 0; p.layer[0].osc.harmonicContent = .8f; p.layer[0].aftertouch.cutoff = 1;
        const Song chord { { 0, 0x90, 48, 100 }, { 0, 0x90, 54, 100 } }; auto poly = chord; poly.push_back ({ 1, 0xA0, 54, 127 }); auto chan = chord; chan.push_back ({ 1, 0xD0, 127, 0 });
        const auto a = play (p, chord, 4).cut (48000, 1.3, 4), b = play (p, poly, 4).cut (48000, 1.3, 4), c = play (p, chan, 4).cut (48000, 1.3, 4);
        const auto rise = [&] (const V& x, double note, int harmonic) { const double f = hz (note) * harmonic; const Spectrum s (x, 48000, 16384), r (a, 48000, 16384); return 10 * std::log10 (s.band (f * .985, f * 1.015) / r.band (f * .985, f * 1.015)); };
        within ("poly aftertouch opens its own note, 11th partial dB", rise (b, 54, 11), 8, 60);
        within ("poly aftertouch leaves the other note alone, dB", rise (b, 48, 11), -3, 3);
        within ("channel pressure opens both: other note dB", rise (c, 48, 11), 8, 60);
    }
    {
        auto p = tone(); p.global.ribbonRange = 12; const Song up { { 0, 0x90, 60, 100 }, { .1, 0xE0, 127, 127 } }, down { { 0, 0x90, 60, 100 }, { .1, 0xE0, 0, 0 } };
        within ("ribbon full up = +12 semitones, cents", cents (play (p, up, 6).cut (48000, .5, 6), hz (72)), -5, 5);
        within ("ribbon full down = -12 semitones, cents", cents (play (p, down, 6).cut (48000, .5, 6), hz (48)), -8, 8);
        p.global.ribbonMode = RibbonMode::relative; const Song rel { { 0, 0x90, 60, 100 }, { .1, 0xE0, 0, 96 }, { .3, 0xE0, 0, 112 } };   // touches at +0.5, slides to +0.75
        within ("relative ribbon: only the movement counts, cents", cents (play (p, rel, 6).cut (48000, .6, 6), hz (63)), -5, 5);
        p.layer[0].amp.release = 20; p.global.ribbonMode = RibbonMode::absolute; const Song tail { { 0, 0x90, 60, 100 }, { .2, 0x80, 60, 0 }, { .3, 0xE0, 127, 127 } };
        within ("SUSTAIN I: ribbon does not bend a released note, cents", cents (play (p, tail, 5).cut (48000, .5, 5), hz (60)), -6, 6);
        p.global.sustainMode = SustainMode::lastChord; within ("SUSTAIN II: it does, cents", cents (play (p, tail, 5).cut (48000, .5, 5), hz (72)), -6, 6);
    }
    {
        auto p = tone(); p.layer[0].lfo.wave = LfoWave::square; p.layer[0].lfo.rateHz = 1; p.layer[0].lfo.depth = 0; p.layer[0].osc.source = NoiseType::white; p.layer[0].osc.resonance = 0; p.layer[0].lp.hz = 1000;
        p.layer[0].matrix[0] = { ModSource::lfo, ModDestination::lpCutoff, .4f, true };
        const auto move = [&] (int wheel) { const auto a = play (p, { { 0, 0xB0, 1, wheel }, { 0, 0x90, 60, 100 } }, 2); return 10 * std::log10 (Spectrum (a.cut (48000, 1.05, 1.45), 48000, 4096).band (2000, 6000) / Spectrum (a.cut (48000, 1.55, 1.95), 48000, 4096).band (2000, 6000)); };
        within ("mod wheel 0: LFO has no effect, dB", move (0), -1.5, 1.5); within ("mod wheel 127: LFO moves the filter, dB", move (127), 15, 80);
        p = tone(); const double full = rms (play (p, { { 0, 0x90, 60, 100 } }, 3).l); within ("CC11 = 64: level dB", db (rms (play (p, { { 0, 0xB0, 11, 64 }, { 0, 0x90, 60, 100 } }, 3).cut (48000, .1, 3)) / full), -13, -11);
    }
    {
        auto p = tone(); p.global.portamento = 5; Player q; q.song = { { 0, 0x90, 48, 100 }, { .2, 0x80, 48, 0 }, { .5, 0x90, 60, 100 } }; q.run (p, 1.0);      // 12 semitones/s, half-way after 0.5 s
        within ("portamento speed: pitch after half an octave of time", find (q, 60) ? find (q, 60)->getPitch() : 0, 53.8, 54.2); q.run (p, .6); within ("portamento arrives exactly", find (q, 60)->getPitch(), 60, 60);
        {
            auto s = tone(); s.global.portamento = 60; s.layer[0].portamento = false;
            within ("layer PORTAMENTO off: note is on pitch at once, cents", cents (play (s, { { 0, 0x90, 48, 100 }, { .1, 0x80, 48, 0 }, { .5, 0x90, 60, 100 } }, 4).cut (48000, .8, 4), hz (60)), -5, 5);
            s.layer[1].on = true; s.layer[1].feet = Feet::f2;      // glides from C5 to C6 while UPPER stays
            const auto x = play (s, { { 0, 0x90, 48, 100 }, { .1, 0x80, 48, 0 }, { .5, 0x90, 60, 100 } }, 1.5).cut (48000, .8, 1.5);
            within ("the other layer still glides: C5 region over C6, dB", 10 * std::log10 (Spectrum (x, 48000, 16384).band (525, 570) / Spectrum (x, 48000, 16384).band (1040, 1053)), 10, 100);
        }
        Player c; c.song = { { 0, 0x90, 48, 100 }, { 0, 0x90, 55, 100 }, { .2, 0x80, 48, 0 }, { .2, 0x80, 55, 0 }, { .5, 0x90, 50, 100 }, { .5, 0x90, 57, 100 } }; c.run (p, .505);
        within ("chord glides voice by voice: 1st from C3", find (c, 50)->getPitch(), 47.9, 48.3); within ("chord glides voice by voice: 2nd from G3", find (c, 57)->getPitch(), 54.9, 55.3);
        p.global.portamentoType = PortamentoType::glissando; p.global.portamento = 60; const auto g = play (p, { { 0, 0x90, 60, 100 }, { .1, 0x80, 60, 0 }, { .3, 0x90, 64, 100 } }, 5.2);    // 1 semitone per second
        within ("glissando holds semitones: C#4, cents", cents (g.cut (48000, .95, 1.75), hz (61)), -12, 12); within ("glissando holds semitones: D4, cents", cents (g.cut (48000, 1.95, 2.75), hz (62)), -12, 12);
        p = tone(); p.global.velocityBend = 12; Player b; b.song = { { 0, 0x90, 60, 127 } }; const auto s = b.run (p, 5); within ("initial pitch bend settles on the note, cents", cents (s.cut (48000, .5, 5), hz (60)), -5, 5);
        const Spectrum first (s.cut (48000, 0.0007, .0434), 48000, 2048), later (s.cut (48000, 1, 1.0434), 48000, 2048); within ("initial pitch bend starts below: 130-215 Hz vs steady dB", 10 * std::log10 (first.band (130, 215) / first.band (240, 285)) - 10 * std::log10 (later.band (130, 215) / later.band (240, 285)), 6, 80);
    }
    {
        auto p = tone(); p.global.voiceMode = VoiceMode::mono; Player q; q.song = { { 0, 0x90, 48, 100 }, { .1, 0x90, 55, 100 }, { .2, 0x90, 60, 100 }, { .3, 0x80, 60, 0 }, { .4, 0x80, 48, 0 }, { .5, 0x80, 55, 0 } };
        q.run (p, .25); within ("mono: one voice, last note wins", notesOf (q) == 1 && sounding (q, 60), 1, 1); q.run (p, .1); within ("mono: returns to the previous held note", sounding (q, 55), 1, 1);
        q.run (p, .1); within ("mono: releasing a silent key changes nothing", sounding (q, 55) && find (q, 55)->isDown(), 1, 1); q.run (p, .4); within ("mono: ends with the last key", notesOf (q), 0, 0);
        p.layer[0].amp = { .3f, .1f, 1, .1f }; p.layer[0].amp.decay = .3f; p.layer[0].amp.sustain = .1f; const Song two { { 0, 0x90, 60, 100 }, { 1.5, 0x90, 64, 100 } };
        const auto dip = [&] (VoiceMode m) { p.global.voiceMode = m; const auto a = play (p, two, 2.2); return db (rms (a.cut (48000, 1.7, 1.9)) / rms (a.cut (48000, 1.2, 1.45))); };
        within ("mono retriggers the envelope, dB", dip (VoiceMode::mono), 8, 40); within ("legato does not, dB", dip (VoiceMode::legato), -6, 6);
        p.global.playMode = PlayMode::split; p.layer[1].on = true; Player z; z.song = { { 0, 0x90, 40, 100 }, { 0, 0x90, 45, 100 }, { 0, 0x90, 70, 100 }, { 0, 0x90, 74, 100 } }; z.run (p, .2); within ("mono in Split: one note per zone", notesOf (z), 2, 2);
    }
    {
        auto p = tone(); p.global.mpe = true; const Song s { { 0, 0xE1, 0, 64 }, { 0, 0x91, 60, 100 }, { 0, 0x92, 67, 100 }, { .1, 0xE1, 85, 66 } };          // channel 2 bends +1/48 of full scale... = 341/8191*48
        const auto a = play (p, s, 7).cut (48000, .5, 7); const double bent = 60 + 341.0 / 8191 * 48; within ("MPE: bent note, cents", cents (a, hz (bent), 80), -5, 5); within ("MPE: the other note stays, cents", cents (a, hz (67), 60), -5, 5);
        Player q; q.song = { { 0, 0x91, 60, 100 }, { 0, 0x92, 60, 100 }, { .2, 0x81, 60, 0 } }; q.run (p, .1); within ("MPE: same key on two channels = 2 notes", notesOf (q), 2, 2); q.run (p, .5); within ("MPE: note-off ends only its channel", notesOf (q), 1, 1);
        p.global.mpe = false; p.global.ribbonRange = 2; within ("MPE off: channel 2 bend acts as ribbon, cents", cents (play (p, { { 0, 0x91, 60, 100 }, { .1, 0xE1, 127, 127 } }, 6).cut (48000, .5, 6), hz (62)), -5, 5);
    }
}

void ring()
{
    std::puts ("Ring Modulation");
    auto p = tone(); p.layer[1].on = true; p.layer[1].feet = Feet::f5; for (auto& l : p.layer) { l.osc.harmonicContent = 0; l.osc.density = 0; }
    within ("off by default", GlobalParams().ring.on, 0, 0);
    const Song c { { 0, 0x90, 72, 100 } }; const double f1 = hz (72), f2 = hz (79.0196);
    const auto level = [&] (const V& x, double f) { const Spectrum s (x, 48000, 16384); return 10 * std::log10 (s.band (f - 12, f + 12) + 1e-15); };
    const auto dry = play (p, c, 6).cut (48000, 1, 6); p.global.ring.on = true; p.global.ring.mix = 1; p.global.ring.amount = .3f; const auto wet = play (p, c, 6).cut (48000, 1, 6);
    within ("sum frequency f1+f2: rise dB", level (wet, f1 + f2) - level (dry, f1 + f2), 20, 200);
    within ("difference frequency f2-f1: rise dB", level (wet, f2 - f1) - level (dry, f2 - f1), 20, 200);
    within ("MIX 100 %: original f1 falls, dB", level (wet, f1) - level (dry, f1), -200, -15);
    within ("DC / RMS", std::abs (mean (wet)) / rms (wet), 0, 0.01);
    auto one = p; one.layer[1].on = false; auto ref = one; ref.global.ring.on = false; const auto a = play (one, c, 2), b = play (ref, c, 2); double d = 0; for (size_t i = 0; i < a.l.size(); ++i) d = std::max (d, (double) std::abs (a.l[i] - b.l[i]));
    within ("one layer only: ring has nothing to multiply, no change", d, 0, 0);
    p.global.ring.amount = 0; within ("AMOUNT 0 at full MIX is silent, dB", db (rms (play (p, c, 3).cut (48000, 1, 3)) / rms (dry)), -400, -60);
    p.global.ring.envelope = 1; p.global.ring.attack = .01f; p.global.ring.decay = 1; const auto e = play (p, c, 3); within ("ring envelope: decays after the attack, dB", db (rms (e.cut (48000, 1.5, 2)) / rms (e.cut (48000, .05, .2))), -400, -20);
    auto s = tone(); s.layer[1].on = true; s.global.playMode = PlayMode::split; for (auto& l : s.layer) { l.osc.harmonicContent = 0; l.osc.density = 0; } const Song two { { 0, 0x90, 72, 100 }, { 0, 0x90, 55, 100 } };
    const auto sd = play (s, two, 5).cut (48000, 1, 5); s.global.ring.on = true; s.global.ring.mix = 1; s.global.ring.amount = .3f; const auto sw = play (s, two, 5).cut (48000, 1, 5);
    within ("Split: zones multiply, sum frequency rise dB", level (sw, hz (72) + hz (55)) - level (sd, hz (72) + hz (55)), 15, 200);
    {   // The product has its own legitimate high frequencies, so compare with the same ring left on
        auto t = p; t.global.ring = { true, .15f, .5f, 0, .01f, 1 };
        const auto hiss = [&] (bool toggling) { Player q; q.song = c; q.run (t, 1); V all; auto u = t; for (int i = 0; i < 20; ++i) { u.global.ring.on = ! toggling || i % 2 == 0; const auto x = q.run (u, .1); all.insert (all.end(), x.l.begin(), x.l.end()); }
            const Spectrum f (all, 48000, 8192); return 10 * std::log10 (f.band (6000, 20000) / f.band (100, 2000)); };
        const double held = hiss (false), toggled = hiss (true); std::printf ("  info  energy above 6 kHz: ring held %.1f dB, ring toggled %.1f dB\n", held, toggled);
        within ("switching on/off adds no energy above 6 kHz, dB", toggled - held, -40, 1);
    }
    {   // Split: a LOWER note must not become the glide origin of an UPPER note
        auto t = tone(); t.layer[1].on = true; t.global.playMode = PlayMode::split; t.global.portamento = 5; Player q; q.song = { { 0, 0x90, 72, 100 }, { .1, 0x80, 72, 0 }, { .5, 0x90, 40, 100 }, { .8, 0x90, 76, 100 } }; q.run (t, .805);
        within ("Split: portamento memory is separate per zone", find (q, 76) ? find (q, 76)->getPitch() : 0, 71.9, 72.3);
    }
}

EngineParams randomParams (Random& r)
{
    EngineParams p; auto u = [&] { return r.unipolar(); }; auto b = [&] { return r.bipolar(); };
    for (auto& l : p.layer)
    {
        l.on = u() > .15f; l.volumeDb = -24 + 30 * u(); l.pan = b(); l.detuneCents = 100 * b(); l.feet = (Feet) (r.next() % 6);
        auto& o = l.osc; o.source = (NoiseType) (r.next() % 6); o.mode = (TonalMode) (r.next() % 2); o.ratio = (RatioSet) (r.next() % 5); o.color = b(); o.density = u(); o.character = u(); o.resonance = u(); o.tuningSemitones = 24 * b(); o.keyTracking = u(); o.width = u(); o.intensity = u(); o.instability = u(); o.drift = u(); o.harmonicContent = u(); o.harmonicBalance = b(); o.stability = u(); o.inharmonicity = u(); o.leveling = .8f * u();
        l.hp = { 20 * std::pow (100.f, u()), u(), u(), b() }; l.lp = { 200 * std::pow (100.f, u()), u(), u(), b() }; l.routing = (ResonantFilter::Routing) (r.next() % 2); l.saturation = u();
        l.hpEnv = { u(), u(), .3f * u(), .3f * u(), .3f * u() }; l.lpEnv = { u(), u(), .3f * u(), .3f * u(), .3f * u() }; l.linkEnvelopes = u() > .5f; l.envToColor = b(); l.envToResonance = b(); l.amp = { .2f * u(), .3f * u(), u(), .3f * u() }; l.velocityToAmp = u(); l.velocityToBrightness = u();
        l.lfo.wave = (LfoWave) (r.next() % 6); l.lfo.rateHz = 60 * u(); l.lfo.sync = u() > .7f; for (auto& s : l.matrix) s = { (ModSource) (r.next() % 10), (ModDestination) (r.next() % 15), b(), u() > .5f };
        l.aftertouch = { b(), b(), b(), b(), b(), b() };
    }
    auto& g = p.global; g.tuneCents = 100 * b(); g.playMode = (PlayMode) (r.next() % 2); g.splitNote = 24 + (int) (r.next() % 80); g.voiceMode = u() > .3f ? VoiceMode::poly : (VoiceMode) (1 + r.next() % 2); g.balance = b(); g.brilliance = b(); g.resonance = b(); g.keyBrillianceLow = b(); g.keyBrillianceHigh = b(); g.keyLevelLowDb = 12 * b(); g.keyLevelHighDb = 12 * b();
    g.sustainMode = (SustainMode) (r.next() % 2); g.portamento = u() > .5f ? 3 * u() : 0; g.portamentoType = (PortamentoType) (r.next() % 2); g.velocityBend = 12 * u(); g.ribbonDestination = (ModDestination) (r.next() % 15); g.ribbonRange = 24 * u(); g.ribbonMode = (RibbonMode) (r.next() % 2); g.wheelDestination = (ModDestination) (r.next() % 15); g.wheelAmount = b(); g.mpe = u() > .7f; g.mpeRange = 96 * u();
    g.ring = { u() > .5f, u(), u(), b(), u(), u() }; return p;
}

void realtime()
{
    std::puts ("Host behaviour, stability, CPU");
    {   // The host buffer size must not change a single sample
        auto p = tone(); p.layer[0].osc.drift = 1; p.layer[0].osc.instability = .5f; p.layer[1].on = true; p.layer[1].osc.source = NoiseType::pink; p.layer[1].osc.resonance = .3f; p.global.ring.on = true; p.global.portamento = 1; p.layer[0].lfo.wave = LfoWave::sampleAndHold; p.layer[0].lfo.rateHz = 9; p.layer[0].matrix[0] = { ModSource::lfo, ModDestination::color, .5f, true };
        Song s; Random r (5); for (int i = 0; i < 60; ++i) { const int n = 40 + (int) (r.next() % 40); s.push_back ({ i * .0471, 0x90, n, 60 + (int) (r.next() % 60) }); s.push_back ({ i * .0471 + .04, i % 3 ? 0x80 : 0xE0, i % 3 ? n : 0, 64 + i }); }
        for (double fs : { 48000.0, 96000.0 }) { const auto ref = play (p, s, 3, fs, 512); int bad = 0; for (int b : { 1, 17, 64, 480, 1024, 4096 }) { const auto x = play (p, s, 3, fs, b); bad += x.l != ref.l || x.r != ref.r; } within ("identical output with buffers 1 to 4096 @" + std::to_string ((int) fs), bad, 0, 0); }
    }
    for (double fs : rates)
    {
        auto p = tone(); p.layer[0].amp.attack = 0; p.layer[0].osc.source = NoiseType::white; p.layer[0].osc.resonance = 0; Player q (fs); const int at = (int) (fs * .1) + 7; q.song = { { at / fs, 0x90, 60, 127 } }; const auto a = q.run (p, .3, 100); size_t first = 0; while (first < a.l.size() && std::abs (a.l[first]) < 1e-5f) ++first;
        char n[80]; std::snprintf (n, sizeof n, "onset after reported latency, ms @%.1fk", fs / 1000); within (n, ((double) first - at - q.e->getLatencySamples()) / fs * 1000, -0.1, 0.5);
        std::snprintf (n, sizeof n, "pitch of A4, cents @%.1fk", fs / 1000); within (n, cents (play (tone(), { { 0, 0x90, 69, 100 } }, 6, fs).cut (fs, .5, 6), 440, 60, fs), -5, 5);
    }
    { const auto a = play (tone(), { { 0, 0x90, 60, 100 } }, 1), b = play (tone(), { { 0, 0x90, 60, 100 } }, 1); within ("same project, same render (difference)", a.l == b.l && a.r == b.r ? 0 : 1, 0, 0); }
    {
        const int ccs[] = { 1, 11, 64, 74, 121, 7 }; Random r (2026); int bad = 0; double pk = 0, tail = 0; long hang = 0;
        for (int k = 0; k < 240; ++k)
        {
            const double fs = rates[k % 6]; Player q (fs, (uint64_t) k); auto p = randomParams (r); double t = 0;
            for (int i = 0; i < 150; ++i) { t += .008 * r.unipolar(); const int ch = (int) (r.next() % 16), d1 = (int) (r.next() % 128), d2 = (int) (r.next() % 128); const int kind = (int) (r.next() % 12); q.song.push_back ({ t, (kind < 6 ? 0x90 : kind < 8 ? 0x80 : kind == 8 ? 0xA0 : kind == 9 ? 0xD0 : kind == 10 ? 0xE0 : 0xB0) | ch, kind == 11 ? ccs[d1 % 6] : d1, d2 }); }
            for (int i = 0; i < 4; ++i) { const auto a = q.run (p, .15, 1 + (int) (r.next() % 900)); bad += ! (finite (a.l) && finite (a.r)); pk = std::max ({ pk, peak (a.l), peak (a.r) }); if (notesOf (q) > 8) ++bad; if (i % 2) p = randomParams (r); }
            q.run (p, 1.0); q.song.push_back ({ (double) q.pos / fs, 0xB0, 123, 0 }); q.run (p, .9); const auto z = q.run (p, .1); tail = std::max (tail, peak (z.l)); hang += notesOf (q);
        }
        within ("240 random sessions: NaN or too many notes", bad, 0, 0); within ("240 random sessions: output peak", pk, 0, 0.981); within ("240 random sessions: hanging notes", (double) hang, 0, 0); within ("240 random sessions: silence at the end, peak", tail, 0, 1e-12);
    }
    {
        Player q; auto p = tone(); p.layer[1].on = true; p.global.ring.on = true; std::vector<MidiEvent> ev (4); V l (512), rr (512); Random r (1); const long before = allocations.load();
        for (int k = 0; k < 2000; ++k) { for (int i = 0; i < 4; ++i) ev[(size_t) i] = { i * 100, (uint8_t) (r.next() % 3 ? 0x90 : 0x80), (uint8_t) (30 + r.next() % 60), 90 }; p.layer[0].osc.color = r.bipolar(); q.e->process (p, q.host, ev.data(), 4, l.data(), rr.data(), 512); }
        within ("memory allocations while processing", (double) (allocations.load() - before), 0, 0);
        std::vector<MidiEvent> flood (5000); for (size_t i = 0; i < flood.size(); ++i) flood[i] = { 0, (uint8_t) (i % 2 ? 0x80 : 0x90), (uint8_t) (i / 2 % 128), 100 }; Player z; z.e->process (tone(), z.host, flood.data(), 5000, l.data(), rr.data(), 512); z.run (tone(), 1); within ("5000 events in one buffer: hanging notes", notesOf (z), 0, 0);
    }
    {   // LFO sync
        auto p = tone(); p.layer[0].lfo = {}; p.layer[0].lfo.wave = LfoWave::square; p.layer[0].lfo.sync = true; p.layer[0].lfo.cycleBeats = 1; p.global.wheelDestination = ModDestination::none; p.layer[0].osc.source = NoiseType::white; p.layer[0].osc.resonance = 0; p.layer[0].lp.hz = 1000; p.layer[0].matrix[0] = { ModSource::lfo, ModDestination::lpCutoff, .5f, true };
        Player q; q.host = { 120, 0, true }; q.song = { { .13, 0x90, 60, 100 } }; V x; for (int i = 0; i < 400; ++i) { q.host.songPosition = (double) q.pos / 48000 * 2; const auto a = q.run (p, 240 / 48000.0, 240); x.insert (x.end(), a.l.begin(), a.l.end()); }
        const auto part = [&] (double a, double b) { return Spectrum (V (x.begin() + (long) (a * 48000), x.begin() + (long) (b * 48000)), 48000, 4096).band (3000, 8000); };
        within ("synced LFO follows song beats, not the note start, dB", 10 * std::log10 (part (1.02, 1.24) / part (1.27, 1.49)), 15, 80);
    }
    std::printf ("  info  sizeof (Engine) = %zu kB\n", sizeof (Engine) / 1024);
    for (double fs : { 44100.0, 48000.0, 96000.0, 192000.0 })
        for (int notes : { 0, 1, 8 })
        {
            EngineParams p; for (auto& l : p.layer) { l.osc.density = 1; l.osc.source = NoiseType::pink; l.osc.character = .15f; l.osc.color = .2f; l.osc.resonance = .6f; l.matrix[0] = { ModSource::lfo, ModDestination::color, .3f, true }; l.matrix[1] = { ModSource::lfo, ModDestination::lpCutoff, .3f, true }; }
            if (fs < 48000 && notes < 8) continue;
            Player q (fs); for (int i = 0; i < notes; ++i) q.song.push_back ({ 0, 0x90, 48 + 3 * i, 100 }); q.run (p, .2); V l (64), r (64); std::vector<double> t; const int blocks = (int) (3 * fs / 64);
            for (int k = 0; k < blocks; ++k) { const auto s = std::chrono::steady_clock::now(); q.e->process (p, q.host, nullptr, 0, l.data(), r.data(), 64); t.push_back (std::chrono::duration<double> (std::chrono::steady_clock::now() - s).count()); }
            double sum = 0; for (double v : t) sum += v; std::sort (t.begin(), t.end()); std::printf ("  info  %d notes x 2 layers, 24 partials @%.1fk: %.1f %% of one core, 99.9%% of 64-sample buffers under %.0f %% of the deadline\n", notes, fs / 1000, 100 * sum / 3, 100 * t[(size_t) ((double) (t.size() - 1) * .999)] / (64 / fs));
        }
}
} // namespace

int main (int argc, char** argv)
{
    const std::pair<const char*, void (*)()> groups[] = { { "voices", voices }, { "layers", layers }, { "expression", expression }, { "ring", ring }, { "realtime", realtime } };
    bool ran = false;
    for (auto& g : groups) { bool want = argc < 2; for (int i = 1; i < argc; ++i) want = want || std::strcmp (argv[i], g.first) == 0; if (want) { g.second(); ran = true; } }
    if (! ran) { std::puts ("Unknown test group"); return 2; }
    std::printf ("%d checks, %d failed\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
