#include "Controls.h"

namespace noise80
{
namespace
{
constexpr int labelHeight = 13;
juce::String shortName (ParameterControl::Look look, const std::string& choice)
{
    if (look == ParameterControl::Look::bar && choice == "Unipolar") return "Uni";
    if (look == ParameterControl::Look::bar && choice == "Bipolar") return "Bi";
    return juce::String (choice);
}
}

//==============================================================================
void ParameterControl::Knob::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu()) { if (onMenu) onMenu(); return; }
    juce::Slider::mouseDown (e);
}

void ParameterControl::Switch::paintButton (juce::Graphics& g, bool over, bool)
{
    auto area = juce::Rectangle<float> (28.0f, 14.0f).withCentre (getLocalBounds().toFloat().getCentre());
    const bool on = getToggleState();
    g.setColour (on ? accent.withAlpha (0.35f) : theme::well);
    g.fillRoundedRectangle (area, 7.0f);
    g.setColour (over || hasKeyboardFocus (true) ? theme::dimText : on ? accent : theme::line);
    g.drawRoundedRectangle (area, 7.0f, 1.0f);
    g.setColour (on ? theme::light : theme::dimText);
    g.fillEllipse (juce::Rectangle<float> (8.0f, 8.0f).withCentre ({ on ? area.getRight() - 7.0f : area.getX() + 7.0f, area.getCentreY() }));
}

//==============================================================================
ParameterControl::ParameterControl (ParameterState& s, PresetManager& m, int parameterIndex, const juce::String& text, juce::Colour colour, Look l)
    : state (s), presets (m), index (parameterIndex), label (text), accent (colour), look (l)
{
    const auto& d = definition();
    auto& parameter = state.getParameter (index);
    auto* const undo = &state.getUndoManager();
    const juce::String name (d.name), help = name + ". " + parameterHelp (d);

    if (d.kind == ParameterKind::toggle)
    {
        toggle = std::make_unique<Switch>();
        toggle->accent = accent;
        toggle->setTitle (name);
        toggle->setTooltip (help);
        addAndMakeVisible (*toggle);
        toggleAttachment = std::make_unique<juce::ButtonParameterAttachment> (parameter, *toggle, undo);
        toggle->addMouseListener (this, false);
    }
    else if (d.kind == ParameterKind::choice)
    {
        combo = std::make_unique<juce::ComboBox>();
        for (size_t i = 0; i < d.choices.size(); ++i) combo->addItem (shortName (look, d.choices[i]), (int) i + 1);
        combo->setTitle (name);
        combo->setTooltip (help);
        combo->setScrollWheelEnabled (true);
        addAndMakeVisible (*combo);
        comboAttachment = std::make_unique<juce::ComboBoxParameterAttachment> (parameter, *combo, undo);
    }
    else
    {
        knob = std::make_unique<Knob>();
        knob->setSliderStyle (look == Look::bar ? juce::Slider::LinearHorizontal : juce::Slider::RotaryHorizontalVerticalDrag);
        knob->setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0);
        knob->setColour (juce::Slider::rotarySliderFillColourId, accent);
        knob->setMouseDragSensitivity (220);
        knob->setTitle (name);
        knob->setTooltip (help + " Double-click resets, right-click for more.");
        knob->onMenu = [this] { showMenu(); };
        knob->onValueChange = [this] { repaint(); };
        knob->onDragEnd = [this] { repaint(); };
        addAndMakeVisible (*knob);
        knobAttachment = std::make_unique<juce::SliderParameterAttachment> (parameter, *knob, undo);
        knob->setDoubleClickReturnValue (true, d.defaultValue);
    }
    setTooltip (help);
    presets.addChangeListener (this);
}

ParameterControl::~ParameterControl() { presets.removeChangeListener (this); }

void ParameterControl::resized()
{
    auto area = getLocalBounds();
    if (look == Look::bar) { if (knob != nullptr) knob->setBounds (area.withTrimmedRight (36)); if (combo != nullptr) combo->setBounds (area); return; }
    area.removeFromBottom (labelHeight);
    if (knob != nullptr) knob->setBounds (area.withSizeKeepingCentre (juce::jmin (area.getWidth(), area.getHeight()), area.getHeight()));
    if (combo != nullptr) combo->setBounds (area.withSizeKeepingCentre (area.getWidth() - 8, 21));
    if (toggle != nullptr) toggle->setBounds (area.withSizeKeepingCentre (juce::jmin (36, area.getWidth()), 22));
}

void ParameterControl::paint (juce::Graphics& g)
{
    const auto& d = definition();
    const bool locked = presets.isLocked (index);
    auto area = getLocalBounds();
    g.setFont (theme::font (11.5f));
    if (look == Look::bar)
    {
        if (knob == nullptr) return;
        g.setColour (locked ? theme::lock : theme::dimText);
        g.drawText (juce::String (formatValue (d, (float) knob->getValue())), area.removeFromRight (36), juce::Justification::centredRight);
        return;
    }
    const bool touched = knob != nullptr && knob->isMouseOverOrDragging();
    area = area.removeFromBottom (labelHeight);
    g.setColour (locked ? theme::lock : touched ? theme::light : theme::dimText);
    g.drawFittedText (touched ? juce::String (formatValue (d, (float) knob->getValue())) : label, area, juce::Justification::centred, 1, 0.75f);
    if (locked) g.fillEllipse (juce::Rectangle<float> (4.0f, 4.0f).withPosition ((float) getWidth() * 0.5f + 15.0f, 2.0f));
}

void ParameterControl::mouseDown (const juce::MouseEvent& e) { if (e.mods.isPopupMenu()) showMenu(); }

void ParameterControl::showMenu()
{
    juce::PopupMenu menu;
    menu.addSectionHeader (juce::String (definition().name));
    if (knob != nullptr) menu.addItem ("Type a value...", [safe = SafePointer<ParameterControl> (this)] { if (safe != nullptr) safe->typeValue(); });
    menu.addItem ("Reset", [safe = SafePointer<ParameterControl> (this)]
    {
        if (safe == nullptr) return;
        auto& p = safe->state.getParameter (safe->index);
        p.beginChangeGesture();
        p.setValueNotifyingHost (p.getDefaultValue());
        p.endChangeGesture();
    });
    const bool locked = presets.isLocked (index);
    menu.addItem ("Lock against Random", definition().section != ParameterSection::technical, locked,
                  [safe = SafePointer<ParameterControl> (this), locked] { if (safe != nullptr) safe->presets.setLocked (safe->index, ! locked); });
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this));
}

void ParameterControl::typeValue()
{
    editor = std::make_unique<juce::TextEditor>();
    editor->setFont (theme::font (12.0f));
    editor->setJustification (juce::Justification::centred);
    editor->setText (juce::String (formatValue (definition(), (float) knob->getValue())), false);
    editor->setBounds (getLocalBounds().removeFromBottom (18).expanded (0, 1));
    addAndMakeVisible (*editor);
    editor->selectAll();
    editor->grabKeyboardFocus();
    // The editor is destroyed later, never from inside its own callback.
    const SafePointer<ParameterControl> safe (this);
    const auto close = [safe] { juce::MessageManager::callAsync ([safe] { if (safe != nullptr) safe->editor.reset(); }); };
    editor->onReturnKey = [this, close]
    {
        float v = 0.0f;
        if (parseValue (definition(), editor->getText().toStdString(), v)) knob->setValue (v, juce::sendNotificationSync);
        close();
    };
    editor->onEscapeKey = close;
    editor->onFocusLost = close;
}

//==============================================================================
Section::Section (ParameterState& s, PresetManager& m, const juce::String& prefix, const juce::String& t, juce::Colour accent, const std::vector<Item>& items) : title (t)
{
    for (const auto& i : items)
    {
        const int index = findParameter ((prefix + i.id).toStdString());
        jassert (index >= 0);
        if (index >= 0) addAndMakeVisible (controls.add (new ParameterControl (s, m, index, i.label, accent)));
    }
}

int Section::getUnits() const { int n = 0; for (auto* c : controls) n += c->getUnits(); return n; }
void Section::collect (std::vector<int>& p) const { for (auto* c : controls) p.push_back (c->getParameterIndex()); }

void Section::paint (juce::Graphics& g)
{
    g.setColour (theme::text.withAlpha (0.8f));
    g.setFont (theme::titleFont());
    g.drawText (title, 4, 1, getWidth() - 8, 12, juce::Justification::centredLeft);
    const float x = 10.0f + juce::GlyphArrangement::getStringWidth (theme::titleFont(), title);
    g.setColour (theme::line.withAlpha (0.8f));
    if (x < (float) getWidth() - 4.0f) g.fillRect (x, 7.0f, (float) getWidth() - 4.0f - x, 1.0f);
}

void Section::resized()
{
    auto area = getLocalBounds().withTrimmedTop (16);
    const float unit = (float) area.getWidth() / (float) juce::jmax (1, getUnits());
    float x = 0.0f;
    for (auto* c : controls)
    {
        const float next = x + unit * (float) c->getUnits();
        c->setBounds (juce::Rectangle<int>::leftTopRightBottom (juce::roundToInt (x), area.getY(), juce::roundToInt (next), area.getBottom()));
        x = next;
    }
}

void SectionRow::resized()
{
    constexpr int gap = 12;
    int units = 0;
    for (const auto& s : sections) units += s->getUnits();
    const float unit = (float) (getWidth() - gap * juce::jmax (0, (int) sections.size() - 1)) / (float) juce::jmax (1, units);
    float x = 0.0f;
    for (const auto& s : sections)
    {
        const float w = unit * (float) s->getUnits();
        s->setBounds (juce::Rectangle<int>::leftTopRightBottom (juce::roundToInt (x), 0, juce::roundToInt (x + w), getHeight()));
        x += w + (float) gap;
    }
}

//==============================================================================
juce::String parameterHelp (const ParameterDefinition& d)
{
    struct Help { const char* id; const char* text; };
    static constexpr Help table[] = {
        { "on", "Switches the layer. A layer that is off uses no processor time." }, { "vol", "Loudness." }, { "pan", "Position between left and right." },
        { "feet", "Octave or fifth of the layer." }, { "detune", "Fine tuning of this layer." }, { "porta_on", "Lets this layer glide between notes." },
        { "src", "Colour of the raw noise. Tuned uses only the tonal part." }, { "mode", "Tonal keeps chords in tune. Experimental lets the partials drift apart." },
        { "color", "Tilts the spectrum from dark to bright." }, { "density", "From separate grains to a dense mass, and the number of partials." },
        { "character", "Organic, smooth, metallic, aggressive." }, { "reso", "From open noise to a clear tone." }, { "tuning", "Moves the resonances by semitones." },
        { "keytrk", "How far the body of the sound follows the keyboard." }, { "width", "Stereo width and spread of the upper partials." },
        { "intensity", "Energy of the noise. High settings are dense and saturated." }, { "instab", "Fast irregular movement inside the noise." }, { "drift", "Slow movement of the whole voice." },
        { "harm", "Level of the upper partials." }, { "hdist", "Balance between even and odd partials." }, { "stab", "How firmly the partials hold their pitch." },
        { "ratio", "Pattern of the partials in Experimental mode." }, { "inharm", "Stretches the partials like a stiff string." }, { "level", "Evens out the loudness of single partials." },
        { "f_route", "Filters one after the other, or side by side." }, { "f_sat", "Warmth and compression inside the filters." },
        { "le_il", "How far below the cutoff the envelope starts." }, { "le_al", "How far above the cutoff it rises." }, { "he_il", "How far below the cutoff the envelope starts." }, { "he_al", "How far above the cutoff it rises." },
        { "fe_link", "The high-pass filter follows the low-pass envelope." }, { "a_vel", "How much playing strength changes the loudness." }, { "vel_bright", "How much playing strength opens the filter." },
        { "lfo_depth", "Strength of the LFO. The mod wheel adds to it." }, { "balance", "Mix between UPPER and LOWER." }, { "play_mode", "Layer plays both, Split divides the keyboard." },
        { "split", "Lowest note of UPPER in Split mode." }, { "voice_mode", "Chords, one note, or one note without restarting the envelopes." }, { "brill", "Brightness of both layers." }, { "res", "Resonance of both layers." },
        { "sus_mode", "I: released notes ring on. II: the next chord ends them." }, { "porta", "Time to glide over five octaves." }, { "vel_bend", "Notes slide up into pitch when played hard." },
        { "rib_mode", "Relative: the first touch is the zero point." }, { "mpe_on", "For keyboards with separate expression per note." },
        { "ring_on", "Multiplies UPPER by LOWER." }, { "ring_amt", "From faint sidebands to hard switching." }, { "ring_env", "Lets an envelope move the amount on every note." }, { "fx_on", "Bypass for all effects." } };
    const std::string id = d.group == "Global" ? d.id : d.id.substr (2);
    for (const auto& h : table) if (id == h.id) return h.text;
    if (id.size() > 3 && id[0] == 'm' && id[2] == '_') return "Part of a modulation route: source, destination, amount.";
    return {};
}
} // namespace noise80
