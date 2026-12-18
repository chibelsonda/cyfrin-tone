#pragma once

#include <juce_core/juce_core.h>

#include <cstdio>

namespace cyfrin
{
/// Publish a completed sibling file in a single replacement step, outside the audio callback.
/// On POSIX a failed JUCE move may copy over the live file. Keep the old revision intact on
/// rename failure instead. Windows uses JUCE's native ReplaceFile path and sharing retries.
inline bool publishProjectMetadata(const juce::TemporaryFile& staged)
{
    const auto& source = staged.getFile();
    const auto& target = staged.getTargetFile();
    if (source.getParentDirectory() != target.getParentDirectory() || source.isSymbolicLink() || target.isSymbolicLink())
        return false;
   #if JUCE_WINDOWS
    return staged.overwriteTargetFileWithTemporary();
   #else
    return std::rename(source.getFullPathName().toRawUTF8(), target.getFullPathName().toRawUTF8()) == 0;
   #endif
}

/// Stage UTF-8 metadata beside its destination, closing and checking the complete file
/// before replacing the live revision. Requires disk I/O and may block on the filesystem.
inline bool writeProjectMetadata(const juce::File& target, const juce::String& text)
{
    const juce::TemporaryFile staged(target);
    const auto& file = staged.getFile();
    const auto bytes = text.getNumBytesAsUTF8();
    if (file.exists() || file.isSymbolicLink() || bytes == 0)
        return false;
    {
        juce::FileOutputStream out(file);
        if (out.failedToOpen() || !out.write(text.toRawUTF8(), bytes))
            return false;
        out.flush();
        if (out.getStatus().failed())
            return false;
    }
    return file.getSize() == static_cast<juce::int64>(bytes) && publishProjectMetadata(staged);
}
} // namespace cyfrin
