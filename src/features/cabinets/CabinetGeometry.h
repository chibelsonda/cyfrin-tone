#pragma once

#include "features/cabinets/CabinetModel.h"

#include <algorithm>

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
    SpeakerGrid { 2, 2, 0.29, 0.29, 0.1270 }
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
} // namespace cyfrin
