#include "juce/Editor.h"

#include "juce/Processor.h"
#include "juce/ui/CabinetPanel.h"
#include "juce/ui/GearBrowser.h"
#include "juce/ui/HardwareStage.h"
#include "juce/ui/MonitorView.h"
#include "juce/ui/PresetLibrary.h"
#include "juce/ui/SignalChain.h"
#include "juce/ui/StudioTheme.h"
#include "juce/ui/StudioToolbar.h"

#include <algorithm>
#include <array>
#include <cmath>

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
} // namespace

struct Editor::Studio final : juce::Component, private juce::Timer, private juce::KeyListener
{
    Studio(Editor& hostEditor, Processor& owner)
        : editor(hostEditor), processor(owner),
          hardware(owner), cabinet(owner), monitor(owner), toolbar(owner)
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
        gear.onSelect = chain.onSelect = [this](Effect effect) { showDevice(effect); };
        showDevice(Effect::amp);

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

        chain.setBounds(area.removeFromBottom(compact ? 79 : 105));
        area.removeFromBottom(gap);
        cabinet.setBounds(area.removeFromBottom(area.getHeight() * 36 / 100));
        area.removeFromBottom(gap);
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
        processor.setOrder(serialOrder);
        processor.setPresetName(selected.name);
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

    void showDevice(Effect effect)
    {
        const auto showCabinet = effect == Effect::cabinet;
        if (!showCabinet)
        {
            hardware.show(effect);
            gear.setSelected(effect);
        }
        cabinet.setSelected(showCabinet);
        chain.setSelected(effect);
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
        hardware.refresh();
        cabinet.refresh();
        for (const auto effect : { Effect::amp, Effect::drive })
        {
            const auto active = hardware.isActive(effect);
            gear.setActive(effect, active);
            chain.setActive(effect, active);
        }
        chain.setActive(Effect::cabinet, cabinet.isActive());
        chain.setOrder(processor.order());
        monitor.refresh(processor.meters());
    }

    void chooseFile(bool forSave)
    {
        if (chooserOpen)
            return;
        auto suggestedFile = juce::File::getSpecialLocation(juce::File::userDocumentsDirectory);
        if (forSave)
            suggestedFile = suggestedFile.getChildFile(juce::File::createLegalFileName(processor.presetName()) + ".cyfrin");
        chooser = std::make_unique<juce::FileChooser>(forSave ? "Export preset" : "Import preset",
                                                     suggestedFile, "*.cyfrin", true, false, this);
        chooserOpen = true;
        juce::Component::SafePointer<Studio> safe(this);
        chooser->launchAsync((forSave ? juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting
                                      : juce::FileBrowserComponent::openMode) | juce::FileBrowserComponent::canSelectFiles,
            [safe, forSave](const juce::FileChooser& dialog)
            {
                if (safe == nullptr)
                    return;
                safe->chooserOpen = false;
                const auto file = dialog.getResult();
                if (file == juce::File())
                    return;
                juce::MemoryBlock data;
                if (forSave)
                {
                    safe->processor.getStateInformation(data);
                    juce::TemporaryFile temporary(file.withFileExtension("cyfrin"));
                    if (!temporary.getFile().replaceWithData(data.getData(), data.getSize())
                        || !temporary.overwriteTargetFileWithTemporary())
                        juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon,
                            "Unable to export preset", file.getFullPathName());
                }
                else if (file.getSize() > 65536 || !file.loadFileAsData(data)
                         || !safe->processor.importState(data.getData(), static_cast<int>(data.getSize())))
                {
                    juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon,
                        "Unable to import preset", "Choose a valid Cyfrin Tone preset file.");
                }
            });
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
    juce::Component::SafePointer<juce::DocumentWindow> standaloneWindow;
    std::unique_ptr<juce::FileChooser> chooser;
    String displayedPreset;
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
