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
}

PracticeView::PracticeView(Processor& owner, const juce::Value& colour, Layout viewLayout)
    : processor(owner), practice(*owner.standalonePractice()), recorder(*owner.standaloneRecorder()),
      colourSelection(colour), layout(viewLayout)
{
    setOpaque(layout == Layout::workspace);
    setTitle(layout == Layout::workspace ? "Practice" : "Backing track");
    formats.registerBasicFormats();
    for (auto* child : std::array<juce::Component*, 21> { &open, &play, &stop, &setA, &setB, &loop, &clearLoop, &loopTimes,
                                                        &position, &backingLevel, &guitarLevel, &trackName,
                                                        &time, &message, &speed, &keepPitch, &speedLabel,
                                                        &transpose, &transposeLabel, &backingLabel, &guitarLabel })
        addAndMakeVisible(*child);
    guitarLabel.setVisible(layout == Layout::workspace);
    guitarLevel.setVisible(layout == Layout::workspace);
    if (layout == Layout::workspace)
    {
        addAndMakeVisible(openSession);
        addAndMakeVisible(saveSession);
        addChildComponent(locateBacking);
        openSession.setTooltip("Open a saved practice session and restore its backing settings");
        saveSession.setTooltip("Save the current backing track, loop, playhead, and playback settings");
        openSession.onClick = [this] { chooseSession(false); };
        saveSession.onClick = [this] { chooseSession(true); };
        locateBacking.setTooltip("Choose the new location of the session's backing audio");
        locateBacking.onClick = [this] { chooseTrack(true); };
        metronome = std::make_unique<MetronomeControls>(processor);
        addAndMakeVisible(*metronome);
        tuner = std::make_unique<TunerView>(practice.tuner());
        addChildComponent(*tuner);
        tunerButton.setClickingTogglesState(true);
        tunerButton.setTitle("Show chromatic tuner");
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
    if (layout == Layout::embedded)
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
    speedLabel.setText("Speed", juce::dontSendNotification);
    transposeLabel.setText("Transpose", juce::dontSendNotification);
    for (auto* label : { &speedLabel, &transposeLabel })
    {
        label->setFont(font(12.0f));
        label->setColour(juce::Label::textColourId, secondary);
    }
    speed.setTitle("Backing track speed");
    speed.setTooltip("Change the backing track speed");
    for (std::size_t i = 0; i < speeds.size(); ++i)
        speed.addItem(String(juce::roundToInt(speeds[i] * 100.0f)) + "%", static_cast<int>(i) + 1);
    speed.onChange = [this]
    {
        if (const auto item = speed.getSelectedItemIndex(); item >= 0 && transportReady())
        {
            auto settings = practice.backingTrack().playbackSettings();
            settings.speed = speeds[static_cast<std::size_t>(item)];
            practice.setPlaybackSettings(settings);
        }
    };
    keepPitch.setClickingTogglesState(true);
    keepPitch.setTitle("Keep backing track pitch when changing speed");
    keepPitch.setTooltip("Keep the selected pitch when changing the backing track speed");
    keepPitch.onClick = [this]
    {
        if (transportReady())
        {
            auto settings = practice.backingTrack().playbackSettings();
            settings.keepPitch = keepPitch.getToggleState();
            practice.setPlaybackSettings(settings);
        }
    };
    transpose.setTitle("Backing track transposition in semitones");
    transpose.setTooltip("Shift the backing track by up to an octave without changing playback speed");
    for (auto semitones = AudioFilePlayer::minimumTranspose; semitones <= AudioFilePlayer::maximumTranspose; ++semitones)
        transpose.addItem((semitones > 0 ? "+" : "") + String(semitones) + " st",
                          semitones - AudioFilePlayer::minimumTranspose + 1);
    transpose.onChange = [this]
    {
        if (const auto index = transpose.getSelectedItemIndex(); index >= 0 && transportReady())
        {
            auto settings = practice.backingTrack().playbackSettings();
            settings.semitones = static_cast<std::int16_t>(index + AudioFilePlayer::minimumTranspose);
            practice.setPlaybackSettings(settings);
        }
    };

    position.setTitle("Backing track playhead");
    position.setTooltip("Drag or use the arrow keys to seek");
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
    initLevel(guitarLevel, guitarLabel, "Guitar", practice.guitarLevel());
    for (auto* slider : { &position, &backingLevel, &guitarLevel })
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
    if (layout == Layout::embedded)
        message.setJustificationType(juce::Justification::centredRight);

    timerCallback();
    startTimerHz(18);
}

PracticeView::~PracticeView() = default;

void PracticeView::visibilityChanged()
{
    refreshTuner();
}

void PracticeView::setDetailsVisible(bool visible)
{
    if (layout != Layout::embedded || detailsVisible == visible)
        return;
    detailsVisible = visible;
    for (auto* child : std::array<juce::Component*, 12> { &setA, &setB, &loop, &clearLoop, &loopTimes, &keepPitch,
                                                        &speed, &speedLabel, &transpose, &transposeLabel,
                                                        &backingLevel, &backingLabel })
        child->setVisible(visible);
    resized();
    repaint();
}

void PracticeView::refreshTuner()
{
    if (tuner)
        tuner->refresh();
}

void PracticeView::chooseTrack(bool relink)
{
    if (chooserOpen || !transportReady())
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

    refreshTuner();
    if (metronome && isShowing())
        metronome->refresh();
    auto& track = practice.backingTrack();
    const auto openingSession = practice.isOpeningSession();
    const auto loading = practice.isImporting() || openingSession;
    const auto imported = practice.importStatus();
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
    open.setEnabled(controlsReady && !chooserOpen);
    openSession.setEnabled(controlsReady && !chooserOpen);
    saveSession.setEnabled(editable && !chooserOpen);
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
    if (layout == Layout::embedded)
        play.setIcon(playingWithTake ? IconButton::Icon::none : playing ? IconButton::Icon::pause : IconButton::Icon::play);
    const auto start = imported.loop.enabled && imported.loop.a ? *imported.loop.a : 0.0;
    stop.setEnabled(editable && (playing || track.position() > start));
    speed.setEnabled(controlsReady);
    keepPitch.setEnabled(controlsReady);
    transpose.setEnabled(controlsReady);
    if (controlsReady)
    {
        const auto settings = track.playbackSettings();
        keepPitch.setToggleState(settings.keepPitch, juce::dontSendNotification);
        transpose.setSelectedItemIndex(settings.semitones - AudioFilePlayer::minimumTranspose, juce::dontSendNotification);
        const auto selectedSpeed = std::find(speeds.begin(), speeds.end(), settings.speed);
        if (selectedSpeed != speeds.end())
            speed.setSelectedItemIndex(static_cast<int>(selectedSpeed - speeds.begin()), juce::dontSendNotification);
        else
            speed.setText(String(juce::roundToInt(settings.speed * 100.0f)) + "%", juce::dontSendNotification);
    }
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
    time.setText(transportTime(seeking ? position.getValue() : track.position()) + " / " + transportTime(duration),
                 juce::dontSendNotification);
    if (isShowing())
        repaint(waveArea);
}

/// Draw the backing waveform in a flat lane with controls above and level controls below.
void PracticeView::paint(Graphics& graphics)
{
    drawPanel(graphics, getLocalBounds());
    drawChrome(graphics, getLocalBounds().withHeight(heading.getBottom()), layout == Layout::embedded);
    const auto compact = layout == Layout::embedded;
    drawText(graphics, compact ? "Backing track" : "Practice", heading, compact ? 15.0f : 22.0f, foreground,
             juce::Justification::centredLeft, true);

    graphics.setColour(recessed);
    graphics.fillRect(waveArea);
    drawDivider(graphics, 0.0f, static_cast<float>(getWidth()), static_cast<float>(waveArea.getY()));
    const auto plot = waveformBounds();
    graphics.setColour(inactive);
    graphics.drawHorizontalLine(plot.getCentreY(), static_cast<float>(plot.getX()), static_cast<float>(plot.getRight()));

    auto& track = practice.backingTrack();
    const auto length = track.duration();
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
    return waveArea.reduced(10, layout == Layout::embedded ? 4 : 12);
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

/// Use the available width for the backing track in both Practice and Review take.
void PracticeView::resized()
{
    const auto compact = layout == Layout::embedded;
    auto body = getLocalBounds().reduced(compact ? 12 : 16, compact ? 7 : 10);
    heading = body.removeFromTop(compact ? 23 : 38);
    if (compact)
        message.setBounds(heading.removeFromRight(std::min(480, heading.getWidth() / 2)));
    if (metronome)
    {
        metronome->setBounds(heading.removeFromRight(MetronomeControls::preferredWidth));
        heading.removeFromRight(12);
        auto tunerControl = heading.removeFromRight(80);
        tunerButton.setBounds(tunerControl.withSizeKeepingCentre(tunerControl.getWidth(), 28));
    }
    if (tuner && tuner->isVisible())
    {
        tuner->setBounds(body.removeFromTop(80));
        body.removeFromTop(8);
    }
    auto transport = body.removeFromTop(compact ? compactButtonHeight : desktopButtonHeight);
    open.setBounds(transport.removeFromLeft(108));
    transport.removeFromLeft(6);
    play.setBounds(transport.removeFromLeft(compact ? 62 : 82));
    transport.removeFromLeft(6);
    stop.setBounds(transport.removeFromLeft(compact ? iconButtonWidth : 70));
    transport.removeFromLeft(12);
    time.setBounds(transport.removeFromRight(152));
    if (!compact)
    {
        transport.removeFromRight(10);
        saveSession.setBounds(transport.removeFromRight(104));
        transport.removeFromRight(6);
        openSession.setBounds(transport.removeFromRight(104));
        transport.removeFromRight(12);
    }
    trackName.setBounds(transport);
    if (!compact)
    {
        auto feedback = body.removeFromTop(28);
        if (locateBacking.isVisible())
        {
            locateBacking.setBounds(feedback.removeFromRight(148).reduced(0, 1));
            feedback.removeFromRight(8);
        }
        message.setBounds(feedback);
    }
    if (!detailsVisible)
    {
        position.setBounds(body.removeFromBottom(18));
        waveArea = body.reduced(0, 2).withX(0).withWidth(getWidth());
        return;
    }
    auto loopControls = body.removeFromTop(compact ? 25 : 30);
    transpose.setBounds(loopControls.removeFromRight(78));
    transposeLabel.setBounds(loopControls.removeFromRight(66));
    loopControls.removeFromRight(8);
    speed.setBounds(loopControls.removeFromRight(80));
    speedLabel.setBounds(loopControls.removeFromRight(46));
    loopControls.removeFromRight(8);
    keepPitch.setBounds(loopControls.removeFromRight(87));
    loopControls.removeFromRight(8);
    for (auto* button : { &setA, &setB, &loop, &clearLoop })
    {
        button->setBounds(loopControls.removeFromLeft(62));
        loopControls.removeFromLeft(6);
    }
    loopTimes.setBounds(loopControls);
    body.removeFromTop(compact ? 5 : 8);

    auto levels = body.removeFromBottom(compact ? 29 : 58);
    if (compact)
    {
        backingLabel.setBounds(levels.removeFromLeft(85));
        backingLevel.setBounds(levels.removeFromLeft(std::min(290, levels.getWidth())));
    }
    else
    {
        auto left = levels.removeFromLeft((levels.getWidth() - 22) / 2);
        levels.removeFromLeft(22);
        backingLabel.setBounds(left.removeFromTop(23));
        backingLevel.setBounds(left);
        guitarLabel.setBounds(levels.removeFromTop(23));
        guitarLevel.setBounds(levels);
    }
    body.removeFromBottom(compact ? 2 : 6);
    position.setBounds(body.removeFromBottom(compact ? 20 : 26));
    body.removeFromBottom(3);
    waveArea = body.withX(0).withWidth(getWidth());
}
} // namespace cyfrin::ui
