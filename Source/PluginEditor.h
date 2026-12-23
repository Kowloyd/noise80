#pragma once
#include "GUI/MainInterface.h"

namespace noise80
{
/** Holds the panel and scales it as a whole. */
class PluginEditor final : public juce::AudioProcessorEditor
{
public:
    explicit PluginEditor (PluginProcessor&);
    ~PluginEditor() override;
    void paint (juce::Graphics& g) override { g.fillAll (theme::well); }
    void resized() override;
    MainInterface& getInterface() noexcept { return panel; }

private:
    PluginProcessor& owner;
    theme::LookAndFeel lookAndFeel;
    MainInterface panel;
    juce::TooltipWindow tooltips { this, 600 };
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PluginEditor)
};
} // namespace noise80
