#pragma once
// Plain parameter values used by the audio thread. Ranges, names and IDs are defined with the plugin
// parameters in phase 4; the fields here follow the same list.
#include "AmplitudeEnvelope.h"
#include "Effects.h"
#include "FilterEnvelope.h"
#include "LFO.h"
#include "ModulationMatrix.h"
#include "NoiseSculpting.h"
#include "ResonantFilter.h"
#include <array>

namespace noise80::dsp
{
enum class Feet { f16, f8, f5, f4, f2_2_3, f2 };                // 16', 8', 5 1/3', 4', 2 2/3', 2'
enum class PlayMode { layer, split };
enum class VoiceMode { poly, mono, legato };
enum class SustainMode { independent, lastChord };              // CS-80 SUSTAIN I and II
enum class PortamentoType { portamento, glissando };
enum class RibbonMode { absolute, relative };
enum LayerIndex { upper = 0, lower = 1, kNumLayers = 2 };

inline float feetToSemitones (Feet f) noexcept
{
    constexpr float ratios[] = { -12.0f, 0.0f, 7.01955f, 12.0f, 19.01955f, 24.0f };
    return ratios[(int) f];
}

struct FilterParams
{
    float hz = 1000.0f, resonance = 0.0f, keyTracking = 0.0f, envelope = 0.0f;  // envelope -1..1 = +-6 octaves
};

struct AftertouchParams { float color = 0, intensity = 0, cutoff = 0, resonance = 0, harmonics = 0, modulation = 0; };   // -1..1

struct LayerParams
{
    bool on = true;
    float volumeDb = 0.0f, pan = 0.0f, detuneCents = 0.0f;
    bool portamento = true;                                      // this layer follows the global glide
    Feet feet = Feet::f8;
    NoiseOscillator::Params osc;
    FilterParams hp { 20.0f, 0.0f, 0.0f, 0.0f }, lp { 6000.0f, 0.1f, 0.3f, 0.0f };
    ResonantFilter::Routing routing = ResonantFilter::Routing::serial;
    float saturation = 0.2f;
    FilterEnvelope::Params hpEnv, lpEnv;
    bool linkEnvelopes = false;                                  // HP filter follows the LP envelope
    float envToColor = 0.0f, envToResonance = 0.0f;
    AmplitudeEnvelope::Params amp;
    float velocityToAmp = 0.6f, velocityToBrightness = 0.0f;
    LFO::Params lfo;
    std::array<ModulationMatrix::Slot, ModulationMatrix::kSlots> matrix {};
    AftertouchParams aftertouch;
};

struct RingParams { bool on = false; float amount = 0.5f, mix = 0.5f, envelope = 0.0f, attack = 0.01f, decay = 1.0f; };

struct GlobalParams
{
    float volumeDb = 0.0f, tuneCents = 0.0f;
    PlayMode playMode = PlayMode::layer;
    int splitNote = 60;                                          // first note of the UPPER zone
    VoiceMode voiceMode = VoiceMode::poly;
    float balance = 0.0f;                                        // -1 UPPER only .. +1 LOWER only
    float brilliance = 0.0f, resonance = 0.0f;
    float keyBrillianceLow = 0, keyBrillianceHigh = 0, keyLevelLowDb = 0, keyLevelHighDb = 0;
    SustainMode sustainMode = SustainMode::independent;
    float portamento = 0.0f;                                     // seconds for five octaves
    PortamentoType portamentoType = PortamentoType::portamento;
    float velocityBend = 0.0f;                                   // semitones below the note at full velocity
    ModDestination ribbonDestination = ModDestination::none;     // none = pitch
    float ribbonRange = 2.0f;                                    // semitones; /24 when it is not pitch
    RibbonMode ribbonMode = RibbonMode::absolute;
    ModDestination wheelDestination = ModDestination::lfoDepth;
    float wheelAmount = 1.0f;
    bool mpe = false;
    float mpeRange = 48.0f;
    RingParams ring;
    EffectParams effects;                                        // smoothed inside the effects
};

struct EngineParams { LayerParams layer[kNumLayers]; GlobalParams global; };

struct HostTransport { double bpm = 120.0, songPosition = 0.0; bool playing = false; };

/** Moves every continuous value of `now` towards `target`; copies switches and choices at once.
    Cutoffs move on a logarithmic scale. */
void smoothParams (EngineParams& now, const EngineParams& target, float coefficient) noexcept;
} // namespace noise80::dsp
