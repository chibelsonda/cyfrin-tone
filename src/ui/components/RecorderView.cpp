#include "ui/components/RecorderView.h"

#include "apps/plugin/Processor.h"
#include "features/practice/PracticeSession.h"
#include "features/recorder/TakeLibrary.h"
#include "features/recorder/TakeReamp.h"
#include "infrastructure/devices/AudioFilePlayer.h"
#include "ui/controls/TransportTime.h"
#include "ui/theme/StudioTheme.h"
#include "ui/theme/WaveformColours.h"

#include <algorithm>
#include <array>
#include <exception>
#include <utility>

namespace cyfrin::ui
{
namespace
{
juce::File defaultFolder()
{
    auto root = juce::File::getSpecialLocation(juce::File::userMusicDirectory);
    if (!root.isDirectory())
        root = juce::File::getSpecialLocation(juce::File::userDocumentsDirectory);
    return root.getChildFile("Cyfrin Tone").getChildFile("Recordings");
}

Rectangle<int> waveformArea(Graphics& graphics, Rectangle<int> area, const String& caption)
{
    graphics.setColour(recessed);
    graphics.fillRoundedRectangle(area.toFloat(), panelRadius);
    area.reduce(12, 5);
    drawText(graphics, caption, area.removeFromTop(20), 13.0f, foreground, juce::Justification::centredLeft, true);
    graphics.setColour(inactive);
    graphics.drawHorizontalLine(area.getCentreY(), static_cast<float>(area.getX()), static_cast<float>(area.getRight()));
    return area;
}
} // namespace

RecorderView::RecorderView(Processor& owner, const juce::Value& colour)
    : processor(owner), recorder(*owner.standaloneRecorder()), player(*owner.standalonePlayback()),
      practice(*owner.standalonePractice()), backing(owner, colour, PracticeView::Layout::embedded),
      destination(defaultFolder())
{
    setOpaque(true);
    setTitle("Recorder");
    formats.registerBasicFormats();
    playbackSource.setTitle("Recorded track to audition");
    rebuildAuditionChoices({});
    playbackSource.onChange = [this]
    {
        const auto selected = playbackSource.getSelectedId();
        if (selected == locateItem)
        {
            playbackSource.setSelectedId(auditionItem, juce::dontSendNotification);
            locateReamp();
            return;
        }
        if (selected != auditionItem)
            player.stop();
        auditionItem = selected;
        updateAuditionSource();
    };
    play.setTitle("Play recorded take");
    for (auto* component : std::array<juce::Component*, 22> { &record, &pause, &stop, &play, &folder, &reveal,
        &playbackSource, &status, &elapsed, &path, &backing, &linkBacking, &colourLabel, &colourChoice, &countInLabel,
        &countIn, &takeLabel, &takeChoice, &refresh, &exportButton, &reampButton, &savePracticeMix })
        addAndMakeVisible(*component);
    linkBacking.setToggleState(true, juce::dontSendNotification);
    linkBacking.setTooltip("Start the backing track from its playhead and follow the recording transport");
    savePracticeMix.setTooltip("Save a stereo WAV with the processed guitar and backing at the Practice monitor levels");
    colourLabel.setText("Waveform color", juce::dontSendNotification);
    colourLabel.setFont(font(12.0f));
    colourLabel.setColour(juce::Label::textColourId, secondary);
    colourChoice.setTitle("Waveform color");
    for (std::size_t i = 0; i < waveformColours.size(); ++i)
        colourChoice.addItem(waveformColours[i].name, static_cast<int>(i + 1));
    colourChoice.getSelectedIdAsValue().referTo(colour);
    countInLabel.setText("Count-in", juce::dontSendNotification);
    countInLabel.setFont(font(12.0f));
    countInLabel.setColour(juce::Label::textColourId, secondary);
    countIn.setTitle("Recording count-in");
    countIn.setTooltip("Count in using the tempo and click level from Practice");
    countIn.addItem("Off", 1);
    countIn.addItem("1 bar", 2);
    countIn.addItem("2 bars", 3);
    countIn.setSelectedId(1, juce::dontSendNotification);
    takeLabel.setText("Saved takes", juce::dontSendNotification);
    takeLabel.setFont(font(12.0f));
    takeLabel.setColour(juce::Label::textColourId, secondary);
    takeChoice.setTitle("Saved takes");
    takeChoice.onChange = [this]
    {
        const auto index = takeChoice.getSelectedItemIndex();
        if (index >= 0 && static_cast<std::size_t>(index) < savedTakes.size())
            setTake(savedTakes[static_cast<std::size_t>(index)]);
    };
    refresh.setTooltip("Rescan the recording folder for saved takes");
    refresh.onClick = [this] { requestTakeScan(); };
    exportButton.setTitle("Export saved take");
    exportButton.setTooltip("Export either stem or both in WAV or FLAC");
    exportButton.onClick = [this] { showExportMenu(); };
    reampButton.setTitle("Reamp saved take");
    reampButton.setTooltip("Render the saved Dry DI through the current rig to a new stereo WAV");
    reampButton.onClick = [this] { startReamp(); };
    record.setColour(juce::TextButton::buttonColourId, amberDark);
    record.setTooltip("Record the dry DI and processed guitar as a WAV pair");
    status.setColour(juce::Label::textColourId, foreground);
    status.setFont(font(13.0f));
    elapsed.setColour(juce::Label::textColourId, accent);
    elapsed.setFont(font(18.0f, true));
    elapsed.setJustificationType(juce::Justification::centredRight);
    path.setColour(juce::Label::textColourId, secondary);
    path.setFont(font(12.0f));
    path.setText(destination.getFullPathName(), juce::dontSendNotification);
    path.setTooltip(destination.getFullPathName());

    record.onClick = [this] { startTake(); };
    pause.onClick = [this] { recorder.togglePause(); };
    stop.setTooltip("Stop the take or cancel the count-in");
    stop.onClick = [this]
    {
        recorder.stop();
        player.stop();
    };
    play.onClick = [this]
    {
        if (!take || Recorder::busy(recorder.state()))
            return;
        const auto file = auditionFile();
        if (player.load(file).failed() || !player.play())
            showMessage("Could not open this recording for playback.");
    };
    folder.onClick = [this] { selectFolder(); };
    reveal.onClick = [this]
    {
        if (take)
            take->folder.startAsProcess();
    };
    timerCallback();
    if (!scanning)
        requestTakeScan();
    startTimerHz(16);
}

void RecorderView::startTake()
{
    if (Recorder::busy(recorder.state()))
        return;
    if (linkBacking.getToggleState() && practice.isChangingTrack())
        return;
    if (const auto made = destination.createDirectory(); made.failed())
    {
        showMessage("Could not create the recording folder. " + made.getErrorMessage());
        return;
    }
    player.stop();
    auto& track = practice.backingTrack();
    Recorder::StartOptions options;
    options.countInBeats = countIn.getSelectedItemIndex() * Metronome::beatsPerBar;
    options.tempo = processor.displayTempo();
    options.savePracticeMix = savePracticeMix.getToggleState();
    if (linkBacking.getToggleState() && track.duration() > 0.0)
    {
        track.pause();
        options.cueBacking = [&track] { return track.cueForRecording(); };
    }
    if (recorder.start(destination, std::move(options)))
    {
        previewTake = juce::File {};
        timerCallback();
    }
    else
        showMessage(recorder.ready() ? "Could not start recording." : "Select an active audio input first.");
}

void RecorderView::selectFolder()
{
    chooser = std::make_unique<juce::FileChooser>("Choose recording folder", destination);
    chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
        [safe = juce::Component::SafePointer<RecorderView>(this)](const juce::FileChooser& selection)
        {
            if (auto* self = safe.getComponent())
            {
                const auto chosen = selection.getResult();
                if (chosen.isDirectory() && !Recorder::busy(self->recorder.state()))
                {
                    if (self->destination != chosen)
                    {
                        self->setTake(std::nullopt);
                        self->savedTakes.clear();
                        self->takeChoice.clear(juce::dontSendNotification);
                        self->pendingSelection = juce::File {};
                    }
                    self->destination = chosen;
                    self->path.setText(chosen.getFullPathName(), juce::dontSendNotification);
                    self->path.setTooltip(chosen.getFullPathName());
                    self->requestTakeScan();
                }
            }
        });
}

void RecorderView::showExportMenu()
{
    const juce::Component::SafePointer<RecorderView> safe(this);
    juce::PopupMenu menu;
    menu.setLookAndFeel(&getLookAndFeel());
    if (take && !Recorder::busy(recorder.state()))
    {
        struct FormatChoice
        {
            const char* name;
            TakeExportFormat format;
            int bits;
        };
        constexpr std::array formatsToOffer {
            FormatChoice { "WAV 24-bit", TakeExportFormat::wav, 24 },
            FormatChoice { "WAV 16-bit", TakeExportFormat::wav, 16 },
            FormatChoice { "FLAC 24-bit", TakeExportFormat::flac, 24 },
            FormatChoice { "FLAC 16-bit", TakeExportFormat::flac, 16 }
        };
        const auto addFormats = [&](const char* title, TakeStems stems)
        {
            juce::PopupMenu submenu;
            for (const auto& choice : formatsToOffer)
            {
                const TakeExportOptions options { stems, choice.format, choice.bits };
                submenu.addItem(choice.name, [safe, selected = *take, options]
                {
                    if (auto* self = safe.getComponent())
                        self->chooseOutputFolder(selected.folder, OutputAction::exportStems,
                            [selected, options](const juce::File& directory) { return exportTake(selected, directory, options); });
                });
            }
            menu.addSubMenu(title, submenu);
        };
        addFormats("Both stems", TakeStems::both);
        addFormats("Dry DI", TakeStems::dry);
        addFormats("Processed", TakeStems::processed);
    }
    if (lastExport != juce::File {} || lastReamp != juce::File {})
        menu.addSeparator();
    const auto addReveal = [&](const char* label, const juce::File& directory)
    {
        if (directory != juce::File {})
            menu.addItem(label, directory.isDirectory(), false, [directory] { directory.startAsProcess(); });
    };
    addReveal("Show last export", lastExport);
    addReveal("Show last reamp", lastReamp);
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&exportButton).withDeletionCheck(*this));
}

void RecorderView::startReamp()
{
    if (!take || writingOutput || Recorder::busy(recorder.state()))
        return;

    try
    {
        auto rig = processor.snapshotReampRig();
        chooseOutputFolder(take->folder, OutputAction::reamp,
            [selected = *take, rig = std::move(rig)](const juce::File& directory) { return reampTake(selected, directory, rig); });
    }
    catch (const std::exception& error)
    {
        showMessage("Reamp failed. " + String::fromUTF8(error.what()));
    }
}

void RecorderView::chooseOutputFolder(const juce::File& takeFolder, OutputAction action, OutputJob job)
{
    if (writingOutput)
        return;

    writingOutput = true;
    timerCallback();
    const auto reamping = action == OutputAction::reamp;
    const auto& previous = reamping ? lastReamp : lastExport;
    outputChooser = std::make_unique<juce::FileChooser>(reamping ? "Choose reamp folder" : "Choose export folder",
        previous.isDirectory() ? previous.getParentDirectory() : takeFolder.getParentDirectory());
    const juce::Component::SafePointer<RecorderView> safe(this);
    outputChooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
        [safe, action, takeFolder, job = std::move(job)](const juce::FileChooser& selection)
        {
            auto* self = safe.getComponent();
            if (self == nullptr)
                return;
            const auto directory = selection.getResult();
            if (directory == juce::File {})
            {
                self->writingOutput = false;
                self->timerCallback();
                return;
            }

            const auto reamping = action == OutputAction::reamp;
            auto& button = reamping ? self->reampButton : self->exportButton;
            button.setButtonText(String::fromUTF8(reamping ? "Reamping…" : "Exporting…"));
            self->fileJobs.addJob([safe, directory, action, takeFolder, job]
            {
                const auto result = [&]() -> TakeFileResult
                {
                    try
                    {
                        return job(directory);
                    }
                    catch (const std::exception& error)
                    {
                        return { juce::Result::fail(String::fromUTF8(error.what())), {} };
                    }
                }();
                juce::MessageManager::callAsync([safe, action, takeFolder, result]
                {
                    if (auto* view = safe.getComponent())
                        view->finishOutput(action, takeFolder, result);
                });
            });
        });
}

void RecorderView::finishOutput(OutputAction action, const juce::File& takeFolder, TakeFileResult result)
{
    writingOutput = false;
    const auto reamping = action == OutputAction::reamp;
    auto& button = reamping ? reampButton : exportButton;
    button.setButtonText(String::fromUTF8(reamping ? "Reamp…" : "Export…"));
    if (result.status.wasOk())
    {
        auto& folder = reamping ? lastReamp : lastExport;
        folder = std::move(result.folder);
        pendingOutputNotice = String(reamping ? "Reamped to " : "Exported to ") + folder.getFullPathName();
        if (reamping)
            noteReampVersion(takeFolder, folder.getChildFile("Reamped.wav"), result.warning.isNotEmpty());
        if (result.warning.isNotEmpty())
            pendingOutputNotice = result.warning + " The WAV is in " + folder.getFullPathName();
    }
    else
        pendingOutputNotice = String(reamping ? "Reamp failed. " : "Export failed. ") + result.status.getErrorMessage();
    timerCallback();
}

void RecorderView::requestTakeScan()
{
    takeChoice.setTextWhenNothingSelected(String::fromUTF8("Reading saved takes…"));
    refresh.setEnabled(false);
    if (scanning)
    {
        scanRequested = true;
        return;
    }

    scanning = true;
    const juce::Component::SafePointer<RecorderView> safe(this);
    fileJobs.addJob([safe, directory = destination]
    {
        auto found = scanSavedTakes(directory);
        if (const auto* job = juce::ThreadPoolJob::getCurrentThreadPoolJob(); job != nullptr && job->shouldExit())
            return;

        juce::MessageManager::callAsync([safe, found = std::move(found)]() mutable
        {
            if (auto* self = safe.getComponent())
            {
                self->scanning = false;
                if (self->scanRequested)
                {
                    self->scanRequested = false;
                    self->requestTakeScan();
                }
                else
                {
                    self->updateSavedTakes(std::move(found));
                    self->timerCallback();
                }
            }
        });
    });
}

void RecorderView::updateSavedTakes(std::vector<Recorder::Take> takes)
{
    auto preferred = pendingSelection;
    if (preferred == juce::File {} && take)
        preferred = take->folder;
    pendingSelection = juce::File {};
    savedTakes = std::move(takes);
    takeChoice.clear(juce::dontSendNotification);
    takeChoice.setTextWhenNothingSelected("No saved takes in this folder");

    int selected = 0;
    for (std::size_t i = 0; i < savedTakes.size(); ++i)
    {
        const auto& entry = savedTakes[i];
        const auto index = static_cast<int>(i);
        takeChoice.addItem(entry.folder.getFileName() + String::fromUTF8("  ·  ") + transportTime(entry.seconds()), index + 1);
        if (entry.folder == preferred)
            selected = index;
    }
    if (savedTakes.empty())
    {
        setTake(std::nullopt);
        return;
    }
    takeChoice.setSelectedItemIndex(selected, juce::dontSendNotification);
    setTake(savedTakes[static_cast<std::size_t>(selected)]);
}

void RecorderView::setTake(std::optional<Recorder::Take> selected)
{
    if (!selected || selected->folder != previewTake)
        previewTake = juce::File {};
    const auto changed = !take || !selected || take->folder != selected->folder;
    if (changed)
    {
        player.stop();
        reampVersions.clear();
        pendingReampSelection = juce::File {};
    }
    take = std::move(selected);
    if (take)
    {
        dryWave.setSource(new juce::FileInputSource(take->dryFile(), true));
        wetWave.setSource(new juce::FileInputSource(take->wetFile(), true));
    }
    else
    {
        dryWave.clear();
        wetWave.clear();
    }
    if (changed)
        rebuildAuditionChoices({});
    requestReampScan();
}

void RecorderView::locateReamp()
{
    if (!take || writingOutput || Recorder::busy(recorder.state()))
        return;
    writingOutput = true;
    timerCallback();
    outputChooser = std::make_unique<juce::FileChooser>("Locate reamp WAV",
        lastReamp.isDirectory() ? lastReamp : take->folder.getParentDirectory(), "*.wav");
    const juce::Component::SafePointer<RecorderView> safe(this);
    outputChooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
        [safe, selected = *take](const juce::FileChooser& selection)
        {
            auto* self = safe.getComponent();
            if (self == nullptr)
                return;
            const auto file = selection.getResult();
            if (file == juce::File {})
            {
                self->writingOutput = false;
                self->timerCallback();
                return;
            }
            self->fileJobs.addJob([safe, selected, file]
            {
                const auto result = linkReampVersion(selected, file);
                juce::MessageManager::callAsync([safe, takeFolder = selected.folder, file, result]
                {
                    if (auto* view = safe.getComponent())
                    {
                        view->writingOutput = false;
                        if (result == ReampLink::incompatible)
                            view->pendingOutputNotice = "Choose a reamped WAV with this take's sample rate and length, including its four-second tail.";
                        else
                        {
                            const auto sessionOnly = result == ReampLink::sessionOnly;
                            view->noteReampVersion(takeFolder, file, sessionOnly);
                            view->pendingOutputNotice = sessionOnly ? "Reamp added for this session. The link could not be saved."
                                                                    : "Linked reamp " + file.getFullPathName();
                        }
                        view->timerCallback();
                    }
                });
            });
        });
}

void RecorderView::noteReampVersion(const juce::File& takeFolder, const juce::File& file, bool sessionOnly)
{
    if (sessionOnly && std::none_of(sessionReamps.begin(), sessionReamps.end(), [&](const SessionReamp& entry)
        { return entry.takeFolder == takeFolder && entry.file == file; }))
        sessionReamps.push_back({ takeFolder, file });
    if (take && take->folder == takeFolder)
    {
        pendingReampSelection = file;
        requestReampScan();
    }
}

void RecorderView::requestReampScan()
{
    ++reampScanRevision;
    scanReamps();
}

void RecorderView::scanReamps()
{
    if (scanningReamps || !take)
        return;

    scanningReamps = true;
    std::vector<juce::File> sessionFiles;
    for (const auto& entry : sessionReamps)
        if (entry.takeFolder == take->folder)
            sessionFiles.push_back(entry.file);

    const juce::Component::SafePointer<RecorderView> safe(this);
    fileJobs.addJob([safe, selection = *take, sessionFiles = std::move(sessionFiles), revision = reampScanRevision]
    {
        auto versions = scanReampVersions(selection, sessionFiles);
        if (audioFileJobCancelled())
            return;
        juce::MessageManager::callAsync([safe, versions = std::move(versions), revision]() mutable
        {
            if (auto* self = safe.getComponent())
            {
                self->scanningReamps = false;
                if (revision != self->reampScanRevision)
                {
                    self->scanReamps();
                    return;
                }

                const auto previous = self->auditionFile();
                const auto pending = std::exchange(self->pendingReampSelection, {});
                self->reampVersions = std::move(versions);
                self->rebuildAuditionChoices(self->player.isPlaying() || pending == juce::File {} ? previous : pending);
                if (self->auditionFile() != previous)
                    self->player.stop();
                self->timerCallback();
            }
        });
    });
}

void RecorderView::rebuildAuditionChoices(const juce::File& preferred)
{
    playbackSource.clear(juce::dontSendNotification);
    playbackSource.addItem("Dry DI", dryItem);
    playbackSource.addItem("Processed", processedItem);
    auditionItem = take && preferred == take->dryFile() ? dryItem : processedItem;
    if (take && take->hasPracticeMix)
    {
        playbackSource.addItem("Practice mix", practiceMixItem);
        if (preferred == take->practiceMixFile())
            auditionItem = practiceMixItem;
    }
    for (std::size_t i = 0; i < reampVersions.size(); ++i)
    {
        const auto number = static_cast<int>(i);
        playbackSource.addItem("Reamped " + String(number + 1), firstReampItem + number);
        if (reampVersions[i] == preferred)
            auditionItem = firstReampItem + number;
    }
    playbackSource.addSeparator();
    playbackSource.addItem(String::fromUTF8("Locate reamp…"), locateItem);
    playbackSource.setSelectedId(auditionItem, juce::dontSendNotification);
    updateAuditionSource();
}

juce::File RecorderView::selectedAlternate() const
{
    if (auditionItem == practiceMixItem && take && take->hasPracticeMix)
        return take->practiceMixFile();
    const auto index = auditionItem - firstReampItem;
    if (index >= 0 && static_cast<std::size_t>(index) < reampVersions.size())
        return reampVersions[static_cast<std::size_t>(index)];
    return {};
}

juce::File RecorderView::auditionFile() const
{
    if (!take)
        return {};
    if (auditionItem == practiceMixItem || auditionItem >= firstReampItem)
        return selectedAlternate();
    return auditionItem == dryItem ? take->dryFile() : take->wetFile();
}

void RecorderView::updateAuditionSource()
{
    const auto alternate = selectedAlternate();
    if (alternate == juce::File {})
        alternateWave.clear();
    else
        alternateWave.setSource(new juce::FileInputSource(alternate, true));
    playbackSource.setTooltip(auditionFile().getFullPathName());
    repaint(dryLane);
    repaint(wetLane);
}

void RecorderView::showMessage(String message)
{
    status.setText(message, juce::dontSendNotification);
    status.setTooltip(message);
}

void RecorderView::timerCallback()
{
    const auto state = recorder.state();
    const auto active = Recorder::busy(state);
    const auto countingIn = state == Recorder::State::countingIn;
    const auto playing = player.isPlaying();
    const auto ready = recorder.ready();
    if (state != displayedState || ready != displayedReady)
    {
        displayedState = state;
        displayedReady = ready;
        switch (state)
        {
            case Recorder::State::opening: showMessage(String::fromUTF8("Opening take files…")); break;
            case Recorder::State::countingIn: break;
            case Recorder::State::recording:
                showMessage(savePracticeMix.getToggleState() ? "Recording guitar stems and practice mix"
                                                            : "Recording dry DI and processed guitar");
                break;
            case Recorder::State::paused: showMessage("Recording paused"); break;
            case Recorder::State::saved:
            case Recorder::State::failed: showMessage(recorder.notice()); break;
            case Recorder::State::idle:
            {
                const auto notice = recorder.notice();
                showMessage(notice.isNotEmpty() ? notice : ready ? "Ready to record" : "Select an audio input to record");
                break;
            }
            case Recorder::State::stopping:
                showMessage(String::fromUTF8(recorder.elapsedSeconds() > 0.0 ? "Saving take…" : "Canceling take…"));
                break;
            default: showMessage(String::fromUTF8("Saving take…")); break;
        }
    }
    if (countingIn)
    {
        const auto beats = recorder.countInBeatsRemaining();
        showMessage(String::fromUTF8("Count-in · ") + String(beats) + (beats == 1 ? " beat left" : " beats left"));
    }
    if (active && isShowing())
        recorder.copyWaveformTo(liveWaveform);
    if (!active)
    {
        const auto latest = recorder.latestTake();
        if (latest && latest->folder != latestSeen)
        {
            latestSeen = latest->folder;
            if (latestSeen.getParentDirectory() == destination)
            {
                recorder.copyWaveformTo(liveWaveform);
                previewTake = liveWaveform.frames == latest->frames && liveWaveform.rate == latest->sampleRate
                    ? latestSeen : juce::File {};
                pendingSelection = latestSeen;
                requestTakeScan();
            }
        }
    }

    const auto updatingBacking = practice.isChangingTrack();
    record.setEnabled(!active && ready && !(linkBacking.getToggleState() && updatingBacking));
    linkBacking.setEnabled(!active && practice.backingTrack().duration() > 0.0);
    savePracticeMix.setEnabled(!active);
    pause.setEnabled(state == Recorder::State::recording || state == Recorder::State::paused);
    pause.setButtonText(state == Recorder::State::paused ? "Resume" : "Pause");
    stop.setEnabled(playing || countingIn || state == Recorder::State::opening || state == Recorder::State::recording
                    || state == Recorder::State::paused);
    countIn.setEnabled(!active);
    folder.setEnabled(!active);
    refresh.setEnabled(!active && !scanning);
    takeChoice.setEnabled(!active && !savedTakes.empty());
    playbackSource.setEnabled(take.has_value() && !active && !playing);
    play.setEnabled(take.has_value() && !active && !playing && player.isPrepared());
    reveal.setEnabled(take.has_value() && !active);
    if (!active && pendingOutputNotice.isNotEmpty())
        showMessage(std::exchange(pendingOutputNotice, {}));
    reampButton.setEnabled(!writingOutput && take.has_value() && !active);
    exportButton.setEnabled(!writingOutput && ((take.has_value() && !active)
        || lastExport != juce::File {} || lastReamp != juce::File {}));
    auto seconds = take ? take->seconds() : 0.0;
    if (playing)
        seconds = player.position();
    else if (active)
        seconds = recorder.elapsedSeconds();
    else if (auditionItem >= firstReampItem)
        seconds += reampTailSeconds;
    elapsed.setText(transportTime(seconds), juce::dontSendNotification);
    if (isShowing())
    {
        repaint(dryLane);
        repaint(wetLane);
    }
}

void RecorderView::drawWaveform(Graphics& graphics, Rectangle<int> area, const String& caption,
                                juce::AudioThumbnail& thumbnail, double seconds, bool dry, bool showPlayhead)
{
    area = waveformArea(graphics, area, caption);

    if (seconds <= 0.0 || area.isEmpty() || thumbnail.getTotalLength() <= 0.0)
        return;
    const auto colour = waveformColour(colourChoice.getSelectedId());
    graphics.setColour(dry ? colour.interpolatedWith(secondary, 0.4f) : colour);
    const auto trackSeconds = std::min(seconds, thumbnail.getTotalLength());
    const auto trackWidth = juce::roundToInt(area.getWidth() * trackSeconds / seconds);
    thumbnail.drawChannels(graphics, area.withWidth(trackWidth), 0.0, trackSeconds, 1.0f);
    if (showPlayhead)
    {
        const auto position = std::clamp(player.position() / seconds, 0.0, 1.0);
        const auto x = static_cast<float>(area.getX() + position * area.getWidth());
        graphics.setColour(foreground);
        graphics.drawVerticalLine(static_cast<int>(x), static_cast<float>(area.getY()), static_cast<float>(area.getBottom()));
    }
}

void RecorderView::drawLiveWaveform(Graphics& graphics, Rectangle<int> area, bool dry)
{
    area = waveformArea(graphics, area, dry ? "Dry DI" : "Processed");
    if (area.isEmpty() || liveWaveform.bins.empty())
        return;

    constexpr int initialSeconds = 6;
    const auto totalFrames = std::max<std::int64_t>(initialSeconds * liveWaveform.rate, liveWaveform.frames);
    const auto framesPerPixel = static_cast<double>(totalFrames) / area.getWidth();
    const auto binsPerPixel = framesPerPixel / liveWaveform.framesPerBin;
    const auto span = std::min(area.getWidth(), static_cast<int>(std::ceil(static_cast<double>(liveWaveform.frames) / framesPerPixel)));
    const auto middle = static_cast<float>(area.getCentreY());
    const auto scale = 0.5f * static_cast<float>(area.getHeight() - 2);
    const auto colour = waveformColour(colourChoice.getSelectedId());
    graphics.setColour(dry ? colour.interpolatedWith(secondary, 0.4f) : colour);
    for (int x = 0; x < span; ++x)
    {
        const auto start = static_cast<std::size_t>(x * binsPerPixel);
        const auto end = std::min(liveWaveform.bins.size(), static_cast<std::size_t>(std::ceil((x + 1) * binsPerPixel)));
        RecordingWaveform::Peaks peaks;
        for (auto i = start; i < end; ++i)
            peaks.include(dry ? liveWaveform.bins[i].dry : liveWaveform.bins[i].processed);
        const auto top = middle - std::clamp(peaks.maximum, -1.0f, 1.0f) * scale;
        const auto bottom = middle - std::clamp(peaks.minimum, -1.0f, 1.0f) * scale;
        if (bottom > top)
            graphics.drawVerticalLine(area.getX() + x, top, bottom);
    }
    const auto playhead = std::min(area.getRight() - 1, area.getX() + span);
    graphics.setColour(colour.withAlpha(0.7f));
    graphics.drawVerticalLine(playhead, static_cast<float>(area.getY()), static_cast<float>(area.getBottom()));
}

void RecorderView::paint(Graphics& graphics)
{
    graphics.fillAll(background);
    drawPanel(graphics, panel);
    drawText(graphics, "Recorder", heading, 22.0f, foreground, juce::Justification::centredLeft, true);
    const auto active = Recorder::busy(recorder.state());
    const auto loadingPreviewTake = previewTake != juce::File {} && (pendingSelection == previewTake
        || (take && take->folder == previewTake && auditionItem <= processedItem
            && (!dryWave.isFullyLoaded() || !wetWave.isFullyLoaded())));
    if (active || loadingPreviewTake)
    {
        drawLiveWaveform(graphics, dryLane, true);
        drawLiveWaveform(graphics, wetLane, false);
        return;
    }
    const auto showTake = take.has_value();
    const auto reamped = auditionItem >= firstReampItem;
    const auto alternate = reamped || auditionItem == practiceMixItem;
    const auto seconds = showTake ? take->seconds() + (reamped ? reampTailSeconds : 0) : 0.0;
    const auto playing = player.isPlaying();
    drawWaveform(graphics, dryLane, "Dry DI", dryWave, seconds, true, playing && auditionItem == dryItem);
    drawWaveform(graphics, wetLane, alternate ? playbackSource.getText() : "Processed",
                 alternate ? alternateWave : wetWave, seconds, false, playing && auditionItem != dryItem);
}

void RecorderView::resized()
{
    auto body = getLocalBounds().reduced(14);
    panel = body.withSizeKeepingCentre(std::min(1050, body.getWidth()), body.getHeight());
    body = panel.reduced(16);
    heading = body.removeFromTop(38);
    elapsed.setBounds(heading.removeFromRight(114));
    heading.removeFromRight(12);
    auto colourControls = heading.removeFromRight(203).reduced(0, 4);
    colourLabel.setBounds(colourControls.removeFromLeft(99));
    colourChoice.setBounds(colourControls);
    path.setBounds(heading.withTrimmedLeft(104).withTrimmedRight(12));

    auto controls = body.removeFromTop(34);
    for (auto* button : { &record, &pause, &stop })
    {
        button->setBounds(controls.removeFromLeft(84));
        controls.removeFromLeft(6);
    }
    play.setBounds(controls.removeFromRight(70));
    controls.removeFromRight(6);
    playbackSource.setBounds(controls.removeFromRight(154));
    controls.removeFromRight(6);
    reampButton.setBounds(controls.removeFromRight(98));
    controls.removeFromLeft(8);
    countInLabel.setBounds(controls.removeFromLeft(59));
    countIn.setBounds(controls.removeFromLeft(96));
    auto takeStatus = body.removeFromTop(28);
    linkBacking.setBounds(takeStatus.removeFromRight(205));
    savePracticeMix.setBounds(takeStatus.removeFromRight(146));
    status.setBounds(takeStatus);

    body.removeFromBottom(8);
    backing.setBounds(body.removeFromTop(std::clamp((body.getHeight() - 42) * 3 / 5, 0, 335)));
    body.removeFromTop(8);
    auto browser = body.removeFromTop(34);
    takeLabel.setBounds(browser.removeFromLeft(84));
    reveal.setBounds(browser.removeFromRight(126));
    browser.removeFromRight(6);
    exportButton.setBounds(browser.removeFromRight(88));
    browser.removeFromRight(6);
    folder.setBounds(browser.removeFromRight(112));
    browser.removeFromRight(6);
    refresh.setBounds(browser.removeFromRight(78));
    browser.removeFromRight(6);
    takeChoice.setBounds(browser);
    body.removeFromTop(8);
    dryLane = body.removeFromTop((body.getHeight() - 8) / 2);
    body.removeFromTop(8);
    wetLane = body;
}
} // namespace cyfrin::ui
