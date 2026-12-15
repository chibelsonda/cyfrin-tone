#include "apps/plugin/Processor.h"
#include "core/audio/OfflinePresetRender.h"
#include "features/analyzer/StudioToneCalibration.h"
#include "features/neural-modeling/NamTraining.h"
#include "features/recorder/TakeReamp.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <string_view>

namespace
{
using namespace cyfrin;

void expect(bool condition, const char* message)
{
    if (!condition)
        throw std::runtime_error(message);
}

/// Exercise the shared monitor path's playhead, fades and clip ownership through a real processor block.
void verifyComparisonTransport(Processor& processor)
{
    auto& player = processor.toneComparison();
    auto clips = std::make_shared<ToneComparison>();
    constexpr std::size_t frameCount = 2200;
    clips->before = { 48000, std::vector<float>(frameCount), std::vector<float>(frameCount, -0.1f) };
    clips->after = { 48000, std::vector<float>(frameCount), std::vector<float>(frameCount, 0.25f) };
    for (std::size_t frame = 0; frame < frameCount; ++frame)
    {
        const auto slope = 0.00005f * static_cast<float>(frame);
        clips->before.left[frame] = 0.2f + slope;
        clips->after.left[frame] = -0.4f + slope;
    }

    processor.prepareToPlay(48000, 512);
    juce::AudioBuffer<float> audio(2, 512);
    juce::MidiBuffer midi;
    const auto process = [&]
    {
        audio.clear();
        processor.processBlock(audio, midi);
    };
    const auto near = [](float a, float b) { return std::abs(a - b) < 0.003f; };

    expect(player.play(clips, ToneComparisonSide::before), "Could not start comparison A");
    processor.setNonRealtime(true);
    process();
    expect(near(audio.getSample(0, 511), 0.0f), "Offline host rendering included comparison audio");
    processor.setNonRealtime(false);
    process();
    expect(near(audio.getSample(0, 511), clips->before.left[511]), "Comparison A did not reach the processor output");

    expect(player.play(clips, ToneComparisonSide::after), "Could not switch to comparison B");
    process();
    expect(near(audio.getSample(0, 0), clips->before.left[512]), "Switching A/B jumped or clicked at the playhead");
    expect(near(audio.getSample(0, 511), clips->after.left[1023]) && near(audio.getSample(1, 511), 0.25f),
           "Comparison B did not preserve the A/B playhead and stereo channels");

    const auto other = std::make_shared<ToneComparison>();
    other->before = { 48000, std::vector<float>(frameCount, 0.15f), {} };
    other->after = { 48000, std::vector<float>(frameCount, -0.15f), {} };
    player.stop(other.get());
    player.clear(other.get());
    expect(player.playing(clips.get()) == ToneComparisonSide::after && !player.playing(other.get()),
           "Stopping or clearing one workspace affected the other's preview");

    player.stop(clips.get());
    process();
    expect(!player.playing(clips.get()) && near(audio.getSample(0, 511), 0.0f), "Stop did not restore live output");
    expect(player.play(clips, ToneComparisonSide::after), "Could not replay comparison B");
    process();
    expect(near(audio.getSample(0, 511), clips->after.left[511]), "Replay did not restart at the beginning");
    for (int block = 0; block < 4; ++block)
        process();
    expect(!player.playing(clips.get()) && near(audio.getSample(0, 511), 0.0f), "Preview did not end at the clip boundary");

    expect(player.play(other, ToneComparisonSide::before), "Could not play a mono comparison");
    process();
    expect(near(audio.getSample(0, 511), 0.15f) && near(audio.getSample(1, 511), 0.15f),
           "Mono comparison did not reach both monitor channels");
    processor.releaseResources();
    expect(!player.play(clips, ToneComparisonSide::before), "Preview started without an active audio device");
}

/// Verify that gain matching is applied to resampled audition copies while the scored samples remain intact.
void verifyNamComparisonLevel()
{
    NamTrainingEvaluation evaluation;
    constexpr std::size_t frames = namV3SampleRate;
    evaluation.recorded = { namV3SampleRate, std::vector<float>(frames), {} };
    evaluation.modeled = evaluation.recorded;
    for (std::size_t i = 0; i < frames; ++i)
    {
        evaluation.recorded.left[i] = 0.15f * std::sin(static_cast<float>(i) * 0.1f);
        evaluation.modeled.left[i] = 0.25f * evaluation.recorded.left[i];
    }
    constexpr unsigned monitorRate = 44100;
    const auto comparison = prepareNamTrainingComparison(evaluation, monitorRate, {});
    expect(comparison.before.rate == monitorRate && comparison.after.rate == monitorRate
               && comparison.before.left.size() == monitorRate && comparison.after.left.size() == monitorRate,
           "NAM audition did not preserve duration after resampling");
    expect(comparison.before.right.empty() && comparison.after.right.empty()
               && std::abs(comparison.levels.beforeLufs - comparison.levels.afterLufs) < 0.05,
           "NAM audition did not match the resampled mono clip levels");
    expect(std::abs(evaluation.recorded.left[14] - 4.0f * evaluation.modeled.left[14]) < 1.0e-7f,
           "Audition gain matching modified the scored samples");
}
} // namespace

void runStudioToneCalibrationTests(const cyfrin::Wave& dry)
{
    using namespace cyfrin;
    verifyNamComparisonLevel();
    auto processor = std::make_unique<Processor>();
    processor->prepareToPlay(dry.rate, 128);
    const auto measured = processor->snapshotReampRig();
    expect(measured.hasPrimaryCircuitAmp(), "Expected the default circuit amplifier");
    constexpr std::array chain { Effect::drive, Effect::amp, Effect::cabinet };
    Preset target { "reference", "Reference", "Test", measured.primary, CabinetModel::foundry, chain };
    target.values[index(Param::ampMiddle)] -= 3.0f;
    target.values[index(Param::output)] -= 3.0f;
    constexpr double first = 1.0, last = 1.8;
    const DryPassage passage { dry.rate, static_cast<std::size_t>(std::lround((last - first) * dry.rate)) };
    const auto reference = analyzeToneReferenceRange(renderOfflinePreset(dry, target), first, last);

    std::stop_source cancel;
    try
    {
        calibrateStudioRig(reference, dry, passage, measured, cancel.get_token(), [&](unsigned)
        {
            cancel.request_stop();
        });
        throw std::runtime_error("A canceled Studio calibration completed");
    }
    catch (const std::runtime_error& error)
    {
        expect(std::string_view(error.what()) == "Calibration canceled.", "Studio calibration did not honor cancellation");
    }

    const auto result = calibrateStudioRig(reference, dry, passage, measured);
    expect(result.afterSpectralErrorDb < result.beforeSpectralErrorDb
           && std::abs(result.after.rmsDbfs - reference.rmsDbfs) < 0.15, "Studio calibration did not recover the reference");
    expect(processor->values() == measured.primary, "Reviewing a calibration changed the rig");

    constexpr unsigned playbackRate = 44100;
    const auto comparison = renderStudioComparison(dry, passage, measured, result.values, playbackRate);
    const auto previewFrames = (last - first + toneComparisonTailSeconds) * playbackRate;
    expect(comparison.before.rate == playbackRate && comparison.after.rate == playbackRate
           && comparison.before.left.size() == static_cast<std::size_t>(std::lround(previewFrames))
           && comparison.before.left.size() == comparison.after.right.size(),
           "A/B preview did not preserve duration and decay tail at the playback rate");
    expect(std::abs(comparison.levels.beforeLufs - comparison.levels.afterLufs) < 0.05,
           "Studio comparison clips were not loudness matched");
    expect(processor->values() == measured.primary, "Creating a comparison changed the live rig");

    auto edited = measured.primary;
    edited[index(Param::ampPresence)] += 1.0f;
    processor->setValues(edited);
    const auto editedValues = processor->values();
    expect(!processor->applyToneCalibration(measured, result.values) && processor->values() == editedValues,
           "Applying a stale calibration changed the rig");

    processor->setValues(measured.primary);
    auto settings = result.values;
    settings[index(Param::ampPresence)] += 2.0f;
    expect(processor->applyToneCalibration(measured, settings), "Could not apply the reviewed calibration");
    const auto after = processor->snapshotReampRig();
    expect(after.playback.chain == measured.playback.chain && after.duplicates == measured.duplicates,
           "Applying calibration changed routing or duplicate settings");
    for (std::size_t i = 0; i < after.primary.size(); ++i)
    {
        const auto adjustable = std::ranges::find(toneCalibrationControls, static_cast<Param>(i)) != toneCalibrationControls.end();
        const auto expected = adjustable ? result.values[i] : measured.primary[i];
        expect(std::abs(after.primary[i] - expected) < 0.001f, "Applying calibration changed a different parameter");
    }
    verifyComparisonTransport(*processor);
}
