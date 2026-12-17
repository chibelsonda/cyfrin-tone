#include "ToneReferenceCommand.h"
#include "GainStageAudit.h"

#include "core/audio/Engine.h"
#include "core/audio/OfflinePresetRender.h"
#include "core/graph/SignalRouting.h"
#include "core/serialization/Wave.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <memory>
#include <numbers>
#include <stdexcept>
#include <string_view>
#include <utility>
#include <vector>

namespace
{
const cyfrin::Preset& preset(std::string_view id)
{
    for (const auto choices : { cyfrin::studioPresets(), cyfrin::factoryPresets() })
        for (const auto& choice : choices)
            if (choice.id == id)
                return choice;
    throw std::runtime_error("Unknown preset");
}

std::size_t parseBlockSize(std::string_view argument)
{
    std::size_t size = 0;
    const auto end = argument.data() + argument.size();
    const auto result = std::from_chars(argument.data(), end, size);
    if (result.ec != std::errc {} || result.ptr != end || size < 32 || size > 2048)
        throw std::runtime_error("Block size must be an integer from 32 to 2048");
    return size;
}
/// Parse a command-line override and apply a range-checked value using the portable parameter ID.
void applyParameterOverride(cyfrin::Values& values, std::string_view argument)
{
    const auto separator = argument.find('=');
    if (separator == std::string_view::npos || separator + 1 == argument.size())
        throw std::runtime_error("Use --set PARAM=VALUE");
    const auto id = argument.substr(0, separator);
    const auto parameter = std::ranges::find_if(cyfrin::parameters, [id](const auto& item) { return item.id == id; });
    if (parameter == cyfrin::parameters.end())
        throw std::runtime_error("Unknown parameter: " + std::string(id));
    const auto number = argument.substr(separator + 1);
    const auto end = number.data() + number.size();
    float value = 0.0f;
    const auto parsed = std::from_chars(number.data(), end, value);
    if (parsed.ec != std::errc {} || parsed.ptr != end || !std::isfinite(value)
        || value < parameter->minimum || value > parameter->maximum || (parameter->toggle && value != 0.0f && value != 1.0f))
        throw std::runtime_error("Invalid or out-of-range value for " + std::string(id));
    values[static_cast<std::size_t>(parameter - cyfrin::parameters.begin())] = value;
}

/// Return a custom impulse, if present, and apply the cabinet, parameter and offline block options.
std::vector<float> renderOptions(cyfrin::Preset& selected, std::span<char*> arguments, unsigned rate,
                                 std::size_t& blockSize)
{
    std::vector<float> impulse;
    if (!arguments.empty() && !std::string_view(arguments.front()).starts_with("--"))
    {
        impulse = cyfrin::prepareImpulse(cyfrin::readWave(arguments.front(), 32768, 1024 * 1024), rate);
        arguments = arguments.subspan(1);
    }
    bool cabinetSelected = false;
    while (!arguments.empty())
    {
        const auto option = std::string_view(arguments.front());
        if (arguments.size() < 2)
            throw std::runtime_error("Missing value for render option: " + std::string(option));
        if (option == "--cabinet")
        {
            if (cabinetSelected || !impulse.empty())
                throw std::runtime_error("Choose one modeled cabinet or one cabinet IR");
            const auto model = cyfrin::cabinetModelForId(arguments[1]);
            if (!model)
                throw std::runtime_error("Unknown cabinet model");
            selected.cabinet = *model;
            selected.microphone = cyfrin::CabinetMicrophone::factory;
            cabinetSelected = true;
        }
        else if (option == "--set")
            applyParameterOverride(selected.values, arguments[1]);
        else if (option == "--block-size")
            blockSize = parseBlockSize(arguments[1]);
        else
            throw std::runtime_error("Unknown render option: " + std::string(option));
        arguments = arguments.subspan(2);
    }
    return impulse;
}

void analyze(const cyfrin::Wave& audio)
{
    double square = 0, rightSquare = 0, cross = 0, dcLeft = 0, dcRight = 0;
    float peak = 0;
    std::size_t clipped = 0;
    for (std::size_t i = 0; i < audio.left.size(); ++i)
    {
        const auto left = static_cast<double>(audio.left[i]);
        const auto right = static_cast<double>(audio.right.empty() ? audio.left[i] : audio.right[i]);
        peak = std::max(peak, static_cast<float>(std::max(std::abs(left), std::abs(right))));
        clipped += std::abs(left) >= 1.0 || std::abs(right) >= 1.0;
        square += left * left;
        rightSquare += right * right;
        cross += left * right;
        dcLeft += left;
        dcRight += right;
    }
    const auto samples = static_cast<double>(audio.left.size());
    const auto decibels = [](double gain) { return 20 * std::log10(std::max(1.0e-12, gain)); };
    const auto denominator = std::sqrt(square * rightSquare);
    std::cout << "Sample rate: " << audio.rate << "\nFrames: " << audio.left.size()
              << "\nPeak dBFS: " << decibels(peak) << "\nRMS dBFS: "
              << decibels(std::sqrt((square + rightSquare) / (samples * 2)))
              << "\nDC left/right: " << dcLeft / samples << " / " << dcRight / samples
              << "\nStereo correlation: " << (denominator > 0 ? cross / denominator : 0)
              << "\nFrames at or above full scale: " << clipped << '\n';
}
/// Parse the number of independent rack instances timed in one callback.
std::size_t parseRigCount(std::string_view argument)
{
    std::size_t count = 0;
    const auto* end = argument.data() + argument.size();
    const auto parsed = std::from_chars(argument.data(), end, count);
    if (parsed.ec != std::errc {} || parsed.ptr != end || count < 1 || count > 4)
        throw std::runtime_error("Rig count must be an integer from 1 to 4");
    return count;
}

/// Time independent copies of the preset in series, as they would run on one audio callback thread.
/// Signal generation and rig preparation are outside the timed span. No device or disk work is measured.
void benchmark(const cyfrin::Preset& selected, std::size_t blockSize, std::size_t rigCount)
{
    constexpr auto sampleRate = 48000.0;
    constexpr unsigned blocks = 12000;
    constexpr unsigned warmup = 32;
    const auto deadline = 1000000.0 * static_cast<double>(blockSize) / sampleRate;
    std::vector<double> elapsed;
    elapsed.reserve(blocks);
    struct Rig
    {
        /// Prepare an independent DSP state and its input/output buffers before timing.
        Rig(double rate, std::size_t frames, const cyfrin::Preset& preset) : left(frames), right(frames)
        {
            engine.prepare(rate, {}, {}, preset.cabinet, preset.microphone);
        }
        cyfrin::Engine engine;
        std::vector<float> left, right;
    };
    std::vector<std::unique_ptr<Rig>> rigs;
    for (std::size_t i = 0; i < rigCount; ++i)
        rigs.push_back(std::make_unique<Rig>(sampleRate, blockSize, selected));
    const cyfrin::RackPlayback playback { cyfrin::presetRack(selected) };
    for (unsigned block = 0; block < blocks + warmup; ++block)
    {
        for (std::size_t i = 0; i < blockSize; ++i)
        {
            const auto phase = 2.0 * std::numbers::pi * 147.0 * static_cast<double>(block * blockSize + i) / sampleRate;
            const auto sample = static_cast<float>(0.20 * std::sin(phase) + 0.05 * std::sin(3 * phase));
            for (const auto& rig : rigs)
                rig->left[i] = rig->right[i] = sample;
        }
        const auto start = std::chrono::steady_clock::now();
        for (const auto& rig : rigs)
            cyfrin::renderOfflinePresetBlock(rig->engine, rig->left.data(), rig->right.data(), blockSize, selected, playback);
        const auto stop = std::chrono::steady_clock::now();
        if (block >= warmup)
            elapsed.push_back(std::chrono::duration<double, std::micro>(stop - start).count());
    }
    std::sort(elapsed.begin(), elapsed.end());
    const auto latency = cyfrin::offlinePresetLatency(selected, playback, sampleRate);
    std::cout << "48 kHz, " << blockSize << " samples, " << blocks << " stereo blocks, " << rigCount << " rig(s)\n"
              << "Processing latency (samples): " << latency << '\n'
              << "Callback time (us) p50 " << elapsed[blocks / 2] << ", p95 " << elapsed[blocks * 95 / 100]
              << ", p99 " << elapsed[blocks * 99 / 100] << ", max " << elapsed.back() << '\n'
              << "Blocks over " << deadline << " us: "
              << (elapsed.end() - std::upper_bound(elapsed.begin(), elapsed.end(), deadline)) << '\n';
}
} // namespace

/// Dispatch offline measurements and renders. Invalid arguments return a nonzero status.
int main(int argc, char** argv)
{
    try
    {
        const auto command = argc > 1 ? std::string_view(argv[1]) : std::string_view {};
        if (command == "--presets" && argc == 2)
        {
            for (const auto choices : { cyfrin::studioPresets(), cyfrin::factoryPresets() })
                for (const auto& entry : choices)
                {
                    std::cout << entry.id << "  " << entry.name << "  (";
                    if (*entry.artist != '\0')
                        std::cout << entry.artist << " / ";
                    std::cout << entry.category << ")\n";
                }
        }
        else if (command == "--cabinet-ir" && argc >= 3 && argc <= 5)
        {
            const auto model = cyfrin::cabinetModelForId(argc >= 4 ? argv[3] : "foundry-4x12");
            if (!model)
                throw std::runtime_error("Unknown cabinet model");
            const auto microphone = cyfrin::cabinetMicrophoneForId(argc == 5 ? argv[4] : "factory");
            if (!microphone || !cyfrin::supportsCabinetMicrophone(*model, *microphone))
                throw std::runtime_error("Microphone is unavailable for the selected cabinet");
            cyfrin::writeWave(argv[2], { 48000, cyfrin::cabinetImpulse(48000, *model, *microphone), {} });
        }
        else if (command == "--render" && argc >= 5)
        {
            constexpr std::size_t maximumBytes = 128u * 1024u * 1024u;
            auto audio = cyfrin::readWave(argv[2], maximumBytes / 2, maximumBytes);
            auto selected = preset(argv[4]);
            std::size_t blockSize = 128;
            const auto impulse = renderOptions(selected, { argv + 5, static_cast<std::size_t>(argc - 5) }, audio.rate, blockSize);
            const auto tailFrames = static_cast<std::size_t>(audio.rate) * 4;
            const auto rendered = cyfrin::renderOfflinePreset(std::move(audio), selected, impulse, tailFrames, blockSize);
            cyfrin::writeWave(argv[3], rendered);
            analyze(rendered);
        }
        else if (command == "--analyze" && argc == 3)
            analyze(cyfrin::readWave(argv[2], 64u * 1024u * 1024u, 128u * 1024u * 1024u));
        else if (command == "--analyze-reference")
            analyzeReferenceCommand({ argv + 2, static_cast<std::size_t>(argc - 2) });
        else if (command == "--audit-gain" && (argc == 3 || (argc == 4 && std::string_view(argv[3]) == "--protected")))
            writeGainStageAudit(argv[2], std::cout, argc == 4);
        else if (command == "--calibrate" && argc >= 5)
            calibrateToneCommand(preset(argv[4]), argv[2], argv[3], { argv + 5, static_cast<std::size_t>(argc - 5) });
        else if (command == "--bench" && argc >= 3 && argc <= 5)
            benchmark(preset(argv[2]), argc >= 4 ? parseBlockSize(argv[3]) : 64u, argc == 5 ? parseRigCount(argv[4]) : 1u);
        else
        {
            std::cerr << "cyfrin-render --presets | --render INPUT.wav OUTPUT.wav PRESET [CAB.wav | --cabinet MODEL] [--set PARAM=VALUE]... [--block-size FRAMES]\n"
                      << "              --analyze FILE.wav | --analyze-reference FILE.wav [--range START END]\n"
                      << "              --audit-gain DI.wav [--protected]\n"
                      << "              --calibrate REFERENCE.wav DRY.wav PRESET [--range START END] [--di-range START END] [--rank-rigs] [--ab-dir DIRECTORY]\n"
                      << "              --bench PRESET [BLOCK_SIZE [RIG_COUNT]] | --cabinet-ir OUTPUT.wav [MODEL [MIC]]\n";
            return EXIT_FAILURE;
        }
        return EXIT_SUCCESS;
    }
    catch (const std::exception& exception)
    {
        std::cerr << exception.what() << '\n';
        return EXIT_FAILURE;
    }
}
