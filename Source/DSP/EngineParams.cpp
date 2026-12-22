#include "EngineParams.h"
#include "Simd.h"

namespace noise80::dsp
{
namespace
{
struct Mover
{
    float k;
    void operator() (float& a, float b) const noexcept { a = std::abs (b - a) < 1.0e-5f ? b : a + (b - a) * k; }
    void log (float& a, float b) const noexcept
    {
        const float r = b / a;
        a = std::abs (r - 1.0f) < 1.0e-4f ? b : a * fastExp2 (k * fastLog2 (r));
    }
};
}

void smoothParams (EngineParams& now, const EngineParams& target, float coefficient) noexcept
{
    const Mover m { coefficient };
    for (int i = 0; i < kNumLayers; ++i)
    {
        // Take the target, then put the moving values back on the way to it. Anything not listed switches at once.
        LayerParams next = target.layer[i];
        const LayerParams& t = target.layer[i];
        LayerParams& c = now.layer[i];
        const auto go = [&m] (float& out, float current, float goal) { m (current, goal); out = current; };
        go (next.volumeDb, c.volumeDb, t.volumeDb);   go (next.pan, c.pan, t.pan);   go (next.detuneCents, c.detuneCents, t.detuneCents);
        go (next.osc.color, c.osc.color, t.osc.color);                       go (next.osc.density, c.osc.density, t.osc.density);
        go (next.osc.character, c.osc.character, t.osc.character);           go (next.osc.resonance, c.osc.resonance, t.osc.resonance);
        go (next.osc.tuningSemitones, c.osc.tuningSemitones, t.osc.tuningSemitones);
        go (next.osc.keyTracking, c.osc.keyTracking, t.osc.keyTracking);     go (next.osc.width, c.osc.width, t.osc.width);
        go (next.osc.intensity, c.osc.intensity, t.osc.intensity);           go (next.osc.instability, c.osc.instability, t.osc.instability);
        go (next.osc.drift, c.osc.drift, t.osc.drift);                       go (next.osc.harmonicContent, c.osc.harmonicContent, t.osc.harmonicContent);
        go (next.osc.harmonicBalance, c.osc.harmonicBalance, t.osc.harmonicBalance);
        go (next.osc.stability, c.osc.stability, t.osc.stability);           go (next.osc.inharmonicity, c.osc.inharmonicity, t.osc.inharmonicity);
        for (auto f : { &LayerParams::hp, &LayerParams::lp })
        {
            next.*f = c.*f;
            m.log ((next.*f).hz, (t.*f).hz);
            m ((next.*f).resonance, (t.*f).resonance);
            m ((next.*f).keyTracking, (t.*f).keyTracking);
            m ((next.*f).envelope, (t.*f).envelope);
        }
        go (next.saturation, c.saturation, t.saturation);
        go (next.envToColor, c.envToColor, t.envToColor);                    go (next.envToResonance, c.envToResonance, t.envToResonance);
        go (next.lfo.depth, c.lfo.depth, t.lfo.depth);
        for (size_t s = 0; s < next.matrix.size(); ++s)
            if (c.matrix[s].source == t.matrix[s].source && c.matrix[s].destination == t.matrix[s].destination)
                go (next.matrix[s].amount, c.matrix[s].amount, t.matrix[s].amount);
        c = next;
    }
    GlobalParams next = target.global;
    const GlobalParams& t = target.global;
    GlobalParams& c = now.global;
    for (auto f : { &GlobalParams::volumeDb, &GlobalParams::tuneCents, &GlobalParams::balance, &GlobalParams::brilliance, &GlobalParams::resonance,
                    &GlobalParams::keyBrillianceLow, &GlobalParams::keyBrillianceHigh, &GlobalParams::keyLevelLowDb, &GlobalParams::keyLevelHighDb,
                    &GlobalParams::wheelAmount })
    {
        next.*f = c.*f;
        m (next.*f, t.*f);
    }
    next.ring.amount = c.ring.amount;  m (next.ring.amount, t.ring.amount);
    next.ring.mix = c.ring.mix;        m (next.ring.mix, t.ring.mix);
    c = next;
}
} // namespace noise80::dsp
