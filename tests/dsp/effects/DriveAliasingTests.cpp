#include "TestSuites.h"
#include "TestSupport.h"

#include "features/effects/drive/BritishDistortion.h"
#include "features/effects/drive/MetalDistortion.h"
#include "features/effects/drive/ModernDistortion.h"
#include "features/effects/drive/SiliconFuzz.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <numbers>

namespace cyfrin::test
{
namespace
{
template<class Pedal>
void verifyAliasResidue(Param drive, double maximumDb, const char* message)
{
    constexpr auto rate = 48000u;
    constexpr auto frequency = 7001u;
    Pedal pedal;
    pedal.prepare(rate);
    auto settings = defaults();
    settings[index(drive)] = 100.0f;
    pedal.configure(settings, true);

    double power = 0, dc = 0;
    std::array<std::complex<double>, (rate / 2) / frequency> harmonics {};
    for (unsigned i = 0; i < 2 * rate; ++i)
    {
        const auto phase = 2.0 * std::numbers::pi * frequency * i / rate;
        const auto output = static_cast<double>(pedal.process({ static_cast<float>(0.25 * std::sin(phase)), 0.0f })[0]);
        if (i < rate)
            continue;
        power += output * output;
        dc += output;
        for (std::size_t h = 0; h < harmonics.size(); ++h)
            harmonics[h] += output * std::polar(1.0, -static_cast<double>(h + 1) * phase);
    }
    auto wantedPower = dc * dc;
    for (const auto harmonic : harmonics)
        wantedPower += 2 * std::norm(harmonic);
    const auto residue = std::max(0.0, 1.0 - wantedPower / (power * rate));
    expect(std::isfinite(power) && power > 0.001 && residue < std::pow(10.0, maximumDb / 10.0), message);
}
} // namespace

void runDriveAliasingTests()
{
    verifyAliasResidue<MetalDistortion>(Param::metalDrive, -27.0, "Slagline high-drive alias residue regressed");
    verifyAliasResidue<BritishDistortion>(Param::britishDrive, -30.0, "Redcrest high-drive alias residue regressed");
    verifyAliasResidue<ModernDistortion>(Param::modernDrive, -28.0, "Gravemark high-drive alias residue regressed");
    verifyAliasResidue<SiliconFuzz>(Param::siliconFuzzDrive, -26.0, "Quill high-fuzz alias residue regressed");
}
} // namespace cyfrin::test
