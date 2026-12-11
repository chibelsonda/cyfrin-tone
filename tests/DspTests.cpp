#include "core/Convolver.h"
#include "core/Engine.h"
#include "core/Wave.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <numbers>
#include <stdexcept>
#include <vector>

namespace
{
void expect(bool expression, const char* message)
{
    if (!expression)
        throw std::runtime_error(message);
}
void convolver()
{
    std::vector<float> ir(300);
    ir[0] = 0.5f;
    ir[127] = -0.15f;
    ir[128] = 0.3f;
    ir[278] = 0.11f;
    cyfrin::Convolver convolution;
    convolution.prepare(ir);
    for (std::size_t i = 0; i < 700; ++i)
    {
        const auto offset = i >= convolution.partitionSize ? i - convolution.partitionSize : ir.size();
        const auto required = offset < ir.size() ? ir[offset] : 0.0f;
        expect(std::abs(convolution.process(i == 0 ? 1.0f : 0.0f) - required) < 1.0e-5f, "FFT convolution differs from impulse");
    }
}
void bypassAndMeters()
{
    auto values = cyfrin::defaults();
    values[cyfrin::index(cyfrin::Param::bypass)] = 1;
    std::array<float, 2048> left {}, right {};
    left[0] = right[0] = 0.5f;
    left[12] = std::numeric_limits<float>::infinity();
    right[13] = std::numeric_limits<float>::quiet_NaN();
    cyfrin::Engine engine;
    engine.prepare(48000);
    engine.process(left.data(), right.data(), 32, values);
    expect(std::abs(engine.meters().inputPeak - 0.5f) < 1e-6f, "Input peak is incorrect");
    engine.process(left.data() + 32, right.data() + 32, left.size() - 32, values);
    expect(left == right, "Mono-expanded bypass must have equal channels");
    expect(left[cyfrin::Engine::latency] == 0.5f, "Bypass does not honor reported latency");
    left[cyfrin::Engine::latency] = 0;
    expect(std::all_of(left.begin(), left.end(), [](float sample) { return sample == 0; }), "Bypass added a spurious sample");
}
void delayTiming()
{
    auto values = cyfrin::defaults();
    values[cyfrin::index(cyfrin::Param::delayTime)] = 100;
    values[cyfrin::index(cyfrin::Param::delayMix)] = 50;
    values[cyfrin::index(cyfrin::Param::delayFeedback)] = 0;
    cyfrin::StereoEcho echo;
    echo.prepare(48000);
    echo.configure(values, 120, true);
    for (int i = 0; i <= 5620; ++i)
    {
        const auto input = i == 0 ? 1.0f : 0.0f;
        const auto output = echo.process({ input, input });
        const auto left = i == 0 || i == 4800 ? 0.5f : 0.0f;
        const auto right = i == 0 || i == 5616 ? 0.5f : 0.0f;
        expect(std::abs(output[0] - left) < 0.001f && std::abs(output[1] - right) < 0.001f, "Stereo delay time is incorrect");
    }
}
void referenceRigs()
{
    for (unsigned rate : { 44100u, 48000u, 88200u, 96000u })
    {
        for (const auto& preset : cyfrin::factoryPresets())
        {
            cyfrin::Engine engine;
            engine.prepare(rate);
            std::vector<float> left(rate / 2), right(left.size());
            for (std::size_t i = 0; i < left.size(); ++i)
            {
                const auto angle = 2.0 * std::numbers::pi * 196.0 * static_cast<double>(i) / rate;
                left[i] = right[i] = static_cast<float>(0.15 * (std::sin(angle) + 0.26 * std::sin(3.0 * angle)));
            }
            const auto dry = left;
            auto order = cyfrin::serialOrder;
            for (std::size_t i = 0; i < left.size();)
            {
                const auto count = std::min(i % 1373 + 32, left.size() - i);
                if (i > left.size() / 2)
                    std::swap(order[0], order[1]);
                engine.process(left.data() + i, right.data() + i, count, preset.values, order);
                i += count;
            }
            float difference = 0, peak = 0, stereo = 0;
            for (std::size_t i = 0; i < left.size(); ++i)
            {
                expect(std::isfinite(left[i]) && std::isfinite(right[i]), "Rig produced invalid samples");
                peak = std::max(peak, std::abs(left[i]));
                difference += std::abs(left[i] - dry[i]);
                stereo += std::abs(left[i] - right[i]);
            }
            expect(peak > 0.01f && peak < 0.98f, "Reference rig gain is outside its target");
            expect(difference > 1.0f, "Rig did not process audio");
            if (preset.values[cyfrin::index(cyfrin::Param::delayOn)] > 0.5f)
                expect(stereo > 0.01f, "Stereo rig produced mono audio");
        }
    }
}
void waveRoundTrip()
{
    const auto path = std::filesystem::current_path() / "cyfrin-wave-test.wav";
    const cyfrin::Wave original { 48000, { 0, -0.5f, 0.5f }, { 0, 0.2f, 0 } };
    cyfrin::writeWave(path, original);
    const auto decoded = cyfrin::readWave(path, 4, 1024);
    expect(original.left == decoded.left && original.right == decoded.right, "WAV differs after round-trip");
    bool rejected = false;
    try { (void) cyfrin::readWave(path, 2, 1024); }
    catch (const std::runtime_error&) { rejected = true; }
    std::filesystem::remove(path);
    expect(rejected, "Oversized WAV was accepted");
}
void neuralCapture()
{
    if (!cyfrin::NamModel::available())
        return;
    const auto path = std::filesystem::current_path() / "cyfrin-neural-test.nam";
    {
        std::ofstream model(path);
        model << R"({"version":"0.5.4","architecture":"LSTM","sample_rate":48000,
            "config":{"input_size":1,"hidden_size":1,"num_layers":1},
            "weights":[0,0,0,0,2,0,0,0,2,-2,0,2,0,0,1,0]})";
    }

    auto model = cyfrin::NamModel::load(path, 48000);
    expect(model->loaded(), "Valid NAM model did not load");
    bool mismatchRejected = false;
    try { (void) cyfrin::NamModel::load(path, 44100); }
    catch (const std::runtime_error&) { mismatchRejected = true; }
    expect(mismatchRejected, "NAM rate mismatch was accepted");
    std::filesystem::remove(path);

    auto values = cyfrin::defaults();
    for (const auto effect : cyfrin::effectSwitches)
        values[cyfrin::index(effect)] = 0;
    values[cyfrin::index(cyfrin::Param::ampOn)] = 1;
    values[cyfrin::index(cyfrin::Param::output)] = 0;
    cyfrin::Engine engine;
    engine.prepare(48000, {}, std::move(model));
    std::array<float, 1024> left {}, right {};
    left[0] = 0.25f;
    engine.process(left.data(), right.data(), left.size(), values);
    expect(left[cyfrin::Engine::latency] > 0.20f && right[cyfrin::Engine::latency] == 0,
           "NAM audio processing or channel separation failed");
}
void cabinetSwap()
{
    auto values = cyfrin::defaults();
    for (auto command : cyfrin::effectSwitches)
        values[cyfrin::index(command)] = 0;
    values[cyfrin::index(cyfrin::Param::cabOn)] = 1;
    values[cyfrin::index(cyfrin::Param::output)] = 0;
    cyfrin::Engine engine;
    engine.prepare(48000);
    std::array<float, 2048> buffer {};
    buffer[0] = 0.5f;
    engine.process(buffer.data(), nullptr, buffer.size(), values);
    float impulse = 1.0f;
    engine.publishCabinet(cyfrin::Engine::prepareCabinet(48000, std::span(&impulse, 1)));
    buffer.fill(0);
    engine.process(buffer.data(), nullptr, buffer.size(), values);
    buffer[0] = 0.5f;
    engine.process(buffer.data(), nullptr, buffer.size(), values);
    expect(buffer[cyfrin::Engine::latency] > 0.25f, "Imported cabinet did not replace the factory impulse");
    engine.publishCabinet(cyfrin::Engine::prepareCabinet(48000));
    engine.process(buffer.data(), nullptr, buffer.size(), values);
}
} // namespace

int main()
{
    try
    {
        convolver();
        bypassAndMeters();
        delayTiming();
        referenceRigs();
        for (const auto& studio : cyfrin::studioPresets())
        {
            for (const auto effect : { cyfrin::Param::gateOn, cyfrin::Param::compOn, cyfrin::Param::eqOn,
                                       cyfrin::Param::delayOn, cyfrin::Param::reverbOn })
                expect(studio.values[cyfrin::index(effect)] == 0, "Focused preset enabled an effect outside the studio");
            expect(studio.values[cyfrin::index(cyfrin::Param::ampOn)] == 1, "Focused preset bypassed the amplifier");
        }
        waveRoundTrip();
        cabinetSwap();
        neuralCapture();
        auto invalid = cyfrin::serialOrder;
        invalid[0] = invalid[1];
        expect(!cyfrin::isValid(invalid) && cyfrin::isValid(cyfrin::serialOrder), "Order validation failed");
        const auto dry = cyfrin::recommendTone("warm clean no delay dry");
        expect(dry[cyfrin::index(cyfrin::Param::delayOn)] == 0 && dry[cyfrin::index(cyfrin::Param::reverbOn)] == 0,
               "Tone generation ignored dry request");
        std::cout << "DSP, WAV, order and cabinet integration tests passed\n";
    }
    catch (const std::exception& exception)
    {
        std::cerr << exception.what() << '\n';
        return 1;
    }
}
