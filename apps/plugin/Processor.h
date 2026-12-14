#pragma once

#include "core/audio/Engine.h"
#include "features/presets/PresetMetadata.h"
#include "features/presets/LiveScenes.h"
#include "features/presets/RecentPresets.h"
#include "core/audio/Tempo.h"
#include "features/analyzer/SignalCapture.h"
#include "features/analyzer/ToneComparisonPlayback.h"
#include "features/amplifiers/AmpModel.h"
#include "core/graph/SignalRouting.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <mutex>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace cyfrin
{
class Recorder;
class AudioFilePlayer;
class PracticeSession;
class PerformanceLooper;
class MidiSwitches;
class MidiPresetPrograms;
struct ReampRig;
struct ToneRigCandidate;

class Processor final : public juce::AudioProcessor, private juce::AsyncUpdater, private juce::Timer
{
public:
    explicit Processor(std::optional<RecentPresets> recentPresets = {});
    ~Processor() override;

    void prepareToPlay(double sampleRate, int) override;
    void releaseResources() override;
    bool isBusesLayoutSupported(const BusesLayout& layout) const override;
    void processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) override;
    void processBlockBypassed(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) override;

    const juce::String getName() const override { return "Cyfrin Tone"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;
    double getTailLengthSeconds() const override { return Engine::tailSeconds; }
    juce::AudioProcessorParameter* getBypassParameter() const override;
    void setRigBypassed(bool bypassed);
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock& destination) override;
    void setStateInformation(const void* data, int bytes) override;

    Recorder* standaloneRecorder() noexcept { return recorder.get(); }
    AudioFilePlayer* standalonePlayback() noexcept { return takePlayback.get(); }
    PracticeSession* standalonePractice() noexcept { return practice.get(); }
    PerformanceLooper* standaloneLooper() noexcept { return looper.get(); }
    MidiSwitches* standaloneMidiSwitches() noexcept { return midiSwitches.get(); }
    MidiPresetPrograms* standaloneMidiPresets() noexcept { return midiPresets.get(); }
    ReampRig snapshotReampRig(bool includeInactiveAssets = false) const;
    bool applyToneCalibration(const ReampRig& measured, const Values& suggested);
    bool applyRankedToneRig(const ReampRig& measured, const ToneRigCandidate& candidate);
    ToneComparisonPlayback& toneComparison() noexcept { return comparisonPlayback; }
    Values values() const noexcept;
    void setValues(const Values& settings);
    MeterReading meters() const noexcept;
    SignalCapture& signalCapture() noexcept { return signals; }
    float dynamicsMeterDb(Slot slot) const noexcept { return engine.dynamicsMeterDb(slot); }
    GateReadings gateReadings(Slot slot) const noexcept { return engine.gateReadings(slot); }
    const std::atomic<float>& autoWahPosition(Slot slot) const noexcept { return engine.autoWahPosition(slot); }
    const std::atomic<float>& envelopeFilterCutoff(Slot slot) const noexcept { return engine.envelopeFilterCutoff(slot); }
    SignalRouting::State routingState() const { return routing.state(); }
    void moveEffect(Slot source, Slot target);
    void moveEffectToSection(Slot slot, ChainSection section);
    void splitRoutingBefore(Slot slot);
    void joinRouting();
    bool insertEffect(Slot effect, Slot anchor = Slot::count,
                      SignalRouting::Placement placement = SignalRouting::Placement::after);
    bool replaceEffect(Slot source, Slot target);
    bool duplicateEffect(Slot source);
    void removeEffect(Slot effect);
    void setEffectEnabled(Slot effect, bool enabled);
    void triggerEffectFootswitch(Slot slot);
    Freeze::State freezeState(Slot slot) const noexcept { return engine.freezeState(slot); }
    bool effectEnabled(Slot effect) const noexcept;
    LiveScenes liveScenes() const;
    bool storeLiveScene(std::size_t index);
    bool recallLiveScene(std::size_t index);
    void clearLiveScene(std::size_t index);
    bool matchesLiveScene(const LiveScene& scene, SlotMask installed) const noexcept;
    AmpModel ampModel(Slot slot) const noexcept;
    void selectAmpModel(Slot slot, AmpModel model);
    std::string exportEffectPreset(Slot effect) const;
    bool importEffectPreset(Slot effect, std::string_view text);
    static juce::String parameterId(Slot slot, Param parameter);
    void undoRouting();
    void redoRouting();
    void setLocalTempo(double bpm) noexcept;
    void tapLocalTempo(double milliseconds) noexcept;
    double displayTempo() const noexcept;
    float displaySampleRate() const noexcept { return displayedRate.load(std::memory_order_relaxed); }
    int displayLatency() const noexcept { return displayedLatency.load(std::memory_order_relaxed); }
    struct CabinetModeStatus
    {
        CabinetConvolution selected, active;
        juce::String error;
    };
    CabinetModeStatus cabinetModeStatus() const;
    void selectCabinetConvolution(CabinetConvolution mode);
    bool keepsCabinetWithCapture(Slot slot) const noexcept;
    void setKeepCabinetWithCapture(Slot slot, bool keep);
    bool cabinetAutoBypassed(Slot slot) const noexcept { return engine.cabinetAutoBypassed(slot); }
    struct AssetStatus
    {
        juce::String message;
        bool custom = false;
        CabinetModel cabinet = CabinetModel::foundry;
        CabinetMicrophone microphone = CabinetMicrophone::factory;
        std::optional<CabinetMicrophone> blendMicrophone;
        bool loading = false;
        NamCalibration calibration;
    };
    void requestAsset(Slot slot, juce::File chosen);
    void selectCabinetModel(Slot slot, CabinetModel model, bool resetMicrophone = false);
    void selectCabinetMicrophone(Slot slot, CabinetMicrophone microphone);
    void selectCabinetBlendMicrophone(Slot slot, std::optional<CabinetMicrophone> microphone);
    AssetStatus assetStatus(Slot slot) const;
    juce::String presetName() const;
    void setPresetName(juce::String name);
    std::optional<PresetReference> activePresetReference() const;
    bool selectFactoryPreset(std::size_t index);
    bool importState(const void* data, int bytes);
    bool importPresetFile(const juce::File& file);
    bool validatePresetFile(const juce::File& file);
    const RecentPresets* recentPresets() const noexcept { return presetHistory ? &*presetHistory : nullptr; }
    unsigned recentPresetRevision() const noexcept { return historyRevision.load(std::memory_order_relaxed); }
    bool assignMidiPreset(int program, const juce::File& file);
    bool recallMidiPreset(int program);
    void clearMidiPreset(int program);
    int activePresetProgram() const noexcept { return recalledProgram.load(std::memory_order_relaxed); }
    void setMonitorMuted(bool muted) noexcept;
    bool monitorMuted() const noexcept { return muteMonitor.load(std::memory_order_relaxed); }
    const juce::String& midiPresetError() const noexcept { return failedMidiPreset; }
    juce::AudioProcessorValueTreeState& automation() noexcept { return state; }

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameters();
    void setParameterValue(Param id, float value, bool duplicate = false);
    Values duplicateValues() const noexcept;
    void setDuplicateValues(const Values& settings);
    void resetRouting(const RackChain& chain);
    void process(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi, bool bypassed);
    void timerCallback() override;
    enum class StateUse { apply, validate };
    bool readState(const void* data, int bytes, StateUse use, std::optional<PresetReference> source = {});
    bool readPresetFile(const juce::File& file, StateUse use);
    void rememberPreset(const RecentPresets::Entry& entry);
    void setPresetIdentity(juce::String preset, PresetMetadata metadata, std::optional<PresetReference> source,
                           LiveScenes restoredScenes = {});
    LiveScene captureLiveScene(SlotMask installed) const noexcept;
    struct AssetState
    {
        juce::File file;
        juce::String message;
        CabinetVoicing cabinet;
        NamCalibration calibration;
        unsigned request = 0;
        bool active = false;
        bool loading = false;
    };
    AssetState& assetFor(Slot slot) noexcept;
    const AssetState& assetFor(Slot slot) const noexcept;
    void loadAsset(Slot slot, juce::File file, bool restoring, CabinetVoicing cabinet = {});
    void loadAssetLocked(Slot slot, juce::File file, bool restoring, CabinetVoicing cabinet);
    void updateAsset(Slot slot, const juce::File& source, unsigned request, bool restoring, CabinetVoicing cabinet);
    void selectCabinetConvolutionLocked(CabinetConvolution mode);
    void updateCabinetConvolution(CabinetConvolution mode);
    void routingChanged();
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
    Engine engine;
    std::mutex sceneWriter;
    RealtimeSnapshot<LiveScene> sceneTarget;
    std::atomic<unsigned> sceneRevision { 0 };
    SignalCapture signals;
    ToneComparisonPlayback comparisonPlayback;
    std::unique_ptr<AudioFilePlayer> takePlayback;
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
    std::array<std::array<AssetState, bankCount>, 3> slotAssets;
    juce::String name { "Vesper Lead" };
    PresetMetadata presetMetadata;
    LiveScenes scenes;
    std::optional<PresetReference> presetSource;
    juce::ThreadPool assetWorker { 1 };
};
} // namespace cyfrin
