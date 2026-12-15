#include "features/neural-modeling/NamModel.h"
#include "features/neural-modeling/NamReampFiles.h"
#include "features/neural-modeling/NamTraining.h"

#include <array>
#include <cmath>
#include <stdexcept>
#include <vector>

namespace
{
using namespace cyfrin;
constexpr std::array<std::size_t, 2> syncFrames { 504000, 552000 };
constexpr std::size_t responseDelay = 233;

/// Write a full-length v3-shaped pair with known markers, matching end phrases, and a fixed return delay.
void writePair(const juce::File& input, const juce::File& output)
{
    constexpr std::size_t frames = 190 * namV3SampleRate, passage = 9 * namV3SampleRate;
    Wave excitation { namV3SampleRate, std::vector<float>(frames), {} };
    for (std::size_t i = 0; i < passage - responseDelay; ++i)
    {
        const auto t = static_cast<double>(i) / namV3SampleRate;
        const auto signal = static_cast<float>(0.25 * std::sin(1500 * t + 7 * t * t));
        excitation.left[i] = excitation.left[frames - passage + i] = signal;
    }
    for (const auto marker : syncFrames)
        excitation.left[marker] = 0.5f;
    Wave response { namV3SampleRate, std::vector<float>(frames), {} };
    for (std::size_t i = responseDelay; i < frames; ++i)
        response.left[i] = 0.5f * excitation.left[i - responseDelay];
    writeWave(namWavePath(input), excitation);
    writeWave(namWavePath(output), response);
}

/// Verify category export through the same file API used by Training, including native cabinet detection.
void verifyTaggedExports(const juce::File& folder, const juce::String& fixture)
{
    NamTrainingResult trained;
    trained.model = fixture.toStdString();
    const auto original = NamFile::parse(trained.model);
    const auto file = folder.getChildFile("trained.nam");
    const auto path = namWavePath(file);
    for (const auto type : { NamCategory::amp, NamCategory::ampCab, NamCategory::pedal, NamCategory::pedalAmp,
                             NamCategory::pedalAmpCab, NamCategory::preamp, NamCategory::studio })
    {
        if (exportNamTraining(trained, file, type).failed())
            throw std::runtime_error("Could not save the trained NAM export with its selected type");
        const auto parsed = NamFile::parse(NamFile::read(path));
        const auto includesCabinet = type == NamCategory::ampCab || type == NamCategory::pedalAmpCab;
        if (parsed.metadata.category != type || parsed.metadata.name != original.metadata.name
            || parsed.metadata.calibration != original.metadata.calibration || parsed.metadata.sampleRate != original.metadata.sampleRate
            || parsed.weights != original.weights || NamModel::load(path, 48000)->includesCabinet() != includesCabinet)
            throw std::runtime_error("Trained export changed model data or did not preserve the selected type");
    }
    if (exportNamTraining(trained, file, NamCategory::unknown).failed() || NamFile::read(path) != trained.model)
        throw std::runtime_error("Uncategorized export rewrote the trainer's original bytes");
    if (exportNamTraining(trained, file, NamCategory::powerAmp).wasOk() || NamFile::read(path) != trained.model)
        throw std::runtime_error("An unsupported export type overwrote a previous NAM file");
}
} // namespace

/// Exercise the file-based audition path without Python and verify it preserves the saved capture.
void runNamSavedComparisonTests(const juce::File& folder)
{
    const auto source = folder.getChildFile("training.wav"), response = folder.getChildFile("response.wav");
    const auto model = folder.getChildFile("saved.nam");
    const juce::String contents = R"({"version":"0.7.0","architecture":"LSTM","sample_rate":44100,
        "metadata":{"name":"NAM fixture","input_level_dbu":3.5,"loudness":-19.1},
        "config":{"input_size":1,"hidden_size":1,"num_layers":1},
        "weights":[0,0,0,0,2,0,0,0,2,-2,0,2,0,0,1,0]})";
    if (!model.replaceWithData(contents.toRawUTF8(), contents.getNumBytesAsUTF8()))
        throw std::runtime_error("Could not write the saved NAM fixture");
    writePair(source, response);

    const auto evaluated = compareSavedNam(model, source, response, {});
    if (!evaluated || evaluated->capture.onsetOffset != responseDelay || !std::isfinite(evaluated->evaluation.errorToSignalRatio))
        throw std::runtime_error("Saved model comparison did not score the measured offset");
    if (!evaluated->model.empty() || model.loadFileAsString() != contents)
        throw std::runtime_error("Saved model evaluation must keep the existing model bytes and leave export disabled");
    const auto comparison = prepareNamTrainingComparison(evaluated->evaluation, 44100, {});
    if (comparison.before.left.empty() || comparison.before.left.size() != comparison.after.left.size()
        || std::abs(comparison.levels.beforeLufs - comparison.levels.afterLufs) > 0.05)
        throw std::runtime_error("Saved model audition clips are not aligned and level matched");
    if (compareSavedNam(model, source, response, [] { return true; }))
        throw std::runtime_error("A canceled saved-model comparison produced a result");

    bool invalidPairRejected = false;
    try { (void) compareSavedNam(model, source, source, {}); }
    catch (const std::runtime_error&) { invalidPairRejected = true; }
    if (!invalidPairRejected)
        throw std::runtime_error("Saved model comparison accepted a WAV for both sides of the pair");
    verifyTaggedExports(folder, contents);
}
