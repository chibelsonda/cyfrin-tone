#include "features/recorder/PortableRigAssets.h"

#include "features/neural-modeling/NamFile.h"
#include "features/presets/PresetFiles.h"
#include "features/presets/RigAssetPreparation.h"

#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_cryptography/juce_cryptography.h>

namespace cyfrin
{
namespace
{
constexpr auto assetsPrefix = "assets/";
constexpr auto portableAttribute = "portableAssets";
constexpr auto maximumAssetBytes = 4 * 1024 * 1024;

/// Read up to a known file size, failing if the file is truncated or changed during the read.
bool readBounded(const juce::File& file, juce::int64 limit, juce::MemoryBlock& data)
{
    juce::FileInputStream stream(file);
    const auto size = stream.getTotalLength();
    if (!stream.openedOk() || size < 1 || size > limit)
        return false;
    data.setSize(static_cast<std::size_t>(size));
    return stream.read(data.getData(), static_cast<int>(size)) == size && stream.getStatus().wasOk()
        && stream.isExhausted() && file.getSize() == size;
}

/// Decode the bounded preset envelope shared by normal presets and portable snapshots.
std::unique_ptr<juce::XmlElement> readRigXml(const juce::File& file, juce::MemoryBlock& data)
{
    if (!readBounded(file, rigPresetByteLimit, data))
        return {};
    auto xml = juce::AudioProcessor::getXmlFromBinary(data.getData(), static_cast<int>(data.getSize()));
    return xml && xml->hasTagName("CyfrinTone") ? std::move(xml) : nullptr;
}

/// Model files belong to the amp slots. Cabinet and reverb assets are WAV files.
bool supportedAsset(Slot slot, const juce::File& file)
{
    const auto effect = assetEffect(slot);
    if (effect == Effect::amp)
        return file.hasFileExtension("nam");
    return (effect == Effect::cabinet || effect == Effect::convolutionReverb) && file.hasFileExtension("wav;wave");
}

/// Validate the content before writing it into the portable project.
bool validAssetData(Slot slot, const juce::MemoryBlock& data)
{
    if (assetEffect(slot) != Effect::amp)
    {
        juce::WavAudioFormat wav;
        const std::unique_ptr<juce::AudioFormatReader> reader(
            wav.createReaderFor(new juce::MemoryInputStream(data, false), true));
        return reader && reader->lengthInSamples > 0 && reader->numChannels >= 1 && reader->numChannels <= 2;
    }
    try
    {
        NamFile::parse({ static_cast<const char*>(data.getData()), data.getSize() });
        return true;
    }
    catch (const std::exception&)
    {
        return false;
    }
}
} // namespace

juce::File resolvePackagedRigAsset(const juce::File& takeFolder, Slot slot, const juce::String& reference)
{
    if (!reference.startsWith(assetsPrefix))
        return {};
    const auto name = reference.substring(7);
    const auto hash = name.upToFirstOccurrenceOf(".", false, false);
    if (hash.length() != 64 || !hash.containsOnly("0123456789abcdef")
        || (name != hash + ".nam" && name != hash + ".wav"))
        return {};
    const auto directory = takeFolder.getChildFile("assets");
    const auto file = directory.getChildFile(name);
    if (takeFolder.isSymbolicLink() || directory.isSymbolicLink() || file.isSymbolicLink()
        || !supportedAsset(slot, file) || !file.existsAsFile())
        return {};
    return file;
}

bool matchesPackagedRigAsset(const juce::File& file)
{
    const auto hash = file.getFileNameWithoutExtension();
    juce::MemoryBlock data;
    return hash.length() == 64 && hash.containsOnly("0123456789abcdef")
        && !file.getParentDirectory().isSymbolicLink() && !file.isSymbolicLink()
        && readBounded(file, maximumAssetBytes, data) && juce::SHA256(data).toHexString() == hash;
}

juce::Result packageRigAsset(const juce::File& source, const juce::File& takeFolder, Slot slot,
                             bool allowExternal, bool packaged, juce::File& destination)
{
    if (!packaged && !allowExternal)
        return juce::Result::fail("This project uses an external model or impulse response. "
                                 "Select the option to include external rig assets if you have permission to share them.");
    juce::MemoryBlock bytes;
    if (!supportedAsset(slot, source) || source.isSymbolicLink() || !readBounded(source, maximumAssetBytes, bytes)
        || !validAssetData(slot, bytes))
        return juce::Result::fail("Missing or unsupported rig asset: " + source.getFileName());

    const auto hash = juce::SHA256(bytes).toHexString();
    if (packaged && source.getFileNameWithoutExtension() != hash)
        return juce::Result::fail("A packaged rig asset has changed: " + source.getFileName());

    const auto directory = takeFolder.getChildFile("assets");
    if (directory.isSymbolicLink())
        return juce::Result::fail("The rig assets folder is redirected.");
    if (const auto created = directory.createDirectory(); created.failed())
        return created;
    const auto output = directory.getChildFile(hash + (assetEffect(slot) == Effect::amp ? ".nam" : ".wav"));
    if (output.isSymbolicLink() || (output.exists() ? !matchesPackagedRigAsset(output)
                                                   : !output.replaceWithData(bytes.getData(), bytes.getSize())))
        return juce::Result::fail("Could not write the portable rig asset.");
    destination = output;
    return juce::Result::ok();
}

juce::Result packageRigSnapshot(const juce::File& source, const juce::File& destination, bool allowExternal)
{
    juce::MemoryBlock data;
    const auto xml = readRigXml(source, data);
    if (!xml || xml->getIntAttribute("version") < 1)
        return juce::Result::fail("Could not read saved rig: " + source.getFileName());
    const auto portable = xml->hasAttribute(portableAttribute);
    if (portable && xml->getStringAttribute(portableAttribute) != "1")
        return juce::Result::fail("Unsupported portable rig format.");

    for (const auto& key : rigAssetKeys)
    {
        const auto reference = xml->getStringAttribute(key.attribute);
        if (reference.isEmpty() || xml->getIntAttribute("version") < key.firstVersion)
            continue;
        const auto input = portable ? resolvePackagedRigAsset(source.getParentDirectory(), key.slot, reference)
            : juce::File::isAbsolutePath(reference) ? juce::File(reference) : juce::File {};
        if (input == juce::File {})
            return juce::Result::fail("Invalid saved rig asset reference in " + source.getFileName());
        juce::File copied;
        if (const auto result = packageRigAsset(input, destination.getParentDirectory(), key.slot, allowExternal, portable, copied);
            result.failed())
            return result;
        xml->setAttribute(key.attribute, assetsPrefix + copied.getFileName());
    }
    xml->setAttribute(portableAttribute, 1);
    juce::AudioProcessor::copyXmlToBinary(*xml, data);
    if (data.getSize() > rigPresetByteLimit || !writePresetFile(destination, data.getData(), data.getSize()))
        return juce::Result::fail("Could not write the portable rig snapshot.");
    return juce::Result::ok();
}

juce::Result resolvePortableRigReferences(juce::XmlElement& xml, const juce::File& file)
{
    if (!xml.hasAttribute(portableAttribute))
        return juce::Result::ok();
    if (file == juce::File {} || xml.getStringAttribute(portableAttribute) != "1")
        return juce::Result::fail("Open the portable rig from its project or take folder.");
    for (const auto& key : rigAssetKeys)
    {
        const auto reference = xml.getStringAttribute(key.attribute);
        if (reference.isEmpty() || xml.getIntAttribute("version") < key.firstVersion)
            continue;
        const auto asset = resolvePackagedRigAsset(file.getParentDirectory(), key.slot, reference);
        if (asset == juce::File {} || !matchesPackagedRigAsset(asset))
            return juce::Result::fail("A packaged model or impulse response is missing or changed.");
        xml.setAttribute(key.attribute, asset.getFullPathName());
    }
    xml.removeAttribute(portableAttribute);
    return juce::Result::ok();
}

juce::Result readRigSnapshot(const juce::File& file, juce::MemoryBlock& destination)
{
    juce::MemoryBlock data;
    const auto xml = readRigXml(file, data);
    if (!xml)
        return juce::Result::fail("Could not read the saved rig.");
    if (xml->hasAttribute(portableAttribute))
    {
        if (const auto result = resolvePortableRigReferences(*xml, file); result.failed())
            return result;
        juce::AudioProcessor::copyXmlToBinary(*xml, data);
    }
    if (data.getSize() > rigPresetByteLimit)
        return juce::Result::fail("The relocated rig paths exceed the preset size limit.");
    destination = std::move(data);
    return juce::Result::ok();
}
} // namespace cyfrin
