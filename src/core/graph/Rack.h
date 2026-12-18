#pragma once

#include "core/parameters/Preset.h"

#include <algorithm>
#include <bit>
#include <cstdint>
#include <limits>

namespace cyfrin
{
/// Stable rack slot identifiers shared by automation, presets, and the render order.
enum class Slot : unsigned
{
    gate, compressor, drive, amp, cabinet, equalizer, delay, reverb,
    gate2, compressor2, drive2, equalizer2, delay2, reverb2, amp2, cabinet2, chorus, chorus2, flanger, flanger2,
    phaser, phaser2, tremolo, tremolo2, harmonicTremolo, harmonicTremolo2, vibrato, vibrato2, rotary, rotary2,
    vibe, vibe2, autoPan, autoPan2, bucketBrigade, bucketBrigade2, tapeEcho, tapeEcho2, pingPong, pingPong2,
    reverseDelay, reverseDelay2, multiTap, multiTap2, duckingDelay, duckingDelay2, modulatedDelay, modulatedDelay2,
    shimmerDelay, shimmerDelay2, roomReverb, roomReverb2, plateReverb, plateReverb2, springReverb, springReverb2,
    chamberReverb, chamberReverb2, cathedralReverb, cathedralReverb2, ambientReverb, ambientReverb2,
    shimmerReverb, shimmerReverb2, reverseReverb, reverseReverb2, convolutionReverb, convolutionReverb2,
    graphicEq, graphicEq2, tenBandEq, tenBandEq2, highPass, highPass2, lowPass, lowPass2, wah, wah2, autoWah, autoWah2,
    envelopeFilter, envelopeFilter2, resonantFilter, resonantFilter2,
    acousticSimulator, acousticSimulator2, transparentOverdrive, transparentOverdrive2, bluesOverdrive, bluesOverdrive2,
    midBoostOverdrive, midBoostOverdrive2, britishDistortion, britishDistortion2, hardClipDistortion, hardClipDistortion2,
    modernDistortion, modernDistortion2, metalDistortion, metalDistortion2, siliconFuzz, siliconFuzz2,
    germaniumFuzz, germaniumFuzz2, octaveFuzz, octaveFuzz2, tubeSaturation, tubeSaturation2,
    tapeSaturation, tapeSaturation2, cleanCrunch, cleanCrunch2,
    opticalCompressor, opticalCompressor2, fetCompressor, fetCompressor2, guitarSustainer, guitarSustainer2,
    noiseSuppressor, noiseSuppressor2, volumePedal, volumePedal2, expander, expander2, limiter, limiter2,
    cleanBoost, cleanBoost2, analogChorus, analogChorus2, dimensionChorus, dimensionChorus2,
    throughZeroFlanger, throughZeroFlanger2, multiStagePhaser, multiStagePhaser2, digitalDelay, digitalDelay2,
    toneStackEq, toneStackEq2, octaver, octaver2, pitchShifter, pitchShifter2, detune, detune2,
    harmonizer, harmonizer2, expressionPitch, expressionPitch2, polyphonicPitch, polyphonicPitch2, freeze, freeze2,
    swell, swell2, feedbackSimulator, feedbackSimulator2, guitarSynth, guitarSynth2, stereoWidth, stereoWidth2,
    phaseInverter, phaseInverter2, stereoBalance, stereoBalance2,
    standardGate, standardGate2, hardGate, hardGate2, softGate, softGate2, adaptiveGate, adaptiveGate2,
    studioGate, studioGate2, keyedGate, keyedGate2, spectralSuppressor, spectralSuppressor2,
    redvaleDriveOne, redvaleDriveOne2, redvaleDriveTwo, redvaleDriveTwo2, redvaleChorus, redvaleChorus2, count,
    // Asset addresses only. Keep these outside the rack permutation and legacy automation masks.
    amp3, cabinet3, amp4, cabinet4
};

constexpr auto slotCount = static_cast<std::size_t>(Slot::count);
constexpr auto pedalCopySlotCount = static_cast<std::size_t>(Slot::amp2);
constexpr auto dualRigSlotCount = static_cast<std::size_t>(Slot::chorus);
constexpr auto chorusSlotCount = static_cast<std::size_t>(Slot::flanger);
constexpr auto flangerSlotCount = static_cast<std::size_t>(Slot::phaser);
constexpr auto phaserSlotCount = static_cast<std::size_t>(Slot::tremolo);
constexpr auto tremoloSlotCount = static_cast<std::size_t>(Slot::harmonicTremolo);
constexpr auto harmonicTremoloSlotCount = static_cast<std::size_t>(Slot::vibrato);
constexpr auto vibratoSlotCount = static_cast<std::size_t>(Slot::rotary);
constexpr auto rotarySlotCount = static_cast<std::size_t>(Slot::vibe);
constexpr auto vibeSlotCount = static_cast<std::size_t>(Slot::autoPan);
constexpr auto autoPanSlotCount = static_cast<std::size_t>(Slot::bucketBrigade);
constexpr auto bucketBrigadeSlotCount = static_cast<std::size_t>(Slot::tapeEcho);
constexpr auto tapeEchoSlotCount = static_cast<std::size_t>(Slot::pingPong);
constexpr auto pingPongSlotCount = static_cast<std::size_t>(Slot::reverseDelay);
constexpr auto reverseDelaySlotCount = static_cast<std::size_t>(Slot::multiTap);
constexpr auto multiTapSlotCount = static_cast<std::size_t>(Slot::duckingDelay);
constexpr auto duckingDelaySlotCount = static_cast<std::size_t>(Slot::modulatedDelay);
constexpr auto modulatedDelaySlotCount = static_cast<std::size_t>(Slot::shimmerDelay);
constexpr auto shimmerDelaySlotCount = static_cast<std::size_t>(Slot::roomReverb);
constexpr auto roomReverbSlotCount = static_cast<std::size_t>(Slot::plateReverb);
constexpr auto plateReverbSlotCount = static_cast<std::size_t>(Slot::springReverb);
constexpr auto springReverbSlotCount = static_cast<std::size_t>(Slot::chamberReverb);
constexpr auto chamberReverbSlotCount = static_cast<std::size_t>(Slot::cathedralReverb);
constexpr auto cathedralReverbSlotCount = static_cast<std::size_t>(Slot::ambientReverb);
constexpr auto ambientReverbSlotCount = static_cast<std::size_t>(Slot::shimmerReverb);
constexpr auto shimmerReverbSlotCount = static_cast<std::size_t>(Slot::reverseReverb);
constexpr auto reverseReverbSlotCount = static_cast<std::size_t>(Slot::convolutionReverb);
constexpr auto convolutionReverbSlotCount = static_cast<std::size_t>(Slot::graphicEq);
constexpr auto graphicEqSlotCount = static_cast<std::size_t>(Slot::tenBandEq);
constexpr auto tenBandEqSlotCount = static_cast<std::size_t>(Slot::highPass);
constexpr auto highPassSlotCount = static_cast<std::size_t>(Slot::lowPass);
constexpr auto lowPassSlotCount = static_cast<std::size_t>(Slot::wah);
constexpr auto wahSlotCount = static_cast<std::size_t>(Slot::autoWah);
constexpr auto autoWahSlotCount = static_cast<std::size_t>(Slot::envelopeFilter);
constexpr auto envelopeFilterSlotCount = static_cast<std::size_t>(Slot::resonantFilter);
constexpr auto resonantFilterSlotCount = static_cast<std::size_t>(Slot::acousticSimulator);
constexpr auto acousticSimulatorSlotCount = static_cast<std::size_t>(Slot::transparentOverdrive);
constexpr auto transparentOverdriveSlotCount = static_cast<std::size_t>(Slot::bluesOverdrive);
constexpr auto bluesOverdriveSlotCount = static_cast<std::size_t>(Slot::midBoostOverdrive);
constexpr auto midBoostOverdriveSlotCount = static_cast<std::size_t>(Slot::britishDistortion);
constexpr auto britishDistortionSlotCount = static_cast<std::size_t>(Slot::hardClipDistortion);
constexpr auto hardClipDistortionSlotCount = static_cast<std::size_t>(Slot::modernDistortion);
constexpr auto modernDistortionSlotCount = static_cast<std::size_t>(Slot::metalDistortion);
constexpr auto metalDistortionSlotCount = static_cast<std::size_t>(Slot::siliconFuzz);
constexpr auto siliconFuzzSlotCount = static_cast<std::size_t>(Slot::germaniumFuzz);
constexpr auto germaniumFuzzSlotCount = static_cast<std::size_t>(Slot::octaveFuzz);
constexpr auto octaveFuzzSlotCount = static_cast<std::size_t>(Slot::tubeSaturation);
constexpr auto tubeSaturationSlotCount = static_cast<std::size_t>(Slot::tapeSaturation);
constexpr auto tapeSaturationSlotCount = static_cast<std::size_t>(Slot::cleanCrunch);
constexpr auto cleanCrunchSlotCount = static_cast<std::size_t>(Slot::opticalCompressor);
constexpr auto opticalCompressorSlotCount = static_cast<std::size_t>(Slot::fetCompressor);
constexpr auto fetCompressorSlotCount = static_cast<std::size_t>(Slot::guitarSustainer);
constexpr auto guitarSustainerSlotCount = static_cast<std::size_t>(Slot::noiseSuppressor);
constexpr auto noiseSuppressorSlotCount = static_cast<std::size_t>(Slot::volumePedal);
constexpr auto volumePedalSlotCount = static_cast<std::size_t>(Slot::expander);
constexpr auto expanderSlotCount = static_cast<std::size_t>(Slot::limiter);
constexpr auto limiterSlotCount = static_cast<std::size_t>(Slot::cleanBoost);
constexpr auto cleanBoostSlotCount = static_cast<std::size_t>(Slot::analogChorus);
constexpr auto analogChorusSlotCount = static_cast<std::size_t>(Slot::dimensionChorus);
constexpr auto dimensionChorusSlotCount = static_cast<std::size_t>(Slot::throughZeroFlanger);
constexpr auto throughZeroFlangerSlotCount = static_cast<std::size_t>(Slot::multiStagePhaser);
constexpr auto multiStagePhaserSlotCount = static_cast<std::size_t>(Slot::digitalDelay);
constexpr auto digitalDelaySlotCount = static_cast<std::size_t>(Slot::toneStackEq);
constexpr auto toneStackEqSlotCount = static_cast<std::size_t>(Slot::octaver);
constexpr auto octaverSlotCount = static_cast<std::size_t>(Slot::pitchShifter);
constexpr auto pitchShifterSlotCount = static_cast<std::size_t>(Slot::detune);
constexpr auto detuneSlotCount = static_cast<std::size_t>(Slot::harmonizer);
constexpr auto harmonizerSlotCount = static_cast<std::size_t>(Slot::expressionPitch);
constexpr auto expressionPitchSlotCount = static_cast<std::size_t>(Slot::polyphonicPitch);
constexpr auto polyphonicPitchSlotCount = static_cast<std::size_t>(Slot::freeze);
constexpr auto freezeSlotCount = static_cast<std::size_t>(Slot::swell);
constexpr auto swellSlotCount = static_cast<std::size_t>(Slot::feedbackSimulator);
constexpr auto feedbackSimulatorSlotCount = static_cast<std::size_t>(Slot::guitarSynth);
constexpr auto guitarSynthSlotCount = static_cast<std::size_t>(Slot::stereoWidth);
constexpr auto stereoWidthSlotCount = static_cast<std::size_t>(Slot::phaseInverter);
constexpr auto phaseInverterSlotCount = static_cast<std::size_t>(Slot::phaseInverter2) + 1;
constexpr auto stereoBalanceSlotCount = static_cast<std::size_t>(Slot::standardGate);
constexpr auto preRedvaleDriveSlotCount = static_cast<std::size_t>(Slot::redvaleDriveOne);
constexpr auto preRedvaleChorusSlotCount = static_cast<std::size_t>(Slot::redvaleChorus);
constexpr std::size_t bankCount = 2;
using RackOrder = std::array<Slot, slotCount>;

/// Fixed-width membership mask for all supported primary and duplicate rack slots.
class SlotMask
{
public:
    using Word = std::uint64_t;
    static constexpr std::size_t bitsPerWord = std::numeric_limits<Word>::digits;
    using Words = std::array<Word, (slotCount + bitsPerWord - 1) / bitsPerWord>;

    constexpr SlotMask() noexcept = default;
    constexpr SlotMask(Word lowestWord) noexcept { storage.front() = lowestWord; }
    constexpr explicit SlotMask(Words words) noexcept : storage(words) {}
    constexpr const Words& words() const noexcept { return storage; }

    constexpr bool test(std::size_t bit) const noexcept
    {
        return bit < slotCount && (storage[bit / bitsPerWord] & (Word { 1 } << (bit % bitsPerWord))) != 0;
    }

    constexpr std::size_t count() const noexcept
    {
        std::size_t bits = 0;
        for (auto word : storage)
            bits += static_cast<std::size_t>(std::popcount(word));
        return bits;
    }

    constexpr SlotMask& operator&=(const SlotMask& other) noexcept
    {
        for (std::size_t i = 0; i < storage.size(); ++i)
            storage[i] &= other.storage[i];
        return *this;
    }

    constexpr SlotMask& operator|=(const SlotMask& other) noexcept
    {
        for (std::size_t i = 0; i < storage.size(); ++i)
            storage[i] |= other.storage[i];
        return *this;
    }

    friend constexpr SlotMask operator&(SlotMask left, const SlotMask& right) noexcept { return left &= right; }
    friend constexpr SlotMask operator|(SlotMask left, const SlotMask& right) noexcept { return left |= right; }
    friend constexpr SlotMask operator~(SlotMask mask) noexcept
    {
        for (auto& word : mask.storage)
            word = ~word;
        return mask;
    }

    constexpr bool operator==(const SlotMask&) const = default;

private:
    Words storage {};
};

constexpr SlotMask slotMaskFor(std::size_t slots) noexcept
{
    SlotMask::Words words {};
    for (auto& word : words)
    {
        const auto bits = std::min(slots, SlotMask::bitsPerWord);
        word = bits == SlotMask::bitsPerWord ? std::numeric_limits<SlotMask::Word>::max()
                                             : (SlotMask::Word { 1 } << bits) - 1;
        slots -= bits;
    }
    return SlotMask { words };
}

constexpr auto index(Slot slot) noexcept { return static_cast<std::size_t>(slot); }
constexpr auto slotBit(Slot slot) noexcept
{
    SlotMask::Words words {};
    if (index(slot) < slotCount)
        words[index(slot) / SlotMask::bitsPerWord] = SlotMask::Word { 1 } << (index(slot) % SlotMask::bitsPerWord);
    return SlotMask { words };
}
/// Stable primary and duplicate slots assigned to an effect family.
struct EffectSlots { Slot primary, duplicate; };

// Effect order and rack IDs are both persisted. Append new entries to keep existing IDs stable.
inline constexpr std::array slotsByEffect {
    EffectSlots { Slot::gate, Slot::gate2 }, EffectSlots { Slot::compressor, Slot::compressor2 },
    EffectSlots { Slot::drive, Slot::drive2 }, EffectSlots { Slot::amp, Slot::amp2 },
    EffectSlots { Slot::cabinet, Slot::cabinet2 }, EffectSlots { Slot::equalizer, Slot::equalizer2 },
    EffectSlots { Slot::delay, Slot::delay2 }, EffectSlots { Slot::reverb, Slot::reverb2 },
    EffectSlots { Slot::chorus, Slot::chorus2 }, EffectSlots { Slot::flanger, Slot::flanger2 },
    EffectSlots { Slot::phaser, Slot::phaser2 }, EffectSlots { Slot::tremolo, Slot::tremolo2 },
    EffectSlots { Slot::harmonicTremolo, Slot::harmonicTremolo2 }, EffectSlots { Slot::vibrato, Slot::vibrato2 },
    EffectSlots { Slot::rotary, Slot::rotary2 }, EffectSlots { Slot::vibe, Slot::vibe2 },
    EffectSlots { Slot::autoPan, Slot::autoPan2 }, EffectSlots { Slot::bucketBrigade, Slot::bucketBrigade2 },
    EffectSlots { Slot::tapeEcho, Slot::tapeEcho2 }, EffectSlots { Slot::pingPong, Slot::pingPong2 },
    EffectSlots { Slot::reverseDelay, Slot::reverseDelay2 }, EffectSlots { Slot::multiTap, Slot::multiTap2 },
    EffectSlots { Slot::duckingDelay, Slot::duckingDelay2 }, EffectSlots { Slot::modulatedDelay, Slot::modulatedDelay2 },
    EffectSlots { Slot::shimmerDelay, Slot::shimmerDelay2 }, EffectSlots { Slot::roomReverb, Slot::roomReverb2 },
    EffectSlots { Slot::plateReverb, Slot::plateReverb2 }, EffectSlots { Slot::springReverb, Slot::springReverb2 },
    EffectSlots { Slot::chamberReverb, Slot::chamberReverb2 }, EffectSlots { Slot::cathedralReverb, Slot::cathedralReverb2 },
    EffectSlots { Slot::ambientReverb, Slot::ambientReverb2 }, EffectSlots { Slot::shimmerReverb, Slot::shimmerReverb2 },
    EffectSlots { Slot::reverseReverb, Slot::reverseReverb2 }, EffectSlots { Slot::convolutionReverb, Slot::convolutionReverb2 },
    EffectSlots { Slot::graphicEq, Slot::graphicEq2 }, EffectSlots { Slot::tenBandEq, Slot::tenBandEq2 },
    EffectSlots { Slot::highPass, Slot::highPass2 }, EffectSlots { Slot::lowPass, Slot::lowPass2 },
    EffectSlots { Slot::wah, Slot::wah2 }, EffectSlots { Slot::autoWah, Slot::autoWah2 },
    EffectSlots { Slot::envelopeFilter, Slot::envelopeFilter2 }, EffectSlots { Slot::resonantFilter, Slot::resonantFilter2 },
    EffectSlots { Slot::acousticSimulator, Slot::acousticSimulator2 },
    EffectSlots { Slot::transparentOverdrive, Slot::transparentOverdrive2 },
    EffectSlots { Slot::bluesOverdrive, Slot::bluesOverdrive2 },
    EffectSlots { Slot::midBoostOverdrive, Slot::midBoostOverdrive2 },
    EffectSlots { Slot::britishDistortion, Slot::britishDistortion2 },
    EffectSlots { Slot::hardClipDistortion, Slot::hardClipDistortion2 },
    EffectSlots { Slot::modernDistortion, Slot::modernDistortion2 },
    EffectSlots { Slot::metalDistortion, Slot::metalDistortion2 },
    EffectSlots { Slot::siliconFuzz, Slot::siliconFuzz2 },
    EffectSlots { Slot::germaniumFuzz, Slot::germaniumFuzz2 },
    EffectSlots { Slot::octaveFuzz, Slot::octaveFuzz2 },
    EffectSlots { Slot::tubeSaturation, Slot::tubeSaturation2 },
    EffectSlots { Slot::tapeSaturation, Slot::tapeSaturation2 },
    EffectSlots { Slot::cleanCrunch, Slot::cleanCrunch2 },
    EffectSlots { Slot::opticalCompressor, Slot::opticalCompressor2 },
    EffectSlots { Slot::fetCompressor, Slot::fetCompressor2 },
    EffectSlots { Slot::guitarSustainer, Slot::guitarSustainer2 },
    EffectSlots { Slot::noiseSuppressor, Slot::noiseSuppressor2 },
    EffectSlots { Slot::volumePedal, Slot::volumePedal2 },
    EffectSlots { Slot::expander, Slot::expander2 },
    EffectSlots { Slot::limiter, Slot::limiter2 },
    EffectSlots { Slot::cleanBoost, Slot::cleanBoost2 },
    EffectSlots { Slot::analogChorus, Slot::analogChorus2 },
    EffectSlots { Slot::dimensionChorus, Slot::dimensionChorus2 },
    EffectSlots { Slot::throughZeroFlanger, Slot::throughZeroFlanger2 },
    EffectSlots { Slot::multiStagePhaser, Slot::multiStagePhaser2 },
    EffectSlots { Slot::digitalDelay, Slot::digitalDelay2 },
    EffectSlots { Slot::toneStackEq, Slot::toneStackEq2 },
    EffectSlots { Slot::octaver, Slot::octaver2 },
    EffectSlots { Slot::pitchShifter, Slot::pitchShifter2 },
    EffectSlots { Slot::detune, Slot::detune2 },
    EffectSlots { Slot::harmonizer, Slot::harmonizer2 },
    EffectSlots { Slot::expressionPitch, Slot::expressionPitch2 },
    EffectSlots { Slot::polyphonicPitch, Slot::polyphonicPitch2 },
    EffectSlots { Slot::freeze, Slot::freeze2 },
    EffectSlots { Slot::swell, Slot::swell2 },
    EffectSlots { Slot::feedbackSimulator, Slot::feedbackSimulator2 },
    EffectSlots { Slot::guitarSynth, Slot::guitarSynth2 },
    EffectSlots { Slot::stereoWidth, Slot::stereoWidth2 },
    EffectSlots { Slot::phaseInverter, Slot::phaseInverter2 },
    EffectSlots { Slot::stereoBalance, Slot::stereoBalance2 },
    EffectSlots { Slot::standardGate, Slot::standardGate2 },
    EffectSlots { Slot::hardGate, Slot::hardGate2 },
    EffectSlots { Slot::softGate, Slot::softGate2 },
    EffectSlots { Slot::adaptiveGate, Slot::adaptiveGate2 },
    EffectSlots { Slot::studioGate, Slot::studioGate2 },
    EffectSlots { Slot::keyedGate, Slot::keyedGate2 },
    EffectSlots { Slot::spectralSuppressor, Slot::spectralSuppressor2 },
    EffectSlots { Slot::redvaleDriveOne, Slot::redvaleDriveOne2 },
    EffectSlots { Slot::redvaleDriveTwo, Slot::redvaleDriveTwo2 },
    EffectSlots { Slot::redvaleChorus, Slot::redvaleChorus2 }
};
static_assert(slotsByEffect.size() == effectCount && slotCount == bankCount * effectCount);

constexpr Slot primarySlot(Effect effect) noexcept
{
    const auto id = static_cast<std::size_t>(effect);
    return id < effectCount ? slotsByEffect[id].primary : Slot::count;
}

constexpr Slot duplicateSlot(Effect effect) noexcept
{
    const auto id = static_cast<std::size_t>(effect);
    return id < effectCount ? slotsByEffect[id].duplicate : Slot::count;
}

inline constexpr auto primarySlotMask = []
{
    SlotMask mask = 0;
    for (auto slots : slotsByEffect)
        mask |= slotBit(slots.primary);
    return mask;
}();

inline constexpr auto effectsBySlot = []
{
    std::array<Effect, slotCount> effects {};
    effects.fill(Effect::count);
    for (std::size_t i = 0; i < effectCount; ++i)
        effects[index(slotsByEffect[i].primary)] = effects[index(slotsByEffect[i].duplicate)] = static_cast<Effect>(i);
    return effects;
}();

constexpr bool isDuplicate(Slot slot) noexcept
{
    return index(slot) < slotCount && (slotBit(slot) & primarySlotMask) == 0;
}
constexpr std::size_t bankOf(Slot slot) noexcept { return isDuplicate(slot) ? 1u : 0u; }
constexpr Effect effectOf(Slot slot) noexcept
{
    return index(slot) < slotCount ? effectsBySlot[index(slot)] : Effect::count;
}

/// Additional amps and cabinets have asset identities outside the two pedal banks.
inline constexpr std::array rigAmpSlots { Slot::amp, Slot::amp2, Slot::amp3, Slot::amp4 };
inline constexpr std::array rigCabSlots { Slot::cabinet, Slot::cabinet2, Slot::cabinet3, Slot::cabinet4 };
constexpr auto rigBankCount = rigAmpSlots.size();

/// Resolve the asset owner without treating the extra two rigs as duplicate pedal slots.
constexpr std::size_t assetBank(Slot slot) noexcept
{
    if (slot == Slot::amp3 || slot == Slot::cabinet3)
        return 2;
    if (slot == Slot::amp4 || slot == Slot::cabinet4)
        return 3;
    return bankOf(slot);
}

constexpr Effect assetEffect(Slot slot) noexcept
{
    const auto bank = assetBank(slot);
    if (bank < bankCount)
        return effectOf(slot);
    return slot == rigAmpSlots[bank] ? Effect::amp : Effect::cabinet;
}

/// Expand the legacy effect order into a full stable slot permutation.
constexpr RackOrder rackOrder(const Order& base) noexcept
{
    RackOrder order {};
    for (std::size_t i = 0; i < slotCount; ++i)
        order[i] = static_cast<Slot>(i);
    for (std::size_t i = 0; i < effectCount; ++i)
        order[index(slotsByEffect[i].primary)] = primarySlot(base[i]);
    return order;
}

inline constexpr RackOrder defaultRackOrder = rackOrder(serialOrder);
inline constexpr SlotMask allSlots = slotMaskFor(slotCount);

/// Check that the rack order contains each supported slot exactly once.
constexpr bool isValid(const RackOrder& order) noexcept
{
    SlotMask seen = 0;
    for (const auto slot : order)
    {
        const auto bit = slotBit(slot);
        if (bit == 0 || (seen & bit) != 0)
            return false;
        seen |= bit;
    }
    return true;
}
} // namespace cyfrin
