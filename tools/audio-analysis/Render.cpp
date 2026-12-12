#include "core/audio/Engine.h"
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
void process(cyfrin::Wave& audio, const cyfrin::Preset& selected, std::span<const float> impulse = {})
{
    if (audio.right.empty())
        audio.right = audio.left;
    cyfrin::Engine engine;
    engine.prepare(audio.rate, impulse, {}, selected.cabinet);
    constexpr std::size_t block = 128;
    for (std::size_t i = 0; i < audio.left.size(); i += block)
        engine.process(audio.left.data() + i, audio.right.data() + i, std::min(block, audio.left.size() - i), selected.values);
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
    for (unsigned block = 0; block < blocks + warmup; ++block)
    {
        for (std::size_t i = 0; i < blockSize; ++i)
        {
            const auto phase = 2.0 * std::numbers::pi * 147.0 * static_cast<double>(block * blockSize + i) / sampleRate;
            left[i] = right[i] = static_cast<float>(0.20 * std::sin(phase) + 0.05 * std::sin(3 * phase));
        }
        const auto start = std::chrono::steady_clock::now();
        engine.process(left.data(), right.data(), left.size(), selected.values);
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
        else if (command == "--render" && (argc == 5 || argc == 6))
        {
            constexpr std::size_t maximumBytes = 128u * 1024u * 1024u;
            auto audio = cyfrin::readWave(argv[2], maximumBytes / 2, maximumBytes);
            std::vector<float> impulse;
            if (argc == 6)
                impulse = cyfrin::prepareImpulse(cyfrin::readWave(argv[5], 32768, 1024 * 1024), audio.rate);
            const auto padding = static_cast<std::size_t>(audio.rate) * 4 + cyfrin::Engine::latency;
            audio.left.resize(audio.left.size() + padding);
            if (!audio.right.empty())
                audio.right.resize(audio.right.size() + padding);
            process(audio, preset(argv[4]), impulse);
            audio.left.erase(audio.left.begin(), audio.left.begin() + static_cast<std::ptrdiff_t>(cyfrin::Engine::latency));
            audio.right.erase(audio.right.begin(), audio.right.begin() + static_cast<std::ptrdiff_t>(cyfrin::Engine::latency));
            cyfrin::writeWave(argv[3], audio);
            analyze(audio);
        }
        else if (command == "--analyze" && argc == 3)
            analyze(cyfrin::readWave(argv[2], 64u * 1024u * 1024u, 128u * 1024u * 1024u));
        else if (command == "--bench" && (argc == 3 || argc == 4))
            benchmark(preset(argv[2]), argc == 4 ? parseBlockSize(argv[3]) : 64u);
        else
        {
            std::cerr << "cyfrin-render --presets | --render INPUT.wav OUTPUT.wav PRESET [CAB.wav]\n"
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
