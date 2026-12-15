#pragma once

#include "features/neural-modeling/NamReampTransport.h"

namespace cyfrin
{
/// Return levels for a short rehearsal, in linear full-scale units.
struct NamReampCheck
{
    enum class Outcome { signal, lowReturn, nearFullScale };
    Outcome outcome;
    float peak, activeRms, quietRms;
};

/**
 * @brief Prepare four seconds for checking a reamp route with the normal capture transport.
 * @param excitation Previously validated mono NAM v3 signal at 48 kHz.
 * @return Three seconds of the opening guitar passage, with fades and half a second of silence on each side.
 * @throws std::runtime_error If the opening passage has no usable signal.
 * @note Prepare on a worker. The send gain is applied later by the transport, just as for a full take.
 */
NamReampTake prepareNamReampCheck(const Wave& excitation);

/**
 * @brief Measure a completed rehearsal and flag low return or near-full-scale samples.
 * @param response The raw mono 48 kHz return from prepareNamReampCheck's timeline.
 * @throws std::runtime_error If the return format or frame count differs from the rehearsal.
 * @note Run outside the audio callback. This checks levels and does not measure round-trip latency.
 */
NamReampCheck analyzeNamReampCheck(const Wave& response);
} // namespace cyfrin
