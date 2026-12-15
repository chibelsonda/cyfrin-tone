#include "features/neural-modeling/NamReampFiles.h"

#include "core/serialization/Wave.h"
#include "features/neural-modeling/NamCaptureCheck.h"
#include "infrastructure/devices/AudioFileWriter.h"

namespace cyfrin
{
std::filesystem::path namWavePath(const juce::File& file)
{
    const auto utf8 = file.getFullPathName().toStdString();
    return std::filesystem::path(std::u8string(utf8.begin(), utf8.end()));
}

juce::Result saveNamResponse(const juce::File& source, const juce::File& destination, const Wave& response)
{
    std::error_code error;
    if (source == destination || std::filesystem::equivalent(namWavePath(source), namWavePath(destination), error))
        return juce::Result::fail("Choose a different file to keep the original training WAV.");
    if (response.rate != namV3SampleRate || response.left.empty() || !response.right.empty())
        return juce::Result::fail("Expected a mono 48 kHz hardware response.");

    const juce::TemporaryFile temporary(destination);
    juce::WavAudioFormat format;
    const auto options = juce::AudioFormatWriterOptions{}.withSampleRate(response.rate).withNumChannels(1).withBitsPerSample(24);
    const auto written = writeAudioFile(temporary.getFile(), format, options, [&response](juce::AudioFormatWriter& writer)
    {
        constexpr std::size_t chunkSize = 16384;
        for (std::size_t offset = 0; offset < response.left.size(); offset += chunkSize)
        {
            if (audioFileJobCancelled())
                return juce::Result::fail("Saving was canceled.");
            const float* channels[] { response.left.data() + offset };
            const auto frames = static_cast<int>(std::min(chunkSize, response.left.size() - offset));
            if (!writer.writeFromFloatArrays(channels, 1, frames))
                return juce::Result::fail("Could not write the hardware response.");
        }
        return juce::Result::ok();
    });
    if (written.failed())
        return written;
    if (audioFileJobCancelled())
        return juce::Result::fail("Saving was canceled.");
    return temporary.overwriteTargetFileWithTemporary() ? juce::Result::ok() : juce::Result::fail("Could not publish the response WAV.");
}
} // namespace cyfrin
