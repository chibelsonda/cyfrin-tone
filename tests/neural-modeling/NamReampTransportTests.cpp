#include "TestSupport.h"
#include "features/neural-modeling/NamCaptureCheck.h"
#include "features/neural-modeling/NamReampCheck.h"
#include "features/neural-modeling/NamReampTransport.h"

#include <array>
#include <cmath>

namespace
{
using namespace cyfrin;
using cyfrin::test::expect;

/// Create a short stand-in for the prepared training file and equally sized memory return.
NamReampTake prepared()
{
    return { { 48000, { 0.4f, -0.3f, 0.2f, 0.1f, -0.2f }, {} }, { 48000, std::vector<float>(5), {} } };
}

/// Exercise routing, the partial final block, and the exact raw return delivered to the file worker.
void checkCompleteTake()
{
    NamReampTransport capture;
    expect(capture.start(prepared(), 1, 2, 0.5f), "Arm the selected send and return channels");
    const std::array ignore { 0.1f, 0.2f, 0.3f };
    const std::array returned { -0.9f, 0.4f, 0.5f };
    const float* const inputs[] { ignore.data(), returned.data() };
    std::array left { 1.0f, 1.0f, 1.0f }, right = left, send = left;
    float* const outputs[] { left.data(), right.data(), send.data() };
    expect(capture.process(inputs, 2, outputs, 3, 3), "Capture owns the first block");
    expect(send == std::array { 0.2f, -0.15f, 0.1f } && left == std::array<float, 3> {} && right == left,
           "Send at the requested gain on just the selected port");
    expect(capture.progress().frames == 3 && capture.progress().peak == 0.9f && !capture.takeFinished(),
           "Publish progress without moving an unfinished return");
    expect(capture.process(inputs, 2, outputs, 3, 3), "Capture owns the final block");
    expect(send == std::array { 0.05f, -0.1f, 0.0f }, "Silence the remainder of a partial final block");
    expect(capture.progress().state == NamReampTransport::State::complete, "Publish completed capture");
    const auto done = capture.takeFinished();
    expect(done && done->response.left == std::vector { -0.9f, 0.4f, 0.5f, -0.9f, 0.4f }
               && done->response.left.size() == done->source.left.size(), "Preserve raw return and excitation length");
    expect(!capture.process(inputs, 2, outputs, 3, 3), "Release the audio path after the take");
}

/// Disarm safely on missing ports and reject invalid requests without sending audio.
void checkInterruptions()
{
    NamReampTransport capture;
    expect(!capture.start(prepared(), 0, 0, 1.01f), "Reject gain above unity");
    expect(capture.start(prepared(), 1, 0, 0.25f), "Arm the transport before simulating a disconnected input");
    std::array channel { 1.0f, 1.0f };
    float* const outputs[] { channel.data() };
    expect(capture.process(nullptr, 0, outputs, 1, 2) && channel == std::array<float, 2> {}, "Silence every port on input loss");
    expect(capture.progress().state == NamReampTransport::State::interrupted && capture.takeFinished().has_value(),
           "Make interrupted storage available for release off the callback");

    expect(capture.start(prepared(), 0, 0, 0.25f), "Allow a fresh capture after interruption");
    const auto revision = capture.deviceRevision();
    capture.deviceChanged();
    expect(capture.deviceRevision() != revision && !capture.process(nullptr, 0, outputs, 1, 2),
           "Stop sending and invalidate old route selections after device changes");
}

/// Exercise the rehearsal through the normal callback with a one-block delayed, attenuated virtual return.
void checkReturnRehearsal()
{
    constexpr std::size_t frames = 9 * namV3SampleRate, lead = namV3SampleRate / 2;
    Wave source { namV3SampleRate, std::vector<float>(frames), {} };
    for (std::size_t i = 6 * namV3SampleRate; i < frames; ++i)
        source.left[i] = 0.4f * std::sin(static_cast<float>(i) * 0.07f);
    auto check = prepareNamReampCheck(source);
    expect(check.source.left.size() == 4 * namV3SampleRate && check.source.left[lead] == 0.0f
        && check.source.left[lead + 3 * namV3SampleRate - 1] == 0.0f, "The return check must be four seconds with faded phrase edges");
    expect(check.source.left[lead - 1] == 0.0f && check.source.left[lead + 3 * namV3SampleRate] == 0.0f,
           "The return check must leave silence around the phrase");

    NamReampTransport transport;
    expect(transport.start(std::move(check), 0, 1, 0.5f), "Arm the check on the selected return and dedicated send");
    std::array<float, 256> hardware {}, send {}, monitor {};
    const float* const inputs[] { hardware.data() };
    float* const outputs[] { monitor.data(), send.data() };
    while (transport.process(inputs, 1, outputs, 2, static_cast<int>(send.size())))
    {
        expect(monitor == std::array<float, 256> {}, "A rehearsal leaked to the regular output");
        for (std::size_t i = 0; i < send.size(); ++i)
            hardware[i] = 0.5f * send[i];
    }
    const auto complete = transport.takeFinished();
    expect(complete.has_value(), "The rehearsal must produce a complete return for analysis");
    const auto levels = analyzeNamReampCheck(complete->response);
    using Outcome = NamReampCheck::Outcome;
    expect(levels.outcome == Outcome::signal && std::abs(levels.peak - 0.1f) < 0.001f && levels.quietRms == 0.0f,
           "Measure the expected raw return after the send and hardware gains");

    Wave background { namV3SampleRate, std::vector<float>(4 * namV3SampleRate, 0.01f), {} };
    expect(analyzeNamReampCheck(background).outcome == Outcome::lowReturn, "Stationary background is not a detected return");
    background.left[lead] = -namCaptureNearFullScale;
    expect(analyzeNamReampCheck(background).outcome == Outcome::nearFullScale, "Flag a near-full-scale peak even on a quiet return");
}
} // namespace

/** @brief Run callback routing and lifecycle regressions without opening a hardware device. */
int main()
{
    checkCompleteTake();
    checkInterruptions();
    checkReturnRehearsal();
}
