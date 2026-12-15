#include "TestSupport.h"
#include "core/serialization/Wave.h"
#include "features/neural-modeling/NamCaptureCheck.h"
#include "features/neural-modeling/NamModel.h"
#include "features/neural-modeling/NamTrainingEvaluation.h"

#include <cmath>
#include <fstream>
#include <iostream>

namespace
{
using namespace cyfrin;
using cyfrin::test::expect;

/// Model fixture with one recurrent cell and a non-silent, input-dependent output.
struct TestLstm
{
    const std::filesystem::path path = "cyfrin-nam-evaluation-test.nam";

    /// Write the same recurrent network at the requested native model rate in Hz.
    explicit TestLstm(unsigned rate)
    {
        std::ofstream model(path);
        model << R"({"version":"0.7.0","architecture":"LSTM","sample_rate":)" << rate << R"(,
            "config":{"input_size":1,"hidden_size":1,"num_layers":1},
            "weights":[0,0,0,0,2,0,0,0,2,-2,0,2,0,0,1,0]})";
        expect(static_cast<bool>(model), "Could not write the LSTM evaluation fixture");
    }

    ~TestLstm()
    {
        std::error_code error;
        std::filesystem::remove(path, error);
    }
};

/// Recreate a held-out return with known time and level differences to verify ESR and alignment.
void checkEvaluation(unsigned modelRate)
{
    const TestLstm model(modelRate);
    constexpr auto frames = 9 * namV3SampleRate;
    constexpr std::size_t delay = 267;
    Wave source { namV3SampleRate, std::vector<float>(frames), {} };
    Wave response { namV3SampleRate, std::vector<float>(frames), {} };
    for (std::size_t i = 0; i < frames; ++i)
        source.left[i] = 0.45f * std::sin(static_cast<float>(i) * 0.052f);

    auto playback = NamModel::load(model.path, namV3SampleRate);
    playback->configure(Values {}, namV3SampleRate, true);
    const auto latency = OversampledWaveshaper::latency + playback->conversionLatency();
    for (std::size_t i = 0; i < frames - delay + latency; ++i)
    {
        const auto sample = i < frames - delay ? source.left[i] : 0.0f;
        const auto modeled = playback->process({sample, sample})[0];
        if (i >= latency)
            response.left[i - latency + delay] = 0.5f * modeled;
    }
    const auto result = evaluateNamTraining(model.path, source, response, delay, {});
    expect(result && std::abs(result->errorToSignalRatio - 1.0) < 1.0e-6 && result->comparedFrames > 400000,
           "Aligned output twice the recorded amplitude should score an ESR of one");
    expect(result->recorded.rate == namV3SampleRate && result->modeled.rate == namV3SampleRate
               && result->recorded.left.size() == result->comparedFrames && result->modeled.left.size() == result->comparedFrames,
           "Audition did not retain the same sample pairs as the score");
    expect(std::abs(2.0f * result->recorded.left[73] - result->modeled.left[73]) < 1.0e-7f,
           "The audition source should retain the raw playback levels and alignment");
    const auto wrongShift = evaluateNamTraining(model.path, source, response, -static_cast<int>(delay), {});
    expect(wrongShift && wrongShift->errorToSignalRatio > 1.1, "The metric must penalize a wrong alignment");

    expect(!evaluateNamTraining(model.path, source, response, delay, [] { return true; }), "Canceled evaluation must return no score");
}
} // namespace

/** @brief Verify runtime evaluation and optionally score an exported model against a real v3 WAV pair. */
int main(int argc, char** argv)
{
    checkEvaluation(namV3SampleRate);
    checkEvaluation(44100);
    if (argc == 4)
    {
        const auto source = readNamTrainingWave(argv[2]);
        const auto response = readNamResponseWave(argv[3]);
        const auto check = checkNamCapture(source, response);
        expect(check.onsetOffset.has_value(), "The reference WAV pair must align");
        const auto evaluated = evaluateNamTraining(argv[1], source, response, *check.onsetOffset, {});
        expect(evaluated.has_value(), "Expected an evaluated capture");
        std::cout << "Validation ESR " << evaluated->errorToSignalRatio << " over " << evaluated->comparedFrames << " samples\n";
    }
}
