#pragma once
#include "../Presets/PresetManager.h"
#include "Theme.h"

namespace noise80
{
/** Overlay with search, categories and presets. One click plays a preset, Escape closes. */
class PresetBrowser : public juce::Component, private juce::ChangeListener
{
public:
    /** Actions that need dialogs live in the main interface. */
    struct Actions { std::function<void()> saveAs, rename, remove, import, exportOne, exportBank, close; };
    PresetBrowser (PresetManager&, Actions);
    ~PresetBrowser() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void visibilityChanged() override;
    void mouseDown (const juce::MouseEvent&) override;
    bool keyPressed (const juce::KeyPress&) override;
    /** For tests. */
    int getNumShown() const noexcept { return (int) entries.size(); }
    void setSearch (const juce::String& t) { search.setText (t, false); rebuild(); }

private:
    struct List : juce::ListBoxModel
    {
        std::function<int()> count;
        std::function<juce::String (int)> text, detail;
        std::function<void (int)> chosen;
        int getNumRows() override { return count(); }
        void paintListBoxItem (int row, juce::Graphics&, int w, int h, bool selected) override;
        void selectedRowsChanged (int row) override { if (row >= 0) chosen (row); }
        juce::String getNameForRow (int row) override { return row >= 0 && row < count() ? text (row) : juce::String(); }
    };
    void changeListenerCallback (juce::ChangeBroadcaster*) override { rebuild(); }
    void rebuild();
    juce::Rectangle<int> panel() const { return getLocalBounds().withSizeKeepingCentre (900, 560); }

    PresetManager& presets;
    Actions actions;
    PresetManager::Bank bank = PresetManager::Bank::factory;
    juce::String category;
    std::vector<juce::String> categories;
    std::vector<PresetManager::Entry> entries;
    List categoryModel, presetModel;
    juce::ListBox categoryList { {}, &categoryModel }, presetList { {}, &presetModel };
    juce::TextEditor search;
    juce::TextButton factory { "Factory" }, user { "User" }, save { "Save as..." }, rename { "Rename..." }, remove { "Delete..." },
                     import { "Import..." }, exportOne { "Export..." }, exportBank { "Export bank..." }, close { "Close" };
    bool updating = false;
};
} // namespace noise80
