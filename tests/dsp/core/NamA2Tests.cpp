#include "TestSupport.h"
#include "features/neural-modeling/NamModel.h"

#include <NAM/wavenet/a2_fast.h>
#include <nlohmann/json.hpp>

#include <algorithm>
#include <cmath>
#include <fstream>
#include <iostream>
#include <numbers>
#include <vector>

namespace
{
using namespace cyfrin;
using cyfrin::test::expect;
using Json = nlohmann::json;
namespace a2 = nam::wavenet::a2_fast;

/// Own the temporary capture used by the normal file-loading entry point.
struct CaptureFile
{
    const std::filesystem::path path = std::filesystem::current_path() / "cyfrin-generated-a2.nam";
    ~CaptureFile()
    {
        std::error_code error;
        std::filesystem::remove(path, error);
    }

    /// Replace the fixture before preparing a new model.
    void write(const Json& document) const
    {
        std::ofstream file(path);
        file << document;
        expect(static_cast<bool>(file), "Could not write the generated A2 fixture");
    }
};

/// Build the fixed A2 topology with a single conditioning tap and a single head tap.
Json capture(int channels, float gain)
{
    Json layer {
        { "input_size", 1 }, { "condition_size", 1 }, { "channels", channels }, { "bottleneck", channels },
        { "head", { { "out_channels", 1 }, { "kernel_size", 16 }, { "bias", true } } },
        { "kernel_sizes", a2::kKernelSizes }, { "dilations", a2::kDilations },
        { "layer1x1", { { "active", true }, { "groups", 1 } } },
        { "activation", std::vector<Json>(23, Json { { "type", "LeakyReLU" }, { "negative_slope", 0.01 } }) }
    };
    std::vector<float> weights(channels == 3 ? 1871u : 12146u, 0.0f);
    // Route the input through the first layer's conditioning mix and take the most recent head sample.
    weights[static_cast<std::size_t>(channels + 6 * channels * channels + channels)] = 1.0f;
    weights[weights.size() - (static_cast<std::size_t>(channels) * 16 + 2) + 15] = gain;
    weights.back() = 1.0f;
    return { { "version", "0.7.0" }, { "architecture", "WaveNet" }, { "sample_rate", 48000 },
             { "config", { { "layers", Json::array({ layer }) }, { "head", nullptr }, { "head_scale", 1.0 } } },
             { "weights", weights } };
}

/// Assemble a trainer-style two-level fixture and put calibration metadata on its container.
Json container(const Json& nano, const Json& standard)
{
    return { { "version", "0.7.0" }, { "architecture", "SlimmableContainer" }, { "sample_rate", 48000 },
             { "metadata", { { "name", "A2 test" }, { "gear_type", "amp_cab" }, { "input_level_dbu", 4.0 } } },
             { "weights", Json::array() },
             { "config", { { "submodels", Json::array({ { { "max_value", 0.5 }, { "model", nano } },
                                                          { { "max_value", 1.0 }, { "model", standard } } }) } } } };
}

/// Check that malformed A2 files fail admission through the same parser used by the library.
void expectRejected(const Json& document)
{
    try { (void) NamFile::parse(document.dump()); }
    catch (const std::exception&) { return; }
    expect(false, "Invalid A2 file passed validation");
}

/// Verify both nested models are checked, even when only full-size inference is used.
void checkValidation(const Json& combined)
{
    auto invalid = combined;
    auto& nano = invalid["config"]["submodels"][0]["model"];
    nano["sample_rate"] = 44100;
    expectRejected(invalid);
    nano["sample_rate"] = 48000;
    nano["weights"].erase(nano["weights"].begin());
    expectRejected(invalid);

    invalid = combined;
    invalid["config"]["submodels"][0]["max_value"] = 1.0;
    expectRejected(invalid);
    auto unsupported = capture(8, 1.0f);
    unsupported["config"]["condition_dsp"] = Json::object();
    expectRejected(unsupported);
    unsupported = capture(8, 1.0f);
    unsupported["config"]["layers"][0]["conv_pre_film"] = { { "active", true } };
    expectRejected(unsupported);
    unsupported = capture(8, 1.0f);
    unsupported["config"]["layers"][0]["dilations"][1] = 1;
    expectRejected(unsupported);
    unsupported = capture(8, 1.0f);
    unsupported["version"] = "0.7.1";
    expectRejected(unsupported);
}

/// Verify the fixed nonlinearity, stereo isolation, and unchanged latency at the capture rate.
void checkImpulse(const std::filesystem::path& path, float gain, NamA2Size size = NamA2Size::standard)
{
    auto model = NamModel::load(path, 48000, size);
    model->configure(defaults(), 48000, true);
    for (std::size_t i = 0; i < OversampledWaveshaper::latency; ++i)
        expect(model->process({ i == 0 ? 0.2f : 0.0f, 0.0f }) == Stereo {}, "A2 arrived before the amp alignment delay");
    const auto output = model->process({});
    expect(model->conversionLatency() == 0 && std::abs(output[0] - 0.2f * gain) < 0.001f && output[1] == 0.0f,
           "A2 inference changed the expected signal, latency, or stereo isolation");
}

/// Drive the allocation-guarded playback path at a converted rate and check for finite output.
void checkConverted(const std::filesystem::path& path)
{
    constexpr auto rate = 44100;
    auto model = NamModel::load(path, rate);
    model->configure(defaults(), rate, true);
    float peak = 0.0f;
    for (int frame = 0; frame < 2048; ++frame)
    {
        const auto input = 0.2f * std::sin(2.0f * std::numbers::pi_v<float> * 440.0f * static_cast<float>(frame) / rate);
        const auto result = model->process({ input, input * 0.5f });
        expect(std::isfinite(result[0]) && std::isfinite(result[1]), "A2 conversion returned invalid audio");
        peak = std::max(peak, std::abs(result[0]));
    }
    expect(model->conversionLatency() > 0 && peak > 0.0001f, "The converted A2 capture did not process the signal");
}
} // namespace

/// Exercise Nano, Standard, and full-size selection through the app's file API and optional upstream fixture.
int main(int argc, char** argv)
{
    try
    {
        const CaptureFile file;
        const auto nano = capture(3, 0.5f);
        const auto standard = capture(8, 1.0f);
        const auto combined = container(nano, standard);
        checkValidation(combined);

        file.write(nano);
        checkImpulse(file.path, 0.5f);
        file.write(standard);
        checkImpulse(file.path, 1.0f);
        expect(!NamModel::load(file.path, 48000)->canSelectA2Size(), "Single-size A2 advertised a choice");
        file.write(combined);
        checkImpulse(file.path, 1.0f);
        checkImpulse(file.path, 0.5f, NamA2Size::nano);
        expect(NamModel::load(file.path, 48000, NamA2Size::nano)->canSelectA2Size(), "A2 container lost the size selector");
        const auto parsed = NamFile::parse(NamFile::read(file.path));
        expect(parsed.metadata.name == "A2 test" && parsed.metadata.includesCabinet() && parsed.metadata.calibration.inputDbu == 4.0f,
               "A2 container metadata was replaced by its submodel metadata");
        checkConverted(file.path);
        if (argc > 1)
            checkConverted(argv[1]);
    }
    catch (const std::exception& error)
    {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
