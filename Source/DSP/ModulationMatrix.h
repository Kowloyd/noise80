#pragma once
#include "DspCommon.h"
#include <array>

namespace noise80::dsp
{
enum class ModSource { none, lfo, lpEnvelope, hpEnvelope, ampEnvelope, velocity, aftertouch, modWheel, keyTracking, ribbon };
inline constexpr int kNumModSources = 10;
enum class ModDestination { none, color, density, intensity, resonance, lpCutoff, hpCutoff, lpResonance, hpResonance,
                            harmonicContent, stereoWidth, pan, instability, layerBalance, lfoDepth };
inline constexpr int kNumModDestinations = 15;

/** Eight slots per layer. Order and values of the enums are part of the preset format: append only. */
class ModulationMatrix
{
public:
    static constexpr int kSlots = 8;
    struct Slot
    {
        ModSource source = ModSource::none;
        ModDestination destination = ModDestination::none;
        float amount = 0.0f;        // -1..1
        bool bipolar = false;
    };
    using Sources = std::array<float, kNumModSources>;
    using Destinations = std::array<float, kNumModDestinations>;

    /** Sum of source * amount per destination, clamped to -1..1. */
    static void evaluate (const std::array<Slot, kSlots>&, const Sources&, Destinations&) noexcept;
    /** True for sources that naturally run -1..1. */
    static bool isBipolar (ModSource) noexcept;
    /** Full-scale effect of a destination, in the unit of its parameter (octaves for cutoffs). */
    static float range (ModDestination) noexcept;
    /** Applies a destination to a base value and keeps the result inside [lo, hi]. */
    static float apply (float base, const Destinations&, ModDestination, float lo, float hi) noexcept;
};
} // namespace noise80::dsp
