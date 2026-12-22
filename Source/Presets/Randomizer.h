#pragma once
#include "Preset.h"
#include <cstdint>

namespace noise80
{
/** Makes new sounds inside musical limits. Works on plain values, so it can be tested without a plugin. */
struct RandomOptions
{
    bool upper = true, lower = true;
    bool noise = true, filter = true, envelopes = true, modulation = true;
    bool effects = false;                   // chorus, delay, reverb, saturation and ring modulation
    float amount = 1.0f;                    // 0 keeps the sound, 1 leaves nothing of it
    uint64_t seed = 1;
};

/** Returns new values. Locked parameters, technical settings and sections that are off stay as they are.
    locked: one flag per parameter, or empty. */
std::vector<float> randomise (const std::vector<float>& current, const RandomOptions&, const std::vector<bool>& locked);
} // namespace noise80
