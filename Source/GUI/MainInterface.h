#pragma once
#include "../PluginProcessor.h"
#include "Controls.h"
#include "HorizonDisplay.h"
#include "PresetBrowser.h"
#include <juce_audio_utils/juce_audio_utils.h>

namespace noise80
{
/** The whole panel at its design size: UPPER in the sky, LOWER in the ground, the noise engine between them. */
class MainInterface : public juce::Component, private juce::ChangeListener, private juce::Timer, private juce::MidiKeyboardState::Listener
{
public:
    explicit MainInterface (PluginProcessor&);
    ~MainInterface() override;
    void paint (juce::Graphics&) override;
    void resized() override;

    enum Tab { keys, modulation, touch, performance, effects, ringAndRandom, numTabs };
    void showTab (Tab);
    void showBrowser (bool);
    /** Every parameter that has a control, for the test that nothing was forgotten. */
    std::vector<int> collectParameters() const;
    PresetBrowser& getBrowser() noexcept { return browser; }
    HorizonDisplay& getHorizon() noexcept { return horizon; }

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override { updateState(); }
    void timerCallback() override { updateState(); }
    void handleNoteOn (juce::MidiKeyboardState*, int, int note, float velocity) override { processor.playFromInterface (note, velocity); }
    void handleNoteOff (juce::MidiKeyboardState*, int, int note, float) override { processor.playFromInterface (note, 0.0f); }
    void updateState();

    std::unique_ptr<Section> section (const char* prefix, const char* title, juce::Colour, const std::vector<Section::Item>&);
    void buildLayer (int layer);
    void buildModulation();
    void buildRandom();

    void saveAs();
    void rename();
    void remove();
    void import();
    void exportOne();
    void exportBank();
    void askForName (const juce::String& title, std::function<void (const juce::String&, const juce::String&)>);
    void confirm (const juce::String& title, const juce::String& message, const juce::String& button, std::function<void()>);
    void report (const juce::Result&);
    void chooseFile (const juce::String& title, const juce::String& suggestion, const juce::String& pattern, bool saving, std::function<void (juce::File)>);

    PluginProcessor& processor;
    ParameterState& state;
    PresetManager& presets;

    juce::TextButton previous { "<" }, name, next { ">" }, saveButton { "Save" }, undo { "Undo" }, redo { "Redo" }, random { "Random" };
    SectionRow layerRows[2][3], masterRow, toneRow;
    HorizonDisplay horizon;

    // Drawer
    juce::TextButton tabs[numTabs];
    juce::Component pages[numTabs];
    Tab current = keys;
    juce::MidiKeyboardState keyboardState;
    juce::MidiKeyboardComponent keyboard { keyboardState, juce::MidiKeyboardComponent::horizontalKeyboard };
    SectionRow touchRow, performanceRow, effectsRow, ringRow;
    std::vector<std::unique_ptr<ParameterControl>> matrix;          // 2 layers x 8 slots x source, destination, amount, polarity
    juce::Slider amount { juce::Slider::LinearHorizontal, juce::Slider::NoTextBox };
    struct Option { std::unique_ptr<juce::TextButton> button; std::function<bool()> isOn; std::function<void()> press; };
    std::vector<Option> randomOptions, locks;
    juce::TextButton unlock { "Unlock everything" };

    PresetBrowser browser;
    std::unique_ptr<juce::FileChooser> chooser;
};
} // namespace noise80
