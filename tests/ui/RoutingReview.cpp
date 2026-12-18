#include "apps/plugin/Processor.h"
#include "features/recorder/TakeLibrary.h"
#include "features/recorder/PortableProject.h"
#include "features/recorder/ProjectRecording.h"
#include "core/serialization/Wave.h"
#include "features/recorder/ProjectPlayback.h"
#include "features/midi/MidiSwitches.h"
#include "features/recorder/TakeReamp.h"
#include "ui/components/signal-chain/SignalChain.h"

#include <juce_audio_devices/juce_audio_devices.h>
#include <chrono>
#include <ctime>
#include <iostream>
#include <stdexcept>

namespace
{
using namespace cyfrin;
void check(bool ok, const char* reason)
{
    if (!ok)
        throw std::runtime_error(reason);
}

/// Exercise host chunk recall, reamp decoding and rejection before publication.
void recall(Processor& processor)
{
    processor.applyRoutingTemplate(RoutingTemplate::wetDryWet);
    auto chain = processor.routingState().chain;
    auto graph = chain.graph;
    graph.recordingMask = 3 | (1u << PathGraph::maxPaths);
    graph.strips[1].gainDb = -1.5f;
    graph.mappings[0] = { PathGraph::Target::pan, 2 };
    check(processor.editGraph(chain, graph), "host edit");
    chain = processor.routingState().chain;
    juce::MemoryBlock data;
    processor.getStateInformation(data);
    const auto rig = processor.decodeReampRig(data);
    check(rig && rig->playback.chain == chain, "reamp state");
    processor.joinRouting();
    processor.setStateInformation(data.getData(), int(data.getSize()));
    check(processor.routingState().chain == chain, "host restore");
    auto bad = juce::AudioProcessor::getXmlFromBinary(data.getData(), int(data.getSize()));
    check(bad && bad->getIntAttribute("version") == 121, "schema");
    bad->setAttribute("pathGraph", "1 5000000");
    juce::AudioProcessor::copyXmlToBinary(*bad, data);
    processor.setStateInformation(data.getData(), int(data.getSize()));
    check(processor.routingState().chain == chain && !processor.decodeReampRig(data), "invalid state replaced rack");
}

/// Send an impulse through a bypassed cabinet and the parallel direct path, then verify finalized WAVs.
void record()
{
    const auto folder = juce::File::getSpecialLocation(juce::File::tempDirectory)
                            .getNonexistentChildFile("Cyfrin-routing", "", false);
    check(folder.createDirectory().wasOk(), "temporary directory");
    RecordingProject song;
    song.folder = folder.getChildFile("Session");
    song.name = "Routing test";
    song.tracks.emplace_back();
    song.tracks.front().role = ProjectTrackRole::guitar;
    song.tracks.front().name = "Lead";
    const auto takes = song.folder.getChildFile("takes");
    check(takes.createDirectory().wasOk(), "project folder");
    auto recorder = std::make_unique<Recorder>();
    recorder->prepare(48000, 1, 2);
    auto rig = routingTemplate(RoutingTemplate::compression);
    auto graph = rig.chain.graph;
    graph.insert(2, PathGraph::Kind::effect, unsigned(Slot::cabinet));
    graph.recordingMask = 3 | (1u << PathGraph::maxPaths);
    check(rig.chain.setGraph(graph), "record graph");
    rig.first[index(Param::cabOn)] = rig.first[index(Param::compOn)] = rig.first[index(Param::output)] = 0;
    Recorder::StartOptions options;
    options.alignProcessed = true;
    options.routeStems = graph.recordingMask;
    auto engine = std::make_unique<Engine>();
    engine->prepare(48000);
    ProjectRecording placement;
    placement.sampleRate = song.sampleRate;
    placement.projectId = song.id;
    placement.primaryTrack = song.tracks.front().id;
    placement.dual = true;
    placement.start = 200;
    placement.offset = -10;
    placement.routeStems = options.routeStems;
    options.projectOverdub = true;
    options.projectJournal = placement.serialize();
    check(recorder->start(takes, std::move(options)), "arm recording");
    for (int i = 0; i < 2000 && recorder->state() == Recorder::State::opening; ++i)
        juce::Thread::sleep(2);
    check(recorder->state() == Recorder::State::recording, "start recording");
    juce::AudioBuffer<float> audio(2, 64);
    for (unsigned block = 0; block < 14; ++block)
    {
        if (block == 12)
            recorder->stop();
        audio.clear();
        if (block == 0 || block == 11)
            audio.setSample(0, 3, .25f);
        recorder->beginBlock(audio);
        engine->processRack(audio.getWritePointer(0), audio.getWritePointer(1), 64, rig.first, rig.second,
                            RackPlayback { rig.chain }, 120, false, recorder->inputGainTap(), false);
        recorder->endBlock(audio);
        recorder->endProjectBlock(true);
    }
    for (int i = 0; i < 2000 && Recorder::busy(recorder->state()); ++i)
        juce::Thread::sleep(2);
    const auto take = recorder->latestTake();
    check(take && take->frames == 768, "finalizing routing stems");
    for (auto name : { "Dry DI.wav", "Processed.wav", "Path A.wav", "Path B.wav", "Merge 1.wav" })
    {
        auto reader = openTakeStem(take->folder.getChildFile(name));
        check(reader && reader->lengthInSamples == 768 && reader->mapEntireFile(), name);
        juce::AudioBuffer<float> captured(2, 768);
        check(reader->read(&captured, 0, 768, 0, true, true), "read routing stem");
        for (int i = 0; i < 768; ++i)
            check(std::abs(captured.getSample(0, i) - (i == 3 || i == 707 ? .25f : 0)) < 1e-5f, name);
    }
    const std::array changes { TakeRoutingEvent { 11, rig.chain } };
    const auto file = folder.getChildFile("Routing.json");
    std::vector<TakeRoutingEvent> restored;
    std::vector<TakeAutomationEvent> automation;
    check(writeTakeAutomation(file, {}, changes).wasOk()
        && readTakeAutomation(file, 768, automation, &restored).wasOk()
        && restored.size() == 1 && restored.front().chain == rig.chain, "automation recall");
    const ReampRig saved { RackPlayback { rig.chain }, rig.first, rig.second };
    const auto render = reampTake(*take, folder, saved, false, false);
    check(render.status.wasOk(), "offline reamp");
    {
        auto reader = openTakeStem(render.folder.getChildFile("Reamped.wav"));
        juce::AudioBuffer<float> audio(2, 768);
        check(reader && reader->mapEntireFile() && reader->read(&audio, 0, 768, 0, true, true), "read reamp");
        for (int i = 0; i < 768; ++i)
            check(std::abs(audio.getSample(0, i) - (i == 3 || i == 707 ? .25f : 0)) < 1e-5f, "reamp alignment");
    }
    recorder.reset();
    auto unplaced = song;
    const auto result = placeProjectRecording(song, placement, *take);
    if (result.failed())
        throw std::runtime_error(result.getErrorMessage().toStdString());
    check(song.tracks.size() == 5 && song.save().wasOk(), "route arrangement tracks");
    for (unsigned i = 2; i < 5; ++i)
    {
        const auto& track = song.tracks[i];
        check(track.mute && track.clips.size() == 1 && track.clips.front().take == placement.id
            && track.clips.front().start == 190 && track.clips.front().offset == 0
            && track.clips.front().length == 768, "route clip alignment");
    }
    const auto portable = folder.getChildFile("Portable");
    const auto exported = exportPortableProject(song, portable, false);
    if (exported.failed())
        throw std::runtime_error(exported.getErrorMessage().toStdString());
    RecordingProject opened;
    check(RecordingProject::load(portable.getChildFile("project.json"), opened).wasOk() && opened.tracks.size() == 5
        && opened.resolveAsset(opened.tracks.back().clips.front().asset).existsAsFile(), "portable route audio");
    check(take->routeFile(1).moveFileTo(take->routeFile(1, true)), "simulate interrupted rename");
    auto recoveries = findProjectRecoveries(unplaced);
    juce::String warning;
    check(recoveries.size() == 1 && recoverProjectRecording(unplaced, recoveries.front(), warning).wasOk()
        && unplaced.tracks.size() == 5 && take->routeFile(1, true).existsAsFile(), "recover path taps");
    folder.deleteRecursively();
}

/// Drive JUCE drops across lanes and around the extra amp/cabinet pair.
void drag(Processor& processor)
{
    processor.applyRoutingTemplate(RoutingTemplate::dual);
    ui::SignalChain chain(processor);
    chain.setSize(970, 300);
    auto& target = static_cast<juce::DragAndDropTarget&>(chain);
    int skip = 0;
    const auto find = [&](auto&& self, juce::Component& root, Slot slot) -> ui::GearTile*
    {
        if (auto* tile = dynamic_cast<ui::GearTile*>(&root); tile && tile->isVisible() && tile->slot() == slot && skip-- <= 0)
            return tile;
        for (auto* child : root.getChildren())
            if (auto* tile = self(self, *child, slot))
                return tile;
        return nullptr;
    };
    const auto drop = [&](juce::Component& source, Slot destination, const char* origin)
    {
        auto* tile = find(find, chain, destination);
        check(tile != nullptr, "missing drag destination");
        const auto point = chain.getLocalPoint(tile, juce::Point<int> { 2, tile->getHeight() / 2 });
        const juce::DragAndDropTarget::SourceDetails details(origin, &source, point);
        check(target.isInterestedInDragSource(details), "drag rejected");
        target.itemDragMove(details);
        target.itemDropped(details);
    };
    ui::GearTile browser(Slot::drive, ui::GearTile::Style::browserList);
    drop(browser, Slot::amp2, "gear-browser");
    const auto before = processor.routingState().chain;
    check(before.graph.find(PathGraph::Kind::effect, unsigned(Slot::drive)) == 5, "browser insertion");
    auto* drive = find(find, chain, Slot::drive);
    check(drive != nullptr, "missing drive tile");
    drop(*drive, Slot::amp, "signal-chain");
    const auto after = processor.routingState().chain;
    check(after.graph.find(PathGraph::Kind::effect, unsigned(Slot::drive)) == 2, "cross-lane drop");
    processor.undoRouting();
    check(processor.routingState().chain == before, "failed drop undo");
    processor.redoRouting();
    check(processor.routingState().chain == after, "failed drop redo");

    processor.applyRoutingTemplate(RoutingTemplate::quad);
    chain.refresh();
    // Extra tiles reuse the primary slot's artwork. Target the second visible matching tile.
    skip = 1;
    drop(browser, Slot::amp, "gear-browser");
    const auto pre = processor.routingState().chain.graph;
    using Kind = PathGraph::Kind;
    check(pre.find(Kind::effect, unsigned(Slot::drive)) + 1 == pre.find(Kind::amp, 2), "pre-amp drop");
    ui::GearTile delay(Slot::digitalDelay, ui::GearTile::Style::browserList);
    skip = 1;
    drop(delay, Slot::cabinet, "gear-browser");
    const auto post = processor.routingState().chain.graph;
    const auto fx = post.find(Kind::effect, unsigned(Slot::digitalDelay));
    check(post.find(Kind::amp, 2) + 1 == fx && fx + 1 == post.find(Kind::cabinet, 2), "pre-cabinet drop");
}

/// Verify output isolation, cue priority and a learned CC muting the assigned return.
void auxiliaryOutput()
{
    juce::AudioProcessor::setTypeOfNextNewPlugin(juce::AudioProcessor::wrapperType_Standalone);
    auto processor = std::make_unique<Processor>();
    juce::AudioProcessor::setTypeOfNextNewPlugin(juce::AudioProcessor::wrapperType_Undefined);
    processor->setPlayConfigDetails(2, 4, 48000, 256);
    processor->setMonitorMuted(false);
    processor->prepareToPlay(48000, 256);
    PathGraph graph;
    graph.split(0, 0, 2);
    graph.mappings[0] = { PathGraph::Target::mute, 1 };
    graph.strips[1].auxiliary = true;
    graph.strips[1].pan = 1;
    check(processor->editGraph(processor->routingState().chain, graph), "output routing");
    juce::MidiBuffer midi;
    juce::AudioBuffer<float> channels(4, 256);
    const auto render = [&]
    {
        for (int i = 0; i < 4; ++i)
            std::fill_n(channels.getWritePointer(i), 256, i < 2 ? .25f : .7f);
        processor->processBlock(channels, midi);
    };
    for (int block = 0; block < 20; ++block)
        render();
    check(channels.getMagnitude(2, 0, 256) == 0 && channels.getMagnitude(3, 0, 256) > .01f
        && channels.getMagnitude(3, 0, 256) < .25f, "standalone 3/4 isolation");
    processor->standaloneProjectPlayback()->setCueEnabled(true);
    render();
    check(channels.getMagnitude(2, 0, 256) == 0 && channels.getMagnitude(3, 0, 256) == 0, "cue priority");
    processor->standaloneProjectPlayback()->setCueEnabled(false);
    auto& switches = *processor->standaloneMidiSwitches();
    const auto target = MidiSwitches::routingExpression(Param::routeMacroA);
    switches.learn(target);
    const auto expression = [&](int value)
    {
        midi.clear();
        midi.addEvent(juce::MidiMessage::controllerEvent(3, 11, value), 12);
        render();
        midi.clear();
        juce::Thread::sleep(15);
        juce::Timer::callPendingTimersSynchronously();
    };
    expression(12);
    check(switches.binding(target).number == 11 && channels.getMagnitude(3, 0, 256) > .01f, "routing learn");
    expression(127);
    for (int block = 0; block < 40; ++block)
        render();
    check(processor->automation().getRawParameterValue("route_macro_a")->load() == 100
          && channels.getMagnitude(3, 0, 256) < .0001f && channels.getMagnitude(0, 0, 256) > .01f, "routing CC isolation");
    processor->releaseResources();
}

/// Time the audio producer with the real WAV worker draining a disposable seven-stem take.
/// Run faster than real time to exercise the bounded queue without requiring a device.
void benchmarkRecorder()
{
    using Clock = std::chrono::steady_clock;
    const auto folder = juce::File::getSpecialLocation(juce::File::tempDirectory)
                            .getNonexistentChildFile("Cyfrin-stem-benchmark", "", false);
    check(folder.createDirectory().wasOk(), "benchmark folder");
    std::cout << "rate,frames,mean_us,max_us,budget_percent,over_budget,process_cpu_percent,backlog_frames,saved_frames\n";
    auto rig = routingTemplate(RoutingTemplate::quad);
    rig.chain.graph.recordingMask = 15 | (1u << PathGraph::maxPaths);
    const RackPlayback playback { rig.chain };
    for (int rate : { 44100, 48000, 88200, 96000 })
    {
        auto engine = std::make_unique<Engine>();
        engine->prepare(rate);
        for (int frames : { 32, 64, 128, 256, 512, 1024, 2048 })
        {
            auto recorder = std::make_unique<Recorder>();
            recorder->prepare(rate, 1, 2);
            Recorder::StartOptions options;
            options.alignProcessed = true;
            options.routeStems = rig.chain.graph.recordingMask;
            check(recorder->start(folder, std::move(options)), "record benchmark");
            for (int i = 0; i < 2000 && recorder->state() == Recorder::State::opening; ++i)
                juce::Thread::sleep(2);
            check(recorder->state() == Recorder::State::recording, "open benchmark");
            juce::AudioBuffer<float> audio(2, frames);
            const auto callback = [&]
            {
                recorder->beginBlock(audio);
                engine->processRack(audio.getWritePointer(0), audio.getWritePointer(1), frames, rig.first, rig.second,
                                    playback, 120, false, recorder->inputGainTap(), false);
                recorder->endBlock(audio);
            };
            int late = 0, backlog = 0;
            double sum = 0, worst = 0;
            const auto cpu = std::clock();
            for (int n = 0; n < 32768; n += frames)
            {
                for (int i = 0; i < frames; ++i)
                    audio.setSample(0, i, .1f * std::sin(.019f * (n + i)));
                const auto begin = Clock::now();
                callback();
                const auto us = std::chrono::duration<double, std::micro>(Clock::now() - begin).count();
                sum += us;
                worst = std::max(worst, us);
                late += us > frames * 1e6 / rate;
                backlog = std::max(backlog, recorder->queuedWriteFrames());
            }
            const auto cpuSeconds = double(std::clock() - cpu) / CLOCKS_PER_SEC;
            recorder->stop();
            for (int n = 0; n < 134; n += frames)
            {
                audio.clear();
                callback();
            }
            for (int i = 0; i < 2000 && Recorder::busy(recorder->state()); ++i)
                juce::Thread::sleep(2);
            const auto take = recorder->latestTake();
            check(take && take->frames == 32768 && take->folder.getChildFile("Path D.wav").existsAsFile(), "lost frames");
            std::cout << rate << ',' << frames << ',' << sum * frames / 32768 << ',' << worst << ','
                      << 100 * sum * rate / (32768 * 1e6) << ',' << late << ',' << cpuSeconds * rate * 100 / 32768
                      << ',' << backlog << ',' << take->frames << '\n';
        }
    }
    folder.deleteRecursively();
}

/// Load four independent NAM voices, a custom IR and dual microphones, then check the
/// saved snapshot through both the live processor and an independently prepared renderer.
void fourAssets(const juce::File& model)
{
    const auto folder = juce::File::getSpecialLocation(juce::File::tempDirectory)
        .getNonexistentChildFile("Cyfrin-four", "", false);
    check(folder.createDirectory().wasOk(), "asset test folder");
    const auto cleanup = juce::ScopeGuard { [&] { folder.deleteRecursively(); } };
    const auto ir = folder.getChildFile("Speaker.wav");
    Wave impulse;
    impulse.left.resize(256);
    impulse.left[0] = 1;
    impulse.left[40] = -.45f;
    writeWave(ir.getFullPathName().toStdString(), impulse);
    auto processor = std::make_unique<Processor>();
    processor->applyRoutingTemplate(RoutingTemplate::quad);
    processor->prepareToPlay(96000, 128);
    const auto wait = [&]
    {
        for (int i = 0; i < 3000 && processor->rigAssetsPreparing(); ++i)
            juce::Thread::sleep(2);
        check(!processor->rigAssetsPreparing(), "four-asset load timeout");
    };
    wait();
    // A capture on the fourth lane alone must determine the latency at the join.
    processor->requestAsset(Slot::amp4, model);
    wait();
    processor->prepareToPlay(96000, 128);
    const auto fourthLatency = processor->getLatencySamples();
    for (auto slot : rigAmpSlots)
        if (slot != Slot::amp4)
            processor->requestAsset(slot, model);
    processor->requestAsset(Slot::cabinet3, ir);
    processor->selectCabinetModel(Slot::cabinet4, CabinetModel::crossbeam);
    wait();
    processor->selectCabinetMicrophone(Slot::cabinet4, CabinetMicrophone::coilD1);
    wait();
    processor->selectCabinetBlendMicrophone(Slot::cabinet4, CabinetMicrophone::weftR1);
    wait();
    processor->selectCabinetMicAdjustment(Slot::cabinet4, CabinetMic::first, CabinetModel::crossbeam,
        CabinetMicrophone::coilD1, { 4, 2, 1 });
    wait();
    const auto chain = processor->routingState().chain;
    auto edited = chain.graph;
    edited.rigControls[1][0] = -5;
    check(processor->editGraph(chain, edited), "fourth voice tone controls");
    juce::MemoryBlock state;
    processor->getStateInformation(state);
    const auto rig = processor->decodeReampRig(state);
    check(rig && rig->dependencies.size() == 5 && rig->playback.chain.graph == edited, "four-asset reamp recall");
    auto assets = rig->prepareAssets(96000);
    for (const auto& voice : assets.models)
        check(voice && voice->loaded(), "missing NAM instance");
    const auto latency = 134 + assets.models.back()->conversionLatency();
    check(latency > 134 && fourthLatency == int(latency), "isolated fourth NAM reported latency");
    check(assets.cabinets[2] && assets.cabinets[3], "missing cabinet response");
    processor->applyRoutingTemplate(RoutingTemplate::classic);
    processor->setStateInformation(state.getData(), int(state.getSize()));
    wait();
    const auto cab = processor->assetStatus(Slot::cabinet4);
    check(cab.cabinet == CabinetModel::crossbeam && cab.primaryAdjustment.lateralMm == 4
        && cab.blendMicrophone == CabinetMicrophone::weftR1 && processor->assetStatus(Slot::cabinet3).custom,
        "extra cabinet recall");
    for (auto slot : rigAmpSlots)
        check(processor->assetStatus(slot).custom, "NAM state lost");
    processor->prepareToPlay(96000, 128);
    check(processor->getLatencySamples() == int(latency), "four NAM reported latency");
    auto offline = std::make_unique<Engine>();
    offline->prepareRig(96000, std::move(assets));
    juce::AudioBuffer<float> audio(2, 128);
    juce::MidiBuffer midi;
    std::array<float, 128> l, r;
    for (int block = 0; block < 32; ++block)
    {
        for (int i = 0; i < 128; ++i)
        {
            l[i] = r[i] = .12f * std::sin(.031f * (block * 128 + i));
            audio.setSample(0, i, l[i]);
            audio.setSample(1, i, r[i]);
        }
        processor->processBlock(audio, midi);
        offline->processRack(l.data(), r.data(), 128, rig->primary, rig->duplicates, rig->playback, 120, false);
        for (int i = 0; i < 128; ++i)
            check(std::abs(audio.getSample(0, i) - l[i]) < 1e-5f && std::abs(audio.getSample(1, i) - r[i]) < 1e-5f,
                  "four NAM live and offline disagree");
    }
    for (unsigned i = 0; i < 4; ++i)
        check(offline->pathPeaks(i)[1] > 0, "silent NAM return");
    processor->releaseResources();
}

/// Export two LV2 StateString values with identical pedal parameters. Only the
/// graph's fourth return changes. This distinguishes host recall from fallback.
void hostFixtures(const juce::File& folder)
{
    check(folder.createDirectory().wasOk(), "host fixture directory");
    auto processor = std::make_unique<Processor>();
    processor->applyRoutingTemplate(RoutingTemplate::quad);
    for (const auto muted : { false, true })
    {
        const auto chain = processor->routingState().chain;
        auto graph = chain.graph;
        for (unsigned i = 0; i < 4; ++i)
            graph.strips[i].mute = muted || i != 3;
        graph.mappings[0] = { PathGraph::Target::mute, 3 };
        if (muted)
            graph.mappings[0] = {};
        check(processor->editGraph(chain, graph), "host graph");
        juce::MemoryBlock chunk;
        processor->getStateInformation(chunk);
        check(folder.getChildFile(muted ? "muted.txt" : "fourth.txt").replaceWithText(chunk.toBase64Encoding()),
              "host chunk");
    }
}

#if JUCE_LINUX && JUCE_ALSA
/// Opt-in device clock fixture. The synthetic rig runs in private scratch. No
/// device input is opened and every channel handed back to ALSA contains zeros.
class SilentOutput final : public juce::AudioIODeviceCallback
{
public:
    /// Prepare a fixed four-channel standalone rig before the device starts.
    SilentOutput()
    {
        juce::AudioProcessor::setTypeOfNextNewPlugin(juce::AudioProcessor::wrapperType_Standalone);
        processor = std::make_unique<Processor>();
        juce::AudioProcessor::setTypeOfNextNewPlugin(juce::AudioProcessor::wrapperType_Undefined);
        processor->setPlayConfigDetails(2, 4, 48000, 256);
        processor->setMonitorMuted(false);
        processor->applyRoutingTemplate(RoutingTemplate::quad);
        const auto chain = processor->routingState().chain;
        auto graph = chain.graph;
        graph.strips[3].auxiliary = true;
        graph.strips[3].pan = 1;
        check(processor->editGraph(chain, graph), "device graph");
        processor->prepareToPlay(48000, 256);
    }
    void audioDeviceAboutToStart(juce::AudioIODevice*) override {}
    void audioDeviceStopped() override { processor->releaseResources(); }

    /// Only the progress counter crosses threads before device stop joins this callback.
    void audioDeviceIOCallbackWithContext(const float* const*, int inputs, float* const* outputs, int count, int frames,
                                          const juce::AudioIODeviceCallbackContext&) override
    {
        for (int i = 0; i < count; ++i)
            if (outputs[i])
                std::fill_n(outputs[i], frames, 0.f);
        if (count != 4 || inputs || frames != 256)
        {
            invalid = true;
            return;
        }
        scratch.clear();
        for (int i = 0; i < frames; ++i)
        {
            auto input = .08f * std::sin(.03f * float(phase++));
            scratch.setSample(0, i, input);
            scratch.setSample(1, i, input);
        }
        midi.clear();
        const auto start = std::chrono::steady_clock::now();
        processor->processBlock(scratch, midi);
        const auto elapsed = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - start).count();
        peakUs = std::max(peakUs, elapsed);
        for (int i = 0; i < 4; ++i)
            peaks[i] = std::max(peaks[i], scratch.getMagnitude(i, 0, frames));
        ++blocks;
    }

    std::atomic<unsigned> blocks {};
    std::array<float, 4> peaks {};
    double peakUs = 0;
    bool invalid = false;

private:
    unsigned phase = 0;
    std::unique_ptr<Processor> processor;
    juce::MidiBuffer midi;
    juce::AudioBuffer<float> scratch { 4, 256 };
};

/// Select only the explicitly named playback device. Use no system fallback.
void checkOutputs(const juce::String& name)
{
    std::unique_ptr<juce::AudioIODeviceType> type(juce::AudioIODeviceType::createAudioIODeviceType_ALSA());
    check(type != nullptr, "ALSA unavailable");
    type->scanForDevices();
    const auto outputs = type->getDeviceNames(false);
    if (!outputs.contains(name))
        throw std::runtime_error(outputs.joinIntoString(" | ").toStdString());
    SilentOutput callback;
    std::unique_ptr<juce::AudioIODevice> device(type->createDevice(name, {}));
    check(device != nullptr, "ALSA device creation");
    const auto error = device->open({}, juce::BigInteger(15), 48000, 256);
    if (error.isNotEmpty())
        throw std::runtime_error(error.toStdString());
    check(device->getActiveInputChannels().isZero() && device->getActiveOutputChannels().toInteger() == 15
          && device->getCurrentSampleRate() == 48000 && device->getCurrentBufferSizeSamples() == 256, "unexpected device format");
    device->start(&callback);
    for (int i = 0; i < 1000 && callback.blocks.load() < 960; ++i)
        juce::Thread::sleep(10);
    device->stop();
    const int xruns = device->getXRunCount();
    device->close();
    std::cout << name << " 48000 Hz, 256 frames, blocks " << callback.blocks.load() << ", peak us " << callback.peakUs
              << ", xruns " << xruns << ", internal peaks";
    for (auto level : callback.peaks)
        std::cout << ' ' << level;
    std::cout << '\n';
    check(!callback.invalid && callback.blocks.load() >= 960 && callback.peaks[0] > 0 && callback.peaks[1] > 0
        && callback.peaks[2] == 0 && callback.peaks[3] > 0, "device clock or internal routing");
}
#endif

/// Capture the actual shared Studio editor without opening an audio device.
void snapshot(Processor& processor, const juce::File& folder)
{
    check(folder.createDirectory().wasOk(), "screenshot folder");
    for (auto choice : { RoutingTemplate::quad, RoutingTemplate::wetDryWet, RoutingTemplate::dual })
    {
        processor.applyRoutingTemplate(choice);
        std::unique_ptr<juce::AudioProcessorEditor> editor(processor.createEditor());
        editor->setSize(1440, 900);
        const auto image = editor->createComponentSnapshot(editor->getLocalBounds());
        juce::FileOutputStream out(folder.getChildFile(juce::String(int(choice)) + ".png"));
        check(out.setPosition(0) && out.truncate().wasOk() && juce::PNGImageFormat().writeImageToStream(image, out), "PNG");
    }
}
} // namespace

int main(int argc, char** argv)
{
    try
    {
        juce::ScopedJuceInitialiser_GUI init;
        if (argc == 3 && juce::String(argv[1]) == "--host")
        {
            hostFixtures(juce::File(argv[2]));
            return 0;
        }
#if JUCE_LINUX && JUCE_ALSA
        if (argc == 3 && juce::String(argv[1]) == "--outputs")
        {
            checkOutputs(argv[2]);
            return 0;
        }
#endif
        if (argc == 2 && juce::String(argv[1]) == "--benchmark")
        {
            benchmarkRecorder();
            return 0;
        }
        auto processor = std::make_unique<Processor>();
        recall(*processor);
        drag(*processor);
        auxiliaryOutput();
        record();
        if (argc == 3 && juce::String(argv[1]) == "--nam")
            fourAssets(juce::File(argv[2]));
        if (argc == 2)
            snapshot(*processor, juce::File(argv[1]));
        std::cout << "Routing state and stem checks passed\n";
    }
    catch (const std::exception& error)
    {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
