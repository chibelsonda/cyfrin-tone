#pragma once

#include "core/audio/TimeEffects.h"
#include "core/dsp/DelayLine.h"
#include "features/amplifiers/CircuitAmplifier.h"
#include "features/effects/drive/SelectableDrive.h"
#include "features/cabinets/Cabinet.h"
#include "features/effects/drive/BluesOverdrive.h"
#include "features/effects/drive/CleanCrunchDrive.h"
#include "features/effects/drive/RedvaleDrive.h"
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
#include "features/effects/modulation/RedvaleChorus.h"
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
#include "features/effects/reverb/ConvolutionReverb.h"
#include "features/neural-modeling/NamModel.h"
#include "core/realtime/RealtimeSlot.h"
#include "core/graph/PathGraph.h"
#include "core/audio/RigInputTap.h"
#include "core/dsp/ButterworthFilter.h"
#include "core/graph/ParallelSection.h"

#include <array>
#include <atomic>
#include <memory>
#include <span>
#include <type_traits>
#include <vector>

namespace cyfrin
{
/// Borrowed host sidechain input for one block. A null left pointer marks the key unavailable.
struct ExternalGateKey
{
    const float* left = nullptr;
    const float* right = nullptr;
};

struct RackPlayback;
struct RackChain;

/// Peak and RMS in linear amplitude, measured per channel over the latest processed block.
struct MeterReading
{
    struct Channel { float peak = 0, rms = 0; };
    using Channels = std::array<Channel, 2>;
    Channels input {}, output {};
};

/// Publishes independent relaxed peak and RMS readings. A reader may see updates from adjacent blocks.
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

/**
 * @brief Owns the portable DSP state shared by the host wrapper and offline renderer.
 *
 * Prepare storage before rendering. A single processing thread owns histories,
 * smoothers, and the active route. Control threads publish prepared assets via
 * the resource slots and read the atomic meter and detector values.
 */
class Engine
{
public:
    static constexpr double minimumSampleRate = 22050.0;
    static constexpr double maximumSampleRate = 192000.0;
    /// Return the fixed base delay for the cabinet partition mode, in samples.
    static constexpr std::size_t latencyFor(CabinetConvolution mode) noexcept
    {
        return bankCount * (2 * OversampledWaveshaper::latency + cabinetConvolutionInfo(mode).partitionSize);
    }
    static constexpr std::size_t latency = bankCount * (2 * OversampledWaveshaper::latency + Convolver::partitionSize);
    /// Calculate the base and inserted effect latency in samples for the given membership and sample rate.
    static std::size_t latencyFor(CabinetConvolution mode, SlotMask members, double sampleRate,
                                  bool studioLookahead = false, bool duplicateStudioLookahead = false) noexcept;
    /// Compute current latency in samples with exclusive access or from this engine's processing thread.
    std::size_t configuredLatency(SlotMask members, bool studioLookahead = false,
                                  bool duplicateStudioLookahead = false) const noexcept;
    /// Include only the longest contributing path at each advanced merge, in samples.
    std::size_t configuredLatency(const RackChain& chain, bool studioLookahead,
                                  bool duplicateStudioLookahead) const noexcept;
    /// Read the latest input and output block peaks in linear amplitude by port ID.
    Stereo pathPeaks(unsigned id) const noexcept;
    /// Return the active processing delay in samples. Call from the processing thread or with exclusive access.
    std::size_t activeRackLatency() const noexcept { return rigLatency; }
    /// Return the prepared alignment capacity in samples, including all supported latency stages.
    std::size_t maximumRackLatency() const noexcept;
    static constexpr double tailSeconds = 90.0;
    Engine() = default;

    /// Exclusive ownership bundle for prepared cabinets, neural models, and convolution reverbs.
    struct RigAssets
    {
        using Cabinets = std::array<std::unique_ptr<Cabinet>, rigBankCount>;
        Cabinets cabinets;
        std::array<std::unique_ptr<NamModel>, rigBankCount> models;
        std::array<std::unique_ptr<ConvolutionReverb>, bankCount> reverbs;
    };

    /**
     * @brief Build the default rig assets and prepare processing storage.
     * @param rate Sample rate in Hz.
     * @param impulse Optional custom cabinet response at the processing rate.
     * @param model Optional neural model to install in the primary slot.
     * @param cabinet Factory cabinet model used when no impulse is supplied.
     * @param microphone Factory microphone used when no impulse is supplied.
     * @pre The engine is idle. This operation may allocate.
     */
    void prepare(double rate, std::span<const float> impulse = {}, std::unique_ptr<NamModel> model = {},
                 CabinetModel cabinet = CabinetModel::foundry, CabinetMicrophone microphone = CabinetMicrophone::factory);
    /** Takes ownership of prepared assets and sizes alignment storage.
     *  @param rate Sampling rate in Hz.
     *  @param reserveRetainedSpillover Reserve independent time-effect histories for Live recall or recorded routing.
     *  @pre The engine has exclusive access. Preparation may allocate.
     */
    void prepareRig(double rate, RigAssets assets, CabinetConvolution mode = CabinetConvolution::standard,
                    bool reserveRetainedSpillover = false);
    // Requires exclusive access to the audio engine.
    /// Replace prepared cabinet banks and update alignment for the new partition mode while rendering is excluded.
    void replaceCabinets(RigAssets::Cabinets cabinets, CabinetConvolution mode,
                         const std::array<Values, bankCount>& controls) noexcept;
    /// Render a legacy serial order in place. Supply a left sample buffer and either a right buffer or null for mono.
    void process(float* left, float* right, std::size_t frames, const Values& values,
                 Order order = serialOrder, double bpm = 120.0, bool hostBypass = false) noexcept;
    /// Render an explicit two-bank order and optional parallel section with the supplied tempo in beats per minute.
    void processRack(float* left, float* right, std::size_t frames, const Values& primary,
                     const Values& duplicates, RackOrder order, double bpm, bool hostBypass,
                     ParallelSection split = {}) noexcept;
    /** Renders the published rack in place using one parameter snapshot per bank.
     *  @param right Right output buffer, or nullptr for mono output.
     *  @param frames Number of samples per channel.
     *  @param playback Current route, reset revisions, and preset spillover candidates.
     *  @param meterStereoInput True when the right buffer contains a second guitar input.
     *  @param key Optional sidechain buffers, valid for the duration of this call.
     *  @pre Prepare the engine and supply buffers of at least frames samples.
     */
    void processRack(float* left, float* right, std::size_t frames, const Values& primary,
                     const Values& duplicates, const RackPlayback& playback, double bpm, bool hostBypass,
                     RigInputTap tap = {}, bool meterStereoInput = true, ExternalGateKey key = {}) noexcept;
    /// Read the latest callback peak and RMS values without reading the mutable DSP histories.
    MeterReading meters() const noexcept;
    Freeze::State freezeState(Slot slot) const noexcept { return banks[bankOf(slot)].freeze.state(); }
    /// Return the latest dynamics meter value in dB for the given slot.
    float dynamicsMeterDb(Slot slot) const noexcept;
    /// Read the published detector and attenuation values for a gate slot.
    GateReadings gateReadings(Slot slot) const noexcept;
    const std::atomic<float>& autoWahPosition(Slot slot) const noexcept { return autoWahPositions[bankOf(slot)]; }
    const std::atomic<float>& envelopeFilterCutoff(Slot slot) const noexcept { return envelopeFilterCutoffs[bankOf(slot)]; }
    unsigned cabinetOverrides() const noexcept { return keptCabinets.load(std::memory_order_relaxed); }
    void setCabinetOverrides(unsigned overrides) noexcept { keptCabinets.store(overrides, std::memory_order_relaxed); }
    /// Set whether the paired cabinet stays active when a neural capture already includes one.
    void keepCabinetWithCapture(Slot slot, bool keep) noexcept;
    /// Read whether the active model's built-in cabinet suppresses the corresponding cabinet slot.
    bool cabinetAutoBypassed(Slot slot) const noexcept;

    /// Prepare cabinet convolution and the modeled room return off the audio callback, at the supplied rate in Hz.
    static std::unique_ptr<Cabinet> prepareCabinet(double rate, std::span<const float> impulse = {},
                                                  CabinetVoicing voicing = {},
                                                  CabinetConvolution mode = CabinetConvolution::standard);
    /// Construct a prepared convolution reverb from the supplied impulse or built-in response.
    static std::unique_ptr<ConvolutionReverb> prepareReverb(double rate, const Wave& impulse = {});
    /** @brief Replace the prepared model and update rack latency for the slot.
     * @warning The callback must be excluded while the model and compensation change together.
     * @see configuredLatency
     */
    void replaceModel(std::unique_ptr<NamModel> model, Slot slot) noexcept;
    /** @brief Publish an already-prepared cabinet for the callback to adopt.
     * @pre Call from the serialized control publisher for this slot.
     * @post Ownership of the cabinet has transferred to the engine.
     */
    void publishCabinet(std::unique_ptr<Cabinet> cabinet, Slot slot = Slot::cabinet) noexcept;
    /// Publish a prepared reverb from the serialized asset publisher, allocating a spare history when Live is supported.
    void publishReverb(std::unique_ptr<ConvolutionReverb> reverb, Slot slot = Slot::convolutionReverb);

private:
    /** @brief Circular storage for stereo compensation taps.
     * @tparam Length Capacity in sample frames, or zero for a runtime-sized history.
     */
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

    /// Internal render route with slot membership and parallel compensation state.
    struct Route
    {
        RackOrder order = defaultRackOrder;
        ParallelSection split;
        SlotMask tailMembers = 0;
        SlotMask latencyMembers = 0;
        std::array<unsigned, slotCount> tailRemovals {};
        std::array<unsigned, 3 * bankCount> latencyRemovals {};
        SlotMask installed = allSlots;
        PathGraph graph {};
        // A skipped EQ removal invalidates a handoff without making ordinary EQ edits reset the whole route.
        std::array<unsigned, bankCount> eqRemovals {};
        /// Compare the fields that require a routing fade. Installed membership also describes the serial tail boundary.
        bool operator==(const Route& other) const noexcept;
    };

    /// Eligible stage range in the outgoing serial path or in one branch.
    struct SpilloverRange
    {
        std::size_t begin = 0, end = 0;
    };

    /// Detached common slots, the retained slots that need separate voices, and the optional shared output boundary.
    struct SpilloverHandoff
    {
        SlotMask removed, forked;
        std::size_t outgoingEnd = slotCount, incomingStart = slotCount;
        SlotMask equalizers {};
    };

    /// Reverse dependency order for discontinued time effects. Return steps preserve the
    /// exact outgoing stereo gain and alignment. A shared effect receives one sum per sample.
    struct TailRoute
    {
        static constexpr unsigned output = PathGraph::maxProcessors + PathGraph::maxPaths;
        /// One retired processor or mixer return and the downstream step that consumes its stereo output.
        struct Step
        {
            Slot slot = Slot::count;
            unsigned destination = output, port = 0;
            Stereo gain { 1, 1 }, input {};
            std::size_t delay = 0;
        };
        std::array<Step, output> steps {};
        unsigned count = 0;
    };
    /// Audio-thread state for detached serial or parallel time effects using the outgoing rack's prepared instances.
    /// Age, remaining duration and fade-out length are measured in samples.
    struct RetiringTail
    {
        static constexpr std::size_t branchCount = 2;
        static constexpr std::size_t outputPath = branchCount;
        static constexpr std::size_t pathCount = branchCount + 1;
        static constexpr std::size_t groupCapacity = 2;

        /// A serial section with independent compensation taps before, between, and after its stages.
        struct Path
        {
            static constexpr std::size_t capacity = groupCapacity * 2;
            std::array<Slot, capacity> order {};
            std::array<Smoother, capacity> outgoingSends {};
            std::array<std::size_t, capacity + 1> delays {};
            Stereo gain { 1.0f, 1.0f };
            std::size_t count = 0, totalDelay = 0;
        };
        std::array<Path, pathCount> paths;
        TailRoute graph;
        SlotMask members, forked, equalizers;
        std::size_t sharedInput = slotCount;
        std::size_t age = 0, remaining = 0, fadeOutFrames = 0, releaseRemaining = 0;
        float outputGain = 1.0f;
    };

    template<class Resource, std::size_t Latency>
    /// Prepared active and incoming DSP assets plus their transition and alignment state.
    struct AssetVoice
    {
        void reset(std::unique_ptr<Resource> initial) noexcept;
        template<class Configure> bool begin(Configure configure) noexcept;
        template<class Render> Stereo process(Render render, std::size_t latencySamples = Latency) noexcept;

        Alignment<Latency> dry;
        RealtimeSlot<Resource> resource;
        unsigned fade = 0;
    };

    /// One IR with separate active and reserved histories. The processing thread can exchange the two owners.
    struct ConvolutionAsset
    {
        std::unique_ptr<ConvolutionReverb> active, spare;
    };

    /// Published IR and at most one previous IR draining its wet history. Counters are in samples.
    struct ConvolutionVoice
    {
        RealtimeSlot<ConvolutionAsset> resource;
        std::size_t remaining = 0, fadeOutFrames = 0, releaseRemaining = 0;
    };

    /// Install the requested rack, refresh delay compensation, and clear tails whose removal revisions changed.
    void applyRoute(const Route& route) noexcept;
    /// Clear alignment history so the new route begins with a consistent reference.
    void resetRoutingAlignment() noexcept;
    /// Update the cabinet gain targets from paired model and override state.
    void updateCabinetBypass(bool immediate = false) noexcept;
    /// Clear the selected slot's retained tail after removing it from the route.
    void resetTail(Slot slot) noexcept;
    /// Build the audio-thread list of warmed and latency-bearing slots without allocating.
    void rebuildRenderOrder() noexcept;
    /// Render the current frame for the range [begin, end) in the full route order.
    Stereo processRange(Stereo signal, std::size_t begin, std::size_t end, bool stereoOutput) noexcept;
    /// Render the active route, adding a compatible detached return at the specified common effect.
    Stereo processRoute(Stereo signal, bool stereoOutput, std::size_t sharedInput, Stereo returnSignal) noexcept;
    /// Advance the fade that separates outgoing and incoming routing snapshots.
    float transitionGain(const Route& requested, unsigned recallRevision,
                         const std::array<Values, bankCount>& incoming, double bpm) noexcept;
    /// Dispatch one rack slot and apply its bypass, tail, and alignment rules to the frame.
    Stereo processEffect(Slot slot, Stereo input, bool stereoOutput) noexcept;
    /// Map both banks' portable values to effect controls, using tempo in beats per minute for synchronized effects.
    void setTargets(const std::array<Values, bankCount>& values, double bpm, bool hostBypass, bool immediate,
                    SlotMask heldTails) noexcept;
    /// Dispatch a detached delay or reverb with its existing smoothed input send.
    Stereo processSpilloverEffect(Slot slot, Stereo input) noexcept;
    /// Prepare the idle histories and stagger each bank's FFT phases before publishing on the control side.
    static std::unique_ptr<ConvolutionAsset> makeConvolutionAsset(std::unique_ptr<ConvolutionReverb> active,
                                                                 std::size_t bank, bool reserve);
    /// Pick up and configure a prepared IR at the block boundary.
    void updateConvolution(Slot slot, const Values& values, bool immediate) noexcept;
    /// Promote the prepared IR and keep an audible predecessor for an input-free drain.
    void adoptConvolution(Slot slot, ConvolutionVoice& voice) noexcept;
    /// Apply the current response and mix in the old processor's wet-only drain.
    Stereo renderConvolution(Slot slot, Stereo input) noexcept;
    /// Advance the previous IR with silence and add its release envelope to its owning route.
    void mixPreviousConvolution(ConvolutionVoice& voice, Stereo& output) noexcept;
    /// Render Stonefield's outgoing history through the original route and controls.
    Stereo renderForkedConvolution(Slot slot, Stereo input, float send) noexcept;
    /// Discard a detached Stonefield history and any previous IR that followed it.
    void clearForkedConvolution(Slot slot) noexcept;
    /// Compute a stage's audio delay in samples, including fixed bypass and prepared model conversion delay.
    std::size_t rackStageLatency(Slot slot, SlotMask latencyMembers) const noexcept;
    /// Identify the outgoing branch ranges and the common output section in render order.
    std::array<SpilloverRange, RetiringTail::pathCount> spilloverRanges() const noexcept;
    /// Plan the detached and shared portions of a compatible serial or post-join path.
    SpilloverHandoff commonSpilloverHandoff(const Route& requested, SpilloverRange outgoing, SlotMask candidates,
                                           SlotMask equalizers) const noexcept;
    /// Check recalls and block-boundary EQ controls and preserve outgoing time-effect settings until handoff.
    void updateSpillover(const Route& requested, unsigned recallRevision, SlotMask removals, SlotMask equalizers,
                         const std::array<Values, bankCount>& settings, bool stereoOutput) noexcept;
    /// Transfer the eligible suffix and its remaining output latency at the zero-wet frame of the route transition.
    void startSpillover(const std::array<Values, bankCount>& incoming, double bpm) noexcept;
    /// Drain the outgoing suffix from a silent input through its aligned output return and bounded fades.
    Stereo processSpillover() noexcept;
    /// Move the old processor into the reserve and initialize the incoming voice from the new controls.
    void forkSpilloverStage(Slot slot, Smoother& outgoingSend, const Values& incoming, double bpm) noexcept;
    /// Advance one detached section with its original fixed delays between stages.
    Stereo renderSpilloverPath(std::size_t pathIndex, Stereo signal) noexcept;
    /// Invalidate detached histories before a future rack can reuse the same instances.
    void clearSpillover() noexcept;
    /// Render a block against the requested immutable route, updating meters and optional capture taps.
    void renderRack(float* left, float* right, std::size_t frames, const Values& primary, const Values& duplicates,
                    const Route& requested, double bpm, bool hostBypass, RigInputTap tap = {},
                    bool meterStereoInput = true, ExternalGateKey key = {}, unsigned recallRevision = 0,
                    SlotMask spilloverRemovals = {}, SlotMask spilloverEq = {}) noexcept;

    Alignment<0> dryAlignment;
    // Each serial section has a stereo delay per stage boundary, sized off the callback.
    std::array<std::array<std::array<DelayLine, 2>, RetiringTail::Path::capacity + 1>, RetiringTail::pathCount> spilloverAlignment;
    Alignment<0> gateKeyHistory, splitKeyHistory, externalKeyHistory;
    Stereo currentSplitKey {}, currentExternalKey {};
    bool externalKeyAvailable = false;
    std::array<Alignment<0>, bankCount> studioLookahead;
    Stereo currentGateKey {};
    /// Compensation ages in samples for the upstream and split detector references of a gate.
    struct GateKeyPosition
    {
        std::size_t upstream = 0, fromSplit = 0;
        bool afterSplit = false;
        unsigned group = PathGraph::maxGroups;
    };
    std::array<GateKeyPosition, bankCount> studioKey {}, keyedKey {};
    /// Read the aligned key frames at the supplied route position and report optional key availability.
    GateKeys gateKeys(const GateKeyPosition& position) const noexcept;
    std::array<Alignment<0>, 3> splitAlignment;
    std::array<std::size_t, 3> splitDelay {};
    // Each incoming path records the amp slots upstream of the cabinet.
    std::array<std::array<unsigned, 2>, bankCount> cabinetSources {};
    /// Sample positions relative to the rig input. A bypassed strip still pays the merge delay.
    struct GraphTiming
    {
        std::array<std::size_t, PathGraph::maxGroups> start {}, end {};
        std::array<std::size_t, PathGraph::maxPaths> arrival {};
        std::array<unsigned, PathGraph::maxPaths> parent {};
        std::array<unsigned, PathGraph::maxGroups> count {};
        std::array<GateKeyPosition, bankCount> studio {}, keyed {};
        // Each bit identifies a combination of upstream amp slots on one possible route.
        std::array<unsigned, bankCount> sources {};
        std::size_t total = 0;
    };
    /// Stereo sample delays with constant-time invalidation during a structural fade.
    struct PathDelay
    {
        std::array<DelayLine, 2> channels;
        void prepare(std::size_t frames);
        void reset() noexcept;
        Stereo tick(Stereo input, std::size_t samples) noexcept;
    };
    /// Own the circuit, imported capture, cabinet and aligned dry taps for one rig.
    struct RigVoice
    {
        CircuitAmplifier amp;
        AssetVoice<Cabinet, Convolver::partitionSize> cabinet;
        Smoother cabinetGuard, ampPower, cabPower;
        AssetVoice<NamModel, OversampledWaveshaper::latency + NamRateConverter::maximumLatency> model;
        std::size_t conversionLatency = 0;
        bool configureModelImmediately = false;
    };
    /// Access prepared assets by rig ID. Additional voices have no associated pedal bank.
    RigVoice& rigVoice(std::size_t bank) noexcept;
    /// Refresh a path voice and begin any worker-published IR or capture on a block boundary.
    void configureExtra(const PathGraph::Strip& strip, bool immediate) noexcept;
    /// Run one path's circuit or NAM capture with the same delay on its bypass tap.
    Stereo renderExtraAmp(unsigned rig, Stereo input) noexcept;
    /// Apply the matching convolution after any inserted processors or post-amp loop.
    Stereo renderExtraCabinet(unsigned rig, Stereo signal, bool stereo) noexcept;
    /// Prepared storage for one graph. The rendering thread owns the histories and smoothers.
    struct GraphState
    {
        /// One return, split-input bypass, aligned recorder tap and smoothed mixer strip.
        struct Lane
        {
            PathDelay align, bypass, tap, retired;
            Stereo lastGain {};
            Smoother send, gain, pan, dry, auxiliary;
            Stereo peaks {}, captured {}, source {};
        };
        /// Splitter source and sum live until the matching merge instruction.
        struct Junction
        {
            std::array<ButterworthFilter<PassBand::low>, 2> low;
            std::array<ButterworthFilter<PassBand::high>, 2> high;
            PathDelay tap;
            Alignment<0> key;
            Smoother trim, mix;
            Stereo input {}, sum {}, captured {};
            unsigned lane = 0, count = 0;
        };
        GraphTiming timing;
        Stereo auxiliary {};
        std::array<Lane, PathGraph::maxPaths> lanes;
        std::array<Junction, PathGraph::maxGroups> junctions;
        std::array<RigVoice, rigBankCount - bankCount> extra;
    };
    std::unique_ptr<GraphState> paths;
    std::array<std::array<std::atomic<float>, 2>, PathGraph::maxPaths> pathMeters {};
    /// Prepare all history storage and extra circuit voices outside the audio callback.
    void preparePaths(std::size_t maximumLatency);
    /// Propagate reported delays, gate key origins and active amp sources through the ordered ports.
    GraphTiming graphTiming(const PathGraph& graph, SlotMask latent) const noexcept;
    /// Update continuous mixer targets or initialize them at the silent point of a structural edit.
    void configurePaths(const PathGraph& graph, bool immediate) noexcept;
    /// Render each installed slot once, with independent per-port alignment and stereo summation.
    Stereo processPaths(Stereo input, bool stereo, float blendPosition) noexcept;
    /// Independent DSP histories for one primary or duplicate set of effect slots.
    struct ProcessingBank : RigVoice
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
        SelectableDrive<BritishDistortion, Param::britishOversampling> britishDistortion;
        HardClipDistortion hardClipDistortion;
        SelectableDrive<ModernDistortion, Param::modernOversampling> modernDistortion;
        SelectableDrive<MetalDistortion, Param::metalOversampling> metalDistortion;
        SelectableDrive<SiliconFuzz, Param::siliconFuzzOversampling> siliconFuzz;
        SelectableDrive<GermaniumFuzz, Param::germaniumFuzzOversampling> germaniumFuzz;
        SelectableDrive<OctaveFuzz, Param::octaveFuzzOversampling> octaveFuzz;
        TubeSaturation tubeSaturation;
        TapeSaturation tapeSaturation;
        CleanCrunchDrive cleanCrunch;
        RedvaleDrive redvaleDriveOne { RedvaleDrive::Voice::one };
        RedvaleDrive redvaleDriveTwo { RedvaleDrive::Voice::two };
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
        RedvaleChorus redvaleChorus;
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
        TimeEffects timeEffects;
        ConvolutionVoice convolution;
    };
    std::array<ProcessingBank, bankCount> banks;
    // Prepared only for Live recall and automation reamp. The callback exchanges voices without copying delay memory.
    std::unique_ptr<std::array<TimeEffects, bankCount>> retainedSpillover;
    static constexpr unsigned assetFadeLength = 512;

    std::array<Smoother, slotCount> enabled {};
    // Once audible, an effect stays warm so its history survives ordinary bypass.
    std::array<bool, slotCount> started {};
    Smoother inputGain, outputGain, wet, protection, branchBlend;
    BranchMixer branchMixer;
    AbyRouter abyRouter;
    Route activeRoute;
    RackOrder renderSlots {};
    // Translate full route boundaries, including split points and shared tail inputs, to renderSlots offsets.
    std::array<std::size_t, slotCount + 1> renderOffsets {};
    RetiringTail retiringTail;
    SlotMask pendingSpillover;
    TailRoute pendingReturns;
    /// Select removed terminal delays and reverbs without rerunning upstream pedal or amp state.
    SlotMask collectPathTails(const Route& requested, SlotMask removals) noexcept;
    /// Drain the previous graph into its own stereo sum using the retired mixer weights.
    Stereo renderPathTails() noexcept;
    // A control mismatch on any block before the handoff disqualifies that EQ for the rest of the recall.
    SlotMask recallSpilloverEq;
    std::array<std::array<float, 4>, bankCount> lastSpilloverEq {};
    SpilloverHandoff pendingTailHandoff;
    std::array<Stereo, 2> pendingSpilloverBranchGains {};
    float pendingSpilloverGain = 1.0f;
    unsigned seenTailRecall = 0, appliedTailRecall = 0;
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
    /// Independently published detector fields. A reader may see values from neighboring callback updates.
    struct AtomicGateReadings
    {
        std::atomic<float> detector { -180.0f }, opening { -90.0f }, closing { -90.0f }, floor { -180.0f };
        std::atomic<bool> open { false }, keyAvailable { true };
        std::atomic<unsigned> source { 0 };
        /// Publish the latest gate telemetry as independent atomic values for the UI.
        void publish(const GateReadings& reading) noexcept;
    };
    std::array<AtomicGateReadings, slotCount - stereoBalanceSlotCount> noiseReadings {};
    std::atomic<unsigned> keptCabinets { 0 }, autoBypassedCabinets { 0 };
    bool initial = true;
    bool prepared = false;
};
} // namespace cyfrin
