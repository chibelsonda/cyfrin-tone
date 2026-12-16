#include "apps/standalone/AudioDeviceRecovery.h"
#include "apps/standalone/AudioSettingsView.h"
#include "features/recorder/RecorderInputs.h"
#include "features/neural-modeling/NamReampDevice.h"

#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_audio_plugin_client/detail/juce_PluginUtilities.h>
#include <juce_audio_plugin_client/Standalone/juce_StandaloneFilterWindow.h>

// JUCE's plug-in client defines type aliases as macros. Keep them inside its headers.
#undef Component
#undef Point

#include "apps/plugin/Processor.h"
#include "features/looper/PerformanceLooper.h"
#include "features/midi/MidiPresetPrograms.h"
#include "features/midi/MidiSwitches.h"
#include "features/recorder/Recorder.h"
#include "ui/screens/Editor.h"
#include "ui/theme/StudioTheme.h"

#if JUCE_MAC
#include "apps/standalone/MacWindowZoom.h"
#elif JUCE_LINUX
#include <X11/Xatom.h>
#include <X11/Xlib.h>
// Xlib uses this name for an event constant. Window shortcuts use the JUCE type.
#undef KeyPress
#endif

#include <algorithm>
#include <optional>

namespace cyfrin
{
namespace
{
constexpr auto midiAssignments = "midiSwitchAssignments";
constexpr auto midiPresetAssignments = "midiPresetAssignments";
constexpr auto clearLiveTails = "clearLiveTails";
constexpr auto looperLevel = "looperLevelDb";
constexpr auto looperQuantize = "looperBarQuantization";
constexpr auto looperTempoSync = "looperTempoSync";

#if JUCE_LINUX
class X11Maximize final
{
public:
    X11Maximize()
    {
        if (display == nullptr)
            return;

        root = DefaultRootWindow(display.get());
        state = XInternAtom(display.get(), "_NET_WM_STATE", True);
        horizontal = XInternAtom(display.get(), "_NET_WM_STATE_MAXIMIZED_HORZ", True);
        vertical = XInternAtom(display.get(), "_NET_WM_STATE_MAXIMIZED_VERT", True);
        const auto supported = XInternAtom(display.get(), "_NET_SUPPORTED", True);
        available = containsMaximizeAtoms(root, supported);
    }

    bool isAvailable() const { return available; }

    bool isMaximized(Window window) const { return containsMaximizeAtoms(window, state); }

    void request(Window window, bool maximize) const
    {
        XEvent event {};
        event.xclient.type = ClientMessage;
        event.xclient.display = display.get();
        event.xclient.window = window;
        event.xclient.message_type = state;
        event.xclient.format = 32;
        event.xclient.data.l[0] = maximize ? 1 : 0;
        event.xclient.data.l[1] = static_cast<long>(horizontal);
        event.xclient.data.l[2] = static_cast<long>(vertical);
        event.xclient.data.l[3] = 1;
        XSendEvent(display.get(), root, False, SubstructureRedirectMask | SubstructureNotifyMask, &event);
        XFlush(display.get());
    }

private:
    bool containsMaximizeAtoms(Window window, Atom property) const
    {
        if (state == None || property == None || horizontal == None || vertical == None || window == None)
            return false;

        Atom type = None;
        int format = 0;
        unsigned long count = 0, remaining = 0;
        unsigned char* data = nullptr;
        const auto result = XGetWindowProperty(display.get(), window, property, 0, 1024, False, XA_ATOM,
                                               &type, &format, &count, &remaining, &data);
        const std::unique_ptr<unsigned char, decltype(&XFree)> storage(data, XFree);
        if (result != Success || type != XA_ATOM || format != 32 || count == 0 || data == nullptr)
            return false;

        const auto* atoms = reinterpret_cast<const Atom*>(data);
        const auto* end = atoms + count;
        return std::find(atoms, end, horizontal) != end && std::find(atoms, end, vertical) != end;
    }

    std::unique_ptr<Display, decltype(&XCloseDisplay)> display { XOpenDisplay(nullptr), XCloseDisplay };
    Window root = None;
    Atom state = None, horizontal = None, vertical = None;
    bool available = false;
};

#endif

/// Owns desktop window commands and the device bridge shared by the standalone editor.
class StandaloneWindow final : public juce::StandaloneFilterWindow, public Editor::WindowControls, private juce::Timer
{
public:
    /// Install the native frame and bind the NAM bridge to the standalone device manager.
    StandaloneWindow(const juce::String& title, std::unique_ptr<juce::StandalonePluginHolder> holder)
        : StandaloneFilterWindow(title, ui::background, std::move(holder)),
          reamp(getDeviceManager(), pluginHolder->namReamp, [this] { return reampStartError(); })
    {
        setTitleBarButtonsRequired(minimiseButton | maximiseButton | closeButton, false);
        setUsingNativeTitleBar(true);
        // The JUCE wrapper's Options button belongs to its custom title bar. Keep it out of keyboard navigation.
        for (auto* child : getChildren())
            if (child->getName() == "Options")
                child->setVisible(false);

        setIcon(ui::appIcon());
#if JUCE_LINUX
        if (auto* peer = getPeer())
            peer->setIcon(ui::appIcon());
#endif
        timerCallback();
        startTimerHz(8);
    }

    /// Release editor clients before destroying their window-owned device bridge.
    ~StandaloneWindow() override
    {
        stopTimer();
        reamp.cancel();
        clearContentComponent();
    }

    /// Send the title bar and native window close through the Recorder-aware application quit path.
    void closeButtonPressed() override
    {
        if (auto* app = juce::JUCEApplicationBase::getInstance())
            app->systemRequestedQuit();
    }

    void showAudioSettings() override { pluginHolder->showAudioSettingsDialog(); }

    void showWindowSettings(juce::Component& anchor) override
    {
        // Use the wrapper's command IDs so settings and state files follow its existing paths.
        juce::PopupMenu menu;
        menu.addItem(1, "Audio/MIDI Settings...");
        menu.addSeparator();
        menu.addItem(2, "Save current state...");
        menu.addItem(3, "Load a saved state...");
        menu.addSeparator();
        menu.addItem(4, "Reset to default state");
        menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(anchor).withDeletionCheck(*this),
            [safe = SafePointer<StandaloneWindow>(this)](int result)
            {
                if (safe != nullptr)
                    safe->handleMenuResult(result);
            });
    }

    NamReampDevice* namReampDevice() noexcept override { return &reamp; }

private:
    /// Handle desktop shortcuts after the focused editor control has had a chance to consume them.
    bool keyPressed(const juce::KeyPress& key) override
    {
        if (key == juce::KeyPress(juce::KeyPress::F11Key))
        {
            setWindowMaximized(!isWindowMaximized());
            return true;
        }
        if (key == juce::KeyPress(juce::KeyPress::escapeKey) && isWindowMaximized())
        {
            setWindowMaximized(false);
            return true;
        }
        return juce::StandaloneFilterWindow::keyPressed(key);
    }

    /// Read the desktop maximize state so the keyboard shortcuts can restore it.
    bool isWindowMaximized() const
    {
#if JUCE_MAC
        return isFullScreen() || isMacWindowZoomed(nativeWindowHandle());
#elif JUCE_LINUX
        if (x11Maximize.isAvailable())
            return x11Maximize.isMaximized(reinterpret_cast<Window>(nativeWindowHandle()));
        return fallbackRestoreBounds.has_value();
#else
        return isFullScreen();
#endif
    }

    /// Invoke the platform window operation from a desktop shortcut.
    void setWindowMaximized(bool enabled)
    {
#if JUCE_MAC
        // The green native control can enter full screen. F11 uses AppKit zoom for the work area.
        if (!enabled && isFullScreen())
        {
            if (auto* peer = getPeer())
                peer->setFullScreen(false);
            return;
        }
        setMacWindowZoomed(nativeWindowHandle(), enabled);
#elif JUCE_LINUX
        if (const auto window = reinterpret_cast<Window>(nativeWindowHandle()); x11Maximize.isAvailable() && window != None)
            x11Maximize.request(window, enabled);
        else
            maximizeWithoutWindowManager(enabled);
#else
        // With a native title bar JUCE maps this to the OS maximize and restore operations on Windows.
        setFullScreen(enabled);
#endif
    }

    /// Reject competing audio tasks and require both user-controlled mute switches before a raw send.
    juce::String reampStartError() const
    {
        auto* processor = dynamic_cast<Processor*>(pluginHolder->processor.get());
        if (processor == nullptr || !processor->monitorMuted() || !static_cast<bool>(pluginHolder->getMuteInputValue().getValue()))
            return "Enable Mute audio input and Mute app playback in Audio settings before capture.";
        if (pluginHolder->audioLoopback.active())
            return "Finish the audio loopback measurement first.";
        if (auto* recorder = processor->standaloneRecorder(); recorder != nullptr && Recorder::busy(recorder->state()))
            return "Finish the Recorder take first.";
        return {};
    }

    /// Refresh input availability and finalize a take if ALSA exits without delivering a device-stop callback.
    void timerCallback() override
    {
#if JUCE_LINUX
        // ALSA exits its audio thread after an unplug. Closing the retained device releases the Recorder before a retry.
        if (getDeviceManager().getCurrentAudioDeviceType() == "ALSA")
            closeStoppedAudioDevice(getDeviceManager());
#endif
        auto& muted = pluginHolder->getMuteInputValue();
        const auto available = muteUnavailableInput(getDeviceManager(), muted);
        if (auto* editor = dynamic_cast<Editor*>(getAudioProcessor()->getActiveEditor()))
            editor->setStandaloneInputStatus(available, static_cast<bool>(muted.getValue()));
    }

#if JUCE_MAC || JUCE_LINUX
    /// Return the native handle owned by the current peer, which JUCE may replace on a style change.
    void* nativeWindowHandle() const
    {
        const auto* peer = getPeer();
        return peer != nullptr ? peer->getNativeHandle() : nullptr;
    }
#endif

#if JUCE_LINUX
    /// Preserve keyboard maximize on X11 sessions without EWMH maximize support.
    void maximizeWithoutWindowManager(bool enabled)
    {
        if (enabled && !fallbackRestoreBounds)
        {
            if (const auto* display = juce::Desktop::getInstance().getDisplays().getDisplayForRect(getScreenBounds()))
            {
                fallbackRestoreBounds = getBounds();
                auto workArea = display->userArea;
                if (const auto* peer = getPeer())
                    if (const auto frame = peer->getFrameSizeIfPresent())
                        frame->subtractFrom(workArea);
                setBounds(workArea);
            }
        }
        else if (!enabled && fallbackRestoreBounds)
        {
            const auto bounds = *fallbackRestoreBounds;
            fallbackRestoreBounds.reset();
            setBounds(bounds);
        }
    }

    X11Maximize x11Maximize;
    std::optional<juce::Rectangle<int>> fallbackRestoreBounds;
#endif

    NamReampDevice reamp;
};
} // namespace

class Standalone final : public juce::JUCEApplication
{
public:
    const juce::String getApplicationName() override { return "Cyfrin Tone"; }
    const juce::String getApplicationVersion() override { return JucePlugin_VersionString; }

    /// Restore the audio device, rig, and standalone controls before creating the editor.
    void initialise(const juce::String&) override
    {
        juce::LookAndFeel::setDefaultLookAndFeel(&ui::modalLook());
        juce::PropertiesFile::Options storage;
        storage.applicationName = getApplicationName();
        storage.filenameSuffix = ".settings";
#if JUCE_LINUX
        const auto xdgConfig = juce::SystemStats::getEnvironmentVariable("XDG_CONFIG_HOME", {});
        const auto configDirectory = juce::File::isAbsolutePath(xdgConfig)
            ? juce::File(xdgConfig)
            : juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory);
        storage.folderName = configDirectory.getChildFile("Cyfrin").getFullPathName();
#endif
        storage.osxLibrarySubFolder = "Application Support";
        properties.setStorageParameters(storage);

        auto* settings = properties.getUserSettings();
        const auto firstLaunch = settings != nullptr && !settings->getFile().existsAsFile();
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
            processor->setLiveTailMode(settings->getBoolValue(clearLiveTails) ? Processor::LiveTailMode::clear
                                                                            : Processor::LiveTailMode::keepMatching);
            if (auto* looper = processor->standaloneLooper())
            {
                looper->setLevel(static_cast<float>(settings->getDoubleValue(looperLevel, PerformanceLooper::maximumLevel)));
                looper->setBarQuantization(settings->getBoolValue(looperQuantize));
                looper->setTempoSync(settings->getBoolValue(looperTempoSync));
            }
        }
        window = std::make_unique<StandaloneWindow>(getApplicationName(), std::move(holder));
        window->setVisible(true);
        if (firstLaunch)
        {
            juce::MessageManager::callAsync([owner = StandaloneWindow::SafePointer<StandaloneWindow>(window.get())]
            {
                if (owner != nullptr)
                    owner->showAudioSettings();
            });
        }
    }

    /// Finish any active Recorder take without blocking the message thread, then save the arrangement and app state.
    void systemRequestedQuit() override
    {
        if (juce::ModalComponentManager::getInstance()->cancelAllModalComponents())
        {
            retryQuit();
            return;
        }
        if (window != nullptr)
        {
            auto* processor = window->getAudioProcessor();
            if (auto* editor = processor != nullptr ? dynamic_cast<Editor*>(processor->getActiveEditor()) : nullptr;
                editor != nullptr && !editor->prepareRecorderForQuit())
            {
                window->setName(getApplicationName() + juce::String::fromUTF8(" — Finishing recording…"));
                editor->setEnabled(false);
                retryQuit();
                return;
            }
            window->pluginHolder->savePluginState();
        }
        quit();
    }

    /// Save standalone preferences while the processor is available, then destroy the window.
    void shutdown() override
    {
        if (auto* settings = properties.getUserSettings(); window != nullptr && settings != nullptr)
            if (auto* processor = dynamic_cast<Processor*>(window->getAudioProcessor()))
            {
                settings->setValue(midiAssignments, processor->standaloneMidiSwitches()->saveAssignments().get());
                settings->setValue(midiPresetAssignments, processor->standaloneMidiPresets()->saveAssignments().get());
                settings->setValue(clearLiveTails, processor->liveTailMode() == Processor::LiveTailMode::clear);
                if (const auto* looper = processor->standaloneLooper())
                {
                    settings->setValue(looperLevel, looper->level());
                    settings->setValue(looperQuantize, looper->barQuantization());
                    settings->setValue(looperTempoSync, looper->tempoSync());
                }
            }
        window.reset();
        juce::LookAndFeel::setDefaultLookAndFeel(nullptr);
        properties.saveIfNeeded();
    }

private:
    /// Coalesce repeated close requests while the modal UI or recorder worker is still active.
    void retryQuit()
    {
        if (quitRetryPending)
            return;
        quitRetryPending = true;
        juce::Timer::callAfterDelay(100, []
        {
            if (auto* app = dynamic_cast<Standalone*>(juce::JUCEApplicationBase::getInstance()))
            {
                app->quitRetryPending = false;
                app->systemRequestedQuit();
            }
        });
    }

    juce::ApplicationProperties properties;
    std::unique_ptr<StandaloneWindow> window;
    bool quitRetryPending = false;
};
} // namespace cyfrin

START_JUCE_APPLICATION(cyfrin::Standalone)
