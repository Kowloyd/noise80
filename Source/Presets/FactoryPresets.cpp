#include "FactoryPresets.h"
#include <cstdlib>
#include <sstream>

namespace noise80
{
namespace
{
struct BankText { const char* category; const char* text; };
const BankText bankTexts[] = {
#include "FactoryBank.inc"
};

std::vector<std::string> split (const std::string& s, char separator)
{
    std::vector<std::string> parts;
    std::string part;
    std::istringstream in (s);
    while (std::getline (in, part, separator)) parts.push_back (part);
    return parts;
}

class Reader
{
public:
    Reader (std::vector<std::string>& e) : errors (e) {}
    Preset preset;

    void line (const std::string& text)
    {
        std::istringstream in (text);
        std::string section, token;
        in >> section;
        if (section != "u" && section != "l" && section != "g") { fail ("unknown section '" + section + "'"); return; }
        prefix = section == "g" ? "" : section + "_";
        while (in >> token) read (token);
    }

private:
    void read (const std::string& token)
    {
        if (token == "copy" && prefix == "l_") { copyUpperToLower(); return; }
        const size_t eq = token.find ('=');
        if (eq == std::string::npos) { fail ("cannot read '" + token + "'"); return; }
        const std::string key = token.substr (0, eq), value = token.substr (eq + 1);

        if (key == "amp") return group (value, { "a_a", "a_d", "a_s", "a_r" });
        if (key == "lpe") return group (value, { "le_il", "le_al", "le_a", "le_d", "le_r" });
        if (key == "hpe") return group (value, { "he_il", "he_al", "he_a", "he_d", "he_r" });
        if (key == "lp")  return group (value, { "lp_cut", "lp_res", "lp_key", "lp_env" });
        if (key == "hp")  return group (value, { "hp_cut", "hp_res", "hp_key", "hp_env" });
        if (key.size() == 2 && key[0] == 'm' && key[1] >= '1' && key[1] <= '8') return slot (key, value);
        if (key == "leveling") return set ("level", value);
        set (key, value);
    }

    void group (const std::string& value, const std::vector<std::string>& ids)
    {
        const auto parts = split (value, ',');
        if (parts.size() != ids.size()) { fail ("wrong number of values in '" + value + "'"); return; }
        for (size_t i = 0; i < ids.size(); ++i) set (ids[i], parts[i]);
    }

    void slot (const std::string& key, const std::string& value)
    {
        const size_t arrow = value.find ('>'), colon = value.find (':');
        if (arrow == std::string::npos || colon == std::string::npos || colon < arrow) { fail ("cannot read '" + value + "'"); return; }
        const auto tail = split (value.substr (colon + 1), ':');
        set (key + "_src", value.substr (0, arrow));
        set (key + "_dst", value.substr (arrow + 1, colon - arrow - 1));
        set (key + "_amt", tail[0]);
        set (key + "_pol", tail.size() > 1 && tail[1] == "bi" ? "bipolar" : "unipolar");
    }

    void set (const std::string& id, std::string text)
    {
        const int index = findParameter (prefix + id);
        if (index < 0) { fail ("no parameter '" + prefix + id + "'"); return; }
        if (! isPresetParameter (index)) { fail ("'" + prefix + id + "' is not part of a preset"); return; }
        const auto& d = parameterDefinitions()[(size_t) index];
        std::replace (text.begin(), text.end(), '_', ' ');
        float v = 0.0f;
        if (d.choices.empty())
        {
            // Plain numbers in the parameter's own unit. Out of range is an error, not something to clamp.
            char* end = nullptr;
            v = std::strtof (text.c_str(), &end);
            if (end == text.c_str() || *end != 0 || v < d.minimum || v > d.maximum) { fail ("'" + d.id + "' cannot be '" + text + "'"); return; }
        }
        else if (! parseValue (d, text, v)) { fail ("'" + d.id + "' has no choice '" + text + "'"); return; }
        preset.values[(size_t) index] = v;
    }

    void copyUpperToLower()
    {
        const auto& all = parameterDefinitions();
        for (size_t i = 0; i < all.size(); ++i)
            if (all[i].id.compare (0, 2, "u_") == 0)
                preset.values[(size_t) findParameter ("l_" + all[i].id.substr (2))] = preset.values[i];
    }

    void fail (const std::string& message) { errors.push_back (preset.name + ": " + message); }

    std::vector<std::string>& errors;
    std::string prefix;
};

struct Bank
{
    std::vector<Preset> presets;
    std::vector<std::string> errors;
    Bank()
    {
        for (const auto& b : bankTexts)
            for (auto& p : parsePresetText (b.category, b.text, errors)) presets.push_back (std::move (p));
    }
};
const Bank& bank() { static const Bank b; return b; }
} // namespace

bool isPresetParameter (int index)
{
    const auto& id = parameterDefinitions()[(size_t) index].id;
    return id != "vol" && id != "tune" && id != "mpe_on" && id != "mpe_range";
}

std::vector<float> defaultValues()
{
    std::vector<float> v;
    for (const auto& d : parameterDefinitions()) v.push_back (d.defaultValue);
    return v;
}

const std::vector<std::string>& presetCategories()
{
    static const std::vector<std::string> names = []
    {
        std::vector<std::string> n;
        for (const auto& b : bankTexts) n.emplace_back (b.category);
        return n;
    }();
    return names;
}

std::vector<Preset> parsePresetText (const std::string& category, const std::string& text, std::vector<std::string>& errors)
{
    std::vector<Preset> result;
    std::istringstream in (text);
    std::string row;
    Reader reader (errors);
    const auto finish = [&] { if (! reader.preset.name.empty()) result.push_back (reader.preset); };
    while (std::getline (in, row))
    {
        while (! row.empty() && (row.back() == '\r' || row.back() == ' ')) row.pop_back();
        if (row.empty()) continue;
        if (row[0] == '@')
        {
            finish();
            reader.preset = { row.substr (2), category, defaultValues() };
        }
        else if (! reader.preset.name.empty()) reader.line (row);
    }
    finish();
    return result;
}

const std::vector<Preset>& factoryPresets() { return bank().presets; }
const std::vector<std::string>& factoryPresetErrors() { return bank().errors; }
} // namespace noise80
