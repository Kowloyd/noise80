#include "ParameterState.h"

namespace noise80
{
namespace
{
constexpr int kVersionHint = 1;         // AU: raise only for parameters added after the first release

std::unique_ptr<juce::RangedAudioParameter> makeParameter (const ParameterDefinition& d)
{
    const juce::ParameterID id (juce::String (d.id), kVersionHint);
    const juce::String name (d.name);
    // Definitions live in a static list, so a pointer to one stays valid for the whole session.
    const ParameterDefinition* const def = &d;

    switch (d.kind)
    {
        case ParameterKind::toggle:
            return std::make_unique<juce::AudioParameterBool> (id, name, d.defaultValue >= 0.5f);

        case ParameterKind::choice:
        {
            juce::StringArray names;
            for (const auto& c : d.choices) names.add (juce::String (c));
            return std::make_unique<juce::AudioParameterChoice> (id, name, names, (int) d.defaultValue);
        }

        case ParameterKind::integer:
            return std::make_unique<juce::AudioParameterInt> (id, name, (int) d.minimum, (int) d.maximum, (int) d.defaultValue,
                juce::AudioParameterIntAttributes()
                    .withStringFromValueFunction ([def] (int v, int) { return juce::String (formatValue (*def, (float) v)); })
                    .withValueFromStringFunction ([def] (const juce::String& t)
                    {
                        float v = def->defaultValue;
                        parseValue (*def, t.toStdString(), v);
                        return juce::roundToInt (v);
                    }));

        case ParameterKind::continuous: break;
    }

    juce::NormalisableRange<float> range (d.minimum, d.maximum);
    if (d.centre > d.minimum) range.setSkewForCentre (d.centre);
    return std::make_unique<juce::AudioParameterFloat> (id, name, range, d.defaultValue,
        juce::AudioParameterFloatAttributes()
            .withStringFromValueFunction ([def] (float v, int) { return juce::String (formatValue (*def, v)); })
            .withValueFromStringFunction ([def] (const juce::String& t)
            {
                float v = def->defaultValue;
                parseValue (*def, t.toStdString(), v);
                return v;
            }));
}
} // namespace

juce::AudioProcessorValueTreeState::ParameterLayout ParameterState::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    std::unique_ptr<juce::AudioProcessorParameterGroup> group;
    std::string current;
    for (const auto& d : parameterDefinitions())
    {
        if (d.group != current)
        {
            if (group != nullptr) layout.add (std::move (group));
            current = d.group;
            group = std::make_unique<juce::AudioProcessorParameterGroup> (juce::String (current).toLowerCase(), juce::String (current), "|");
        }
        group->addChild (makeParameter (d));
    }
    if (group != nullptr) layout.add (std::move (group));
    return layout;
}

ParameterState::ParameterState (juce::AudioProcessor& p) : tree (p, &undo, "PARAMETERS", createLayout())
{
    const auto& all = parameterDefinitions();
    parameters.reserve (all.size());
    values.reserve (all.size());
    for (const auto& d : all)
    {
        const juce::String id (d.id);
        parameters.push_back (tree.getParameter (id));
        values.push_back (tree.getRawParameterValue (id));
        jassert (parameters.back() != nullptr && values.back() != nullptr);
    }
}

void ParameterState::read (dsp::EngineParams& p) const noexcept
{
    const auto& all = parameterDefinitions();
    for (size_t i = 0; i < all.size(); ++i)
        all[i].apply (p, values[i]->load (std::memory_order_relaxed));
}

std::unique_ptr<juce::XmlElement> ParameterState::toXml() const
{
    auto root = std::make_unique<juce::XmlElement> (rootTag());
    root->setAttribute ("version", kStateVersion);
    auto* const list = root->createNewChildElement ("PARAMETERS");
    const auto& all = parameterDefinitions();
    for (size_t i = 0; i < all.size(); ++i)
        list->setAttribute (juce::Identifier (juce::String (all[i].id)),
                            juce::String ((double) parameters[i]->convertFrom0to1 (parameters[i]->getValue()), 9));
    return root;
}

bool ParameterState::fromXml (const juce::XmlElement& root)
{
    const auto* const list = root.getChildByName ("PARAMETERS");
    if (! root.hasTagName (rootTag()) || list == nullptr) return false;
    const auto& all = parameterDefinitions();
    for (size_t i = 0; i < all.size(); ++i)
    {
        const double stored = list->getDoubleAttribute (juce::String (all[i].id), (double) all[i].defaultValue);
        const float v = std::isfinite (stored) ? std::clamp ((float) stored, all[i].minimum, all[i].maximum) : all[i].defaultValue;
        parameters[i]->setValueNotifyingHost (parameters[i]->convertTo0to1 (v));
    }
    return true;
}
} // namespace noise80
