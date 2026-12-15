#include "ui/components/RecordingProjectView.h"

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

namespace cyfrin::ui
{
namespace
{
constexpr int rulerHeight = 30, laneHeight = 62, headerWidth = 194, compactHeight = 30;
constexpr auto openFlags = juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles;
constexpr auto saveFlags = juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles;
constexpr auto audioPatterns = "*.wav;*.mp3;*.aif;*.aiff;*.flac;*.ogg";
constexpr std::array<const char*, 8> roleNames { "Guitar | DI + rig", "Dry guitar | Input 1", "Mono | Input 1",
    "Mono | Input 2", "Backing track", "Audio track", "Reamped", "Bass | DI + rig" };

/// Use the take folder and original file name to keep source files in their Recorder recovery layout.
juce::String stemPath(const juce::File& file)
{
    return "takes/" + file.getParentDirectory().getFileName() + "/" + file.getFileName();
}
} // namespace

/// Draws cached source waveforms against integer project frames, and hosts one set of native controls per track.
class RecordingProjectView::Timeline final : public juce::Component
{
public:
    explicit Timeline(RecordingProjectView& view) : owner(view) {}

    void rebuild()
    {
        const auto count = owner.project.tracks.size();
        while (rows.size() > count)
            rows.pop_back();
        while (rows.size() < count)
        {
            const auto index = static_cast<int>(rows.size());
            auto row = std::make_unique<Row>();
            for (auto* button : { &row->arm, &row->monitor, &row->mute, &row->solo, &row->settings })
                addAndMakeVisible(*button);
            row->arm.setTooltip("Arm this track for recording");
            row->monitor.setClickingTogglesState(true);
            row->monitor.setTooltip("Software monitor this input when armed");
            row->monitor.setTitle("Software monitoring for track " + juce::String(index + 1));
            row->monitor.onClick = [this, index] { owner.toggleInputMonitor(index); };
            row->mute.setTooltip("Mute track");
            row->solo.setTooltip("Solo track");
            row->settings.setTooltip("Track settings and rig");
            row->arm.setTitle("Arm track " + juce::String(index + 1));
            row->mute.setTitle("Mute track " + juce::String(index + 1));
            row->solo.setTitle("Solo track " + juce::String(index + 1));
            row->settings.setTitle("Settings for track " + juce::String(index + 1));
            row->arm.onClick = [this, index] { owner.toggleArm(index); };
            row->settings.onClick = [this, index] { owner.showTrackSettings(index); };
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

    void synchronize()
    {
        const auto enabled = owner.canEdit();
        for (std::size_t i = 0; i < rows.size(); ++i)
        {
            const auto& track = owner.project.tracks[i];
            auto& row = *rows[i];
            const auto inputTrack = isProjectInputTrack(track.role);
            row.arm.setEnabled(enabled && inputTrack);
            row.monitor.setVisible(inputTrack);
            row.monitor.setEnabled(owner.canEditMixer() && owner.inputAvailable(static_cast<int>(i)));
            row.monitor.setToggleState(track.monitorsInput(), juce::dontSendNotification);
            row.mute.setEnabled(owner.canEditMixer());
            row.solo.setEnabled(owner.canEditMixer());
            row.settings.setEnabled(enabled);
            row.arm.setToggleState(owner.armed == static_cast<int>(i) || owner.secondArmed == static_cast<int>(i), juce::dontSendNotification);
            row.mute.setToggleState(track.mute, juce::dontSendNotification);
            row.solo.setToggleState(track.solo, juce::dontSendNotification);
        }
        repaint();
    }

    void resized() override
    {
        for (std::size_t i = 0; i < rows.size(); ++i)
        {
            auto& row = *rows[i];
            auto buttons = juce::Rectangle<int>(8, rulerHeight + static_cast<int>(i) * laneHeight + 33, headerWidth - 16, 23);
            row.arm.setBounds(buttons.removeFromLeft(36).reduced(1, 0));
            if (isProjectInputTrack(owner.project.tracks[i].role))
                row.monitor.setBounds(buttons.removeFromLeft(42).reduced(1, 0));
            for (auto* button : { &row.mute, &row.solo, &row.settings })
                button->setBounds(buttons.removeFromLeft(32).reduced(1, 0));
        }
    }

    void paint(juce::Graphics& graphics) override
    {
        graphics.fillAll(recessed);
        graphics.setColour(raised);
        graphics.fillRect(0, 0, getWidth(), rulerHeight);
        graphics.setColour(secondary);
        graphics.setFont(font(12));
        graphics.drawText("Tracks", 9, 0, headerWidth - 18, rulerHeight, juce::Justification::centredLeft);
        paintRuler(graphics);
        if (owner.project.loopEnabled || (owner.pending && owner.pending->placement.loopFrames > 0))
        {
            graphics.setColour(accent.withAlpha(0.12f));
            graphics.fillRect(xAt(owner.project.loop.start), 0,
                xAt(owner.project.loop.end) - xAt(owner.project.loop.start), getHeight());
        }
        for (std::size_t i = 0; i < owner.project.tracks.size(); ++i)
        {
            const auto y = rulerHeight + static_cast<int>(i) * laneHeight;
            const auto& track = owner.project.tracks[i];
            const auto selected = owner.selectedTrack == static_cast<int>(i);
            graphics.setColour(selected ? raised.brighter(0.12f) : raised);
            graphics.fillRect(0, y, headerWidth, laneHeight - 1);
            graphics.setColour(foreground);
            graphics.setFont(font(12, true));
            graphics.drawFittedText(juce::String(static_cast<int>(i + 1)) + "  " + track.name,
                { 9, y + 2, headerWidth - 18, 17 }, juce::Justification::centredLeft, 1);
            graphics.setColour(secondary);
            graphics.setFont(font(11));
            graphics.drawFittedText(roleNames[static_cast<std::size_t>(track.role)],
                { 9, y + 18, headerWidth - 18, 14 }, juce::Justification::centredLeft, 1);
            graphics.setColour(raised);
            graphics.drawHorizontalLine(y + laneHeight - 1, static_cast<float>(headerWidth), static_cast<float>(getWidth()));
            for (std::size_t clipIndex = 0; clipIndex < track.clips.size(); ++clipIndex)
            {
                const auto& clip = track.clips[clipIndex];
                if (owner.project.isActive(clip))
                    paintClip(graphics, clip, y, selected && owner.selectedClip == static_cast<int>(clipIndex), track.mute || clip.mute);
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
        const auto capturing = owner.pending && owner.cursor >= owner.pending->placement.start;
        if (capturing)
        {
            const auto& take = *owner.pending;
            const auto left = xAt(take.placement.start);
            const auto y = rulerHeight + take.track * laneHeight;
            const auto width = std::max(2, xAt(owner.cursor) - left);
            graphics.setColour(juce::Colours::tomato.withAlpha(0.35f));
            graphics.fillRect(left, y + 3, width, laneHeight - 6);
        }
        graphics.setColour(capturing ? juce::Colours::tomato : accent);
        graphics.drawVerticalLine(xAt(owner.cursor), 0.0f, static_cast<float>(getHeight()));
    }

    void mouseDown(const juce::MouseEvent& event) override
    {
        if (!owner.canEdit())
            return;
        owner.grabKeyboardFocus();
        dragTrack = dragClip = -1;
        const auto frame = frameAt(event.x);
        if (event.y >= rulerHeight)
        {
            const auto lane = (event.y - rulerHeight) / laneHeight;
            if (lane < static_cast<int>(owner.project.tracks.size()))
            {
                const auto& clips = owner.project.tracks[static_cast<std::size_t>(lane)].clips;
                int selected = -1;
                if (event.x >= headerWidth)
                    for (int i = static_cast<int>(clips.size()) - 1; i >= 0; --i)
                    {
                        const auto& clip = clips[static_cast<std::size_t>(i)];
                        if (owner.project.isActive(clip) && event.x >= xAt(clip.start)
                            && event.x < std::max(xAt(clip.start) + 2, xAt(clip.start + clip.length)))
                        {
                            selected = i;
                            dragTrack = lane;
                            dragClip = i;
                            dragOffset = frame - clip.start;
                            break;
                        }
                    }
                owner.selectTrack(lane, selected);
            }
        }
        if (event.x >= headerWidth)
            owner.seek(event.mods.isShiftDown() ? frame : owner.project.snapFrame(frame, snapTolerance()));
        if (event.mods.isPopupMenu() && dragClip >= 0)
            owner.showClipMenu();
    }

    void mouseUp(const juce::MouseEvent& event) override
    {
        if (!owner.canEdit() || dragClip < 0 || event.mods.isPopupMenu() || !event.mouseWasDraggedSinceMouseDown())
            return;
        auto next = owner.project;
        auto& clip = next.tracks[static_cast<std::size_t>(dragTrack)].clips[static_cast<std::size_t>(dragClip)];
        const auto limit = std::int64_t(next.sampleRate) * RecordingProject::maximumSeconds - clip.length;
        const auto target = std::clamp<std::int64_t>(frameAt(event.x) - dragOffset, 0, limit);
        const auto snapped = event.mods.isShiftDown() ? target : next.snapFrame(target, snapTolerance(), clip.id);
        if (const auto start = std::clamp<std::int64_t>(snapped, 0, limit); clip.start != start)
        {
            clip.start = start;
            owner.change(std::move(next), "Clip moved");
        }
    }

private:
    /// Track buttons are destroyed with their row before the arrangement component goes away.
    struct Row
    {
        juce::TextButton arm { "Arm" }, monitor { "Mon" }, mute { "M" }, solo { "S" }, settings { "..." };
    };

    /// Draw visible grid lines at an interval that remains legible at the current horizontal zoom.
    void paintRuler(juce::Graphics& graphics)
    {
        using Grid = ProjectTimelineSettings::Grid;
        const auto grid = owner.project.timeline.grid;
        const auto step = owner.project.gridStepFrames();
        const auto frames = owner.visibleFrames();
        const auto width = std::max(1, getWidth() - headerWidth - 1);
        const auto minimumFrames = (grid == Grid::seconds ? 64.0 : 40.0) * static_cast<double>(frames) / width;
        const auto divisionsPerBeat = grid == Grid::sixteenth ? 4 : grid == Grid::eighth ? 2 : 1;
        auto stride = std::max<std::int64_t>(1, static_cast<std::int64_t>(std::ceil(minimumFrames / step)));
        if (grid != Grid::seconds && stride > 1)
            stride = ((stride + divisionsPerBeat - 1) / divisionsPerBeat) * divisionsPerBeat;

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
                label = transportTime(static_cast<double>(frame) / owner.project.sampleRate);
            else if (grid == Grid::bar)
                label = juce::String(tick + 1);
            else if (tick % divisionsPerBeat == 0)
            {
                const auto beat = tick / divisionsPerBeat;
                label = juce::String(beat / 4 + 1) + "." + juce::String(beat % 4 + 1);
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
    void paintClip(juce::Graphics& graphics, const ProjectClip& clip, int y, bool selected, bool muted)
    {
        const auto x = xAt(clip.start);
        auto area = juce::Rectangle<int>(x, y + 3, std::max(2, xAt(clip.start + clip.length) - x), laneHeight - 6);
        graphics.setColour(selected ? accent.withAlpha(0.32f) : raised.brighter(0.14f));
        graphics.fillRoundedRectangle(area.toFloat(), 3.0f);
        if (selected)
        {
            graphics.setColour(accent);
            graphics.drawRoundedRectangle(area.toFloat().reduced(0.5f), 3.0f, 1.0f);
        }
        if (area.getWidth() < 5)
            return;
        area.reduce(3, 2);
        const auto text = area.removeFromTop(15);
        graphics.setColour(muted ? secondary : foreground);
        graphics.setFont(font(11));
        const auto* label = clip.take.isNotEmpty() ? "Take" : "Audio";
        graphics.drawFittedText(clip.asset.startsWith("takes/") ? clip.asset.fromLastOccurrenceOf("/", false, false).dropLastCharacters(4) : label,
                                text, juce::Justification::centredLeft, 1);
        if (const auto waveform = owner.thumbnails.find(clip.asset); waveform != owner.thumbnails.end())
        {
            graphics.setColour(muted ? secondary.withAlpha(0.5f) : accent.withAlpha(0.85f));
            const auto rate = static_cast<double>(owner.project.sampleRate);
            waveform->second->drawChannels(graphics, area, clip.offset / rate, (clip.offset + clip.length) / rate, 1.0f);
        }
    }

    RecordingProjectView& owner;
    std::vector<std::unique_ptr<Row>> rows;
    int dragTrack = -1, dragClip = -1;
    std::int64_t dragOffset = 0;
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
    void sync()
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

        ProjectPlayback::Meters levels;
        if (owner.playback.mode() == ProjectPlayback::Mode::audition
            || (owner.pending && owner.recorder.state() == Recorder::State::recording))
            levels = owner.playback.readMeters();
        const auto editable = owner.canEditMixer();
        const auto canArm = owner.canEdit();
        for (std::size_t i = 0; i < count; ++i)
        {
            const auto index = static_cast<int>(i);
            const auto& track = owner.project.tracks[i];
            const auto inputTrack = isProjectInputTrack(track.role);
            strips[i]->sync(track.name, mixer.tracks[i], levels.tracks[i], editable,
                canArm && inputTrack, owner.armed == index || owner.secondArmed == index,
                inputTrack, owner.inputAvailable(index), track.monitorsInput());
        }
        master.sync("Master", { mixer.masterGainDb, 0.0f, mixer.masterMute, false },
                    levels.master, editable, false, false, false, false, false);
        master.syncProtection(mixer.masterProtection, editable);
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced(6);
        master.setBounds(area.removeFromRight(stripWidth));
        area.removeFromRight(6);
        viewport.setBounds(area);
        channelBank.setSize(std::max(area.getWidth(), static_cast<int>(strips.size()) * stripWidth), viewport.getMaximumVisibleHeight());
        for (std::size_t i = 0; i < strips.size(); ++i)
            strips[i]->setBounds(static_cast<int>(i) * stripWidth, 0, stripWidth - 4, channelBank.getHeight());
    }

    void paint(juce::Graphics& graphics) override
    {
        graphics.fillAll(recessed);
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
            monitor.setTooltip("Software monitor this input when armed");
            protect.setTitle("Project master limiter");
            protect.onClick = [this] { owner.toggleMasterProtection(); };
            for (auto* component : std::array<juce::Component*, 8> { &title, &gain, &pan, &arm, &monitor, &mute, &solo, &meter })
                addAndMakeVisible(*component);
            if (index < 0)
                addAndMakeVisible(protect);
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
            protect.setToggleState(protection.enabled, juce::dontSendNotification);
            protect.setTooltip("Limit arrangement peaks at " + juce::String(protection.ceilingDb, 1) + " dBFS");
        }

        void paint(juce::Graphics& graphics) override
        {
            graphics.setColour(raised);
            graphics.fillRoundedRectangle(getLocalBounds().toFloat(), 4.0f);
        }

        void resized() override
        {
            auto area = getLocalBounds().reduced(6, 3);
            auto header = area.removeFromTop(22);
            if (index < 0)
                protect.setBounds(header.removeFromRight(46).reduced(0, 1));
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
        MeterDisplay meter;
    };

    RecordingProjectView& owner;
    juce::Component channelBank;
    juce::Viewport viewport;
    Strip master;
    std::vector<std::unique_ptr<Strip>> strips;
};

RecordingProjectView::RecordingProjectView(Processor& owner, std::function<juce::File()> locateSessions)
    : processor(owner), recorder(*owner.standaloneRecorder()), playback(*owner.standaloneProjectPlayback()),
      sessionsDirectory(std::move(locateSessions)), timeline(std::make_unique<Timeline>(*this))
{
    setOpaque(true);
    setWantsKeyboardFocus(true);
    setTitle("Multitrack project");
    formats.registerBasicFormats();
    viewport.setViewedComponent(timeline.get(), false);
    viewport.setScrollBarsShown(true, true);
    for (auto* component : std::array<juce::Component*, 9>{ &add, &import, &clips, &timelineMenu, &fit,
        &zoom, &exportButton, &title, &viewport })
        addAndMakeVisible(*component);
    add.onClick = [this] { showTrackMenu(); };
    import.onClick = [this] { importWithChooser(); };
    clips.onClick = [this] { showClipMenu(); };
    timelineMenu.setTooltip("Timeline markers, loops, grid, and snapping. Hold Shift to bypass snapping.");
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
    fit.onClick = [this] { setTimelineZoom(1); };
    zoom.setTooltip("Zoom the project timeline (+ or -)");
    zoom.onClick = [this] { setTimelineZoom(zoomLevel == 8 ? 1 : zoomLevel * 2); };
    title.setFont(font(15, true));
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
    if (mixBefore)
        project.save();
    playback.setInputMonitor({});
    playback.stop();
    if (pending)
        recorder.stop();
}

void RecordingProjectView::paint(juce::Graphics& graphics) { graphics.fillAll(raised); }

void RecordingProjectView::resized()
{
    auto area = getLocalBounds();
    auto toolbar = hasProject() ? area.removeFromTop(compactHeight + 4) : juce::Rectangle<int> {};
    const auto place = [](auto& row, juce::Component& component, int width)
    {
        component.setBounds(row.removeFromLeft(width).reduced(0, 2));
        row.removeFromLeft(5);
    };
    place(toolbar, add, 76);
    place(toolbar, import, 90);
    place(toolbar, clips, 54);
    place(toolbar, timelineMenu, 68);
    place(toolbar, fit, 32);
    place(toolbar, zoom, 30);
    place(toolbar, exportButton, 100);
    title.setBounds(toolbar);
    area.removeFromTop(3);
    if (mixer && mixer->isVisible())
        mixer->setBounds(area.removeFromBottom(std::clamp(area.getHeight() / 2, 134, 212)));
    viewport.setBounds(area);
    auto setup = area.withTrimmedTop(rulerHeight).withSizeKeepingCentre(std::min(300, area.getWidth()), 80);
    emptyTitle.setBounds(setup.removeFromTop(32));
    auto actions = setup.removeFromTop(34);
    newProject.setBounds(actions.removeFromLeft(actions.getWidth() / 2).reduced(4, 2));
    open.setBounds(actions.reduced(4, 2));
    const auto base = std::max(headerWidth + 80, viewport.getMaximumVisibleWidth() - 1);
    timeline->setSize(headerWidth + (base - headerWidth) * zoomLevel,
        std::max(viewport.getMaximumVisibleHeight() - 1, rulerHeight + laneHeight * static_cast<int>(project.tracks.size())));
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

void RecordingProjectView::showProjectMenu(juce::Component& anchor)
{
    juce::PopupMenu menu;
    const auto available = canEdit();
    const auto canSwitch = canChangeProject();
    menu.addItem(1, "New project", canSwitch);
    menu.addItem(16, "New project in folder...", canSwitch);
    menu.addItem(2, "Open project...", canSwitch);
    if (hasProject())
    {
        menu.addSeparator();
        menu.addItem(3, "Save project", available);
        menu.addItem(4, "Project settings...", available);
        menu.addItem(5, "Show project folder");
        menu.addItem(14, "Close project", canSwitch);
        menu.addSeparator();
        menu.addItem(6, "Undo edit", available && (mixBefore.has_value() || !history.empty()));
        menu.addItem(7, "Redo edit", available && !redoHistory.empty());
        menu.addItem(8, "Import current Practice backing...", canAddBacking() && !processor.standalonePractice()->isChangingTrack()
            && processor.standalonePractice()->importStatus().file != juce::File {});
        menu.addItem(9, "Export 16-bit WAV...", available && project.end() > 0);
        menu.addItem(10, "Export 32-bit float WAV...", available && project.end() > 0);
        menu.addItem(11, "Export 24-bit FLAC...", available && project.end() > 0);
        menu.addItem(12, "Export audible stems...", available && project.end() > 0);
        menu.addItem(15, "Export portable project...", available);
        menu.addItem(13, "Open previous saved revision", available && project.folder.getChildFile("backups/project.previous.json").existsAsFile());
        juce::PopupMenu recoveryMenu;
        for (std::size_t i = 0; i < recoveries.size(); ++i)
            recoveryMenu.addItem(100 + static_cast<int>(i), recoveries[i].folder.getFileName());
        menu.addSubMenu("Recover interrupted take", recoveryMenu, available && !recoveries.empty());
    }
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&anchor),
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
            case 8: safe->addBacking(safe->processor.standalonePractice()->importStatus().file); break;
            case 9: safe->exportMix(16); break;
            case 10: safe->exportMix(32); break;
            case 11: safe->exportMix(24, true); break;
            case 12: safe->exportStems(); break;
            case 13: safe->openProject(safe->project.folder.getChildFile("backups/project.previous.json")); break;
            case 14: safe->closeProject(); break;
            case 15: safe->choosePortableProjectExport(); break;
            case 16: safe->chooseProjectFolder(); break;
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
    suspendPreview();
    project = std::move(next);
    cursor = 0;
    lastTempoTap.reset();
    copiedClip.reset();
    selectedTrack = selectedClip = armed = secondArmed = -1;
    history.clear();
    redoHistory.clear();
    recoveries.clear();
    reloadThumbnails();
    timeline->rebuild();
    resized();
    refresh();
    report(message);
    if (onProjectOpened)
        onProjectOpened();
}

void RecordingProjectView::closeProject()
{
    if (!canChangeProject() || !flushMixerEdits())
        return;
    suspendPreview();
    project = {};
    cursor = 0;
    lastTempoTap.reset();
    copiedClip.reset();
    selectedTrack = selectedClip = armed = secondArmed = -1;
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
    for (int i : { 0, 7, 1, 2, 3, 4, 5 })
        menu.addItem(i + 1, roleNames[static_cast<std::size_t>(i)]);
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(add),
        [safe = juce::Component::SafePointer(this)](int result)
    {
        if (!safe || !safe->canEdit() || result == 0)
            return;
        auto next = safe->project;
        ProjectTrack track;
        track.role = static_cast<ProjectTrackRole>(result - 1);
        track.name = juce::String(roleNames[static_cast<std::size_t>(result - 1)]).upToFirstOccurrenceOf(" | ", false, false);
        next.tracks.push_back(std::move(track));
        safe->change(std::move(next), "Track added");
        safe->selectTrack(static_cast<int>(safe->project.tracks.size()) - 1);
    });
}

void RecordingProjectView::showTrackSettings(int index)
{
    if (!canEdit())
        return;
    const auto& track = project.tracks.at(static_cast<std::size_t>(index));
    auto* dialog = new juce::AlertWindow("Track settings", "Pan and gain are applied to playback and mixdown.", juce::MessageBoxIconType::NoIcon, this);
    dialog->addTextEditor("name", track.name, "Track name");
    dialog->addTextEditor("gain", juce::String(track.gainDb, 1), "Gain (dB, -60 to +12)");
    dialog->addTextEditor("pan", juce::String(track.pan, 2), "Pan (-1 left to +1 right)");
    dialog->addButton("Save", 1, juce::KeyPress(juce::KeyPress::returnKey));
    if (track.rig.isNotEmpty())
        dialog->addButton("Load saved rig", 2);
    dialog->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
    dialog->enterModalState(true, juce::ModalCallbackFunction::create(
        [safe = juce::Component::SafePointer(this), dialog, index](int result)
    {
        if (!safe || !safe->canEdit())
            return;
        if (result == 2)
        {
            safe->loadTrackRig(index);
            return;
        }
        if (result != 1)
            return;
        auto next = safe->project;
        auto& edit = next.tracks.at(static_cast<std::size_t>(index));
        edit.name = dialog->getTextEditorContents("name").trim();
        edit.gainDb = dialog->getTextEditorContents("gain").getFloatValue();
        edit.pan = dialog->getTextEditorContents("pan").getFloatValue();
        safe->change(std::move(next), "Track settings saved");
    }), true);
}

void RecordingProjectView::showProjectSettings()
{
    auto* dialog = new juce::AlertWindow("Project settings", "Positive offset places new recordings later. Use a measured device offset.", juce::MessageBoxIconType::NoIcon, this);
    dialog->addTextEditor("name", project.name, "Project name");
    dialog->addTextEditor("gain", juce::String(project.masterGainDb, 1), "Master gain (dB, -60 to +12)");
    dialog->addTextEditor("ceiling", juce::String(project.masterProtection.ceilingDb, 1), "Limiter ceiling (dBFS, -24 to -0.1)");
    dialog->addTextEditor("offset", juce::String(project.recordingOffset), "Recording offset (sample frames)");
    dialog->addTextEditor("tracks", juce::String(project.trackLimit), "Track limit (1 to 32)");
    dialog->addTextEditor("tempo", juce::String(project.tempo, 1), "Project tempo (BPM)");
    dialog->addComboBox("countIn", { "Off", "One bar", "Two bars" }, "Count-in (4/4)");
    dialog->getComboBoxComponent("countIn")->setSelectedId(project.countInBars + 1);
    dialog->addComboBox("punchPreRoll", { "Off", "One bar", "Two bars", "Three bars", "Four bars" }, "Punch pre-roll (4/4)");
    dialog->getComboBoxComponent("punchPreRoll")->setSelectedId(project.punchPreRollBars + 1);
    dialog->addButton("Save", 1, juce::KeyPress(juce::KeyPress::returnKey));
    dialog->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
    dialog->enterModalState(true, juce::ModalCallbackFunction::create(
        [safe = juce::Component::SafePointer(this), dialog](int result)
    {
        if (!safe || result != 1 || !safe->canEdit())
            return;
        auto next = safe->project;
        next.name = dialog->getTextEditorContents("name").trim();
        next.masterGainDb = dialog->getTextEditorContents("gain").getFloatValue();
        next.masterProtection.ceilingDb = dialog->getTextEditorContents("ceiling").getFloatValue();
        next.recordingOffset = dialog->getTextEditorContents("offset").getIntValue();
        next.trackLimit = dialog->getTextEditorContents("tracks").getIntValue();
        next.tempo = dialog->getTextEditorContents("tempo").getDoubleValue();
        next.countInBars = std::max(0, dialog->getComboBoxComponent("countIn")->getSelectedId() - 1);
        next.punchPreRollBars = std::max(0, dialog->getComboBoxComponent("punchPreRoll")->getSelectedId() - 1);
        safe->change(std::move(next), "Project settings saved");
    }), true);
}

void RecordingProjectView::loadTrackRig(int index)
{
    if (!canEdit())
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
    jobs.addJob([safe = juce::Component::SafePointer(this), file]
    {
        juce::MemoryBlock rig;
        const auto result = readRigSnapshot(file, rig);
        juce::MessageManager::callAsync([safe, rig = std::move(rig), result]
        {
            if (!safe)
                return;
            safe->working = false;
            if (result.failed())
                safe->report(result.getErrorMessage());
            else if (safe->processor.importState(rig.getData(), static_cast<int>(rig.getSize())))
                safe->report("Track rig loaded into Studio");
            else
                safe->report("The saved track rig is incompatible.");
            safe->refresh();
        });
    });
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
    if (!canEdit() || project.end() == 0)
        return;
    const auto safe = juce::Component::SafePointer(this);
    const auto choices = [safe](std::optional<ProjectLoop> range)
    {
        juce::PopupMenu menu;
        menu.addItem("Stereo WAV 24-bit...", [safe, range] { if (safe) safe->exportMix(24, false, range); });
        menu.addItem("Stereo WAV 16-bit...", [safe, range] { if (safe) safe->exportMix(16, false, range); });
        menu.addItem("Stereo WAV 32-bit float...", [safe, range] { if (safe) safe->exportMix(32, false, range); });
        menu.addItem("Stereo FLAC 24-bit...", [safe, range] { if (safe) safe->exportMix(24, true, range); });
        menu.addItem("Aligned WAV stems...", [safe, range] { if (safe) safe->exportStems(range); });
        return menu;
    };
    juce::PopupMenu menu;
    menu.addSubMenu("Full arrangement", choices(std::nullopt));
    menu.addSubMenu("Between loop points", choices(project.loop),
                    project.loop.start < project.loop.end && project.loop.end <= project.end());
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&exportButton).withDeletionCheck(*this));
}

void RecordingProjectView::choosePortableProjectExport()
{
    if (!canEdit())
        return;

    auto* dialog = new juce::AlertWindow("Export portable project",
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
        const auto external = dialog->getComboBoxComponent("assets")->getSelectedId() == 2;
        const auto parent = safe->project.folder.getParentDirectory();
        const auto title = juce::File::createLegalFileName(safe->project.name);
        safe->choose("Name the portable project folder", parent.getNonexistentChildFile(title + " Portable", {}, false),
                     {}, saveFlags, [safe, external](const auto& folder)
        {
            if (safe)
            {
                safe->startExport([folder, external](const auto& snapshot, const auto& control)
                {
                    return exportPortableProject(snapshot, folder, external, control);
                }, "Portable project saved to " + folder.getFullPathName());
            }
        });
    }), true);
}

void RecordingProjectView::exportMix(int bits, bool flac, std::optional<ProjectLoop> range)
{
    const juce::String extension = flac ? ".flac" : ".wav";
    const auto name = range ? "Region" : "Mix";
    choose("Export the stereo project mix", project.folder.getChildFile(name + extension), "*" + extension, saveFlags,
        [safe = juce::Component::SafePointer(this), bits, extension, range](const auto& file)
    {
        if (safe)
        {
            const auto output = file.withFileExtension(extension);
            safe->startExport([output, bits, range](const auto& snapshot, const auto& control)
            {
                return exportProjectMix(snapshot, output, bits, control, range);
            }, "Exported " + output.getFileName());
        }
    });
}

void RecordingProjectView::startExport(ExportAction action, juce::String success)
{
    if (!canEdit() || !flushMixerEdits())
        return;
    working = true;
    exportJob = std::make_shared<ExportJob>();
    refresh();
    jobs.addJob([safe = juce::Component::SafePointer(this), job = exportJob, snapshot = project,
                 action = std::move(action), success = std::move(success)]
    {
        const ExportControl control {
            [job] { return job->canceled.load(std::memory_order_relaxed); },
            [job](float progress) { job->progress.store(progress, std::memory_order_relaxed); }
        };
        const auto result = action(snapshot, control);
        juce::MessageManager::callAsync([safe, result, success]
        {
            if (safe)
            {
                safe->exportJob.reset();
                safe->working = false;
                safe->report(result.wasOk() ? success : result.getErrorMessage());
                safe->refresh();
            }
        });
    });
}

void RecordingProjectView::showTimelineMenu()
{
    juce::PopupMenu menu;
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
        && (armed >= 0 || secondArmed >= 0));
    menu.addItem(7, "Record repeated loop passes", project.loop.end - project.loop.start >= project.sampleRate / 20
        && (armed >= 0 || secondArmed >= 0));
    juce::PopupMenu grid;
    const std::array<const char*, 5> gridNames { "Seconds", "Bars (4/4)", "Quarter notes", "Eighth notes", "Sixteenth notes" };
    for (std::size_t i = 0; i < gridNames.size(); ++i)
        grid.addItem(10 + static_cast<int>(i), gridNames[i], true, static_cast<std::size_t>(project.timeline.grid) == i);
    juce::PopupMenu snap;
    snap.addItem(20, "Grid", true, project.timeline.snapGrid);
    snap.addItem(21, "Markers", true, project.timeline.snapMarkers);
    snap.addItem(22, "Clip edges", true, project.timeline.snapClips);
    menu.addSeparator();
    menu.addSubMenu("Ruler and grid", grid);
    menu.addSubMenu("Snap to", snap);
    if (!project.markers.empty())
        menu.addSeparator();
    for (std::size_t i = 0; i < project.markers.size(); ++i)
        menu.addItem(100 + static_cast<int>(i), project.markers[i].name);
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(timelineMenu),
        [safe = juce::Component::SafePointer(this)](int result)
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
        auto next = safe->project;
        juce::String message;
        if (result >= 10 && result <= 14)
        {
            next.timeline.grid = static_cast<ProjectTimelineSettings::Grid>(result - 10);
            safe->change(std::move(next), "Timeline grid updated");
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

void RecordingProjectView::exportStems(std::optional<ProjectLoop> range)
{
    choose("Choose a folder for aligned WAV stems", project.folder, {}, juce::FileBrowserComponent::openMode
        | juce::FileBrowserComponent::canSelectDirectories, [safe = juce::Component::SafePointer(this), range](const auto& folder)
    {
        if (safe)
        {
            safe->startExport([folder, range](const auto& snapshot, const auto& control)
            {
                return exportProjectStems(snapshot, folder, control, range);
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

void RecordingProjectView::showClipMenu()
{
    const auto* selected = selectedProjectClip();
    if (!canEdit() || selected == nullptr)
        return;
    const auto& original = *selected;
    const auto inside = cursor > original.start && cursor < original.start + original.length;
    juce::PopupMenu menu;
    menu.addItem(1, "Split at playhead", inside);
    menu.addItem(2, "Trim start to playhead", inside);
    menu.addItem(3, "Trim end to playhead", inside);
    menu.addItem(4, "Duplicate after clip");
    menu.addItem(5, "Remove clip");
    menu.addItem(6, "Clip gain and fades...");
    menu.addItem(7, "Reamp DI with current Studio rig", original.asset.endsWith("/Dry DI.wav") && project.resolveAsset(original.asset).existsAsFile());
    menu.addItem(8, "Relink missing audio source...", !project.resolveAsset(original.asset).existsAsFile());
    menu.addItem(9, original.mute ? "Unmute clip" : "Mute clip");
    const auto recording = original.take;
    if (original.pass > 0)
    {
        juce::PopupMenu passes;
        for (const auto pass : project.passesFor(recording))
            passes.addItem(100 + pass, "Pass " + juce::String(pass), true, pass == original.pass);
        menu.addSubMenu("Loop takes", passes);
    }
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(clips),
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
                safe->change(std::move(next), "Selected loop pass " + juce::String(result - 100));
            }
            return;
        }
        if (result == 6)
        {
            safe->showClipSettings();
            return;
        }
        if (result == 7)
        {
            safe->reampClip();
            return;
        }

        if (result == 8)
        {
            safe->relinkClip();
            return;
        }
        if (result == 1)
        {
            safe->splitSelectedClip();
            return;
        }
        if (result == 4)
        {
            const auto& clip = *safe->selectedProjectClip();
            safe->insertClipCopy(clip, clip.start + clip.length, "Clip duplicated");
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
        else if (result == 5)
        {
            const auto pass = clip.pass;
            lane.erase(lane.begin() + safe->selectedClip);
            if (pass > 0)
            {
                const auto remaining = next.passesFor(recording);
                if (remaining.empty())
                    next.activePasses.erase(recording);
                else if (!std::binary_search(remaining.begin(), remaining.end(), pass))
                    next.selectPass(recording, remaining.back());
            }
            safe->selectedClip = -1;
        }
        else if (result == 9)
            clip.mute = !clip.mute;
        safe->change(std::move(next), "Arrangement updated");
    });
}

void RecordingProjectView::showClipSettings()
{
    const auto& clip = project.tracks[static_cast<std::size_t>(selectedTrack)].clips[static_cast<std::size_t>(selectedClip)];
    auto* dialog = new juce::AlertWindow("Clip settings", {}, juce::MessageBoxIconType::NoIcon, this);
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

void RecordingProjectView::reampClip()
{
    if (project.tracks.size() >= static_cast<std::size_t>(project.trackLimit))
    {
        report("Raise the track limit in Project settings to add a reamp.");
        return;
    }
    const auto clip = project.tracks[static_cast<std::size_t>(selectedTrack)].clips[static_cast<std::size_t>(selectedClip)];
    const auto source = project.resolveAsset(clip.asset);
    if (source == juce::File {})
    {
        report("The original DI file is unavailable.");
        return;
    }
    working = true;
    refresh();
    report("Reamping the saved DI...");
    const auto rig = processor.snapshotReampRig();
    juce::MemoryBlock rigState;
    processor.getStateInformation(rigState);
    jobs.addJob([safe = juce::Component::SafePointer(this), snapshot = project, clip, source, rig, rigState]
    {
        const auto original = AudioFilePlayer::openReader(source);
        const auto root = snapshot.folder.getChildFile("takes");
        auto result = juce::Result::fail("Could not prepare the reamp.");
        ProjectClip rendered;
        if (original && !root.isSymbolicLink() && root.createDirectory().wasOk())
        {
            Recorder::Take take { source.getParentDirectory(), original->lengthInSamples, snapshot.sampleRate };
            const auto output = reampTake(take, root, rig, false, false);
            result = output.status;
            if (result.wasOk())
            {
                const auto renderedFile = output.folder.getChildFile("Reamped.wav");
                const auto savedRig = output.folder.getChildFile("Rig.ct");
                if (!savedRig.replaceWithData(rigState.getData(), rigState.getSize()))
                    result = juce::Result::fail("The audio was rendered but its rig could not be saved.");
                else
                {
                    rendered.asset = stemPath(renderedFile);
                    rendered.take = clip.take;
                    rendered.start = clip.start;
                    rendered.offset = clip.offset;
                    const auto audio = AudioFilePlayer::openReader(renderedFile);
                    if (!audio)
                        result = juce::Result::fail("Could not verify the reamped audio.");
                    else
                    {
                        const auto limit = std::int64_t(snapshot.sampleRate) * RecordingProject::maximumSeconds;
                        const auto available = audio->lengthInSamples - rendered.offset;
                        const auto keep = clip.offset + clip.length == take.frames ? available : clip.length;
                        rendered.length = std::min<std::int64_t>({ keep, available, limit - std::max(rendered.start, rendered.offset) });
                    }
                }
            }
        }
        juce::MessageManager::callAsync([safe, rendered, result]
        {
            if (!safe)
                return;
            safe->working = false;
            if (result.failed() || rendered.length < 1)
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
                safe->change(std::move(next), "Reamp added to a new track");
            }
            safe->refresh();
        });
    });
}

void RecordingProjectView::selectTrack(int track, int clip)
{
    selectedTrack = track;
    selectedClip = clip;
    refresh();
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
    const auto top = rulerHeight + track * laneHeight;
    const auto view = viewport.getViewArea();
    const auto scrollY = std::clamp(view.getY(), std::min(top, top + laneHeight - view.getHeight()), top);
    viewport.setViewPosition(view.getX(), scrollY);
}

void RecordingProjectView::setTimelineZoom(int level)
{
    zoomLevel = std::clamp(level, 1, 8);
    resized();
    if (zoomLevel == 1)
        viewport.setViewPosition(0, viewport.getViewPositionY());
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

void RecordingProjectView::insertClipCopy(ProjectClip clip, std::int64_t start, const juce::String& message)
{
    if (selectedTrack < 0 || static_cast<std::size_t>(selectedTrack) >= project.tracks.size())
        return;
    clip.id = juce::Uuid().toString();
    // The new edit remains audible independently of any later loop-pass selection.
    clip.pass = 0;
    clip.start = start;
    auto next = project;
    auto& lane = next.tracks[static_cast<std::size_t>(selectedTrack)].clips;
    const auto index = static_cast<int>(lane.size());
    lane.push_back(std::move(clip));
    if (change(std::move(next), message))
        selectTrack(selectedTrack, index);
}

void RecordingProjectView::toggleArm(int index)
{
    const auto role = project.tracks.at(static_cast<std::size_t>(index)).role;
    auto& target = role == ProjectTrackRole::inputTwo ? secondArmed : armed;
    target = target == index ? -1 : index;
    selectTrack(index);
}

bool RecordingProjectView::inputAvailable(int index) const
{
    if (index < 0 || static_cast<std::size_t>(index) >= project.tracks.size())
        return false;
    const auto role = project.tracks[static_cast<std::size_t>(index)].role;
    return isProjectInputTrack(role) && recorder.inputChannels() >= (role == ProjectTrackRole::inputTwo ? 2 : 1);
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
    const auto route = isShowing() || pending
        ? project.inputMonitorMix(inputAvailable(armed) ? armed : -1, inputAvailable(secondArmed) ? secondArmed : -1)
        : ProjectInputMonitorMix {};
    if (route != publishedInputMonitor)
    {
        playback.setInputMonitor(route);
        publishedInputMonitor = route;
    }
}

void RecordingProjectView::seek(std::int64_t frame)
{
    cursor = std::clamp(frame, std::int64_t {}, std::int64_t(project.sampleRate) * RecordingProject::maximumSeconds);
    timeline->repaint();
}

void RecordingProjectView::cue(Start action)
{
    if (!canEdit())
        return;
    if (juce::roundToInt(processor.displaySampleRate()) != project.sampleRate)
    {
        report("Set the audio device to the project rate of " + juce::String(project.sampleRate) + " Hz.");
        return;
    }
    if (action == Start::record || action == Start::punch || action == Start::loopRecord)
    {
        if ((armed < 0 && secondArmed < 0) || !recorder.ready())
        {
            report("Arm a recordable track and enable an audio input.");
            return;
        }
        const auto& track = project.tracks[static_cast<std::size_t>(armed >= 0 ? armed : secondArmed)];
        if (secondArmed >= 0 && recorder.inputChannels() < 2)
        {
            report("Enable a second audio input to record this track.");
            return;
        }
        if (isProjectRigTrack(track.role) && track.linkedTrack.isEmpty()
            && project.tracks.size() >= static_cast<std::size_t>(project.trackLimit))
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

    const auto looping = action == Start::loopRecord || (action == Start::play && project.loopEnabled);
    const auto pad = action == Start::loopRecord ? project.loop.end : 0;
    const auto revision = ++cueRevision;
    const auto startFrame = action == Start::punch ? project.punchPreRollStart() : cursor;
    starting = action;
    cueLoading = true;
    processor.standalonePlayback()->pause();
    processor.standalonePractice()->backingTrack().pause();
    report("Buffering project audio...");
    refresh();
    jobs.addJob([safe = juce::Component::SafePointer(this), snapshot = project, revision, startFrame, looping, pad]
    {
        auto result = juce::Result::ok();
        auto reader = openProjectTracks(snapshot, result, pad);
        const auto region = looping ? std::optional { snapshot.loop } : std::nullopt;
        juce::MessageManager::callAsync([safe, result, reader = std::move(reader), revision, startFrame, region]() mutable
        {
            if (!safe || safe->cueRevision != revision)
                return;
            safe->cueLoading = false;
            if (!reader)
            {
                safe->starting = Start::none;
                safe->report(result.getErrorMessage());
                safe->refresh();
                return;
            }
            safe->playback.cueTracks(std::move(reader), safe->project.mixSettings(), startFrame, region);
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

    const auto primary = armed >= 0 ? armed : secondArmed;
    const auto& track = project.tracks[static_cast<std::size_t>(primary)];
    const auto previous = recorder.latestTake();
    const auto secondary = armed >= 0 ? secondArmed : -1;
    const auto range = project.loop.end - project.loop.start;
    ProjectRecording placement;
    placement.projectId = project.id;
    placement.primaryTrack = track.id;
    placement.secondaryTrack = secondary >= 0 ? project.tracks[static_cast<std::size_t>(secondary)].id : juce::String {};
    placement.start = action == Start::punch ? project.loop.start : cursor;
    placement.loopFrames = action == Start::loopRecord ? range : 0;
    placement.sampleRate = project.sampleRate;
    placement.offset = project.recordingOffset;
    placement.wetLatency = processor.getLatencySamples();
    placement.dual = isProjectRigTrack(track.role);

    auto used = std::size_t {};
    for (const auto& lane : project.tracks)
        used += lane.clips.size();
    const auto stems = (placement.dual ? 2 : 1) + (secondary >= 0 ? 1 : 0);
    const auto passes = std::min<std::int64_t>(RecordingProject::maximumLoopPasses,
        (RecordingProject::maximumClips - static_cast<std::int64_t>(used)) / stems);
    if (passes < 1)
    {
        playback.stop();
        report("The project has reached its clip limit.");
        return;
    }
    pending = PendingTake { previous ? previous->folder : juce::File {}, placement, primary, action == Start::punch };
    Recorder::StartOptions options;
    options.saveDry = true;
    options.saveProcessed = placement.dual;
    options.saveMicrophone = secondary >= 0;
    options.monoDryInput = track.role == ProjectTrackRole::inputTwo ? 1 : 0;
    options.projectOverdub = true;
    options.projectJournal = placement.serialize();
    if (action == Start::punch)
    {
        options.projectFrameLimit = static_cast<int>(range);
        options.projectPreRollFrames = static_cast<int>(placement.start - project.punchPreRollStart());
    }
    else if (action == Start::loopRecord)
        options.projectFrameLimit = static_cast<int>(std::min<std::int64_t>(range * passes, std::int64_t(project.sampleRate) * 1800));
    options.countInBeats = options.projectPreRollFrames > 0 ? 0 : project.countInBars * Metronome::beatsPerBar;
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

void RecordingProjectView::stopTransport(bool rewind)
{
    if (pending)
    {
        if (rewind)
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
        if (rewind)
            seek(0);
    }
    refresh();
}

void RecordingProjectView::suspendPreview()
{
    flushMixerEdits();
    if (!pending)
    {
        const auto playing = playback.mode() == ProjectPlayback::Mode::audition;
        if (starting == Start::none && playing)
            seek(playback.position());
        playback.stop();
        ++cueRevision;
        cueLoading = false;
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
        setTimelineZoom(zoomLevel * 2);
        return true;
    }
    if (key == '-' || key == juce::KeyPress::numberPadSubtract || key == '0')
    {
        setTimelineZoom(key == '0' ? 1 : zoomLevel / 2);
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
        if (const auto* clip = selectedProjectClip())
        {
            copiedClip = *clip;
            report("Clip copied");
        }
        return true;
    }
    if (matches('v', command))
    {
        if (copiedClip)
            insertClipCopy(*copiedClip, cursor, "Clip pasted at playhead");
        return true;
    }
    if (matches('d', command))
    {
        if (const auto* clip = selectedProjectClip())
            insertClipCopy(*clip, clip->start + clip->length, "Clip duplicated");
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
    if (const auto result = next.save(); result.failed())
    {
        report(result.getErrorMessage());
        return;
    }
    to.push_back(std::move(project));
    project = std::move(next);
    from.pop_back();
    selectedTrack = selectedClip = armed = secondArmed = -1;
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
    const auto playing = playback.mode() == ProjectPlayback::Mode::audition;
    const auto state = recorder.state();
    const auto paused = pending.has_value() && state == Recorder::State::paused;
    const auto capturing = pending.has_value() && state == Recorder::State::recording;
    auto message = notice;
    if (!hasProject() && message.isEmpty() && !recorder.ready())
        message = "Select an audio input to record";
    if (exportJob)
    {
        const auto percent = static_cast<int>(100.0f * exportJob->progress.load(std::memory_order_relaxed));
        message = exportJob->canceled.load(std::memory_order_relaxed) ? "Canceling project export..."
            : "Exporting project " + juce::String(std::min(99, percent)) + "%";
    }
    return { message, static_cast<double>(cursor) / project.sampleRate,
             recorder.ready() && (hasProject() ? editable && (armed >= 0 || secondArmed >= 0) : canChangeProject()),
             editable && project.end() > 0, playing || capturing || paused,
             starting != Start::none || pending.has_value() || playing || cursor > 0,
             playing, capturing, paused };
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
    if (canEdit() && inputAvailable(selectedTrack))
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

void RecordingProjectView::refresh()
{
    updateInputMonitor();
    const auto editable = canEdit();
    const auto loaded = hasProject();
    const auto hasSelection = selectedTrack >= 0 && selectedTrack < static_cast<int>(project.tracks.size());
    for (auto* component : std::array<juce::Component*, 8> { &add, &import, &clips, &timelineMenu, &fit, &zoom, &exportButton, &title })
        component->setVisible(loaded);
    for (auto* component : std::array<juce::Component*, 3> { &emptyTitle, &newProject, &open })
        component->setVisible(!loaded);
    newProject.setEnabled(canChangeProject());
    open.setEnabled(canChangeProject());
    title.setText(project.name + "  |  " + juce::String(project.sampleRate) + " Hz", juce::dontSendNotification);
    add.setEnabled(editable && project.tracks.size() < static_cast<std::size_t>(project.trackLimit));
    import.setEnabled(editable);
    clips.setEnabled(editable && hasSelection && selectedClip >= 0);
    timelineMenu.setEnabled(editable);
    exportButton.setButtonText(exportJob ? "Cancel export" : "Export...");
    exportButton.setTooltip(exportJob ? "Cancel the project export and discard partial output"
                                      : "Choose the format and range for a project export");
    exportButton.setEnabled(exportJob ? !exportJob->canceled.load(std::memory_order_relaxed)
                                      : editable && project.end() > 0);
    timeline->synchronize();
    if (mixer && mixer->isVisible())
        mixer->sync();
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
            report("Punch-in pre-roll");
        }
        else if (recorder.state() == Recorder::State::recording)
        {
            seek(playback.position());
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
        seek(playback.position());
    else if (starting == Start::none && notice == "Playing project")
    {
        seek(playback.position());
        report(playback.failed() || cursor < project.end() ? "Playback stopped. The audio queue ran out of data." : "End of project");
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
