#pragma once
#include "../Parameters/ParameterState.h"
#include "FactoryPresets.h"
#include "Randomizer.h"
#include "UserPresetManager.h"
#include <juce_events/juce_events.h>

namespace noise80
{
/** What the interface talks to: both banks, the current sound, browsing, Random and Lock.
    Sends a change message when the list, the name or a lock changes. Message thread only,
    except for the session functions, which hosts may call from another thread. */
class PresetManager : public juce::ChangeBroadcaster
{
public:
    enum class Bank { factory, user };
    struct Entry { Bank bank; int index; };                 // index inside that bank

    explicit PresetManager (ParameterState&, const juce::File& userFolder = UserPresetManager::defaultFolder());

    // ---- Browsing ----
    const Preset* get (Entry) const;
    /** Presets of a bank that match a category (empty = all) and every word of the search text. */
    std::vector<Entry> list (Bank, const juce::String& category = {}, const juce::String& search = {}) const;
    std::vector<juce::String> categories (Bank) const;
    void load (Entry);
    /** Steps through the bank of the current preset, wrapping at the ends. direction is -1 or 1. */
    void step (int direction);

    juce::String getCurrentName() const;
    juce::String getCurrentCategory() const;
    Bank getCurrentBank() const;
    /** Entry of the current preset; index -1 when it no longer exists. */
    Entry getCurrentEntry() const;
    bool isModified() const;

    // ---- User bank ----
    juce::Result saveAs (const juce::String& name, const juce::String& category, bool replaceExisting);
    juce::Result renameUser (int index, const juce::String& name);
    juce::Result removeUser (int index);
    juce::Result setUserCategory (int index, const juce::String& category);
    juce::Result exportCurrent (const juce::File&) const;
    juce::Result importFile (const juce::File&, int& numAdded);
    UserPresetManager& getUser() noexcept { return user; }

    // ---- Random and Lock ----
    RandomOptions randomOptions;                            // seed is replaced on every press
    void randomiseNow();
    void setLocked (int parameterIndex, bool);
    bool isLocked (int parameterIndex) const;
    /** Locks or unlocks a whole section of one group ("Upper", "Lower" or "Global"). */
    void setSectionLocked (const std::string& group, ParameterSection, bool);
    bool isSectionLocked (const std::string& group, ParameterSection) const;
    void unlockAll();

    // ---- Saved with the project, next to the parameters ----
    void addToXml (juce::XmlElement& root) const;
    void readFromXml (const juce::XmlElement& root);

private:
    std::vector<float> currentValues() const;
    void apply (const std::vector<float>&, const juce::String& undoName);
    void setCurrent (const juce::String& name, const juce::String& category, Bank, std::vector<float> reference);

    ParameterState& state;
    UserPresetManager user;
    mutable juce::CriticalSection lock;                     // guards the fields below; never taken on the audio thread
    juce::String currentName { "Init" }, currentCategory;
    Bank currentBank = Bank::factory;
    std::vector<float> reference;                           // values right after loading, to know if the sound was edited
    std::vector<bool> locked;
    juce::Random seeds;
};
} // namespace noise80
