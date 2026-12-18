#include "core/graph/SignalRouting.h"

#include <algorithm>
#include <bit>
#include <charconv>

namespace cyfrin
{
namespace
{
constexpr std::string_view hexDigits = "0123456789abcdef";
constexpr std::string_view legacySlotSymbols = "0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ-_";
static_assert(slotCount <= hexDigits.size() * hexDigits.size());
static_assert(slotCount < (std::size_t { 1 } << ParallelSection::fieldBits));

void moveVisible(RackChain& chain, RackOrder& visible, std::size_t from, std::size_t to,
                 ChainSection destination) noexcept
{
    if (chain.parallel.active())
    {
        chain.parallel.remove(chain.parallel.at(from));
        chain.parallel.add(destination);
        if (!chain.parallel.active())
            chain.parallel = {};
    }
    if (from < to)
        std::rotate(visible.begin() + from, visible.begin() + from + 1, visible.begin() + to + 1);
    else
        std::rotate(visible.begin() + to, visible.begin() + from, visible.begin() + from + 1);
    auto next = visible.begin();
    for (auto& slot : chain.order)
        if (chain.contains(slot))
            slot = *next++;
}
} // namespace

std::size_t RackChain::visiblePosition(Slot slot) const noexcept
{
    std::size_t position = 0;
    for (auto candidate : order)
        if (contains(candidate))
        {
            if (candidate == slot)
                return position;
            ++position;
        }
    return slotCount;
}

ParallelSection RackChain::renderSection() const noexcept
{
    if (!parallel.active())
        return {};
    std::array<std::size_t, slotCount + 1> positions {};
    std::size_t visible = 0;
    for (std::size_t i = 0; i < order.size(); ++i)
        if (contains(order[i]))
            positions[visible++] = i;
    positions[visible] = order.size();
    const auto start = positions[parallel.before];
    const auto branchB = positions[parallel.before + parallel.branchA];
    return { start, branchB - start, positions[parallel.join()] - branchB };
}

bool RackChain::valid() const noexcept
{
    return isValid(order) && (included & ~allSlots) == 0 && parallel.valid(included.count())
        && (!graph.active() || (!parallel.active() && graph.valid(order, included)));
}

PathGraph RackChain::editableGraph() const noexcept
{
    if (graph.active())
        return graph;
    PathGraph result;
    for (const auto slot : order)
        if (contains(slot))
            result.insert(result.size, PathGraph::Kind::effect, unsigned(slot));
    if (parallel.active())
    {
        result.split(unsigned(parallel.before), unsigned(parallel.join()), 2, PathGraph::Mode::blend);
        const auto second = result.find(PathGraph::Kind::path, 1);
        std::rotate(result.nodes.begin() + parallel.before + 2 + parallel.branchA,
                    result.nodes.begin() + second, result.nodes.begin() + second + 1);
    }
    return result;
}

bool RackChain::setGraph(const PathGraph& edited) noexcept
{
    if (edited.size > edited.nodes.size())
        return false;
    RackChain result;
    result.included = {};
    unsigned next = 0;
    for (unsigned i = 0; i < edited.size; ++i)
    {
        const auto [kind, id] = edited.nodes[i];
        if (kind != PathGraph::Kind::effect)
            continue;
        if (id >= slotCount || result.contains(Slot(id)))
            return false;
        result.order[next++] = Slot(id);
        result.included |= slotBit(Slot(id));
    }
    for (auto slot : order)
        if (!result.contains(slot))
            result.order[next++] = slot;
    if (edited.size != result.included.count())
        result.graph = edited;
    if (!result.valid())
        return false;
    *this = result;
    return true;
}

Values RackChain::renderValues(Values values, bool duplicates) const noexcept
{
    for (std::size_t i = 0; i < effectSwitches.size(); ++i)
    {
        const auto effect = static_cast<Effect>(i);
        const auto slot = duplicates ? duplicateSlot(effect) : primarySlot(effect);
        if (!contains(slot))
            values[index(effectSwitches[i])] = 0.0f;
    }
    return values;
}

RackChain presetRack(const Preset& preset) noexcept
{
    if (preset.chain.empty())
        return {};

    RackChain result;
    result.included = {};
    auto next = result.order.begin();
    for (const auto effect : preset.chain)
    {
        const auto slot = primarySlot(effect);
        if (slot != Slot::count && !result.contains(slot))
        {
            *next++ = slot;
            result.included |= slotBit(slot);
        }
    }
    for (const auto slot : defaultRackOrder)
        if (!result.contains(slot))
            *next++ = slot;
    return result;
}

std::string SignalRouting::encodeRack(const RackOrder& order, std::size_t encodedSlots)
{
    std::string text;
    text.reserve(2 * encodedSlots);
    for (auto slot : std::span(order).first(encodedSlots))
    {
        text += hexDigits[index(slot) / 16];
        text += hexDigits[index(slot) % 16];
    }
    return text;
}

std::optional<RackOrder> SignalRouting::decodeRack(std::string_view text, std::size_t encodedSlots) noexcept
{
    if (encodedSlots > slotCount || text.size() != 2 * encodedSlots)
        return std::nullopt;
    auto order = defaultRackOrder;
    for (std::size_t i = 0; i < encodedSlots; ++i)
    {
        const auto* start = text.data() + 2 * i;
        std::size_t slot = 0;
        const auto parsed = std::from_chars(start, start + 2, slot, 16);
        if (parsed.ec != std::errc {} || parsed.ptr != start + 2 || slot >= encodedSlots)
            return std::nullopt;
        order[i] = static_cast<Slot>(slot);
    }
    return isValid(order) ? std::optional { order } : std::nullopt;
}

std::optional<RackOrder> SignalRouting::decodeLegacyRack(std::string_view text, std::size_t encodedSlots) noexcept
{
    if (text.size() != encodedSlots || encodedSlots > std::min(slotCount, legacySlotSymbols.size()))
        return std::nullopt;
    auto order = defaultRackOrder;
    for (std::size_t i = 0; i < encodedSlots; ++i)
    {
        const auto slot = legacySlotSymbols.find(text[i]);
        if (slot >= encodedSlots)
            return std::nullopt;
        order[i] = static_cast<Slot>(slot);
    }
    return isValid(order) ? std::optional { order } : std::nullopt;
}

std::string SignalRouting::encodeMembership(SlotMask mask)
{
    const auto& words = mask.words();
    auto count = words.size();
    while (count > 1 && words[count - 1] == 0)
        --count;
    auto text = std::to_string(words.front());
    for (std::size_t i = 1; i < count; ++i)
    {
        text += ':';
        text += std::to_string(words[i]);
    }
    return text;
}

std::optional<SlotMask> SignalRouting::decodeMembership(std::string_view text, SlotMask supportedSlots) noexcept
{
    SlotMask::Words words {};
    for (auto& word : words)
    {
        if (text.empty())
            return std::nullopt;
        const auto separator = text.find(':');
        const auto part = text.substr(0, separator);
        const auto* end = part.data() + part.size();
        const auto result = std::from_chars(part.data(), end, word);
        if (result.ec != std::errc {} || result.ptr != end)
            return std::nullopt;
        if (separator == std::string_view::npos)
        {
            const SlotMask mask { words };
            return (mask & ~supportedSlots) == 0 ? std::optional { mask } : std::nullopt;
        }
        text.remove_prefix(separator + 1);
    }
    return std::nullopt;
}

Order SignalRouting::decodeLegacyOrder(unsigned bits) noexcept
{
    auto order = serialOrder;
    for (std::size_t i = 0; i < legacyEffectCount; ++i)
        order[i] = static_cast<Effect>((bits >> (i * 3u)) & 7u);
    return order;
}

RackOrder SignalRouting::decodeLegacyRack(std::uint64_t bits, std::size_t encodedSlots) noexcept
{
    auto order = defaultRackOrder;
    for (std::size_t i = 0; i < std::min(encodedSlots, dualRigSlotCount); ++i)
        order[i] = static_cast<Slot>((bits >> (i * 4u)) & 15u);
    return order;
}

SignalRouting::State SignalRouting::state() const
{
    const std::scoped_lock lock(mutex);
    return { history[cursor], cursor > 0, cursor + 1 < historySize };
}

void SignalRouting::restore(const RackChain& chain, SlotMask resetTails, TailRecall recall, SlotMask spilloverEq)
{
    if (!chain.valid())
        return;
    const std::scoped_lock lock(mutex);
    history.front() = chain;
    cursor = 0;
    historySize = 1;
    publish(chain, resetTails, recall, spilloverEq);
}

bool SignalRouting::editGraph(const RackChain& expected, const PathGraph& edited)
{
    const std::scoped_lock lock(mutex);
    auto next = history[cursor];
    if (next != expected || !next.setGraph(edited) || next == expected)
        return false;
    commit(next);
    return true;
}

bool SignalRouting::move(Slot source, Slot target)
{
    if (source == target)
        return false;

    const std::scoped_lock lock(mutex);
    auto revised = history[cursor];
    if (revised.graph.active())
    {
        auto graph = revised.graph;
        const auto from = graph.find(PathGraph::Kind::effect, unsigned(source));
        const auto to = graph.find(PathGraph::Kind::effect, unsigned(target));
        if (from == graph.size || to == graph.size)
            return false;
        graph.erase(from, from + 1);
        if (!graph.insert(to, PathGraph::Kind::effect, unsigned(source)) || !revised.setGraph(graph))
            return false;
        commit(revised);
        return true;
    }
    const auto isEditable = [&revised](Slot effect) { return revised.contains(effect); };
    RackOrder visible {};
    const auto end = std::copy_if(revised.order.begin(), revised.order.end(), visible.begin(), isEditable);
    const auto from = std::find(visible.begin(), end, source);
    const auto to = std::find(visible.begin(), end, target);
    if (from == end || to == end)
        return false;
    const auto toPosition = static_cast<std::size_t>(to - visible.begin());
    moveVisible(revised, visible, static_cast<std::size_t>(from - visible.begin()), toPosition,
                revised.parallel.at(toPosition));

    commit(revised);
    return true;
}

bool SignalRouting::insert(Slot effect, Slot anchor, Placement placement)
{
    const std::scoped_lock lock(mutex);
    auto revised = history[cursor];
    if (slotBit(effect) == 0 || revised.contains(effect))
        return false;

    if (revised.graph.active())
    {
        auto graph = revised.graph;
        unsigned at = graph.size;
        if (anchor != Slot::count)
        {
            at = graph.find(PathGraph::Kind::effect, unsigned(anchor));
            if (at == graph.size)
                return false;
            at += placement == Placement::after;
        }
        if (!graph.insert(at, PathGraph::Kind::effect, unsigned(effect)) || !revised.setGraph(graph))
            return false;
        commit(revised);
        return true;
    }
    auto& order = revised.order;
    auto section = ChainSection::after;
    if (anchor != Slot::count && revised.contains(anchor))
        section = revised.parallel.at(revised.visiblePosition(anchor));
    if (anchor == Slot::count)
    {
        const auto last = std::find_if(order.rbegin(), order.rend(),
                                      [&revised](Slot candidate) { return revised.contains(candidate); });
        if (last != order.rend())
            anchor = *last;
        placement = Placement::after;
    }
    if (anchor != Slot::count)
    {
        if (!revised.contains(anchor))
            return false;
        const auto source = std::find(order.begin(), order.end(), effect);
        const auto target = std::find(order.begin(), order.end(), anchor);
        const auto position = placement == Placement::after ? target + 1 : target;
        if (source < position)
            std::rotate(source, source + 1, position);
        else
            std::rotate(position, source, source + 1);
    }
    revised.included |= slotBit(effect);
    revised.parallel.add(section);
    commit(revised);
    return true;
}

bool SignalRouting::remove(Slot effect)
{
    const std::scoped_lock lock(mutex);
    auto revised = history[cursor];
    if (!revised.contains(effect))
        return false;
    if (revised.graph.active())
    {
        const auto at = revised.graph.find(PathGraph::Kind::effect, unsigned(effect));
        revised.graph.erase(at, at + 1);
    }
    revised.parallel.remove(revised.parallel.at(revised.visiblePosition(effect)));
    if (!revised.parallel.active())
        revised.parallel = {};
    revised.included &= ~slotBit(effect);
    commit(revised);
    return true;
}

bool SignalRouting::replace(Slot source, Slot target)
{
    const std::scoped_lock lock(mutex);
    auto revised = history[cursor];
    if (!revised.contains(source) || slotBit(target) == 0 || revised.contains(target))
        return false;
    auto& order = revised.order;
    if (revised.graph.active())
        revised.graph.nodes[revised.graph.find(PathGraph::Kind::effect, unsigned(source))].id = static_cast<unsigned char>(target);
    std::iter_swap(std::find(order.begin(), order.end(), source), std::find(order.begin(), order.end(), target));
    revised.included = (revised.included & ~slotBit(source)) | slotBit(target);
    commit(revised);
    return true;
}

bool SignalRouting::splitBefore(Slot slot)
{
    const std::scoped_lock lock(mutex);
    auto revised = history[cursor];
    if (revised.graph.active() || revised.parallel.active() || !revised.contains(slot))
        return false;
    revised.parallel = { revised.visiblePosition(slot), 1, 0 };
    commit(revised);
    return true;
}

bool SignalRouting::makeSerial()
{
    const std::scoped_lock lock(mutex);
    auto revised = history[cursor];
    if (!revised.parallel.active() && !revised.graph.active())
        return false;
    revised.graph = {};
    revised.parallel = {};
    commit(revised);
    return true;
}

bool SignalRouting::moveToSection(Slot slot, ChainSection section)
{
    const std::scoped_lock lock(mutex);
    auto revised = history[cursor];
    if (!revised.parallel.active() || !revised.contains(slot))
        return false;
    const auto from = revised.visiblePosition(slot);
    if (revised.parallel.at(from) == section)
        return false;
    const auto size = revised.included.count();
    const auto end = revised.parallel.end(section, size);
    RackOrder visible {};
    std::copy_if(revised.order.begin(), revised.order.end(), visible.begin(),
                 [&revised](Slot candidate) { return revised.contains(candidate); });
    moveVisible(revised, visible, from, end - (from < end ? 1u : 0u), section);
    commit(revised);
    return true;
}

void SignalRouting::commit(const RackChain& chain)
{
    if (cursor + 1 == history.size())
    {
        std::move(history.begin() + 1, history.end(), history.begin());
        --cursor;
    }
    history[++cursor] = chain;
    historySize = cursor + 1;
    publish(chain);
}

void SignalRouting::publish(const RackChain& chain, SlotMask resetTails, TailRecall recall, SlotMask spilloverEq) noexcept
{
    const auto removed = publishedPlayback.chain.included & ~chain.included;
    const auto reset = removed | (publishedPlayback.chain.included & resetTails);
    for (std::size_t i = 0; i < reset.words().size(); ++i)
        for (auto word = reset.words()[i]; word != 0; word &= word - 1)
        {
            const auto position = i * SlotMask::bitsPerWord + static_cast<std::size_t>(std::countr_zero(word));
            ++publishedPlayback.removalRevisions[position];
        }
    publishedPlayback.spilloverEq = recall == TailRecall::carry && removed != 0
        ? spilloverEq & publishedPlayback.chain.included & chain.included : SlotMask {};
    publishedPlayback.chain = chain;
    if (recall != TailRecall::none)
        ++publishedPlayback.tailRecallRevision;
    publishedPlayback.spilloverRemovals = recall == TailRecall::carry ? removed : SlotMask {};
    livePlayback.publish(publishedPlayback);
}

bool SignalRouting::undo()
{
    const std::scoped_lock lock(mutex);
    if (cursor == 0)
        return false;
    publish(history[--cursor]);
    return true;
}

bool SignalRouting::redo()
{
    const std::scoped_lock lock(mutex);
    if (cursor + 1 == historySize)
        return false;
    publish(history[++cursor]);
    return true;
}
} // namespace cyfrin
