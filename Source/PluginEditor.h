#pragma once
#include "PluginProcessor.h"

namespace noise80
{
/** Working panel until phase 6: preset bar on top, every parameter in a scrolling list below. */
class PluginEditor final : public juce::AudioProcessorEditor, private juce::ChangeListener, private juce::Timer
{
public:
    explicit PluginEditor (PluginProcessor&);
    ~PluginEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override { updateName(); }
    void timerCallback() override { updateName(); }
    void updateName();

    void showBrowser();
    void showFileMenu();
    void showRandomMenu();
    void askForName (const juce::String& title, const juce::String& text, const juce::String& category,
                     std::function<void (const juce::String&, const juce::String&)>);
    void confirm (const juce::String& title, const juce::String& message, const juce::String& button, std::function<void()>);
    void save (const juce::String& name, const juce::String& category, bool replace);
    void report (const juce::Result&);
    void chooseFile (const juce::String& title, const juce::String& suggestion, const juce::String& pattern, bool saving, std::function<void (juce::File)>);

    PresetManager& presets;
    juce::TextButton previous { "<" }, next { ">" }, name, file { "Preset..." }, random { "Random" }, randomMenu { "..." };
    juce::Slider amount { juce::Slider::LinearHorizontal, juce::Slider::NoTextBox };
    juce::GenericAudioProcessorEditor parameters;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::TooltipWindow tooltips { this };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PluginEditor)
};
} // namespace noise80
