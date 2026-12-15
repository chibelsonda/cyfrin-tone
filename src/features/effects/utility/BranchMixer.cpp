#include "features/effects/utility/BranchMixer.h"

namespace cyfrin
{
void BranchMixer::prepare(double sampleRate) noexcept
{
    for (auto& strip : strips)
    {
        setSpeed(strip.gain, 8.0f, sampleRate);
        setSpeed(strip.pan, 8.0f, sampleRate);
    }
    configure(defaults(), true);
}

void BranchMixer::configure(const Values& values, bool immediate) noexcept
{
    for (std::size_t i = 0; i < strips.size(); ++i)
    {
        const auto [level, pan, mute] = branchMixerControls[i];
        const auto gain = param(values, mute) >= 0.5f ? 0.0f : dbToGain(param(values, level));
        update(strips[i].gain, gain, immediate);
        update(strips[i].pan, param(values, pan) * 0.01f, immediate);
    }
}

Stereo BranchMixer::Strip::process(Stereo input, bool stereoOutput) noexcept
{
    gain.next();
    pan.next();
    return apply(input, stereoOutput);
}

Stereo BranchMixer::Strip::apply(Stereo input, bool stereoOutput) const noexcept
{
    const Stereo scaled { input[0] * gain.current, input[1] * gain.current };
    return stereoOutput ? applyStereoBalance(scaled, pan.current) : scaled;
}

Stereo BranchMixer::process(Stereo branchA, Stereo branchB, float blendAmount, bool stereoOutput) noexcept
{
    return blend(strips[0].process(branchA, stereoOutput), strips[1].process(branchB, stereoOutput), blendAmount);
}

std::array<Stereo, 2> BranchMixer::currentGains(float blendAmount, bool stereoOutput) const noexcept
{
    const auto a = 1.0f - blendAmount;
    return { strips[0].apply({ a, a }, stereoOutput), strips[1].apply({ blendAmount, blendAmount }, stereoOutput) };
}
} // namespace cyfrin
