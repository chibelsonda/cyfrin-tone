#pragma once

#include "features/amplifiers/ValveAmplifier.h"
#include "features/cabinets/Cabinet.h"
#include "features/effects/delay/StereoEcho.h"
#include "features/effects/delay/BucketBrigadeDelay.h"
#include "features/effects/delay/PingPongDelay.h"
#include "features/effects/delay/TapeEcho.h"
#include "features/effects/drive/EmberDistortion.h"
#include "features/effects/dynamics/Compressor.h"
#include "features/effects/dynamics/NoiseGate.h"
#include "features/effects/filters/Equalizer.h"
#include "features/effects/modulation/FourStagePhaser.h"
#include "features/effects/modulation/HarmonicTremolo.h"
#include "features/effects/modulation/OpticalVibe.h"
#include "features/effects/modulation/RotarySpeaker.h"
#include "features/effects/modulation/StereoAutoPan.h"
#include "features/effects/modulation/StereoChorus.h"
#include "features/effects/modulation/StereoFlanger.h"
#include "features/effects/modulation/StereoTremolo.h"
#include "features/effects/modulation/StereoVibrato.h"
#include "features/effects/reverb/Hall.h"
#include "features/neural-modeling/NamModel.h"
#include "core/realtime/RealtimeSlot.h"
#include "core/graph/Rack.h"
#include "core/graph/ParallelSection.h"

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
    static constexpr std::size_t latency = bankCount * (2 * OversampledWaveshaper::latency + Convolver::partitionSize);
    static constexpr double tailSeconds = 90.0;
    Engine() = default;

    struct RigAssets
    {
        std::array<std::unique_ptr<Cabinet>, bankCount> cabinets;
        std::array<std::unique_ptr<NamModel>, bankCount> models;
    };

    void prepare(double rate, std::span<const float> impulse = {}, std::unique_ptr<NamModel> model = {});
    void prepareRig(double rate, RigAssets assets);
    void process(float* left, float* right, std::size_t frames, const Values& values,
                 Order order = serialOrder, double bpm = 120.0, bool hostBypass = false) noexcept;
    void processRack(float* left, float* right, std::size_t frames, const Values& primary,
                     const Values& duplicates, RackOrder order, double bpm, bool hostBypass,
                     ParallelSection split = {}) noexcept;
    MeterReading meters() const noexcept;

    static std::unique_ptr<Cabinet> prepareCabinet(double rate, std::span<const float> impulse = {});
    void publishCabinet(std::unique_ptr<Cabinet> cabinet, Slot slot = Slot::cabinet) noexcept;
    void publishModel(std::unique_ptr<NamModel> model, Slot slot = Slot::amp) noexcept;

private:
    template<std::size_t Length>
    struct Alignment
    {
        Stereo tick(Stereo input, std::size_t delay = Length) noexcept
        {
            const auto output = delay == 0 ? input : frames[(position + Length - delay) % Length];
            frames[position] = input;
            if (++position == Length)
                position = 0;
            return output;
        }
        std::array<Stereo, Length> frames {};
        std::size_t position = 0;
    };

    struct Route
    {
        RackOrder order = defaultRackOrder;
        ParallelSection split;
        bool operator==(const Route&) const = default;
    };

    template<class Resource, std::size_t Latency>
    struct AssetVoice
    {
        void reset(std::unique_ptr<Resource> initial) noexcept;
        template<class Configure> bool begin(Configure configure) noexcept;
        template<class Render> Stereo process(Render render) noexcept;

        Alignment<Latency> dry;
        RealtimeSlot<Resource> resource;
        unsigned fade = 0;
    };

    void applyRoute(const Route& route) noexcept;
    Stereo processRange(Stereo signal, std::size_t begin, std::size_t end) noexcept;
    Stereo processRoute(Stereo signal) noexcept;
    float transitionGain(const Route& requested) noexcept;
    Stereo processEffect(Slot slot, Stereo input) noexcept;
    void setTargets(const std::array<Values, bankCount>& values, double bpm, bool hostBypass, bool immediate) noexcept;

    Alignment<latency> dryAlignment;
    std::array<Alignment<latency>, 3> splitAlignment;
    std::array<std::size_t, 3> splitDelay {};
    struct ProcessingBank
    {
        Alignment<OversampledWaveshaper::latency> driveAlignment;
        NoiseGate gate;
        Compressor compressor;
        EmberDistortion drive;
        Equalizer equalizer;
        StereoChorus chorus;
        StereoFlanger flanger;
        FourStagePhaser phaser;
        StereoTremolo tremolo;
        HarmonicTremolo harmonicTremolo;
        StereoVibrato vibrato;
        RotarySpeaker rotary;
        OpticalVibe vibe;
        StereoAutoPan autoPan;
        BucketBrigadeDelay bucketBrigade;
        TapeEcho tapeEcho;
        PingPongDelay pingPong;
        StereoEcho delay;
        Hall hall;
        ValveAmplifier amp;
        AssetVoice<Cabinet, Convolver::partitionSize> cabinet;
        AssetVoice<NamModel, OversampledWaveshaper::latency> model;
    };
    std::array<ProcessingBank, bankCount> banks;
    static constexpr unsigned assetFadeLength = 512;

    std::array<Smoother, slotCount> enabled {};
    // Once audible, an effect stays warm so its history survives ordinary bypass.
    std::array<bool, slotCount> started {};
    Smoother inputGain, outputGain, wet, protection, branchBlend;
    Route activeRoute;
    int orderFade = 0;
    std::size_t routeWarmup = 0;
    static constexpr int orderFadeLength = 128;
    double sampleRate = 48000;
    std::array<std::atomic<float>, 4> meterValues {};
    bool initial = true;
    bool prepared = false;
};
} // namespace cyfrin
