#pragma once
#include "VoiceManager.h"

namespace noise80::dsp
{
/** Short MIDI message at a sample offset inside the current host buffer. */
struct MidiEvent
{
    int offset = 0;
    uint8_t status = 0, data1 = 0, data2 = 0;
};

/** The complete instrument.

    The engine always runs near 44.1/48 kHz (with 2x oversampling in its nonlinear stages) and the final stereo
    bus is upsampled for higher host rates. It renders fixed 32-sample blocks behind a delay of the same length:
    every event is known in advance, so timing is exact and the result does not depend on the host buffer size. */
class Engine
{
public:
    static constexpr int kMaxRatio = 8, kQueue = 2048;

    /** The only call that allocates memory. */
    void prepare (double hostSampleRate, uint64_t instanceSeed = 80);
    void reset() noexcept;
    /** Adds nothing: overwrites left/right. Any numSamples >= 0. Events must be sorted by offset. */
    void process (const EngineParams&, const HostTransport&, const MidiEvent*, int numEvents, float* left, float* right, int numSamples) noexcept;

    int getLatencySamples() const noexcept { return kControlBlock * ratio; }
    double getInternalRate() const noexcept { return coreRate; }
    const VoiceManager& getVoices() const noexcept { return manager; }
    float getLimiterGain() const noexcept { return limiter.getGain(); }
    /** Peak of one layer in the last rendered block, for the display. */
    float getLayerLevel (int layer) const noexcept { return layerLevel[layer]; }

private:
    struct Queued { uint64_t time; uint8_t status, data1, data2; };
    struct Channel { float bend = 0, pressure = 0, timbre = 0; };
    void renderBlock (const EngineParams& target) noexcept;
    void handle (const Queued&) noexcept;
    void renderSegment (float* left, float* right, int numSamples) noexcept;
    void setRibbon (float value) noexcept;
    void resetControllers() noexcept;

    VoiceManager manager;
    RingModulator splitRing;
    AmplitudeEnvelope splitRingEnv;
    Effects effects;
    OutputLimiter limiter;
    Oversampler2x up[3];
    EngineParams params;
    HostTransport transport;
    double hostRate = 48000.0, coreRate = 48000.0;
    int ratio = 1;
    bool snap = true, lastMpe = false;
    VoiceMode lastMode = VoiceMode::poly;
    float smoothing = 0.05f, masterGain = 1.0f, layerLevel[kNumLayers] {};

    Channel channels[16];
    float ribbonRaw = 0, ribbonOrigin = 0, ribbonValue = 0, wheelValue = 0, expressionValue = 1;
    bool ribbonTouched = false;
    SharedControls shared;

    Queued queue[kQueue];
    int queueHead = 0, queueSize = 0;
    uint64_t hostTime = 0, coreTime = 0;
    float fifo[2][kControlBlock * kMaxRatio] {};
    int fifoPos = 0;
};
} // namespace noise80::dsp
