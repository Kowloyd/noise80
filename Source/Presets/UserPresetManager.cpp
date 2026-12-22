#include "UserPresetManager.h"
#include <numeric>

namespace noise80
{
namespace
{
juce::String nameOf (const Preset& p) { return juce::String::fromUTF8 (p.name.c_str()); }
juce::Result fail (const juce::String& message) { return juce::Result::fail (message); }
}

juce::File UserPresetManager::defaultFolder()
{
   #if JUCE_MAC
    return juce::File::getSpecialLocation (juce::File::userHomeDirectory).getChildFile ("Library/Audio/Presets/Noise80/NOISE-80");
   #else
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("Noise80/NOISE-80/Presets");
   #endif
}

UserPresetManager::UserPresetManager (const juce::File& f) : folder (f) { refresh(); }

void UserPresetManager::refresh()
{
    std::vector<Preset> found;
    std::vector<juce::File> paths;
    for (const auto& file : folder.findChildFiles (juce::File::findFiles, false, juce::String ("*") + kPresetExtension))
    {
        juce::String error;
        auto list = PresetSerializer::fromText (file.loadFileAsString(), error);
        if (list.size() != 1) continue;                     // damaged files are left on disk and simply not listed
        found.push_back (std::move (list[0]));
        paths.push_back (file);
    }
    std::vector<size_t> order (found.size());
    std::iota (order.begin(), order.end(), size_t { 0 });
    std::sort (order.begin(), order.end(), [&] (size_t a, size_t b) { return nameOf (found[a]).compareNatural (nameOf (found[b])) < 0; });
    presets.clear();
    files.clear();
    for (size_t i : order) { presets.push_back (std::move (found[i])); files.push_back (paths[i]); }
}

int UserPresetManager::find (const juce::String& name) const
{
    for (size_t i = 0; i < presets.size(); ++i) if (nameOf (presets[i]).equalsIgnoreCase (name.trim())) return (int) i;
    return -1;
}

juce::File UserPresetManager::fileFor (const juce::String& name) const
{
    juce::String legal = juce::File::createLegalFileName (name).trim();
    if (legal.isEmpty() || legal.startsWithChar ('.')) legal = "Preset " + legal;
    const juce::File wanted = folder.getChildFile (legal + kPresetExtension);
    return wanted.existsAsFile() ? wanted.getNonexistentSibling() : wanted;     // "A/B" and "AB" may share a file name
}

juce::String UserPresetManager::freeName (const juce::String& wanted) const
{
    juce::String name = wanted;
    for (int n = 2; find (name) >= 0; ++n) name = wanted + " " + juce::String (n);
    return name;
}

juce::Result UserPresetManager::write (const Preset& p, const juce::File& file) const
{
    const auto created = file.getParentDirectory().createDirectory();
    if (created.failed()) return fail ("The folder could not be created: " + created.getErrorMessage());
    // replaceWithText goes through a temporary file, so a crash or a full disk cannot damage an existing preset.
    return file.replaceWithText (PresetSerializer::presetToText (p)) ? juce::Result::ok()
                                                                     : fail ("The preset could not be written to " + file.getFullPathName());
}

juce::Result UserPresetManager::save (Preset p, bool replaceExisting)
{
    const juce::String name = nameOf (p).trim();
    if (name.isEmpty()) return fail ("A preset needs a name.");
    p.name = name.toStdString();
    const int existing = find (name);
    if (existing >= 0 && ! replaceExisting) return fail ("A preset named \"" + name + "\" already exists.");
    const auto result = write (p, existing >= 0 ? files[(size_t) existing] : fileFor (name));
    if (result.wasOk()) refresh();
    return result;
}

juce::Result UserPresetManager::rename (int index, const juce::String& newName)
{
    if (index < 0 || index >= (int) presets.size()) return fail ("The preset no longer exists.");
    const juce::String name = newName.trim();
    if (name.isEmpty()) return fail ("A preset needs a name.");
    const int other = find (name);
    if (other >= 0 && other != index) return fail ("A preset named \"" + name + "\" already exists.");
    Preset p = presets[(size_t) index];
    p.name = name.toStdString();
    const juce::File old = files[(size_t) index];
    const juce::File target = other == index ? old : fileFor (name);
    const auto result = write (p, target);
    if (result.failed()) return result;
    if (target != old) old.deleteFile();                    // only after the new file is safely on disk
    refresh();
    return juce::Result::ok();
}

juce::Result UserPresetManager::setCategory (int index, const juce::String& category)
{
    if (index < 0 || index >= (int) presets.size()) return fail ("The preset no longer exists.");
    Preset p = presets[(size_t) index];
    p.category = category.trim().toStdString();
    const auto result = write (p, files[(size_t) index]);
    if (result.wasOk()) refresh();
    return result;
}

juce::Result UserPresetManager::remove (int index)
{
    if (index < 0 || index >= (int) presets.size()) return fail ("The preset no longer exists.");
    if (! files[(size_t) index].moveToTrash()) return fail ("The preset could not be moved to the recycle bin.");
    refresh();
    return juce::Result::ok();
}

juce::Result UserPresetManager::exportPreset (const Preset& p, const juce::File& target) const
{
    return write (p, target.withFileExtension (kPresetExtension));
}

juce::Result UserPresetManager::exportBank (const juce::File& target) const
{
    if (presets.empty()) return fail ("There are no user presets to export.");
    const juce::File file = target.withFileExtension (kBankExtension);
    return file.replaceWithText (PresetSerializer::bankToText (file.getFileNameWithoutExtension(), presets))
         ? juce::Result::ok() : fail ("The bank could not be written to " + file.getFullPathName());
}

juce::Result UserPresetManager::importFile (const juce::File& source, int& numAdded)
{
    numAdded = 0;
    if (! source.existsAsFile()) return fail ("The file does not exist.");
    if (source.getSize() > 64 * 1024 * 1024) return fail ("The file is too large to be a NOISE-80 bank.");
    juce::String error;
    auto list = PresetSerializer::fromText (source.loadFileAsString(), error);
    if (list.empty()) return fail (error);
    for (auto& p : list)
    {
        p.name = freeName (nameOf (p)).toStdString();
        const juce::File file = fileFor (nameOf (p));
        const auto result = write (p, file);
        if (result.failed()) { refresh(); return result; }
        presets.push_back (p);                              // so that freeName sees it for the next one
        files.push_back (file);
        ++numAdded;
    }
    refresh();
    return juce::Result::ok();
}
} // namespace noise80
