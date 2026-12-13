#include "apps/plugin/Processor.h"

namespace cyfrin
{
LiveScenes Processor::liveScenes() const
{
    const std::scoped_lock lock(assets);
    return scenes;
}

LiveScene Processor::captureLiveScene(SlotMask installed) const noexcept
{
    LiveScene scene { installed, {} };
    for (const auto slot : defaultRackOrder)
        if (installed.test(index(slot)) && effectEnabled(slot))
            scene.enabled |= slotBit(slot);
    return scene;
}

bool Processor::matchesLiveScene(const LiveScene& scene, SlotMask installed) const noexcept
{
    const auto common = scene.captured & installed;
    return common != 0 && captureLiveScene(common).enabled == (scene.enabled & common);
}

bool Processor::storeLiveScene(std::size_t index)
{
    const auto installed = routing.state().chain.included;
    if (index >= LiveScenes::capacity || installed == 0)
        return false;

    {
        const std::scoped_lock lock(assets);
        scenes.slots[index] = captureLiveScene(installed);
        scenes.selected = index;
    }
    updateHostDisplay(ChangeDetails{}.withNonParameterStateChanged(true));
    return true;
}

void Processor::clearLiveScene(std::size_t index)
{
    {
        const std::scoped_lock lock(assets);
        if (index >= scenes.slots.size() || !scenes.slots[index])
            return;
        scenes.slots[index].reset();
        if (scenes.selected == index)
            scenes.selected.reset();
    }
    updateHostDisplay(ChangeDetails{}.withNonParameterStateChanged(true));
}

bool Processor::recallLiveScene(std::size_t sceneIndex)
{
    if (sceneIndex >= LiveScenes::capacity)
        return false;
    const std::scoped_lock writer(sceneWriter);
    const auto scene = liveScenes().slots[sceneIndex];
    if (!scene)
        return false;

    const auto installed = routing.state().chain.included;
    const auto common = scene->captured & installed;
    if (common == 0)
        return false;

    {
        // Publish a complete target for any audio block that overlaps the individual automation updates.
        auto target = captureLiveScene(installed);
        target.enabled = (target.enabled & ~common) | (scene->enabled & common);
        sceneTarget.publish(target);
        sceneRevision.fetch_add(1, std::memory_order_acq_rel);
        const juce::ScopeGuard finished { [this] { sceneRevision.fetch_add(1, std::memory_order_release); } };
        for (const auto slot : defaultRackOrder)
            if (common.test(index(slot)))
                setParameterValue(effectSwitches[static_cast<std::size_t>(effectOf(slot))],
                                  scene->enabled.test(index(slot)) ? 1.0f : 0.0f, isDuplicate(slot));
    }
    const std::scoped_lock lock(assets);
    scenes.selected = sceneIndex;
    return true;
}
} // namespace cyfrin
