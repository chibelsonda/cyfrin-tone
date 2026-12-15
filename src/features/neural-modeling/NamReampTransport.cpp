#include "features/neural-modeling/NamReampTransport.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace cyfrin
{
bool NamReampTransport::start(NamReampTake&& prepared, int inputIndex, int outputIndex, float sendGain) noexcept
{
    if (take || inputIndex < 0 || outputIndex < 0 || !std::isfinite(sendGain) || sendGain <= 0.0f || sendGain > 1.0f
        || prepared.source.left.empty() || !prepared.source.right.empty() || !prepared.response.right.empty()
        || prepared.source.rate != prepared.response.rate || prepared.source.left.size() != prepared.response.left.size())
        return false;

    take.emplace(std::move(prepared));
    position = 0;
    peak = 0.0f;
    input = inputIndex;
    output = outputIndex;
    gain = sendGain;
    state = State::recording;
    return true;
}

void NamReampTransport::interrupt() noexcept
{
    if (state == State::recording)
        state = State::interrupted;
}

void NamReampTransport::deviceChanged() noexcept
{
    interrupt();
    ++revision;
}

NamReampTransport::Progress NamReampTransport::progress() const noexcept
{
    return { state, position, take ? take->source.left.size() : 0, peak };
}

std::optional<NamReampTake> NamReampTransport::takeFinished() noexcept
{
    if (state == State::recording)
        return std::nullopt;
    state = State::idle;
    return std::exchange(take, std::nullopt);
}

bool NamReampTransport::process(const float* const* inputs, int inputCount, float* const* outputs,
                                int outputCount, int frames) noexcept
{
    if (state != State::recording || frames <= 0)
        return false;

    const auto* returned = inputs != nullptr && input < inputCount ? inputs[input] : nullptr;
    auto* send = outputs != nullptr && output < outputCount ? outputs[output] : nullptr;
    if (returned == nullptr || send == nullptr)
        interrupt();
    else
    {
        const auto count = std::min(static_cast<std::size_t>(frames), take->source.left.size() - position);
        // Read the entire return slice first. Some devices can reuse memory between input and output buffers.
        std::copy_n(returned, count, take->response.left.data() + position);
        for (std::size_t i = 0; i < count; ++i)
        {
            if (!std::isfinite(take->response.left[position + i]))
            {
                interrupt();
                break;
            }
            peak = std::max(peak, std::abs(take->response.left[position + i]));
        }
        if (state == State::recording)
        {
            for (std::size_t i = 0; i < count; ++i)
                send[i] = take->source.left[position + i] * gain;
            std::fill(send + count, send + frames, 0.0f);
            position += count;
            if (position == take->source.left.size())
                state = State::complete;
        }
    }

    for (int i = 0; outputs != nullptr && i < outputCount; ++i)
        if (outputs[i] != nullptr && (state == State::interrupted || i != output))
            std::fill_n(outputs[i], frames, 0.0f);
    return true;
}
} // namespace cyfrin
