#include "core/audio/Engine.h"
#include "core/graph/RoutingTemplates.h"

#include <chrono>
#include <iostream>
#include <stdexcept>
#include <vector>
#ifdef __linux__
#include <sys/resource.h>
#endif

namespace
{
using namespace cyfrin;
using Clock = std::chrono::steady_clock;
using Kind = PathGraph::Kind;

/// Use process high-water RSS on Linux. Other platforms leave the measurement unset.
long peakMemory()
{
#ifdef __linux__
    rusage usage {};
    if (getrusage(RUSAGE_SELF, &usage) == 0)
        return usage.ru_maxrss;
#endif
    return 0;
}

/// Time complete processRack calls with pre-filled input, excluding preparation and disk I/O.
void measure(const char* name, const RoutingRig& rig, int rate, const char* model = nullptr, bool capture = false)
{
    auto engine = std::make_unique<Engine>();
    Engine::RigAssets assets;
    if (model)
        for (unsigned i = 0; i < rigAmpSlots.size(); ++i)
        {
            if (!rig.chain.usesAsset(rigAmpSlots[i]))
                continue;
            auto& amp = assets.models[i];
            amp = NamModel::load(model, rate);
            if (!amp || !amp->loaded())
                throw std::runtime_error("Could not prepare benchmark capture");
        }
    engine->prepareRig(rate, std::move(assets));
    const RackPlayback playback { rig.chain };
    std::array<std::array<float, 2048>, 10> scratch {};
    std::array<RigInputTap::Span, 5> spans {};
    for (unsigned i = 0; i < spans.size(); ++i)
        spans[i] = { scratch[2 * i].data(), scratch[2 * i + 1].data(), 2048 };
    RigInputTap tap {};
    if (capture)
    {
        tap.paths = std::span(spans).first(4);
        tap.merges = std::span(spans).last(1);
    }
    std::array<float, 2048> left {}, right {};
    const auto start = Clock::now();
    engine->processRack(left.data(), right.data(), 1, rig.first, rig.second, playback, 120, false, tap);
    const auto first = std::chrono::duration<double, std::micro>(Clock::now() - start).count();
    for (int frames : { 32, 64, 128, 256, 512, 1024, 2048 })
    {
        const int blocks = 32768 / frames;
        double sum = 0, worst = 0;
        int late = 0;
        for (int n = -4; n < blocks; ++n)
        {
            for (int i = 0; i < frames; ++i)
                left[i] = right[i] = .13f * std::sin(.031f * (n * frames + i));
            const auto begin = Clock::now();
            engine->processRack(left.data(), right.data(), frames, rig.first, rig.second, playback, 120, false, tap);
            const auto us = std::chrono::duration<double, std::micro>(Clock::now() - begin).count();
            for (int i = 0; i < frames; ++i)
                if (!std::isfinite(left[i]) || !std::isfinite(right[i]))
                    throw std::runtime_error("non-finite output");
            if (n < 0)
                continue;
            sum += us;
            worst = std::max(worst, us);
            late += us > frames * 1e6 / rate;
        }
        std::cout << name << ',' << rate << ',' << frames << ',' << sum / blocks << ',' << worst
                  << ',' << 100 * sum * rate / (32768 * 1e6) << ',' << late << ',' << engine->activeRackLatency()
                  << ',' << first << ',' << peakMemory() << '\n';
    }
}
} // namespace

int main(int argc, char** argv)
{
    std::cout << "rig,rate,frames,mean_us,max_us,budget_percent,over_budget,latency_samples,first_frame_us,peak_rss_kib\n";
    for (int rate : { 44100, 48000, 88200, 96000 })
    {
        auto single = routingTemplate(RoutingTemplate::classic);
        PathGraph serial;
        serial.insert(0, Kind::effect, unsigned(Slot::amp));
        serial.insert(1, Kind::effect, unsigned(Slot::cabinet));
        single.chain.setGraph(serial);
        measure("single", single, rate);
        auto dual = routingTemplate(RoutingTemplate::dual);
        measure("dual", dual, rate);
        measure("triple", routingTemplate(RoutingTemplate::triple), rate);
        auto quad = routingTemplate(RoutingTemplate::quad);
        measure("quad", quad, rate);
        measure("quad_taps", quad, rate, nullptr, true);
        measure("wdw", routingTemplate(RoutingTemplate::wetDryWet), rate);
        auto graph = dual.chain.graph;
        graph.split(3, 4, 2);
        if (!dual.chain.setGraph(graph))
            return 1;
        measure("nested", dual, rate);
        serial.split(1, 1, 2, PathGraph::Mode::loop);
        serial.insert(4, Kind::effect, unsigned(Slot::delay));
        if (!single.chain.setGraph(serial))
            return 1;
        measure("loop", single, rate);
        if (argc > 1)
        {
            measure("two_nam", routingTemplate(RoutingTemplate::dual), rate, argv[1]);
            measure("four_nam", quad, rate, argv[1]);
        }
    }
    // Exercise the installed processor budget and all 16 port IDs, including
    // independent pitch, spectral and convolution histories on both banks.
    constexpr std::array slots { Slot::drive, Slot::amp, Slot::cabinet, Slot::drive2, Slot::amp2, Slot::cabinet2,
        Slot::polyphonicPitch, Slot::polyphonicPitch2, Slot::pitchShifter, Slot::pitchShifter2, Slot::freeze, Slot::freeze2,
        Slot::digitalDelay, Slot::digitalDelay2, Slot::chorus, Slot::chorus2, Slot::throughZeroFlanger, Slot::throughZeroFlanger2,
        Slot::shimmerReverb, Slot::shimmerReverb2, Slot::convolutionReverb, Slot::convolutionReverb2, Slot::roomReverb, Slot::roomReverb2 };
    static_assert(slots.size() == PathGraph::maxProcessors);
    RoutingRig stress;
    PathGraph graph;
    unsigned stage = 0;
    for (unsigned group = 0; group < PathGraph::maxGroups; ++group)
    {
        graph.insert(graph.size, Kind::split, group);
        for (unsigned lane = 0; lane < PathGraph::maxWidth; ++lane)
        {
            const auto port = group * PathGraph::maxWidth + lane;
            graph.insert(graph.size, Kind::path, port);
            while (stage < (port + 1) * slots.size() / PathGraph::maxPaths)
                graph.insert(graph.size, Kind::effect, unsigned(slots[stage++]));
        }
        graph.insert(graph.size, Kind::merge, group);
    }
    for (auto param : effectSwitches)
        stress.first[index(param)] = stress.second[index(param)] = 1;
    if (!stress.chain.setGraph(graph))
        return 1;
    for (int rate : { 44100, 48000, 88200, 96000 })
        measure("limit", stress, rate);
}
