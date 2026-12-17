#include "ui/components/recorder/RecordingProjectView.h"
#include "ui/components/recorder/TimelineZoom.h"

#include "apps/plugin/Processor.h"
#include "core/audio/Tempo.h"
#include "features/practice/PracticeSession.h"
#include "features/recorder/ProjectPlayback.h"
#include "features/recorder/PortableProject.h"
#include "features/recorder/PortableRigAssets.h"
#include "features/recorder/TakeReamp.h"
#include "infrastructure/devices/AudioFilePlayer.h"
#include "ui/controls/TransportTime.h"
#include "ui/theme/StudioTheme.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <numeric>

namespace cyfrin::ui
{
namespace
{
constexpr int rulerHeight = 30, headerWidth = 216, compactHeight = 30;
constexpr int standardTrackHeight = 72, expandedTrackHeight = 88;
constexpr std::array trackHeights { standardTrackHeight, expandedTrackHeight, 124, 176 };
constexpr int trackHeightMenuStart = 50;
constexpr int fillTrackHeightMenuItem = trackHeightMenuStart + static_cast<int>(trackHeights.size());
constexpr auto openFlags = juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles;
constexpr auto saveFlags = juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles;
constexpr auto audioPatterns = "*.wav;*.mp3;*.aif;*.aiff;*.flac;*.ogg";
constexpr auto recentProjectsKey = "recentProjectManifests";
constexpr int maximumRecentProjects = 12;
constexpr std::array<const char*, 9> roleNames { "Guitar | DI + rig", "Dry guitar | Input 1", "Mono | Input 1",
    "Mono | Input 2", "Backing track", "Audio track", "Reamped", "Bass | DI + rig", "Stereo | Inputs 1 and 2" };
const juce::StringArray outputNames { "Master", "Group 1", "Group 2", "Group 3", "Group 4" };
const juce::StringArray colourNames { "Gold", "Blue", "Green", "Rose", "Violet", "Teal" };
const std::array<juce::Colour, ProjectTimelineSettings::trackColourCount> trackColours {
    accent, juce::Colour(0xff8db8e9), juce::Colour(0xff9fc68c), juce::Colour(0xffe294aa),
    juce::Colour(0xffbfa1e5), juce::Colour(0xff78c9bb) };
constexpr int maximumTimelineWidth = 4 * 1024 * 1024;

/// Keep painted labels and native controls aligned at both compact and expanded track heights.
struct TrackHeaderLayout
{
    /// Fit the control stack inside the lane while keeping it anchored near the top.
    TrackHeaderLayout(int top, int laneHeight)
    {
        const auto expanded = laneHeight >= expandedTrackHeight;
        auto area = juce::Rectangle<int> { 0, top, headerWidth, expanded ? expandedTrackHeight : standardTrackHeight };
        area.reduce(10, 0);
        area.removeFromTop(expanded ? 6 : 4);
        auto title = area.removeFromTop(expanded ? 22 : 18);
        // Align the menu with the header divider while keeping its full click target inside the lane.
        title.setRight(headerWidth - 2);
        settings = title.removeFromRight(26);
        number = title.removeFromLeft(22);
        name = title.withTrimmedRight(3);
        meter = area.removeFromRight(22).withTrimmedTop(2).withTrimmedBottom(expanded ? 8 : 4);
        area.removeFromRight(8);
        route = area.removeFromTop(expanded ? 15 : 13);
        area.removeFromTop(expanded ? 3 : 2);
        actions = area.removeFromTop(expanded ? 20 : 17);
        area.removeFromTop(expanded ? 3 : 2);
        mix = area.removeFromTop(expanded ? 18 : 14);
    }

    juce::Rectangle<int> number, name, settings, route, actions, mix, meter;
};

/// Format a hardware input using its one-based position in the enabled device channel order.
juce::String inputName(RecorderInputRange input)
{
    return input.channels == 2 ? "Inputs " + juce::String(input.first + 1) + " and " + juce::String(input.first + 2)
                               : "Input " + juce::String(input.first + 1);
}

/// Use the take folder and original file name to keep source files in their Recorder recovery layout.
juce::String stemPath(const juce::File& file)
{
    return "takes/" + file.getParentDirectory().getFileName() + "/" + file.getFileName();
}

/// Prepared secondary engine and archived state shared between monitor and capture setup.
struct SecondaryRigSetup
{
    juce::Result result = juce::Result::ok();
    juce::MemoryBlock state;
    std::shared_ptr<PreparedRecordingRig> rig;
};

/// Decode portable assets and allocate independent DSP storage on the file worker.
SecondaryRigSetup loadSecondaryRig(Processor& processor, const juce::File& file, int rate)
{
    SecondaryRigSetup setup;
    setup.result = readRigSnapshot(file, setup.state);
    if (setup.result.failed())
        return setup;
    try
    {
        if (const auto rig = processor.decodeReampRig(setup.state))
            setup.rig = std::make_shared<PreparedRecordingRig>(*rig, rate);
        else
            setup.result = juce::Result::fail("The second track's saved rig is missing an asset or is incompatible.");
    }
    catch (const std::exception& error)
    {
        setup.result = juce::Result::fail("Could not prepare the second rig. " + juce::String::fromUTF8(error.what()));
    }
    return setup;
}
} // namespace

/// Draws cached source waveforms against integer project frames, and hosts one set of native controls per track.
class RecordingProjectView::Timeline final : public juce::Component
{
public:
    /// Attach a header layer over the scrolling waveform. Its controls retain normal JUCE hit testing.
    explicit Timeline(RecordingProjectView& view) : owner(view)
    {
        addAndMakeVisible(headers);
    }
    friend class RecordingProjectView;

    /// Bring a manually moved playhead into view without changing the vertical track scroll.
    void revealPlayhead()
    {
        auto& viewport = owner.viewport;
        const auto view = waveformView();
        const auto x = xAt(owner.cursor);
        if (!view.isEmpty() && (x < view.getX() || x >= view.getRight()))
            viewport.setViewPosition(x - view.getWidth() / 2 - headerWidth, view.getY());
    }

    /// Follow playback or capture in the waveform viewport, yielding to manual drags on the message thread.
    void followPlayhead()
    {
        auto& viewport = owner.viewport;
        auto& scrollbar = viewport.getHorizontalScrollBar();
        const auto view = waveformView();
        if (!isShowing() || view.isEmpty() || !scrollbar.isVisible() || panStartOffset || scrollbar.isMouseButtonDown())
            return;

        const auto start = juce::roundToInt(playbackFollowStart(xAt(owner.cursor), view.getX(), view.getWidth()));
        if (start != view.getX())
            viewport.setViewPosition(start - headerWidth, view.getY());
    }

    /// Create and bind native controls for each lane on the message thread.
    void rebuild()
    {
        const auto count = owner.project.tracks.size();
        while (rows.size() > count)
            rows.pop_back();
        while (rows.size() < count)
        {
            const auto index = static_cast<int>(rows.size());
            auto row = std::make_unique<Row>();
            for (auto* button : std::array<juce::Button*, 5> { &row->arm, &row->monitor, &row->mute, &row->solo, &row->settings })
                headers.addAndMakeVisible(*button);
            row->arm.setTooltip("Arm this track for recording");
            row->arm.setToggleable(true);
            row->monitor.setClickingTogglesState(true);
            row->monitor.setTooltip("Hear this armed input while stopped or overdubbing");
            row->monitor.setTitle("Software monitoring for track " + juce::String(index + 1));
            row->monitor.onClick = [this, index] { owner.toggleInputMonitor(index); };
            row->mute.setTooltip("Mute track");
            row->mute.setToggleable(true);
            row->solo.setTooltip("Solo track");
            row->solo.setToggleable(true);
            row->settings.setTooltip("Track settings and rig");
            row->settings.setColour(juce::TextButton::buttonColourId, juce::Colours::transparentBlack);
            row->arm.setTitle("Arm track " + juce::String(index + 1));
            row->mute.setTitle("Mute track " + juce::String(index + 1));
            row->solo.setTitle("Solo track " + juce::String(index + 1));
            row->settings.setTitle("Settings for track " + juce::String(index + 1));
            row->arm.onClick = [this, index] { owner.toggleArm(index); };
            row->settings.onClick = [this, index] { owner.showTrackSettings(index); };
            row->gain.setTitle("Track " + juce::String(index + 1) + " volume in dB");
            row->pan.setTitle("Track " + juce::String(index + 1) + " pan or balance");
            row->gain.setTooltip("Volume (dB). Double-click for unity gain.");
            row->pan.setTooltip("Pan or balance (%). Double-click to center.");
            row->gain.setRange(-60.0, 12.0, 0.1);
            row->pan.setRange(-100.0, 100.0, 1.0);
            row->gain.setNumDecimalPlacesToDisplay(1);
            row->gain.setTextValueSuffix(" dB");
            row->pan.textFromValueFunction = [](double percent)
            {
                if (percent == 0.0)
                    return juce::String("C");
                return juce::String(percent < 0.0 ? "L " : "R ") + juce::String(juce::roundToInt(std::abs(percent))) + "%";
            };
            for (auto* slider : { &row->gain, &row->pan })
            {
                slider->setSliderStyle(juce::Slider::LinearHorizontal);
                slider->setTextBoxStyle(juce::Slider::TextBoxRight, true, slider == &row->gain ? 51 : 44, 16);
                slider->setColour(juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
                slider->setColour(juce::Slider::textBoxTextColourId, secondary);
                slider->setSliderSnapsToMousePosition(false);
                slider->setDoubleClickReturnValue(true, 0.0);
                slider->updateText();
                headers.addAndMakeVisible(*slider);
            }
            row->gain.onValueChange = [this, index, slider = &row->gain]
            {
                const auto& track = owner.project.tracks[static_cast<std::size_t>(index)];
                owner.editMixer(index, { static_cast<float>(slider->getValue()), track.pan, track.mute, track.solo });
            };
            row->pan.onValueChange = [this, index, slider = &row->pan]
            {
                const auto& track = owner.project.tracks[static_cast<std::size_t>(index)];
                owner.editMixer(index, { track.gainDb, static_cast<float>(slider->getValue() / 100.0), track.mute, track.solo });
            };
            const auto toggle = [this, index](bool solo)
            {
                const auto& track = owner.project.tracks[static_cast<std::size_t>(index)];
                owner.editMixer(index, { track.gainDb, track.pan, solo ? track.mute : !track.mute,
                                         solo ? !track.solo : track.solo });
            };
            row->mute.onClick = [toggle] { toggle(false); };
            row->solo.onClick = [toggle] { toggle(true); };
            rows.push_back(std::move(row));
        }
        resized();
        synchronize();
    }

    /// Update lane controls from the project, and levels from the current arrangement playback.
    void synchronize(const ProjectPlayback::Meters& levels = {})
    {
        const auto enabled = owner.canEdit();
        const auto mixing = owner.canEditMixer();
        for (std::size_t i = 0; i < rows.size(); ++i)
        {
            const auto& track = owner.project.tracks[i];
            auto& row = *rows[i];
            const auto inputTrack = isProjectInputTrack(track.role);
            row.arm.setVisible(inputTrack);
            row.arm.setEnabled(enabled && inputTrack);
            row.monitor.setVisible(inputTrack);
            row.monitor.setEnabled(owner.canEditMixer() && owner.inputAvailable(static_cast<int>(i)));
            row.monitor.setToggleState(track.monitorsInput(), juce::dontSendNotification);
            row.mute.setEnabled(mixing);
            row.solo.setEnabled(mixing);
            row.gain.setEnabled(mixing);
            row.pan.setEnabled(mixing);
            row.gain.setValue(track.gainDb, juce::dontSendNotification);
            row.pan.setValue(static_cast<double>(track.pan) * 100.0, juce::dontSendNotification);
            row.level = levels.tracks[i];
            row.settings.setEnabled(enabled);
            row.arm.setToggleState(owner.isTrackArmed(static_cast<int>(i)), juce::dontSendNotification);
            row.mute.setToggleState(track.mute, juce::dontSendNotification);
            row.solo.setToggleState(track.solo, juce::dontSendNotification);
        }
        repaint();
    }

    /// Keep the left column fixed horizontally while it scrolls vertically with its waveform lanes.
    void moved() override
    {
        headers.setTopLeftPosition(-getX(), 0);
    }

    /// Keep the fixed header over the waveform and align its controls within each lane.
    void resized() override
    {
        headers.setBounds(-getX(), 0, headerWidth, getHeight());
        const auto laneHeight = owner.trackLaneHeight();
        for (std::size_t i = 0; i < rows.size(); ++i)
        {
            auto& row = *rows[i];
            const TrackHeaderLayout layout(rulerHeight + static_cast<int>(i) * laneHeight, laneHeight);
            auto mix = layout.mix;
            row.gain.setBounds(mix.removeFromLeft(mix.getWidth() / 2));
            row.pan.setBounds(mix.withTrimmedLeft(5));
            row.settings.setBounds(layout.settings);
            auto buttons = layout.actions;
            const auto buttonWidth = (buttons.getWidth() + 3) / 4;
            const auto place = [&](juce::Button& button)
            {
                button.setBounds(buttons.removeFromLeft(buttonWidth).withTrimmedRight(3));
            };
            if (isProjectInputTrack(owner.project.tracks[i].role))
            {
                place(row.arm);
                place(row.monitor);
            }
            place(row.mute);
            place(row.solo);
        }
    }

    /// Draw the ruler and waveform to the right of the fixed header column.
    void paint(juce::Graphics& graphics) override
    {
        const auto left = headers.getRight();
        if (!graphics.reduceClipRegion({ left, 0, getWidth() - left, getHeight() }))
            return;
        const auto laneHeight = owner.trackLaneHeight();
        graphics.fillAll(recessed);
        graphics.setColour(raised);
        graphics.fillRect(left, 0, getWidth() - left, rulerHeight);
        paintRuler(graphics);
        if (owner.project.loopEnabled || (owner.pending && owner.pending->placement.loopFrames > 0))
        {
            graphics.setColour(accent.withAlpha(0.12f));
            graphics.fillRect(xAt(owner.project.loop.start), 0,
                xAt(owner.project.loop.end) - xAt(owner.project.loop.start), getHeight());
        }
        if (const auto& selection = owner.timeSelection)
        {
            graphics.setColour(accent.withAlpha(0.20f));
            graphics.fillRect(xAt(selection->start), 0, xAt(selection->end) - xAt(selection->start), getHeight());
        }
        for (std::size_t i = 0; i < owner.project.tracks.size(); ++i)
        {
            const auto y = rulerHeight + static_cast<int>(i) * laneHeight;
            const auto& track = owner.project.tracks[i];
            const auto colour = trackColours[static_cast<std::size_t>(track.colour)];
            graphics.setColour(raised);
            graphics.drawHorizontalLine(y + laneHeight - 1, static_cast<float>(left), static_cast<float>(getWidth()));
            for (std::size_t clipIndex = 0; clipIndex < track.clips.size(); ++clipIndex)
            {
                const auto& clip = track.clips[clipIndex];
                if (owner.project.isActive(clip))
                    paintClip(graphics, clip, y, colour, owner.selectedClipIds.contains(clip.id), track.mute || clip.mute);
            }
        }
        for (const auto& marker : owner.project.markers)
        {
            const auto x = xAt(marker.position);
            graphics.setColour(accent.withAlpha(0.55f));
            graphics.drawVerticalLine(x, 16.0f, static_cast<float>(getHeight()));
            graphics.setFont(font(10));
            graphics.drawText(marker.name, x + 3, 15, 80, 13, juce::Justification::centredLeft, true);
        }
        const auto capturing = owner.pending && owner.recordingPreview.frames > 0;
        if (capturing)
        {
            const auto& take = *owner.pending;
            const auto range = take.placement.loopFrames;
            const auto frames = owner.recordingPreview.frames;
            const auto passStart = range > 0 ? ((frames - 1) / range) * range : 0;
            const auto draw = [&](int track, auto peaks)
            {
                const auto start = take.placement.start;
                const auto y = rulerHeight + track * laneHeight;
                const auto left = xAt(start);
                const auto width = std::max(2, xAt(start + frames - passStart) - left);
                graphics.setColour(juce::Colours::tomato.withAlpha(0.24f));
                graphics.fillRect(left, y + 3, width, laneHeight - 6);
                paintRecordingPeaks(graphics, start, passStart, y, peaks);
            };
            const auto rig = take.placement.dual;
            draw(take.track, [rig](const auto& bin) { return rig ? bin.processed : bin.dry; });
            for (std::size_t index = 0; index < owner.project.tracks.size(); ++index)
            {
                const auto& lane = owner.project.tracks[index];
                const auto& inputs = take.placement.additionalTracks;
                const auto stem = std::ranges::find(inputs, lane.id);
                if (stem != inputs.end())
                    draw(static_cast<int>(index), [slot = static_cast<int>(stem - inputs.begin()), other = take.placement.secondRigStem](const auto& bin)
                    {
                        return slot == other ? bin.secondRig : bin.additional[static_cast<std::size_t>(slot)];
                    });
            }
        }
        graphics.setColour(capturing ? juce::Colours::tomato : accent);
        graphics.drawVerticalLine(xAt(owner.cursor), 0.0f, static_cast<float>(getHeight()));
    }

    /// Begin a timeline pan, clip selection, or independent range on the ruler.
    void mouseDown(const juce::MouseEvent& event) override
    {
        dragTrack = dragClip = -1;
        dragId.clear();
        rangeStart.reset();
        if (event.mods.isMiddleButtonDown())
        {
            if (event.x >= headers.getRight() && owner.viewport.getHorizontalScrollBar().isVisible())
            {
                panStartOffset = owner.viewport.getViewPositionX();
                setMouseCursor(juce::MouseCursor::DraggingHandCursor);
            }
            return;
        }
        if (!owner.canEdit())
            return;
        owner.grabKeyboardFocus();
        const auto frame = frameAt(event.x);
        if (event.y < rulerHeight && event.x >= headers.getRight() && !event.mods.isPopupMenu())
        {
            owner.timeSelection.reset();
            if (event.mods.isShiftDown())
                rangeStart = frame;
        }
        if (event.y >= rulerHeight)
        {
            const auto lane = (event.y - rulerHeight) / owner.trackLaneHeight();
            if (lane < static_cast<int>(owner.project.tracks.size()))
            {
                const auto& clips = owner.project.tracks[static_cast<std::size_t>(lane)].clips;
                int selected = -1;
                if (event.x >= headers.getRight())
                    for (int i = static_cast<int>(clips.size()) - 1; i >= 0; --i)
                    {
                        const auto& clip = clips[static_cast<std::size_t>(i)];
                        if (owner.project.isActive(clip) && event.x >= xAt(clip.start)
                            && event.x < std::max(xAt(clip.start) + 2, xAt(clip.start + clip.length)))
                        {
                            selected = i;
                            dragTrack = lane;
                            dragClip = i;
                            dragId = clip.id;
                            dragOffset = frame - clip.start;
                            break;
                        }
                    }
                if (selected >= 0 && event.mods.isCommandDown() && !event.mods.isPopupMenu())
                {
                    owner.toggleClipSelection(lane, selected);
                    dragTrack = dragClip = -1;
                }
                else
                    owner.selectTrack(lane, selected, selected >= 0 && owner.selectedClipIds.contains(clips[static_cast<std::size_t>(selected)].id));
            }
        }
        if (event.x >= headers.getRight())
            owner.seek(event.mods.isShiftDown() ? frame : owner.project.snapFrame(frame, snapTolerance()));
        if (event.mods.isPopupMenu() && dragClip >= 0)
            owner.showClipMenu(event.getScreenPosition());
    }

    /// Pan the visible timeline or extend a ruler selection during a drag.
    void mouseDrag(const juce::MouseEvent& event) override
    {
        if (panStartOffset)
        {
            // Measure against the viewport because the timeline component moves as it scrolls.
            const auto distance = event.getEventRelativeTo(&owner.viewport).getDistanceFromDragStartX();
            owner.viewport.setViewPosition(*panStartOffset - distance, owner.viewport.getViewPositionY());
            return;
        }
        if (!rangeStart || !owner.canEdit())
            return;
        const auto frame = frameAt(event.x);
        owner.timeSelection = ProjectLoop { std::min(*rangeStart, frame), std::max(*rangeStart, frame) };
        repaint();
    }

    /// Finish a view pan or commit a clip move as one arrangement edit.
    void mouseUp(const juce::MouseEvent& event) override
    {
        if (panStartOffset)
        {
            mouseDrag(event);
            panStartOffset.reset();
            setMouseCursor(juce::MouseCursor::NormalCursor);
            return;
        }
        rangeStart.reset();
        if (!owner.canEdit() || dragTrack < 0 || dragClip < 0 || event.mods.isPopupMenu() || !event.mouseWasDraggedSinceMouseDown()
            || static_cast<std::size_t>(dragTrack) >= owner.project.tracks.size())
            return;
        const auto destination = (event.y - rulerHeight) / owner.trackLaneHeight();
        if (event.y < rulerHeight || static_cast<std::size_t>(destination) >= owner.project.tracks.size())
            return;
        const auto& lane = owner.project.tracks[static_cast<std::size_t>(dragTrack)].clips;
        if (static_cast<std::size_t>(dragClip) >= lane.size() || lane[static_cast<std::size_t>(dragClip)].id != dragId)
            return;
        const auto& anchor = lane[static_cast<std::size_t>(dragClip)];
        const auto target = frameAt(event.x) - dragOffset;
        owner.moveSelectedClips(dragTrack, dragClip, destination,
            event.mods.isShiftDown() ? target : owner.project.snapFrame(target, snapTolerance(), anchor.id));
    }

    /// Route the vertical, horizontal, and combined wheel gestures over the timeline.
    void mouseWheelMove(const juce::MouseEvent& event, const juce::MouseWheelDetails& wheel) override
    {
        if (event.x >= headers.getRight())
        {
            if (event.y >= rulerHeight && !owner.project.tracks.empty())
            {
                if (const auto step = trackWheelStep(event, wheel, combinedZoomModifiers); step != 0)
                {
                    owner.zoomBoth(step, event.getPosition());
                    return;
                }
                if (const auto step = trackWheelStep(event, wheel); step != 0)
                {
                    owner.zoomTrackLanes(step, event.y);
                    return;
                }
            }
            if (const auto factor = timelineWheelZoom(event, wheel); factor != 1.0)
            {
                owner.zoomTimeline(factor, event.x);
                return;
            }
        }
        Component::mouseWheelMove(event, wheel);
    }

private:
    /// Paint the fixed track column. Unoccupied pixels pass selection and wheel events to the timeline.
    struct TrackHeaders final : juce::Component
    {
        explicit TrackHeaders(Timeline& host) : timeline(host)
        {
            setOpaque(true);
            setInterceptsMouseClicks(false, true);
        }

        void paint(juce::Graphics& graphics) override { timeline.paintTrackHeaders(graphics); }

        Timeline& timeline;
    };

    /// Return the visible portion of the timeline in content coordinates after the header column.
    juce::Rectangle<int> waveformView() const
    {
        return owner.viewport.getViewArea().withTrimmedLeft(headerWidth);
    }

    /// Separate the track identity, routing, and stereo levels inside the fixed header.
    void paintTrackHeaders(juce::Graphics& graphics) const
    {
        graphics.fillAll(recessed);
        graphics.setColour(raised);
        graphics.fillRect(0, 0, headerWidth, rulerHeight);
        graphics.setColour(secondary);
        graphics.setFont(font(12));
        graphics.drawText("Tracks", 9, 0, headerWidth - 18, rulerHeight, juce::Justification::centredLeft);
        const auto laneHeight = owner.trackLaneHeight();
        for (std::size_t i = 0; i < owner.project.tracks.size(); ++i)
        {
            const auto y = rulerHeight + static_cast<int>(i) * laneHeight;
            if (!graphics.clipRegionIntersects({ 0, y, headerWidth, laneHeight }))
                continue;
            const auto& track = owner.project.tracks[i];
            const auto selected = owner.selectedTrack == static_cast<int>(i);
            const auto colour = trackColours[static_cast<std::size_t>(track.colour)];
            const TrackHeaderLayout layout(y, laneHeight);
            graphics.setColour(selected ? raised.interpolatedWith(colour, 0.07f) : panel);
            graphics.fillRect(0, y, headerWidth, laneHeight - 1);
            graphics.setColour(colour.withAlpha(selected ? 1.0f : 0.70f));
            graphics.fillRect(0, y, selected ? 3 : 2, laneHeight - 1);
            graphics.setFont(font(11));
            graphics.drawText(juce::String(static_cast<int>(i + 1)), layout.number, juce::Justification::centredLeft, false);
            graphics.setColour(foreground);
            graphics.setFont(font(13, true));
            graphics.drawText(track.name, layout.name, juce::Justification::centredLeft, true);
            graphics.setColour(secondary);
            graphics.setFont(font(11));
            const auto route = track.outputGroup > 0 ? "  |  " + outputNames[track.outputGroup] : juce::String {};
            auto subtitle = juce::String(roleNames[static_cast<std::size_t>(track.role)]);
            if (isProjectInputTrack(track.role))
                subtitle = subtitle.upToFirstOccurrenceOf(" | ", false, false) + " | " + inputName(track.inputRange())
                    + (isProjectRigTrack(track.role) ? (track.capturesDry(owner.project.captureRigDI) ? " + DI/rig" : " + rig") : "");
            graphics.drawText(subtitle + route, layout.route, juce::Justification::centredLeft, true);
            if (i < rows.size())
                paintTrackMeter(graphics, rows[i]->level, layout.meter);
        }
        drawVerticalDivider(graphics, static_cast<float>(headerWidth - 1), 0.0f, static_cast<float>(getHeight()));
    }

    /// Own one lane’s controls and the latest metering snapshot on the message thread.
    struct Row
    {
        juce::TextButton arm { "Arm" }, monitor { "Mon" }, mute { "Mute" }, solo { "Solo" };
        IconButton settings { "Track settings", IconButton::Icon::verticalEllipsis };
        juce::Slider gain, pan;
        ProjectPlayback::Meter level;
    };

    /// Draw two bottom-up peak meters over -60 to 0 dBFS and mark held clipping above them.
    static void paintTrackMeter(juce::Graphics& graphics, const ProjectPlayback::Meter& level, juce::Rectangle<int> area)
    {
        const auto cap = area.removeFromTop(2).reduced(4, 0);
        area.removeFromTop(2);
        auto labels = area.removeFromBottom(9).reduced(2, 0);
        auto bars = area.reduced(3, 0);
        for (std::size_t channel = 0; channel < level.peak.size(); ++channel)
        {
            auto bar = bars.removeFromLeft(6).toFloat();
            bars.removeFromLeft(4);
            graphics.setColour(recessed);
            graphics.fillRect(bar);
            const auto db = juce::Decibels::gainToDecibels(level.peak[channel], -60.0f);
            const auto fraction = std::clamp((db + 60.0f) / 60.0f, 0.0f, 1.0f);
            graphics.setColour(db >= 0.0f ? juce::Colours::tomato : db >= -6.0f ? accent : green);
            graphics.fillRect(bar.removeFromBottom(bar.getHeight() * fraction));
            graphics.setColour(muted);
            graphics.setFont(font(8));
            graphics.drawText(channel == 0 ? "L" : "R", labels.removeFromLeft(8), juce::Justification::centred, false);
            labels.removeFromLeft(2);
        }
        if (level.clipped)
        {
            graphics.setColour(juce::Colours::tomato);
            graphics.fillRect(cap);
        }
    }

    /// Draw visible grid lines at an interval that remains legible at the current horizontal zoom.
    void paintRuler(juce::Graphics& graphics)
    {
        using Grid = ProjectTimelineSettings::Grid;
        const auto grid = owner.project.timeline.grid;
        const auto frames = owner.visibleFrames();
        const auto width = std::max(1, getWidth() - headerWidth - 1);
        const auto minimumFrames = (grid == Grid::seconds ? 64.0 : 40.0) * static_cast<double>(frames) / width;
        const auto step = grid == Grid::seconds ? timelineTickInterval(minimumFrames / owner.project.sampleRate)
                                                   * owner.project.sampleRate
                                                : owner.project.gridStepFrames();
        const auto unitsPerTick = grid == Grid::sixteenth ? 1 : grid == Grid::eighth ? 2 : 4;
        const auto unitsPerBeat = 16 / owner.project.meter.beatUnit;
        const auto ticksPerLabel = std::lcm(unitsPerTick, unitsPerBeat) / unitsPerTick;
        auto stride = grid == Grid::seconds ? std::int64_t { 1 }
            : std::max<std::int64_t>(1, static_cast<std::int64_t>(std::ceil(minimumFrames / step)));
        if (grid != Grid::seconds && grid != Grid::bar && stride > 1)
            stride = ((stride + ticksPerLabel - 1) / ticksPerLabel) * ticksPerLabel;

        const auto visible = graphics.getClipBounds();
        const auto firstFrame = frameAt(visible.getX());
        const auto lastFrame = frameAt(visible.getRight());
        const auto firstTick = static_cast<std::int64_t>(std::floor(firstFrame / step / stride)) * stride;
        for (auto tick = firstTick; ; tick += stride)
        {
            const auto frame = std::llround(static_cast<double>(tick) * step);
            if (frame > lastFrame)
                break;
            const auto x = xAt(frame);
            graphics.setColour(raised.brighter(0.12f));
            graphics.drawVerticalLine(x, static_cast<float>(rulerHeight), static_cast<float>(getHeight()));
            graphics.setColour(secondary);
            juce::String label;
            if (grid == Grid::seconds)
                label = timelineTickLabel(static_cast<double>(frame) / owner.project.sampleRate,
                                          step * stride / owner.project.sampleRate);
            else if (grid == Grid::bar)
                label = juce::String(tick + 1);
            else if (tick % ticksPerLabel == 0)
            {
                const auto beat = tick * unitsPerTick / unitsPerBeat;
                const auto beatsPerBar = owner.project.meter.beats;
                label = juce::String(beat / beatsPerBar + 1) + "." + juce::String(beat % beatsPerBar + 1);
            }
            if (label.isNotEmpty())
                graphics.drawText(label, x + 3, 0, 64, rulerHeight, juce::Justification::centredLeft);
        }
    }

    /// Convert a fixed screen-space snap radius into project samples at the current zoom.
    std::int64_t snapTolerance() const noexcept
    {
        return std::max<std::int64_t>(1, frameAt(headerWidth + 8));
    }

    int xAt(std::int64_t frame) const noexcept
    {
        return headerWidth + static_cast<int>(std::clamp(static_cast<double>(frame) / owner.visibleFrames(), 0.0, 1.0)
                                             * std::max(1, getWidth() - headerWidth - 1));
    }

    std::int64_t frameAt(int x) const noexcept
    {
        return std::llround(std::clamp(static_cast<double>(x - headerWidth) / std::max(1, getWidth() - headerWidth - 1),
                                      0.0, 1.0) * owner.visibleFrames());
    }

    /// Use the original source range so edits update the waveform without regenerating cached peaks.
    void paintClip(juce::Graphics& graphics, const ProjectClip& clip, int y, juce::Colour colour, bool selected, bool muted)
    {
        const auto x = xAt(clip.start);
        auto area = juce::Rectangle<int>(x, y + 3, std::max(2, xAt(clip.start + clip.length) - x), owner.trackLaneHeight() - 6);
        if (!graphics.clipRegionIntersects(area))
            return;
        graphics.setColour(selected ? colour.withAlpha(0.32f) : raised.brighter(0.14f));
        graphics.fillRoundedRectangle(area.toFloat(), 3.0f);
        if (selected)
        {
            graphics.setColour(colour);
            graphics.drawRoundedRectangle(area.toFloat().reduced(0.5f), 3.0f, 1.0f);
        }
        if (area.getWidth() < 5)
            return;
        area.reduce(0, 2);
        const auto text = area.removeFromTop(15).reduced(3, 0);
        graphics.setColour(muted ? secondary : foreground);
        graphics.setFont(font(11));
        const auto label = clip.name.isNotEmpty() ? clip.name : clip.asset.fromLastOccurrenceOf("/", false, false).dropLastCharacters(4);
        graphics.drawFittedText(label, text, juce::Justification::centredLeft, 1);
        if (const auto waveform = owner.thumbnails.find(clip.asset); waveform != owner.thumbnails.end())
        {
            // Draw just the visible portion so the thumbnail cache is bounded by viewport width at deep zoom.
            const auto visible = graphics.getClipBounds().getIntersection(area);
            if (visible.isEmpty())
                return;
            const auto rate = static_cast<double>(owner.project.sampleRate);
            const auto framesPerPixel = static_cast<double>(clip.length) / area.getWidth();
            const auto firstFrame = clip.offset + (visible.getX() - area.getX()) * framesPerPixel;
            const auto lastFrame = firstFrame + visible.getWidth() * framesPerPixel;
            graphics.setColour(muted ? secondary.withAlpha(0.5f) : colour.withAlpha(0.85f));
            waveform->second->drawChannels(graphics, area.withX(visible.getX()).withWidth(visible.getWidth()),
                                            firstFrame / rate, lastFrame / rate, static_cast<float>(owner.waveformHeight()));
        }
    }

    /// Draw the requested input's peak bins from the disk writer at the current pass position.
    void paintRecordingPeaks(juce::Graphics& graphics, std::int64_t start, std::int64_t passStart, int y, auto peaksFor) const
    {
        const auto& preview = owner.recordingPreview;
        const auto area = graphics.getClipBounds();
        const auto height = (owner.trackLaneHeight() - 10) * 0.5f;
        const auto centre = y + owner.trackLaneHeight() * 0.5f;
        const auto scale = static_cast<float>(owner.waveformHeight());
        graphics.setColour(juce::Colours::tomato.brighter(0.3f));
        const auto first = static_cast<std::size_t>(passStart / preview.framesPerBin);
        for (std::size_t i = first; i < preview.bins.size(); ++i)
        {
            const auto position = std::max<std::int64_t>(0, static_cast<std::int64_t>(i) * preview.framesPerBin - passStart);
            const auto x = xAt(start + position);
            if (x < area.getX() || x >= area.getRight())
                continue;
            const auto peaks = peaksFor(preview.bins[i]);
            const auto top = centre - height * std::clamp(peaks.maximum * scale, -1.0f, 1.0f);
            const auto bottom = centre - height * std::clamp(peaks.minimum * scale, -1.0f, 1.0f);
            graphics.drawVerticalLine(x, top, std::max(top + 1.0f, bottom));
        }
    }

    RecordingProjectView& owner;
    TrackHeaders headers { *this };
    std::vector<std::unique_ptr<Row>> rows;
    int dragTrack = -1, dragClip = -1;
    juce::String dragId;
    std::int64_t dragOffset = 0;
    std::optional<std::int64_t> rangeStart;
    std::optional<int> panStartOffset; // Viewport x at the start of a middle-button drag.
};

/// Scrollable live channel strips with a master strip pinned at the right.
class RecordingProjectView::Mixer final : public juce::Component
{
public:
    explicit Mixer(RecordingProjectView& view) : owner(view), master(view, -1)
    {
        viewport.setViewedComponent(&channelBank, false);
        viewport.setScrollBarsShown(false, true);
        addAndMakeVisible(viewport);
        addAndMakeVisible(master);
    }

    /// Keep control values and measured levels aligned with the current arrangement track order.
    void sync(const ProjectPlayback::Meters& levels)
    {
        const auto mixer = owner.project.mixSettings();
        const auto count = static_cast<std::size_t>(mixer.trackCount);
        const auto layoutChanged = strips.size() != count;
        while (strips.size() > count)
            strips.pop_back();
        if (strips.size() < count)
        {
            while (strips.size() < count)
            {
                auto strip = std::make_unique<Strip>(owner, static_cast<int>(strips.size()));
                channelBank.addAndMakeVisible(*strip);
                strips.push_back(std::move(strip));
            }
        }
        if (layoutChanged)
            resized();

        const auto editable = owner.canEditMixer();
        const auto canArm = owner.canEdit();
        for (std::size_t i = 0; i < count; ++i)
        {
            const auto index = static_cast<int>(i);
            const auto& track = owner.project.tracks[i];
            const auto inputTrack = isProjectInputTrack(track.role);
            strips[i]->sync(track.name, mixer.tracks[i], levels.tracks[i], editable,
                canArm && inputTrack, owner.isTrackArmed(index),
                inputTrack, owner.inputAvailable(index), track.monitorsInput());
        }
        master.sync("Master", { mixer.masterGainDb, 0.0f, mixer.masterMute, false },
                    levels.master, editable, false, false, false, false, false);
        master.syncProtection(mixer.masterProtection, editable);
    }

    /// Dock adjacent channel strips and pin the master to the right edge.
    void resized() override
    {
        auto area = getLocalBounds().withTrimmedTop(1);
        master.setBounds(area.removeFromRight(stripWidth));
        viewport.setBounds(area);
        channelBank.setSize(std::max(area.getWidth(), static_cast<int>(strips.size()) * stripWidth), viewport.getMaximumVisibleHeight());
        for (std::size_t i = 0; i < strips.size(); ++i)
            strips[i]->setBounds(static_cast<int>(i) * stripWidth, 0, stripWidth, channelBank.getHeight());
    }

    /// Give the mixer one continuous surface with a boundary along the timeline.
    void paint(juce::Graphics& graphics) override
    {
        drawPanel(graphics, getLocalBounds());
        drawDivider(graphics, 0.0f, static_cast<float>(getWidth()), 0.0f);
    }

private:
    static constexpr int stripWidth = 133;

    /// Displays actual arrangement levels after channel fader and pan, with a decaying peak display.
    class MeterDisplay final : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        MeterDisplay() { setTitle("Stereo peak level"); }

        void update(const ProjectPlayback::Meter& meter)
        {
            for (std::size_t i = 0; i < peak.size(); ++i)
                peak[i] = std::max(meter.peak[i], peak[i] * 0.82f);

            clipped = meter.clipped;
            limiting = meter.gainReductionDb > 0.05f;
            const auto level = [](float amplitude)
            {
                return juce::String(juce::Decibels::gainToDecibels(amplitude, -90.0f), 1);
            };
            auto description = "L " + level(meter.peak[0]) + " / R " + level(meter.peak[1]) + " dBFS peak, "
                + level(std::max(meter.rms[0], meter.rms[1])) + " dBFS RMS";
            if (meter.gainReductionDb > 0.05f)
                description += ", " + juce::String(meter.gainReductionDb, 1) + " dB limiter reduction";
            if (description != getDescription())
            {
                setDescription(description);
                setTooltip(description);
            }
            repaint();
        }

        void paint(juce::Graphics& graphics) override
        {
            auto bounds = getLocalBounds().toFloat().reduced(1.0f);
            const auto indicator = bounds.removeFromTop(5.0f);
            graphics.setColour(clipped ? juce::Colours::tomato : limiting ? accent : raised.brighter(0.18f));
            graphics.fillRoundedRectangle(indicator.reduced(2.0f, 0.0f), 1.5f);
            bounds.removeFromTop(3.0f);
            const auto column = bounds.getWidth() * 0.5f;
            for (const auto amplitude : peak)
            {
                auto bar = bounds.removeFromLeft(column).reduced(1.0f, 0.0f);
                graphics.setColour(raised.brighter(0.18f));
                graphics.fillRoundedRectangle(bar, 1.5f);
                const auto db = juce::Decibels::gainToDecibels(amplitude, -60.0f);
                const auto amount = std::clamp((db + 60.0f) / 60.0f, 0.0f, 1.0f);
                if (amount > 0.0f)
                {
                    graphics.setColour(db >= 0.0f ? juce::Colours::tomato : accent);
                    graphics.fillRoundedRectangle(bar.removeFromBottom(bar.getHeight() * amount), 1.5f);
                }
            }
        }

    private:
        std::array<float, 2> peak {};
        bool clipped = false, limiting = false;
    };

    /// One track or master channel. The project owns all persisted control state.
    class Strip final : public juce::Component
    {
    public:
        Strip(RecordingProjectView& view, int channel) : owner(view), index(channel)
        {
            title.setFont(font(12, true));
            title.setJustificationType(juce::Justification::centred);
            gain.setTitle("Volume");
            gain.setSliderStyle(juce::Slider::LinearVertical);
            gain.setRange(-60.0, 12.0, 0.1);
            gain.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 66, 21);
            gain.setTextValueSuffix(" dB");
            gain.setDoubleClickReturnValue(true, 0.0);
            pan.setTitle("Pan or stereo balance");
            pan.setSliderStyle(juce::Slider::LinearHorizontal);
            pan.setRange(-100.0, 100.0, 1.0);
            pan.setTextBoxStyle(juce::Slider::TextBoxRight, false, 37, 18);
            pan.setDoubleClickReturnValue(true, 0.0);
            for (auto* button : { &arm, &monitor, &mute, &solo, &protect })
                button->setClickingTogglesState(true);
            const auto write = [this]
            {
                owner.editMixer(index, { static_cast<float>(gain.getValue()), static_cast<float>(pan.getValue() / 100.0),
                                         mute.getToggleState(), solo.getToggleState() });
            };
            gain.onValueChange = write;
            pan.onValueChange = write;
            mute.onClick = write;
            solo.onClick = write;
            arm.onClick = [this] { owner.toggleArm(index); };
            monitor.onClick = [this] { owner.toggleInputMonitor(index); };
            monitor.setTooltip("Hear this armed input while stopped or overdubbing");
            protect.setTitle("Project master limiter");
            protect.onClick = [this] { owner.toggleMasterProtection(); };
            masterEffects.setTooltip("Adjust master filters, limiter and gain");
            masterEffects.onClick = [this] { owner.showMasterEffects(); };
            for (auto* component : std::array<juce::Component*, 8> { &title, &gain, &pan, &arm, &monitor, &mute, &solo, &meter })
                addAndMakeVisible(*component);
            if (index < 0)
            {
                addAndMakeVisible(protect);
                addAndMakeVisible(masterEffects);
            }
            pan.setVisible(index >= 0);
            solo.setVisible(index >= 0);
            arm.setVisible(index >= 0);
            monitor.setVisible(false);
        }

        /// Reflect the current mixer and input state without sending control events.
        void sync(const juce::String& name, const ProjectTrackMix& state, const ProjectPlayback::Meter& levels,
                  bool editable, bool canArm, bool armed, bool inputTrack, bool inputActive, bool monitoring)
        {
            if (title.getText() != name)
            {
                title.setText(name, juce::dontSendNotification);
                title.setTooltip(name);
                gain.setTitle(name + " volume");
                pan.setTitle(name + " pan or balance");
                mute.setTitle("Mute " + name);
                solo.setTitle("Solo " + name);
                arm.setTitle("Arm " + name);
                monitor.setTitle("Software monitoring for " + name);
                meter.setTitle(name + " stereo peak level");
            }
            gain.setValue(state.gainDb, juce::dontSendNotification);
            pan.setValue(static_cast<double>(state.pan) * 100.0, juce::dontSendNotification);
            mute.setToggleState(state.mute, juce::dontSendNotification);
            solo.setToggleState(state.solo, juce::dontSendNotification);
            arm.setToggleState(armed, juce::dontSendNotification);
            for (auto* component : std::array<juce::Component*, 4> { &gain, &pan, &mute, &solo })
                component->setEnabled(editable);
            arm.setEnabled(canArm);
            if (monitor.isVisible() != inputTrack)
            {
                monitor.setVisible(inputTrack);
                resized();
            }
            monitor.setEnabled(editable && inputActive);
            monitor.setToggleState(monitoring, juce::dontSendNotification);
            meter.update(levels);
        }

        /// Reflect the master limiter's saved toggle and ceiling in the strip header.
        void syncProtection(const ProjectMasterProtection& protection, bool editable)
        {
            protect.setEnabled(editable);
            masterEffects.setEnabled(owner.canEdit());
            protect.setToggleState(protection.enabled, juce::dontSendNotification);
            protect.setTooltip("Limit arrangement peaks at " + juce::String(protection.ceilingDb, 1) + " dBFS");
        }

        /// Separate consecutive mixer channels by a fine rule and distinguish the fixed master strip.
        void paint(juce::Graphics& graphics) override
        {
            auto area = getLocalBounds().toFloat();
            if (index < 0)
            {
                graphics.setColour(raised);
                graphics.fillRect(area);
                drawVerticalDivider(graphics, area.getX(), area.getY(), area.getBottom());
            }
            else
                drawVerticalDivider(graphics, area.getRight() - dividerThickness, area.getY(), area.getBottom());
        }

        void resized() override
        {
            auto area = getLocalBounds().reduced(6, 3);
            auto header = area.removeFromTop(22);
            if (index < 0)
            {
                protect.setBounds(header.removeFromRight(46).reduced(0, 1));
                masterEffects.setBounds(header.removeFromRight(28).reduced(1, 1));
            }
            else if (monitor.isVisible())
                monitor.setBounds(header.removeFromRight(44).reduced(0, 1));
            title.setJustificationType(index < 0 || monitor.isVisible() ? juce::Justification::centredLeft
                                                                        : juce::Justification::centred);
            title.setBounds(header);
            auto switches = area.removeFromBottom(25);
            if (index >= 0)
            {
                const auto width = switches.getWidth() / 3;
                arm.setBounds(switches.removeFromLeft(width).reduced(1, 1));
                mute.setBounds(switches.removeFromLeft(width).reduced(1, 1));
                solo.setBounds(switches.reduced(1, 1));
                pan.setBounds(area.removeFromBottom(22));
            }
            else
                mute.setBounds(switches.withSizeKeepingCentre(56, 23));
            meter.setBounds(area.removeFromRight(30).reduced(2, 4));
            gain.setBounds(area.reduced(1, 2));
        }

    private:
        RecordingProjectView& owner;
        const int index;
        juce::Label title;
        juce::Slider gain, pan;
        juce::TextButton arm { "Arm" }, monitor { "Mon" }, mute { "Mute" }, solo { "Solo" }, protect { "Limit" };
        juce::TextButton masterEffects { "FX" };
        MeterDisplay meter;
    };

    RecordingProjectView& owner;
    juce::Component channelBank;
    juce::Viewport viewport;
    Strip master;
    std::vector<std::unique_ptr<Strip>> strips;
};

RecordingProjectView::RecordingProjectView(Processor& owner, std::function<juce::File()> locateSessions, juce::PropertiesFile* settings)
    : processor(owner), recorder(*owner.standaloneRecorder()), playback(*owner.standaloneProjectPlayback()),
      sessionsDirectory(std::move(locateSessions)), preferences(settings), timeline(std::make_unique<Timeline>(*this))
{
    if (preferences != nullptr)
    {
        const auto saved = juce::JSON::parse(preferences->getValue(recentProjectsKey));
        if (const auto* paths = saved.getArray())
            for (const auto& entry : *paths)
            {
                const auto path = entry.toString();
                if (entry.isString() && juce::File::isAbsolutePath(path))
                    recentProjects.addIfNotAlreadyThere(path);
                if (recentProjects.size() >= maximumRecentProjects)
                    break;
            }
    }
    setOpaque(true);
    setWantsKeyboardFocus(true);
    setTitle("Multitrack project");
    formats.registerBasicFormats();
    viewport.setViewedComponent(timeline.get(), false);
    viewport.setScrollBarsShown(true, true);
    for (auto* component : std::array<juce::Component*, 11>{ &projectMenu, &add, &import, &clips, &timelineMenu, &fit,
        &zoomOut, &zoomIn, &exportButton, &title, &viewport })
        addAndMakeVisible(*component);
    projectMenu.setTooltip("Create, open, save or manage a project");
    projectMenu.onClick = [this] { showProjectMenu(); };
    add.onClick = [this] { showTrackMenu(); };
    import.setTooltip("Import audio onto a lane or add a dedicated backing track");
    import.onClick = [this] { showImportMenu(); };
    clips.onClick = [this] { showClipMenu(); };
    timelineMenu.setTooltip("Timeline display, markers, loops and snapping");
    timelineMenu.onClick = [this] { showTimelineMenu(); };
    exportButton.setTooltip("Choose a project mix or aligned stem export");
    exportButton.onClick = [this]
    {
        if (exportJob)
            exportJob->canceled.store(true, std::memory_order_relaxed);
        else
            showExportMenu();
    };
    fit.setTooltip("Fit the project timeline (0)");
    fit.onClick = [this] { fitTimeline(); };
    zoomOut.setTitle("Zoom out");
    zoomIn.setTitle("Zoom in");
    zoomOut.setTooltip("Zoom out around the playhead (-)");
    zoomIn.setTooltip("Zoom in around the playhead (+)");
    zoomOut.onClick = [this] { zoomTimeline(0.5); };
    zoomIn.onClick = [this] { zoomTimeline(2.0); };
    title.setFont(font(13));
    title.setColour(juce::Label::textColourId, secondary);
    emptyTitle.setFont(font(17, true));
    emptyTitle.setJustificationType(juce::Justification::centred);
    emptyTitle.setText("Press Record to start a session", juce::dontSendNotification);
    newProject.setColour(juce::TextButton::buttonColourId, amberDark);
    newProject.setTooltip("Start a project in your recording library");
    newProject.onClick = [this] { createNewProject(); };
    open.onClick = [this] { chooseExistingProject(); };
    for (auto* component : std::array<juce::Component*, 3> { &emptyTitle, &newProject, &open })
        addAndMakeVisible(*component);
    refresh();
}

RecordingProjectView::~RecordingProjectView()
{
    if (exportJob)
        exportJob->canceled.store(true, std::memory_order_relaxed);
    jobs.removeAllJobs(true, -1);
    stopRigAudition();
    playback.setSecondaryRig({});
    if (reampComparison)
        processor.toneComparison().clear(reampComparison.get());
    if (mixBefore)
        project.save();
    playback.setInputMonitor({});
    playback.stop();
    if (pending)
        recorder.stop();
}

/// Draw continuous toolbar and timeline surfaces above the docked mixer.
void RecordingProjectView::paint(juce::Graphics& graphics)
{
    drawPanel(graphics, getLocalBounds());
    drawChrome(graphics, getLocalBounds().withHeight(viewport.getY()), false);
}

/// Keep project actions beside the session name and group the view controls next to the export menu.
void RecordingProjectView::resized()
{
    auto area = getLocalBounds();
    auto toolbar = area.removeFromTop(compactHeight + 4).reduced(12, 0);
    const auto left = [](auto& row, juce::Component& component, int width)
    {
        component.setBounds(row.removeFromLeft(width).reduced(0, 2));
        row.removeFromLeft(5);
    };
    const auto right = [](auto& row, juce::Component& component, int width)
    {
        component.setBounds(row.removeFromRight(width).reduced(0, 2));
        row.removeFromRight(5);
    };
    const auto compact = toolbar.getWidth() < 680;
    left(toolbar, projectMenu, 72);
    if (hasProject())
        left(toolbar, add, 74);
    left(toolbar, import, 88);
    if (hasProject())
    {
        if (compact)
            title.setBounds(toolbar);
        auto tools = compact ? area.removeFromTop(compactHeight + 4).reduced(12, 0) : toolbar;
        right(tools, exportButton, compact ? 83 : 100);
        right(tools, fit, compact ? 31 : 34);
        right(tools, zoomIn, compact ? 24 : 26);
        right(tools, zoomOut, compact ? 24 : 26);
        tools.removeFromRight(6);
        right(tools, timelineMenu, compact ? 60 : 68);
        right(tools, clips, compact ? 38 : 42);
        if (!compact)
            title.setBounds(tools);
    }
    if (mixer && mixer->isVisible())
        mixer->setBounds(area.removeFromBottom(std::clamp(area.getHeight() / 2, 134, 212)));
    viewport.setBounds(area);
    auto setup = area.withTrimmedTop(rulerHeight).withSizeKeepingCentre(std::min(300, area.getWidth()), 80);
    emptyTitle.setBounds(setup.removeFromTop(32));
    auto actions = setup.removeFromTop(34);
    newProject.setBounds(actions.removeFromLeft(actions.getWidth() / 2).reduced(4, 2));
    open.setBounds(actions.reduced(4, 2));
    resizeTimeline();
}

void RecordingProjectView::choose(juce::String label, juce::File initial, juce::String patterns, int flags, FileAction action)
{
    chooser = std::make_unique<juce::FileChooser>(std::move(label), std::move(initial), std::move(patterns), true, false, getParentComponent());
    chooser->launchAsync(flags, [safe = juce::Component::SafePointer(this), action = std::move(action)](const auto& dialog)
    {
        if (safe && dialog.getResult() != juce::File {})
            action(dialog.getResult());
    });
}

void RecordingProjectView::showProjectMenu()
{
    juce::PopupMenu menu;
    const auto available = canEdit();
    const auto canSwitch = canChangeProject();
    menu.addItem(1, "New project", canSwitch);
    menu.addItem(16, "New project in folder...", canSwitch);
    menu.addItem(2, "Open project...", canSwitch);
    juce::PopupMenu recent;
    for (const auto& path : recentProjects)
    {
        const juce::File manifest(path);
        recent.addItem(manifest.getParentDirectory().getFileName(), canSwitch && manifest.existsAsFile(), false,
            [safe = juce::Component::SafePointer(this), manifest] { if (safe) safe->openProject(manifest); });
    }
    menu.addSubMenu("Recent projects", recent, canSwitch && recent.getNumItems() > 0);
    if (hasProject())
    {
        menu.addSeparator();
        menu.addItem(3, "Save project", available);
        menu.addItem(17, "Save As...", available);
        menu.addItem(18, "Duplicate project...", available);
        menu.addItem(4, "Project settings...", available);
        menu.addItem(19, "Master effects...", available);
        juce::PopupMenu groups;
        for (int i = 1; i <= ProjectGroupMix::count; ++i)
            groups.addItem(outputNames[i], canEditMixer(), false,
                [safe = juce::Component::SafePointer(this), i] { if (safe) safe->showGroupSettings(i); });
        menu.addSubMenu("Mix groups", groups);
        menu.addItem(5, "Show project folder");
        menu.addItem(14, "Close project", canSwitch);
        menu.addSeparator();
        menu.addItem(6, "Undo edit", available && (mixBefore.has_value() || !history.empty()));
        menu.addItem(7, "Redo edit", available && !redoHistory.empty());
        menu.addItem(13, "Open previous saved revision", available && project.folder.getChildFile("backups/project.previous.json").existsAsFile());
        juce::PopupMenu recoveryMenu;
        for (std::size_t i = 0; i < recoveries.size(); ++i)
            recoveryMenu.addItem(100 + static_cast<int>(i), recoveries[i].folder.getFileName());
        menu.addSubMenu("Recover interrupted take", recoveryMenu, available && !recoveries.empty());
    }
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(projectMenu).withDeletionCheck(*this),
        [safe = juce::Component::SafePointer(this)](int result)
    {
        if (!safe)
            return;
        if (result >= 100 && safe->canEdit() && static_cast<std::size_t>(result - 100) < safe->recoveries.size())
        {
            safe->restoreRecording(safe->recoveries[static_cast<std::size_t>(result - 100)]);
            return;
        }
        switch (result)
        {
            case 1: safe->createNewProject(); break;
            case 2: safe->chooseExistingProject(); break;
            case 3: safe->saveProjectSettings(); break;
            case 4: safe->showProjectSettings(); break;
            case 5: safe->project.folder.revealToUser(); break;
            case 6: safe->undo(false); break;
            case 7: safe->undo(true); break;
            case 13: safe->openProject(safe->project.folder.getChildFile("backups/project.previous.json")); break;
            case 14: safe->closeProject(); break;
            case 16: safe->chooseProjectFolder(); break;
            case 17: safe->chooseProjectCopy(ProjectCopy::saveAs, true); break;
            case 18: safe->chooseProjectCopy(ProjectCopy::duplicate, true); break;
            case 19: safe->showMasterEffects(); break;
            default: break;
        }
    });
}

bool RecordingProjectView::hasProject() const { return project.folder != juce::File {}; }

bool RecordingProjectView::canSwitchTimeline() const
{
    return !pending && starting == Start::none && !Recorder::busy(recorder.state());
}

bool RecordingProjectView::canChangeProject() const
{
    return !working && canSwitchTimeline();
}

void RecordingProjectView::chooseProjectFolder()
{
    if (!canChangeProject())
        return;
    choose("Choose a name and location for the new project folder",
        juce::File::getSpecialLocation(juce::File::userMusicDirectory).getChildFile("New Song"), {}, saveFlags,
        [safe = juce::Component::SafePointer(this)](const auto& file) { if (safe) safe->createProject(file); });
}

void RecordingProjectView::chooseExistingProject()
{
    if (!canChangeProject())
        return;
    choose("Open a project.json manifest", project.folder, "*.json", openFlags,
        [safe = juce::Component::SafePointer(this)](const auto& file) { if (safe) safe->openProject(file); });
}

bool RecordingProjectView::createProject(const juce::File& folder, bool quickStart)
{
    if (!canChangeProject() || !flushMixerEdits())
        return false;
    if (folder.exists())
    {
        report("Choose an unused folder name for this project.");
        return false;
    }
    if (const auto result = folder.createDirectory(); result.failed())
    {
        report(result.getErrorMessage());
        return false;
    }
    RecordingProject next;
    const auto deviceRate = juce::roundToInt(processor.displaySampleRate());
    if (deviceRate == 44100 || deviceRate == 48000 || deviceRate == 88200 || deviceRate == 96000)
        next.sampleRate = deviceRate;
    next.tempo = processor.displayTempo();
    next.folder = folder;
    next.name = folder.getFileName().substring(0, 100);
    if (quickStart)
    {
        ProjectTrack guitar;
        guitar.role = ProjectTrackRole::guitar;
        guitar.name = "Guitar";
        next.tracks.push_back(std::move(guitar));
    }
    if (const auto result = next.save(); result.failed())
    {
        report(result.getErrorMessage());
        folder.deleteFile();
        return false;
    }
    installProject(std::move(next), quickStart ? "Session created" : "Project created");
    if (quickStart)
        toggleArm(0);
    return true;
}

bool RecordingProjectView::createNewProject()
{
    if (!canChangeProject())
        return false;
    const auto sessionsFolder = sessionsDirectory();
    if (sessionsFolder == juce::File {})
    {
        report("Choose a recordings folder before creating a project.");
        return false;
    }
    const auto name = "Session " + juce::Time::getCurrentTime().formatted("%Y-%m-%d %H-%M-%S");
    return createProject(sessionsFolder.getNonexistentChildFile(name, {}), true);
}

void RecordingProjectView::openProject(const juce::File& manifest)
{
    if (!canChangeProject() || !flushMixerEdits())
        return;
    RecordingProject next;
    if (const auto result = RecordingProject::load(manifest, next); result.failed())
    {
        report(result.getErrorMessage());
        return;
    }
    installProject(std::move(next), "Project opened");
    scanRecoveries();
}

void RecordingProjectView::installProject(RecordingProject next, const juce::String& message)
{
    stopRigAudition();
    suspendPreview();
    project = std::move(next);
    cursor = 0;
    zoomFramesPerPixel.reset();
    combinedZoomHistory.clear();
    waveformHeightOverride.reset();
    laneHeightOverride.reset();
    viewport.setViewPosition(0, 0);
    lastTempoTap.reset();
    clipClipboard.clear();
    selectedClipIds.clear();
    timeSelection.reset();
    selectedTrack = selectedClip = -1;
    armedTracks.clear();
    history.clear();
    redoHistory.clear();
    recoveries.clear();
    reloadThumbnails();
    timeline->rebuild();
    resized();
    refresh();
    report(message);
    rememberProject(project.folder.getChildFile("project.json"));
    if (onProjectOpened)
        onProjectOpened();
}

void RecordingProjectView::rememberProject(const juce::File& manifest)
{
    const auto path = manifest.getFullPathName();
    if (recentProjects[0] == path)
        return;
    recentProjects.removeString(path);
    recentProjects.insert(0, path);
    if (recentProjects.size() > maximumRecentProjects)
        recentProjects.remove(maximumRecentProjects);
    if (preferences != nullptr)
    {
        juce::Array<juce::var> paths;
        for (const auto& entry : recentProjects)
            paths.add(entry);
        preferences->setValue(recentProjectsKey, juce::JSON::toString(juce::var(paths), true));
    }
}

void RecordingProjectView::closeProject()
{
    if (!canChangeProject() || !flushMixerEdits())
        return;
    stopRigAudition();
    suspendPreview();
    project = {};
    cursor = 0;
    zoomFramesPerPixel.reset();
    combinedZoomHistory.clear();
    waveformHeightOverride.reset();
    laneHeightOverride.reset();
    viewport.setViewPosition(0, 0);
    lastTempoTap.reset();
    clipClipboard.clear();
    selectedClipIds.clear();
    timeSelection.reset();
    selectedTrack = selectedClip = -1;
    armedTracks.clear();
    history.clear();
    redoHistory.clear();
    recoveries.clear();
    if (mixer)
        mixer->setVisible(false);
    reloadThumbnails();
    timeline->rebuild();
    resized();
    refresh();
    report("Project closed");
}

void RecordingProjectView::scanRecoveries()
{
    working = true;
    recoveries.clear();
    refresh();
    jobs.addJob([safe = juce::Component::SafePointer(this), snapshot = project]
    {
        auto found = findProjectRecoveries(snapshot);
        juce::MessageManager::callAsync([safe, found = std::move(found)]() mutable
        {
            if (!safe)
                return;
            safe->working = false;
            safe->recoveries = std::move(found);
            if (!safe->recoveries.empty())
                safe->report("Interrupted audio found. Open Project > Recover interrupted take.");
            safe->refresh();
        });
    });
}

void RecordingProjectView::restoreRecording(ProjectRecovery recovery)
{
    report("Recovering project audio...");
    working = true;
    refresh();
    jobs.addJob([safe = juce::Component::SafePointer(this), next = project, recovery = std::move(recovery)]() mutable
    {
        juce::String warning;
        const auto result = recoverProjectRecording(next, recovery, warning);
        juce::MessageManager::callAsync([safe, next = std::move(next), original = recovery.folder, result, warning]() mutable
        {
            if (!safe)
                return;
            safe->working = false;
            if (result.failed())
                safe->report(result.getErrorMessage());
            else if (safe->change(std::move(next), warning.isEmpty() ? "Take recovered at its recorded position" : warning))
            {
                Recorder::Take { original }.projectJournalFile().deleteFile();
                std::erase_if(safe->recoveries, [&](const auto& entry) { return entry.folder == original; });
            }
            safe->refresh();
        });
    });
}

void RecordingProjectView::showTrackMenu()
{
    juce::PopupMenu menu;
    for (int i : { 0, 7, 1, 2, 3, 8, 4, 5 })
        menu.addItem(i + 1, roleNames[static_cast<std::size_t>(i)]);
    constexpr int monoMenuBase = 100, stereoMenuBase = 200;
    const auto enabledInputs = recorder.inputChannels();
    if (enabledInputs > 2)
    {
        juce::PopupMenu mono, stereo;
        for (int i = 0; i < enabledInputs; ++i)
        {
            mono.addItem(monoMenuBase + i, inputName({ i, 1 }));
            if (i + 1 < enabledInputs)
                stereo.addItem(stereoMenuBase + i, inputName({ i, 2 }));
        }
        menu.addSeparator();
        menu.addSubMenu("Mono input", mono);
        menu.addSubMenu("Stereo inputs", stereo);
    }
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(add),
        [safe = juce::Component::SafePointer(this)](int result)
    {
        if (!safe || !safe->canEdit() || result == 0)
            return;
        auto next = safe->project;
        ProjectTrack track;
        if (result >= monoMenuBase)
        {
            const auto pair = result >= stereoMenuBase;
            track.role = pair ? ProjectTrackRole::stereoInputs : ProjectTrackRole::inputOne;
            track.inputFirst = result - (pair ? stereoMenuBase : monoMenuBase);
            track.name = inputName(track.inputRange());
        }
        else
        {
            track.role = static_cast<ProjectTrackRole>(result - 1);
            track.name = juce::String(roleNames[static_cast<std::size_t>(result - 1)]).upToFirstOccurrenceOf(" | ", false, false);
        }
        next.tracks.push_back(std::move(track));
        if (safe->change(std::move(next), "Track added"))
            safe->selectTrack(static_cast<int>(safe->project.tracks.size()) - 1);
    });
}

void RecordingProjectView::showTrackSettings(int index)
{
    if (!canEdit() || index < 0 || static_cast<std::size_t>(index) >= project.tracks.size())
        return;
    const auto& track = project.tracks.at(static_cast<std::size_t>(index));
    auto* dialog = new StudioAlertWindow("Track settings", "Pan and gain are applied to playback and mixdown.", juce::MessageBoxIconType::NoIcon, this);
    dialog->addTextEditor("name", track.name, "Track name", StudioAlertWindow::FieldWidth::full);
    dialog->addTextEditor("gain", juce::String(track.gainDb, 1), "Gain (dB, -60 to +12)");
    dialog->addTextEditor("pan", juce::String(track.pan, 2), "Pan (-1 left to +1 right)");
    dialog->addComboBox("output", outputNames, "Output");
    dialog->getComboBoxComponent("output")->setSelectedId(track.outputGroup + 1);
    dialog->addComboBox("colour", colourNames, "Colour");
    dialog->getComboBoxComponent("colour")->setSelectedId(track.colour + 1);
    if (isProjectInputTrack(track.role))
    {
        const auto channels = track.inputRange().channels;
        juce::StringArray inputs { "Default for this track type" };
        for (int first = 0; first <= maximumRecorderInputs - channels; ++first)
        {
            const RecorderInputRange input { first, channels };
            auto label = inputName(input);
            if (!input.available(recorder.inputChannels()))
                label += " (unavailable)";
            inputs.add(label);
        }
        dialog->addComboBox("input", inputs, "Enabled hardware input");
        dialog->getComboBoxComponent("input")->setSelectedId(track.inputFirst + 2);
    }
    if (isProjectRigTrack(track.role))
    {
        dialog->addComboBox("capture", { "Use project setting", "Processed and linked DI", "Processed only" }, "Recording mode");
        dialog->getComboBoxComponent("capture")->setSelectedId(track.captureRigDI ? (*track.captureRigDI ? 2 : 3) : 1);
    }
    dialog->addButton("Save", 1, juce::KeyPress(juce::KeyPress::returnKey));
    if (track.rig.isNotEmpty() || isProjectRigTrack(track.role) || track.role == ProjectTrackRole::reamped)
        dialog->addButton("Track rig...", 2);
    if (std::any_of(track.clips.begin(), track.clips.end(), [](const auto& clip) { return clip.take.isNotEmpty(); }))
        dialog->addButton("Take history", 4);
    dialog->addButton(juce::String::fromUTF8("Remove track…"), 3);
    dialog->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
    dialog->enterModalState(true, juce::ModalCallbackFunction::create(
        [safe = juce::Component::SafePointer(this), dialog, projectId = project.id, trackId = track.id](int result)
    {
        if (!safe || result == 0 || !safe->canEdit() || safe->project.id != projectId)
            return;
        const auto& tracks = safe->project.tracks;
        const auto lane = std::ranges::find(tracks, trackId, &ProjectTrack::id);
        if (lane == tracks.end())
            return;
        const auto index = static_cast<int>(lane - tracks.begin());
        if (result == 2)
        {
            safe->showTrackRigActions(index);
            return;
        }
        if (result == 4)
        {
            safe->showTrackTakes(index);
            return;
        }
        if (result == 3)
        {
            safe->showRemoveTrack(trackId);
            return;
        }
        if (result != 1)
            return;
        auto next = safe->project;
        auto& edit = next.tracks.at(static_cast<std::size_t>(index));
        edit.name = dialog->getTextEditorContents("name").trim();
        edit.gainDb = dialog->getTextEditorContents("gain").getFloatValue();
        edit.pan = dialog->getTextEditorContents("pan").getFloatValue();
        edit.outputGroup = dialog->getComboBoxComponent("output")->getSelectedId() - 1;
        edit.colour = dialog->getComboBoxComponent("colour")->getSelectedId() - 1;
        if (const auto* input = dialog->getComboBoxComponent("input"))
            edit.inputFirst = input->getSelectedId() - 2;
        if (const auto* capture = dialog->getComboBoxComponent("capture"))
        {
            const auto mode = capture->getSelectedId();
            edit.captureRigDI = mode > 1 ? std::optional { mode == 2 } : std::nullopt;
        }
        if (safe->change(std::move(next), "Track settings saved") && safe->isTrackArmed(index))
        {
            safe->disarmOverlaps(index);
            safe->refresh();
        }
    }), true);
}

void RecordingProjectView::showRemoveTrack(const juce::String& trackId)
{
    const auto track = std::ranges::find(project.tracks, trackId, &ProjectTrack::id);
    if (track == project.tracks.end())
        return;
    const auto message = juce::String::fromUTF8("Remove “") + track->name
        + juce::String::fromUTF8("” and its clips from the arrangement? The audio files stay on disk. You can undo this edit.");
    auto* dialog = new StudioAlertWindow("Remove track", message, juce::MessageBoxIconType::WarningIcon, this);
    dialog->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
    dialog->addDestructiveButton("Remove track", 1);
    dialog->enterModalState(true, juce::ModalCallbackFunction::create(
        [safe = juce::Component::SafePointer(this), projectId = project.id, trackId](int result)
    {
        if (safe && result == 1 && safe->project.id == projectId)
            safe->removeTrack(trackId);
    }), true);
}

void RecordingProjectView::removeTrack(const juce::String& trackId)
{
    if (!canEdit())
        return;
    const auto track = std::ranges::find(project.tracks, trackId, &ProjectTrack::id);
    if (track == project.tracks.end())
        return;
    const auto index = static_cast<int>(track - project.tracks.begin());
    auto next = project;
    if (!next.removeTrack(trackId))
    {
        report("The track could not be removed because the recovery history is full.");
        return;
    }

    // Update the lane indices before change() refreshes software monitoring for the edited project.
    auto previousArmed = armedTracks;
    std::erase(armedTracks, index);
    for (auto& armed : armedTracks)
        if (armed > index)
            --armed;
    if (!change(std::move(next), "Track removed"))
    {
        armedTracks = std::move(previousArmed);
        return;
    }
    const auto adjacent = std::min(index, static_cast<int>(project.tracks.size()) - 1);
    selectTrack(adjacent);
    if (adjacent >= 0)
        scrollToTrack(adjacent);
}

/// Build the lane's take history with shared management actions for its linked clips.
void RecordingProjectView::showTrackTakes(int index)
{
    if (!canEdit() || index < 0 || static_cast<std::size_t>(index) >= project.tracks.size())
        return;
    const auto& clips = project.tracks[static_cast<std::size_t>(index)].clips;
    juce::PopupMenu menu;
    for (auto it = clips.rbegin(); it != clips.rend(); ++it)
    {
        const auto& clip = *it;
        if (clip.take.isEmpty())
            continue;
        const auto name = clip.name.isNotEmpty() ? clip.name : clip.asset.fromLastOccurrenceOf("/", false, false);
        const auto title = name + juce::String::fromUTF8("  ·  ") + juce::String(static_cast<double>(clip.length) / project.sampleRate, 1) + " s";
        juce::PopupMenu take;
        const auto safe = juce::Component::SafePointer(this);
        take.addItem("Go to take", [safe, index, id = clip.id]
        {
            if (!safe || !safe->canEdit() || static_cast<std::size_t>(index) >= safe->project.tracks.size())
                return;
            const auto& lane = safe->project.tracks[static_cast<std::size_t>(index)].clips;
            const auto found = std::find_if(lane.begin(), lane.end(), [&](const auto& region) { return region.id == id; });
            if (found == lane.end())
                return;
            const auto selection = static_cast<int>(found - lane.begin());
            const auto frame = found->start;
            if (!safe->project.isActive(*found))
            {
                auto next = safe->project;
                if (!next.selectPass(found->take, found->pass) || !safe->change(std::move(next), "Selected loop take"))
                    return;
            }
            safe->selectTrack(index, selection);
            safe->seek(frame);
            safe->scrollToTrack(index);
        });
        take.addItem("Audition this clip", [safe, id = clip.id] { if (safe) safe->cue(Start::play, id); });
        take.addSubMenu("Linked take", linkedTakeActions(clip.take, name));
        menu.addSubMenu(title, take);
    }
    if (menu.getNumItems() != 0)
        menu.showMenuAsync(juce::PopupMenu::Options().withDeletionCheck(*this));
}

juce::PopupMenu RecordingProjectView::linkedTakeActions(const juce::String& take, const juce::String& name)
{
    const auto safe = juce::Component::SafePointer(this);
    juce::PopupMenu menu;
    menu.addItem("Rename take...", [safe, take, name] { if (safe) safe->showLinkedTakeEdit(take, name, false); });
    menu.addItem("Duplicate take after original", [safe, take]
    {
        if (!safe || !safe->canEdit())
            return;
        auto next = safe->project;
        if (next.duplicateTake(take).isNotEmpty())
            safe->change(std::move(next), "Duplicated linked take");
        else
            safe->report("The take no longer exists or the copy would exceed the project limits.");
    });
    menu.addItem("Remove take from project...", [safe, take, name] { if (safe) safe->showLinkedTakeEdit(take, name, true); });
    return menu;
}

void RecordingProjectView::showLinkedTakeEdit(const juce::String& take, const juce::String& name, bool remove)
{
    if (!canEdit())
        return;
    auto* dialog = new StudioAlertWindow(remove ? "Remove linked take" : "Rename linked take",
        remove ? "Remove all linked clips and loop passes from this project? You can undo this edit. Take files remain on disk."
               : "The name applies to every linked clip and loop pass.",
        remove ? juce::MessageBoxIconType::WarningIcon : juce::MessageBoxIconType::NoIcon, this);
    if (!remove)
        dialog->addTextEditor("name", name.upToFirstOccurrenceOf(" | ", false, false).substring(0, 80), "Take name (1 to 80 characters)");
    if (remove)
        dialog->addDestructiveButton("Remove take", 1, juce::KeyPress(juce::KeyPress::returnKey));
    else
        dialog->addButton("Rename", 1, juce::KeyPress(juce::KeyPress::returnKey));
    dialog->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
    dialog->enterModalState(true, juce::ModalCallbackFunction::create(
        [safe = juce::Component::SafePointer(this), dialog, projectId = project.id, take, remove](int result)
    {
        if (!safe || result != 1 || !safe->canEdit() || safe->project.id != projectId)
            return;
        auto next = safe->project;
        const auto changed = remove ? next.removeTake(take) : next.renameTake(take, dialog->getTextEditorContents("name"));
        if (!changed)
        {
            safe->report(remove ? "Could not remove this take." : "Enter a take name between 1 and 80 characters.");
            return;
        }
        if (safe->change(std::move(next), remove ? "Removed linked take" : "Renamed linked take") && remove)
            safe->selectTrack(safe->selectedTrack);
    }), true);
}

/// Edit the saved project clock, capture stems, and input alignment settings.
void RecordingProjectView::showProjectSettings()
{
    if (!canEdit())
    {
        report("Stop the project transport before changing capture settings.");
        return;
    }
    auto* dialog = new StudioAlertWindow("Project settings", "Positive offset places new recordings later. Use a measured device offset.", juce::MessageBoxIconType::NoIcon, this);
    dialog->addTextEditor("name", project.name, "Project name", StudioAlertWindow::FieldWidth::full);
    dialog->addTextEditor("offset", juce::String(project.recordingOffset), "Recording offset (sample frames)");
    const auto measuredOffset = processor.measuredLoopbackFrames(project.sampleRate);
    if (measuredOffset > 0)
    {
        dialog->addComboBox("latencySource", { "Manual offset", "Measured loopback (" + juce::String(-measuredOffset) + " samples)" }, "Offset source");
        dialog->getComboBoxComponent("latencySource")->setSelectedId(1);
    }
    dialog->addTextEditor("tracks", juce::String(project.trackLimit), "Track limit (1 to 32)");
    dialog->addTextEditor("tempo", juce::String(project.tempo, 1), "Tempo (quarter notes per minute)");
    dialog->addTextEditor("beats", juce::String(project.meter.beats), "Beats per bar (1 to 12)");
    dialog->addComboBox("beatUnit", { "Half note", "Quarter note", "Eighth note", "Sixteenth note" }, "Time signature beat unit");
    const std::array beatUnits { 2, 4, 8, 16 };
    const auto beatUnit = std::find(beatUnits.begin(), beatUnits.end(), project.meter.beatUnit);
    dialog->getComboBoxComponent("beatUnit")->setSelectedItemIndex(static_cast<int>(beatUnit - beatUnits.begin()));
    dialog->addComboBox("subdivisions", { "One", "Two", "Three", "Four" }, "Metronome pulses per beat");
    dialog->getComboBoxComponent("subdivisions")->setSelectedId(project.meter.subdivisions);
    dialog->addComboBox("countIn", { "Off", "One bar", "Two bars", "Three bars", "Four bars" }, "Count-in");
    dialog->getComboBoxComponent("countIn")->setSelectedId(project.countInBars + 1);
    dialog->addComboBox("punchPreRoll", { "Off", "One bar", "Two bars", "Three bars", "Four bars" }, "Punch pre-roll");
    dialog->getComboBoxComponent("punchPreRoll")->setSelectedId(project.punchPreRollBars + 1);
    dialog->addComboBox("captureFormat", { "24-bit PCM WAV", "32-bit float WAV" }, "Capture format");
    dialog->getComboBoxComponent("captureFormat")->setSelectedId(project.captureBits == 32 ? 2 : 1);
    dialog->addComboBox("captureRig", { "Processed and Dry DI", "Processed only" }, "Guitar and bass capture");
    dialog->getComboBoxComponent("captureRig")->setSelectedId(project.captureRigDI ? 1 : 2);
    dialog->addButton("Save", 1, juce::KeyPress(juce::KeyPress::returnKey));
    dialog->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
    dialog->enterModalState(true, juce::ModalCallbackFunction::create(
        [safe = juce::Component::SafePointer(this), dialog, beatUnits, measuredOffset](int result)
    {
        if (!safe || result != 1 || !safe->canEdit())
            return;
        auto next = safe->project;
        next.name = dialog->getTextEditorContents("name").trim();
        next.recordingOffset = dialog->getTextEditorContents("offset").getIntValue();
        if (auto* source = dialog->getComboBoxComponent("latencySource"); source != nullptr && source->getSelectedId() == 2)
        {
            if (safe->processor.measuredLoopbackFrames(next.sampleRate) != measuredOffset)
            {
                safe->report("The audio device changed. Measure loopback again before applying the offset.");
                return;
            }
            next.recordingOffset = -measuredOffset;
        }
        next.trackLimit = dialog->getTextEditorContents("tracks").getIntValue();
        next.tempo = dialog->getTextEditorContents("tempo").getDoubleValue();
        next.meter.beats = dialog->getTextEditorContents("beats").getIntValue();
        const auto unit = dialog->getComboBoxComponent("beatUnit")->getSelectedItemIndex();
        next.meter.beatUnit = beatUnits[static_cast<std::size_t>(std::max(0, unit))];
        next.meter.subdivisions = dialog->getComboBoxComponent("subdivisions")->getSelectedId();
        next.countInBars = std::max(0, dialog->getComboBoxComponent("countIn")->getSelectedId() - 1);
        next.punchPreRollBars = std::max(0, dialog->getComboBoxComponent("punchPreRoll")->getSelectedId() - 1);
        next.captureBits = dialog->getComboBoxComponent("captureFormat")->getSelectedId() == 2 ? 32 : 24;
        next.captureRigDI = dialog->getComboBoxComponent("captureRig")->getSelectedId() == 1;
        safe->change(std::move(next), "Project settings saved");
    }), true);
}

void RecordingProjectView::showMasterEffects()
{
    if (!canEdit())
        return;
    auto* dialog = new StudioAlertWindow("Master effects", {}, juce::MessageBoxIconType::NoIcon, this);
    dialog->addTextEditor("gain", juce::String(project.masterGainDb, 1), "Master gain (dB, -60 to +12)");
    dialog->addTextEditor("lowCut", juce::String(project.masterProtection.lowCutHz, 0), "Low cut (0 or 20 to 400 Hz)");
    dialog->addTextEditor("highCut", juce::String(project.masterProtection.highCutHz, 0), "High cut (0 or 2000 to 20000 Hz)");
    dialog->addTextEditor("ceiling", juce::String(project.masterProtection.ceilingDb, 1), "Limiter ceiling (dBFS, -24 to -0.1)");
    dialog->addComboBox("enabled", { "Off", "On" }, "Limiter");
    dialog->getComboBoxComponent("enabled")->setSelectedId(project.masterProtection.enabled ? 2 : 1);
    dialog->addButton("Save", 1, juce::KeyPress(juce::KeyPress::returnKey));
    dialog->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
    dialog->enterModalState(true, juce::ModalCallbackFunction::create(
        [safe = juce::Component::SafePointer(this), dialog](int result)
    {
        if (!safe || result != 1 || !safe->canEdit())
            return;
        auto next = safe->project;
        next.masterGainDb = dialog->getTextEditorContents("gain").getFloatValue();
        next.masterProtection = { dialog->getComboBoxComponent("enabled")->getSelectedId() == 2,
            dialog->getTextEditorContents("ceiling").getFloatValue(), dialog->getTextEditorContents("lowCut").getFloatValue(),
            dialog->getTextEditorContents("highCut").getFloatValue() };
        safe->change(std::move(next), "Master effects saved");
    }), true);
}

void RecordingProjectView::showGroupSettings(int group)
{
    if (!canEditMixer() || group < 1 || group > ProjectGroupMix::count)
        return;
    const auto index = static_cast<std::size_t>(group - 1);
    const auto& mix = project.groups[index];
    auto* dialog = new StudioAlertWindow(outputNames[group], "This group feeds the project master.", juce::MessageBoxIconType::NoIcon, this);
    dialog->addTextEditor("gain", juce::String(mix.gainDb, 1), "Gain (dB, -60 to +12)");
    dialog->addTextEditor("balance", juce::String(mix.balance, 2), "Balance (-1 left to +1 right)");
    dialog->addComboBox("mute", { "Off", "On" }, "Mute");
    dialog->getComboBoxComponent("mute")->setSelectedId(mix.mute ? 2 : 1);
    dialog->addComboBox("solo", { "Off", "On" }, "Solo");
    dialog->getComboBoxComponent("solo")->setSelectedId(mix.solo ? 2 : 1);
    dialog->addButton("Save", 1, juce::KeyPress(juce::KeyPress::returnKey));
    dialog->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
    dialog->enterModalState(true, juce::ModalCallbackFunction::create(
        [safe = juce::Component::SafePointer(this), dialog, index](int result)
    {
        if (!safe || result != 1 || !safe->canEditMixer())
            return;
        const ProjectGroupMix next { dialog->getTextEditorContents("gain").getFloatValue(),
            dialog->getTextEditorContents("balance").getFloatValue(), dialog->getComboBoxComponent("mute")->getSelectedId() == 2,
            dialog->getComboBoxComponent("solo")->getSelectedId() == 2 };
        if (!std::isfinite(next.gainDb) || next.gainDb < -60.0f || next.gainDb > 12.0f
            || !std::isfinite(next.balance) || std::abs(next.balance) > 1.0f)
        {
            safe->report("Set group gain between -60 and +12 dB and balance between -1 and +1.");
            return;
        }
        if (next == safe->project.groups[index])
            return;
        if (!safe->mixBefore)
            safe->mixBefore = safe->project;
        safe->project.groups[index] = next;
        safe->playback.setMixerSettings(safe->project.mixSettings());
        safe->mixerSaveDue = juce::Time::getMillisecondCounterHiRes() + 400.0;
    }), true);
}

void RecordingProjectView::showTrackRigActions(int index)
{
    if (!canEdit() || index < 0 || static_cast<std::size_t>(index) >= project.tracks.size())
        return;
    const auto safe = juce::Component::SafePointer(this);
    const auto& track = project.tracks[static_cast<std::size_t>(index)];
    juce::PopupMenu menu;
    if (track.rig.isNotEmpty())
    {
        menu.addItem("Load saved rig", [safe, index] { if (safe) safe->loadTrackRig(index, false); });
        menu.addItem("Edit saved rig in Studio", [safe, index] { if (safe) safe->loadTrackRig(index, true); });
    }
    menu.addItem("Save Studio rig to track", [safe, index] { if (safe) safe->saveTrackRig(index); });
    menu.showMenuAsync(juce::PopupMenu::Options().withDeletionCheck(*this));
}

void RecordingProjectView::loadTrackRig(int index, bool openStudio)
{
    if (!canEdit() || index < 0 || static_cast<std::size_t>(index) >= project.tracks.size())
        return;
    const auto file = project.resolveAsset(project.tracks.at(static_cast<std::size_t>(index)).rig);
    if (file == juce::File {})
    {
        report("The track rig file is unavailable.");
        return;
    }

    working = true;
    report("Loading track rig...");
    refresh();
    jobs.addJob([safe = juce::Component::SafePointer(this), file, openStudio]
    {
        juce::MemoryBlock rig;
        const auto result = readRigSnapshot(file, rig);
        juce::MessageManager::callAsync([safe, rig = std::move(rig), result, openStudio]
        {
            if (!safe)
                return;
            safe->working = false;
            const auto decoded = result.wasOk() ? safe->processor.decodeReampRig(rig) : std::nullopt;
            if (result.failed() || !decoded)
                safe->report(result.failed() ? result.getErrorMessage() : "The saved track rig is incompatible.");
            else if (decoded->assetsUnchanged && !decoded->assetsUnchanged())
                safe->report("A model or impulse response in the track rig is unavailable.");
            else if (safe->processor.importState(rig.getData(), static_cast<int>(rig.getSize())))
            {
                safe->report("Track rig loaded into Studio");
                if (openStudio && safe->onEditRigInStudio)
                    safe->onEditRigInStudio();
            }
            safe->refresh();
        });
    });
}

void RecordingProjectView::saveTrackRig(int index)
{
    if (!canEdit() || index < 0 || static_cast<std::size_t>(index) >= project.tracks.size())
        return;
    if (processor.rigAssetsPreparing())
    {
        report("Wait for the Studio rig's audio assets to finish loading.");
        return;
    }
    juce::MemoryBlock state;
    processor.getStateInformation(state);
    if (state.isEmpty())
    {
        report("Could not read the current Studio rig.");
        return;
    }
    working = true;
    report("Saving track rig...");
    refresh();
    jobs.addJob([safe = juce::Component::SafePointer(this), root = project.folder.getChildFile("takes"), index, state = std::move(state)]
    {
        TakeFileResult result { juce::Result::fail("The project takes folder is unavailable."), {} };
        if (!root.isSymbolicLink() && root.createDirectory().wasOk())
            result = createTakeOutputFolder(root, "Track Rig " + juce::Uuid().toString());
        const auto rig = result.folder.getChildFile("Rig.ct");
        if (result.status.wasOk() && !rig.replaceWithData(state.getData(), state.getSize()))
        {
            result.folder.deleteRecursively();
            result = { juce::Result::fail("Could not write the track rig."), {} };
        }
        juce::MessageManager::callAsync([safe, index, result, rig]
        {
            if (!safe)
                return;
            safe->working = false;
            if (result.status.failed())
                safe->report(result.status.getErrorMessage());
            else
            {
                auto next = safe->project;
                auto& track = next.tracks[static_cast<std::size_t>(index)];
                track.rig = stemPath(rig);
                track.rigPinned = true;
                if (!safe->change(std::move(next), "Studio rig saved to track"))
                    result.folder.deleteRecursively();
            }
            safe->refresh();
        });
    });
}

void RecordingProjectView::showImportMenu()
{
    const auto safe = juce::Component::SafePointer(this);
    const auto* practice = processor.standalonePractice();
    const auto backingFile = practice->importStatus().file;
    const auto canImportBacking = canAddBacking();
    juce::PopupMenu menu;
    menu.addItem("Audio file onto selected track...", canEdit(), false,
                 [safe] { if (safe && safe->canEdit()) safe->importWithChooser(); });
    menu.addItem("Backing file onto a new track...", canImportBacking, false,
                 [safe] { if (safe) safe->chooseBacking(); });
    menu.addItem("Current Practice backing onto a new track", canImportBacking && !practice->isChangingTrack()
                 && backingFile != juce::File {}, false, [safe, backingFile] { if (safe) safe->addBacking(backingFile); });
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(import).withDeletionCheck(*this));
}

void RecordingProjectView::importWithChooser()
{
    choose("Import project audio", project.folder, audioPatterns, openFlags,
        [safe = juce::Component::SafePointer(this)](const auto& file) { if (safe) safe->importAudio(file); });
}

bool RecordingProjectView::acceptsAudioDrop(const juce::StringArray& files)
{
    return files.size() == 1 && (hasProject() ? canEdit() : canChangeProject())
        && formats.findFormatForFileExtension(juce::File(files[0]).getFileExtension()) != nullptr;
}

void RecordingProjectView::importAudio(const juce::File& file)
{
    importAudio(file, ProjectTrackRole::audio);
}

bool RecordingProjectView::canAddBacking() const
{
    return hasProject() ? canEdit() && project.tracks.size() < static_cast<std::size_t>(project.trackLimit)
        : canChangeProject();
}

void RecordingProjectView::chooseBacking()
{
    if (!canAddBacking())
        return;
    choose("Choose a backing track for the arrangement", hasProject() ? project.folder : sessionsDirectory().getParentDirectory(),
           audioPatterns, openFlags,
        [safe = juce::Component::SafePointer(this)](const auto& file)
        {
            if (safe)
                safe->addBacking(file);
        });
}

void RecordingProjectView::addBacking(const juce::File& source)
{
    if (!canAddBacking() || !source.existsAsFile())
        return;
    if (!hasProject() && !createNewProject())
        return;
    processor.standalonePractice()->backingTrack().pause();
    importAudio(source, ProjectTrackRole::backing);
}

void RecordingProjectView::importAudio(const juce::File& file, ProjectTrackRole role)
{
    if (!canEdit())
    {
        report("Open a project and stop playback before importing audio.");
        return;
    }
    const auto lane = role == ProjectTrackRole::backing ? -1 : selectedTrack;
    if (lane < 0 && project.tracks.size() >= static_cast<std::size_t>(project.trackLimit))
    {
        report("Select a track or raise the track limit in Project settings.");
        return;
    }
    const auto at = cursor;
    working = true;
    refresh();
    report("Importing audio...");
    jobs.addJob([safe = juce::Component::SafePointer(this), snapshot = project, file, at, lane, role]
    {
        ProjectClip clip;
        clip.start = at;
        const auto result = importProjectAudio(snapshot, file, clip);
        juce::MessageManager::callAsync([safe, result, clip = std::move(clip), lane, role]
        {
            if (!safe)
                return;
            safe->working = false;
            if (result.failed())
                safe->report(result.getErrorMessage());
            else
            {
                auto next = safe->project;
                auto index = lane;
                if (index < 0)
                {
                    index = static_cast<int>(next.tracks.size());
                    ProjectTrack track;
                    track.name = clip.name.isNotEmpty() ? clip.name : role == ProjectTrackRole::backing ? "Backing" : "Audio";
                    track.role = role;
                    next.tracks.push_back(std::move(track));
                }
                auto& clips = next.tracks[static_cast<std::size_t>(index)].clips;
                const auto clipIndex = static_cast<int>(clips.size());
                clips.push_back(clip);
                if (safe->change(std::move(next), role == ProjectTrackRole::backing ? "Backing added to arrangement" : "Audio imported"))
                {
                    safe->selectTrack(index, clipIndex);
                    safe->scrollToTrack(index);
                }
                else
                    safe->project.resolveAsset(clip.asset).deleteFile();
            }
            safe->refresh();
        });
    });
}

void RecordingProjectView::showExportMenu()
{
    if (!canEdit())
        return;
    const auto safe = juce::Component::SafePointer(this);
    const auto choices = [safe](std::optional<ProjectLoop> range)
    {
        juce::PopupMenu menu;
        menu.addItem("Stereo WAV 24-bit...", [safe, range] { if (safe) safe->exportMix(24, false, range); });
        menu.addItem("Stereo WAV 16-bit...", [safe, range] { if (safe) safe->exportMix(16, false, range); });
        menu.addItem("Stereo WAV 32-bit float...", [safe, range] { if (safe) safe->exportMix(32, false, range); });
        menu.addItem("Stereo FLAC 24-bit...", [safe, range] { if (safe) safe->exportMix(24, true, range); });
        menu.addItem("Stereo MP3...", [safe, range] { if (safe) safe->exportMix(0, false, range); });
        menu.addItem("Aligned WAV stems...", [safe, range] { if (safe) safe->exportStems(range); });
        menu.addItem("Mixdown options...", [safe, range] { if (safe) safe->chooseMixdownOptions(range); });
        menu.addItem("Stem options...", [safe, range] { if (safe) safe->chooseStemOptions(range); });
        return menu;
    };
    juce::PopupMenu menu;
    if (project.end() > 0)
    {
        menu.addSubMenu("Full arrangement", choices(std::nullopt));
        menu.addSubMenu("Between loop points", choices(project.loop),
                        project.loop.start < project.loop.end && project.loop.end <= project.end());
        menu.addSubMenu("Time selection", choices(timeSelection),
                        timeSelection && timeSelection->start < timeSelection->end && timeSelection->end <= project.end());
        menu.addSeparator();
    }
    menu.addItem("Export portable project...", [safe] { if (safe) safe->choosePortableProjectExport(); });
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&exportButton).withDeletionCheck(*this));
}

void RecordingProjectView::choosePortableProjectExport()
{
    if (!canEdit())
        return;

    auto* dialog = new StudioAlertWindow("Export portable project",
        "Choose whether to include external NAM models and impulse responses.",
        juce::MessageBoxIconType::NoIcon, this);
    dialog->addComboBox("assets", { "Already bundled assets only", "Include external files I may share" }, "Rig assets");
    dialog->getComboBoxComponent("assets")->setSelectedId(1);
    dialog->addButton("Choose folder", 1, juce::KeyPress(juce::KeyPress::returnKey));
    dialog->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
    const auto safe = juce::Component::SafePointer(this);
    dialog->enterModalState(true, juce::ModalCallbackFunction::create([safe, dialog](int result)
    {
        if (!safe || result != 1 || !safe->canEdit())
            return;
        safe->chooseProjectCopy(ProjectCopy::portable, dialog->getComboBoxComponent("assets")->getSelectedId() == 2);
    }), true);
}

void RecordingProjectView::chooseProjectCopy(ProjectCopy kind, bool includeExternalAssets)
{
    if (!canEdit())
        return;
    const auto portable = kind == ProjectCopy::portable;
    const auto parent = project.folder.getParentDirectory();
    const auto name = juce::File::createLegalFileName(project.name) + (portable ? " Portable" : " Copy");
    choose(portable ? "Name the portable project folder" : "Choose a folder for the new project copy",
        parent.getNonexistentChildFile(name, {}, false), {}, saveFlags,
        [safe = juce::Component::SafePointer(this), kind, portable, includeExternalAssets](const auto& folder)
    {
        if (!safe)
            return;
        safe->startExport([folder, portable, includeExternalAssets](const auto& snapshot, const auto& control)
        {
            if (portable)
                return exportPortableProject(snapshot, folder, includeExternalAssets, control);
            auto copy = snapshot;
            copy.id = juce::Uuid().toString();
            copy.name = folder.getFileName().substring(0, 100);
            return exportPortableProject(copy, folder, includeExternalAssets, control);
        }, "Project copy saved to " + folder.getFullPathName(), [safe, folder, kind]
        {
            if (!safe || kind == ProjectCopy::portable)
                return;
            const auto manifest = folder.getChildFile("project.json");
            if (kind == ProjectCopy::saveAs)
                safe->openProject(manifest);
            else
                safe->rememberProject(manifest);
        });
    });
}

std::vector<int> RecordingProjectView::selectedExportTracks() const
{
    std::vector<int> tracks;
    for (const auto& location : selectedClipLocations())
    {
        const auto track = location.first;
        if (tracks.empty() || tracks.back() != track)
            tracks.push_back(track);
    }
    if (tracks.empty() && selectedTrack >= 0)
        tracks.push_back(selectedTrack);
    return tracks;
}

void RecordingProjectView::chooseMixdownOptions(std::optional<ProjectLoop> range)
{
    if (!canEdit())
        return;
    auto tracks = selectedExportTracks();
    auto* dialog = new StudioAlertWindow("Project mixdown", {}, juce::MessageBoxIconType::NoIcon, this);
    dialog->addComboBox("format", { "WAV 16-bit", "WAV 24-bit", "WAV 32-bit float", "FLAC 24-bit", "MP3" }, "Format");
    dialog->getComboBoxComponent("format")->setSelectedId(2);
    dialog->addComboBox("rate", { "Project rate", "44.1 kHz", "48 kHz", "88.2 kHz", "96 kHz" }, "Sample rate");
    dialog->getComboBoxComponent("rate")->setSelectedId(1);
    dialog->addComboBox("channels", { "Stereo", "Mono" }, "Output");
    dialog->getComboBoxComponent("channels")->setSelectedId(1);
    dialog->addComboBox("level", { "Mix level", "Normalize peak to -1 dBFS" }, "Level");
    dialog->getComboBoxComponent("level")->setSelectedId(1);
    dialog->addComboBox("dither", { "Off", "TPDF for integer export" }, "Dither");
    dialog->getComboBoxComponent("dither")->setSelectedId(1);
    dialog->addComboBox("limiter", { "Use project setting", "Bypass" }, "Master effects");
    dialog->getComboBoxComponent("limiter")->setSelectedId(1);
    dialog->addComboBox("tail", { "Off", "0.5 seconds", "1 second", "2 seconds", "5 seconds", "10 seconds" }, "Tail padding");
    dialog->getComboBoxComponent("tail")->setSelectedId(1);
    if (!tracks.empty())
    {
        dialog->addComboBox("tracks", { "All audible tracks", "Selected tracks only" }, "Tracks");
        dialog->getComboBoxComponent("tracks")->setSelectedId(1);
    }
    dialog->addButton("Choose file", 1, juce::KeyPress(juce::KeyPress::returnKey));
    dialog->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
    dialog->enterModalState(true, juce::ModalCallbackFunction::create(
        [safe = juce::Component::SafePointer(this), dialog, range, tracks = std::move(tracks)](int result) mutable
    {
        if (!safe || result != 1 || !safe->canEdit())
            return;
        constexpr std::array depths { 16, 24, 32, 24, 0 };
        constexpr std::array rates { 0, 44100, 48000, 88200, 96000 };
        constexpr std::array tails { 0, 500, 1000, 2000, 5000, 10000 };
        const auto format = static_cast<std::size_t>(std::max(0, dialog->getComboBoxComponent("format")->getSelectedItemIndex()));
        const auto rate = static_cast<std::size_t>(std::max(0, dialog->getComboBoxComponent("rate")->getSelectedItemIndex()));
        const auto tail = static_cast<std::size_t>(std::max(0, dialog->getComboBoxComponent("tail")->getSelectedItemIndex()));
        const auto secondOption = [dialog](const char* id) { return dialog->getComboBoxComponent(id)->getSelectedId() == 2; };
        const ProjectMixExportOptions options { rates[rate], secondOption("channels"), secondOption("level"),
                                                secondOption("dither"), !secondOption("limiter"), tails[tail] };
        if (tracks.empty() || !secondOption("tracks"))
            tracks.clear();
        safe->exportMix(depths[format], format == 3, range, options, std::move(tracks));
    }), true);
}

void RecordingProjectView::exportMix(int bits, bool flac, std::optional<ProjectLoop> range, ProjectMixExportOptions options,
                                     std::vector<int> trackGroup)
{
    const juce::String extension = bits == 0 ? ".mp3" : flac ? ".flac" : ".wav";
    const auto name = range ? "Region" : "Mix";
    choose("Export the project mix", project.folder.getChildFile(name + extension), "*" + extension, saveFlags,
        [safe = juce::Component::SafePointer(this), bits, extension, range, options, trackGroup = std::move(trackGroup)](const auto& file)
    {
        if (safe)
        {
            const auto output = file.withFileExtension(extension);
            safe->startExport([output, bits, range, options, trackGroup](const auto& snapshot, const auto& control)
            {
                if (trackGroup.empty())
                    return exportProjectMix(snapshot, output, bits, control, range, options);
                auto selected = snapshot;
                for (auto& group : selected.groups)
                    group.solo = false;
                for (std::size_t i = 0; i < selected.tracks.size(); ++i)
                {
                    auto& track = selected.tracks[i];
                    track.mute |= !std::binary_search(trackGroup.begin(), trackGroup.end(), static_cast<int>(i));
                    track.solo = false;
                }
                return exportProjectMix(selected, output, bits, control, range, options);
            }, "Exported " + output.getFileName());
        }
    });
}

void RecordingProjectView::startExport(ExportAction action, juce::String success, std::function<void()> onSuccess)
{
    if (!canEdit() || !flushMixerEdits())
        return;
    working = true;
    exportJob = std::make_shared<ExportJob>();
    refresh();
    jobs.addJob([safe = juce::Component::SafePointer(this), job = exportJob, snapshot = project,
                 action = std::move(action), success = std::move(success), onSuccess = std::move(onSuccess)]
    {
        const ExportControl control {
            [job] { return job->canceled.load(std::memory_order_relaxed); },
            [job](float progress) { job->progress.store(progress, std::memory_order_relaxed); }
        };
        const auto result = action(snapshot, control);
        juce::MessageManager::callAsync([safe, result, success, onSuccess]
        {
            if (safe)
            {
                safe->exportJob.reset();
                safe->working = false;
                safe->report(result.wasOk() ? success : result.getErrorMessage());
                safe->refresh();
                if (result.wasOk() && onSuccess)
                    onSuccess();
            }
        });
    });
}

void RecordingProjectView::showTimelineMenu()
{
    const auto safe = juce::Component::SafePointer(this);
    const auto waveform = waveformHeightMenu(waveformHeight(), [safe](int scale)
    {
        if (safe && safe->hasProject())
            safe->setWaveformDisplay(safe->requestedTrackLaneHeight(), scale);
    });
    juce::PopupMenu menu;
    const auto options = juce::PopupMenu::Options().withTargetComponent(timelineMenu).withDeletionCheck(*this);
    if (!canEdit())
    {
        menu.addSubMenu("Waveform height", waveform);
        menu.showMenuAsync(options);
        return;
    }
    menu.addItem(1, "Add marker at playhead", project.markers.size() < 128);
    menu.addItem(2, "Remove marker at playhead", std::any_of(project.markers.begin(), project.markers.end(),
        [this](const auto& marker) { return marker.position == cursor; }));
    menu.addItem(3, "Set loop start at playhead");
    menu.addItem(4, "Set loop end at playhead");
    menu.addItem(5, "Loop playback", project.loop.end <= project.end()
        && project.loop.end - project.loop.start >= project.sampleRate / 20, project.loopEnabled);
    const auto punchLabel = project.punchPreRollStart() < project.loop.start
        ? "Punch record with pre-roll" : "Punch record between loop points";
    menu.addItem(6, punchLabel,
        project.loop.end > project.loop.start && project.loop.end - project.loop.start >= project.sampleRate / 20
        && !armedTracks.empty());
    menu.addItem(7, "Record repeated loop passes", project.loop.end - project.loop.start >= project.sampleRate / 20
        && !armedTracks.empty());
    juce::PopupMenu grid;
    const std::array<const char*, 5> gridNames { "Seconds", "Bars", "Quarter notes", "Eighth notes", "Sixteenth notes" };
    for (std::size_t i = 0; i < gridNames.size(); ++i)
        grid.addItem(10 + static_cast<int>(i), gridNames[i], true, static_cast<std::size_t>(project.timeline.grid) == i);
    juce::PopupMenu snap;
    snap.addItem(20, "Grid", true, project.timeline.snapGrid);
    snap.addItem(21, "Markers", true, project.timeline.snapMarkers);
    snap.addItem(22, "Clip edges", true, project.timeline.snapClips);
    menu.addSeparator();
    menu.addSubMenu("Ruler and grid", grid);
    menu.addSubMenu("Snap to", snap);
    juce::PopupMenu heights;
    const std::array heightNames { "Standard", "Medium", "Large", "Extra large" };
    for (std::size_t i = 0; i < trackHeights.size(); ++i)
        if (trackHeights[i] < trackLaneHeightLimit())
            heights.addItem(trackHeightMenuStart + static_cast<int>(i), heightNames[i], true, trackHeights[i] == trackLaneHeight());
    heights.addItem(fillTrackHeightMenuItem, "Fill view", true, trackLaneHeight() == trackLaneHeightLimit());
    menu.addSubMenu("Track height", heights);
    menu.addSubMenu("Waveform height", waveform);
    juce::PopupMenu clock;
    clock.addItem(43, "Hours, minutes, seconds, milliseconds", true, !project.timeline.musicalClock);
    clock.addItem(44, "Bars and beats", true, project.timeline.musicalClock);
    menu.addSubMenu("Transport clock", clock);
    menu.addItem(33, "Fit time selection", timeSelection && timeSelection->end > timeSelection->start);
    menu.addItem(34, "Clear time selection", timeSelection.has_value());
    juce::PopupMenu navigation;
    navigation.addItem(35, "Return to beginning");
    navigation.addItem(36, "Rewind one bar");
    navigation.addItem(37, "Forward one bar");
    navigation.addItem(38, "Previous marker", std::any_of(project.markers.begin(), project.markers.end(),
        [this](const auto& marker) { return marker.position < cursor; }));
    navigation.addItem(39, "Next marker", std::any_of(project.markers.begin(), project.markers.end(),
        [this](const auto& marker) { return marker.position > cursor; }));
    menu.addSubMenu("Navigate", navigation);
    if (!project.markers.empty())
        menu.addSeparator();
    for (std::size_t i = 0; i < project.markers.size(); ++i)
        menu.addItem(100 + static_cast<int>(i), project.markers[i].name);
    menu.showMenuAsync(options, [safe](int result)
    {
        if (!safe || !safe->canEdit() || result == 0)
            return;
        if (result >= 100)
        {
            safe->seek(safe->project.markers.at(static_cast<std::size_t>(result - 100)).position);
            return;
        }
        if (result == 5)
        {
            safe->toggleLoopPlayback();
            return;
        }
        if (result == 6 || result == 7)
        {
            safe->seek(safe->project.loop.start);
            safe->cue(result == 6 ? Start::punch : Start::loopRecord);
            return;
        }
        if (result == 33)
        {
            safe->fitTimeSelection();
            return;
        }
        if (result == 34)
        {
            safe->timeSelection.reset();
            safe->timeline->repaint();
            return;
        }
        if (result >= 35 && result <= 39)
        {
            if (result == 35)
                safe->seek(0);
            else if (result <= 37)
            {
                const auto bar = std::llround(safe->project.meter.barSeconds(safe->project.tempo) * safe->project.sampleRate);
                safe->seek(safe->cursor + (result == 36 ? -bar : bar));
            }
            else
                safe->stepMarker(result == 38 ? -1 : 1);
            return;
        }
        auto next = safe->project;
        juce::String message;
        if (result == 43 || result == 44)
        {
            next.timeline.musicalClock = result == 44;
            safe->change(std::move(next), "Timeline display updated");
            return;
        }
        if (result >= 10 && result <= 14)
        {
            next.timeline.grid = static_cast<ProjectTimelineSettings::Grid>(result - 10);
            safe->change(std::move(next), "Timeline grid updated");
            return;
        }
        if (result >= trackHeightMenuStart && result <= fillTrackHeightMenuItem)
        {
            const auto height = result == fillTrackHeightMenuItem ? safe->trackLaneHeightLimit()
                : trackHeights[static_cast<std::size_t>(result - trackHeightMenuStart)];
            safe->setWaveformDisplay(height, safe->waveformHeight());
            if (result == fillTrackHeightMenuItem)
                safe->scrollToTrack(std::max(0, safe->selectedTrack));
            return;
        }
        switch (result)
        {
            case 1:
            {
                ProjectMarker marker;
                marker.name = "Marker " + juce::String(static_cast<int>(next.markers.size()) + 1);
                marker.position = safe->cursor;
                next.markers.push_back(std::move(marker));
                message = "Marker added";
                break;
            }
            case 2:
                std::erase_if(next.markers, [safe](const auto& marker) { return marker.position == safe->cursor; });
                message = "Marker removed";
                break;
            case 3:
                next.loop.start = safe->cursor;
                message = "Loop start set at " + transportTime(static_cast<double>(safe->cursor) / next.sampleRate);
                break;
            case 4:
                next.loop.end = safe->cursor;
                message = "Loop end set at " + transportTime(static_cast<double>(safe->cursor) / next.sampleRate);
                break;
            case 20:
                next.timeline.snapGrid = !next.timeline.snapGrid;
                message = next.timeline.snapGrid ? "Grid snapping enabled" : "Grid snapping disabled";
                break;
            case 21:
                next.timeline.snapMarkers = !next.timeline.snapMarkers;
                message = next.timeline.snapMarkers ? "Marker snapping enabled" : "Marker snapping disabled";
                break;
            case 22:
                next.timeline.snapClips = !next.timeline.snapClips;
                message = next.timeline.snapClips ? "Clip snapping enabled" : "Clip snapping disabled";
                break;
            default: return;
        }
        safe->change(std::move(next), message);
    });
}

void RecordingProjectView::chooseStemOptions(std::optional<ProjectLoop> range)
{
    if (!canEdit())
        return;
    auto tracks = selectedExportTracks();
    auto* dialog = new StudioAlertWindow("Aligned WAV stems", "Stems share a start time and exclude the master fader and effects.",
                                         juce::MessageBoxIconType::NoIcon, this);
    dialog->addComboBox("mix", { "Apply track fader and pan", "Center pan and use unity gain" }, "Track mix");
    dialog->getComboBoxComponent("mix")->setSelectedId(1);
    dialog->addComboBox("layout", { "One file per track", "Combine routed tracks into group stems" }, "Stem layout");
    dialog->getComboBoxComponent("layout")->setSelectedId(1);
    if (!tracks.empty())
    {
        dialog->addComboBox("tracks", { "All audible tracks", "Selected tracks only" }, "Tracks");
        dialog->getComboBoxComponent("tracks")->setSelectedId(1);
    }
    dialog->addButton("Choose folder", 1, juce::KeyPress(juce::KeyPress::returnKey));
    dialog->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
    dialog->enterModalState(true, juce::ModalCallbackFunction::create(
        [safe = juce::Component::SafePointer(this), dialog, range, tracks = std::move(tracks)](int result) mutable
    {
        if (!safe || result != 1 || !safe->canEdit())
            return;
        if (!tracks.empty() && dialog->getComboBoxComponent("tracks")->getSelectedId() == 1)
            tracks.clear();
        safe->exportStems(range, { dialog->getComboBoxComponent("mix")->getSelectedId() == 1, std::move(tracks),
                                  dialog->getComboBoxComponent("layout")->getSelectedId() == 2 });
    }), true);
}

void RecordingProjectView::exportStems(std::optional<ProjectLoop> range, ProjectStemExportOptions options)
{
    choose("Choose a folder for aligned WAV stems", project.folder, {}, juce::FileBrowserComponent::openMode
        | juce::FileBrowserComponent::canSelectDirectories, [safe = juce::Component::SafePointer(this), range, options = std::move(options)](const auto& folder)
    {
        if (safe)
        {
            safe->startExport([folder, range, options](const auto& snapshot, const auto& control)
            {
                return exportProjectStems(snapshot, folder, control, range, options);
            }, "Stems exported to " + folder.getFileName());
        }
    });
}

void RecordingProjectView::relinkClip()
{
    const auto missing = project.tracks[static_cast<std::size_t>(selectedTrack)].clips[static_cast<std::size_t>(selectedClip)].asset;
    choose("Locate the missing project audio", project.folder, audioPatterns, openFlags,
        [safe = juce::Component::SafePointer(this), missing](const auto& file)
    {
        if (!safe || !safe->canEdit())
            return;
        safe->working = true;
        safe->refresh();
        safe->report("Checking the replacement audio...");
        safe->jobs.addJob([safe, snapshot = safe->project, file, missing]
        {
            ProjectClip replacement;
            const auto result = importProjectAudio(snapshot, file, replacement);
            juce::MessageManager::callAsync([safe, result, missing, replacement]
            {
                if (!safe)
                    return;
                safe->working = false;
                if (result.failed())
                {
                    safe->report(result.getErrorMessage());
                    safe->refresh();
                    return;
                }
                auto next = safe->project;
                for (auto& track : next.tracks)
                    for (auto& clip : track.clips)
                        if (clip.asset == missing)
                        {
                            if (clip.offset + clip.length > replacement.length)
                            {
                                safe->report("The replacement is shorter than the existing clip edits.");
                                safe->refresh();
                                return;
                            }
                            clip.asset = replacement.asset;
                        }
                safe->change(std::move(next), "Missing project audio relinked");
            });
        });
    });
}

void RecordingProjectView::showClipMenu(std::optional<juce::Point<int>> screenPosition)
{
    const auto* selected = selectedProjectClip();
    if (!canEdit() || selected == nullptr)
        return;
    const auto& original = *selected;
    const auto inside = cursor > original.start && cursor < original.start + original.length;
    const auto locations = selectedClipLocations();
    auto options = juce::PopupMenu::Options().withTargetComponent(clips).withDeletionCheck(*this);
    if (screenPosition)
        options = options.withTargetScreenArea({ screenPosition->x, screenPosition->y, 1, 1 });
    if (locations.size() > 1)
    {
        juce::PopupMenu group;
        const auto oneTrack = locations.size() == 2 && locations[0].first == locations[1].first;
        group.addItem("Crossfade selected overlap", oneTrack, false,
            [safe = juce::Component::SafePointer(this), locations]
        {
            if (!safe || !safe->canEdit())
                return;
            auto next = safe->project;
            if (next.crossfade(locations[0].first, locations[0].second, locations[1].second))
                safe->change(std::move(next), "Crossfade applied");
            else
                safe->report("Select two partially overlapping clips on the same track.");
        });
        const auto safe = juce::Component::SafePointer(this);
        group.addItem("Copy selected clips", [safe] { if (safe && safe->canEdit()) safe->copySelectedClips(); });
        group.addItem("Duplicate selected clips", [safe] { if (safe && safe->canEdit()) safe->duplicateSelectedClips(); });
        group.addItem("Crop to time selection", timeSelection.has_value(), false,
            [safe] { if (safe && safe->canEdit()) safe->cropSelectedClips(); });
        group.addItem("Remove selected clips", [safe] { if (safe && safe->canEdit()) safe->removeSelectedClips(); });
        group.showMenuAsync(options);
        return;
    }
    juce::PopupMenu menu;
    menu.addItem(1, "Split at playhead", inside);
    menu.addItem(2, "Trim start to playhead", inside);
    menu.addItem(3, "Trim end to playhead", inside);
    menu.addItem(4, "Duplicate after clip");
    menu.addItem(5, "Remove clip");
    menu.addItem(6, "Clip gain and fades...");
    const auto source = project.resolveAsset(original.asset);
    const auto originalDI = original.asset.endsWith("/Dry DI.wav");
    const auto role = project.tracks[static_cast<std::size_t>(selectedTrack)].role;
    const auto rawTrack = isProjectInputTrack(role) && !isProjectRigTrack(role);
    if (source.existsAsFile() && (originalDI || (rawTrack && original.asset.startsWith("takes/") && original.take.isNotEmpty())))
    {
        juce::PopupMenu reamp;
        const auto safe = juce::Component::SafePointer(this);
        const auto* linkedWet = linkedProcessedClip(original);
        reamp.addItem(processor.standaloneDIPlayback()->isPlaying() ? "Stop live DI preview" : "Loop DI through Studio",
                      [safe] { if (safe) safe->previewDI(); });
        if (linkedWet != nullptr)
            reamp.addItem("Compare with original at matched level...", [safe] { if (safe) safe->compareReamp(); });
        if (reampComparison && comparisonClip == original.id)
        {
            for (const auto side : { ToneComparisonSide::before, ToneComparisonSide::after })
                reamp.addItem(side == ToneComparisonSide::before ? "Play matched original" : "Play matched reamp",
                    [safe, side]
                {
                    if (!safe || !safe->canEdit())
                        return;
                    safe->processor.standaloneDIPlayback()->pause();
                    if (safe->processor.toneComparison().play(safe->reampComparison, side))
                        safe->report(side == ToneComparisonSide::before ? "Auditioning matched original" : "Auditioning matched reamp");
                });
        }
        reamp.addSeparator();
        reamp.addItem("Current Studio rig", [safe] { if (safe) safe->reampClip(); });
        if (const auto file = savedClipRig(); file.existsAsFile())
            reamp.addItem("Saved track rig", [safe, file] { if (safe) safe->reampClip(file); });
        const Recorder::Take take { source.getParentDirectory() };
        const auto archivedRig = originalDI ? take.rigFile()
            : linkedWet != nullptr && linkedWet->asset.endsWith("/Second Processed.wav") ? take.secondRigSnapshot() : juce::File {};
        if (archivedRig.existsAsFile() && !archivedRig.isSymbolicLink())
        {
            reamp.addItem("Original take rig", [safe, archivedRig] { if (safe) safe->reampClip(archivedRig); });
            if (originalDI && take.automationFile().existsAsFile() && !take.automationFile().isSymbolicLink())
                reamp.addItem("Original rig with recorded changes", [safe, archivedRig] { if (safe) safe->reampClip(archivedRig, true); });
        }
        menu.addSubMenu("Reamp DI", reamp);
    }
    menu.addItem(8, "Relink missing audio source...", !project.resolveAsset(original.asset).existsAsFile());
    menu.addItem(9, original.mute ? "Unmute clip" : "Mute clip");
    menu.addItem(10, "Crop to time selection", timeSelection && timeSelection->start < original.start + original.length
        && timeSelection->end > original.start);
    const auto recording = original.take;
    if (recording.isNotEmpty())
        menu.addSubMenu("Linked take", linkedTakeActions(recording, original.name));
    if (original.pass > 0)
    {
        juce::PopupMenu passes;
        for (const auto pass : project.passesFor(recording))
            passes.addItem(100 + pass, "Pass " + juce::String(pass), true, pass == original.pass);
        menu.addSubMenu("Loop takes", passes);
    }
    menu.showMenuAsync(options,
        [safe = juce::Component::SafePointer(this), recording](int result)
    {
        if (!safe || !safe->canEdit() || safe->selectedProjectClip() == nullptr || result == 0)
            return;
        if (result >= 100)
        {
            auto next = safe->project;
            if (next.selectPass(recording, result - 100))
            {
                safe->selectedClip = -1;
                safe->selectedClipIds.clear();
                safe->change(std::move(next), "Selected loop pass " + juce::String(result - 100));
            }
            return;
        }
        if (result == 6)
        {
            safe->showClipSettings();
            return;
        }
        if (result == 8)
        {
            safe->relinkClip();
            return;
        }
        if (result == 10)
        {
            safe->cropSelectedClips();
            return;
        }
        if (result == 1)
        {
            safe->splitSelectedClip();
            return;
        }
        if (result == 4)
        {
            safe->duplicateSelectedClips();
            return;
        }

        if (result == 5)
        {
            safe->removeSelectedClips();
            return;
        }
        auto next = safe->project;
        auto& lane = next.tracks[static_cast<std::size_t>(safe->selectedTrack)].clips;
        auto& clip = lane[static_cast<std::size_t>(safe->selectedClip)];
        const auto prefix = safe->cursor - clip.start;
        if (result == 2 || result == 3)
        {
            if (result == 2)
            {
                clip.start += prefix;
                clip.offset += prefix;
                clip.length -= prefix;
            }
            else
                clip.length = prefix;
            clip.fadeIn = std::min(clip.fadeIn, clip.length);
            clip.fadeOut = std::min(clip.fadeOut, clip.length);
        }
        else if (result == 9)
            clip.mute = !clip.mute;
        safe->change(std::move(next), "Arrangement updated");
    });
}

void RecordingProjectView::showClipSettings()
{
    const auto& clip = project.tracks[static_cast<std::size_t>(selectedTrack)].clips[static_cast<std::size_t>(selectedClip)];
    auto* dialog = new StudioAlertWindow("Clip settings", {}, juce::MessageBoxIconType::NoIcon, this);
    const auto rate = project.sampleRate;
    dialog->addTextEditor("gain", juce::String(clip.gainDb, 1), "Gain (dB, -60 to +12)");
    dialog->addTextEditor("in", juce::String(clip.fadeIn * 1000.0 / rate, 1), "Fade in (milliseconds)");
    dialog->addTextEditor("out", juce::String(clip.fadeOut * 1000.0 / rate, 1), "Fade out (milliseconds)");
    dialog->addButton("Save", 1, juce::KeyPress(juce::KeyPress::returnKey));
    dialog->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
    dialog->enterModalState(true, juce::ModalCallbackFunction::create([safe = juce::Component::SafePointer(this), dialog, rate](int result)
    {
        if (!safe || result != 1 || !safe->canEdit())
            return;
        auto next = safe->project;
        auto& region = next.tracks[static_cast<std::size_t>(safe->selectedTrack)].clips[static_cast<std::size_t>(safe->selectedClip)];
        const auto frames = [&](const char* key)
        {
            const auto milliseconds = dialog->getTextEditorContents(key).getDoubleValue();
            return std::llround(std::clamp(milliseconds, 0.0, region.length * 1000.0 / rate) * rate / 1000.0);
        };
        region.gainDb = dialog->getTextEditorContents("gain").getFloatValue();
        region.fadeIn = frames("in");
        region.fadeOut = frames("out");
        safe->change(std::move(next), "Clip settings saved");
    }), true);
}

juce::File RecordingProjectView::savedClipRig() const
{
    const auto& track = project.tracks[static_cast<std::size_t>(selectedTrack)];
    if (track.rig.isNotEmpty())
        return project.resolveAsset(track.rig);
    const auto linked = std::ranges::find(project.tracks, track.linkedTrack, &ProjectTrack::id);
    return linked != project.tracks.end() ? project.resolveAsset(linked->rig) : juce::File {};
}

void RecordingProjectView::previewDI()
{
    if (!canEdit())
        return;
    auto& player = *processor.standaloneDIPlayback();
    if (player.isPlaying())
    {
        stopRigAudition();
        report("Live DI preview stopped");
        return;
    }
    const auto* clip = selectedProjectClip();
    if (clip == nullptr)
        return;
    auto source = AudioFilePlayer::openReader(project.resolveAsset(clip->asset));
    if (!source)
    {
        report("Could not open the selected DI.");
        return;
    }
    const auto sourceFrames = static_cast<std::int64_t>(source->lengthInSamples);
    TakeEdit edit;
    edit.start = clip->offset;
    edit.end = std::min(sourceFrames, clip->offset + clip->length);
    auto reader = openEditedTakeReader(std::move(source), edit, sourceFrames);
    AudioFilePlayer::LoadSettings preview;
    if (reader)
    {
        const auto duration = static_cast<double>(reader->lengthInSamples) / reader->sampleRate;
        if (duration > AudioFilePlayer::minimumLoopSeconds)
            preview.loop = AudioFilePlayer::LoopRegion{ 0.0, duration };
    }
    stopRigAudition();
    processor.standalonePlayback()->pause();
    processor.standalonePractice()->backingTrack().pause();
    if (!reader || player.load(std::move(reader), preview).failed() || !player.play())
    {
        report("Could not audition the DI. Check the audio output device.");
        return;
    }
    report("Playing DI through Studio. Use Stop DI in Studio or Stop in Recorder to end the preview.");
    if (onEditRigInStudio)
        onEditRigInStudio();
}

void RecordingProjectView::stopRigAudition()
{
    ++auditionRevision;
    processor.standaloneDIPlayback()->pause();
    if (reampComparison)
        processor.toneComparison().stop(reampComparison.get());
}

const ProjectClip* RecordingProjectView::linkedProcessedClip(const ProjectClip& dry) const
{
    const auto& lane = project.tracks[static_cast<std::size_t>(selectedTrack)];
    const auto match = std::ranges::find(project.tracks, lane.linkedTrack, &ProjectTrack::id);
    const ProjectClip* original = nullptr;
    std::int64_t overlap = 0;
    if (match != project.tracks.end())
        for (const auto& candidate : match->clips)
            if (candidate.take == dry.take && candidate.pass == dry.pass
                && (candidate.asset.endsWith("/Processed.wav") || candidate.asset.endsWith("/Second Processed.wav")))
            {
                const auto length = std::min(dry.start + dry.length, candidate.start + candidate.length)
                    - std::max(dry.start, candidate.start);
                if (length > overlap)
                {
                    overlap = length;
                    original = &candidate;
                }
            }
    return original;
}

void RecordingProjectView::compareReamp()
{
    const auto* clip = selectedProjectClip();
    if (!canEdit() || clip == nullptr)
        return;
    const auto* original = linkedProcessedClip(*clip);
    if (original == nullptr || project.sampleRate != juce::roundToInt(processor.displaySampleRate()))
    {
        report("Select an overlapping DI and original guitar take, and set the device to the project rate.");
        return;
    }
    ReampRig rig;
    try { rig = processor.snapshotReampRig(); }
    catch (const std::exception& error)
    {
        report(juce::String::fromUTF8(error.what()));
        return;
    }
    const auto begin = std::max(clip->start, original->start);
    const auto overlap = std::min(clip->start + clip->length, original->start + original->length) - begin;
    const auto dry = project.resolveAsset(clip->asset);
    const auto wet = project.resolveAsset(original->asset);
    stopRigAudition();
    processor.standalonePlayback()->pause();
    processor.standalonePractice()->backingTrack().pause();
    const auto revision = auditionRevision;
    working = true;
    report("Preparing matched reamp comparison...");
    refresh();
    jobs.addJob([safe = juce::Component::SafePointer(this), id = clip->id, revision, dry, wet,
                 dryStart = clip->offset + begin - clip->start, wetStart = original->offset + begin - original->start,
                 overlap, rig = std::move(rig)]
    {
        std::shared_ptr<const ToneComparison> pair;
        juce::String error;
        try { pair = std::make_shared<ToneComparison>(makeReampComparison(dry, wet, dryStart, wetStart, overlap, rig)); }
        catch (const std::exception& failure) { error = juce::String::fromUTF8(failure.what()); }
        juce::MessageManager::callAsync([safe, id, revision, pair = std::move(pair), error]
        {
            if (!safe)
                return;
            safe->working = false;
            if (revision != safe->auditionRevision)
            {
                safe->report("Reamp comparison canceled");
                safe->refresh();
                return;
            }
            if (pair && safe->processor.toneComparison().play(pair, ToneComparisonSide::before))
            {
                safe->reampComparison = pair;
                safe->comparisonClip = id;
                safe->report("Playing matched original. Use Reamp DI to switch to the matched reamp.");
            }
            else
                safe->report(error.isNotEmpty() ? error : "The audio output changed. Try the comparison again.");
            safe->refresh();
        });
    });
}

void RecordingProjectView::reampClip(juce::File savedRig, bool replayAutomation)
{
    if (!canEdit() || selectedProjectClip() == nullptr)
        return;
    if (project.tracks.size() >= static_cast<std::size_t>(project.trackLimit))
    {
        report("Raise the track limit in Project settings to add a reamp.");
        return;
    }
    const auto clip = *selectedProjectClip();
    const auto source = project.resolveAsset(clip.asset);
    if (source == juce::File {})
    {
        report("The original DI file is unavailable.");
        return;
    }
    if (savedRig == juce::File {})
    {
        try
        {
            auto rig = processor.snapshotReampRig();
            juce::MemoryBlock rigState;
            processor.getStateInformation(rigState);
            renderReamp(clip, source, std::move(rig), std::move(rigState), false);
        }
        catch (const std::exception& error)
        {
            report(juce::String::fromUTF8(error.what()));
        }
        return;
    }

    working = true;
    report("Reading the saved reamp rig...");
    refresh();
    jobs.addJob([safe = juce::Component::SafePointer(this), clip, source, savedRig, replayAutomation]
    {
        juce::MemoryBlock state;
        const auto result = readRigSnapshot(savedRig, state);
        juce::MessageManager::callAsync([safe, clip, source, result, state = std::move(state), replayAutomation]() mutable
        {
            if (!safe)
                return;
            if (result.wasOk())
            {
                if (auto decoded = safe->processor.decodeReampRig(state, replayAutomation))
                {
                    safe->renderReamp(clip, source, std::move(*decoded), std::move(state), replayAutomation);
                    return;
                }
            }
            safe->working = false;
            safe->report(result.failed() ? result.getErrorMessage() : "The saved reamp rig is incompatible.");
            safe->refresh();
        });
    });
}

void RecordingProjectView::renderReamp(ProjectClip clip, juce::File source, ReampRig rig, juce::MemoryBlock rigState,
                                       bool replayAutomation)
{
    working = true;
    exportJob = std::make_shared<ExportJob>();
    exportJob->reamp = true;
    report("Reamping the saved DI...");
    refresh();
    jobs.addJob([safe = juce::Component::SafePointer(this), snapshot = project, clip = std::move(clip), source = std::move(source),
                 rig = std::move(rig), rigState = std::move(rigState), replayAutomation, job = exportJob]
    {
        const auto original = AudioFilePlayer::openReader(source);
        const auto root = snapshot.folder.getChildFile("takes");
        auto result = juce::Result::fail("Could not prepare the reamp.");
        ProjectClip rendered;
        juce::File outputFolder;
        juce::String warning;
        if (original && !root.isSymbolicLink() && root.createDirectory().wasOk())
        {
            Recorder::Take take { source.getParentDirectory(), original->lengthInSamples, snapshot.sampleRate };
            const ExportControl control {
                [job] { return job->canceled.load(std::memory_order_relaxed); },
                [job](float progress) { job->progress.store(progress, std::memory_order_relaxed); }
            };
            const auto output = reampProjectInput(take, source, root, rig, replayAutomation, control);
            result = output.status;
            warning = output.warning;
            if (result.wasOk())
            {
                outputFolder = output.folder;
                const auto renderedFile = output.folder.getChildFile("Reamped.wav");
                const auto savedRig = output.folder.getChildFile("Rig.ct");
                if (!savedRig.replaceWithData(rigState.getData(), rigState.getSize()))
                    result = juce::Result::fail("The audio was rendered but its rig could not be saved.");
                else
                {
                    rendered = clip;
                    rendered.id = juce::Uuid().toString();
                    rendered.asset = stemPath(renderedFile);
                    rendered.name = ("Reamp | " + (clip.name.isNotEmpty() ? clip.name : source.getFileNameWithoutExtension())).substring(0, 100);
                    rendered.pass = 0;
                    const auto audio = AudioFilePlayer::openReader(renderedFile);
                    if (!audio)
                        result = juce::Result::fail("Could not verify the reamped audio.");
                    else
                    {
                        const auto limit = std::int64_t(snapshot.sampleRate) * RecordingProject::maximumSeconds;
                        const auto available = audio->lengthInSamples - rendered.offset;
                        const auto keep = clip.offset + clip.length == take.frames ? available : clip.length;
                        rendered.length = std::min<std::int64_t>({ keep, available, limit - std::max(rendered.start, rendered.offset) });
                        if (rendered.length > 0)
                        {
                            rendered.fadeIn = std::min(rendered.fadeIn, rendered.length);
                            rendered.fadeOut = std::min(rendered.fadeOut, rendered.length);
                        }
                    }
                }
            }
        }
        if (outputFolder != juce::File {} && (result.failed() || rendered.length < 1))
        {
            outputFolder.deleteRecursively();
            outputFolder = juce::File {};
        }
        juce::MessageManager::callAsync([safe, rendered, result, warning, outputFolder, job]
        {
            if (!safe)
            {
                if (outputFolder != juce::File {})
                    outputFolder.deleteRecursively();
                return;
            }
            safe->working = false;
            safe->exportJob.reset();
            if (job->canceled.load(std::memory_order_relaxed))
            {
                if (outputFolder != juce::File {})
                    outputFolder.deleteRecursively();
                safe->report("Reamp canceled.");
            }
            else if (result.failed() || rendered.length < 1)
                safe->report(result.failed() ? result.getErrorMessage() : "The reamped region is empty.");
            else
            {
                auto next = safe->project;
                ProjectTrack track;
                track.name = "Reamped guitar";
                track.role = ProjectTrackRole::reamped;
                track.rig = rendered.asset.upToLastOccurrenceOf("/", true, false) + "Rig.ct";
                track.clips.push_back(rendered);
                next.tracks.push_back(std::move(track));
                if (safe->change(std::move(next), warning.isNotEmpty() ? "Reamp added. " + warning : "Reamp added to a new track"))
                    safe->selectTrack(static_cast<int>(safe->project.tracks.size()) - 1, 0);
                else
                    outputFolder.deleteRecursively();
            }
            safe->refresh();
        });
    });
}

void RecordingProjectView::selectTrack(int track, int clip, bool preserveSelection)
{
    selectedTrack = track;
    selectedClip = clip;
    if (!preserveSelection)
    {
        selectedClipIds.clear();
        if (const auto* selected = selectedProjectClip())
            selectedClipIds.add(selected->id);
    }
    refresh();
}

void RecordingProjectView::toggleClipSelection(int track, int clip)
{
    const auto& region = project.tracks[static_cast<std::size_t>(track)].clips[static_cast<std::size_t>(clip)];
    if (!selectedClipIds.contains(region.id))
    {
        selectedClipIds.add(region.id);
        selectTrack(track, clip, true);
        return;
    }
    selectedClipIds.removeString(region.id);
    const auto remaining = selectedClipLocations();
    if (remaining.empty())
        selectTrack(track);
    else
        selectTrack(remaining.back().first, remaining.back().second, true);
}

std::vector<std::pair<int, int>> RecordingProjectView::selectedClipLocations() const
{
    std::vector<std::pair<int, int>> locations;
    for (std::size_t track = 0; track < project.tracks.size(); ++track)
    {
        const auto& lane = project.tracks[track].clips;
        for (std::size_t clip = 0; clip < lane.size(); ++clip)
            if (selectedClipIds.contains(lane[clip].id) && project.isActive(lane[clip]))
                locations.emplace_back(static_cast<int>(track), static_cast<int>(clip));
    }
    return locations;
}

void RecordingProjectView::moveSelectedClips(int anchorTrack, int anchorClip, int destinationTrack, std::int64_t destinationFrame)
{
    const auto locations = selectedClipLocations();
    if (locations.empty())
        return;
    const auto offset = destinationTrack - anchorTrack;
    const auto& anchor = project.tracks[static_cast<std::size_t>(anchorTrack)].clips[static_cast<std::size_t>(anchorClip)];
    const auto limit = std::int64_t(project.sampleRate) * RecordingProject::maximumSeconds;
    auto earliest = limit;
    auto latest = std::int64_t {};
    for (const auto& [track, clip] : locations)
    {
        const auto target = track + offset;
        if (target < 0 || static_cast<std::size_t>(target) >= project.tracks.size())
        {
            report("The selected clips do not fit on those tracks.");
            return;
        }
        const auto& from = project.tracks[static_cast<std::size_t>(track)];
        const auto role = project.tracks[static_cast<std::size_t>(target)].role;
        if (role != from.role && isProjectInputTrack(role))
        {
            report("Move clips to a matching input track or to an audio track.");
            return;
        }
        const auto& region = from.clips[static_cast<std::size_t>(clip)];
        earliest = std::min(earliest, region.start);
        latest = std::max(latest, region.start + region.length);
    }
    const auto delta = std::clamp(destinationFrame - anchor.start, -earliest, limit - latest);
    if (offset == 0 && delta == 0)
        return;
    auto next = project;
    if (offset != 0)
        for (auto location = locations.rbegin(); location != locations.rend(); ++location)
        {
            auto& source = next.tracks[static_cast<std::size_t>(location->first)].clips;
            source.erase(source.begin() + location->second);
        }
    auto anchorIndex = anchorClip;
    for (const auto& [track, clip] : locations)
    {
        auto& target = next.tracks[static_cast<std::size_t>(track + offset)].clips;
        if (offset != 0)
        {
            const auto& region = project.tracks[static_cast<std::size_t>(track)].clips[static_cast<std::size_t>(clip)];
            if (region.id == anchor.id)
                anchorIndex = static_cast<int>(target.size());
            target.push_back(region);
            target.back().start += delta;
        }
        else
            target[static_cast<std::size_t>(clip)].start += delta;
    }
    if (change(std::move(next), locations.size() == 1 ? "Clip moved" : "Clips moved"))
        selectTrack(destinationTrack, anchorIndex, true);
}

void RecordingProjectView::fitTimeSelection()
{
    if (!timeSelection || timeSelection->end <= timeSelection->start)
        return;
    combinedZoomHistory.clear();
    const auto duration = timeSelection->end - timeSelection->start;
    const auto startingAtZero = timeSelection->start == 0;
    const auto width = startingAtZero ? fitTimelineWidth() : std::max(1, viewport.getMaximumVisibleWidth() - 1);
    zoomFramesPerPixel = timelineFramesPerPixel(static_cast<double>(duration) / width);
    resizeTimeline();
    viewport.setViewPosition(startingAtZero ? 0 : timeline->xAt(timeSelection->start), viewport.getViewPositionY());
}

void RecordingProjectView::stepTrack(int direction)
{
    if (project.tracks.empty())
        return;
    const auto last = static_cast<int>(project.tracks.size()) - 1;
    const auto next = selectedTrack < 0 ? (direction > 0 ? 0 : last)
        : std::clamp(selectedTrack + direction, 0, last);
    selectTrack(next);
    scrollToTrack(next);
}

void RecordingProjectView::scrollToTrack(int track)
{
    const auto laneHeight = trackLaneHeight();
    const auto top = rulerHeight + track * laneHeight;
    const auto view = viewport.getViewArea();
    const auto scrollY = std::clamp(view.getY(), std::min(top, top + laneHeight - view.getHeight()), top);
    viewport.setViewPosition(view.getX(), scrollY);
}

int RecordingProjectView::fitTimelineWidth() const
{
    return std::max(80, viewport.getMaximumVisibleWidth() - headerWidth - 1);
}

double RecordingProjectView::timelineFramesPerPixel(double requested) const
{
    const auto frames = static_cast<double>(visibleFrames());
    return std::clamp(requested, frames / (maximumTimelineWidth - headerWidth - 1), frames / fitTimelineWidth());
}

void RecordingProjectView::resizeTimeline()
{
    const auto frames = static_cast<double>(visibleFrames());
    const auto tracksHeight = rulerHeight + trackLaneHeight() * static_cast<int>(project.tracks.size());
    const auto sizeTimeline = [&](double scale)
    {
        timeline->setSize(headerWidth + 1 + juce::roundToInt(frames / scale),
            std::max(viewport.getMaximumVisibleHeight() - 1, tracksHeight));
    };
    const auto initialFit = frames / fitTimelineWidth();
    auto scale = timelineFramesPerPixel(zoomFramesPerPixel.value_or(initialFit));
    sizeTimeline(scale);
    // A track height change can add or remove the vertical scrollbar and change the fit width.
    const auto fitted = frames / fitTimelineWidth();
    if (fitted != initialFit)
    {
        scale = timelineFramesPerPixel(zoomFramesPerPixel.value_or(fitted));
        sizeTimeline(scale);
    }
    const auto zoomed = scale < fitted;
    fit.setEnabled(zoomed);
    zoomOut.setEnabled(zoomed);
    zoomIn.setEnabled(timelineFramesPerPixel(scale * 0.5) < scale);
}

void RecordingProjectView::fitTimeline()
{
    combinedZoomHistory.clear();
    applyTimelineZoom({}, {});
}

void RecordingProjectView::zoomTimeline(double factor, std::optional<int> pointerX)
{
    if (!hasProject())
        return;
    combinedZoomHistory.clear();
    const auto next = nextTimelineZoom(factor);
    if (next != zoomFramesPerPixel)
        applyTimelineZoom(next, pointerX);
}

std::optional<double> RecordingProjectView::nextTimelineZoom(double factor) const
{
    const auto frames = static_cast<double>(visibleFrames());
    const auto fitted = frames / fitTimelineWidth();
    const auto current = timelineFramesPerPixel(zoomFramesPerPixel.value_or(fitted));
    const auto next = timelineFramesPerPixel(current / factor);
    return next >= fitted ? std::nullopt : std::optional { next };
}

void RecordingProjectView::applyTimelineZoom(std::optional<double> scale, std::optional<int> pointerX)
{
    if (!scale)
    {
        zoomFramesPerPixel.reset();
        resizeTimeline();
        viewport.setViewPosition(0, viewport.getViewPositionY());
        return;
    }

    const auto view = timeline->waveformView();
    const auto anchorFrame = pointerX ? timeline->frameAt(*pointerX) : cursor;
    const auto x = pointerX.value_or(timeline->xAt(cursor));
    const auto screenX = x >= view.getX() && x < view.getRight() ? x - view.getX() : view.getWidth() / 2;
    zoomFramesPerPixel = scale;
    resizeTimeline();
    viewport.setViewPosition(timeline->xAt(anchorFrame) - screenX - headerWidth, view.getY());
}

int RecordingProjectView::waveformHeight() const noexcept
{
    return waveformHeightOverride.value_or(project.timeline.waveformScale);
}

int RecordingProjectView::requestedTrackLaneHeight() const noexcept
{
    return laneHeightOverride.value_or(project.timeline.laneHeight);
}

int RecordingProjectView::trackLaneHeightLimit() const noexcept
{
    // Reserve the ruler and horizontal scrollbar so showing either cannot resize the lanes.
    return std::clamp(viewport.getHeight() - rulerHeight - viewport.getScrollBarThickness(),
                      standardTrackHeight, ProjectTimelineSettings::maximumLaneHeight);
}

int RecordingProjectView::trackLaneHeight() const noexcept
{
    // Older projects may request 62 px. Apply the new display minimum without changing the saved setting.
    return std::clamp(requestedTrackLaneHeight(), standardTrackHeight, trackLaneHeightLimit());
}

void RecordingProjectView::zoomTrackLanes(int direction, int pointerY)
{
    combinedZoomHistory.clear();
    const auto previousHeight = trackLaneHeight();
    const auto limit = trackLaneHeightLimit();
    const auto height = stepTrackLaneHeight(previousHeight, standardTrackHeight, limit, direction);
    const auto previousScrollY = viewport.getViewPositionY();
    setWaveformDisplay(height == previousHeight ? requestedTrackLaneHeight() : height,
                       stepWaveformHeight(waveformHeight(), direction));
    anchorTrackZoom(pointerY, previousHeight, previousScrollY);
}

void RecordingProjectView::zoomBoth(int direction, juce::Point<int> pointer)
{
    const CombinedZoomStep previous { zoomFramesPerPixel, laneHeightOverride };
    auto next = previous;
    const auto previousHeight = trackLaneHeight();
    if (direction < 0 && !combinedZoomHistory.empty())
    {
        next = combinedZoomHistory.back();
        combinedZoomHistory.pop_back();
    }
    else
    {
        next.timeScale = nextTimelineZoom(direction > 0 ? 2.0 : 0.5);
        const auto height = stepTrackLaneHeight(previousHeight, standardTrackHeight,
                                                trackLaneHeightLimit(), direction);
        if (height != previousHeight)
            next.laneOverride = height;
        if (direction > 0 && next != previous)
            combinedZoomHistory.push_back(previous);
    }
    if (next == previous)
        return;

    const auto previousScrollY = viewport.getViewPositionY();
    // Combined zoom is a navigation gesture, so each wheel step leaves the project file alone.
    laneHeightOverride = next.laneOverride;
    applyTimelineZoom(next.timeScale, pointer.x);
    timeline->resized();
    anchorTrackZoom(pointer.y, previousHeight, previousScrollY);
    timeline->repaint();
}

void RecordingProjectView::anchorTrackZoom(int pointerY, int previousHeight, int previousScrollY)
{
    const auto height = trackLaneHeight();
    if (height == previousHeight)
        return;
    const auto lanePosition = static_cast<double>(pointerY - rulerHeight) / previousHeight;
    viewport.setViewPosition(viewport.getViewPositionX(), previousScrollY + juce::roundToInt(lanePosition * (height - previousHeight)));
    if (height == trackLaneHeightLimit())
        scrollToTrack(std::min(static_cast<int>(lanePosition), static_cast<int>(project.tracks.size()) - 1));
}

void RecordingProjectView::setWaveformDisplay(int height, int scale)
{
    if (!hasProject() || (scale != 1 && scale != 2 && scale != 4)
        || (height == requestedTrackLaneHeight() && scale == waveformHeight()))
        return;
    combinedZoomHistory.clear();
    if (canEdit())
    {
        waveformHeightOverride.reset();
        laneHeightOverride.reset();
        if (project.timeline.waveformScale != scale || project.timeline.laneHeight != height)
        {
            auto next = project;
            next.timeline.waveformScale = scale;
            next.timeline.laneHeight = height;
            if (change(std::move(next), "Track display updated"))
                return;
        }
    }
    else
    {
        laneHeightOverride = height;
        waveformHeightOverride = scale;
    }
    resized();
    timeline->resized();
    timeline->repaint();
}

const ProjectClip* RecordingProjectView::selectedProjectClip() const
{
    if (selectedTrack < 0 || static_cast<std::size_t>(selectedTrack) >= project.tracks.size())
        return nullptr;
    const auto& clips = project.tracks[static_cast<std::size_t>(selectedTrack)].clips;
    return selectedClip >= 0 && static_cast<std::size_t>(selectedClip) < clips.size()
        ? &clips[static_cast<std::size_t>(selectedClip)] : nullptr;
}

void RecordingProjectView::splitSelectedClip()
{
    if (selectedProjectClip() == nullptr)
        return;
    auto next = project;
    if (next.split(selectedTrack, selectedClip, cursor))
        change(std::move(next), "Clip split at playhead");
    else
        report("Move the playhead inside the clip and outside its fades to split it.");
}

std::vector<RecordingProjectView::ClipCopy> RecordingProjectView::captureClipSelection() const
{
    std::vector<ClipCopy> copies;
    for (const auto& [lane, index] : selectedClipLocations())
    {
        const auto& source = project.tracks[static_cast<std::size_t>(lane)];
        copies.push_back({ source.clips[static_cast<std::size_t>(index)], source.role, lane - selectedTrack });
    }
    return copies;
}

void RecordingProjectView::copySelectedClips()
{
    if (auto selection = captureClipSelection(); !selection.empty())
    {
        clipClipboard = std::move(selection);
        report(clipClipboard.size() == 1 ? "Clip copied" : "Clips copied");
    }
}

void RecordingProjectView::duplicateSelectedClips()
{
    const auto copies = captureClipSelection();
    std::int64_t end = 0;
    for (const auto& copy : copies)
        end = std::max(end, copy.clip.start + copy.clip.length);
    insertClipCopies(copies, end);
}

void RecordingProjectView::insertClipCopies(const std::vector<ClipCopy>& copies, std::int64_t start)
{
    if (copies.empty() || selectedTrack < 0)
        return;
    const auto first = std::min_element(copies.begin(), copies.end(),
        [](const auto& a, const auto& b) { return a.clip.start < b.clip.start; })->clip.start;
    auto next = project;
    juce::StringArray selection;
    int focus = -1;
    for (const auto& copy : copies)
    {
        const auto destination = selectedTrack + copy.laneOffset;
        if (destination < 0 || static_cast<std::size_t>(destination) >= next.tracks.size())
        {
            report("The selected clips do not fit on those tracks.");
            return;
        }
        auto& track = next.tracks[static_cast<std::size_t>(destination)];
        if (isProjectInputTrack(track.role) && track.role != copy.role)
        {
            report("Paste onto matching input tracks or audio tracks.");
            return;
        }
        auto clip = copy.clip;
        clip.id = juce::Uuid().toString();
        // Copies remain independent of later loop-pass selections.
        clip.pass = 0;
        clip.start = start + (clip.start - first);
        selection.add(clip.id);
        if (destination == selectedTrack)
            focus = static_cast<int>(track.clips.size());
        track.clips.push_back(std::move(clip));
    }
    if (change(std::move(next), copies.size() == 1 ? "Clip inserted" : "Clips inserted"))
    {
        selectedClipIds = std::move(selection);
        selectTrack(selectedTrack, focus, true);
    }
}

void RecordingProjectView::removeSelectedClips()
{
    const auto locations = selectedClipLocations();
    if (locations.empty())
        return;
    auto next = project;
    juce::StringArray affectedTakes;
    for (auto location = locations.rbegin(); location != locations.rend(); ++location)
    {
        auto& clips = next.tracks[static_cast<std::size_t>(location->first)].clips;
        const auto clip = clips.begin() + location->second;
        if (clip->pass > 0)
            affectedTakes.addIfNotAlreadyThere(clip->take);
        clips.erase(clip);
    }
    for (const auto& take : affectedTakes)
        next.repairLoopPassSelection(take);
    if (change(std::move(next), locations.size() == 1 ? "Clip removed" : "Clips removed"))
        selectTrack(selectedTrack);
}

void RecordingProjectView::cropSelectedClips()
{
    if (!timeSelection || timeSelection->start >= timeSelection->end)
        return;
    auto next = project;
    auto changed = false;
    for (const auto& [track, index] : selectedClipLocations())
    {
        auto& clip = next.tracks[static_cast<std::size_t>(track)].clips[static_cast<std::size_t>(index)];
        const auto first = std::max(clip.start, timeSelection->start);
        const auto last = std::min(clip.start + clip.length, timeSelection->end);
        if (first >= last || (first == clip.start && last == clip.start + clip.length))
            continue;
        const auto prefix = first - clip.start;
        const auto suffix = clip.start + clip.length - last;
        clip.offset += prefix;
        clip.start = first;
        clip.length = last - first;
        clip.fadeIn = std::clamp(clip.fadeIn - prefix, std::int64_t {}, clip.length);
        clip.fadeOut = std::clamp(clip.fadeOut - suffix, std::int64_t {}, clip.length);
        changed = true;
    }
    if (changed)
        change(std::move(next), "Clips cropped to time selection");
    else
        report("Select a time range that trims part of a selected clip.");
}

void RecordingProjectView::stepMarker(int direction)
{
    std::optional<std::int64_t> nearest;
    for (const auto& marker : project.markers)
    {
        const auto position = marker.position;
        if (direction < 0 ? position < cursor && (!nearest || position > *nearest)
                          : position > cursor && (!nearest || position < *nearest))
            nearest = position;
    }
    if (nearest)
        seek(*nearest);
}

/// Arm disjoint inputs and bound concurrent rig processing to two instances.
void RecordingProjectView::toggleArm(int index)
{
    if (!canEdit() || index < 0 || static_cast<std::size_t>(index) >= project.tracks.size()
        || !isProjectInputTrack(project.tracks[static_cast<std::size_t>(index)].role))
        return;
    if (std::erase(armedTracks, index) == 0)
    {
        const auto& requested = project.tracks[static_cast<std::size_t>(index)];
        if (isProjectRigTrack(requested.role) && std::ranges::count_if(armedTracks, [&](int armed)
        {
            const auto& existing = project.tracks[static_cast<std::size_t>(armed)];
            return isProjectRigTrack(existing.role) && !requested.inputRange().overlaps(existing.inputRange());
        }) >= 2)
        {
            report("Two rig tracks are already armed. Disarm one or use a raw input track.");
            return;
        }
        disarmOverlaps(index);
        armedTracks.push_back(index);
    }
    selectTrack(index);
}

void RecordingProjectView::disarmOverlaps(int index)
{
    const auto& armedTrack = project.tracks[static_cast<std::size_t>(index)];
    std::erase_if(armedTracks, [&](int track)
    {
        const auto& other = project.tracks[static_cast<std::size_t>(track)];
        return index != track && armedTrack.inputRange().overlaps(other.inputRange());
    });
}

bool RecordingProjectView::isTrackArmed(int track) const noexcept
{
    return std::find(armedTracks.begin(), armedTracks.end(), track) != armedTracks.end();
}

int RecordingProjectView::primaryArmedTrack() const noexcept
{
    if (armedTracks.empty())
        return -1;
    const auto rig = std::find_if(armedTracks.begin(), armedTracks.end(), [&](int track)
    {
        return isProjectRigTrack(project.tracks[static_cast<std::size_t>(track)].role);
    });
    return rig == armedTracks.end() ? armedTracks.front() : *rig;
}

int RecordingProjectView::secondArmedRig() const noexcept
{
    const auto primary = primaryArmedTrack();
    const auto second = std::ranges::find_if(armedTracks, [&](int lane)
    {
        return lane != primary && isProjectRigTrack(project.tracks[static_cast<std::size_t>(lane)].role);
    });
    return second == armedTracks.end() ? -1 : *second;
}

bool RecordingProjectView::inputAvailable(int index) const
{
    if (index < 0 || static_cast<std::size_t>(index) >= project.tracks.size())
        return false;
    const auto& track = project.tracks[static_cast<std::size_t>(index)];
    return isProjectInputTrack(track.role) && track.inputRange().available(recorder.inputChannels());
}

void RecordingProjectView::toggleInputMonitor(int index)
{
    if (!canEditMixer() || !inputAvailable(index))
        return;
    if (!mixBefore)
        mixBefore = project;
    auto& track = project.tracks[static_cast<std::size_t>(index)];
    track.monitorInput = !track.monitorsInput();
    mixerSaveDue = juce::Time::getMillisecondCounterHiRes() + 400.0;
    refresh();
}

void RecordingProjectView::updateInputMonitor()
{
    std::array<int, maximumRecorderInputs> monitoring;
    std::size_t count = 0;
    if (isShowing() || pending)
        for (const auto track : armedTracks)
            if (inputAvailable(track))
                monitoring[count++] = track;
    const auto route = project.inputMonitorMix(std::span<const int> { monitoring.data(), count });
    if (!pending)
        updateSecondMonitor(route.secondRigInput);
    if (route != publishedInputMonitor)
    {
        playback.setInputMonitor(route);
        publishedInputMonitor = route;
    }
}

void RecordingProjectView::updateSecondMonitor(int input)
{
    const auto lane = input >= 0 ? secondArmedRig() : -1;
    const auto file = lane >= 0 ? project.resolveAsset(project.tracks[static_cast<std::size_t>(lane)].rig) : juce::File {};
    const auto modified = file != juce::File {} ? file.getLastModificationTime() : juce::Time {};
    const auto rate = file != juce::File {} ? juce::roundToInt(processor.displaySampleRate()) : 0;
    if (file == monitorSecondFile && modified == monitorSecondModified && rate == monitorSecondRate)
        return;
    monitorSecondFile = file;
    monitorSecondModified = modified;
    monitorSecondRate = rate;
    const auto revision = ++monitorSecondRevision;
    playback.setSecondaryRig({});
    monitorSecondRig.reset();
    monitorSecondState.reset();
    if (file == juce::File {} || rate != project.sampleRate)
        return;
    jobs.addJob([safe = juce::Component::SafePointer(this), file, rate, revision]
    {
        if (!safe)
            return;
        auto setup = loadSecondaryRig(safe->processor, file, rate);
        juce::MessageManager::callAsync([safe, revision, setup = std::move(setup)]() mutable
        {
            if (!safe || revision != safe->monitorSecondRevision)
                return;
            if (setup.result.failed())
            {
                if (safe->canEdit())
                    safe->report(setup.result.getErrorMessage());
                return;
            }
            safe->monitorSecondRig = std::move(setup.rig);
            safe->monitorSecondState = std::move(setup.state);
            safe->playback.setSecondaryRig(safe->monitorSecondRig);
        });
    });
}

void RecordingProjectView::seek(std::int64_t frame)
{
    const auto previousExtent = visibleFrames();
    cursor = std::clamp(frame, std::int64_t {}, std::int64_t(project.sampleRate) * RecordingProject::maximumSeconds);
    if (zoomFramesPerPixel && previousExtent != visibleFrames())
        resizeTimeline();
    timeline->repaint();
}

void RecordingProjectView::cue(Start action, const juce::String& auditionClip)
{
    if (!canEdit())
        return;
    if (juce::roundToInt(processor.displaySampleRate()) != project.sampleRate)
    {
        report("Set the audio device to the project rate of " + juce::String(project.sampleRate) + " Hz.");
        return;
    }
    juce::File secondRigFile;
    if (action == Start::record || action == Start::punch || action == Start::loopRecord)
    {
        if (armedTracks.empty() || !recorder.ready())
        {
            report("Arm a recordable track and enable an audio input.");
            return;
        }
        for (const auto index : armedTracks)
            if (!inputAvailable(index))
            {
                const auto& track = project.tracks[static_cast<std::size_t>(index)];
                report(inputName(track.inputRange()) + " unavailable for " + track.name + ".");
                return;
            }
        const auto& track = project.tracks[static_cast<std::size_t>(primaryArmedTrack())];
        const auto second = secondArmedRig();
        auto newLanes = isProjectRigTrack(track.role) && track.capturesDry(project.captureRigDI) && track.linkedTrack.isEmpty() ? 1 : 0;
        if (second >= 0)
        {
            const auto& lane = project.tracks[static_cast<std::size_t>(second)];
            secondRigFile = project.resolveAsset(lane.rig);
            if (secondRigFile == juce::File {})
            {
                report("Save a Studio rig to " + lane.name + " before recording two rigs.");
                return;
            }
            if (lane.capturesDry(project.captureRigDI) && lane.linkedTrack.isEmpty())
                ++newLanes;
        }
        if (isProjectRigTrack(track.role) && processor.rigAssetsPreparing())
        {
            report("Wait for the Studio rig's audio assets to finish loading.");
            return;
        }
        if (project.tracks.size() + static_cast<std::size_t>(newLanes) > static_cast<std::size_t>(project.trackLimit))
        {
            report("Leave room for the linked DI track or raise the project track limit.");
            return;
        }
        if (cursor >= std::int64_t(project.sampleRate) * RecordingProject::maximumSeconds)
        {
            report("Move the playhead inside the one-hour arrangement limit.");
            return;
        }
    }
    else if (project.end() == 0)
    {
        report("Record or import audio before playing.");
        return;
    }
    else if (cursor >= project.end())
        seek(0);

    auto snapshot = project;
    const auto auditioning = auditionClip.isNotEmpty();
    if (auditioning)
    {
        snapshot.groups.fill({});
        for (auto& track : snapshot.tracks)
        {
            std::erase_if(track.clips, [&](const auto& clip) { return clip.id != auditionClip; });
            track.solo = false;
            if (!track.clips.empty())
            {
                track.mute = false;
                auto& clip = track.clips.front();
                clip.mute = false;
                clip.pass = 0;
                seek(clip.start);
            }
        }
        if (snapshot.end() == 0)
            return;
        snapshot.loopEnabled = false;
    }
    const auto looping = action == Start::loopRecord || (action == Start::play && snapshot.loopEnabled);
    const auto pad = action == Start::loopRecord ? project.loop.end : 0;
    const auto revision = ++cueRevision;
    const auto startFrame = action == Start::punch ? project.punchPreRollStart() : cursor;
    starting = action;
    cueLoading = true;
    stopRigAudition();
    preparedSecondRig.reset();
    preparedSecondState.reset();
    processor.standalonePlayback()->pause();
    processor.standalonePractice()->backingTrack().pause();
    report("Buffering project audio...");
    refresh();
    SecondaryRigSetup cached;
    if (secondRigFile != juce::File {} && secondRigFile == monitorSecondFile
        && secondRigFile.getLastModificationTime() == monitorSecondModified && project.sampleRate == monitorSecondRate)
    {
        cached.rig = monitorSecondRig;
        cached.state = monitorSecondState;
    }
    jobs.addJob([safe = juce::Component::SafePointer(this), snapshot = std::move(snapshot), revision, startFrame, looping, pad,
                 auditioning, secondRigFile, setup = std::move(cached)]() mutable
    {
        auto result = juce::Result::ok();
        auto reader = openProjectTracks(snapshot, result, pad);
        if (reader && secondRigFile != juce::File {} && safe)
        {
            if (!setup.rig || !setup.rig->assetsUnchanged())
                setup = loadSecondaryRig(safe->processor, secondRigFile, snapshot.sampleRate);
            result = setup.result;
        }
        const auto region = looping ? std::optional { snapshot.loop } : std::nullopt;
        const auto auditionMix = auditioning ? std::optional { snapshot.mixSettings() } : std::nullopt;
        juce::MessageManager::callAsync([safe, result, reader = std::move(reader), revision, startFrame, region, auditionMix,
                                         setup = std::move(setup)]() mutable
        {
            if (!safe || safe->cueRevision != revision)
                return;
            safe->cueLoading = false;
            if (!reader || result.failed())
            {
                safe->starting = Start::none;
                safe->report(result.getErrorMessage());
                safe->refresh();
                return;
            }
            safe->preparedSecondRig = std::move(setup.rig);
            safe->preparedSecondState = std::move(setup.state);
            safe->playback.cueTracks(std::move(reader), auditionMix.value_or(safe->project.mixSettings()), startFrame, region);
        });
    });
}

void RecordingProjectView::beginTake(Start action)
{
    const auto folder = project.folder.getChildFile("takes");
    if (folder.isSymbolicLink() || folder.createDirectory().failed())
    {
        playback.stop();
        report("Cannot write to the project takes folder.");
        return;
    }

    const auto primary = primaryArmedTrack();
    if (primary < 0)
    {
        playback.stop();
        report("Arm a recordable track to start a take.");
        return;
    }
    const auto& track = project.tracks[static_cast<std::size_t>(primary)];
    if (isProjectRigTrack(track.role) && processor.rigAssetsPreparing())
    {
        playback.stop();
        report("The Studio rig changed while Recorder was preparing the take.");
        return;
    }
    const auto previous = recorder.latestTake();
    const auto range = project.loop.end - project.loop.start;
    ProjectRecording placement;
    placement.projectId = project.id;
    placement.primaryTrack = track.id;
    placement.start = action == Start::punch ? project.loop.start : cursor;
    placement.loopFrames = action == Start::loopRecord ? range : 0;
    placement.sampleRate = project.sampleRate;
    placement.offset = project.recordingOffset;
    // Both WAVs are aligned before publication. Older journals still carry their original source offsets.
    placement.dual = isProjectRigTrack(track.role);
    placement.saveDry = track.capturesDry(project.captureRigDI);
    const auto second = secondArmedRig();
    if (second >= 0 && !preparedSecondRig)
    {
        playback.stop();
        report("Could not prepare the second input rig.");
        return;
    }

    auto used = std::size_t {};
    juce::StringArray sources;
    for (const auto& lane : project.tracks)
    {
        used += lane.clips.size();
        for (const auto& clip : lane.clips)
            sources.addIfNotAlreadyThere(clip.asset);
    }
    const auto secondDry = second >= 0 && project.tracks[static_cast<std::size_t>(second)].capturesDry(project.captureRigDI);
    const auto rigDIStems = static_cast<int>(placement.dual && placement.saveDry) + static_cast<int>(secondDry);
    const auto stems = static_cast<std::int64_t>(armedTracks.size()) + rigDIStems;
    if (sources.size() + stems > RecordingProject::maximumSources)
    {
        playback.stop();
        report("This take would exceed the project's audio source limit.");
        return;
    }
    const auto passes = std::min<std::int64_t>(RecordingProject::maximumLoopPasses,
        (RecordingProject::maximumClips - static_cast<std::int64_t>(used)) / stems);
    if (passes < 1)
    {
        playback.stop();
        report("The project has reached its clip limit.");
        return;
    }
    Recorder::StartOptions options;
    options.alignProcessed = true;
    options.saveProcessed = placement.dual;
    options.saveDry = placement.saveDry;
    options.bitsPerSample = project.captureBits;
    options.projectInput = track.inputRange();
    options.projectOverdub = true;
    for (const auto index : armedTracks)
    {
        if (index == primary)
            continue;
        const auto& additional = project.tracks[static_cast<std::size_t>(index)];
        if (index == second)
        {
            placement.secondRigStem = static_cast<int>(options.additionalInputs.size());
            options.secondRigStem = placement.secondRigStem;
            if (secondDry != placement.saveDry)
                placement.saveSecondDry = options.saveSecondDry = secondDry;
            options.secondRig = std::move(preparedSecondRig);
            options.secondRigState = std::move(preparedSecondState);
        }
        placement.additionalTracks.push_back(additional.id);
        options.additionalInputs.push_back(additional.inputRange());
    }
    options.projectJournal = placement.serialize();
    pending = PendingTake { previous ? previous->folder : juce::File {}, placement, primary, action == Start::punch };
    recordingPreview.bins.clear();
    recordingPreview.frames = 0;
    if (action == Start::punch)
    {
        options.projectFrameLimit = static_cast<int>(range);
        options.projectPreRollFrames = static_cast<int>(placement.start - project.punchPreRollStart());
    }
    else if (action == Start::loopRecord)
        options.projectFrameLimit = static_cast<int>(std::min<std::int64_t>(range * passes, std::int64_t(project.sampleRate) * 1800));
    options.countInBeats = options.projectPreRollFrames > 0 ? 0 : project.countInBars * project.meter.beats;
    options.countInMeter = project.meter;
    options.tempo = project.tempo;
    if (placement.dual)
        processor.getStateInformation(options.rigState);

    if (recorder.start(folder, std::move(options)))
    {
        seek(playback.position());
        report("Opening take files...");
    }
    else
    {
        pending.reset();
        playback.stop();
        report("Could not start the project take.");
    }
}

void RecordingProjectView::finishTake()
{
    playback.stop();
    const auto submitted = *pending;
    pending.reset();
    const auto take = recorder.latestTake();
    if (!take || take->folder == submitted.previous || take->folder.getParentDirectory() != project.folder.getChildFile("takes"))
    {
        report(recorder.notice());
        scanRecoveries();
        return;
    }

    auto next = project;
    if (const auto result = placeProjectRecording(next, submitted.placement, *take); result.failed())
    {
        report(result.getErrorMessage());
        scanRecoveries();
        return;
    }
    auto message = recorder.notice();
    if (submitted.placement.loopFrames > 0)
    {
        const auto passCount = next.passesFor(submitted.placement.id).size();
        message += " | " + juce::String(static_cast<int>(passCount)) + (passCount == 1 ? " pass" : " passes");
    }
    if (change(std::move(next), message))
        take->projectJournalFile().deleteFile();
    else
        scanRecoveries();
}

void RecordingProjectView::commitTakeBeforeQuit()
{
    if (pending && !Recorder::busy(recorder.state()))
        finishTake();
    suspendPreview();
}

/// Stop audition, revealing the start when rewinding, or control the active recording.
void RecordingProjectView::stopTransport(bool rewind)
{
    const auto wasAuditioning = processor.standaloneDIPlayback()->isPlaying()
        || (reampComparison && processor.toneComparison().playing(reampComparison.get()).has_value());
    stopRigAudition();
    if (pending)
    {
        if (rewind && !Recorder::finalizingTake(recorder.state()))
        {
            recorder.stop();
            report("Saving take...");
        }
        else if (recorder.state() == Recorder::State::recording || recorder.state() == Recorder::State::paused)
        {
            recorder.togglePause();
            report(recorder.state() == Recorder::State::paused ? "Recording paused" : "Recording overdub");
        }
    }
    else
    {
        suspendPreview();
        if (wasAuditioning)
            report("Reamp audition stopped");
        if (rewind)
        {
            seek(0);
            timeline->revealPlayhead();
        }
    }
    refresh();
}

void RecordingProjectView::suspendPreview()
{
    flushMixerEdits();
    ++auditionRevision;
    if (reampComparison)
        processor.toneComparison().stop(reampComparison.get());
    if (!pending)
    {
        const auto playing = playback.mode() == ProjectPlayback::Mode::audition;
        if (starting == Start::none && playing)
            seek(playback.position());
        playback.stop();
        ++cueRevision;
        cueLoading = false;
        preparedSecondRig.reset();
        preparedSecondState.reset();
        if (starting != Start::none || playing)
            report("Transport stopped");
        starting = Start::none;
        refresh();
    }
}

bool RecordingProjectView::handleShortcut(const juce::KeyPress& key)
{
    const auto command = juce::ModifierKeys::commandModifier;
    const auto matches = [&key](int code, int modifiers) { return key == juce::KeyPress(code, modifiers, 0); };
    if (key == juce::KeyPress::upKey || key == juce::KeyPress::downKey)
    {
        stepTrack(key == juce::KeyPress::upKey ? -1 : 1);
        return true;
    }
    if (key == '+' || key == '=' || key == juce::KeyPress::numberPadAdd
        || matches('+', juce::ModifierKeys::shiftModifier) || matches('=', juce::ModifierKeys::shiftModifier))
    {
        zoomTimeline(2.0);
        return true;
    }
    if (key == '-' || key == juce::KeyPress::numberPadSubtract || key == '0')
    {
        if (key == '0')
            fitTimeline();
        else
            zoomTimeline(0.5);
        return true;
    }
    if (!canEdit())
        return false;
    if (matches('z', command) || matches('z', command | juce::ModifierKeys::shiftModifier) || matches('y', command))
    {
        undo(!matches('z', command));
        return true;
    }
    if (matches('s', command))
    {
        saveProjectSettings();
        return true;
    }
    if (matches('e', command))
    {
        splitSelectedClip();
        return true;
    }
    if (matches('c', command))
    {
        copySelectedClips();
        return true;
    }
    if (matches('v', command))
    {
        insertClipCopies(clipClipboard, cursor);
        return true;
    }
    if (matches('d', command))
    {
        duplicateSelectedClips();
        return true;
    }
    if (key == juce::KeyPress::deleteKey || key == juce::KeyPress::backspaceKey)
    {
        removeSelectedClips();
        return true;
    }
    if (key == juce::KeyPress::homeKey)
    {
        seek(0);
        return true;
    }
    if (matches(juce::KeyPress::leftKey, juce::ModifierKeys::altModifier)
        || matches(juce::KeyPress::rightKey, juce::ModifierKeys::altModifier))
    {
        stepMarker(matches(juce::KeyPress::leftKey, juce::ModifierKeys::altModifier) ? -1 : 1);
        return true;
    }
    return false;
}

bool RecordingProjectView::canEdit() const
{
    return hasProject() && !working && !pending && starting == Start::none
        && playback.mode() == ProjectPlayback::Mode::stopped && !Recorder::busy(recorder.state());
}

bool RecordingProjectView::canEditMixer() const
{
    return project.folder != juce::File {} && !working;
}

void RecordingProjectView::editMixer(int index, ProjectTrackMix settings)
{
    if (!canEditMixer())
        return;
    ProjectTrack* track = index >= 0 && static_cast<std::size_t>(index) < project.tracks.size()
        ? &project.tracks[static_cast<std::size_t>(index)] : nullptr;
    if (index >= 0 && !track)
        return;

    const auto old = track ? ProjectTrackMix { track->gainDb, track->pan, track->mute, track->solo }
                           : ProjectTrackMix { project.masterGainDb, 0.0f, project.masterMute, false };
    if (old == settings)
        return;
    if (!mixBefore)
        mixBefore = project;
    if (track)
    {
        track->gainDb = settings.gainDb;
        track->pan = settings.pan;
        track->mute = settings.mute;
        track->solo = settings.solo;
    }
    else
    {
        project.masterGainDb = settings.gainDb;
        project.masterMute = settings.mute;
    }
    playback.setMixerSettings(project.mixSettings());
    updateInputMonitor();
    mixerSaveDue = juce::Time::getMillisecondCounterHiRes() + 400.0;
}

void RecordingProjectView::toggleMasterProtection()
{
    if (!canEditMixer())
        return;
    if (!mixBefore)
        mixBefore = project;
    project.masterProtection.enabled = !project.masterProtection.enabled;
    playback.setMixerSettings(project.mixSettings());
    mixerSaveDue = juce::Time::getMillisecondCounterHiRes() + 400.0;
    refresh();
}

bool RecordingProjectView::flushMixerEdits()
{
    mixerSaveDue = 0;
    if (!mixBefore)
        return true;
    if (const auto result = project.save(); result.failed())
    {
        report(result.getErrorMessage());
        return false;
    }
    rememberEdit(std::move(*mixBefore));
    mixBefore.reset();
    return true;
}

void RecordingProjectView::saveProjectSettings()
{
    if (mixBefore)
    {
        if (flushMixerEdits())
            report("Project saved");
        return;
    }
    const auto result = project.save();
    report(result.wasOk() ? "Project saved" : result.getErrorMessage());
}

void RecordingProjectView::rememberEdit(RecordingProject previous)
{
    if (history.size() == 24)
        history.erase(history.begin());
    history.push_back(std::move(previous));
    redoHistory.clear();
}

bool RecordingProjectView::change(RecordingProject next, const juce::String& message)
{
    if (!flushMixerEdits())
        return false;
    if (next.loopEnabled && (next.loop.end > next.end() || next.loop.end - next.loop.start < next.sampleRate / 20))
        next.loopEnabled = false;
    if (const auto result = next.save(); result.failed())
    {
        report(result.getErrorMessage());
        return false;
    }
    rememberEdit(std::move(project));
    project = std::move(next);
    if (message.isNotEmpty())
        report(message);
    reloadThumbnails();
    timeline->rebuild();
    resized();
    refresh();
    return true;
}

void RecordingProjectView::undo(bool redo)
{
    auto& from = redo ? redoHistory : history;
    auto& to = redo ? history : redoHistory;
    if (!canEdit() || !flushMixerEdits() || from.empty())
        return;
    auto next = from.back();
    for (auto& savedTrack : next.tracks)
        if (const auto current = std::find_if(project.tracks.begin(), project.tracks.end(), [&](const auto& track)
            { return track.id == savedTrack.id; }); current != project.tracks.end())
            savedTrack.takeCount = std::max(savedTrack.takeCount, current->takeCount);
    if (const auto result = next.save(); result.failed())
    {
        report(result.getErrorMessage());
        return;
    }
    to.push_back(std::move(project));
    project = std::move(next);
    from.pop_back();
    combinedZoomHistory.clear();
    selectedTrack = selectedClip = -1;
    armedTracks.clear();
    selectedClipIds.clear();
    reloadThumbnails();
    timeline->rebuild();
    resized();
    refresh();
    report(redo ? "Edit restored" : "Edit undone");
}

void RecordingProjectView::reloadThumbnails()
{
    decltype(thumbnails) next;
    for (const auto& track : project.tracks)
        for (const auto& clip : track.clips)
        {
            if (next.contains(clip.asset))
                continue;
            if (auto existing = thumbnails.find(clip.asset); existing != thumbnails.end())
                next.insert(thumbnails.extract(existing));
            else if (const auto file = project.resolveAsset(clip.asset); file != juce::File {})
            {
                auto thumbnail = std::make_unique<juce::AudioThumbnail>(512, formats, thumbnailCache);
                thumbnail->setSource(new juce::FileInputSource(file));
                next.emplace(clip.asset, std::move(thumbnail));
            }
        }
    thumbnails = std::move(next);
}

RecordingProjectView::Transport RecordingProjectView::transport() const
{
    const auto editable = canEdit();
    const auto playing = playback.mode() == ProjectPlayback::Mode::audition || processor.standaloneDIPlayback()->isPlaying()
        || (reampComparison && processor.toneComparison().playing(reampComparison.get()).has_value());
    const auto state = recorder.state();
    const auto paused = pending.has_value() && state == Recorder::State::paused;
    const auto capturing = pending.has_value() && state == Recorder::State::recording;
    const auto finalizing = pending.has_value() && Recorder::finalizingTake(state);
    auto message = finalizing ? juce::String("Saving take...") : notice;
    if (!hasProject() && message.isEmpty() && !recorder.ready())
        message = "Select an audio input to record";
    if (exportJob)
    {
        const auto percent = static_cast<int>(100.0f * exportJob->progress.load(std::memory_order_relaxed));
        const auto canceled = exportJob->canceled.load(std::memory_order_relaxed);
        if (exportJob->reamp)
            message = canceled ? "Canceling reamp..." : "Reamping DI " + juce::String(std::min(99, percent)) + "%";
        else
            message = canceled ? "Canceling project export..." : "Exporting project " + juce::String(std::min(99, percent)) + "%";
    }
    return { message,
             recorder.ready() && (hasProject() ? editable && !armedTracks.empty() : canChangeProject()),
             editable && project.end() > 0, playing || capturing || paused,
             !finalizing && (starting != Start::none || pending.has_value() || playing || cursor > 0),
             playing, capturing, paused };
}

juce::String RecordingProjectView::clockText() const
{
    const auto seconds = static_cast<double>(cursor) / project.sampleRate;
    if (project.timeline.musicalClock)
    {
        const auto beat = static_cast<std::int64_t>(seconds / project.meter.beatSeconds(project.tempo) + 1.0e-9);
        return juce::String(beat / project.meter.beats + 1) + "." + juce::String(beat % project.meter.beats + 1);
    }
    const auto millis = cursor * 1000 / project.sampleRate;
    return juce::String(millis / 3600000).paddedLeft('0', 2) + ":" + juce::String(millis / 60000 % 60).paddedLeft('0', 2)
        + ":" + juce::String(millis / 1000 % 60).paddedLeft('0', 2) + "." + juce::String(millis % 1000).paddedLeft('0', 3);
}

void RecordingProjectView::recordAtPlayhead()
{
    if (!hasProject())
    {
        if (!recorder.ready() || !canChangeProject())
            return;
        const auto rate = juce::roundToInt(processor.displaySampleRate());
        if (rate != 44100 && rate != 48000 && rate != 88200 && rate != 96000)
        {
            report("Choose a 44.1, 48, 88.2, or 96 kHz audio device to start a session.");
            return;
        }
        if (!createNewProject())
            return;
    }
    cue(Start::record);
}
void RecordingProjectView::playFromPlayhead() { cue(Start::play); }

bool RecordingProjectView::canMovePlayhead() const
{
    return hasProject() && canChangeProject() && playback.mode() != ProjectPlayback::Mode::overdub;
}

void RecordingProjectView::jumpToBoundary(bool toEnd)
{
    if (!canMovePlayhead())
        return;
    stopTransport(false);
    seek(toEnd ? project.end() : 0);
    timeline->revealPlayhead();
}

void RecordingProjectView::pauseTransport() { stopTransport(false); }
void RecordingProjectView::stopAndRewind() { stopTransport(true); }

void RecordingProjectView::toggleLoopPlayback()
{
    if (!canEdit() || project.loop.end > project.end() || project.loop.end - project.loop.start < project.sampleRate / 20)
        return;
    auto next = project;
    next.loopEnabled = !next.loopEnabled;
    const auto message = next.loopEnabled ? "Loop playback enabled" : "Loop playback disabled";
    change(std::move(next), message);
}

void RecordingProjectView::toggleSelectedTrackArm()
{
    if (canEdit() && (inputAvailable(selectedTrack) || isTrackArmed(selectedTrack)))
        toggleArm(selectedTrack);
}

void RecordingProjectView::tapProjectTempo(double timeMs)
{
    if (!canEdit())
    {
        lastTempoTap.reset();
        return;
    }
    if (const auto tempo = tempoFromTap(timeMs, lastTempoTap))
    {
        auto next = project;
        next.tempo = *tempo;
        change(std::move(next), "Project tempo " + juce::String(*tempo, 1) + " BPM");
    }
}

void RecordingProjectView::toggleMixer()
{
    if (!mixer)
    {
        mixer = std::make_unique<Mixer>(*this);
        addAndMakeVisible(*mixer);
    }
    else if (mixer->isVisible())
    {
        flushMixerEdits();
        mixer->setVisible(false);
    }
    else
        mixer->setVisible(true);
    resized();
    refresh();
}

bool RecordingProjectView::isMixerOpen() const noexcept
{
    return mixer && mixer->isVisible();
}

void RecordingProjectView::refresh()
{
    updateInputMonitor();
    const auto editable = canEdit();
    const auto loaded = hasProject();
    const auto hasSelection = selectedTrack >= 0 && selectedTrack < static_cast<int>(project.tracks.size());
    for (auto* component : std::array<juce::Component*, 8> {
             &add, &clips, &timelineMenu, &fit, &zoomIn, &zoomOut, &exportButton, &title })
        component->setVisible(loaded);
    for (auto* component : std::array<juce::Component*, 3> { &emptyTitle, &newProject, &open })
        component->setVisible(!loaded);
    newProject.setEnabled(canChangeProject());
    open.setEnabled(canChangeProject());
    title.setText(project.name + "  |  " + juce::String(project.sampleRate) + " Hz  |  " + juce::String(project.tempo, 1)
        + " BPM  |  " + juce::String(project.meter.beats) + "/" + juce::String(project.meter.beatUnit), juce::dontSendNotification);
    title.setTooltip(title.getText());
    add.setEnabled(editable && project.tracks.size() < static_cast<std::size_t>(project.trackLimit));
    import.setEnabled(editable || canAddBacking());
    clips.setEnabled(editable && hasSelection && selectedClip >= 0);
    exportButton.setButtonText(exportJob ? exportJob->reamp ? "Cancel reamp" : "Cancel export" : "Export...");
    exportButton.setTooltip(exportJob ? "Cancel the render and discard partial output"
                                      : "Choose the format and range for a project export");
    exportButton.setEnabled(exportJob ? !exportJob->canceled.load(std::memory_order_relaxed) : editable);
    ProjectPlayback::Meters levels;
    if (playback.mode() == ProjectPlayback::Mode::audition || (pending && recorder.state() == Recorder::State::recording))
        levels = playback.readMeters();
    timeline->synchronize(levels);
    if (mixer && mixer->isVisible())
        mixer->sync(levels);
}

void RecordingProjectView::tick()
{
    if (mixerSaveDue > 0 && juce::Time::getMillisecondCounterHiRes() >= mixerSaveDue)
        flushMixerEdits();
    const auto mode = playback.mode();
    if (starting != Start::none && !cueLoading)
    {
        if (playback.failed() || juce::roundToInt(processor.displaySampleRate()) != project.sampleRate)
        {
            starting = Start::none;
            playback.stop();
            report("Could not buffer project audio. Check the audio device and project files.");
        }
        else if (playback.ready())
        {
            const auto action = starting;
            const auto overdub = action != Start::play;
            starting = Start::none;
            if (playback.start(overdub ? ProjectPlayback::Mode::overdub : ProjectPlayback::Mode::audition))
            {
                if (overdub)
                    beginTake(action);
                else
                    report("Playing project");
            }
        }
    }
    if (pending)
    {
        if (!Recorder::busy(recorder.state()))
            finishTake();
        else if (recorder.state() == Recorder::State::countingIn)
            report("Count-in: " + juce::String(recorder.countInBeatsRemaining()) + " beats remaining");
        else if (recorder.state() == Recorder::State::preRolling)
        {
            seek(playback.position());
            timeline->followPlayhead();
            report("Punch-in pre-roll");
        }
        else if (recorder.state() == Recorder::State::recording)
        {
            if (isShowing())
                recorder.copyWaveformTo(recordingPreview);
            seek(playback.position());
            timeline->followPlayhead();
            if (const auto loopFrames = pending->placement.loopFrames; loopFrames > 0)
            {
                const auto recorded = std::llround(recorder.elapsedSeconds() * project.sampleRate);
                report("Recording loop pass " + juce::String(1 + recorded / loopFrames));
            }
            else if (notice == "Opening take files..." || notice == "Punch-in pre-roll" || notice.startsWith("Count-in:"))
                report(pending->punch ? "Recording punch" : "Recording overdub");
            if (cursor >= std::int64_t(project.sampleRate) * RecordingProject::maximumSeconds)
                recorder.stop();
        }
    }
    else if (mode == ProjectPlayback::Mode::audition)
    {
        seek(playback.position());
        timeline->followPlayhead();
        report(playback.isBuffering() ? "Buffering playback..." : "Playing project");
    }
    else if (starting == Start::none && (notice == "Playing project" || notice == "Buffering playback..."))
    {
        seek(playback.position());
        report(playback.failed() || cursor < project.end() ? "Could not continue reading project audio." : "End of project");
    }
    if (isShowing() || pending)
        refresh();
    else
        updateInputMonitor();
}

void RecordingProjectView::report(juce::String message)
{
    notice = std::move(message);
}

std::int64_t RecordingProjectView::visibleFrames() const noexcept
{
    const auto rate = std::int64_t(project.sampleRate);
    return std::max(10 * rate, std::min(rate * RecordingProject::maximumSeconds, std::max(project.end(), cursor) + 2 * rate));
}
} // namespace cyfrin::ui
