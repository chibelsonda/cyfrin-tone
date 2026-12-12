#include "ui/screens/Editor.h"

#include "features/presets/EffectPreset.h"
#include "apps/plugin/Processor.h"
#include "ui/hardware/CabinetPanel.h"
#include "ui/components/GearBrowser.h"
#include "ui/hardware/HardwareStage.h"
#include "ui/hardware/StudioDevices.h"
#include "ui/components/MonitorView.h"
#include "ui/components/NamLibraryView.h"
#include "ui/components/PresetLibrary.h"
#include "ui/components/SignalChain.h"
#include "ui/theme/StudioTheme.h"
#include "ui/components/StudioToolbar.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <optional>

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

bool writePreset(const juce::File& file, const void* data, std::size_t size)
{
    juce::TemporaryFile temporary(file);
    return temporary.getFile().replaceWithData(data, size) && temporary.overwriteTargetFileWithTemporary();
}
} // namespace

struct Editor::Studio final : juce::Component, private juce::Timer, private juce::KeyListener
{
    Studio(Editor& hostEditor, Processor& owner)
        : editor(hostEditor), processor(owner),
          hardware(owner), cabinet(owner), chain(owner), monitor(owner), toolbar(owner)
    {
        setLookAndFeel(&look);
        for (auto* child : std::array<juce::Component*, 7> { &toolbar, &library, &hardware, &cabinet,
                                                            &gear, &chain, &monitor })
            addAndMakeVisible(*child);

        toolbar.onPresetSelect = [this](int id) { applyPreset(id); };
        toolbar.onPresetStep = [this](int delta) { movePreset(delta); };
        toolbar.onPrecisionChange = [this](bool enabled) { hardware.setPrecision(enabled); };
        toolbar.onFullscreenToggle = [this] { toggleFullscreen(); };
        library.onSelect = [this](int id) { applyPreset(id); };
        library.onSave = [this] { chooseFile(true); };
        library.onLoad = [this] { chooseFile(false); };
        gear.onSelect = [this](Slot effect) { selectGear(effect); };
        gear.onAmpSelect = [this](AmpModel model) { selectAmp(model); };
        gear.onCabinetSelect = [this](CabinetModel model) { selectCabinet(model); };
        chain.onSelect = [this](Slot effect) { showDevice(effect); };
        chain.onEffectPresetFile = [this](Slot effect, bool forSave) { chooseFile(forSave, effect); };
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

    bool toggleFullscreen() { return setFullscreen(!isFullscreen()); }

    void parentHierarchyChanged() override
    {
        if (!toolbar.supportsFullscreen())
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

    void resized() override
    {
        auto area = getLocalBounds();
        const auto compact = area.getHeight() < 700 || area.getWidth() < 980;
        constexpr int gap = 5;
        toolbar.setBounds(area.removeFromTop(ui::StudioToolbar::height));
        monitor.setBounds(area.removeFromBottom(compact ? 58 : 66));
        area.reduce(gap, gap);
        const auto width = area.getWidth();
        library.setBounds(area.removeFromLeft(std::clamp(width * 16 / 100, 123, 280)));
        area.removeFromLeft(gap);
        gear.setBounds(area.removeFromRight(std::clamp(width * 21 / 100, 150, 360)));
        area.removeFromRight(gap);

        chain.setBounds(area.removeFromBottom(chain.preferredHeight(compact)));
        area.removeFromBottom(gap);
        if (namLibrary)
            namLibrary->setBounds(area);
        if (cabinet.isVisible())
        {
            cabinet.setBounds(area.removeFromBottom(area.getHeight() * 36 / 100));
            area.removeFromBottom(gap);
        }
        hardware.setBounds(area);
    }

private:
    bool keyPressed(const juce::KeyPress& key, juce::Component*) override
    {
        if (key == juce::KeyPress(juce::KeyPress::F11Key))
            return toggleFullscreen();
        if (key == juce::KeyPress(juce::KeyPress::escapeKey) && isFullscreen())
            return setFullscreen(false);
        return false;
    }

    bool isFullscreen() const
    {
        const auto* window = standaloneWindow.getComponent();
        return window != nullptr && juce::Desktop::getInstance().getKioskModeComponent() == window;
    }

    bool setFullscreen(bool enabled)
    {
        auto* window = standaloneWindow.getComponent();
        if (window == nullptr || window->getPeer() == nullptr || enabled == isFullscreen())
            return false;

        auto& desktop = juce::Desktop::getInstance();
        if (enabled)
        {
            const auto* display = desktop.getDisplays().getDisplayForRect(window->getScreenBounds());
            if (display == nullptr)
                return false;

            const auto bounds = display->totalArea;
            normalTitleBarHeight = window->getTitleBarHeight();
            editor.setResizeLimits(1, 1,
                                   std::max(maximumEditorWidth, bounds.getWidth()),
                                   std::max(maximumEditorHeight, bounds.getHeight()));
            desktop.setKioskModeComponent(window, false);
            window->setTitleBarHeight(0);
        }
        else
        {
            window->setTitleBarHeight(normalTitleBarHeight);
            desktop.setKioskModeComponent(nullptr);
            editor.setResizeLimits(minimumEditorWidth, minimumEditorHeight,
                                   maximumEditorWidth, maximumEditorHeight);
        }

        toolbar.setFullscreen(enabled);
        return true;
    }

    void detachFromWindow()
    {
        if (auto* window = standaloneWindow.getComponent())
        {
            window->removeKeyListener(this);
            if (isFullscreen())
                setFullscreen(false);
        }
        standaloneWindow = nullptr;
    }

    void applyPreset(int id)
    {
        const auto choices = studioPresets();
        if (id < 1 || static_cast<std::size_t>(id) > choices.size())
            return;
        const auto& selected = choices[static_cast<std::size_t>(id - 1)];
        processor.setValues(selected.values);
        processor.setPresetName(String::fromUTF8(selected.name));
        processor.resetRouting();
        for (const auto slot : { Slot::cabinet, Slot::cabinet2 })
            processor.setKeepCabinetWithCapture(slot, false);
        if (ampModelFor(param(selected.values, Param::ampModel)) != AmpModel::vesper)
            processor.requestAsset(Slot::amp, {});
        const auto currentCabinet = processor.assetStatus(Slot::cabinet);
        if (selected.cabinet != CabinetModel::foundry
            || (param(selected.values, Param::cabOn) >= 0.5f && !currentCabinet.custom))
            processor.selectCabinetModel(Slot::cabinet, selected.cabinet, true);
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
                menu.addItem("Browse NAM library", NamModel::available(), false, [safe, slot]
                {
                    if (safe != nullptr)
                        safe->openNamLibrary(slot);
                });
            menu.addItem(effect == Effect::amp ? "Use circuit model" : "Use factory IR", [safe, slot]
            {
                if (safe != nullptr)
                    safe->processor.requestAsset(slot, {});
            });
        }
        menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&target).withDeletionCheck(*this));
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

    void timerCallback() override
    {
        refreshPreset();
        toolbar.refresh();
        const auto routing = processor.routingState().chain;
        refreshMembership(routing);
        for (const auto slot : { Slot::amp, Slot::amp2 })
        {
            const auto model = processor.ampModel(slot);
            gear.setAmpModel(slot, model);
            chain.setAmpModel(slot, model);
        }
        const auto target = ampTarget(routing);
        gear.setAmpTarget(processor.ampModel(target), routing.contains(target) && !processor.assetStatus(target).custom,
                          processor.effectEnabled(target));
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
        monitor.refresh(processor.meters(), processor.displayLatency());
    }

    void chooseFile(bool forSave, Slot effect = Slot::count)
    {
        if (chooserOpen)
            return;
        const auto effectPreset = effect != Slot::count;
        const auto extension = effectPreset ? ".cyfrinfx" : ".cyfrin";
        const String title = effectPreset ? (forSave ? "Save effect preset" : "Load effect preset")
                                          : (forSave ? "Export preset" : "Import preset");
        auto suggestedFile = effectPreset && effectPresetDirectory.isDirectory()
            ? effectPresetDirectory : juce::File::getSpecialLocation(juce::File::userDocumentsDirectory);
        if (forSave)
        {
            const auto name = effectPreset ? ui::slotTitle(effect, processor.ampModel(effect))
                                           : processor.presetName();
            suggestedFile = suggestedFile.getChildFile(juce::File::createLegalFileName(name) + extension);
        }
        chooser = std::make_unique<juce::FileChooser>(title, suggestedFile, String("*") + extension, true, false, this);
        chooserOpen = true;
        juce::Component::SafePointer<Studio> safe(this);
        chooser->launchAsync((forSave ? juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting
                                      : juce::FileBrowserComponent::openMode) | juce::FileBrowserComponent::canSelectFiles,
            [safe, forSave, effect](const juce::FileChooser& dialog)
            {
                if (safe == nullptr)
                    return;
                safe->chooserOpen = false;
                const auto file = dialog.getResult();
                if (file == juce::File())
                    return;
                if (effect == Slot::count)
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
            processor.getStateInformation(data);
            if (!writePreset(file.withFileExtension("cyfrin"), data.getData(), data.getSize()))
                juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon,
                    "Unable to export preset", file.getFullPathName());
        }
        else if (file.getSize() > 65536 || !file.loadFileAsData(data)
                 || !processor.importState(data.getData(), static_cast<int>(data.getSize())))
        {
            juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon,
                "Unable to import preset", "Choose a valid Cyfrin Tone preset file.");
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
            else if (!writePreset(file, settings.data(), settings.size()))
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
    ui::StudioToolbar toolbar;
    std::unique_ptr<ui::NamLibraryView> namLibrary;
    juce::Component::SafePointer<juce::DocumentWindow> standaloneWindow;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::File effectPresetDirectory;
    String displayedPreset;
    std::optional<SlotMask> displayedModules;
    Slot selectedEffect = Slot::count, selectedHardware = Slot::count;
    int normalTitleBarHeight = 0;
    bool chooserOpen = false;
};

Editor::Editor(Processor& processor) : AudioProcessorEditor(processor), studio(std::make_unique<Studio>(*this, processor))
{
    addAndMakeVisible(*studio);
    setResizable(true, true);
    setResizeLimits(minimumEditorWidth, minimumEditorHeight, maximumEditorWidth, maximumEditorHeight);
    setSize(defaultEditorWidth, defaultEditorHeight);
}
Editor::~Editor() = default;
void Editor::paint(juce::Graphics& graphics) { graphics.fillAll(background); }
void Editor::resized()
{
    const auto width = static_cast<float>(getWidth());
    const auto height = static_cast<float>(getHeight());
    const auto scale = std::clamp(std::min(width / defaultEditorWidth, height / defaultEditorHeight), 1.0f, 2.0f);
    studio->setTransform(juce::AffineTransform::scale(scale));
    studio->setSize(static_cast<int>(std::ceil(width / scale)), static_cast<int>(std::ceil(height / scale)));
}
void Editor::toggleFullscreen() { studio->toggleFullscreen(); }
} // namespace cyfrin
