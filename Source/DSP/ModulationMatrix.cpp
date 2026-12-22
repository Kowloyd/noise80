#include "ModulationMatrix.h"

namespace noise80::dsp
{
bool ModulationMatrix::isBipolar (ModSource s) noexcept
{
    return s == ModSource::lfo || s == ModSource::lpEnvelope || s == ModSource::hpEnvelope
        || s == ModSource::keyTracking || s == ModSource::ribbon;
}

float ModulationMatrix::range (ModDestination d) noexcept
{
    switch (d)
    {
        case ModDestination::lpCutoff:
        case ModDestination::hpCutoff:     return 5.0f;    // octaves
        case ModDestination::color:
        case ModDestination::pan:
        case ModDestination::layerBalance: return 2.0f;    // parameter spans -1..1
        default: break;
    }
    return 1.0f;
}

void ModulationMatrix::evaluate (const std::array<Slot, kSlots>& slots, const Sources& in, Destinations& out) noexcept
{
    out.fill (0.0f);
    for (const auto& s : slots)
    {
        if (s.source == ModSource::none || s.destination == ModDestination::none || s.amount == 0.0f) continue;
        float v = in[(size_t) s.source];
        const bool natural = isBipolar (s.source);
        if (natural && ! s.bipolar) v = 0.5f * (v + 1.0f);
        if (! natural && s.bipolar) v = 2.0f * v - 1.0f;
        out[(size_t) s.destination] += v * s.amount;
    }
    for (auto& v : out) v = std::clamp (v, -1.0f, 1.0f);
}

float ModulationMatrix::apply (float base, const Destinations& d, ModDestination dest, float lo, float hi) noexcept
{
    return std::clamp (base + d[(size_t) dest] * range (dest), lo, hi);
}
} // namespace noise80::dsp
