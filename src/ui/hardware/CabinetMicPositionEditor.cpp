#include "ui/hardware/CabinetMicPositionEditor.h"

#include "ui/theme/StudioTheme.h"

namespace cyfrin::ui
{
CabinetMicPositionEditor::CabinetMicPositionEditor(CabinetModel model, CabinetMicrophone microphone,
                                                   CabinetMicAdjustment adjustment)
{
    setTitle("Cabinet microphone position");
    nominalDepthMm = juce::roundToInt(1000.0 * cabinetMicPlacement(model, microphone).depth);
    const auto [nearest, farthest] = cabinetMicDepthRange(microphone);
    addField(lateral, "Offset", -maximumMicLateralMm * 0.1, maximumMicLateralMm * 0.1, 0.1, " cm",
             adjustment.lateralMm * 0.1);
    lateral.slider.setTooltip("Sideways offset from the selected position. Positive moves left.");
    addField(distance, "Distance", nearest * 0.1, farthest * 0.1, 0.1, " cm",
             (nominalDepthMm + adjustment.depthMm) * 0.1);
    distance.slider.setTooltip("Distance from the cabinet baffle.");
    const auto directional = cabinetMicHasAngle(microphone);
    if (directional)
    {
        addField(angle, "Aim offset", -maximumMicAngleDegrees, maximumMicAngleDegrees, 1.0,
                 String::fromUTF8("°"), adjustment.angleDegrees);
        angle.slider.setTooltip("Horizontal angle relative to the selected position's original aim.");
    }
    setSize(280, directional ? 145 : 113);
    addAndMakeVisible(reset);
    addAndMakeVisible(apply);
    reset.setTitle("Restore this microphone's selected position");
    reset.onClick = [this]
    {
        lateral.slider.setValue(0.0);
        distance.slider.setValue(nominalDepthMm * 0.1);
        angle.slider.setValue(0.0);
    };
    apply.setTitle("Apply microphone position");
    apply.onClick = [this]
    {
        if (onApply)
            onApply({ juce::roundToInt(lateral.slider.getValue() * 10.0),
                      juce::roundToInt(distance.slider.getValue() * 10.0) - nominalDepthMm,
                      juce::roundToInt(angle.slider.getValue()) });
    };
}

void CabinetMicPositionEditor::addField(Field& field, const char* name, double minimum, double maximum, double step,
                                        const String& suffix, double value)
{
    field.label.setText(name, juce::dontSendNotification);
    field.label.setFont(font(13.0f));
    field.label.setColour(juce::Label::textColourId, secondary);
    addAndMakeVisible(field.label);
    field.slider.setTitle("Microphone " + String(name).toLowerCase());
    field.slider.setSliderStyle(juce::Slider::LinearHorizontal);
    field.slider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 70, 22);
    field.slider.setRange(minimum, maximum, step);
    field.slider.setTextValueSuffix(suffix);
    field.slider.setValue(value, juce::dontSendNotification);
    addAndMakeVisible(field.slider);
}

void CabinetMicPositionEditor::resized()
{
    auto area = getLocalBounds().reduced(8);
    for (auto* field : { &lateral, &distance, &angle })
    {
        if (field->slider.getParentComponent() == nullptr)
            continue;
        auto row = area.removeFromTop(32);
        field->label.setBounds(row.removeFromLeft(68));
        field->slider.setBounds(row);
    }
    area.removeFromTop(4);
    apply.setBounds(area.removeFromRight(72));
    area.removeFromRight(6);
    reset.setBounds(area.removeFromRight(72));
}
} // namespace cyfrin::ui
