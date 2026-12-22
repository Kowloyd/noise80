#pragma once
#include "Preset.h"

namespace noise80
{
/** The 100 factory presets, built once from FactoryBank.inc. */
const std::vector<Preset>& factoryPresets();

/** Reads the notation described at the top of FactoryBank.inc. Every problem adds a line to errors. */
std::vector<Preset> parsePresetText (const std::string& category, const std::string& text, std::vector<std::string>& errors);

/** Problems found in the built-in bank. Empty in a correct build; checked by the tests. */
const std::vector<std::string>& factoryPresetErrors();
} // namespace noise80
