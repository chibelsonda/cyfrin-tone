#include "apps/plugin/Processor.h"
#include "features/practice/PracticeSession.h"
#include "features/tuner/PitchTuner.h"

#include <array>
#include <chrono>
#include <cmath>
#include <numbers>
#include <random>
#include <stdexcept>
#include <thread>

namespace
{
using namespace cyfrin;
using namespace std::chrono_literals;

void require(bool condition, const char* message)
{
    if (!condition)
        throw std::runtime_error(message);
}

void waitUntil(auto condition, const char* message)
{
    const auto deadline = std::chrono::steady_clock::now() + 3s;
    while (!condition())
    {
        require(std::chrono::steady_clock::now() < deadline, message);
        std::this_thread::sleep_for(2ms);
    }
}

double frequencyOf(int note, double cents)
{
    return 440.0 * std::exp2((note - 69 + cents / 100.0) / 12.0);
}

void fillString(float* destination, int length, double frequency, double rate, int& cursor)
{
    for (int i = 0; i < length; ++i)
    {
        const auto phase = 2.0 * std::numbers::pi * frequency * cursor++ / rate;
        destination[i] = static_cast<float>(0.13 * std::sin(phase) + 0.28 * std::sin(2.0 * phase)
            + 0.16 * std::sin(3.0 * phase) + 0.05 * std::sin(5.0 * phase));
    }
}

void testChromaticPitch()
{
    struct Probe { double rate; int note; double cents; };
    constexpr std::array probes { Probe { 44100, 69, 15.0 }, Probe { 48000, 88, -12.0 },
                                  Probe { 96000, 28, -17.0 }, Probe { 192000, 23, 8.0 },
                                  Probe { 8000, 63, 4.0 } };
    PitchTuner tuner;
    tuner.addReader();
    std::array<float, 509> input {};
    for (const auto probe : probes)
    {
        tuner.prepare(probe.rate);
        require(tuner.isPrepared() && !tuner.note(), "Reopening the device kept a stale tuner reading");
        const auto hertz = frequencyOf(probe.note, probe.cents);
        int cursor = 0;
        waitUntil([&]
        {
            fillString(input.data(), static_cast<int>(input.size()), hertz, probe.rate, cursor);
            tuner.push(input.data(), static_cast<int>(input.size()));
            const auto measured = tuner.note();
            return measured && measured->midiNote == probe.note && std::abs(measured->cents - probe.cents) < 3.0;
        }, "The tuner did not resolve a harmonic guitar or bass tone within three cents");
    }

    std::minstd_rand random(11);
    std::uniform_real_distribution<float> noise(-0.18f, 0.18f);
    waitUntil([&]
    {
        for (auto& sample : input)
            sample = noise(random);
        tuner.push(input.data(), static_cast<int>(input.size()));
        return !tuner.note();
    }, "The tuner continued to report a note over noise");

    int cursor = 0;
    waitUntil([&]
    {
        fillString(input.data(), static_cast<int>(input.size()), 110.0, 8000.0, cursor);
        tuner.push(input.data(), static_cast<int>(input.size()));
        const auto reading = tuner.note();
        return reading && reading->midiNote == 45;
    }, "The tuner could not reacquire a string after noise");
    tuner.addReader();
    require(tuner.note().has_value(), "Opening a second tuner cleared the shared reading");
    tuner.removeReader();
    require(tuner.note().has_value(), "Closing one tuner cleared the other tuner's reading");
    tuner.removeReader();
    require(!tuner.note(), "Closing the last tuner left a visible reading");
    tuner.addReader();
    require(!tuner.note(), "Reopening the tuner displayed a reading from an earlier activation");
    input.fill(0.0f);
    for (int block = 0; block < 8; ++block)
        tuner.push(input.data(), static_cast<int>(input.size()));
    std::this_thread::sleep_for(35ms);
    require(!tuner.note(), "Silence produced a tuner note");
    tuner.release();
    require(!tuner.isPrepared() && !tuner.note(), "Device release left the tuner active");
    tuner.removeReader();
}

void testStandardTuning()
{
    constexpr std::array standardStrings { 40, 45, 50, 55, 59, 64 };
    PitchTuner tuner;
    tuner.addReader();
    std::array<float, 509> input {};
    for (const auto rate : { 44100.0, 48000.0 })
    {
        for (const auto note : standardStrings)
        {
            tuner.prepare(rate);
            const auto frequency = frequencyOf(note, 0.0);
            int cursor = 0;
            waitUntil([&]
            {
                for (auto& sample : input)
                {
                    const auto phase = 2.0 * std::numbers::pi * frequency * cursor++ / rate;
                    sample = static_cast<float>(0.065 * std::sin(phase) + 0.36 * std::sin(2.0 * phase)
                        + 0.047 * std::sin(3.0 * phase) + 0.1 * std::sin(4.0 * phase));
                }
                tuner.push(input.data(), static_cast<int>(input.size()));
                const auto measured = tuner.note();
                return measured && measured->midiNote == note && std::abs(measured->cents) < 1.0;
            }, "A strong second harmonic pulled the tuner away from the standard open-string pitch");
        }
    }
    tuner.removeReader();
}

void testStandaloneInput(const juce::File& backing)
{
    juce::AudioProcessor::setTypeOfNextNewPlugin(juce::AudioProcessor::wrapperType_Standalone);
    Processor processor;
    juce::AudioProcessor::setTypeOfNextNewPlugin(juce::AudioProcessor::wrapperType_Undefined);
    constexpr int block = 512;
    constexpr double rate = 48000.0;
    processor.prepareToPlay(rate, block);
    auto& practice = *processor.standalonePractice();
    require(practice.importBackingTrack(backing), "Could not import tuner isolation fixture");
    waitUntil([&] { return !practice.isImporting(); }, "Tuner isolation fixture import timed out");
    require(practice.setLoopSelection({ 0.1, 0.65, true }), "Could not mark a loop for tuner isolation");
    waitUntil([&] { return !practice.isUpdatingLoop(); }, "Tuner isolation loop timed out");
    practice.setBackingLevel(0.0f);
    require(practice.backingTrack().play(), "Could not play the tuner isolation fixture");
    practice.metronome().setEnabled(true);
    practice.tuner().addReader();

    juce::AudioBuffer<float> stereo(2, block);
    juce::MidiBuffer midi;
    float monitoredPeak = 0.0f;
    for (int i = 0; i < 30; ++i)
    {
        stereo.clear();
        processor.processBlock(stereo, midi);
        monitoredPeak = std::max(monitoredPeak, stereo.getMagnitude(0, block));
        std::this_thread::sleep_for(2ms);
        require(!practice.tuner().note(), "Monitor playback reached the tuner with a silent guitar input");
    }
    require(monitoredPeak > 0.12f, "The monitor was silent while the tuner was active");

    int cursor = 0;
    const auto target = frequencyOf(40, -18.0);
    waitUntil([&]
    {
        stereo.clear();
        fillString(stereo.getWritePointer(0), block, target, rate, cursor);
        processor.processBlock(stereo, midi);
        const auto reading = practice.tuner().note();
        return reading && reading->midiNote == 40 && std::abs(reading->cents + 18.0f) < 3.0f;
    }, "The tuner did not read the dry guitar while the rig and backing were playing");
    practice.tuner().removeReader();
    processor.releaseResources();
}
}

void runTunerTests(const juce::File& backing)
{
    testChromaticPitch();
    testStandardTuning();
    testStandaloneInput(backing);
}
