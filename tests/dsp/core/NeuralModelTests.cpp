#include "TestSuites.h"
#include "TestSupport.h"
#include "core/audio/Engine.h"
#include "core/graph/SignalRouting.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

namespace cyfrin::test
{
namespace
{
void writeNeuralFixture(const std::filesystem::path& path, std::string_view gearType = {})
{
    std::ofstream model(path);
    model << R"({"version":"0.5.4","architecture":"LSTM","sample_rate":48000,)";
    if (!gearType.empty())
        model << R"("metadata":{"gear_type":")" << gearType << R"("},)";
    model << R"("config":{"input_size":1,"hidden_size":1,"num_layers":1},
        "weights":[0,0,0,0,2,0,0,0,2,-2,0,2,0,0,1,0]})";
}

void neuralCapture()
{
    if (!cyfrin::NamModel::available())
        return;
    const auto path = std::filesystem::current_path() / "cyfrin-neural-test.nam";
    writeNeuralFixture(path);

    auto model = cyfrin::NamModel::load(path, 48000);
    auto copy = cyfrin::NamModel::load(path, 48000);
    expect(model->loaded(), "Valid NAM model did not load");
    bool unsupportedRateRejected = false;
    try { (void) cyfrin::NamModel::load(path, 16000); }
    catch (const std::runtime_error&) { unsupportedRateRejected = true; }
    expect(unsupportedRateRejected, "NAM playback accepted a rate outside the engine's range");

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

    for (const auto rate : { 44100, 96000 })
    {
        auto converted = NamModel::load(path, rate);
        const auto expected = Engine::latency + converted->conversionLatency();
        expect(expected > Engine::latency, "A mismatched capture did not reserve conversion delay");
        engine.prepare(rate);
        engine.replaceModel(std::move(converted), Slot::amp2);
        expect(engine.configuredLatency(chain.included) == expected, "Live model replacement did not report the new delay");

        left.fill(0);
        right.fill(0);
        engine.processRack(left.data(), right.data(), left.size(), values, duplicate,
                           RackPlayback { chain }, 120.0, false);
        left[200] = 0.25f;
        engine.processRack(left.data(), right.data(), left.size(), values, duplicate,
                           RackPlayback { chain }, 120.0, false);
        expect(std::max_element(left.begin(), left.end()) - left.begin() == static_cast<std::ptrdiff_t>(200 + expected)
                   && left[200 + expected] > 0.08f && right[200 + expected] == 0,
               "Resampled NAM was out of time on the second parallel branch or leaked across channels");

        engine.replaceModel(std::make_unique<NamModel>(), Slot::amp2);
        expect(engine.configuredLatency(chain.included) == Engine::latency, "Clearing NAM kept the conversion delay");
    }
    std::filesystem::remove(path);
}

void neuralLibraryMetadata()
{
    using namespace cyfrin;
    if (!NamModel::available())
        return;
    const auto path = std::filesystem::current_path() / "cyfrin-library-metadata-test.nam";
    writeNeuralFixture(path);
    auto contents = NamFile::read(path);
    std::filesystem::remove(path);
    const auto untagged = NamFile::parse(contents).metadata;
    expect(untagged.name.empty() && untagged.category == NamCategory::unknown && untagged.matchesRate(48000),
           "An untagged capture lacked the default library metadata");

    contents.insert(1, R"("metadata":{"name":"Studio Clean","modeled_by":"Fixture Author","gear_make":"Cyfrin","gear_model":"Vesper","gear_type":"amp_cab"},)");
    const auto tagged = NamFile::parse(contents).metadata;
    expect(tagged.name == "Studio Clean" && tagged.author == "Fixture Author" && tagged.make == "Cyfrin"
           && tagged.model == "Vesper" && tagged.category == NamCategory::ampCab && tagged.includesCabinet()
           && !tagged.matchesRate(44100), "The library failed to read the capture's metadata or compatibility");

    bool rejected = false;
    try { (void) NamFile::parse("{\"architecture\":\"Linear\"}"); }
    catch (const std::exception&) { rejected = true; }
    expect(rejected, "The library admitted a capture that the playback backend cannot load");
}

void neuralCalibration()
{
    using namespace cyfrin;
    if (!NamModel::available())
        return;
    const auto path = std::filesystem::current_path() / "cyfrin-calibration-test.nam";
    writeNeuralFixture(path);
    const auto fixture = NamFile::read(path);
    std::filesystem::remove(path);
    const auto withMetadata = [&fixture](std::string_view metadata)
    {
        auto source = fixture;
        source.insert(1, "\"metadata\":{" + std::string(metadata) + "},");
        return source;
    };
    const auto calibrated = withMetadata(R"("input_level_dbu":-8,"output_level_dbu":3)");
    const auto inputOnly = withMetadata(R"("input_level_dbu":-8,"output_level_dbu":"3")");
    const auto outputOnly = withMetadata(R"("input_level_dbu":200,"output_level_dbu":3)");
    const auto levels = NamFile::parse(calibrated).metadata.calibration;
    expect(levels.inputDbu == -8.0f && levels.outputDbu == 3.0f
           && levels.inputOffset(-2.0f) == 6.0f && levels.outputOffset(9.0f) == -6.0f,
           "NAM input and output calibration used the wrong analog references or gain directions");
    expect(!NamFile::parse(inputOnly).metadata.calibration.outputDbu
           && !NamFile::parse(outputOnly).metadata.calibration.inputDbu,
           "Invalid optional calibration metadata was used in playback");

    auto raw = defaults();
    for (const auto control : effectSwitches)
        raw[index(control)] = 0.0f;
    raw[index(Param::ampOn)] = 1.0f;
    raw[index(Param::output)] = 0.0f;
    raw[index(Param::namInput)] = -3.0f;
    raw[index(Param::namOutput)] = 2.0f;

    auto enabled = raw;
    enabled[index(Param::namCalibrateInput)] = 1.0f;
    enabled[index(Param::namCalibrateOutput)] = 1.0f;
    enabled[index(Param::namInputReference)] = -2.0f;
    enabled[index(Param::namOutputReference)] = 9.0f;
    auto expected = raw;
    expected[index(Param::namInput)] += 6.0f;
    expected[index(Param::namOutput)] -= 6.0f;

    Engine engine;
    const auto render = [&](std::string_view source, const Values& controls, Slot target)
    {
        {
            std::ofstream capture(path);
            capture << source;
        }
        Engine::RigAssets assets;
        assets.models[bankOf(target)] = NamModel::load(path, 48000);
        std::filesystem::remove(path);
        engine.prepareRig(48000, std::move(assets));
        RackChain chain { defaultRackOrder, slotBit(target) };
        std::array<std::array<float, 768>, 2> audio {};
        for (std::size_t i = 0; i < 64; ++i)
        {
            audio[0][i] = 0.19f * std::cos(0.11f * static_cast<float>(i));
            audio[1][i] = -0.08f * std::cos(0.17f * static_cast<float>(i));
        }
        const auto& primary = target == Slot::amp ? controls : raw;
        const auto& duplicate = target == Slot::amp2 ? controls : raw;
        engine.processRack(audio[0].data(), audio[1].data(), audio[0].size(), primary, duplicate, RackPlayback{ chain }, 120, false);
        return audio;
    };

    const auto oldOutput = render(fixture, raw, Slot::amp);
    expect(render(calibrated, raw, Slot::amp) == oldOutput && render(fixture, enabled, Slot::amp) == oldOutput,
           "Capture metadata or a missing calibration field changed the manual level");
    for (const auto slot : { Slot::amp, Slot::amp2 })
    {
        const auto processed = render(calibrated, enabled, slot);
        expect(processed == render(fixture, expected, slot) && processed != oldOutput,
               "NAM calibration did not add to the manual trims in the selected amp slot");
    }
    auto inputExpected = expected;
    inputExpected[index(Param::namOutput)] = raw[index(Param::namOutput)];
    auto outputExpected = expected;
    outputExpected[index(Param::namInput)] = raw[index(Param::namInput)];
    expect(render(inputOnly, enabled, Slot::amp) == render(fixture, inputExpected, Slot::amp)
           && render(outputOnly, enabled, Slot::amp) == render(fixture, outputExpected, Slot::amp),
           "One missing capture reference changed the other channel's calibration or manual trim");
}

void neuralCabinetBypass()
{
    using namespace cyfrin;
    if (!NamModel::available())
        return;
    const auto path = std::filesystem::current_path() / "cyfrin-cabinet-metadata-test.nam";
    const auto capture = [&path](std::string_view gearType)
    {
        writeNeuralFixture(path, gearType);
        auto model = NamModel::load(path, 48000);
        std::filesystem::remove(path);
        return model;
    };
    expect(capture("amp_cab")->includesCabinet() && capture("amp_pedal_cab")->includesCabinet()
           && capture("amp+cab")->includesCabinet() && capture("full_rig")->includesCabinet()
           && !capture("amp")->includesCabinet() && !capture("pedal_amp")->includesCabinet()
           && !capture("studio")->includesCabinet() && !capture({})->includesCabinet(),
           "The NAM capture was classified using the wrong cabinet metadata");

    const auto chainFor = [](std::initializer_list<Slot> audible, ParallelSection split = {})
    {
        RackChain chain { {}, {}, split };
        auto cursor = chain.order.begin();
        for (const auto slot : audible)
        {
            *cursor++ = slot;
            chain.included |= slotBit(slot);
        }
        for (const auto slot : defaultRackOrder)
            if (!chain.contains(slot))
                *cursor++ = slot;
        return chain;
    };
    const auto serial = chainFor({ Slot::amp, Slot::equalizer, Slot::cabinet });
    const auto reversed = chainFor({ Slot::cabinet, Slot::amp });
    const auto split = chainFor({ Slot::amp2, Slot::cabinet, Slot::amp, Slot::cabinet2 }, { 0, 2, 2 });
    const auto sharedBefore = chainFor({ Slot::amp, Slot::cabinet, Slot::cabinet2 }, { 1, 1, 1 });
    const auto sharedAfter = chainFor({ Slot::amp, Slot::amp2, Slot::cabinet }, { 0, 1, 1 });
    auto values = defaults();
    for (const auto enabled : effectSwitches)
        values[index(enabled)] = 0.0f;
    values[index(Param::input)] = values[index(Param::output)] = 0.0f;
    values[index(Param::ampOn)] = values[index(Param::cabOn)] = 1.0f;
    values[index(Param::branchBlend)] = 50.0f;
    auto dryCabinet = values;
    dryCabinet[index(Param::cabOn)] = 0.0f;
    Engine engine;
    const auto prepare = [&](std::string_view primary, std::string_view second, CabinetConvolution mode)
    {
        Engine::RigAssets assets;
        assets.models[0] = capture(primary);
        assets.models[1] = capture(second);
        engine.prepareRig(48000, std::move(assets), mode);
    };
    const auto render = [&engine](const RackChain& chain, const Values& controls, const Values& duplicates,
                                  float level = 0.25f)
    {
        std::array<float, 2048> left {}, right {};
        left[0] = level;
        engine.processRack(left.data(), right.data(), left.size(), controls, duplicates, RackPlayback { chain }, 120, false);
        expect(std::ranges::all_of(right, [](float sample) { return sample == 0.0f; }),
               "NAM cabinet handling leaked into the silent stereo channel");
        return left;
    };

    for (const auto mode : { CabinetConvolution::standard, CabinetConvolution::lowLatency })
    {
        prepare("amp_cab", "amp", mode);
        const auto automatic = render(serial, values, values);
        expect(engine.cabinetAutoBypassed(Slot::cabinet) && automatic[Engine::latencyFor(mode)] > 0.20f,
               "A combined capture kept the cabinet engaged or changed sample latency");
        prepare("amp_cab", "amp", mode);
        const auto bypassed = render(serial, dryCabinet, values);
        expect(automatic == bypassed, "Automatic bypass differed from a manually bypassed cabinet");

        engine.keepCabinetWithCapture(Slot::cabinet, true);
        prepare("amp_cab", "amp", mode);
        const auto forced = render(serial, values, values);
        expect(!engine.cabinetAutoBypassed(Slot::cabinet) && forced != automatic,
               "An explicit cabinet override did not restore convolution");
        engine.keepCabinetWithCapture(Slot::cabinet, false);
        prepare("amp", "amp", mode);
        expect(forced == render(serial, values, values) && !engine.cabinetAutoBypassed(Slot::cabinet),
               "A head-only capture did not follow the ordinary cabinet path");
    }

    prepare("amp_cab", "amp_pedal_cab", CabinetConvolution::standard);
    render(reversed, values, values);
    expect(!engine.cabinetAutoBypassed(Slot::cabinet), "A cabinet before the NAM capture was bypassed");
    render(sharedBefore, values, values, 0.0f);
    expect(engine.cabinetAutoBypassed(Slot::cabinet) && engine.cabinetAutoBypassed(Slot::cabinet2),
           "The common upstream capture did not reach both branches after a routing edit");
    render(sharedAfter, values, values, 0.0f);
    expect(engine.cabinetAutoBypassed(Slot::cabinet), "A shared cabinet double-filtered two combined branches");
    engine.replaceModel(capture("amp"), Slot::amp);
    render(sharedAfter, values, values, 0.0f);
    expect(!engine.cabinetAutoBypassed(Slot::cabinet),
           "A shared cabinet stayed bypassed after one branch changed to a head-only model");
    render(split, values, values, 0.0f);
    expect(engine.cabinetAutoBypassed(Slot::cabinet) && !engine.cabinetAutoBypassed(Slot::cabinet2),
           "A NAM capture bypassed the wrong split cabinet or assumed amp and cabinet slot numbers match");
    auto ampOff = values;
    ampOff[index(Param::ampOn)] = 0.0f;
    render(split, values, ampOff, 0.0f);
    expect(!engine.cabinetAutoBypassed(Slot::cabinet), "A manually bypassed NAM amp still bypassed its cabinet");

    prepare("amp", "amp_pedal_cab", CabinetConvolution::standard);
    const auto splitAutomatic = render(split, values, values);
    prepare("amp", "amp_pedal_cab", CabinetConvolution::standard);
    const auto splitManual = render(split, dryCabinet, values);
    expect(splitAutomatic == splitManual && !engine.cabinetAutoBypassed(Slot::cabinet2),
           "The split did not preserve the head-only branch while bypassing the other branch's cabinet");
}
} // namespace

void runNeuralModelTests()
{
    neuralCapture();
    neuralLibraryMetadata();
    neuralCalibration();
    neuralCabinetBypass();
}
} // namespace cyfrin::test
