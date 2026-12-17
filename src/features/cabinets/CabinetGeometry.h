#pragma once

#include "features/cabinets/CabinetModel.h"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <utility>

namespace cyfrin
{
/// Speaker grid dimensions and baffle geometry used for placement.
struct SpeakerGrid
{
    int columns, rows;
    double spacingX, spacingZ;
    double radius;

    constexpr double x(int column) const noexcept { return (column - 0.5 * (columns - 1)) * spacingX; }
    constexpr double z(int row) const noexcept { return (row - 0.5 * (rows - 1)) * spacingZ; }
};

// Distances are in metres, relative to the centre of the driver grid.
inline constexpr std::array cabinetSpeakerGrids {
    SpeakerGrid { 2, 2, 0.34, 0.34, 0.1524 },
    SpeakerGrid { 2, 4, 0.29, 0.289, 0.1270 },
    SpeakerGrid { 1, 1, 0.0, 0.0, 0.1524 },
    SpeakerGrid { 2, 1, 0.33, 0.0, 0.1524 },
    SpeakerGrid { 1, 2, 0.0, 0.28, 0.1270 },
    SpeakerGrid { 1, 1, 0.0, 0.0, 0.1016 },
    SpeakerGrid { 1, 1, 0.0, 0.0, 0.1270 },
    SpeakerGrid { 2, 2, 0.29, 0.29, 0.1270 },
    SpeakerGrid { 2, 2, 0.34, 0.34, 0.1524 }
};
static_assert(cabinetSpeakerGrids.size() == cabinetModels.size());

/// Modeled pickup pattern used in cabinet microphone calculations.
enum class MicPickup { omni, cardioid, figureEight };
/// Geometry and pickup data corresponding to one factory mic position.
struct MicPlacement
{
    double depth, horizontalOffset, height, aimOffset;
    MicPickup pickup;
};

/// Return the placement geometry for a factory cabinet and microphone pair.
constexpr MicPlacement cabinetMicPlacement(CabinetModel model, CabinetMicrophone mic) noexcept
{
    if (model == CabinetModel::crossbeam && originalCabinetMicrophone(mic))
    {
        constexpr std::array crossbeamPlacements {
            MicPlacement { 0.41, 0.055, 0.035, 0.0, MicPickup::omni },
            MicPlacement { 0.085, 0.105, 0.145, -0.04, MicPickup::cardioid },
            MicPlacement { 0.085, 0.145, 0.145, 0.0, MicPickup::cardioid },
            MicPlacement { 0.18, 0.10, 0.145, -0.045, MicPickup::figureEight },
            MicPlacement { 0.18, -0.094, 0.145, 0.051, MicPickup::cardioid },
            MicPlacement { 1.10, -0.10, 0.21, 0.0, MicPickup::omni },
            MicPlacement { 0.25, 0.145, 0.145, 0.0, MicPickup::cardioid },
            MicPlacement { 0.25, 0.245, 0.145, 0.0, MicPickup::cardioid }
        };
        return crossbeamPlacements[index(mic)];
    }
    const auto& grid = cabinetSpeakerGrids[index(model)];
    const auto left = -grid.x(0);
    const auto top = grid.z(grid.rows - 1);
    const auto edge = std::min(0.10, 0.80 * grid.radius);
    switch (mic)
    {
        case CabinetMicrophone::coilD1: return { 0.085, left - 0.04, top, -0.04, MicPickup::cardioid };
        case CabinetMicrophone::coilD1OnAxis: return { 0.085, left, top, 0.0, MicPickup::cardioid };
        case CabinetMicrophone::weftR1: return { 0.18, left - 0.045, top, -0.045, MicPickup::figureEight };
        case CabinetMicrophone::folioC1: return { 0.18, -grid.x(grid.columns - 1) + 0.051, top, 0.051, MicPickup::cardioid };
        case CabinetMicrophone::room41: return { 1.10, 0.10, 0.21, 0.0, MicPickup::omni };
        case CabinetMicrophone::coilD1At25cm: return { 0.25, left, top, 0.0, MicPickup::cardioid };
        case CabinetMicrophone::coilD1EdgeAt25cm: return { 0.25, left + edge, top, 0.0, MicPickup::cardioid };
        case CabinetMicrophone::weftR1OnAxis: return { 0.18, left, top, 0.0, MicPickup::figureEight };
        case CabinetMicrophone::folioC1OnAxis: return { 0.18, -grid.x(grid.columns - 1), top, 0.0, MicPickup::cardioid };
        case CabinetMicrophone::room41Centered: return { 1.10, 0.0, 0.21, 0.0, MicPickup::omni };
        default: return { 0.41, 0.055, 0.035, 0.0, MicPickup::omni };
    }
}

inline constexpr auto maximumMicLateralMm = 100;
inline constexpr auto maximumMicAngleDegrees = 35;

/// Return the absolute minimum and maximum baffle distance in millimetres.
constexpr std::pair<int, int> cabinetMicDepthRange(CabinetMicrophone microphone) noexcept
{
    return microphone == CabinetMicrophone::room41 || microphone == CabinetMicrophone::room41Centered
        ? std::pair { 750, 1500 } : std::pair { 50, 350 };
}

/// Return whether this selectable position has adjustable aiming geometry.
constexpr bool cabinetMicHasAngle(CabinetMicrophone microphone) noexcept
{
    return microphone != CabinetMicrophone::factory
        && microphone != CabinetMicrophone::room41 && microphone != CabinetMicrophone::room41Centered;
}

/// Check that offsets stay within the modeled travel and preserve a positive baffle distance.
constexpr bool validCabinetMicAdjustment(CabinetModel model, CabinetMicrophone microphone,
                                        CabinetMicAdjustment adjustment) noexcept
{
    if (!supportsCabinetMicrophone(model, microphone))
        return false;
    if (microphone == CabinetMicrophone::factory)
        return adjustment == CabinetMicAdjustment {};
    const auto depth = static_cast<int>(cabinetMicPlacement(model, microphone).depth * 1000.0 + 0.5)
        + static_cast<double>(adjustment.depthMm);
    const auto [nearest, farthest] = cabinetMicDepthRange(microphone);
    const auto angleLimit = cabinetMicHasAngle(microphone) ? maximumMicAngleDegrees : 0;
    return adjustment.lateralMm >= -maximumMicLateralMm && adjustment.lateralMm <= maximumMicLateralMm
        && depth >= nearest && depth <= farthest
        && adjustment.angleDegrees >= -angleLimit && adjustment.angleDegrees <= angleLimit;
}

/// Apply bounded offsets, preserving the nominal mic aim when baffle distance changes.
inline MicPlacement adjustedCabinetMicPlacement(CabinetModel model, CabinetMicrophone microphone,
                                                CabinetMicAdjustment adjustment) noexcept
{
    if (!supportsCabinetMicrophone(model, microphone))
        return cabinetMicPlacement(CabinetModel::foundry, CabinetMicrophone::factory);
    auto placement = cabinetMicPlacement(model, microphone);
    if (!validCabinetMicAdjustment(model, microphone, adjustment) || adjustment == CabinetMicAdjustment {})
        return placement;
    const auto previousDepth = placement.depth;
    placement.depth += 0.001 * adjustment.depthMm;
    placement.horizontalOffset += 0.001 * adjustment.lateralMm;
    placement.aimOffset *= placement.depth / previousDepth;
    if (adjustment.angleDegrees != 0)
        placement.aimOffset = placement.depth * std::tan(std::atan2(placement.aimOffset, placement.depth)
            + adjustment.angleDegrees * (std::numbers::pi / 180.0));
    return placement;
}
} // namespace cyfrin
