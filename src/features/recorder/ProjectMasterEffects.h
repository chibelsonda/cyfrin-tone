#pragma once

#include "core/dsp/ButterworthFilter.h"
#include "features/effects/dynamics/Limiter.h"
#include "features/recorder/RecordingProject.h"

#include <juce_audio_basics/juce_audio_basics.h>

namespace cyfrin
{
/// Owns a stereo-linked limiter for one sequential arrangement output.
/// Configure and process on one audio or export worker thread after preparing the instance.
class ProjectMasterLimiter final
{
public:
    /// Initialize the sample rate and clear the envelope before a new audition, overdub, or export.
    void prepare(double sampleRate, const ProjectMasterProtection& protection) noexcept;
    /// Apply validated settings at a block boundary. Enabling protection or lowering its ceiling takes effect immediately.
    void setProtection(const ProjectMasterProtection& protection) noexcept;
    /// Check whether the current block needs protection or its bypass transition.
    bool isProcessing() const noexcept { return settings.enabled || protectedMix.isSmoothing(); }
    /// Limit one post-master-fader frame. Disengagement ramps to the unprocessed signal over 10 ms.
    Stereo process(Stereo input) noexcept;
    /// Return current gain reduction in dB while protection is enabled.
    float gainReductionDb() const noexcept;

private:
    Limiter limiter;
    juce::LinearSmoothedValue<float> protectedMix;
    ProjectMasterProtection settings;
};

/// Post-fader stereo cut filters followed by the sample-peak limiter.
/// Use a separate prepared instance per playback or export stream. No processing state is shared between them.
class ProjectMasterEffects final
{
public:
    /// Clear processor histories and apply the initial settings at the device or project sample rate in Hz.
    void prepare(double sampleRate, const ProjectMasterProtection& initial) noexcept;
    /// Apply validated settings before processing a block. Filter switching ramps over 10 ms.
    void setSettings(const ProjectMasterProtection& next) noexcept;
    /// Return whether the effects are active or fading to bypass.
    bool isProcessing() const noexcept;
    /// Filter and limit one stereo sample frame after the master fader.
    Stereo process(Stereo input) noexcept;
    /// Return the limiter's current gain reduction in dB.
    float gainReductionDb() const noexcept { return limiter.gainReductionDb(); }

private:
    ButterworthFilter<PassBand::high> lowCut;
    ButterworthFilter<PassBand::low> highCut;
    juce::LinearSmoothedValue<float> lowCutWet, highCutWet;
    ProjectMasterLimiter limiter;
    ProjectMasterProtection settings;
    double rate = 48000.0;
};
} // namespace cyfrin
