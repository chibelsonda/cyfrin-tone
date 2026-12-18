#include "features/midi/MidiSwitches.h"

#include <algorithm>
#include <charconv>
#include <span>
#include <utility>

namespace cyfrin
{
namespace
{
using Binding = MidiSwitches::Binding;
using Kind = MidiSwitches::Kind;

constexpr unsigned bindingBits = 14;
constexpr unsigned bindingMask = (1u << bindingBits) - 1;
constexpr unsigned loopTargets = static_cast<unsigned>(MidiSwitches::Target::rigBypass);
constexpr auto switchTargets = MidiSwitches::switchCount;
constexpr auto firstAby = static_cast<unsigned>(MidiSwitches::Target::firstAby);
constexpr auto firstLive = static_cast<unsigned>(MidiSwitches::Target::livePrevious);
constexpr auto firstLiveScene = static_cast<unsigned>(MidiSwitches::Target::firstLiveScene);
constexpr auto firstRecorder = static_cast<unsigned>(MidiSwitches::Target::recorderRecord);
constexpr std::array liveSteps { "previous", "next" };
constexpr std::array liveScenes { "a", "b", "c", "d" };
static_assert(firstLiveScene - firstLive == liveSteps.size());
constexpr std::array recorderActionIds { "record", "play", "pause", "stop", "loop", "arm",
                                      "previous-take", "next-take", "metronome", "tap-tempo",
                                      "keep", "favorite", "retry", "marker" };
static_assert(firstRecorder - firstLiveScene == liveScenes.size());
static_assert(MidiSwitches::targetCount - firstRecorder == recorderActionIds.size());

bool overlaps(Binding first, Binding second) noexcept
{
    return first.kind != Kind::none && first.kind == second.kind && first.number == second.number
        && (first.channel == 0 || second.channel == 0 || first.channel == second.channel);
}

Binding midiInput(juce::MidiMessageMetadata event) noexcept
{
    if (event.numBytes != 3 || event.data[1] >= 128 || event.data[2] >= 128)
        return {};

    const auto message = event.data[0] & 0xf0;
    const auto channel = (event.data[0] & 0x0f) + 1;
    if (message == 0xb0 && event.data[1] != 102)
        return { Kind::controller, event.data[1], channel };
    if (message == 0x90 && event.data[2] > 0)
        return { Kind::note, event.data[1], channel };
    return {};
}

bool expressionInput(Binding input) noexcept
{
    return input.kind == Kind::controller && input.number != 0 && input.number != 32 && input.number < 120;
}
} // namespace

MidiSwitches::MidiSwitches()
{
    resetLooper();
}

MidiSwitches::Binding MidiSwitches::decode(Encoded data) noexcept
{
    return { static_cast<Kind>(data >> 12), data & 0x7f, (data >> 7) & 0x1f };
}

MidiSwitches::Encoded MidiSwitches::encode(Binding value) noexcept
{
    return static_cast<Encoded>((static_cast<unsigned>(value.kind) << 12)
        | (static_cast<unsigned>(value.channel) << 7) | static_cast<unsigned>(value.number));
}

MidiSwitches::Binding MidiSwitches::binding(Target target) const noexcept
{
    return number(target) < targetCount ? decode(assignments[number(target)].load(std::memory_order_relaxed)) : Binding{};
}

MidiSwitches::Target MidiSwitches::learning() const noexcept
{
    const auto armed = learnRequest.load(std::memory_order_relaxed) >> bindingBits;
    return armed > 0 ? static_cast<Target>(armed - 1) : Target::none;
}

void MidiSwitches::learn(Target target) noexcept
{
    if (target >= Target::livePrevious && target < Target::recorderRecord && !isLiveEnabled())
        return;
    if (isRecorderAction(target) && (recorderActions.session.load(std::memory_order_relaxed) & 1u) == 0)
        return;
    learnRequest.store(number(target) < targetCount ? (number(target) + 1) << bindingBits : 0, std::memory_order_relaxed);
}

void MidiSwitches::cancelLooperLearn() noexcept
{
    cancelUncapturedLearn(Target::loopAdvance, Target::rigBypass);
}

void MidiSwitches::cancelUncapturedLearn(Target first, Target end) noexcept
{
    auto request = learnRequest.load(std::memory_order_relaxed);
    const auto armed = request >> bindingBits;
    if (armed > number(first) && armed <= number(end) && (request & bindingMask) == 0)
        learnRequest.compare_exchange_strong(request, 0, std::memory_order_relaxed);
}

void MidiSwitches::setLiveEnabled(bool enabled) noexcept
{
    setWorkspaceEnabled(liveActions, enabled, Target::livePrevious, Target::recorderRecord);
}

void MidiSwitches::setRecorderEnabled(bool enabled) noexcept
{
    setWorkspaceEnabled(recorderActions, enabled, Target::recorderRecord, Target::none);
}

void MidiSwitches::setWorkspaceEnabled(ActionQueue& queue, bool enabled, Target first, Target end) noexcept
{
    const auto session = queue.session.load(std::memory_order_relaxed);
    if (((session & 1u) != 0) == enabled)
        return;

    queue.session.store(session + 1, std::memory_order_relaxed);
    if (!enabled)
    {
        cancelUncapturedLearn(first, end);
        const auto discard = queue.fifo.read(queue.fifo.getNumReady());
    }
}

void MidiSwitches::queueAction(ActionQueue& queue, Binding input, Target first, Target end) noexcept
{
    const auto session = queue.session.load(std::memory_order_relaxed);
    if ((session & 1u) == 0)
        return;

    for (auto i = number(first); i < number(end); ++i)
    {
        const auto assigned = assignments[i].load(std::memory_order_relaxed);
        if (!overlaps(decode(assigned), input))
            continue;
        const auto write = queue.fifo.write(1);
        if (write.blockSize1 != 0)
        {
            const auto target = static_cast<Target>(i);
            const auto tapTime = target >= Target::recorderTapTempo ? juce::Time::getMillisecondCounterHiRes() : 0.0;
            queue.presses[static_cast<std::size_t>(write.startIndex1)] = { session, target, assigned, tapTime };
        }
        return;
    }
}

std::optional<MidiSwitches::ActionQueue::Press> MidiSwitches::takeAction(ActionQueue& queue) noexcept
{
    const auto session = queue.session.load(std::memory_order_relaxed);
    if ((session & 1u) == 0)
        return {};

    for (auto remaining = queue.fifo.getNumReady(); remaining > 0; --remaining)
    {
        const auto read = queue.fifo.read(1);
        const auto& press = queue.presses[static_cast<std::size_t>(read.startIndex1)];
        if (press.session == session && press.binding == assignments[number(press.target)].load(std::memory_order_relaxed))
            return press;
    }
    return {};
}

std::optional<MidiSwitches::Target> MidiSwitches::takeLiveAction() noexcept
{
    if (const auto press = takeAction(liveActions))
        return press->target;
    return {};
}

std::optional<MidiSwitches::RecorderAction> MidiSwitches::takeRecorderAction() noexcept
{
    while (const auto press = takeAction(recorderActions))
    {
        if (press->target >= Target::recorderKeep)
        {
            auto& previous = lastReviewPress[number(press->target) - number(Target::recorderKeep)];
            if (previous.session == press->session && previous.binding == press->binding
                && press->tapTimeMs - previous.tapTimeMs < 100.0)
                continue;
            previous = *press;
        }
        return RecorderAction { press->target, press->tapTimeMs };
    }
    return {};
}

void MidiSwitches::clear(Target target) noexcept
{
    if (number(target) < targetCount)
    {
        if (learning() == target)
            learn(Target::none);
        assignments[number(target)].store(0, std::memory_order_relaxed);
        if (isExpression(target))
            pendingExpression[number(target) - switchTargets].store(0, std::memory_order_relaxed);
        if (number(target) >= firstAby && number(target) < switchTargets)
        {
            auto queued = number(target) - firstAby + 1;
            pendingAby.compare_exchange_strong(queued, 0, std::memory_order_relaxed);
        }
    }
}

void MidiSwitches::resetLooper() noexcept
{
    if (isLooper(learning()))
        learn(Target::none);
    for (unsigned i = 0; i < loopTargets; ++i)
        assign(static_cast<Target>(i), { Kind::controller, 80 + static_cast<int>(i), 0 });
}

void MidiSwitches::assign(Target target, Binding value) noexcept
{
    for (unsigned i = 0; i < targetCount; ++i)
        if (overlaps(decode(assignments[i].load(std::memory_order_relaxed)), value))
            assignments[i].store(0, std::memory_order_relaxed);
    assignments[number(target)].store(encode(value), std::memory_order_relaxed);
}

MidiSwitches::Target MidiSwitches::match(juce::MidiMessageMetadata event) noexcept
{
    const auto input = midiInput(event);
    if (input.kind == Kind::none)
        return Target::none;
    const auto pressed = input.kind == Kind::note || event.data[2] >= 64;
    const auto continuous = expressionInput(input);

    auto request = learnRequest.load(std::memory_order_relaxed);
    if (request != 0)
    {
        const auto target = static_cast<Target>((request >> bindingBits) - 1);
        if ((request & bindingMask) == 0 && (isExpression(target) ? continuous : pressed))
            learnRequest.compare_exchange_strong(request, request | encode(input), std::memory_order_relaxed);
        return Target::none;
    }

    if (continuous)
        for (std::size_t i = 0; i < pendingExpression.size(); ++i)
        {
            const auto assigned = assignments[switchTargets + i].load(std::memory_order_relaxed);
            if (overlaps(decode(assigned), input))
            {
                // Keep the source binding alongside the latest value so rebinding drops stale input.
                pendingExpression[i].store((static_cast<unsigned>(assigned) << 8) | (event.data[2] + 1u),
                                    std::memory_order_relaxed);
                return Target::none;
            }
        }
    if (!pressed)
        return Target::none;

    const auto first = looperEnabled() ? 0u : loopTargets;
    for (auto i = first; i < switchTargets; ++i)
        if (overlaps(decode(assignments[i].load(std::memory_order_relaxed)), input))
            return static_cast<Target>(i);
    queueAction(liveActions, input, Target::livePrevious, Target::recorderRecord);
    queueAction(recorderActions, input, Target::recorderRecord, Target::none);
    return Target::none;
}

void MidiSwitches::finishLearn() noexcept
{
    const auto request = learnRequest.load(std::memory_order_relaxed);
    const auto captured = static_cast<Encoded>(request & bindingMask);
    if (captured != 0)
    {
        assign(static_cast<Target>((request >> bindingBits) - 1), decode(captured));
        learnRequest.store(0, std::memory_order_relaxed);
    }
}

void MidiSwitches::queueToggle(Target target) noexcept
{
    if (number(target) < loopTargets || number(target) >= switchTargets)
        return;

    if (number(target) >= firstAby)
    {
        pendingAby.store(number(target) - firstAby + 1, std::memory_order_relaxed);
        return;
    }

    pending[number(target)].fetch_xor(1, std::memory_order_relaxed);
    hasToggles.store(true, std::memory_order_release);
}

MidiSwitches::Toggles MidiSwitches::takeToggles() noexcept
{
    finishLearn();
    Toggles toggles {};
    if (hasToggles.exchange(false, std::memory_order_acquire))
        for (unsigned i = loopTargets; i < firstAby; ++i)
            toggles[i] = pending[i].exchange(0, std::memory_order_relaxed) != 0;
    return toggles;
}

std::optional<AbyMode> MidiSwitches::takeAbySelection() noexcept
{
    const auto selection = pendingAby.exchange(0, std::memory_order_relaxed);
    if (selection == 0)
        return {};
    return abyModes[selection - 1];
}

MidiSwitches::ExpressionPositions MidiSwitches::takeExpressionPositions() noexcept
{
    ExpressionPositions positions;
    positions.fill(-1);
    for (std::size_t i = 0; i < positions.size(); ++i)
    {
        const auto queued = pendingExpression[i].exchange(0, std::memory_order_relaxed);
        if (queued != 0 && (queued >> 8) == assignments[switchTargets + i].load(std::memory_order_relaxed))
            positions[i] = static_cast<int>(queued & 0xff) - 1;
    }
    return positions;
}

bool MidiSwitches::valid(Map entries) noexcept
{
    for (unsigned i = 0; i < targetCount; ++i)
    {
        const auto entry = decode(entries[i]);
        if (entry.kind > Kind::note || entry.channel > 16 || (entry.kind == Kind::controller && entry.number == 102)
            || (isExpression(static_cast<Target>(i)) && entries[i] != 0 && !expressionInput(entry)))
            return false;
        if (entry.kind != Kind::none)
            for (unsigned j = 0; j < i; ++j)
                if (overlaps(entry, decode(entries[j])))
                    return false;
    }
    return true;
}

std::unique_ptr<juce::XmlElement> MidiSwitches::saveAssignments() const
{
    auto xml = std::make_unique<juce::XmlElement>("MidiSwitchAssignments");
    for (unsigned i = 0; i < targetCount; ++i)
    {
        const auto entry = assignments[i].load(std::memory_order_relaxed);
        if (entry != 0)
        {
            auto* item = xml->createNewChildElement(i < firstAby ? "Binding" : i < switchTargets ? "Aby"
                : i < firstLive ? "Expression" : i < firstLiveScene ? "Live" : i < firstRecorder ? "LiveScene" : "Recorder");
            if (i < firstAby)
                item->setAttribute("target", static_cast<int>(i));
            else if (i < switchTargets)
                item->setAttribute("target", abyModeNames[i - firstAby]);
            else if (i < firstLive)
                item->setAttribute("target", expressionControls[i - switchTargets].id);
            else if (i < firstLiveScene)
                item->setAttribute("target", liveSteps[i - firstLive]);
            else if (i < firstRecorder)
                item->setAttribute("target", liveScenes[i - firstLiveScene]);
            else
                item->setAttribute("target", recorderActionIds[i - firstRecorder]);
            item->setAttribute("input", static_cast<int>(entry));
        }
    }
    return xml;
}

bool MidiSwitches::restoreAssignments(const juce::XmlElement& xml)
{
    if (!xml.hasTagName("MidiSwitchAssignments"))
        return false;

    Map entries {};
    for (const auto* child : xml.getChildIterator())
    {
        unsigned target = targetCount;
        if (child->hasTagName("Binding"))
        {
            target = static_cast<unsigned>(child->getIntAttribute("target", -1));
            if (target >= firstAby)
                return false;
        }
        else if (child->hasTagName("Aby"))
        {
            const auto id = child->getStringAttribute("target");
            const auto found = std::ranges::find_if(abyModeNames, [&id](const auto* name) { return id == name; });
            if (found != abyModeNames.end())
                target = firstAby + static_cast<unsigned>(found - abyModeNames.begin());
        }
        else if (child->hasTagName("Expression"))
        {
            const auto id = child->getStringAttribute("target");
            for (std::size_t i = 0; i < expressionControls.size(); ++i)
                if (id == expressionControls[i].id)
                    target = switchTargets + static_cast<unsigned>(i);
        }
        else if (child->hasTagName("Live") || child->hasTagName("LiveScene"))
        {
            // A separate scene tag lets older versions skip it and still restore other MIDI assignments.
            const auto scene = child->hasTagName("LiveScene");
            const auto id = child->getStringAttribute("target");
            const auto names = scene ? std::span<const char* const>(liveScenes) : std::span<const char* const>(liveSteps);
            const auto found = std::ranges::find_if(names, [&id](const auto* name) { return id == name; });
            if (found != names.end())
                target = (scene ? firstLiveScene : firstLive) + static_cast<unsigned>(found - names.begin());
        }
        else if (child->hasTagName("Recorder"))
        {
            const auto id = child->getStringAttribute("target");
            const auto found = std::ranges::find_if(recorderActionIds, [&id](const auto* name) { return id == name; });
            if (found != recorderActionIds.end())
                target = firstRecorder + static_cast<unsigned>(found - recorderActionIds.begin());
        }
        else
            continue;
        const auto input = static_cast<unsigned>(child->getIntAttribute("input", -1));
        if (target >= targetCount || input == 0 || input > bindingMask || entries[target] != 0)
            return false;
        entries[target] = static_cast<Encoded>(input);
    }
    if (!valid(entries))
        return false;

    learn(Target::none);
    for (unsigned i = 0; i < targetCount; ++i)
        assignments[i].store(entries[i], std::memory_order_relaxed);
    for (auto& value : pendingExpression)
        value.store(0, std::memory_order_relaxed);
    pendingAby.store(0, std::memory_order_relaxed);
    for (auto* queue : { &liveActions, &recorderActions })
    {
        queue->session.fetch_add(2, std::memory_order_relaxed);
        const auto discard = queue->fifo.read(queue->fifo.getNumReady());
    }
    return true;
}

bool MidiSwitches::restoreLegacyLooperAssignments(const juce::String& saved)
{
    const auto hex = saved.toStdString();
    std::uint64_t entries = 0;
    const auto* end = hex.data() + hex.size();
    const auto parsed = std::from_chars(hex.data(), end, entries, 16);
    if (parsed.ec != std::errc{} || parsed.ptr != end || entries >> (loopTargets * bindingBits) != 0)
        return false;

    Map map {};
    for (unsigned i = 0; i < loopTargets; ++i)
        map[i] = static_cast<Encoded>((entries >> (i * bindingBits)) & bindingMask);
    if (!valid(map))
        return false;
    for (unsigned i = 0; i < loopTargets; ++i)
        assign(static_cast<Target>(i), decode(map[i]));
    return true;
}
} // namespace cyfrin
