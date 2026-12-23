#include "PresetBrowser.h"

namespace noise80
{
using Bank = PresetManager::Bank;

void PresetBrowser::List::paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool selected)
{
    if (row < 0 || row >= count()) return;
    if (selected) { g.setColour (theme::line); g.fillRoundedRectangle (juce::Rectangle<int> (w, h).toFloat().reduced (2.0f, 1.0f), 3.0f); }
    g.setFont (theme::font (14.0f));
    g.setColour (selected ? theme::light : theme::text);
    g.drawText (text (row), 10, 0, w - 20, h, juce::Justification::centredLeft);
    if (detail)
    {
        g.setFont (theme::font (12.0f));
        g.setColour (theme::dimText);
        g.drawText (detail (row), w / 2, 0, w / 2 - 12, h, juce::Justification::centredRight);
    }
}

PresetBrowser::PresetBrowser (PresetManager& p, Actions a) : presets (p), actions (std::move (a))
{
    categoryModel.count = [this] { return (int) categories.size() + 1; };
    categoryModel.text = [this] (int r) { return r == 0 ? juce::String ("All") : categories[(size_t) r - 1].isEmpty() ? juce::String ("No category") : categories[(size_t) r - 1]; };
    categoryModel.chosen = [this] (int r) { if (updating) return; category = r == 0 ? juce::String() : categories[(size_t) r - 1]; rebuild(); };
    presetModel.count = [this] { return (int) entries.size(); };
    presetModel.text = [this] (int r) { return juce::String::fromUTF8 (presets.get (entries[(size_t) r])->name.c_str()); };
    presetModel.detail = [this] (int r) { return juce::String::fromUTF8 (presets.get (entries[(size_t) r])->category.c_str()); };
    presetModel.chosen = [this] (int r) { if (! updating && r < (int) entries.size()) presets.load (entries[(size_t) r]); };

    categoryList.setTitle ("Categories");
    presetList.setTitle ("Presets");
    for (auto* l : { &categoryList, &presetList }) { l->setRowHeight (25); addAndMakeVisible (*l); }
    search.setTextToShowWhenEmpty ("Search", theme::dimText);
    search.setTitle ("Search presets");
    search.setFont (theme::font (15.0f));
    search.setIndents (8, 6);
    search.onTextChange = [this] { rebuild(); };
    search.onEscapeKey = [this] { actions.close(); };
    addAndMakeVisible (search);

    for (auto* b : { &factory, &user, &save, &rename, &remove, &import, &exportOne, &exportBank, &close }) addAndMakeVisible (*b);
    const auto show = [this] (Bank b) { bank = b; category.clear(); rebuild(); };
    factory.onClick = [show] { show (Bank::factory); };
    user.onClick = [show] { show (Bank::user); };
    save.onClick = [this] { actions.saveAs(); };
    rename.onClick = [this] { actions.rename(); };
    remove.onClick = [this] { actions.remove(); };
    import.onClick = [this] { actions.import(); };
    exportOne.onClick = [this] { actions.exportOne(); };
    exportBank.onClick = [this] { actions.exportBank(); };
    close.onClick = [this] { actions.close(); };
    setWantsKeyboardFocus (true);
    presets.addChangeListener (this);
    rebuild();
}

PresetBrowser::~PresetBrowser()
{
    presets.removeChangeListener (this);
    categoryList.setModel (nullptr);
    presetList.setModel (nullptr);
}

void PresetBrowser::visibilityChanged()
{
    if (! isVisible()) return;
    presets.getUser().refresh();                            // files may have been added by another instance
    if (presets.getCurrentEntry().index >= 0) bank = presets.getCurrentBank();
    category.clear();
    rebuild();
    if (isShowing()) search.grabKeyboardFocus();
}

void PresetBrowser::rebuild()
{
    const juce::ScopedValueSetter<bool> guard (updating, true);
    categories = presets.categories (bank);
    if (category.isNotEmpty() && std::find (categories.begin(), categories.end(), category) == categories.end()) category.clear();
    entries = presets.list (bank, category, search.getText());
    categoryList.updateContent();
    presetList.updateContent();
    const auto at = std::find (categories.begin(), categories.end(), category);
    categoryList.selectRow (category.isEmpty() ? 0 : (int) (at - categories.begin()) + 1, true);

    const auto now = presets.getCurrentEntry();
    int row = -1;
    for (size_t i = 0; i < entries.size(); ++i) if (entries[i].bank == now.bank && entries[i].index == now.index) row = (int) i;
    if (row >= 0) presetList.selectRow (row); else presetList.deselectAllRows();

    factory.setToggleState (bank == Bank::factory, juce::dontSendNotification);
    user.setToggleState (bank == Bank::user, juce::dontSendNotification);
    const bool isUser = now.bank == Bank::user && now.index >= 0;
    rename.setEnabled (isUser);
    remove.setEnabled (isUser);
    exportBank.setEnabled (! presets.getUser().getPresets().empty());
    categoryList.repaint();
    presetList.repaint();
    repaint();
}

void PresetBrowser::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colours::black.withAlpha (0.55f));
    g.setColour (theme::popup);
    g.fillRoundedRectangle (panel().toFloat(), 6.0f);
    g.setColour (theme::line);
    g.drawRoundedRectangle (panel().toFloat(), 6.0f, 1.0f);
    if (entries.empty())
    {
        g.setColour (theme::dimText);
        g.setFont (theme::font (14.0f));
        g.drawText (bank == Bank::user && search.isEmpty() ? "No user presets yet. Save as... keeps the current sound here." : "Nothing matches the search.",
                    presetList.getBounds(), juce::Justification::centred);
    }
}

void PresetBrowser::resized()
{
    auto area = panel().reduced (16);
    auto top = area.removeFromTop (30);
    factory.setBounds (top.removeFromLeft (92));
    top.removeFromLeft (6);
    user.setBounds (top.removeFromLeft (92));
    top.removeFromLeft (16);
    close.setBounds (top.removeFromRight (70));
    top.removeFromRight (12);
    search.setBounds (top);
    area.removeFromTop (12);
    auto bottom = area.removeFromBottom (30);
    area.removeFromBottom (12);
    for (auto* b : { &save, &rename, &remove }) { b->setBounds (bottom.removeFromLeft (104)); bottom.removeFromLeft (6); }
    for (auto* b : { &exportBank, &exportOne, &import }) { b->setBounds (bottom.removeFromRight (112)); bottom.removeFromRight (6); }
    categoryList.setBounds (area.removeFromLeft (230));
    area.removeFromLeft (12);
    presetList.setBounds (area);
}

void PresetBrowser::mouseDown (const juce::MouseEvent& e) { if (! panel().contains (e.getPosition())) actions.close(); }
bool PresetBrowser::keyPressed (const juce::KeyPress& k) { if (k != juce::KeyPress::escapeKey) return false; actions.close(); return true; }
} // namespace noise80
