#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_audio_plugin_client/detail/juce_PluginUtilities.h>
#include <juce_audio_plugin_client/Standalone/juce_StandaloneFilterWindow.h>

#include "apps/plugin/Processor.h"
#include "features/midi/MidiPresetPrograms.h"
#include "features/midi/MidiSwitches.h"
#include "ui/screens/Editor.h"
#include "ui/theme/StudioTheme.h"

namespace cyfrin
{
namespace
{
constexpr auto midiAssignments = "midiSwitchAssignments";
constexpr auto midiPresetAssignments = "midiPresetAssignments";

class FullscreenTitleButton final : public juce::Button
{
public:
    FullscreenTitleButton() : Button("Fullscreen")
    {
        setTooltip("Enter fullscreen (F11)");
    }

    void paintButton(juce::Graphics& graphics, bool hovered, bool pressed) override
    {
        const auto bounds = getLocalBounds().toFloat();
        if (hovered || pressed)
        {
            graphics.setColour(juce::Colours::white.withAlpha(pressed ? 0.17f : 0.09f));
            graphics.fillRoundedRectangle(bounds.reduced(2.0f), 3.0f);
        }

        graphics.setColour(ui::foreground);
        graphics.drawRect(bounds.withSizeKeepingCentre(10.0f, 10.0f), 1.2f);
    }
};

class WindowLook final : public juce::LookAndFeel_V4
{
public:
    WindowLook()
        : LookAndFeel_V4(ColourScheme(ui::background, ui::panel, ui::raised, ui::border, ui::foreground,
                                      ui::accent, ui::foreground, ui::amberDark, ui::foreground))
    {
    }

    juce::Button* createDocumentWindowButton(int buttonType) override
    {
        if (buttonType == juce::DocumentWindow::maximiseButton)
            return new FullscreenTitleButton;
        return LookAndFeel_V4::createDocumentWindowButton(buttonType);
    }
};

class StandaloneWindow final : public juce::StandaloneFilterWindow
{
public:
    StandaloneWindow(const juce::String& title, std::unique_ptr<juce::StandalonePluginHolder> holder)
        : StandaloneFilterWindow(title, ui::background, std::move(holder))
    {
        setLookAndFeel(&look);
        setTitleBarButtonsRequired(minimiseButton | maximiseButton | closeButton, false);
    }

    ~StandaloneWindow() override { setLookAndFeel(nullptr); }

    void maximiseButtonPressed() override
    {
        if (auto* processor = getAudioProcessor())
            if (auto* editor = dynamic_cast<Editor*>(processor->getActiveEditor()))
                editor->toggleFullscreen();
    }

private:
    WindowLook look;
};
} // namespace

class Standalone final : public juce::JUCEApplication
{
public:
    const juce::String getApplicationName() override { return "Cyfrin Tone"; }
    const juce::String getApplicationVersion() override { return JucePlugin_VersionString; }

    void initialise(const juce::String&) override
    {
        juce::PropertiesFile::Options storage;
        storage.applicationName = getApplicationName();
        storage.filenameSuffix = ".settings";
        const auto xdgConfig = juce::SystemStats::getEnvironmentVariable("XDG_CONFIG_HOME", {});
        const auto configDirectory = juce::File::isAbsolutePath(xdgConfig)
            ? juce::File(xdgConfig)
            : juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory);
        storage.folderName = configDirectory.getChildFile("Cyfrin").getFullPathName();
        storage.osxLibrarySubFolder = "Application Support";
        properties.setStorageParameters(storage);

        auto* settings = properties.getUserSettings();
        auto holder = std::make_unique<juce::StandalonePluginHolder>(settings, false);
        if (auto* processor = dynamic_cast<Processor*>(holder->processor.get()); processor && settings)
        {
            auto& switches = *processor->standaloneMidiSwitches();
            if (const auto saved = settings->getXmlValue(midiAssignments))
                switches.restoreAssignments(*saved);
            else
                switches.restoreLegacyLooperAssignments(settings->getValue("looperMidiAssignments"));
            if (const auto saved = settings->getXmlValue(midiPresetAssignments))
                processor->standaloneMidiPresets()->restoreAssignments(*saved);
        }
        window = std::make_unique<StandaloneWindow>(getApplicationName(), std::move(holder));
        window->setVisible(true);
    }

    void systemRequestedQuit() override
    {
        if (juce::ModalComponentManager::getInstance()->cancelAllModalComponents())
        {
            juce::Timer::callAfterDelay(100, []()
            {
                if (auto* app = juce::JUCEApplicationBase::getInstance())
                    app->systemRequestedQuit();
            });
            return;
        }
        if (window != nullptr)
            window->pluginHolder->savePluginState();
        quit();
    }

    void shutdown() override
    {
        if (auto* settings = properties.getUserSettings(); window != nullptr && settings != nullptr)
            if (auto* processor = dynamic_cast<Processor*>(window->getAudioProcessor()))
            {
                settings->setValue(midiAssignments, processor->standaloneMidiSwitches()->saveAssignments().get());
                settings->setValue(midiPresetAssignments, processor->standaloneMidiPresets()->saveAssignments().get());
            }
        window.reset();
        properties.saveIfNeeded();
    }

private:
    juce::ApplicationProperties properties;
    std::unique_ptr<StandaloneWindow> window;
};
} // namespace cyfrin

START_JUCE_APPLICATION(cyfrin::Standalone)
