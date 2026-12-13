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
#include <cmath>
#include <exception>
#include <locale>
#include <sstream>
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

class FullscreenCamera final : public juce::Component, private juce::Timer
{
public:
    FullscreenCamera(std::shared_ptr<CameraPreview> preview, bool mirror, VideoLayout framing)
        : camera(std::move(preview)), mirrored(mirror), layout(framing)
    {
        setOpaque(true);
        setSize(820, 520);
        addAndMakeVisible(close);
        close.onClick = [this]
        {
            if (auto* dialog = findParentComponentOfClass<juce::DialogWindow>())
                dialog->exitModalState(0);
        };
        timerCallback();
        startTimerHz(24);
    }

private:
    void timerCallback() override
    {
        auto next = camera->snapshot();
        if (next.frame != displayed.frame || next.message != displayed.message)
        {
            displayed = std::move(next);
            repaint();
        }
    }
    void paint(juce::Graphics& graphics) override { drawCamera(graphics, getLocalBounds(), displayed, mirrored, layout); }
    void resized() override { close.setBounds(getLocalBounds().reduced(12).removeFromTop(32).removeFromRight(120)); }

    std::shared_ptr<CameraPreview> camera;
    const bool mirrored;
    const VideoLayout layout;
    CameraPreview::Snapshot displayed;
    juce::TextButton close { "Exit fullscreen" };
};

class RecorderMixer final : public juce::Component, private juce::Timer
{
public:
    RecorderMixer(PracticeSession& session, std::function<void()> restoreSettings) : practice(session)
    {
        setSize(690, 276);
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

    void resized() override
    {
        auto area = getLocalBounds().reduced(12);
        auto header = area.removeFromTop(30);
        enabled.setBounds(header.removeFromLeft(130));
        limiter.setBounds(header.removeFromLeft(130));
        restore.setBounds(header.removeFromRight(131));
        area.removeFromTop(8);
        for (auto& strip : strips)
        {
            auto column = area.removeFromLeft((getWidth() - 48) / 4);
            area.removeFromLeft(8);
            strip.title.setBounds(column.removeFromTop(26));
            strip.meter.setBounds(column.removeFromTop(26));
            strip.level.setBounds(column.removeFromTop(36));
            strip.pan.setBounds(column.removeFromTop(36));
            auto toggles = column.removeFromTop(32);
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

RecorderView::RecorderView(Processor& owner, const juce::Value& colour)
    : processor(owner), recorder(*owner.standaloneRecorder()), player(*owner.standalonePlayback()),
      practice(*owner.standalonePractice()), backing(owner, colour, PracticeView::Layout::embedded),
      preferences(recorderPreferences()), destination(recordingFolder(preferences))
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
    for (auto* component : std::array<juce::Component*, 23> { &record, &pause, &stop, &play, &folder, &reveal,
        &playbackSource, &status, &elapsed, &path, &backing, &linkBacking, &colourLabel, &colourChoice, &countInLabel,
        &countIn, &takeLabel, &takeChoice, &refresh, &exportButton, &reampButton, &savePracticeMix, &saveBackingTrack })
        addAndMakeVisible(*component);
    const auto depth = preferences.getIntValue("bits", 24);
    if (depth == 16 || depth == 24 || depth == 32)
        captureBits = depth;
    saveDry = preferences.getBoolValue("dry", true);
    saveProcessed = preferences.getBoolValue("processed", true);
    if (!saveDry && !saveProcessed)
        saveDry = saveProcessed = true;
    saveInputGainDI = preferences.getBoolValue("inputGainDI", false);
    linkBacking.setToggleState(preferences.getBoolValue("linkBacking", true), juce::dontSendNotification);
    savePracticeMix.setToggleState(preferences.getBoolValue("practiceMix", false), juce::dontSendNotification);
    saveBackingTrack.setToggleState(preferences.getBoolValue("backingStem", false), juce::dontSendNotification);
    for (auto* option : { &linkBacking, &savePracticeMix, &saveBackingTrack })
        option->onClick = [this] { saveCapturePreferences(); };
    linkBacking.setTooltip("Start the backing track from its playhead and follow the recording transport");
    savePracticeMix.setTooltip("Save a stereo WAV with the processed guitar and backing at the Practice monitor levels");
    saveBackingTrack.setTooltip("Save the backing playback as a separate stereo WAV before its monitor volume");
    addAndMakeVisible(captureSettings);
    captureSettings.setTooltip("Choose the WAV bit depth and check available recording space");
    captureSettings.onClick = [this] { showCaptureSettings(); };
    addAndMakeVisible(timelineButton);
    timelineButton.setTooltip("Zoom, trim, and fade the saved take");
    timelineButton.onClick = [this] { showTimelineMenu(); };
    addAndMakeVisible(mixerButton);
    mixerButton.setTooltip("Open the recording mixer and live levels");
    mixerButton.onClick = [this] { showMixer(); };
#if JUCE_LINUX || JUCE_MAC || JUCE_WINDOWS
    addAndMakeVisible(videoButton);
    videoButton.setTitle("Performance video options");
    videoButton.setTooltip("Choose a webcam and the audio to include in the performance video");
    videoButton.onClick = [this] { showVideoMenu(); };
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
    countIn.setSelectedId(std::clamp(preferences.getIntValue("countIn", 1), 1, 3), juce::dontSendNotification);
    countIn.onChange = [this] { saveCapturePreferences(); };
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
    reampButton.onClick = [this] { showReampMenu(); };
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
        if (recorder.state() == Recorder::State::exportingVideo)
        {
            recorder.cancelVideoExport();
            timerCallback();
            return;
        }
        recorder.stop();
        player.stop();
    };
    play.onClick = [this]
    {
        if (!take || readingEdit || Recorder::busy(recorder.state()))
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

RecorderView::~RecorderView()
{
    if (cameraPreview)
        cameraPreview->show({});
}

void RecorderView::visibilityChanged()
{
    refreshCameraPreview();
}

void RecorderView::mouseDown(const juce::MouseEvent& event)
{
    if (!take || readingEdit || writingEdit || Recorder::busy(recorder.state()))
        return;
    auto lane = thumbnailLane;
    const auto inVideoStrip = thumbnailLane.contains(event.getPosition());
    if (!lane.contains(event.getPosition()))
    {
        if (dryLane.contains(event.getPosition()))
            lane = dryLane;
        else if (backingLane.contains(event.getPosition()))
            lane = backingLane;
        else if (microphoneLane.contains(event.getPosition()))
            lane = microphoneLane;
        else
            lane = wetLane;
        lane.reduce(12, 5);
        lane.removeFromTop(20);
    }
    if (!lane.contains(event.getPosition()))
        return;
    const auto zoom = zoomToEdit && !inVideoStrip;
    const auto begin = zoom ? static_cast<double>(takeEdit.start) / take->sampleRate : 0.0;
    const auto end = zoom ? static_cast<double>(takeEdit.endFrame(take->frames)) / take->sampleRate
                         : take->seconds() + (!inVideoStrip && auditionItem >= firstReampItem ? reampTailSeconds : 0.0);
    auditionPosition = begin + (end - begin) * static_cast<double>(event.x - lane.getX()) / lane.getWidth();
    if (player.isPlaying())
        player.seek(auditionPosition - static_cast<double>(takeEdit.start) / take->sampleRate);
    repaint();
}

void RecorderView::refreshCameraPreview()
{
    if (!cameraPreview)
        return;
    if (videoOptions && isShowing() && !readingCameraModes && !reviewingVideo)
        cameraPreview->show(videoOptions->camera, videoOptions->mode);
    else
        cameraPreview->show({});
    auto next = cameraPreview->snapshot();
    if (displayedPreview.frame != next.frame || displayedPreview.message != next.message)
    {
        displayedPreview = std::move(next);
        repaint(cameraArea);
    }
}

void RecorderView::openCameraFullscreen()
{
    if (!cameraPreview || !videoOptions)
        return;
    juce::DialogWindow::LaunchOptions options;
    options.dialogTitle = "Camera preview";
    options.dialogBackgroundColour = recessed;
    options.content.setOwned(new FullscreenCamera(cameraPreview, mirrorCamera, videoOptions->framing));
    options.componentToCentreAround = this;
    options.useNativeTitleBar = false;
    if (auto* window = options.launchAsync())
        window->setFullScreen(true);
}

void RecorderView::startTake()
{
    if (Recorder::busy(recorder.state()) || readingCameraModes)
        return;
    if (linkBacking.getToggleState() && practice.isChangingTrack())
        return;
    if (!saveProcessed && videoOptions && videoOptions->audio == VideoAudio::processed)
    {
        showMessage("Enable Processed in Capture settings or choose Practice mix in the Video menu.");
        return;
    }
    closeVideoReview();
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
    options.saveBackingTrack = saveBackingTrack.getToggleState() && track.duration() > 0.0;
    options.bitsPerSample = captureBits;
    options.mixerState = practice.snapshotMixer();
    options.saveMicrophone = recorder.isMicrophoneInputEnabled();
    options.saveDry = saveDry;
    options.saveProcessed = saveProcessed;
    options.saveInputGainDI = saveInputGainDI;
    processor.getStateInformation(options.rigState);
    options.video = videoOptions;
    if (options.video)
    {
        options.video->preview = cameraPreview;
        options.video->processedLatencySamples = processor.getLatencySamples();
    }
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
            menu.addSeparator();
            menu.addItem(3, "Save Dry DI", self->saveProcessed || !self->saveDry, self->saveDry);
            menu.addItem(4, "Save Processed", self->saveDry || !self->saveProcessed, self->saveProcessed);
            menu.addItem(6, "Save Input Gain DI", true, self->saveInputGainDI);
            menu.addItem(1, "Use second input for microphone", self->recorder.canUseMicrophone(),
                         self->recorder.isMicrophoneInputEnabled());
            if (!self->recorder.canUseMicrophone())
                menu.addItem(2, "Enable two audio inputs in Audio/MIDI Settings", false);
            menu.addSeparator();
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
                    else if (choice == 16 || choice == 24 || choice == 32)
                        safe->captureBits = choice;
                    if (choice == 3 || choice == 4 || choice == 6 || choice == 16 || choice == 24 || choice == 32)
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
    preferences.setValue("linkBacking", linkBacking.getToggleState());
    preferences.setValue("practiceMix", savePracticeMix.getToggleState());
    preferences.setValue("backingStem", saveBackingTrack.getToggleState());
    preferences.setValue("countIn", countIn.getSelectedId());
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
                                                                   "Mixer settings", result.getErrorMessage());
                });
            });
        };
    }
    juce::DialogWindow::LaunchOptions options;
    options.dialogTitle = "Recorder mixer";
    options.dialogBackgroundColour = panel.isEmpty() ? background : raised;
    options.content.setOwned(new RecorderMixer(practice, std::move(restore)));
    options.componentToCentreAround = this;
    options.resizable = false;
    options.launchAsync();
}

void RecorderView::showTimelineMenu()
{
    if (!take || readingEdit || writingEdit || Recorder::busy(recorder.state()))
        return;
    const juce::Component::SafePointer<RecorderView> safe(this);
    juce::PopupMenu menu;
    menu.addItem(String::fromUTF8("Trim, fades, and gain…"), [safe] { if (safe != nullptr) safe->showTakeEditDialog(); });
    menu.addItem(String::fromUTF8("Track gains…"), [safe] { if (safe != nullptr) safe->showTrackGainDialog(); });
    menu.addItem("Zoom to edited range", takeEdit.start != 0 || takeEdit.end != 0, zoomToEdit, [safe]
    {
        if (safe != nullptr)
        {
            safe->zoomToEdit = !safe->zoomToEdit;
            safe->repaint();
        }
    });
    menu.addItem("Show separate backing and microphone lanes", take->hasBackingTrack || take->hasMicrophone,
        showAllTracks, [safe]
        {
            if (safe != nullptr)
            {
                safe->showAllTracks = !safe->showAllTracks;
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
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(timelineButton).withDeletionCheck(*this));
}

void RecorderView::showTakeEditDialog()
{
    if (!take || readingEdit || writingEdit || Recorder::busy(recorder.state()))
        return;
    const auto rate = take->sampleRate;
    const auto seconds = [rate](std::int64_t frames) { return String(static_cast<double>(frames) / rate, 9); };
    auto* window = new juce::AlertWindow("Edit take", "These edits apply to playback and new exports.",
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
        [safe = juce::Component::SafePointer<RecorderView>(this), dialog = juce::Component::SafePointer<juce::AlertWindow>(window),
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
    auto* window = new juce::AlertWindow("Take track gains", "Adjust each saved track from -60 to +12 dB.",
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
        [safe = juce::Component::SafePointer<RecorderView>(this), dialog = juce::Component::SafePointer<juce::AlertWindow>(window),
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
    zoomToEdit = false;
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
    if (!take || !take->videoFile().existsAsFile() || readingEdit || writingEdit || Recorder::busy(recorder.state()))
        return;
    player.stop();
    const auto soundtrack = (savedVideoAudio == VideoAudio::practiceMix && take->hasPracticeMix) || !take->hasProcessed
        ? practiceMixItem : processedItem;
    playbackSource.setSelectedId(soundtrack, juce::sendNotificationSync);
    reviewingVideo = true;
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
    if (!reviewingVideo || !take || !isShowing())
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
        view.videoButton.setButtonText("Video on");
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
            const auto preferred = std::find_if(safe->cameraModes.begin(), safe->cameraModes.end(), [](const CameraMode& mode)
            {
                return mode.width == 1920 && mode.height == 1080 && mode.fps == 30;
            });
            if (preferred != safe->cameraModes.end())
                safe->videoOptions->mode = *preferred;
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
            menu.addItem(String::fromUTF8("Camera setup help…"), [diagnostic]
            {
                juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::InfoIcon, "Camera setup", diagnostic);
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
                safe->videoButton.setTooltip("Choose a webcam and the audio to include in the performance video");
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
    auto* window = new juce::AlertWindow("Custom video export", "The selected format is applied to your saved MP4.",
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
         dialog = juce::Component::SafePointer<juce::AlertWindow>(window), selected = std::move(selected),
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

    try
    {
        auto rig = processor.snapshotReampRig(replayAutomation);
        chooseOutputFolder(take->folder, OutputAction::reamp,
            [selected = *take, rig = std::move(rig), replayAutomation](const juce::File& directory, const ExportControl&)
            {
                return reampTake(selected, directory, rig, replayAutomation);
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
            button.setButtonText(String::fromUTF8(reamping ? "Reamping…" : "Cancel export"));
            if (!reamping)
            {
                self->audioExport = std::make_shared<AudioExportState>();
                button.setTooltip("Cancel this audio export and keep the original take");
                self->timerCallback();
            }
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
    if (!reamping)
        button.setTooltip("Export audio stems or deliver a saved performance video");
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
    else if (result.status.getErrorMessage() == "Export canceled.")
        pendingOutputNotice = result.status.getErrorMessage();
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
        closeVideoReview();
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
    {
        rebuildAuditionChoices({});
        loadSelectedEdit();
        backingWave.clear();
        microphoneWave.clear();
        if (take && take->hasBackingTrack)
            backingWave.setSource(new juce::FileInputSource(take->backingFile(), true));
        if (take && take->hasMicrophone)
            microphoneWave.setSource(new juce::FileInputSource(take->microphoneFile(), true));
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

void RecorderView::timerCallback()
{
    refreshCameraPreview();
    refreshVideoReview();
    const auto state = recorder.state();
    const auto active = Recorder::busy(state);
    const auto countingIn = state == Recorder::State::countingIn;
    const auto exportingVideo = state == Recorder::State::exportingVideo;
    const auto cancelingVideo = exportingVideo && recorder.isCancelingVideoExport();
    const auto playing = player.isPlaying();
    const auto ready = recorder.ready();
    const auto videoActive = recorder.isCapturingVideo();
    if (state != displayedState || ready != displayedReady || videoActive != displayedVideoActive)
    {
        displayedState = state;
        displayedReady = ready;
        displayedVideoActive = videoActive;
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
                    showMessage(savePracticeMix.getToggleState() ? "Recording guitar and practice mix" : "Recording guitar");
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
    if (exportingVideo)
    {
        const auto percent = static_cast<int>(recorder.videoExportProgress() * 100.0f);
        const auto message = cancelingVideo ? String::fromUTF8("Canceling video export…")
                                           : "Exporting video " + String(percent) + "%";
        if (status.getText() != message)
            showMessage(message);
    }
    if (active && !exportingSavedVideo && isShowing())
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
    record.setEnabled(!active && ready && !readingCameraModes && !(linkBacking.getToggleState() && updatingBacking));
    linkBacking.setEnabled(!active && practice.backingTrack().duration() > 0.0);
    savePracticeMix.setEnabled(!active);
    saveBackingTrack.setEnabled(!active && practice.backingTrack().duration() > 0.0);
    videoButton.setEnabled(!active && !readingCameras && !readingCameraModes);
    pause.setEnabled(state == Recorder::State::recording || state == Recorder::State::paused);
    pause.setButtonText(state == Recorder::State::paused ? "Resume" : "Pause");
    stop.setEnabled(exportingVideo ? !cancelingVideo : playing || countingIn || state == Recorder::State::opening
                    || state == Recorder::State::recording || state == Recorder::State::paused);
    stop.setButtonText(exportingVideo ? "Cancel video" : "Stop");
    stop.setTooltip(exportingVideo ? "Cancel the export and keep the captured footage" : "Stop the take or cancel the count-in");
    countIn.setEnabled(!active);
    captureSettings.setEnabled(!active && !readingCaptureSettings);
    folder.setEnabled(!active);
    refresh.setEnabled(!active && !scanning);
    takeChoice.setEnabled(!active && !writingEdit && !writingOutput && !savedTakes.empty());
    playbackSource.setEnabled(take.has_value() && !active && !playing);
    play.setEnabled(take.has_value() && !active && !playing && !readingEdit && !writingEdit && player.isPrepared());
    timelineButton.setEnabled(take.has_value() && !active && !readingEdit && !writingEdit && !writingOutput);
    reveal.setEnabled(take.has_value() && !active);
    if (!active && pendingOutputNotice.isNotEmpty())
        showMessage(std::exchange(pendingOutputNotice, {}));
    const auto cancelingAudioExport = audioExport && audioExport->cancelRequested.load(std::memory_order_relaxed);
    if (!active && audioExport)
    {
        const auto percent = static_cast<int>(audioExport->progress.load(std::memory_order_relaxed) * 100.0f);
        const auto message = cancelingAudioExport ? String::fromUTF8("Canceling audio export…")
                                                  : "Exporting audio " + String(percent) + "%";
        if (status.getText() != message)
            showMessage(message);
    }
    reampButton.setEnabled(!writingOutput && take && take->hasDry && !active);
    exportButton.setEnabled(audioExport ? !cancelingAudioExport
        : !writingOutput && !readingEdit && !writingEdit && ((take.has_value() && !active)
            || lastExport != juce::File {} || lastReamp != juce::File {}));
    auto seconds = take ? take->seconds() : 0.0;
    if (playing)
        seconds = player.position() + (take ? static_cast<double>(takeEdit.start) / take->sampleRate : 0.0);
    else if (active && !exportingSavedVideo)
        seconds = recorder.elapsedSeconds();
    else if (auditionItem >= firstReampItem)
        seconds += reampTailSeconds;
    elapsed.setText(transportTime(seconds), juce::dontSendNotification);
    if (isShowing())
    {
        repaint(dryLane);
        repaint(wetLane);
        repaint(backingLane);
        repaint(microphoneLane);
    }
}

void RecorderView::drawWaveform(Graphics& graphics, Rectangle<int> area, const String& caption,
                                juce::AudioThumbnail& thumbnail, double seconds, bool dry, bool showPlayhead)
{
    area = waveformArea(graphics, area, caption);

    if (seconds <= 0.0 || area.isEmpty() || thumbnail.getTotalLength() <= 0.0)
        return;
    const auto colour = waveformColour(colourChoice.getSelectedId());
    const auto rate = take ? take->sampleRate : 1;
    const auto editStart = static_cast<double>(takeEdit.start) / rate;
    const auto editEnd = take ? static_cast<double>(takeEdit.endFrame(take->frames)) / rate : seconds;
    const auto start = zoomToEdit ? editStart : 0.0;
    const auto end = zoomToEdit ? editEnd : seconds;
    if (end <= start)
        return;
    graphics.setColour(dry ? colour.interpolatedWith(secondary, 0.4f) : colour);
    const auto trackEnd = std::min(end, thumbnail.getTotalLength());
    if (trackEnd > start)
    {
        const auto width = juce::roundToInt(area.getWidth() * (trackEnd - start) / (end - start));
        thumbnail.drawChannels(graphics, area.withWidth(width), start, trackEnd, 1.0f);
    }
    const auto xAt = [&](double time) { return area.getX() + juce::roundToInt(area.getWidth() * std::clamp((time - start) / (end - start), 0.0, 1.0)); };
    if ((takeEdit.start != 0 || takeEdit.end != 0) && !zoomToEdit)
    {
        graphics.setColour(recessed.withAlpha(0.68f));
        graphics.fillRect(area.withWidth(xAt(editStart) - area.getX()));
        graphics.fillRect(area.withLeft(xAt(editEnd)));
    }
    const auto x = xAt(showPlayhead ? player.position() + editStart : auditionPosition);
    graphics.setColour(foreground.withAlpha(showPlayhead ? 1.0f : 0.45f));
    graphics.drawVerticalLine(std::min(x, area.getRight() - 1), static_cast<float>(area.getY()), static_cast<float>(area.getBottom()));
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
    if (!cameraArea.isEmpty())
    {
        drawPanel(graphics, cameraArea);
        auto picture = cameraArea.reduced(10);
        drawText(graphics, reviewingVideo ? "Saved video" : "Camera preview", picture.removeFromTop(21),
                 13.0f, foreground, juce::Justification::centredLeft, true);
        if (reviewingVideo)
            drawCamera(graphics, picture, { reviewFrame, "Loading saved video preview" }, false, VideoLayout::original);
        else
            drawCamera(graphics, picture, displayedPreview, mirrorCamera, videoOptions ? videoOptions->framing : VideoLayout::original);
    }
    const auto active = Recorder::busy(recorder.state());
    const auto loadingPreviewTake = previewTake != juce::File {} && (pendingSelection == previewTake
        || (take && take->folder == previewTake && auditionItem <= processedItem
            && (!dryWave.isFullyLoaded() || !wetWave.isFullyLoaded())));
    if ((active && !exportingSavedVideo) || loadingPreviewTake)
    {
        drawLiveWaveform(graphics, dryLane, true);
        drawLiveWaveform(graphics, wetLane, false);
        return;
    }
    const auto showTake = take.has_value();
    const auto reamped = auditionItem >= firstReampItem;
    const auto alternate = reamped || auditionItem == practiceMixItem || auditionItem == backingItem
        || auditionItem == microphoneItem || auditionItem == cameraMicItem || auditionItem == inputGainItem;
    const auto seconds = showTake ? take->seconds() + (reamped ? reampTailSeconds : 0) : 0.0;
    const auto playing = player.isPlaying();
    drawWaveform(graphics, dryLane, take && !take->hasDry ? "Dry DI not recorded" : "Dry DI",
                 dryWave, seconds, true, playing && auditionItem == dryItem);
    drawWaveform(graphics, wetLane, alternate ? playbackSource.getText()
                 : take && !take->hasProcessed ? "Processed guitar not recorded" : "Processed",
                 alternate ? alternateWave : wetWave, seconds, false, playing && auditionItem != dryItem);
    if (!backingLane.isEmpty())
        drawWaveform(graphics, backingLane, "Backing track", backingWave, seconds, false, playing && auditionItem == backingItem);
    if (!microphoneLane.isEmpty())
        drawWaveform(graphics, microphoneLane, "Microphone", microphoneWave, seconds, false, playing && auditionItem == microphoneItem);
    if (!thumbnailLane.isEmpty() && take)
    {
        auto images = thumbnailLane;
        auto ruler = images.removeFromBottom(15);
        auto time = 0;
        for (std::size_t index = 0; index < timelineThumbnails.size(); ++index)
        {
            const auto next = thumbnailLane.getWidth() * static_cast<int>(index + 1) / static_cast<int>(timelineThumbnails.size());
            auto cell = images.removeFromLeft(next - time).reduced(1, 0);
            time = next;
            const auto& image = timelineThumbnails[index];
            if (image.isValid())
                graphics.drawImageWithin(image, cell.getX(), cell.getY(), cell.getWidth(), cell.getHeight(), juce::RectanglePlacement::centred);
        }
        drawText(graphics, transportTime(0.0), ruler.removeFromLeft(70), 10.0f, secondary, juce::Justification::centredLeft);
        drawText(graphics, transportTime(take->seconds()), ruler.removeFromRight(80), 10.0f, secondary, juce::Justification::centredRight);
    }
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
    captureSettings.setBounds(heading.removeFromRight(118).reduced(0, 4));
    heading.removeFromRight(6);
    timelineButton.setBounds(heading.removeFromRight(85).reduced(0, 4));
    heading.removeFromRight(6);
    mixerButton.setBounds(heading.removeFromRight(66).reduced(0, 4));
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
    if (videoButton.isVisible())
    {
        videoButton.setBounds(takeStatus.removeFromRight(99).reduced(3, 2));
        takeStatus.removeFromRight(6);
    }
    linkBacking.setBounds(takeStatus.removeFromRight(205));
    savePracticeMix.setBounds(takeStatus.removeFromRight(146));
    saveBackingTrack.setBounds(takeStatus.removeFromRight(150));
    status.setBounds(takeStatus);

    body.removeFromBottom(8);
    const auto backingHeight = videoOptions || reviewingVideo ? std::clamp((body.getHeight() - 42) / 2, 0, 255)
                                            : std::clamp((body.getHeight() - 42) * 3 / 5, 0, 335);
    backing.setBounds(body.removeFromTop(backingHeight));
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
    cameraArea = {};
    if (videoOptions || reviewingVideo)
    {
        cameraArea = body.removeFromRight(body.getWidth() * 44 / 100);
        body.removeFromRight(8);
    }
    cameraFullscreen.setVisible(!cameraArea.isEmpty());
    cameraFullscreen.setBounds(cameraArea.reduced(10).removeFromTop(20).removeFromRight(90));
    thumbnailLane = {};
    if (!timelineThumbnails.empty() && body.getHeight() >= 130)
    {
        thumbnailLane = body.removeFromTop(50);
        body.removeFromTop(4);
    }
    const auto hasBacking = showAllTracks && take && take->hasBackingTrack;
    const auto hasMic = showAllTracks && take && take->hasMicrophone;
    const auto lanes = 2 + static_cast<int>(hasBacking) + static_cast<int>(hasMic);
    const auto laneHeight = std::max(0, (body.getHeight() - (lanes - 1) * 5) / lanes);
    dryLane = body.removeFromTop(laneHeight);
    body.removeFromTop(5);
    wetLane = body.removeFromTop(laneHeight);
    body.removeFromTop(5);
    backingLane = hasBacking ? body.removeFromTop(laneHeight) : juce::Rectangle<int> {};
    if (hasBacking)
        body.removeFromTop(5);
    microphoneLane = hasMic ? body : juce::Rectangle<int> {};
}
} // namespace cyfrin::ui
