#pragma once
#include "../Parameters/ParameterState.h"
#include "../Presets/PresetManager.h"
#include "Theme.h"

namespace noise80
{
/** One parameter on the panel: a knob, a bar, a choice or a switch, chosen from its definition.
    Shows its value while it is touched, resets on double click, and offers typing and Lock on right click. */
class ParameterControl : public juce::Component, public juce::SettableTooltipClient, private juce::ChangeListener
{
public:
    enum class Look { automatic, bar };
    ParameterControl (ParameterState&, PresetManager&, int parameterIndex, const juce::String& label, juce::Colour accent, Look = Look::automatic);
    ~ParameterControl() override;

    int getParameterIndex() const noexcept { return index; }
    /** Width in panel units: 2 for a choice, otherwise 1. */
    int getUnits() const noexcept { return combo != nullptr ? 2 : 1; }
    void resized() override;
    void paint (juce::Graphics&) override;

private:
    struct Knob : juce::Slider
    {
        std::function<void()> onMenu;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseEnter (const juce::MouseEvent& e) override { juce::Slider::mouseEnter (e); repaintParent(); }
        void mouseExit (const juce::MouseEvent& e) override { juce::Slider::mouseExit (e); repaintParent(); }
        void repaintParent() { if (auto* p = getParentComponent()) p->repaint(); }
        std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override { return juce::Slider::createAccessibilityHandler(); }
    };
    struct Switch : juce::Button
    {
        Switch() : juce::Button ({}) { setClickingTogglesState (true); }
        juce::Colour accent;
        void paintButton (juce::Graphics&, bool over, bool down) override;
    };

    void changeListenerCallback (juce::ChangeBroadcaster*) override { repaint(); }
    void mouseDown (const juce::MouseEvent&) override;
    void showMenu();
    void typeValue();
    const ParameterDefinition& definition() const { return parameterDefinitions()[(size_t) index]; }

    ParameterState& state;
    PresetManager& presets;
    const int index;
    const juce::String label;
    const juce::Colour accent;
    const Look look;
    std::unique_ptr<Knob> knob;
    std::unique_ptr<juce::ComboBox> combo;
    std::unique_ptr<Switch> toggle;
    std::unique_ptr<juce::TextEditor> editor;
    std::unique_ptr<juce::SliderParameterAttachment> knobAttachment;
    std::unique_ptr<juce::ComboBoxParameterAttachment> comboAttachment;
    std::unique_ptr<juce::ButtonParameterAttachment> toggleAttachment;
};

/** A titled group of controls in a row. */
class Section : public juce::Component
{
public:
    struct Item { const char* id; const char* label; };
    Section (ParameterState&, PresetManager&, const juce::String& prefix, const juce::String& title, juce::Colour accent, const std::vector<Item>&);
    int getUnits() const;
    void resized() override;
    void paint (juce::Graphics&) override;
    void collect (std::vector<int>& parameterIndices) const;
private:
    const juce::String title;
    juce::OwnedArray<ParameterControl> controls;
};

/** Sections side by side, sharing the width in proportion to their controls. */
class SectionRow : public juce::Component
{
public:
    void add (std::unique_ptr<Section> s) { addAndMakeVisible (*s); sections.push_back (std::move (s)); }
    void resized() override;
    void collect (std::vector<int>& p) const { for (const auto& s : sections) s->collect (p); }
private:
    std::vector<std::unique_ptr<Section>> sections;
};

/** One line of help for a parameter, for tooltips. */
juce::String parameterHelp (const ParameterDefinition&);
} // namespace noise80
