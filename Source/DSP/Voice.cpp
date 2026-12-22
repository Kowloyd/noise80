#include "Voice.h"

namespace noise80::dsp
{
void Voice::prepare (double sampleRate) noexcept
{
    fs = sampleRate;
    for (auto& l : layer) l.prepare (fs);
    ring.prepare (fs);
    ringEnv.prepare (fs);
    reset();
}

void Voice::reset() noexcept
{
    state = State::free;
    for (auto& l : layer) l.kill();
    layers = 0;
    polyPressure = pressure = 0.0f;
}

void Voice::start (const EngineParams& p, int newNote, int newChannel, float vel, unsigned mask, float glideFrom, uint64_t seed, uint64_t newOrder) noexcept
{
    state = State::held;
    note = newNote; channel = newChannel; velocity = vel; layers = mask; order = newOrder;
    pitch = p.global.portamento > 0.0f ? glideFrom : (float) note;
    polyPressure = pressure = 0.0f;
    swoop = -p.global.velocityBend * vel;
    fade = 1.0f; fadeStep = 0.0f;
    gainValid = controlsValid = false;
    for (int i = 0; i < kNumLayers; ++i)
    {
        layer[i].kill();
        layerGone[i] = false;
        if ((mask >> i) & 1u) layer[i].noteOn (p.layer[i], mixSeed (seed * 2u + (uint64_t) i), true);
    }
    ring.reset();
    ring.startAt (p.global.ring.on ? p.global.ring.mix : 0.0f);
    ringEnv.reset();
    ringEnv.noteOn();
}

void Voice::retrigger (const EngineParams& p, float vel, uint64_t newOrder) noexcept
{
    state = State::held;
    velocity = vel;
    order = newOrder;
    polyPressure = 0.0f;
    swoop = -p.global.velocityBend * vel;
    for (int i = 0; i < kNumLayers; ++i)
        if (((layers >> i) & 1u) && ! layerGone[i]) layer[i].noteOn (p.layer[i], mixSeed (newOrder * 2u + (uint64_t) i), false);
    ringEnv.noteOn();
}

void Voice::moveTo (int newNote, int newChannel, float vel, bool useVelocity) noexcept
{
    note = newNote;
    channel = newChannel;
    if (useVelocity) velocity = vel;
}

void Voice::release() noexcept
{
    if (! isDown()) return;
    state = State::released;
    for (auto& l : layer) l.noteOff();
}

void Voice::fadeOut (float seconds) noexcept
{
    if (state == State::free) return;
    state = State::fading;
    const float step = 1.0f / (float) (seconds * fs);
    fadeStep = std::max (fadeStep, step);
}

float Voice::getLevel() const noexcept
{
    float level = 0.0f;
    for (const auto& l : layer) if (l.isActive()) level = std::max (level, l.getLevel());
    return level * fade;
}

void Voice::render (const EngineParams& p, const SharedControls& shared, const HostTransport& host, float channelPressure,
                    float channelBend, float channelTimbre, LayerBuses& out, int n) noexcept
{
    const GlobalParams& g = p.global;
    const float dt = (float) n / (float) fs;

    // Glide at constant speed: PORTAMENTO is the time for five octaves, as on the CS-80.
    const float target = (float) note;
    if (g.portamento <= 0.0f) pitch = target;
    else if (pitch != target)
    {
        const float step = 60.0f * dt / g.portamento;
        pitch = std::abs (target - pitch) <= step ? target : pitch + (target > pitch ? step : -step);
    }
    swoop *= std::exp (-dt / 0.045f);

    // Bends stop following the player once the note is released, so a reused MPE channel cannot move an old tail.
    // The ribbon does the same in SUSTAIN I and keeps working in SUSTAIN II.
    const float k = 1.0f - std::exp (-dt / 0.004f);
    const float ribbonNow = shared.ribbon;
    const float pressureNow = std::max (polyPressure, channelPressure);
    if (! controlsValid) { bend = channelBend; ribbon = ribbonNow; timbre = channelTimbre; pressure = pressureNow; controlsValid = true; }
    if (isDown())
    {
        bend += (channelBend - bend) * k;
        timbre += (channelTimbre - timbre) * k;
        pressure += (pressureNow - pressure) * k;
    }
    if (isDown() || g.sustainMode == SustainMode::lastChord) ribbon += (ribbonNow - ribbon) * k;

    Performance perf;
    const float glided = g.portamentoType == PortamentoType::glissando ? std::round (pitch) : pitch;
    perf.bend = g.tuneCents * 0.01f + bend + swoop + (g.ribbonDestination == ModDestination::none ? ribbon * g.ribbonRange : 0.0f);
    perf.velocity = velocity;
    perf.pressure = pressure;
    perf.timbre = timbre;
    perf.wheel = shared.wheel;
    perf.ribbon = ribbon;
    perf.expression = shared.expression;

    float sig[kNumLayers][2][kControlBlock];
    StereoGain next[kNumLayers];
    bool active[kNumLayers];
    for (int i = 0; i < kNumLayers; ++i)
    {
        active[i] = ((layers >> i) & 1u) && ! layerGone[i] && layer[i].isActive();
        perf.keyPitch = p.layer[i].portamento ? glided : target;
        if (active[i]) next[i] = layer[i].process (p.layer[i], g, perf, host, i, sig[i][0], sig[i][1], n);
        if (! p.layer[i].on)
        {
            // A layer that is switched off fades for one block and then costs nothing. It returns with the next note.
            next[i] = {};
            if (active[i]) { layer[i].kill(); layerGone[i] = true; }
        }
        if (! gainValid) gain[i] = next[i];
    }

    const float inv = 1.0f / (float) n;
    const bool pair = active[upper] && active[lower];
    const float ringMod = ringEnv.advance ({ g.ring.attack, g.ring.decay, 0.0f, 0.1f }, n);
    float ringSig[2][kControlBlock];
    const bool useRing = pair && g.playMode == PlayMode::layer && ring.isNeeded (g.ring.on);
    if (useRing)
        ring.process (sig[0][0], sig[0][1], sig[1][0], sig[1][1], ringSig[0], ringSig[1],
                      g.ring.amount + g.ring.envelope * ringMod, g.ring.on ? g.ring.mix : 0.0f, n);

    const StereoGain ringNext { 0.5f * (next[0].left + next[1].left), 0.5f * (next[0].right + next[1].right) };
    if (! gainValid) ringGain = ringNext;
    gainValid = true;

    for (int i = 0; i < n; ++i)
    {
        const float t = (float) (i + 1) * inv, fd = std::max (0.0f, fade - fadeStep * (float) i);
        for (int l = 0; l < kNumLayers; ++l)
            if (active[l])
            {
                out.data[l][0][i] += sig[l][0][i] * lerp (gain[l].left, next[l].left, t) * fd;
                out.data[l][1][i] += sig[l][1][i] * lerp (gain[l].right, next[l].right, t) * fd;
            }
        if (useRing)
        {
            out.data[0][0][i] += ringSig[0][i] * lerp (ringGain.left, ringNext.left, t) * fd;
            out.data[0][1][i] += ringSig[1][i] * lerp (ringGain.right, ringNext.right, t) * fd;
        }
    }
    for (int l = 0; l < kNumLayers; ++l) gain[l] = next[l];
    ringGain = ringNext;
    fade -= fadeStep * (float) n;

    bool any = false;
    for (int i = 0; i < kNumLayers; ++i) any = any || layer[i].isActive();
    if (! any || fade <= 0.0f) reset();
}
} // namespace noise80::dsp
