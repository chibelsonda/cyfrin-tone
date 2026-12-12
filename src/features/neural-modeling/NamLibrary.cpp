#include "features/neural-modeling/NamLibrary.h"

#include <juce_cryptography/juce_cryptography.h>

#include <algorithm>
#include <stdexcept>

namespace cyfrin
{
namespace
{
std::string readCapture(const juce::File& file)
{
   #if JUCE_WINDOWS
    return NamFile::read(std::filesystem::path(file.getFullPathName().toWideCharPointer()));
   #else
    return NamFile::read(std::filesystem::path(file.getFullPathName().toStdString()));
   #endif
}

juce::File favoriteMarker(const juce::File& capture)
{
    return capture.getSiblingFile(capture.getFileName() + ".favorite");
}
} // namespace

juce::String NamLibraryEntry::name() const
{
    const auto label = juce::String(metadata.name).trim();
    return label.isNotEmpty() ? label : file.getFileNameWithoutExtension();
}

juce::File NamLibrary::directory()
{
   #if JUCE_LINUX
    const auto dataPath = juce::SystemStats::getEnvironmentVariable("XDG_DATA_HOME", {});
    const auto base = juce::File::isAbsolutePath(dataPath) ? juce::File(dataPath)
        : juce::File::getSpecialLocation(juce::File::userHomeDirectory).getChildFile(".local/share");
   #elif JUCE_MAC
    const auto base = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
        .getChildFile("Application Support");
   #else
    const auto base = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory);
   #endif
    return base.getChildFile("Cyfrin Tone").getChildFile("NAM");
}

bool NamLibrary::jobCancelled()
{
    const auto* job = juce::ThreadPoolJob::getCurrentThreadPoolJob();
    return job != nullptr && job->shouldExit();
}

NamLibrary::Listing NamLibrary::scan()
{
    Listing result;
    for (const auto& entry : juce::RangedDirectoryIterator(directory(), true, "*", juce::File::findFiles,
                                                          juce::File::FollowSymlinks::no))
    {
        if (jobCancelled())
            return {};
        const auto file = entry.getFile();
        if (!file.hasFileExtension("nam") || file.isSymbolicLink())
            continue;
        try
        {
            auto model = NamFile::parse(readCapture(file));
            result.entries.push_back({ file, std::move(model.metadata), favoriteMarker(file).existsAsFile() });
        }
        catch (const std::exception&)
        {
            ++result.unavailable;
        }
    }
    std::ranges::sort(result.entries, [](const NamLibraryEntry& a, const NamLibraryEntry& b)
    {
        const auto order = a.name().compareNatural(b.name());
        return order < 0 || (order == 0 && a.file.getFullPathName() < b.file.getFullPathName());
    });
    return result;
}

bool NamLibrary::importCapture(const juce::File& source)
{
    if (!source.hasFileExtension("nam"))
        throw std::runtime_error("Choose a .nam capture");
    const auto bytes = readCapture(source);
    (void) NamFile::parse(bytes);
    // Imports with the same filename and bytes converge even across plug-in instances.
    const auto hash = juce::SHA256(bytes.data(), bytes.size()).toHexString();
    const auto parent = directory().getChildFile(hash);
    const auto destination = parent.getChildFile(source.getFileName());
    if (destination.existsAsFile())
    {
        if (readCapture(destination) == bytes)
            return false;
        throw std::runtime_error("A library copy already exists with different contents");
    }
    if (parent.createDirectory().failed())
        throw std::runtime_error("Could not create the NAM library folder");
    juce::TemporaryFile temporary(destination, juce::TemporaryFile::useHiddenFile);
    const auto& partial = temporary.getFile();
    if (!partial.appendData(bytes.data(), bytes.size()) || partial.getSize() != static_cast<juce::int64>(bytes.size())
        || !temporary.overwriteTargetFileWithTemporary())
        throw std::runtime_error("Could not write to the NAM library");
    return true;
}

void NamLibrary::setFavorite(const juce::File& capture, bool favorite)
{
    if (!capture.isAChildOf(directory()) || !capture.existsAsFile())
        throw std::runtime_error("This capture is no longer in the library");
    const auto marker = favoriteMarker(capture);
    const auto success = favorite ? marker.create().wasOk() : marker.deleteFile();
    if (!success)
        throw std::runtime_error("Could not update the favorite");
}
} // namespace cyfrin
