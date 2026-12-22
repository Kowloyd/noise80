#pragma once
#include "../Parameters/ParameterDefinitions.h"

namespace noise80
{
/** A complete sound. values holds one real-unit value per entry of parameterDefinitions(). */
struct Preset
{
    std::string name, category;
    std::vector<float> values;
};

/** Master volume, tuning and MPE belong to the player's setup, not to a sound: presets never touch them. */
bool isPresetParameter (int index);

/** All parameters at their defaults. */
std::vector<float> defaultValues();

/** Categories of the factory bank, in display order. User presets may also use their own names. */
const std::vector<std::string>& presetCategories();
} // namespace noise80
