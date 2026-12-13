#include "apps/plugin/Processor.h"
#include "features/analyzer/SpectrumAnalysis.h"

#include <cmath>
#include <limits>
#include <numbers>
#include <stdexcept>

namespace
{
using namespace cyfrin;
constexpr auto input = SignalCapture::Source::input;
constexpr auto output = SignalCapture::Source::output;

void expect(bool condition, const char* message)
{
    if (!condition)
        throw std::runtime_error(message);
}

float tone(int sample, double rate, double hertz, float amplitude)
{
    return amplitude * static_cast<float>(std::sin(2.0 * std::numbers::pi * sample * hertz / rate));
}

void calibratedStereoSpectrum()
{
    SignalCapture capture;
    auto frame = std::make_unique<SignalCapture::Frame>();
    SpectrumAnalysis spectrum;
    capture.setEnabled(true);
    for (const auto rate : { 8000.0, 44100.0, 48000.0, 96000.0, 192000.0 })
    {
        capture.setSampleRate(rate);
        constexpr int blockSize = 401;
        std::array<float, blockSize> left, right;
        for (int offset = 0; offset < std::max(4800.0, 0.22 * rate); offset += blockSize)
        {
            for (int i = 0; i < blockSize; ++i)
            {
                left[static_cast<std::size_t>(i)] = tone(offset + i, rate, 440.0, 0.5f);
                right[static_cast<std::size_t>(i)] = -left[static_cast<std::size_t>(i)] + tone(offset + i, rate, 1931.0, 0.2f);
            }
            capture.push(input, left.data(), right.data(), blockSize);
        }
        expect(capture.readLatest(input, *frame) && frame->stereo, "Spectrum did not collect the stereo signal");
        spectrum.analyze(*frame);
        const auto peak = spectrum.peak();
        expect(peak && std::abs(peak->hertz - 440.0f) < 1.5f && std::abs(peak->db + 6.0206f) < 0.22f,
               "The spectrum lost an opposite-polarity tone or reported a wrong frequency or level");
        expect(spectrum.bandLevel(1927.0f, 1935.0f) > -16.0f && spectrum.bandLevel(750.0f, 770.0f) < -65.0f,
               "The spectrum lost a right-channel tone or showed energy between tones");
        expect(std::abs(spectrum.highestFrequency() - static_cast<float>(rate / 2)) < 0.01f
               && spectrum.bandLevel(static_cast<float>(rate), static_cast<float>(rate + 50)) == SpectrumAnalysis::floorDb,
               "The spectrum showed energy above Nyquist");
    }
}

void generationAndOverrun()
{
    SignalCapture capture;
    auto frame = std::make_unique<SignalCapture::Frame>();
    std::array<float, 14336> samples;
    for (std::size_t i = 0; i < samples.size(); ++i)
        samples[i] = static_cast<float>(i);
    capture.setSampleRate(48000);
    capture.push(input, samples.data(), nullptr, 8192);
    expect(!capture.readLatest(input, *frame), "The analyzer collected audio while closed");
    capture.setEnabled(true);
    capture.push(input, samples.data(), nullptr, static_cast<int>(samples.size()));
    expect(capture.readLatest(input, *frame) && frame->size == 8192 && frame->left[0] == 2048.0f
           && frame->left[8191] == 10239.0f, "Dropping queued frames disturbed the analyzer history");
    capture.push(input, samples.data(), nullptr, 2048);
    expect(capture.readLatest(input, *frame) && frame->left[0] == 8192.0f && frame->left[8191] == 2047.0f,
           "The analyzer failed to resume with a contiguous frame after an overrun");

    capture.push(input, samples.data(), nullptr, 2048);
    capture.setEnabled(false);
    capture.setEnabled(true);
    capture.push(input, samples.data(), nullptr, 4096);
    expect(!capture.readLatest(input, *frame), "Reopening the analyzer reused stale or incomplete audio");
    capture.setSampleRate(24000);
    std::fill_n(samples.begin(), 4096, 0.0f);
    samples[0] = std::numeric_limits<float>::quiet_NaN();
    samples[1] = std::numeric_limits<float>::infinity();
    capture.push(input, samples.data(), nullptr, 4096);
    expect(capture.readLatest(input, *frame) && frame->rate == 24000.0f && frame->size == 4096 && !frame->stereo,
           "Changing devices did not start a fresh mono capture at the new rate");
    SpectrumAnalysis spectrum;
    spectrum.analyze(*frame);
    expect(!spectrum.peak() && spectrum.bandLevel(20, 12000) == SpectrumAnalysis::floorDb,
           "Silence or nonfinite audio produced a displayed peak");
}

void monitorTaps()
{
    juce::AudioProcessor::setTypeOfNextNewPlugin(juce::AudioProcessor::wrapperType_Standalone);
    const auto processor = std::make_unique<Processor>();
    juce::AudioProcessor::setTypeOfNextNewPlugin(juce::AudioProcessor::wrapperType_Undefined);
    constexpr int blockSize = 512;
    constexpr double rate = 48000.0;
    processor->prepareToPlay(rate, blockSize);
    auto& capture = processor->signalCapture();
    auto frame = std::make_unique<SignalCapture::Frame>();
    SpectrumAnalysis dry, wet;
    juce::AudioBuffer<float> audio(2, blockSize);
    juce::MidiBuffer midi;
    int offset = 0;
    const auto feed = [&]
    {
        for (int block = 0; block < 30; ++block)
        {
            for (int i = 0; i < blockSize; ++i)
                audio.setSample(0, i, tone(offset + i, rate, 440, 0.1f));
            audio.clear(1, 0, blockSize);
            processor->processBlock(audio, midi);
            offset += blockSize;
            if (capture.readLatest(input, *frame))
                dry.analyze(*frame);
            if (capture.readLatest(output, *frame))
                wet.analyze(*frame);
        }
    };
    capture.setEnabled(true);
    feed();
    expect(dry.peak() && std::abs(dry.peak()->db + 20.0f) < 0.22f && wet.peak(),
           "The analyzer did not measure both the dry input and the audible rig");
    processor->setMonitorMuted(true);
    feed();
    expect(dry.peak() && std::abs(dry.peak()->db + 20.0f) < 0.22f && !wet.peak(),
           "Monitor mute changed the input spectrum or left output energy on the analyzer");
    processor->releaseResources();
}
} // namespace

void runSpectrumTests()
{
    calibratedStereoSpectrum();
    generationAndOverrun();
    monitorTaps();
}
