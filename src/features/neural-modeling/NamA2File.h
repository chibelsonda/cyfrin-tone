#pragma once

#include "features/neural-modeling/NamFile.h"

#include <nlohmann/json_fwd.hpp>
#include <vector>

namespace cyfrin::nam_file
{
/// Selected A2 model and weights after validating every level of the container.
struct A2Capture
{
    NamFile::A2 architecture;
    std::vector<float> weights;
};

/** Validate an A2 WaveNet or container and select the requested variant before preparing inference.
 *  @param document Parsed NAM document for the model or container.
 *  @param rate Capture sample rate in Hz, shared by all submodels.
 *  @param size Playback preference. Standard uses the largest available model.
 *  @throws std::exception If the topology, weights, or requested variant are unsupported.
 *  @pre Call on a control or worker thread.
 */
A2Capture readA2Capture(const nlohmann::json& document, double rate, NamA2Size size);
} // namespace cyfrin::nam_file
