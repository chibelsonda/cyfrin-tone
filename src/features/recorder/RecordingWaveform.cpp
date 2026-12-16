#include "features/recorder/RecordingWaveform.h"

#include <algorithm>

namespace cyfrin
{
void RecordingWaveform::Peaks::include(Peaks other) noexcept
{
    minimum = std::min(minimum, other.minimum);
    maximum = std::max(maximum, other.maximum);
}

void RecordingWaveform::reset(int sampleRate)
{
    const std::scoped_lock lock(mutex);
    rate = sampleRate;
    used = 0;
    frames = 0;
    partialFrames = 0;
    framesPerBin = std::max(1, rate / 100);
}

void RecordingWaveform::append(const juce::AudioBuffer<float>& audio, int start, int count, Stem dry, Stem processed,
                               std::span<const Stem> additional, Stem secondRig)
{
    const std::scoped_lock lock(mutex);
    additional = additional.first(std::min(additional.size(), bins.front().additional.size()));
    while (count > 0)
    {
        if (partialFrames == 0)
        {
            if (used == bins.size())
            {
                // Coarsen the whole take in place as it grows, keeping the full timeline in a fixed buffer.
                for (std::size_t i = 0; i < used / 2; ++i)
                {
                    auto combined = bins[2 * i];
                    combined.dry.include(bins[2 * i + 1].dry);
                    combined.processed.include(bins[2 * i + 1].processed);
                    combined.secondRig.include(bins[2 * i + 1].secondRig);
                    for (std::size_t stem = 0; stem < additional.size(); ++stem)
                        combined.additional[stem].include(bins[2 * i + 1].additional[stem]);
                    bins[i] = combined;
                }
                used /= 2;
                framesPerBin *= 2;
            }
            bins[used++] = {};
        }

        const auto step = std::min(count, framesPerBin - partialFrames);
        const auto add = [&](Stem stem, Peaks& peaks)
        {
            for (int channel = 0; channel < stem.channels; ++channel)
            {
                const auto range = audio.findMinMax(stem.firstChannel + channel, start, step);
                peaks.include({ range.getStart(), range.getEnd() });
            }
        };
        add(dry, bins[used - 1].dry);
        add(processed, bins[used - 1].processed);
        add(secondRig, bins[used - 1].secondRig);
        for (std::size_t stem = 0; stem < additional.size(); ++stem)
            add(additional[stem], bins[used - 1].additional[stem]);
        frames += step;
        partialFrames += step;
        if (partialFrames == framesPerBin)
            partialFrames = 0;
        start += step;
        count -= step;
    }
}

void RecordingWaveform::copyTo(Preview& destination) const
{
    const std::scoped_lock lock(mutex);
    destination.rate = rate;
    destination.frames = frames;
    destination.framesPerBin = framesPerBin;
    destination.bins.assign(bins.begin(), bins.begin() + static_cast<std::ptrdiff_t>(used));
}
} // namespace cyfrin
