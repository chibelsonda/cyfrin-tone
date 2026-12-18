#include "core/audio/Engine.h"
#include "core/graph/RoutingTemplates.h"

#include <algorithm>
#include <chrono>
#include <iostream>
#include <stdexcept>
#include <vector>

#ifdef CYFRIN_CALLBACK_HEAP_PROBE
unsigned callbackHeapCalls() noexcept;
#endif

namespace
{
using namespace cyfrin;
using Kind = PathGraph::Kind;
using Mode = PathGraph::Mode;
using Buffer = std::vector<float>;

void check(bool ok, const char* reason)
{
    if (!ok)
        throw std::runtime_error(reason);
}

/// Build a unity-gain test rack with all circuit and cabinet bypass delays retained.
RoutingRig testRig(PathGraph graph)
{
    RoutingRig rig;
    check(rig.chain.setGraph(graph), "invalid test graph");
    for (auto& value : effectSwitches)
        rig.first[index(value)] = 0;
    rig.first[index(Param::output)] = rig.first[index(Param::protection)] = 0;
    rig.second = rig.first;
    return rig;
}

/// Render a stereo impulse through the same rack API as the standalone callback.
Stereo impulse(PathGraph graph, std::size_t expectedDelay = 0)
{
    auto rig = testRig(graph);
    auto engine = std::make_unique<Engine>();
    engine->prepare(48000);
    Buffer left(512), right(512);
    left[0] = .5f;
    right[0] = .25f;
    engine->processRack(left.data(), right.data(), left.size(), rig.first, rig.second, RackPlayback { rig.chain }, 120, false);
    check(engine->activeRackLatency() == expectedDelay, "incorrect graph delay");
    for (unsigned i = 0; i < left.size(); ++i)
        if (i != expectedDelay)
            check(left[i] == 0 && right[i] == 0, "multiple arrivals at merge");
    return { left[expectedDelay], right[expectedDelay] };
}

/// Validate active width, nesting, edit history, migration and untrusted port data.
void topology()
{
    PathGraph graph;
    check(graph.split(0, 0, 3) && graph.split(2, 2, 2), "nested split");
    check(graph.split(graph.size, graph.size, 4), "second split");
    const auto rack = testRig(graph).chain;
    check(PathGraph::decode(graph.encode()) == graph, "routing round trip");
    auto legacy = graph.encode();
    legacy[0] = '1';
    for (auto i = graph.rigControls.size() * PathGraph::rigParams.size(); i > 0; --i)
        legacy.resize(legacy.rfind(' '));
    check(PathGraph::decode(legacy) == graph, "v1 path defaults");
    check(!PathGraph::decode(graph.encode() + " !"), "accepted trailing data");
    check(impulse(graph) == Stereo { .5f, .25f }, "nested reconstruction");
    SignalRouting routes;
    check(routes.editGraph(routes.state().chain, graph) && routes.undo() && routes.redo()
          && routes.audioChain().graph == graph, "undo/redo");
    auto bad = graph;
    check(bad.addPath(1) && !routes.editGraph(rack, bad), "accepted fifth simultaneous port");
    bad = graph;
    bad.nodes[1] = bad.nodes[3];
    check(!routes.editGraph(rack, bad), "accepted duplicate port");
    bad = graph;
    bad.nodes[0] = bad.nodes[2];
    check(!routes.editGraph(rack, bad) && routes.audioChain() == rack, "accepted cycle or changed good rack");
    check(routes.insert(Slot::amp) && routes.insert(Slot::drive) && routes.move(Slot::amp, Slot::drive)
          && routes.replace(Slot::drive, Slot::delay) && routes.remove(Slot::amp) && routes.audioChain().valid(),
          "slot edits left a dangling connection");
    PathGraph full;
    full.split(0, 0, 4);
    for (unsigned i = 0; i < PathGraph::maxProcessors; ++i)
        full.insert(2, Kind::effect, i);
    auto limited = testRig(full).chain;
    full.insert(2, Kind::effect, PathGraph::maxProcessors);
    check(!limited.setGraph(full), "accepted too many processors");
    for (unsigned i = 0; i < routingTemplateNames.size(); ++i)
    {
        const auto rig = routingTemplate(RoutingTemplate(i));
        check(rig.chain.valid(), "template validation");
        if (rig.chain.graph.active())
            check(PathGraph::decode(rig.chain.graph.encode()) == rig.chain.graph, "template round trip");
    }
}

/// Exercise per-lane controls, stereo reconstruction and level-preserving fan-out.
void mixing()
{
    for (unsigned n : { 2, 3, 4 })
    {
        PathGraph graph;
        graph.split(0, 0, n);
        check(impulse(graph) == Stereo { .5f, .25f }, "unsafe coherent gain");
    }
    PathGraph graph;
    graph.split(0, 0, 2);
    graph.strips[0].invert = true;
    check(impulse(graph) == Stereo {}, "polarity");
    graph.strips[0].mute = true;
    graph.strips[1].pan = 1;
    check(impulse(graph) == Stereo { 0, .125f }, "balance or mute");
    graph.strips[0].mute = false;
    graph.strips[0].solo = true;
    check(impulse(graph) == Stereo { -.25f, -.125f }, "solo");
    graph.strips = {};
    graph.groups[0].mode = Mode::stereo;
    check(impulse(graph) == Stereo { .5f, .25f }, "stereo split");
    graph.groups[0].mode = Mode::loop;
    graph.strips[1].sendDb = -90;
    check(impulse(graph) == Stereo {}, "serial loop");
    graph.groups[0].mix = .25f;
    check(impulse(graph) == Stereo { .375f, .1875f }, "parallel loop");
    graph.groups[0].bypass = true;
    check(impulse(graph) == Stereo { .5f, .25f }, "loop bypass");
    graph.groups[0] = {};
    graph.strips[1].bypass = true;
    check(impulse(graph) == Stereo { .5f, .25f }, "path bypass");
    graph.mappings[0] = { PathGraph::Target::mute, 0 };
    auto controls = defaults();
    controls[index(Param::routeMacroA)] = 100;
    graph.automate(controls);
    check(graph.strips[0].mute, "macro mapping");
}

/// Compare a direct path to two independent 128-sample convolvers and all four taps.
void alignment()
{
    PathGraph graph;
    graph.split(0, 0, 3);
    graph.insert(3, Kind::effect, unsigned(Slot::cabinet));
    graph.insert(5, Kind::effect, unsigned(Slot::cabinet2));
    auto rig = testRig(graph);
    auto engine = std::make_unique<Engine>();
    engine->prepare(48000);
    Buffer left(512), a(512), b(512), c(512), merge(512);
    left[0] = .5f;
    std::array taps { RigInputTap::Span { a.data(), nullptr, 512 }, RigInputTap::Span { b.data(), nullptr, 512 },
                      RigInputTap::Span { c.data(), nullptr, 512 } };
    std::array merges { RigInputTap::Span { merge.data(), nullptr, 512 } };
    RigInputTap tap {};
    tap.paths = taps;
    tap.merges = merges;
    engine->processRack(left.data(), nullptr, left.size(), rig.first, rig.second, RackPlayback { rig.chain }, 120, false, tap);
    check(left == a && a == b && b == c && c == merge && left[128] == .5f, "pre/post taps or mono compensation");
    check(engine->configuredLatency(rig.chain, false, false) == 128, "reported delay");
    graph.split(2, 2, 2);
    check(impulse(graph, 128) == Stereo { .5f, .25f }, "nested alignment");
}

/// At 42 667 Hz the three-millisecond detector rounds to 128 samples.
/// A low-latency cabinet adds 64. Both are bypassed to isolate their dry delays.
void unequalDelays()
{
    PathGraph graph;
    graph.split(0, 0, 3);
    graph.insert(3, Kind::effect, unsigned(Slot::cabinet));
    graph.insert(5, Kind::effect, unsigned(Slot::studioGate));
    auto rig = testRig(graph);
    rig.first[index(Param::studioGateLookahead)] = 1;
    auto engine = std::make_unique<Engine>();
    engine->prepareRig(42667, {}, CabinetConvolution::lowLatency);
    Buffer audio(256);
    audio.front() = .75f;
    engine->processRack(audio.data(), nullptr, audio.size(), rig.first, rig.second, RackPlayback { rig.chain }, 120, false);
    check(engine->activeRackLatency() == 128 && audio[128] == .75f && std::count(audio.begin(), audio.end(), 0.f) == 255,
          "0/64/128 sample alignment");
}

/// The center carries the only immediate impulse. Delay onset is musical time plus the manual offset.
void wetReturn()
{
    PathGraph graph;
    graph.split(0, 0, 2);
    graph.insert(2, Kind::effect, unsigned(Slot::digitalDelay));
    graph.groups[0].compensate = false;
    graph.strips[0].pan = -1;
    graph.strips[0].offset = 7;
    auto rig = testRig(graph);
    rig.first[index(Param::digitalDelayOn)] = 1;
    rig.first[index(Param::digitalDelayMix)] = 100;
    rig.first[index(Param::digitalDelayModulation)] = 0;
    rig.first[index(Param::digitalDelayTime)] = 20;
    auto engine = std::make_unique<Engine>();
    engine->prepare(48000);
    Buffer left(1100), right(1100);
    left[0] = right[0] = .25f;
    engine->processRack(left.data(), right.data(), left.size(), rig.first, rig.second, RackPlayback { rig.chain }, 120, false);
    check(left.front() == .25f && right.front() == .25f && engine->activeRackLatency() == 0, "dry signal duplicated");
    check(std::abs(left[967] - .25f) < .0001f && right[967] == 0, "wet-only delayed return");
}

/// A parallel return should contain only its own echo, even when the other bank uses the same pedal.
void independentReturns()
{
    PathGraph graph;
    graph.split(0, 0, 2, Mode::loop);
    graph.insert(3, Kind::effect, unsigned(Slot::digitalDelay));
    graph.groups[0].mix = .25f;
    graph.split(graph.size, graph.size, 2, Mode::loop);
    graph.insert(8, Kind::effect, unsigned(Slot::digitalDelay2));
    graph.groups[1].mix = .5f;
    auto rig = testRig(graph);
    for (auto* bank : { &rig.first, &rig.second })
    {
        (*bank)[index(Param::digitalDelayOn)] = 1;
        (*bank)[index(Param::digitalDelayMix)] = 100;
        (*bank)[index(Param::digitalDelayModulation)] = 0;
    }
    rig.first[index(Param::digitalDelayTime)] = 20;
    rig.second[index(Param::digitalDelayTime)] = 30;
    auto engine = std::make_unique<Engine>();
    engine->prepare(48000);
    Buffer audio(1600);
    audio[0] = .25f;
    engine->processRack(audio.data(), nullptr, audio.size(), rig.first, rig.second, RackPlayback { rig.chain }, 120, false);
    check(std::abs(audio[0] - .09375f) < .0001f && std::abs(audio[960] - .03125f) < .0001f
          && std::abs(audio[1440] - .09375f) < .0001f, "independent loop returns");
}

/// Verify legacy implicit pairs, ownership and the return between the fourth amp and its cabinet.
void extraLoop()
{
    PathGraph graph;
    check(graph.split(0, 0, 2) && graph.setRig(1, 2), "insert fourth rig");
    auto legacy = graph;
    legacy.erase(3, 5);
    auto encoded = legacy.encode();
    encoded[0] = '2';
    check(PathGraph::decode(encoded) == graph, "migrate implicit amp and cabinet");
    RackChain rack;
    check(!rack.setGraph(legacy), "missing explicit stages");
    auto bad = graph;
    std::swap(bad.nodes[3], bad.nodes[4]);
    check(!rack.setGraph(bad), "cabinet before amp");
    bad = graph;
    bad.nodes[3].id = 0;
    check(!rack.setGraph(bad), "foreign amplifier");
    graph.groups[0].compensate = false;
    graph.strips[0].mute = true;
    for (unsigned i = 0; i < PathGraph::rigParams.size(); ++i)
        if (PathGraph::rigParams[i] == Param::ampOn || PathGraph::rigParams[i] == Param::cabOn)
            graph.rigControls[1][i] = 0;
    check(graph.addLoop(4) && graph.insert(7, Kind::effect, unsigned(Slot::digitalDelay)), "extra post-amp insert");
    check(PathGraph::decode(graph.encode()) == graph, "extra loop recall");
    auto rig = testRig(graph);
    rig.first[index(Param::digitalDelayOn)] = 1;
    rig.first[index(Param::digitalDelayTime)] = 20;
    rig.first[index(Param::digitalDelayMix)] = 100;
    rig.first[index(Param::digitalDelayModulation)] = 0;
    auto engine = std::make_unique<Engine>();
    engine->prepare(48000);
    Buffer audio(1200);
    audio[0] = .25f;
    engine->processRack(audio.data(), nullptr, audio.size(), rig.first, rig.second, RackPlayback { rig.chain }, 120, false);
    check(engine->activeRackLatency() == 134 && audio[134] == 0 && std::abs(audio[1094] - .25f) < .0001f,
          "post-amp loop timing");
    check(graph.setRig(1, 0) && rack.setGraph(graph) && rack.contains(Slot::digitalDelay), "remove pair retained FX");
}

/// Alternate topologies with four active circuits, including mixer changes during the fade.
void activation()
{
    auto engine = std::make_unique<Engine>();
    engine->prepare(48000);
    auto rig = routingTemplate(RoutingTemplate::quad);
    RackPlayback playback { rig.chain };
    std::array<float, 128> left {}, right {};
    for (int block = 0; block < 60; ++block)
    {
        left.fill(.025f);
        right.fill(-.05f);
        if (block == 12)
            playback.chain = routingTemplate(RoutingTemplate::bass).chain;
        if (block == 32)
            playback.chain = rig.chain;
        if (block == 44)
            playback.chain.graph.strips[3].pan = 1;
#ifdef CYFRIN_CALLBACK_HEAP_PROBE
        const auto before = callbackHeapCalls();
#endif
        engine->processRack(left.data(), right.data(), left.size(), rig.first, rig.second, playback, 120, false);
#ifdef CYFRIN_CALLBACK_HEAP_PROBE
        check(before == callbackHeapCalls(), "heap activity in graph callback");
#endif
        for (unsigned i = 0; i < left.size(); ++i)
            check(std::isfinite(left[i]) && std::isfinite(right[i]), "non-finite graph output");
    }
    for (unsigned port = 0; port < 4; ++port)
        check(engine->pathPeaks(port)[1] > 0, "inactive amplifier lane");
}

/// Recall a dry rack before the old nested, panned delay fires. Only a carry
/// recall should emit the first echo and it must retain both outgoing merge gains.
void detachedEcho()
{
    for (bool carry : { false, true })
    {
        PathGraph graph;
        graph.split(0, 0, 3);
        graph.split(2, 2, 2);
        graph.insert(4, Kind::effect, unsigned(Slot::digitalDelay));
        graph.strips[0].pan = -1;
        auto rig = testRig(graph);
        rig.first[index(Param::digitalDelayOn)] = 1;
        rig.first[index(Param::digitalDelayMix)] = 100;
        rig.first[index(Param::digitalDelayModulation)] = 0;
        rig.first[index(Param::digitalDelayTime)] = 20;
        auto engine = std::make_unique<Engine>();
        engine->prepare(48000);
        RackPlayback playback { rig.chain };
        Buffer left(1200), right(1200);
        left[0] = right[0] = .3f;
        engine->processRack(left.data(), right.data(), 256, rig.first, rig.second, playback, 120, false);
        PathGraph next;
        next.split(0, 0, 4);
        playback.chain = testRig(next).chain;
        ++playback.removalRevisions[index(Slot::digitalDelay)];
        ++playback.tailRecallRevision;
        if (carry)
            playback.spilloverRemovals = slotBit(Slot::digitalDelay);
#ifdef CYFRIN_CALLBACK_HEAP_PROBE
        const auto before = callbackHeapCalls();
#endif
        engine->processRack(left.data() + 256, right.data() + 256, 944, rig.first, rig.second, playback, 120, false);
#ifdef CYFRIN_CALLBACK_HEAP_PROBE
        check(before == callbackHeapCalls(), "heap activity in tail handoff");
#endif
        check(std::abs(left[960] - (carry ? .05f : 0)) < .0001f && right[960] == 0, "nested spillover");
    }
}

/// The LR4 sum has unity amplitude and inverts a steady sine at the crossover frequency.
void crossover()
{
    for (auto hz : { 50, 500, 5000 })
    {
        PathGraph graph;
        graph.split(0, 0, 2, Mode::frequency);
        graph.groups[0].frequency = 500;
        auto rig = testRig(graph);
        auto engine = std::make_unique<Engine>();
        engine->prepare(48000);
        Buffer audio(48000);
        for (unsigned i = 0; i < audio.size(); ++i)
            audio[i] = .2f * std::sin(6.283185307179586 * hz * i / 48000.);
        engine->processRack(audio.data(), nullptr, audio.size(), rig.first, rig.second, RackPlayback { rig.chain }, 120, false);
        double energy = 0, nullEnergy = 0;
        for (unsigned i = 24000; i < audio.size(); ++i)
        {
            energy += audio[i] * audio[i];
            const auto residual = audio[i] + .2 * std::sin(6.283185307179586 * hz * i / 48000.);
            nullEnergy += residual * residual;
        }
        check(std::abs(energy / 24000 - .02) < .00001, "LR4 sum response");
        if (hz == 500)
            check(nullEnergy / 24000 < 1e-8, "LR4 phase at crossover");
    }
}
} // namespace

int main()
{
    topology();
    mixing();
    alignment();
    unequalDelays();
    wetReturn();
    independentReturns();
    extraLoop();
    detachedEcho();
    activation();
    crossover();
    std::cout << "Routing tests passed\n";
}
