#include "apps/standalone/AudioDeviceRecovery.h"

namespace cyfrin
{
namespace
{
using DeviceSetup = juce::AudioDeviceManager::AudioDeviceSetup;

bool hasDevice(const DeviceSetup& setup)
{
    return setup.inputDeviceName.isNotEmpty() || setup.outputDeviceName.isNotEmpty();
}

DeviceSetup readSetup(const juce::XmlElement& saved)
{
    DeviceSetup setup;
    const auto legacyName = saved.getStringAttribute("audioDeviceName");
    setup.inputDeviceName = legacyName.isNotEmpty() ? legacyName : saved.getStringAttribute("audioInputDeviceName");
    setup.outputDeviceName = legacyName.isNotEmpty() ? legacyName : saved.getStringAttribute("audioOutputDeviceName");
    setup.sampleRate = saved.getDoubleAttribute("audioDeviceRate");
    setup.bufferSize = saved.getIntAttribute("audioDeviceBufferSize");
    setup.useDefaultInputChannels = !saved.hasAttribute("audioDeviceInChans");
    setup.useDefaultOutputChannels = !saved.hasAttribute("audioDeviceOutChans");
    setup.inputChannels.parseString(saved.getStringAttribute("audioDeviceInChans"), 2);
    setup.outputChannels.parseString(saved.getStringAttribute("audioDeviceOutChans"), 2);
    return setup;
}

bool isPlaying(juce::AudioDeviceManager& devices)
{
    auto* device = devices.getCurrentAudioDevice();
    return device != nullptr && device->isPlaying();
}

bool listsDevice(juce::StringArray names, const juce::String& name)
{
    names.trim();
    return name.isEmpty() || names.contains(name.trim(), true);
}
} // namespace

void closeStoppedAudioDevice(juce::AudioDeviceManager& devices)
{
    if (auto* device = devices.getCurrentAudioDevice(); device != nullptr && !device->isPlaying())
    {
        devices.closeAudioDevice();
        devices.sendChangeMessage();
    }
}

bool muteUnavailableInput(juce::AudioDeviceManager& devices, juce::Value& muteInput)
{
    auto* device = devices.getCurrentAudioDevice();
    const auto available = device != nullptr && device->isPlaying() && !device->getActiveInputChannels().isZero();
    if (!available && !static_cast<bool>(muteInput.getValue()))
        muteInput.setValue(true);
    return available;
}

juce::Result AudioDeviceRecovery::reconnect()
{
    auto* type = devices.getCurrentDeviceTypeObject();
    if (type == nullptr)
        return juce::Result::fail("Choose an audio driver in Audio device type.");

    const auto previous = devices.getAudioDeviceSetup();
    auto target = hasDevice(previous) ? previous : retrySetup.value_or(DeviceSetup {});
    if (const auto saved = devices.createStateXml())
    {
        const auto savedType = saved->getStringAttribute("deviceType");
        if (savedType.isNotEmpty() && savedType != type->getTypeName())
            return juce::Result::fail("Choose " + savedType + " in Audio device type and select your interface.");
        target = readSetup(*saved);
    }

    type->scanForDevices();
    devices.sendChangeMessage();
    if (!hasDevice(target))
        return juce::Result::fail("Choose an input or output from the refreshed device list.");
    if (!listsDevice(type->getDeviceNames(true), target.inputDeviceName))
        return juce::Result::fail("The input device \"" + target.inputDeviceName + "\" is unavailable. Reconnect it and retry.");
    if (!listsDevice(type->getDeviceNames(false), target.outputDeviceName))
        return juce::Result::fail("The output device \"" + target.outputDeviceName + "\" is unavailable. Reconnect it and retry.");
    const auto enableInput = target.inputDeviceName.isNotEmpty()
        && (target.useDefaultInputChannels || !target.inputChannels.isZero());
    const auto enableOutput = target.outputDeviceName.isNotEmpty()
        && (target.useDefaultOutputChannels || !target.outputChannels.isZero());
    if (!enableInput && !enableOutput)
        return juce::Result::fail("Enable at least one input or output channel and try again.");

    const auto canRestore = previous != target && isPlaying(devices);
    retrySetup = target;
    devices.closeAudioDevice();
    const auto openError = devices.setAudioDeviceSetup(target, false);
    if (openError.isEmpty() && isPlaying(devices))
    {
        retrySetup.reset();
        return juce::Result::ok();
    }

    auto message = openError.isNotEmpty() ? openError : "The audio stream did not start. Check the connection and retry.";
    if (canRestore)
    {
        devices.closeAudioDevice();
        if (devices.setAudioDeviceSetup(previous, false).isNotEmpty() || !isPlaying(devices))
            message += "\n\nThe previous audio device could not be reopened.";
    }
    return juce::Result::fail(message);
}
} // namespace cyfrin
