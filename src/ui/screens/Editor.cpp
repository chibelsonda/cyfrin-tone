#include "ui/screens/Editor.h"

#include "features/presets/EffectPreset.h"
#include "features/presets/PresetFiles.h"
#include "features/midi/MidiPresetPrograms.h"
#include "apps/plugin/Processor.h"
#include "ui/hardware/CabinetPanel.h"
#include "ui/components/gear/GearBrowser.h"
#include "ui/hardware/HardwareStage.h"
#include "ui/hardware/StudioDevices.h"
#include "ui/components/studio/MonitorView.h"
#include "ui/components/live/LiveView.h"
#include "ui/components/looper/LooperView.h"
#include "ui/components/recorder/RecorderView.h"
#include "ui/components/practice/PracticeView.h"
#include "features/practice/PracticeSession.h"
#include "ui/components/neural-modeling/NamCaptureSetup.h"
#include "ui/components/neural-modeling/NamLibraryView.h"
#include "ui/components/presets/PresetLibrary.h"
#include "ui/components/signal-chain/SignalChain.h"
#include "ui/components/analyzer/SpectrumView.h"
#include "ui/components/analyzer/OscilloscopeView.h"
#include "ui/components/tuner/TunerView.h"
#include "ui/components/tone-match/ToneMatchView.h"
#include "ui/theme/StudioTheme.h"
#include "ui/components/studio/StudioToolbar.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <optional>
#include <utility>

namespace cyfrin
{
namespace
{
using juce::Graphics;
using juce::String;
using ui::background;

constexpr int defaultEditorWidth = 1240;
constexpr int defaultEditorHeight = 790;
constexpr int minimumEditorWidth = 900;
constexpr int minimumEditorHeight = 640;
constexpr int maximumEditorWidth = 1850;
constexpr int maximumEditorHeight = 1150;
constexpr int maximumStandaloneEditorSize = 16384;
constexpr int minimumCabinetHeight = 146;
constexpr int minimumWidthForPresetsPanel = 1040;
constexpr std::array uiScaleChoices { 0, 100, 125, 150, 175, 200 };
constexpr auto uiScaleKey = "editorScalePercent";
constexpr auto presetsPanelKey = "showPresetsPanel";
constexpr auto gearPanelKey = "showGearPanel";
constexpr auto gearTilesKey = "showGearTiles";

juce::PropertiesFile::Options uiSettingsStorage()
{
    juce::PropertiesFile::Options storage;
    storage.applicationName = "Cyfrin Tone UI";
    storage.filenameSuffix = ".settings";
    const auto xdgConfig = juce::SystemStats::getEnvironmentVariable("XDG_CONFIG_HOME", {});
    const auto configDirectory = juce::File::isAbsolutePath(xdgConfig)
        ? juce::File(xdgConfig)
        : juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory);
    storage.folderName = configDirectory.getChildFile("Cyfrin").getFullPathName();
    storage.osxLibrarySubFolder = "Application Support";
    return storage;
}

/// Editor preferences shared by standalone and hosted Studio windows.
struct UiPreferences
{
    bool presetsPanelVisible, gearPanelVisible;
    int scalePercent;
    ui::GearBrowser::View gearView;
};

/// Load dock visibility and a supported UI scale from the app's preferences.
UiPreferences readUiPreferences()
{
    const juce::PropertiesFile settings(uiSettingsStorage());
    const auto scale = settings.getIntValue(uiScaleKey);
    const auto gearView = settings.getBoolValue(gearTilesKey) ? ui::GearBrowser::View::tiles : ui::GearBrowser::View::list;
    return { settings.getBoolValue(presetsPanelKey, true), settings.getBoolValue(gearPanelKey, true),
             std::ranges::find(uiScaleChoices, scale) != uiScaleChoices.end() ? scale : 0, gearView };
}

void saveUiPreference(const char* key, int value)
{
    juce::InterProcessLock lock("Cyfrin Tone UI preferences");
    const juce::InterProcessLock::ScopedLockType guard(lock);
    if (guard.isLocked())
    {
        juce::PropertiesFile settings(uiSettingsStorage());
        settings.setValue(key, value);
    }
}

class StudioTooltips final : public juce::TooltipWindow
{
public:
    StudioTooltips(juce::Component& parent, const ui::MonitorView& monitor, const ui::PresetLibrary& library)
        : TooltipWindow(&parent, 500), footer(monitor), presets(library)
    {
        setColour(backgroundColourId, ui::raised);
        setColour(textColourId, ui::foreground);
        setColour(outlineColourId, ui::border);
    }

private:
    String getTipFor(juce::Component& component) override
    {
        return footer.isParentOf(&component) || presets.isParentOf(&component)
                || component.findParentComponentOfClass<ui::RecorderView>() != nullptr
            ? TooltipWindow::getTipFor(component) : String {};
    }

    const ui::MonitorView& footer;
    const ui::PresetLibrary& presets;
};

} // namespace

struct Editor::Studio final : juce::Component, private juce::Timer, private juce::KeyListener
{
    enum class PresetFileAction { load, save, favorite };

    Studio(Editor& hostEditor, Processor& owner)
        : editor(hostEditor), processor(owner),
          hardware(owner), cabinet(owner),
          library(owner.recentPresets(), owner.standaloneMidiPresets()
                      ? std::function<juce::PopupMenu()> { [this] { return createMidiPresetMenu(); } } : nullptr),
          chain(owner), monitor(owner), toolbar(owner)
    {
        setLookAndFeel(&look);
        for (auto* child : std::array<juce::Component*, 7> { &toolbar, &library, &hardware, &cabinet,
                                                            &gear, &chain, &monitor })
            addAndMakeVisible(*child);

        gear.setView(uiPreferences.gearView);
        gear.onViewChange = [](ui::GearBrowser::View view)
        {
            saveUiPreference(gearTilesKey, view == ui::GearBrowser::View::tiles);
        };
        toolbar.onPresetsPanelToggle = [this]
        {
            if (getWidth() < minimumWidthForPresetsPanel)
                showPresetsInCompactWindow = !showPresetsInCompactWindow;
            else
            {
                uiPreferences.presetsPanelVisible = !uiPreferences.presetsPanelVisible;
                saveUiPreference(presetsPanelKey, uiPreferences.presetsPanelVisible);
            }
            resized();
        };
        toolbar.onGearPanelToggle = [this]
        {
            uiPreferences.gearPanelVisible = !uiPreferences.gearPanelVisible;
            saveUiPreference(gearPanelKey, uiPreferences.gearPanelVisible);
            resized();
        };
        toolbar.onPresetSelect = [this](int id) { applyPreset(id); };
        toolbar.onPresetStep = [this](int delta) { movePreset(delta); };
        toolbar.onMaximizeToggle = [this] { toggleWindowMaximized(); };
        toolbar.onReturnToStudio = [this]
        {
            hideOtherWorkspaces(nullptr);
            if (namLibrary)
                namLibrary->setVisible(false);
            resized();
        };
        monitor.onSpectrumToggle = [this] { toggleWorkspace(spectrumView, processor.signalCapture()); };
        monitor.onOscilloscopeToggle = [this] { toggleWorkspace(oscilloscopeView, processor.signalCapture()); };
        monitor.onTunerToggle = [this] { toggleTuner(); };
        monitor.onToneMatchToggle = [this] { toggleWorkspace(toneMatchView, processor); };
        monitor.onUiScaleMenu = [this](juce::Component& target) { showUiScaleMenu(target); };
        monitor.onAudioSettings = [this]
        {
            if (auto* controls = dynamic_cast<WindowControls*>(standaloneWindow.getComponent()))
                controls->showAudioSettings();
        };
        toolbar.onRecorderToggle = [this]
        {
            if ((!recorderView || !recorderView->isVisible()) && processor.standaloneDIPlayback()->isPlaying())
            {
                processor.standaloneDIPlayback()->pause();
                return;
            }
            hideOtherWorkspaces(recorderView.get());
            if (recorderView)
                recorderView->setVisible(!recorderView->isVisible());
            else
            {
                recorderView = std::make_unique<ui::RecorderView>(processor, waveformColour);
                recorderView->onEditRigInStudio = toolbar.onReturnToStudio;
                addAndMakeVisible(*recorderView);
            }
            if (recorderView->isVisible())
                recorderView->toFront(true); // The transport shortcuts should work as soon as Recorder opens.
            resized();
        };
        toolbar.onPracticeToggle = [this]
        {
            processor.standaloneDIPlayback()->pause();
            hideOtherWorkspaces(practiceView.get());
            if (practiceView)
                practiceView->setVisible(!practiceView->isVisible());
            else
            {
                practiceView = std::make_unique<ui::PracticeView>(processor, waveformColour, ui::PracticeView::Layout::workspace);
                addAndMakeVisible(*practiceView);
            }
            if (practiceView->isVisible())
            {
                processor.standalonePlayback()->pause();
                practiceView->toFront(false);
            }
            resized();
        };
        toolbar.onLooperToggle = [this]
        {
            processor.standaloneDIPlayback()->pause();
            hideOtherWorkspaces(looperView.get());
            if (looperView)
                looperView->setVisible(!looperView->isVisible());
            else
            {
                looperView = std::make_unique<ui::LooperView>(processor);
                addAndMakeVisible(*looperView);
            }
            if (looperView->isVisible())
                looperView->toFront(false);
            resized();
        };
        toolbar.onLiveToggle = [this]
        {
            processor.standaloneDIPlayback()->pause();
            hideOtherWorkspaces(liveView.get());
            if (liveView)
                liveView->setVisible(!liveView->isVisible());
            else
            {
                liveView = std::make_unique<ui::LiveView>(processor);
                addAndMakeVisible(*liveView);
            }
            if (liveView->isVisible())
                liveView->toFront(false);
            setStudioPanelsVisible(!liveView->isVisible());
            toolbar.setLiveState(liveView->isVisible(), processor.monitorMuted());
            resized();
        };
        library.onSelect = [this](int id) { applyPreset(id); };
        library.onSave = [this] { chooseFile(PresetFileAction::save); };
        library.onLoad = [this] { chooseFile(PresetFileAction::load); };
        library.onChooseFavorite = [this] { chooseFile(PresetFileAction::favorite); };
        library.captureRig = [this]
        {
            juce::MemoryBlock state;
            processor.getStateInformation(state);
            return state;
        };
        library.onRecallFile = [this](const juce::File& file)
        {
            if (!processor.importPresetFile(file))
                juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon,
                    "Unable to open preset", "The preset file is missing or unreadable.\n" + file.getFullPathName(), {}, this);
        };
        gear.onSelect = [this](Slot effect) { selectGear(effect); };
        gear.onAmpSelect = [this](AmpModel model) { selectAmp(model); };
        gear.onCabinetSelect = [this](CabinetModel model) { selectCabinet(model); };
        chain.onSelect = [this](Slot effect) { showDevice(effect); };
        chain.onEffectPresetFile = [this](Slot effect, bool forSave)
        {
            chooseFile(forSave ? PresetFileAction::save : PresetFileAction::load, effect);
        };
        chain.onLayoutChange = [this] { resized(); };
        cabinet.onAssetMenu = hardware.onAssetMenu = [this](Slot slot, juce::Component& target)
        {
            showAssetMenu(slot, target);
        };
        showDevice(Slot::amp);

        timerCallback();
        startTimerHz(24);
    }

    ~Studio() override
    {
        stopTimer();
        detachFromWindow();
        setLookAndFeel(nullptr);
    }

    bool toggleWindowMaximized() { return setWindowMaximized(!isWindowMaximized()); }

    void setInputStatus(bool available, bool muted) { monitor.setInputStatus(available, muted); }

    /// Poll the existing Recorder workspace during standalone shutdown.
    bool prepareRecorderForQuit()
    {
        return recorderView == nullptr || recorderView->prepareForQuit();
    }

    // Layout children in logical units after applying user scale. The fit cap
    // reserves enough space for the minimum supported editor layout.
    void layoutEditor()
    {
        const auto fit = std::max(1.0f, std::min(static_cast<float>(editor.getWidth()) / minimumEditorWidth,
                                                static_cast<float>(editor.getHeight()) / minimumEditorHeight));
        const auto preferredScale = uiPreferences.scalePercent == 0 ? automaticUiScale()
                                        : static_cast<float>(uiPreferences.scalePercent) / 100.0f;
        const auto scale = std::min(fit, preferredScale);
        if (scale != appliedUiScale)
        {
            appliedUiScale = scale;
            setTransform(juce::AffineTransform::scale(scale));
            monitor.setUiScale(juce::roundToInt(scale * 100.0f));
        }
        setSize(static_cast<int>(std::ceil(static_cast<float>(editor.getWidth()) / scale)),
                static_cast<int>(std::ceil(static_cast<float>(editor.getHeight()) / scale)));
    }

    void parentHierarchyChanged() override
    {
        if (!toolbar.supportsWindowMaximize())
            return;

        auto* window = findParentComponentOfClass<juce::DocumentWindow>();
        if (window != standaloneWindow.getComponent())
        {
            detachFromWindow();
            standaloneWindow = window;
            if (window != nullptr)
                window->addKeyListener(this);
        }
    }

    void paint(Graphics& graphics) override { graphics.fillAll(background); }

    /// Dock the Studio sidebars against the center editor and give secondary workspaces the full interior.
    void resized() override
    {
        auto area = getLocalBounds();
        toolbar.setBounds(area.removeFromTop(ui::StudioToolbar::height));
        const auto workspaceOpen = std::ranges::any_of(workspaces(), [](const auto* view)
        {
            return view != nullptr && view->isVisible();
        });
        toolbar.setStudioReturnVisible(workspaceOpen);
        monitor.setBounds(area.removeFromBottom(ui::MonitorView::height));
        monitor.setAnalysisVisible(spectrumView && spectrumView->isVisible(), oscilloscopeView && oscilloscopeView->isVisible(),
                                   toneMatchView && toneMatchView->isVisible());
        for (auto* view : workspaces())
            if (view != nullptr)
                view->setBounds(area);
        if (tunerView && tunerView->isVisible())
        {
            const auto panelWidth = std::min(460, area.getWidth());
            const auto left = std::clamp(monitor.tunerCentreX() - panelWidth / 2, area.getX(), area.getRight() - panelWidth);
            tunerView->setBounds(left, area.getBottom() - 84, panelWidth, 84);
            tunerView->toFront(false);
        }
        const auto width = area.getWidth();
        const auto narrow = getWidth() < minimumWidthForPresetsPanel;
        if (!narrow)
            showPresetsInCompactWindow = false;
        const auto showPresets = !workspaceOpen && (narrow ? showPresetsInCompactWindow : uiPreferences.presetsPanelVisible);
        const auto showGear = !workspaceOpen && uiPreferences.gearPanelVisible;
        library.setVisible(showPresets);
        toolbar.setPresetsPanelVisible(showPresets);
        gear.setVisible(showGear);
        toolbar.setGearPanelVisible(showGear);
        if (showPresets)
            library.setBounds(area.removeFromLeft(std::clamp(width * 16 / 100, 123, 280)));
        if (showGear)
            gear.setBounds(area.removeFromRight(std::clamp(width * 21 / 100, 150, 360)));

        const auto workspaceHeight = area.getHeight();
        chain.setBounds(area.removeFromBottom(chain.preferredHeight(workspaceHeight)));
        if (namLibrary)
            namLibrary->setBounds(area);
        if (cabinet.isVisible())
        {
            const auto preferredCabinetHeight = std::max(workspaceHeight * 23 / 100, minimumCabinetHeight);
            const auto cabinetHeight = std::min(preferredCabinetHeight, area.getHeight() / 2);
            cabinet.setBounds(area.removeFromBottom(cabinetHeight));
        }
        hardware.setBounds(area);
    }

private:
    float automaticUiScale() const
    {
        const auto* window = standaloneWindow.getComponent();
        if (window == nullptr || window->getPeer() == nullptr)
            return 1.0f;

        const auto& displays = juce::Desktop::getInstance().getDisplays();
        const auto* display = displays.getDisplayForRect(window->getScreenBounds());
        if (display == nullptr)
            return 1.0f;

        const auto width = display->totalArea.getWidth();
        const auto height = display->totalArea.getHeight();
        const auto shortEdge = std::min(width, height) * display->scale;
        const auto longEdge = std::max(width, height) * display->scale;
        auto targetScale = 1.0;
        if (shortEdge >= 1800 && longEdge >= 3200)
            targetScale = 1.5;
        else if (shortEdge >= 1280 && longEdge >= 2300)
            targetScale = 1.25;

        // High-DPI display scaling already supplies some or all of the desired size.
        return static_cast<float>(std::max(1.0, targetScale / display->scale));
    }

    void showUiScaleMenu(juce::Component& target)
    {
        juce::PopupMenu menu;
        menu.addSectionHeader("UI scale");
        for (const auto percentage : uiScaleChoices)
        {
            menu.addItem(percentage == 0 ? String("Auto") : String(percentage) + "%", true,
                         percentage == uiPreferences.scalePercent,
                         [safe = juce::Component::SafePointer<Studio>(this), percentage]
            {
                if (auto* self = safe.getComponent())
                {
                    self->uiPreferences.scalePercent = percentage;
                    saveUiPreference(uiScaleKey, percentage);
                    self->layoutEditor();
                }
            });
        }
        menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&target).withDeletionCheck(*this));
    }

    /// Enumerate overlays that share the Studio return action and workspace bounds.
    std::array<juce::Component*, 8> workspaces() const noexcept
    {
        return { recorderView.get(), practiceView.get(), looperView.get(), liveView.get(),
                 spectrumView.get(), oscilloscopeView.get(), toneMatchView.get(), namCaptureSetup.get() };
    }

    void toggleTuner()
    {
        if (!tunerView)
        {
            auto* practice = processor.standalonePractice();
            if (practice == nullptr)
                return;
            tunerView = std::make_unique<ui::TunerView>(practice->tuner());
            addChildComponent(*tunerView);
        }
        tunerView->setVisible(!tunerView->isVisible());
        monitor.setTunerVisible(tunerView->isVisible());
        resized();
        tunerView->refresh();
    }

    template <typename View, typename... Args>
    void toggleWorkspace(std::unique_ptr<View>& view, Args&&... args)
    {
        hideOtherWorkspaces(view.get());
        if (view)
            view->setVisible(!view->isVisible());
        else
        {
            view = std::make_unique<View>(std::forward<Args>(args)...);
            addAndMakeVisible(*view);
        }
        if (view->isVisible())
            view->toFront(false);
        resized();
    }

    void hideOtherWorkspaces(juce::Component* active)
    {
        const auto leavingLive = liveView && liveView.get() != active && liveView->isVisible();
        for (auto* view : workspaces())
            if (view != nullptr && view != active)
                view->setVisible(false);
        if (leavingLive)
            setStudioPanelsVisible(true);
    }

    /// Hide hardware editing behind Live. Dock visibility follows the active workspace and preferences.
    void setStudioPanelsVisible(bool visible)
    {
        for (auto* panel : std::array<juce::Component*, 2> { &hardware, &chain })
            panel->setVisible(visible);
        if (visible)
            refreshCabinet(processor.routingState().chain);
        else
        {
            cabinet.setVisible(false);
            if (namLibrary)
                namLibrary->setVisible(false);
        }
    }

    bool keyPressed(const juce::KeyPress& key, juce::Component*) override
    {
        if (key == juce::KeyPress(juce::KeyPress::F11Key))
            return toggleWindowMaximized();
        if (key == juce::KeyPress(juce::KeyPress::escapeKey) && isWindowMaximized())
            return setWindowMaximized(false);
        return false;
    }

    bool isWindowMaximized() const
    {
        const auto* controls = dynamic_cast<const WindowControls*>(standaloneWindow.getComponent());
        return controls != nullptr && controls->isWindowMaximized();
    }

    bool setWindowMaximized(bool enabled)
    {
        auto* window = standaloneWindow.getComponent();
        auto* controls = dynamic_cast<WindowControls*>(window);
        if (controls == nullptr || window->getPeer() == nullptr || enabled == controls->isWindowMaximized())
            return false;

        controls->setWindowMaximized(enabled);
        refreshWindowControls();
        return true;
    }

    void refreshWindowControls()
    {
        if (auto* window = standaloneWindow.getComponent(); window != nullptr && !window->isMinimised())
        {
            const auto maximized = isWindowMaximized();
            if (auto* button = window->getMaximiseButton())
                button->setToggleState(maximized, juce::dontSendNotification);
            toolbar.setWindowMaximized(maximized);
        }
    }

    void detachFromWindow()
    {
        if (auto* window = standaloneWindow.getComponent())
            window->removeKeyListener(this);
        standaloneWindow = nullptr;
    }

    void applyPreset(int id)
    {
        if (id > 0 && processor.selectFactoryPreset(static_cast<std::size_t>(id - 1)))
            refreshPreset();
    }

    void movePreset(int delta)
    {
        const auto count = static_cast<int>(studioPresets().size());
        if (count == 0)
            return;
        const auto id = toolbar.selectedPreset();
        applyPreset(id == 0 ? (delta > 0 ? 1 : count) : (id - 1 + delta + count) % count + 1);
    }

    void showDevice(Slot effect)
    {
        if (namLibrary)
            namLibrary->setVisible(false);
        selectedEffect = effect;
        if (effectOf(effect) != Effect::cabinet)
            showHardware(effect);
        refreshCabinet(processor.routingState().chain);
        gear.setSelected(effect);
        chain.setSelected(effect);
    }

    void selectGear(Slot effect)
    {
        const auto current = processor.routingState().chain;
        if (!current.contains(effect))
        {
            if (!processor.insertEffect(effect))
                return;
            refreshMembership(processor.routingState().chain);
            chain.refresh();
        }
        showDevice(effect);
    }

    Slot ampTarget(const RackChain& routing) const noexcept
    {
        if (effectOf(selectedEffect) == Effect::amp && routing.contains(selectedEffect))
            return selectedEffect;
        return !routing.contains(Slot::amp) && routing.contains(Slot::amp2) ? Slot::amp2 : Slot::amp;
    }

    void selectAmp(AmpModel model)
    {
        const auto routing = processor.routingState().chain;
        const auto target = ampTarget(routing);
        if (!routing.contains(target) && !processor.insertEffect(target))
            return;
        processor.selectAmpModel(target, model);
        refreshMembership(processor.routingState().chain);
        showDevice(target);
        timerCallback();
    }

    void showHardware(Slot effect)
    {
        if (selectedHardware == effect)
            return;
        selectedHardware = effect;
        hardware.show(effect);
    }

    static Slot availableCabinet(const RackChain& routing)
    {
        if (routing.contains(Slot::cabinet))
            return Slot::cabinet;
        return routing.contains(Slot::cabinet2) ? Slot::cabinet2 : Slot::count;
    }

    Slot cabinetTarget(const RackChain& routing) const noexcept
    {
        const auto current = cabinet.currentSlot();
        if (effectOf(current) == Effect::cabinet && routing.contains(current))
            return current;
        const auto available = availableCabinet(routing);
        return available == Slot::count ? Slot::cabinet : available;
    }

    void selectCabinet(CabinetModel model)
    {
        const auto routing = processor.routingState().chain;
        const auto target = cabinetTarget(routing);
        if (!routing.contains(target) && !processor.insertEffect(target))
            return;
        processor.selectCabinetModel(target, model);
        refreshMembership(processor.routingState().chain);
        showDevice(target);
        timerCallback();
    }

    void refreshCabinet(const RackChain& routing)
    {
        const auto fallback = availableCabinet(routing);
        cabinet.setVisible(fallback != Slot::count);
        if (fallback == Slot::count)
            return;
        auto slot = cabinet.currentSlot();
        const auto gearType = effectOf(selectedEffect);
        if (gearType == Effect::cabinet)
            slot = selectedEffect;
        else if (gearType == Effect::amp)
        {
            const auto peer = isDuplicate(selectedEffect) ? Slot::cabinet2 : Slot::cabinet;
            if (routing.contains(peer))
                slot = peer;
        }
        if (!routing.contains(slot))
            slot = fallback;
        cabinet.show(slot);
        cabinet.setSelected(slot == selectedEffect);
    }

    void refreshMembership(const RackChain& routing)
    {
        if (displayedModules == routing.included)
            return;
        displayedModules = routing.included;
        gear.setIncluded(routing.included);
        auto nextHardware = Slot::count;
        if (routing.contains(Slot::amp))
            nextHardware = Slot::amp;
        else if (const auto found = std::find_if(routing.order.begin(), routing.order.end(), [&routing](Slot effect)
                { return effectOf(effect) != Effect::cabinet && routing.contains(effect); }); found != routing.order.end())
            nextHardware = *found;

        if (!routing.contains(selectedEffect))
            showDevice(nextHardware != Slot::count ? nextHardware : availableCabinet(routing));
        else
            refreshCabinet(routing);
        if (!routing.contains(selectedHardware))
            showHardware(nextHardware);
        resized();
    }

    /// Open the selected slot's asset actions. Offline NAM capture checks are independent of the inference backend.
    void showAssetMenu(Slot slot, juce::Component& target)
    {
        const auto effect = effectOf(slot);
        const juce::Component::SafePointer<Studio> safe(this);
        juce::PopupMenu menu;
        menu.setLookAndFeel(&look);
        menu.addItem(assetLoadTitle(slot), [safe, slot]
        {
            if (safe != nullptr)
                safe->chooseAsset(slot);
        });
        if (effect == Effect::cabinet)
        {
            const auto status = processor.cabinetModeStatus();
            juce::PopupMenu modes;
            for (const auto& info : cabinetConvolutionModes)
                modes.addItem(String::fromUTF8(info.name), true, status.selected == info.mode,
                    [safe, mode = info.mode]
                    {
                        if (safe != nullptr)
                            safe->processor.selectCabinetConvolution(mode);
                    });
            if (status.selected != status.active)
                modes.addItem("Applying to both cabinets…", false, false, [] {});
            if (status.error.isNotEmpty())
                modes.addItem(status.error, false, false, [] {});
            menu.addSubMenu("Convolution mode", modes);
            const auto keep = processor.keepsCabinetWithCapture(slot);
            menu.addItem("Keep cabinet active with NAM", true, keep, [safe, slot, keep]
            {
                if (safe != nullptr)
                    safe->processor.setKeepCabinetWithCapture(slot, !keep);
            });
            menu.addSeparator();
            const auto asset = processor.assetStatus(slot);
            for (const auto& info : cabinetModels)
                menu.addItem(String::fromUTF8(info.name), true, !asset.custom && asset.cabinet == info.model,
                    [safe, slot, model = info.model]
                    {
                        if (safe != nullptr)
                            safe->processor.selectCabinetModel(slot, model);
                    });
        }
        else
        {
            if (effect == Effect::amp)
            {
                menu.addItem("Browse NAM library", NamModel::available(), false, [safe, slot]
                {
                    if (safe != nullptr)
                        safe->openNamLibrary(slot);
                });
                menu.addItem("Prepare NAM capture", [safe]
                {
                    if (safe != nullptr)
                        safe->openNamCaptureSetup();
                });
            }
            menu.addItem(effect == Effect::amp ? "Use circuit model" : "Use factory IR", [safe, slot]
            {
                if (safe != nullptr)
                    safe->processor.requestAsset(slot, {});
            });
        }
        menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&target).withDeletionCheck(*this));
    }

    /// Open the capture workspace with processor monitoring and standalone device recording when available.
    void openNamCaptureSetup()
    {
        auto* controls = dynamic_cast<WindowControls*>(standaloneWindow.getComponent());
        const auto safeWindow = standaloneWindow;
        toggleWorkspace(namCaptureSetup, processor, controls == nullptr ? nullptr : controls->namReampDevice(), [safeWindow]
        {
            if (auto* owner = dynamic_cast<WindowControls*>(safeWindow.getComponent()))
                owner->showAudioSettings();
        });
    }

    void openNamLibrary(Slot slot)
    {
        if (!namLibrary)
        {
            namLibrary = std::make_unique<ui::NamLibraryView>();
            namLibrary->onLoad = [this](Slot target, const juce::File& file)
            {
                if (processor.routingState().chain.contains(target))
                    processor.requestAsset(target, file);
            };
            addChildComponent(*namLibrary);
            resized();
        }
        namLibrary->open(slot, processor.displaySampleRate());
    }

    static const char* assetLoadTitle(Slot slot) noexcept
    {
        switch (effectOf(slot))
        {
            case Effect::amp: return "Load NAM capture";
            case Effect::cabinet: return "Load cabinet IR";
            default: return "Load reverb IR";
        }
    }

    void chooseAsset(Slot slot)
    {
        if (chooserOpen)
            return;
        const auto isCapture = effectOf(slot) == Effect::amp;
        chooser = std::make_unique<juce::FileChooser>(assetLoadTitle(slot),
            juce::File::getSpecialLocation(juce::File::userDocumentsDirectory), isCapture ? "*.nam" : "*.wav;*.wave",
            true, false, this);
        chooserOpen = true;
        const juce::Component::SafePointer<Studio> safe(this);
        chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
            [safe, slot](const juce::FileChooser& dialog)
            {
                if (safe == nullptr)
                    return;
                safe->chooserOpen = false;
                if (const auto file = dialog.getResult(); file != juce::File())
                    safe->processor.requestAsset(slot, file);
            });
    }

    void refreshPreset()
    {
        const auto current = processor.presetName();
        if (displayedPreset == current)
            return;
        displayedPreset = current;
        toolbar.setPresetName(current);
        library.setCurrent(current);
    }

    // Pull current processor state here rather than sending repaint or layout
    // requests from the audio callback.
    void timerCallback() override
    {
        refreshWindowControls();
        if (uiPreferences.scalePercent == 0 && standaloneWindow != nullptr)
            layoutEditor();
        refreshPreset();
        library.updateRecentPresets(processor.recentPresetRevision());
        if (processor.standaloneMidiPresets())
            library.setMidiProgramError(processor.midiPresetError());
        toolbar.refresh();
        if (const auto* recorder = processor.standaloneRecorder())
        {
            const auto state = recorder->state();
            toolbar.setRecorderState(recorderView && recorderView->isVisible(),
                                     state == Recorder::State::recording || state == Recorder::State::paused,
                                     state == Recorder::State::preRolling ? "Pre-roll"
                                         : state == Recorder::State::countingIn ? "Count-in" : "",
                                     processor.standaloneDIPlayback()->isPlaying());
        }
        if (auto* practice = processor.standalonePractice())
            toolbar.setPracticeState(practiceView && practiceView->isVisible(), practice->backingTrack().isPlaying());
        if (auto* looper = processor.standaloneLooper())
        {
            const auto state = looper->status().state;
            toolbar.setLooperState(looperView && looperView->isVisible(),
                state == PerformanceLooper::State::recording || state == PerformanceLooper::State::playing
                    || state == PerformanceLooper::State::overdubbing);
        }
        const auto routing = processor.routingState().chain;
        monitor.refresh(processor.meters(), processor.displayLatency());
        if (tunerView)
            tunerView->refresh();
        if (liveView)
        {
            const auto liveVisible = liveView->isVisible();
            toolbar.setLiveState(liveVisible, processor.monitorMuted());
            liveView->refresh(routing);
            if (liveVisible)
                return;
        }
        refreshMembership(routing);
        const auto targetAmp = ampTarget(routing);
        for (const auto slot : { Slot::amp, Slot::amp2 })
        {
            const auto model = processor.ampModel(slot);
            const auto custom = processor.assetStatus(slot).custom;
            gear.setAmpModel(slot, model, custom);
            chain.setAmpModel(slot, model);
            if (slot == targetAmp)
                gear.setAmpTarget(model, routing.contains(slot) && !custom, processor.effectEnabled(slot));
        }
        const auto targetCabinet = cabinetTarget(routing);
        for (const auto slot : { Slot::cabinet, Slot::cabinet2 })
        {
            const auto asset = processor.assetStatus(slot);
            gear.setCabinetModel(slot, asset.cabinet, asset.custom);
            chain.setCabinetModel(slot, asset.cabinet, asset.custom);
            if (slot == targetCabinet)
                gear.setCabinetTarget(asset.cabinet, routing.contains(slot) && !asset.custom,
                                      processor.effectEnabled(slot) && !processor.cabinetAutoBypassed(slot));
        }
        hardware.refresh();
        cabinet.refresh();
        if (namLibrary && namLibrary->isVisible())
            namLibrary->updateSampleRate(processor.displaySampleRate());
        for (const auto slot : defaultRackOrder)
        {
            const auto active = processor.effectEnabled(slot) && !processor.cabinetAutoBypassed(slot);
            gear.setActive(slot, active);
            chain.setActive(slot, active);
        }
        chain.refresh();
    }

    juce::PopupMenu createMidiPresetMenu()
    {
        const auto& assignments = *processor.standaloneMidiPresets();
        const juce::Component::SafePointer<Studio> safe(this);
        juce::PopupMenu assign, recall, clear;
        constexpr int programsPerGroup = 16;
        for (int first = MidiPresetPrograms::firstUserProgram; first < MidiPresetPrograms::programCount;
             first += programsPerGroup)
        {
            juce::PopupMenu range;
            const auto end = std::min(first + programsPerGroup, MidiPresetPrograms::programCount);
            for (int program = first; program < end; ++program)
            {
                const auto file = assignments.file(program);
                auto label = "Program " + String(program);
                if (file != juce::File {})
                {
                    label += "  " + library.presetDisplayName(file);
                    recall.addItem(label, [safe, program] { if (safe) safe->processor.recallMidiPreset(program); });
                    clear.addItem(label, [safe, program] { if (safe) safe->processor.clearMidiPreset(program); });
                }
                range.addItem(label, [safe, program] { if (safe) safe->chooseFile(PresetFileAction::load, Slot::count, program); });
            }
            assign.addSubMenu(String(first) + String::fromUTF8("–") + String(end - 1), range);
        }
        juce::PopupMenu menu;
        menu.addSectionHeader(String::fromUTF8("MIDI programs (0–127)"));
        if (processor.midiPresetError().isNotEmpty())
            menu.addSectionHeader(processor.midiPresetError());
        menu.addSubMenu("Assign preset file", assign);
        menu.addSubMenu("Recall assigned preset", recall, recall.getNumItems() > 0);
        menu.addSubMenu("Clear assignment", clear, clear.getNumItems() > 0);
        return menu;
    }

    void chooseFile(PresetFileAction action, Slot effect = Slot::count, std::optional<int> program = std::nullopt)
    {
        if (chooserOpen)
            return;
        const auto effectPreset = effect != Slot::count;
        const auto forSave = action == PresetFileAction::save;
        const auto extension = effectPreset ? ".cyfrinfx" : rigPresetExtension;
        const String title = program ? "Assign preset to MIDI program " + String(*program)
                           : action == PresetFileAction::favorite ? "Add preset to favorites"
                           : effectPreset ? (forSave ? "Save effect preset" : "Load effect preset")
                                          : (forSave ? "Export preset" : "Import preset");
        auto suggestedFile = program ? processor.standaloneMidiPresets()->file(*program) : juce::File {};
        if (action == PresetFileAction::favorite && library.userPresetDirectory().isDirectory())
            suggestedFile = library.userPresetDirectory();
        if (suggestedFile == juce::File {})
            suggestedFile = effectPreset && effectPresetDirectory.isDirectory()
                ? effectPresetDirectory : juce::File::getSpecialLocation(juce::File::userDocumentsDirectory);
        if (forSave)
        {
            const auto name = effectPreset ? ui::slotTitle(effect, processor.ampModel(effect))
                                           : processor.presetName();
            suggestedFile = suggestedFile.getChildFile(juce::File::createLegalFileName(name) + extension);
        }
        const auto filter = forSave || effectPreset ? String("*") + extension : rigPresetFileFilter();
        chooser = std::make_unique<juce::FileChooser>(title, suggestedFile, filter, true, false, this);
        chooserOpen = true;
        juce::Component::SafePointer<Studio> safe(this);
        chooser->launchAsync((forSave ? juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting
                                      : juce::FileBrowserComponent::openMode) | juce::FileBrowserComponent::canSelectFiles,
            [safe, action, forSave, effect, program](const juce::FileChooser& dialog)
            {
                if (safe == nullptr)
                    return;
                safe->chooserOpen = false;
                const auto file = dialog.getResult();
                if (file == juce::File())
                    return;
                if (program)
                {
                    if (!safe->processor.assignMidiPreset(*program, file))
                        juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon,
                            "Unable to assign MIDI preset", "Choose a valid Cyfrin Tone preset file.", {}, safe.getComponent());
                }
                else if (action == PresetFileAction::favorite)
                {
                    if (safe->processor.validatePresetFile(file))
                        safe->library.addFavorite(file);
                    else
                        juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon,
                            "Unable to add favorite", "Choose a valid Cyfrin Tone preset file.", {}, safe.getComponent());
                }
                else if (effect == Slot::count)
                    safe->transferRigPreset(file, forSave);
                else
                    safe->transferEffectPreset(file, effect, forSave);
            });
    }

    void transferRigPreset(const juce::File& file, bool forSave)
    {
        juce::MemoryBlock data;
        if (forSave)
        {
            const auto destination = file.hasFileExtension(rigPresetExtension) ? file : file.withFileExtension(rigPresetExtension);
            if (destination != file && (destination.exists() || destination.isSymbolicLink()))
            {
                juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon,
                    "Unable to export preset", "Choose a new preset filename. " + destination.getFileName() + " already exists.", {}, this);
                return;
            }
            processor.getStateInformation(data);
            if (!writePresetFile(destination, data.getData(), data.getSize()))
                juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon,
                    "Unable to export preset", destination.getFullPathName(), {}, this);
        }
        else if (!processor.importPresetFile(file))
        {
            juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon,
                "Unable to import preset", "Choose a valid Cyfrin Tone preset file.", {}, this);
        }
    }

    void transferEffectPreset(const juce::File& file, Slot effect, bool forSave)
    {
        if (forSave)
        {
            const auto settings = processor.exportEffectPreset(effect);
            if (settings.empty())
                juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon,
                    "Unable to save effect preset", "The effect needs to be installed in the signal chain.", {}, this);
            else if (!file.hasFileExtension("cyfrinfx"))
                juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon,
                    "Unable to save effect preset", "Choose a filename ending in .cyfrinfx.", {}, this);
            else if (!writePresetFile(file, settings.data(), settings.size()))
                juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon,
                    "Unable to save effect preset", file.getFullPathName(), {}, this);
            else
                effectPresetDirectory = file.getParentDirectory();
            return;
        }

        juce::FileInputStream input(file);
        std::array<char, effectPresetByteLimit + 1> data {};
        if (input.openedOk())
        {
            const auto bytes = input.read(data.data(), static_cast<int>(data.size()));
            if (bytes > 0 && input.isExhausted()
                && processor.importEffectPreset(effect, { data.data(), static_cast<std::size_t>(bytes) }))
            {
                effectPresetDirectory = file.getParentDirectory();
                return;
            }
        }
        juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon,
            "Unable to load effect preset", "Choose a valid .cyfrinfx preset for the selected effect type.", {}, this);
    }

    Editor& editor;
    Processor& processor;
    ui::StudioLook look;
    ui::HardwareStage hardware;
    ui::CabinetPanel cabinet;
    ui::PresetLibrary library;
    ui::GearBrowser gear;
    ui::SignalChain chain;
    ui::MonitorView monitor;
    StudioTooltips tooltips { *this, monitor, library };
    ui::StudioToolbar toolbar;
    juce::Value waveformColour { 1 };
    std::unique_ptr<ui::RecorderView> recorderView;
    std::unique_ptr<ui::PracticeView> practiceView;
    std::unique_ptr<ui::LooperView> looperView;
    std::unique_ptr<ui::LiveView> liveView;
    std::unique_ptr<ui::SpectrumView> spectrumView;
    std::unique_ptr<ui::OscilloscopeView> oscilloscopeView;
    std::unique_ptr<ui::TunerView> tunerView;
    std::unique_ptr<ui::ToneMatchView> toneMatchView;
    std::unique_ptr<ui::NamCaptureSetup> namCaptureSetup;
    std::unique_ptr<ui::NamLibraryView> namLibrary;
    juce::Component::SafePointer<juce::DocumentWindow> standaloneWindow;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::File effectPresetDirectory;
    String displayedPreset;
    std::optional<SlotMask> displayedModules;
    Slot selectedEffect = Slot::count, selectedHardware = Slot::count;
    bool chooserOpen = false;
    UiPreferences uiPreferences = readUiPreferences();
    bool showPresetsInCompactWindow = false;
    float appliedUiScale = 1.0f;
};

Editor::Editor(Processor& processor) : AudioProcessorEditor(processor), studio(std::make_unique<Studio>(*this, processor))
{
    addAndMakeVisible(*studio);
    setResizable(true, true);
    const auto standalone = processor.standaloneMidiSwitches() != nullptr;
    setResizeLimits(minimumEditorWidth, minimumEditorHeight,
                    standalone ? maximumStandaloneEditorSize : maximumEditorWidth,
                    standalone ? maximumStandaloneEditorSize : maximumEditorHeight);
    setSize(defaultEditorWidth, defaultEditorHeight);
}
Editor::~Editor() = default;
void Editor::setStandaloneInputStatus(bool available, bool muted) { studio->setInputStatus(available, muted); }
bool Editor::prepareRecorderForQuit() { return studio->prepareRecorderForQuit(); }
void Editor::paint(juce::Graphics& graphics) { graphics.fillAll(background); }
void Editor::resized()
{
    studio->layoutEditor();
}
} // namespace cyfrin
