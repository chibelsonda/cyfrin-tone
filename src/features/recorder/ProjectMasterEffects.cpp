#include "features/recorder/ProjectMasterEffects.h"

#include <algorithm>
#include <cmath>

namespace cyfrin
{
namespace
{
constexpr float releaseMs = 80.0f;
}

void ProjectTouch::apply(ProjectMixPoint& point, float position, float blend) const noexcept
{
    switch (control)
    {
        case Control::level:   point.gainDb = std::lerp(point.gainDb, -60.0f + 72.0f * position, blend); break;
        case Control::balance: point.balance = std::lerp(point.balance, 2.0f * position - 1.0f, blend); break;
        case Control::send:    point.send = std::lerp(point.send, position, blend); break;
    }
}

juce::Result ProjectAutomation::writeGesture(ProjectTouch target, std::span<const std::pair<std::int64_t, float>> gesture, int rate)
{
    const auto limit = std::int64_t(rate) * RecordingProject::maximumSeconds;
    if (!read || gesture.empty() || gesture.size() > 512 || rate <= 0)
        return juce::Result::fail("Choose a shorter gesture and enable Read.");
    const auto first = gesture.front().first;
    const auto last = gesture.back().first;
    std::int64_t previous = -1;
    std::map<std::int64_t, ProjectMixPoint> merged;
    for (const auto& [frame, position] : gesture)
    {
        if (frame <= previous || frame >= limit || !(position >= 0 && position <= 1))
            return juce::Result::fail("Touch requires a continuous forward pass.");
        previous = frame;
        merged[frame] = at(frame);
    }
    const auto ramp = std::max(1, rate / 100);
    // A guard sample keeps the new segment from modifying the earlier envelope.
    const auto start = std::max<std::int64_t>(0, first - 1);
    const auto end = std::min<std::int64_t>(limit, last + ramp);
    merged[start] = at(start);
    merged[end] = at(end);
    for (const auto& p : points)
        merged[p.frame] = p;
    auto edited = *this;
    edited.points.clear();
    for (auto& [frame, point] : merged)
    {
        point.frame = frame;
        if (frame >= start && frame <= end)
        {
            const auto next = std::lower_bound(gesture.begin(), gesture.end(), frame,
                [](const auto& sample, auto time) { return sample.first < time; });
            if (frame < first)
                target.apply(point, gesture.front().second, float(frame - start) / float(first - start));
            else if (frame > last)
                target.apply(point, gesture.back().second, float(end - frame) / float(end - last));
            else if (next->first == frame)
                target.apply(point, next->second);
            else
            {
                const auto& prior = *std::prev(next);
                target.apply(point, std::lerp(prior.second, next->second, float(frame - prior.first) / float(next->first - prior.first)));
            }
        }
        edited.points.push_back(point);
    }
    if (!edited.valid(limit))
        return juce::Result::fail("This gesture would exceed the 512 point limit.");
    points.swap(edited.points);
    return juce::Result::ok();
}

ProjectMixPoint ProjectAutomation::at(std::int64_t frame) const noexcept
{
    if (!read || points.empty())
        return { frame, 0, 0, send };
    const auto next = std::ranges::lower_bound(points, frame, {}, &ProjectMixPoint::frame);
    if (next == points.end())
        return points.back();
    if (next == points.begin())
        return *next;
    const auto& previous = *(next - 1);
    const auto t = static_cast<float>(double(frame - previous.frame) / double(next->frame - previous.frame));
    return { frame, std::lerp(previous.gainDb, next->gainDb, t), std::lerp(previous.balance, next->balance, t),
             std::lerp(previous.send, next->send, t) };
}

bool ProjectAutomation::valid(std::int64_t limit) const noexcept
{
    if (!(std::abs(trimDb) <= 24 && send >= 0 && send <= 1) || points.size() > 512)
        return false;
    std::int64_t previous = -1;
    for (const auto& point : points)
    {
        if (!(point.frame > previous && point.frame <= limit && point.gainDb >= -60 && point.gainDb <= 12
            && std::abs(point.balance) <= 1 && point.send >= 0 && point.send <= 1))
            return false;
        previous = point.frame;
    }
    return true;
}

void ProjectRouting::prepare(double rate, const ProjectMixSettings& settings)
{
    lanes = settings.automation;
    touch = settings.touch;
    amount.reset(rate, 0.010);
    weight.reset(rate, 0.010);
    amount.setCurrentAndTargetValue(0);
    weight.setCurrentAndTargetValue(0);
    enabled = touch.lane >= 0 && touch.control == ProjectTouch::Control::send;
    for (std::size_t i = 0; i < lanes.size(); ++i)
    {
        const auto& lane = lanes[i];
        used[i] = lane != ProjectAutomation {} || touch.lane == static_cast<int>(i);
        enabled |= lane.send > 0 || (lane.read && std::ranges::any_of(lane.points, [](auto p) { return p.send > 0; }));
    }
    if (enabled)
    {
        hall.prepare(rate);
        Values values {};
        values[index(Param::reverbDecay)] = decaySeconds;
        values[index(Param::reverbDamping)] = 6200.0f;
        values[index(Param::reverbMix)] = 100.0f;
        hall.configure(values, true);
    }
}

void ProjectRouting::setTouch(float position) noexcept
{
    if (touch.lane < 0)
        return;
    if (position >= 0 && position <= 1)
    {
        if (weight.getCurrentValue() == 0)
            amount.setCurrentAndTargetValue(position);
        else
            amount.setTargetValue(position);
        weight.setTargetValue(1);
    }
    else
        weight.setTargetValue(0);
}

void ProjectRouting::begin(int frames) noexcept
{
    if (enabled)
        std::fill_n(send.begin(), frames, Stereo {});
}

Stereo ProjectRouting::route(std::size_t lane, std::int64_t frame, int offset, Stereo input, float* sendPeak) noexcept
{
    const auto& controls = lanes[lane];
    auto point = controls.at(frame);
    if (touch.lane == static_cast<int>(lane))
        touch.apply(point, amount.getNextValue(), weight.getNextValue());
    const auto gain = juce::Decibels::decibelsToGain(controls.trimDb + point.gainDb) * (controls.invert ? -1.0f : 1.0f);
    input[0] *= gain * (1.0f - std::max(0.0f, point.balance));
    input[1] *= gain * (1.0f + std::min(0.0f, point.balance));
    if (enabled)
        for (std::size_t ch = 0; ch < 2; ++ch)
        {
            const float contribution = input[ch] * point.send;
            send[static_cast<std::size_t>(offset)][ch] += contribution;
            if (sendPeak)
                *sendPeak = std::max(*sendPeak, std::abs(contribution));
        }
    return input;
}

Stereo ProjectRouting::wet(int offset) noexcept
{
    return hall.process(send[static_cast<std::size_t>(offset)]);
}

void ProjectMasterLimiter::prepare(double sampleRate, const ProjectMasterProtection& protection) noexcept
{
    limiter.prepare(sampleRate);
    limiter.configure(0.0f, protection.ceilingDb, releaseMs, true);
    protectedMix.reset(sampleRate, 0.010);
    protectedMix.setCurrentAndTargetValue(protection.enabled ? 1.0f : 0.0f);
    settings = protection;
}

void ProjectMasterLimiter::setProtection(const ProjectMasterProtection& protection) noexcept
{
    if (protection.enabled == settings.enabled && protection.ceilingDb == settings.ceilingDb)
        return;

    if (protection.enabled)
    {
        if (protectedMix.getCurrentValue() == 0.0f)
            limiter.reset();
        limiter.configure(0.0f, protection.ceilingDb, releaseMs, true);
        // A fade into protection would expose peaks above the ceiling during the fade.
        protectedMix.setCurrentAndTargetValue(1.0f);
    }
    else
        protectedMix.setTargetValue(0.0f);

    settings = protection;
}

Stereo ProjectMasterLimiter::process(Stereo input) noexcept
{
    const auto wet = protectedMix.getNextValue();
    if (wet == 0.0f)
        return input;

    for (auto& sample : input)
        if (!std::isfinite(sample))
            sample = 0.0f;

    const auto limited = limiter.process(input);
    if (wet == 1.0f)
        return limited;
    return { std::lerp(input[0], limited[0], wet), std::lerp(input[1], limited[1], wet) };
}

float ProjectMasterLimiter::gainReductionDb() const noexcept
{
    return settings.enabled ? limiter.gainReduction() : 0.0f;
}

void ProjectMasterEffects::prepare(double sampleRate, const ProjectMasterProtection& initial) noexcept
{
    rate = sampleRate;
    lowCut.prepare(rate, initial.lowCutHz > 0.0f ? initial.lowCutHz : 20.0f, false);
    highCut.prepare(rate, initial.highCutHz > 0.0f ? initial.highCutHz : 20000.0f, false);
    lowCutWet.reset(rate, 0.010);
    highCutWet.reset(rate, 0.010);
    lowCutWet.setCurrentAndTargetValue(initial.lowCutHz > 0.0f ? 1.0f : 0.0f);
    highCutWet.setCurrentAndTargetValue(initial.highCutHz > 0.0f ? 1.0f : 0.0f);
    limiter.prepare(rate, initial);
    settings = initial;
}

void ProjectMasterEffects::setSettings(const ProjectMasterProtection& next) noexcept
{
    if (next == settings)
        return;
    const auto configure = [this](auto& filter, auto& wet, float frequency, float previous)
    {
        if (frequency == previous)
            return;
        if (frequency > 0.0f)
        {
            if (wet.getCurrentValue() == 0.0f)
                filter.prepare(rate, frequency, false);
            else
                filter.configure(frequency, false, false);
        }
        wet.setTargetValue(frequency > 0.0f ? 1.0f : 0.0f);
    };
    configure(lowCut, lowCutWet, next.lowCutHz, settings.lowCutHz);
    configure(highCut, highCutWet, next.highCutHz, settings.highCutHz);
    limiter.setProtection(next);
    settings = next;
}

bool ProjectMasterEffects::isProcessing() const noexcept
{
    return settings.lowCutHz > 0.0f || settings.highCutHz > 0.0f
        || lowCutWet.isSmoothing() || highCutWet.isSmoothing() || limiter.isProcessing();
}

Stereo ProjectMasterEffects::process(Stereo input) noexcept
{
    const auto apply = [](Stereo frame, auto& filter, auto& wet)
    {
        const auto blend = wet.getNextValue();
        if (blend == 0.0f)
            return frame;
        const auto filtered = filter.process(frame);
        return Stereo { std::lerp(frame[0], filtered[0], blend), std::lerp(frame[1], filtered[1], blend) };
    };
    return limiter.process(apply(apply(input, lowCut, lowCutWet), highCut, highCutWet));
}
} // namespace cyfrin
