#include "Randomizer.h"
#include "../DSP/Random.h"
#include <iterator>

namespace noise80
{
namespace
{
struct Range { const char* id; float lo, hi; };

// Limits that hold for every identity. Anything not listed here or in an identity keeps its default range below.
constexpr Range commonRanges[] = {
    { "color", -45, 45 }, { "density", 45, 100 }, { "character", 0, 70 }, { "reso", 62, 92 }, { "tuning", 0, 0 }, { "keytrk", 20, 100 },
    { "width", 40, 100 }, { "intensity", 42, 66 }, { "instab", 0, 40 }, { "drift", 5, 60 }, { "harm", 25, 88 }, { "hdist", -50, 80 },
    { "stab", 40, 95 }, { "inharm", 0, 40 }, { "level", 25, 60 }, { "pan", -40, 40 }, { "detune", -14, 14 },
    { "hp_cut", 20, 220 }, { "hp_res", 0, 30 }, { "hp_key", 0, 60 }, { "hp_env", -10, 25 },
    { "lp_cut", 450, 7000 }, { "lp_res", 0, 40 }, { "lp_key", 10, 70 }, { "lp_env", 0, 55 }, { "f_sat", 5, 65 },
    { "he_il", 0, 50 }, { "he_al", 0, 60 }, { "le_il", 0, 80 }, { "le_al", 0, 80 }, { "fe_color", -25, 25 }, { "fe_reso", -15, 15 },
    { "a_vel", 35, 85 }, { "vel_bright", 0, 40 },
    { "lfo_rate", 0.05f, 7 }, { "lfo_depth", 20, 90 }, { "lfo_phase", 0, 360 }, { "lfo_delay", 0, 1.5f }, { "lfo_fade", 0, 2 } };

struct Identity
{
    const char* name;
    std::vector<Range> ranges;
    float experimental;                     // chance of Experimental mode
    int modulations;                        // filled matrix slots besides the wheel slot
};

// Each identity is a different kind of instrument, so two presses of Random rarely land near each other.
const Identity identities[] = {
    { "pad",     { { "a_a", 0.8f, 4 }, { "a_d", 1.5f, 5 }, { "a_s", 75, 100 }, { "a_r", 1.5f, 6 }, { "le_a", 1, 6 }, { "le_d", 2, 7 }, { "le_r", 1.5f, 5 }, { "lp_cut", 500, 3000 } }, 0.1f, 2 },
    { "keys",    { { "a_a", 0, 0.02f }, { "a_d", 0.9f, 3 }, { "a_s", 0, 30 }, { "a_r", 0.3f, 1.2f }, { "le_a", 0, 0.03f }, { "le_d", 0.25f, 1.4f }, { "le_al", 50, 100 }, { "le_il", 0, 10 }, { "reso", 78, 93 } }, 0.15f, 1 },
    { "pluck",   { { "a_a", 0, 0.004f }, { "a_d", 0.12f, 0.8f }, { "a_s", 0, 8 }, { "a_r", 0.1f, 0.6f }, { "le_a", 0, 0.01f }, { "le_d", 0.06f, 0.4f }, { "le_al", 70, 100 }, { "le_il", 0, 0 }, { "lp_env", 30, 75 }, { "lp_cut", 350, 2500 }, { "reso", 74, 95 } }, 0.3f, 1 },
    { "breath",  { { "a_a", 0.06f, 0.6f }, { "a_d", 0.8f, 2 }, { "a_s", 75, 100 }, { "a_r", 0.3f, 1.5f }, { "reso", 45, 70 }, { "character", 0, 30 }, { "instab", 20, 60 }, { "lp_cut", 1500, 7000 } }, 0.0f, 2 },
    { "metal",   { { "a_a", 0, 0.05f }, { "a_d", 1.5f, 8 }, { "a_s", 0, 45 }, { "a_r", 1, 5 }, { "character", 50, 82 }, { "reso", 84, 97 }, { "stab", 0, 50 }, { "inharm", 0, 100 }, { "lp_cut", 2000, 10000 }, { "harm", 40, 95 } }, 0.9f, 1 },
    { "voice",   { { "a_a", 0.2f, 1.6f }, { "a_d", 1, 3 }, { "a_s", 80, 100 }, { "a_r", 0.6f, 3 }, { "character", 0, 7 }, { "keytrk", 0, 30 }, { "harm", 50, 95 }, { "reso", 70, 90 }, { "lp_cut", 1800, 7000 } }, 0.0f, 1 },
    { "drone",   { { "a_a", 2, 6 }, { "a_d", 3, 6 }, { "a_s", 95, 100 }, { "a_r", 3, 10 }, { "drift", 40, 100 }, { "reso", 78, 95 }, { "lp_cut", 280, 1800 }, { "lfo_rate", 0.015f, 0.2f }, { "lfo_depth", 60, 100 }, { "f_sat", 20, 80 } }, 0.35f, 3 },
    { "machine", { { "a_a", 0, 0.3f }, { "a_d", 0.5f, 2 }, { "a_s", 60, 100 }, { "a_r", 0.1f, 1 }, { "character", 70, 95 }, { "intensity", 50, 72 }, { "f_sat", 45, 90 }, { "lp_res", 15, 60 }, { "lfo_rate", 2, 24 }, { "lp_cut", 500, 5000 } }, 0.4f, 3 },
    { "grain",   { { "a_a", 0.02f, 1.5f }, { "a_d", 1, 3 }, { "a_s", 70, 100 }, { "a_r", 0.5f, 3 }, { "density", 5, 35 }, { "reso", 30, 75 }, { "width", 80, 100 }, { "lp_cut", 2500, 11000 }, { "lfo_rate", 0.1f, 12 } }, 0.5f, 3 },
    { "hiss",    { { "a_a", 0.3f, 3 }, { "a_d", 1, 3 }, { "a_s", 80, 100 }, { "a_r", 1, 4 }, { "reso", 18, 48 }, { "density", 80, 100 }, { "lp_res", 15, 65 }, { "lp_key", 40, 100 }, { "lp_cut", 600, 5000 } }, 0.0f, 2 } };

// Routes that always give a useful movement, with the largest amount that stays musical.
struct Route { dsp::ModSource source; dsp::ModDestination destination; float amount; bool bipolar; };
constexpr Route routes[] = {
    { dsp::ModSource::lfo, dsp::ModDestination::lpCutoff, 35, true },         { dsp::ModSource::lfo, dsp::ModDestination::color, 25, true },
    { dsp::ModSource::lfo, dsp::ModDestination::intensity, -45, false },      { dsp::ModSource::lfo, dsp::ModDestination::harmonicContent, 35, true },
    { dsp::ModSource::lfo, dsp::ModDestination::pan, 45, true },              { dsp::ModSource::lfo, dsp::ModDestination::resonance, -25, false },
    { dsp::ModSource::lfo, dsp::ModDestination::stereoWidth, -50, false },    { dsp::ModSource::lfo, dsp::ModDestination::instability, 40, false },
    { dsp::ModSource::lpEnvelope, dsp::ModDestination::harmonicContent, 40, true }, { dsp::ModSource::ampEnvelope, dsp::ModDestination::density, 30, false },
    { dsp::ModSource::velocity, dsp::ModDestination::harmonicContent, 35, false },  { dsp::ModSource::velocity, dsp::ModDestination::resonance, 15, false },
    { dsp::ModSource::aftertouch, dsp::ModDestination::lpCutoff, 40, false }, { dsp::ModSource::aftertouch, dsp::ModDestination::instability, 35, false },
    { dsp::ModSource::keyTracking, dsp::ModDestination::color, 25, true } };

class Maker
{
public:
    Maker (const std::vector<float>& c, const RandomOptions& o, const std::vector<bool>& l)
        : result (c), options (o), locked (l), random (o.seed) {}
    std::vector<float> result;

    void layer (const std::string& prefix, const Identity& identity)
    {
        const auto& all = parameterDefinitions();
        for (size_t i = 0; i < all.size(); ++i)
        {
            const auto& d = all[i];
            if (d.id.compare (0, 2, prefix) != 0 || ! sectionOn (d.section)) continue;
            const std::string id = d.id.substr (2);
            if (id.size() > 3 && id[0] == 'm' && id[2] == '_') continue;            // matrix slots are made below
            if (d.section == ParameterSection::layer || d.section == ParameterSection::performance)
                if (id != "pan" && id != "detune" && id != "feet" && id != "a_vel" && id != "vel_bright") continue;
            if (id == "mode") { choose (i, chance (identity.experimental) ? 1 : 0); continue; }
            if (id == "ratio") { choose (i, (int) (random.next() % 5)); continue; }
            if (id == "feet") { choose (i, pickFeet (prefix)); continue; }
            if (id == "lfo_sync" || id == "fe_link") { choose (i, chance (0.2f) ? 1 : 0); continue; }
            if (id == "f_route") { choose (i, chance (0.15f) ? 1 : 0); continue; }
            if (! d.choices.empty()) { choose (i, (int) (random.next() % (uint32_t) d.choices.size())); continue; }
            Range r { "", d.minimum, d.maximum };
            if (! find (identity.ranges, id, r) && ! find (commonRanges, id, r)) r = { "", d.minimum, d.unit == ParameterUnit::seconds ? 2.0f : d.maximum };
            move (i, r.lo, r.hi);
        }
        if (options.modulation) matrix (prefix, identity.modulations);
    }

    void effectsSection()
    {
        static constexpr Range fx[] = { { "cho_rate", 0.1f, 2 }, { "cho_depth", 20, 70 }, { "cho_mix", 15, 50 }, { "dly_time", 90, 900 }, { "dly_fb", 15, 60 }, { "dly_tone", 20, 80 }, { "dly_mix", 8, 30 },
                                        { "rev_size", 25, 95 }, { "rev_damp", 10, 70 }, { "rev_pre", 0, 60 }, { "rev_width", 70, 100 }, { "rev_mix", 8, 42 }, { "sat_drive", 2, 12 }, { "sat_mix", 20, 70 },
                                        { "ring_amt", 15, 60 }, { "ring_mix", 10, 45 }, { "ring_env", -40, 40 }, { "ring_a", 0, 2 }, { "ring_d", 0.2f, 4 } };
        static constexpr struct { const char* id; float chance; } switches[] = { { "cho_on", 0.6f }, { "dly_on", 0.4f }, { "dly_sync", 0.5f }, { "rev_on", 0.85f }, { "sat_on", 0.3f }, { "ring_on", 0.2f } };
        for (const auto& r : fx) move ((size_t) findParameter (r.id), r.lo, r.hi);
        for (const auto& s : switches) choose ((size_t) findParameter (s.id), chance (s.chance) ? 1 : 0);
        const size_t division = (size_t) findParameter ("dly_div");
        choose (division, (int) (random.next() % (uint32_t) parameterDefinitions()[division].choices.size()));
    }

    /** Last pass: whatever came out must still be playable. Only touches values that Random was allowed to change. */
    void keepPlayable (const std::string& prefix)
    {
        const auto at = [&] (const char* id) { return (size_t) findParameter (prefix + id); };
        const auto limit = [&] (size_t i, float lo, float hi) { if (allowed (i)) result[i] = std::clamp (result[i], lo, hi); };
        // The filters must leave a pass-band.
        limit (at ("hp_cut"), 20.0f, std::max (20.0f, 0.35f * result[at ("lp_cut")]));
        limit (at ("lp_cut"), std::max (200.0f, 1.5f * result[at ("hp_cut")]), 20000.0f);
        // Strong resonance on top of strong drive is painful.
        if (result[at ("lp_res")] > 55.0f) limit (at ("intensity"), 0.0f, 62.0f);
        // Tonal mode must still give a recognisable note.
        if (result[at ("mode")] < 0.5f && result[at ("src")] < 4.5f) limit (at ("reso"), 20.0f, 97.0f);
        // A note without sustain needs enough decay to be heard, and a slow attack needs something to arrive at.
        if (result[at ("a_s")] < 15.0f) limit (at ("a_d"), 0.12f, 20.0f);
        if (result[at ("a_a")] > 0.5f) limit (at ("a_s"), 40.0f, 100.0f);
    }

private:
    bool sectionOn (ParameterSection s) const noexcept
    {
        switch (s)
        {
            case ParameterSection::noise:
            case ParameterSection::layer:       return options.noise;
            case ParameterSection::filter:      return options.filter;
            case ParameterSection::envelope:
            case ParameterSection::performance: return options.envelopes;
            case ParameterSection::modulation:  return options.modulation;
            case ParameterSection::ring:
            case ParameterSection::effects:     return options.effects;
            case ParameterSection::technical:   break;
        }
        return false;
    }
    bool allowed (size_t i) const
    {
        const auto& d = parameterDefinitions()[i];
        return sectionOn (d.section) && ! (i < locked.size() && locked[i]);
    }
    bool chance (float p) noexcept { return random.unipolar() < p; }

    template <typename List> static bool find (const List& list, const std::string& id, Range& r)
    {
        for (const auto& x : list) if (id == x.id) { r = x; return true; }
        return false;
    }

    int pickFeet (const std::string& prefix)
    {
        // Mostly octaves. Fifths only appear on LOWER, so the played note stays clear.
        const uint32_t n = random.next() % 10;
        if (prefix == "u_") return n < 2 ? 0 : n < 8 ? 1 : 3;
        return n < 3 ? 0 : n < 5 ? 1 : n < 6 ? 2 : n < 8 ? 3 : n < 9 ? 4 : 5;
    }

    /** Switches jump to the new choice with a probability equal to the amount. */
    void choose (size_t i, int value)
    {
        const bool take = chance (options.amount);      // drawn even when locked: a lock must not change the other results
        if (take && allowed (i)) result[i] = (float) value;
    }

    /** Continuous values travel from the current one towards the random one. Frequencies and times on a log scale. */
    void move (size_t i, float lo, float hi)
    {
        const float t = random.unipolar();
        if (! allowed (i)) return;
        const auto& d = parameterDefinitions()[i];
        const bool logarithmic = d.unit == ParameterUnit::hertz || d.unit == ParameterUnit::seconds || d.unit == ParameterUnit::milliseconds;
        float& v = result[i];
        if (logarithmic)
        {
            static constexpr float tiny = 0.002f;               // lets times include zero
            const auto toLog = [] (float x) { return std::log (std::max (0.0f, x) + tiny); };
            const float target = toLog (lo) + t * (toLog (hi) - toLog (lo));
            v = std::exp (toLog (v) + options.amount * (target - toLog (v))) - tiny;
        }
        else v += options.amount * (lo + t * (hi - lo) - v);
        v = std::clamp (v, d.minimum, d.maximum);
    }

    void matrix (const std::string& prefix, int count)
    {
        // Slot 1 is left alone: it is the mod wheel route. Used slots follow, the rest are cleared.
        uint32_t used = 0;
        for (int s = 2; s <= dsp::ModulationMatrix::kSlots; ++s)
        {
            const std::string id = prefix + "m" + std::to_string (s) + "_";
            const size_t src = (size_t) findParameter (id + "src"), dst = (size_t) findParameter (id + "dst"),
                         amt = (size_t) findParameter (id + "amt"), pol = (size_t) findParameter (id + "pol");
            uint32_t n = random.next() % (uint32_t) std::size (routes);
            while ((used >> n) & 1u) n = (n + 1) % (uint32_t) std::size (routes);
            used |= 1u << n;
            const Route& r = routes[n];
            const float amount = r.amount * (0.35f + 0.65f * random.unipolar());
            const bool take = chance (options.amount);
            // A slot is one unit: if any part of it is locked, all of it stays.
            if (! take || ! allowed (src) || ! allowed (dst) || ! allowed (amt) || ! allowed (pol)) continue;
            const bool active = s - 2 < count;
            result[src] = active ? (float) (int) r.source : 0.0f;
            result[dst] = active ? (float) (int) r.destination : 0.0f;
            result[amt] = active ? amount : 0.0f;
            result[pol] = active && r.bipolar ? 1.0f : 0.0f;
        }
    }

    const RandomOptions& options;
    const std::vector<bool>& locked;
    dsp::Random random;
};
} // namespace

std::vector<float> randomise (const std::vector<float>& current, const RandomOptions& options, const std::vector<bool>& locked)
{
    RandomOptions o = options;
    o.amount = std::clamp (o.amount, 0.0f, 1.0f);
    if (o.amount <= 0.0f) return current;

    dsp::Random pick (dsp::mixSeed (o.seed ^ 0x52414E44ull));
    const uint32_t count = (uint32_t) std::size (identities);
    const uint32_t first = pick.next() % count, second = (first + 1 + pick.next() % (count - 1)) % count;
    Maker m (current, o, locked);
    if (o.upper) { m.layer ("u_", identities[first]); m.keepPlayable ("u_"); }
    // LOWER often supports UPPER with the same character and sometimes contrasts with it.
    if (o.lower) { m.layer ("l_", identities[pick.unipolar() < 0.55f ? first : second]); m.keepPlayable ("l_"); }
    if (o.effects) m.effectsSection();
    return m.result;
}
} // namespace noise80
