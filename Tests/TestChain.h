#pragma once
// One layer of one voice wired from the phase 2 modules. The real Voice class arrives in phase 3.
#include "AmplitudeEnvelope.h"
#include "FilterEnvelope.h"
#include "LFO.h"
#include "ModulationMatrix.h"
#include "NoiseSculpting.h"
#include "ResonantFilter.h"
#include <vector>

struct Patch
{
    noise80::dsp::NoiseOscillator::Params osc;
    noise80::dsp::ResonantFilter::Params filter;
    noise80::dsp::AmplitudeEnvelope::Params amp;
    noise80::dsp::FilterEnvelope::Params filterEnv;
    noise80::dsp::LFO::Params lfo;
    std::array<noise80::dsp::ModulationMatrix::Slot, 8> slots {};
    float lpEnvOctaves = 0, lpKey = 0;
};

struct Chain
{
    noise80::dsp::NoiseOscillator osc;
    noise80::dsp::ResonantFilter filter;
    noise80::dsp::AmplitudeEnvelope amp;
    noise80::dsp::FilterEnvelope fenv;
    noise80::dsp::LFO lfo;
    float note = 60, velocity = 0.8f;

    void start (double fs, float n, uint64_t seed, const Patch& p)
    {
        note = n;
        osc.prepare (fs); filter.prepare (fs); amp.prepare (fs); fenv.prepare (fs); lfo.prepare (fs);
        osc.noteOn (seed); lfo.noteOn (seed); fenv.noteOn (p.filterEnv, true); amp.noteOn();
    }
    void release() { amp.noteOff(); fenv.noteOff(); }

    void process (const Patch& p, float* l, float* r, int n)
    {
        using namespace noise80::dsp;
        const float lv = lfo.advance (p.lfo, 120.0, n), fe = fenv.advance (p.filterEnv, n);
        ModulationMatrix::Sources s {};
        s[(size_t) ModSource::lfo] = lv; s[(size_t) ModSource::lpEnvelope] = fe;
        s[(size_t) ModSource::ampEnvelope] = amp.getValue(); s[(size_t) ModSource::velocity] = velocity;
        s[(size_t) ModSource::keyTracking] = std::clamp ((note - 60.0f) / 60.0f, -1.0f, 1.0f);
        ModulationMatrix::Destinations d {};
        ModulationMatrix::evaluate (p.slots, s, d);
        auto o = p.osc;
        o.color = ModulationMatrix::apply (o.color, d, ModDestination::color, -1, 1);
        o.density = ModulationMatrix::apply (o.density, d, ModDestination::density, 0, 1);
        o.intensity = ModulationMatrix::apply (o.intensity, d, ModDestination::intensity, 0, 1);
        o.resonance = ModulationMatrix::apply (o.resonance, d, ModDestination::resonance, 0, 1);
        o.harmonicContent = ModulationMatrix::apply (o.harmonicContent, d, ModDestination::harmonicContent, 0, 1);
        o.width = ModulationMatrix::apply (o.width, d, ModDestination::stereoWidth, 0, 1);
        o.instability = ModulationMatrix::apply (o.instability, d, ModDestination::instability, 0, 1);
        const auto drive = osc.process (o, midiToHz (note), l, r, n);
        auto f = p.filter;
        f.driveGain = drive.gain; f.driveAsymmetry = drive.asymmetry;
        const float lpOct = d[(size_t) ModDestination::lpCutoff] * ModulationMatrix::range (ModDestination::lpCutoff);
        f.lpHz = ResonantFilter::cutoffFor (f.lpHz, lpOct + fe * p.lpEnvOctaves, note, p.lpKey);
        filter.process (f, l, r, n);
        float g[kControlBlock];
        amp.process (p.amp, g, n);
        for (int i = 0; i < n; ++i) { l[i] *= g[i]; r[i] *= g[i]; }
    }
};
