#pragma once

#include "core/audio/Engine.h"
#include "features/presets/PresetMetadata.h"
#include "features/presets/LiveScenes.h"
#include "features/presets/LivePresetPreload.h"
#include "features/presets/RecentPresets.h"
#include "core/audio/Tempo.h"
#include "features/analyzer/SignalCapture.h"
#include "features/analyzer/ToneComparisonPlayback.h"
#include "features/amplifiers/AmpModel.h"
#include "core/graph/SignalRouting.h"
#include "core/graph/RoutingTemplates.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <mutex>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace cyfrin
{
class Recorder;
class ProjectPlayback;
class AudioFilePlayer;
class PracticeSession;
class PerformanceLooper;
class MidiSwitches;
class MidiPresetPrograms;
struct ReampRig;
struct ToneRigCandidate;

/**
 * @brief Adapts the portable rig to JUCE audio, automation, and host state.
 *
 * Each callback snapshots parameters and pulls the published route. The
 * control side parses presets, prepares external assets, and sends host
 * notifications. Standalone instances also own the recorder and practice transports.
 */
class Processor final : public juce::AudioProcessor, private juce::AsyncUpdater, private juce::Timer
{
public:
    /// Create the host-facing parameters and initial rig. Standalone instances can supply a local preset history.
    explicit Processor(std::optional<RecentPresets> recentPresets = {});
    /// Stop control callbacks and wait for outstanding asset preparation before member destruction.
    ~Processor() override;

    /**
     * @brief Prepare the rig and host scratch storage for the new device or host format.
     * @param sampleRate Processing sample rate in Hz.
     * @note JUCE supplies the expected block size as the second argument.
     */
    void prepareToPlay(double sampleRate, int) override;
    /// Detach playback and clear state tied to the previous processing format.
    void releaseResources() override;
    /// Check the requested main input, output, and optional gate-key bus arrangement.
    bool isBusesLayoutSupported(const BusesLayout& layout) const override;
    /**
     * @brief Render one host block in place using the current routing and parameter snapshots.
     * @param buffer JUCE-owned sample buffers for the current bus layout.
     * @param midi Incoming block-local MIDI events, consumed by the processor.
     * @pre The host has prepared this processor at its active sample rate.
     */
    void processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) override;
    /// Render the latency-aligned bypass path while advancing the shared processing and transport state.
    void processBlockBypassed(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) override;

    const juce::String getName() const override { return "Cyfrin Tone"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    bool hasEditor() const override { return true; }
    /// Construct a Studio editor whose lifetime is managed by the host wrapper.
    juce::AudioProcessorEditor* createEditor() override;
    double getTailLengthSeconds() const override { return Engine::tailSeconds; }
    /// Return the host-visible rig bypass parameter owned by this processor.
    juce::AudioProcessorParameter* getBypassParameter() const override;
    /// Set global rig bypass through the host parameter notification path.
    void setRigBypassed(bool bypassed);
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}
    /// Serialize the rig to a versioned JUCE binary XML payload in the destination block.
    void getStateInformation(juce::MemoryBlock& destination) override;
    /// Restore a versioned state chunk and queue external asset preparation. The data remains owned by the caller during this call.
    void setStateInformation(const void* data, int bytes) override;

    Recorder* standaloneRecorder() noexcept { return recorder.get(); }
    /// Return the standalone arrangement playback service, or nullptr in plug-in hosts.
    ProjectPlayback* standaloneProjectPlayback() noexcept { return projectPlayback.get(); }
    AudioFilePlayer* standalonePlayback() noexcept { return takePlayback.get(); }
    /// Return the standalone audition transport feeding a recorded DI into the editable Studio rig.
    AudioFilePlayer* standaloneDIPlayback() noexcept { return diPlayback.get(); }
    PracticeSession* standalonePractice() noexcept { return practice.get(); }
    PerformanceLooper* standaloneLooper() noexcept { return looper.get(); }
    MidiSwitches* standaloneMidiSwitches() noexcept { return midiSwitches.get(); }
    MidiPresetPrograms* standaloneMidiPresets() noexcept { return midiPresets.get(); }
    /// Snapshot the parameters, routing, and external asset references for an independent offline engine.
    ReampRig snapshotReampRig(bool includeInactiveAssets = false) const;
    /// Decode a saved rig for offline rendering without recalling it into Studio.
    /// @param state Versioned snapshot with portable asset references already resolved.
    /// @param replayAutomation Preserve dormant assets that recorded routing can activate later.
    /// @return An independent offline rig, or an empty result if the state is incompatible.
    std::optional<ReampRig> decodeReampRig(const juce::MemoryBlock& state, bool replayAutomation = false);
    /// Check whether the current rack still has queued assets that can change captured sound or latency.
    bool rigAssetsPreparing() const;
    /// Apply suggested controls only if the measured snapshot still matches the rig. Return false when the comparison is stale.
    bool applyToneCalibration(const ReampRig& measured, const Values& suggested);
    /// Apply the ranked amp or cabinet choices only to the rig that was measured.
    bool applyRankedToneRig(const ReampRig& measured, const ToneRigCandidate& candidate);
    ToneComparisonPlayback& toneComparison() noexcept { return comparisonPlayback; }
    /// Read the primary parameter bank in engineering units.
    Values values() const noexcept;
    /// Apply primary bank values through the host parameter notifications.
    void setValues(const Values& settings);
    /// Return the latest linear-amplitude meter readings, using the monitor mix when it is active.
    MeterReading meters() const noexcept;
    SignalCapture& signalCapture() noexcept { return signals; }
    float dynamicsMeterDb(Slot slot) const noexcept { return engine.dynamicsMeterDb(slot); }
    GateReadings gateReadings(Slot slot) const noexcept { return engine.gateReadings(slot); }
    const std::atomic<float>& autoWahPosition(Slot slot) const noexcept { return engine.autoWahPosition(slot); }
    const std::atomic<float>& envelopeFilterCutoff(Slot slot) const noexcept { return engine.envelopeFilterCutoff(slot); }
    /// Publish a validated message-thread routing edit and notify the host.
    bool editGraph(const RackChain& expected, const PathGraph& edited);
    /// Load a registered starting rig using normal parameter and asset selection.
    void applyRoutingTemplate(RoutingTemplate choice);
    Stereo pathPeaks(unsigned id) const noexcept { return engine.pathPeaks(id); }
    SignalRouting::State routingState() const { return routing.state(); }
    /// Move an installed slot relative to another slot in the rack.
    void moveEffect(Slot source, Slot target);
    /// Move the slot into the requested routing section while maintaining the route constraints.
    void moveEffectToSection(Slot slot, ChainSection section);
    /// Create the parallel section with a boundary at the selected slot.
    void splitRoutingBefore(Slot slot);
    /// Collapse the parallel section into the serial rack.
    void joinRouting();
    /// Insert an available slot at the requested anchor and side. The sentinel anchor delegates placement to routing.
    bool insertEffect(Slot effect, Slot anchor = Slot::count,
                      SignalRouting::Placement placement = SignalRouting::Placement::after);
    /// Exchange the installed slot for another effect without losing its position in the route.
    bool replaceEffect(Slot source, Slot target);
    /// Add the second instance and copy the source controls when a duplicate is available.
    bool duplicateEffect(Slot source);
    /// Copy a primary instance into its installed second slot, preparing independent asset histories.
    void copySlotSettings(Slot source);
    /// Remove the installed slot from the route and publish the updated membership.
    void removeEffect(Slot effect);
    /// Set the slot's bypass parameter through the host.
    void setEffectEnabled(Slot effect, bool enabled);
    /// Invoke the slot's footswitch action, including momentary hold devices.
    void triggerEffectFootswitch(Slot slot);
    Freeze::State freezeState(Slot slot) const noexcept { return engine.freezeState(slot); }
    bool effectEnabled(Slot effect) const noexcept;
    /// Read the current set of stored scene snapshots.
    LiveScenes liveScenes() const;
    /// Capture the current rig's scene controls for the selected scene index.
    bool storeLiveScene(std::size_t index);
    /// Apply a stored scene when the installed slot set is compatible.
    bool recallLiveScene(std::size_t index);
    /// Remove the scene at the given index.
    void clearLiveScene(std::size_t index);
    /// Check whether the saved scene can be applied to the supplied slot membership.
    bool matchesLiveScene(const LiveScene& scene, SlotMask installed) const noexcept;
    AmpModel ampModel(Slot slot) const noexcept;
    /// Change the circuit model selected in the specified amp slot.
    void selectAmpModel(Slot slot, AmpModel model);
    /// Serialize the slot's editable controls as a portable effect preset.
    std::string exportEffectPreset(Slot effect) const;
    /// Validate the effect identity and apply supported controls from a portable preset.
    bool importEffectPreset(Slot effect, std::string_view text);
    /// Resolve a slot and portable parameter to the stable host parameter identifier.
    static juce::String parameterId(Slot slot, Param parameter);
    /// Publish the previous rack edit if undo history is available.
    void undoRouting();
    /// Publish the next rack edit if redo history is available.
    void redoRouting();
    /// Set the fallback tempo in beats per minute for processing without a valid host tempo.
    void setLocalTempo(double bpm) noexcept;
    /// Estimate fallback tempo from consecutive tap timestamps in milliseconds.
    void tapLocalTempo(double milliseconds) noexcept;
    /// Return the current effective tempo in beats per minute.
    double displayTempo() const noexcept;
    float displaySampleRate() const noexcept { return displayedRate.load(std::memory_order_relaxed); }
    int displayLatency() const noexcept { return displayedLatency.load(std::memory_order_relaxed); }
    /// Publish standalone hardware loopback delay in device samples, excluding rig DSP. Zero invalidates it.
    void setMeasuredLoopbackFrames(int frames, int sampleRate) noexcept;
    /// Read the last hardware loopback measurement for the active project rate, or zero when unavailable.
    int measuredLoopbackFrames(int sampleRate) const noexcept;
    /// Requested and active convolution modes with a preparation error when available.
    struct CabinetModeStatus
    {
        CabinetConvolution selected, active;
        juce::String error;
    };
    /// Return the current convolution selection and the result of the latest preparation.
    CabinetModeStatus cabinetModeStatus() const;
    /// Queue preparation for the requested convolution mode. The active mode changes when the replacement is ready.
    void selectCabinetConvolution(CabinetConvolution mode);
    bool keepsCabinetWithCapture(Slot slot) const noexcept;
    /// Override automatic cabinet bypass for the paired neural model and cabinet.
    void setKeepCabinetWithCapture(Slot slot, bool keep);
    bool cabinetAutoBypassed(Slot slot) const noexcept { return engine.cabinetAutoBypassed(slot); }
    /// Control-side snapshot of file or model preparation for one rack slot.
    struct AssetStatus
    {
        juce::String message;
        bool custom = false;
        CabinetModel cabinet = CabinetModel::foundry;
        CabinetMicrophone microphone = CabinetMicrophone::factory;
        std::optional<CabinetMicrophone> blendMicrophone;
        bool loading = false;
        NamCalibration calibration;
        NamA2Size a2Size = NamA2Size::standard;
        bool canSelectA2Size = false;
        CabinetMicAdjustment primaryAdjustment {}, secondaryAdjustment {};
    };
    /// Queue an external asset load for the selected effect slot.
    void requestAsset(Slot slot, juce::File chosen);
    /// Queue size selection for the loaded A2 capture in one amp slot. Keep the current voice until preparation succeeds.
    void selectA2Size(Slot slot, NamA2Size size);
    /// Queue a factory cabinet change and optionally restore its factory microphone.
    void selectCabinetModel(Slot slot, CabinetModel model, bool resetMicrophone = false);
    /// Select the primary microphone and prepare the updated response.
    void selectCabinetMicrophone(Slot slot, CabinetMicrophone microphone);
    /// Select or remove the optional secondary microphone.
    void selectCabinetBlendMicrophone(Slot slot, std::optional<CabinetMicrophone> microphone);
    /// Queue precise offsets while the expected cabinet and microphone are still selected.
    void selectCabinetMicAdjustment(Slot slot, CabinetMic target, CabinetModel model, CabinetMicrophone microphone,
                                    CabinetMicAdjustment adjustment);
    /// Read a copy of the requested slot's asset state for the UI.
    AssetStatus assetStatus(Slot slot) const;
    juce::String presetName() const;
    /// Update the displayed rig name and notify the host of the state change.
    void setPresetName(juce::String name);
    std::optional<PresetReference> activePresetReference() const;
    /// Recall the factory preset at the supplied catalog index.
    bool selectFactoryPreset(std::size_t index);
    /// Parse and apply a versioned binary rig payload.
    bool importState(const void* data, int bytes);
    /// Read and apply a saved rig file on the control side.
    bool importPresetFile(const juce::File& file);
    /// Check a saved rig with the state parser without applying it.
    bool validatePresetFile(const juce::File& file);
    const RecentPresets* recentPresets() const noexcept { return presetHistory ? &*presetHistory : nullptr; }
    unsigned recentPresetRevision() const noexcept { return historyRevision.load(std::memory_order_relaxed); }
    /// Validate a saved rig before assigning it to the specified MIDI program.
    bool assignMidiPreset(int program, const juce::File& file);
    /// Resolve and apply the rig associated with a MIDI program.
    bool recallMidiPreset(int program);
    /// Tail handling for preset recalls while the standalone Live workspace is active.
    enum class LiveTailMode { keepMatching, clear };
    LiveTailMode liveTailMode() const noexcept { return liveTails.load(std::memory_order_relaxed); }
    /// Set the standalone preference without changing the playing rig.
    void setLiveTailMode(LiveTailMode mode) noexcept { liveTails.store(mode, std::memory_order_relaxed); }
    /// Prepare the next Live preset's assets in the background. Pass no preset when leaving Live.
    void preloadLivePreset(std::optional<PresetReference> preset);
    /// Report whether a complete prepared batch for this Live preset is still available at the current playback format.
    bool livePresetPreloaded(const PresetReference& preset) const;
    /// Remove the saved assignment for the specified MIDI program.
    void clearMidiPreset(int program);
    int activePresetProgram() const noexcept { return recalledProgram.load(std::memory_order_relaxed); }
    /// Set the standalone monitor mute target independently of the recording taps.
    void setMonitorMuted(bool muted) noexcept;
    bool monitorMuted() const noexcept { return muteMonitor.load(std::memory_order_relaxed); }
    const juce::String& midiPresetError() const noexcept { return failedMidiPreset; }
    juce::AudioProcessorValueTreeState& automation() noexcept { return state; }

private:
    /// Permit the standalone constructor to remove the host-only key bus before device negotiation.
    bool canRemoveBus(bool isInput) const override;
    /// Build the host parameter layout in stable automation order, including duplicate-slot controls.
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameters();
    /// Convert an engineering-unit value to host normalization and notify listeners.
    void setParameterValue(Param id, float value, bool duplicate = false);
    Values duplicateValues() const noexcept;
    void setDuplicateValues(const Values& settings);
    /// Restore the factory route and its default duplicate controls.
    /// Install factory routing with the preset's tail reset and shared EQ selections.
    void resetRouting(const RackChain& chain, SlotMask resetTails, TailRecall recall, SlotMask spilloverEq);
    /// Common callback path for audio, parameter capture, transport, and host bypass.
    void process(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi, bool bypassed);
    /// Dispatch deferred MIDI actions and refresh host latency after a lookahead change.
    void timerCallback() override;
    /// Choose whether the common parser applies a state or only validates it.
    enum class StateUse { apply, validate };
    /// Optional offline output of the preset parser and the scope of its saved asset references.
    struct ReampDecode { ReampRig& rig; bool replayAutomation; };
    /// Validate the serialized state before applying it or returning a preload plan or independent render rig.
    bool readState(const void* data, int bytes, StateUse use, std::optional<PresetReference> source = {},
                   LivePresetPreload::Plan* plan = nullptr, ReampDecode* decode = nullptr);
    /// Read a bounded preset file. Validation can return its asset plan without applying the rig.
    bool readPresetFile(const juce::File& file, StateUse use, LivePresetPreload::Plan* plan = nullptr);
    /// Resolve a factory cabinet or validate a saved asset plan on the preload worker.
    LivePresetPreload::Plan resolveLivePreset(const LivePresetPreload::Request& request);
    /// Shared histories to reset and matching EQ and IR stages eligible to receive a detached return.
    struct LivePresetTailPlan
    {
        SlotMask reset, keepReverbAssets, equalizers;
    };
    /// Match shared tails against the new route, controls, tempo in BPM, and saved reverb sources.
    LivePresetTailPlan planLivePresetTails(const RackChain& incoming, const std::array<Values, bankCount>& targets,
                                          double incomingTempo, SlotMask changingReverbs = {}) const;
    /// Select the outgoing tail policy for a preset recalled from Studio or Live.
    TailRecall presetTailRecall() const noexcept;
    void rememberPreset(const RecentPresets::Entry& entry);
    /// Update the name, metadata, reference, and scene data associated with the current rig.
    void setPresetIdentity(juce::String preset, PresetMetadata metadata, std::optional<PresetReference> source,
                           LiveScenes restoredScenes = {});
    /// Capture scene controls normalized to the supplied installed slot membership.
    LiveScene captureLiveScene(SlotMask installed) const noexcept;
    /// Mutable asset selection and request generation guarded by the control-side asset mutex.
    struct AssetState
    {
        juce::File file;
        juce::String message;
        CabinetVoicing cabinet;
        NamCalibration calibration;
        unsigned request = 0;
        bool active = false;
        bool loading = false;
        NamA2Size a2Size = NamA2Size::standard;
        bool canSelectA2Size = false;
    };
    AssetState& assetFor(Slot slot) noexcept;
    const AssetState& assetFor(Slot slot) const noexcept;
    /// Start an asset request with its voicing and A2 preference under the control-side asset mutex.
    void loadAsset(Slot slot, juce::File file, bool restoring, CabinetVoicing cabinet = {},
                   NamA2Size size = NamA2Size::standard);
    /// Start a new slot request while the caller holds the asset mutex.
    void loadAssetLocked(Slot slot, juce::File file, bool restoring, CabinetVoicing cabinet,
                         NamA2Size size = NamA2Size::standard);
    /// Prepare the chosen asset on the worker and publish only if its request is still current.
    void updateAsset(Slot slot, const juce::File& source, unsigned request, bool restoring, CabinetVoicing cabinet,
                     NamA2Size size, std::shared_ptr<LivePresetPreload::Claim> preloaded);
    /// Record the pending mode under the asset mutex before scheduling preparation.
    void selectCabinetConvolutionLocked(CabinetConvolution mode);
    /// Prepare replacement cabinets and commit them together with compensation state.
    void updateCabinetConvolution(CabinetConvolution mode);
    /// Propagate a published routing edit to saved state and host latency reporting.
    void routingChanged();
    /// Calculate and publish the current runtime latency to the host in samples.
    void reportLatency();
    std::array<bool, bankCount> lastStudioLookahead {};
    void handleAsyncUpdate() override;

    juce::AudioProcessorValueTreeState state;
    std::array<const std::atomic<float>*, parameterCount> rawParameters {};
    std::array<const std::atomic<float>*, parameterCount> duplicateParameters {};
    SignalRouting routing;
    std::atomic<float> localTempo { defaultTempo }, effectiveTempo { defaultTempo };
    std::optional<double> lastTempoTap;
    std::atomic<float> displayedRate { 48000.0f };
    std::atomic<int> displayedLatency { static_cast<int>(Engine::latency) };
    std::atomic<int> hardwareLoopbackFrames { 0 };
    std::array<AtomicChannelMeter, 2> monitorMeters;
    std::atomic<bool> monitorMixActive { false };
    std::atomic<bool> muteMonitor { false };
    juce::SmoothedValue<float> monitorGain { 1.0f };
    juce::AudioBuffer<float> microphoneMonitor;
    std::atomic<bool> midiBypass { false };
    const std::span<const Preset> factoryCatalog = studioPresets();
    const std::optional<RecentPresets> presetHistory;
    std::atomic<unsigned> historyRevision { 0 };
    std::atomic<int> pendingMidiProgram { -1 };
    std::atomic<int> recalledProgram { 0 };
    std::atomic<LiveTailMode> liveTails { LiveTailMode::keepMatching };
    /// Last complete rig control read, owned by the audio callback.
    struct PresetRenderState
    {
        RackPlayback route;
        Values primary, duplicates;
        double bpm;
    };
    std::optional<PresetRenderState> lastPresetRender;
    std::atomic<unsigned> presetRenderRevision { 0 };
    Engine engine;
    std::mutex sceneWriter;
    RealtimeSnapshot<LiveScene> sceneTarget;
    std::atomic<unsigned> sceneRevision { 0 };
    SignalCapture signals;
    ToneComparisonPlayback comparisonPlayback;
    std::unique_ptr<AudioFilePlayer> takePlayback, diPlayback;
    std::unique_ptr<ProjectPlayback> projectPlayback;
    std::unique_ptr<PracticeSession> practice;
    std::unique_ptr<PerformanceLooper> looper;
    std::unique_ptr<MidiSwitches> midiSwitches;
    std::unique_ptr<MidiPresetPrograms> midiPresets;
    juce::String failedMidiPreset;
    // Join the recording writer before destroying the backing track it can cue.
    std::unique_ptr<Recorder> recorder;

    mutable std::mutex assets;
    double rate = 0;
    CabinetModeStatus cabinetMode { CabinetConvolution::standard, CabinetConvolution::standard, {} };
    std::array<std::array<AssetState, rigBankCount>, 3> slotAssets;
    juce::String name { "Vesper Lead" };
    PresetMetadata presetMetadata;
    LiveScenes scenes;
    std::optional<PresetReference> presetSource;
    juce::ThreadPool assetWorker { 1 };
    std::unique_ptr<LivePresetPreload> livePreload;
};
} // namespace cyfrin
