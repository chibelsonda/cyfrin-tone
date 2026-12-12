#include "features/presets/EffectPreset.h"

#include "features/effects/delay/DelayTiming.h"

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <limits>
#include <locale>
#include <sstream>

namespace cyfrin
{
namespace
{
constexpr std::string_view header = "CyfrinEffect 1";
constexpr std::array<std::string_view, effectCount> effectIds {
    "gate", "compressor", "drive", "amp", "cabinet", "equalizer", "delay", "reverb", "chorus", "flanger", "phaser",
    "tremolo", "harmonic_tremolo", "vibrato", "rotary", "vibe", "auto_pan", "bucket_brigade", "tape_echo", "ping_pong",
    "reverse_delay", "multi_tap", "ducking_delay", "modulated_delay", "shimmer_delay", "room_reverb", "plate_reverb", "spring_reverb",
    "chamber_reverb", "cathedral_reverb", "ambient_reverb", "shimmer_reverb", "reverse_reverb", "convolution_reverb",
    "graphic_eq", "ten_band_eq", "high_pass", "low_pass", "wah", "auto_wah", "envelope_filter", "resonant_filter", "acoustic_simulator"
};

struct ParameterList
{
    std::array<Param, maxEffectSettings> ids {};
    std::size_t count = 0;

    constexpr void add(Param id) { ids[count++] = id; }
};

constexpr auto presetParameters = []
{
    std::array<ParameterList, effectCount> lists {};
    for (std::size_t i = 0; i < lists.size(); ++i)
    {
        for (auto parameter = index(effectControls[i].first); parameter <= index(effectControls[i].last); ++parameter)
            lists[i].add(static_cast<Param>(parameter));
    }
    auto& amp = lists[static_cast<std::size_t>(Effect::amp)];
    for (const auto id : ampPresetExtras)
        amp.add(id);
    for (const auto& [id, model] : ampModelControls)
        amp.add(id);
    for (std::size_t i = 0; i < lists.size(); ++i)
        if (const auto timing = delayTimingFor(static_cast<Effect>(i)))
        {
            lists[i].add(timing->sync);
            lists[i].add(timing->division);
        }
    return lists;
}();

std::string_view takeLine(std::string_view& text) noexcept
{
    const auto end = text.find('\n');
    auto line = text.substr(0, end);
    text.remove_prefix(end == std::string_view::npos ? text.size() : end + 1);
    if (line.ends_with('\r'))
        line.remove_suffix(1);
    return line;
}

bool validValue(Param id, float value) noexcept
{
    const auto& parameter = parameters[index(id)];
    const auto discrete = isDelayDivision(id) || id == Param::vibeMode || id == Param::pingPongStart
        || id == Param::highPassSlope || id == Param::lowPassSlope || id == Param::envelopeFilterMode || id == Param::resonantFilterMode
        || id == Param::acousticSimulatorVoice || id == Param::ampModel || id == Param::ampBright
        || id == Param::ampCascade || id == Param::ampFat || id == Param::ampSilk || id == Param::ampContour
        || id == Param::ampPad || id == Param::ampNotch || id == Param::ampDeep;
    return std::isfinite(value) && value >= parameter.minimum && value <= parameter.maximum
        && (!parameter.toggle || value == 0.0f || value == 1.0f)
        && (!discrete || value == std::trunc(value));
}
} // namespace

std::span<const Param> effectPresetParameters(Effect effect) noexcept
{
    const auto position = static_cast<std::size_t>(effect);
    if (position >= presetParameters.size())
        return {};
    const auto& list = presetParameters[position];
    return { list.ids.data(), list.count };
}

static bool isValid(const EffectPreset& preset) noexcept
{
    const auto ids = effectPresetParameters(preset.effect);
    if (ids.empty())
        return false;
    for (std::size_t i = 0; i < ids.size(); ++i)
        if (!validValue(ids[i], preset.settings[i]))
            return false;
    return true;
}

std::string encodeEffectPreset(const EffectPreset& preset)
{
    if (!isValid(preset))
        return {};
    std::ostringstream output;
    output.imbue(std::locale::classic());
    output << std::setprecision(std::numeric_limits<float>::max_digits10);
    output << header << '\n' << effectIds[static_cast<std::size_t>(preset.effect)] << '\n';
    const auto ids = effectPresetParameters(preset.effect);
    for (std::size_t i = 0; i < ids.size(); ++i)
        output << parameters[index(ids[i])].id << '=' << preset.settings[i] << '\n';
    return output.str();
}

std::optional<EffectPreset> decodeEffectPreset(std::string_view text)
{
    if (text.size() > effectPresetByteLimit || takeLine(text) != header)
        return std::nullopt;
    const auto effectId = takeLine(text);
    const auto effect = std::find(effectIds.begin(), effectIds.end(), effectId);
    if (effect == effectIds.end())
        return std::nullopt;

    EffectPreset preset { static_cast<Effect>(effect - effectIds.begin()) };
    const auto ids = effectPresetParameters(preset.effect);
    std::array<bool, maxEffectSettings> seen {};
    for (std::size_t i = 0; i < ids.size() && !text.empty(); ++i)
    {
        const auto line = takeLine(text);
        const auto separator = line.find('=');
        if (separator == std::string_view::npos || separator + 1 == line.size())
            return std::nullopt;
        const auto name = line.substr(0, separator);
        const auto id = std::find_if(ids.begin(), ids.end(),
            [name](Param parameter) { return name == parameters[index(parameter)].id; });
        if (id == ids.end())
            return std::nullopt;

        const auto position = static_cast<std::size_t>(id - ids.begin());
        if (seen[position])
            return std::nullopt;
        std::istringstream input { std::string(line.substr(separator + 1)) };
        input.imbue(std::locale::classic());
        auto& target = preset.settings[position];
        if (!(input >> std::noskipws >> target) || !input.eof() || !validValue(*id, target))
            return std::nullopt;
        seen[position] = true;
    }
    if (!text.empty())
        return std::nullopt;
    const auto isAmp = preset.effect == Effect::amp;
    const auto legacyAmp = isAmp
        && std::ranges::none_of(std::span(seen).first(ids.size()).last(ampModelControls.size()),
                                [](bool present) { return present; });
    const auto positionOf = [ids](Param param)
    {
        return static_cast<std::size_t>(std::ranges::find(ids, param) - ids.begin());
    };
    const auto optionalAmpControl = [&](Param control)
    {
        if (control < Param::ampResonance)
            return control == Param::ampBias || (legacyAmp && control >= Param::ampModel);
        const auto owner = std::ranges::find_if(ampModelControls, [control](const auto& binding)
        {
            return binding.first == control;
        });
        if (owner == ampModelControls.end() || ampModelFor(preset.settings[positionOf(Param::ampModel)]) == owner->second)
            return false;
        return std::ranges::none_of(ampModelControls, [&](const auto& binding)
        {
            return binding.second == owner->second && seen[positionOf(binding.first)];
        });
    };
    for (std::size_t i = 0; i < ids.size(); ++i)
    {
        if (seen[i])
            continue;
        const auto control = ids[i];
        if (!isAmp || !optionalAmpControl(control))
            return std::nullopt;
        preset.settings[i] = parameters[index(control)].initial;
    }
    return preset;
}
} // namespace cyfrin
