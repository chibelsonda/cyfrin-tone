#include "ui/hardware/CabinetPanel.h"

#include "apps/plugin/Processor.h"
#include "features/cabinets/CabinetGeometry.h"
#include "ui/hardware/CabinetMicPositionEditor.h"
#include "ui/hardware/StudioDevices.h"
#include "ui/theme/StudioTheme.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <utility>

namespace cyfrin::ui
{
namespace
{
constexpr int blendOff = 1;
constexpr auto addMicLabel = "Add second mic";
constexpr int positionRailWidth = 86;

struct MicrophonePresentation
{
    const char* assetId;
    const char* tooltip;
};

constexpr std::array microphonePresentation {
    MicrophonePresentation { nullptr, "Select a modeled microphone for this cabinet" },
    MicrophonePresentation { "coil_d1_crossbeam", "Coil D1 angled, 8.5 cm from the baffle and aimed at the speaker center" },
    MicrophonePresentation { "coil_d1_on_axis_crossbeam", "Coil D1 on-axis, 8.5 cm from the baffle" },
    MicrophonePresentation { "weft_r1_crossbeam", "Weft R1 figure-eight ribbon, angled at 18 cm" },
    MicrophonePresentation { "folio_c1_crossbeam", "Folio C1 cardioid condenser, angled at 18 cm" },
    MicrophonePresentation { "room_41_crossbeam", "Room 41 omnidirectional mic, 1.10 m from the baffle with early room reflections" },
    MicrophonePresentation { "coil_d1_25cm_crossbeam", "Coil D1 on-axis, 25 cm from the baffle" },
    MicrophonePresentation { "coil_d1_25cm_edge_crossbeam", "Coil D1 toward the cone edge, 25 cm from the baffle" }
};

CabinetMicrophone sourceMic(CabinetMicrophone position) noexcept
{
    switch (position)
    {
        case CabinetMicrophone::weftR1OnAxis: return CabinetMicrophone::weftR1;
        case CabinetMicrophone::folioC1OnAxis: return CabinetMicrophone::folioC1;
        case CabinetMicrophone::room41Centered: return CabinetMicrophone::room41;
        default: return position;
    }
}

const char* micTooltip(CabinetMicrophone position) noexcept
{
    switch (position)
    {
        case CabinetMicrophone::weftR1OnAxis: return "Weft R1 directly in front of the speaker, 18 cm from the baffle";
        case CabinetMicrophone::folioC1OnAxis: return "Folio C1 directly in front of the speaker, 18 cm from the baffle";
        case CabinetMicrophone::room41Centered: return "Room 41 centered, 1.10 m from the baffle";
        default: return microphonePresentation[index(position)].tooltip;
    }
}

struct PositionGroup
{
    const char* distance;
    std::array<CabinetMicrophone, 2> positions;
};

constexpr std::array positionGroups {
    PositionGroup { "8.5 cm", { CabinetMicrophone::coilD1OnAxis, CabinetMicrophone::coilD1 } },
    PositionGroup { "25 cm", { CabinetMicrophone::coilD1EdgeAt25cm, CabinetMicrophone::coilD1At25cm } },
    PositionGroup { nullptr, { CabinetMicrophone::weftR1OnAxis, CabinetMicrophone::weftR1 } },
    PositionGroup { nullptr, { CabinetMicrophone::folioC1, CabinetMicrophone::folioC1OnAxis } },
    PositionGroup { nullptr, { CabinetMicrophone::room41, CabinetMicrophone::room41Centered } }
};

const PositionGroup* positionGroup(std::optional<CabinetMicrophone> microphone)
{
    if (!microphone)
        return nullptr;
    const auto found = std::ranges::find_if(positionGroups, [position = *microphone](const auto& group)
    {
        return std::ranges::find(group.positions, position) != group.positions.end();
    });
    return found != positionGroups.end() ? &*found : nullptr;
}

struct Capsule
{
    juce::Point<float> centre;
    float diameter = 0.0f;
    float aspect = 0.0f;
};

/// Map the physical speaker grid into the full PNG, including its transparent margins.
/// Foot centres and the contact line are fractions of source width and height respectively.
struct CabinetProjection
{
    juce::Point<float> origin;
    float horizontalScale, verticalScale;
    HardwareFootprint feet;
};

// The two scale factors are image units per metre of speaker spacing. The last
// three values follow the rubber feet on the lowest opaque rows of each image.
constexpr std::array cabinetProjections {
    CabinetProjection { { 0.52f, 0.67f }, 1.0f, 1.20f, { 0.142f, 0.853f, 0.976f } },
    CabinetProjection { { 0.50f, 0.526f }, 0.755f, 0.427f, { 0.189f, 0.811f, 0.963f } },
    CabinetProjection { { 0.50f, 0.584f }, 1.20f, 1.46f, { 0.152f, 0.848f, 0.953f } },
    CabinetProjection { { 0.50f, 0.567f }, 1.138f, 1.96f, { 0.163f, 0.838f, 0.960f } },
    CabinetProjection { { 0.50f, 0.522f }, 1.448f, 1.123f, { 0.210f, 0.788f, 0.963f } },
    CabinetProjection { { 0.50f, 0.607f }, 1.37f, 1.52f, { 0.195f, 0.806f, 0.967f } },
    CabinetProjection { { 0.554f, 0.552f }, 1.23f, 1.62f, { 0.192f, 0.797f, 0.954f } },
    CabinetProjection { { 0.50f, 0.521f }, 1.1893f, 1.266f, { 0.176f, 0.823f, 0.965f } },
    CabinetProjection { { 0.50f, 0.50f }, 1.20f, 1.16f, { 0.120f, 0.879f, 0.986f } }
};
static_assert(cabinetProjections.size() == cabinetModels.size());

const Capsule& capsule(CabinetMicrophone microphone)
{
    static const auto anchors = []
    {
        std::array<Capsule, microphonePresentation.size()> result {};
        const auto hardware = hardwareManifest().getProperty("hardware", {});
        if (const auto* entries = hardware.getArray())
        {
            for (const auto& entry : *entries)
            {
                const auto id = entry.getProperty("id", {}).toString();
                const auto found = std::ranges::find_if(microphonePresentation, [&id](const auto& presentation)
                {
                    return presentation.assetId != nullptr && id == presentation.assetId;
                });
                const auto anchor = entry.getProperty("capsule", {});
                if (found != microphonePresentation.end() && anchor.isObject())
                {
                    result[static_cast<std::size_t>(found - microphonePresentation.begin())] = {
                        { static_cast<float>(anchor.getProperty("x", 0.0)),
                          static_cast<float>(anchor.getProperty("y", 0.0)) },
                        static_cast<float>(anchor.getProperty("diameter", 0.0)),
                        static_cast<float>(entry.getProperty("height", 0.0))
                            / static_cast<float>(entry.getProperty("width", 1.0))
                    };
                }
            }
        }
        return result;
    }();
    return anchors[index(sourceMic(microphone))];
}

juce::Image microphoneOverlay(std::optional<CabinetMicrophone> microphone)
{
    const auto* id = microphone ? microphonePresentation[index(sourceMic(*microphone))].assetId : nullptr;
    return id == nullptr ? juce::Image{} : hardwareImage((String(id) + "_png").toRawUTF8());
}
} // namespace

CabinetPanel::CabinetPanel(Processor& owner)
    : processor(owner), lowCut(parameters[index(Param::cabLowCut)]),
      highCut(parameters[index(Param::cabHighCut)]), micBlend(parameters[index(Param::cabMicBlend)]),
      micDelay(parameters[index(Param::cabMicDelay)]), level(parameters[index(Param::cabLevel)]),
      pan(parameters[index(Param::cabPan)]), roomMix(parameters[index(Param::cabRoom)]),
      image(hardwareImage("cabinet_png"))
{
    for (auto* knob : { &lowCut, &highCut, &micBlend, &micDelay, &level, &pan, &roomMix })
    {
        knob->slider.getProperties().set("flatDial", true);
        addAndMakeVisible(knob->title);
        addAndMakeVisible(knob->slider);
    }
    lowCut.slider.setTextValueSuffix(" Hz");
    highCut.slider.setTextValueSuffix(" Hz");
    roomMix.slider.setTitle("Cabinet room ambience");
    roomMix.slider.setTextValueSuffix("%");
    roomMix.slider.setTooltip("Add modeled Room 41 reflections while keeping the selected microphone blend.");
    micBlend.slider.setTextValueSuffix("%");
    micBlend.slider.setTooltip("0% uses the first mic. 100% uses the second mic.");
    micBlend.show(false);
    micDelay.slider.setTextValueSuffix(" ms");
    micDelay.slider.setTooltip("Positive delays Mic 2. Negative delays Mic 1. Zero aligns their first arrivals.");
    micDelay.show(false);
    level.slider.setTitle("Cabinet output level");
    level.slider.setTooltip("Adjust this cabinet's output level. Double-click the knob to reset to 0 dB.");
    level.slider.setTextValueSuffix(" dB");
    level.slider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 62, 20);
    pan.slider.setTitle("Cabinet stereo pan");
    pan.slider.setTooltip("Place this cabinet in the stereo output. Double-click the knob to center it.");
    pan.slider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 53, 20);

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
    microphone.setTitle("First cabinet microphone");
    microphone.setTooltip(micTooltip(shownMicrophone));
    blendMicrophone.setTitle("Second cabinet microphone");
    blendMicrophone.setText(addMicLabel, juce::dontSendNotification);
    blendMicrophone.setTooltip("Add a second microphone to this cabinet");
    blendMicrophone.addItem("Off", blendOff);
    for (const auto& info : cabinetMicrophones)
    {
        const auto id = static_cast<int>(index(info.microphone)) + 1;
        microphone.addItem(info.name, id);
        blendMicrophone.addItem(info.name, id + blendOff);
    }
    microphone.onChange = [this]
    {
        const auto i = microphone.getSelectedItemIndex();
        if (i >= 0)
            processor.selectCabinetMicrophone(slot, cabinetMicrophones[static_cast<std::size_t>(i)].microphone);
    };
    addChildComponent(microphone);
    blendMicrophone.onChange = [this]
    {
        const auto id = blendMicrophone.getSelectedId();
        if (id == blendOff)
            processor.selectCabinetBlendMicrophone(slot, std::nullopt);
        else if (id > blendOff)
            processor.selectCabinetBlendMicrophone(slot, cabinetMicrophones[static_cast<std::size_t>(id - blendOff - 1)].microphone);
    };
    addChildComponent(blendMicrophone);
    invertMic.setTitle("Invert the second microphone's polarity");
    invertMic.setTooltip("Invert the second microphone's polarity");
    invertMic.setClickingTogglesState(true);
    addChildComponent(invertMic);
    distanceLabel.setText("Distance", juce::dontSendNotification);
    distanceLabel.setFont(font(12.0f));
    distanceLabel.setColour(juce::Label::textColourId, secondary);
    distanceLabel.setJustificationType(juce::Justification::centred);
    distanceLabel.setInterceptsMouseClicks(false, false);
    addChildComponent(distanceLabel);
    distance.setTitle("Distance from the cabinet baffle");
    distance.setTooltip("Choose a Coil D1 starting distance. Use Position for finer adjustments.");
    for (std::size_t i = 0; i < positionGroups.size(); ++i)
        if (positionGroups[i].distance != nullptr)
            distance.addItem(positionGroups[i].distance, static_cast<int>(i + 1));
    distance.onChange = [this]
    {
        const auto previous = shownPosition(positionMic);
        const auto group = distance.getSelectedItemIndex();
        if (previous && juce::isPositiveAndBelow(group, distance.getNumItems()))
        {
            const auto x = capsuleBounds(*previous, shownAdjustment(positionMic)).getCentreX();
            const auto& positions = positionGroups[static_cast<std::size_t>(group)].positions;
            const auto nearest = std::ranges::min_element(positions, {}, [this, x](CabinetMicrophone position)
            {
                return std::abs(x - capsuleBounds(position).getCentreX());
            });
            selectPosition(positionMic, *previous, *nearest);
        }
    };
    addChildComponent(distance);
    positionTarget.setTitle("Microphone to position");
    positionTarget.setTooltip("Choose which capsule to drag when the microphones overlap");
    positionTarget.addItem("Mic 1", 1);
    positionTarget.addItem("Mic 2", 2);
    positionTarget.onChange = [this]
    {
        positionMic = positionTarget.getSelectedId() == 2 ? Mic::second : Mic::first;
        refreshPositionControls();
        repaint(preview);
    };
    addChildComponent(positionTarget);
    precisePosition.setTitle("Fine microphone placement");
    precisePosition.setTooltip("Set the selected microphone's offset, distance, and aim.");
    precisePosition.onClick = [this] { openPositionEditor(); };
    addChildComponent(precisePosition);
    show(Slot::cabinet);
}

CabinetPanel::~CabinetPanel() = default;

void CabinetPanel::show(Slot next)
{
    if (next == slot || effectOf(next) != Effect::cabinet)
        return;
    micDrag.reset();
    if (positionPopup)
        positionPopup->dismiss();
    positionMic = Mic::first;
    slot = next;
    setTitle(slotTitle(slot));
    enable.setTitle("Enable or bypass " + slotTitle(slot));
    auto& automation = processor.automation();
    for (const auto& [knob, parameter] : { std::pair { &lowCut, Param::cabLowCut },
                                         std::pair { &highCut, Param::cabHighCut },
                                         std::pair { &micBlend, Param::cabMicBlend },
                                         std::pair { &micDelay, Param::cabMicDelay },
                                         std::pair { &level, Param::cabLevel },
                                         std::pair { &pan, Param::cabPan },
                                         std::pair { &roomMix, Param::cabRoom } })
    {
        knob->attachment.reset();
        knob->attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
            automation, Processor::parameterId(slot, parameter), knob->slider);
    }
    enableLink.reset();
    enableLink = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
        automation, Processor::parameterId(slot, Param::cabOn), enable);
    invertMicLink.reset();
    invertMicLink = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
        automation, Processor::parameterId(slot, Param::cabMicInvert), invertMic);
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
    loadingMic = asset.loading;
    const auto showMicrophone = !asset.custom;
    if (microphone.isVisible() != showMicrophone || roomMix.slider.isVisible() != showMicrophone)
    {
        microphone.setVisible(showMicrophone);
        blendMicrophone.setVisible(showMicrophone);
        roomMix.show(showMicrophone);
        resized();
        repaint();
    }
    if (showMicrophone)
    {
        microphone.setEnabled(!asset.loading);
        microphone.setSelectedId(static_cast<int>(index(asset.microphone)) + 1, juce::dontSendNotification);
        blendMicrophone.setEnabled(!asset.loading);
        if (asset.blendMicrophone)
            blendMicrophone.setSelectedId(static_cast<int>(index(*asset.blendMicrophone)) + blendOff + 1,
                                          juce::dontSendNotification);
        else if (blendMicrophone.getText() != addMicLabel)
            blendMicrophone.setText(addMicLabel, juce::dontSendNotification);
    }
    const auto showBlend = showMicrophone && asset.blendMicrophone.has_value();
    const auto blendLayoutChanged = micDelay.slider.isVisible() != showBlend;
    micBlend.show(showBlend);
    micDelay.show(showBlend);
    invertMic.setVisible(showBlend);
    if (blendLayoutChanged)
    {
        resized();
        repaint();
    }
    if (shownMicrophone != asset.microphone || shownPrimaryAdjustment != asset.primaryAdjustment)
    {
        shownMicrophone = asset.microphone;
        shownPrimaryAdjustment = asset.primaryAdjustment;
        microphoneImage = microphoneOverlay(shownMicrophone);
        microphone.setTooltip(shownPrimaryAdjustment == CabinetMicAdjustment {} ? micTooltip(shownMicrophone)
                                                                               : "First mic with adjusted placement");
        repaint(preview);
    }
    if (shownBlendMicrophone != asset.blendMicrophone || shownSecondaryAdjustment != asset.secondaryAdjustment)
    {
        shownBlendMicrophone = asset.blendMicrophone;
        shownSecondaryAdjustment = asset.secondaryAdjustment;
        blendMicrophoneImage = microphoneOverlay(shownBlendMicrophone);
        blendMicrophone.setTooltip(!shownBlendMicrophone ? "Add a second microphone to this cabinet"
            : shownSecondaryAdjustment == CabinetMicAdjustment {} ? micTooltip(*shownBlendMicrophone)
                                                                  : "Second mic with adjusted placement");
        repaint(preview);
    }
    if (status.getText() != asset.message)
    {
        status.setText(asset.message, juce::dontSendNotification);
        status.setTooltip(asset.message);
    }
    if (shownModel != asset.cabinet || showingCustom != asset.custom)
    {
        micDrag.reset();
        if (positionPopup)
            positionPopup->dismiss();
        shownModel = asset.cabinet;
        showingCustom = asset.custom;
        const auto id = String(cabinetDevices[index(shownModel)].assetId) + "_png";
        image = showingCustom ? juce::Image() : hardwareImage(id.toRawUTF8());
        repaint(preview);
    }
    if (micDrag && (loadingMic || shownPosition(micDrag->target) != micDrag->microphone
                    || shownAdjustment(micDrag->target) != micDrag->original))
    {
        micDrag.reset();
        repaint(preview);
    }
    const auto previousTarget = positionMic;
    refreshPositionControls();
    if (positionMic != previousTarget)
        repaint(preview);
    const auto enabled = enable.getToggleState();
    const auto autoBypassed = enabled && processor.cabinetAutoBypassed(slot);
    const auto effective = enabled && !autoBypassed;
    const auto* text = autoBypassed ? "NAM bypass" : enabled ? "Enabled" : "Bypassed";
    if (enable.getButtonText() != text)
    {
        enable.setButtonText(text);
        enable.setTooltip(autoBypassed
            ? "The NAM capture includes a cabinet. Use the IR menu to keep this cabinet active."
            : "Enable or bypass this cabinet");
    }
    if (active != effective)
    {
        active = effective;
        repaint(preview);
    }
}

std::optional<CabinetMicrophone> CabinetPanel::shownPosition(Mic target) const noexcept
{
    if (showingCustom)
        return std::nullopt;
    return target == Mic::first ? std::optional{shownMicrophone} : shownBlendMicrophone;
}

CabinetMicAdjustment CabinetPanel::shownAdjustment(Mic target) const noexcept
{
    return target == Mic::first ? shownPrimaryAdjustment : shownSecondaryAdjustment;
}

/// Keep the rail scoped to the selected modeled microphone and its supported placement controls.
void CabinetPanel::refreshPositionControls()
{
    const auto canPositionFirst = positionGroup(shownPosition(Mic::first)) != nullptr;
    const auto canPositionSecond = positionGroup(shownPosition(Mic::second)) != nullptr;
    if (canPositionFirst != canPositionSecond)
        positionMic = canPositionFirst ? Mic::first : Mic::second;
    const auto* group = positionGroup(shownPosition(positionMic));
    const auto visible = group != nullptr && group->distance != nullptr;
    const auto both = canPositionFirst && canPositionSecond;
    const auto canAdjust = group != nullptr;
    const auto visibilityChanged = visible != distance.isVisible() || both != positionTarget.isVisible()
        || canAdjust != precisePosition.isVisible();
    distanceLabel.setVisible(visible);
    distance.setVisible(visible);
    distance.setEnabled(!loadingMic);
    positionTarget.setVisible(both);
    positionTarget.setEnabled(!loadingMic);
    precisePosition.setVisible(canAdjust);
    precisePosition.setEnabled(!loadingMic);
    positionTarget.setSelectedId(positionMic == Mic::first ? 1 : 2, juce::dontSendNotification);
    if (visible)
    {
        const auto adjustment = shownAdjustment(positionMic);
        if (adjustment.depthMm != 0)
        {
            const auto placement = adjustedCabinetMicPlacement(shownModel, *shownPosition(positionMic), adjustment);
            distance.setText(String(placement.depth * 100.0, 1) + " cm", juce::dontSendNotification);
        }
        else
            distance.setSelectedId(static_cast<int>(group - positionGroups.data() + 1), juce::dontSendNotification);
    }
    if (visibilityChanged)
    {
        resized();
        repaint(preview);
    }
}

void CabinetPanel::openPositionEditor()
{
    auto* parent = getParentComponent();
    const auto target = positionMic;
    const auto microphone = shownPosition(target);
    if (parent == nullptr || loadingMic || !microphone || !positionGroup(microphone)
        || (positionPopup && positionPopup->isVisible()))
        return;
    positionPopup.reset();
    const auto model = shownModel;
    const auto original = shownAdjustment(target);
    positionEditor = std::make_unique<CabinetMicPositionEditor>(model, *microphone, original);
    positionEditor->onApply = [this, slot = slot, target, model, microphone = *microphone, original](CabinetMicAdjustment adjustment)
    {
        const auto asset = processor.assetStatus(slot);
        const auto current = target == Mic::first ? asset.primaryAdjustment : asset.secondaryAdjustment;
        if (slot == this->slot && current == original)
            processor.selectCabinetMicAdjustment(slot, target, model, microphone, adjustment);
        positionPopup->dismiss();
        refresh();
    };
    positionPopup = std::make_unique<juce::CallOutBox>(*positionEditor,
        parent->getLocalArea(&precisePosition, precisePosition.getLocalBounds()), parent);
    positionPopup->enterModalState();
}

void CabinetPanel::selectPosition(Mic target, CabinetMicrophone previous, CabinetMicrophone next)
{
    if (previous == next && shownAdjustment(target) == CabinetMicAdjustment {})
        return;
    const auto asset = processor.assetStatus(slot);
    if (asset.custom || asset.loading)
        return;
    if (target == Mic::first && asset.microphone == previous)
        processor.selectCabinetMicrophone(slot, next);
    else if (target == Mic::second && asset.blendMicrophone == previous)
        processor.selectCabinetBlendMicrophone(slot, next);
    refresh();
}

void CabinetPanel::visibilityChanged()
{
    if (!isVisible() && positionPopup)
        positionPopup->dismiss();
}

juce::Rectangle<float> CabinetPanel::cabinetArtBounds() const
{
    if (!image.isValid() || preview.isEmpty())
        return {};
    auto destination = preview.toFloat().reduced(5.0f);
    if (precisePosition.isVisible())
        destination.removeFromLeft(static_cast<float>(positionRailWidth));
    if (destination.isEmpty())
        return {};
    // Reserve foreground below the rubber feet even when the available width
    // limits the size of the cabinet or the mic controls change its centre.
    const auto floorY = preview.toFloat().getRelativePoint(0.5f, 0.90f).y;
    const auto base = cabinetProjections[index(shownModel)].feet.base;
    const auto scale = std::min(destination.getWidth() / image.getWidth(),
                                (floorY - destination.getY()) / (base * image.getHeight()));
    const auto width = image.getWidth() * scale, height = image.getHeight() * scale;
    return { destination.getCentreX() - width * 0.5f, floorY - base * height, width, height };
}

juce::Rectangle<float> CabinetPanel::microphoneArtBounds(CabinetMicrophone position, CabinetMicAdjustment adjustment) const
{
    const auto art = cabinetArtBounds();
    const auto& projection = cabinetProjections[index(shownModel)];
    if (shownModel == CabinetModel::crossbeam && originalCabinetMicrophone(position))
        return art.translated(-0.001f * static_cast<float>(adjustment.lateralMm) * art.getWidth() * projection.horizontalScale, 0.0f);

    const auto placement = adjustedCabinetMicPlacement(shownModel, position, adjustment);
    const auto& anchor = capsule(position);
    // The capsule asset sizes were calibrated against the Crossbeam projection.
    const auto width = art.getWidth()
        * (projection.horizontalScale / cabinetProjections[index(CabinetModel::crossbeam)].horizontalScale);
    const auto height = width * anchor.aspect;
    const auto x = art.getX() + art.getWidth() * (projection.origin.x
        - projection.horizontalScale * static_cast<float>(placement.horizontalOffset));
    const auto y = art.getY() + art.getHeight() * (projection.origin.y
        - projection.verticalScale * static_cast<float>(placement.height));
    return { x - anchor.centre.x * width, y - anchor.centre.y * height, width, height };
}

juce::Rectangle<float> CabinetPanel::capsuleBounds(CabinetMicrophone position, CabinetMicAdjustment adjustment) const
{
    const auto& anchor = capsule(position);
    if (!image.isValid() || anchor.diameter <= 0.0f)
        return {};
    const auto art = microphoneArtBounds(position, adjustment);
    const auto diameter = anchor.diameter * art.getWidth();
    return juce::Rectangle<float>(diameter, diameter).withCentre({ art.getX() + anchor.centre.x * art.getWidth(),
                                                                  art.getY() + anchor.centre.y * art.getHeight() });
}

std::optional<CabinetPanel::Mic> CabinetPanel::micAt(juce::Point<float> point) const
{
    if (loadingMic || !preview.toFloat().contains(point))
        return std::nullopt;
    const auto other = positionMic == Mic::first ? Mic::second : Mic::first;
    for (const auto target : { positionMic, other })
        if (const auto position = shownPosition(target); position && positionGroup(position) != nullptr)
        {
            const auto bounds = capsuleBounds(*position, shownAdjustment(target));
            if (!bounds.isEmpty() && bounds.getCentre().getDistanceFrom(point) <= std::max(9.0f, bounds.getWidth() * 0.5f + 3.0f))
                return target;
        }
    return std::nullopt;
}

juce::MouseCursor CabinetPanel::getMouseCursor()
{
    if (micDrag)
        return juce::MouseCursor::DraggingHandCursor;
    if (micAt(getMouseXYRelative().toFloat()))
        return juce::MouseCursor::PointingHandCursor;
    return juce::MouseCursor::NormalCursor;
}

void CabinetPanel::mouseDown(const juce::MouseEvent& event)
{
    const auto target = micAt(event.position);
    if (!event.mods.isLeftButtonDown() || !target)
        return;
    positionMic = *target;
    const auto position = *shownPosition(positionMic);
    const auto original = shownAdjustment(positionMic);
    micDrag = MicDrag { positionMic, position, original, original, event.position.x };
    refreshPositionControls();
    repaint(preview);
}

void CabinetPanel::mouseDrag(const juce::MouseEvent& event)
{
    if (!micDrag)
        return;
    const auto width = cabinetArtBounds().getWidth() * cabinetProjections[index(shownModel)].horizontalScale;
    if (width <= 0.0f)
        return;
    auto candidate = micDrag->original;
    // The cabinet projection uses positive physical offsets toward the left side of the artwork.
    const auto delta = 1000.0f * (micDrag->grabX - event.position.x) / width;
    candidate.lateralMm = juce::roundToInt(std::clamp(static_cast<float>(candidate.lateralMm) + delta,
                                                    -static_cast<float>(maximumMicLateralMm),
                                                    static_cast<float>(maximumMicLateralMm)));
    if (candidate != micDrag->candidate)
    {
        micDrag->candidate = candidate;
        repaint(preview);
    }
}

void CabinetPanel::mouseUp(const juce::MouseEvent& event)
{
    if (!micDrag)
        return;
    mouseDrag(event);
    const auto drag = *std::exchange(micDrag, std::nullopt);
    if (preview.toFloat().contains(event.position))
    {
        processor.selectCabinetMicAdjustment(slot, drag.target, shownModel, drag.microphone, drag.candidate);
        refresh();
    }
    repaint(preview);
}

/// Paint the cabinet and microphones over the room, retaining their silhouettes during manual or NAM bypass.
void CabinetPanel::paint(Graphics& graphics)
{
    drawPanel(graphics, getLocalBounds());
    const auto toolbar = getLocalBounds().withHeight(preview.getY());
    drawChrome(graphics, toolbar, true);
    if (selected)
    {
        graphics.setColour(accent);
        graphics.fillRect(toolbar.withWidth(2).reduced(0, 5));
    }

    drawText(graphics, slotTitle(slot), getLocalBounds().reduced(12, 5).removeFromTop(28).removeFromLeft(89),
             15.0f, foreground, juce::Justification::centredLeft, true);

    const Graphics::ScopedSaveState scoped(graphics);
    graphics.reduceClipRegion(preview);
    drawHardwareBackdrop(graphics, preview.toFloat());
    if (image.isValid())
    {
        const auto art = cabinetArtBounds();
        if (art.isEmpty())
            return;
        drawHardwareShadow(graphics, art, cabinetProjections[index(shownModel)].feet);
        graphics.drawImage(cabinetArtwork.forDisplay(image, active), art, juce::RectanglePlacement::stretchToFit);
        if (!showingCustom)
        {
            auto first = shownPrimaryAdjustment;
            auto second = shownSecondaryAdjustment;
            if (micDrag)
            {
                if (micDrag->target == Mic::first)
                    first = micDrag->candidate;
                else
                    second = micDrag->candidate;
            }
            if (microphoneImage.isValid())
                graphics.drawImage(microphoneArtwork.forDisplay(microphoneImage, active), microphoneArtBounds(shownMicrophone, first),
                                   juce::RectanglePlacement::stretchToFit);
            if (shownBlendMicrophone && blendMicrophoneImage.isValid() && (*shownBlendMicrophone != shownMicrophone || second != first))
                graphics.drawImage(blendMicrophoneArtwork.forDisplay(blendMicrophoneImage, active), microphoneArtBounds(*shownBlendMicrophone, second),
                                   juce::RectanglePlacement::stretchToFit);
        }
    }
}

/// Align cabinet artwork with the center stage edge and keep microphone and filter controls in the same row.
void CabinetPanel::resized()
{
    auto body = getLocalBounds();
    auto header = body.removeFromTop(35).reduced(7, 3);
    header.removeFromLeft(91);
    enable.setBounds(header.removeFromRight(84).reduced(0, 1));
    header.removeFromRight(5);
    impulse.setBounds(header.removeFromRight(42).reduced(0, 1));
    if (microphone.isVisible())
    {
        header.removeFromRight(5);
        microphone.setBounds(header.removeFromRight(134).reduced(0, 1));
    }
    auto panRow = header.removeFromRight(113).reduced(1);
    pan.title.setBounds(panRow.removeFromLeft(29));
    pan.slider.setBounds(panRow);
    status.setBounds(header.reduced(3, 0));

    const auto showMics = blendMicrophone.isVisible();
    const auto showBlend = micDelay.slider.isVisible();
    const auto blendWidth = showBlend ? std::clamp(body.getWidth() / 3, 172, 208) : juce::jmin(140, body.getWidth() / 4);
    const auto previewPercentage = showBlend ? 42 : (showMics ? 48 : 56);
    preview = body.removeFromLeft(body.getWidth() * previewPercentage / 100);
    auto positionRail = preview.reduced(6, 4).removeFromLeft(positionRailWidth - 12);
    if (distance.isVisible())
    {
        distanceLabel.setBounds(positionRail.removeFromTop(17));
        distance.setBounds(positionRail.removeFromTop(26));
        positionRail.removeFromTop(5);
    }
    if (positionTarget.isVisible())
    {
        positionTarget.setBounds(positionRail.removeFromTop(25));
        positionRail.removeFromTop(4);
    }
    precisePosition.setBounds(positionRail.removeFromTop(24));
    body.removeFromLeft(6);
    body.removeFromRight(8);
    if (showMics)
    {
        auto blendBay = body.removeFromRight(blendWidth);
        body.removeFromRight(6);
        auto micRow = blendBay.removeFromTop(27);
        if (showBlend)
        {
            invertMic.setBounds(micRow.removeFromRight(36).reduced(1));
            micRow.removeFromRight(4);
            const auto blendKnob = blendBay.removeFromLeft(blendBay.getWidth() / 2);
            for (const auto& [control, bounds] : { std::pair { &micBlend, blendKnob }, std::pair { &micDelay, blendBay } })
                control->place(bounds.withSizeKeepingCentre(juce::jmin(bounds.getWidth(), 94),
                                                            juce::jmin(bounds.getHeight(), 106)));
        }
        blendMicrophone.setBounds(micRow.reduced(1, 1));
    }
    auto levelRow = body.removeFromTop(27);
    levelRow = levelRow.withSizeKeepingCentre(juce::jmin(levelRow.getWidth(), 141), levelRow.getHeight());
    level.title.setBounds(levelRow.removeFromLeft(35));
    level.slider.setBounds(levelRow.reduced(1));
    const std::array filters { &lowCut, &highCut, &roomMix };
    const auto count = roomMix.slider.isVisible() ? filters.size() : filters.size() - 1;
    const auto bays = body;
    for (std::size_t i = 0; i < count; ++i)
    {
        const auto start = static_cast<int>(i) * bays.getWidth() / static_cast<int>(count);
        const auto end = static_cast<int>(i + 1) * bays.getWidth() / static_cast<int>(count);
        const auto bounds = bays.withTrimmedLeft(start).withWidth(end - start);
        auto& control = *filters[i];
        control.place(bounds.withSizeKeepingCentre(std::clamp(bounds.getWidth() - 6, 0, 94),
                                                    std::clamp(bounds.getHeight() - 8, 0, 114)));
        // Keep the value field inside its own column even with both microphones selected at compact widths.
        const auto textWidth = std::clamp(control.slider.getWidth(), 0, 68);
        if (control.slider.getTextBoxWidth() != textWidth)
            control.slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, textWidth, 20);
    }
}
} // namespace cyfrin::ui
