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
