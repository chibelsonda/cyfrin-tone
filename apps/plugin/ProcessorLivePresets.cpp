#include "apps/plugin/Processor.h"
#include "core/audio/Spillover.h"
#include "features/midi/MidiSwitches.h"
#include "features/presets/EffectPreset.h"

#include <algorithm>
#include <span>
#include <cmath>
#include <utility>

namespace cyfrin
{
namespace
{
// The speculative budget uses the supported capture-rate ceiling to bound resampled IR storage.
constexpr double maximumPreloadRate = 192000.0;
} // namespace

void Processor::preloadLivePreset(std::optional<PresetReference> preset)
{
    if (livePreload == nullptr)
        return;
    std::optional<LivePresetPreload::Request> request;
    {
        const std::scoped_lock lock(assets);
        if (preset && rate > 0 && rate <= maximumPreloadRate)
            request.emplace(LivePresetPreload::Request { std::move(*preset), rate, cabinetMode.selected });
    }
    livePreload->request(std::move(request), [this](const auto& upcoming) { return resolveLivePreset(upcoming); });
}

bool Processor::livePresetPreloaded(const PresetReference& preset) const
{
    const std::scoped_lock lock(assets);
    return livePreload != nullptr && livePreload->ready({ preset, rate, cabinetMode.selected });
}

LivePresetPreload::Plan Processor::resolveLivePreset(const LivePresetPreload::Request& request)
{
    LivePresetPreload::Plan plan;
    if (const auto* file = std::get_if<juce::File>(&request.preset))
    {
        if (!readPresetFile(*file, StateUse::validate, &plan))
            return {};
    }
    else
    {
        const auto& id = std::get<juce::String>(request.preset);
        const auto preset = std::ranges::find_if(factoryCatalog, [&id](const Preset& candidate)
        {
            return id == juce::String::fromUTF8(candidate.id);
        });
        if (preset != factoryCatalog.end())
        {
            plan.mode = request.factoryMode;
            // Factory recall can keep an existing custom cabinet. The ordinary asset request decides whether to claim this one.
            plan.sources.push_back({ Slot::cabinet, {}, CabinetVoicing { preset->cabinet, preset->microphone } });
        }
    }
    return plan;
}

TailRecall Processor::presetTailRecall() const noexcept
{
    return midiSwitches != nullptr && midiSwitches->isLiveEnabled() && liveTailMode() == LiveTailMode::keepMatching
        ? TailRecall::carry : TailRecall::clear;
}

Processor::LivePresetTailPlan Processor::planLivePresetTails(const RackChain& incoming,
    const std::array<Values, bankCount>& targets, double incomingTempo, SlotMask changingReverbs) const
{
    if (midiSwitches == nullptr || !midiSwitches->isLiveEnabled())
        return {};

    const auto outgoing = routing.state().chain;
    // The routing publisher marks removals independently of this shared-slot comparison.
    const auto shared = outgoing.included & incoming.included & spilloverSlots;
    if (liveTailMode() == LiveTailMode::clear)
        return { shared, {}, {} };

    LivePresetTailPlan plan;
    const auto removed = outgoing.included & ~incoming.included & spilloverSlots;
    const std::array current { values(), duplicateValues() };
    const std::array next { bounded(targets[0]), bounded(targets[1]) };
    if (removed != 0)
        for (const auto slot : { Slot::equalizer, Slot::equalizer2 })
            if (outgoing.contains(slot) && incoming.contains(slot)
                && spilloverEqControls(current[bankOf(slot)]) == spilloverEqControls(next[bankOf(slot)]))
                plan.equalizers |= slotBit(slot);
    if (shared == 0)
        return plan;

    const auto outgoingSplit = outgoing.renderSection();
    const auto outgoingOrder = std::span(outgoing.order);
    const auto endsWithRemovedTail = [&](std::size_t begin, std::size_t end)
    {
        for (auto position = end; position > begin;)
        {
            const auto slot = outgoing.order[--position];
            if (outgoing.contains(slot))
                return removed.test(index(slot));
        }
        return false;
    };
    const auto middle = outgoingSplit.before + outgoingSplit.branchA;
    const auto removedBranchEffect = endsWithRemovedTail(outgoingSplit.before, middle)
        || endsWithRemovedTail(middle, outgoingSplit.join());
    const auto incomingOutput = std::span(incoming.order).subspan(incoming.renderSection().join());
    const auto common = outgoingSplit.active()
        ? sharedSpilloverOutput(outgoingOrder.subspan(outgoingSplit.join()), outgoing.included, incomingOutput, incoming.included,
                               plan.equalizers)
        : serialSpilloverOutput(outgoingOrder, outgoing.included, incomingOutput, incoming.included, plan.equalizers);
    // Removing a branch or an earlier effect can shift an otherwise unchanged retained stage.
    const auto feedsCommon = removedBranchEffect || common.removed != 0;

    const auto previousTempo = localTempo.load(std::memory_order_relaxed);
    const auto tempo = std::isfinite(incomingTempo) ? std::clamp(incomingTempo, minimumTempo, maximumTempo)
                                                  : static_cast<double>(previousTempo);
    for (const auto slot : defaultRackOrder)
    {
        if (!shared.test(index(slot)))
            continue;
        const auto effect = effectOf(slot);
        const auto bank = bankOf(slot);
        const auto timing = delayTimingFor(effect);
        const auto retimed = timing && param(current[bank], timing->sync) >= 0.5f
            && !juce::approximatelyEqual(previousTempo, static_cast<float>(tempo));
        const auto controlsChanged = std::ranges::any_of(effectPresetParameters(effect), [&](Param id)
        {
            return !juce::approximatelyEqual(param(current[bank], id), param(next[bank], id));
        });
        const auto commonReturn = !outgoing.graph.active() && !incoming.graph.active()
            && feedsCommon && common.members.test(index(slot));
        const auto power = effectSwitches[static_cast<std::size_t>(effect)];
        // A bypassed common stage would send the branch repeat dry instead of processing it at its old timing.
        const auto wasOn = param(current[bank], power) >= 0.5f;
        const auto willBeOn = param(next[bank], power) >= 0.5f;
        const auto bypassChanged = commonReturn && wasOn != willBeOn;
        const auto routeChanged = !outgoing.graph.sameTopology(incoming.graph) || outgoing.parallel != incoming.parallel
            || outgoing.visiblePosition(slot) != incoming.visiblePosition(slot);
        if ((routeChanged && !commonReturn) || controlsChanged || bypassChanged || retimed
            || (commonReturn && changingReverbs.test(index(slot))))
            plan.reset |= slotBit(slot);
        else if (commonReturn && effect == Effect::convolutionReverb)
            plan.keepReverbAssets |= slotBit(slot);
    }
    return plan;
}
} // namespace cyfrin
