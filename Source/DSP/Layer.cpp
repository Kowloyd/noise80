#include "Layer.h"
#include "Simd.h"

namespace noise80::dsp
{
void Layer::prepare (double sampleRate) noexcept
{
    osc.prepare (sampleRate);
    filter.prepare (sampleRate);
    amp.prepare (sampleRate);
    lpEnv.prepare (sampleRate);
    hpEnv.prepare (sampleRate);
    lfo.prepare (sampleRate);
}

void Layer::noteOn (const LayerParams& p, uint64_t seed, bool fresh) noexcept
{
    if (fresh || ! amp.isActive())
    {
        amp.reset();
        osc.noteOn (seed);
        filter.reset();
        lfo.noteOn (seed);
        lfoDepthMod = 0.0f;
        fresh = true;
    }
    amp.noteOn();
    lpEnv.noteOn (p.lpEnv, fresh);
    hpEnv.noteOn (p.hpEnv, fresh);
}

void Layer::noteOff() noexcept { amp.noteOff(); lpEnv.noteOff(); hpEnv.noteOff(); }

StereoGain Layer::process (const LayerParams& p, const GlobalParams& g, const Performance& perf, const HostTransport& host,
                           int index, float* left, float* right, int n) noexcept
{
    using D = ModDestination;
    const float lpe = lpEnv.advance (p.lpEnv, n);
    const float hpe = p.linkEnvelopes ? lpe : hpEnv.advance (p.hpEnv, n);

    LFO::Params lp = p.lfo;
    lp.depth = 1.0f;
    if (host.playing) lfo.setSongPosition (host.songPosition, lp);
    // Depth uses last block's modulation, because the LFO itself may be one of the sources that sets it.
    const float lfoValue = lfo.advance (lp, host.bpm, n) * clamp01 (p.lfo.depth + lfoDepthMod);

    ModulationMatrix::Sources s {};
    s[(size_t) ModSource::lfo] = lfoValue;
    s[(size_t) ModSource::lpEnvelope] = lpe;
    s[(size_t) ModSource::hpEnvelope] = hpe;
    s[(size_t) ModSource::ampEnvelope] = amp.getValue();
    s[(size_t) ModSource::velocity] = perf.velocity;
    s[(size_t) ModSource::aftertouch] = perf.pressure;
    s[(size_t) ModSource::modWheel] = perf.wheel;
    s[(size_t) ModSource::keyTracking] = std::clamp ((perf.keyPitch - 60.0f) / 60.0f, -1.0f, 1.0f);
    s[(size_t) ModSource::ribbon] = perf.ribbon;
    ModulationMatrix::Destinations d {};
    ModulationMatrix::evaluate (p.matrix, s, d);

    // Fixed performance routes on top of the matrix.
    const auto add = [&d] (D dest, float v) { if (dest != D::none) d[(size_t) dest] += v; };
    add (g.wheelDestination, g.wheelAmount * perf.wheel);
    add (g.ribbonDestination, perf.ribbon * g.ribbonRange / 24.0f);
    add (D::color, p.aftertouch.color * perf.pressure + p.envToColor * lpe);
    add (D::intensity, p.aftertouch.intensity * perf.pressure);
    add (D::lpCutoff, p.aftertouch.cutoff * perf.pressure + 0.4f * perf.timbre);
    add (D::resonance, p.aftertouch.resonance * perf.pressure + p.envToResonance * lpe);
    add (D::harmonicContent, p.aftertouch.harmonics * perf.pressure);
    add (D::lfoDepth, p.aftertouch.modulation * perf.pressure);
    for (auto& v : d) v = std::clamp (v, -1.0f, 1.0f);
    lfoDepthMod = d[(size_t) D::lfoDepth];

    const auto mod = [&d] (float base, D dest, float lo, float hi) { return ModulationMatrix::apply (base, d, dest, lo, hi); };
    NoiseOscillator::Params o = p.osc;
    o.color = mod (o.color, D::color, -1.0f, 1.0f);
    o.density = mod (o.density, D::density, 0.0f, 1.0f);
    o.intensity = mod (o.intensity, D::intensity, 0.0f, 1.0f);
    o.resonance = mod (o.resonance, D::resonance, 0.0f, 1.0f);
    o.harmonicContent = mod (o.harmonicContent, D::harmonicContent, 0.0f, 1.0f);
    o.width = mod (o.width, D::stereoWidth, 0.0f, 1.0f);
    o.instability = mod (o.instability, D::instability, 0.0f, 1.0f);
    // Only the key itself goes through KEY TRACKING. Feet, detune and bends always move the resonances.
    o.tuningSemitones += feetToSemitones (p.feet) + p.detuneCents * 0.01f + perf.bend;
    const auto drive = osc.process (o, 440.0f * fastExp2 ((perf.keyPitch - 69.0f) / 12.0f), left, right, n);

    const float bright = 3.0f * g.brilliance
                       + 3.0f * LayerMixer::keyboardCurve (perf.keyPitch, g.keyBrillianceLow, g.keyBrillianceHigh);
    ResonantFilter::Params f;
    f.routing = p.routing;
    f.saturation = p.saturation;
    f.driveGain = drive.gain;
    f.driveAsymmetry = drive.asymmetry;
    f.lpHz = ResonantFilter::cutoffFor (p.lp.hz, bright + 6.0f * p.lp.envelope * lpe + 4.0f * p.velocityToBrightness * perf.velocity
                                        + 5.0f * d[(size_t) D::lpCutoff], perf.keyPitch, p.lp.keyTracking);
    f.hpHz = ResonantFilter::cutoffFor (p.hp.hz, bright * (p.hp.hz > 21.0f ? 1.0f : 0.0f) + 6.0f * p.hp.envelope * hpe
                                        + 5.0f * d[(size_t) D::hpCutoff], perf.keyPitch, p.hp.hz > 21.0f ? p.hp.keyTracking : 0.0f);
    f.lpResonance = clamp01 (mod (p.lp.resonance, D::lpResonance, 0.0f, 1.0f) + g.resonance);
    f.hpResonance = clamp01 (mod (p.hp.resonance, D::hpResonance, 0.0f, 1.0f) + (p.hp.hz > 21.0f ? g.resonance : 0.0f));
    filter.process (f, left, right, n);

    float env[kControlBlock];
    amp.process (p.amp, env, n);
    for (int i = 0; i < n; ++i) { left[i] *= env[i]; right[i] *= env[i]; }

    velocityGain = lerp (1.0f, perf.velocity * perf.velocity, clamp01 (p.velocityToAmp));
    StereoGain out = LayerMixer::gain (p.volumeDb, p.pan + 2.0f * d[(size_t) D::pan], g.balance + 2.0f * d[(size_t) D::layerBalance], index);
    const float level = velocityGain * perf.expression * dbToGain (LayerMixer::keyboardCurve (perf.keyPitch, g.keyLevelLowDb, g.keyLevelHighDb));
    out.left *= level;
    out.right *= level;
    return out;
}
} // namespace noise80::dsp
