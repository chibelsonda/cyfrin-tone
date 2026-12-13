#pragma once

#include <cstddef>

namespace cyfrin
{
enum class ChainSection { before, branchA, branchB, after };

// Counts of stages before the split and in each branch, in processing order.
struct ParallelSection
{
    static constexpr unsigned fieldBits = 8;
    std::size_t before = 0, branchA = 0, branchB = 0;

    constexpr bool active() const noexcept { return branchA + branchB != 0; }
    constexpr std::size_t join() const noexcept { return before + branchA + branchB; }
    constexpr bool valid(std::size_t size) const noexcept
    {
        return before <= size && branchA <= size - before && branchB <= size - before - branchA
            && (active() || before == 0);
    }

    constexpr std::size_t encode(unsigned width = fieldBits) const noexcept
    {
        return before | (branchA << width) | (branchB << (2u * width));
    }
    static constexpr ParallelSection decode(std::size_t bits, unsigned width = fieldBits) noexcept
    {
        const auto mask = (std::size_t{1} << width) - 1;
        return { bits & mask, (bits >> width) & mask, (bits >> (2u * width)) & mask };
    }

    constexpr ChainSection at(std::size_t position) const noexcept
    {
        if (position < before)
            return ChainSection::before;
        if (position < before + branchA)
            return ChainSection::branchA;
        if (position < join())
            return ChainSection::branchB;
        return ChainSection::after;
    }

    constexpr std::size_t end(ChainSection section, std::size_t size) const noexcept
    {
        switch (section)
        {
            case ChainSection::before: return before;
            case ChainSection::branchA: return before + branchA;
            case ChainSection::branchB: return join();
            case ChainSection::after: return size;
        }
        return size;
    }

    constexpr void add(ChainSection section) noexcept
    {
        switch (section)
        {
            case ChainSection::before: ++before; break;
            case ChainSection::branchA: ++branchA; break;
            case ChainSection::branchB: ++branchB; break;
            case ChainSection::after: break;
        }
    }

    constexpr void remove(ChainSection section) noexcept
    {
        switch (section)
        {
            case ChainSection::before: --before; break;
            case ChainSection::branchA: --branchA; break;
            case ChainSection::branchB: --branchB; break;
            case ChainSection::after: break;
        }
    }

    bool operator==(const ParallelSection&) const = default;
};
} // namespace cyfrin
