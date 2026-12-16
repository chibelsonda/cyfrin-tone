#include "core/audio/TimeEffects.h"
#include "core/audio/Spillover.h"

#include <type_traits>
#include <utility>

namespace cyfrin
{
template<auto Member>
constexpr TimeEffects::Operations TimeEffects::forProcessor() noexcept
{
    using Processor = std::remove_reference_t<decltype(std::declval<TimeEffects&>().*Member)>;
    static_assert(std::is_nothrow_swappable_v<Processor>);
    return {
        [](TimeEffects& bank, double rate) { (bank.*Member).prepare(rate); },
        [](TimeEffects& bank, const Values& values, double bpm, bool immediate) noexcept
        {
            auto& effect = bank.*Member;
            if constexpr (requires { effect.configure(values, bpm, immediate); })
                effect.configure(values, bpm, immediate);
            else
                effect.configure(values, immediate);
        },
        [](TimeEffects& bank, Stereo signal, float send) noexcept { return (bank.*Member).process(signal, send); },
        [](TimeEffects& bank) noexcept { (bank.*Member).reset(); },
        [](TimeEffects& bank, TimeEffects& spare) noexcept { std::swap(bank.*Member, spare.*Member); }
    };
}

const std::array<TimeEffects::Operations, effectCount>& TimeEffects::operations() noexcept
{
    static constexpr auto table = []
    {
        std::array<Operations, effectCount> result {};
        result[static_cast<std::size_t>(Effect::bucketBrigade)] = forProcessor<&TimeEffects::bucketBrigade>();
        result[static_cast<std::size_t>(Effect::tapeEcho)] = forProcessor<&TimeEffects::tapeEcho>();
        result[static_cast<std::size_t>(Effect::pingPong)] = forProcessor<&TimeEffects::pingPong>();
        result[static_cast<std::size_t>(Effect::reverseDelay)] = forProcessor<&TimeEffects::reverseDelay>();
        result[static_cast<std::size_t>(Effect::multiTap)] = forProcessor<&TimeEffects::multiTap>();
        result[static_cast<std::size_t>(Effect::duckingDelay)] = forProcessor<&TimeEffects::duckingDelay>();
        result[static_cast<std::size_t>(Effect::modulatedDelay)] = forProcessor<&TimeEffects::modulatedDelay>();
        result[static_cast<std::size_t>(Effect::shimmerDelay)] = forProcessor<&TimeEffects::shimmerDelay>();
        result[static_cast<std::size_t>(Effect::delay)] = forProcessor<&TimeEffects::delay>();
        result[static_cast<std::size_t>(Effect::digitalDelay)] = forProcessor<&TimeEffects::digitalDelay>();
        result[static_cast<std::size_t>(Effect::reverb)] = forProcessor<&TimeEffects::hall>();
        result[static_cast<std::size_t>(Effect::roomReverb)] = forProcessor<&TimeEffects::room>();
        result[static_cast<std::size_t>(Effect::plateReverb)] = forProcessor<&TimeEffects::plate>();
        result[static_cast<std::size_t>(Effect::springReverb)] = forProcessor<&TimeEffects::spring>();
        result[static_cast<std::size_t>(Effect::chamberReverb)] = forProcessor<&TimeEffects::chamber>();
        result[static_cast<std::size_t>(Effect::cathedralReverb)] = forProcessor<&TimeEffects::cathedral>();
        result[static_cast<std::size_t>(Effect::ambientReverb)] = forProcessor<&TimeEffects::ambient>();
        result[static_cast<std::size_t>(Effect::shimmerReverb)] = forProcessor<&TimeEffects::shimmerReverb>();
        result[static_cast<std::size_t>(Effect::reverseReverb)] = forProcessor<&TimeEffects::reverseReverb>();
        return result;
    }();
    static_assert([&]
    {
        for (std::size_t i = 0; i < table.size(); ++i)
            if ((table[i].prepare != nullptr) != algorithmicSpilloverSlots.test(index(primarySlot(static_cast<Effect>(i)))))
                return false;
        return true;
    }());
    return table;
}

void TimeEffects::prepare(double rate)
{
    for (const auto& operation : operations())
        if (operation.prepare != nullptr)
            operation.prepare(*this, rate);
}

void TimeEffects::configure(const Values& values, double bpm, bool immediate, SlotMask held, bool duplicate) noexcept
{
    const auto& table = operations();
    for (std::size_t i = 0; i < table.size(); ++i)
    {
        if (table[i].configure == nullptr)
            continue;
        const auto effect = static_cast<Effect>(i);
        const auto slot = duplicate ? duplicateSlot(effect) : primarySlot(effect);
        if (!held.test(index(slot)))
            table[i].configure(*this, values, bpm, immediate);
    }
}

void TimeEffects::configure(Effect effect, const Values& values, double bpm, bool immediate) noexcept
{
    operations()[static_cast<std::size_t>(effect)].configure(*this, values, bpm, immediate);
}

Stereo TimeEffects::process(Effect effect, Stereo signal, float send) noexcept
{
    return operations()[static_cast<std::size_t>(effect)].process(*this, signal, send);
}

void TimeEffects::reset(Effect effect) noexcept
{
    operations()[static_cast<std::size_t>(effect)].reset(*this);
}

void TimeEffects::exchange(Effect effect, TimeEffects& spare) noexcept
{
    operations()[static_cast<std::size_t>(effect)].exchange(*this, spare);
}
} // namespace cyfrin
