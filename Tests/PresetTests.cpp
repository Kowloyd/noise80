// NOISE-80 phase 5: factory bank and Random, without JUCE. Usage: noise80_preset_tests [bank|random|sound]
#include "Engine.h"
#include "Presets/FactoryPresets.h"
#include "Presets/Randomizer.h"
#include "TestTools.h"
#include <cstring>
#include <map>
#include <memory>
#include <set>

using namespace noise80;
using namespace noise80::dsp;
using namespace tools;

namespace
{
const auto& definitions() { return parameterDefinitions(); }
size_t at (const char* id) { return (size_t) findParameter (id); }

EngineParams engineParams (const std::vector<float>& v)
{
    EngineParams p;
    for (size_t i = 0; i < v.size(); ++i) definitions()[i].apply (p, v[i]);
    return p;
}

/** Distance between two sounds in units of "one control moved over its whole range". */
double distance (const std::vector<float>& a, const std::vector<float>& b)
{
    double d = 0;
    for (size_t i = 0; i < a.size(); ++i)
    {
        const auto& q = definitions()[i];
        d += q.choices.empty() ? std::abs (a[i] - b[i]) / (q.maximum - q.minimum) : (a[i] != b[i] ? 1.0 : 0.0);
    }
    return d;
}

struct Rendered { V l, r; double end = 0; };

/** A chord held for three seconds, then released; end is the level left after the tail. */
Rendered play (const std::vector<float>& values, double tail)
{
    const auto p = engineParams (values);
    auto e = std::make_unique<Engine>();
    e->prepare (48000);
    HostTransport host;
    const int block = 480;
    Rendered x;
    float l[block], r[block];
    const int total = (int) ((3.0 + tail) * 100);
    for (int k = 0; k < total; ++k)
    {
        MidiEvent ev[3]; int n = 0;
        if (k == 0) for (int note : { 48, 55, 64 }) ev[n++] = { 0, 0x90, (uint8_t) note, 100 };
        if (k == 300) for (int note : { 48, 55, 64 }) ev[n++] = { 0, 0x80, (uint8_t) note, 0 };
        e->process (p, host, ev, n, l, r, block);
        if (k < 500) { x.l.insert (x.l.end(), l, l + block); x.r.insert (x.r.end(), r, r + block); }
        if (k >= total - 10) for (float v : l) x.end = std::max (x.end, (double) std::abs (v));
    }
    return x;
}

/** Loudest 400 ms, which is what the ear compares between presets. */
double loudness (const V& x)
{
    double best = -200;
    for (size_t s = 0; s + 19200 <= x.size(); s += 4800) best = std::max (best, db (rms (V (x.begin() + (long) s, x.begin() + (long) s + 19200))));
    return best;
}

/** Ten octave levels plus eight steps of the level over time, both in dB. */
std::vector<double> fingerprint (const V& x)
{
    std::vector<double> f;
    const Spectrum s (x, 48000, 8192);
    const double total = s.band (20, 20000) + 1e-12;
    for (double hz = 31; hz < 16000; hz *= 2) f.push_back (std::max (-50.0, 10 * std::log10 (s.band (hz * 0.707, hz * 1.414) / total + 1e-12)));
    const double whole = db (rms (x) + 1e-9);
    for (double t : { 0.05, 0.2, 0.5, 1.0, 2.0, 2.9, 3.3, 4.5 }) f.push_back (std::max (-50.0, db (rms (V (x.begin() + (long) (t * 48000), x.begin() + (long) (t * 48000) + 4800)) + 1e-9) - whole));
    return f;
}

void bank()
{
    std::puts ("Factory bank");
    for (const auto& e : factoryPresetErrors()) std::printf ("        %s\n", e.c_str());
    within ("errors in the bank text", (double) factoryPresetErrors().size(), 0, 0);
    const auto& all = factoryPresets();
    within ("presets", (double) all.size(), 100, 1000);
    std::set<std::string> names; std::map<std::string, int> perCategory; int wrong = 0;
    for (const auto& p : all)
    {
        names.insert (p.name); ++perCategory[p.category];
        for (size_t i = 0; i < p.values.size(); ++i) wrong += ! (p.values[i] >= definitions()[i].minimum && p.values[i] <= definitions()[i].maximum);
        for (const char* id : { "vol", "tune", "mpe_on", "mpe_range" }) wrong += p.values[at (id)] != definitions()[at (id)].defaultValue;
    }
    within ("unique names", (double) names.size(), (double) all.size(), (double) all.size());
    within ("categories", (double) perCategory.size(), 10, 10);
    for (const auto& c : perCategory) within ("  " + c.first, c.second, 10, 100);
    within ("values out of range or not allowed in a preset", wrong, 0, 0);
    double closest = 1e9; std::string pair;
    for (size_t i = 0; i < all.size(); ++i) for (size_t j = 0; j < i; ++j) { const double d = distance (all[i].values, all[j].values); if (d < closest) { closest = d; pair = all[i].name + " / " + all[j].name; } }
    std::printf ("  info  closest pair: %s\n", pair.c_str());
    within ("closest pair, controls moved over their full range", closest, 3, 1000);
    std::vector<std::string> errors;
    parsePresetText ("x", "@ Broken\nu nothing=1 reso=200 src=square amp=1,2 m2=lfo\nz a=1\ng vol=-3\n", errors);
    within ("the reader reports every mistake", (double) errors.size(), 7, 7);
}

void randomAndLock()
{
    std::puts ("Random and Lock");
    const auto start = defaultValues();
    std::vector<bool> none (start.size(), false);
    RandomOptions o; o.effects = true; o.seed = 5;
    within ("same seed, same sound (distance)", distance (randomise (start, o, none), randomise (start, o, none)), 0, 0);
    o.amount = 0; within ("amount 0 changes nothing", distance (start, randomise (start, o, none)), 0, 0);
    double low = 0, high = 0, between = 0; int bad = 0, technical = 0, wheel = 0, unplayable = 0; std::vector<float> last = start;
    for (uint64_t s = 1; s <= 300; ++s)
    {
        o.seed = s; o.amount = 0.15f; low += distance (start, randomise (start, o, none)) / 300; o.amount = 1; const auto v = randomise (start, o, none); high += distance (start, v) / 300;
        between += distance (last, v) / 300; last = v;
        for (size_t i = 0; i < v.size(); ++i)
        {
            const auto& d = definitions()[i]; bad += ! (std::isfinite (v[i]) && v[i] >= d.minimum && v[i] <= d.maximum) || (! d.choices.empty() && v[i] != std::round (v[i]));
            technical += d.section == ParameterSection::technical && v[i] != start[i];
        }
        for (const char* id : { "u_m1_src", "u_m1_dst", "l_m1_amt" }) wheel += v[at (id)] != start[at (id)];
        for (const std::string p : { "u_", "l_" }) { const auto q = [&] (const char* id) { return v[at ((p + id).c_str())]; }; unplayable += q ("hp_cut") > 0.5f * q ("lp_cut") || q ("a_a") > 6.5f || q ("intensity") < 30 || (q ("a_s") < 15 && q ("a_d") < 0.1f); }
    }
    within ("values outside their range", bad, 0, 0); within ("technical settings that moved", technical, 0, 0); within ("mod wheel route that moved", wheel, 0, 0); within ("unplayable results in 300", unplayable, 0, 0);
    within ("average change at 15 %", low, 1, 40); within ("average change at 100 % over 15 %", high / low, 2, 30); within ("two presses in a row are different sounds", between, 15, 400);
    {
        o.amount = 1; o.seed = 77; const auto open = randomise (start, o, none); auto locked = none; const size_t a = at ("u_lp_cut"), b = at ("l_src"), c = at ("u_m3_amt"); locked[a] = locked[b] = locked[c] = true; const auto shut = randomise (start, o, locked);
        within ("locked controls stay", (shut[a] == start[a]) + (shut[b] == start[b]) + (shut[c] == start[c]), 3, 3); int others = 0;
        for (size_t i = 0; i < open.size(); ++i) { const auto& id = definitions()[i].id; if (i != a && i != b && id.compare (0, 5, "u_m3_") != 0 && id != "u_hp_cut") others += open[i] != shut[i]; }
        within ("a lock does not disturb the rest", others, 0, 0);
    }
    const auto touched = [&] (RandomOptions q, auto&& may) { q.amount = 1; q.seed = 9; const auto v = randomise (start, q, none); int wrong = 0, moved = 0; for (size_t i = 0; i < v.size(); ++i) if (v[i] != start[i]) { ++moved; wrong += ! may (definitions()[i]); } return std::pair<int, int> { wrong, moved }; };
    RandomOptions only; only.lower = false; auto t = touched (only, [] (const auto& d) { return d.group == "Upper"; }); within ("only UPPER: wrong changes", t.first, 0, 0); within ("only UPPER: changes", t.second, 20, 99);
    only = {}; only.noise = only.envelopes = only.modulation = false; t = touched (only, [] (const auto& d) { return d.section == ParameterSection::filter; }); within ("only filters: wrong changes", t.first, 0, 0); within ("only filters: changes", t.second, 10, 20);
    only = {}; only.noise = only.filter = only.envelopes = false; t = touched (only, [] (const auto& d) { return d.section == ParameterSection::modulation; }); within ("only modulation: wrong changes", t.first, 0, 0); within ("only modulation: changes", t.second, 10, 90);
}

void sound()
{
    std::puts ("Rendered presets");
    const auto& all = factoryPresets(); int broken = 0, quiet = 0, loud = 0, hanging = 0; double lowest = 0, highest = -200; std::vector<std::vector<double>> prints;
    for (const auto& p : all)
    {
        const double tail = p.values[at ("u_a_r")] + p.values[at ("l_a_r")] + 45; const auto x = play (p.values, std::min (70.0, tail)); const double level = loudness (x.l);
        const bool ok = finite (x.l) && finite (x.r); broken += ! ok; quiet += level < -34; loud += level > -7; hanging += x.end > 1e-4; lowest = std::min (lowest, level); highest = std::max (highest, level);
        if (! ok || level < -34 || level > -7 || x.end > 1e-4) std::printf ("        %s: %.1f dB, end %.2g\n", p.name.c_str(), level, x.end);
        prints.push_back (fingerprint (x.l));
    }
    std::printf ("  info  loudness from %.1f to %.1f dB\n", lowest, highest);
    within ("presets with NaN", broken, 0, 0); within ("presets that are too quiet", quiet, 0, 0); within ("presets that are too loud", loud, 0, 0); within ("presets that never end", hanging, 0, 0);
    double closest = 1e9; std::string pair;
    for (size_t i = 0; i < all.size(); ++i) for (size_t j = 0; j < i; ++j) { double d = 0; for (size_t k = 0; k < prints[i].size(); ++k) d += (prints[i][k] - prints[j][k]) * (prints[i][k] - prints[j][k]); d = std::sqrt (d / (double) prints[i].size()); if (d < closest) { closest = d; pair = all[i].name + " / " + all[j].name; } }
    std::printf ("  info  most similar by ear-like measure: %s\n", pair.c_str()); within ("most similar pair, dB", closest, 1, 100);
    int silent = 0; bool ok = true; RandomOptions o; o.effects = true;
    for (uint64_t s = 1; s <= 60; ++s) { o.seed = s * 31; const auto x = play (randomise (defaultValues(), o, {}), 0.5); ok = ok && finite (x.l); silent += loudness (x.l) < -40; }
    within ("60 random sounds: finite", ok ? 1 : 0, 1, 1); within ("60 random sounds: too quiet", silent, 0, 0);
}
} // namespace

int main (int argc, char** argv)
{
    const auto wanted = [&] (const char* g) { return argc < 2 || std::strcmp (argv[1], g) == 0; };
    bool ran = false;
    if (wanted ("bank")) { bank(); ran = true; }
    if (wanted ("random")) { randomAndLock(); ran = true; }
    if (wanted ("sound")) { sound(); ran = true; }
    if (! ran) { std::puts ("Unknown test group"); return 2; }
    std::printf ("%d checks, %d failed\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
