#include "ui/controls/MidiSwitchMenu.h"
#include "ui/components/recorder/RecorderView.h"
#include "ui/components/recorder/RecordingProjectView.h"
#include "ui/components/recorder/TimelineZoom.h"

#include "apps/plugin/Processor.h"
#include "features/practice/PracticeSession.h"
#include "features/recorder/TakeLibrary.h"
#include "features/recorder/TakeReamp.h"
#include "features/recorder/PortableRigAssets.h"
#include "infrastructure/devices/AudioFilePlayer.h"
#include "ui/controls/TransportTime.h"
#include "ui/theme/StudioTheme.h"
#include "ui/theme/WaveformColours.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <exception>
#include <locale>
#include <sstream>
#include <utility>

namespace cyfrin::ui
{
namespace
{
using MidiTarget = MidiSwitches::Target;
constexpr auto takeWaveformHeightKey = "takeWaveformHeight";
constexpr auto showAllTakeTracksKey = "showAllTakeTracks";
constexpr auto mirrorCameraKey = "mirrorCamera";
constexpr std::array recorderMidiActions {
    std::pair { MidiTarget::recorderRecord, "Record" },
    std::pair { MidiTarget::recorderPlay, "Play" },
    std::pair { MidiTarget::recorderPause, "Pause / resume" },
    std::pair { MidiTarget::recorderStop, "Stop" },
    std::pair { MidiTarget::recorderLoop, "Toggle loop" },
    std::pair { MidiTarget::recorderArm, "Arm selected track" },
    std::pair { MidiTarget::recorderPreviousTake, "Previous take" },
    std::pair { MidiTarget::recorderNextTake, "Next take" },
    std::pair { MidiTarget::recorderMetronome, "Toggle metronome" },
    std::pair { MidiTarget::recorderTapTempo, "Tap tempo" },
    std::pair { MidiTarget::recorderKeep, "Keep selected take" },
    std::pair { MidiTarget::recorderFavorite, "Favorite selected take" },
    std::pair { MidiTarget::recorderRetry, "Retry arrangement loop" },
    std::pair { MidiTarget::recorderMarker, "Drop project marker" }
};

/// Invoke the same message-thread action as a click, subject to its current availability.
bool invokeRecorderControl(juce::Button& control)
{
    if (!control.isEnabled() || !control.onClick)
        return false;
    control.onClick();
    return true;
}

/// Defer to modal UI and editable text, including the text boxes used by numeric sliders.
bool recorderCommandsBlocked(const juce::Component& recorder)
{
    if (recorder.isCurrentlyBlockedByAnotherModalComponent())
        return true;
    for (auto* focused = juce::Component::getCurrentlyFocusedComponent(); focused != nullptr;
         focused = focused->getParentComponent())
        if (dynamic_cast<const juce::TextEditor*>(focused) != nullptr)
            return true;
    return false;
}

juce::File defaultFolder()
{
    auto root = juce::File::getSpecialLocation(juce::File::userMusicDirectory);
    if (!root.isDirectory())
        root = juce::File::getSpecialLocation(juce::File::userDocumentsDirectory);
    return root.getChildFile("Cyfrin Tone").getChildFile("Recordings");
}

juce::PropertiesFile::Options recorderPreferences()
{
    juce::PropertiesFile::Options options;
    options.applicationName = "Cyfrin Tone Recorder";
    options.filenameSuffix = ".settings";
    options.folderName = "Cyfrin";
    options.osxLibrarySubFolder = "Application Support";
    options.millisecondsBeforeSaving = 250;
#if JUCE_LINUX
    const auto xdgConfig = juce::SystemStats::getEnvironmentVariable("XDG_CONFIG_HOME", {});
    const auto root = juce::File::isAbsolutePath(xdgConfig) ? juce::File(xdgConfig)
        : juce::File::getSpecialLocation(juce::File::userHomeDirectory).getChildFile(".config");
    options.folderName = root.getChildFile("Cyfrin").getFullPathName();
#endif
    return options;
}

juce::File recordingFolder(const juce::PropertiesFile& preferences)
{
    const auto saved = preferences.getValue("destination");
    if (juce::File::isAbsolutePath(saved))
    {
        const juce::File folder(saved);
        if (folder.isDirectory())
            return folder;
    }
    return defaultFolder();
}

std::optional<double> readNumber(const String& text)
{
    std::istringstream input(text.trim().toStdString());
    input.imbue(std::locale::classic());
    double number = 0.0;
    if (!(input >> number) || !input.eof() || !std::isfinite(number))
        return {};
    return number;
}

constexpr int trackHeaderWidth = 128;
constexpr double initialTimelineSeconds = 6.0;

Rectangle<int> waveformArea(Graphics& graphics, Rectangle<int> area, const String& caption)
{
    graphics.setColour(recessed);
    graphics.fillRect(area);
    auto header = area.removeFromLeft(trackHeaderWidth);
    graphics.setColour(raised);
    graphics.fillRect(header);
    drawText(graphics, caption, header.reduced(11, 0), 13.0f, foreground, juce::Justification::centredLeft, true);
    graphics.setColour(inactive);
    graphics.drawHorizontalLine(area.getCentreY(), static_cast<float>(area.getX()), static_cast<float>(area.getRight()));
    return area;
}

void drawCamera(Graphics& graphics, juce::Rectangle<int> bounds, const CameraPreview::Snapshot& preview, bool mirror,
                VideoLayout framing)
{
    graphics.setColour(recessed);
    graphics.fillRect(bounds);
    if (preview.frame.isValid())
    {
        const juce::Graphics::ScopedSaveState state(graphics);
        if (mirror)
            graphics.addTransform(juce::AffineTransform::scale(-1.0f, 1.0f).translated(
                static_cast<float>(bounds.getX() + bounds.getRight()), 0.0f));
        auto picture = preview.frame;
        if (framing != VideoLayout::original)
        {
            const auto ratio = framing == VideoLayout::landscape ? 16.0 / 9.0 : framing == VideoLayout::portrait ? 9.0 / 16.0 : 1.0;
            const auto width = std::min(picture.getWidth(), juce::roundToInt(picture.getHeight() * ratio));
            const auto height = std::min(picture.getHeight(), juce::roundToInt(picture.getWidth() / ratio));
            picture = picture.getClippedImage(picture.getBounds().withSizeKeepingCentre(width, height));
        }
        graphics.drawImageWithin(picture, bounds.getX(), bounds.getY(), bounds.getWidth(), bounds.getHeight(),
                                 juce::RectanglePlacement::centred);
    }
    else
    {
        graphics.setColour(secondary);
        graphics.setFont(font(12.0f));
        graphics.drawFittedText(preview.message, bounds.reduced(10), juce::Justification::centred, 3);
    }
}

/// Groups controls and meter readouts for the standalone performance-take mixer.
class RecorderMixer final : public juce::Component, private juce::Timer
{
public:
    RecorderMixer(PracticeSession& session, std::function<void()> restoreSettings) : practice(session)
    {
        setSize(696, 242);
        addAndMakeVisible(enabled);
        addAndMakeVisible(limiter);
        addAndMakeVisible(restore);
        restore.setEnabled(static_cast<bool>(restoreSettings));
        restore.onClick = std::move(restoreSettings);
        enabled.onClick = [this] { practice.setMixerEnabled(enabled.getToggleState()); };
        limiter.onClick = [this] { practice.setMasterLimiter(limiter.getToggleState()); };
        constexpr std::array names { "Guitar", "Backing", "Master", "Microphone" };
        for (std::size_t index = 0; index < strips.size(); ++index)
        {
            auto& strip = strips[index];
            strip.title.setText(names[index], juce::dontSendNotification);
            strip.title.setFont(font(15.0f, true));
            strip.level.setRange(-60.0, 0.0, 0.1);
            strip.level.setTextValueSuffix(" dB");
            strip.level.setTitle(String(names[index]) + " volume");
            strip.pan.setRange(-100.0, 100.0, 1.0);
            strip.pan.setTitle(String(names[index]) + " pan");
            strip.pan.setTextValueSuffix(" pan");
            for (auto* slider : { &strip.level, &strip.pan })
            {
                slider->setSliderStyle(juce::Slider::LinearHorizontal);
                slider->setTextBoxStyle(juce::Slider::TextBoxRight, false, 60, 22);
            }
            const auto update = [this, index]
            {
                const auto& controls = strips[index];
                practice.setMixerSettings(static_cast<PracticeSession::MixerChannel>(index),
                    { static_cast<float>(controls.level.getValue()), static_cast<float>(controls.pan.getValue() / 100.0),
                      controls.mute.getToggleState(), controls.solo.getToggleState() });
            };
            strip.level.onValueChange = update;
            strip.pan.onValueChange = update;
            strip.mute.onClick = update;
            strip.solo.onClick = update;
            strip.reset.onClick = [this, index]
            {
                practice.setMixerSettings(static_cast<PracticeSession::MixerChannel>(index),
                                          { index == 1 || index == 3 ? -12.0f : 0.0f, 0.0f, index == 3, false });
                timerCallback();
            };
            for (auto* control : std::array<juce::Component*, 7> { &strip.title, &strip.level, &strip.pan, &strip.mute,
                                                                 &strip.solo, &strip.reset, &strip.meter })
                addAndMakeVisible(*control);
            strip.solo.setVisible(index != 2);
            strip.meter.setTitle(String(names[index]) + " peak and RMS levels");
        }
        timerCallback();
        startTimerHz(20);
    }

private:
    struct Strip
    {
        juce::Label title, meter;
        juce::Slider level, pan;
        juce::ToggleButton mute { "Mute" }, solo { "Solo" };
        juce::TextButton reset { "Reset" };
        int clipTicks = 0;
    };

    void timerCallback() override
    {
        const auto on = practice.isMixerEnabled();
        enabled.setToggleState(on, juce::dontSendNotification);
        limiter.setToggleState(practice.masterLimiter(), juce::dontSendNotification);
        limiter.setEnabled(on);
        const auto db = [](float gain) { return String(juce::Decibels::gainToDecibels(gain, -90.0f), 0); };
        for (std::size_t index = 0; index < strips.size(); ++index)
        {
            auto& strip = strips[index];
            const auto channel = static_cast<PracticeSession::MixerChannel>(index);
            const auto settings = practice.mixerSettings(channel);
            const auto meter = practice.mixerMeter(channel);
            strip.level.setValue(settings.level, juce::dontSendNotification);
            strip.pan.setValue(settings.pan * 100.0, juce::dontSendNotification);
            strip.mute.setToggleState(settings.mute, juce::dontSendNotification);
            strip.solo.setToggleState(settings.solo, juce::dontSendNotification);
            strip.clipTicks = on && meter.peak >= 1.0f ? 20 : std::max(0, strip.clipTicks - 1);
            strip.meter.setColour(juce::Label::textColourId, strip.clipTicks > 0 ? juce::Colours::tomato : secondary);
            strip.meter.setText(on ? "Peak " + db(meter.peak) + " / RMS " + db(meter.rms) : "Meter off", juce::dontSendNotification);
            for (auto* control : std::array<juce::Component*, 5> { &strip.level, &strip.pan, &strip.mute, &strip.solo, &strip.reset })
                control->setEnabled(on);
        }
    }

    /// Paint channel dividers below the shared enable and restore controls.
    void paint(Graphics& graphics) override
    {
        drawPanel(graphics, getLocalBounds());
        const auto laneWidth = static_cast<float>(getWidth() - 32) / static_cast<float>(strips.size());
        drawDivider(graphics, 16.0f, static_cast<float>(getWidth() - 16), 50.0f);
        for (std::size_t index = 1; index < strips.size(); ++index)
            drawVerticalDivider(graphics, 16.0f + laneWidth * static_cast<float>(index),
                                61.0f, static_cast<float>(getHeight() - 16));
    }

    /// Align each channel's controls and values below the mixer toolbar.
    void resized() override
    {
        auto area = getLocalBounds().reduced(16);
        auto header = area.removeFromTop(30);
        enabled.setBounds(header.removeFromLeft(130));
        limiter.setBounds(header.removeFromLeft(130));
        restore.setBounds(header.removeFromRight(131));
        area.removeFromTop(12);
        const auto laneWidth = area.getWidth() / static_cast<int>(strips.size());
        for (auto& strip : strips)
        {
            auto column = area.removeFromLeft(laneWidth).reduced(8, 0);
            strip.title.setBounds(column.removeFromTop(24));
            strip.meter.setBounds(column.removeFromTop(22));
            strip.level.setBounds(column.removeFromTop(33));
            strip.pan.setBounds(column.removeFromTop(33));
            auto toggles = column.removeFromTop(30);
            strip.mute.setBounds(toggles.removeFromLeft(71));
            strip.solo.setBounds(toggles);
            strip.reset.setBounds(column.removeFromTop(27).removeFromLeft(67));
        }
    }

    PracticeSession& practice;
    std::array<Strip, 4> strips;
    juce::ToggleButton enabled { "Enable mixer" }, limiter { "Master limiter" };
    juce::TextButton restore { "Restore take mix" };
};
} // namespace

class RecorderView::FullscreenCamera final : public juce::Component
{
public:
    explicit FullscreenCamera(RecorderView& recorder) : owner(recorder)
    {
        setOpaque(true);
        setFocusContainerType(FocusContainerType::keyboardFocusContainer);
        addAndMakeVisible(close);
        close.addShortcut(juce::KeyPress(juce::KeyPress::escapeKey));
        close.setTooltip("Return to Recorder (Esc)");
        close.onClick = [this] { owner.closeCameraFullscreen(); };
    }

    void show()
    {
        setBounds(owner.getLocalBounds());
        setVisible(true);
        toFront(false);
        close.grabKeyboardFocus();
    }

private:
    void paint(Graphics& graphics) override
    {
        drawCamera(graphics, getLocalBounds(), owner.displayedPreview, owner.mirrorCamera,
                   owner.videoOptions ? owner.videoOptions->framing : VideoLayout::original);
    }

    void resized() override
    {
        close.setBounds(getLocalBounds().reduced(12).removeFromTop(desktopButtonHeight).removeFromRight(120));
    }

    RecorderView& owner;
    juce::TextButton close { "Exit fullscreen" };
};

/// Owns the single-take tools for the lifetime of Recorder and arbitrates the shared capture device.
RecorderView::RecorderView(Processor& owner, const juce::Value& colour)
    : processor(owner), recorder(*owner.standaloneRecorder()), player(*owner.standalonePlayback()),
      practice(*owner.standalonePractice()), backing(owner, colour, PracticeView::Layout::embedded), preferences(recorderPreferences()), destination(recordingFolder(preferences))
{
    setOpaque(true);
    setTitle("Recorder");
    colourSelection.referTo(colour);
    for (auto* component : std::array<juce::Component*, 9> {
             &goToStart, &goToEnd, &record, &play, &pause, &stop, &status, &elapsed, &mixerButton })
        addAndMakeVisible(*component);
    goToStart.setTooltip(goToStart.getButtonText());
    goToEnd.setTooltip(goToEnd.getButtonText());
    goToStart.onClick = [this] { jumpToBoundary(false); };
    goToEnd.onClick = [this] { jumpToBoundary(true); };
    setWantsKeyboardFocus(true);
    record.setColour(juce::TextButton::buttonColourId, amberDark);
    status.setColour(juce::Label::textColourId, foreground);
    status.setFont(font(13.0f));
    elapsed.setColour(juce::Label::textColourId, accent);
    elapsed.setFont(font(18.0f, true));
    elapsed.setJustificationType(juce::Justification::centredRight);
    mixerButton.setTooltip("Open the recording mixer and live levels");
    mixerButton.onClick = [this] { showMixer(); };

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
    play.setTooltip("Play the selected track from this take");
    pause.setTitle("Pause recording");
    for (auto* component : std::array<juce::Component*, 6> { &takeActions, &playbackSource, &takeChoice,
        &exportButton, &reampButton, &addTakeToArrangement })
        addAndMakeVisible(*component);
    addChildComponent(backing);
    backing.onEmbeddedHeightChanged = [this] { resized(); repaint(); };
    backing.onAddToArrangement = [this] { addBackingToArrangement(); };
    const auto depth = preferences.getIntValue("bits", 24);
    if (depth == 16 || depth == 24 || depth == 32)
        captureBits = depth;
    saveDry = preferences.getBoolValue("dry", true);
    saveProcessed = preferences.getBoolValue("processed", true);
    if (!saveDry && !saveProcessed)
        saveDry = saveProcessed = true;
    saveInputGainDI = preferences.getBoolValue("inputGainDI", false);
    backing.setPlayWithRecord(preferences.getBoolValue("linkBacking", true));
    backing.onPlayWithRecordChanged = [this] { saveCapturePreferences(); };
    savePracticeMix = preferences.getBoolValue("practiceMix", false);
    saveBackingTrack = preferences.getBoolValue("backingStem", false);
    countIn = std::clamp(preferences.getIntValue("countIn", 1), 1, RecordingProject::maximumCountInBars + 1);
    const auto waveformHeight = preferences.getIntValue(takeWaveformHeightKey, 1);
    if (waveformHeight == 2 || waveformHeight == 4)
        takeWaveformHeight = waveformHeight;
    showAllTracks = preferences.getBoolValue(showAllTakeTracksKey, true);
    mirrorCamera = preferences.getBoolValue(mirrorCameraKey, false);
    addAndMakeVisible(captureSettings);
    captureSettings.setTooltip("Recorder capture settings and MIDI footswitches");
    captureSettings.onClick = [this] { showSettingsMenu(); };
    addAndMakeVisible(timelineButton);
    timelineButton.setTooltip("Waveform height, trim, fades and take edit history");
    timelineButton.onClick = [this] { showTimelineMenu(); };
    for (auto* control : std::array<juce::Component*, 5> {
             &takeZoomOut, &takeZoomIn, &takeFit, &takeTimelineScroll, &takeTrackScroll })
        addChildComponent(*control);
    takeZoomOut.setTitle("Zoom out");
    takeZoomIn.setTitle("Zoom in");
    takeZoomOut.setTooltip("Zoom out around the playhead (-)");
    takeZoomIn.setTooltip("Zoom in around the playhead (+)");
    takeFit.setTooltip("Fit the take timeline (0)");
    takeZoomOut.onClick = [this] { zoomTakeTimeline(0.5); };
    takeZoomIn.onClick = [this] { zoomTakeTimeline(2.0); };
    takeFit.onClick = [this] { fitTakeTimeline(); };
    takeTimelineScroll.setAutoHide(false);
    takeTimelineScroll.setTitle("Scroll take timeline");
    takeTimelineScroll.addListener(this);
    takeTrackScroll.setAutoHide(false);
    takeTrackScroll.setTitle("Scroll take tracks");
    takeTrackScroll.setSingleStepSize(30.0);
    takeTrackScroll.addListener(this);
#if JUCE_LINUX || JUCE_MAC || JUCE_WINDOWS
    addAndMakeVisible(videoButton);
    videoButton.setTitle("Video off. Performance video options");
    videoButton.setTooltip("Choose a webcam and soundtrack for performance takes");
    videoButton.onClick = [this] { showVideoMenu(); };
    addChildComponent(previewToggle);
    previewToggle.setTooltip("Show or hide the picture while keeping the camera selection");
    previewToggle.onClick = [this]
    {
        previewExpanded = !previewExpanded;
        refreshCameraPreview();
        refreshVideoReview();
        resized();
        repaint();
    };
    addChildComponent(cameraFullscreen);
    cameraFullscreen.setTitle("Show camera preview fullscreen");
    cameraFullscreen.onClick = [this]
    {
        if (reviewingVideo)
            closeVideoReview();
        else
            openCameraFullscreen();
    };
#endif
    takeChoice.setTitle("Saved takes");
    takeChoice.onChange = [this]
    {
        const auto index = takeChoice.getSelectedItemIndex();
        if (index >= 0 && static_cast<std::size_t>(index) < savedTakes.size() && showArrangement(false))
            setTake(savedTakes[static_cast<std::size_t>(index)]);

    };
    takeActions.setTooltip("Refresh saved takes or open the selected take's folder");
    takeActions.onClick = [this] { showTakeActions(); };
    addTakeToArrangement.setTooltip("Copy the selected take source into the project at its playhead");
    addTakeToArrangement.onClick = [this]
    {
        const auto audio = auditionFile();
        if (take && projects->hasProject() && audio.existsAsFile() && showArrangement(true))
            projects->importAudio(audio);
    };
    exportButton.setTitle("Export saved take");
    exportButton.setTooltip("Export audio stems or deliver a saved performance video");
    exportButton.onClick = [this]
    {
        if (audioExport)
        {
            audioExport->cancelRequested.store(true, std::memory_order_relaxed);
            timerCallback();
        }
        else
            showExportMenu();
    };
    reampButton.setTitle("Reamp saved take");
    reampButton.setTooltip("Render the saved Dry DI through the current rig to a new stereo WAV");
    reampButton.onClick = [this]
    {
        if (audioExport && audioExport->action == OutputAction::reamp)
            audioExport->cancelRequested.store(true, std::memory_order_relaxed);
        else
            showReampMenu();
    };
    record.setTooltip("Record the dry DI and processed guitar as a WAV pair");
    record.onClick = [this]
    {
        if (arrangementVisible)
            projects->recordAtPlayhead();
        else
            startTake();
        timerCallback();
    };
    pause.onClick = [this]
    {
        if (arrangementVisible)
            projects->pauseTransport();
        else if (take && player.isPlaying())
        {
            auditionPosition = player.position() + static_cast<double>(takeEdit.start) / take->sampleRate;
            player.pause();
        }
        else
            recorder.togglePause();
        timerCallback();
    };
    stop.setTooltip("Stop the take or cancel the count-in");
    stop.onClick = [this]
    {
        if (recorder.state() == Recorder::State::exportingVideo)
        {
            recorder.cancelVideoExport();
            timerCallback();
            return;
        }
        if (arrangementVisible)
            projects->stopAndRewind();
        else
        {
            if (take && !Recorder::busy(recorder.state()))
            {
                auditionPosition = static_cast<double>(takeEdit.start) / take->sampleRate;
                const auto shown = timelineRange(showsLiveTimeline());
                if (auditionPosition < shown.start || auditionPosition > shown.end)
                    panTakeTimeline(auditionPosition);
            }
            recorder.stop();
            player.stop();
        }
        timerCallback();
    };
    play.onClick = [this]
    {
        if (arrangementVisible)
        {
            projects->playFromPlayhead();
            timerCallback();
            return;
        }
        if (!take || readingEdit || !showArrangement(false) || Recorder::busy(recorder.state()))
            return;
        const auto advance = reviewingVideo && auditionItem == processedItem
            ? static_cast<int>(std::min<std::int64_t>(savedVideoLatencySamples, take->frames - 1)) : 0;
        auto reader = openEditedTakeReader(AudioFilePlayer::openReader(auditionFile()), takeEdit.forTrack(auditionTrack()), take->frames, advance);
        if (!reader)
        {
            showMessage("Could not open this recording for playback.");
            return;
        }
        const auto duration = static_cast<double>(reader->lengthInSamples) / reader->sampleRate;
        const auto start = std::clamp(auditionPosition - static_cast<double>(takeEdit.start) / take->sampleRate, 0.0, duration);
        AudioFilePlayer::LoadSettings initial;
        initial.position = start < duration ? start : 0.0;
        if (player.load(std::move(reader), initial).failed() || !player.play())
            showMessage("Could not open this recording for playback.");
        timerCallback();
    };
    projects = std::make_unique<RecordingProjectView>(processor, [this] { return sessionsFolder(); }, &preferences);
    projects->onProjectOpened = [this] { showArrangement(true); };
    projects->onEditRigInStudio = [this]
    {
        if (onEditRigInStudio)
            onEditRigInStudio();
    };
    addAndMakeVisible(*projects);
    addAndMakeVisible(arrangementTab);
    addAndMakeVisible(reviewTab);
    arrangementTab.setTooltip("Show the multitrack arrangement");
    reviewTab.setTooltip("Record or review a performance take, including video");
    arrangementTab.onClick = [this] { showArrangement(true); };
    reviewTab.onClick = [this] { showArrangement(false); };
    restoreBacking();
    timerCallback();
    if (!scanning)
        requestTakeScan();
    startTimer(transportTimer, 1000 / 16);
}

juce::File RecorderView::sessionsFolder() const
{
    return destination.getChildFile("Projects");
}

void RecorderView::addBackingToArrangement()
{
    const auto source = practice.importStatus().file;
    if (source == juce::File {} || practice.isChangingTrack() || !projects->canAddBacking() || !showArrangement(true))
        return;
    projects->addBacking(source);
    timerCallback();
}

bool RecorderView::showArrangement(bool show)
{
    if (show == arrangementVisible)
        return true;
    if (!projects->canSwitchTimeline() || writingEdit)
        return false;

    // The arrangement and take player share the output and the Recorder writer.
    // Pause the departing timeline before exposing the other transport.
    if (show)
    {
        closeVideoReview();
        player.pause();
        practice.backingTrack().pause();
    }
    else
    {
        projects->stopRigAudition();
        projects->suspendPreview();
    }

    arrangementVisible = show;
    combinedTakeZoomHistory.clear();
    takePanStart.reset();
    projects->setVisible(show);
    backing.setVisible(!show);
    displayedState.reset();
    if (show)
    {
        displayedProjectNotice.clear();
        showMessage({});
    }
    resized();
    repaint();
    timerCallback();
    return true;
}

void RecorderView::restoreBacking()
{
    const auto savedBacking = preferences.getValue("backingFile");
    if (juce::File::isAbsolutePath(savedBacking))
    {
        rememberedBacking = juce::File(savedBacking);
        if (practice.importStatus().file == juce::File {})
            practice.importBackingTrack(rememberedBacking);
    }
}

RecorderView::~RecorderView()
{
    takeTimelineScroll.removeListener(this);
    takeTrackScroll.removeListener(this);
    stopTimer(transportTimer);
    stopTimer(cameraTimer);
    stopTimer(midiTimer);
    processor.standaloneMidiSwitches()->setRecorderEnabled(false);
    if (cameraPreview)
        cameraPreview->show({});
}

bool RecorderView::prepareForQuit()
{
    const auto state = recorder.state();
    if (Recorder::busy(state))
    {
        if (state == Recorder::State::exportingVideo && exportingSavedVideo)
            recorder.cancelVideoExport();
        else
            recorder.stop();
        return false;
    }
    projects->commitTakeBeforeQuit();
    return true;
}

void RecorderView::visibilityChanged()
{
    updateMidiSession();
    if (projects)
    {
        if (!isShowing())
            projects->suspendPreview();
        else if (arrangementVisible)
            practice.backingTrack().pause();
    }
    refreshCameraPreview();
}

bool RecorderView::keyPressed(const juce::KeyPress& key)
{
    if (!isShowing() || recorderCommandsBlocked(*this) || (fullscreenPreview && fullscreenPreview->isVisible()))
        return false;

    if (key == juce::KeyPress('r', juce::ModifierKeys::commandModifier, 0))
        return invokeRecorderControl(record);
    if (key == juce::KeyPress::spaceKey)
        return invokeRecorderControl(pause.isEnabled() ? pause : play);

    if (arrangementVisible)
        return projects->hasProject() && projects->handleShortcut(key);
    const auto shift = juce::ModifierKeys::shiftModifier;
    if (key == '+' || key == '=' || key == juce::KeyPress::numberPadAdd
        || key == juce::KeyPress('+', shift, 0) || key == juce::KeyPress('=', shift, 0))
        return invokeRecorderControl(takeZoomIn);
    if (key == '-' || key == juce::KeyPress::numberPadSubtract || key == '0')
        return invokeRecorderControl(key == '0' ? takeFit : takeZoomOut);
    return false;
}

void RecorderView::jumpToBoundary(bool toEnd)
{
    if (arrangementVisible)
        projects->jumpToBoundary(toEnd);
    else
    {
        if (!take || readingEdit || writingEdit || Recorder::busy(recorder.state()))
            return;
        const auto start = static_cast<double>(takeEdit.start) / take->sampleRate;
        const auto playing = player.isPlaying();
        const auto tail = auditionItem >= firstReampItem && takeEdit.start == 0 && takeEdit.end == 0
            && takeEdit.fadeIn == 0 && takeEdit.fadeOut == 0 && takeEdit.forTrack(auditionTrack()).gainDb == 0.0f
            ? selectedTailSeconds() : 0.0;
        const auto end = playing ? start + player.duration()
            : static_cast<double>(takeEdit.endFrame(take->frames)) / take->sampleRate + tail;
        auditionPosition = toEnd ? end : start;
        player.pause();
        const auto shown = timelineRange(false);
        if (takeZoom && (auditionPosition < shown.start || auditionPosition > shown.end))
        {
            const auto full = fullTimelineRange(false);
            const auto left = std::clamp(auditionPosition - (toEnd ? shown.length() : 0.0),
                                         full.start, full.end - shown.length());
            takeZoom = TimelineRange { left, left + shown.length() };
        }
    }
    timerCallback();
}

void RecorderView::mouseDown(const juce::MouseEvent& event)
{
    const auto canvas = timelineArea.withTrimmedLeft(trackHeaderWidth);
    if (event.mods.isMiddleButtonDown())
    {
        if (!arrangementVisible && takeTimelineScroll.isVisible() && canvas.contains(event.getPosition()))
        {
            takePanStart = timelineRange(showsLiveTimeline()).start;
            setMouseCursor(juce::MouseCursor::DraggingHandCursor);
        }
        return;
    }
    if (cameraDivider.contains(event.getPosition()))
    {
        resizingCamera = true;
        cameraDragStart = cameraArea.getWidth();
        return;
    }
    if (arrangementVisible || !take || readingEdit || writingEdit || Recorder::busy(recorder.state())
        || !canvas.contains(event.getPosition()))
        return;
    const auto range = timelineRange(false);
    auditionPosition = range.start + (range.end - range.start) * static_cast<double>(event.x - canvas.getX()) / canvas.getWidth();
    if (player.isPlaying())
        player.seek(auditionPosition - static_cast<double>(takeEdit.start) / take->sampleRate);
    repaint(timelineArea);
}

void RecorderView::mouseDrag(const juce::MouseEvent& event)
{
    if (takePanStart)
    {
        const auto width = timelineRuler.getWidth();
        if (width > 0 && takeTimelineScroll.isVisible())
        {
            const auto secondsPerPixel = timelineRange(showsLiveTimeline()).length() / width;
            panTakeTimeline(*takePanStart - event.getDistanceFromDragStartX() * secondsPerPixel);
        }
    }
    else if (resizingCamera)
    {
        cameraWidth = std::max(1, cameraDragStart - event.getDistanceFromDragStartX());
        resized();
        repaint();
    }
}

void RecorderView::mouseMove(const juce::MouseEvent& event)
{
    if (takePanStart)
        setMouseCursor(juce::MouseCursor::DraggingHandCursor);
    else
        setMouseCursor(cameraDivider.contains(event.getPosition()) ? juce::MouseCursor::LeftRightResizeCursor
                                                                   : juce::MouseCursor::NormalCursor);
}

void RecorderView::mouseUp(const juce::MouseEvent& event)
{
    if (takePanStart)
    {
        mouseDrag(event);
        takePanStart.reset();
    }
    resizingCamera = false;
    mouseMove(event);
}

/// Route wheel gestures over the take canvas to the waveform and timeline zoom controls.
void RecorderView::mouseWheelMove(const juce::MouseEvent& event, const juce::MouseWheelDetails& wheel)
{
    const auto canvas = timelineArea.withTrimmedLeft(trackHeaderWidth);
    if (!arrangementVisible && !takeTimelineScroll.getBounds().contains(event.getPosition())
        && canvas.contains(event.getPosition()) && canvas.getWidth() > 0)
    {
        const auto pointerFraction = static_cast<double>(event.x - canvas.getX()) / canvas.getWidth();
        if (timelineButton.isEnabled() && takeTrackArea.contains(event.getPosition()))
        {
            if (const auto step = trackWheelStep(event, wheel, combinedZoomModifiers); step != 0)
            {
                zoomTakeBoth(step, pointerFraction, event.y);
                return;
            }
            if (const auto step = trackWheelStep(event, wheel); step != 0)
            {
                zoomTakeLanes(step, event.y);
                return;
            }
            if (takeTrackScroll.isVisible() && !event.mods.isAnyModifierKeyDown() && wheel.deltaY != 0.0f)
            {
                takeTrackScroll.mouseWheelMove(event, wheel);
                return;
            }
        }
        if (const auto factor = timelineWheelZoom(event, wheel); factor != 1.0)
        {
            zoomTakeTimeline(factor, pointerFraction);
            return;
        }
    }
    Component::mouseWheelMove(event, wheel);
}

bool RecorderView::isInterestedInFileDrag(const juce::StringArray& files)
{
    return !Recorder::busy(recorder.state())
        && (arrangementVisible ? projects->acceptsAudioDrop(files) : backing.isInterestedInFileDrag(files));
}

void RecorderView::filesDropped(const juce::StringArray& files, int x, int y)
{
    if (!isInterestedInFileDrag(files))
        return;
    if (arrangementVisible)
    {
        if (!timelineArea.contains(x, y))
            return;
        const juce::File file(files[0]);
        if (projects->hasProject())
            projects->importAudio(file);
        else
            projects->addBacking(file);
    }
    else
        backing.filesDropped(files, x, y);
}

void RecorderView::refreshCameraPreview()
{
    if (!cameraPreview)
        return;
    if (videoOptions && isShowing() && previewExpanded && !readingCameraModes && !reviewingVideo)
    {
        cameraPreview->show(videoOptions->camera, videoOptions->mode);
        if (!isTimerRunning(cameraTimer))
            startTimer(cameraTimer, cameraPreviewPollMs);
    }
    else
    {
        closeCameraFullscreen();
        cameraPreview->show({});
        stopTimer(cameraTimer);
    }
    updateCameraFrame();
}

void RecorderView::updateCameraFrame()
{
    auto next = cameraPreview->snapshot();
    if (displayedPreview.frame != next.frame || displayedPreview.message != next.message)
    {
        displayedPreview = std::move(next);
        if (fullscreenPreview && fullscreenPreview->isVisible())
            fullscreenPreview->repaint();
        else
            repaint(cameraArea.reduced(9).withTrimmedTop(25));
    }
}

void RecorderView::openCameraFullscreen()
{
    if (!cameraPreview || !videoOptions)
        return;
    if (!fullscreenPreview)
    {
        fullscreenPreview = std::make_unique<FullscreenCamera>(*this);
        addChildComponent(*fullscreenPreview);
    }
    fullscreenPreview->show();
}

void RecorderView::closeCameraFullscreen()
{
    if (!fullscreenPreview || !fullscreenPreview->isVisible())
        return;
    const auto restoreFocus = fullscreenPreview->hasKeyboardFocus(true) && cameraFullscreen.isShowing();
    fullscreenPreview->setVisible(false);
    if (restoreFocus)
        cameraFullscreen.grabKeyboardFocus();
}

void RecorderView::startTake()
{
    if (Recorder::busy(recorder.state()) || readingCameraModes)
        return;
    const auto linkBacking = backing.playsWithRecord();
    if (linkBacking && practice.isChangingTrack())
        return;
    if (!saveProcessed && videoOptions && videoOptions->audio == VideoAudio::processed)
    {
        showMessage("Enable Processed in Settings or choose Practice mix in the Video menu.");
        return;
    }
    if (!showArrangement(false))
        return;
    closeVideoReview();
    if (const auto made = destination.createDirectory(); made.failed())
    {
        showMessage("Could not create the recording folder. " + made.getErrorMessage());
        return;
    }
    player.stop();
    auto& track = practice.backingTrack();
    Recorder::StartOptions options;
    options.countInBeats = (countIn - 1) * Metronome::beatsPerBar;
    options.tempo = processor.displayTempo();
    options.savePracticeMix = savePracticeMix;
    options.saveBackingTrack = saveBackingTrack && track.duration() > 0.0;
    options.bitsPerSample = captureBits;
    options.mixerState = practice.snapshotMixer();
    options.saveMicrophone = recorder.isMicrophoneInputEnabled();
    options.saveDry = saveDry;
    options.alignProcessed = true;
    options.saveProcessed = saveProcessed;
    if (options.saveProcessed)
        options.routeStems = processor.routingState().chain.graph.recordingMask;
    options.saveInputGainDI = saveInputGainDI;
    processor.getStateInformation(options.rigState);
    options.video = videoOptions;
    if (options.video)
    {
        options.video->preview = cameraPreview;
        options.video->processedLatencySamples = 0; // The recorded WAV already shares the DI timebase.
    }
    if (linkBacking && track.duration() > 0.0)
    {
        track.pause();
        options.cueBacking = [&track] { return track.cueForRecording(); };
    }
    if (recorder.start(destination, std::move(options)))
    {
        previewTake = juce::File {};
        liveZoom.reset();
        combinedTakeZoomHistory.clear();
        timerCallback();
    }
    else
        showMessage(recorder.ready() ? "Could not start recording." : "Select an active audio input first.");
}

void RecorderView::showSettingsMenu()
{
    const auto safe = juce::Component::SafePointer(this);
    const auto idle = !Recorder::busy(recorder.state());
    juce::PopupMenu menu;
    if (arrangementVisible && projects->hasProject())
        menu.addItem("Project settings...", idle, false, [safe] { if (safe) safe->projects->showProjectSettings(); });
    else
        menu.addItem("Capture settings...", idle, false, [safe] { if (safe) safe->showCaptureSettings(); });
    menu.addSubMenu("MIDI footswitches", midiMenu());
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(captureSettings).withDeletionCheck(*this));
}

/// Query free space off the message thread, then present capture and shared waveform preferences.
void RecorderView::showCaptureSettings()
{
    if (readingCaptureSettings)
        return;
    readingCaptureSettings = true;
    captureSettings.setEnabled(false);
    const auto folder = destination;
    fileJobs.addJob([safe = juce::Component::SafePointer<RecorderView>(this), folder]
    {
        auto volumePath = folder;
        while (!volumePath.isDirectory() && !volumePath.isRoot())
            volumePath = volumePath.getParentDirectory();
        const auto available = volumePath.getBytesFreeOnVolume();
        juce::MessageManager::callAsync([safe, available]
        {
            auto* self = safe.getComponent();
            if (self == nullptr)
                return;
            self->readingCaptureSettings = false;
            if (Recorder::busy(self->recorder.state()) || !self->isShowing())
                return;
            juce::PopupMenu menu;
            menu.addSectionHeader(available > 0 ? juce::File::descriptionOfSizeInBytes(available) + " free"
                                                : "Recording volume space unavailable or full");
            menu.addItem(16, "16-bit WAV", true, self->captureBits == 16);
            menu.addItem(24, "24-bit WAV", true, self->captureBits == 24);
            menu.addItem(32, "32-bit float WAV", true, self->captureBits == 32);
            juce::PopupMenu count;
            count.addItem(41, "Off", true, self->countIn == 1);
            for (int bars = 1; bars <= RecordingProject::maximumCountInBars; ++bars)
                count.addItem(41 + bars, String(bars) + (bars == 1 ? " bar" : " bars"), true, self->countIn == bars + 1);
            menu.addSubMenu("Count-in", count);
            juce::PopupMenu colours;
            for (std::size_t i = 0; i < waveformColours.size(); ++i)
                colours.addItem(51 + static_cast<int>(i), waveformColours[i].name, true,
                                static_cast<int>(self->colourSelection.getValue()) == static_cast<int>(i + 1));
            menu.addSubMenu("Waveform color", colours);
            menu.addSeparator();
            menu.addItem(3, "Save Dry DI", self->saveProcessed || !self->saveDry, self->saveDry);
            menu.addItem(4, "Save Processed", self->saveDry || !self->saveProcessed, self->saveProcessed);
            menu.addItem(6, "Save Input Gain DI", true, self->saveInputGainDI);
            const auto hasTrack = self->practice.backingTrack().duration() > 0.0;
            menu.addItem(7, "Save backing stem", hasTrack, self->saveBackingTrack);
            menu.addItem(8, "Save practice mix", true, self->savePracticeMix);
            menu.addItem(1, "Use second input for microphone", self->recorder.canUseMicrophone(),
                         self->recorder.isMicrophoneInputEnabled());
            if (!self->recorder.canUseMicrophone())
                menu.addItem(2, "Enable two audio inputs in Audio/MIDI Settings", false);
            menu.addSeparator();
            menu.addSectionHeader(self->destination.getFullPathName());
            menu.addItem(10, String::fromUTF8("Choose recording folder…"));
            menu.addItem(5, String::fromUTF8("Recover interrupted take…"), !self->writingOutput);
            menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(self->captureSettings).withDeletionCheck(*self),
                [safe](int choice)
                {
                    if (safe == nullptr || Recorder::busy(safe->recorder.state()))
                        return;
                    if (choice == 1)
                    {
                        const auto enable = !safe->recorder.isMicrophoneInputEnabled();
                        if (enable)
                        {
                            auto mic = safe->practice.mixerSettings(PracticeSession::MixerChannel::microphone);
                            mic.mute = true;
                            safe->practice.setMixerSettings(PracticeSession::MixerChannel::microphone, mic);
                        }
                        safe->recorder.setMicrophoneInputEnabled(enable);
                    }
                    else if (choice == 3)
                        safe->saveDry = !safe->saveDry;
                    else if (choice == 4)
                        safe->saveProcessed = !safe->saveProcessed;
                    else if (choice == 5)
                        safe->chooseRecoveryFolder();
                    else if (choice == 6)
                        safe->saveInputGainDI = !safe->saveInputGainDI;
                    else if (choice == 7)
                        safe->saveBackingTrack = !safe->saveBackingTrack;
                    else if (choice == 8)
                        safe->savePracticeMix = !safe->savePracticeMix;
                    else if (choice == 10)
                        safe->selectFolder();
                    else if (choice == 16 || choice == 24 || choice == 32)
                        safe->captureBits = choice;
                    else if (choice >= 41 && choice <= 41 + RecordingProject::maximumCountInBars)
                        safe->countIn = choice - 40;
                    else if (choice >= 51 && choice < 51 + static_cast<int>(waveformColours.size()))
                    {
                        const auto colourId = choice - 50;
                        safe->colourSelection.setValue(colourId);
                        if (safe->onWaveformColourChange)
                            safe->onWaveformColourChange(colourId);
                        safe->repaint(safe->timelineArea);
                        return;
                    }
                    if (choice != 0)
                        safe->saveCapturePreferences();
                });
        });
    });
}

void RecorderView::saveCapturePreferences()
{
    preferences.setValue("bits", captureBits);
    preferences.setValue("dry", saveDry);
    preferences.setValue("processed", saveProcessed);
    preferences.setValue("inputGainDI", saveInputGainDI);
    preferences.setValue("linkBacking", backing.playsWithRecord());
    preferences.setValue("practiceMix", savePracticeMix);
    preferences.setValue("backingStem", saveBackingTrack);
    preferences.setValue("countIn", countIn);
}

void RecorderView::chooseRecoveryFolder()
{
    if (writingOutput || Recorder::busy(recorder.state()))
        return;
    writingOutput = true;
    timerCallback();
    outputChooser = std::make_unique<juce::FileChooser>("Choose the interrupted take folder", destination);
    outputChooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
        [safe = juce::Component::SafePointer<RecorderView>(this)](const juce::FileChooser& selection)
        {
            if (safe == nullptr)
                return;
            const auto source = selection.getResult();
            if (source == juce::File {})
            {
                safe->writingOutput = false;
                safe->timerCallback();
                return;
            }
            safe->fileJobs.addJob([safe, source, target = safe->destination]
            {
                const auto result = recoverTakeAudio(source, target);
                juce::MessageManager::callAsync([safe, result]
                {
                    if (safe == nullptr)
                        return;
                    safe->writingOutput = false;
                    if (result.status.wasOk())
                    {
                        safe->pendingSelection = result.folder;
                        safe->requestTakeScan();
                        safe->pendingOutputNotice = "Recovered WAVs to " + result.folder.getFullPathName();
                        if (result.warning.isNotEmpty())
                            safe->pendingOutputNotice += ". " + result.warning;
                    }
                    else
                        safe->pendingOutputNotice = result.status.getErrorMessage();
                    safe->timerCallback();
                });
            });
        });
}

void RecorderView::showMixer()
{
    if (arrangementVisible)
    {
        projects->toggleMixer();
        return;
    }
    std::function<void()> restore;
    if (take && !Recorder::busy(recorder.state()) && take->mixerFile().existsAsFile())
    {
        restore = [safe = juce::Component::SafePointer<RecorderView>(this), file = take->mixerFile()]
        {
            if (safe == nullptr || Recorder::busy(safe->recorder.state()))
                return;
            safe->fileJobs.addJob([safe, file]
            {
                const auto settings = file.getSize() <= 4096 ? file.loadFileAsString() : String {};
                juce::MessageManager::callAsync([safe, settings]
                {
                    if (safe != nullptr && !Recorder::busy(safe->recorder.state()))
                        if (const auto result = safe->practice.restoreMixer(settings); result.failed())
                            juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon,
                                                                   "Mixer settings", result.getErrorMessage(), {}, safe.getComponent());
                });
            });
        };
    }
    juce::DialogWindow::LaunchOptions options;
    options.dialogTitle = "Recorder mixer";
    options.dialogBackgroundColour = panel;
    options.content.setOwned(new RecorderMixer(practice, std::move(restore)));
    options.componentToCentreAround = this;
    options.resizable = false;
    options.launchAsync()->setLookAndFeel(&modalLook());
}

void RecorderView::showTimelineMenu()
{
    if (arrangementVisible)
        return;
    const auto safe = juce::Component::SafePointer(this);
    juce::PopupMenu menu;
    menu.addSubMenu("Waveform height", waveformHeightMenu(takeWaveformHeight, [safe](int scale)
    {
        if (safe && !safe->arrangementVisible)
        {
            safe->takeWaveformHeight = scale;
            safe->preferences.setValue(takeWaveformHeightKey, scale);
            safe->repaint(safe->timelineArea);
        }
    }), take.has_value() || showsLiveTimeline());
    if (take && projects->canSwitchTimeline() && !readingEdit && !writingEdit && !writingOutput)
    {
        menu.addSeparator();
        appendTakeEditActions(menu);
    }
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(timelineButton).withDeletionCheck(*this));
}

void RecorderView::appendTakeEditActions(juce::PopupMenu& menu)
{
    const auto safe = juce::Component::SafePointer(this);
    menu.addItem(String::fromUTF8("Trim, fades, and gain…"), [safe] { if (safe != nullptr) safe->showTakeEditDialog(); });
    menu.addItem(String::fromUTF8("Track gains…"), [safe] { if (safe != nullptr) safe->showTrackGainDialog(); });
    const TimelineRange editedRange { static_cast<double>(takeEdit.start) / take->sampleRate,
                                      static_cast<double>(takeEdit.endFrame(take->frames)) / take->sampleRate };
    const auto visible = timelineRange(false);
    const auto showingEdit = std::abs(visible.start - editedRange.start) < 1.0e-9
        && std::abs(visible.end - editedRange.end) < 1.0e-9;
    const auto revision = editRevision;
    menu.addItem("Zoom to edited range", takeEdit.start != 0 || takeEdit.end != 0, showingEdit, [safe, revision, editedRange, showingEdit]
    {
        if (safe != nullptr && safe->editRevision == revision)
        {
            if (showingEdit)
                safe->fitTakeTimeline();
            else
            {
                safe->combinedTakeZoomHistory.clear();
                safe->takeZoom = editedRange;
                safe->updateTakeZoomControls();
                safe->repaint(safe->timelineArea);
            }
        }
    });
    menu.addItem("Show separate backing and microphone lanes", take->hasBackingTrack || take->hasMicrophone,
        showAllTracks, [safe]
        {
            if (safe != nullptr)
            {
                safe->showAllTracks = !safe->showAllTracks;
                safe->preferences.setValue(showAllTakeTracksKey, safe->showAllTracks);
                safe->resized();
                safe->repaint();
            }
        });
    menu.addItem("Undo edit", !undoEdits.empty(), false, [safe]
    {
        if (safe != nullptr && !safe->undoEdits.empty())
            safe->applyTakeEdit(safe->undoEdits.back(), -1);
    });
    menu.addItem("Redo edit", !redoEdits.empty(), false, [safe]
    {
        if (safe != nullptr && !safe->redoEdits.empty())
            safe->applyTakeEdit(safe->redoEdits.back(), 1);
    });
    menu.addItem("Reset edits", takeEdit != TakeEdit {}, false, [safe] { if (safe != nullptr) safe->applyTakeEdit({}); });
}

void RecorderView::showTakeEditDialog()
{
    if (!take || readingEdit || writingEdit || Recorder::busy(recorder.state()))
        return;
    const auto rate = take->sampleRate;
    const auto seconds = [rate](std::int64_t frames) { return String(static_cast<double>(frames) / rate, 9); };
    auto* window = new StudioAlertWindow("Edit take", "These edits apply to playback and new exports.",
                                         juce::MessageBoxIconType::NoIcon, this);
    window->addTextEditor("start", seconds(takeEdit.start), "Start (seconds)");
    window->addTextEditor("end", takeEdit.end == 0 ? String {} : seconds(takeEdit.end), "End (seconds, blank for full length)");
    window->addTextEditor("fadeIn", seconds(takeEdit.fadeIn), "Fade in (seconds)");
    window->addTextEditor("fadeOut", seconds(takeEdit.fadeOut), "Fade out (seconds)");
    window->addTextEditor("gain", String(takeEdit.gainDb, 3), "Gain (dB)");
    window->addTextEditor("videoOffset", String(takeEdit.videoOffsetMs), "Video delay (ms, -1000 to +1000)");
    window->addButton("Save edit", 1, juce::KeyPress(juce::KeyPress::returnKey));
    window->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
    window->enterModalState(true, juce::ModalCallbackFunction::create(
        [safe = juce::Component::SafePointer<RecorderView>(this), dialog = juce::Component::SafePointer<StudioAlertWindow>(window),
         selected = *take](int result)
        {
            if (safe == nullptr || dialog == nullptr || result != 1 || !safe->take || safe->take->folder != selected.folder)
                return;
            const auto value = [&dialog](const char* field) { return readNumber(dialog->getTextEditorContents(field)); };
            const auto frames = [&](const char* field) -> std::int64_t
            {
                const auto time = value(field);
                return time && *time >= 0.0 && *time <= selected.seconds() + 0.000000001
                    ? std::llround(*time * selected.sampleRate) : -1;
            };
            const auto end = dialog->getTextEditorContents("end").trim().isEmpty() ? 0 : frames("end");
            const auto gain = value("gain").value_or(100.0);
            const auto offset = value("videoOffset").value_or(1001.0);
            const auto boundedOffset = std::abs(offset) <= 1000.0 ? juce::roundToInt(offset) : 1001;
            const TakeEdit edit { frames("start"), end, frames("fadeIn"), frames("fadeOut"), static_cast<float>(gain), boundedOffset,
                                  safe->takeEdit.trackGains };
            if (!edit.valid(selected.frames) || (end == 0 && dialog->getTextEditorContents("end").trim().isNotEmpty()))
                safe->showMessage("Check the trim range, fades, gain between -60 and +12 dB, and video delay within one second.");
            else
                safe->applyTakeEdit(edit);
        }), true);
}

void RecorderView::showTrackGainDialog()
{
    if (!take || readingEdit || writingEdit || Recorder::busy(recorder.state()))
        return;
    auto* window = new StudioAlertWindow("Take track gains", "Adjust each saved track from -60 to +12 dB.",
                                         juce::MessageBoxIconType::NoIcon, this);
    constexpr std::array names { "Dry DI", "Processed", "Backing", "Microphone", "Practice mix", "Camera microphone", "Input Gain DI" };
    const std::array available { take->hasDry, take->hasProcessed, take->hasBackingTrack, take->hasMicrophone, take->hasPracticeMix,
                                 take->hasCameraMicrophone, take->hasInputGainDI };
    for (std::size_t index = 0; index < names.size(); ++index)
        if (available[index])
            window->addTextEditor(names[index], String(takeEdit.trackGains[index], 3), names[index]);
    window->addButton("Save gains", 1, juce::KeyPress(juce::KeyPress::returnKey));
    window->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
    window->enterModalState(true, juce::ModalCallbackFunction::create(
        [safe = juce::Component::SafePointer<RecorderView>(this), dialog = juce::Component::SafePointer<StudioAlertWindow>(window),
         names, available, folder = take->folder](int result)
        {
            if (result != 1 || safe == nullptr || dialog == nullptr || !safe->take || safe->take->folder != folder)
                return;
            auto edit = safe->takeEdit;
            for (std::size_t index = 0; index < names.size(); ++index)
            {
                if (!available[index])
                    continue;
                const auto gain = readNumber(dialog->getTextEditorContents(names[index]));
                if (!gain || *gain < -60.0 || *gain > 12.0)
                {
                    safe->showMessage("Set track gains between -60 and +12 dB.");
                    return;
                }
                edit.trackGains[index] = static_cast<float>(*gain);
            }
            safe->applyTakeEdit(edit);
        }), true);
}

TakeTrack RecorderView::auditionTrack() const noexcept
{
    switch (auditionItem)
    {
        case dryItem: return TakeTrack::dry;
        case backingItem: return TakeTrack::backing;
        case microphoneItem: return TakeTrack::microphone;
        case cameraMicItem: return TakeTrack::cameraMicrophone;
        case inputGainItem: return TakeTrack::inputGainDI;
        case practiceMixItem: return TakeTrack::practiceMix;
        default: return TakeTrack::processed;
    }
}

void RecorderView::applyTakeEdit(const TakeEdit& edit, int historyStep)
{
    if (!take || readingEdit || writingEdit || Recorder::busy(recorder.state()) || edit == takeEdit)
        return;
    player.stop();
    writingEdit = true;
    fileJobs.addJob([safe = juce::Component::SafePointer<RecorderView>(this), selected = *take, edit, historyStep]
    {
        const auto result = saveTakeEdit(selected, edit);
        juce::MessageManager::callAsync([safe, selected, edit, historyStep, result]
        {
            if (safe == nullptr)
                return;
            safe->writingEdit = false;
            if (!safe->take || safe->take->folder != selected.folder)
                return;
            if (result.failed())
            {
                safe->showMessage(result.getErrorMessage());
                return;
            }
            if (historyStep < 0)
            {
                safe->redoEdits.push_back(safe->takeEdit);
                safe->undoEdits.pop_back();
            }
            else
            {
                if (safe->undoEdits.size() == 32)
                    safe->undoEdits.erase(safe->undoEdits.begin());
                safe->undoEdits.push_back(safe->takeEdit);
                if (historyStep > 0)
                    safe->redoEdits.pop_back();
                else
                    safe->redoEdits.clear();
            }
            safe->takeEdit = edit;
            safe->auditionPosition = static_cast<double>(edit.start) / selected.sampleRate;
            safe->showMessage("Take edit saved.");
            safe->repaint();
        });
    });
}

void RecorderView::loadSelectedEdit()
{
    const auto revision = ++editRevision;
    takeEdit = {};
    savedVideoAudio = VideoAudio::processed;
    savedVideoLatencySamples = 0;
    undoEdits.clear();
    redoEdits.clear();
    auditionPosition = 0.0;
    takeZoom.reset();
    takePanStart.reset();
    combinedTakeZoomHistory.clear();
    readingEdit = take.has_value();
    if (!take)
        return;
    fileJobs.addJob([safe = juce::Component::SafePointer<RecorderView>(this), selected = *take, revision]
    {
        TakeEdit edit;
        const auto result = loadTakeEdit(selected, edit);
        VideoTimeline timing;
        if (hasPerformanceVideoTimeline(selected.folder))
            static_cast<void>(readPerformanceVideoTimeline(selected.folder, timing));
        juce::MessageManager::callAsync([safe, edit, result, revision, rate = selected.sampleRate, audio = timing.audio,
                                         latency = timing.processedLatencySamples]
        {
            if (safe == nullptr || safe->editRevision != revision)
                return;
            safe->readingEdit = false;
            safe->savedVideoAudio = audio;
            safe->savedVideoLatencySamples = latency;
            if (result.failed())
                safe->showMessage(result.getErrorMessage());
            else
            {
                safe->takeEdit = edit;
                safe->auditionPosition = static_cast<double>(edit.start) / rate;
                safe->repaint();
            }
        });
    });
}

void RecorderView::requestTimelineThumbnails()
{
    const auto video = take && take->videoFile().existsAsFile() ? take->videoFile() : juce::File {};
    if (thumbnailSource == video)
        return;
    thumbnailSource = video;
    timelineThumbnails.clear();
    resized();
    repaint();
    if (thumbnailSource == juce::File {})
        return;
    fileJobs.addJob([safe = juce::Component::SafePointer<RecorderView>(this), video, length = take->seconds()]
    {
        auto images = makeTakeThumbnails(video, length, audioFileJobCancelled);
        juce::MessageManager::callAsync([safe, video, images = std::move(images)]() mutable
        {
            if (safe != nullptr && safe->thumbnailSource == video)
            {
                safe->timelineThumbnails = std::move(images);
                safe->resized();
                safe->repaint();
            }
        });
    });
}

void RecorderView::startVideoReview()
{
    if (!take || !take->videoFile().existsAsFile() || readingEdit || !showArrangement(false))
        return;
    player.stop();
    const auto soundtrack = (savedVideoAudio == VideoAudio::practiceMix && take->hasPracticeMix) || !take->hasProcessed
        ? practiceMixItem : processedItem;
    playbackSource.setSelectedId(soundtrack, juce::sendNotificationSync);
    reviewingVideo = true;
    previewExpanded = true;
    cameraFullscreen.setButtonText("Close preview");
    cameraFullscreen.setTitle("Close saved video preview");
    refreshCameraPreview();
    refreshVideoReview();
    resized();
    repaint();
    play.onClick();
}

void RecorderView::closeVideoReview()
{
    if (!reviewingVideo)
        return;
    player.stop();
    reviewingVideo = false;
    reviewFrame = {};
    displayedReviewFrame = -1;
    reviewWindows = {};
    reviewRequest = -1;
    ++reviewRevision;
    cameraFullscreen.setButtonText("Fullscreen");
    cameraFullscreen.setTitle("Show camera preview fullscreen");
    refreshCameraPreview();
    resized();
    repaint();
}

void RecorderView::refreshVideoReview()
{
    if (!reviewingVideo || !take || !previewExpanded || !isShowing())
        return;
    if (player.isPlaying())
        auditionPosition = player.position() + static_cast<double>(takeEdit.start) / take->sampleRate;
    const auto last = std::max(0.0, take->seconds() - 1.0 / takePreviewFps);
    const auto videoTime = std::clamp(auditionPosition - takeEdit.videoOffsetMs / 1000.0, 0.0, last);
    const auto frame = static_cast<int>(videoTime * takePreviewFps);
    const auto second = frame / takePreviewFps;
    const auto& window = reviewWindows[static_cast<std::size_t>(second) % reviewWindows.size()];
    if (window.second == second && window.frames.isValid() && frame != displayedReviewFrame)
    {
        const auto index = frame % takePreviewFps;
        reviewFrame = window.frames.getClippedImage({ (index % 4) * takePreviewWidth, (index / 4) * takePreviewHeight,
                                                     takePreviewWidth, takePreviewHeight });
        displayedReviewFrame = frame;
        repaint(cameraArea);
    }
    else if (window.second == second && !window.frames.isValid() && reviewFrame.isValid())
    {
        reviewFrame = {};
        displayedReviewFrame = -1;
        repaint(cameraArea);
    }
    if (reviewRequest >= 0)
        return;
    const auto request = window.second != second ? second : second + 1;
    if (request > static_cast<int>(last) || reviewWindows[static_cast<std::size_t>(request) % reviewWindows.size()].second == request)
        return;
    reviewRequest = request;
    fileJobs.addJob([safe = juce::Component::SafePointer<RecorderView>(this), file = take->videoFile(), request, revision = reviewRevision]
    {
        auto frames = decodeTakePreviewSecond(file, request, audioFileJobCancelled);
        juce::MessageManager::callAsync([safe, request, revision, frames = std::move(frames)]() mutable
        {
            if (safe == nullptr || revision != safe->reviewRevision)
                return;
            safe->reviewWindows[static_cast<std::size_t>(request) % safe->reviewWindows.size()] = { request, std::move(frames) };
            safe->reviewRequest = -1;
            safe->refreshVideoReview();
        });
    });
}

void RecorderView::showVideoMenu()
{
    if (readingCameras || readingCameraModes)
        return;
    readingCameras = true;
    videoButton.setEnabled(false);
    fileJobs.addJob([safe = juce::Component::SafePointer<RecorderView>(this)]
    {
        String diagnostic;
        auto cameras = availableVideoCameras(&diagnostic);
        juce::MessageManager::callAsync([safe, cameras = std::move(cameras), diagnostic = std::move(diagnostic)]
        {
            if (auto* view = safe.getComponent())
            {
                view->readingCameras = false;
                view->timerCallback();
                if (view->isShowing() && !Recorder::busy(view->recorder.state()))
                    view->showVideoMenu(cameras, diagnostic);
            }
        });
    });
}

void RecorderView::selectVideoCamera(const VideoCamera& camera, VideoAudio audio)
{
    const auto updateLabel = [camera, audio](RecorderView& view)
    {
        view.previewExpanded = true;
        view.videoButton.setButtonText("Video on");
        view.videoButton.setTitle("Video on. Performance video options");
        view.videoButton.setIcon(IconButton::Icon::video);
        view.videoButton.setTooltip(camera.name + (audio == VideoAudio::practiceMix ? " with practice mix" : " with processed guitar"));
        view.refreshCameraPreview();
        view.resized();
        view.repaint();
    };
    if (videoOptions && videoOptions->camera == camera.device)
    {
        videoOptions->audio = audio;
        updateLabel(*this);
        return;
    }
    if (!cameraPreview)
        cameraPreview = std::make_shared<CameraPreview>();
    readingCameraModes = true;
    videoButton.setButtonText(String::fromUTF8("Checking…"));
    videoButton.setTitle("Checking the selected camera");
    videoButton.setIcon(IconButton::Icon::video);
    timerCallback();
    fileJobs.addJob([safe = juce::Component::SafePointer<RecorderView>(this), preview = cameraPreview,
                     device = camera.device, audio, updateLabel]
    {
        auto modes = preview->findModes(device);
        juce::MessageManager::callAsync([safe, modes = std::move(modes), device, audio, updateLabel]() mutable
        {
            if (safe == nullptr)
                return;
            safe->readingCameraModes = false;
            safe->cameraModes = std::move(modes);
            safe->videoOptions = VideoOptions { device, audio };
            safe->videoOptions->mode = preferredCameraMode(safe->cameraModes);
            updateLabel(*safe);
        });
    });
}

void RecorderView::showCameraMicrophoneMenu()
{
    if (!videoOptions || readingCameras || readingCameraModes || Recorder::busy(recorder.state()))
        return;
    readingCameras = true;
    timerCallback();
    fileJobs.addJob([safe = juce::Component::SafePointer<RecorderView>(this)]
    {
        String diagnostic;
        auto inputs = availableCameraMicrophones(&diagnostic);
        juce::MessageManager::callAsync([safe, inputs = std::move(inputs), diagnostic = std::move(diagnostic)]
        {
            if (safe == nullptr)
                return;
            safe->readingCameras = false;
            safe->timerCallback();
            if (!safe->videoOptions || !safe->isShowing() || Recorder::busy(safe->recorder.state()))
                return;
            juce::PopupMenu menu;
            menu.addSectionHeader("Separate camera microphone stem");
            const auto add = [&](const String& label, const String& input)
            {
                menu.addItem(label, true, input == safe->videoOptions->microphone, [safe, input]
                {
                    if (safe != nullptr && safe->videoOptions && !Recorder::busy(safe->recorder.state()))
                        safe->videoOptions->microphone = input;
                });
            };
            add("Off", {});
            for (const auto& input : inputs)
                add(input.name, input.device);
            if (diagnostic.isNotEmpty())
                menu.addItem(1, diagnostic, false);
            menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(safe->videoButton).withDeletionCheck(*safe));
        });
    });
}

/// Present video controls for currently available devices and keep the preview mirror preference.
void RecorderView::showVideoMenu(const std::vector<VideoCamera>& cameras, const String& diagnostic)
{
    constexpr int off = 1, openVideo = 2, retryVideo = 3, reampVideo = 4, noCamera = 5, reampMix = 6, mirror = 7,
                  retryMicrophone = 8, reampWithMics = 9, firstCamera = 10;
    const auto reamp = auditionItem >= firstReampItem ? selectedAlternate() : juce::File {};
    juce::PopupMenu menu;
    menu.addItem(off, "Video off", true, !videoOptions);
    menu.addItem(mirror, "Mirror preview", true, mirrorCamera);
    if (videoOptions)
    {
        juce::PopupMenu modes;
        const juce::Component::SafePointer<RecorderView> safe(this);
        const auto add = [&](const String& label, const CameraMode& mode)
        {
            modes.addItem(label, true, videoOptions->mode == mode, [safe, mode]
            {
                if (safe != nullptr && safe->videoOptions && !Recorder::busy(safe->recorder.state()))
                {
                    safe->videoOptions->mode = mode;
                    safe->refreshCameraPreview();
                }
            });
        };
        add("Compatible mode", {});
        for (const auto& mode : cameraModes)
            add(String(mode.width) + " x " + String(mode.height) + " at " + String(mode.fps) + " fps", mode);
        menu.addSubMenu("Camera capture format", modes);
        juce::PopupMenu framing;
        const auto addFraming = [&](const char* label, VideoLayout layout)
        {
            framing.addItem(label, true, videoOptions->framing == layout, [safe, layout]
            {
                if (safe != nullptr && safe->videoOptions && !Recorder::busy(safe->recorder.state()))
                {
                    safe->videoOptions->framing = layout;
                    safe->repaint(safe->cameraArea);
                }
            });
        };
        addFraming("Camera framing", VideoLayout::original);
        addFraming("Landscape 16:9", VideoLayout::landscape);
        addFraming("Portrait 9:16", VideoLayout::portrait);
        addFraming("Square 1:1", VideoLayout::square);
        menu.addSubMenu("Video framing", framing);
        menu.addItem(String::fromUTF8(videoOptions->microphone.isEmpty() ? "Camera microphone off…" : "Camera microphone on…"), [safe]
        {
            if (safe != nullptr)
                safe->showCameraMicrophoneMenu();
        });
    }
    if (take && take->videoFile().existsAsFile())
    {
        menu.addItem(openVideo, "Open saved video");
        menu.addItem("Play saved video in Recorder", [safe = juce::Component::SafePointer<RecorderView>(this)]
        {
            if (safe != nullptr)
                safe->startVideoReview();
        });
        if (reamp.existsAsFile() && !readingEdit && !writingEdit)
        {
            menu.addItem(reampVideo, "Export video with selected reamp");
            if (take->hasBackingTrack)
                menu.addItem(reampMix, "Export video with reamp and backing");
            if (take->hasMicrophone || take->hasCameraMicrophone)
                menu.addItem(reampWithMics, take->hasBackingTrack ? "Export video with reamp, backing and microphones"
                                                                 : "Export video with reamp and microphones");
        }
    }
    else if (take && hasPerformanceVideoTimeline(take->folder))
        menu.addItem(retryVideo, "Retry video export");
    if (take && take->canRecoverCameraMicrophone)
        menu.addItem(retryMicrophone, "Recover camera microphone stem");
    menu.addSeparator();
    if (cameras.empty())
    {
        menu.addItem(noCamera, "No webcams available", false);
        if (diagnostic.isNotEmpty())
            menu.addItem(String::fromUTF8("Camera setup help…"), [safe = SafePointer<RecorderView>(this), diagnostic]
            {
                if (safe != nullptr)
                    juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::InfoIcon, "Camera setup", diagnostic, {}, safe.getComponent());
            });
    }
    for (std::size_t i = 0; i < cameras.size(); ++i)
    {
        const auto& camera = cameras[i];
        const auto selected = videoOptions && videoOptions->camera == camera.device;
        const auto id = firstCamera + 2 * static_cast<int>(i);
        juce::PopupMenu audio;
        audio.addItem(id, "Processed guitar", true, selected && videoOptions->audio == VideoAudio::processed);
        audio.addItem(id + 1, "Practice mix", true, selected && videoOptions->audio == VideoAudio::practiceMix);
        menu.addSubMenu(camera.name, audio, true, nullptr, selected);
    }
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(videoButton),
        [safe = juce::Component::SafePointer<RecorderView>(this), cameras, reamp](int choice)
        {
            if (safe == nullptr || choice == 0 || Recorder::busy(safe->recorder.state()))
                return;
            if (choice == mirror)
            {
                safe->mirrorCamera = !safe->mirrorCamera;
                safe->preferences.setValue(mirrorCameraKey, safe->mirrorCamera);
                safe->repaint(safe->cameraArea);
                return;
            }
            if (choice == openVideo)
            {
                if (safe->take && !safe->take->videoFile().startAsProcess())
                    safe->showMessage("Could not open Performance.mp4.");
                return;
            }
            if (choice == retryMicrophone)
            {
                safe->player.stop();
                if (safe->take && safe->recorder.retryCameraMicrophone(*safe->take))
                {
                    safe->exportingSavedVideo = true;
                    safe->displayedState.reset();
                    safe->timerCallback();
                }
                else
                    safe->showMessage("Could not recover the camera microphone stem.");
                return;
            }
            if (choice == retryVideo || choice == reampVideo || choice == reampMix || choice == reampWithMics)
            {
                safe->player.stop();
                const auto withMics = choice == reampWithMics && safe->take.has_value();
                const auto backingLevel = choice == reampMix || (withMics && safe->take->hasBackingTrack)
                    ? std::optional { safe->practice.backingLevel() } : std::nullopt;
                const auto micLevel = withMics && safe->take->hasMicrophone
                    ? std::optional { safe->practice.mixerSettings(PracticeSession::MixerChannel::microphone).level } : std::nullopt;
                const auto cameraLevel = withMics && safe->take->hasCameraMicrophone ? std::optional { 0.0f } : std::nullopt;
                const auto started = safe->take && (choice == retryVideo ? safe->recorder.retryVideoExport(*safe->take)
                    : safe->recorder.exportReampedVideo(*safe->take, reamp, backingLevel, micLevel, cameraLevel));
                if (started)
                {
                    safe->exportingSavedVideo = true;
                    safe->displayedState.reset();
                    safe->timerCallback();
                }
                else
                    safe->showMessage("Could not start the video export.");
                return;
            }
            if (choice == off)
            {
                safe->videoOptions.reset();
                safe->cameraModes.clear();
                safe->videoButton.setButtonText("Video off");
                safe->videoButton.setTitle("Video off. Performance video options");
                safe->videoButton.setIcon(IconButton::Icon::videoOff);
                safe->videoButton.setTooltip("Choose a webcam and soundtrack for performance takes");
                safe->refreshCameraPreview();
                safe->resized();
                safe->repaint();
                return;
            }
            if (choice < firstCamera)
                return;
            const auto camera = static_cast<std::size_t>((choice - firstCamera) / 2);
            if (camera >= cameras.size())
                return;
            const auto practiceMix = (choice - firstCamera) % 2 != 0;
            safe->selectVideoCamera(cameras[camera], practiceMix ? VideoAudio::practiceMix : VideoAudio::processed);
        });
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
                    self->preferences.setValue("destination", chosen.getFullPathName());
                    self->requestTakeScan();
                }
            }
        });
}

void RecorderView::showTakeActions()
{
    const juce::Component::SafePointer<RecorderView> safe(this);
    juce::PopupMenu menu;
    menu.addItem("Refresh saved takes", !scanning, false, [safe] { if (safe != nullptr) safe->requestTakeScan(); });
    if (take)
    {
        menu.addItem("Show take files", [file = take->folder] { file.startAsProcess(); });
        const auto editable = !writingOutput && !readingEdit && !writingEdit && !Recorder::busy(recorder.state());
        menu.addItem("Rename take...", editable, false, [safe, selected = *take] { if (safe) safe->renameTake(selected); });
        menu.addItem("Duplicate take", editable, false, [safe, selected = *take]
        {
            if (safe)
                safe->editSavedTake([selected, folder = safe->destination] { return duplicateSavedTake(selected, folder); }, "Take duplicated");
        });
        const auto inProject = take->folder.getParentDirectory().getParentDirectory().getChildFile("project.json").exists();
        menu.addItem("Move take to Trash...", editable && !inProject, false,
            [safe, selected = *take] { if (safe) safe->trashTake(selected); });
    }
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&takeActions).withDeletionCheck(*this));
}

void RecorderView::renameTake(Recorder::Take selected)
{
    auto* dialog = new StudioAlertWindow("Rename take", {}, juce::MessageBoxIconType::NoIcon, this);
    dialog->addTextEditor("name", selected.displayName(), "Take name");
    dialog->addButton("Rename", 1, juce::KeyPress(juce::KeyPress::returnKey));
    dialog->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
    dialog->enterModalState(true, juce::ModalCallbackFunction::create(
        [safe = juce::Component::SafePointer(this), selected = std::move(selected), dialog](int result)
        {
            if (!safe || result != 1)
                return;
            safe->editSavedTake([selected, name = dialog->getTextEditorContents("name")]
            {
                return TakeFileResult { renameSavedTake(selected, name), selected.folder };
            }, "Take renamed");
        }), true);
}

void RecorderView::trashTake(Recorder::Take selected)
{
    auto* dialog = new StudioAlertWindow("Move take to Trash", "Move " + selected.displayName() + " to Trash?",
                                         juce::MessageBoxIconType::QuestionIcon, this);
    dialog->addDestructiveButton("Move to Trash", 1);
    dialog->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
    dialog->enterModalState(true, juce::ModalCallbackFunction::create(
        [safe = juce::Component::SafePointer(this), selected = std::move(selected)](int result)
        {
            if (!safe || result != 1 || Recorder::busy(safe->recorder.state())
                || safe->writingOutput || safe->readingEdit || safe->writingEdit)
                return;
            safe->setTake(std::nullopt);
            safe->editSavedTake([selected]
            {
                const auto& folder = selected.folder;
                if (folder.isSymbolicLink() || !folder.isDirectory()
                    || folder.getParentDirectory().getParentDirectory().getChildFile("project.json").exists())
                    return TakeFileResult { juce::Result::fail("The recording is unavailable or belongs to a project."), {} };
                return TakeFileResult { folder.moveToTrash() ? juce::Result::ok() : juce::Result::fail("Could not move the take to Trash."), {} };
            }, "Take moved to Trash");
        }), true);
}

void RecorderView::editSavedTake(std::function<TakeFileResult()> edit, juce::String success)
{
    if (writingOutput || readingEdit || writingEdit || Recorder::busy(recorder.state()))
        return;
    writingOutput = true;
    fileJobs.addJob([safe = juce::Component::SafePointer(this), edit = std::move(edit), success = std::move(success)]
    {
        const auto result = edit();
        juce::MessageManager::callAsync([safe, result, success]
        {
            if (!safe)
                return;
            safe->writingOutput = false;
            if (result.status.wasOk() && result.folder.getParentDirectory() == safe->destination)
                safe->pendingSelection = result.folder;
            safe->requestTakeScan();
            safe->showMessage(result.status.wasOk() ? success : result.status.getErrorMessage());
        });
    });
}

void RecorderView::showExportMenu()
{
    const juce::Component::SafePointer<RecorderView> safe(this);
    juce::PopupMenu menu;
    menu.setLookAndFeel(&getLookAndFeel());
    if (take && !readingEdit && !writingEdit && !Recorder::busy(recorder.state()))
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
            FormatChoice { "WAV 32-bit float", TakeExportFormat::wav, 32 },
            FormatChoice { "FLAC 24-bit", TakeExportFormat::flac, 24 },
            FormatChoice { "FLAC 16-bit", TakeExportFormat::flac, 16 },
            FormatChoice { "MP3", TakeExportFormat::mp3, 0 }
        };
        const auto addFormats = [&](const char* title, TakeStems stems)
        {
            juce::PopupMenu submenu;
            for (const auto& choice : formatsToOffer)
            {
                const TakeExportOptions options { stems, choice.format, choice.bits, takeEdit };
                submenu.addItem(choice.name, [safe, selected = *take, options]
                {
                    if (auto* self = safe.getComponent())
                        self->chooseOutputFolder(selected.folder, OutputAction::exportStems,
                            [selected, options](const juce::File& directory, const ExportControl& control)
                            {
                                return exportTake(selected, directory, options, control);
                            });
                });
            }
            menu.addSubMenu(title, submenu);
        };
        if (take->hasDry && take->hasProcessed)
            addFormats("Both stems", TakeStems::both);
        if (take->hasDry)
            addFormats("Dry DI", TakeStems::dry);
        if (take->hasProcessed)
            addFormats("Processed", TakeStems::processed);
        if (take->hasBackingTrack)
            addFormats("Backing track", TakeStems::backing);
        if (take->hasPracticeMix)
            addFormats("Practice mix", TakeStems::practiceMix);
        if (take->hasMicrophone)
            addFormats("Microphone", TakeStems::microphone);
        if (take->hasCameraMicrophone)
            addFormats("Camera microphone", TakeStems::cameraMicrophone);
        if (take->hasInputGainDI)
            addFormats("Input Gain DI", TakeStems::inputGainDI);
        if (take->videoFile().existsAsFile())
        {
            juce::PopupMenu video;
            const auto addPreset = [&](const char* name, VideoLayout layout)
            {
                video.addItem(name, [safe, selected = *take, name, layout]
                {
                    if (auto* view = safe.getComponent())
                        view->chooseVideoOutput(selected, VideoDelivery { .layout = layout }, name);
                });
            };
            addPreset("Original quality", VideoLayout::original);
            addPreset("YouTube landscape", VideoLayout::landscape);
            addPreset("YouTube Shorts", VideoLayout::portrait);
            addPreset("Facebook Reels", VideoLayout::portrait);
            addPreset("Instagram Reels", VideoLayout::portrait);
            addPreset("TikTok", VideoLayout::portrait);
            video.addItem(String::fromUTF8("Custom video…"), [safe, selected = *take]
            {
                if (auto* view = safe.getComponent())
                    view->showCustomVideoExport(selected);
            });
            menu.addSubMenu("Performance video", video);
        }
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

void RecorderView::showCustomVideoExport(Recorder::Take selected)
{
    if (writingOutput || Recorder::busy(recorder.state()))
        return;
    writingOutput = true;
    timerCallback();
    fileJobs.addJob([safe = juce::Component::SafePointer<RecorderView>(this), selected]
    {
        VideoDelivery previous { .layout = VideoLayout::landscape };
        const auto result = readVideoDeliverySettings(selected.folder, previous);
        juce::MessageManager::callAsync([safe, selected, previous, result]
        {
            if (safe == nullptr)
                return;
            safe->writingOutput = false;
            safe->timerCallback();
            if (!safe->take || safe->take->folder != selected.folder || Recorder::busy(safe->recorder.state()))
                return;
            if (result.failed())
                safe->showMessage(result.getErrorMessage());
            safe->showCustomVideoExport(selected, previous);
        });
    });
}

void RecorderView::showCustomVideoExport(Recorder::Take selected, const VideoDelivery& previous)
{
    static constexpr std::array layouts { VideoLayout::landscape, VideoLayout::portrait, VideoLayout::square };
    static constexpr std::array resolutions { 720, 1080, 1440, 2160 };
    static constexpr std::array frameRates { 24, 30, 60 };
    static constexpr std::array qualities { 16, 20, 28 }, sampleRates { 44100, 48000, 96000 }, bitrates { 128, 192, 320 };
    auto* window = new StudioAlertWindow("Custom video export", "The selected format is applied to your saved MP4.",
                                         juce::MessageBoxIconType::NoIcon, this);
    const auto add = [window](const char* key, const char* label, const juce::StringArray& choices,
                              const auto& values, auto previousValue, int defaultIndex = 1)
    {
        const auto found = std::find(values.begin(), values.end(), previousValue);
        window->addComboBox(key, choices, label);
        window->getComboBoxComponent(key)->setSelectedItemIndex(found == values.end() ? defaultIndex : static_cast<int>(found - values.begin()));
    };
    add("layout", "Layout", { "Landscape 16:9", "Portrait 9:16", "Square 1:1" }, layouts, previous.layout, 0);
    add("resolution", "Short edge", { "720 px", "1080 px", "1440 px", "2160 px" }, resolutions, previous.resolution);
    add("fps", "Frame rate", { "24 fps", "30 fps", "60 fps" }, frameRates, previous.frameRate);
    add("quality", "Video quality", { "High", "Standard", "Small file" }, qualities, previous.quality);
    add("audioRate", "Audio sample rate", { "44.1 kHz", "48 kHz", "96 kHz" }, sampleRates, previous.sampleRate);
    add("audioBitrate", "Audio bitrate", { "128 kbps", "192 kbps", "320 kbps" }, bitrates, previous.audioBitrate);
    window->addButton("Continue", 1, juce::KeyPress(juce::KeyPress::returnKey));
    window->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
    window->enterModalState(true, juce::ModalCallbackFunction::create(
        [safe = juce::Component::SafePointer<RecorderView>(this),
         dialog = juce::Component::SafePointer<StudioAlertWindow>(window), selected = std::move(selected),
         preferHardware = previous.preferHardware](int result)
        {
            if (safe == nullptr || dialog == nullptr || result != 1)
                return;
            const auto choice = [&dialog](const char* key) { return dialog->getComboBoxComponent(key)->getSelectedItemIndex(); };
            safe->chooseVideoOutput(selected, { .layout = layouts[choice("layout")], .resolution = resolutions[choice("resolution")],
                .frameRate = frameRates[choice("fps")], .quality = qualities[choice("quality")], .sampleRate = sampleRates[choice("audioRate")],
                .audioBitrate = bitrates[choice("audioBitrate")], .preferHardware = preferHardware }, "Custom video");
        }), true);
}

void RecorderView::chooseVideoOutput(const Recorder::Take& selected, const VideoDelivery& settings, const String& name)
{
    if (writingOutput || Recorder::busy(recorder.state()))
        return;
    writingOutput = true;
    auto delivery = settings;
    delivery.edit = takeEdit.forTrack(savedVideoAudio == VideoAudio::practiceMix ? TakeTrack::practiceMix : TakeTrack::processed);
    timerCallback();
    const auto suggested = selected.folder.getNonexistentChildFile("Performance - " + name, ".mp4");
    outputChooser = std::make_unique<juce::FileChooser>("Save performance video", suggested, "*.mp4", true, false, this);
    outputChooser->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles,
        [safe = juce::Component::SafePointer<RecorderView>(this), selected, delivery](const juce::FileChooser& chooser)
        {
            if (safe == nullptr)
                return;
            safe->writingOutput = false;
            const auto chosen = chooser.getResult();
            if (chosen != juce::File {})
            {
                const auto output = chosen.hasFileExtension("mp4") ? chosen : chosen.withFileExtension(".mp4");
                if (output.exists())
                    safe->pendingOutputNotice = "Choose a new MP4 filename. " + output.getFileName() + " already exists.";
                else if (safe->recorder.deliverVideo(selected, output, delivery))
                {
                    safe->player.stop();
                    safe->exportingSavedVideo = true;
                    safe->displayedState.reset();
                }
                else
                    safe->pendingOutputNotice = "Could not start the video export.";
            }
            safe->timerCallback();
        });
}

void RecorderView::showReampMenu()
{
    if (!take || writingOutput || Recorder::busy(recorder.state()))
        return;
    const auto rig = take->rigFile();
    if (!rig.existsAsFile())
    {
        startReamp();
        return;
    }
    const juce::Component::SafePointer<RecorderView> safe(this);
    juce::PopupMenu menu;
    menu.addItem(String::fromUTF8("Render through current rig…"), [safe]
    {
        if (auto* view = safe.getComponent())
            view->startReamp();
    });
    if (take->automationFile().existsAsFile())
        menu.addItem(String::fromUTF8("Render with recorded rig changes…"), [safe]
        {
            if (auto* view = safe.getComponent())
                view->startReamp(true);
        });
    menu.addItem("Restore rig saved with take", [safe, rig]
    {
        if (auto* view = safe.getComponent())
        {
            if (Recorder::busy(view->recorder.state()))
                return;
            view->showMessage(view->processor.importPresetFile(rig) ? "The take's starting rig is active."
                                                                   : "Could not restore the take's rig.");
        }
    });
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(reampButton).withDeletionCheck(*this));
}

void RecorderView::startReamp(bool replayAutomation)
{
    if (!take || writingOutput || Recorder::busy(recorder.state()))
        return;

    if (replayAutomation)
    {
        const auto selected = *take;
        writingOutput = true;
        showMessage("Reading the take's original rig...");
        timerCallback();
        fileJobs.addJob([safe = juce::Component::SafePointer(this), selected]
        {
            juce::MemoryBlock state;
            const auto result = readRigSnapshot(selected.rigFile(), state);
            juce::MessageManager::callAsync([safe, selected, state = std::move(state), result]
            {
                if (!safe)
                    return;
                safe->writingOutput = false;
                if (result.failed())
                    safe->showMessage(result.getErrorMessage());
                else if (Recorder::busy(safe->recorder.state()))
                    safe->showMessage("Finish the current recording before reamping.");
                else if (auto rig = safe->processor.decodeReampRig(state, true))
                {
                    safe->chooseOutputFolder(selected.folder, OutputAction::reamp,
                        [selected, rig = std::move(*rig)](const juce::File& directory, const ExportControl& control)
                        {
                            return reampTake(selected, directory, rig, true, true, control);
                        });
                }
                else
                    safe->showMessage("The take's original rig is incompatible.");
                safe->timerCallback();
            });
        });
        return;
    }

    try
    {
        auto rig = processor.snapshotReampRig();
        chooseOutputFolder(take->folder, OutputAction::reamp,
            [selected = *take, rig = std::move(rig)](const juce::File& directory, const ExportControl& control)
            {
                return reampTake(selected, directory, rig, false, true, control);
            });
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
            button.setButtonText(reamping ? "Cancel reamp" : "Cancel export");
            self->audioExport = std::make_shared<AudioExportState>(action);
            button.setTooltip(reamping ? "Cancel this reamp and keep the original take" : "Cancel this audio export and keep the original take");
            self->timerCallback();
            self->fileJobs.addJob([safe, directory, action, takeFolder, job, state = self->audioExport]
            {
                const auto result = [&]() -> TakeFileResult
                {
                    try
                    {
                        ExportControl control;
                        if (state)
                        {
                            control.canceled = [&] { return state->cancelRequested.load(std::memory_order_relaxed); };
                            control.progress = [&](float progress) { state->progress.store(progress, std::memory_order_relaxed); };
                        }
                        return job(directory, control);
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
    audioExport.reset();
    const auto reamping = action == OutputAction::reamp;
    auto& button = reamping ? reampButton : exportButton;
    button.setButtonText(String::fromUTF8(reamping ? "Reamp…" : "Export…"));
    button.setTooltip(reamping ? "Render the saved guitar DI through a rig" : "Export audio stems or deliver a saved performance video");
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
    else if (result.status.getErrorMessage() == "Export canceled." || result.status.getErrorMessage() == "Reamp canceled.")
        pendingOutputNotice = result.status.getErrorMessage();
    else
        pendingOutputNotice = String(reamping ? "Reamp failed. " : "Export failed. ") + result.status.getErrorMessage();
    timerCallback();
}

void RecorderView::requestTakeScan()
{
    takeChoice.setTextWhenNothingSelected(String::fromUTF8("Reading saved takes…"));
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
        takeChoice.addItem(entry.displayName() + String::fromUTF8("  ·  ") + transportTime(entry.seconds()), index + 1);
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
        closeVideoReview();
        player.stop();
        reampVersions.clear();
        reampTails.clear();
        pendingReampSelection = juce::File {};
    }
    take = std::move(selected);
    takeChoice.setTooltip(take ? take->folder.getFileName() : "Choose a saved take");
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
    {
        rebuildAuditionChoices({});
        loadSelectedEdit();
        backingWave.clear();
        microphoneWave.clear();
        if (take && take->hasBackingTrack)
            backingWave.setSource(new juce::FileInputSource(take->backingFile(), true));
        if (take && take->hasMicrophone)
            microphoneWave.setSource(new juce::FileInputSource(take->microphoneFile(), true));
        resized();
    }
    requestTimelineThumbnails();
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
                            view->pendingOutputNotice = "Choose a reamped WAV with this take's sample rate and a whole-second tail of 4 to 90 seconds.";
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
        std::vector<int> tails;
        for (const auto& file : versions)
            tails.push_back(savedReampTailSeconds(selection, file));
        if (audioFileJobCancelled())
            return;
        juce::MessageManager::callAsync([safe, versions = std::move(versions), tails = std::move(tails), revision]() mutable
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
                self->reampTails = std::move(tails);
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
    if (!take || take->hasDry)
        playbackSource.addItem("Dry DI", dryItem);
    if (!take || take->hasProcessed)
        playbackSource.addItem("Processed", processedItem);
    auditionItem = take && (!take->hasProcessed || (take->hasDry && preferred == take->dryFile())) ? dryItem : processedItem;
    if (take && take->hasPracticeMix)
    {
        playbackSource.addItem("Practice mix", practiceMixItem);
        if (preferred == take->practiceMixFile())
            auditionItem = practiceMixItem;
    }
    if (take && take->hasBackingTrack)
    {
        playbackSource.addItem("Backing track", backingItem);
        if (preferred == take->backingFile())
            auditionItem = backingItem;
    }
    if (take && take->hasMicrophone)
    {
        playbackSource.addItem("Microphone", microphoneItem);
        if (preferred == take->microphoneFile())
            auditionItem = microphoneItem;
    }
    if (take && take->hasCameraMicrophone)
    {
        playbackSource.addItem("Camera microphone", cameraMicItem);
        if (preferred == take->cameraMicrophoneFile())
            auditionItem = cameraMicItem;
    }
    if (take && take->hasInputGainDI)
    {
        playbackSource.addItem("Input Gain DI", inputGainItem);
        if (preferred == take->inputGainFile())
            auditionItem = inputGainItem;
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

double RecorderView::selectedTailSeconds() const noexcept
{
    const auto index = static_cast<std::size_t>(auditionItem - firstReampItem);
    return index < reampTails.size() ? reampTails[index] : 0.0;
}

juce::File RecorderView::selectedAlternate() const
{
    if (auditionItem == practiceMixItem && take && take->hasPracticeMix)
        return take->practiceMixFile();
    if (auditionItem == backingItem && take && take->hasBackingTrack)
        return take->backingFile();
    if (auditionItem == microphoneItem && take && take->hasMicrophone)
        return take->microphoneFile();
    if (auditionItem == cameraMicItem && take && take->hasCameraMicrophone)
        return take->cameraMicrophoneFile();
    if (auditionItem == inputGainItem && take && take->hasInputGainDI)
        return take->inputGainFile();
    const auto index = auditionItem - firstReampItem;
    if (index >= 0 && static_cast<std::size_t>(index) < reampVersions.size())
        return reampVersions[static_cast<std::size_t>(index)];
    return {};
}

juce::File RecorderView::auditionFile() const
{
    if (!take)
        return {};
    if (auditionItem == practiceMixItem || auditionItem == backingItem || auditionItem == microphoneItem
        || auditionItem == cameraMicItem || auditionItem == inputGainItem || auditionItem >= firstReampItem)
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

void RecorderView::updateMidiSession()
{
    const auto active = isShowing();
    processor.standaloneMidiSwitches()->setRecorderEnabled(active);
    if (active && !isTimerRunning(midiTimer))
        startTimer(midiTimer, 1000 / 120);
    else if (!active)
        stopTimer(midiTimer);
}

juce::PopupMenu RecorderView::midiMenu()
{
    auto& switches = *processor.standaloneMidiSwitches();
    juce::PopupMenu menu;
    for (const auto& [action, title] : recorderMidiActions)
    {
        juce::PopupMenu options;
        addMidiLearnActions(options, switches, action, *this);
        const auto binding = switches.binding(action);
        const juce::String label = binding.kind == MidiSwitches::Kind::none ? juce::String(title)
            : juce::String(title) + " (" + midiBindingText(binding) + ")";
        menu.addSubMenu(label, options);
    }
    return menu;
}

void RecorderView::stepSavedTake(int direction)
{
    if (!takeChoice.isEnabled())
        return;
    const auto index = takeChoice.getSelectedItemIndex() + direction;
    if (index >= 0 && index < takeChoice.getNumItems())
        takeChoice.setSelectedItemIndex(index, juce::sendNotificationSync);
}

void RecorderView::processMidiActions()
{
    updateMidiSession();
    if (!isShowing())
        return;
    auto& switches = *processor.standaloneMidiSwitches();
    for (int i = 0; i < 4; ++i)
    {
        const auto action = switches.takeRecorderAction();
        if (!action)
            break;
        // Discard queued controls while a text editor or modal dialog owns focus.
        if (recorderCommandsBlocked(*this))
            continue;
        switch (action->target)
        {
            case MidiTarget::recorderRecord: invokeRecorderControl(record); break;
            case MidiTarget::recorderPlay: invokeRecorderControl(play); break;
            case MidiTarget::recorderPause: invokeRecorderControl(pause); break;
            case MidiTarget::recorderStop: invokeRecorderControl(stop); break;
            case MidiTarget::recorderLoop:
                if (arrangementVisible)
                    projects->toggleLoopPlayback();
                else
                    backing.toggleBackingLoop();
                break;
            case MidiTarget::recorderArm:
                if (arrangementVisible)
                {
                    projects->toggleSelectedTrackArm();
                    timerCallback();
                }
                break;
            case MidiTarget::recorderPreviousTake:
            case MidiTarget::recorderNextTake:
                if (arrangementVisible)
                    projects->stepLoopPass(action->target == MidiTarget::recorderPreviousTake ? -1 : 1);
                else
                    stepSavedTake(action->target == MidiTarget::recorderPreviousTake ? 1 : -1);
                break;
            case MidiTarget::recorderKeep:
            case MidiTarget::recorderFavorite:
            case MidiTarget::recorderRetry:
            case MidiTarget::recorderMarker:
                if (!arrangementVisible)
                    showMessage("Open Arrangement for project footswitches.");
                else if (action->target == MidiTarget::recorderMarker)
                    projects->dropMarker();
                else if (action->target == MidiTarget::recorderRetry)
                    projects->retryLoop();
                else
                    projects->rateTake(action->target == MidiTarget::recorderKeep ? ProjectClip::Review::keep : ProjectClip::Review::favorite);
                break;
            case MidiTarget::recorderMetronome:
            {
                auto& click = practice.metronome();
                click.setEnabled(!click.isEnabled());
                showMessage(click.isEnabled() ? "Metronome on" : "Metronome off");
                break;
            }
            case MidiTarget::recorderTapTempo:
                if (arrangementVisible && projects->hasProject())
                    projects->tapProjectTempo(action->tapTimeMs);
                else
                    processor.tapLocalTempo(action->tapTimeMs);
                break;
            default: break;
        }
    }
}

void RecorderView::timerCallback(int id)
{
    if (id == cameraTimer)
        updateCameraFrame();
    else if (id == midiTimer)
        processMidiActions();
    else
        timerCallback();
}

void RecorderView::timerCallback()
{
    updateMidiSession();
    const auto learning = MidiSwitches::isRecorderAction(processor.standaloneMidiSwitches()->learning());
    captureSettings.setToggleState(learning, juce::dontSendNotification);
    captureSettings.setTooltip(learning ? "MIDI Learn is active. Press the footswitch to assign it."
                                       : "Recorder capture settings and MIDI footswitches");
    refreshCameraPreview();
    projects->tick();
    const auto projectTransport = arrangementVisible;
    const auto transport = projects->transport();
    const auto canSwitch = projects->canSwitchTimeline() && !writingEdit;
    arrangementTab.setEnabled(canSwitch || arrangementVisible);
    reviewTab.setEnabled(canSwitch || !arrangementVisible);
    arrangementTab.setToggleState(arrangementVisible, juce::dontSendNotification);
    reviewTab.setToggleState(!arrangementVisible, juce::dontSendNotification);
    const auto mixerOpen = projectTransport && projects->isMixerOpen();
    mixerButton.setToggleState(mixerOpen, juce::dontSendNotification);
    mixerButton.setTooltip(mixerOpen ? "Hide the project mixer" : projectTransport ? "Show the project mixer" : "Open the performance mixer");
    mixerButton.setEnabled(!projectTransport || projects->hasProject());
    record.setTooltip(projectTransport ? (projects->hasProject() ? "Record on armed project tracks" : "Start and record a new multitrack session")
                                       : "Record a performance take");
    play.setTitle(projectTransport ? "Play project" : "Play saved take");
    play.setTooltip(projectTransport ? "Play the project from its playhead" : "Play the selected track from this take");
    refreshVideoReview();
    const auto state = recorder.state();
    const auto active = Recorder::busy(state);
    const auto countingIn = state == Recorder::State::countingIn;
    const auto exportingVideo = state == Recorder::State::exportingVideo;
    const auto cancelingVideo = exportingVideo && recorder.isCancelingVideoExport();
    const auto playing = player.isPlaying();
    const auto canMove = projectTransport ? projects->canMovePlayhead()
                                          : take.has_value() && !active && !readingEdit && !writingEdit;
    goToStart.setEnabled(canMove);
    goToEnd.setEnabled(canMove);
    const auto ready = recorder.ready();
    const auto videoActive = recorder.isCapturingVideo();
    if (state != displayedState || ready != displayedReady || videoActive != displayedVideoActive)
    {
        displayedState = state;
        displayedReady = ready;
        displayedVideoActive = videoActive;
        if (!projectTransport)
        {
            switch (state)
            {
                case Recorder::State::opening:
                    showMessage(String::fromUTF8(videoOptions ? "Opening camera and take files…" : "Opening take files…"));
                    break;
                case Recorder::State::countingIn: break;
                case Recorder::State::exportingVideo: break;
                case Recorder::State::recording:
                    if (videoActive)
                        showMessage("Recording video and guitar");
                    else if (videoOptions)
                        showMessage("Camera unavailable. Recording audio only.");
                    else
                        showMessage(savePracticeMix ? "Recording guitar and practice mix" : "Recording guitar");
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
                default: break;
            }
        }
    }
    if (Recorder::finalizingTake(state) && !projectTransport)
    {
        const auto canceling = state == Recorder::State::stopping && recorder.elapsedSeconds() == 0.0;
        const auto message = canceling ? String::fromUTF8("Canceling take…") : String(Recorder::saveStageText(recorder.saveStage()));
        if (status.getText() != message)
            showMessage(message);
    }
    if (countingIn && !projectTransport)
    {
        const auto beats = recorder.countInBeatsRemaining();
        showMessage(String::fromUTF8("Count-in · ") + String(beats) + (beats == 1 ? " beat left" : " beats left"));
    }
    if (exportingVideo)
    {
        const auto percent = static_cast<int>(recorder.videoExportProgress() * 100.0f);
        const auto message = cancelingVideo ? String::fromUTF8("Canceling video export…")
                                           : "Exporting video " + String(percent) + "%";
        if (status.getText() != message)
            showMessage(message);
    }
    if (active && !projectTransport && !exportingSavedVideo && isShowing())
        recorder.copyWaveformTo(liveWaveform);
    if (!active)
    {
        if (exportingSavedVideo)
        {
            requestTimelineThumbnails();
            if (take && !take->hasCameraMicrophone && take->cameraMicrophoneFile().existsAsFile())
            {
                pendingSelection = take->folder;
                requestTakeScan();
            }
        }
        exportingSavedVideo = false;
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
    const auto imported = practice.importStatus();
    const auto hasBacking = imported.file != juce::File {};
    if (hasBacking && imported.file != rememberedBacking)
    {
        rememberedBacking = imported.file;
        preferences.setValue("backingFile", rememberedBacking.getFullPathName());
    }
    const auto live = showsLiveTimeline();
    if (displayedLiveTimeline != live)
    {
        combinedTakeZoomHistory.clear();
        takePanStart.reset();
        displayedLiveTimeline = live;
        resized();
        repaint();
    }
    backing.setRecorderControlsEnabled(!active && !updatingBacking,
                                       hasBacking && !updatingBacking && canSwitch && projects->canAddBacking());
    videoButton.setToggleState(videoOptions.has_value() || reviewingVideo, juce::dontSendNotification);
    videoButton.setIcon(videoOptions || reviewingVideo || readingCameraModes ? IconButton::Icon::video : IconButton::Icon::videoOff);
    videoButton.setEnabled(!active && !readingCameras && !readingCameraModes);
    captureSettings.setEnabled(!readingCaptureSettings);
    takeActions.setEnabled(!active);
    takeChoice.setEnabled(canSwitch && !writingOutput && !savedTakes.empty());
    playbackSource.setEnabled(take.has_value() && !active && !playing);
    timelineButton.setEnabled(take.has_value() || live);
    addTakeToArrangement.setEnabled(!projectTransport && take.has_value() && projects->hasProject() && canSwitch
                                   && !readingEdit && !writingOutput && auditionFile() != juce::File {});
    if (projectTransport && !exportingVideo && displayedProjectNotice != transport.notice)
    {
        displayedProjectNotice = transport.notice;
        showMessage(transport.notice);
    }
    if (!active && pendingOutputNotice.isNotEmpty())
        showMessage(std::exchange(pendingOutputNotice, {}));
    const auto cancelingAudioExport = audioExport && audioExport->cancelRequested.load(std::memory_order_relaxed);
    const auto reamping = audioExport && audioExport->action == OutputAction::reamp;
    if (!active && audioExport)
    {
        const auto percent = static_cast<int>(audioExport->progress.load(std::memory_order_relaxed) * 100.0f);
        const auto message = cancelingAudioExport ? (reamping ? "Canceling reamp..." : "Canceling audio export...")
            : (reamping ? "Reamping DI " : "Exporting audio ") + String(percent) + "%";
        if (status.getText() != message)
            showMessage(message);
    }
    reampButton.setEnabled(reamping ? !cancelingAudioExport : !writingOutput && take && take->hasDry && !active);
    exportButton.setEnabled(audioExport ? !reamping && !cancelingAudioExport
        : !writingOutput && !readingEdit && !writingEdit && ((take.has_value() && !active)
            || lastExport != juce::File {} || lastReamp != juce::File {}));
    if (projectTransport && !exportingVideo)
    {
        record.setEnabled(transport.canRecord);
        play.setEnabled(transport.canPlay);
        updateTransportButtons(transport.recording, transport.paused, transport.playing,
                               transport.canPause, transport.canStop, false);
        elapsed.setText(projects->clockText(), juce::dontSendNotification);
    }
    else
    {
        const auto recording = state == Recorder::State::recording;
        const auto paused = state == Recorder::State::paused;
        record.setEnabled(!active && ready && canSwitch && !readingCameraModes
                          && !(backing.playsWithRecord() && updatingBacking));
        play.setEnabled(take && canSwitch && !playing && !readingEdit && player.isPrepared());
        const auto takeStart = take ? static_cast<double>(takeEdit.start) / take->sampleRate : 0.0;
        const auto pausedTake = !active && !arrangementVisible && take && auditionPosition > takeStart;
        const auto canStop = exportingVideo ? !cancelingVideo
            : playing || pausedTake || countingIn || state == Recorder::State::opening || recording || paused;
        updateTransportButtons(recording, paused, playing, recording || paused || playing, canStop, exportingVideo);
        if (playing && take)
            auditionPosition = takeStart + player.position();
        auto seconds = take && !arrangementVisible ? auditionPosition : 0.0;
        if (active && !exportingSavedVideo)
            seconds = recorder.elapsedSeconds();
        elapsed.setText(transportTime(seconds), juce::dontSendNotification);
    }
    if (!arrangementVisible)
    {
        const auto recordingLive = live && state == Recorder::State::recording;
        if ((recordingLive || (playing && !live)) && isShowing() && !takePanStart && !takeTimelineScroll.isMouseButtonDown())
        {
            const auto shown = timelineRange(live);
            const auto position = recordingLive ? recorder.elapsedSeconds() : auditionPosition;
            const auto start = playbackFollowStart(position, shown.start, shown.length());
            if (start != shown.start)
                panTakeTimeline(start);
        }
        updateTakeZoomControls();
        if (isShowing())
            repaint(timelineArea);
    }
}

// Video export temporarily owns Stop even if the arrangement is visible.
void RecorderView::updateTransportButtons(bool recording, bool paused, bool pausingPlayback,
                                          bool canPause, bool canStop, bool exportingVideo)
{
    record.setIconColour(recording ? juce::Colour(0xffef7167) : juce::Colours::transparentBlack);
    pause.setEnabled(canPause);
    pause.setButtonText(paused ? "Resume" : "Pause");
    const auto pauseTitle = pausingPlayback ? "Pause playback" : paused ? "Resume recording" : "Pause recording";
    pause.setTitle(pauseTitle);
    pause.setTooltip(pauseTitle);
    pause.setIcon(paused ? IconButton::Icon::play : IconButton::Icon::pause);
    stop.setEnabled(canStop);
    const auto stopLabel = exportingVideo ? "Cancel video" : "Stop";
    if (stop.getButtonText() != stopLabel)
    {
        stop.setButtonText(stopLabel);
        resized();
    }
    stop.setTitle(exportingVideo ? "Cancel video export" : "Stop recording or playback");
    stop.setTooltip(exportingVideo ? "Cancel the export and keep the captured footage" : "Stop recording or playback");
    stop.setIcon(exportingVideo ? IconButton::Icon::none : IconButton::Icon::stop);
}

bool RecorderView::showsLiveTimeline() const
{
    const auto loadingPreviewTake = previewTake != juce::File {} && (pendingSelection == previewTake
        || (take && take->folder == previewTake && auditionItem <= processedItem
            && (!dryWave.isFullyLoaded() || !wetWave.isFullyLoaded())));
    return (Recorder::busy(recorder.state()) && !exportingSavedVideo) || loadingPreviewTake;
}

RecorderView::TimelineRange RecorderView::fullTimelineRange(bool live) const
{
    if (live)
    {
        const auto recorded = liveWaveform.rate > 0 ? static_cast<double>(liveWaveform.frames) / liveWaveform.rate : 0.0;
        return { 0.0, std::max(initialTimelineSeconds, recorded) };
    }
    if (!take)
        return { 0.0, initialTimelineSeconds };
    return { 0.0, take->seconds() + selectedTailSeconds() };
}

RecorderView::TimelineRange RecorderView::timelineRange(bool live) const
{
    const auto full = fullTimelineRange(live);
    const auto& zoom = live ? liveZoom : takeZoom;
    if (!zoom || zoom->length() >= full.length())
        return full;
    const auto start = std::clamp(zoom->start, full.start, full.end - zoom->length());
    return { start, start + zoom->length() };
}

double RecorderView::timelinePlayhead(bool live) const
{
    if (live)
        return recorder.elapsedSeconds();
    if (take && player.isPlaying())
        return player.position() + static_cast<double>(takeEdit.start) / take->sampleRate;
    return auditionPosition;
}

void RecorderView::zoomTakeTimeline(double factor, std::optional<double> pointerFraction)
{
    const auto live = showsLiveTimeline();
    if (arrangementVisible || (!live && !take))
        return;
    combinedTakeZoomHistory.clear();
    applyTakeTimelineSpan(live, nextTakeTimelineSpan(live, factor), pointerFraction);
}

std::optional<double> RecorderView::nextTakeTimelineSpan(bool live, double factor) const
{
    const auto full = fullTimelineRange(live).length();
    const auto shown = timelineRange(live).length();
    const auto span = std::clamp(shown / factor, std::min(minimumTimelineSpan, shown), full);
    if (span >= full)
        return {};
    return std::abs(span - shown) < 1.0e-9 ? shown : span;
}

void RecorderView::applyTakeTimelineSpan(bool live, std::optional<double> requestedSpan, std::optional<double> pointerFraction)
{
    const auto full = fullTimelineRange(live);
    const auto shown = timelineRange(live);
    auto& zoom = live ? liveZoom : takeZoom;
    const auto span = requestedSpan.value_or(full.length());
    if (span >= full.length())
        zoom.reset();
    else if (span != shown.length())
    {
        const auto anchor = pointerFraction ? shown.start + *pointerFraction * shown.length() : timelinePlayhead(live);
        const auto fraction = pointerFraction.value_or(anchor >= shown.start && anchor <= shown.end
            ? (anchor - shown.start) / shown.length() : 0.5);
        const auto start = std::clamp(anchor - fraction * span, full.start, full.end - span);
        zoom = TimelineRange { start, start + span };
    }
    updateTakeZoomControls();
    repaint(timelineArea);
}

void RecorderView::fitTakeTimeline()
{
    combinedTakeZoomHistory.clear();
    applyTakeTimelineSpan(showsLiveTimeline(), {}, {});
}

void RecorderView::updateTakeZoomControls()
{
    const auto live = showsLiveTimeline();
    const auto full = fullTimelineRange(live);
    const auto shown = timelineRange(live);
    const auto available = !arrangementVisible && (take.has_value() || live);
    const auto zoomed = shown.length() < full.length() - 1.0e-9;
    takeZoomOut.setEnabled(available && zoomed);
    takeZoomIn.setEnabled(available && shown.length() > minimumTimelineSpan + 1.0e-9);
    takeFit.setEnabled(available && zoomed);
    takeTimelineScroll.setVisible(available && zoomed);
    takeTimelineScroll.setRangeLimits(full.start, full.end, juce::dontSendNotification);
    takeTimelineScroll.setCurrentRange(shown.start, shown.length(), juce::dontSendNotification);
    takeTimelineScroll.setSingleStepSize(shown.length() * 0.1);
}

void RecorderView::panTakeTimeline(double start)
{
    const auto live = showsLiveTimeline();
    const auto full = fullTimelineRange(live);
    const auto shown = timelineRange(live);
    if (shown.length() >= full.length())
        return;

    start = std::clamp(start, full.start, full.end - shown.length());
    if (start == shown.start)
        return;
    (live ? liveZoom : takeZoom) = TimelineRange { start, start + shown.length() };
    takeTimelineScroll.setCurrentRangeStart(start, juce::dontSendNotification);
    repaint(timelineArea);
}

void RecorderView::scrollBarMoved(juce::ScrollBar* bar, double start)
{
    if (arrangementVisible)
        return;
    if (bar == &takeTrackScroll)
    {
        takeTrackOffset = juce::roundToInt(start);
        layoutTakeLanes();
        repaint(takeTrackArea);
        return;
    }
    panTakeTimeline(start);
}

void RecorderView::zoomTakeLanes(int direction, int pointerY)
{
    combinedTakeZoomHistory.clear();
    const auto height = stepTrackLaneHeight(dryLane.getHeight(), std::max(1, minimumTakeLaneHeight),
                                            takeTrackArea.getHeight(), direction);
    takeWaveformHeight = stepWaveformHeight(takeWaveformHeight, direction);
    if (height != dryLane.getHeight())
        applyTakeLaneHeight(height, pointerY);
    repaint(takeTrackArea);
}

void RecorderView::zoomTakeBoth(int direction, double pointerFraction, int pointerY)
{
    const auto live = showsLiveTimeline();
    const CombinedTakeZoomStep previous { nextTakeTimelineSpan(live, 1.0), takeLaneHeight };
    auto next = previous;
    if (direction < 0 && !combinedTakeZoomHistory.empty())
    {
        next = combinedTakeZoomHistory.back();
        combinedTakeZoomHistory.pop_back();
    }
    else
    {
        next.timeSpan = nextTakeTimelineSpan(live, direction > 0 ? 2.0 : 0.5);
        const auto height = stepTrackLaneHeight(dryLane.getHeight(), std::max(1, minimumTakeLaneHeight),
                                                takeTrackArea.getHeight(), direction);
        if (height != dryLane.getHeight())
            next.laneHeight = height;
        if (direction > 0 && next != previous)
            combinedTakeZoomHistory.push_back(previous);
    }
    if (next == previous)
        return;
    if (next.laneHeight != previous.laneHeight)
        applyTakeLaneHeight(next.laneHeight, pointerY);
    applyTakeTimelineSpan(live, next.timeSpan, pointerFraction);
}

void RecorderView::applyTakeLaneHeight(int height, int pointerY)
{
    const auto oldStride = dryLane.getHeight() + 2;
    const auto pointerOffset = pointerY - takeTrackArea.getY();
    const auto lanePosition = static_cast<double>(pointerOffset + takeTrackOffset) / oldStride;
    takeLaneHeight = height;
    const auto effectiveHeight = std::clamp(height, minimumTakeLaneHeight, takeTrackArea.getHeight());
    const auto stride = effectiveHeight + 2;
    takeTrackOffset = effectiveHeight == takeTrackArea.getHeight() ? static_cast<int>(lanePosition) * stride
                                             : juce::roundToInt(lanePosition * stride) - pointerOffset;
    layoutTakeLanes();
}

void RecorderView::layoutTakeLanes()
{
    const auto live = showsLiveTimeline();
    const auto hasBacking = !live && showAllTracks && take && take->hasBackingTrack;
    const auto hasMic = !live && showAllTracks && take && take->hasMicrophone;
    const auto lanes = 2 + static_cast<int>(hasBacking) + static_cast<int>(hasMic);
    constexpr int gap = 2;
    minimumTakeLaneHeight = std::max(0, (takeTrackArea.getHeight() - (lanes - 1) * gap) / lanes);
    const auto height = std::clamp(takeLaneHeight, minimumTakeLaneHeight, takeTrackArea.getHeight());
    const auto total = std::max(takeTrackArea.getHeight(), lanes * height + (lanes - 1) * gap);
    takeTrackOffset = std::clamp(takeTrackOffset, 0, total - takeTrackArea.getHeight());
    takeTrackScroll.setVisible(total > takeTrackArea.getHeight() && !takeTrackArea.isEmpty());
    takeTrackScroll.setRangeLimits(0.0, total, juce::dontSendNotification);
    takeTrackScroll.setCurrentRange(takeTrackOffset, takeTrackArea.getHeight(), juce::dontSendNotification);

    auto stack = takeTrackArea.withHeight(total).translated(0, -takeTrackOffset);
    const auto nextLane = [&]
    {
        const auto lane = stack.removeFromTop(height);
        stack.removeFromTop(gap);
        return lane;
    };
    dryLane = nextLane();
    wetLane = hasBacking || hasMic ? nextLane() : stack;
    backingLane = hasBacking ? (hasMic ? nextLane() : stack) : Rectangle<int> {};
    microphoneLane = hasMic ? stack : Rectangle<int> {};
}

void RecorderView::drawWaveform(Graphics& graphics, Rectangle<int> area, const String& caption,
                                juce::AudioThumbnail& thumbnail, TimelineRange range, bool dry)
{
    area = waveformArea(graphics, area, caption);
    if (area.isEmpty() || thumbnail.getTotalLength() <= 0.0 || range.end <= range.start)
        return;

    const auto colour = waveformColour(static_cast<int>(colourSelection.getValue()));
    graphics.setColour(dry ? colour.interpolatedWith(secondary, 0.4f) : colour);
    const auto trackEnd = std::min(range.end, thumbnail.getTotalLength());
    if (trackEnd > range.start)
    {
        const auto width = juce::roundToInt(area.getWidth() * (trackEnd - range.start) / (range.end - range.start));
        thumbnail.drawChannels(graphics, area.reduced(0, 3).withWidth(width), range.start, trackEnd,
                               static_cast<float>(takeWaveformHeight));
    }
    if (take && (takeEdit.start != 0 || takeEdit.end != 0))
    {
        const auto xAt = [&](std::int64_t frame)
        {
            const auto seconds = static_cast<double>(frame) / take->sampleRate;
            return area.getX() + juce::roundToInt(area.getWidth() * std::clamp((seconds - range.start) / (range.end - range.start), 0.0, 1.0));
        };
        graphics.setColour(recessed.withAlpha(0.68f));
        graphics.fillRect(area.withWidth(xAt(takeEdit.start) - area.getX()));
        graphics.fillRect(area.withLeft(xAt(takeEdit.endFrame(take->frames))));
    }
}

void RecorderView::drawLiveWaveform(Graphics& graphics, Rectangle<int> area, TimelineRange range, bool dry)
{
    area = waveformArea(graphics, area, dry ? "Dry DI" : "Processed").reduced(0, 3);
    if (area.isEmpty() || liveWaveform.bins.empty() || liveWaveform.rate <= 0
        || liveWaveform.framesPerBin <= 0 || range.length() <= 0.0)
        return;

    const auto framesPerPixel = range.length() * liveWaveform.rate / area.getWidth();
    const auto binsPerPixel = framesPerPixel / liveWaveform.framesPerBin;
    const auto firstFrame = range.start * liveWaveform.rate;
    const auto firstBin = firstFrame / liveWaveform.framesPerBin;
    const auto visibleWidth = std::clamp((liveWaveform.frames - firstFrame) / framesPerPixel, 0.0,
                                         static_cast<double>(area.getWidth()));
    const auto span = static_cast<int>(std::ceil(visibleWidth));
    const auto middle = static_cast<float>(area.getCentreY());
    const auto scale = 0.5f * static_cast<float>(area.getHeight() - 2);
    const auto gain = static_cast<float>(takeWaveformHeight);
    const auto colour = waveformColour(static_cast<int>(colourSelection.getValue()));
    graphics.setColour(dry ? colour.interpolatedWith(secondary, 0.4f) : colour);
    for (int x = 0; x < span; ++x)
    {
        const auto start = static_cast<std::size_t>(firstBin + x * binsPerPixel);
        const auto end = std::min(liveWaveform.bins.size(), static_cast<std::size_t>(std::ceil(firstBin + (x + 1) * binsPerPixel)));
        RecordingWaveform::Peaks peaks;
        for (auto i = start; i < end; ++i)
            peaks.include(dry ? liveWaveform.bins[i].dry : liveWaveform.bins[i].processed);
        const auto top = middle - std::clamp(peaks.maximum * gain, -1.0f, 1.0f) * scale;
        const auto bottom = middle - std::clamp(peaks.minimum * gain, -1.0f, 1.0f) * scale;
        if (bottom > top)
            graphics.drawVerticalLine(area.getX() + x, top, bottom);
    }
}

/// Paint the docked transport, camera and take timeline on one Recorder workspace surface.
void RecorderView::paint(Graphics& graphics)
{
    drawPanel(graphics, getLocalBounds());
    drawChrome(graphics, getLocalBounds().withHeight(std::max(status.getBottom(), heading.getBottom())), false);
    if (!timelineArea.isEmpty())
        drawDivider(graphics, 0.0f, static_cast<float>(getWidth()), static_cast<float>(timelineArea.getY() - 1));
    drawText(graphics, "Recorder", heading, 21.0f, foreground, juce::Justification::centredLeft, true);
    if (!cameraArea.isEmpty())
    {
        drawVerticalDivider(graphics, static_cast<float>(cameraArea.getX()), static_cast<float>(cameraArea.getY()),
                            static_cast<float>(cameraArea.getBottom()));
        auto picture = cameraArea.reduced(9);
        drawText(graphics, reviewingVideo ? "Saved video" : "Camera preview", picture.removeFromTop(25),
                 13.0f, foreground, juce::Justification::centredLeft, true);
        if (reviewingVideo)
            drawCamera(graphics, picture, { reviewFrame, "Loading saved video preview" }, false, VideoLayout::original);
        else
            drawCamera(graphics, picture, displayedPreview, mirrorCamera, videoOptions ? videoOptions->framing : VideoLayout::original);
        graphics.setColour(resizingCamera ? accent : copperEdge);
        graphics.drawVerticalLine(cameraDivider.getCentreX(), static_cast<float>(cameraDivider.getCentreY() - 18),
                                  static_cast<float>(cameraDivider.getCentreY() + 18));
    }

    if (!takeSetup.isEmpty())
        drawText(graphics, "Press Record to start a performance take.", takeSetup, 14.0f, secondary,
                 juce::Justification::centredLeft);
    if (arrangementVisible || !graphics.clipRegionIntersects(timelineArea))
        return;

    const auto live = showsLiveTimeline();
    const auto range = timelineRange(live);
    {
        juce::Graphics::ScopedSaveState clip(graphics);
        graphics.reduceClipRegion(takeTrackArea);
        if (live)
        {
            drawLiveWaveform(graphics, dryLane, range, true);
            drawLiveWaveform(graphics, wetLane, range, false);
        }
        else
        {
            const auto alternate = auditionItem >= firstReampItem || auditionItem == practiceMixItem || auditionItem == backingItem
                || auditionItem == microphoneItem || auditionItem == cameraMicItem || auditionItem == inputGainItem;
            drawWaveform(graphics, dryLane, take && !take->hasDry ? "Dry DI unavailable" : "Dry DI", dryWave, range, true);
            drawWaveform(graphics, wetLane, alternate ? playbackSource.getText()
                         : take && !take->hasProcessed ? "Processed unavailable" : "Processed",
                         alternate ? alternateWave : wetWave, range, false);
            if (!backingLane.isEmpty())
                drawWaveform(graphics, backingLane, "Backing track", backingWave, range, false);
            if (!microphoneLane.isEmpty())
                drawWaveform(graphics, microphoneLane, "Microphone", microphoneWave, range, false);
        }
    }

    if (timelineRuler.isEmpty() || range.end <= range.start)
        return;
    const auto xAt = [&](double time)
    {
        return timelineRuler.getX() + juce::roundToInt(timelineRuler.getWidth() * (time - range.start) / (range.end - range.start));
    };
    if (!live && !thumbnailLane.isEmpty() && take)
    {
        auto images = thumbnailLane;
        graphics.setColour(recessed);
        graphics.fillRect(images);
        drawText(graphics, "Video", images.removeFromLeft(trackHeaderWidth).reduced(11, 0), 13.0f, foreground,
                 juce::Justification::centredLeft, true);
        const auto cells = static_cast<double>(timelineThumbnails.size());
        juce::Graphics::ScopedSaveState clip(graphics);
        graphics.reduceClipRegion(images);
        for (std::size_t index = 0; index < timelineThumbnails.size(); ++index)
        {
            const auto seconds = take->seconds() * (index + 0.5) / cells;
            if (seconds < range.start || seconds >= range.end)
                continue;
            const auto x = xAt(seconds);
            const auto& image = timelineThumbnails[index];
            const auto width = std::min(84, images.getWidth() / static_cast<int>(timelineThumbnails.size()));
            if (image.isValid())
                graphics.drawImageWithin(image, x - width / 2, images.getY() + 2, width, images.getHeight() - 4,
                                         juce::RectanglePlacement::centred);
        }
    }

    graphics.setColour(raised);
    graphics.fillRect(timelineRuler.withLeft(timelineArea.getX()));
    drawText(graphics, "Track", timelineRuler.withLeft(timelineArea.getX()).withWidth(trackHeaderWidth).reduced(11, 0), 12.0f,
             secondary, juce::Justification::centredLeft, true);
    const auto step = timelineTickInterval(range.length() * 100.0 / timelineRuler.getWidth());
    juce::Graphics::ScopedSaveState clip(graphics);
    graphics.reduceClipRegion(timelineArea.withTrimmedLeft(trackHeaderWidth));
    for (auto time = std::ceil(range.start / step) * step; time < range.end; time += step)
    {
        const auto x = xAt(time);
        graphics.setColour(inactive.withAlpha(0.75f));
        graphics.drawVerticalLine(x, static_cast<float>(timelineRuler.getBottom() - 5), static_cast<float>(timelineArea.getBottom()));
        if (timelineRuler.getRight() - x < 44)
            continue;
        drawText(graphics, timelineTickLabel(time, step), timelineRuler.withX(x + 4).withWidth(70),
                 11.0f, secondary, juce::Justification::centredLeft);
    }
    const auto position = timelinePlayhead(live);
    if ((take || live) && position >= range.start && position <= range.end)
    {
        const auto x = std::min(timelineRuler.getRight() - 1, xAt(position));
        graphics.setColour(accent);
        graphics.drawVerticalLine(x, static_cast<float>(timelineRuler.getY()), static_cast<float>(timelineArea.getBottom()));
    }
}

/// Keep the transport and view switches above the actions for the selected timeline.
void RecorderView::resized()
{
    if (fullscreenPreview)
        fullscreenPreview->setBounds(getLocalBounds());
    auto body = getLocalBounds().reduced(12, 0).withTrimmedTop(5);
    const auto compact = body.getWidth() < 1050;
    auto transport = body.removeFromTop(compactButtonHeight + 4);
    const auto hasPreview = videoOptions.has_value() || reviewingVideo;
    previewToggle.setVisible(hasPreview);
    previewToggle.setButtonText(previewExpanded ? "Hide preview" : "Show preview");
    previewToggle.setTooltip(previewToggle.getButtonText());
    previewToggle.setToggleState(previewExpanded, juce::dontSendNotification);
    const auto rightButton = [](juce::Rectangle<int>& row, juce::Component& button, int width)
    {
        button.setBounds(row.removeFromRight(width).reduced(0, 2));
        row.removeFromRight(4);
    };
    const auto leftButton = [](juce::Rectangle<int>& row, juce::Component& button, int width)
    {
        button.setBounds(row.removeFromLeft(width).reduced(0, 2));
        row.removeFromLeft(4);
    };
    constexpr int utilityWidth = 34, transportWidth = 30;
    heading = transport.removeFromLeft(88);
    rightButton(transport, captureSettings, utilityWidth);
    rightButton(transport, mixerButton, utilityWidth);
    if (hasPreview)
        rightButton(transport, previewToggle, utilityWidth);
    if (videoButton.isVisible())
        rightButton(transport, videoButton, utilityWidth);
    transport.removeFromRight(8);
    auto tabs = transport.removeFromRight(195).reduced(0, 2);
    arrangementTab.setBounds(tabs.removeFromLeft(91));
    tabs.removeFromLeft(2);
    reviewTab.setBounds(tabs);
    transport.removeFromRight(8);
    leftButton(transport, goToStart, transportWidth);
    leftButton(transport, goToEnd, transportWidth);
    transport.removeFromLeft(4);
    leftButton(transport, record, 78);
    leftButton(transport, play, transportWidth);
    leftButton(transport, pause, transportWidth);
    leftButton(transport, stop, recorder.state() == Recorder::State::exportingVideo ? 88 : transportWidth);
    elapsed.setBounds(transport.removeFromLeft(arrangementVisible ? 118 : 86));
    transport.removeFromLeft(12);
    // Leave a full-width line for messages when the transport uses most of the row.
    status.setBounds(compact ? body.removeFromTop(20) : transport);

    const auto reviewing = !arrangementVisible;
    const auto live = reviewing && showsLiveTimeline();
    const auto hasSavedTake = reviewing && take.has_value();
    const auto hasTimeline = hasSavedTake || live;
    takeSetup = {};
    takeChoice.setVisible(reviewing);
    takeActions.setVisible(reviewing);
    for (auto* control : std::array<juce::Component*, 4> { &playbackSource, &reampButton, &exportButton, &addTakeToArrangement })
        control->setVisible(hasSavedTake);
    for (auto* control : std::array<juce::Component*, 4> { &timelineButton, &takeZoomOut, &takeZoomIn, &takeFit })
        control->setVisible(hasTimeline);
    if (reviewing)
    {
        auto browser = body.removeFromTop(compactButtonHeight + 4);
        if (hasTimeline)
        {
            rightButton(browser, takeFit, 34);
            rightButton(browser, takeZoomIn, 26);
            rightButton(browser, takeZoomOut, 26);
            browser.removeFromRight(6);
        }
        if (hasSavedTake)
        {
            rightButton(browser, takeActions, utilityWidth);
            rightButton(browser, exportButton, 90);
            rightButton(browser, reampButton, 90);
            rightButton(browser, timelineButton, 91);
            rightButton(browser, addTakeToArrangement, 128);
            rightButton(browser, playbackSource, 124);
            takeChoice.setBounds(browser.reduced(0, 2));
        }
        else
        {
            if (live)
                rightButton(browser, timelineButton, 91);
            leftButton(browser, takeChoice, std::min(330, browser.getWidth()));
            leftButton(browser, takeActions, utilityWidth);
        }
        body.removeFromTop(3);
        if (hasTimeline)
        {
            backing.setBounds(body.removeFromBottom(backing.embeddedHeight()));
            body.removeFromBottom(5);
        }
        else
        {
            backing.setBounds(body.removeFromTop(backing.embeddedHeight()));
            body.removeFromTop(8);
        }
    }

    if (arrangementVisible)
        body = body.withX(0).withWidth(getWidth());
    cameraArea = {};
    cameraDivider = {};
    if (hasPreview && previewExpanded)
    {
        const auto preferred = cameraWidth > 0 ? cameraWidth : body.getWidth() * 35 / 100;
        const auto maximum = std::max(140, body.getWidth() - 330);
        cameraArea = body.removeFromRight(std::clamp(preferred, 140, maximum));
        cameraDivider = body.removeFromRight(10);
    }
    cameraFullscreen.setVisible(!cameraArea.isEmpty());
    cameraFullscreen.setBounds(cameraArea.reduced(8).removeFromTop(21).removeFromRight(reviewingVideo ? 82 : 74));
    if (arrangementVisible)
    {
        takeTimelineScroll.setVisible(false);
        takeTrackScroll.setVisible(false);
        timelineArea = body;
        if (projects)
            projects->setBounds(body);
        return;
    }

    if (!hasTimeline)
    {
        timelineArea = timelineRuler = takeTrackArea = {};
        takeTimelineScroll.setVisible(false);
        takeTrackScroll.setVisible(false);
        takeSetup = body.removeFromTop(28).withTrimmedLeft(12);
        return;
    }

    // Keep the ruler and waveform x coordinates steady when the vertical scrollbar appears.
    constexpr int scrollSize = 12;
    const auto trackScrollArea = body.removeFromRight(scrollSize);
    takeTimelineScroll.setBounds(body.removeFromBottom(scrollSize).withTrimmedLeft(trackHeaderWidth));
    timelineArea = body;
    timelineRuler = body.removeFromTop(26).withTrimmedLeft(trackHeaderWidth);
    thumbnailLane = {};
    if (!live && !timelineThumbnails.empty() && body.getHeight() >= 150)
    {
        thumbnailLane = body.removeFromTop(45);
        body.removeFromTop(2);
    }
    takeTrackArea = body;
    takeTrackScroll.setBounds(trackScrollArea.withY(body.getY()).withHeight(body.getHeight()));
    layoutTakeLanes();
    updateTakeZoomControls();
}
} // namespace cyfrin::ui
