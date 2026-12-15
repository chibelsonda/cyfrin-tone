#include "TestSupport.h"
#include "features/neural-modeling/NamModel.h"

#include <array>
#include <cmath>
#include <fstream>
#include <iostream>
#include <numbers>
#include <string_view>

namespace
{
using namespace cyfrin;
using cyfrin::test::expect;

std::string capture(std::string_view layerOptions, std::string_view weights)
{
    return R"({"version":"0.5.4","architecture":"WaveNet","sample_rate":48000,
        "metadata":{"name":"WaveNet Test","gear_type":"amp_cab","input_level_dbu":5},
        "config":{"head_scale":1,"head":null,"layers":[{"input_size":1,"condition_size":1,
        "channels":1,"kernel_size":2,"dilations":[2],"activation":"Tanh","head_size":1,"head_bias":false)"
        + std::string(layerOptions) + R"(}]},"weights":[)" + std::string(weights) + "]}";
}

constexpr auto weights = "1,0.5,1,0,0,0,0,1,1";
constexpr auto gatedWeights = "1,0.5,1,0,0,0,0,0,0,0,0,1,1";

std::string replaceField(std::string bytes, std::string_view field, std::string_view replacement)
{
    const auto offset = bytes.find(field);
    expect(offset != std::string::npos, "WaveNet test fixture field was missing");
    bytes.replace(offset, field.size(), replacement);
    return bytes;
}

void expectRejected(std::string bytes)
{
    try { (void) NamFile::parse(bytes); }
    catch (const std::exception&) { return; }
    expect(false, "Malformed or unsupported WaveNet capture was accepted");
}

/// Reject malformed weights and unsupported layer options before construction, while preserving valid metadata.
void testValidation()
{
    const auto file = NamFile::parse(capture(R"(,"gated":false)", weights));
    expect(std::holds_alternative<NamFile::WaveNet>(file.architecture) && file.weights.size() == 9,
           "WaveNet parser lost the architecture or weights");
    expect(file.metadata.includesCabinet() && file.metadata.calibration.inputDbu == 5.0f,
           "WaveNet import lost cabinet or calibration metadata");
    expectRejected(capture({}, "1,0.5,1,0,0,0,0,1"));
    expectRejected(capture({}, "1,0.5,1,0,0,0,0,1,1,0"));
    expectRejected(capture({}, "1,0.5,1,0,0,0,0,1,1e40"));
    const auto valid = capture({}, weights);
    expectRejected(replaceField(valid, R"("head_size":1)", R"("head_size":2)"));
    expectRejected(capture(R"(,"head1x1":{"active":true})", weights));
    expectRejected(replaceField(valid, R"("condition_size":1)", R"("condition_size":2)"));
    expectRejected(replaceField(valid, R"("dilations":[2])", R"("dilations":[1073741824])"));
    expectRejected(replaceField(valid, R"("activation":"Tanh")", R"("activation":"PReLU")"));
    expectRejected(capture(R"(,"gated":true)", weights));
}

/// Compare the hand-authored capture against predicted samples at its native rate, then check converted stereo playback.
void testPlayback(const std::filesystem::path& path, bool gated)
{
    std::ofstream(path) << capture(gated ? R"(,"gated":true)" : R"(,"gated":false)", gated ? gatedWeights : weights);
    auto model = NamModel::load(path, 48000);
    auto values = defaults();
    values[index(Param::namCalibrateInput)] = 0;
    values[index(Param::namCalibrateOutput)] = 0;
    model->configure(values, 48000, true);
    std::array<Stereo, 12> output;
    for (std::size_t frame = 0; frame < output.size(); ++frame)
        output[frame] = model->process({ frame == 0 ? 0.2f : 0.0f, 0.0f });

    constexpr auto delay = OversampledWaveshaper::latency;
    // A zero gate preactivation halves the Tanh output. Allow for the downstream DC filter.
    const auto gate = gated ? 0.5f : 1.0f;
    expect(model->includesCabinet() && model->conversionLatency() == 0, "WaveNet playback changed metadata or native latency");
    expect(std::abs(output[delay][0] - gate * std::tanh(0.2f)) < 0.001f
           && std::abs(output[delay + 2][0] - gate * std::tanh(0.1f)) < 0.001f && output[delay][1] == 0.0f,
           "WaveNet output disagreed with the expected impulse response or leaked into the other channel");

    auto converted = NamModel::load(path, 44100);
    converted->configure(values, 44100, true);
    float peak = 0.0f;
    for (int frame = 0; frame < 2048; ++frame)
    {
        const auto input = 0.2f * std::sin(2.0f * std::numbers::pi_v<float> * 440.0f * frame / 44100.0f);
        const auto sample = converted->process({ input, 0.0f });
        expect(std::isfinite(sample[0]) && sample[1] == 0.0f, "Resampled WaveNet output was invalid or crossed channels");
        peak = std::max(peak, std::abs(sample[0]));
    }
    expect(converted->conversionLatency() > 0 && peak > 0.1f, "The converted WaveNet capture did not process the input");
}
} // namespace

int main()
{
    const auto path = std::filesystem::current_path() / "cyfrin-wave-net-test.nam";
    try
    {
        testValidation();
        testPlayback(path, false);
        testPlayback(path, true);
        std::filesystem::remove(path);
    }
    catch (const std::exception& error)
    {
        std::filesystem::remove(path);
        std::cerr << error.what() << '\n';
        return 1;
    }
}
