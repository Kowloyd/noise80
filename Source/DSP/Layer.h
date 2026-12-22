#pragma once
#include "EngineParams.h"
#include "LayerMixer.h"

namespace noise80::dsp
{
/** What the player is doing to one note right now. */
struct Performance
{
    float keyPitch = 60.0f;         // played note including glide: used for tracking
    float bend = 0.0f;              // tuning, ribbon, MPE and velocity bend in semitones
    float velocity = 0.8f, pressure = 0.0f, timbre = 0.0f, wheel = 0.0f, ribbon = 0.0f, expression = 1.0f;
};

/** One layer of one voice: Noise Oscillator, filters, envelopes, LFO and its modulation matrix. */
class Layer
{
public:
    void prepare (double sampleRate) noexcept;
    /** fresh: starts from silence with a new random state. Otherwise only the envelopes are retriggered. */
    void noteOn (const LayerParams&, uint64_t seed, bool fresh) noexcept;
    void noteOff() noexcept;
    void kill() noexcept { amp.reset(); lpEnv.reset(); hpEnv.reset(); }
    bool isActive() const noexcept { return amp.isActive(); }
    float getLevel() const noexcept { return amp.getValue() * velocityGain; }

    /** Writes the layer signal before volume and pan, and returns the gains to apply to it. */
    StereoGain process (const LayerParams&, const GlobalParams&, const Performance&, const HostTransport&,
                        int layerIndex, float* left, float* right, int numSamples) noexcept;

private:
    NoiseOscillator osc;
    ResonantFilter filter;
    AmplitudeEnvelope amp;
    FilterEnvelope lpEnv, hpEnv;
    LFO lfo;
    float lfoDepthMod = 0.0f, velocityGain = 1.0f;
};
} // namespace noise80::dsp
