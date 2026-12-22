#include "ParameterDefinitions.h"
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <unordered_map>

namespace noise80
{
using namespace dsp;
namespace
{
using U = ParameterUnit;
using S = ParameterSection;
using Set = std::function<void (EngineParams&, float)>;

const std::vector<std::string> destinationNames { "None", "Color", "Density", "Intensity", "Resonance", "LP Cutoff", "HP Cutoff", "LP Resonance", "HP Resonance",
                                                  "Harmonic Content", "Stereo Width", "Pan", "Instability", "Layer Balance", "LFO Depth" };
const std::vector<std::string> sourceNames { "None", "LFO", "LP Envelope", "HP Envelope", "Amp Envelope", "Velocity", "Aftertouch", "Mod Wheel", "Key Tracking", "Ribbon" };

struct Division { const char* name; float beats; };
constexpr Division lfoDivisions[] = { { "8 bars", 32 }, { "4 bars", 16 }, { "2 bars", 8 }, { "1 bar", 4 }, { "1/2 dotted", 3 }, { "1/2", 2 }, { "1/2 triplet", 4.0f / 3 },
                                      { "1/4 dotted", 1.5f }, { "1/4", 1 }, { "1/4 triplet", 2.0f / 3 }, { "1/8 dotted", 0.75f }, { "1/8", 0.5f }, { "1/8 triplet", 1.0f / 3 },
                                      { "1/16 dotted", 0.375f }, { "1/16", 0.25f }, { "1/16 triplet", 1.0f / 6 }, { "1/32", 0.125f } };
constexpr int firstDelayDivision = 5;       // the delay offers 1/2 and shorter

template <typename E> E pick (float v) noexcept { return (E) (int) (v + 0.5f); }
bool isOn (float v) noexcept { return v >= 0.5f; }

class Builder
{
public:
    std::vector<ParameterDefinition> list;
    std::string prefix, group;

    void value (const char* id, const char* name, S section, U unit, float lo, float hi, float def, Set set, float centre = -1.0e9f)
    {
        ParameterDefinition d;
        d.kind = ParameterKind::continuous;
        d.unit = unit; d.section = section;
        d.minimum = lo; d.maximum = hi; d.defaultValue = def;
        d.centre = centre < -1.0e8f ? lo : centre;
        add (std::move (d), id, name, std::move (set));
    }
    void toggle (const char* id, const char* name, S section, bool def, Set set)
    {
        ParameterDefinition d;
        d.kind = ParameterKind::toggle; d.section = section;
        d.defaultValue = def ? 1.0f : 0.0f;
        d.choices = { "Off", "On" };
        add (std::move (d), id, name, std::move (set));
    }
    void choice (const char* id, const char* name, S section, std::vector<std::string> names, int def, Set set)
    {
        ParameterDefinition d;
        d.kind = ParameterKind::choice; d.section = section;
        d.maximum = (float) names.size() - 1.0f;
        d.defaultValue = (float) def;
        d.choices = std::move (names);
        add (std::move (d), id, name, std::move (set));
    }
    void integer (const char* id, const char* name, S section, U unit, int lo, int hi, int def, Set set)
    {
        ParameterDefinition d;
        d.kind = ParameterKind::integer; d.unit = unit; d.section = section;
        d.minimum = d.centre = (float) lo; d.maximum = (float) hi; d.defaultValue = (float) def;
        add (std::move (d), id, name, std::move (set));
    }

private:
    void add (ParameterDefinition&& d, const char* id, const char* name, Set set)
    {
        d.id = prefix + id;
        d.group = group;
        d.name = group == "Global" ? std::string (name) : group + " " + name;
        d.apply = std::move (set);
        list.push_back (std::move (d));
    }
};

// Shorthand for a setter on one layer or on the global section.
#define LAYER_SET(expression)  [i] (EngineParams& e, float v) { LayerParams& l = e.layer[i]; expression; }
#define GLOBAL_SET(expression) [] (EngineParams& e, float v) { GlobalParams& g = e.global; expression; }

void addEnvelopeTimes (Builder& b, const std::string& id, const std::string& name, float a, float d, float r, Set setA, Set setD, Set setR)
{
    b.value ((id + "a").c_str(), (name + " Attack").c_str(), S::envelope, U::seconds, 0, 20, a, std::move (setA), 1);
    b.value ((id + "d").c_str(), (name + " Decay").c_str(), S::envelope, U::seconds, 0, 20, d, std::move (setD), 1);
    b.value ((id + "r").c_str(), (name + " Release").c_str(), S::envelope, U::seconds, 0, 30, r, std::move (setR), 1.5f);
}

void addLayer (Builder& b, int i)
{
    const bool up = i == upper;
    b.prefix = up ? "u_" : "l_";
    b.group = up ? "Upper" : "Lower";

    b.toggle ("on", "Layer", S::technical, true, LAYER_SET (l.on = isOn (v)));
    b.value ("vol", "Volume", S::technical, U::decibels, -60, 6, up ? 0.0f : -10.0f, LAYER_SET (l.volumeDb = v), -12);
    b.value ("pan", "Pan", S::layer, U::pan, -100, 100, up ? -10.0f : 20.0f, LAYER_SET (l.pan = v * 0.01f));
    b.choice ("feet", "Feet", S::layer, { "16'", "8'", "5 1/3'", "4'", "2 2/3'", "2'" }, up ? 1 : 3, LAYER_SET (l.feet = pick<Feet> (v)));
    b.value ("detune", "Detune", S::layer, U::cents, -100, 100, up ? 0.0f : 5.0f, LAYER_SET (l.detuneCents = v));
    b.toggle ("porta_on", "Portamento", S::performance, true, LAYER_SET (l.portamento = isOn (v)));

    b.choice ("src", "Noise Source", S::noise, { "White", "Pink", "Brown", "Blue", "Violet", "Tuned" }, up ? 1 : 0, LAYER_SET (l.osc.source = pick<NoiseType> (v)));
    b.choice ("mode", "Mode", S::noise, { "Tonal", "Experimental" }, 0, LAYER_SET (l.osc.mode = pick<TonalMode> (v)));

    b.value ("color", "Color", S::noise, U::percent, -100, 100, 0, LAYER_SET (l.osc.color = v * 0.01f));
    b.value ("density", "Density", S::noise, U::percent, 0, 100, 80, LAYER_SET (l.osc.density = v * 0.01f));
    b.value ("character", "Character", S::noise, U::percent, 0, 100, up ? 33.0f : 10.0f, LAYER_SET (l.osc.character = v * 0.01f));
    b.value ("reso", "Resonance", S::noise, U::percent, 0, 100, up ? 75.0f : 68.0f, LAYER_SET (l.osc.resonance = v * 0.01f));
    b.value ("tuning", "Tuning", S::noise, U::semitones, -24, 24, 0, LAYER_SET (l.osc.tuningSemitones = v));
    b.value ("keytrk", "Key Tracking", S::noise, U::percent, 0, 100, up ? 100.0f : 30.0f, LAYER_SET (l.osc.keyTracking = v * 0.01f));
    b.value ("width", "Width", S::noise, U::percent, 0, 100, 65, LAYER_SET (l.osc.width = v * 0.01f));
    b.value ("intensity", "Intensity", S::noise, U::percent, 0, 100, 50, LAYER_SET (l.osc.intensity = v * 0.01f));
    b.value ("instab", "Instability", S::noise, U::percent, 0, 100, 12, LAYER_SET (l.osc.instability = v * 0.01f));
    b.value ("drift", "Drift", S::noise, U::percent, 0, 100, 25, LAYER_SET (l.osc.drift = v * 0.01f));

    b.value ("harm", "Harmonic Content", S::noise, U::percent, 0, 100, 60, LAYER_SET (l.osc.harmonicContent = v * 0.01f));
    b.value ("hdist", "Harmonic Balance", S::noise, U::percent, -100, 100, 0, LAYER_SET (l.osc.harmonicBalance = v * 0.01f));
    b.value ("stab", "Tonal Stability", S::noise, U::percent, 0, 100, 60, LAYER_SET (l.osc.stability = v * 0.01f));
    b.choice ("ratio", "Partial Ratios", S::noise, { "Harmonic", "Bar", "Plate", "Bell", "Scattered" }, 0, LAYER_SET (l.osc.ratio = pick<RatioSet> (v)));
    b.value ("inharm", "Inharmonicity", S::noise, U::percent, 0, 100, 0, LAYER_SET (l.osc.inharmonicity = v * 0.01f));
    b.value ("level", "Leveling", S::noise, U::percent, 0, 80, 45, LAYER_SET (l.osc.leveling = v * 0.01f));

    b.value ("hp_cut", "HP Cutoff", S::filter, U::hertz, 20, 20000, 20, LAYER_SET (l.hp.hz = v), 632);
    b.value ("hp_res", "HP Resonance", S::filter, U::percent, 0, 100, 0, LAYER_SET (l.hp.resonance = v * 0.01f));
    b.value ("hp_key", "HP Key Tracking", S::filter, U::percent, 0, 100, 0, LAYER_SET (l.hp.keyTracking = v * 0.01f));
    b.value ("hp_env", "HP Envelope Amount", S::filter, U::percent, -100, 100, 0, LAYER_SET (l.hp.envelope = v * 0.01f));
    b.value ("lp_cut", "LP Cutoff", S::filter, U::hertz, 20, 20000, 2200, LAYER_SET (l.lp.hz = v), 632);
    b.value ("lp_res", "LP Resonance", S::filter, U::percent, 0, 100, 12, LAYER_SET (l.lp.resonance = v * 0.01f));
    b.value ("lp_key", "LP Key Tracking", S::filter, U::percent, 0, 100, 40, LAYER_SET (l.lp.keyTracking = v * 0.01f));
    b.value ("lp_env", "LP Envelope Amount", S::filter, U::percent, -100, 100, 25, LAYER_SET (l.lp.envelope = v * 0.01f));
    b.choice ("f_route", "Filter Routing", S::filter, { "Serial", "Parallel" }, 0, LAYER_SET (l.routing = pick<ResonantFilter::Routing> (v)));
    b.value ("f_sat", "Filter Saturation", S::filter, U::percent, 0, 100, 20, LAYER_SET (l.saturation = v * 0.01f));

    b.value ("he_il", "HP Env Initial Level", S::envelope, U::percent, 0, 100, 0, LAYER_SET (l.hpEnv.initialLevel = v * 0.01f));
    b.value ("he_al", "HP Env Attack Level", S::envelope, U::percent, 0, 100, 50, LAYER_SET (l.hpEnv.attackLevel = v * 0.01f));
    addEnvelopeTimes (b, "he_", "HP Env", 0.02f, 0.8f, 1.0f, LAYER_SET (l.hpEnv.attack = v), LAYER_SET (l.hpEnv.decay = v), LAYER_SET (l.hpEnv.release = v));
    b.value ("le_il", "LP Env Initial Level", S::envelope, U::percent, 0, 100, 40, LAYER_SET (l.lpEnv.initialLevel = v * 0.01f));
    b.value ("le_al", "LP Env Attack Level", S::envelope, U::percent, 0, 100, 30, LAYER_SET (l.lpEnv.attackLevel = v * 0.01f));
    addEnvelopeTimes (b, "le_", "LP Env", 0.6f, 2.0f, 1.5f, LAYER_SET (l.lpEnv.attack = v), LAYER_SET (l.lpEnv.decay = v), LAYER_SET (l.lpEnv.release = v));
    b.toggle ("fe_link", "Link Filter Envelopes", S::envelope, false, LAYER_SET (l.linkEnvelopes = isOn (v)));
    b.value ("fe_color", "LP Env to Color", S::envelope, U::percent, -100, 100, 0, LAYER_SET (l.envToColor = v * 0.01f));
    b.value ("fe_reso", "LP Env to Resonance", S::envelope, U::percent, -100, 100, 0, LAYER_SET (l.envToResonance = v * 0.01f));

    b.value ("a_s", "Amp Sustain", S::envelope, U::percent, 0, 100, 85, LAYER_SET (l.amp.sustain = v * 0.01f));
    addEnvelopeTimes (b, "a_", "Amp", up ? 0.25f : 0.8f, 1.5f, 1.8f, LAYER_SET (l.amp.attack = v), LAYER_SET (l.amp.decay = v), LAYER_SET (l.amp.release = v));
    b.value ("a_vel", "Velocity to Volume", S::performance, U::percent, 0, 100, 60, LAYER_SET (l.velocityToAmp = v * 0.01f));

    b.choice ("lfo_wave", "LFO Wave", S::modulation, { "Sine", "Triangle", "Saw", "Reverse Saw", "Square", "Sample & Hold" }, 0, LAYER_SET (l.lfo.wave = pick<LfoWave> (v)));
    b.value ("lfo_rate", "LFO Rate", S::modulation, U::hertz, 0.005f, 60, 0.4f, LAYER_SET (l.lfo.rateHz = v), 1);
    b.value ("lfo_depth", "LFO Depth", S::modulation, U::percent, 0, 100, 0, LAYER_SET (l.lfo.depth = v * 0.01f));
    b.value ("lfo_phase", "LFO Phase", S::modulation, U::degrees, 0, 360, up ? 0.0f : 90.0f, LAYER_SET (l.lfo.phaseDegrees = v));
    b.value ("lfo_delay", "LFO Delay", S::modulation, U::seconds, 0, 20, 0, LAYER_SET (l.lfo.delaySeconds = v), 1);
    b.value ("lfo_fade", "LFO Fade In", S::modulation, U::seconds, 0, 20, 0, LAYER_SET (l.lfo.fadeSeconds = v), 1);
    b.toggle ("lfo_sync", "LFO Sync", S::modulation, false, LAYER_SET (l.lfo.sync = isOn (v)));
    std::vector<std::string> divisions;
    for (const auto& d : lfoDivisions) divisions.emplace_back (d.name);
    b.choice ("lfo_div", "LFO Division", S::modulation, divisions, 3, LAYER_SET (l.lfo.cycleBeats = lfoDivisions[(int) (v + 0.5f)].beats));

    for (int s = 0; s < ModulationMatrix::kSlots; ++s)
    {
        // Slot 1 is ready for the mod wheel, which raises LFO Depth by default.
        const std::string id = "m" + std::to_string (s + 1) + "_", name = "Mod " + std::to_string (s + 1);
        b.choice ((id + "src").c_str(), (name + " Source").c_str(), S::modulation, sourceNames, s == 0 ? 1 : 0,
                  [i, s] (EngineParams& e, float v) { e.layer[i].matrix[(size_t) s].source = pick<ModSource> (v); });
        b.choice ((id + "dst").c_str(), (name + " Destination").c_str(), S::modulation, destinationNames, s == 0 ? 5 : 0,
                  [i, s] (EngineParams& e, float v) { e.layer[i].matrix[(size_t) s].destination = pick<ModDestination> (v); });
        b.value ((id + "amt").c_str(), (name + " Amount").c_str(), S::modulation, U::percent, -100, 100, s == 0 ? 25.0f : 0.0f,
                 [i, s] (EngineParams& e, float v) { e.layer[i].matrix[(size_t) s].amount = v * 0.01f; });
        b.choice ((id + "pol").c_str(), (name + " Polarity").c_str(), S::modulation, { "Unipolar", "Bipolar" }, s == 0 ? 1 : 0,
                  [i, s] (EngineParams& e, float v) { e.layer[i].matrix[(size_t) s].bipolar = isOn (v); });
    }

    b.value ("at_color", "Aftertouch to Color", S::performance, U::percent, -100, 100, 0, LAYER_SET (l.aftertouch.color = v * 0.01f));
    b.value ("at_int", "Aftertouch to Intensity", S::performance, U::percent, -100, 100, 10, LAYER_SET (l.aftertouch.intensity = v * 0.01f));
    b.value ("at_cut", "Aftertouch to Cutoff", S::performance, U::percent, -100, 100, 35, LAYER_SET (l.aftertouch.cutoff = v * 0.01f));
    b.value ("at_reso", "Aftertouch to Resonance", S::performance, U::percent, -100, 100, 0, LAYER_SET (l.aftertouch.resonance = v * 0.01f));
    b.value ("at_harm", "Aftertouch to Harmonics", S::performance, U::percent, -100, 100, 20, LAYER_SET (l.aftertouch.harmonics = v * 0.01f));
    b.value ("at_mod", "Aftertouch to LFO Depth", S::performance, U::percent, -100, 100, 0, LAYER_SET (l.aftertouch.modulation = v * 0.01f));
    b.value ("vel_bright", "Velocity to Brightness", S::performance, U::percent, 0, 100, 15, LAYER_SET (l.velocityToBrightness = v * 0.01f));
}

void addGlobal (Builder& b)
{
    b.prefix.clear();
    b.group = "Global";
    b.value ("vol", "Master Volume", S::technical, U::decibels, -60, 6, 0, GLOBAL_SET (g.volumeDb = v), -12);
    b.value ("tune", "Master Tune", S::technical, U::cents, -100, 100, 0, GLOBAL_SET (g.tuneCents = v));
    b.choice ("play_mode", "Play Mode", S::technical, { "Layer", "Split" }, 0, GLOBAL_SET (g.playMode = pick<PlayMode> (v)));
    b.integer ("split", "Split Point", S::technical, U::note, 12, 108, 60, GLOBAL_SET (g.splitNote = (int) (v + 0.5f)));
    b.choice ("voice_mode", "Voice Mode", S::technical, { "Poly", "Mono", "Legato" }, 0, GLOBAL_SET (g.voiceMode = pick<VoiceMode> (v)));
    b.value ("balance", "Layer Balance", S::layer, U::percent, -100, 100, 0, GLOBAL_SET (g.balance = v * 0.01f));

    b.value ("brill", "Brilliance", S::performance, U::percent, -100, 100, 0, GLOBAL_SET (g.brilliance = v * 0.01f));
    b.value ("res", "Overall Resonance", S::performance, U::percent, -100, 100, 0, GLOBAL_SET (g.resonance = v * 0.01f));
    b.value ("kb_br_lo", "Keyboard Brilliance Low", S::performance, U::percent, -100, 100, 0, GLOBAL_SET (g.keyBrillianceLow = v * 0.01f));
    b.value ("kb_br_hi", "Keyboard Brilliance High", S::performance, U::percent, -100, 100, 0, GLOBAL_SET (g.keyBrillianceHigh = v * 0.01f));
    b.value ("kb_lv_lo", "Keyboard Level Low", S::performance, U::decibels, -12, 12, 0, GLOBAL_SET (g.keyLevelLowDb = v));
    b.value ("kb_lv_hi", "Keyboard Level High", S::performance, U::decibels, -12, 12, 0, GLOBAL_SET (g.keyLevelHighDb = v));

    b.choice ("sus_mode", "Sustain Mode", S::performance, { "I", "II" }, 0, GLOBAL_SET (g.sustainMode = pick<SustainMode> (v)));
    b.value ("porta", "Portamento Time", S::performance, U::seconds, 0, 10, 0, GLOBAL_SET (g.portamento = v), 1);
    b.choice ("porta_type", "Portamento Type", S::performance, { "Portamento", "Glissando" }, 0, GLOBAL_SET (g.portamentoType = pick<PortamentoType> (v)));
    b.value ("vel_bend", "Initial Pitch Bend", S::performance, U::semitones, 0, 12, 0, GLOBAL_SET (g.velocityBend = v));

    auto ribbonNames = destinationNames;
    ribbonNames[0] = "Pitch";
    b.choice ("rib_dst", "Ribbon Destination", S::technical, ribbonNames, 0, GLOBAL_SET (g.ribbonDestination = pick<ModDestination> (v)));
    b.value ("rib_range", "Ribbon Range", S::technical, U::semitones, 0, 24, 2, GLOBAL_SET (g.ribbonRange = v));
    b.choice ("rib_mode", "Ribbon Mode", S::technical, { "Absolute", "Relative" }, 0, GLOBAL_SET (g.ribbonMode = pick<RibbonMode> (v)));
    b.choice ("mw_dst", "Mod Wheel Destination", S::technical, destinationNames, 14, GLOBAL_SET (g.wheelDestination = pick<ModDestination> (v)));
    b.value ("mw_amt", "Mod Wheel Amount", S::technical, U::percent, -100, 100, 100, GLOBAL_SET (g.wheelAmount = v * 0.01f));
    b.toggle ("mpe_on", "MPE", S::technical, false, GLOBAL_SET (g.mpe = isOn (v)));
    b.integer ("mpe_range", "MPE Bend Range", S::technical, U::semitones, 1, 96, 48, GLOBAL_SET (g.mpeRange = v));

    b.toggle ("ring_on", "Ring Modulation", S::ring, false, GLOBAL_SET (g.ring.on = isOn (v)));
    b.value ("ring_amt", "Ring Amount", S::ring, U::percent, 0, 100, 40, GLOBAL_SET (g.ring.amount = v * 0.01f));
    b.value ("ring_mix", "Ring Mix", S::ring, U::percent, 0, 100, 50, GLOBAL_SET (g.ring.mix = v * 0.01f));
    b.value ("ring_env", "Ring Envelope", S::ring, U::percent, -100, 100, 0, GLOBAL_SET (g.ring.envelope = v * 0.01f));
    b.value ("ring_a", "Ring Attack", S::ring, U::seconds, 0, 10, 0.01f, GLOBAL_SET (g.ring.attack = v), 1);
    b.value ("ring_d", "Ring Decay", S::ring, U::seconds, 0, 10, 1, GLOBAL_SET (g.ring.decay = v), 1);

    b.toggle ("fx_on", "Effects", S::technical, true, GLOBAL_SET (g.effects.on = isOn (v)));
    b.toggle ("cho_on", "Chorus", S::effects, true, GLOBAL_SET (g.effects.chorus.on = isOn (v)));
    b.value ("cho_rate", "Chorus Rate", S::effects, U::hertz, 0.05f, 20, 0.5f, GLOBAL_SET (g.effects.chorus.rateHz = v), 1);
    b.value ("cho_depth", "Chorus Depth", S::effects, U::percent, 0, 100, 40, GLOBAL_SET (g.effects.chorus.depth = v * 0.01f));
    b.value ("cho_mix", "Chorus Mix", S::effects, U::percent, 0, 100, 30, GLOBAL_SET (g.effects.chorus.mix = v * 0.01f));

    b.toggle ("dly_on", "Delay", S::effects, false, GLOBAL_SET (g.effects.delay.on = isOn (v)));
    b.value ("dly_time", "Delay Time", S::effects, U::milliseconds, 1, 2000, 420, GLOBAL_SET (g.effects.delay.timeMs = v), 400);
    b.toggle ("dly_sync", "Delay Sync", S::effects, false, GLOBAL_SET (g.effects.delay.sync = isOn (v)));
    std::vector<std::string> divisions;
    for (int i = firstDelayDivision; i < (int) std::size (lfoDivisions); ++i) divisions.emplace_back (lfoDivisions[i].name);
    b.choice ("dly_div", "Delay Division", S::effects, divisions, 5, GLOBAL_SET (g.effects.delay.beats = lfoDivisions[firstDelayDivision + (int) (v + 0.5f)].beats));
    b.value ("dly_fb", "Delay Feedback", S::effects, U::percent, 0, 95, 35, GLOBAL_SET (g.effects.delay.feedback = v * 0.01f));
    b.value ("dly_tone", "Delay Tone", S::effects, U::percent, 0, 100, 50, GLOBAL_SET (g.effects.delay.tone = v * 0.01f));
    b.value ("dly_mix", "Delay Mix", S::effects, U::percent, 0, 100, 25, GLOBAL_SET (g.effects.delay.mix = v * 0.01f));

    b.toggle ("rev_on", "Reverb", S::effects, true, GLOBAL_SET (g.effects.reverb.on = isOn (v)));
    b.value ("rev_size", "Reverb Size", S::effects, U::percent, 0, 100, 60, GLOBAL_SET (g.effects.reverb.size = v * 0.01f));
    b.value ("rev_damp", "Reverb Damping", S::effects, U::percent, 0, 100, 45, GLOBAL_SET (g.effects.reverb.damping = v * 0.01f));
    b.value ("rev_pre", "Reverb Predelay", S::effects, U::milliseconds, 0, 200, 20, GLOBAL_SET (g.effects.reverb.predelayMs = v));
    b.value ("rev_width", "Reverb Width", S::effects, U::percent, 0, 100, 100, GLOBAL_SET (g.effects.reverb.width = v * 0.01f));
    b.value ("rev_mix", "Reverb Mix", S::effects, U::percent, 0, 100, 22, GLOBAL_SET (g.effects.reverb.mix = v * 0.01f));

    b.toggle ("sat_on", "Saturation", S::effects, false, GLOBAL_SET (g.effects.saturation.on = isOn (v)));
    b.value ("sat_drive", "Saturation Drive", S::effects, U::decibels, 0, 24, 6, GLOBAL_SET (g.effects.saturation.driveDb = v));
    b.value ("sat_mix", "Saturation Mix", S::effects, U::percent, 0, 100, 50, GLOBAL_SET (g.effects.saturation.mix = v * 0.01f));
}
#undef LAYER_SET
#undef GLOBAL_SET

std::string print (const char* format, double v)
{
    char text[48];
    std::snprintf (text, sizeof (text), format, v);
    return text;
}
} // namespace

const std::vector<ParameterDefinition>& parameterDefinitions()
{
    static const std::vector<ParameterDefinition> all = []
    {
        Builder b;
        b.list.reserve (256);
        addLayer (b, upper);
        addLayer (b, lower);
        addGlobal (b);
        return std::move (b.list);
    }();
    return all;
}

int findParameter (const std::string& id)
{
    static const std::unordered_map<std::string, int> index = []
    {
        std::unordered_map<std::string, int> m;
        const auto& all = parameterDefinitions();
        for (size_t i = 0; i < all.size(); ++i) m.emplace (all[i].id, (int) i);
        return m;
    }();
    const auto it = index.find (id);
    return it == index.end() ? -1 : it->second;
}

EngineParams defaultEngineParams()
{
    EngineParams p;
    for (const auto& d : parameterDefinitions()) d.apply (p, d.defaultValue);
    return p;
}

std::string formatValue (const ParameterDefinition& d, float v)
{
    if (! d.choices.empty())
        return d.choices[(size_t) std::clamp ((int) (v + 0.5f), 0, (int) d.choices.size() - 1)];
    const float a = std::abs (v);
    switch (d.unit)
    {
        case U::percent:      return print ("%.0f %%", v);
        case U::decibels:     return v <= -60.0f ? std::string ("-inf dB") : print ("%.1f dB", v);
        case U::cents:        return print ("%.1f ct", v);
        case U::semitones:    return print (d.kind == ParameterKind::integer ? "%.0f st" : "%.2f st", v);
        case U::hertz:        return a >= 1000.0f ? print ("%.2f kHz", v / 1000.0) : a >= 100.0f ? print ("%.0f Hz", v) : a >= 1.0f ? print ("%.2f Hz", v) : print ("%.3f Hz", v);
        case U::seconds:      return a < 1.0f ? print ("%.0f ms", v * 1000.0) : print ("%.2f s", v);
        case U::milliseconds: return print ("%.0f ms", v);
        case U::degrees:      return print ("%.0f deg", v);
        case U::pan:          return a < 0.5f ? std::string ("C") : v < 0.0f ? print ("L %.0f", a) : print ("R %.0f", a);
        case U::note:
        {
            static const char* const names[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
            const int n = (int) (v + 0.5f);
            return std::string (names[n % 12]) + std::to_string (n / 12 - 1);       // 60 = C4
        }
        case U::none: break;
    }
    return print ("%.2f", v);
}

bool parseValue (const ParameterDefinition& d, const std::string& raw, float& value)
{
    std::string text;
    for (char c : raw) text += (char) std::tolower ((unsigned char) c);
    const size_t start = text.find_first_not_of (" \t");
    if (start == std::string::npos) return false;
    text = text.substr (start, text.find_last_not_of (" \t") - start + 1);

    for (size_t i = 0; i < d.choices.size(); ++i)
    {
        std::string name;
        for (char c : d.choices[i]) name += (char) std::tolower ((unsigned char) c);
        if (name == text) { value = (float) i; return true; }
    }
    if (! d.choices.empty()) return false;

    if (d.unit == U::note)
        for (int n = (int) d.minimum; n <= (int) d.maximum; ++n)
        {
            std::string name;
            for (char c : formatValue (d, (float) n)) name += (char) std::tolower ((unsigned char) c);
            if (name == text) { value = (float) n; return true; }
        }

    float sign = 1.0f;
    if (d.unit == U::pan)
    {
        if (text == "c") { value = 0.0f; return true; }
        if (text[0] == 'l' || text[0] == 'r') { sign = text[0] == 'l' ? -1.0f : 1.0f; text = text.substr (1); }
    }
    if (d.unit == U::decibels && text.compare (0, 4, "-inf") == 0) { value = d.minimum; return true; }

    char* end = nullptr;
    float v = std::strtof (text.c_str(), &end);
    if (end == text.c_str() || ! std::isfinite (v)) return false;
    const std::string rest = end;
    if (d.unit == U::hertz && rest.find ('k') != std::string::npos) v *= 1000.0f;
    if (d.unit == U::seconds && rest.find ("ms") != std::string::npos) v *= 0.001f;
    if (d.unit == U::milliseconds && rest.find ('s') != std::string::npos && rest.find ("ms") == std::string::npos) v *= 1000.0f;
    value = std::clamp (v * sign, d.minimum, d.maximum);
    return true;
}
} // namespace noise80
