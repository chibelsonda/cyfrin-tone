#include "features/recorder/TakeAudioFiles.h"
#include "features/recorder/TakeLibrary.h"

#include <filesystem>
#include <utility>

namespace cyfrin
{
TakeStemInput openTakeInput(const Recorder::Take& take, const juce::File& source)
{
    const auto size = source.getSize();
    const auto modified = source.getLastModificationTime();
    const auto verified = openTakeStem(source);
    if (!verified || verified->lengthInSamples != take.frames || verified->sampleRate != take.sampleRate)
        return {};

    auto stream = source.createInputStream();
    if (!stream)
        return {};

    auto* file = stream.get();
    std::unique_ptr<juce::AudioFormatReader> reader(juce::WavAudioFormat().createReaderFor(stream.release(), true));
    if (!reader || reader->lengthInSamples != take.frames || reader->sampleRate != take.sampleRate
        || reader->numChannels != verified->numChannels || reader->bitsPerSample != verified->bitsPerSample)
        return {};
    return { std::move(reader), file, size, modified };
}

bool TakeStemInput::unchanged() const
{
    const auto& source = stream->getFile();
    return source.getSize() == size && source.getLastModificationTime() == modified;
}

TakeFileResult createTakeOutputFolder(const juce::File& destination, const juce::String& name)
{
    if (!destination.isDirectory())
        return { juce::Result::fail("Choose an existing destination folder."), {} };

    for (int index = 1; !audioFileJobCancelled(); ++index)
    {
        const auto candidate = destination.getChildFile(index == 1 ? name : name + " (" + juce::String(index) + ")");
        std::error_code error;
        const auto& path = candidate.getFullPathName();
       #if JUCE_WINDOWS
        const std::filesystem::path nativePath(path.toWideCharPointer());
       #else
        const std::filesystem::path nativePath(path.toStdString());
       #endif
        if (std::filesystem::create_directory(nativePath, error))
            return { juce::Result::ok(), candidate };
        if (error && error != std::errc::file_exists)
            return { juce::Result::fail("Could not create an output folder. " + juce::String(error.message())), {} };
    }
    return { juce::Result::fail("File operation canceled."), {} };
}
} // namespace cyfrin
