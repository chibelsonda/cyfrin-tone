#include "features/neural-modeling/NamRateConverter.h"

#include <cassert>
#include <numbers>

namespace cyfrin
{
NamRateConverter::Kernel::Kernel(double sourcePerDestination)
    : halfWidth(static_cast<int>(std::ceil(filterHalfWidth * std::max(1.0, sourcePerDestination)))),
      taps(2 * halfWidth + 1), ringSize(taps + 2 * maxRateRatio + 4),
      coefficients(static_cast<std::size_t>((phases + 1) * taps)), history(static_cast<std::size_t>(2 * ringSize))
{
    // Widen the kernel on the faster clock so downsampling keeps the same stopband width.
    const auto cutoff = 0.88 / std::max(1.0, sourcePerDestination);
    constexpr auto pi = std::numbers::pi_v<double>;
    for (int phase = 0; phase <= phases; ++phase)
    {
        auto* row = coefficients.data() + phase * taps;
        const auto fraction = static_cast<double>(phase) / phases;
        float sum = 0.0f;
        for (int tap = 0; tap < taps; ++tap)
        {
            const auto distance = tap - halfWidth - fraction;
            const auto width = distance / halfWidth;
            if (std::abs(width) >= 1.0)
                continue;
            const auto window = 0.42 + 0.5 * std::cos(pi * width) + 0.08 * std::cos(2.0 * pi * width);
            const auto angle = pi * cutoff * distance;
            const auto sinc = angle == 0.0 ? 1.0 : std::sin(angle) / angle;
            row[tap] = static_cast<float>(cutoff * window * sinc);
            sum += row[tap];
        }
        for (int tap = 0; tap < taps; ++tap)
            row[tap] /= sum;
    }
}

void NamRateConverter::Kernel::push(Stereo sample) noexcept
{
    // Mirror the ring so the FIR reads a contiguous window even across the wrap point.
    history[static_cast<std::size_t>(writePosition)] = sample;
    history[static_cast<std::size_t>(writePosition + ringSize)] = sample;
    if (++writePosition == ringSize)
        writePosition = 0;
}

Stereo NamRateConverter::Kernel::read(double sourcePosition, std::int64_t latestFrame) const noexcept
{
    const auto centre = std::floor(sourcePosition);
    const auto back = latestFrame - static_cast<std::int64_t>(centre) + halfWidth;
    assert(back >= taps - 1 && back < ringSize);
    const auto start = (writePosition + ringSize - 1 - static_cast<int>(back)) % ringSize;
    const auto* input = history.data() + start;
    const auto phase = (sourcePosition - centre) * phases;
    const auto row = std::min(phases - 1, static_cast<int>(phase));
    const auto fraction = static_cast<float>(phase - row);
    const auto* a = coefficients.data() + row * taps;
    const auto* b = a + taps;
    Stereo result {};
    for (int tap = 0; tap < taps; ++tap)
    {
        const auto weight = a[tap] + fraction * (b[tap] - a[tap]);
        result[0] += weight * input[tap][0];
        result[1] += weight * input[tap][1];
    }
    return result;
}

NamRateConverter::NamRateConverter(double playbackRate, double captureRate)
    : hostPerCapture(playbackRate / captureRate), capturePerHost(captureRate / playbackRate),
      toCapture(hostPerCapture), toHost(capturePerHost), inputDelay(toCapture.radius() + 1),
      delay(static_cast<std::size_t>(inputDelay + std::ceil((toHost.radius() + 1) * hostPerCapture) + 1)),
      captureFrame(static_cast<std::int64_t>(std::floor(-inputDelay * capturePerHost)))
{
    assert(delay <= maximumLatency);
}

void NamRateConverter::pushInput(Stereo input) noexcept
{
    ++hostFrame;
    toCapture.push(input);
}

std::optional<Stereo> NamRateConverter::nextCaptureFrame() noexcept
{
    // Evaluate each capture frame once, when the input FIR has enough future samples.
    const auto sourcePosition = static_cast<double>(captureFrame) * hostPerCapture;
    if (sourcePosition + inputDelay > static_cast<double>(hostFrame))
        return {};
    ++captureFrame;
    return toCapture.read(sourcePosition, hostFrame);
}

void NamRateConverter::pushCaptureOutput(Stereo output) noexcept
{
    toHost.push(output);
}

Stereo NamRateConverter::output() const noexcept
{
    // The two FIRs share a clock origin. Integer host delay changes timing without changing pitch.
    const auto sourcePosition = (static_cast<double>(hostFrame) - static_cast<double>(delay)) * capturePerHost;
    return toHost.read(sourcePosition, captureFrame - 1);
}
} // namespace cyfrin
