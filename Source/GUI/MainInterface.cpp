#include "MainInterface.h"

namespace noise80
{
namespace
{
constexpr int margin = 16, headerHeight = 40, layerTop[2] = { 44, 388 }, layerHeight = 246, horizonTop = 294, horizonHeight = 90, drawerTop = 638;
const char* const tabNames[] = { "KEYS", "MODULATION", "TOUCH", "PERFORMANCE", "EFFECTS", "RING & RANDOM" };
juce::Colour accentOf (int layer) { return layer == 0 ? theme::sky : theme::ground; }
}

std::unique_ptr<Section> MainInterface::section (const char* prefix, const char* title, juce::Colour c, const std::vector<Section::Item>& items)
{
    return std::make_unique<Section> (state, presets, prefix, title, c, items);
}

MainInterface::MainInterface (PluginProcessor& p)
    : processor (p), state (p.getState()), presets (p.getPresets()),
      horizon (p.getVisualFeed(), [&p] { return p.getSampleRate(); }),
      browser (p.getPresets(), { [this] { saveAs(); }, [this] { rename(); }, [this] { remove(); }, [this] { import(); }, [this] { exportOne(); }, [this] { exportBank(); }, [this] { showBrowser (false); } })
{
    setOpaque (true);
    previous.setTooltip ("Previous preset");
    next.setTooltip ("Next preset");
    name.setTooltip ("Open the preset browser. * means the sound was changed");
    saveButton.setTooltip ("Save the sound as a user preset");
    random.setTooltip ("Make a new sound. What may change is set under RING & RANDOM");
    previous.onClick = [this] { presets.step (-1); };
    next.onClick = [this] { presets.step (1); };
    name.onClick = [this] { showBrowser (! browser.isVisible()); };
    saveButton.onClick = [this] { saveAs(); };
    undo.onClick = [this] { state.getUndoManager().undo(); updateState(); };
    redo.onClick = [this] { state.getUndoManager().redo(); updateState(); };
    random.onClick = [this] { presets.randomiseNow(); };
    for (auto* b : { &previous, &name, &next, &saveButton, &undo, &redo, &random }) addAndMakeVisible (*b);

    buildLayer (0);
    buildLayer (1);
    masterRow.add (section ("", "MASTER", theme::light, { { "vol", "Volume" }, { "balance", "Balance" }, { "play_mode", "Mode" }, { "split", "Split" }, { "voice_mode", "Voices" } }));
    toneRow.add (section ("", "OVERALL", theme::light, { { "brill", "Brilliance" }, { "res", "Resonance" } }));
    addAndMakeVisible (masterRow);
    addAndMakeVisible (toneRow);
    addAndMakeVisible (horizon);

    for (int i = 0; i < numTabs; ++i)
    {
        tabs[i].setButtonText (tabNames[i]);
        tabs[i].onClick = [this, i] { showTab ((Tab) i); };
        addAndMakeVisible (tabs[i]);
        addChildComponent (pages[i]);
    }

    // KEYS
    keyboard.setAvailableRange (36, 95);            // C2 to B6: 35 white keys
    keyboard.setOctaveForMiddleC (4);
    keyboard.setKeyPressBaseOctave (5);
    keyboard.setColour (juce::MidiKeyboardComponent::whiteNoteColourId, theme::text.darker (0.08f));
    keyboard.setColour (juce::MidiKeyboardComponent::blackNoteColourId, theme::well);
    keyboard.setColour (juce::MidiKeyboardComponent::keySeparatorLineColourId, theme::line);
    keyboard.setColour (juce::MidiKeyboardComponent::mouseOverKeyOverlayColourId, theme::sky.withAlpha (0.35f));
    keyboard.setColour (juce::MidiKeyboardComponent::keyDownOverlayColourId, theme::ground.withAlpha (0.75f));
    keyboard.setColour (juce::MidiKeyboardComponent::shadowColourId, juce::Colours::transparentBlack);
    keyboard.setTitle ("Keyboard. Click it, or use the computer keys A to K");
    keyboardState.addListener (this);
    pages[keys].addAndMakeVisible (keyboard);

    buildModulation();

    for (int i = 0; i < 2; ++i)
        touchRow.add (section (i == 0 ? "u_" : "l_", i == 0 ? "UPPER: VELOCITY AND AFTERTOUCH" : "LOWER: VELOCITY AND AFTERTOUCH", accentOf (i),
                               { { "a_vel", "Vel > Volume" }, { "vel_bright", "Vel > Bright" }, { "at_color", "Color" }, { "at_int", "Intensity" }, { "at_cut", "Cutoff" },
                                 { "at_reso", "Resonance" }, { "at_harm", "Harmonics" }, { "at_mod", "LFO Depth" } }));
    pages[touch].addAndMakeVisible (touchRow);

    const auto c = theme::light;
    performanceRow.add (section ("", "GLIDE AND SUSTAIN", c, { { "porta", "Glide Time" }, { "porta_type", "Glide Type" }, { "vel_bend", "Initial Bend" }, { "sus_mode", "Sustain" } }));
    performanceRow.add (section ("", "KEYBOARD", c, { { "kb_br_lo", "Bright Low" }, { "kb_br_hi", "Bright High" }, { "kb_lv_lo", "Level Low" }, { "kb_lv_hi", "Level High" } }));
    performanceRow.add (section ("", "RIBBON", c, { { "rib_dst", "Destination" }, { "rib_range", "Range" }, { "rib_mode", "Mode" } }));
    performanceRow.add (section ("", "MOD WHEEL", c, { { "mw_dst", "Destination" }, { "mw_amt", "Amount" } }));
    performanceRow.add (section ("", "TUNE AND MPE", c, { { "tune", "Tune" }, { "mpe_on", "MPE" }, { "mpe_range", "Bend Range" } }));
    pages[performance].addAndMakeVisible (performanceRow);

    effectsRow.add (section ("", "FX", c, { { "fx_on", "Effects" } }));
    effectsRow.add (section ("", "SATURATION", c, { { "sat_on", "On" }, { "sat_drive", "Drive" }, { "sat_mix", "Mix" } }));
    effectsRow.add (section ("", "CHORUS", c, { { "cho_on", "On" }, { "cho_rate", "Rate" }, { "cho_depth", "Depth" }, { "cho_mix", "Mix" } }));
    effectsRow.add (section ("", "DELAY", c, { { "dly_on", "On" }, { "dly_time", "Time" }, { "dly_sync", "Sync" }, { "dly_div", "Division" }, { "dly_fb", "Feedback" }, { "dly_tone", "Tone" }, { "dly_mix", "Mix" } }));
    effectsRow.add (section ("", "REVERB", c, { { "rev_on", "On" }, { "rev_size", "Size" }, { "rev_damp", "Damping" }, { "rev_pre", "Predelay" }, { "rev_width", "Width" }, { "rev_mix", "Mix" } }));
    pages[effects].addAndMakeVisible (effectsRow);

    ringRow.add (section ("", "RING MODULATION: UPPER x LOWER", c, { { "ring_on", "On" }, { "ring_amt", "Amount" }, { "ring_mix", "Mix" }, { "ring_env", "Envelope" }, { "ring_a", "Attack" }, { "ring_d", "Decay" } }));
    pages[ringAndRandom].addAndMakeVisible (ringRow);
    buildRandom();

    addChildComponent (browser);
    presets.addChangeListener (this);
    showTab (processor.wrapperType == juce::AudioProcessor::wrapperType_Standalone ? keys : modulation);
    updateState();
    startTimerHz (5);
    setSize (theme::width, theme::height);
}

MainInterface::~MainInterface()
{
    presets.removeChangeListener (this);
    keyboardState.removeListener (this);
    keyboardState.allNotesOff (0);
}

//==============================================================================
void MainInterface::buildLayer (int i)
{
    const char* const p = i == 0 ? "u_" : "l_";
    const auto c = accentOf (i);
    auto* const rows = layerRows[i];
    rows[0].add (section (p, i == 0 ? "UPPER LAYER" : "LOWER LAYER", c, { { "on", "On" }, { "vol", "Volume" }, { "pan", "Pan" }, { "feet", "Feet" }, { "detune", "Detune" }, { "porta_on", "Glide" } }));
    rows[0].add (section (p, "NOISE ENGINE", c, { { "src", "Noise" }, { "mode", "Mode" } }));
    rows[0].add (section (p, "NOISE SCULPTING", c, { { "color", "Color" }, { "density", "Density" }, { "character", "Character" }, { "reso", "Resonance" }, { "tuning", "Tuning" },
                                                     { "keytrk", "Key Track" }, { "width", "Width" }, { "intensity", "Intensity" }, { "instab", "Instability" }, { "drift", "Drift" } }));
    rows[1].add (section (p, "HARMONICS", c, { { "harm", "Content" }, { "hdist", "Odd / Even" }, { "stab", "Stability" }, { "ratio", "Ratios" }, { "inharm", "Stretch" }, { "level", "Leveling" } }));
    rows[1].add (section (p, "HIGH-PASS FILTER", c, { { "hp_cut", "Cutoff" }, { "hp_res", "Resonance" }, { "hp_key", "Key Track" }, { "hp_env", "Envelope" } }));
    rows[1].add (section (p, "LOW-PASS FILTER", c, { { "lp_cut", "Cutoff" }, { "lp_res", "Resonance" }, { "lp_key", "Key Track" }, { "lp_env", "Envelope" } }));
    rows[1].add (section (p, "FILTERS", c, { { "f_route", "Routing" }, { "f_sat", "Saturation" } }));
    rows[1].add (section (p, "AMPLITUDE ENVELOPE", c, { { "a_a", "Attack" }, { "a_d", "Decay" }, { "a_s", "Sustain" }, { "a_r", "Release" } }));
    rows[2].add (section (p, "HIGH-PASS ENVELOPE", c, { { "he_il", "Initial" }, { "he_al", "Peak" }, { "he_a", "Attack" }, { "he_d", "Decay" }, { "he_r", "Release" } }));
    rows[2].add (section (p, "LOW-PASS ENVELOPE", c, { { "fe_link", "Link HP" }, { "le_il", "Initial" }, { "le_al", "Peak" }, { "le_a", "Attack" }, { "le_d", "Decay" }, { "le_r", "Release" }, { "fe_color", "> Color" }, { "fe_reso", "> Reso" } }));
    rows[2].add (section (p, "LFO", c, { { "lfo_wave", "Wave" }, { "lfo_rate", "Rate" }, { "lfo_depth", "Depth" }, { "lfo_phase", "Phase" }, { "lfo_delay", "Delay" }, { "lfo_fade", "Fade In" }, { "lfo_sync", "Sync" }, { "lfo_div", "Division" } }));
    for (int r = 0; r < 3; ++r) addAndMakeVisible (rows[r]);
}

void MainInterface::buildModulation()
{
    for (int i = 0; i < 2; ++i)
        for (int s = 1; s <= dsp::ModulationMatrix::kSlots; ++s)
            for (const char* part : { "src", "dst", "amt", "pol" })
            {
                const auto id = juce::String (i == 0 ? "u_m" : "l_m") + juce::String (s) + "_" + part;
                matrix.push_back (std::make_unique<ParameterControl> (state, presets, findParameter (id.toStdString()), "", accentOf (i), ParameterControl::Look::bar));
                pages[modulation].addAndMakeVisible (*matrix.back());
            }
}

void MainInterface::buildRandom()
{
    auto& page = pages[ringAndRandom];
    amount.setRange (0.05, 1.0);
    amount.setColour (juce::Slider::rotarySliderFillColourId, theme::light);
    amount.setTitle ("Random amount");
    amount.setTooltip ("How far Random moves away from the current sound");
    amount.onValueChange = [this] { presets.randomOptions.amount = (float) amount.getValue(); };
    page.addAndMakeVisible (amount);

    const auto add = [&page] (std::vector<Option>& list, const char* title, const juce::String& help, std::function<bool()> isOn, std::function<void()> press)
    {
        Option o { std::make_unique<juce::TextButton> (title), std::move (isOn), std::move (press) };
        o.button->setTooltip (help);
        o.button->onClick = o.press;
        page.addAndMakeVisible (*o.button);
        list.push_back (std::move (o));
    };
    const auto option = [&] (const char* title, bool RandomOptions::* flag)
    {
        add (randomOptions, title, "Random may change this", [this, flag] { return presets.randomOptions.*flag; },
             [this, flag] { presets.randomOptions.*flag = ! (presets.randomOptions.*flag); updateState(); });
    };
    option ("Upper", &RandomOptions::upper);
    option ("Lower", &RandomOptions::lower);
    option ("Noise engine", &RandomOptions::noise);
    option ("Filters", &RandomOptions::filter);
    option ("Envelopes", &RandomOptions::envelopes);
    option ("Modulation", &RandomOptions::modulation);
    option ("Effects", &RandomOptions::effects);

    struct Part { const char* name; ParameterSection section; };
    for (const char* group : { "Upper", "Lower" })
        for (const Part part : { Part { "noise", ParameterSection::noise }, Part { "filter", ParameterSection::filter }, Part { "envelope", ParameterSection::envelope }, Part { "modulation", ParameterSection::modulation } })
            add (locks, (juce::String (group) + " " + part.name).toRawUTF8(), "Protects this section from Random. Single controls: right-click them",
                 [this, group, part] { return presets.isSectionLocked (group, part.section); },
                 [this, group, part] { presets.setSectionLocked (group, part.section, ! presets.isSectionLocked (group, part.section)); });
    unlock.onClick = [this] { presets.unlockAll(); };
    page.addAndMakeVisible (unlock);
}

std::vector<int> MainInterface::collectParameters() const
{
    std::vector<int> all;
    for (const auto& layer : layerRows) for (const auto& r : layer) r.collect (all);
    for (const auto* r : { &masterRow, &toneRow, &touchRow, &performanceRow, &effectsRow, &ringRow }) r->collect (all);
    for (const auto& c : matrix) all.push_back (c->getParameterIndex());
    return all;
}

//==============================================================================
void MainInterface::showTab (Tab t)
{
    current = t;
    for (int i = 0; i < numTabs; ++i)
    {
        pages[i].setVisible (i == t);
        tabs[i].setToggleState (i == t, juce::dontSendNotification);
    }
    repaint (0, drawerTop, getWidth(), getHeight() - drawerTop);
}

void MainInterface::showBrowser (bool b)
{
    browser.setVisible (b);
    if (b) browser.toFront (true);
}

void MainInterface::updateState()
{
    name.setButtonText (presets.getCurrentName() + (presets.isModified() ? " *" : ""));
    undo.setEnabled (state.getUndoManager().canUndo());
    redo.setEnabled (state.getUndoManager().canRedo());
    if (! amount.isMouseButtonDown()) amount.setValue (presets.randomOptions.amount, juce::dontSendNotification);
    for (auto* list : { &randomOptions, &locks }) for (auto& o : *list) o.button->setToggleState (o.isOn(), juce::dontSendNotification);
}

void MainInterface::paint (juce::Graphics& g)
{
    g.drawImageAt (theme::background(), 0, 0);
    g.setColour (juce::Colours::black.withAlpha (0.35f));
    g.fillRect (0, 0, getWidth(), headerHeight);
    g.fillRect (0, drawerTop, getWidth(), getHeight() - drawerTop);

    g.setColour (theme::light);
    g.setFont (theme::font (19.0f, true).withExtraKerningFactor (0.2f));
    g.drawText ("NOISE-80", margin, 0, 180, headerHeight, juce::Justification::centredLeft);

    const auto small = theme::titleFont();
    if (current == modulation)
        for (int i = 0; i < 2; ++i)
        {
            g.setFont (small);
            g.setColour (theme::text.withAlpha (0.8f));
            g.drawText (i == 0 ? "UPPER: SOURCE, DESTINATION, AMOUNT" : "LOWER: SOURCE, DESTINATION, AMOUNT", margin + i * 628, drawerTop + 25, 400, 13, juce::Justification::centredLeft);
        }
    if (current == ringAndRandom)
    {
        g.setFont (small);
        g.setColour (theme::text.withAlpha (0.8f));
        g.drawText ("RANDOM MAY CHANGE", 436, drawerTop + 27, 200, 13, juce::Justification::centredLeft);
        g.drawText ("AMOUNT", 436, drawerTop + 116, 80, 24, juce::Justification::centredLeft);
        g.drawText ("LOCKED", 860, drawerTop + 27, 200, 13, juce::Justification::centredLeft);
    }
}

void MainInterface::resized()
{
    const int w = getWidth() - 2 * margin;
    auto header = juce::Rectangle<int> (margin, 7, w, 26);
    header.removeFromLeft (250);
    previous.setBounds (header.removeFromLeft (28));
    header.removeFromLeft (4);
    name.setBounds (header.removeFromLeft (330));
    header.removeFromLeft (4);
    next.setBounds (header.removeFromLeft (28));
    header.removeFromLeft (10);
    saveButton.setBounds (header.removeFromLeft (64));
    random.setBounds (header.removeFromRight (96));
    header.removeFromRight (14);
    redo.setBounds (header.removeFromRight (58));
    header.removeFromRight (4);
    undo.setBounds (header.removeFromRight (58));

    for (int i = 0; i < 2; ++i)
        for (int r = 0; r < 3; ++r)
            layerRows[i][r].setBounds (margin, layerTop[i] + r * (layerHeight / 3), w, layerHeight / 3 - 1);

    masterRow.setBounds (margin, horizonTop + 4, 372, horizonHeight - 8);
    toneRow.setBounds (getWidth() - margin - 112, horizonTop + 4, 112, horizonHeight - 8);
    horizon.setBounds (masterRow.getRight() + 14, horizonTop, toneRow.getX() - masterRow.getRight() - 28, horizonHeight);

    auto bar = juce::Rectangle<int> (margin, drawerTop + 2, w, 20);
    for (auto& t : tabs) { t.setBounds (bar.removeFromLeft (124)); bar.removeFromLeft (4); }
    const juce::Rectangle<int> page (margin, drawerTop + 26, w, getHeight() - drawerTop - 30);
    for (auto& p : pages) p.setBounds (page);
    const auto inside = page.withZeroOrigin();
    keyboard.setBounds (inside.withTrimmedTop (4));
    keyboard.setKeyWidth ((float) w / 35.0f);
    for (auto* r : { &touchRow, &performanceRow, &effectsRow }) r->setBounds (inside.withTrimmedTop (20).withHeight (86));

    // Matrix: two columns of four slots per layer.
    for (size_t i = 0; i + 3 < matrix.size(); i += 4)
    {
        const int slot = (int) (i / 4) % 8, layer = (int) i / 32;
        const int x = layer * 628 + (slot / 4) * 312, y = 16 + (slot % 4) * 28;
        matrix[i]->setBounds (x, y, 72, 22);
        matrix[i + 1]->setBounds (x + 75, y, 82, 22);
        matrix[i + 2]->setBounds (x + 162, y, 98, 22);
        matrix[i + 3]->setBounds (x + 264, y, 42, 22);
    }

    ringRow.setBounds (0, 20, 392, 86);
    for (size_t i = 0; i < randomOptions.size(); ++i)
        randomOptions[i].button->setBounds (420 + ((int) i % 4) * 100, 20 + ((int) i / 4) * 30, 96, 25);
    amount.setBounds (490, 91, 326, 24);
    for (size_t i = 0; i < locks.size(); ++i)
        locks[i].button->setBounds (844 + ((int) i % 4) * 101, 20 + ((int) i / 4) * 30, 97, 25);
    unlock.setBounds (844, 90, 150, 25);
    browser.setBounds (getLocalBounds());
}

//==============================================================================
void MainInterface::askForName (const juce::String& title, std::function<void (const juce::String&, const juce::String&)> done)
{
    auto* const window = new juce::AlertWindow (title, {}, juce::MessageBoxIconType::NoIcon, this);
    window->addTextEditor ("name", presets.getCurrentName(), "Name");
    window->addTextEditor ("category", presets.getCurrentCategory(), "Category");
    window->addButton ("OK", 1, juce::KeyPress (juce::KeyPress::returnKey));
    window->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    // The window deletes itself after the callback. The editor may be closed in the meantime.
    window->enterModalState (true, juce::ModalCallbackFunction::create (
        [window, done = std::move (done), safe = SafePointer<MainInterface> (this)] (int result)
        {
            if (result == 1 && safe != nullptr) done (window->getTextEditorContents ("name"), window->getTextEditorContents ("category"));
        }), true);
}

void MainInterface::confirm (const juce::String& title, const juce::String& message, const juce::String& button, std::function<void()> action)
{
    auto* const window = new juce::AlertWindow (title, message, juce::MessageBoxIconType::WarningIcon, this);
    window->addButton (button, 1);
    window->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    window->enterModalState (true, juce::ModalCallbackFunction::create (
        [action = std::move (action), safe = SafePointer<MainInterface> (this)] (int result) { if (result == 1 && safe != nullptr) action(); }), true);
}

void MainInterface::report (const juce::Result& result)
{
    if (result.failed()) juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "NOISE-80", result.getErrorMessage(), {}, this);
}

void MainInterface::saveAs()
{
    askForName ("Save preset", [this] (const juce::String& n, const juce::String& c)
    {
        if (presets.getUser().find (n) >= 0)
            confirm ("Replace preset?", "A user preset named \"" + n.trim() + "\" already exists.", "Replace", [this, n, c] { report (presets.saveAs (n, c, true)); });
        else report (presets.saveAs (n, c, false));
    });
}

void MainInterface::rename()
{
    askForName ("Rename preset", [this] (const juce::String& n, const juce::String& c)
    {
        const auto e = presets.getCurrentEntry();
        if (e.bank != PresetManager::Bank::user || e.index < 0) return;
        const auto result = presets.renameUser (e.index, n);
        report (result.wasOk() ? presets.setUserCategory (presets.getUser().find (n), c) : result);
    });
}

void MainInterface::remove()
{
    confirm ("Delete preset?", "\"" + presets.getCurrentName() + "\" will be moved to the recycle bin.", "Delete", [this]
    {
        const auto e = presets.getCurrentEntry();
        if (e.bank == PresetManager::Bank::user && e.index >= 0) report (presets.removeUser (e.index));
    });
}

void MainInterface::import()
{
    chooseFile ("Import", {}, "*.n80preset;*.n80bank", false, [this] (juce::File f)
    {
        int added = 0;
        const auto result = presets.importFile (f, added);
        if (result.failed()) report (result);
        else juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, "Import", juce::String (added) + (added == 1 ? " preset added." : " presets added."), {}, this);
    });
}

void MainInterface::exportOne()
{
    chooseFile ("Export preset", presets.getCurrentName() + UserPresetManager::kPresetExtension, "*.n80preset", true, [this] (juce::File f) { report (presets.exportCurrent (f)); });
}

void MainInterface::exportBank()
{
    chooseFile ("Export user bank", juce::String ("NOISE-80 user bank") + UserPresetManager::kBankExtension, "*.n80bank", true, [this] (juce::File f) { report (presets.getUser().exportBank (f)); });
}

void MainInterface::chooseFile (const juce::String& title, const juce::String& suggestion, const juce::String& pattern, bool saving, std::function<void (juce::File)> done)
{
    const auto start = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory);
    chooser = std::make_unique<juce::FileChooser> (title, suggestion.isEmpty() ? start : start.getChildFile (juce::File::createLegalFileName (suggestion)), pattern);
    using F = juce::FileBrowserComponent;
    chooser->launchAsync (saving ? F::saveMode | F::canSelectFiles | F::warnAboutOverwriting : F::openMode | F::canSelectFiles,
        [done = std::move (done), safe = SafePointer<MainInterface> (this)] (const juce::FileChooser& c)
        {
            const auto f = c.getResult();
            if (safe != nullptr && f != juce::File()) done (f);
        });
}
} // namespace noise80
