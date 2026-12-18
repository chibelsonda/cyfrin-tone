#include "ui/components/practice/PracticeView.h"

#include "apps/plugin/Processor.h"
#include "features/practice/PracticeSession.h"
#include "features/practice/PracticeSessionFile.h"
#include "features/recorder/Recorder.h"
#include "ui/components/tuner/TunerView.h"
#include "ui/controls/TransportTime.h"
#include "ui/theme/StudioTheme.h"
#include "ui/theme/WaveformColours.h"

#include <algorithm>
#include <array>

namespace cyfrin::ui
{
namespace
{
constexpr std::array speeds { AudioFilePlayer::minimumSpeed, 0.6f, 0.7f, 0.75f, 0.8f, 0.9f, 1.0f, 1.1f, 1.25f,
                              AudioFilePlayer::maximumSpeed };
constexpr int embeddedMargin = 6, embeddedRowHeight = 30, embeddedNoticeHeight = 19, embeddedWaveHeight = 58;
}

void PracticeView::Playhead::paint(juce::Graphics& graphics)
{
    if (owner.layout == Layout::workspace)
        juce::Slider::paint(graphics);
    else if (hasKeyboardFocus(false))
        drawOutline(graphics, getLocalBounds().toFloat(), controlRadius, accent);
}

void PracticeView::Playhead::mouseDown(const juce::MouseEvent& event)
{
    definingLoop = owner.layout == Layout::embedded && event.mods.isShiftDown() && event.mods.isLeftButtonDown();
    if (definingLoop)
        owner.mouseDown(event.getEventRelativeTo(&owner));
    else
        juce::Slider::mouseDown(event);
}

/// Continue the gesture selected at pointer-down even if Shift changes during the drag.
void PracticeView::Playhead::mouseDrag(const juce::MouseEvent& event)
{
    if (definingLoop)
        owner.mouseDrag(event.getEventRelativeTo(&owner));
    else
        juce::Slider::mouseDrag(event);
}

/// Commit the seek or A/B range on release through the same backing transport.
void PracticeView::Playhead::mouseUp(const juce::MouseEvent& event)
{
    if (definingLoop)
        owner.mouseUp(event.getEventRelativeTo(&owner));
    else
        juce::Slider::mouseUp(event);
    definingLoop = false;
}

PracticeView::PracticeView(Processor& owner, const juce::Value& colour, Layout viewLayout)
    : processor(owner), practice(*owner.standalonePractice()), recorder(*owner.standaloneRecorder()),
      colourSelection(colour), layout(viewLayout), position(*this)
{
    setOpaque(layout == Layout::workspace);
    setTitle(layout == Layout::workspace ? "Practice" : "Backing track");
    formats.registerBasicFormats();
    for (auto* child : std::array<juce::Component*, 16> { &open, &play, &stop, &setA, &setB, &loop, &clearLoop, &loopTimes,
                                                        &position, &backingLevel, &guitarLevel, &trackName,
                                                        &time, &message, &backingLabel, &guitarLabel })
        addAndMakeVisible(*child);
    guitarLabel.setVisible(layout == Layout::workspace);
    guitarLevel.setVisible(layout == Layout::workspace);
    if (layout == Layout::workspace)
    {
        addAndMakeVisible(sessionMenu);
        addAndMakeVisible(playbackMenu);
        addChildComponent(locateBacking);
        sessionMenu.setTooltip("Open or save a Practice session");
        sessionMenu.onClick = [this] { showSessionMenu(); };
        playbackMenu.setTooltip("Backing track speed, pitch and transposition");
        playbackMenu.onClick = [this] { showPlaybackMenu(); };
        locateBacking.setTooltip("Choose the new location of the session's backing audio");
        locateBacking.onClick = [this] { chooseTrack(true); };
        metronome = std::make_unique<MetronomeControls>(processor);
        addAndMakeVisible(*metronome);
        tuner = std::make_unique<TunerView>(practice.tuner());
        addChildComponent(*tuner);
        tunerButton.setClickingTogglesState(true);
        tunerButton.setTitle("Show chromatic tuner");
        tunerButton.setTooltip("Show or hide the chromatic tuner");
        tunerButton.setColour(juce::TextButton::buttonOnColourId, amberDark);
        tunerButton.setColour(juce::TextButton::textColourOnId, accent);
        tunerButton.onClick = [this]
        {
            tuner->setVisible(tunerButton.getToggleState());
            resized();
            refreshTuner();
            repaint();
        };
        addAndMakeVisible(tunerButton);
    }
    else
    {
        open.setButtonText("Import backing track");
        playbackMenu.setButtonText("Playback options");
        playbackMenu.onClick = [this] { showPlaybackMenu(); };
        addChildComponent(playbackMenu);
        addChildComponent(waveformToggle);
        addChildComponent(playWithRecord);
        playWithRecord.setTooltip("Start the backing track at its cue when recording begins");
        playWithRecord.onClick = [this] { if (onPlayWithRecordChanged) onPlayWithRecordChanged(); };
        waveformToggle.onClick = [this]
        {
            waveformExpanded = !waveformExpanded;
            if (onEmbeddedHeightChanged)
                onEmbeddedHeightChanged();
            repaint();
        };
        position.setWantsKeyboardFocus(true);
        position.setScrollWheelEnabled(false);
    }

    open.setTitle("Import a backing track");
    open.setColour(juce::TextButton::buttonColourId, amberDark);
    open.onClick = [this] { chooseTrack(); };
    play.setTitle("Play or pause backing track");
    play.onClick = [this]
    {
        if (!transportReady())
            return;
        auto& track = practice.backingTrack();
        if (track.isPlaying())
            track.pause();
        else
            track.play();
    };
    stop.setTitle("Stop backing track");
    stop.setTooltip("Stop backing playback and return to the cue start");
    stop.setIcon(IconButton::Icon::stop);
    stop.onClick = [this] { if (transportReady()) practice.backingTrack().stop(); };
    setA.setTitle("Set loop start");
    setA.setTooltip("Mark A at the playhead");
    setB.setTitle("Set loop end");
    setB.setTooltip("Mark B at the playhead and enable the loop");
    loop.setTitle("Toggle A/B loop");
    clearLoop.setTitle("Clear A/B points");
    setA.onClick = [this]
    {
        if (!transportReady())
            return;
        auto selection = practice.importStatus().loop;
        selection.a = practice.backingTrack().position();
        practice.setLoopSelection(selection);
    };
    setB.onClick = [this]
    {
        if (!transportReady())
            return;
        auto selection = practice.importStatus().loop;
        selection.b = practice.backingTrack().position();
        selection.enabled = true;
        practice.setLoopSelection(selection);
    };
    loop.onClick = [this] { toggleBackingLoop(); };
    clearLoop.onClick = [this] { if (transportReady()) practice.setLoopSelection({}); };
    loopTimes.setFont(font(12.0f));
    loopTimes.setColour(juce::Label::textColourId, secondary);

    position.setTitle("Backing track playhead");
    position.setTooltip(layout == Layout::embedded ? "Click, drag, or use the arrow keys to seek. Shift-drag to set an A/B loop."
                                                   : "Drag or use the arrow keys to seek");
    position.setSliderStyle(juce::Slider::LinearHorizontal);
    position.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
    position.setRange(0.0, 1.0, 0.001);
    position.onDragStart = [this] { seeking = true; };
    position.onDragEnd = [this]
    {
        if (transportReady())
            practice.backingTrack().seek(position.getValue());
        seeking = false;
    };
    position.onValueChange = [this]
    {
        if (!seeking && transportReady())
            practice.backingTrack().seek(position.getValue());
        if (layout == Layout::embedded)
            repaint(waveArea);
    };

    const auto initLevel = [](juce::Slider& slider, juce::Label& label, const char* name, float level)
    {
        slider.setTitle(name);
        slider.setSliderStyle(juce::Slider::LinearHorizontal);
        slider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 70, 25);
        slider.setRange(PracticeSession::minimumMonitorLevel, PracticeSession::maximumMonitorLevel, 0.1);
        slider.setValue(level, juce::dontSendNotification);
        slider.setTextValueSuffix(" dB");
        label.setText(name, juce::dontSendNotification);
        label.setColour(juce::Label::textColourId, secondary);
        label.setFont(font(13.0f));
    };
    initLevel(backingLevel, backingLabel, "Backing track", practice.backingLevel());
    backingLevel.setTitle("Backing track level");
    backingLevel.setTooltip("Adjust backing playback level in dB");
    initLevel(guitarLevel, guitarLabel, "Guitar", practice.guitarLevel());
    for (auto* slider : std::array<juce::Slider*, 3> { &position, &backingLevel, &guitarLevel })
    {
        slider->setColour(juce::Slider::thumbColourId, accent);
        slider->setColour(juce::Slider::trackColourId, copperEdge);
        slider->setColour(juce::Slider::backgroundColourId, inactive);
    }
    guitarLevel.setTooltip("Live guitar level while a backing track plays");
    backingLevel.onValueChange = [this] { practice.setBackingLevel(static_cast<float>(backingLevel.getValue())); };
    guitarLevel.onValueChange = [this] { practice.setGuitarLevel(static_cast<float>(guitarLevel.getValue())); };
    trackName.setFont(font(15.0f, true));
    trackName.setColour(juce::Label::textColourId, foreground);
    time.setFont(font(14.0f));
    time.setColour(juce::Label::textColourId, accent);
    time.setJustificationType(juce::Justification::centredRight);
    message.setFont(font(12.0f));
    message.setColour(juce::Label::textColourId, secondary);
    message.setVisible(false);

    timerCallback();
    startTimerHz(18);
}

PracticeView::~PracticeView() = default;

void PracticeView::visibilityChanged()
{
    refreshTuner();
}

int PracticeView::embeddedHeight() const noexcept
{
    return 2 * embeddedMargin + embeddedRowHeight + (message.isVisible() ? embeddedNoticeHeight : 0)
        + (displayedFile != juce::File {} && waveformExpanded ? embeddedWaveHeight : 0);
}

void PracticeView::setPlayWithRecord(bool enabled)
{
    playWithRecord.setToggleState(enabled, juce::dontSendNotification);
}

void PracticeView::setRecorderControlsEnabled(bool canLink, bool canAddToArrangement)
{
    playWithRecord.setEnabled(canLink);
    canAddBacking = canAddToArrangement;
}

void PracticeView::refreshTuner()
{
    if (tuner)
        tuner->refresh();
}

void PracticeView::chooseTrack(bool relink)
{
    if (chooserOpen || !transportReady() || (layout == Layout::embedded && Recorder::busy(recorder.state())))
        return;
    auto location = displayedFile.getParentDirectory();
    if (relink)
    {
        const auto missing = practice.importStatus().missingBacking;
        if (!missing)
            return;
        location = missing->trackFile.getParentDirectory();
        if (!location.isDirectory())
            location = missing->sessionFile.getParentDirectory();
    }
    chooserOpen = true;
    chooser = std::make_unique<juce::FileChooser>(relink ? "Locate practice backing track" : "Import backing track", location,
                                                  formats.getWildcardForAllFormats());
    chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
        [safe = juce::Component::SafePointer<PracticeView>(this), relink](const juce::FileChooser& selection)
        {
            if (auto* self = safe.getComponent())
            {
                self->chooserOpen = false;
                if (self->layout == Layout::embedded && Recorder::busy(self->recorder.state()))
                    return;
                if (const auto chosen = selection.getResult(); self->transportReady() && chosen != juce::File {})
                {
                    if (relink)
                        self->practice.relinkBackingTrack(chosen);
                    else
                        self->practice.importBackingTrack(chosen);
                }
            }
        });
}

void PracticeView::showSessionMenu()
{
    const auto current = practice.importStatus();
    const auto safe = juce::Component::SafePointer(this);
    juce::PopupMenu menu;
    menu.addItem("Open session...", [safe] { if (safe) safe->chooseSession(false); });
    menu.addItem("Save session...", current.file != juce::File {}, false,
                 [safe] { if (safe) safe->chooseSession(true); });
    if (current.missingBacking)
        menu.addItem("Locate backing track...", [safe] { if (safe) safe->chooseTrack(true); });
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(sessionMenu).withDeletionCheck(*this));
}

void PracticeView::showPlaybackMenu()
{
    const auto current = practice.backingTrack().playbackSettings();
    const auto safe = juce::Component::SafePointer(this);
    const auto change = [safe](auto update)
    {
        if (safe && safe->transportReady())
        {
            auto settings = safe->practice.backingTrack().playbackSettings();
            update(settings);
            safe->practice.setPlaybackSettings(settings);
        }
    };
    juce::PopupMenu tempo, pitch, menu;
    if (layout == Layout::embedded)
    {
        menu.addItem("Replace track...", open.isEnabled(), false, [safe] { if (safe) safe->chooseTrack(); });
        menu.addItem("Add backing to Arrangement", canAddBacking, false, [safe]
        {
            if (safe && safe->canAddBacking && safe->onAddToArrangement)
                safe->onAddToArrangement();
        });
        menu.addSeparator();
        juce::PopupMenu points;
        points.addSectionHeader(loopTimes.getText());
        points.addItem("Set A at playhead", setA.isEnabled(), false, [safe] { if (safe) safe->setA.onClick(); });
        points.addItem("Set B at playhead", setB.isEnabled(), false, [safe] { if (safe) safe->setB.onClick(); });
        points.addItem("Loop playback", loop.isEnabled(), loop.getToggleState(), [safe] { if (safe) safe->toggleBackingLoop(); });
        points.addItem("Clear A/B points", clearLoop.isEnabled(), false, [safe] { if (safe) safe->clearLoop.onClick(); });
        menu.addSubMenu("A/B loop", points);
    }
    for (const auto value : speeds)
        tempo.addItem(String(juce::roundToInt(value * 100.0f)) + "%", true, current.speed == value,
                      [change, value] { change([value](auto& settings) { settings.speed = value; }); });
    for (auto value = AudioFilePlayer::minimumTranspose; value <= AudioFilePlayer::maximumTranspose; ++value)
        pitch.addItem((value > 0 ? "+" : "") + String(value) + " st", true, current.semitones == value,
                      [change, value] { change([value](auto& settings) { settings.semitones = static_cast<std::int16_t>(value); }); });
    if (layout == Layout::workspace)
    {
        const auto configure = [safe](int rest, int passes)
        {
            if (safe && safe->transportReady() && safe->practice.backingTrack().setRehearsal(rest, passes))
            {
                safe->restSeconds = rest;
                safe->stepEvery = passes;
            }
        };
        juce::PopupMenu rests, steps;
        for (int seconds : { 0, 1, 2, 4, 8 })
            rests.addItem(seconds ? String(seconds) + " seconds" : String("Off"), true, seconds == restSeconds,
                          [configure, seconds, passes = stepEvery] { configure(seconds, passes); });
        for (int passes : { 0, 1, 2, 4, 8 })
            steps.addItem(passes ? "Every " + String(passes) + (passes == 1 ? " pass" : " passes") : String("Off"),
                          true, passes == stepEvery, [configure, passes, rest = restSeconds] { configure(rest, passes); });
        const auto ready = practice.importStatus().loop.enabled && !practice.backingTrack().isPlaying();
        menu.addSubMenu("Rest after A/B loop", rests, ready);
        menu.addSubMenu("Raise speed 5% up to 100%", steps, ready);
    }
    menu.addSubMenu("Speed", tempo);
    menu.addSubMenu("Transpose", pitch);
    menu.addItem("Keep pitch", true, current.keepPitch,
                 [change] { change([](auto& settings) { settings.keepPitch = !settings.keepPitch; }); });
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(playbackMenu).withDeletionCheck(*this));
}

void PracticeView::chooseSession(bool forSave)
{
    if (chooserOpen || !transportReady())
        return;
    const auto current = practice.importStatus();
    if (forSave && current.file == juce::File {})
        return;

    auto location = current.file != juce::File {} ? current.file.getParentDirectory()
        : juce::File::getSpecialLocation(juce::File::userDocumentsDirectory);
    if (current.sessionFile != juce::File {})
        location = forSave ? current.sessionFile : current.sessionFile.getParentDirectory();
    else if (forSave)
        location = location.getChildFile(current.file.getFileNameWithoutExtension() + practiceSessionExtension);

    chooserOpen = true;
    chooser = std::make_unique<juce::FileChooser>(forSave ? "Save practice session" : "Open practice session",
        location, String("*") + practiceSessionExtension, true, false, this);
    const auto mode = forSave ? juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting
                              : juce::FileBrowserComponent::openMode;
    chooser->launchAsync(mode | juce::FileBrowserComponent::canSelectFiles,
        [safe = juce::Component::SafePointer<PracticeView>(this), forSave](const juce::FileChooser& selection)
        {
            auto* self = safe.getComponent();
            if (self == nullptr)
                return;
            self->chooserOpen = false;
            const auto chosen = selection.getResult();
            if (chosen == juce::File {} || !self->transportReady())
                return;
            if (!forSave)
            {
                self->practice.openSession(chosen);
                return;
            }
            const auto file = chosen.hasFileExtension(practiceSessionExtension) ? chosen : chosen.withFileExtension(practiceSessionExtension);
            if (file != chosen && file.exists())
            {
                juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon, "Practice session already exists",
                    "Select " + file.getFileName() + " to confirm replacing it.", {}, self);
                return;
            }
            self->practice.saveSession(file);
        });
}

bool PracticeView::isInterestedInFileDrag(const juce::StringArray& files)
{
    return files.size() == 1 && transportReady() && !chooserOpen
        && (layout != Layout::embedded || !Recorder::busy(recorder.state()))
        && formats.findFormatForFileExtension(juce::File(files[0]).getFileExtension()) != nullptr;
}

void PracticeView::filesDropped(const juce::StringArray& files, int, int)
{
    if (isInterestedInFileDrag(files))
        practice.importBackingTrack(juce::File(files[0]));
}

void PracticeView::toggleBackingLoop()
{
    if (!transportReady() || chooserOpen)
        return;
    auto selection = practice.importStatus().loop;
    if (!selection.a || !selection.b)
        return;
    selection.enabled = !selection.enabled;
    practice.setLoopSelection(selection);
}

bool PracticeView::transportLocked() const noexcept
{
    return recorder.isRecordingWithBacking();
}

bool PracticeView::transportReady() const noexcept
{
    return !transportLocked() && !practice.isChangingTrack();
}

void PracticeView::timerCallback()
{
    // Arrangement owns its own thumbnails. Defer Practice waveform work until its embedded player is visible.
    if (layout == Layout::embedded && !isShowing())
        return;

    const auto oldHeight = embeddedHeight();
    const auto hadTrack = displayedFile != juce::File {};
    refreshTuner();
    if (metronome && isShowing())
        metronome->refresh();
    auto& track = practice.backingTrack();
    const auto openingSession = practice.isOpeningSession();
    const auto loading = practice.isImporting() || openingSession;
    const auto imported = practice.importStatus();
    if (layout == Layout::workspace && !loading && !practice.isUpdatingLoop())
    {
        if (!imported.loop.enabled || displayedRevision != imported.revision || transportLocked())
            restSeconds = stepEvery = 0;
        if (track.wantsFasterLoop() && track.isPlaying() && transportReady())
        {
            auto faster = track.playbackSettings();
            faster.speed = std::min(1.0f, faster.speed + 0.05f);
            practice.setPlaybackSettings(faster);
        }
    }
    auto notice = imported.error.isNotEmpty() ? imported.error : imported.notice;
    if (openingSession)
        notice = String::fromUTF8("Opening practice session…");
    else if (practice.isSavingSession())
        notice = String::fromUTF8("Saving practice session…");
    else if (loading)
        notice = String::fromUTF8("Opening backing track…");
    if (!loading && displayedRevision != imported.revision)
    {
        displayedRevision = imported.revision;
        displayedFile = imported.file;
        if (displayedFile == juce::File {})
            waveform.clear();
        else
            waveform.setSource(new juce::FileInputSource(displayedFile));
        trackName.setText(displayedFile.getFileName(), juce::dontSendNotification);
        trackName.setTooltip(displayedFile.getFullPathName());
    }
    const auto duration = track.duration();
    const auto loaded = displayedFile != juce::File();
    if (!loaded)
        trackName.setText("No backing track selected", juce::dontSendNotification);

    const auto playing = track.isPlaying();
    const auto linked = transportLocked();
    const auto playingWithTake = linked && recorder.state() == Recorder::State::recording
        && track.isPlaying(AudioFilePlayer::Playback::recording);
    const auto controlsReady = transportReady();
    const auto editable = loaded && controlsReady;
    open.setEnabled(controlsReady && !chooserOpen && (layout != Layout::embedded || !Recorder::busy(recorder.state())));
    sessionMenu.setEnabled(controlsReady && !chooserOpen);
    playbackMenu.setEnabled(controlsReady);
    const auto showLocate = layout == Layout::workspace && imported.missingBacking.has_value();
    if (locateBacking.isVisible() != showLocate)
    {
        locateBacking.setVisible(showLocate);
        resized();
    }
    locateBacking.setEnabled(showLocate && controlsReady && !chooserOpen);
    backingLevel.setEnabled(!openingSession);
    guitarLevel.setEnabled(!openingSession);
    if (!openingSession)
    {
        backingLevel.setValue(practice.backingLevel(), juce::dontSendNotification);
        guitarLevel.setValue(practice.guitarLevel(), juce::dontSendNotification);
    }
    play.setEnabled(editable && track.isPrepared());
    play.setButtonText(playingWithTake ? "Playing" : playing ? "Pause" : "Play");
    const auto playLabel = playingWithTake ? "Backing track playing with Record"
                          : playing ? "Pause backing track" : "Play backing track";
    play.setTitle(playLabel);
    play.setTooltip(playLabel);
    play.setIcon(playing ? IconButton::Icon::pause : IconButton::Icon::play);
    const auto start = imported.loop.enabled && imported.loop.a ? *imported.loop.a : 0.0;
    stop.setEnabled(editable && (playing || track.position() > start));
    const auto settings = track.playbackSettings();
    playbackMenu.setTooltip("Speed " + String(juce::roundToInt(settings.speed * 100.0f)) + "% | Transpose "
                            + String(settings.semitones) + " st | Keep pitch " + (settings.keepPitch ? "on" : "off")
                            + (layout == Layout::embedded && imported.loop.enabled ? " | A/B loop on" : ""));
    if (layout == Layout::embedded)
        playbackMenu.setToggleState(imported.loop.enabled || settings.speed != 1.0f || settings.semitones != 0,
                                    juce::dontSendNotification);
    position.setEnabled(editable);
    setA.setEnabled(editable);
    setB.setEnabled(editable && imported.loop.a.has_value());
    loop.setEnabled(editable && imported.loop.a.has_value() && imported.loop.b.has_value());
    loop.setToggleState(imported.loop.enabled, juce::dontSendNotification);
    clearLoop.setEnabled(editable && imported.loop.a.has_value());
    const auto marker = [](std::optional<double> point) { return point ? transportTime(*point, true) : String::fromUTF8("—"); };
    loopTimes.setText("A  " + marker(imported.loop.a) + "    B  " + marker(imported.loop.b), juce::dontSendNotification);
    if (!seeking && duration > 0.0)
    {
        if (position.getMaximum() != duration)
            position.setRange(0.0, duration, 0.0);
        position.setValue(track.position(), juce::dontSendNotification);
    }
    if (practice.isUpdatingLoop())
        notice = String::fromUTF8("Updating loop…");
    else if (practice.isUpdatingPlayback())
        notice = String::fromUTF8("Updating backing playback…");
    else if (linked)
    {
        switch (recorder.state())
        {
            case Recorder::State::countingIn: notice = "Starts after count-in"; break;
            case Recorder::State::paused: notice = "Backing paused"; break;
            case Recorder::State::recording: notice = playingWithTake ? "Playing with Record" : "Backing finished"; break;
            default: notice = "Backing follows Recorder"; break;
        }
    }
    else if (notice.isEmpty() && loaded && !track.isPrepared())
        notice = "Select an audio device to play the backing track.";
    if (playing && track.resting() && notice.isEmpty())
        notice = "Loop rest";
    if (playing || playingWithTake)
    {
        using Channel = PracticeSession::MixerChannel;
        if (processor.monitorMuted())
            notice = "Monitor is muted";
        else if (practice.isMixerEnabled() && practice.mixerSettings(Channel::master).mute)
            notice = "Master is muted in Mixer";
        else if ((practice.isMixerEnabled() && practice.mixerSettings(Channel::backing).mute)
                 || practice.backingLevel() <= PracticeSession::minimumMonitorLevel)
            notice = "Backing channel is muted";
    }
    message.setText(notice, juce::dontSendNotification);
    message.setTooltip(notice);
    const auto messageChanged = message.isVisible() != notice.isNotEmpty();
    message.setVisible(notice.isNotEmpty());
    if (layout == Layout::embedded)
    {
        const auto heightChanged = embeddedHeight() != oldHeight;
        if (heightChanged && onEmbeddedHeightChanged)
            onEmbeddedHeightChanged();
        else if (heightChanged || loaded != hadTrack)
            resized();
    }
    else if (messageChanged)
        resized();
    time.setText(transportTime(seeking ? position.getValue() : track.position()) + " / " + transportTime(duration),
                 juce::dontSendNotification);
    if (isShowing())
        repaint(waveArea);
}

/// Draw the backing waveform in a flat lane with controls above and level controls below.
void PracticeView::paint(Graphics& graphics)
{
    drawPanel(graphics, getLocalBounds());
    const auto compact = layout == Layout::embedded;
    drawChrome(graphics, compact ? getLocalBounds().withHeight(waveArea.isEmpty() ? getHeight() : waveArea.getY())
                                 : getLocalBounds().withHeight(workspaceHeaderBottom), compact);
    if (!compact)
        drawText(graphics, "Practice", heading, 22.0f, foreground, juce::Justification::centredLeft, true);
    if (waveArea.isEmpty())
        return;

    graphics.setColour(recessed);
    graphics.fillRect(waveArea);
    drawDivider(graphics, 0.0f, static_cast<float>(getWidth()), static_cast<float>(waveArea.getY()));
    const auto plot = waveformBounds();
    auto& track = practice.backingTrack();
    const auto length = track.duration();
    if (!compact && length <= 0.0)
    {
        drawText(graphics, "Drop an audio file here or choose Import track", plot, 14.0f, secondary,
                 juce::Justification::centred);
        return;
    }
    graphics.setColour(inactive);
    graphics.drawHorizontalLine(plot.getCentreY(), static_cast<float>(plot.getX()), static_cast<float>(plot.getRight()));
    if (length > 0.0 && !plot.isEmpty())
    {
        auto selection = practice.importStatus().loop;
        if (selectionStart && selectionEnd)
        {
            selection.a = std::min(*selectionStart, *selectionEnd);
            selection.b = std::max(*selectionStart, *selectionEnd);
        }
        const auto xAt = [&](double seconds)
        {
            const auto fraction = std::clamp(seconds / length, 0.0, 1.0);
            return plot.getX() + juce::roundToInt(fraction * (plot.getWidth() - 1));
        };
        if (selection.a && selection.b)
        {
            const auto a = xAt(*selection.a);
            const auto b = xAt(*selection.b);
            graphics.setColour(accent.withAlpha(selection.enabled ? 0.16f : 0.08f));
            graphics.fillRect(a, plot.getY(), b - a, plot.getHeight());
        }
        graphics.setColour(waveformColour(static_cast<int>(colourSelection.getValue())));
        if (waveform.getTotalLength() > 0.0)
            waveform.drawChannels(graphics, plot, 0.0, length, 1.0f);
        const auto drawMarker = [&](std::optional<double> point, const char* label)
        {
            if (!point)
                return;
            const auto x = xAt(*point);
            graphics.setColour(accent.withAlpha(0.75f));
            graphics.drawVerticalLine(x, static_cast<float>(plot.getY()), static_cast<float>(plot.getBottom()));
            drawText(graphics, label, { std::min(x + 4, plot.getRight() - 14), plot.getY(), 14, 18 }, 12, foreground);
        };
        drawMarker(selection.a, "A");
        drawMarker(selection.b, "B");
        const auto x = xAt(seeking ? position.getValue() : track.position());
        graphics.setColour(foreground);
        graphics.drawVerticalLine(x, static_cast<float>(plot.getY()), static_cast<float>(plot.getBottom()));
    }
}

juce::Rectangle<int> PracticeView::waveformBounds() const noexcept
{
    if (layout != Layout::embedded || waveArea.isEmpty())
        return waveArea.reduced(10, 12);
    // Use the slider's own endpoints so clicks, seeks, and A/B marks share the same horizontal scale.
    const auto first = position.getX() + juce::roundToInt(position.getPositionOfValue(position.getMinimum()));
    const auto last = position.getX() + juce::roundToInt(position.getPositionOfValue(position.getMaximum()));
    return { first, waveArea.getY() + 4, std::max(0, last - first + 1), std::max(0, waveArea.getHeight() - 8) };
}

double PracticeView::timeAt(int x) const noexcept
{
    const auto plot = waveformBounds();
    const auto fraction = static_cast<double>(x - plot.getX()) / std::max(1, plot.getWidth() - 1);
    return std::clamp(fraction, 0.0, 1.0) * practice.backingTrack().duration();
}

void PracticeView::mouseDown(const juce::MouseEvent& event)
{
    if (position.isEnabled() && transportReady() && event.mods.isLeftButtonDown() && waveArea.contains(event.getPosition()))
        selectionStart = timeAt(event.x);
}

void PracticeView::mouseDrag(const juce::MouseEvent& event)
{
    if (selectionStart && event.mouseWasDraggedSinceMouseDown())
    {
        selectionEnd = timeAt(event.x);
        repaint(waveArea);
    }
}

void PracticeView::mouseUp(const juce::MouseEvent& event)
{
    if (selectionStart && position.isEnabled() && transportReady())
    {
        const auto end = timeAt(event.x);
        if (selectionEnd)
            practice.setLoopSelection({ std::min(*selectionStart, end), std::max(*selectionStart, end), true });
        else
            practice.backingTrack().seek(end);
    }
    selectionStart.reset();
    selectionEnd.reset();
    repaint(waveArea);
}

void PracticeView::layoutWorkspace()
{
    auto body = getLocalBounds().reduced(12, 0).withTrimmedTop(5);
    auto row = body.removeFromTop(compactButtonHeight + 4).reduced(0, 2);
    sessionMenu.setBounds(row.removeFromRight(75));
    row.removeFromRight(4);
    tunerButton.setBounds(row.removeFromRight(34));
    row.removeFromRight(8);
    metronome->setBounds(row.removeFromRight(MetronomeControls::preferredWidth));
    heading = row.removeFromLeft(83);
    open.setBounds(row.removeFromLeft(102));
    row.removeFromLeft(4);
    play.setBounds(row.removeFromLeft(34));
    row.removeFromLeft(4);
    stop.setBounds(row.removeFromLeft(34));

    auto track = body.removeFromTop(compactButtonHeight + 4).reduced(0, 2);
    time.setBounds(track.removeFromRight(135));
    track.removeFromRight(6);
    playbackMenu.setBounds(track.removeFromRight(79));
    track.removeFromRight(8);
    loopTimes.setBounds(track.removeFromRight(144));
    for (auto* button : { &clearLoop, &loop, &setB, &setA })
    {
        button->setBounds(track.removeFromRight(54));
        track.removeFromRight(4);
    }
    trackName.setBounds(track);
    if (message.isVisible() || locateBacking.isVisible())
    {
        auto feedback = body.removeFromTop(28);
        if (locateBacking.isVisible())
        {
            locateBacking.setBounds(feedback.removeFromRight(148).reduced(0, 1));
            feedback.removeFromRight(8);
        }
        message.setBounds(feedback);
    }
    workspaceHeaderBottom = body.getY();
    if (tuner->isVisible())
    {
        tuner->setBounds(body.removeFromTop(80));
        body.removeFromTop(6);
    }

    auto levels = body.removeFromBottom(compactButtonHeight + 4).reduced(0, 2);
    const auto groupWidth = std::min(310, (levels.getWidth() - 14) / 2);
    auto backing = levels.removeFromLeft(groupWidth);
    backingLabel.setBounds(backing.removeFromLeft(83));
    backingLevel.setBounds(backing);
    levels.removeFromLeft(14);
    auto guitar = levels.removeFromLeft(groupWidth);
    guitarLabel.setBounds(guitar.removeFromLeft(49));
    guitarLevel.setBounds(guitar);
    position.setBounds(body.removeFromBottom(22));
    waveArea = body.withX(0).withWidth(getWidth());
}

/// Keep the embedded Recorder player compact while giving standalone Practice its own toolbars.
void PracticeView::resized()
{
    if (layout == Layout::workspace)
    {
        layoutWorkspace();
        return;
    }
    const auto loaded = displayedFile != juce::File {};
    for (auto* control : std::array<juce::Component*, 8> { &play, &stop, &trackName, &time, &backingLevel,
             &waveformToggle, &playWithRecord, &playbackMenu })
        control->setVisible(loaded);
    for (auto* control : std::array<juce::Component*, 6> { &setA, &setB, &loop, &clearLoop, &loopTimes, &backingLabel })
        control->setVisible(false);
    open.setVisible(!loaded);
    position.setVisible(loaded && waveformExpanded);
    waveformToggle.setIcon(waveformExpanded ? IconButton::Icon::chevronUp : IconButton::Icon::chevronDown);
    waveformToggle.setButtonText(waveformExpanded ? "Hide backing waveform" : "Show backing waveform");
    waveformToggle.setTooltip(waveformToggle.getButtonText());

    auto body = getLocalBounds().reduced(12, embeddedMargin);
    auto row = body.removeFromTop(embeddedRowHeight).reduced(0, 1);
    if (message.isVisible())
        message.setBounds(body.removeFromTop(embeddedNoticeHeight));
    waveArea = {};

    if (!loaded)
    {
        open.setBounds(row.removeFromLeft(155));
        return;
    }

    play.setBounds(row.removeFromLeft(33));
    row.removeFromLeft(4);
    stop.setBounds(row.removeFromLeft(33));
    row.removeFromLeft(6);
    playWithRecord.setBounds(row.removeFromLeft(137));
    row.removeFromLeft(8);
    waveformToggle.setBounds(row.removeFromRight(32));
    row.removeFromRight(4);
    playbackMenu.setBounds(row.removeFromRight(108));
    row.removeFromRight(6);
    backingLevel.setBounds(row.removeFromRight(127));
    row.removeFromRight(8);
    time.setBounds(row.removeFromRight(126));
    trackName.setBounds(row);
    if (waveformExpanded)
    {
        waveArea = body.withTrimmedTop(4).withX(0).withWidth(getWidth());
        position.setBounds(waveArea.reduced(7, 3));
    }
}

} // namespace cyfrin::ui
