#include "core/audio/Engine.h"

#include <algorithm>

namespace cyfrin
{
std::unique_ptr<Engine::ConvolutionAsset> Engine::makeConvolutionAsset(std::unique_ptr<ConvolutionReverb> active,
                                                                     std::size_t bank, bool reserve)
{
    active->staggerPartitions(bank, bankCount);
    auto spare = reserve ? std::make_unique<ConvolutionReverb>(*active) : nullptr;
    return std::make_unique<ConvolutionAsset>(ConvolutionAsset { std::move(active), std::move(spare) });
}

void Engine::updateConvolution(Slot slot, const Values& values, bool immediate) noexcept
{
    auto& voice = banks[bankOf(slot)].convolution;
    const auto began = voice.resource.begin();
    const auto forked = retiringTail.forked.test(index(slot));
    if (auto* replacement = voice.resource.replacement())
    {
        replacement->active->configure(values, began || immediate);
        // The detached route owns the spare and any previous IR until its release finishes.
        if (forked && retiringTail.releaseRemaining == 0)
            retiringTail.releaseRemaining = orderFadeLength;
        else if (!forked && began && voice.remaining != 0 && voice.releaseRemaining == 0)
            voice.releaseRemaining = orderFadeLength;
    }
    if (!forked)
        adoptConvolution(slot, voice);
    voice.resource.current().active->configure(values, immediate);
}

void Engine::adoptConvolution(Slot slot, ConvolutionVoice& voice) noexcept
{
    if (voice.remaining != 0 || !voice.resource.finishKeepingPrevious())
        return;

    const auto stage = index(slot);
    // A dormant or uninstalled processor has no audible return to preserve.
    if (started[stage] && activeRoute.tailMembers.test(stage))
    {
        voice.remaining = static_cast<std::size_t>(4.0 * sampleRate);
        voice.fadeOutFrames = static_cast<std::size_t>(0.12 * sampleRate);
    }
    else
        voice.resource.retireDraining();
}

Stereo Engine::renderConvolution(Slot slot, Stereo input) noexcept
{
    const auto stage = index(slot);
    auto& voice = banks[bankOf(slot)].convolution;
    // A queued swap takes effect on the sample after the early release, regardless of callback block size.
    if (voice.remaining == 0 && voice.resource.replacement() != nullptr
        && !pendingSpillover.test(stage) && !retiringTail.members.test(stage))
        adoptConvolution(slot, voice);

    auto output = voice.resource.current().active->process(input, enabled[stage].next());
    if (!retiringTail.forked.test(stage))
        mixPreviousConvolution(voice, output);
    return output;
}

Stereo Engine::renderForkedConvolution(Slot slot, Stereo input, float send) noexcept
{
    auto& voice = banks[bankOf(slot)].convolution;
    auto output = voice.resource.current().spare->process(input, send);
    mixPreviousConvolution(voice, output);
    return output;
}

void Engine::mixPreviousConvolution(ConvolutionVoice& voice, Stereo& output) noexcept
{
    if (voice.remaining != 0)
    {
        // The previous response takes silence, so the dry signal and new notes reach only the current processor.
        const auto tail = voice.resource.previous()->active->process({}, 0.0f);
        const auto fade = static_cast<float>(std::min(voice.remaining - 1, voice.fadeOutFrames))
            / static_cast<float>(voice.fadeOutFrames);
        const auto releasing = voice.releaseRemaining != 0;
        const auto release = releasing ? static_cast<float>(--voice.releaseRemaining) / orderFadeLength : 1.0f;
        for (std::size_t channel = 0; channel < output.size(); ++channel)
            output[channel] += tail[channel] * fade * release;
        if (--voice.remaining == 0 || (releasing && voice.releaseRemaining == 0))
        {
            voice.remaining = voice.releaseRemaining = 0;
            voice.resource.retireDraining();
        }
    }
}

void Engine::clearForkedConvolution(Slot slot) noexcept
{
    auto& voice = banks[bankOf(slot)].convolution;
    voice.resource.current().spare->reset();
    voice.remaining = voice.releaseRemaining = 0;
    voice.resource.retireDraining();
}
} // namespace cyfrin
