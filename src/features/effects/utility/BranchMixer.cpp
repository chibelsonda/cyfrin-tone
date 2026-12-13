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
    const auto level = gain.next();
    const auto balance = pan.next();
    const Stereo scaled { input[0] * level, input[1] * level };
    return stereoOutput ? applyStereoBalance(scaled, balance) : scaled;
}

Stereo BranchMixer::process(Stereo branchA, Stereo branchB, float blendAmount, bool stereoOutput) noexcept
{
    return blend(strips[0].process(branchA, stereoOutput), strips[1].process(branchB, stereoOutput), blendAmount);
}
} // namespace cyfrin
