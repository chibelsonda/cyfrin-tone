#include "core/serialization/Wave.h"
#include "features/analyzer/ToneReference.h"

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <numbers>
#include <numeric>
#include <stdexcept>
#include <vector>

namespace
{
constexpr unsigned rate = 48000;

void expect(bool condition, const char* message)
{
    if (!condition)
        throw std::runtime_error(message);
}

template <class Analyse>
void expectRejected(Analyse analyse, const char* message)
{
    try
    {
        analyse();
    }
    catch (const std::runtime_error&)
    {
        return;
    }
    throw std::runtime_error(message);
}

float tone(std::size_t frame, unsigned sampleRate, double hz, float amplitude)
{
    return amplitude * static_cast<float>(std::sin(2.0 * std::numbers::pi * hz * static_cast<double>(frame) / sampleRate));
}

void checkRangeAndStereo()
{
    cyfrin::Wave audio { rate, std::vector<float>(2 * rate), std::vector<float>(2 * rate) };
    for (std::size_t i = 0; i < audio.left.size(); ++i)
    {
        audio.left[i] = tone(i, rate, i < rate ? 187.5 : 3000.0, 0.5f);
        audio.right[i] = i < rate ? -audio.left[i] : audio.left[i];
    }

    const auto low = cyfrin::analyzeToneReferenceRange(audio, 0.0, 1.0);
    const auto high = cyfrin::analyzeToneReferenceRange(audio, 1.0, 2.0);
    expect(low.firstFrame == 0 && high.firstFrame == rate && low.frameCount == rate && high.frameCount == rate,
           "The selected range used incorrect frame boundaries");
    expect(low.stereo && low.bandEnergyFractions[1] > 0.96 && high.bandEnergyFractions[4] > 0.99,
           "Spectral analysis used the wrong range or canceled opposite-polarity audio");
    expect(std::abs(low.strongestHz - 187.5) < 0.5 && std::abs(high.centroidHz - 3000.0) < 3,
           "The spectrum did not identify the known frequencies");
    expect(std::abs(std::accumulate(low.bandEnergyFractions.begin(), low.bandEnergyFractions.end(), 0.0) - 1.0) < 1.0e-7,
           "Band energy did not normalize");
    expect(low.stereoCorrelation < -0.9999 && low.sideEnergyFraction > 0.9999
           && high.stereoCorrelation > 0.9999 && high.sideEnergyFraction < 0.0001,
           "Stereo analysis did not distinguish wide and centred signals");
    expect(std::abs(low.peakDbfs + 6.0206) < 0.01 && std::abs(low.rmsDbfs + 9.0309) < 0.01
           && std::abs(low.crestDb - 3.0103) < 0.01 && low.fullScaleFrames == 0,
           "Level readings did not match the known sine level");
}

void checkDynamicsAndValidation()
{
    cyfrin::Wave audio { rate, std::vector<float>(rate), {} };
    for (std::size_t i = 0; i < audio.left.size(); ++i)
        audio.left[i] = tone(i, rate, 1000.0, i < rate / 2 ? 0.1f : 0.4f);
    audio.left[0] = 1.0f;
    const auto profile = cyfrin::analyzeToneReference(audio);
    expect(!profile.stereo && profile.fullScaleFrames == 1 && std::abs(profile.dynamicSpreadDb - 12.0412) < 0.05,
           "Dynamic spread or full-scale frame count did not match the test signal");

    expectRejected([&] { cyfrin::analyzeToneReferenceRange(audio, 0.7, 0.6); }, "A reversed range was accepted");
    expectRejected([&] { cyfrin::analyzeToneReferenceRange(audio, 0.5, 1.1); }, "A range past the audio was accepted");
    expectRejected([&] { cyfrin::analyzeToneReferenceRange(audio, 0.0, 0.000001); }, "An empty selection was accepted");
    audio.left[0] = std::numeric_limits<float>::quiet_NaN();
    expectRejected([&] { cyfrin::analyzeToneReference(audio); }, "A nonfinite reference sample was accepted");
    expectRejected([&] { cyfrin::analyzeToneReference({ rate, std::vector<float>(rate), {} }); },
                   "A silent reference was accepted");

    constexpr unsigned lowRate = 22050;
    cyfrin::Wave longFile { lowRate, std::vector<float>(61 * lowRate), {} };
    for (std::size_t i = 60 * lowRate; i < longFile.left.size(); ++i)
        longFile.left[i] = tone(i, lowRate, 440.0, 0.4f);
    expectRejected([&] { cyfrin::analyzeToneReference(longFile); }, "A range over 60 seconds was accepted");
    const auto passage = cyfrin::analyzeToneReferenceRange(longFile, 60.0, 61.0);
    expect(passage.firstFrame == 60 * lowRate && passage.frameCount == lowRate && passage.bandEnergyFractions[2] > 0.99,
           "A valid range near the end of a longer file did not analyze");
}
} // namespace

int main()
{
    try
    {
        checkRangeAndStereo();
        checkDynamicsAndValidation();
    }
    catch (const std::exception& error)
    {
        std::cerr << error.what() << '\n';
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}
