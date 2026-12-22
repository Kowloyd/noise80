#include "PresetManager.h"

namespace noise80
{
namespace { juce::String text (const std::string& s) { return juce::String::fromUTF8 (s.c_str()); } }

PresetManager::PresetManager (ParameterState& s, const juce::File& folder)
    : state (s), user (folder), reference (defaultValues()), locked (parameterDefinitions().size(), false) {}

//==============================================================================
const Preset* PresetManager::get (Entry e) const
{
    const auto& all = e.bank == Bank::factory ? factoryPresets() : user.getPresets();
    return e.index >= 0 && e.index < (int) all.size() ? &all[(size_t) e.index] : nullptr;
}

std::vector<PresetManager::Entry> PresetManager::list (Bank bank, const juce::String& category, const juce::String& search) const
{
    const auto& all = bank == Bank::factory ? factoryPresets() : user.getPresets();
    const auto words = juce::StringArray::fromTokens (search, " ", "");
    std::vector<Entry> result;
    for (size_t i = 0; i < all.size(); ++i)
    {
        const juce::String name = text (all[i].name), group = text (all[i].category);
        if (category.isNotEmpty() && ! group.equalsIgnoreCase (category)) continue;
        bool match = true;
        for (const auto& w : words) match = match && (w.isEmpty() || name.containsIgnoreCase (w) || group.containsIgnoreCase (w));
        if (match) result.push_back ({ bank, (int) i });
    }
    return result;
}

std::vector<juce::String> PresetManager::categories (Bank bank) const
{
    std::vector<juce::String> result;
    for (const auto& p : bank == Bank::factory ? factoryPresets() : user.getPresets())
    {
        const juce::String c = text (p.category);
        if (std::find (result.begin(), result.end(), c) == result.end()) result.push_back (c);
    }
    if (bank == Bank::user) std::sort (result.begin(), result.end(), [] (const auto& a, const auto& b) { return a.compareNatural (b) < 0; });
    return result;
}

std::vector<float> PresetManager::currentValues() const
{
    std::vector<float> v;
    const int count = (int) parameterDefinitions().size();
    v.reserve ((size_t) count);
    for (int i = 0; i < count; ++i) { auto& p = state.getParameter (i); v.push_back (p.convertFrom0to1 (p.getValue())); }
    return v;
}

void PresetManager::apply (const std::vector<float>& values, const juce::String& undoName)
{
    state.getUndoManager().beginNewTransaction (undoName);
    for (int i = 0; i < (int) values.size(); ++i)
    {
        if (! isPresetParameter (i)) continue;
        auto& p = state.getParameter (i);
        const float target = p.convertTo0to1 (values[(size_t) i]);
        if (std::abs (target - p.getValue()) > 1.0e-7f) p.setValueNotifyingHost (target);
    }
}

void PresetManager::setCurrent (const juce::String& name, const juce::String& category, Bank bank, std::vector<float> values)
{
    {
        const juce::ScopedLock sl (lock);
        currentName = name;
        currentCategory = category;
        currentBank = bank;
        reference = std::move (values);
    }
    sendChangeMessage();
}

void PresetManager::load (Entry e)
{
    const Preset* const found = get (e);
    if (found == nullptr) return;
    const Preset p = *found;
    apply (p.values, "Preset " + text (p.name));
    setCurrent (text (p.name), text (p.category), e.bank, currentValues());
}

void PresetManager::step (int direction)
{
    const Entry now = getCurrentEntry();
    const int count = (int) (now.bank == Bank::factory ? factoryPresets() : user.getPresets()).size();
    if (count == 0) return;
    // From "Init" or a deleted preset, forward goes to the first one and back to the last one.
    const int next = now.index < 0 ? (direction > 0 ? 0 : count - 1) : (now.index + (direction > 0 ? 1 : count - 1)) % count;
    load ({ now.bank, next });
}

juce::String PresetManager::getCurrentName() const { const juce::ScopedLock sl (lock); return currentName; }
juce::String PresetManager::getCurrentCategory() const { const juce::ScopedLock sl (lock); return currentCategory; }
PresetManager::Bank PresetManager::getCurrentBank() const { const juce::ScopedLock sl (lock); return currentBank; }

PresetManager::Entry PresetManager::getCurrentEntry() const
{
    const juce::String name = getCurrentName();
    const Bank bank = getCurrentBank();
    if (bank == Bank::user) return { bank, user.find (name) };
    const auto& all = factoryPresets();
    for (size_t i = 0; i < all.size(); ++i) if (text (all[i].name) == name) return { bank, (int) i };
    return { bank, -1 };
}

bool PresetManager::isModified() const
{
    const auto now = currentValues();
    const juce::ScopedLock sl (lock);
    const auto& all = parameterDefinitions();
    for (size_t i = 0; i < now.size(); ++i)
        if (isPresetParameter ((int) i) && std::abs (now[i] - reference[i]) > 1.0e-4f * (all[i].maximum - all[i].minimum)) return true;
    return false;
}

//==============================================================================
juce::Result PresetManager::saveAs (const juce::String& name, const juce::String& category, bool replaceExisting)
{
    Preset p;
    p.name = name.trim().toStdString();
    p.category = category.trim().toStdString();
    p.values = currentValues();
    const auto result = user.save (p, replaceExisting);
    if (result.wasOk()) setCurrent (name.trim(), category.trim(), Bank::user, p.values);
    return result;
}

juce::Result PresetManager::renameUser (int index, const juce::String& name)
{
    const bool isCurrent = getCurrentBank() == Bank::user && getCurrentEntry().index == index;
    const auto result = user.rename (index, name);
    if (result.wasOk() && isCurrent) { const juce::ScopedLock sl (lock); currentName = name.trim(); }
    sendChangeMessage();
    return result;
}

juce::Result PresetManager::removeUser (int index) { const auto r = user.remove (index); sendChangeMessage(); return r; }

juce::Result PresetManager::setUserCategory (int index, const juce::String& category)
{
    const bool isCurrent = getCurrentBank() == Bank::user && getCurrentEntry().index == index;
    const auto result = user.setCategory (index, category);
    if (result.wasOk() && isCurrent) { const juce::ScopedLock sl (lock); currentCategory = category.trim(); }
    sendChangeMessage();
    return result;
}

juce::Result PresetManager::exportCurrent (const juce::File& target) const
{
    Preset p;
    p.name = getCurrentName().toStdString();
    p.category = getCurrentCategory().toStdString();
    p.values = currentValues();
    return user.exportPreset (p, target);
}

juce::Result PresetManager::importFile (const juce::File& source, int& numAdded)
{
    const auto r = user.importFile (source, numAdded);
    sendChangeMessage();
    return r;
}

//==============================================================================
void PresetManager::randomiseNow()
{
    std::vector<bool> locks;
    { const juce::ScopedLock sl (lock); locks = locked; }
    randomOptions.seed = (uint64_t) seeds.nextInt64();
    apply (randomise (currentValues(), randomOptions, locks), "Random");
    setCurrent ("Random " + juce::String::toHexString ((int) (randomOptions.seed & 0xffff)).paddedLeft ('0', 4).toUpperCase(), {}, getCurrentBank(), currentValues());
}

void PresetManager::setLocked (int index, bool b)
{
    {
        const juce::ScopedLock sl (lock);
        if (index < 0 || index >= (int) locked.size()) return;
        locked[(size_t) index] = b;
    }
    sendChangeMessage();
}

bool PresetManager::isLocked (int index) const
{
    const juce::ScopedLock sl (lock);
    return index >= 0 && index < (int) locked.size() && locked[(size_t) index];
}

void PresetManager::setSectionLocked (const std::string& group, ParameterSection section, bool b)
{
    {
        const juce::ScopedLock sl (lock);
        const auto& all = parameterDefinitions();
        for (size_t i = 0; i < all.size(); ++i) if (all[i].group == group && all[i].section == section) locked[i] = b;
    }
    sendChangeMessage();
}

bool PresetManager::isSectionLocked (const std::string& group, ParameterSection section) const
{
    const juce::ScopedLock sl (lock);
    const auto& all = parameterDefinitions();
    bool any = false;
    for (size_t i = 0; i < all.size(); ++i)
        if (all[i].group == group && all[i].section == section) { any = true; if (! locked[i]) return false; }
    return any;
}

void PresetManager::unlockAll()
{
    { const juce::ScopedLock sl (lock); std::fill (locked.begin(), locked.end(), false); }
    sendChangeMessage();
}

//==============================================================================
void PresetManager::addToXml (juce::XmlElement& root) const
{
    auto* const e = root.createNewChildElement ("SESSION");
    const auto& all = parameterDefinitions();
    const juce::ScopedLock sl (lock);
    juce::StringArray ids;
    for (size_t i = 0; i < all.size(); ++i) if (locked[i]) ids.add (juce::String (all[i].id));
    e->setAttribute ("preset", currentName);
    e->setAttribute ("category", currentCategory);
    e->setAttribute ("bank", currentBank == Bank::user ? "user" : "factory");
    e->setAttribute ("locked", ids.joinIntoString (","));
    e->setAttribute ("randomAmount", (double) randomOptions.amount);
    int sections = 0;
    for (const bool b : { randomOptions.upper, randomOptions.lower, randomOptions.noise, randomOptions.filter, randomOptions.envelopes, randomOptions.modulation, randomOptions.effects })
        sections = sections * 2 + (b ? 1 : 0);
    e->setAttribute ("randomSections", sections);
}

void PresetManager::readFromXml (const juce::XmlElement& root)
{
    const auto values = currentValues();
    const auto* const e = root.getChildByName ("SESSION");
    {
        const juce::ScopedLock sl (lock);
        reference = values;
        std::fill (locked.begin(), locked.end(), false);
        currentName = e != nullptr ? e->getStringAttribute ("preset", "Init") : juce::String ("Init");
        currentCategory = e != nullptr ? e->getStringAttribute ("category") : juce::String();
        currentBank = e != nullptr && e->getStringAttribute ("bank") == "user" ? Bank::user : Bank::factory;
        if (e != nullptr)
        {
            for (const auto& id : juce::StringArray::fromTokens (e->getStringAttribute ("locked"), ",", ""))
            {
                const int index = findParameter (id.toStdString());
                if (index >= 0) locked[(size_t) index] = true;
            }
            randomOptions.amount = juce::jlimit (0.0f, 1.0f, (float) e->getDoubleAttribute ("randomAmount", 1.0));
            int sections = e->getIntAttribute ("randomSections", 126);
            for (bool* const b : { &randomOptions.effects, &randomOptions.modulation, &randomOptions.envelopes, &randomOptions.filter, &randomOptions.noise, &randomOptions.lower, &randomOptions.upper })
            {
                *b = (sections & 1) != 0;
                sections >>= 1;
            }
        }
    }
    sendChangeMessage();
}
} // namespace noise80
