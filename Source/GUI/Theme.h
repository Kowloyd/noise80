#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

namespace noise80::theme
{
// Colours sampled from the photograph; the accents are lifted until they read clearly on the dark panel.
inline const juce::Colour text      { 0xffe1ddd2 }, dimText   { 0xffaaa598 }, line { 0xff41444b };
inline const juce::Colour sky       { 0xffa9bccd }, ground    { 0xffd0b183 }, light { 0xfff2eee4 };
inline const juce::Colour well      { 0xff0b0d13 }, raised    { 0xff1b1e26 }, popup { 0xff12151c };
inline const juce::Colour lock      { 0xffd98a5b };

/** The design size. Everything is laid out in these units and scaled as a whole. */
inline constexpr int width = 1280, height = 800;

juce::Font font (float height, bool bold = false);
/** Small capitals-style section title with letter spacing. */
juce::Font titleFont();

/** The blurred photograph at panel size. */
const juce::Image& background();

class LookAndFeel : public juce::LookAndFeel_V4
{
public:
    LookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float position, float startAngle, float endAngle, juce::Slider&) override;
    void drawLinearSlider (juce::Graphics&, int x, int y, int w, int h, float position, float minPos, float maxPos, juce::Slider::SliderStyle, juce::Slider&) override;
    void drawComboBox (juce::Graphics&, int w, int h, bool down, int, int, int, int, juce::ComboBox&) override;
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool over, bool down) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool over, bool down) override;
    juce::Font getTextButtonFont (juce::TextButton&, int) override;
    juce::Font getPopupMenuFont() override;
};
} // namespace noise80::theme
