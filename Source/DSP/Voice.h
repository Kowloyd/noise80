#pragma once
#include "Layer.h"
#include "RingModulator.h"

namespace noise80::dsp
{
/** Two layer buses, left and right. */
struct LayerBuses { float data[kNumLayers][2][kControlBlock]; };

/** Controllers shared by all notes, already smoothed. */
struct SharedControls { float ribbon = 0, wheel = 0, expression = 1; };

/** One played note: glide, bends, pressure, its UPPER and LOWER layers and their ring modulation. */
class Voice
{
public:
    enum class State { free, held, pedal, released, fading };

    void prepare (double sampleRate) noexcept;
    void reset() noexcept;

    void start (const EngineParams&, int note, int channel, float velocity, unsigned layerMask, float glideFrom, uint64_t seed, uint64_t order) noexcept;
    /** Same voice, same note: envelopes continue from their current level. */
    void retrigger (const EngineParams&, float velocity, uint64_t order) noexcept;
    /** Mono and legato: move to another note. */
    void moveTo (int note, int channel, float velocity, bool useVelocity) noexcept;
    void release() noexcept;
    void holdWithPedal() noexcept { if (state == State::held) state = State::pedal; }
    void fadeOut (float seconds) noexcept;

    /** Adds this note to the buses. */
    void render (const EngineParams&, const SharedControls&, const HostTransport&, float channelPressure, float channelBend,
                 float channelTimbre, LayerBuses&, int numSamples) noexcept;

    State state = State::free;
    int note = 0, channel = 0;
    unsigned layers = 0;            // bit 0 UPPER, bit 1 LOWER
    uint64_t order = 0;
    float polyPressure = 0.0f;

    bool isSounding() const noexcept { return state != State::free; }
    bool countsAsNote() const noexcept { return state != State::free && state != State::fading; }
    bool isDown() const noexcept { return state == State::held || state == State::pedal; }
    float getLevel() const noexcept;
    float getPitch() const noexcept { return pitch; }
    float getPressure() const noexcept { return pressure; }

private:
    double fs = 48000.0;
    Layer layer[kNumLayers];
    StereoGain gain[kNumLayers], ringGain;
    bool gainValid = false, layerGone[kNumLayers] {};
    RingModulator ring;
    AmplitudeEnvelope ringEnv;
    float velocity = 0.8f, pitch = 60.0f, pressure = 0.0f, bend = 0.0f, ribbon = 0.0f, timbre = 0.0f, swoop = 0.0f;
    bool controlsValid = false;
    float fade = 1.0f, fadeStep = 0.0f;
};
} // namespace noise80::dsp
