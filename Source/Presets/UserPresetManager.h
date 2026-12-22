#pragma once
#include "PresetSerializer.h"

namespace noise80
{
/** User presets: one file each in a single folder. All functions run on the message thread. */
class UserPresetManager
{
public:
    static constexpr const char* kPresetExtension = ".n80preset";
    static constexpr const char* kBankExtension = ".n80bank";
    static juce::File defaultFolder();

    explicit UserPresetManager (const juce::File& folder = defaultFolder());

    void refresh();
    const std::vector<Preset>& getPresets() const noexcept { return presets; }
    int find (const juce::String& name) const;              // ignores upper/lower case; -1 if missing
    const juce::File& getFolder() const noexcept { return folder; }

    /** Every change writes to disk first and returns a message for the user if that fails. */
    juce::Result save (Preset, bool replaceExisting);
    juce::Result rename (int index, const juce::String& newName);
    juce::Result setCategory (int index, const juce::String& category);
    /** Moves the file to the system's recycle bin. */
    juce::Result remove (int index);

    juce::Result exportPreset (const Preset&, const juce::File& target) const;
    juce::Result exportBank (const juce::File& target) const;
    /** Adds the presets of a preset or bank file. A name that is already taken gets a number. */
    juce::Result importFile (const juce::File& source, int& numAdded);

private:
    juce::File fileFor (const juce::String& name) const;
    juce::String freeName (const juce::String& wanted) const;
    juce::Result write (const Preset&, const juce::File&) const;
    juce::File folder;
    std::vector<Preset> presets;
    std::vector<juce::File> files;                          // same order as presets
};
} // namespace noise80
