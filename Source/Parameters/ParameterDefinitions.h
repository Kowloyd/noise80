#pragma once
// The single list of all parameters: IDs, ranges, defaults, units and the engine value each one drives.
// Plain C++, so presets, Random, the GUI and the tests can use it without a plugin instance.
#include "../DSP/EngineParams.h"
#include <functional>
#include <string>
#include <vector>

namespace noise80
{
enum class ParameterKind { continuous, toggle, choice, integer };
enum class ParameterUnit { none, percent, decibels, cents, semitones, hertz, seconds, milliseconds, degrees, pan, note };
/** Used by Random and Lock. Technical parameters are never randomised. */
enum class ParameterSection { layer, noise, filter, envelope, modulation, performance, ring, effects, technical };

struct ParameterDefinition
{
    std::string id, name, group;            // group: "Upper", "Lower" or "Global"
    ParameterKind kind = ParameterKind::continuous;
    ParameterUnit unit = ParameterUnit::none;
    ParameterSection section = ParameterSection::layer;
    float minimum = 0.0f, maximum = 1.0f, defaultValue = 0.0f;
    float centre = 0.0f;                    // value at the middle of the control; equal to minimum = linear
    std::vector<std::string> choices;       // the index is saved in projects: append only, never reorder
    std::function<void (dsp::EngineParams&, float)> apply;
};

/** Built once. Order is the order shown by hosts and never changes for existing entries. */
const std::vector<ParameterDefinition>& parameterDefinitions();
/** Index into the list, or -1. */
int findParameter (const std::string& id);
/** The initial sound. */
dsp::EngineParams defaultEngineParams();

/** "1.25 kHz", "-6.0 dB", "R 30" ... and back. parseValue returns false for text it cannot read. */
std::string formatValue (const ParameterDefinition&, float value);
bool parseValue (const ParameterDefinition&, const std::string& text, float& value);

/** Version of the state and preset format. */
inline constexpr int kStateVersion = 1;
} // namespace noise80
