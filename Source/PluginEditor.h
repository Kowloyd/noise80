#pragma once
#include "PluginProcessor.h"

namespace noise80
{
/** Working panel until phase 6: every parameter in a scrolling list, connected and editable. */
class PluginEditor final : public juce::GenericAudioProcessorEditor
{
public:
    explicit PluginEditor (PluginProcessor& p) : GenericAudioProcessorEditor (p)
    {
        setResizable (true, true);
        setSize (560, 720);
    }
private:
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PluginEditor)
};
} // namespace noise80
