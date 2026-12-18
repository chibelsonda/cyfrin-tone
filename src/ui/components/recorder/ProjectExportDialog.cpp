#include "ui/components/recorder/RecordingProjectView.h"
#include "features/recorder/ProjectExportBatch.h"
#include "ui/theme/StudioTheme.h"

namespace cyfrin::ui
{
namespace
{
/// Message-thread batch editor. The modal owns all rows and an independent project for path previews.
class ProjectExportTable final : public juce::Component
{
public:
    using Submit = std::function<void(std::vector<ProjectDelivery>)>;

    /// Build explicit output rows. Only the master is enabled initially to avoid unintended DI delivery.
    ProjectExportTable(const RecordingProject& song, Submit submit) : project(song)
    {
        juce::StringArray names { "Full song" };
        ranges.push_back({ 0, project.end() });
        for (const auto& region : project.markers)
            if (region.end > region.position && region.end <= project.end())
            {
                names.add(region.name);
                ranges.push_back({ region.position, region.end });
            }
        for (std::size_t i = 0; i < rows.size(); ++i)
        {
            auto& row = rows[i];
            const auto prefix = "Export " + juce::String(static_cast<int>(i + 1)) + " ";
            row.folder = song.folder;
            row.destination.setButtonText(row.folder.getFileName());
            row.destination.setTooltip(row.folder.getFullPathName());
            row.region.addItemList(names, 1);
            row.region.setSelectedId(1, juce::dontSendNotification);
            row.source.addItemList({ "Master", "Backing only", "Hall return", "Track stems", "Group stems", "Dry DI" }, 1);
            row.source.setSelectedId(std::array { 1, 5, 2, 6 }[i], juce::dontSendNotification);
            row.enabled.setToggleState(i == 0, juce::dontSendNotification);
            row.name.setText(row.source.getText(), false);
            row.name.setInputRestrictions(140);
            row.enabled.setTitle(prefix + "enabled");
            row.source.setTitle(prefix + "source");
            row.region.setTitle(prefix + "region");
            row.format.setTitle(prefix + "format");
            row.destination.setTitle(prefix + "destination");
            row.name.setTitle(prefix + "name");
            for (auto* field : row.controls())
                addAndMakeVisible(field);
            setFormats(row);
            row.source.onChange = [this, &row] { setFormats(row); preview(); };
            row.region.onChange = row.format.onChange = row.enabled.onClick = row.name.onTextChange = [this] { preview(); };
            row.destination.onClick = [this, i] { chooseFolder(i); };
        }
        tail.addItemList({ "Exact cut", "0.5 s tail", "1 s tail", "2 s tail", "5 s tail", "10 s tail" }, 1);
        tail.setSelectedId(1, juce::dontSendNotification);
        tail.setTitle("Common tail for all rows");
        tail.onChange = [this] { preview(); };
        addAndMakeVisible(tail);
        addAndMakeVisible(exportButton);
        exportButton.onClick = [this, submit = std::move(submit)]
        {
            if (!preview())
                return;
            submit(deliveries);
            if (auto* window = findParentComponentOfClass<juce::DialogWindow>())
                window->exitModalState(1);
        };
        setSize(826, 418);
        preview();
    }

    /// Draw each resolved path beneath its controls, reserving the footer for conflicts.
    void paint(juce::Graphics& g) override
    {
        g.fillAll(panel);
        g.setFont(font(13, true));
        g.setColour(foreground);
        const std::array labels { "Use", "Range", "Source", "Format", "Output name", "Folder" };
        const auto first = rows.front().controls();
        for (std::size_t i = 0; i < labels.size(); ++i)
            g.drawText(labels[i], first[i]->getX(), 8, first[i]->getWidth(), 24, juce::Justification::centredLeft);
        g.setFont(font(12));
        for (const auto& row : rows)
        {
            g.setColour(secondary);
            g.drawFittedText(row.path, 54, row.region.getBottom() + 3, getWidth() - 72, 19, juce::Justification::centredLeft, 1);
        }
        g.setColour(error.isEmpty() ? secondary : accent);
        g.drawFittedText(error.isEmpty() ? "Stem sets include one return. Keep dry DI separate when summing." : error,
                         16, 320, getWidth() - 32, 32, juce::Justification::centredLeft, 2);
    }

    /// Align each row to the same headers. The dialog uses JUCE logical pixels.
    void resized() override
    {
        int y = 36;
        for (auto& row : rows)
        {
            int x = 16;
            const auto fields = row.controls();
            for (std::size_t i = 0; i < fields.size(); ++i)
            {
                const auto width = std::array { 32, 146, 142, 128, 168, 146 }[i];
                fields[i]->setBounds(x, y, width, 30);
                x += width + 6;
            }
            y += 70;
        }
        tail.setBounds(16, 364, 160, 32);
        exportButton.setBounds(getWidth() - 192, 364, 176, 32);
    }

private:
    /// One row owns its controls for the entire lifetime of the modal.
    struct Row
    {
        juce::ToggleButton enabled;
        juce::ComboBox region, source, format;
        juce::TextEditor name;
        juce::TextButton destination;
        juce::File folder;
        juce::String path;
        std::array<juce::Component*, 6> controls() { return { &enabled, &region, &source, &format, &name, &destination }; }
    };

    /// Limit aligned sets to their supported depth and leave master and isolated mixes selectable.
    static void setFormats(Row& row)
    {
        row.format.clear(juce::dontSendNotification);
        const auto source = row.source.getSelectedId();
        if (source <= 3)
            row.format.addItemList({ "WAV 24", "Float WAV", "FLAC 24", "WAV 16" }, 1);
        else if (source == 6)
            row.format.addItem("Float mono", 2);
        else
            row.format.addItem("WAV 24 set", 1);
        row.format.setSelectedItemIndex(0, juce::dontSendNotification);
    }

    /// Keep asynchronous folder selection scoped to a live row even if the dialog closes.
    void chooseFolder(std::size_t i)
    {
        chooser = std::make_unique<juce::FileChooser>("Choose export folder", rows[i].folder);
        chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
            [safe = juce::Component::SafePointer(this), i](const auto& picker)
        {
            const auto folder = picker.getResult();
            if (safe && folder.isDirectory())
            {
                auto& row = safe->rows[i];
                row.folder = folder;
                row.destination.setButtonText(folder.getFileName());
                row.destination.setTooltip(folder.getFullPathName());
                safe->preview();
            }
        });
    }

    /// Resolve names exactly as the worker will receive them and disable conflicting submissions.
    bool preview()
    {
        deliveries.clear();
        error.clear();
        for (auto& row : rows)
        {
            row.path.clear();
            if (!row.enabled.getToggleState())
                continue;
            const auto name = row.name.getText().trim();
            if (name.isEmpty() || name == "." || name == ".." || name.containsAnyOf("/\\:")
                || name != juce::File::createLegalFileName(name))
            {
                error = "Enter a valid output name without a folder path.";
                break;
            }
            ProjectDelivery delivery;
            delivery.source = static_cast<ProjectDelivery::Source>(row.source.getSelectedItemIndex());
            delivery.range = ranges[static_cast<std::size_t>(row.region.getSelectedItemIndex())];
            delivery.bits = std::array { 24, 32, 24, 16 }[static_cast<std::size_t>(row.format.getSelectedId() - 1)];
            delivery.tailMilliseconds = std::array { 0, 500, 1000, 2000, 5000, 10000 }[static_cast<std::size_t>(tail.getSelectedItemIndex())];
            delivery.output = row.folder.getChildFile(name);
            if (!delivery.stems())
                delivery.output = delivery.output.withFileExtension(row.format.getSelectedId() == 3 ? ".flac" : ".wav");
            row.path = delivery.output.getFullPathName();
            deliveries.push_back(delivery);
        }
        if (error.isEmpty())
            error = validateDeliveries(project, deliveries).getErrorMessage();
        exportButton.setEnabled(error.isEmpty());
        repaint();
        return error.isEmpty();
    }

    RecordingProject project;
    std::vector<ProjectLoop> ranges;
    std::array<Row, 4> rows;
    std::vector<ProjectDelivery> deliveries;
    juce::ComboBox tail;
    juce::TextButton exportButton { "Export selected rows" };
    juce::String error;
    std::unique_ptr<juce::FileChooser> chooser;
};
} // namespace

void RecordingProjectView::showExportBatch()
{
    if (!canEdit())
        return;
    juce::DialogWindow::LaunchOptions options;
    options.dialogTitle = "Batch export";
    options.dialogBackgroundColour = panel;
    options.componentToCentreAround = this;
    options.resizable = false;
    options.content.setOwned(new ProjectExportTable(project, [safe = juce::Component::SafePointer(this), id = project.id](auto rows)
    {
        if (!safe || !safe->canEdit() || safe->project.id != id)
            return;
        safe->startExport([rows = std::move(rows)](const auto& snapshot, const auto& control)
        {
            return exportProjectBatch(snapshot, rows, control);
        }, "Batch export complete");
    }));
    options.launchAsync()->setLookAndFeel(&modalLook());
}
} // namespace cyfrin::ui
