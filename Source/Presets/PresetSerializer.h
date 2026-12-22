#pragma once
#include "Preset.h"
#include <juce_core/juce_core.h>

namespace noise80
{
/** Presets as JSON text. Values are stored by parameter ID in real units, choices by name, so files
    stay readable and survive changes in later versions. */
struct PresetSerializer
{
    static constexpr int kVersion = 1;
    static juce::String presetToText (const Preset&);
    static juce::String bankToText (const juce::String& bankName, const std::vector<Preset>&);

    /** Accepts a single preset or a bank. Missing parameters get their default, unknown ones are ignored.
        On failure the list is empty and error says why, in words for the user. */
    static std::vector<Preset> fromText (const juce::String& text, juce::String& error);
};
} // namespace noise80
