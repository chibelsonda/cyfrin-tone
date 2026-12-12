#include "ui/hardware/CabinetPanel.h"

#include "apps/plugin/Processor.h"
#include "ui/hardware/StudioDevices.h"
#include "ui/theme/StudioTheme.h"

#include <utility>

namespace cyfrin::ui
{
CabinetPanel::CabinetPanel(Processor& owner)
    : processor(owner), lowCut(parameters[index(Param::cabLowCut)]),
      highCut(parameters[index(Param::cabHighCut)]), image(hardwareImage("cabinet_png"))
{
    for (auto* knob : { &lowCut, &highCut })
    {
        addAndMakeVisible(knob->title);
        addAndMakeVisible(knob->slider);
        knob->slider.setTextValueSuffix(" Hz");
    }

    status.setTitle("Current cabinet impulse response");
    status.setColour(juce::Label::textColourId, secondary);
    status.setFont(font(12.0f));
    status.setMinimumHorizontalScale(0.8f);
    addAndMakeVisible(status);

    enable.setClickingTogglesState(true);
    addAndMakeVisible(enable);
    impulse.setTitle("Select cabinet model or import a WAV impulse response");
    impulse.onClick = [this] { if (onAssetMenu) onAssetMenu(slot, impulse); };
    addAndMakeVisible(impulse);
    show(Slot::cabinet);
}

void CabinetPanel::show(Slot next)
{
    if (next == slot || effectOf(next) != Effect::cabinet)
        return;
    slot = next;
    setTitle(slotTitle(slot));
    enable.setTitle("Enable or bypass " + slotTitle(slot));
    auto& automation = processor.automation();
    for (const auto& [knob, parameter] : { std::pair { &lowCut, Param::cabLowCut },
                                         std::pair { &highCut, Param::cabHighCut } })
    {
        knob->attachment.reset();
        knob->attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
            automation, Processor::parameterId(slot, parameter), knob->slider);
    }
    enableLink.reset();
    enableLink = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
        automation, Processor::parameterId(slot, Param::cabOn), enable);
    refresh();
    repaint();
}

void CabinetPanel::setSelected(bool shouldHighlight)
{
    if (selected != shouldHighlight)
    {
        selected = shouldHighlight;
        repaint();
    }
}

void CabinetPanel::refresh()
{
    const auto asset = processor.assetStatus(slot);
    if (status.getText() != asset.message)
    {
        status.setText(asset.message, juce::dontSendNotification);
        status.setTooltip(asset.message);
    }
    if (shownModel != asset.cabinet || showingCustom != asset.custom)
    {
        shownModel = asset.cabinet;
        showingCustom = asset.custom;
        const auto id = String(cabinetDevices[index(shownModel)].assetId) + "_png";
        image = showingCustom ? juce::Image() : hardwareImage(id.toRawUTF8());
        repaint(preview);
    }
    if (const auto enabled = enable.getToggleState(); active != enabled)
    {
        active = enabled;
        enable.setButtonText(active ? "Enabled" : "Bypassed");
        repaint(preview);
    }
}

void CabinetPanel::paint(Graphics& graphics)
{
    drawPanel(graphics, getLocalBounds());
    if (selected)
        drawOutline(graphics, getLocalBounds().toFloat(), panelRadius, accent.withAlpha(0.75f));

    drawText(graphics, slotTitle(slot), getLocalBounds().reduced(12, 5).removeFromTop(28).removeFromLeft(89),
             15.0f, foreground, juce::Justification::centredLeft, true);

    drawHardwareBackdrop(graphics, preview.toFloat());
    if (image.isValid())
    {
        const Graphics::ScopedSaveState scoped(graphics);
        graphics.reduceClipRegion(preview.reduced(1));
        graphics.setOpacity(active ? 1.0f : 0.58f);
        const auto fillPreview = shownModel == CabinetModel::foundry;
        const auto placement = fillPreview
            ? juce::RectanglePlacement::fillDestination | juce::RectanglePlacement::xMid | juce::RectanglePlacement::yTop
            : juce::RectanglePlacement::centred;
        graphics.drawImage(image, preview.toFloat().reduced(fillPreview ? 0.0f : 5.0f), placement);
    }
}

void CabinetPanel::resized()
{
    auto body = getLocalBounds().reduced(7, 6);
    auto header = body.removeFromTop(28);
    header.removeFromLeft(91);
    enable.setBounds(header.removeFromRight(84).reduced(0, 1));
    header.removeFromRight(5);
    impulse.setBounds(header.removeFromRight(42).reduced(0, 1));
    status.setBounds(header.reduced(3, 0));
    body.removeFromTop(5);

    preview = body.removeFromLeft(body.getWidth() * 56 / 100);
    body.removeFromLeft(6);
    lowBay = body.removeFromLeft((body.getWidth() - 6) / 2);
    body.removeFromLeft(6);
    highBay = body;
    for (const auto [control, bounds] : { std::pair { &lowCut, lowBay }, std::pair { &highCut, highBay } })
        control->place(bounds.withSizeKeepingCentre(juce::jmin(bounds.getWidth() - 4, 94),
                                                    juce::jmin(bounds.getHeight() - 8, 114)));
}
} // namespace cyfrin::ui
