#include "features/presets/LiveScenes.h"

#include "core/graph/SignalRouting.h"

#include <string_view>

namespace cyfrin
{
namespace
{
constexpr std::array sceneAttributes { "liveSceneA", "liveSceneB", "liveSceneC", "liveSceneD" };
static_assert(sceneAttributes.size() == LiveScenes::capacity);

std::optional<LiveScene> decodeScene(std::string_view text)
{
    const auto separator = text.find('/');
    if (separator == std::string_view::npos)
        return {};
    const auto captured = SignalRouting::decodeMembership(text.substr(0, separator), allSlots);
    if (!captured || *captured == 0)
        return {};
    if (const auto enabled = SignalRouting::decodeMembership(text.substr(separator + 1), *captured))
        return LiveScene { *captured, *enabled };
    return {};
}
} // namespace

void LiveScenes::write(juce::XmlElement& rig) const
{
    for (std::size_t i = 0; i < slots.size(); ++i)
        if (const auto& scene = slots[i])
            rig.setAttribute(sceneAttributes[i], juce::String(SignalRouting::encodeMembership(scene->captured)
                                               + "/" + SignalRouting::encodeMembership(scene->enabled)));
}

LiveScenes LiveScenes::read(const juce::XmlElement& rig)
{
    LiveScenes scenes {};
    for (std::size_t i = 0; i < scenes.slots.size(); ++i)
        scenes.slots[i] = decodeScene(rig.getStringAttribute(sceneAttributes[i]).toStdString());
    return scenes;
}

void applySceneSwitches(const LiveScene& scene, SlotMask installed, Values& primary, Values& duplicate) noexcept
{
    const auto included = scene.captured & installed;
    for (const auto slot : defaultRackOrder)
        if (included.test(index(slot)))
        {
            const auto parameter = effectSwitches[static_cast<std::size_t>(effectOf(slot))];
            auto& settings = isDuplicate(slot) ? duplicate : primary;
            settings[index(parameter)] = scene.enabled.test(index(slot)) ? 1.0f : 0.0f;
        }
}
} // namespace cyfrin
