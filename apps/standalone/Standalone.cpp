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
#include "features/midi/MidiPresetPrograms.h"
#include "features/midi/MidiSwitches.h"
#include "features/recorder/Recorder.h"
#include "ui/screens/Editor.h"
#include "ui/theme/StudioTheme.h"

#if JUCE_LINUX
#include <X11/Xatom.h>
#include <X11/Xlib.h>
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

class WindowResizeBorder final : public juce::ResizableBorderComponent
{
public:
    explicit WindowResizeBorder(juce::ResizableWindow& window)
        : ResizableBorderComponent(&window, window.getConstrainer()), target(window) {}

    void mouseDown(const juce::MouseEvent& event) override
    {
        // JUCE's X11 resize handoff sends the move/resize request without a mouse
        // button. GNOME can then reapply the resize on the next click.
        originalBounds = target.getBounds();
        dragStart = event.getScreenPosition();
        zone = Zone::fromPositionOnBorder(getLocalBounds(), getBorderThickness(), event.getPosition());
        if (auto* constrainer = target.getConstrainer())
            constrainer->resizeStart();
    }

    void mouseDrag(const juce::MouseEvent& event) override
    {
        const auto bounds = zone.resizeRectangleBy(originalBounds, event.getScreenPosition() - dragStart);
        if (auto* constrainer = target.getConstrainer())
            constrainer->setBoundsForComponent(&target, bounds, zone.isDraggingTopEdge(), zone.isDraggingLeftEdge(),
                                              zone.isDraggingBottomEdge(), zone.isDraggingRightEdge());
        else
            target.setBounds(bounds);
    }

    void mouseUp(const juce::MouseEvent&) override
    {
        if (auto* constrainer = target.getConstrainer())
            constrainer->resizeEnd();
    }

private:
    juce::ResizableWindow& target;
    juce::Rectangle<int> originalBounds;
    juce::Point<int> dragStart;
    Zone zone;
};
#endif

class WindowTitleButton final : public juce::Button
{
public:
    explicit WindowTitleButton(int type)
        : Button(type == juce::DocumentWindow::minimiseButton ? "Minimize window"
                 : type == juce::DocumentWindow::closeButton ? "Close window" : "Maximize window"),
          buttonType(type)
    {
        setTooltip(buttonType == juce::DocumentWindow::maximiseButton
                       ? juce::String("Maximize or restore window (F11)") : getName());
    }

    void paintButton(juce::Graphics& graphics, bool hovered, bool pressed) override
    {
        const auto bounds = getLocalBounds().toFloat();
        if (hovered || pressed)
        {
            const auto hoverColour = buttonType == juce::DocumentWindow::closeButton ? juce::Colours::red : ui::foreground;
            graphics.setColour(hoverColour.withAlpha(pressed ? 0.20f : 0.11f));
            graphics.fillRoundedRectangle(bounds.reduced(2.0f), 3.0f);
        }

        const auto glyph = bounds.withSizeKeepingCentre(12.0f, 12.0f);
        graphics.setColour(ui::foreground);
        if (buttonType == juce::DocumentWindow::minimiseButton)
        {
            graphics.drawHorizontalLine(juce::roundToInt(glyph.getCentreY()), glyph.getX(), glyph.getRight());
        }
        else if (buttonType == juce::DocumentWindow::closeButton)
        {
            graphics.drawLine({ glyph.getTopLeft(), glyph.getBottomRight() }, 1.3f);
            graphics.drawLine({ glyph.getTopRight(), glyph.getBottomLeft() }, 1.3f);
        }
        else if (getToggleState())
        {
            graphics.drawRect(glyph.withTrimmedLeft(3.0f).withTrimmedBottom(3.0f), 1.2f);
            const auto front = bounds.withSizeKeepingCentre(9.0f, 9.0f).translated(-1.5f, 1.5f);
            graphics.setColour(ui::background);
            graphics.fillRect(front);
            graphics.setColour(ui::foreground);
            graphics.drawRect(front, 1.2f);
        }
        else
        {
            graphics.drawRect(glyph, 1.2f);
        }
    }

private:
    int buttonType;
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
        return new WindowTitleButton(buttonType);
    }

    juce::Label* createSliderTextBox(juce::Slider& slider) override
    {
        auto* label = LookAndFeel_V4::createSliderTextBox(slider);
        ui::centreEditableLabel(*label);
        return label;
    }
};

class StandaloneWindow final : public juce::StandaloneFilterWindow, public Editor::WindowControls, private juce::Timer
{
public:
    /// Initialize the NAM bridge against the same device manager as the standalone DSP callback.
    StandaloneWindow(const juce::String& title, std::unique_ptr<juce::StandalonePluginHolder> holder)
        : StandaloneFilterWindow(title, ui::background, std::move(holder)),
          reamp(getDeviceManager(), pluginHolder->namReamp, [this] { return reampStartError(); })
    {
        setLookAndFeel(&look);
        setTitleBarButtonsRequired(minimiseButton | maximiseButton | closeButton, false);
        setIcon(ui::appIcon());
#if JUCE_LINUX
        if (resizableBorder != nullptr)
        {
            resizableBorder = std::make_unique<WindowResizeBorder>(*this);
            Component::addChildComponent(resizableBorder.get());
            resized();
        }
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
        setLookAndFeel(nullptr);
    }

    /// Send the title bar and native window close through the Recorder-aware application quit path.
    void closeButtonPressed() override
    {
        if (auto* app = juce::JUCEApplicationBase::getInstance())
            app->systemRequestedQuit();
    }

    void maximiseButtonPressed() override { setWindowMaximized(!isWindowMaximized()); }
    void showAudioSettings() override { pluginHolder->showAudioSettingsDialog(); }
    NamReampDevice* namReampDevice() noexcept override { return &reamp; }

    bool isWindowMaximized() const override
    {
#if JUCE_MAC
        return normalWindowBounds.has_value();
#else
#if JUCE_LINUX
        if (x11Maximize.isAvailable())
            return x11Maximize.isMaximized(x11Window());
#endif
        return isFullScreen();
#endif
    }

    void setWindowMaximized(bool enabled) override
    {
#if JUCE_MAC
        // AppKit fullscreen moves the window to a separate Space and disables minimization there.
        if (enabled)
        {
            const auto& displays = juce::Desktop::getInstance().getDisplays();
            if (const auto* display = displays.getDisplayForRect(getScreenBounds()))
            {
                normalWindowBounds = getBounds();
                setBounds(display->userArea);
            }
        }
        else if (normalWindowBounds)
        {
            const auto bounds = *normalWindowBounds;
            normalWindowBounds.reset();
            setBounds(bounds);
        }
#else
#if JUCE_LINUX
        if (const auto window = x11Window(); x11Maximize.isAvailable() && window != None)
        {
            x11Maximize.request(window, enabled);
            return;
        }
#endif
        setFullScreen(enabled);
#endif
    }

private:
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

#if JUCE_LINUX
    Window x11Window() const
    {
        const auto* peer = getPeer();
        return peer != nullptr ? reinterpret_cast<Window>(peer->getNativeHandle()) : None;
    }

    X11Maximize x11Maximize;
#elif JUCE_MAC
    std::optional<juce::Rectangle<int>> normalWindowBounds;
#endif

    NamReampDevice reamp;
    WindowLook look;
};
} // namespace

class Standalone final : public juce::JUCEApplication
{
public:
    const juce::String getApplicationName() override { return "Cyfrin Tone"; }
    const juce::String getApplicationVersion() override { return JucePlugin_VersionString; }

    // The holder restores the device and plug-in state before the window creates
    // the editor. MIDI assignments live in the standalone application settings.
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

    void shutdown() override
    {
        if (auto* settings = properties.getUserSettings(); window != nullptr && settings != nullptr)
            if (auto* processor = dynamic_cast<Processor*>(window->getAudioProcessor()))
            {
                settings->setValue(midiAssignments, processor->standaloneMidiSwitches()->saveAssignments().get());
                settings->setValue(midiPresetAssignments, processor->standaloneMidiPresets()->saveAssignments().get());
                settings->setValue(clearLiveTails, processor->liveTailMode() == Processor::LiveTailMode::clear);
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
