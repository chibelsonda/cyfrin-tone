#include "features/presets/PresetFiles.h"

namespace cyfrin
{
juce::File presetConfigDirectory()
{
    auto root = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory);
#if JUCE_LINUX
    const auto configuredRoot = juce::SystemStats::getEnvironmentVariable("XDG_CONFIG_HOME", {});
    if (juce::File::isAbsolutePath(configuredRoot))
        root = juce::File(configuredRoot);
#elif JUCE_MAC
    root = root.getChildFile("Application Support");
#endif
    return root.getChildFile("Cyfrin");
}

bool isFactoryPresetId(const juce::String& id)
{
    return id.isNotEmpty() && id.length() <= 100 && id.containsOnly("abcdefghijklmnopqrstuvwxyz0123456789-");
}

bool hasRigPresetExtension(const juce::String& filename)
{
    return filename.endsWithIgnoreCase(rigPresetExtension) || filename.endsWithIgnoreCase(legacyRigPresetExtension);
}

juce::String rigPresetFileFilter()
{
    return juce::String("*") + rigPresetExtension + ";*" + legacyRigPresetExtension;
}

bool isRigPresetPath(const juce::String& path)
{
    constexpr int maximumPathBytes = 4096;
    return path.getNumBytesAsUTF8() <= maximumPathBytes && juce::File::isAbsolutePath(path)
        && hasRigPresetExtension(path);
}

bool writePresetFile(const juce::File& file, const void* data, std::size_t size)
{
    juce::TemporaryFile temporary(file, juce::TemporaryFile::useHiddenFile);
    {
        juce::FileOutputStream stream(temporary.getFile());
        if (!stream.openedOk() || !stream.write(data, size))
            return false;
        stream.flush();
        if (stream.getStatus().failed())
            return false;
    }
    return temporary.overwriteTargetFileWithTemporary();
}
} // namespace cyfrin
