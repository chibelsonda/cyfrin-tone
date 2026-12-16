#include "ui/components/neural-modeling/NamCaptureSetup.h"

#include "features/neural-modeling/NamCaptureCheck.h"
#include "features/neural-modeling/NamModel.h"
#include "features/neural-modeling/NamReampFiles.h"
#include "ui/components/neural-modeling/NamCaptureReport.h"
#include "ui/components/neural-modeling/NamReampPanel.h"
#include "ui/components/neural-modeling/NamTrainingPanel.h"
#include "ui/theme/StudioTheme.h"

#include <array>
#include <exception>
#include <functional>
#include <utility>

namespace cyfrin::ui
{
namespace
{
constexpr int maximumFormWidth = 750;

} // namespace

NamCaptureSetup::NamCaptureSetup(Processor& processor, NamReampDevice* reamp, std::function<void()> openAudioSettings)
{
    setTitle("Prepare NAM capture");
    setOpaque(true);
    for (auto* label : { &heading, &route, &safety, &exportHelp, &excitationName, &responseName })
    {
        label->setBorderSize(juce::BorderSize<int>(0));
        label->setFont(font(14.0f));
        label->setColour(juce::Label::textColourId, secondary);
        label->setJustificationType(juce::Justification::centredLeft);
        addAndMakeVisible(*label);
    }
    heading.setFont(font(24.0f, true));
    heading.setColour(juce::Label::textColourId, foreground);
    heading.setText("Prepare NAM capture", juce::dontSendNotification);
    safety.setColour(juce::Label::textColourId, accent);
    safety.setText("Never connect an amplifier speaker output directly to an interface input.\n"
                   "Use a speaker or suitable load box rated for the amp's impedance and power.", juce::dontSendNotification);
    exportHelp.setText("Use the original NAM v3 training WAV.\nExport the return as mono, 48 kHz, 24-bit WAV with the same start and length.",
                       juce::dontSendNotification);
    excitationName.setText("Choose the original training signal", juce::dontSendNotification);
    responseName.setText("Choose the recorded hardware return", juce::dontSendNotification);
    chooseExcitation.onClick = [this] { chooseWave(excitation, excitationName, "Choose the NAM v3 training WAV"); };
    chooseResponse.onClick = [this] { chooseWave(response, responseName, "Choose the recorded response WAV"); };
    check.onClick = [this] { checkRecordings(); };
    trainer.setColour(juce::HyperlinkButton::textColourId, accent);
    trainer.setFont(font(13.0f), false, juce::Justification::centredLeft);
    results.setTitle("WAV check results");
    results.setMultiLine(true, true);
    results.setReadOnly(true);
    results.setScrollbarsShown(true);
    results.setFont(font(14.0f));
    results.setIndents(12, 10);
    results.setColour(juce::TextEditor::textColourId, foreground);
    results.setColour(juce::TextEditor::backgroundColourId, recessed);
    results.setText("Choose both WAV files to check levels and sync.", false);
    for (auto* control : std::array<juce::Component*, 5> { &trainer, &chooseExcitation, &chooseResponse, &check, &results })
        addAndMakeVisible(*control);
    if (reamp != nullptr)
    {
        reampPanel = std::make_unique<NamReampPanel>(*reamp, std::move(openAudioSettings));
        reampPanel->onBusyChange = [this] { refreshControls(); };
        reampPanel->onResponseSaved = [this](const juce::File& source, const juce::File& response) { useSavedResponse(source, response); };
        addChildComponent(*reampPanel);
        hardwareMode.onClick = [this] { showMode(Mode::hardware); };
        addAndMakeVisible(hardwareMode);
    }
    if (NamModel::available())
    {
        trainingPanel = std::make_unique<NamTrainingPanel>(processor);
        addChildComponent(*trainingPanel);
        trainingMode.onClick = [this] { showMode(Mode::training); };
        addAndMakeVisible(trainingMode);
    }
    if (reampPanel || trainingPanel)
    {
        filesMode.onClick = [this] { showMode(Mode::files); };
        addAndMakeVisible(filesMode);
    }
    showMode(Mode::files);
    refreshControls();
}

NamCaptureSetup::~NamCaptureSetup()
{
    worker.removeAllJobs(true, -1);
}

/** @brief Cover the Studio panels behind this workspace. */
void NamCaptureSetup::paint(Graphics& graphics) { graphics.fillAll(panel); }

/** @brief Keep instructions and WAV controls together while allowing long result text to scroll. */
void NamCaptureSetup::resized()
{
    auto area = getLocalBounds().reduced(22, 16);
    area = area.withSizeKeepingCentre(std::min(maximumFormWidth, area.getWidth()), area.getHeight());
    auto title = area.removeFromTop(36);
    const auto hardware = mode == Mode::hardware;
    if (trainingPanel)
        trainingMode.setBounds(title.removeFromRight(130).reduced(2, 3));
    if (reampPanel)
        hardwareMode.setBounds(title.removeFromRight(130).reduced(2, 3));
    if (reampPanel || trainingPanel)
        filesMode.setBounds(title.removeFromRight(130).reduced(2, 3));
    heading.setBounds(title);
    route.setBounds(area.removeFromTop(44));
    if (mode != Mode::training)
        safety.setBounds(area.removeFromTop(42));
    if (mode == Mode::files)
        exportHelp.setBounds(area.removeFromTop(42));
    if (mode != Mode::training)
        trainer.setBounds(area.removeFromTop(22).removeFromLeft(135));
    area.removeFromTop(8);
    for (auto [button, name] : { std::pair { &chooseExcitation, &excitationName }, std::pair { &chooseResponse, &responseName } })
    {
        if (hardware && button == &chooseResponse)
            break;
        auto row = area.removeFromTop(desktopButtonHeight);
        button->setBounds(row.removeFromLeft(145));
        row.removeFromLeft(12);
        name->setBounds(row);
        area.removeFromTop(8);
    }
    if (hardware)
    {
        reampPanel->setBounds(area);
        return;
    }
    if (mode == Mode::training)
    {
        trainingPanel->setBounds(area);
        return;
    }
    check.setBounds(area.removeFromTop(desktopButtonHeight).removeFromLeft(145));
    area.removeFromTop(12);
    results.setBounds(area.withHeight(std::min(220, area.getHeight())));
}

void NamCaptureSetup::chooseWave(juce::File& file, juce::Label& name, const String& title)
{
    const auto location = file == juce::File() ? juce::File::getSpecialLocation(juce::File::userDocumentsDirectory) : file;
    chooser = std::make_unique<juce::FileChooser>(title, location, "*.wav;*.wave", true, false, this);
    choosing = true;
    refreshControls();
    const juce::Component::SafePointer<NamCaptureSetup> safe(this);
    chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
        [safe, &file, &name](const juce::FileChooser& picker)
        {
            if (safe == nullptr)
                return;
            if (const auto selected = picker.getResult(); selected != juce::File())
            {
                file = selected;
                name.setText(file.getFileName(), juce::dontSendNotification);
                name.setTooltip(file.getFullPathName());
                safe->results.setText("Run the check to review the selected files.", false);
                if (safe->reampPanel && &file == &safe->excitation)
                    safe->reampPanel->setTrainingFile(file);
                if (safe->trainingPanel)
                    safe->trainingPanel->setWaveFiles(safe->excitation, safe->response);
            }
            safe->choosing = false;
            safe->refreshControls();
        });
}

void NamCaptureSetup::checkRecordings()
{
    checking = true;
    results.setText("Checking the WAV pair", false);
    refreshControls();
    const juce::Component::SafePointer<NamCaptureSetup> safe(this);
    worker.addJob(std::function<void()>([safe, excitationFile = excitation, responseFile = response]
    {
        String report;
        try { report = describeNamCaptureCheck(checkNamCaptureFiles(namWavePath(excitationFile), namWavePath(responseFile))); }
        catch (const std::exception& error) { report = String::fromUTF8(error.what()); }

        // File decoding never accesses the component. The message thread owns result delivery and closure.
        juce::MessageManager::callAsync([safe, report = std::move(report)]
        {
            if (safe == nullptr)
                return;
            safe->results.setText(report, false);
            safe->results.setCaretPosition(0);
            safe->checking = false;
            safe->refreshControls();
        });
    }));
}

void NamCaptureSetup::refreshControls()
{
    const auto available = !choosing && !checking;
    const auto hardwareBusy = reampPanel && reampPanel->busy();
    chooseExcitation.setEnabled(available && !hardwareBusy);
    chooseResponse.setEnabled(available);
    check.setEnabled(available && excitation != juce::File() && response != juce::File());
    filesMode.setEnabled(available);
    hardwareMode.setEnabled(available);
    trainingMode.setEnabled(available);
}

void NamCaptureSetup::showMode(Mode next)
{
    mode = next;
    const auto hardware = mode == Mode::hardware;
    const auto training = mode == Mode::training;
    const auto files = mode == Mode::files;
    if (reampPanel)
        reampPanel->setVisible(hardware);
    if (trainingPanel)
    {
        if (!training)
            trainingPanel->stopAudition();
        trainingPanel->setVisible(training);
    }
    chooseResponse.setVisible(!hardware);
    responseName.setVisible(!hardware);
    check.setVisible(files);
    results.setVisible(files);
    exportHelp.setVisible(files);
    safety.setVisible(!training);
    trainer.setVisible(!training);
    filesMode.setToggleState(files, juce::dontSendNotification);
    hardwareMode.setToggleState(hardware, juce::dontSendNotification);
    trainingMode.setToggleState(training, juce::dontSendNotification);
    switch (mode)
    {
        case Mode::files:
            route.setText("Send the training WAV from an interface line output through a reamp box to the amp or pedal.\n"
                          "In your DAW, record a line-level return or a miked speaker through the matching interface input.", juce::dontSendNotification);
            break;
        case Mode::hardware:
            route.setText("Route a dedicated interface line output through a reamp box to the amp or pedal.\n"
                          "Connect a line-level return or a miked speaker to the matching interface input.", juce::dontSendNotification);
            break;
        case Mode::training:
            route.setText("Train a mono LSTM or audition a saved NAM using the original NAM v3 WAV pair. "
                          "Cyfrin compares the recording and model over the closing passage.",
                          juce::dontSendNotification);
            break;
    }
    resized();
}

void NamCaptureSetup::useSavedResponse(const juce::File& original, const juce::File& saved)
{
    if (checking || original != excitation)
        return;
    response = saved;
    responseName.setText(response.getFileName(), juce::dontSendNotification);
    responseName.setTooltip(response.getFullPathName());
    results.setText("Run the check to review the saved response.", false);
    if (trainingPanel)
        trainingPanel->setWaveFiles(excitation, response);
    refreshControls();
}

/** @brief Stop reamping and audition audio when another workspace replaces Capture. */
void NamCaptureSetup::visibilityChanged()
{
    if (!isVisible())
    {
        if (reampPanel)
            reampPanel->deactivate();
        if (trainingPanel)
            trainingPanel->stopAudition();
    }
}
} // namespace cyfrin::ui
