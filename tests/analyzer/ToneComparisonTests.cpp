#include "core/serialization/Wave.h"
#include "features/analyzer/ToneComparison.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <numbers>
#include <stdexcept>

namespace
{
using namespace cyfrin;

void expect(bool condition, const char* message)
{
    if (!condition)
        throw std::runtime_error(message);
}

Wave sine(unsigned rate, double amplitude, bool stereo = false)
{
    Wave wave { rate, std::vector<float>(rate * 2), {} };
    for (std::size_t i = 0; i < wave.left.size(); ++i)
        wave.left[i] = static_cast<float>(amplitude * std::sin(2.0 * std::numbers::pi * i * 997.0 / rate));
    if (stereo)
    {
        wave.right = wave.left;
        for (auto& sample : wave.right)
            sample = -sample;
    }
    return wave;
}

double peak(const std::vector<float>& samples)
{
    return *std::max_element(samples.begin(), samples.end());
}

void checkTarget(unsigned rate, bool stereo)
{
    auto before = sine(rate, 0.75, stereo);
    auto after = sine(rate, 0.04, stereo);
    const auto levels = matchToneComparisonLevel(before, after, rate * 2);
    expect(std::abs(levels.beforeLufs + 23.0) < 0.025 && std::abs(levels.afterLufs + 23.0) < 0.025,
           "Matching did not reach the requested loudness");
    // A full-scale 997 Hz sine reads about -3.01 LUFS in mono and 0 LUFS with two equal channels.
    const auto expectedPeak = std::pow(10.0, (stereo ? -23.0 : -19.99) / 20.0);
    expect(std::abs(peak(before.left) - expectedPeak) < 0.0007
               && std::abs(peak(after.left) - expectedPeak) < 0.0007,
           "K-weighted loudness did not match the expected sine level");
    if (stereo)
        expect(before.left[100] == -before.right[100] && after.left[100] == -after.right[100],
               "Loudness matching changed the stereo relationship");
}

void checkTailHeadroom()
{
    auto before = sine(48000, 0.001);
    auto after = sine(48000, 0.1);
    before.left.back() = 0.9f;
    const auto levels = matchToneComparisonLevel(before, after, 48000);
    const auto peakCeiling = std::pow(10.0, -1.0 / 20.0);
    expect(std::abs(before.left.back() - peakCeiling) < 1.0e-6 && levels.beforeLufs < -60.0,
           "The tail peak did not constrain the listening level");
    expect(std::abs(levels.beforeLufs - levels.afterLufs) < 0.05, "Headroom limited only one clip");
    expect(std::abs(after.left[100] - before.left[100]) < 1.0e-7, "The phrases have different playback gain");
}

void checkSilentPhrase()
{
    auto before = sine(48000, 0.25);
    auto after = before;
    const auto sample = before.left[100];
    std::fill_n(after.left.begin(), 48000, 0.0f);
    try
    {
        matchToneComparisonLevel(before, after, 48000);
    }
    catch (const std::runtime_error&)
    {
        expect(before.left[100] == sample, "A failed match modified the other clip");
        return;
    }
    throw std::runtime_error("A silent phrase with an audible tail was accepted");
}
} // namespace

int main()
{
    try
    {
        checkTarget(44100, false);
        checkTarget(48000, true);
        checkTarget(96000, true);
        checkTailHeadroom();
        checkSilentPhrase();
    }
    catch (const std::exception& error)
    {
        std::cerr << error.what() << '\n';
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}
