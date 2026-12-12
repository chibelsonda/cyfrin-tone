#include "infrastructure/devices/AudioFileWriter.h"

#include <algorithm>

namespace cyfrin
{
namespace
{
struct OutputStatus
{
    bool ok = true;
    juce::int64 size = 0;
};

// FLAC finishes in the writer destructor. Keep I/O status available after it closes the stream.
class CheckedOutputStream final : public juce::FileOutputStream
{
public:
    CheckedOutputStream(const juce::File& file, OutputStatus& result) : FileOutputStream(file), status(result) {}
    ~CheckedOutputStream() override { flush(); }

    bool write(const void* data, std::size_t bytes) override
    {
        const auto ok = FileOutputStream::write(data, bytes);
        status.ok &= ok;
        status.size = std::max(status.size, getPosition());
        return ok;
    }

    bool setPosition(juce::int64 position) override
    {
        const auto ok = FileOutputStream::setPosition(position);
        status.ok &= ok;
        return ok;
    }

    void flush() override
    {
        FileOutputStream::flush();
        status.ok &= getStatus().wasOk();
    }

private:
    OutputStatus& status;
};
} // namespace

bool audioFileJobCancelled()
{
    const auto* job = juce::ThreadPoolJob::getCurrentThreadPoolJob();
    return job != nullptr && job->shouldExit();
}

juce::Result writeAudioFile(const juce::File& destination, juce::AudioFormat& format,
                          const juce::AudioFormatWriterOptions& options,
                          const std::function<juce::Result(juce::AudioFormatWriter&)>& write)
{
    OutputStatus status;
    auto output = std::make_unique<CheckedOutputStream>(destination, status);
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
    if (!status.ok || destination.getSize() != status.size)
        return juce::Result::fail("Could not finish writing " + destination.getFileName());
    return juce::Result::ok();
}

} // namespace cyfrin
