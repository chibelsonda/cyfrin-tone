#include "infrastructure/devices/AudioFileWriter.h"

#include <algorithm>

namespace cyfrin
{
namespace
{
/// WAV and FLAC encoders can write headers in their destructors. The stream outlives
/// those writes and synchronizes the final bytes before the underlying handle closes.
class CheckedOutputStream final : public juce::FileOutputStream
{
public:
    /// Keep the file worker's result alive even if the owner of a pending stem moves.
    CheckedOutputStream(const juce::File& file, std::shared_ptr<AudioOutputStatus> result)
        : FileOutputStream(file), status(std::move(result)) {}
    /// A base FileOutputStream destructor only drains its buffer. Check the explicit sync here.
    ~CheckedOutputStream() override { flush(); }

    /// Retain the extent across backward seeks to the header.
    bool write(const void* data, std::size_t bytes) override
    {
        const auto ok = FileOutputStream::write(data, bytes);
        status->ok &= ok && getStatus().wasOk();
        status->size = std::max(status->size, getPosition());
        return ok;
    }

    /// Seeking may flush buffered payload. Preserve that error even when the seek succeeds.
    bool setPosition(juce::int64 position) override
    {
        const auto ok = FileOutputStream::setPosition(position);
        status->ok &= ok && getStatus().wasOk();
        return ok;
    }

    /// Make a failed storage synchronization visible after the encoder releases its stream.
    void flush() override
    {
        FileOutputStream::flush();
        status->ok &= getStatus().wasOk();
    }

private:
    std::shared_ptr<AudioOutputStatus> status;
};
} // namespace

std::unique_ptr<juce::FileOutputStream> openCheckedAudioStream(const juce::File& file,
                                                              std::shared_ptr<AudioOutputStatus> status)
{
    return std::make_unique<CheckedOutputStream>(file, std::move(status));
}

bool audioFileJobCancelled()
{
    const auto* job = juce::ThreadPoolJob::getCurrentThreadPoolJob();
    return job != nullptr && job->shouldExit();
}

juce::Result writeAudioFile(const juce::File& destination, juce::AudioFormat& format,
                          const juce::AudioFormatWriterOptions& options,
                          const std::function<juce::Result(juce::AudioFormatWriter&)>& write)
{
    const auto status = std::make_shared<AudioOutputStatus>();
    auto output = openCheckedAudioStream(destination, status);
    if (output->failedToOpen())
        return output->getStatus();

    std::unique_ptr<juce::OutputStream> stream = std::move(output);
    auto writer = format.createWriterFor(stream, options);
    if (!writer)
        return juce::Result::fail("The encoder could not start at this sample rate.");

    const auto result = write(*writer);
    writer.reset();
    if (result.failed())
        return result;
    if (!status->ok || destination.getSize() != status->size)
        return juce::Result::fail("Could not finish writing " + destination.getFileName());
    return juce::Result::ok();
}

} // namespace cyfrin
