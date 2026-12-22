#include "PresetSerializer.h"

namespace noise80
{
namespace
{
const char* const presetFormat = "NOISE-80 preset";
const char* const bankFormat = "NOISE-80 bank";

juce::var toVar (const Preset& p)
{
    juce::DynamicObject::Ptr values = new juce::DynamicObject();
    const auto& all = parameterDefinitions();
    for (size_t i = 0; i < all.size() && i < p.values.size(); ++i)
    {
        if (! isPresetParameter ((int) i)) continue;
        const juce::Identifier id { juce::String (all[i].id) };
        if (all[i].choices.empty()) values->setProperty (id, juce::var ((double) p.values[i]));
        else values->setProperty (id, juce::var (juce::String (formatValue (all[i], p.values[i]))));
    }
    juce::DynamicObject::Ptr object = new juce::DynamicObject();
    object->setProperty ("name", juce::String::fromUTF8 (p.name.c_str()));
    object->setProperty ("category", juce::String::fromUTF8 (p.category.c_str()));
    object->setProperty ("parameters", juce::var (values.get()));
    return juce::var (object.get());
}

bool fromVar (const juce::var& v, Preset& p)
{
    const auto* const list = v["parameters"].getDynamicObject();
    const juce::String name = v["name"].toString().trim();
    if (list == nullptr || name.isEmpty()) return false;
    p.name = name.substring (0, 80).toStdString();
    p.category = v["category"].toString().trim().substring (0, 60).toStdString();
    p.values = defaultValues();
    for (const auto& entry : list->getProperties())
    {
        const int index = findParameter (entry.name.toString().toStdString());
        if (index < 0 || ! isPresetParameter (index)) continue;
        const auto& d = parameterDefinitions()[(size_t) index];
        float value = d.defaultValue;
        if (entry.value.isString()) { if (! parseValue (d, entry.value.toString().toStdString(), value)) value = d.defaultValue; }
        else if (entry.value.isDouble() || entry.value.isInt() || entry.value.isInt64() || entry.value.isBool())
        {
            const double number = (double) entry.value;
            if (std::isfinite (number)) value = std::clamp ((float) number, d.minimum, d.maximum);
        }
        p.values[(size_t) index] = d.kind == ParameterKind::continuous ? value : std::round (value);
    }
    return true;
}
} // namespace

juce::String PresetSerializer::presetToText (const Preset& p)
{
    const juce::var object = toVar (p);
    object.getDynamicObject()->setProperty ("format", presetFormat);
    object.getDynamicObject()->setProperty ("version", kVersion);
    return juce::JSON::toString (object);
}

juce::String PresetSerializer::bankToText (const juce::String& bankName, const std::vector<Preset>& presets)
{
    juce::Array<juce::var> list;
    for (const auto& p : presets) list.add (toVar (p));
    juce::DynamicObject::Ptr object = new juce::DynamicObject();
    object->setProperty ("format", bankFormat);
    object->setProperty ("version", kVersion);
    object->setProperty ("name", bankName);
    object->setProperty ("presets", juce::var (list));
    return juce::JSON::toString (juce::var (object.get()));
}

std::vector<Preset> PresetSerializer::fromText (const juce::String& text, juce::String& error)
{
    error.clear();
    juce::var root;
    if (juce::JSON::parse (text, root).failed() || root.getDynamicObject() == nullptr) { error = "The file is damaged or is not a NOISE-80 file."; return {}; }
    const juce::String format = root["format"].toString();
    if (format != presetFormat && format != bankFormat) { error = "This is not a NOISE-80 preset or bank."; return {}; }
    if ((int) root["version"] > kVersion) { error = "This file was made by a newer version of NOISE-80."; return {}; }

    std::vector<Preset> result;
    Preset p;
    if (format == presetFormat) { if (fromVar (root, p)) result.push_back (p); }
    else if (const auto* const list = root["presets"].getArray())
        for (const auto& item : *list) if (fromVar (item, p)) result.push_back (p);
    if (result.empty()) error = "The file contains no usable presets.";
    return result;
}
} // namespace noise80
