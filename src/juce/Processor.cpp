#include "juce/Processor.h"

#include "core/Wave.h"
#include "juce/Editor.h"

#include <algorithm>
#include <cmath>
#include <filesystem>

namespace cyfrin
{
namespace
{
constexpr int stateVersion = 1;
constexpr int stateByteLimit = 64 * 1024;

unsigned pack(Order order) noexcept
{
    unsigned bits = 0;
    for (std::size_t i = 0; i < order.size(); ++i)
        bits |= static_cast<unsigned>(order[i]) << (i * 3u);
    return bits;
}
Order unpack(unsigned bits) noexcept
{
    Order order {};
    for (std::size_t i = 0; i < order.size(); ++i)
        order[i] = static_cast<Effect>((bits >> (i * 3u)) & 7u);
    return order;
}

std::filesystem::path localPath(const juce::File& file)
{
   #if JUCE_WINDOWS
    return std::filesystem::path(file.getFullPathName().toWideCharPointer());
   #else
    return std::filesystem::path(file.getFullPathName().toStdString());
   #endif
}

std::vector<float> readImpulse(const juce::File& file, double rate)
{
    if (file == juce::File())
        return {};
    return prepareImpulse(readWave(localPath(file), 32768, 1024 * 1024), rate);
}
} // namespace

Processor::Processor()
    : AudioProcessor(BusesProperties().withInput("Input", juce::AudioChannelSet::mono(), true)
                                      .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      state(*this, nullptr, "CyfrinAutomation", createParameters())
{
    for (std::size_t i = 0; i < parameters.size(); ++i)
        rawParameters[i] = state.getRawParameterValue(parameters[i].id);
    setOrder(serialOrder);
    setLatencySamples(static_cast<int>(Engine::latency));
}

Processor::~Processor()
{
    assetWorker.removeAllJobs(true, -1);
}

juce::AudioProcessorValueTreeState::ParameterLayout Processor::createParameters()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    for (const auto& info : parameters)
    {
        const juce::ParameterID id(info.id, 1);
        if (info.toggle)
            layout.add(std::make_unique<juce::AudioParameterBool>(id, info.name, info.initial > 0.5f));
        else if (std::string_view(info.id) == parameters[index(Param::delayDivision)].id)
            layout.add(std::make_unique<juce::AudioParameterChoice>(id, info.name,
                juce::StringArray { "Quarter", "Eighth", "Dotted eighth", "Eighth triplet" }, 0));
        else
        {
            juce::NormalisableRange<float> range { info.minimum, info.maximum, info.step };
            if (juce::String(info.unit) == "Hz")
                range.setSkewForCentre(std::sqrt(info.minimum * info.maximum));
            layout.add(std::make_unique<juce::AudioParameterFloat>(id, info.name, range, info.initial,
                juce::AudioParameterFloatAttributes().withLabel(info.unit)));
        }
    }
    return layout;
}

void Processor::prepareToPlay(double sampleRate, int)
{
    const std::scoped_lock lock(assets);
    rate = sampleRate;
    midiBypass = false;
    std::vector<float> impulse;
    std::unique_ptr<NamModel> capture;
    try
    {
        impulse = readImpulse(cabinetAsset.file, sampleRate);
        cabinetAsset.active = cabinetAsset.file != juce::File();
        cabinetAsset.message = cabinetAsset.active ? cabinetAsset.file.getFileName()
                                                 : juce::String::fromUTF8(factoryCabinetStatus);
    }
    catch (const std::exception& error)
    {
        cabinetAsset.active = false;
        cabinetAsset.message = juce::String::fromUTF8("Factory IR active · ") + juce::String(error.what());
    }
    try
    {
        if (modelAsset.file != juce::File())
            capture = NamModel::load(localPath(modelAsset.file), sampleRate);
        modelAsset.active = capture != nullptr;
        if (capture != nullptr)
            modelAsset.message = capture->displayName().empty() ? modelAsset.file.getFileName()
                                                               : juce::String(capture->displayName());
    }
    catch (const std::exception& error)
    {
        modelAsset.active = false;
        modelAsset.message = "Circuit amp active · " + juce::String(error.what());
    }
    engine.prepare(sampleRate, impulse, std::move(capture));
}

void Processor::releaseResources()
{
    const std::scoped_lock lock(assets);
    rate = 0;
}

bool Processor::isBusesLayoutSupported(const BusesLayout& layout) const
{
    const auto input = layout.getMainInputChannelSet();
    const auto output = layout.getMainOutputChannelSet();
    const auto mono = juce::AudioChannelSet::mono();
    const auto stereo = juce::AudioChannelSet::stereo();
    return (input == mono && (output == mono || output == stereo)) || (input == stereo && output == stereo);
}

void Processor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) { process(buffer, midi, false); }
void Processor::processBlockBypassed(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) { process(buffer, midi, true); }

void Processor::process(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi, bool bypassed)
{
    juce::ScopedNoDenormals noDenormals;
    for (const auto event : midi)
    {
        const auto* data = event.data;
        if (event.numBytes == 3 && (data[0] & 0xf0) == 0xb0 && data[1] == 102)
            midiBypass = data[2] >= 64;
    }
    midi.clear();
    if (buffer.getNumChannels() < 1 || buffer.getNumSamples() < 1)
        return;

    auto bpm = static_cast<double>(localTempo.load(std::memory_order_relaxed));
    if (wrapperType != wrapperType_Standalone)
        if (auto* playhead = getPlayHead())
            if (const auto position = playhead->getPosition())
                if (const auto hostTempo = position->getBpm(); hostTempo && std::isfinite(*hostTempo))
                    bpm = *hostTempo;
    effectiveTempo.store(static_cast<float>(std::clamp(bpm, 30.0, 320.0)), std::memory_order_relaxed);

    const auto stereo = buffer.getNumChannels() > 1;
    if (stereo && getTotalNumInputChannels() == 1)
        buffer.copyFrom(1, 0, buffer, 0, 0, buffer.getNumSamples());
    engine.process(buffer.getWritePointer(0), stereo ? buffer.getWritePointer(1) : nullptr,
                   static_cast<std::size_t>(buffer.getNumSamples()), values(), order(), bpm, bypassed || midiBypass);
}

juce::AudioProcessorParameter* Processor::getBypassParameter() const
{
    return state.getParameter(parameters[index(Param::bypass)].id);
}

Values Processor::values() const noexcept
{
    Values result {};
    for (std::size_t i = 0; i < result.size(); ++i)
        result[i] = rawParameters[i]->load(std::memory_order_relaxed);
    return result;
}

void Processor::setValues(const Values& settings)
{
    const auto safe = bounded(settings);
    for (std::size_t i = 0; i < settings.size(); ++i)
    {
        auto* parameter = state.getParameter(parameters[i].id);
        const auto normalized = parameter->convertTo0to1(safe[i]);
        if (parameter->getValue() != normalized)
        {
            parameter->beginChangeGesture();
            parameter->setValueNotifyingHost(normalized);
            parameter->endChangeGesture();
        }
    }
}

Order Processor::order() const noexcept { return unpack(orderBits.load(std::memory_order_relaxed)); }
void Processor::setOrder(Order updated) noexcept
{
    if (isValid(updated))
        orderBits.store(pack(updated), std::memory_order_relaxed);
}
void Processor::setLocalTempo(double bpm) noexcept
{
    if (std::isfinite(bpm))
    {
        const auto tempo = static_cast<float>(std::clamp(bpm, 30.0, 320.0));
        localTempo.store(tempo, std::memory_order_relaxed);
        effectiveTempo.store(tempo, std::memory_order_relaxed);
    }
}
double Processor::displayTempo() const noexcept { return effectiveTempo.load(std::memory_order_relaxed); }

juce::String Processor::presetName() const
{
    const std::scoped_lock lock(assets);
    return name;
}
void Processor::setPresetName(juce::String preset)
{
    const std::scoped_lock lock(assets);
    name = preset.substring(0, 100);
}

void Processor::getStateInformation(juce::MemoryBlock& destination)
{
    juce::XmlElement root("CyfrinTone");
    root.setAttribute("version", stateVersion);
    root.setAttribute("order", static_cast<int>(pack(order())));
    root.setAttribute("tempo", static_cast<double>(localTempo.load(std::memory_order_relaxed)));
    {
        const std::scoped_lock lock(assets);
        root.setAttribute("name", name);
        root.setAttribute("cabinet", cabinetAsset.file.getFullPathName());
        root.setAttribute("model", modelAsset.file.getFullPathName());
    }
    const auto snapshot = values();
    for (std::size_t i = 0; i < snapshot.size(); ++i)
    {
        auto* child = root.createNewChildElement("Parameter");
        child->setAttribute("id", parameters[i].id);
        child->setAttribute("value", static_cast<double>(snapshot[i]));
    }
    copyXmlToBinary(root, destination);
}

bool Processor::importState(const void* data, int bytes)
{
    if (data == nullptr || bytes < 8 || bytes > stateByteLimit)
        return false;
    const auto document = getXmlFromBinary(data, bytes);
    if (document == nullptr || !document->hasTagName("CyfrinTone") || document->getIntAttribute("version") != stateVersion)
        return false;
    const auto restoredOrder = unpack(static_cast<unsigned>(document->getIntAttribute("order", static_cast<int>(pack(serialOrder)))));
    if (!isValid(restoredOrder) || document->getNumChildElements() > static_cast<int>(parameterCount))
        return false;
    auto restored = defaults();
    std::array<bool, parameterCount> seen {};
    for (const auto* child : document->getChildIterator())
    {
        if (!child->hasTagName("Parameter") || !child->hasAttribute("value") || child->getNumChildElements() != 0)
            return false;
        const auto id = child->getStringAttribute("id");
        const auto found = std::find_if(parameters.begin(), parameters.end(), [&id](const Parameter& info) { return id == info.id; });
        if (found == parameters.end())
            return false;
        const auto position = static_cast<std::size_t>(found - parameters.begin());
        if (seen[position])
            return false;
        const auto numeric = child->getStringAttribute("value");
        if (numeric.isEmpty() || numeric.containsOnly("0123456789.+-eE") == false)
            return false;
        restored[position] = static_cast<float>(numeric.getDoubleValue());
        seen[position] = true;
    }
    const auto cabinetPath = document->getStringAttribute("cabinet");
    const auto modelPath = document->getStringAttribute("model");
    const auto validPath = [](const juce::String& path)
    {
        return path.length() <= 4096 && (path.isEmpty() || juce::File::isAbsolutePath(path));
    };
    if (!validPath(cabinetPath) || !validPath(modelPath))
        return false;
    setPresetName(document->getStringAttribute("name", "Custom Rig"));
    setOrder(restoredOrder);
    setValues(restored);
    setLocalTempo(document->getDoubleAttribute("tempo", 120));
    loadAsset(AssetKind::cabinet, cabinetPath.isEmpty() ? juce::File() : juce::File(cabinetPath), true);
    loadAsset(AssetKind::model, modelPath.isEmpty() ? juce::File() : juce::File(modelPath), true);
    return true;
}

void Processor::setStateInformation(const void* data, int bytes) { (void) importState(data, bytes); }

void Processor::requestCabinet(juce::File chosen) { loadAsset(AssetKind::cabinet, std::move(chosen), false); }
void Processor::requestModel(juce::File chosen) { loadAsset(AssetKind::model, std::move(chosen), false); }

juce::File Processor::currentCabinet() const
{
    const std::scoped_lock lock(assets);
    return cabinetAsset.file;
}
juce::String Processor::assetStatus() const
{
    const std::scoped_lock lock(assets);
    return cabinetAsset.message;
}
juce::String Processor::modelStatus() const
{
    const std::scoped_lock lock(assets);
    return modelAsset.message;
}
bool Processor::modelActive() const
{
    const std::scoped_lock lock(assets);
    return modelAsset.active;
}

void Processor::loadAsset(AssetKind kind, juce::File file, bool restoring)
{
    unsigned request;
    {
        const std::scoped_lock lock(assets);
        auto& asset = kind == AssetKind::cabinet ? cabinetAsset : modelAsset;
        if (file == juce::File() && file == asset.file && !asset.active && asset.request == 0)
            return;
        request = ++asset.request;
        if (restoring)
            asset.file = file;
        asset.message = juce::String::fromUTF8(kind == AssetKind::cabinet ? "Preparing cabinet IR…"
                                                                          : "Preparing neural capture…");
    }
    assetWorker.addJob(std::function<void()>([this, kind, file = std::move(file), request, restoring]
    {
        updateAsset(kind, file, request, restoring);
    }));
}

void Processor::updateAsset(AssetKind kind, const juce::File& source, unsigned request, bool restoring)
{
    const auto isCabinet = kind == AssetKind::cabinet;
    auto& asset = isCabinet ? cabinetAsset : modelAsset;
    const auto fallback = juce::String::fromUTF8(isCabinet ? factoryCabinetStatus : "Vesper 50 · Circuit model");
    try
    {
        for (;;)
        {
            double currentRate;
            {
                const std::scoped_lock lock(assets);
                if (request != asset.request)
                    return;
                currentRate = rate;
            }
            const auto targetRate = currentRate > 0 ? currentRate : 48000.0;
            std::unique_ptr<Cabinet> preparedCabinet;
            std::unique_ptr<NamModel> preparedModel;
            auto title = source == juce::File() ? fallback : source.getFileName();
            if (isCabinet)
                preparedCabinet = Engine::prepareCabinet(targetRate, readImpulse(source, targetRate));
            else
            {
                preparedModel = NamModel::load(source == juce::File() ? std::filesystem::path() : localPath(source), targetRate);
                if (!preparedModel->displayName().empty())
                    title = juce::String(preparedModel->displayName());
            }
            const std::scoped_lock lock(assets);
            if (request != asset.request)
                return;
            if (rate != currentRate)
                continue;
            if (rate > 0)
            {
                if (isCabinet)
                    engine.publishCabinet(std::move(preparedCabinet));
                else
                    engine.publishModel(std::move(preparedModel));
            }
            asset.file = source;
            asset.active = source != juce::File();
            asset.message = title;
            return;
        }
    }
    catch (const std::exception& error)
    {
        const std::scoped_lock lock(assets);
        if (request != asset.request)
            return;
        if (restoring)
        {
            asset.active = false;
            if (rate > 0)
            {
                if (isCabinet)
                    engine.publishCabinet(Engine::prepareCabinet(rate));
                else
                    engine.publishModel(std::make_unique<NamModel>());
            }
        }
        asset.message = (restoring ? fallback + juce::String::fromUTF8(" · ")
                                   : juce::String::fromUTF8("Import failed · "))
                        + juce::String(error.what());
    }
}

juce::AudioProcessorEditor* Processor::createEditor() { return new Editor(*this); }
} // namespace cyfrin

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new cyfrin::Processor(); }
