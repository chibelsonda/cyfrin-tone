#pragma once

#include "core/dsp/DspPrimitives.h"

namespace cyfrin
{
class BranchMixer
{
public:
    void prepare(double sampleRate) noexcept;
    void configure(const Values& values, bool immediate) noexcept;
    Stereo process(Stereo branchA, Stereo branchB, float blendAmount, bool stereoOutput) noexcept;

private:
    struct Strip
    {
        Stereo process(Stereo input, bool stereoOutput) noexcept;
        Smoother gain, pan;
    };

    std::array<Strip, branchMixerControls.size()> strips;
};
} // namespace cyfrin
