#include "ui/components/signal-chain/SignalChain.h"
#include "apps/plugin/Processor.h"
#include "ui/controls/MidiSwitchMenu.h"
#include "ui/hardware/CabinetMicPositionEditor.h"

namespace cyfrin::ui
{
namespace
{
using Kind = PathGraph::Kind;
using Mode = PathGraph::Mode;
using Safe = juce::Component::SafePointer<SignalChain>;
const std::array colours { accent, Colour(0xff79b5af), Colour(0xffda936d), Colour(0xffd4bc75) };

/// Message-thread strip inspector. Property changes leave the DSP histories running.
class PathInspector final : public juce::Component, private juce::Timer
{
public:
    /// Bind one port and its enclosing merge to the popup for the lifetime of the Studio processor.
    PathInspector(Processor& owner, unsigned id, unsigned groupId) : processor(owner), port(id), group(groupId)
    {
        const auto graph = processor.routingState().chain.graph;
        const auto& strip = graph.strips[port];
        const auto& settings = graph.groups[group];
        name.setText(graph.label(port), false);
        name.setInputRestrictions(23);
        name.onReturnKey = name.onFocusLost = [this]
        {
            const auto text = name.getText().trim();
            if (text.getNumBytesAsUTF8() < 24)
                change([&](auto& lane, auto&)
                {
                    lane.name.fill(0);
                    text.copyToUTF8(lane.name.data(), lane.name.size());
                });
        };
        addAndMakeVisible(name);
        name.setBounds(10, 10, 146, 24);
        int y = 74;
        const auto slider = [&](String title, double value, double low, double high, auto apply)
        {
            auto& field = *fields.emplace_back(std::make_unique<juce::Slider>());
            field.setTitle(title);
            field.setSliderStyle(juce::Slider::LinearHorizontal);
            field.setTextBoxStyle(juce::Slider::TextBoxRight, false, 60, 22);
            field.setRange(low, high, 0.1);
            field.setValue(value, juce::dontSendNotification);
            field.setBounds(100, y, 222, 30);
            field.onValueChange = [this, &field, apply]
            {
                change([&](auto& lane, auto& merge) { apply(lane, merge, float(field.getValue())); });
            };
            addAndMakeVisible(field);
            y += 32;
        };
        slider("Return dB", strip.gainDb, -90, 12, [](auto& s, auto&, float v) { s.gainDb = v; });
        slider("Pan %", strip.pan * 100, -100, 100, [](auto& s, auto&, float v) { s.pan = v / 100; });
        slider("Send dB", strip.sendDb, -90, 12, [](auto& s, auto&, float v) { s.sendDb = v; });
        slider("Merge dB", settings.trimDb, -90, 12, [](auto&, auto& g, float v) { g.trimDb = v; });
        slider("Offset (smp)", strip.offset, 0, 2048, [](auto& s, auto&, float v) { s.offset = unsigned(v); });
        fields.back()->setRange(0, 2048, 1);
        if (settings.mode == Mode::loop)
            slider("Loop wet %", settings.mix * 100, 0, 100, [](auto&, auto& g, float v) { g.mix = v / 100; });
        if (settings.mode == Mode::frequency)
            slider("Split Hz", settings.frequency, 40, 8000, [](auto&, auto& g, float v) { g.frequency = v; });
        if (strip.rig)
        {
            for (unsigned i = 0; i < ampModelNames.size(); ++i)
                models.addItem(ampModelNames[i], int(i + 1));
            models.setSelectedId(int(strip.model + 1), juce::dontSendNotification);
            models.onChange = [this]
            {
                change([this](auto& s, auto&) { s.model = unsigned(models.getSelectedId() - 1); });
                showRigControls();
            };
            models.setBounds(10, y, 312, 25);
            addAndMakeVisible(models);
            y += 30;
            slider("Amp gain %", strip.drive, 0, 100, [](auto& s, auto&, float v) { s.drive = v; });
            slider("Master dB", strip.master, -24, 6, [](auto& s, auto&, float v) { s.master = v; });
            slider("Cab dB", strip.cabLevel, -24, 12, [](auto& s, auto&, float v) { s.cabLevel = v; });
            voice = strip.rig;
            control.setBounds(10, y, 146, 26);
            rigValue.setBounds(160, y, 162, 26);
            rigValue.setSliderStyle(juce::Slider::LinearHorizontal);
            rigValue.setTextBoxStyle(juce::Slider::TextBoxRight, false, 66, 24);
            addAndMakeVisible(control);
            addAndMakeVisible(rigValue);
            control.onChange = [this] { bindRigControl(); };
            rigValue.onValueChange = [this]
            {
                const auto id = control.getSelectedId();
                auto current = processor.routingState().chain;
                if (!id || current.graph.strips[port].rig != voice)
                    return;
                auto next = current.graph;
                next.rigControls[voice - 1][unsigned(id - 1)] = static_cast<float>(rigValue.getValue());
                processor.editGraph(current, next);
            };
            showRigControls();
            y += 30;
        }
        const std::array members { &PathGraph::Strip::mute, &PathGraph::Strip::solo, &PathGraph::Strip::invert,
                                   &PathGraph::Strip::bypass };
        for (unsigned i = 0; i < buttons.size(); ++i)
        {
            auto& button = buttons[i];
            button.setBounds(10 + int(i) * 79, 42, 74, 25);
            button.setClickingTogglesState(true);
            button.setToggleState(strip.*members[i], juce::dontSendNotification);
            button.onClick = [this, member = members[i], &button]
            {
                change([&](auto& s, auto&) { s.*member = button.getToggleState(); });
            };
            addAndMakeVisible(button);
        }
        setSize(332, y + 10);
        startTimerHz(20);
    }

    /// Display the last input/output peaks without polling any processor histories.
    void paint(Graphics& g) override
    {
        g.fillAll(panel);
        for (const auto& field : fields)
            drawText(g, field->getTitle(), { 10, field->getY(), 90, 30 }, 12, secondary);
        const auto peaks = processor.pathPeaks(port);
        for (int i = 0; i < 2; ++i)
        {
            const auto y = 10 + 13 * i;
            drawText(g, i ? "Out" : "In", { 166, y, 30, 12 }, 10, secondary);
            g.setColour(recessed);
            g.fillRect(194, y + 2, 126, 8);
            g.setColour(peaks[i] >= 1 ? juce::Colours::tomato : green);
            g.fillRect(194, y + 2, int(126 * std::clamp(1 + juce::Decibels::gainToDecibels(peaks[i]) / 60, 0.f, 1.f)), 8);
        }
    }

private:
    /// Keep model-specific controls out of other circuits' menus.
    void showRigControls()
    {
        control.clear(juce::dontSendNotification);
        for (unsigned i = 0; i < PathGraph::rigParams.size(); ++i)
        {
            const auto param = PathGraph::rigParams[i];
            const auto binding = std::ranges::find_if(ampModelControls, [param](auto item) { return item.first == param; });
            if (binding != ampModelControls.end() && !ampModelUsesControl(*binding, AmpModel(models.getSelectedId() - 1)))
                continue;
            control.addItem(parameters[index(param)].name, int(i + 1));
        }
        control.setSelectedItemIndex(0, juce::dontSendNotification);
        bindRigControl();
    }

    /// Reuse one engineering-unit slider for the selected control without writing back during refresh.
    void bindRigControl()
    {
        if (control.getSelectedId() <= 0)
            return;
        const auto i = unsigned(control.getSelectedId() - 1);
        const auto& parameter = parameters[index(PathGraph::rigParams[i])];
        rigValue.setTitle(parameter.name);
        rigValue.setRange(parameter.minimum, parameter.maximum, parameter.step);
        rigValue.setTextValueSuffix(parameter.unit[0] ? " " + String(parameter.unit) : String());
        rigValue.setValue(processor.routingState().chain.graph.rigControls[voice - 1][i], juce::dontSendNotification);
    }

    /// Apply to the latest published edit so independent sliders cannot overwrite one another.
    template<class Edit> void change(Edit edit)
    {
        const auto current = processor.routingState().chain;
        auto graph = current.graph;
        if (graph.find(Kind::path, port) == graph.size || graph.strips[port].rig != voice)
            return;
        edit(graph.strips[port], graph.groups[group]);
        processor.editGraph(current, graph);
    }
    void timerCallback() override { repaint(160, 6, 164, 32); }
    Processor& processor;
    unsigned port, group;
    juce::TextEditor name;
    juce::ComboBox models, control;
    juce::Slider rigValue;
    unsigned voice = 0;
    std::array<juce::TextButton, 4> buttons { juce::TextButton("Mute"), juce::TextButton("Solo"),
                                            juce::TextButton("Invert"), juce::TextButton("Bypass") };
    std::vector<std::unique_ptr<juce::Slider>> fields;
};
} // namespace

void SignalChain::layoutPaths()
{
    const auto& graph = activeChain.graph;
    for (auto* tile : orderedTiles)
        tile->setVisible(false);
    pathBounds = {};
    cables.clear();
    // Width in columns and height in rows for each subgraph. The maximum
    // sibling length sets the merge position even when one path is empty.
    struct Size { int w = 0, h = 1; };
    std::array<Size, PathGraph::maxPaths> sizes {};
    std::array<Size, PathGraph::maxGroups> groups {};
    const auto measure = [&](auto&& self, unsigned first, unsigned last) -> Size
    {
        Size result;
        for (auto i = first; i < last; ++i)
        {
            const auto node = graph.nodes[i];
            if (node.kind != Kind::split)
            {
                ++result.w;
                continue;
            }
            auto& size = groups[node.id];
            size.h = 0;
            const auto end = graph.find(Kind::merge, node.id);
            for (auto j = i + 1; j < end; j = graph.endOfPath(j))
            {
                const auto port = graph.nodes[j].id;
                auto& branch = sizes[port];
                if (!graph.strips[port].collapsed)
                    branch = self(self, j + 1, graph.endOfPath(j));
                branch.w += 1;
                size.w = std::max(size.w, branch.w);
                size.h += branch.h;
            }
            result.w += size.w + 1;
            result.h = std::max(result.h, size.h);
            i = end;
        }
        return result;
    };
    const auto size = measure(measure, 0, graph.size);
    const int available = std::max(0, lane.getWidth() - 6);
    const int column = fit ? std::clamp(available / size.w, 76, 144) : zoom;
    const int row = fit ? std::clamp((lane.getHeight() - 6) / size.h, 62, 142) : zoom;
    const auto width = std::max(available, column * size.w);
    const auto height = std::max(lane.getHeight() - 6, row * size.h);
    const auto offset = juce::roundToInt(GearTile::chainArtworkCentreOffset);
    const auto position = [&](auto&& self, unsigned first, unsigned last, int x, int right, int y, unsigned owner) -> void
    {
        int line = x;
        for (auto i = first; i < last; ++i)
        {
            const auto node = graph.nodes[i];
            if (node.kind != Kind::split)
            {
                auto& tile = node.kind == Kind::effect ? *tiles[node.id]
                    : *circuitTiles[2 * (graph.strips[node.id].rig - 1) + (node.kind == Kind::cabinet)];
                tile.setVisible(true);
                tile.setBounds(x + 3, y - row / 2, column - 6, row);
                x += column;
                continue;
            }
            const auto size = groups[node.id];
            cables.push_back({ line, x, y + offset, owner });
            const auto end = graph.find(Kind::merge, node.id);
            int top = y - size.h * row / 2;
            const int join = x + (size.w + 1) * column;
            for (auto j = i + 1; j < end; j = graph.endOfPath(j))
            {
                const auto port = graph.nodes[j].id;
                const auto h = sizes[port].h * row;
                const auto centre = top + h / 2;
                auto& path = pathBounds[port];
                path = { { x, top, join - x, h }, { x + column / 2, centre - 20, column - 4, 40 },
                         y + offset, centre + offset, node.id };
                if (!graph.strips[port].collapsed)
                {
                    const auto left = x + column + column / 2;
                    self(self, j + 1, graph.endOfPath(j), left, join - column / 2, centre, port);
                }
                else
                    cables.push_back({ path.label.getRight(), join - column / 2, centre + offset, port });
                top += h;
            }
            line = x = join;
            i = end;
        }
        cables.push_back({ line, right, y + offset, owner });
    };
    const auto margin = (width - size.w * column) / 2;
    position(position, 0, graph.size, margin, width, height / 2, PathGraph::maxPaths);
    cables.push_back({ 0, margin, height / 2 + offset, PathGraph::maxPaths });
    laneContent.setSize(width, height);
    input.setCentre(input.getCentreX(), lane.getY() + height / 2 + offset - scroller.getViewPositionY());
    output.setCentre(output.getCentreX(), input.getCentreY());
}

void SignalChain::paintPaths(Graphics& g)
{
    const auto& graph = activeChain.graph;
    const auto colour = [&](unsigned port)
    {
        if (port == PathGraph::maxPaths)
            return accent;
        return graph.strips[port].mute ? muted : colours[port % colours.size()];
    };
    for (const auto& cable : cables)
    {
        g.setColour(colour(cable.port).withAlpha(.8f));
        g.drawLine(float(cable.x1), float(cable.y), float(cable.x2), float(cable.y), 1.6f);
    }
    for (unsigned port = 0; port < pathBounds.size(); ++port)
    {
        const auto& info = pathBounds[port];
        if (info.bounds.isEmpty())
            continue;
        const auto c = colour(port);
        const float y = float(info.rowY), split = float(info.startY);
        const float a = float(info.bounds.getX()), b = float(info.bounds.getRight());
        const auto bend = float(info.label.getX()) - a;
        juce::Path cable;
        cable.startNewSubPath(a, split);
        cable.cubicTo(a + bend * .55f, split, a + bend * .45f, y, a + bend, y);
        cable.lineTo(float(info.label.getRight() + 5), y);
        cable.startNewSubPath(b - bend - 1, y);
        cable.cubicTo(b - bend * .45f, y, b - bend * .55f, split, b, split);
        g.setColour(c);
        g.strokePath(cable, juce::PathStrokeType(port == selectedPort ? 2.1f : 1.4f));
        g.fillEllipse(a - 3, split - 3, 6, 6);
        g.fillRoundedRectangle(b - 3, split - 3, 6, 6, 1);
        g.setColour(port == selectedPort ? raised : panel);
        g.fillRoundedRectangle(info.label.toFloat(), 4);
        drawOutline(g, info.label.toFloat(), 4, c.withAlpha(port == selectedPort ? .9f : .4f));
        const auto& s = graph.strips[port];
        auto label = info.label.reduced(4, 2);
        const auto title = String::charToString('A' + int(port)) + "  " + String::fromUTF8(graph.label(port).c_str());
        drawText(g, title, label.removeFromTop(18), 12, c, juce::Justification::centred, true);
        String value = s.mute ? "Muted" : s.bypass ? "Bypass" : s.collapsed ? "Expand" : s.solo ? "Solo"
            : graph.recordingMask & (1u << port) ? "REC" : String(s.gainDb, 1) + " dB";
        drawText(g, value, label, 10, secondary, juce::Justification::centred);
    }
}

int SignalChain::portAt(juce::Point<int> point) const
{
    if (!activeChain.graph.active())
        return -1;
    const auto pos = laneContent.getLocalPoint(this, point);
    int port = -1, width = laneContent.getWidth() + 1;
    for (unsigned i = 0; i < pathBounds.size(); ++i)
        if (const auto area = pathBounds[i].bounds; area.contains(pos) && area.getWidth() < width)
        {
            port = int(i);
            width = area.getWidth();
        }
    return port;
}

void SignalChain::LaneContent::mouseDown(const juce::MouseEvent& event)
{
    const int id = chain.portAt(chain.getLocalPoint(this, event.getPosition()));
    if (id < 0)
        return;
    chain.selectedPort = unsigned(id);
    repaint();
    if (event.mods.isPopupMenu())
        chain.pathMenu(unsigned(id));
    else
        chain.pathMixer(unsigned(id));
}

bool SignalChain::apply(const PathGraph& graph)
{
    if (processor.editGraph(activeChain, graph))
    {
        refresh();
        return true;
    }
    juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon, "Routing unchanged",
        "Check the destination and the limits of four paths and 24 processors. The direct side of an FX loop must stay empty.", {}, this);
    return false;
}

void SignalChain::pathMixer(unsigned port)
{
    auto* parent = getParentComponent();
    const auto& graph = activeChain.graph;
    if (!parent || !graph.active() || (mixerPopup && mixerPopup->isVisible()))
        return;
    if (pathBounds[port].bounds.isEmpty())
    {
        for (unsigned i = 0; i < pathBounds.size(); ++i)
            if (!pathBounds[i].bounds.isEmpty())
            {
                port = i;
                break;
            }
    }
    mixerPopup.reset();
    pathPanel = std::make_unique<PathInspector>(processor, port, pathBounds[port].group);
    auto anchor = parent->getLocalArea(&laneContent, pathBounds[port].label);
    if (!anchor.intersects(parent->getLocalBounds()))
        anchor = parent->getLocalArea(&mixer, mixer.getLocalBounds());
    mixerPopup = std::make_unique<juce::CallOutBox>(*pathPanel, anchor, parent);
    mixerPopup->enterModalState();
}

void SignalChain::routingMenu()
{
    refresh();
    juce::PopupMenu menu, templates, split, view;
    const Safe safe(this);
    const auto selected = std::ranges::find_if(orderedTiles, [](auto* tile) { return tile->getToggleState(); });
    const auto slot = selected == orderedTiles.end() ? (orderedTiles.empty() ? Slot::count : orderedTiles.front()->slot())
                                                      : (*selected)->slot();
    const auto graph = activeChain.editableGraph();
    const auto at = graph.find(Kind::effect, unsigned(slot));
    // A preset recall can replace the chain while an asynchronous popup is open.
    const auto applyIfCurrent = [safe, original = activeChain](const PathGraph& next)
    {
        if (safe && safe->activeChain == original)
            safe->apply(next);
    };
    const auto addSplit = [&](String text, unsigned start, unsigned end, unsigned count, Mode mode)
    {
        auto next = graph;
        auto proposed = activeChain;
        const auto ok = next.split(start, end, count, mode) && proposed.setGraph(next);
        split.addItem(text, ok, false, [applyIfCurrent, next] { applyIfCurrent(next); });
    };
    if (!activeChain.graph.active() && !activeChain.parallel.active() && slot != Slot::count)
        menu.addItem("Quick A/B split", [safe, slot]
        {
            if (safe)
            {
                safe->processor.splitRoutingBefore(slot);
                safe->refresh();
            }
        });
    if (activeChain.graph.active() || activeChain.parallel.active())
        menu.addItem("Join all paths in series", [safe] { if (safe) { safe->processor.joinRouting(); safe->refresh(); } });
    for (unsigned count = 2; count <= PathGraph::maxWidth; ++count)
        addSplit(String(count) + " parallel paths", at, std::min(at + 1, graph.size), count, Mode::parallel);
    addSplit("Stereo L / R", at, std::min(at + 1, graph.size), 2, Mode::stereo);
    addSplit("Frequency crossover", at, std::min(at + 1, graph.size), 2, Mode::frequency);
    addSplit("A/B linear blend", at, std::min(at + 1, graph.size), 2, Mode::blend);
    addSplit("A/B equal power", at, std::min(at + 1, graph.size), 2, Mode::equalPower);
    menu.addSubMenu("Split at selection", split);
    auto end = graph;
    auto proposed = activeChain;
    const auto ok = end.split(end.size, end.size, 2) && proposed.setGraph(end);
    menu.addItem("Add split after chain", ok, false, [applyIfCurrent, end] { applyIfCurrent(end); });
    if (slot != Slot::count && effectOf(slot) == Effect::amp)
    {
        auto loop = graph;
        if (loop.addLoop(at + 1))
            menu.addItem("Post-amp FX loop", proposed.setGraph(loop), false, [applyIfCurrent, loop] { applyIfCurrent(loop); });
    }
    if (activeChain.graph.active())
    {
        juce::PopupMenu lanes;
        for (unsigned i = 0; i < graph.size; ++i)
            if (graph.nodes[i].kind == Kind::path)
            {
                const auto id = graph.nodes[i].id;
                lanes.addItem(graph.label(id), [safe, id] { if (safe) safe->pathMenu(id); });
            }
        menu.addSubMenu("Edit paths", lanes);
        const auto resize = [safe](int zoom, int percent, bool full)
        {
            if (!safe)
                return;
            safe->fit = zoom == 0;
            safe->zoom = zoom ? std::clamp(zoom, 72, 186) : 100;
            safe->panelPercent = percent;
            safe->expanded = full;
            if (safe->onLayoutChange)
                safe->onLayoutChange();
            safe->resized();
        };
        for (const auto [label, scale] : std::array { std::pair { "Zoom in", zoom + 20 },
                 std::pair { "Zoom out", zoom - 20 }, std::pair { "Fit rig", 0 } })
            view.addItem(label, [resize, scale, percent = panelPercent, full = expanded] { resize(scale, percent, full); });
        view.addItem("Focus selected path", [safe]
        {
            if (!safe)
                return;
            const auto r = safe->pathBounds[safe->selectedPort].bounds;
            if (r.isEmpty())
                return;
            safe->zoom = std::clamp(safe->zoom * safe->lane.getWidth() / r.getWidth(), 72, 186);
            safe->fit = false;
            safe->resized();
            const auto area = safe->pathBounds[safe->selectedPort].bounds;
            safe->scroller.setViewPosition(area.getX(), area.getCentreY() - safe->lane.getHeight() / 2);
        });
        for (auto percent : { 28, 36, 50, 100 })
            view.addItem(percent == 100 ? String("Full workspace") : String(percent) + "% height",
                         [resize, percent] { resize(0, percent, percent == 100); });
        menu.addSubMenu("Workspace", view);
    }
    for (unsigned i = 0; i < routingTemplateNames.size(); ++i)
        templates.addItem(routingTemplateNames[i], [safe, i]
        {
            if (safe)
            {
                safe->processor.applyRoutingTemplate(RoutingTemplate(i));
                safe->refresh();
                if (safe->onSelect && !safe->orderedTiles.empty())
                    safe->onSelect(safe->orderedTiles.front()->slot());
            }
        });
    menu.addSubMenu("Load rig template", templates);
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&parallel).withDeletionCheck(*this));
}

void SignalChain::rigMenu(juce::PopupMenu& menu, unsigned rig)
{
    const auto bank = bankCount + rig - 1;
    const auto amp = rigAmpSlots[bank], cab = rigCabSlots[bank];
    const auto model = processor.assetStatus(amp);
    const auto cabinet = processor.assetStatus(cab);
    const Safe safe(this);
    const auto choose = [safe](Slot slot)
    {
        if (!safe)
            return;
        const auto capture = assetEffect(slot) == Effect::amp;
        safe->rigPicker = std::make_unique<juce::FileChooser>(capture ? "Load NAM" : "Load cabinet IR",
            juce::File {}, capture ? "*.nam" : "*.wav;*.wave");
        safe->rigPicker->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
            [safe, slot](const juce::FileChooser& picker)
            {
                if (safe && safe->activeChain.usesAsset(slot) && picker.getResult().existsAsFile())
                    safe->processor.requestAsset(slot, picker.getResult());
            });
    };
    juce::PopupMenu captures, cabinets;
    captures.addSectionHeader(model.message);
    captures.addItem("Load NAM…", [choose, amp] { choose(amp); });
    captures.addItem("Use circuit model", true, !model.custom, [safe, amp]
    {
        if (safe) safe->processor.requestAsset(amp, {});
    });
    if (model.canSelectA2Size)
        for (auto size : { NamA2Size::standard, NamA2Size::nano })
            captures.addItem(size == NamA2Size::standard ? "Standard" : "Nano", true, size == model.a2Size,
                [safe, amp, size] { if (safe) safe->processor.selectA2Size(amp, size); });
    menu.addSubMenu("Amplifier and NAM", captures);
    cabinets.addSectionHeader(cabinet.message);
    cabinets.addItem("Load cabinet IR…", [choose, cab] { choose(cab); });
    const bool keep = processor.keepsCabinetWithCapture(cab);
    cabinets.addItem("Keep cabinet with full-rig NAM", true, keep, [safe, cab, keep]
    {
        if (safe) safe->processor.setKeepCabinetWithCapture(cab, !keep);
    });
    for (const auto& item : cabinetModels)
        cabinets.addItem(String::fromUTF8(item.name), true, !cabinet.custom && cabinet.cabinet == item.model,
            [safe, cab, item] { if (safe) safe->processor.selectCabinetModel(cab, item.model); });
    menu.addSubMenu("Cabinet and IR", cabinets);
    if (cabinet.custom || cabinet.loading)
        return;
    for (const auto target : { CabinetMic::first, CabinetMic::second })
    {
        juce::PopupMenu positions;
        const bool first = target == CabinetMic::first;
        const auto selected = first ? std::optional(cabinet.microphone) : cabinet.blendMicrophone;
        if (!first)
            positions.addItem("Off", true, !selected, [safe, cab]
            {
                if (safe) safe->processor.selectCabinetBlendMicrophone(cab, {});
            });
        for (const auto& item : cabinetMicrophones)
            positions.addItem(item.name, supportsCabinetMicrophone(cabinet.cabinet, item.microphone),
                selected == item.microphone, [safe, cab, first, item]
                {
                    if (!safe) return;
                    if (first) safe->processor.selectCabinetMicrophone(cab, item.microphone);
                    else safe->processor.selectCabinetBlendMicrophone(cab, item.microphone);
                });
        if (selected && *selected != CabinetMicrophone::factory)
            positions.addItem("Precise position…", [safe, cab, target, selected, cabinet, first]
            {
                if (!safe || !safe->getParentComponent())
                    return;
                auto editor = std::make_unique<CabinetMicPositionEditor>(cabinet.cabinet, *selected,
                    first ? cabinet.primaryAdjustment : cabinet.secondaryAdjustment);
                auto* parent = safe->getParentComponent();
                const auto anchor = parent->getLocalArea(&safe->mixer, safe->mixer.getLocalBounds());
                auto* content = editor.get();
                auto& popup = juce::CallOutBox::launchAsynchronously(std::move(editor), anchor, parent);
                content->onApply = [safe, cab, target, selected, cabinet, &popup](CabinetMicAdjustment adjustment)
                {
                    if (safe && safe->activeChain.usesAsset(cab))
                        safe->processor.selectCabinetMicAdjustment(cab, target, cabinet.cabinet, *selected, adjustment);
                    popup.dismiss();
                };
            });
        menu.addSubMenu(first ? "Primary microphone" : "Second microphone", positions);
    }
}

void SignalChain::pathMenu(unsigned port)
{
    const auto graph = activeChain.graph;
    const auto at = graph.find(Kind::path, port);
    if (at == graph.size)
        return;
    const auto end = graph.endOfPath(at);
    auto merge = end;
    while (graph.nodes[merge].kind == Kind::path)
        merge = graph.endOfPath(merge);
    const auto group = graph.nodes[merge].id;
    const auto first = graph.find(Kind::split, group) + 1;
    const auto mode = graph.groups[group].mode;
    const Safe safe(this);
    juce::PopupMenu menu;
    const auto action = [&](String label, auto edit)
    {
        auto next = graph;
        edit(next);
        auto proposed = activeChain;
        const auto enabled = next != graph && proposed.setGraph(next);
        menu.addItem(label, enabled, false, [safe, next, graph]
        {
            if (safe && safe->activeChain.graph == graph)
                safe->apply(next);
        });
    };
    menu.addItem("Mixer and name", [safe, port] { if (safe) safe->pathMixer(port); });
    action(graph.strips[port].collapsed ? "Expand" : "Collapse", [&](auto& next)
    {
        next.strips[port].collapsed = !next.strips[port].collapsed;
    });
    action("Reset gain", [&](auto& next) { next.strips[port].gainDb = 0; });
    if (graph.strips[port].rig)
    {
        rigMenu(menu, graph.strips[port].rig);
        action("Post-amp FX loop", [port](auto& next) { next.addLoop(next.find(Kind::amp, port) + 1); });
        action("Remove amp and cabinet", [port](auto& next) { next.setRig(port, 0); });
    }
    else
    {
        for (unsigned rig = 1; rig <= 2; ++rig)
            if (std::ranges::none_of(graph.strips, [rig](const auto& s) { return s.rig == rig; }))
            {
                action("Add amp and cabinet", [port, rig](auto& next) { next.setRig(port, rig); });
                break;
            }
    }
    if (processor.standaloneMidiSwitches())
    {
        const auto record = [&](unsigned bit, String title)
        {
            action(String(graph.recordingMask & bit ? "Disarm " : "Record ") + title,
                   [bit](auto& next) { next.recordingMask ^= bit; });
        };
        if (processor.getMainBusNumOutputChannels() == 4 || graph.strips[port].auxiliary)
            action(graph.strips[port].auxiliary ? "Stop send to outputs 3/4" : "Send to outputs 3/4 when cue is off",
                   [port](auto& next) { next.strips[port].auxiliary = !next.strips[port].auxiliary; });
        record(1u << port, "path before fader");
        record(1u << (PathGraph::maxPaths + group), "merge output");
    }
    // Move the merge boundary across a neighboring serial processor without changing its slot.
    if (merge + 1 < graph.size && graph.nodes[merge + 1].kind == Kind::effect)
        action("Bring next effect into this path", [&](auto& next)
        {
            const auto effect = next.nodes[merge + 1];
            next.erase(merge + 1, merge + 2);
            next.insert(end, effect.kind, effect.id);
        });
    if (end > at + 1 && graph.nodes[end - 1].kind == Kind::effect)
        action("Move last effect after merge", [&](auto& next)
        {
            const auto effect = next.nodes[end - 1];
            next.erase(end - 1, end);
            next.insert(merge, effect.kind, effect.id);
        });
    if (mode == Mode::loop)
        action(graph.groups[group].bypass ? "Enable loop" : "Bypass loop",
               [&](auto& next) { next.groups[group].bypass = !next.groups[group].bypass; });
    if (mode == Mode::parallel)
    {
        action(graph.groups[group].compensate ? "Disable 1/N gain" : "Enable 1/N gain",
               [&](auto& next) { next.groups[group].compensate = !next.groups[group].compensate; });
        action("Add branch", [&](auto& next) { next.addPath(group); });
        auto copy = graph;
        bool ok = copy.addPath(group) && !graph.strips[port].rig;
        const auto target = copy.nodes[merge].id;
        if (ok)
        {
            copy.strips[target] = graph.strips[port];
            copy.strips[target].name = {};
            for (unsigned i = at + 1; i < end && ok; ++i)
            {
                const auto node = graph.nodes[i];
                if (node.kind != Kind::effect)
                {
                    ok = false;
                    break;
                }
                const auto other = duplicateSlot(effectOf(Slot(node.id)));
                ok = !activeChain.contains(other)
                     && copy.insert(merge + i - at, Kind::effect, unsigned(other));
            }
        }
        auto proposed = activeChain;
        menu.addItem("Duplicate branch", ok && proposed.setGraph(copy), false, [safe, copy, graph, at, end]
        {
            if (safe && safe->activeChain.graph == graph && safe->apply(copy))
                for (unsigned i = at + 1; i < end; ++i)
                    safe->processor.copySlotSettings(Slot(graph.nodes[i].id));
        });
    }
    if (mode == Mode::loop)
        action("Remove loop and its equipment", [&](auto& next)
        {
            next.discard(first - 1, merge + 1);
        });
    if (mode != Mode::loop)
    {
        if (at != first)
            action("Move up", [&](auto& next)
            {
                auto previous = first;
                while (graph.endOfPath(previous) != at)
                    previous = graph.endOfPath(previous);
                std::rotate(next.nodes.begin() + previous, next.nodes.begin() + at, next.nodes.begin() + end);
            });
        if (end < merge)
            action("Move down", [&](auto& next)
            {
                std::rotate(next.nodes.begin() + at, next.nodes.begin() + end, next.nodes.begin() + graph.endOfPath(end));
            });
        action("Remove branch and its equipment", [&](auto& next)
        {
            next.discard(at, end);
            const auto last = merge - (end - at);
            if (next.endOfPath(first) == last)
            {
                if (next.strips[next.nodes[first].id].rig)
                    return;
                next.erase(last, last + 1);
                next.discard(first - 1, first + 1);
            }
        });
    }
    juce::PopupMenu macros;
    for (unsigned i = 0; i < graph.mappings.size(); ++i)
    {
        juce::PopupMenu destinations;
        const std::array names { "Off", "Return gain", "Pan", "Mute", "Bypass", "Send", "Merge trim", "Loop mix" };
        for (unsigned j = 0; j < names.size(); ++j)
        {
            if (j == 7 && mode != Mode::loop)
                continue;
            const PathGraph::Mapping mapping { PathGraph::Target(j), j ? port : 0u };
            destinations.addItem(names[j], true, graph.mappings[i] == mapping, [safe, i, mapping]
            {
                if (safe)
                {
                    auto next = safe->activeChain.graph;
                    next.mappings[i] = mapping;
                    safe->apply(next);
                }
            });
        }
        if (auto* midi = processor.standaloneMidiSwitches())
            addMidiLearnActions(destinations, *midi, MidiSwitches::routingExpression(Param(index(Param::routeMacroA) + i)), *this);
        macros.addSubMenu(parameters[index(Param::routeMacroA) + i].name, destinations);
    }
    if (auto* midi = processor.standaloneMidiSwitches())
    {
        juce::PopupMenu expression;
        addMidiLearnActions(expression, *midi, MidiSwitches::routingExpression(Param::branchBlend), *this);
        macros.addSubMenu("A/B expression", expression);
    }
    menu.addSubMenu("Automation and MIDI", macros);
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&mixer).withDeletionCheck(*this));
}

void SignalChain::dropGear(const SourceDetails& details, const GearTile& source, GearTile* target)
{
    const auto browser = details.description == "gear-browser";
    const auto model = source.getProperties().getWithDefault("catalogModel", -1);
    auto slot = source.slot();
    // The extra tiles share the catalog artwork slot. Resolve their actual port
    // before replacing a model or locating an insertion edge in cable order.
    const auto extra = std::ranges::find_if(circuitTiles, [target](const auto& tile) { return tile.get() == target; });
    const auto extraIndex = static_cast<unsigned>(extra - circuitTiles.begin());
    const auto extraKind = extraIndex % 2 ? Kind::cabinet : Kind::amp;
    unsigned extraPort = PathGraph::maxPaths;
    if (extra != circuitTiles.end())
    {
        const auto& strips = activeChain.graph.strips;
        const auto owner = std::ranges::find_if(strips, [extraIndex](const auto& s) { return s.rig == 1 + extraIndex / 2; });
        if (owner == strips.end())
            return;
        extraPort = static_cast<unsigned>(owner - strips.begin());
    }
    const auto chooseModel = [&](Slot destination)
    {
        if (int(model) >= 0 && effectOf(slot) == Effect::amp)
            processor.selectAmpModel(destination, AmpModel(int(model)));
        if (int(model) >= 0 && effectOf(slot) == Effect::cabinet)
            processor.selectCabinetModel(destination, CabinetModel(int(model)), true);
    };
    if (browser && target && int(model) >= 0 && effectOf(target->slot()) == effectOf(slot))
    {
        if (extraPort == PathGraph::maxPaths)
            chooseModel(target->slot());
        else
        {
            const auto bank = bankCount + extraIndex / 2;
            if (extraKind == Kind::cabinet)
                processor.selectCabinetModel(rigCabSlots[bank], CabinetModel(int(model)), true);
            else
            {
                auto next = activeChain.graph;
                auto& choice = next.strips[extraPort].model;
                const auto unchanged = choice == unsigned(int(model));
                choice = unsigned(int(model));
                if (unchanged || apply(next))
                    processor.requestAsset(rigAmpSlots[bank], {});
            }
        }
        return;
    }
    const bool duplicate = !browser && juce::ModifierKeys::currentModifiers.isAltDown();
    if (duplicate || (browser && activeChain.contains(slot)))
    {
        slot = duplicateSlot(effectOf(slot));
        if (activeChain.contains(slot))
        {
            juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::InfoIcon, "Equipment in use",
                "Both instances are installed. Move one of them or remove it first.", {}, this);
            return;
        }
    }
    const auto port = portAt(details.localPosition);
    if (!browser && !duplicate && target == &source)
        return;
    auto graph = activeChain.editableGraph();
    if (!browser && !duplicate)
    {
        const auto from = graph.find(Kind::effect, unsigned(slot));
        graph.erase(from, from + 1);
    }
    unsigned at = graph.size;
    if (target && target != &source)
    {
        at = extraPort == PathGraph::maxPaths ? graph.find(Kind::effect, unsigned(target->slot()))
                                              : graph.find(extraKind, extraPort);
        if (target->getLocalPoint(this, details.localPosition).x > target->getWidth() / 2)
            ++at;
    }
    else if (port >= 0)
        at = graph.endOfPath(graph.find(Kind::path, unsigned(port)));
    else if (details.localPosition.x < lane.getCentreX())
        at = 0;
    if (!graph.insert(at, Kind::effect, unsigned(slot)) || !apply(graph))
        return;
    if (duplicate)
        processor.copySlotSettings(source.slot());
    if (browser)
    {
        processor.setEffectEnabled(slot, true);
        chooseModel(slot);
    }
    if (onSelect)
        onSelect(slot);
}
} // namespace cyfrin::ui
