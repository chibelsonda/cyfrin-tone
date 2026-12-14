#pragma once

#include "features/amplifiers/CircuitAmplifier.h"
#include "features/cabinets/Cabinet.h"
#include "features/effects/delay/StereoEcho.h"
#include "features/effects/delay/BucketBrigadeDelay.h"
#include "features/effects/delay/DigitalDelay.h"
#include "features/effects/delay/DuckingDelay.h"
#include "features/effects/delay/ModulatedDelay.h"
#include "features/effects/delay/MultiTapDelay.h"
#include "features/effects/delay/PingPongDelay.h"
#include "features/effects/delay/ReverseDelay.h"
#include "features/effects/delay/ShimmerDelay.h"
#include "features/effects/delay/TapeEcho.h"
#include "features/effects/drive/BluesOverdrive.h"
#include "features/effects/drive/CleanCrunchDrive.h"
#include "features/effects/drive/BritishDistortion.h"
#include "features/effects/drive/EmberDistortion.h"
#include "features/effects/drive/GermaniumFuzz.h"
#include "features/effects/drive/HardClipDistortion.h"
#include "features/effects/drive/MetalDistortion.h"
#include "features/effects/drive/MidBoostOverdrive.h"
#include "features/effects/drive/ModernDistortion.h"
#include "features/effects/drive/OctaveFuzz.h"
#include "features/effects/drive/SiliconFuzz.h"
#include "features/effects/drive/TransparentOverdrive.h"
#include "features/effects/drive/TapeSaturation.h"
#include "features/effects/drive/TubeSaturation.h"
#include "features/effects/dynamics/Compressor.h"
#include "features/effects/dynamics/FetCompressor.h"
#include "features/effects/dynamics/GuitarSustainer.h"
#include "features/effects/dynamics/OpticalCompressor.h"
#include "features/effects/dynamics/NoiseGate.h"
#include "features/effects/dynamics/AdaptiveGate.h"
#include "features/effects/dynamics/DetectorGate.h"
#include "features/effects/dynamics/QuietSpectrum.h"
#include "features/effects/dynamics/SoftGate.h"
#include "features/effects/dynamics/NoiseSuppressor.h"
#include "features/effects/dynamics/VolumePedal.h"
#include "features/effects/dynamics/Expander.h"
#include "features/effects/dynamics/Limiter.h"
#include "features/effects/dynamics/CleanBoost.h"
#include "features/effects/filters/AcousticSimulator.h"
#include "features/effects/filters/AutoWah.h"
#include "features/effects/filters/EnvelopeFilter.h"
#include "features/effects/filters/Equalizer.h"
#include "features/effects/filters/GraphicEqualizer.h"
#include "features/effects/filters/ToneStackEqualizer.h"
#include "features/effects/filters/HighPassFilter.h"
#include "features/effects/filters/LowPassFilter.h"
#include "features/effects/filters/ResonantFilter.h"
#include "features/effects/filters/Wah.h"
#include "features/effects/filters/TenBandEqualizer.h"
#include "features/effects/modulation/FourStagePhaser.h"
#include "features/effects/modulation/MultiStagePhaser.h"
#include "features/effects/modulation/HarmonicTremolo.h"
#include "features/effects/modulation/OpticalVibe.h"
#include "features/effects/modulation/RotarySpeaker.h"
#include "features/effects/modulation/StereoAutoPan.h"
#include "features/effects/modulation/StereoChorus.h"
#include "features/effects/modulation/AnalogChorus.h"
#include "features/effects/modulation/DimensionChorus.h"
#include "features/effects/modulation/StereoFlanger.h"
#include "features/effects/modulation/ThroughZeroFlanger.h"
#include "features/effects/modulation/StereoTremolo.h"
#include "features/effects/modulation/StereoVibrato.h"
#include "features/effects/pitch/Octaver.h"
#include "features/effects/pitch/PitchShifter.h"
#include "features/effects/pitch/Detune.h"
#include "features/effects/pitch/Harmonizer.h"
#include "features/effects/pitch/ExpressionPitch.h"
#include "features/effects/pitch/PolyphonicPitch.h"
#include "features/effects/pitch/Freeze.h"
#include "features/effects/dynamics/Swell.h"
#include "features/effects/pitch/FeedbackSimulator.h"
#include "features/effects/pitch/GuitarSynth.h"
#include "features/effects/utility/StereoWidth.h"
#include "features/effects/utility/PhaseInverter.h"
#include "features/effects/utility/StereoBalance.h"
#include "features/effects/utility/BranchMixer.h"
#include "features/effects/utility/AbyRouter.h"
#include "features/effects/reverb/Ambient.h"
#include "features/effects/reverb/Cathedral.h"
#include "features/effects/reverb/Chamber.h"
#include "features/effects/reverb/ConvolutionReverb.h"
#include "features/effects/reverb/Hall.h"
#include "features/effects/reverb/Plate.h"
#include "features/effects/reverb/ReverseReverb.h"
#include "features/effects/reverb/Room.h"
#include "features/effects/reverb/ShimmerReverb.h"
#include "features/effects/reverb/Spring.h"
#include "features/neural-modeling/NamModel.h"
#include "core/realtime/RealtimeSlot.h"
#include "core/graph/Rack.h"
#include "core/graph/ParallelSection.h"

#include <array>
#include <atomic>
#include <memory>
#include <span>
#include <type_traits>
#include <vector>

namespace cyfrin
{
struct ExternalGateKey
{
    const float* left = nullptr;
    const float* right = nullptr;
};

struct RigInputTap
{
    struct Span { float* left = nullptr; float* right = nullptr; std::size_t frames = 0; };
    Span first, second;
    std::size_t offset = 0;
};
struct RackPlayback;

struct MeterReading
{
    struct Channel { float peak = 0, rms = 0; };
    using Channels = std::array<Channel, 2>;
    Channels input {}, output {};
};

struct AtomicChannelMeter
{
    void store(MeterReading::Channel level) noexcept
    {
        peak.store(level.peak, std::memory_order_relaxed);
        rms.store(level.rms, std::memory_order_relaxed);
    }

    MeterReading::Channel load() const noexcept
    {
        return { peak.load(std::memory_order_relaxed), rms.load(std::memory_order_relaxed) };
    }

private:
    std::atomic<float> peak {}, rms {};
};

class Engine
{
public:
    static constexpr double minimumSampleRate = 22050.0;
    static constexpr double maximumSampleRate = 192000.0;
    static constexpr std::size_t latencyFor(CabinetConvolution mode) noexcept
    {
        return bankCount * (2 * OversampledWaveshaper::latency + cabinetConvolutionInfo(mode).partitionSize);
    }
    static constexpr std::size_t latency = bankCount * (2 * OversampledWaveshaper::latency + Convolver::partitionSize);
    static std::size_t latencyFor(CabinetConvolution mode, SlotMask members, double sampleRate,
                                  bool studioLookahead = false, bool duplicateStudioLookahead = false) noexcept;
    static constexpr double tailSeconds = 90.0;
    Engine() = default;

    struct RigAssets
    {
        using Cabinets = std::array<std::unique_ptr<Cabinet>, bankCount>;
        Cabinets cabinets;
        std::array<std::unique_ptr<NamModel>, bankCount> models;
        std::array<std::unique_ptr<ConvolutionReverb>, bankCount> reverbs;
    };

    void prepare(double rate, std::span<const float> impulse = {}, std::unique_ptr<NamModel> model = {},
                 CabinetModel cabinet = CabinetModel::foundry);
    void prepareRig(double rate, RigAssets assets, CabinetConvolution mode = CabinetConvolution::standard);
    // Requires exclusive access to the audio engine.
    void replaceCabinets(RigAssets::Cabinets cabinets, CabinetConvolution mode,
                         const std::array<Values, bankCount>& controls) noexcept;
    void process(float* left, float* right, std::size_t frames, const Values& values,
                 Order order = serialOrder, double bpm = 120.0, bool hostBypass = false) noexcept;
    void processRack(float* left, float* right, std::size_t frames, const Values& primary,
                     const Values& duplicates, RackOrder order, double bpm, bool hostBypass,
                     ParallelSection split = {}) noexcept;
    void processRack(float* left, float* right, std::size_t frames, const Values& primary,
                     const Values& duplicates, const RackPlayback& playback, double bpm, bool hostBypass,
                     RigInputTap tap = {}, bool meterStereoInput = true, ExternalGateKey key = {}) noexcept;
    MeterReading meters() const noexcept;
    Freeze::State freezeState(Slot slot) const noexcept { return banks[bankOf(slot)].freeze.state(); }
    float dynamicsMeterDb(Slot slot) const noexcept;
    GateReadings gateReadings(Slot slot) const noexcept;
    const std::atomic<float>& autoWahPosition(Slot slot) const noexcept { return autoWahPositions[bankOf(slot)]; }
    const std::atomic<float>& envelopeFilterCutoff(Slot slot) const noexcept { return envelopeFilterCutoffs[bankOf(slot)]; }
    unsigned cabinetOverrides() const noexcept { return keptCabinets.load(std::memory_order_relaxed); }
    void setCabinetOverrides(unsigned overrides) noexcept { keptCabinets.store(overrides, std::memory_order_relaxed); }
    void keepCabinetWithCapture(Slot slot, bool keep) noexcept;
    bool cabinetAutoBypassed(Slot slot) const noexcept;

    static std::unique_ptr<Cabinet> prepareCabinet(double rate, std::span<const float> impulse = {},
                                                  CabinetVoicing voicing = {},
                                                  CabinetConvolution mode = CabinetConvolution::standard);
    static std::unique_ptr<ConvolutionReverb> prepareReverb(double rate, const Wave& impulse = {});
    void publishCabinet(std::unique_ptr<Cabinet> cabinet, Slot slot = Slot::cabinet) noexcept;
    void publishModel(std::unique_ptr<NamModel> model, Slot slot = Slot::amp) noexcept;
    void publishReverb(std::unique_ptr<ConvolutionReverb> reverb, Slot slot = Slot::convolutionReverb) noexcept;

private:
    template<std::size_t Length>
    struct Alignment
    {
        void prepare(std::size_t size) requires (Length == 0)
        {
            frames.resize(size);
            reset();
        }
        void reset() noexcept
        {
            std::ranges::fill(frames, Stereo {});
            position = 0;
        }
        Stereo tap(Stereo input, std::size_t delay) const noexcept
        {
            return delay == 0 ? input : frames[position >= delay ? position - delay : position + frames.size() - delay];
        }
        Stereo tick(Stereo input, std::size_t delay = Length) noexcept
        {
            const auto output = tap(input, delay);
            frames[position] = input;
            if (++position == frames.size())
                position = 0;
            return output;
        }
        std::conditional_t<Length == 0, std::vector<Stereo>, std::array<Stereo, Length>> frames {};
        std::size_t position = 0;
    };

    struct Route
    {
        RackOrder order = defaultRackOrder;
        ParallelSection split;
        SlotMask tailMembers = 0;
        SlotMask latencyMembers = 0;
        std::array<unsigned, slotCount> tailRemovals {};
        std::array<unsigned, 3 * bankCount> latencyRemovals {};
        bool operator==(const Route&) const = default;
    };

    template<class Resource, std::size_t Latency>
    struct AssetVoice
    {
        void reset(std::unique_ptr<Resource> initial) noexcept;
        template<class Configure> bool begin(Configure configure) noexcept;
        template<class Render> Stereo process(Render render, std::size_t latencySamples = Latency) noexcept;

        Alignment<Latency> dry;
        RealtimeSlot<Resource> resource;
        unsigned fade = 0;
    };

    void applyRoute(const Route& route) noexcept;
    void updateCabinetBypass(bool immediate = false) noexcept;
    void resetTail(Slot slot) noexcept;
    Stereo processRange(Stereo signal, std::size_t begin, std::size_t end, bool stereoOutput) noexcept;
    Stereo processRoute(Stereo signal, bool stereoOutput) noexcept;
    float transitionGain(const Route& requested) noexcept;
    Stereo processEffect(Slot slot, Stereo input, bool stereoOutput) noexcept;
    void setTargets(const std::array<Values, bankCount>& values, double bpm, bool hostBypass, bool immediate) noexcept;
    void renderRack(float* left, float* right, std::size_t frames, const Values& primary, const Values& duplicates,
                    const Route& requested, double bpm, bool hostBypass, RigInputTap tap = {},
                    bool meterStereoInput = true, ExternalGateKey key = {}) noexcept;

    Alignment<0> dryAlignment;
    Alignment<0> gateKeyHistory, splitKeyHistory, externalKeyHistory;
    Stereo currentSplitKey {}, currentExternalKey {};
    bool externalKeyAvailable = false;
    std::array<Alignment<0>, bankCount> studioLookahead;
    Stereo currentGateKey {};
    struct GateKeyPosition
    {
        std::size_t upstream = 0, fromSplit = 0;
        bool afterSplit = false;
    };
    std::array<GateKeyPosition, bankCount> studioKey {}, keyedKey {};
    GateKeys gateKeys(const GateKeyPosition& position) const noexcept;
    std::array<Alignment<0>, 3> splitAlignment;
    std::array<std::size_t, 3> splitDelay {};
    // Each incoming path records the amp slots upstream of the cabinet.
    std::array<std::array<unsigned, 2>, bankCount> cabinetSources {};
    struct ProcessingBank
    {
        Alignment<OversampledWaveshaper::latency> driveAlignment;
        NoiseGate gate;
        DetectorGate standardGate { DetectorGate::Mode::standard }, hardGate { DetectorGate::Mode::hard };
        DetectorGate studioGate { DetectorGate::Mode::studio }, keyedGate { DetectorGate::Mode::keyed };
        SoftGate softGate;
        AdaptiveGate adaptiveGate;
        QuietSpectrum quietSpectrum;
        Compressor compressor;
        OpticalCompressor opticalCompressor;
        FetCompressor fetCompressor;
        GuitarSustainer guitarSustainer;
        NoiseSuppressor noiseSuppressor;
        VolumePedal volumePedal;
        Expander expander;
        Limiter limiter;
        CleanBoost cleanBoost;
        EmberDistortion drive;
        TransparentOverdrive transparentOverdrive;
        BluesOverdrive bluesOverdrive;
        MidBoostOverdrive midBoostOverdrive;
        BritishDistortion britishDistortion;
        HardClipDistortion hardClipDistortion;
        ModernDistortion modernDistortion;
        MetalDistortion metalDistortion;
        SiliconFuzz siliconFuzz;
        GermaniumFuzz germaniumFuzz;
        OctaveFuzz octaveFuzz;
        TubeSaturation tubeSaturation;
        TapeSaturation tapeSaturation;
        CleanCrunchDrive cleanCrunch;
        Equalizer equalizer;
        GraphicEqualizer graphicEqualizer;
        ToneStackEqualizer toneStackEqualizer;
        HighPassFilter highPassFilter;
        LowPassFilter lowPassFilter;
        Wah wah;
        AutoWah autoWah;
        EnvelopeFilter envelopeFilter;
        ResonantFilter resonantFilter;
        AcousticSimulator acousticSimulator;
        TenBandEqualizer tenBandEqualizer;
        StereoChorus chorus;
        AnalogChorus analogChorus;
        DimensionChorus dimensionChorus;
        StereoFlanger flanger;
        ThroughZeroFlanger throughZeroFlanger;
        FourStagePhaser phaser;
        MultiStagePhaser multiStagePhaser;
        StereoTremolo tremolo;
        HarmonicTremolo harmonicTremolo;
        StereoVibrato vibrato;
        RotarySpeaker rotary;
        OpticalVibe vibe;
        StereoAutoPan autoPan;
        Octaver octaver;
        PitchShifter pitchShifter;
        Detune detune;
        Harmonizer harmonizer;
        ExpressionPitch expressionPitch;
        PolyphonicPitch polyphonicPitch;
        Freeze freeze;
        Swell swell;
        FeedbackSimulator feedbackSimulator;
        GuitarSynth guitarSynth;
        StereoWidth stereoWidth;
        PhaseInverter phaseInverter;
        StereoBalance stereoBalance;
        BucketBrigadeDelay bucketBrigade;
        TapeEcho tapeEcho;
        PingPongDelay pingPong;
        ReverseDelay reverseDelay;
        MultiTapDelay multiTap;
        DuckingDelay duckingDelay;
        ModulatedDelay modulatedDelay;
        ShimmerDelay shimmerDelay;
        Room room;
        Plate plate;
        Spring spring;
        Chamber chamber;
        Cathedral cathedral;
        Ambient ambient;
        ShimmerReverb shimmerReverb;
        ReverseReverb reverseReverb;
        AssetVoice<ConvolutionReverb, ConvolutionReverb::latency> convolution;
        StereoEcho delay;
        DigitalDelay digitalDelay;
        Hall hall;
        CircuitAmplifier amp;
        AssetVoice<Cabinet, Convolver::partitionSize> cabinet;
        Smoother cabinetGuard;
        AssetVoice<NamModel, OversampledWaveshaper::latency> model;
    };
    std::array<ProcessingBank, bankCount> banks;
    static constexpr unsigned assetFadeLength = 512;

    std::array<Smoother, slotCount> enabled {};
    // Once audible, an effect stays warm so its history survives ordinary bypass.
    std::array<bool, slotCount> started {};
    Smoother inputGain, outputGain, wet, protection, branchBlend;
    BranchMixer branchMixer;
    AbyRouter abyRouter;
    Route activeRoute;
    int orderFade = 0;
    std::size_t routeWarmup = 0;
    std::size_t cabinetPartition = Convolver::partitionSize;
    std::size_t baseRigLatency = latency, rigLatency = latency, previousRigLatency = latency;
    int dryLatencyFade = 0;
    static constexpr int orderFadeLength = 128;
    double sampleRate = 48000;
    std::array<AtomicChannelMeter, 2> inputMeters, outputMeters;
    std::array<std::atomic<float>, bankCount> autoWahPositions {}, envelopeFilterCutoffs {};
    std::array<std::atomic<float>, slotCount> dynamicsMeters {};
    struct AtomicGateReadings
    {
        std::atomic<float> detector { -180.0f }, opening { -90.0f }, closing { -90.0f }, floor { -180.0f };
        std::atomic<bool> open { false }, keyAvailable { true };
        std::atomic<unsigned> source { 0 };
        void publish(const GateReadings& reading) noexcept;
    };
    std::array<AtomicGateReadings, slotCount - stereoBalanceSlotCount> noiseReadings {};
    std::atomic<unsigned> keptCabinets { 0 }, autoBypassedCabinets { 0 };
    bool initial = true;
    bool prepared = false;
};
} // namespace cyfrin
