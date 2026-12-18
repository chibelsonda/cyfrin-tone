#include "core/audio/Engine.h"
#include "core/audio/Spillover.h"

#include <algorithm>

namespace cyfrin
{
bool Engine::Route::operator==(const Route& other) const noexcept
{
    return order == other.order && split == other.split && graph.sameTopology(other.graph) && tailMembers == other.tailMembers
        && latencyMembers == other.latencyMembers && tailRemovals == other.tailRemovals
        && latencyRemovals == other.latencyRemovals;
}

std::array<Engine::SpilloverRange, Engine::RetiringTail::pathCount> Engine::spilloverRanges() const noexcept
{
    const auto& split = activeRoute.split;
    const auto middle = split.before + split.branchA;
    return { SpilloverRange { split.before, middle }, SpilloverRange { middle, split.join() },
             SpilloverRange { split.join(), activeRoute.order.size() } };
}

Engine::SpilloverHandoff Engine::commonSpilloverHandoff(const Route& requested, SpilloverRange outgoing,
                                                       SlotMask candidates, SlotMask equalizers) const noexcept
{
    static_assert(RetiringTail::groupCapacity == SharedSpilloverOutput::capacity);
    const auto outgoingOrder = std::span(activeRoute.order).subspan(outgoing.begin, outgoing.end - outgoing.begin);
    const auto incomingOrder = std::span(requested.order).subspan(requested.split.join());
    const auto shared = activeRoute.split.active()
        ? sharedSpilloverOutput(outgoingOrder, activeRoute.installed, incomingOrder, requested.installed, equalizers)
        : serialSpilloverOutput(outgoingOrder, activeRoute.installed, incomingOrder, requested.installed, equalizers);
    if (shared.members == 0 || (shared.removed & ~candidates) != 0
        || (shared.forked != 0 && retainedSpillover == nullptr))
        return {};

    // The detached portion includes its old compensation up to the handoff. The live suffix must preserve the rest.
    const auto downstreamLatency = [this](const Route& route, Slot slot)
    {
        std::size_t latencySamples = 0;
        for (auto cursor = route.order.rbegin(); cursor != route.order.rend() && *cursor != slot; ++cursor)
            latencySamples += rackStageLatency(*cursor, route.latencyMembers);
        return latencySamples;
    };
    for (auto position = outgoing.begin; position < outgoing.end; ++position)
    {
        const auto slot = activeRoute.order[position];
        const auto stage = index(slot);
        if (shared.removed.test(stage) && requested.tailRemovals[stage] != activeRoute.tailRemovals[stage] + 1u)
            return {};
        if (shared.members.test(stage) && requested.tailRemovals[stage] != activeRoute.tailRemovals[stage])
            return {};
        if (shared.members.test(stage) && !shared.forked.test(stage)
            && downstreamLatency(activeRoute, slot) != downstreamLatency(requested, slot))
            return {};
    }
    if (shared.firstShared == Slot::count)
        return { shared.removed, shared.forked };
    const auto detachedEnd = std::ranges::find(activeRoute.order, shared.firstShared);
    const auto input = std::ranges::find(requested.order, shared.firstShared);
    return { shared.removed, shared.forked, static_cast<std::size_t>(detachedEnd - activeRoute.order.begin()),
             static_cast<std::size_t>(input - requested.order.begin()), shared.equalizers };
}

SlotMask Engine::collectPathTails(const Route& requested, SlotMask removals) noexcept
{
    using Kind = PathGraph::Kind;
    const auto& graph = activeRoute.graph;
    const auto candidates = activeRoute.installed & removals & ~requested.installed & spilloverSlots;
    SlotMask held;
    // Walk from the output back to the first non-tail stage on each path. An earlier
    // split would require duplicating a live send, so stop at each traversed splitter.
    const auto collect = [&](auto&& self, unsigned first, unsigned end, unsigned destination) -> void
    {
        while (end > first)
        {
            const auto node = graph.nodes[--end];
            if (node.kind == Kind::merge)
            {
                const auto group = node.id;
                const auto& timing = paths->timing;
                const auto trim = paths->junctions[group].trim.current;
                for (auto i = graph.find(Kind::split, group) + 1; i < end; i = graph.endOfPath(i))
                {
                    const auto port = graph.nodes[i].id;
                    const auto gain = paths->lanes[port].lastGain;
                    if (gain == Stereo {} || trim == 0)
                        continue;
                    const auto step = pendingReturns.count++;
                    pendingReturns.steps[step] = { Slot::count, destination, port, { gain[0] * trim, gain[1] * trim }, {},
                        timing.end[group] - timing.arrival[port] + graph.strips[port].offset };
                    self(self, i + 1, graph.endOfPath(i), step);
                    if (pendingReturns.count == step + 1)
                        --pendingReturns.count;
                }
                break;
            }
            if (node.kind != Kind::effect || !candidates.test(node.id) || !started[node.id]
                || requested.tailRemovals[node.id] != activeRoute.tailRemovals[node.id] + 1u)
                break;
            held |= slotBit(Slot(node.id));
            pendingReturns.steps[pendingReturns.count] = { Slot(node.id), destination };
            destination = pendingReturns.count++;
        }
    };
    collect(collect, 0, graph.size, TailRoute::output);
    return held;
}

Stereo Engine::renderPathTails() noexcept
{
    auto& graph = retiringTail.graph;
    Stereo output {};
    for (auto i = graph.count; i > 0; --i)
    {
        auto& step = graph.steps[i - 1];
        auto& sum = step.destination == TailRoute::output ? output : graph.steps[step.destination].input;
        const auto signal = step.slot == Slot::count ? paths->lanes[step.port].retired.tick(step.input, step.delay)
                                                    : processSpilloverEffect(step.slot, step.input);
        for (unsigned channel = 0; channel < 2; ++channel)
            sum[channel] += signal[channel] * step.gain[channel];
        step.input = {};
    }
    return output;
}

void Engine::updateSpillover(const Route& requested, unsigned recallRevision, SlotMask removals, SlotMask equalizers,
                             const std::array<Values, bankCount>& settings, bool stereoOutput) noexcept
{
    if (recallRevision != seenTailRecall)
        recallSpilloverEq = equalizers & spilloverEqSlots;
    SlotMask changedEq;
    for (const auto slot : { Slot::equalizer, Slot::equalizer2 })
    {
        auto& previous = lastSpilloverEq[bankOf(slot)];
        const auto controls = spilloverEqControls(settings[bankOf(slot)]);
        if (previous != controls || activeRoute.eqRemovals[bankOf(slot)] != requested.eqRemovals[bankOf(slot)])
            changedEq |= slotBit(slot);
        previous = controls;
    }
    // The callback may have skipped a preset or received automation after the control-side comparison.
    recallSpilloverEq &= ~changedEq;
    if (retiringTail.members != 0)
    {
        const auto reusesHistory = [&](Slot slot)
        {
            const auto stage = index(slot);
            return !retiringTail.forked.test(stage)
                && (requested.installed.test(stage) || requested.tailRemovals[stage] != activeRoute.tailRemovals[stage]);
        };
        const auto reusesPath = [&](const RetiringTail::Path& path)
        {
            return std::ranges::any_of(std::span(path.order).first(path.count), reusesHistory);
        };
        const auto sharedRouteChanged = retiringTail.sharedInput != slotCount
            && (requested != activeRoute || requested.installed != activeRoute.installed);
        const auto reusesGraph = std::ranges::any_of(
            std::span(retiringTail.graph.steps).first(retiringTail.graph.count),
            [&](const auto& step) { return step.slot != Slot::count && reusesHistory(step.slot); });
        if (reusesGraph || sharedRouteChanged || (retiringTail.equalizers & changedEq) != 0
            || std::ranges::any_of(retiringTail.paths, reusesPath))
            clearSpillover();
        else if (recallRevision != seenTailRecall && retiringTail.releaseRemaining == 0)
            retiringTail.releaseRemaining = orderFadeLength;
    }

    SlotMask eligible;
    pendingTailHandoff = {};
    pendingReturns.count = 0;
    const bool carrying = !initial && recallRevision != appliedTailRecall && removals != 0;
    if (carrying && activeRoute.graph.active())
        eligible = collectPathTails(requested, removals);
    else if (carrying)
    {
        const auto candidates = activeRoute.installed & removals & ~requested.installed & spilloverSlots;
        const auto collectSuffix = [&](SpilloverRange range)
        {
            SlotMask suffix;
            std::size_t count = 0;
            for (auto position = range.end; position > range.begin && count < RetiringTail::groupCapacity;)
            {
                const auto slot = activeRoute.order[--position];
                const auto stage = index(slot);
                if (!activeRoute.installed.test(stage))
                    continue;
                // A skipped remove/reinsert cycle must never revive the audio reader's older history.
                if (!candidates.test(stage) || requested.tailRemovals[stage] != activeRoute.tailRemovals[stage] + 1u)
                    break;
                suffix |= slotBit(slot);
                ++count;
            }
            return suffix;
        };
        const auto ranges = spilloverRanges();
        const auto output = ranges[RetiringTail::outputPath];
        eligible = collectSuffix(output);
        if (activeRoute.split.active())
        {
            const auto commonStages = std::span(activeRoute.order).subspan(output.begin, output.end - output.begin);
            const auto canDrainThroughOutput = std::ranges::all_of(commonStages, [&](Slot slot)
            {
                // A branch return can enter the common path when all downstream stages can carry it.
                return !activeRoute.installed.test(index(slot)) || eligible.test(index(slot));
            });
            SlotMask branches;
            for (std::size_t branch = 0; branch < RetiringTail::branchCount; ++branch)
                branches |= collectSuffix(ranges[branch]);
            if (!canDrainThroughOutput && !requested.graph.active())
            {
                const auto handoff = commonSpilloverHandoff(requested, output, candidates, recallSpilloverEq);
                if ((branches | handoff.removed) != 0)
                    pendingTailHandoff = handoff;
            }
            if (canDrainThroughOutput || pendingTailHandoff.incomingStart != slotCount || pendingTailHandoff.forked != 0)
                eligible |= branches;
            eligible |= pendingTailHandoff.removed | pendingTailHandoff.forked;
        }
        else if (candidates != 0 && !requested.graph.active())
        {
            // A serial return can enter an unchanged suffix or finish through an exchanged upstream voice.
            pendingTailHandoff = commonSpilloverHandoff(requested, output, candidates, recallSpilloverEq);
            eligible |= pendingTailHandoff.removed | pendingTailHandoff.forked;
        }
    }
    if (eligible != 0 && (pendingSpillover == 0 || recallRevision != seenTailRecall))
    {
        // Capture the audible outgoing weights before the incoming preset can start changing the mixer.
        pendingSpilloverGain = outputGain.current;
        pendingSpilloverBranchGains = branchMixer.currentGains(abyRouter.currentPosition(branchBlend.current), stereoOutput);
    }
    pendingSpillover = eligible;
    seenTailRecall = recallRevision;
}

void Engine::startSpillover(const std::array<Values, bankCount>& incoming, double bpm) noexcept
{
    if (pendingSpillover == 0)
        return;
    clearSpillover();
    if (pendingReturns.count)
    {
        retiringTail.graph = pendingReturns;
        retiringTail.members = pendingSpillover;
        // Exchange preallocated histories at the zero-wet frame before the new graph resets its taps.
        for (const auto& step : std::span(pendingReturns.steps).first(pendingReturns.count))
            if (step.slot == Slot::count)
            {
                auto& lane = paths->lanes[step.port];
                std::swap(lane.align, lane.retired);
            }
    }
    const auto ranges = spilloverRanges();
    for (std::size_t pathIndex = 0; !pendingReturns.count && pathIndex < ranges.size(); ++pathIndex)
    {
        auto range = ranges[pathIndex];
        auto& path = retiringTail.paths[pathIndex];
        const auto inBranch = pathIndex < RetiringTail::branchCount;
        if (inBranch)
            path.gain = pendingSpilloverBranchGains[pathIndex];
        else
            range.end = pendingTailHandoff.outgoingEnd;
        if (path.gain == Stereo {})
            continue;

        // Branch returns enter the common path at its beginning, including any fixed bypass latency there.
        auto processing = !inBranch && retiringTail.members != 0;
        for (auto position = range.begin; position < range.end; ++position)
        {
            const auto slot = activeRoute.order[position];
            if (pendingSpillover.test(index(slot)) && started[index(slot)])
            {
                if (pendingTailHandoff.forked.test(index(slot)))
                    forkSpilloverStage(slot, path.outgoingSends[path.count], incoming[bankOf(slot)], bpm);
                retiringTail.members |= slotBit(slot);
                path.order[path.count++] = slot;
                processing = true;
            }
            else if (processing)
            {
                const auto delay = rackStageLatency(slot, activeRoute.latencyMembers);
                path.delays[path.count] += delay;
                path.totalDelay += delay;
            }
        }
        if (inBranch && path.count != 0)
        {
            const auto delay = splitDelay[pathIndex] + splitDelay[2];
            path.delays[path.count] += delay;
            path.totalDelay += delay;
        }
    }
    if (retiringTail.members != 0)
    {
        // Time bounds are in seconds so the same release applies at every supported sample rate.
        retiringTail.remaining = static_cast<std::size_t>(4.0 * sampleRate);
        retiringTail.fadeOutFrames = static_cast<std::size_t>(0.12 * sampleRate);
        retiringTail.sharedInput = pendingTailHandoff.incomingStart;
        retiringTail.equalizers = pendingTailHandoff.equalizers;
        // A return entering retained effects is part of the incoming rig and gets its output gain there.
        retiringTail.outputGain = retiringTail.sharedInput == slotCount ? pendingSpilloverGain : 1.0f;
    }
    pendingSpillover = {};
}

void Engine::forkSpilloverStage(Slot slot, Smoother& outgoingSend, const Values& incoming, double bpm) noexcept
{
    const auto stage = index(slot);
    const auto effect = effectOf(slot);
    auto& bank = banks[bankOf(slot)];
    outgoingSend = enabled[stage];
    if (effect == Effect::convolutionReverb)
    {
        auto& voice = bank.convolution;
        auto& asset = voice.resource.current();
        std::swap(asset.active, asset.spare);
        asset.active->configure(incoming, true);
        if (voice.resource.replacement() != nullptr)
            retiringTail.releaseRemaining = orderFadeLength;
    }
    else
    {
        auto& active = bank.timeEffects;
        active.exchange(effect, (*retainedSpillover)[bankOf(slot)]);
        active.configure(effect, incoming, bpm, true);
    }
    const auto enable = effectSwitches[static_cast<std::size_t>(effect)];
    enabled[stage].setImmediate(param(incoming, enable));
    started[stage] = enabled[stage].target > 0.0f;
    retiringTail.forked |= slotBit(slot);
}

Stereo Engine::renderSpilloverPath(std::size_t pathIndex, Stereo signal) noexcept
{
    auto& path = retiringTail.paths[pathIndex];
    for (std::size_t stage = 0; stage <= path.count; ++stage)
    {
        const auto delay = path.delays[stage];
        if (delay != 0)
        {
            for (std::size_t channel = 0; channel < signal.size(); ++channel)
            {
                auto& history = spilloverAlignment[pathIndex][stage][channel];
                const auto delayed = history.readSample(delay);
                history.push(signal[channel]);
                signal[channel] = delayed;
            }
        }
        if (stage < path.count)
        {
            const auto slot = path.order[stage];
            if (retiringTail.forked.test(index(slot)))
            {
                const auto send = path.outgoingSends[stage].next();
                const auto effect = effectOf(slot);
                signal = effect == Effect::convolutionReverb ? renderForkedConvolution(slot, signal, send)
                    : (*retainedSpillover)[bankOf(slot)].process(effect, signal, send);
            }
            else
                signal = processSpilloverEffect(slot, signal);
        }
    }
    return signal;
}

Stereo Engine::processSpillover() noexcept
{
    const auto age = retiringTail.age++;
    const auto fadeIn = [age](std::size_t delay)
    {
        const auto audibleAge = age - std::min(age, delay);
        return static_cast<float>(std::min(audibleAge, static_cast<std::size_t>(orderFadeLength)))
            / static_cast<float>(orderFadeLength);
    };

    constexpr auto outputIndex = RetiringTail::outputPath;
    const auto& output = retiringTail.paths[outputIndex];
    const auto usesCommonPath = output.count != 0 || output.totalDelay != 0;
    Stereo sum {};
    if (retiringTail.graph.count)
    {
        sum = renderPathTails();
        for (auto& channel : sum)
            channel *= fadeIn(0);
    }
    for (std::size_t branch = 0; branch < RetiringTail::branchCount; ++branch)
    {
        const auto& path = retiringTail.paths[branch];
        if (path.count == 0)
            continue;
        const auto signal = renderSpilloverPath(branch, {});
        const auto weight = usesCommonPath ? 1.0f : fadeIn(path.totalDelay);
        for (std::size_t channel = 0; channel < signal.size(); ++channel)
            sum[channel] += signal[channel] * path.gain[channel] * weight;
    }
    if (usesCommonPath)
    {
        // The outgoing mixer feeds one shared processor chain. Fade its return after processing so its history receives the full send.
        sum = renderSpilloverPath(outputIndex, sum);
        const auto weight = fadeIn(output.totalDelay);
        for (auto& sample : sum)
            sample *= weight;
    }

    const auto fadeOut = static_cast<float>(std::min(retiringTail.remaining - 1, retiringTail.fadeOutFrames))
        / static_cast<float>(retiringTail.fadeOutFrames);
    const auto releasing = retiringTail.releaseRemaining != 0;
    // Multiply the release by the existing envelope so an urgent recall never raises a fading tail.
    const auto release = releasing ? static_cast<float>(--retiringTail.releaseRemaining) / orderFadeLength : 1.0f;
    const auto gain = fadeOut * release * retiringTail.outputGain;
    if (--retiringTail.remaining == 0 || (releasing && retiringTail.releaseRemaining == 0))
        clearSpillover();
    return { sum[0] * gain, sum[1] * gain };
}

void Engine::clearSpillover() noexcept
{
    for (const auto& step : std::span(retiringTail.graph.steps).first(retiringTail.graph.count))
        if (step.slot != Slot::count)
        {
            resetTail(step.slot);
            started[index(step.slot)] = false;
        }
    for (const auto& path : retiringTail.paths)
        for (std::size_t i = 0; i < path.count; ++i)
        {
            const auto slot = path.order[i];
            if (retiringTail.forked.test(index(slot)))
            {
                const auto effect = effectOf(slot);
                if (effect == Effect::convolutionReverb)
                    clearForkedConvolution(slot);
                else
                    (*retainedSpillover)[bankOf(slot)].reset(effect);
            }
            else
            {
                resetTail(slot);
                started[index(slot)] = false;
            }
        }
    for (auto& path : spilloverAlignment)
        for (auto& stage : path)
            for (auto& channel : stage)
                channel.reset();
    retiringTail = {};
}

Stereo Engine::processSpilloverEffect(Slot slot, Stereo input) noexcept
{
    if (effectOf(slot) == Effect::convolutionReverb)
        return renderConvolution(slot, input);
    return banks[bankOf(slot)].timeEffects.process(effectOf(slot), input, enabled[index(slot)].next());
}
} // namespace cyfrin
