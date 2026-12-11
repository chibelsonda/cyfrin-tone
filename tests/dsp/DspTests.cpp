#include "core/dsp/Convolver.h"
#include "features/presets/EffectPreset.h"
#include "core/audio/Engine.h"
#include "core/graph/SignalRouting.h"
#include "core/serialization/Wave.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <numbers>
#include <stdexcept>
#include <thread>
#include <vector>

namespace
{
void expect(bool expression, const char* message)
{
    if (!expression)
        throw std::runtime_error(message);
}
void convolver()
{
    std::vector<float> ir(300);
    ir[0] = 0.5f;
    ir[127] = -0.15f;
    ir[128] = 0.3f;
    ir[278] = 0.11f;
    cyfrin::Convolver convolution;
    convolution.prepare(ir);
    for (std::size_t i = 0; i < 700; ++i)
    {
        const auto offset = i >= convolution.partitionSize ? i - convolution.partitionSize : ir.size();
        const auto required = offset < ir.size() ? ir[offset] : 0.0f;
        expect(std::abs(convolution.process(i == 0 ? 1.0f : 0.0f) - required) < 1.0e-5f, "FFT convolution differs from impulse");
    }
}
void bypassAndMeters()
{
    auto values = cyfrin::defaults();
    values[cyfrin::index(cyfrin::Param::bypass)] = 1;
    std::array<float, 2048> left {}, right {};
    left[0] = right[0] = 0.5f;
    left[12] = std::numeric_limits<float>::infinity();
    right[13] = std::numeric_limits<float>::quiet_NaN();
    cyfrin::Engine engine;
    engine.prepare(48000);
    engine.process(left.data(), right.data(), 32, values);
    expect(std::abs(engine.meters().inputPeak - 0.5f) < 1e-6f, "Input peak is incorrect");
    engine.process(left.data() + 32, right.data() + 32, left.size() - 32, values);
    expect(left == right, "Mono-expanded bypass must have equal channels");
    expect(left[cyfrin::Engine::latency] == 0.5f, "Bypass does not honor reported latency");
    left[cyfrin::Engine::latency] = 0;
    expect(std::all_of(left.begin(), left.end(), [](float sample) { return sample == 0; }), "Bypass added a spurious sample");
}
void delayTiming()
{
    auto values = cyfrin::defaults();
    values[cyfrin::index(cyfrin::Param::delayTime)] = 100;
    values[cyfrin::index(cyfrin::Param::delayMix)] = 50;
    values[cyfrin::index(cyfrin::Param::delayFeedback)] = 0;
    cyfrin::StereoEcho echo;
    echo.prepare(48000);
    echo.configure(values, 120, true);
    for (int i = 0; i <= 5620; ++i)
    {
        const auto input = i == 0 ? 1.0f : 0.0f;
        const auto output = echo.process({ input, input });
        const auto left = i == 0 || i == 4800 ? 0.5f : 0.0f;
        const auto right = i == 0 || i == 5616 ? 0.5f : 0.0f;
        expect(std::abs(output[0] - left) < 0.001f && std::abs(output[1] - right) < 0.001f, "Stereo delay time is incorrect");
    }
}
void referenceRigs()
{
    for (unsigned rate : { 44100u, 48000u, 88200u, 96000u })
    {
        for (const auto& preset : cyfrin::factoryPresets())
        {
            cyfrin::Engine engine;
            engine.prepare(rate);
            std::vector<float> left(rate / 2), right(left.size());
            for (std::size_t i = 0; i < left.size(); ++i)
            {
                const auto angle = 2.0 * std::numbers::pi * 196.0 * static_cast<double>(i) / rate;
                left[i] = right[i] = static_cast<float>(0.15 * (std::sin(angle) + 0.26 * std::sin(3.0 * angle)));
            }
            const auto dry = left;
            auto order = cyfrin::serialOrder;
            for (std::size_t i = 0; i < left.size();)
            {
                const auto count = std::min(i % 1373 + 32, left.size() - i);
                if (i > left.size() / 2)
                    std::swap(order[0], order[1]);
                engine.process(left.data() + i, right.data() + i, count, preset.values, order);
                i += count;
            }
            float difference = 0, peak = 0, stereo = 0;
            for (std::size_t i = 0; i < left.size(); ++i)
            {
                expect(std::isfinite(left[i]) && std::isfinite(right[i]), "Rig produced invalid samples");
                peak = std::max(peak, std::abs(left[i]));
                difference += std::abs(left[i] - dry[i]);
                stereo += std::abs(left[i] - right[i]);
            }
            expect(peak > 0.01f && peak < 0.98f, "Reference rig gain is outside its target");
            expect(difference > 1.0f, "Rig did not process audio");
            if (preset.values[cyfrin::index(cyfrin::Param::delayOn)] > 0.5f)
                expect(stereo > 0.01f, "Stereo rig produced mono audio");
        }
    }
}
void waveRoundTrip()
{
    const auto path = std::filesystem::current_path() / "cyfrin-wave-test.wav";
    const cyfrin::Wave original { 48000, { 0, -0.5f, 0.5f }, { 0, 0.2f, 0 } };
    cyfrin::writeWave(path, original);
    const auto decoded = cyfrin::readWave(path, 4, 1024);
    expect(original.left == decoded.left && original.right == decoded.right, "WAV differs after round-trip");
    bool rejected = false;
    try { (void) cyfrin::readWave(path, 2, 1024); }
    catch (const std::runtime_error&) { rejected = true; }
    std::filesystem::remove(path);
    expect(rejected, "Oversized WAV was accepted");
}
void neuralCapture()
{
    if (!cyfrin::NamModel::available())
        return;
    const auto path = std::filesystem::current_path() / "cyfrin-neural-test.nam";
    {
        std::ofstream model(path);
        model << R"({"version":"0.5.4","architecture":"LSTM","sample_rate":48000,
            "config":{"input_size":1,"hidden_size":1,"num_layers":1},
            "weights":[0,0,0,0,2,0,0,0,2,-2,0,2,0,0,1,0]})";
    }

    auto model = cyfrin::NamModel::load(path, 48000);
    auto copy = cyfrin::NamModel::load(path, 48000);
    expect(model->loaded(), "Valid NAM model did not load");
    bool mismatchRejected = false;
    try { (void) cyfrin::NamModel::load(path, 44100); }
    catch (const std::runtime_error&) { mismatchRejected = true; }
    expect(mismatchRejected, "NAM rate mismatch was accepted");
    std::filesystem::remove(path);

    auto values = cyfrin::defaults();
    for (const auto effect : cyfrin::effectSwitches)
        values[cyfrin::index(effect)] = 0;
    values[cyfrin::index(cyfrin::Param::ampOn)] = 1;
    values[cyfrin::index(cyfrin::Param::output)] = 0;
    cyfrin::Engine engine;
    engine.prepare(48000, {}, std::move(model));
    std::array<float, 1024> left {}, right {};
    left[0] = 0.25f;
    engine.process(left.data(), right.data(), left.size(), values);
    expect(left[cyfrin::Engine::latency] > 0.20f && right[cyfrin::Engine::latency] == 0,
           "NAM audio processing or channel separation failed");

    const auto original = left[cyfrin::Engine::latency];
    const auto order = cyfrin::defaultRackOrder;
    const cyfrin::RackChain chain { order, cyfrin::slotBit(cyfrin::Slot::amp2), { 0, 0, 1 } };
    auto duplicate = values;
    duplicate[cyfrin::index(cyfrin::Param::namOutput)] = -6;
    values[cyfrin::index(cyfrin::Param::branchBlend)] = 100;
    cyfrin::Engine::RigAssets assets;
    assets.models[1] = std::move(copy);
    engine.prepareRig(48000, std::move(assets));
    left.fill(0);
    right.fill(0);
    left[0] = 0.25f;
    engine.processRack(left.data(), right.data(), left.size(), chain.renderValues(values),
                       chain.renderValues(duplicate, true), order, 120, false, chain.renderSection());
    expect(std::abs(left[cyfrin::Engine::latency] - original * std::pow(10.0f, -0.3f)) < 0.0001f
           && right[cyfrin::Engine::latency] == 0,
           "The second amp's NAM capture or output trim was not applied to its branch");
}
void cabinetSwap()
{
    auto values = cyfrin::defaults();
    for (auto command : cyfrin::effectSwitches)
        values[cyfrin::index(command)] = 0;
    values[cyfrin::index(cyfrin::Param::cabOn)] = 1;
    values[cyfrin::index(cyfrin::Param::output)] = 0;
    cyfrin::Engine engine;
    engine.prepare(48000);
    std::array<float, 2048> buffer {};
    buffer[0] = 0.5f;
    engine.process(buffer.data(), nullptr, buffer.size(), values);
    float impulse = 1.0f;
    engine.publishCabinet(cyfrin::Engine::prepareCabinet(48000, std::span(&impulse, 1)));
    buffer.fill(0);
    engine.process(buffer.data(), nullptr, buffer.size(), values);
    buffer[0] = 0.5f;
    engine.process(buffer.data(), nullptr, buffer.size(), values);
    expect(buffer[cyfrin::Engine::latency] > 0.25f, "Imported cabinet did not replace the factory impulse");
    engine.publishCabinet(cyfrin::Engine::prepareCabinet(48000));
    engine.process(buffer.data(), nullptr, buffer.size(), values);
}

void serialRoutingHistory()
{
    using cyfrin::Effect;
    using cyfrin::Slot;
    const cyfrin::Order original { Effect::gate, Effect::drive, Effect::compressor, Effect::amp,
                                   Effect::delay, Effect::cabinet, Effect::equalizer, Effect::reverb };
    const cyfrin::Order moved { Effect::gate, Effect::amp, Effect::compressor, Effect::cabinet,
                                Effect::delay, Effect::drive, Effect::equalizer, Effect::reverb };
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
    const auto encoded = cyfrin::SignalRouting::encode(moved);
    expect(cyfrin::SignalRouting::decode(encoded) == moved, "The saved routing did not round-trip");
    expect(cyfrin::SignalRouting::encode(cyfrin::serialOrder) == 0xfac688u,
           "The original preset order encoding changed");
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
    expect(SignalRouting::decodeRack(encoded) == defaultRackOrder && (encoded >> 60u) == index(Slot::cabinet2),
           "Slot 16 did not survive round-trip in the highest nibble");
    constexpr auto olderOrder = 0xDCBA9876543210ull;
    expect(SignalRouting::decodeRack(olderOrder, pedalCopySlotCount) == defaultRackOrder &&
           ParallelSection::decode(0x221, 4) == ParallelSection { 1, 2, 2 } &&
           ParallelSection::decode(ParallelSection{ 0, 16, 0 }.encode()) == ParallelSection { 0, 16, 0 },
           "Legacy topology migration or the full-width branch encoding failed");
}

void dualRigAudio()
{
    using namespace cyfrin;
    constexpr RackOrder order { Slot::amp, Slot::cabinet, Slot::amp2, Slot::cabinet2,
        Slot::gate, Slot::compressor, Slot::drive, Slot::equalizer, Slot::delay, Slot::reverb,
        Slot::gate2, Slot::compressor2, Slot::drive2, Slot::equalizer2, Slot::delay2, Slot::reverb2 };
    const RackChain chain { order, slotBit(Slot::amp) | slotBit(Slot::cabinet) | slotBit(Slot::amp2) | slotBit(Slot::cabinet2),
                            { 0, 2, 2 } };
    expect(chain.valid(), "Dual-rig fixture did not create two complete branches");

    const std::array primaryIr { 0.80f, 0.0f, -0.15f };
    const std::array secondIr { 0.40f, 0.20f, 0.13f, 0.0f, 0.1f };
    auto primary = defaults();
    primary[index(Param::output)] = 0;
    primary[index(Param::ampGain)] = 15;
    primary[index(Param::ampMaster)] = -4;
    auto second = primary;
    second[index(Param::ampGain)] = 88;
    second[index(Param::cabLowCut)] = 184;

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
    const auto dual = [&](float b, bool replaceSecond)
    {
        Engine engine;
        Engine::RigAssets assets;
        assets.cabinets[0] = Engine::prepareCabinet(48000, primaryIr);
        assets.cabinets[1] = Engine::prepareCabinet(48000, replaceSecond ? std::span<const float>(primaryIr)
                                                                       : std::span<const float>(secondIr));
        engine.prepareRig(48000, std::move(assets));
        auto a = primary;
        a[index(Param::branchBlend)] = b;
        const auto render = [&](Block& buffer)
        {
            engine.processRack(buffer.data(), nullptr, buffer.size(), chain.renderValues(a),
                               chain.renderValues(second, true), order, 120, false, chain.renderSection());
        };
        if (replaceSecond)
        {
            engine.publishCabinet(Engine::prepareCabinet(48000, secondIr), Slot::cabinet2);
            Block silence {};
            render(silence);
        }
        auto audio = input;
        render(audio);
        return audio;
    };

    const auto a = dual(0, false);
    const auto b = dual(100, false);
    const auto mixed = dual(50, false);
    const auto swapped = dual(100, true);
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
        difference += std::abs(a[i] - b[i]);
    }
    expect(difference > 1.0f, "Distinct amp and cabinet settings produced indistinguishable branches");
}

void effectPresetFiles()
{
    using cyfrin::Effect;
    using cyfrin::Param;
    const auto defaults = cyfrin::defaults();
    for (std::size_t i = 0; i < cyfrin::effectCount; ++i)
    {
        const auto effect = static_cast<Effect>(i);
        const auto ids = cyfrin::effectPresetParameters(effect);
        cyfrin::EffectPreset preset { effect };
        for (std::size_t j = 0; j < ids.size(); ++j)
            preset.settings[j] = defaults[cyfrin::index(ids[j])];
        const auto data = cyfrin::encodeEffectPreset(preset);
        const auto restored = cyfrin::decodeEffectPreset(data);
        expect(restored && restored->effect == effect && restored->settings == preset.settings,
               "A module preset lost settings during round-trip");
        expect(data.find(cyfrin::parameters[cyfrin::index(cyfrin::effectSwitches[i])].id) == std::string::npos,
               "An effect preset captured the module bypass state");
    }
    const auto amp = cyfrin::effectPresetParameters(Effect::amp);
    expect(std::find(amp.begin(), amp.end(), Param::namOutput) != amp.end(), "Amp preset omitted the capture trim");
    const auto delay = cyfrin::effectPresetParameters(Effect::delay);
    expect(std::find(delay.begin(), delay.end(), Param::delayDivision) != delay.end(),
           "Delay preset omitted the tempo division");

    constexpr std::string_view ember = "CyfrinEffect 1\r\ndrive\r\ndrive_tone=25\r\ndrive_level=-1.3\r\ndrive_gain=62";
    const auto imported = cyfrin::decodeEffectPreset(ember);
    expect(imported && imported->settings[0] == 62.0f && imported->settings[1] == 25.0f,
           "Windows line endings or reordered settings failed to load");
    for (const auto invalid : {
        "CyfrinEffect 2\ndrive\ndrive_gain=36\ndrive_tone=48\ndrive_level=0\n",
        "CyfrinEffect 1\nunknown\ndrive_gain=36\ndrive_tone=48\ndrive_level=0\n",
        "CyfrinEffect 1\ndrive\ndrive_gain=36\ndrive_tone=48\n",
        "CyfrinEffect 1\ndrive\ndrive_gain=36\ndrive_gain=48\ndrive_level=0\n",
        "CyfrinEffect 1\ndrive\ndrive_gain=36\ndrive_tone=48\namp_master=0\n",
        "CyfrinEffect 1\ndrive\ndrive_gain=nan\ndrive_tone=48\ndrive_level=0\n",
        "CyfrinEffect 1\ndrive\ndrive_gain=101\ndrive_tone=48\ndrive_level=0\n",
        "CyfrinEffect 1\ndrive\ndrive_gain=36x\ndrive_tone=48\ndrive_level=0\n",
        "CyfrinEffect 1\ndrive\ndrive_gain=36\ndrive_tone=48\ndrive_level=0\noutput=-3\n" })
        expect(!cyfrin::decodeEffectPreset(invalid), "Invalid module preset was accepted");
    expect(!cyfrin::decodeEffectPreset(std::string(cyfrin::effectPresetByteLimit + 1, 'x')),
           "Oversized effect preset was accepted");
}
} // namespace

int main()
{
    try
    {
        convolver();
        bypassAndMeters();
        delayTiming();
        referenceRigs();
        for (const auto& studio : cyfrin::studioPresets())
        {
            for (const auto effect : { cyfrin::Param::gateOn, cyfrin::Param::compOn, cyfrin::Param::eqOn,
                                       cyfrin::Param::delayOn, cyfrin::Param::reverbOn })
                expect(studio.values[cyfrin::index(effect)] == 0, "Focused preset enabled an effect outside the studio");
            expect(studio.values[cyfrin::index(cyfrin::Param::ampOn)] == 1, "Focused preset bypassed the amplifier");
        }
        waveRoundTrip();
        cabinetSwap();
        neuralCapture();
        serialRoutingHistory();
        serialRoutingMembership();
        serialRoutingAudio();
        independentPedalSlots();
        parallelRoutingHistory();
        parallelRoutingAudio();
        dualRigSnapshots();
        dualRigAudio();
        effectPresetFiles();
        auto invalid = cyfrin::serialOrder;
        invalid[0] = invalid[1];
        expect(!cyfrin::isValid(invalid) && cyfrin::isValid(cyfrin::serialOrder), "Order validation failed");
        const auto dry = cyfrin::recommendTone("warm clean no delay dry");
        expect(dry[cyfrin::index(cyfrin::Param::delayOn)] == 0 && dry[cyfrin::index(cyfrin::Param::reverbOn)] == 0,
               "Tone generation ignored dry request");
        std::cout << "DSP, WAV, order and cabinet integration tests passed\n";
    }
    catch (const std::exception& exception)
    {
        std::cerr << exception.what() << '\n';
        return 1;
    }
}
