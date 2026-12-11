#pragma once

#include "core/Engine.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <mutex>

namespace cyfrin
{
class Processor final : public juce::AudioProcessor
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
    Order order() const noexcept;
    void setOrder(Order updated) noexcept;
    void setLocalTempo(double bpm) noexcept;
    double displayTempo() const noexcept;
    void requestCabinet(juce::File chosen);
    void requestModel(juce::File chosen);
    juce::String assetStatus() const;
    juce::String modelStatus() const;
    bool modelActive() const;
    juce::File currentCabinet() const;
    juce::String presetName() const;
    void setPresetName(juce::String name);
    bool importState(const void* data, int bytes);
    juce::AudioProcessorValueTreeState& automation() noexcept { return state; }

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameters();
    void process(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi, bool bypassed);
    enum class AssetKind { cabinet, model };
    struct AssetState
    {
        juce::File file;
        juce::String message;
        unsigned request = 0;
        bool active = false;
    };
    static constexpr auto factoryCabinetStatus = "Foundry 4×12 · Factory IR";
    void loadAsset(AssetKind kind, juce::File file, bool restoring);
    void updateAsset(AssetKind kind, const juce::File& source, unsigned request, bool restoring);

    juce::AudioProcessorValueTreeState state;
    std::array<const std::atomic<float>*, parameterCount> rawParameters {};
    std::atomic<unsigned> orderBits { 0 };
    std::atomic<float> localTempo { 120 }, effectiveTempo { 120 };
    bool midiBypass = false;
    Engine engine;

    mutable std::mutex assets;
    double rate = 0;
    AssetState cabinetAsset { {}, juce::String::fromUTF8(factoryCabinetStatus) };
    AssetState modelAsset { {}, "Vesper 50 · Circuit model" };
    juce::String name { "Vesper Lead" };
    juce::ThreadPool assetWorker { 1 };
};
} // namespace cyfrin
