#include "ui/components/SignalChain.h"

#include "features/presets/EffectPreset.h"
#include "apps/plugin/Processor.h"
#include "ui/components/BranchMixerView.h"
#include "ui/controls/MidiSwitchMenu.h"
#include "ui/theme/StudioTheme.h"

#include <algorithm>

namespace cyfrin::ui
{
namespace
{
constexpr int branchGutter = 24;

void drawEndpoint(Graphics& graphics, Rectangle<int> bounds, const char* name)
{
    graphics.setColour(raised);
    graphics.fillRoundedRectangle(bounds.toFloat(), controlRadius);
    drawText(graphics, name, bounds, 11, secondary, juce::Justification::centred);
}
} // namespace

SignalChain::SignalChain(Processor& owner) : processor(owner), aby(owner),
    blendAttachment(owner.automation(), parameters[index(Param::branchBlend)].id, blend)
{
    orderedTiles.reserve(slotCount);
    scroller.setViewedComponent(&laneContent, false);
    scroller.setScrollBarsShown(false, true);
    scroller.setScrollBarThickness(6);
    addAndMakeVisible(scroller);
    for (const auto slot : defaultRackOrder)
    {
        auto& tile = tiles[index(slot)];
        tile = std::make_unique<GearTile>(slot, GearTile::Style::chain);
        auto* component = tile.get();
        tile->onClick = [this, slot] { if (onSelect) onSelect(slot); };
        tile->onDrag = [this, component](const juce::MouseEvent& event)
        {
            if (!isDragAndDropActive())
                startDragging("signal-chain", component, juce::ScaledImage(), false, nullptr, &event.source);
        };
        tile->onMenu = [this, component] { showActions(*component); };
        laneContent.addChildComponent(*tile);
    }
    add.setTitle("Add an effect to the end of the signal chain");
    add.onClick = [this]
    {
        refresh();
        auto menu = effectMenu(CatalogAction::append);
        menu.setLookAndFeel(&getLookAndFeel());
        menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&add).withDeletionCheck(*this));
    };
    addAndMakeVisible(add);
    parallel.onClick = [this]
    {
        if (activeChain.parallel.active())
            processor.joinRouting();
        else
        {
            const auto selected = std::find_if(orderedTiles.begin(), orderedTiles.end(),
                                               [](const GearTile* tile) { return tile->getToggleState(); });
            if (!orderedTiles.empty())
                processor.splitRoutingBefore((selected == orderedTiles.end() ? orderedTiles.front() : *selected)->slot());
        }
        refresh();
    };
    addAndMakeVisible(parallel);
    parallel.setTitle("Split before the selected effect");
    mixer.setTitle("Open the parallel branch mixer");
    mixer.setTooltip("Adjust level, pan, and mute for each branch");
    mixer.onClick = [this] { showMixer(); };
    addChildComponent(mixer);
    blend.setTitle("Parallel branch B blend");
    blend.setTooltip("Balance branches A and B in Y mode. 0% is A, 100% is B.");
    blend.setTextValueSuffix("% B");
    blend.setTextBoxStyle(juce::Slider::TextBoxRight, false, 54, 18);
    blend.setColour(juce::Slider::trackColourId, accent.withAlpha(0.6f));
    blend.setColour(juce::Slider::thumbColourId, accent);
    blend.setColour(juce::Slider::backgroundColourId, border);
    addChildComponent(blend);
    aby.onModeChange = [this](AbyMode mode) { blend.setEnabled(mode == AbyMode::both); };
    blend.setEnabled(aby.mode() == AbyMode::both);
    addChildComponent(aby);
    undo.setTitle("Undo signal-chain edit");
    redo.setTitle("Redo signal-chain edit");
    undo.onClick = [this] { processor.undoRouting(); refresh(); };
    redo.onClick = [this] { processor.redoRouting(); refresh(); };
    addAndMakeVisible(undo);
    addAndMakeVisible(redo);
    refresh();
    resized();
}

SignalChain::~SignalChain() = default;

void SignalChain::refresh()
{
    const auto [chain, canUndo, canRedo] = processor.routingState();
    undo.setEnabled(canUndo);
    redo.setEnabled(canRedo);
    add.setEnabled((chain.included & primarySlotMask) != primarySlotMask);
    parallel.setEnabled(chain.included != 0);
    if (activeChain != chain)
    {
        const auto changedLayout = activeChain.parallel.active() != chain.parallel.active();
        highlight(nullptr);
        activeChain = chain;
        const auto split = activeChain.parallel.active();
        parallel.setButtonText(split ? "Join" : "Split");
        parallel.setTitle(split ? "Return to a serial chain" : "Split before the selected effect");
        blend.setVisible(split);
        mixer.setVisible(split);
        aby.setVisible(split);
        if (!split && mixerPopup != nullptr)
            mixerPopup->dismiss();
        if (changedLayout && onLayoutChange)
            onLayoutChange();
        else
            resized();
        repaint();
    }
}

void SignalChain::showMixer()
{
    auto* parent = getParentComponent();
    if (parent == nullptr || !activeChain.parallel.active() || (mixerPopup && mixerPopup->isVisible()))
        return;

    mixerPopup.reset();
    if (!mixerPanel)
        mixerPanel = std::make_unique<BranchMixerView>(processor);
    mixerPopup = std::make_unique<juce::CallOutBox>(*mixerPanel, parent->getLocalArea(&mixer, mixer.getLocalBounds()), parent);
    mixerPopup->enterModalState();
}

void SignalChain::visibilityChanged()
{
    if (!isVisible() && mixerPopup != nullptr)
        mixerPopup->dismiss();
}

int SignalChain::preferredHeight(bool compact) const noexcept
{
    return activeChain.parallel.active() ? (compact ? 139 : 166) : (compact ? 79 : 105);
}

bool SignalChain::isInterestedInDragSource(const SourceDetails& details)
{
    const auto* source = dynamic_cast<GearTile*>(details.sourceComponent.get());
    return source != nullptr && source->getParentComponent() == &laneContent;
}

void SignalChain::highlight(GearTile* tile, std::optional<ChainSection> section)
{
    if (dropTarget != tile || dropBranch != section)
    {
        dropTarget = tile;
        dropBranch = section;
        repaint();
    }
}

GearTile* SignalChain::tileAt(juce::Point<int> point) const
{
    if (orderedTiles.empty() || !lane.contains(point))
        return nullptr;
    const auto position = laneContent.getLocalPoint(this, point);
    if (!laneContent.getLocalBounds().contains(position))
        return nullptr;
    if (activeChain.parallel.active())
    {
        const auto target = std::find_if(orderedTiles.begin(), orderedTiles.end(), [position](const GearTile* tile)
        {
            return tile->getBounds().contains(position);
        });
        return target != orderedTiles.end() ? *target : nullptr;
    }
    const auto index = position.x * static_cast<int>(orderedTiles.size()) / laneContent.getWidth();
    return orderedTiles[static_cast<std::size_t>(index)];
}

std::optional<ChainSection> SignalChain::emptyBranchAt(juce::Point<int> point) const
{
    const auto& split = activeChain.parallel;
    if (!split.active() || !lane.contains(point))
        return {};
    const auto position = laneContent.getLocalPoint(this, point);
    if (split.branchA == 0 && emptyBranchBounds(ChainSection::branchA).contains(position))
        return ChainSection::branchA;
    if (split.branchB == 0 && emptyBranchBounds(ChainSection::branchB).contains(position))
        return ChainSection::branchB;
    return {};
}

void SignalChain::itemDragMove(const SourceDetails& details)
{
    const auto position = scroller.getLocalPoint(this, details.localPosition);
    if (lane.contains(details.localPosition))
        scroller.autoScroll(position.x, position.y, 24, 12);
    auto* target = tileAt(details.localPosition);
    highlight(target == details.sourceComponent.get() ? nullptr : target, emptyBranchAt(details.localPosition));
}

void SignalChain::itemDragExit(const SourceDetails&)
{
    highlight(nullptr);
}

void SignalChain::itemDropped(const SourceDetails& details)
{
    highlight(nullptr);
    const auto* source = dynamic_cast<GearTile*>(details.sourceComponent.get());
    const auto* target = tileAt(details.localPosition);
    if (source == nullptr)
        return;
    if (target != nullptr && source != target)
        move(source->slot(), target->slot());
    else if (const auto section = emptyBranchAt(details.localPosition))
    {
        processor.moveEffectToSection(source->slot(), *section);
        refresh();
    }
}

void SignalChain::move(Slot source, Slot target)
{
    processor.moveEffect(source, target);
    refresh();
}

GearTile* SignalChain::adjacentTile(Slot source, int delta) const
{
    for (std::size_t i = 0; i < orderedTiles.size(); ++i)
    {
        if (orderedTiles[i]->slot() != source)
            continue;
        const auto index = static_cast<int>(i) + delta;
        if (juce::isPositiveAndBelow(index, static_cast<int>(orderedTiles.size()))
            && activeChain.parallel.at(i) == activeChain.parallel.at(static_cast<std::size_t>(index)))
            return orderedTiles[static_cast<std::size_t>(index)];
        break;
    }
    return nullptr;
}

void SignalChain::setAmpModel(Slot slot, AmpModel model)
{
    tiles[index(slot)]->setAmpModel(model);
}

void SignalChain::setCabinetModel(Slot slot, CabinetModel model, bool custom)
{
    tiles[index(slot)]->setCabinetModel(model, custom);
}

juce::PopupMenu SignalChain::effectMenu(CatalogAction action, Slot anchor)
{
    juce::PopupMenu menu;
    std::array<juce::PopupMenu, deviceCategoryNames.size()> categories;
    const juce::Component::SafePointer<SignalChain> safe(this);
    for (const auto& device : studioDevices)
    {
        const auto effect = primarySlot(device.effect);
        if (activeChain.contains(effect))
            continue;
        const auto& displayed = studioDevice(effect, device.effect == Effect::amp ? processor.ampModel(effect) : AmpModel::vesper);
        const auto text = String(displayed.title) + juce::String::fromUTF8(" · ") + displayed.gearDescription;
        categories[index(device.category)].addItem(text, [safe, action, anchor, effect]
        {
            if (safe == nullptr)
                return;
            auto& processor = safe->processor;
            const auto placement = action == CatalogAction::insertBefore ? SignalRouting::Placement::before
                                                                        : SignalRouting::Placement::after;
            const auto changed = action == CatalogAction::replace ? processor.replaceEffect(anchor, effect)
                                                                 : processor.insertEffect(effect, anchor, placement);
            safe->refresh();
            if (changed && safe->onSelect)
                safe->onSelect(effect);
        });
    }
    for (std::size_t i = 0; i < categories.size(); ++i)
        if (categories[i].getNumItems() > 0)
            menu.addSubMenu(deviceCategoryNames[i], categories[i]);
    return menu;
}

juce::PopupMenu SignalChain::settingsMenu(Slot effect)
{
    juce::PopupMenu menu;
    const juce::Component::SafePointer<SignalChain> safe(this);
    menu.addItem("Copy settings", [safe, effect]
    {
        if (safe == nullptr)
            return;
        const auto settings = safe->processor.exportEffectPreset(effect);
        if (!settings.empty())
            juce::SystemClipboard::copyTextToClipboard(String::fromUTF8(settings.data(), static_cast<int>(settings.size())));
    });
    menu.addItem("Paste settings", [safe, effect]
    {
        if (safe == nullptr)
            return;
        const auto text = juce::SystemClipboard::getTextFromClipboard();
        const auto size = text.getNumBytesAsUTF8();
        if (size <= effectPresetByteLimit
            && safe->processor.importEffectPreset(effect, { text.toRawUTF8(), size }))
            return;
        juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon, "Unable to paste settings",
            "Copy Cyfrin Tone settings from the same effect type, then paste them into an installed module.",
            {}, safe.getComponent());
    });
    menu.addSeparator();
    menu.addItem(juce::String::fromUTF8("Save effect preset…"), [safe, effect]
    {
        if (safe != nullptr && safe->onEffectPresetFile)
            safe->onEffectPresetFile(effect, true);
    });
    menu.addItem(juce::String::fromUTF8("Load effect preset…"), [safe, effect]
    {
        if (safe != nullptr && safe->onEffectPresetFile)
            safe->onEffectPresetFile(effect, false);
    });
    return menu;
}

void SignalChain::showActions(GearTile& tile)
{
    refresh();
    const auto effect = tile.slot();
    const juce::Component::SafePointer<SignalChain> safe(this);
    juce::PopupMenu menu;
    menu.setLookAndFeel(&getLookAndFeel());
    const auto moveAction = [safe, effect](int delta)
    {
        if (safe == nullptr)
            return;
        safe->refresh();
        if (const auto* target = safe->adjacentTile(effect, delta))
            safe->move(effect, target->slot());
    };
    menu.addItem("Move earlier", adjacentTile(effect, -1) != nullptr, false, [moveAction] { moveAction(-1); });
    menu.addItem("Move later", adjacentTile(effect, 1) != nullptr, false, [moveAction] { moveAction(1); });
    if (activeChain.parallel.active())
    {
        juce::PopupMenu sections;
        const auto current = activeChain.parallel.at(activeChain.visiblePosition(effect));
        const auto addSection = [&sections, current, safe, effect](const char* label, ChainSection destination)
        {
            sections.addItem(label, current != destination, current == destination, [safe, effect, destination]
            {
                if (safe != nullptr)
                {
                    safe->processor.moveEffectToSection(effect, destination);
                    safe->refresh();
                }
            });
        };
        addSection("Before split", ChainSection::before);
        addSection("Branch A", ChainSection::branchA);
        addSection("Branch B", ChainSection::branchB);
        addSection("After join", ChainSection::after);
        menu.addSubMenu("Move to", sections);
    }
    else
        menu.addItem("Split before this effect", [safe, effect]
        {
            if (safe != nullptr)
            {
                safe->processor.splitRoutingBefore(effect);
                safe->refresh();
            }
        });
    menu.addSeparator();
    menu.addSubMenu("Insert before", effectMenu(CatalogAction::insertBefore, effect));
    menu.addSubMenu("Insert after", effectMenu(CatalogAction::insertAfter, effect));
    menu.addSubMenu("Replace with", effectMenu(CatalogAction::replace, effect));
    menu.addItem("Remove", [safe, effect]
    {
        if (safe != nullptr)
        {
            safe->processor.removeEffect(effect);
            safe->refresh();
        }
    });
    menu.addSeparator();
    menu.addItem(tile.isActive() ? "Bypass" : "Enable", [safe, effect, enabled = !tile.isActive()]
    {
        if (safe != nullptr)
            safe->processor.setEffectEnabled(effect, enabled);
    });
    if (auto* switches = processor.standaloneMidiSwitches())
    {
        addMidiLearnActions(menu, *switches, MidiSwitches::rackTarget(effect), *this);
        if (const auto expression = MidiSwitches::expressionTarget(effect); expression != MidiSwitches::Target::none)
        {
            juce::PopupMenu expressionMenu;
            addMidiLearnActions(expressionMenu, *switches, expression, *this);
            menu.addSubMenu("MIDI expression", expressionMenu);
        }
    }
    const auto copy = duplicateSlot(effectOf(effect));
    if (copy != Slot::count && copy != effect)
        menu.addItem("Duplicate", !activeChain.contains(copy), false, [safe, effect, copy]
        {
            if (safe != nullptr && safe->processor.duplicateEffect(effect))
            {
                safe->refresh();
                if (safe->onSelect)
                    safe->onSelect(copy);
            }
        });
    menu.addSubMenu("Settings", settingsMenu(effect));
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&tile).withDeletionCheck(*this));
}

void SignalChain::paint(Graphics& graphics)
{
    drawPanel(graphics, getLocalBounds());
    if (!aby.isVisible() || aby.getX() >= 78)
        drawText(graphics, "Signal chain", getLocalBounds().reduced(12, 5).removeFromTop(19), 11.0f, secondary);
    graphics.setColour(accent.withAlpha(0.6f));
    const auto y = input.getCentreY();
    if (!activeChain.parallel.active())
        graphics.drawHorizontalLine(y, static_cast<float>(input.getRight()), static_cast<float>(output.getX()));
    else if (blend.getX() - aby.getRight() >= 44)
        drawText(graphics, "Blend", blend.getBounds().translated(-42, 0).withWidth(40), 11.0f, secondary);
    drawEndpoint(graphics, input, "Input");
    drawEndpoint(graphics, output, "Output");
}

void SignalChain::paintLane(Graphics& graphics)
{
    const auto& split = activeChain.parallel;
    if (!split.active())
        return;

    const auto height = laneContent.getHeight();
    const auto width = laneContent.getWidth();
    const auto top = height / 4;
    const auto middle = height / 2;
    const auto bottom = height * 3 / 4;
    const auto x1 = static_cast<float>(splitX);
    const auto x2 = static_cast<float>(joinX);
    graphics.setColour(accent.withAlpha(0.65f));
    graphics.drawHorizontalLine(middle, 0.0f, x1);
    graphics.drawHorizontalLine(middle, x2, static_cast<float>(width));
    graphics.drawVerticalLine(splitX, static_cast<float>(top), static_cast<float>(bottom));
    graphics.drawVerticalLine(joinX, static_cast<float>(top), static_cast<float>(bottom));
    graphics.drawHorizontalLine(top, x1, x2);
    graphics.drawHorizontalLine(bottom, x1, x2);
    graphics.fillEllipse(x1 - 2.5f, static_cast<float>(middle) - 2.5f, 5.0f, 5.0f);
    graphics.fillEllipse(x2 - 2.5f, static_cast<float>(middle) - 2.5f, 5.0f, 5.0f);
    drawEndpoint(graphics, { splitX + 4, top - 9, 16, 18 }, "A");
    drawEndpoint(graphics, { splitX + 4, bottom - 9, 16, 18 }, "B");
    if (split.branchA == 0)
        drawEndpoint(graphics, emptyBranchBounds(ChainSection::branchA), "Dry");
    if (split.branchB == 0)
        drawEndpoint(graphics, emptyBranchBounds(ChainSection::branchB), "Dry");
}

juce::Rectangle<int> SignalChain::emptyBranchBounds(ChainSection section) const
{
    const auto y = section == ChainSection::branchA ? laneContent.getHeight() / 4 : laneContent.getHeight() * 3 / 4;
    const auto width = std::max(0, joinX - splitX - branchGutter);
    return juce::Rectangle<int>(splitX + branchGutter, y - 13, width, 26)
        .withSizeKeepingCentre(std::min(68, width), 26);
}

void SignalChain::paintOverChildren(Graphics& graphics)
{
    if (dropTarget == nullptr && !dropBranch)
        return;
    graphics.reduceClipRegion(lane);
    const auto target = dropTarget != nullptr ? getLocalArea(dropTarget, dropTarget->getLocalBounds())
                                              : getLocalArea(&laneContent, emptyBranchBounds(*dropBranch));
    const auto outline = target.toFloat().expanded(2.0f);
    graphics.setColour(accent);
    graphics.drawRoundedRectangle(outline, 7.0f, 1.5f);
}

void SignalChain::resized()
{
    lane = getLocalBounds().reduced(11, 6);
    auto header = lane.removeFromTop(19);
    redo.setBounds(header.removeFromRight(50));
    header.removeFromRight(4);
    undo.setBounds(header.removeFromRight(50));
    header.removeFromRight(7);
    add.setBounds(header.removeFromRight(82));
    header.removeFromRight(4);
    parallel.setBounds(header.removeFromRight(50));
    header.removeFromRight(7);
    mixer.setBounds(header.removeFromRight(54));
    if (auto* parent = getParentComponent(); parent != nullptr && mixerPopup && mixerPopup->isVisible())
        mixerPopup->updatePosition(parent->getLocalArea(&mixer, mixer.getLocalBounds()), parent->getLocalBounds());
    header.removeFromRight(6);
    blend.setBounds(header.removeFromRight(lane.getWidth() < 590 ? 110 : 135));
    if (header.getWidth() >= 220)
        header.removeFromLeft(76);
    aby.setBounds(header.removeFromLeft(104));
    lane.removeFromTop(3);
    const auto endpointWidth = lane.getWidth() < 585 ? 38 : 44;
    input = lane.removeFromLeft(endpointWidth).withSizeKeepingCentre(endpointWidth, 30);
    output = lane.removeFromRight(endpointWidth).withSizeKeepingCentre(endpointWidth, 30);
    scroller.setBounds(lane);
    orderedTiles.clear();
    for (const auto effect : activeChain.order)
    {
        auto& tile = *tiles[static_cast<std::size_t>(effect)];
        const auto included = activeChain.contains(effect);
        tile.setVisible(included);
        if (included)
            orderedTiles.push_back(&tile);
    }

    const auto& split = activeChain.parallel;
    const auto columns = orderedTiles.size() - std::min(split.branchA, split.branchB);
    const auto width = std::max(lane.getWidth(), static_cast<int>(columns) * (split.active() ? 74 : 64));
    const auto height = std::max(0, lane.getHeight() - (width > lane.getWidth() ? scroller.getScrollBarThickness() : 0));
    input.setCentre(input.getCentreX(), lane.getY() + height / 2);
    output.setCentre(output.getCentreX(), lane.getY() + height / 2);
    laneContent.setSize(width, height);
    layoutTiles(width, height);
    laneContent.repaint();
    revealSelection();
}

void SignalChain::layoutTiles(int width, int height)
{
    const auto count = orderedTiles.size();
    if (count == 0)
        return;

    const auto& split = activeChain.parallel;
    const auto shared = std::min(split.branchA, split.branchB);
    const auto columns = count - shared;
    const auto boundary = [width, columns](std::size_t column)
    {
        return static_cast<int>(column * static_cast<std::size_t>(width) / columns);
    };
    splitX = std::max(2, boundary(split.before));
    joinX = std::min(width - 2, boundary(split.join() - shared));
    const auto branchTileHeight = std::max(0, height / 2 - 6);
    const auto branchBoundary = [this, split](std::size_t column)
    {
        const auto left = splitX + branchGutter;
        const auto span = std::max(joinX - left, 0);
        return left + static_cast<int>((column - split.before) * static_cast<std::size_t>(span)
                                     / std::max(split.branchA, split.branchB));
    };
    for (std::size_t i = 0; i < count; ++i)
    {
        auto& tile = *orderedTiles[i];
        const auto section = split.at(i);
        auto column = i;
        auto tileHeight = height;
        auto y = 0;
        if (split.active())
        {
            tileHeight = branchTileHeight;
            switch (section)
            {
                case ChainSection::before: y = (height - tileHeight) / 2; break;
                case ChainSection::branchA: y = height / 4 - tileHeight / 2; break;
                case ChainSection::branchB:
                    column -= split.branchA;
                    y = 3 * height / 4 - tileHeight / 2;
                    break;
                case ChainSection::after:
                    column -= shared;
                    y = (height - tileHeight) / 2;
                    break;
            }
        }
        const auto inBranch = section == ChainSection::branchA || section == ChainSection::branchB;
        const auto left = inBranch ? branchBoundary(column) : boundary(column);
        const auto right = inBranch ? branchBoundary(column + 1) : boundary(column + 1);
        const auto bounds = Rectangle<int>(left, y, right - left, tileHeight);
        const auto tileWidth = std::clamp(bounds.getWidth() - 6, 0, 94);
        tile.setBounds(bounds.withSizeKeepingCentre(tileWidth, tileHeight));
        tile.setExplicitFocusOrder(static_cast<int>(i) + 1);
    }
}

void SignalChain::revealSelection()
{
    if (isDragAndDropActive())
        return;
    const auto selected = std::find_if(orderedTiles.begin(), orderedTiles.end(),
                                       [](const GearTile* tile) { return tile->getToggleState(); });
    if (selected == orderedTiles.end())
        return;
    const auto bounds = (*selected)->getBounds();
    const auto left = scroller.getViewPositionX();
    const auto width = scroller.getViewWidth();
    if (bounds.getX() < left)
        scroller.setViewPosition(bounds.getX(), 0);
    else if (bounds.getRight() > left + width)
        scroller.setViewPosition(bounds.getRight() - width, 0);
}

void SignalChain::setSelected(Slot slot)
{
    for (auto& tile : tiles)
        tile->setToggleState(slot == tile->slot(), juce::dontSendNotification);
    revealSelection();
}

void SignalChain::setActive(Slot slot, bool active)
{
    if (const auto position = index(slot); position < tiles.size())
        tiles[position]->setActive(active);
}
} // namespace cyfrin::ui
