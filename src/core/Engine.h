#pragma once

#include "core/Effects.h"
#include "core/NamModel.h"
#include "core/RealtimeSlot.h"

#include <array>
#include <atomic>
#include <memory>
#include <span>

namespace cyfrin
{
struct MeterReading
{
    float inputPeak = 0, inputRms = 0, outputPeak = 0, outputRms = 0;
};

class Engine
{
public:
    static constexpr std::size_t latency = 2 * Nonlinear::latency + Convolver::partitionSize;
    static constexpr double tailSeconds = 90.0;
    Engine() = default;

    void prepare(double rate, std::span<const float> impulse = {}, std::unique_ptr<NamModel> model = {});
    void process(float* left, float* right, std::size_t frames, const Values& values,
                 Order order = serialOrder, double bpm = 120.0, bool hostBypass = false) noexcept;
    MeterReading meters() const noexcept;

    static std::unique_ptr<Cabinet> prepareCabinet(double rate, std::span<const float> impulse = {});
    void publishCabinet(std::unique_ptr<Cabinet> cabinet) noexcept;
    void publishModel(std::unique_ptr<NamModel> model) noexcept;

private:
    template<std::size_t Length>
    struct Alignment
    {
        Stereo tick(Stereo input) noexcept
        {
            const auto output = frames[position];
            frames[position] = input;
            if (++position == Length)
                position = 0;
            return output;
        }
        std::array<Stereo, Length> frames {};
        std::size_t position = 0;
    };

    Stereo processEffect(Effect effect, Stereo input) noexcept;
    void setTargets(const Values& values, double bpm, bool hostBypass, bool immediate) noexcept;
    Stereo processAmplifier(Stereo input) noexcept;
    Stereo processCabinet(Stereo input) noexcept;

    Alignment<latency> dryAlignment;
    Alignment<Convolver::partitionSize> cabAlignment;
    Alignment<Nonlinear::latency> driveAlignment, ampAlignment;
    Dynamics dynamics;
    Nonlinear drive, amp;
    Equalizer equalizer;
    StereoEcho delay;
    Hall hall;

    RealtimeSlot<Cabinet> cabinet;
    RealtimeSlot<NamModel> model;
    static constexpr unsigned assetFadeLength = 512;
    unsigned cabinetFade = 0, modelFade = 0;

    std::array<Smoother, effectCount> enabled {};
    // Once audible, an effect stays warm so its history survives ordinary bypass.
    std::array<bool, effectCount> started {};
    Smoother inputGain, outputGain, wet, protection;
    Order activeOrder = serialOrder;
    int orderFade = 0;
    static constexpr int orderFadeLength = 128;
    double sampleRate = 48000;
    std::array<std::atomic<float>, 4> meterValues {};
    bool initial = true;
    bool prepared = false;
};
} // namespace cyfrin
