#pragma once
// Connects the parameter list to JUCE: host parameters, lock-free reading on the audio thread, saved state.
#include "ParameterDefinitions.h"
#include <juce_audio_processors/juce_audio_processors.h>

namespace noise80
{
class ParameterState
{
public:
    explicit ParameterState (juce::AudioProcessor&);

    /** Audio thread: copies all current values into the engine structure. No locks, no allocation. */
    void read (dsp::EngineParams&) const noexcept;

    /** Values are stored by ID in their real unit, so later versions can change ranges without breaking projects. */
    std::unique_ptr<juce::XmlElement> toXml() const;
    /** Missing parameters go to their default, unknown ones are ignored. Returns false and changes nothing if this is not NOISE-80 state. */
    bool fromXml (const juce::XmlElement&);

    juce::RangedAudioParameter& getParameter (int index) const { return *parameters[(size_t) index]; }
    juce::AudioProcessorValueTreeState& getTree() noexcept { return tree; }
    juce::UndoManager& getUndoManager() noexcept { return undo; }

    static const char* rootTag() noexcept { return "NOISE80"; }

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    juce::UndoManager undo;
    juce::AudioProcessorValueTreeState tree;
    std::vector<juce::RangedAudioParameter*> parameters;
    std::vector<std::atomic<float>*> values;
};
} // namespace noise80
