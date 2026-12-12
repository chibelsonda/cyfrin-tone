#pragma once

#include "core/audio/Engine.h"
#include "features/amplifiers/AmpModel.h"
#include "core/graph/SignalRouting.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <mutex>
#include <optional>
#include <string>
#include <string_view>

namespace cyfrin
{
class Processor final : public juce::AudioProcessor, private juce::AsyncUpdater
{
public:
    Processor();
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
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock& destination) override;
    void setStateInformation(const void* data, int bytes) override;

    Values values() const noexcept;
    void setValues(const Values& settings);
    MeterReading meters() const noexcept { return engine.meters(); }
    float dynamicsMeterDb(Slot slot) const noexcept { return engine.dynamicsMeterDb(slot); }
    const std::atomic<float>& autoWahPosition(Slot slot) const noexcept { return engine.autoWahPosition(slot); }
    const std::atomic<float>& envelopeFilterCutoff(Slot slot) const noexcept { return engine.envelopeFilterCutoff(slot); }
    SignalRouting::State routingState() const { return routing.state(); }
    void resetRouting();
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
    bool effectEnabled(Slot effect) const noexcept;
    AmpModel ampModel(Slot slot) const noexcept;
    void selectAmpModel(Slot slot, AmpModel model);
    std::string exportEffectPreset(Slot effect) const;
    bool importEffectPreset(Slot effect, std::string_view text);
    static juce::String parameterId(Slot slot, Param parameter);
    void undoRouting();
    void redoRouting();
    void setLocalTempo(double bpm) noexcept;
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
    bool importState(const void* data, int bytes);
    juce::AudioProcessorValueTreeState& automation() noexcept { return state; }

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameters();
    void setParameterValue(Param id, float value, bool duplicate = false);
    Values duplicateValues() const noexcept;
    void setDuplicateValues(const Values& settings);
    void process(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi, bool bypassed);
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
    void reportLatency(CabinetConvolution mode);
    void handleAsyncUpdate() override;

    juce::AudioProcessorValueTreeState state;
    std::array<const std::atomic<float>*, parameterCount> rawParameters {};
    std::array<const std::atomic<float>*, parameterCount> duplicateParameters {};
    SignalRouting routing;
    std::atomic<float> localTempo { 120 }, effectiveTempo { 120 };
    std::atomic<float> displayedRate { 48000.0f };
    std::atomic<int> displayedLatency { static_cast<int>(Engine::latency) };
    bool midiBypass = false;
    Engine engine;

    mutable std::mutex assets;
    double rate = 0;
    CabinetModeStatus cabinetMode { CabinetConvolution::standard, CabinetConvolution::standard, {} };
    std::array<std::array<AssetState, bankCount>, 3> slotAssets;
    juce::String name { "Vesper Lead" };
    juce::ThreadPool assetWorker { 1 };
};
} // namespace cyfrin
