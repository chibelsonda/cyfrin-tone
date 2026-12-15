#include "TestSuites.h"
#include "TestSupport.h"
#include "core/audio/Engine.h"
#include "core/graph/SignalRouting.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <numbers>
#include <span>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

namespace cyfrin::test
{
namespace
{
void serialRoutingHistory()
{
    using cyfrin::Effect;
    using cyfrin::Slot;
    const auto withFront = [](std::array<Effect, 7> front)
    {
        auto order = cyfrin::serialOrder;
        std::ranges::copy(front, order.begin());
        return order;
    };
    const auto original = withFront({ Effect::gate, Effect::drive, Effect::compressor, Effect::amp,
                                     Effect::delay, Effect::cabinet, Effect::equalizer });
    const auto moved = withFront({ Effect::gate, Effect::amp, Effect::compressor, Effect::cabinet,
                                  Effect::delay, Effect::drive, Effect::equalizer });
    cyfrin::SignalRouting routing;
    routing.restore({ original, cyfrin::studioEffects });
    expect(!routing.move(Slot::drive, Slot::drive)
           && !routing.move(Slot::drive, Slot::delay), "Invalid moves entered routing history");
    expect(routing.move(Slot::drive, Slot::cabinet) && routing.audioChain().order == cyfrin::rackOrder(moved),
           "Chain move changed a hidden slot or moved the wrong stages");
    expect(routing.undo() && routing.audioChain().order == cyfrin::rackOrder(original) && routing.state().canRedo, "Chain undo failed");
    expect(routing.redo() && routing.audioChain().order == cyfrin::rackOrder(moved) && !routing.state().canRedo, "Chain redo failed");
    expect(routing.undo() && routing.move(Slot::amp, Slot::drive)
           && !routing.redo(), "A new move failed to discard the redo branch");

    routing.restore({ original, cyfrin::studioEffects });
    expect(!routing.state().canUndo && !routing.state().canRedo, "Restoring a session kept old routing edits");
    for (int i = 0; i < 65; ++i)
        expect(routing.move(Slot::drive, Slot::amp), "Repeated chain moves stopped working");
    int undoCount = 0;
    while (undoCount < 65 && routing.undo())
        ++undoCount;
    expect(undoCount == 32, "Routing history did not retain its bounded undo window");
    expect(cyfrin::SignalRouting::decodeLegacyOrder(0xfac688u) == cyfrin::serialOrder,
           "The original preset order did not migrate with the chorus slot appended");
}

void serialRoutingMembership()
{
    using cyfrin::Slot;
    using Placement = cyfrin::SignalRouting::Placement;
    const auto visible = [](const cyfrin::RackChain& chain)
    {
        std::vector<Slot> effects;
        std::copy_if(chain.order.begin(), chain.order.end(), std::back_inserter(effects),
                     [&chain](Slot effect) { return chain.contains(effect); });
        return effects;
    };
    cyfrin::SignalRouting routing;
    const auto original = routing.audioChain();
    expect(!routing.insert(Slot::amp) && !routing.insert(Slot::gate, Slot::delay)
           && !routing.remove(Slot::reverb) && !routing.replace(Slot::amp, Slot::cabinet)
           && !routing.state().canUndo, "An unavailable module edit entered history");
    expect(routing.insert(Slot::gate, Slot::amp, Placement::before)
           && visible(routing.audioChain()) == std::vector { Slot::drive, Slot::gate, Slot::amp, Slot::cabinet },
           "Insertion did not respect the anchor position");
    expect(routing.insert(Slot::reverb)
           && visible(routing.audioChain()).back() == Slot::reverb, "Append did not insert at the end");
    const auto inserted = routing.audioChain();
    expect(routing.replace(Slot::gate, Slot::delay)
           && visible(routing.audioChain()) == std::vector { Slot::drive, Slot::delay, Slot::amp,
                                                        Slot::cabinet, Slot::reverb },
           "Replacement did not preserve the source slot");
    expect(routing.remove(Slot::amp) && !routing.audioChain().contains(Slot::amp), "Removal did not update membership");

    auto values = cyfrin::defaults();
    values[cyfrin::index(cyfrin::Param::ampGain)] = 73.0f;
    values[cyfrin::index(cyfrin::Param::delayOn)] = 1.0f;
    const auto rendered = routing.audioChain().renderValues(values);
    expect(rendered[cyfrin::index(cyfrin::Param::ampOn)] == 0.0f
           && rendered[cyfrin::index(cyfrin::Param::delayOn)] == 1.0f
           && rendered[cyfrin::index(cyfrin::Param::ampGain)] == 73.0f,
           "An absent module was enabled or its saved settings were altered");
    expect(routing.undo() && routing.undo() && routing.audioChain() == inserted && routing.redo()
           && routing.audioChain().contains(Slot::delay), "Module edits did not undo and redo in order");
    routing.restore({ cyfrin::serialOrder, 0 });
    expect(visible(routing.audioChain()).empty() && !routing.state().canUndo, "Empty chain did not restore");

    cyfrin::Engine engine;
    engine.prepare(48000);
    auto emptySettings = routing.audioChain().renderValues(values);
    emptySettings[cyfrin::index(cyfrin::Param::output)] = 0.0f;
    std::array<float, 512> impulse {};
    impulse.front() = 0.25f;
    engine.processRack(impulse.data(), nullptr, impulse.size(), emptySettings, {}, routing.audioChain().order, 120, false);
    std::array<float, 512> aligned {};
    aligned[cyfrin::Engine::latency] = 0.25f;
    expect(impulse == aligned, "Removing every module changed the reported dry-path latency");

    expect(routing.insert(Slot::amp) && visible(routing.audioChain()) == std::vector { Slot::amp },
           "Insertion into an empty chain failed");
    routing.restore(original);
    expect(routing.audioChain() == original, "Factory membership did not restore");
}

void serialRoutingAudio()
{
    constexpr std::size_t switchFrame = 4096;
    std::array<float, 8192> baseline {};
    for (std::size_t i = 0; i < baseline.size(); ++i)
        baseline[i] = static_cast<float>(0.13 * std::sin(2 * std::numbers::pi * 147.0 * i / 48000.0));
    auto edited = baseline;
    const auto values = cyfrin::studioPresets().front().values;
    auto revisedOrder = cyfrin::serialOrder;
    std::swap(revisedOrder[2], revisedOrder[3]);
    cyfrin::Engine unchangedRig, editedRig;
    unchangedRig.prepare(48000);
    editedRig.prepare(48000);
    unchangedRig.process(baseline.data(), nullptr, baseline.size(), values);
    editedRig.process(edited.data(), nullptr, switchFrame, values);
    for (auto offset = switchFrame; offset < edited.size(); offset += 37)
        editedRig.process(edited.data() + offset, nullptr, std::min<std::size_t>(37, edited.size() - offset),
                          values, revisedOrder);

    expect(std::abs(baseline[switchFrame] - edited[switchFrame]) < 1.0e-6f,
           "Changing routing immediately replaced the previous signal");
    float difference = 0.0f;
    for (auto offset = switchFrame; offset < edited.size(); ++offset)
    {
        expect(std::isfinite(edited[offset]) && std::abs(edited[offset]) < 0.98f,
               "Reordering the active rig produced invalid output");
        if (offset > switchFrame + 1024)
            difference += std::abs(edited[offset] - baseline[offset]);
    }
    expect(difference > 1.0f, "Reordering the active amp and pedal did not change the rendered audio");
}

void independentPedalSlots()
{
    using cyfrin::Param;
    using cyfrin::Slot;
    cyfrin::SignalRouting routing;
    auto order = cyfrin::defaultRackOrder;
    std::swap(order[order.size() - 1], order[order.size() - 2]);
    routing.restore({ order, cyfrin::slotBit(Slot::delay) });
    expect(routing.audioChain().order == order, "The last two slots changed order in the real-time snapshot");
    expect(cyfrin::SignalRouting::decodeRack(cyfrin::SignalRouting::encodeRack(order)) == order,
           "Version 3 rack order did not round-trip");

    expect(routing.insert(Slot::delay2, Slot::delay), "A second delay could not be inserted");
    const auto original = routing.audioChain();
    expect(routing.move(Slot::delay2, Slot::delay) && routing.undo() && routing.audioChain() == original,
           "Moving or undoing a copy changed its slot identity");
    expect(routing.remove(Slot::delay2) && routing.audioChain().contains(Slot::delay) && routing.undo(),
           "Removing a duplicate changed the original delay");
    expect(routing.audioChain() == original, "Undo did not restore the duplicate");

    auto primary = cyfrin::defaults();
    primary[cyfrin::index(Param::output)] = 0.0f;
    primary[cyfrin::index(Param::delayOn)] = 1.0f;
    primary[cyfrin::index(Param::delayTime)] = 100.0f;
    primary[cyfrin::index(Param::delayMix)] = 50.0f;
    primary[cyfrin::index(Param::delayFeedback)] = 0.0f;
    auto duplicate = primary;
    duplicate[cyfrin::index(Param::delayTime)] = 250.0f;
    cyfrin::Engine engine;
    engine.prepare(48000);
    std::vector<float> left(18000);
    left.front() = 0.25f;
    engine.processRack(left.data(), nullptr, left.size(), original.renderValues(primary),
                       original.renderValues(duplicate, true), original.order, 120.0, false);
    for (const auto delay : { 0u, 4800u, 12000u, 16800u })
        expect(std::abs(left[cyfrin::Engine::latency + delay] - 0.0625f) < 0.001f,
               "The two serial delays did not retain independent times or histories");
}

void parallelRoutingHistory()
{
    using namespace cyfrin;
    SignalRouting routing;
    const auto serial = routing.audioChain();
    expect(!routing.splitBefore(Slot::delay) && !routing.makeSerial(), "Invalid split entered history");
    expect(routing.splitBefore(Slot::amp) && routing.audioChain().parallel == ParallelSection { 1, 1, 0 },
           "Split did not leave a dry branch and serial stages on each side");
    expect(routing.moveToSection(Slot::cabinet, ChainSection::branchB) &&
           routing.audioChain().parallel == ParallelSection { 1, 1, 1 }, "Cabinet did not move into branch B");
    expect(routing.insert(Slot::delay, Slot::amp) && routing.insert(Slot::reverb),
           "Insertion in a branch or after the join failed");
    auto added = routing.audioChain();
    expect(added.parallel == ParallelSection { 1, 2, 1 } &&
           added.parallel.at(added.visiblePosition(Slot::reverb)) == ChainSection::after,
           "Anchored insertion left the branch or append entered a branch");
    expect(routing.move(Slot::delay, Slot::cabinet) && routing.replace(Slot::delay, Slot::delay2) &&
           routing.audioChain().parallel == ParallelSection { 1, 1, 2 }, "Reorder or replacement changed the wrong branch");
    expect(routing.undo() && routing.undo() && routing.audioChain() == added && routing.redo(),
           "Undo or redo lost the split or the original slot");
    expect(routing.remove(Slot::amp) && routing.audioChain().parallel.branchA == 0 && routing.undo(),
           "Removing a branch's last effect did not restore dry routing");
    expect(routing.makeSerial() && !routing.audioChain().parallel.active() && routing.undo()
           && routing.audioChain().parallel.active(), "Join or undo did not restore the expected topology");
    auto invalid = added;
    invalid.parallel.branchB = slotCount;
    routing.restore(invalid);
    expect(routing.audioChain() != invalid, "A split extending past the chain was accepted");
    routing.restore(serial);
    expect(routing.splitBefore(Slot::drive) && routing.moveToSection(Slot::drive, ChainSection::before)
           && routing.audioChain() == serial, "Moving the final branch module out left an empty split");

    auto order = defaultRackOrder;
    std::reverse(order.begin(), order.end());
    for (std::size_t start = 0; start <= slotCount; ++start)
        for (std::size_t a = 0; a <= slotCount - start; ++a)
            for (std::size_t b = 0; b <= slotCount - start - a; ++b)
            {
                const ParallelSection shape { start, a, b };
                if (!shape.valid(slotCount))
                    continue;
                const RackChain full { order, allSlots, shape };
                routing.restore(full);
                expect(routing.audioChain() == full && routing.audioChain().renderSection() == shape
                       && ParallelSection::decode(shape.encode()) == shape,
                       "A supported split or slot permutation failed to round-trip");
            }
}

// With effect processing bypassed, aligned dry impulses should match exactly.
void parallelRoutingAudio()
{
    using namespace cyfrin;
    const auto order = defaultRackOrder;
    auto values = defaults();
    for (auto enabled : effectSwitches)
        values[index(enabled)] = 0;
    values[index(Param::output)] = 0;

    // The second route straddles the 6-sample drive/amp stages and the 128-sample cabinet stage.
    for (const auto split : { ParallelSection { 2, 3, 0 }, ParallelSection { 2, 2, 1 }, ParallelSection { 2, 0, 3 } })
        for (const auto mix : { 0.0f, 50.0f, 100.0f })
        {
            values[index(Param::branchBlend)] = mix;
            Engine engine;
            engine.prepare(48000);
            std::array<float, 340> left {}, right {}, expectedLeft {}, expectedRight {};
            left[0] = expectedLeft[Engine::latency] = 0.25f;
            right[5] = expectedRight[Engine::latency + 5] = -0.5f;
            for (std::size_t offset = 0; offset < left.size(); offset += 17)
                engine.processRack(left.data() + offset, right.data() + offset, 17, values, {}, order, 120, false, split);
            expect(left == expectedLeft && right == expectedRight,
                   "The dry and compensated branches did not align at exactly the reported latency");
        }

    values[index(Param::branchBlend)] = 50;
    values[index(Param::delayOn)] = 1;
    values[index(Param::delayFeedback)] = 0;
    values[index(Param::delayMix)] = 50;
    values[index(Param::delayTime)] = 100;
    auto copy = values;
    copy[index(Param::delayTime)] = 250;
    SignalRouting routing;
    routing.restore({ order, slotBit(Slot::delay) | slotBit(Slot::delay2), { 0, 1, 1 } });
    const auto chain = routing.audioChain();
    Engine engine;
    engine.prepare(48000);
    std::vector<float> samples(18000);
    samples[0] = 0.25f;
    engine.processRack(samples.data(), nullptr, samples.size(), values, copy, chain.order, 120, false, chain.renderSection());
    expect(std::abs(samples[Engine::latency] - 0.125f) < 0.001f &&
           std::abs(samples[Engine::latency + 4800] - 0.0625f) < 0.001f &&
           std::abs(samples[Engine::latency + 12000] - 0.0625f) < 0.001f &&
           std::abs(samples[Engine::latency + 16800]) < 0.001f,
           "Parallel delays were chained or did not blend at the expected levels and times");

    // Repeated edits must keep the output aligned while the new delay lines warm up.
    Engine changing;
    changing.prepare(48000);
    const auto dry = RackChain { order, 0 }.renderValues(values);
    std::array<float, 3072> input {}, rendered {};
    for (std::size_t i = 0; i < input.size(); ++i)
        input[i] = rendered[i] = static_cast<float>(0.20 * std::sin(0.06 * static_cast<double>(i)));
    for (std::size_t offset = 0; offset < input.size(); offset += 32)
    {
        const ParallelSection split = offset < 512 || offset >= 2400 ? ParallelSection {}
            : offset < 656 ? ParallelSection { 2, 2, 1 } : ParallelSection { 0, 3, 7 };
        changing.processRack(rendered.data() + offset, nullptr, 32, dry, {}, order, 120, false, split);
    }
    expect(std::equal(rendered.begin() + Engine::latency, rendered.end(), input.begin()),
           "Live split edits leaked a stale sample or changed dry path latency");
}

void dualRigSnapshots()
{
    using namespace cyfrin;
    const RackChain original;
    auto order = defaultRackOrder;
    std::reverse(order.begin(), order.end());
    const RackChain parallel { order, allSlots, { 0, 8, 8 } };
    SignalRouting routing;
    std::atomic<bool> done { false };
    std::jthread writer([&]
    {
        for (unsigned i = 0; i < 20000; ++i)
            routing.restore(i % 2 == 0 ? original : parallel);
        done.store(true, std::memory_order_release);
    });
    do
    {
        const auto observed = routing.audioChain();
        expect(observed == original || observed == parallel, "Audio observed a partially published routing edit");
    } while (!done.load(std::memory_order_acquire));
    expect(routing.audioChain() == parallel, "Audio did not receive the last routing edit");

    const auto encoded = SignalRouting::encodeRack(defaultRackOrder);
    constexpr std::string_view legacy = "0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ-_";
    constexpr auto preNoiseSuppressorSlots = slotMaskFor(guitarSustainerSlotCount);
    constexpr auto preNoiseSuppressorMembership = "18446744073709551615:18014398509481983";
    expect(SignalRouting::decodeRack(encoded) == defaultRackOrder
           && SignalRouting::decodeMembership(SignalRouting::encodeMembership(allSlots), allSlots) == allSlots
           && SignalRouting::encodeMembership(preNoiseSuppressorSlots) == preNoiseSuppressorMembership
           && SignalRouting::decodeMembership(preNoiseSuppressorMembership, allSlots) == preNoiseSuppressorSlots
           && SignalRouting::decodeMembership("18446744073709551615", slotMaskFor(shimmerReverbSlotCount))
               == slotMaskFor(shimmerReverbSlotCount)
           && !SignalRouting::decodeMembership("18446744073709551616", allSlots)
           && !SignalRouting::decodeMembership("0:18014398509481984", preNoiseSuppressorSlots)
           && SignalRouting::decodeMembership("0:9223372036854775808", allSlots) == slotBit(Slot::cleanBoost2)
           && !SignalRouting::decodeMembership("0:9223372036854775808", slotMaskFor(limiterSlotCount))
           && !SignalRouting::decodeMembership("0::2", allSlots)
           && !SignalRouting::decodeMembership("0:2:", allSlots)
           && !SignalRouting::decodeMembership("0:2:1", slotMaskFor(limiterSlotCount))
           && !SignalRouting::decodeMembership("9223372036854775808", slotMaskFor(ambientReverbSlotCount)),
           "Expanded rack encoding did not preserve or validate the second membership word");
    const auto oldRack = SignalRouting::encodeRack(defaultRackOrder, acousticSimulatorSlotCount);
    expect(oldRack.ends_with("52535455") && SignalRouting::decodeRack(oldRack, acousticSimulatorSlotCount) == defaultRackOrder,
           "Version 65 rack order did not migrate with the transparent overdrive slots appended");
    const auto lucentRack = SignalRouting::encodeRack(defaultRackOrder, transparentOverdriveSlotCount);
    expect(lucentRack.ends_with("525354555657")
           && SignalRouting::decodeRack(lucentRack, transparentOverdriveSlotCount) == defaultRackOrder,
           "Version 66 rack order did not migrate with the blues overdrive slots appended");
    const auto briarRack = SignalRouting::encodeRack(defaultRackOrder, bluesOverdriveSlotCount);
    expect(briarRack.ends_with("5253545556575859")
           && SignalRouting::decodeRack(briarRack, bluesOverdriveSlotCount) == defaultRackOrder,
           "Version 67 rack order did not migrate with the mid-boost overdrive slots appended");
    const auto keystoneRack = SignalRouting::encodeRack(defaultRackOrder, midBoostOverdriveSlotCount);
    expect(keystoneRack.ends_with("52535455565758595a5b")
           && SignalRouting::decodeRack(keystoneRack, midBoostOverdriveSlotCount) == defaultRackOrder,
           "Version 68 rack order did not migrate with the British distortion slots appended");
    const auto redcrestRack = SignalRouting::encodeRack(defaultRackOrder, britishDistortionSlotCount);
    expect(redcrestRack.ends_with("52535455565758595a5b5c5d")
           && SignalRouting::decodeRack(redcrestRack, britishDistortionSlotCount) == defaultRackOrder,
           "Version 69 rack order did not migrate with the hard-clipping distortion slots appended");
    const auto rivetRack = SignalRouting::encodeRack(defaultRackOrder, hardClipDistortionSlotCount);
    expect(rivetRack.ends_with("52535455565758595a5b5c5d5e5f")
           && SignalRouting::decodeRack(rivetRack, hardClipDistortionSlotCount) == defaultRackOrder,
           "Version 70 rack order did not migrate with the modern distortion slots appended");
    const auto gravemarkRack = SignalRouting::encodeRack(defaultRackOrder, modernDistortionSlotCount);
    expect(gravemarkRack.ends_with("52535455565758595a5b5c5d5e5f6061")
           && SignalRouting::decodeRack(gravemarkRack, modernDistortionSlotCount) == defaultRackOrder,
           "Version 71 rack order did not migrate with the metal distortion slots appended");
    const auto slaglineRack = SignalRouting::encodeRack(defaultRackOrder, metalDistortionSlotCount);
    expect(slaglineRack.ends_with("52535455565758595a5b5c5d5e5f60616263")
           && SignalRouting::decodeRack(slaglineRack, metalDistortionSlotCount) == defaultRackOrder,
           "Version 72 rack order did not migrate with the silicon fuzz slots appended");
    const auto quillRack = SignalRouting::encodeRack(defaultRackOrder, siliconFuzzSlotCount);
    expect(quillRack.ends_with("52535455565758595a5b5c5d5e5f606162636465")
           && SignalRouting::decodeRack(quillRack, siliconFuzzSlotCount) == defaultRackOrder,
           "Version 73 rack order did not migrate with the germanium fuzz slots appended");
    const auto patinaRack = SignalRouting::encodeRack(defaultRackOrder, germaniumFuzzSlotCount);
    expect(patinaRack.ends_with("52535455565758595a5b5c5d5e5f6061626364656667")
           && SignalRouting::decodeRack(patinaRack, germaniumFuzzSlotCount) == defaultRackOrder,
           "Version 74 rack order did not migrate with the octave fuzz slots appended");
    const auto halationRack = SignalRouting::encodeRack(defaultRackOrder, octaveFuzzSlotCount);
    expect(halationRack.ends_with("52535455565758595a5b5c5d5e5f60616263646566676869")
           && SignalRouting::decodeRack(halationRack, octaveFuzzSlotCount) == defaultRackOrder,
           "Version 75 rack order did not migrate with the tube saturation slots appended");
    const auto filamentRack = SignalRouting::encodeRack(defaultRackOrder, tubeSaturationSlotCount);
    expect(filamentRack.ends_with("52535455565758595a5b5c5d5e5f606162636465666768696a6b")
           && SignalRouting::decodeRack(filamentRack, tubeSaturationSlotCount) == defaultRackOrder,
           "Version 76 rack order did not migrate with the tape saturation slots appended");
    const auto oxideRack = SignalRouting::encodeRack(defaultRackOrder, tapeSaturationSlotCount);
    expect(oxideRack.ends_with("52535455565758595a5b5c5d5e5f606162636465666768696a6b6c6d")
           && SignalRouting::decodeRack(oxideRack, tapeSaturationSlotCount) == defaultRackOrder,
           "Version 77 rack order did not migrate with the clean-to-crunch drive slots appended");
    const auto daybreakRack = SignalRouting::encodeRack(defaultRackOrder, cleanCrunchSlotCount);
    expect(daybreakRack.ends_with("52535455565758595a5b5c5d5e5f606162636465666768696a6b6c6d6e6f")
           && SignalRouting::decodeRack(daybreakRack, cleanCrunchSlotCount) == defaultRackOrder,
           "Version 78 rack order did not migrate with the optical compressor slots appended");
    const auto phosphorRack = SignalRouting::encodeRack(defaultRackOrder, opticalCompressorSlotCount);
    expect(phosphorRack.ends_with("52535455565758595a5b5c5d5e5f606162636465666768696a6b6c6d6e6f7071")
           && SignalRouting::decodeRack(phosphorRack, opticalCompressorSlotCount) == defaultRackOrder,
           "Version 79 rack order did not migrate with the FET compressor slots appended");
    const auto latchRack = SignalRouting::encodeRack(defaultRackOrder, fetCompressorSlotCount);
    expect(latchRack.ends_with("52535455565758595a5b5c5d5e5f606162636465666768696a6b6c6d6e6f70717273")
           && SignalRouting::decodeRack(latchRack, fetCompressorSlotCount) == defaultRackOrder,
           "Version 80 rack order did not migrate with the guitar sustainer slots appended");
    expect(SignalRouting::decodeRack(encoded.substr(0, 2 * guitarSustainerSlotCount), guitarSustainerSlotCount)
               == defaultRackOrder,
           "Version 81 rack order did not migrate with the noise suppressor slots appended");
    expect(SignalRouting::decodeRack(encoded.substr(0, 2 * noiseSuppressorSlotCount), noiseSuppressorSlotCount)
               == defaultRackOrder,
           "Version 82 rack order did not migrate with the volume pedal slots appended");
    expect(SignalRouting::decodeRack(encoded.substr(0, 2 * volumePedalSlotCount), volumePedalSlotCount) == defaultRackOrder,
           "Version 83 rack order did not migrate with the expander slots appended");
    expect(SignalRouting::decodeRack(encoded.substr(0, 2 * expanderSlotCount), expanderSlotCount) == defaultRackOrder,
           "Version 84 rack order did not migrate with the limiter slots appended");
    expect(SignalRouting::decodeRack(encoded.substr(0, 2 * limiterSlotCount), limiterSlotCount) == defaultRackOrder,
           "Version 85 rack order did not migrate with the clean boost slots appended");
    expect(SignalRouting::decodeRack(encoded.substr(0, 2 * cleanBoostSlotCount), cleanBoostSlotCount) == defaultRackOrder,
           "Version 86 rack order did not migrate with the analog chorus slots appended");
    const auto chorusCopies = slotBit(Slot::analogChorus) | slotBit(Slot::analogChorus2);
    expect(SignalRouting::encodeMembership(chorusCopies) == "0:0:3"
           && SignalRouting::decodeMembership("0:0:3", allSlots) == chorusCopies
           && !SignalRouting::decodeMembership("0:0:3", slotMaskFor(cleanBoostSlotCount)),
           "The third membership word did not validate both analog chorus slots");
    expect(SignalRouting::decodeRack(encoded.substr(0, 2 * analogChorusSlotCount), analogChorusSlotCount) == defaultRackOrder,
           "Version 87 rack order did not migrate with the dimension chorus slots appended");
    const auto dimensionCopies = slotBit(Slot::dimensionChorus) | slotBit(Slot::dimensionChorus2);
    expect(SignalRouting::encodeMembership(dimensionCopies) == "0:0:12"
           && SignalRouting::decodeMembership("0:0:12", allSlots) == dimensionCopies
           && !SignalRouting::decodeMembership("0:0:12", slotMaskFor(analogChorusSlotCount)),
           "Dimension chorus slots did not preserve the version 87 membership boundary");
    expect(SignalRouting::decodeRack(encoded.substr(0, 2 * dimensionChorusSlotCount), dimensionChorusSlotCount)
               == defaultRackOrder,
           "Version 88 rack order did not migrate with the through-zero slots appended");
    expect(SignalRouting::decodeRack(encoded.substr(0, 2 * throughZeroFlangerSlotCount), throughZeroFlangerSlotCount)
               == defaultRackOrder,
           "Version 89 rack order did not migrate with the multi-stage phaser slots appended");
    expect(SignalRouting::decodeRack(encoded.substr(0, 2 * multiStagePhaserSlotCount), multiStagePhaserSlotCount)
               == defaultRackOrder,
           "Version 90 rack order did not migrate with the digital delay slots appended");
    expect(SignalRouting::decodeRack(encoded.substr(0, 2 * digitalDelaySlotCount), digitalDelaySlotCount) == defaultRackOrder,
           "Version 91 rack order did not migrate with the tone stack slots appended");
    expect(SignalRouting::decodeRack(encoded.substr(0, 2 * toneStackEqSlotCount), toneStackEqSlotCount) == defaultRackOrder,
           "Version 92 rack order did not migrate with the octaver slots appended");
    expect(SignalRouting::decodeRack(encoded.substr(0, 2 * octaverSlotCount), octaverSlotCount) == defaultRackOrder,
           "Version 93 rack order did not migrate with the pitch shifter slots appended");
    expect(SignalRouting::decodeRack(encoded.substr(0, 2 * pitchShifterSlotCount), pitchShifterSlotCount) == defaultRackOrder,
           "Version 94 rack order did not migrate with the detune slots appended");
    expect(SignalRouting::decodeRack(encoded.substr(0, 2 * detuneSlotCount), detuneSlotCount) == defaultRackOrder,
           "Version 95 rack order did not migrate with the harmonizer slots appended");
    expect(SignalRouting::decodeLegacyRack(legacy, shimmerReverbSlotCount) == defaultRackOrder,
           "Version 29 rack order did not migrate with the later reverb slots appended");
    expect(SignalRouting::decodeRack(encoded.substr(0, 2 * reverseReverbSlotCount), reverseReverbSlotCount) == defaultRackOrder,
           "Version 30 rack order did not migrate with the convolution reverb slots appended");
    expect(SignalRouting::decodeRack(encoded.substr(0, 2 * convolutionReverbSlotCount), convolutionReverbSlotCount) == defaultRackOrder,
           "Version 31 rack order did not migrate with the graphic EQ slots appended");
    expect(SignalRouting::decodeRack(encoded.substr(0, 2 * graphicEqSlotCount), graphicEqSlotCount) == defaultRackOrder,
           "Version 32 rack order did not migrate with the ten-band EQ slots appended");
    expect(SignalRouting::decodeRack(encoded.substr(0, 2 * tenBandEqSlotCount), tenBandEqSlotCount) == defaultRackOrder,
           "Version 33 rack order did not migrate with the high-pass slots appended");
    expect(SignalRouting::decodeRack(encoded.substr(0, 2 * highPassSlotCount), highPassSlotCount) == defaultRackOrder,
           "Version 34 rack order did not migrate with the low-pass slots appended");
    expect(SignalRouting::decodeRack(encoded.substr(0, 2 * lowPassSlotCount), lowPassSlotCount) == defaultRackOrder,
           "Version 35 rack order did not migrate with the wah slots appended");
    expect(SignalRouting::decodeRack(encoded.substr(0, 2 * wahSlotCount), wahSlotCount) == defaultRackOrder,
           "Version 36 rack order did not migrate with the auto-wah slots appended");
    expect(SignalRouting::decodeRack(encoded.substr(0, 2 * autoWahSlotCount), autoWahSlotCount) == defaultRackOrder,
           "Version 37 rack order did not migrate with the envelope filter slots appended");
    expect(SignalRouting::decodeRack(encoded.substr(0, 2 * envelopeFilterSlotCount), envelopeFilterSlotCount) == defaultRackOrder,
           "Version 38 rack order did not migrate with the resonant filter slots appended");
    expect(SignalRouting::decodeRack(encoded.substr(0, 2 * resonantFilterSlotCount), resonantFilterSlotCount) == defaultRackOrder,
           "Version 39 rack order did not migrate with the acoustic simulator slots appended");
    expect(SignalRouting::decodeLegacyRack(legacy.substr(0, chorusSlotCount), chorusSlotCount) == defaultRackOrder,
           "Version 6 rack order did not migrate with the flanger slots appended");
    expect(SignalRouting::decodeLegacyRack(legacy.substr(0, flangerSlotCount), flangerSlotCount) == defaultRackOrder,
           "Version 7 rack order did not migrate with the phaser slots appended");
    expect(SignalRouting::decodeLegacyRack(legacy.substr(0, phaserSlotCount), phaserSlotCount) == defaultRackOrder,
           "Version 8 rack order did not migrate with the tremolo slots appended");
    expect(SignalRouting::decodeLegacyRack(legacy.substr(0, tremoloSlotCount), tremoloSlotCount) == defaultRackOrder,
           "Version 9 rack order did not migrate with the harmonic tremolo slots appended");
    expect(SignalRouting::decodeLegacyRack(legacy.substr(0, harmonicTremoloSlotCount), harmonicTremoloSlotCount) == defaultRackOrder,
           "Version 10 rack order did not migrate with the vibrato slots appended");
    expect(SignalRouting::decodeLegacyRack(legacy.substr(0, vibratoSlotCount), vibratoSlotCount) == defaultRackOrder,
           "Version 11 rack order did not migrate with the rotary slots appended");
    expect(SignalRouting::decodeLegacyRack(legacy.substr(0, rotarySlotCount), rotarySlotCount) == defaultRackOrder,
           "Version 12 rack order did not migrate with the optical vibe slots appended");
    expect(SignalRouting::decodeLegacyRack(legacy.substr(0, vibeSlotCount), vibeSlotCount) == defaultRackOrder,
           "Version 13 rack order did not migrate with the auto-pan slots appended");
    expect(SignalRouting::decodeLegacyRack(legacy.substr(0, autoPanSlotCount), autoPanSlotCount) == defaultRackOrder,
           "Version 14 rack order did not migrate with the bucket-brigade delay slots appended");
    expect(SignalRouting::decodeLegacyRack(legacy.substr(0, bucketBrigadeSlotCount), bucketBrigadeSlotCount) == defaultRackOrder,
           "Version 15 rack order did not migrate with the tape echo slots appended");
    expect(SignalRouting::decodeLegacyRack(legacy.substr(0, tapeEchoSlotCount), tapeEchoSlotCount) == defaultRackOrder,
           "Version 16 rack order did not migrate with the ping-pong delay slots appended");
    expect(SignalRouting::decodeLegacyRack(legacy.substr(0, pingPongSlotCount), pingPongSlotCount) == defaultRackOrder,
           "Version 17 rack order did not migrate with the reverse delay slots appended");
    expect(SignalRouting::decodeLegacyRack(legacy.substr(0, reverseDelaySlotCount), reverseDelaySlotCount) == defaultRackOrder,
           "Version 18 rack order did not migrate with the multi-tap delay slots appended");
    expect(SignalRouting::decodeLegacyRack(legacy.substr(0, multiTapSlotCount), multiTapSlotCount) == defaultRackOrder,
           "Version 19 rack order did not migrate with the ducking delay slots appended");
    expect(SignalRouting::decodeLegacyRack(legacy.substr(0, duckingDelaySlotCount), duckingDelaySlotCount) == defaultRackOrder,
           "Version 20 rack order did not migrate with the modulated delay slots appended");
    expect(SignalRouting::decodeLegacyRack(legacy.substr(0, modulatedDelaySlotCount), modulatedDelaySlotCount) == defaultRackOrder,
           "Version 21 rack order did not migrate with the shimmer delay slots appended");
    expect(SignalRouting::decodeLegacyRack(legacy.substr(0, shimmerDelaySlotCount), shimmerDelaySlotCount) == defaultRackOrder,
           "Version 22 rack order did not migrate with the room reverb slots appended");
    expect(SignalRouting::decodeLegacyRack(legacy.substr(0, roomReverbSlotCount), roomReverbSlotCount) == defaultRackOrder,
           "Version 23 rack order did not migrate with the plate reverb slots appended");
    expect(SignalRouting::decodeLegacyRack(legacy.substr(0, plateReverbSlotCount), plateReverbSlotCount) == defaultRackOrder,
           "Version 24 rack order did not migrate with the spring reverb slots appended");
    expect(SignalRouting::decodeLegacyRack(legacy.substr(0, springReverbSlotCount), springReverbSlotCount) == defaultRackOrder,
           "Version 25 rack order did not migrate with the chamber reverb slots appended");
    expect(SignalRouting::decodeLegacyRack(legacy.substr(0, chamberReverbSlotCount), chamberReverbSlotCount) == defaultRackOrder,
           "Version 26 rack order did not migrate with the cathedral reverb slots appended");
    expect(SignalRouting::decodeLegacyRack(legacy.substr(0, cathedralReverbSlotCount), cathedralReverbSlotCount) == defaultRackOrder,
           "Version 27 rack order did not migrate with the ambient reverb slots appended");
    expect(SignalRouting::decodeLegacyRack(legacy.substr(0, ambientReverbSlotCount), ambientReverbSlotCount) == defaultRackOrder,
           "Version 28 rack order did not migrate with the shimmer reverb slots appended");
    constexpr auto olderOrder = 0xDCBA9876543210ull;
    expect(SignalRouting::decodeLegacyRack(olderOrder, pedalCopySlotCount) == defaultRackOrder &&
           SignalRouting::decodeLegacyRack(0xFEDCBA9876543210ull, dualRigSlotCount) == defaultRackOrder &&
           ParallelSection::decode(0x221, 4) == ParallelSection { 1, 2, 2 } &&
           ParallelSection::decode(0x841, 5) == ParallelSection { 1, 2, 2 } &&
           ParallelSection::decode(0x207f, 6) == ParallelSection { 63, 1, 2 } &&
           ParallelSection::decode(0x8081, 7) == ParallelSection { 1, 1, 2 } &&
           ParallelSection::decode(ParallelSection{ 0, slotCount, 0 }.encode()) == ParallelSection { 0, slotCount, 0 } &&
           ParallelSection::decode(ParallelSection{ 0, 0, slotCount }.encode()) == ParallelSection { 0, 0, slotCount },
           "Legacy topology migration or the full-width branch encoding failed");
    const auto truncated = encoded.substr(0, encoded.size() - 2);
    expect(!SignalRouting::decodeRack(truncated) &&
           !SignalRouting::decodeRack(truncated + encoded.substr(0, 2)) &&
           !SignalRouting::decodeRack(truncated + ".1") &&
           !SignalRouting::decodeRack(truncated + "ff") &&
           !SignalRouting::decodeLegacyRack("0123456789abcdefgi", chorusSlotCount), "Invalid expanded routes were accepted");

    SignalRouting edits;
    edits.restore({ defaultRackOrder, 0 });
    expect(edits.insert(Slot::reverseReverb) && edits.insert(Slot::reverseReverb2, Slot::reverseReverb)
           && edits.remove(Slot::reverseReverb2) && edits.undo(), "The second membership word could not track rack edits");
    const auto restored = edits.audioPlayback();
    expect(restored.chain.contains(Slot::reverseReverb) && restored.chain.contains(Slot::reverseReverb2)
           && restored.chain.included.count() == 2
           && restored.removalRevisions[index(Slot::reverseReverb2)] == 1,
           "Undo lost a high slot or its recorded removal");
}

void dualRigAudio()
{
    using namespace cyfrin;
    auto order = defaultRackOrder;
    auto position = order.begin();
    for (const auto slot : { Slot::amp, Slot::cabinet, Slot::amp2, Slot::cabinet2 })
    {
        const auto source = std::find(position, order.end(), slot);
        std::rotate(position, source, std::next(source));
        ++position;
    }
    const RackChain chain { order, slotBit(Slot::amp) | slotBit(Slot::cabinet) | slotBit(Slot::amp2) | slotBit(Slot::cabinet2),
                            { 0, 2, 2 } };
    expect(chain.valid(), "Dual-rig fixture did not create two complete branches");

    const std::array primaryIr { 0.80f, 0.0f, -0.15f };
    const std::array secondIr { 0.40f, 0.20f, 0.13f, 0.0f, 0.1f };
    auto primary = defaults();
    primary[index(Param::output)] = 0;
    primary[index(Param::ampGain)] = 15;
    primary[index(Param::ampMaster)] = -4;
    primary[index(Param::cabLevel)] = -6.5f;
    auto second = primary;
    second[index(Param::ampGain)] = 88;
    second[index(Param::cabLowCut)] = 184;
    second[index(Param::cabLevel)] = 2.0f;

    using Block = std::array<float, 2048>;
    Block input {};
    for (std::size_t i = 0; i < 900; ++i)
        input[i] = static_cast<float>(0.18 * std::sin(0.053 * static_cast<double>(i)));

    const auto inIsolation = [&](Values values, std::span<const float> ir)
    {
        Engine engine;
        engine.prepare(48000, ir);
        auto audio = input;
        engine.process(audio.data(), nullptr, audio.size(), chain.renderValues(values));
        return audio;
    };
    const auto dual = [&](float b, bool replaceSecond, bool stereoOutput = false)
    {
        Engine engine;
        Engine::RigAssets assets;
        assets.cabinets[0] = Engine::prepareCabinet(48000, primaryIr);
        assets.cabinets[1] = Engine::prepareCabinet(48000, replaceSecond ? std::span<const float>(primaryIr)
                                                                       : std::span<const float>(secondIr));
        engine.prepareRig(48000, std::move(assets));
        auto a = primary;
        a[index(Param::branchBlend)] = b;
        a[index(Param::cabPan)] = -100.0f;
        auto rightBranch = second;
        rightBranch[index(Param::cabPan)] = 100.0f;
        const auto render = [&](Block& left, float* right)
        {
            engine.processRack(left.data(), right, left.size(), chain.renderValues(a),
                               chain.renderValues(rightBranch, true), order, 120, false, chain.renderSection());
        };
        if (replaceSecond)
        {
            engine.publishCabinet(Engine::prepareCabinet(48000, secondIr), Slot::cabinet2);
            Block silence {};
            render(silence, nullptr);
        }
        auto audio = std::array{ input, input };
        render(audio[0], stereoOutput ? audio[1].data() : nullptr);
        return audio;
    };

    const auto a = dual(0, false)[0];
    const auto b = dual(100, false)[0];
    const auto mixed = dual(50, false)[0];
    const auto swapped = dual(100, true)[0];
    const auto stereo = dual(50, false, true);
    const auto expectedA = inIsolation(primary, primaryIr);
    const auto expectedB = inIsolation(second, secondIr);
    float difference = 0;
    for (std::size_t i = 0; i < a.size(); ++i)
    {
        expect(std::abs(a[i] - expectedA[i]) < 0.0001f && std::abs(b[i] - expectedB[i]) < 0.0001f,
               "The two complete rigs did not match their independent, latency-aligned chains");
        expect(std::abs(mixed[i] - std::lerp(a[i], b[i], 0.5f)) < 0.0001f,
               "Independent dual rigs did not blend coherently");
        expect(std::abs(swapped[i] - b[i]) < 0.0001f, "Replacing the second cabinet affected the wrong rig");
        expect(std::abs(stereo[0][i] - 0.5f * expectedA[i]) < 0.0001f
               && std::abs(stereo[1][i] - 0.5f * expectedB[i]) < 0.0001f,
               "The split cabinet rig leaked across channels or changed the branch latency");
        difference += std::abs(a[i] - b[i]);
    }
    expect(difference > 1.0f, "Distinct amp and cabinet settings produced indistinguishable branches");
}
} // namespace

void runSignalRoutingTests()
{
    serialRoutingHistory();
    serialRoutingMembership();
    serialRoutingAudio();
    independentPedalSlots();
    parallelRoutingHistory();
    parallelRoutingAudio();
    dualRigSnapshots();
    dualRigAudio();
}
} // namespace cyfrin::test
