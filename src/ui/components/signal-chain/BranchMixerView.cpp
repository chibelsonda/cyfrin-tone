#include "ui/components/signal-chain/BranchMixerView.h"

#include "apps/plugin/Processor.h"
#include "ui/theme/StudioTheme.h"

#include <utility>

namespace cyfrin::ui
{
BranchMixerView::Strip::Strip(Processor& processor, const std::array<Param, 3>& controls, String branch)
    : name(std::move(branch))
{
    const auto [levelId, panId, muteId] = controls;
    const auto attachSlider = [&](juce::Slider& slider, Param id)
    {
        const auto& parameter = parameters[index(id)];
        slider.setTitle(parameter.name);
        slider.setSliderStyle(juce::Slider::LinearHorizontal);
        slider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 62, 20);
        slider.setDoubleClickReturnValue(true, parameter.initial);
        slider.setColour(juce::Slider::trackColourId, accent.withAlpha(0.6f));
        slider.setColour(juce::Slider::thumbColourId, accent);
        slider.setColour(juce::Slider::backgroundColourId, border);
        addAndMakeVisible(slider);
        return std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(processor.automation(), parameter.id, slider);
    };
    level.setTooltip("Set " + name + " level before the Blend control");
    pan.setTooltip("Balance " + name + " between the left and right outputs");
    levelLink = attachSlider(level, levelId);
    panLink = attachSlider(pan, panId);
    level.setTextValueSuffix(" " + String(parameters[index(levelId)].unit));
    mute.setTitle("Mute " + name);
    mute.setClickingTogglesState(true);
    addAndMakeVisible(mute);
    muteLink = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
        processor.automation(), parameters[index(muteId)].id, mute);
}

void BranchMixerView::Strip::paint(Graphics& graphics)
{
    drawPanel(graphics, getLocalBounds());
    auto area = getLocalBounds().reduced(10, 7);
    drawText(graphics, name, area.removeFromTop(26), 14, foreground, juce::Justification::centredLeft, true);
    area.removeFromTop(6);
    drawText(graphics, "Level", area.removeFromTop(34).removeFromLeft(44), 12, secondary);
    drawText(graphics, "Pan", area.removeFromTop(34).removeFromLeft(44), 12, secondary);
}

void BranchMixerView::Strip::resized()
{
    auto area = getLocalBounds().reduced(10, 7);
    area.removeFromTop(32);
    level.setBounds(area.removeFromTop(34).withTrimmedLeft(45));
    pan.setBounds(area.removeFromTop(34).withTrimmedLeft(45));
    area.removeFromTop(5);
    mute.setBounds(area.removeFromTop(28).removeFromLeft(68));
}

BranchMixerView::BranchMixerView(Processor& processor)
    : branchA(processor, branchMixerControls[0], "Branch A"), branchB(processor, branchMixerControls[1], "Branch B")
{
    setTitle("Branch mixer");
    addAndMakeVisible(branchA);
    addAndMakeVisible(branchB);
    setSize(424, 196);
}

void BranchMixerView::paint(Graphics& graphics)
{
    graphics.fillAll(background);
    drawText(graphics, "Branch Mixer", getLocalBounds().reduced(12, 6).removeFromTop(25),
             17, foreground, juce::Justification::centredLeft, true);
}

void BranchMixerView::resized()
{
    auto area = getLocalBounds().reduced(8, 8).withTrimmedTop(26);
    branchA.setBounds(area.removeFromLeft((area.getWidth() - 6) / 2));
    area.removeFromLeft(6);
    branchB.setBounds(area);
}
} // namespace cyfrin::ui
