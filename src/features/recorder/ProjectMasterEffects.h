#pragma once

#include "core/dsp/ButterworthFilter.h"
#include "features/effects/dynamics/Limiter.h"
#include "features/recorder/RecordingProject.h"
#include "features/effects/reverb/Hall.h"

#include <juce_audio_basics/juce_audio_basics.h>

namespace cyfrin
{
/// One prepared wet-only Hall and its post-fader sends. Each transport and bounce owns independent history.
class ProjectRouting final
{
public:
    static constexpr int capacity = 2048;
    static constexpr float decaySeconds = 1.8f;
    static constexpr double historySeconds = 7.2; // Four decay intervals bound seek preparation.
    /// Copy validated envelopes and allocate delay storage before publishing a new cue.
    void prepare(double rate, const ProjectMixSettings& settings);
    /// Adopt a normalized live position per callback. Negative values release Touch back to Read.
    void setTouch(float position) noexcept;
    /// Clear only the send accumulation for a contiguous span of at most capacity frames.
    void begin(int frames) noexcept;
    /// Apply the lane trim, polarity, volume and balance and add its contribution to the shared send.
    /// @param sendPeak Optional callback-owned maximum linear Hall input level across both legs of this lane.
    Stereo route(std::size_t lane, std::int64_t frame, int offset, Stereo input, float* sendPeak = nullptr) noexcept;
    /// Advance the wet-only return once per project sample after summing every track.
    Stereo wet(int offset) noexcept;
    void reset() noexcept { hall.reset(); }
    bool hasReturn() const noexcept { return enabled; }
    bool active(std::size_t lane) const noexcept { return used[lane]; }

private:
    Hall hall;
    ProjectTouch touch;
    juce::LinearSmoothedValue<float> amount, weight;
    bool enabled = false;
    std::array<bool, ProjectMixSettings::maximumTracks> used {};
    std::array<ProjectAutomation, ProjectMixSettings::maximumTracks> lanes;
    std::array<Stereo, capacity> send {};
};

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
