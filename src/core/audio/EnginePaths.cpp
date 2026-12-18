#include "core/audio/Engine.h"
#include "core/graph/SignalRouting.h"

#include <numbers>

namespace cyfrin
{
namespace
{
using Kind = PathGraph::Kind;
using Mode = PathGraph::Mode;

float level(float db) noexcept { return db <= -90 ? 0.0f : dbToGain(db); }
float peak(Stereo signal) noexcept { return std::max(std::abs(signal[0]), std::abs(signal[1])); }
Stereo scale(Stereo signal, float gain) noexcept { return { signal[0] * gain, signal[1] * gain }; }
} // namespace

void Engine::PathDelay::prepare(std::size_t frames)
{
    for (auto& channel : channels)
        channel.prepare(frames);
}

void Engine::PathDelay::reset() noexcept
{
    for (auto& channel : channels)
        channel.reset();
}

Stereo Engine::PathDelay::tick(Stereo input, std::size_t samples) noexcept
{
    for (unsigned i = 0; i < 2; ++i)
    {
        const auto sample = input[i];
        if (samples)
            input[i] = channels[i].readSample(samples);
        channels[i].push(sample);
    }
    return input;
}

void Engine::preparePaths(std::size_t maximumDelay)
{
    paths = std::make_unique<GraphState>();
    for (auto& lane : paths->lanes)
    {
        for (auto* delay : { &lane.align, &lane.bypass, &lane.tap, &lane.retired })
            delay->prepare(maximumDelay + 2048);
        for (auto* control : { &lane.send, &lane.gain, &lane.pan, &lane.dry, &lane.auxiliary })
            setSpeed(*control, 8, sampleRate);
    }
    for (auto& group : paths->junctions)
    {
        group.key.prepare(maximumDelay);
        group.tap.prepare(maximumDelay);
        setSpeed(group.trim, 8, sampleRate);
        setSpeed(group.mix, 8, sampleRate);
    }
    for (auto& voice : paths->extra)
        voice.amp.prepare(sampleRate);
}

Stereo Engine::pathPeaks(unsigned id) const noexcept
{
    if (id >= pathMeters.size())
        return {};
    return { pathMeters[id][0].load(std::memory_order_relaxed), pathMeters[id][1].load(std::memory_order_relaxed) };
}

std::size_t Engine::configuredLatency(const RackChain& chain, bool lookahead, bool secondLookahead) const noexcept
{
    if (!chain.graph.active() || !chain.valid())
        return configuredLatency(chain.included, lookahead, secondLookahead);
    auto latent = chain.included;
    if (!lookahead)
        latent &= ~slotBit(Slot::studioGate);
    if (!secondLookahead)
        latent &= ~slotBit(Slot::studioGate2);
    return graphTiming(chain.graph, latent).total;
}

Engine::GraphTiming Engine::graphTiming(const PathGraph& graph, SlotMask latent) const noexcept
{
    GraphTiming result;
    struct Frame { unsigned group, upstream, merged = 0, lane = PathGraph::maxPaths; };
    std::array<Frame, PathGraph::maxGroups> stack {};
    unsigned depth = 0, sources = 1;
    auto& position = result.total;
    for (unsigned i = 0; i < graph.size; ++i)
    {
        const auto [kind, id] = graph.nodes[i];
        if (kind == Kind::effect)
        {
            const auto slot = Slot(id);
            const auto effect = effectOf(slot);
            const auto group = depth ? stack[depth - 1].group : PathGraph::maxGroups;
            const GateKeyPosition key { position, depth ? position - result.start[group] : 0, depth != 0, group };
            if (effect == Effect::studioGate)
                result.studio[bankOf(slot)] = key;
            if (effect == Effect::keyedGate)
                result.keyed[bankOf(slot)] = key;
            if (effect == Effect::amp)
            {
                unsigned updated = 0;
                for (unsigned mask = 0; mask < (1u << bankCount); ++mask)
                    if (sources & (1u << mask))
                        updated |= 1u << (mask | (1u << bankOf(slot)));
                sources = updated;
            }
            if (effect == Effect::cabinet)
                result.sources[bankOf(slot)] = sources;
            position += rackStageLatency(slot, latent);
        }
        else if (kind == Kind::amp)
        {
            const auto rig = graph.strips[id].rig;
            position += OversampledWaveshaper::latency + (paths ? paths->extra[rig - 1].conversionLatency : 0);
        }
        else if (kind == Kind::cabinet)
            position += cabinetPartition;
        else if (kind == Kind::split)
        {
            result.start[id] = position;
            stack[depth++] = { id, sources };
        }
        else
        {
            auto& frame = stack[depth - 1];
            const auto group = frame.group;
            if (frame.lane != PathGraph::maxPaths)
            {
                result.arrival[frame.lane] = position;
                result.end[group] = std::max(result.end[group], position);
                frame.merged |= sources;
            }
            if (kind == Kind::path)
            {
                frame.lane = id;
                ++result.count[group];
                result.parent[id] = group;
                sources = frame.upstream;
                position = result.start[group];
            }
            else
            {
                sources = frame.merged;
                position = result.end[group];
                --depth;
            }
        }
    }
    return result;
}

void Engine::configurePaths(const PathGraph& graph, bool immediate) noexcept
{
    std::array<bool, PathGraph::maxGroups> solo {};
    const auto& timing = paths->timing;
    if (immediate)
    {
        for (auto& lane : paths->lanes)
        {
            lane.align.reset();
            lane.bypass.reset();
            lane.tap.reset();
            lane.captured = {};
        }
        for (auto& group : paths->junctions)
        {
            group.tap.reset();
            group.captured = {};
        }
    }
    for (unsigned i = 0; i < graph.size; ++i)
    {
        const auto [kind, id] = graph.nodes[i];
        if (kind == Kind::path && graph.strips[id].solo)
            solo[timing.parent[id]] = true;
    }
    for (unsigned i = 0; i < graph.size; ++i)
    {
        const auto [kind, id] = graph.nodes[i];
        if (kind == Kind::split)
        {
            auto& junction = paths->junctions[id];
            const auto& settings = graph.groups[id];
            update(junction.trim, level(settings.trimDb), immediate);
            update(junction.mix, settings.bypass ? 0.0f : settings.mix, immediate);
            // Two identical second-order Butterworth sections per band form an LR4 pair.
            const auto setCutoff = [&](auto& filter)
            {
                if (immediate)
                    filter.prepare(sampleRate, settings.frequency, false);
                else
                    filter.configure(settings.frequency, false, false);
            };
            if (settings.mode == Mode::frequency)
            {
                for (auto& filter : junction.low)
                    setCutoff(filter);
                for (auto& filter : junction.high)
                    setCutoff(filter);
            }
        }
        if (kind != Kind::path)
            continue;
        const auto group = timing.parent[id];
        const auto& settings = graph.groups[group];
        const auto& strip = graph.strips[id];
        auto& lane = paths->lanes[id];
        auto gain = level(strip.gainDb);
        if (settings.mode == Mode::parallel && settings.compensate)
            gain /= static_cast<float>(timing.count[group]);
        if (strip.mute || (solo[group] && !strip.solo))
            gain = 0;
        update(lane.gain, strip.invert ? -gain : gain, immediate);
        update(lane.pan, strip.pan, immediate);
        update(lane.send, level(strip.sendDb), immediate);
        update(lane.auxiliary, strip.auxiliary ? 1.0f : 0.0f, immediate);
        update(lane.dry, strip.bypass ? 1.0f : 0.0f, immediate);
        if (strip.rig && immediate)
            configureExtra(strip, true);
    }
}

Stereo Engine::processPaths(Stereo signal, bool stereo, float position) noexcept
{
    const auto& graph = activeRoute.graph;
    const auto& timing = paths->timing;
    paths->auxiliary = {};
    std::array<unsigned, PathGraph::maxGroups> stack;
    unsigned depth = 0;
    for (unsigned i = 0; i < graph.size; ++i)
    {
        const auto [kind, id] = graph.nodes[i];
        if (kind == Kind::effect)
        {
            signal = processEffect(Slot(id), signal, stereo);
            continue;
        }
        if (kind == Kind::amp || kind == Kind::cabinet)
        {
            const auto rig = graph.strips[id].rig;
            signal = kind == Kind::amp ? renderExtraAmp(rig, signal) : renderExtraCabinet(rig, signal, stereo);
            continue;
        }
        if (kind == Kind::split)
        {
            stack[depth++] = id;
            auto& junction = paths->junctions[id];
            junction.input = signal;
            junction.count = 0;
            junction.sum = {};
            junction.mix.next();
            continue;
        }
        const auto group = stack[depth - 1];
        auto& junction = paths->junctions[group];
        const auto mode = graph.groups[group].mode;
        if (junction.count)
        {
            const auto port = junction.lane;
            auto& lane = paths->lanes[port];
            const auto arrival = timing.end[group] + graph.strips[port].offset;
            const auto aligned = lane.align.tick(signal, arrival - timing.arrival[port]);
            const auto direct = lane.bypass.tick(lane.source, arrival - timing.start[group]);
            auto returned = blend(aligned, direct, lane.dry.next());
            lane.captured = lane.tap.tick(returned, timing.total - timing.end[group]);
            const auto pan = lane.pan.next();
            if (stereo)
                returned = applyStereoBalance(returned, pan);
            auto weight = lane.gain.next();
            if (mode == Mode::blend || mode == Mode::equalPower || mode == Mode::loop)
            {
                const auto mix = mode == Mode::loop ? junction.mix.current : position;
                const auto proportion = junction.count == 1 ? 1.0f - mix : mix;
                weight *= mode == Mode::equalPower ? std::sin(proportion * std::numbers::pi_v<float> / 2) : proportion;
            }
            if (mode == Mode::stereo && !stereo)
                weight *= 0.5f;
            // Retain the audible wet contribution at recall, including ABY, pan and polarity.
            const auto wetGain = weight * (1.0f - lane.dry.current);
            lane.lastGain = applyStereoBalance({ wetGain, wetGain }, stereo ? pan : 0.f);
            if (const auto send = lane.auxiliary.next(); send > 0)
            {
                const auto monitor = scale(applyStereoBalance(lane.captured, pan), send * weight);
                paths->auxiliary[0] += monitor[0];
                paths->auxiliary[1] += monitor[1];
            }
            returned = scale(returned, weight);
            lane.peaks[1] = std::max(lane.peaks[1], peak(returned));
            junction.sum[0] += returned[0];
            junction.sum[1] += returned[1];
        }
        if (kind == Kind::merge)
        {
            --depth;
            signal = scale(junction.sum, junction.trim.next());
            junction.captured = junction.tap.tick(signal, timing.total - timing.end[group]);
            junction.key.tick(junction.input, 0);
            continue;
        }
        signal = junction.input;
        junction.lane = id;
        if (mode == Mode::stereo && stereo)
            signal[1 - junction.count] = 0;
        if (mode == Mode::frequency)
        {
            if (junction.count == 0)
                for (auto& filter : junction.low)
                    signal = filter.process(signal);
            else
                for (auto& filter : junction.high)
                    signal = filter.process(signal);
        }
        ++junction.count;
        auto& lane = paths->lanes[id];
        lane.source = signal;
        lane.peaks[0] = std::max(lane.peaks[0], peak(signal));
        signal = scale(signal, lane.send.next());
    }
    return signal;
}
} // namespace cyfrin
