#include "features/neural-modeling/NamTraining.h"

#include "CyfrinNamTrainerData.h"
#include "core/serialization/Wave.h"
#include "features/analyzer/ToneComparisonResampling.h"
#include "features/neural-modeling/NamModel.h"
#include "features/neural-modeling/NamReampFiles.h"

#include <stdexcept>

namespace cyfrin
{
namespace
{
/// Own this run's scratch WAVs, checkpoint files and logs for the lifetime of the child process.
class TrainingFolder final
{
public:
    TrainingFolder()
        : folder(juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("cyfrin-nam-" + juce::Uuid().toString()))
    {
        if (const auto created = folder.createDirectory(); created.failed())
            throw std::runtime_error(created.getErrorMessage().toStdString());
    }

    ~TrainingFolder() { folder.deleteRecursively(); }
    TrainingFolder(const TrainingFolder&) = delete;
    TrainingFolder& operator=(const TrainingFolder&) = delete;

    const juce::File folder;
};

/// Reap the trainer on cancellation and on exceptions before its scratch files are removed.
struct TrainingChild final
{
    ~TrainingChild()
    {
        if (process.isRunning())
        {
            process.kill();
            process.waitForProcessToFinish(-1);
        }
    }

    juce::ChildProcess process;
};

/// Read a bounded tail even when native libraries or the trainer have produced a large log.
juce::String logTail(const juce::File& log)
{
    if (auto input = log.createInputStream())
    {
        constexpr int tailBytes = 8192;
        input->setPosition(std::max<juce::int64>(0, input->getTotalLength() - tailBytes));
        juce::MemoryBlock bytes;
        input->readIntoMemoryBlock(bytes, tailBytes);
        return bytes.toString();
    }
    return {};
}

/// Send epoch information when Lightning has written it, retaining an indeterminate starting state otherwise.
NamTrainingProgress latestProgress(const juce::String& log, int epochs)
{
    if (const auto start = log.lastIndexOf("Epoch "); start >= 0)
    {
        const auto number = log.substring(start + 6).initialSectionContainingOnly("0123456789");
        if (number.isNotEmpty())
        {
            const auto detail = log.substring(start + 6 + number.length());
            const auto percentage = detail.startsWithChar(':') ? detail.substring(1).trimStart() : juce::String();
            const auto digits = percentage.initialSectionContainingOnly("0123456789");
            const auto percent = percentage[digits.length()] == '%' ? digits.getIntValue() : 0;
            return { NamTrainingProgress::Stage::training, std::clamp(number.getIntValue(), 0, epochs - 1) + 1,
                     std::clamp(percent, 0, 100) };
        }
    }
    return { log.contains("Cyfrin training started") ? NamTrainingProgress::Stage::training : NamTrainingProgress::Stage::starting, 0 };
}

/// Poll an explicitly selected interpreter with argument boundaries intact and no stdout pipe to block cancellation.
bool trainOnWorker(const NamTrainingRequest& request, const juce::File& folder, int delay,
                   const std::function<bool()>& canceled, const std::function<void(NamTrainingProgress)>& progress)
{
    const auto bridge = folder.getChildFile("run_nam_training.py");
    if (!bridge.replaceWithData(CyfrinNamTrainerData::run_nam_training_py, CyfrinNamTrainerData::run_nam_training_pySize))
        throw std::runtime_error("Could not prepare the local NAM trainer bridge.");

    const auto log = folder.getChildFile("trainer.log");
    TrainingChild trainer;
    auto& child = trainer.process;
    const juce::StringArray args { request.python.getFullPathName(), "-I", "-u", bridge.getFullPathName(), folder.getFullPathName(),
                                   juce::String(delay), juce::String(request.epochs) };
    if (!child.start(args, 0))
        throw std::runtime_error("Could not start the selected Python interpreter.");
    NamTrainingProgress previous { NamTrainingProgress::Stage::starting };
    while (!child.waitForProcessToFinish(250))
    {
        if (canceled && canceled())
            return false;
        const auto latest = latestProgress(logTail(log), request.epochs);
        if (progress && (latest.stage > previous.stage || latest.epoch > previous.epoch
                         || (latest.epoch == previous.epoch && latest.epochPercent > previous.epochPercent)))
        {
            progress(latest);
            previous = latest;
        }
    }
    if (canceled && canceled())
        return false;
    if (child.getExitCode() != 0 || !folder.getChildFile("model.nam").existsAsFile())
    {
        const auto detail = logTail(log).trim().getLastCharacters(1100);
        throw std::runtime_error(detail.isEmpty() ? "The trainer exited without an exported model. Check the selected Python environment."
                                                  : ("The trainer stopped.\n" + detail).toStdString());
    }
    return true;
}

/// Encode a validated snapshot for the trainer in mono 24-bit PCM, keeping both source files untouched.
void writeTrainingWave(const juce::File& original, const juce::File& destination, const Wave& wave)
{
    if (const auto saved = saveNamResponse(original, destination, wave); saved.failed())
        throw std::runtime_error(saved.getErrorMessage().toStdString());
}

/// Own the bounded WAV snapshots and verified offset used for training or saved-model comparison.
struct AlignedNamPair
{
    Wave excitation, response;
    NamCaptureCheck check;
};

/// Apply the same v3 format, file identity, and signal alignment checks to both workflows.
std::optional<AlignedNamPair> readAlignedNamPair(const juce::File& excitation, const juce::File& response,
                                                const std::function<bool()>& canceled,
                                                const std::function<void(NamTrainingProgress)>& progress)
{
    if (canceled && canceled())
        return std::nullopt;
    std::error_code error;
    const auto input = namWavePath(excitation);
    const auto output = namWavePath(response);
    if (input == output || std::filesystem::equivalent(input, output, error))
        throw std::runtime_error("Choose separate WAVs for the training signal and hardware return.");

    if (progress)
        progress({ NamTrainingProgress::Stage::checking });
    auto source = readNamTrainingWave(input);
    if (canceled && canceled())
        return std::nullopt;
    auto recorded = readNamResponseWave(output);
    if (canceled && canceled())
        return std::nullopt;
    auto checked = checkNamCapture(source, recorded);
    if (!checked.onsetOffset)
        throw std::runtime_error("Could not align the WAV pair. Use Check WAV pair to review the format, return level and sync markers.");
    return AlignedNamPair { std::move(source), std::move(recorded), std::move(checked) };
}

/// Render and score a validated pair with independent native model state.
std::optional<NamTrainingResult> scoreNamPair(const std::filesystem::path& model, AlignedNamPair&& pair,
                                             const std::function<bool()>& canceled,
                                             const std::function<void(NamTrainingProgress)>& progress)
{
    if (progress)
        progress({ NamTrainingProgress::Stage::evaluating });
    auto evaluation = evaluateNamTraining(model, pair.excitation, pair.response, *pair.check.onsetOffset, canceled);
    if (!evaluation)
        return std::nullopt;
    return NamTrainingResult { {}, std::move(pair.check), std::move(*evaluation) };
}
} // namespace

std::optional<NamTrainingResult> runNamTraining(const NamTrainingRequest& request,
                                                const std::function<bool()>& canceled,
                                                const std::function<void(NamTrainingProgress)>& progress)
{
    if (!NamModel::available())
        throw std::runtime_error("This build needs NAM playback support to verify a trained model.");
    if (!request.python.existsAsFile() || request.epochs < 1 || request.epochs > maximumNamTrainingEpochs)
        throw std::runtime_error("Choose a Python interpreter and a valid number of epochs.");
    auto pair = readAlignedNamPair(request.excitation, request.response, canceled, progress);
    if (!pair)
        return std::nullopt;

    const TrainingFolder scratch;
    writeTrainingWave(request.excitation, scratch.folder.getChildFile("training.wav"), pair->excitation);
    writeTrainingWave(request.response, scratch.folder.getChildFile("response.wav"), pair->response);
    if (canceled && canceled())
        return std::nullopt;

    if (progress)
        progress({ NamTrainingProgress::Stage::starting });
    if (!trainOnWorker(request, scratch.folder, *pair->check.onsetOffset, canceled, progress))
        return std::nullopt;

    const auto model = namWavePath(scratch.folder.getChildFile("model.nam"));
    auto result = scoreNamPair(model, std::move(*pair), canceled, progress);
    if (result)
        result->model = NamFile::read(model);
    return result;
}

std::optional<NamTrainingResult> compareSavedNam(const juce::File& model, const juce::File& excitation, const juce::File& response,
                                                const std::function<bool()>& canceled,
                                                const std::function<void(NamTrainingProgress)>& progress)
{
    if (!model.existsAsFile() || !model.hasFileExtension("nam"))
        throw std::runtime_error("Choose an existing .nam model to audition.");
    auto pair = readAlignedNamPair(excitation, response, canceled, progress);
    if (!pair)
        return std::nullopt;
    return scoreNamPair(namWavePath(model), std::move(*pair), canceled, progress);
}

juce::Result exportNamTraining(const NamTrainingResult& result, const juce::File& destination, NamCategory category)
{
    if (result.model.empty() || !destination.hasFileExtension("nam"))
        return juce::Result::fail("Choose a .nam file for the evaluated model.");
    try
    {
        const auto bytes = NamFile::withCategory(result.model, category);
        const juce::TemporaryFile temporary(destination);
        if (!temporary.getFile().replaceWithData(bytes.data(), bytes.size()) || !temporary.overwriteTargetFileWithTemporary())
            return juce::Result::fail("Could not save the trained model.");
        return juce::Result::ok();
    }
    catch (const std::exception& error)
    {
        return juce::Result::fail(juce::String::fromUTF8(error.what()));
    }
}

ToneComparison prepareNamTrainingComparison(const NamTrainingEvaluation& evaluation, unsigned rate, std::stop_token stop)
{
    ToneComparison comparison { resampleComparison(evaluation.recorded, rate, stop),
                                resampleComparison(evaluation.modeled, rate, stop) };
    comparison.levels = matchToneComparisonLevel(comparison.before, comparison.after, comparison.before.left.size());
    return comparison;
}
} // namespace cyfrin
