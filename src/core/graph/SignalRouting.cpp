#include "core/graph/SignalRouting.h"

#include <algorithm>
#include <bit>

namespace cyfrin
{
namespace
{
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
    return isValid(order) && (included & ~allSlots) == 0 && parallel.valid(std::popcount(included));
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

unsigned SignalRouting::encode(const Order& order) noexcept
{
    unsigned bits = 0;
    for (std::size_t i = 0; i < order.size(); ++i)
        bits |= static_cast<unsigned>(order[i]) << (i * 3u);
    return bits;
}

Order SignalRouting::decode(unsigned bits) noexcept
{
    Order order {};
    for (std::size_t i = 0; i < order.size(); ++i)
        order[i] = static_cast<Effect>((bits >> (i * 3u)) & 7u);
    return order;
}

std::uint64_t SignalRouting::encodeRack(const RackOrder& order) noexcept
{
    static_assert(slotCount * 4u <= 64u);
    std::uint64_t bits = 0;
    for (std::size_t i = 0; i < order.size(); ++i)
        bits |= static_cast<std::uint64_t>(order[i]) << (i * 4u);
    return bits;
}

RackOrder SignalRouting::decodeRack(std::uint64_t bits, std::size_t encodedSlots) noexcept
{
    auto order = defaultRackOrder;
    for (std::size_t i = 0; i < std::min(encodedSlots, order.size()); ++i)
        order[i] = static_cast<Slot>((bits >> (i * 4u)) & 15u);
    return order;
}

SignalRouting::State SignalRouting::state() const
{
    const std::scoped_lock lock(mutex);
    return { history[cursor], cursor > 0, cursor + 1 < historySize };
}

void SignalRouting::restore(const RackChain& chain)
{
    if (!chain.valid())
        return;
    const std::scoped_lock lock(mutex);
    history.front() = chain;
    cursor = 0;
    historySize = 1;
    liveChain.publish(chain);
}

bool SignalRouting::move(Slot source, Slot target)
{
    if (source == target)
        return false;

    const std::scoped_lock lock(mutex);
    auto revised = history[cursor];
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
    std::iter_swap(std::find(order.begin(), order.end(), source), std::find(order.begin(), order.end(), target));
    revised.included = (revised.included & ~slotBit(source)) | slotBit(target);
    commit(revised);
    return true;
}

bool SignalRouting::splitBefore(Slot slot)
{
    const std::scoped_lock lock(mutex);
    auto revised = history[cursor];
    if (revised.parallel.active() || !revised.contains(slot))
        return false;
    revised.parallel = { revised.visiblePosition(slot), 1, 0 };
    commit(revised);
    return true;
}

bool SignalRouting::makeSerial()
{
    const std::scoped_lock lock(mutex);
    auto revised = history[cursor];
    if (!revised.parallel.active())
        return false;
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
    const auto size = static_cast<std::size_t>(std::popcount(revised.included));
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
    liveChain.publish(chain);
}

bool SignalRouting::undo()
{
    const std::scoped_lock lock(mutex);
    if (cursor == 0)
        return false;
    liveChain.publish(history[--cursor]);
    return true;
}

bool SignalRouting::redo()
{
    const std::scoped_lock lock(mutex);
    if (cursor + 1 == historySize)
        return false;
    liveChain.publish(history[++cursor]);
    return true;
}
} // namespace cyfrin
