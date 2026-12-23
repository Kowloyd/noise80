#include "PluginEditor.h"

namespace noise80
{
namespace
{
constexpr int barHeight = 44;
using Bank = PresetManager::Bank;
}

PluginEditor::PluginEditor (PluginProcessor& p) : AudioProcessorEditor (p), presets (p.getPresets()), parameters (p)
{
    for (juce::Component* c : { (juce::Component*) &previous, (juce::Component*) &name, (juce::Component*) &next, (juce::Component*) &file,
                                (juce::Component*) &random, (juce::Component*) &randomMenu, (juce::Component*) &amount, (juce::Component*) &parameters })
        addAndMakeVisible (*c);

    previous.setTooltip ("Previous preset");
    next.setTooltip ("Next preset");
    name.setTooltip ("Choose a preset. * means the sound was changed");
    file.setTooltip ("Save, rename, delete, import, export");
    random.setTooltip ("Make a new sound");
    randomMenu.setTooltip ("What Random may change, and what is locked");
    amount.setTooltip ("How far Random moves away from the current sound");

    previous.onClick = [this] { presets.step (-1); };
    next.onClick = [this] { presets.step (1); };
    name.onClick = [this] { showBrowser(); };
    file.onClick = [this] { showFileMenu(); };
    random.onClick = [this] { presets.randomiseNow(); };
    randomMenu.onClick = [this] { showRandomMenu(); };
    amount.setRange (0.05, 1.0);
    amount.setValue (presets.randomOptions.amount, juce::dontSendNotification);
    amount.onValueChange = [this] { presets.randomOptions.amount = (float) amount.getValue(); };

    presets.addChangeListener (this);
    updateName();
    startTimerHz (4);
    setResizable (true, true);
    setSize (620, 760);
}

PluginEditor::~PluginEditor() { presets.removeChangeListener (this); }

void PluginEditor::paint (juce::Graphics& g) { g.fillAll (getLookAndFeel().findColour (juce::ResizableWindow::backgroundColourId)); }

void PluginEditor::resized()
{
    auto area = getLocalBounds();
    auto bar = area.removeFromTop (barHeight).reduced (6, 8);
    previous.setBounds (bar.removeFromLeft (30));
    bar.removeFromLeft (4);
    randomMenu.setBounds (bar.removeFromRight (34));
    bar.removeFromRight (4);
    amount.setBounds (bar.removeFromRight (90));
    bar.removeFromRight (4);
    random.setBounds (bar.removeFromRight (76));
    bar.removeFromRight (4);
    file.setBounds (bar.removeFromRight (80));
    bar.removeFromRight (4);
    next.setBounds (bar.removeFromRight (30));
    bar.removeFromRight (4);
    name.setBounds (bar);
    parameters.setBounds (area);
}

void PluginEditor::updateName()
{
    name.setButtonText (presets.getCurrentName() + (presets.isModified() ? " *" : ""));
    if (! amount.isMouseButtonDown()) amount.setValue (presets.randomOptions.amount, juce::dontSendNotification);
}

//==============================================================================
void PluginEditor::showBrowser()
{
    juce::PopupMenu menu;
    const auto now = presets.getCurrentEntry();
    for (const Bank bank : { Bank::factory, Bank::user })
    {
        menu.addSectionHeader (bank == Bank::factory ? "Factory" : "User");
        for (const auto& category : presets.categories (bank))
        {
            juce::PopupMenu sub;
            bool ticked = false;
            for (const auto& e : presets.list (bank, category))
            {
                // An empty filter means "all", so presets without a category are picked out here.
                if (category.isEmpty() && ! presets.get (e)->category.empty()) continue;
                const bool current = e.bank == now.bank && e.index == now.index;
                ticked = ticked || current;
                sub.addItem (juce::String::fromUTF8 (presets.get (e)->name.c_str()), true, current, [this, e] { presets.load (e); });
            }
            menu.addSubMenu (category.isEmpty() ? juce::String ("No category") : category, sub, true, nullptr, ticked);
        }
        if (bank == Bank::user && presets.getUser().getPresets().empty()) menu.addItem ("(empty)", false, false, [] {});
    }
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (name));
}

void PluginEditor::showFileMenu()
{
    const auto now = presets.getCurrentEntry();
    const bool isUser = now.bank == Bank::user && now.index >= 0;
    const juce::String title = presets.getCurrentName(), category = presets.getCurrentCategory();
    juce::PopupMenu menu;
    menu.addItem ("Save", isUser, false, [this, title, category] { save (title, category, true); });
    menu.addItem ("Save as...", [this, title, category]
    {
        askForName ("Save preset", title, category, [this] (const juce::String& n, const juce::String& c)
        {
            if (presets.getUser().find (n) >= 0)
                confirm ("Replace preset?", "A user preset named \"" + n.trim() + "\" already exists.", "Replace", [this, n, c] { save (n, c, true); });
            else save (n, c, false);
        });
    });
    menu.addItem ("Rename or move to category...", isUser, false, [this, title, category]
    {
        askForName ("Rename preset", title, category, [this] (const juce::String& n, const juce::String& c)
        {
            const auto e = presets.getCurrentEntry();
            if (e.bank != Bank::user || e.index < 0) return;
            const auto result = presets.renameUser (e.index, n);
            report (result.wasOk() ? presets.setUserCategory (presets.getUser().find (n), c) : result);
        });
    });
    menu.addItem ("Delete...", isUser, false, [this, title]
    {
        confirm ("Delete preset?", "\"" + title + "\" will be moved to the recycle bin.", "Delete", [this]
        {
            const auto e = presets.getCurrentEntry();
            if (e.bank == Bank::user && e.index >= 0) report (presets.removeUser (e.index));
        });
    });
    menu.addSeparator();
    menu.addItem ("Import preset or bank...", [this]
    {
        chooseFile ("Import", {}, "*.n80preset;*.n80bank", false, [this] (juce::File f)
        {
            int added = 0;
            const auto result = presets.importFile (f, added);
            if (result.failed()) report (result);
            else juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, "Import", juce::String (added) + (added == 1 ? " preset added." : " presets added."), {}, this);
        });
    });
    menu.addItem ("Export this preset...", [this, title]
    {
        chooseFile ("Export preset", title + UserPresetManager::kPresetExtension, "*.n80preset", true, [this] (juce::File f) { report (presets.exportCurrent (f)); });
    });
    menu.addItem ("Export user bank...", ! presets.getUser().getPresets().empty(), false, [this]
    {
        chooseFile ("Export user bank", juce::String ("NOISE-80 user bank") + UserPresetManager::kBankExtension, "*.n80bank", true, [this] (juce::File f) { report (presets.getUser().exportBank (f)); });
    });
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (file));
}

void PluginEditor::showRandomMenu()
{
    auto& o = presets.randomOptions;
    juce::PopupMenu menu, locks;
    menu.addSectionHeader ("Random changes");
    const auto option = [&menu] (const char* title, bool& flag) { menu.addItem (title, true, flag, [&flag] { flag = ! flag; }); };
    option ("Upper layer", o.upper);
    option ("Lower layer", o.lower);
    menu.addSeparator();
    option ("Noise engine", o.noise);
    option ("Filters", o.filter);
    option ("Envelopes", o.envelopes);
    option ("Modulation", o.modulation);
    option ("Effects and ring modulation", o.effects);
    menu.addSeparator();

    const auto lockItem = [this, &locks] (const char* title, const char* group, ParameterSection section)
    {
        const bool on = presets.isSectionLocked (group, section);
        locks.addItem (title, true, on, [this, group, section, on] { presets.setSectionLocked (group, section, ! on); });
    };
    lockItem ("Upper noise engine", "Upper", ParameterSection::noise);
    lockItem ("Upper filters", "Upper", ParameterSection::filter);
    lockItem ("Upper envelopes", "Upper", ParameterSection::envelope);
    lockItem ("Upper modulation", "Upper", ParameterSection::modulation);
    locks.addSeparator();
    lockItem ("Lower noise engine", "Lower", ParameterSection::noise);
    lockItem ("Lower filters", "Lower", ParameterSection::filter);
    lockItem ("Lower envelopes", "Lower", ParameterSection::envelope);
    lockItem ("Lower modulation", "Lower", ParameterSection::modulation);
    locks.addSeparator();

    // Single controls, grouped the way the list below shows them.
    for (const char* group : { "Upper", "Lower", "Global" })
    {
        juce::PopupMenu single;
        const auto& all = parameterDefinitions();
        for (size_t i = 0; i < all.size(); ++i)
        {
            if (all[i].group != group || all[i].section == ParameterSection::technical) continue;
            const int index = (int) i;
            const bool on = presets.isLocked (index);
            single.addItem (juce::String (all[i].name), true, on, [this, index, on] { presets.setLocked (index, ! on); });
        }
        locks.addSubMenu (juce::String (group) + " controls", single);
    }
    locks.addSeparator();
    locks.addItem ("Unlock everything", [this] { presets.unlockAll(); });
    menu.addSubMenu ("Lock", locks);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (randomMenu));
}

//==============================================================================
void PluginEditor::askForName (const juce::String& title, const juce::String& text, const juce::String& category,
                               std::function<void (const juce::String&, const juce::String&)> done)
{
    auto* const window = new juce::AlertWindow (title, {}, juce::MessageBoxIconType::NoIcon, this);
    window->addTextEditor ("name", text, "Name");
    window->addTextEditor ("category", category, "Category");
    window->addButton ("OK", 1, juce::KeyPress (juce::KeyPress::returnKey));
    window->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    // The window deletes itself after the callback. The editor may be closed in the meantime.
    window->enterModalState (true, juce::ModalCallbackFunction::create (
        [window, done = std::move (done), safe = juce::Component::SafePointer<PluginEditor> (this)] (int result)
        {
            if (result == 1 && safe != nullptr) done (window->getTextEditorContents ("name"), window->getTextEditorContents ("category"));
        }), true);
}

void PluginEditor::confirm (const juce::String& title, const juce::String& message, const juce::String& button, std::function<void()> action)
{
    auto* const window = new juce::AlertWindow (title, message, juce::MessageBoxIconType::WarningIcon, this);
    window->addButton (button, 1);
    window->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    window->enterModalState (true, juce::ModalCallbackFunction::create (
        [action = std::move (action), safe = juce::Component::SafePointer<PluginEditor> (this)] (int result) { if (result == 1 && safe != nullptr) action(); }), true);
}

void PluginEditor::save (const juce::String& title, const juce::String& category, bool replace) { report (presets.saveAs (title, category, replace)); }

void PluginEditor::report (const juce::Result& result)
{
    if (result.failed()) juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "NOISE-80", result.getErrorMessage(), {}, this);
}

void PluginEditor::chooseFile (const juce::String& title, const juce::String& suggestion, const juce::String& pattern, bool saving, std::function<void (juce::File)> done)
{
    const auto start = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory);
    chooser = std::make_unique<juce::FileChooser> (title, suggestion.isEmpty() ? start : start.getChildFile (juce::File::createLegalFileName (suggestion)), pattern);
    const int chooserFlags = saving ? juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting
                             : juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles;
    chooser->launchAsync (chooserFlags, [done = std::move (done), safe = juce::Component::SafePointer<PluginEditor> (this)] (const juce::FileChooser& c)
    {
        const auto f = c.getResult();
        if (safe != nullptr && f != juce::File()) done (f);
    });
}
} // namespace noise80
