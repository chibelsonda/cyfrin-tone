#include "features/cabinets/CabinetModel.h"
#include "features/cabinets/CabinetGeometry.h"

#include "core/dsp/DspPrimitives.h"
#include "core/dsp/PeakingFilter.h"
#include "core/dsp/StateVariableFilter.h"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <numbers>
#include <span>

namespace cyfrin
{
namespace
{
float tailGain(std::size_t framesRemaining, double rate) noexcept
{
    return static_cast<float>(std::min(1.0, (static_cast<double>(framesRemaining) / rate) * 250.0));
}

std::vector<float> foundryImpulse(double sampleRate)
{
    if (!std::isfinite(sampleRate) || sampleRate < 8000 || sampleRate > 192000)
        sampleRate = 48000;
    const auto size = static_cast<std::size_t>(sampleRate * 0.027);
    std::vector<float> impulse(size);
    float cone = 0.0f, air = 0.0f, dc = 0.0f;
    const auto alpha = [sampleRate](double hz)
    {
        return static_cast<float>(1.0 - std::exp(-2.0 * std::numbers::pi * hz / sampleRate));
    };
    const auto coneAlpha = alpha(4700);
    const auto airAlpha = alpha(3150);
    const auto dcAlpha = alpha(60);
    constexpr std::array<double, 5> reflectionTime { 0.00048, 0.00091, 0.00166, 0.00285, 0.00455 };
    constexpr std::array<float, 5> reflectionLevel { 0.30f, -0.25f, 0.20f, -0.11f, 0.065f };
    for (std::size_t i = 0; i < size; ++i)
    {
        const auto time = static_cast<double>(i) / sampleRate;
        auto source = i == 0 ? 0.84f : 0.0f;
        for (std::size_t reflection = 0; reflection < reflectionTime.size(); ++reflection)
            if (i == static_cast<std::size_t>(std::round(reflectionTime[reflection] * sampleRate)))
                source += reflectionLevel[reflection];
        source += static_cast<float>((0.010 * std::sin(2 * std::numbers::pi * 118 * time) * std::exp(-330 * time)
                                    + 0.013 * std::sin(2 * std::numbers::pi * 920 * time) * std::exp(-560 * time))
                                     * 48000 / sampleRate);
        cone += coneAlpha * (source - cone);
        air += airAlpha * (cone - air);
        dc += dcAlpha * (air - dc);
        impulse[i] = (air - dc) * tailGain(size - i, sampleRate);
    }
    return impulse;
}

/**
 * @brief Synthesize the Redvale factory mic mix from a fitted cabinet magnitude response.
 *
 * Runs during cabinet preparation. The low resonance and high-frequency rolloff
 * come from independent filters fitted to the cab-only reference. The impulse
 * generated here contains no sampled cabinet response.
 */
std::vector<float> redvaleImpulse(double rate)
{
    constexpr double durationSeconds = 0.027;
    std::vector<float> impulse(static_cast<std::size_t>(rate * durationSeconds));
    const auto boundedHz = [rate](float hz) { return std::min(hz, static_cast<float>(rate * 0.45)); };
    using Filter = StateVariableFilter<float>;
    const auto cutoff = [rate, boundedHz](float hz, float q)
    {
        return Filter::design(static_cast<float>(prewarpFrequency(rate, boundedHz(hz))), 1.0f / q);
    };
    Filter highPass, cone, air;
    const auto highPassCoefficients = cutoff(110.0f, 1.32f);
    const auto coneCoefficients = cutoff(5500.0f, 0.524f);
    const auto airCoefficients = cutoff(8000.0f, 0.869f);
    // Center frequency in Hz, Q, and gain in dB for the speaker resonance and cancellations.
    constexpr std::array bands { std::array { 174.0f, 0.84f, 4.34f }, std::array { 505.0f, 6.0f, -2.50f },
                                 std::array { 2430.0f, 8.0f, -4.94f }, std::array { 7880.0f, 5.77f, -35.0f } };
    std::array<PeakingFilter, bands.size()> equalizers;
    for (std::size_t i = 0; i < bands.size(); ++i)
    {
        const auto [frequency, q, gain] = bands[i];
        equalizers[i].prepare(rate);
        equalizers[i].configure(PeakingFilter::design(rate, boundedHz(frequency), q, gain), true);
    }
    const auto level = dbToGain(0.43f);
    for (std::size_t frame = 0; frame < impulse.size(); ++frame)
    {
        const auto input = frame == 0 ? level : 0.0f;
        const auto response = highPass.process(input, highPassCoefficients);
        const auto direct = input - response.low - highPassCoefficients.k * response.band;
        auto sample = Stereo { air.process(cone.process(direct, coneCoefficients).low, airCoefficients).low, 0.0f };
        for (auto& equalizer : equalizers)
            sample = equalizer.process(sample);
        impulse[frame] = sample[0] * tailGain(impulse.size() - frame, rate);
    }
    return impulse;
}

void addArrival(std::span<float> impulse, double seconds, double rate, float gain)
{
    const auto arrival = seconds * rate;
    if (impulse.size() < 2 || !(arrival >= 0.0 && arrival < static_cast<double>(impulse.size() - 1)))
        return;
    const auto frame = static_cast<std::size_t>(arrival);
    const auto fraction = static_cast<float>(arrival - static_cast<double>(frame));
    impulse[frame] += gain * (1.0f - fraction);
    impulse[frame + 1] += gain * fraction;
}

std::vector<float> bedrockImpulse(double rate)
{
    std::vector<float> impulse(static_cast<std::size_t>(rate * 0.045));
    // Eight drivers in two columns, summed at one fixed virtual microphone.
    std::array<double, 8> distances {};
    std::size_t driver = 0;
    double totalWeight = 0;
    for (const auto x : { -0.145, 0.145 })
        for (const auto z : { -0.4335, -0.1445, 0.1445, 0.4335 })
        {
            const auto distance = std::hypot(x + 0.086, z - 0.142, 0.46);
            distances[driver++] = distance;
            totalWeight += 1.0 / (distance * distance);
        }
    const auto closest = *std::ranges::min_element(distances);
    for (const auto distance : distances)
    {
        const auto delay = (distance - closest) / 343.0;
        const auto weight = static_cast<float>(0.92 / (totalWeight * distance * distance));
        addArrival(impulse, delay, rate, weight);
        addArrival(impulse, delay + 0.00132, rate, 0.11f * weight);
        addArrival(impulse, delay + 0.00261, rate, -0.065f * weight);
    }

    const auto sealed = StateVariableFilter<float>::design(static_cast<float>(prewarpFrequency(rate, 38.0)), 1.23f);
    StateVariableFilter<float> enclosure;
    OnePole cone, air;
    const auto coneCorner = lowpassCoefficient(4050.0f, rate);
    const auto airCorner = lowpassCoefficient(5150.0f, rate);
    for (std::size_t i = 0; i < impulse.size(); ++i)
    {
        const auto response = enclosure.process(impulse[i], sealed);
        const auto radiated = impulse[i] - response.low - sealed.k * response.band;
        impulse[i] = air.process(cone.process(radiated, coneCorner), airCorner) * tailGain(impulse.size() - i, rate);
    }
    return impulse;
}

struct OpenBackCutoffs
{
    float cabinetEdge, cone, air, coupling;
};

void filterOpenBack(std::span<float> front, std::span<const float> secondary, double rate, OpenBackCutoffs cutoffs)
{
    OnePole cabinetEdge, cone, air, coupling;
    const auto edgeCorner = lowpassCoefficient(cutoffs.cabinetEdge, rate);
    const auto coneCorner = lowpassCoefficient(cutoffs.cone, rate);
    const auto airCorner = lowpassCoefficient(cutoffs.air, rate);
    const auto couplingCorner = lowpassCoefficient(cutoffs.coupling, rate);
    for (std::size_t i = 0; i < front.size(); ++i)
    {
        const auto radiated = front[i] + cabinetEdge.process(secondary[i], edgeCorner);
        const auto filtered = air.process(cone.process(radiated, coneCorner), airCorner);
        front[i] = (filtered - coupling.process(filtered, couplingCorner)) * tailGain(front.size() - i, rate);
    }
}

std::vector<float> brambleImpulse(double rate)
{
    std::vector<float> impulse(static_cast<std::size_t>(rate * 0.036));
    impulse.front() = 0.83f;
    addArrival(impulse, 0.00026, rate, 0.052f);
    addArrival(impulse, 0.00170, rate, 0.15f);

    // The rear of the cone radiates with opposite polarity. The baffle delays and
    // attenuates that path before it reaches the same virtual microphone.
    std::vector<float> rear(impulse.size());
    addArrival(rear, 0.00075, rate, -0.34f);
    addArrival(rear, 0.00310, rate, -0.14f);
    filterOpenBack(impulse, rear, rate, { 1900.0f, 6400.0f, 4800.0f, 66.0f });
    return impulse;
}

std::vector<float> anvilImpulse(double rate)
{
    std::vector<float> impulse(static_cast<std::size_t>(rate * 0.030));
    std::vector<float> farDriver(impulse.size());

    // Two driver centers 33 cm apart with a fixed microphone 35 cm from the baffle
    // and 10 cm toward the first driver. Align the nearer arrival to sample zero.
    const auto nearDistance = std::hypot(0.165 - 0.100, 0.35);
    const auto farDistance = std::hypot(0.165 + 0.100, 0.35);
    const auto farDelay = (farDistance - nearDistance) / 343.0;
    impulse.front() = 0.73f;
    addArrival(farDriver, farDelay, rate, static_cast<float>(0.34 * nearDistance / farDistance));
    addArrival(impulse, 0.00088, rate, -0.09f);
    addArrival(impulse, 0.00156, rate, 0.11f);

    const auto sealed = StateVariableFilter<float>::design(static_cast<float>(prewarpFrequency(rate, 92.0)), 1.12f);
    StateVariableFilter<float> enclosure;
    OnePole nearCone, farCone, air;
    const auto nearCorner = lowpassCoefficient(5750.0f, rate);
    const auto farCorner = lowpassCoefficient(3500.0f, rate);
    const auto airCorner = lowpassCoefficient(5000.0f, rate);
    for (std::size_t i = 0; i < impulse.size(); ++i)
    {
        const auto sum = nearCone.process(impulse[i], nearCorner) + farCone.process(farDriver[i], farCorner);
        const auto response = enclosure.process(sum, sealed);
        const auto radiated = sum - response.low - sealed.k * response.band;
        impulse[i] = air.process(radiated, airCorner) * tailGain(impulse.size() - i, rate);
    }
    return impulse;
}

std::vector<float> windrowImpulse(double rate)
{
    std::vector<float> impulse(static_cast<std::size_t>(rate * 0.034));

    // The drivers are 28 cm apart. The fixed microphone is 39 cm from the baffle
    // and 2.9 cm above the midpoint, so the two front arrivals are nearly aligned.
    const auto upperDistance = std::hypot(0.140 - 0.029, 0.39);
    const auto lowerDistance = std::hypot(0.140 + 0.029, 0.39);
    const auto lowerDelay = (lowerDistance - upperDistance) / 343.0;
    impulse.front() = 0.53f;
    addArrival(impulse, lowerDelay, rate, 0.44f);
    addArrival(impulse, 0.00028, rate, 0.065f);
    addArrival(impulse, 0.00166, rate, -0.08f);

    std::vector<float> rear(impulse.size());
    addArrival(rear, 0.00063, rate, -0.35f);
    addArrival(rear, lowerDelay + 0.00118, rate, -0.22f);
    addArrival(rear, 0.00285, rate, -0.07f);
    filterOpenBack(impulse, rear, rate, { 2400.0f, 6900.0f, 5600.0f, 92.0f });
    return impulse;
}

std::vector<float> kindlingImpulse(double rate)
{
    std::vector<float> impulse(static_cast<std::size_t>(rate * 0.024));
    impulse.front() = 0.84f;
    addArrival(impulse, 0.00019, rate, 0.10f);
    addArrival(impulse, 0.00061, rate, -0.083f);

    // A small sealed enclosure limits bass, while the baffle reinforces the midrange.
    const auto sealed = StateVariableFilter<float>::design(static_cast<float>(prewarpFrequency(rate, 155.0)), 1.28f);
    const auto baffle = StateVariableFilter<float>::design(static_cast<float>(prewarpFrequency(rate, 1080.0)), 0.95f);
    StateVariableFilter<float> enclosure, baffleResonance;
    OnePole cone, air;
    const auto coneCorner = lowpassCoefficient(3500.0f, rate);
    const auto airCorner = lowpassCoefficient(4020.0f, rate);
    for (std::size_t i = 0; i < impulse.size(); ++i)
    {
        const auto response = enclosure.process(impulse[i], sealed);
        const auto radiated = impulse[i] - response.low - sealed.k * response.band;
        const auto resonant = radiated + 0.45f * baffleResonance.process(radiated, baffle).band;
        impulse[i] = air.process(cone.process(resonant, coneCorner), airCorner) * tailGain(impulse.size() - i, rate);
    }
    return impulse;
}

std::vector<float> larkImpulse(double rate)
{
    std::vector<float> impulse(static_cast<std::size_t>(rate * 0.028));
    impulse.front() = 0.81f;
    addArrival(impulse, 0.00014, rate, 0.09f);
    addArrival(impulse, 0.00122, rate, 0.06f);

    // The partially covered rear attenuates the opposite-polarity paths.
    std::vector<float> rear(impulse.size());
    addArrival(rear, 0.00056, rate, -0.255f);
    addArrival(rear, 0.00197, rate, -0.105f);
    filterOpenBack(impulse, rear, rate, { 1700.0f, 5300.0f, 4650.0f, 87.0f });
    return impulse;
}

constexpr auto soundSpeed = 343.0;

struct Reflection { double seconds; float level; };
struct MicCabinet
{
    double duration, directLevel;
    OpenBackCutoffs cutoffs;
    Reflection edge, firstReflection, secondReflection;
    double rearRadiation, sealedFrequency = 0.0;
    float sealedDamping = 1.0f;
};

constexpr std::array micCabinets {
    MicCabinet { 0.027, 0.84, { 2600, 4700, 3150, 35 }, { 0.00048, 0.30f },
                 { 0.00091, -0.25f }, { 0.00166, 0.20f }, 0.0, 60.0, 1.05f },
    MicCabinet { 0.045, 0.92, { 2500, 4050, 5150, 22 }, { 0.00132, 0.11f },
                 { 0.00261, -0.065f }, { 0.004, 0.0f }, 0.0, 38.0, 1.23f },
    MicCabinet { 0.036, 0.83, { 1900, 6400, 4800, 66 }, { 0.00026, 0.052f },
                 { 0.00075, -0.34f }, { 0.00310, -0.14f }, -0.39 },
    MicCabinet { 0.030, 0.90, { 3000, 5750, 5000, 35 }, { 0.00088, -0.09f },
                 { 0.00156, 0.11f }, { 0.003, 0.0f }, 0.0, 92.0, 1.12f },
    MicCabinet { 0.034, 0.97, { 2400, 6900, 5600, 92 }, { 0.00028, 0.065f },
                 { 0.00063, -0.35f }, { 0.00118, -0.22f }, -0.36 },
    MicCabinet { 0.024, 0.84, { 3100, 3500, 4020, 40 }, { 0.00019, 0.10f },
                 { 0.00061, -0.083f }, { 0.002, 0.0f }, 0.0, 155.0, 1.28f },
    MicCabinet { 0.028, 0.81, { 1700, 5300, 4650, 87 }, { 0.00014, 0.09f },
                 { 0.00056, -0.255f }, { 0.00197, -0.105f }, -0.20 },
    MicCabinet { 0.038, 0.94, { 1900, 5850, 5200, 75 }, { 0.00042, 0.14f },
                 { 0.00078, -0.28f }, { 0.00232, -0.10f }, -0.32 },
    MicCabinet { 0.027, 0.91, { 2550, 5500, 4900, 40 }, { 0.00047, 0.16f },
                 { 0.00089, -0.23f }, { 0.00171, 0.12f }, 0.0, 110.0, 1.32f }
};
static_assert(micCabinets.size() == cabinetModels.size());

template<class Visit>
void forEachSpeaker(const SpeakerGrid& grid, Visit visit)
{
    for (int column = 0; column < grid.columns; ++column)
        for (int row = 0; row < grid.rows; ++row)
            visit(grid.x(column), grid.z(row));
}

void filterMicCabinet(std::span<float> impulse, std::span<const float> reflected, double rate,
                      const MicCabinet& cabinet, bool room = false)
{
    auto cutoffs = cabinet.cutoffs;
    if (room)
        cutoffs.cabinetEdge = 3600.0f;
    filterOpenBack(impulse, reflected, rate, cutoffs);
    if (cabinet.sealedFrequency > 0.0)
    {
        const auto tuning = static_cast<float>(prewarpFrequency(rate, cabinet.sealedFrequency));
        const auto sealed = StateVariableFilter<float>::design(tuning, cabinet.sealedDamping);
        StateVariableFilter<float> enclosure;
        for (std::size_t i = 0; i < impulse.size(); ++i)
        {
            const auto response = enclosure.process(impulse[i], sealed);
            impulse[i] = (impulse[i] - response.low - sealed.k * response.band) * tailGain(impulse.size() - i, rate);
        }
    }
}

/// Model driver paths, pickup direction, and reflections for the selected close mic.
std::vector<float> closeMicImpulse(double rate, CabinetModel model, CabinetMicrophone microphone,
                                   CabinetMicAdjustment adjustment)
{
    const auto& cabinet = micCabinets[index(model)];
    std::vector<float> impulse(static_cast<std::size_t>(rate * cabinet.duration));
    std::vector<float> rear(impulse.size());

    const auto [depth, horizontalOffset, height, aimOffset, pickup] = adjustedCabinetMicPlacement(model, microphone, adjustment);
    const auto directional = pickup != MicPickup::omni;
    const auto ribbon = pickup == MicPickup::figureEight;
    const auto condenser = microphone == CabinetMicrophone::folioC1 || microphone == CabinetMicrophone::folioC1OnAxis;
    const auto aimLength = std::hypot(aimOffset, depth);
    constexpr auto wallOffset = 0.55;
    constexpr auto wallReflection = 0.62;
    constexpr auto diaphragmDiameter = 0.022;
    struct DriverPath { double distance, weight, reflectedDistance, reflectedWeight, coneDelay, apertureDelay; };
    const auto& grid = cabinetSpeakerGrids[index(model)];
    std::vector<DriverPath> paths;
    paths.reserve(static_cast<std::size_t>(grid.columns * grid.rows));
    auto nominalAdjustment = adjustment;
    nominalAdjustment.angleDegrees = 0;
    const auto nominalAim = adjustedCabinetMicPlacement(model, microphone, nominalAdjustment).aimOffset;
    const auto nominalAimLength = std::hypot(nominalAim, depth);
    double totalWeight = 0.0, omnidirectionalWeight = 0.0;
    forEachSpeaker(grid, [&](double x, double z)
    {
        const auto dx = x + horizontalOffset;
        const auto dz = z - height;
        const auto distance = std::hypot(dx, dz, depth);
        const auto onAxis = depth / distance;
        auto weight = onAxis * onAxis / distance;
        const auto beforePickup = weight;
        auto& path = paths.emplace_back();
        if (model != CabinetModel::crossbeam)
            path.coneDelay = 0.7 * grid.radius * std::hypot(dx, dz) / (distance * soundSpeed);
        if (directional)
        {
            const auto direction = (depth * depth + dx * aimOffset) / (aimLength * distance);
            weight *= ribbon ? direction : 0.5 * (1.0 + direction);
            if (condenser)
            {
                // Approximate the arrival spread by sampling two points
                // across the diaphragm for an oblique wave.
                const auto across = std::sqrt(std::max(0.0, 1.0 - direction * direction));
                path.apertureDelay = diaphragmDiameter * across / soundSpeed;
            }
        }
        path.distance = distance;
        path.weight = weight;
        if (ribbon)
        {
            // Mirror the speaker across a wall behind the mic. This path
            // arrives at the ribbon's rear lobe with the opposite polarity.
            const auto reflectedDepth = depth + 2.0 * wallOffset;
            const auto reflectedDistance = std::hypot(dx, dz, reflectedDepth);
            const auto speakerCosine = reflectedDepth / reflectedDistance;
            const auto ribbonCosine = (dx * aimOffset - reflectedDepth * depth) / (aimLength * reflectedDistance);
            path.reflectedDistance = reflectedDistance;
            path.reflectedWeight = wallReflection * speakerCosine * speakerCosine * ribbonCosine / reflectedDistance;
        }
        // Normalize independently of the edited angle so its pickup loss remains audible on single-driver cabinets.
        if (adjustment.angleDegrees != 0 && directional)
        {
            const auto nominalDirection = (depth * depth + dx * nominalAim) / (nominalAimLength * distance);
            totalWeight += beforePickup * (ribbon ? nominalDirection : 0.5 * (1.0 + nominalDirection));
        }
        else
            totalWeight += weight;
        omnidirectionalWeight += beforePickup;
    });
    if (adjustment != CabinetMicAdjustment {})
        totalWeight = std::max(totalWeight, 0.1 * omnidirectionalWeight);
    const auto closest = std::ranges::min_element(paths, {}, &DriverPath::distance)->distance;
    for (const auto& path : paths)
    {
        const auto delay = (path.distance - closest) / soundSpeed;
        const auto weight = static_cast<float>(cabinet.directLevel * path.weight / totalWeight);
        // Approximate the oblique path spread across the speaker cone before
        // applying the smaller spread across the condenser diaphragm.
        const auto addDirect = [&](double time, float level)
        {
            if (path.coneDelay > 0.0)
            {
                addArrival(impulse, time, rate, 0.75f * level);
                addArrival(impulse, time + path.coneDelay, rate, 0.25f * level);
            }
            else
                addArrival(impulse, time, rate, level);
        };
        if (condenser)
        {
            addDirect(delay, 0.5f * weight);
            addDirect(delay + path.apertureDelay, 0.5f * weight);
        }
        else
            addDirect(delay, weight);
        const auto reflected = [&](double seconds, float level)
        {
            const auto distanceGain = directional
                ? static_cast<float>(path.distance / (path.distance + seconds * soundSpeed)) : 1.0f;
            return level * weight * distanceGain;
        };
        addArrival(impulse, delay + cabinet.edge.seconds, rate, reflected(cabinet.edge.seconds, cabinet.edge.level));
        for (const auto pathReflection : { cabinet.firstReflection, cabinet.secondReflection })
            addArrival(rear, delay + pathReflection.seconds, rate, reflected(pathReflection.seconds, pathReflection.level));
        if (ribbon)
            addArrival(impulse, (path.reflectedDistance - closest) / soundSpeed, rate,
                       static_cast<float>(cabinet.directLevel * path.reflectedWeight / totalWeight));
    }
    filterMicCabinet(impulse, rear, rate, cabinet);
    if (ribbon)
    {
        OnePole element;
        const auto cutoff = lowpassCoefficient(4500.0f, rate);
        for (auto& sample : impulse)
            sample = element.process(sample, cutoff);
    }
    else if (condenser)
    {
        // A broad, damped headbasket resonance adds a small presence lift.
        StateVariableFilter<float> headbasket;
        const auto resonance = std::min(6300.0, 0.42 * rate);
        const auto response = StateVariableFilter<float>::design(static_cast<float>(prewarpFrequency(rate, resonance)), 1.42f);
        for (auto& sample : impulse)
            sample += 0.5f * headbasket.process(sample, response).band;
    }
    return impulse;
}

/// Render the Room 41 image sources, optionally retaining the direct microphone path.
std::vector<float> roomMicImpulse(double rate, CabinetModel model, MicPlacement placement, bool includeDirect)
{
    std::vector<float> impulse(static_cast<std::size_t>(rate * 0.058));
    std::vector<float> reflected(impulse.size());

    // Metres measured from the baffle and the midpoint of the speaker grid.
    // Mirror the receiver so normal incidence and rear radiation are evaluated
    // in the actual departure direction from each speaker.
    using Point = std::array<double, 3>;
    const Point microphone { -placement.horizontalOffset, placement.depth, placement.height };
    struct Boundary { std::size_t axis; double position, reflection; };
    const auto& grid = cabinetSpeakerGrids[index(model)];
    const auto floor = grid.z(0) < -0.35 ? grid.z(0) - 0.22 : -0.35;
    const std::array boundaries {
        Boundary { 0, -2.00, 0.42 }, Boundary { 0, 2.20, 0.37 },
        Boundary { 1, -0.72, 0.56 }, Boundary { 1, 4.08, 0.31 },
        Boundary { 2, floor, 0.55 }, Boundary { 2, 2.30, 0.33 }
    };
    const auto mirror = [](Point point, Boundary boundary)
    {
        auto& coordinate = point[boundary.axis];
        coordinate = 2.0 * boundary.position - coordinate;
        return point;
    };
    const auto distanceTo = [](Point point, double x, double z)
    {
        return std::hypot(point[0] - x, point[1], point[2] - z);
    };

    const auto& cabinet = micCabinets[index(model)];
    const auto driveLevel = 0.88 / (grid.columns * grid.rows);
    // A selected room mic aligns to its direct sound. The independent return retains the
    // acoustic travel time of each reflection relative to the cabinet's close response.
    double origin = 0.0;
    if (includeDirect)
    {
        origin = distanceTo(microphone, grid.x(0), grid.z(0));
        forEachSpeaker(grid, [&](double x, double z) { origin = std::min(origin, distanceTo(microphone, x, z)); });
    }

    forEachSpeaker(grid, [&](double x, double z)
    {
        const auto addPath = [&](std::span<float> destination, Point receiver, double reflection)
        {
            const auto distance = distanceTo(receiver, x, z);
            const auto cosine = receiver[1] / distance;
            const auto directionGain = receiver[1] >= 0.0 ? 1.0 : cabinet.rearRadiation;
            const auto gain = driveLevel * directionGain * (0.24 + 0.76 * cosine * cosine) * reflection / distance;
            addArrival(destination, (distance - origin) / soundSpeed, rate, static_cast<float>(gain));
        };
        if (includeDirect)
            addPath(impulse, microphone, 1.0);
        for (std::size_t i = 0; i < boundaries.size(); ++i)
        {
            const auto first = boundaries[i];
            const auto image = mirror(microphone, first);
            addPath(reflected, image, first.reflection);
            for (std::size_t j = i + 1; j < boundaries.size(); ++j)
            {
                const auto second = boundaries[j];
                if (first.axis != second.axis)
                    addPath(reflected, mirror(image, second), first.reflection * second.reflection);
            }
        }
    });

    // Boundary losses soften the reflected arrivals before the speaker response.
    filterMicCabinet(impulse, reflected, rate, cabinet, true);
    return impulse;
}

/// Limit impulse generation to the engine's supported rates in Hz.
double impulseRate(double rate) noexcept
{
    return std::isfinite(rate) && rate >= 8000 && rate <= 192000 ? rate : 48000;
}
} // namespace

std::vector<float> cabinetImpulse(double sampleRate, CabinetModel model, CabinetMicrophone microphone,
                                  CabinetMicAdjustment adjustment)
{
    sampleRate = impulseRate(sampleRate);
    if (microphone != CabinetMicrophone::factory && supportsCabinetMicrophone(model, microphone))
    {
        if (!validCabinetMicAdjustment(model, microphone, adjustment))
            adjustment = {};
        const auto placement = adjustedCabinetMicPlacement(model, microphone, adjustment);
        return placement.pickup == MicPickup::omni ? roomMicImpulse(sampleRate, model, placement, true)
                                                   : closeMicImpulse(sampleRate, model, microphone, adjustment);
    }
    switch (model)
    {
        case CabinetModel::bedrock: return bedrockImpulse(sampleRate);
        case CabinetModel::bramble: return brambleImpulse(sampleRate);
        case CabinetModel::anvil: return anvilImpulse(sampleRate);
        case CabinetModel::windrow: return windrowImpulse(sampleRate);
        case CabinetModel::kindling: return kindlingImpulse(sampleRate);
        case CabinetModel::lark: return larkImpulse(sampleRate);
        case CabinetModel::crossbeam: return closeMicImpulse(sampleRate, model, CabinetMicrophone::factory, {});
        case CabinetModel::redvale: return redvaleImpulse(sampleRate);
        case CabinetModel::foundry: return foundryImpulse(sampleRate);
    }
    return foundryImpulse(sampleRate);
}

std::vector<float> cabinetRoomImpulse(double sampleRate, CabinetModel model)
{
    if (index(model) >= cabinetModels.size())
        return {};
    return roomMicImpulse(impulseRate(sampleRate), model, cabinetMicPlacement(model, CabinetMicrophone::room41), false);
}

std::string encodeCabinetMicAdjustment(CabinetMicAdjustment adjustment)
{
    return std::to_string(adjustment.lateralMm) + "," + std::to_string(adjustment.depthMm)
        + "," + std::to_string(adjustment.angleDegrees);
}

std::optional<CabinetMicAdjustment> decodeCabinetMicAdjustment(std::string_view text, CabinetModel model,
                                                              CabinetMicrophone microphone) noexcept
{
    if (text.empty() || text.size() > 24)
        return std::nullopt;
    CabinetMicAdjustment adjustment;
    const auto fields = std::array { &adjustment.lateralMm, &adjustment.depthMm, &adjustment.angleDegrees };
    const auto* next = text.data();
    const auto* end = next + text.size();
    for (const auto field : fields)
    {
        if (next == end)
            return std::nullopt;
        const auto [stop, error] = std::from_chars(next, end, *field);
        if (error != std::errc())
            return std::nullopt;
        if (field == fields.back())
        {
            if (stop != end)
                return std::nullopt;
        }
        else if (stop == end || *stop != ',')
            return std::nullopt;
        next = stop == end ? stop : stop + 1;
    }
    return validCabinetMicAdjustment(model, microphone, adjustment) ? std::optional { adjustment } : std::nullopt;
}
} // namespace cyfrin
