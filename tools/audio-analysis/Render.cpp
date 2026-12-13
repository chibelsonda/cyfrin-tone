#include "core/audio/Engine.h"
#include "core/audio/Tempo.h"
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
#include <numbers>
#include <stdexcept>
#include <string_view>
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
void renderBlock(cyfrin::Engine& engine, float* left, float* right, std::size_t frames,
                 const cyfrin::Preset& selected, const cyfrin::RackPlayback& playback)
{
    if (selected.chain.empty())
        engine.process(left, right, frames, selected.values);
    else
        engine.processRack(left, right, frames, selected.values, {}, playback, cyfrin::defaultTempo, false);
}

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

std::vector<float> renderOptions(cyfrin::Preset& selected, std::span<char*> arguments, unsigned rate)
{
    std::vector<float> impulse;
    if (!arguments.empty() && std::string_view(arguments.front()) != "--set")
    {
        impulse = cyfrin::prepareImpulse(cyfrin::readWave(arguments.front(), 32768, 1024 * 1024), rate);
        arguments = arguments.subspan(1);
    }
    while (!arguments.empty())
    {
        if (arguments.size() < 2 || std::string_view(arguments[0]) != "--set")
            throw std::runtime_error("Expected --set PARAM=VALUE after the optional cabinet IR");
        applyParameterOverride(selected.values, arguments[1]);
        arguments = arguments.subspan(2);
    }
    return impulse;
}

cyfrin::SlotMask renderMembership(const cyfrin::Preset& selected)
{
    if (!selected.chain.empty())
        return cyfrin::presetRack(selected).included;
    cyfrin::SlotMask enabled {};
    for (std::size_t effect = 0; effect < cyfrin::effectSwitches.size(); ++effect)
        if (cyfrin::param(selected.values, cyfrin::effectSwitches[effect]) >= 0.5f)
            enabled |= cyfrin::slotBit(cyfrin::primarySlot(static_cast<cyfrin::Effect>(effect)));
    return enabled;
}

void process(cyfrin::Wave& audio, const cyfrin::Preset& selected, std::span<const float> impulse = {})
{
    if (audio.right.empty())
        audio.right = audio.left;
    cyfrin::Engine engine;
    engine.prepare(audio.rate, impulse, {}, selected.cabinet);
    const cyfrin::RackPlayback playback { cyfrin::presetRack(selected) };
    constexpr std::size_t block = 128;
    for (std::size_t i = 0; i < audio.left.size(); i += block)
        renderBlock(engine, audio.left.data() + i, audio.right.data() + i, std::min(block, audio.left.size() - i), selected, playback);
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
void benchmark(const cyfrin::Preset& selected, std::size_t blockSize)
{
    constexpr auto sampleRate = 48000.0;
    constexpr unsigned blocks = 12000;
    constexpr unsigned warmup = 32;
    const auto deadline = 1000000.0 * static_cast<double>(blockSize) / sampleRate;
    std::vector<double> elapsed;
    elapsed.reserve(blocks);
    std::vector<float> left(blockSize), right(blockSize);
    cyfrin::Engine engine;
    engine.prepare(sampleRate, {}, {}, selected.cabinet);
    const cyfrin::RackPlayback playback { cyfrin::presetRack(selected) };
    for (unsigned block = 0; block < blocks + warmup; ++block)
    {
        for (std::size_t i = 0; i < blockSize; ++i)
        {
            const auto phase = 2.0 * std::numbers::pi * 147.0 * static_cast<double>(block * blockSize + i) / sampleRate;
            left[i] = right[i] = static_cast<float>(0.20 * std::sin(phase) + 0.05 * std::sin(3 * phase));
        }
        const auto start = std::chrono::steady_clock::now();
        renderBlock(engine, left.data(), right.data(), left.size(), selected, playback);
        const auto stop = std::chrono::steady_clock::now();
        if (block >= warmup)
            elapsed.push_back(std::chrono::duration<double, std::micro>(stop - start).count());
    }
    std::sort(elapsed.begin(), elapsed.end());
    std::cout << "48 kHz, " << blockSize << " samples, " << blocks << " stereo blocks\n"
              << "Callback time (us) p50 " << elapsed[blocks / 2] << ", p95 " << elapsed[blocks * 95 / 100]
              << ", p99 " << elapsed[blocks * 99 / 100] << ", max " << elapsed.back() << '\n'
              << "Blocks over " << deadline << " us: "
              << (elapsed.end() - std::upper_bound(elapsed.begin(), elapsed.end(), deadline)) << '\n';
}
} // namespace

int main(int argc, char** argv)
{
    try
    {
        const auto command = argc > 1 ? std::string_view(argv[1]) : std::string_view {};
        if (command == "--presets" && argc == 2)
        {
            for (const auto choices : { cyfrin::studioPresets(), cyfrin::factoryPresets() })
                for (const auto& entry : choices)
                    std::cout << entry.id << "  " << entry.name << "  (" << entry.category << ")\n";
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
            const auto impulse = renderOptions(selected, { argv + 5, static_cast<std::size_t>(argc - 5) }, audio.rate);
            const auto latency = cyfrin::Engine::latencyFor(cyfrin::CabinetConvolution::standard, renderMembership(selected), audio.rate);
            const auto padding = static_cast<std::size_t>(audio.rate) * 4 + latency;
            audio.left.resize(audio.left.size() + padding);
            if (!audio.right.empty())
                audio.right.resize(audio.right.size() + padding);
            process(audio, selected, impulse);
            audio.left.erase(audio.left.begin(), audio.left.begin() + static_cast<std::ptrdiff_t>(latency));
            audio.right.erase(audio.right.begin(), audio.right.begin() + static_cast<std::ptrdiff_t>(latency));
            cyfrin::writeWave(argv[3], audio);
            analyze(audio);
        }
        else if (command == "--analyze" && argc == 3)
            analyze(cyfrin::readWave(argv[2], 64u * 1024u * 1024u, 128u * 1024u * 1024u));
        else if (command == "--bench" && (argc == 3 || argc == 4))
            benchmark(preset(argv[2]), argc == 4 ? parseBlockSize(argv[3]) : 64u);
        else
        {
            std::cerr << "cyfrin-render --presets | --render INPUT.wav OUTPUT.wav PRESET [CAB.wav] [--set PARAM=VALUE]...\n"
                      << "              --analyze FILE.wav | --bench PRESET [BLOCK_SIZE] | --cabinet-ir OUTPUT.wav [MODEL [MIC]]\n";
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
