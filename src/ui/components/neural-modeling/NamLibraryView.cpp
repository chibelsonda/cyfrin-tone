#include "ui/components/neural-modeling/NamLibraryView.h"

#include "ui/theme/StudioTheme.h"

namespace cyfrin::ui
{
namespace
{
const auto separator = String::fromUTF8(" · ");

String rateText(double rate)
{
    return String(rate / 1000.0, 2).trimCharactersAtEnd("0").trimCharactersAtEnd(".") + " kHz";
}

String gearText(const NamMetadata& metadata)
{
    return (String(metadata.make) + " " + String(metadata.model)).trim();
}

String importFiles(const juce::Array<juce::File>& files)
{
    int added = 0, existing = 0, failed = 0;
    String firstError;
    for (const auto& file : files)
    {
        if (NamLibrary::jobCancelled())
            break;
        try
        {
            if (NamLibrary::importCapture(file))
                ++added;
            else
                ++existing;
        }
        catch (const std::exception& error)
        {
            ++failed;
            if (firstError.isEmpty())
                firstError = file.getFileName() + separator + String::fromUTF8(error.what());
        }
    }
    if (failed == 1 && added == 0 && existing == 0)
        return firstError;
    juce::StringArray results;
    if (added > 0)
        results.add(String(added) + " added");
    if (existing > 0)
        results.add(String(existing) + " already in the library");
    if (failed > 0)
        results.add(String(failed) + " could not be added. " + firstError);
    return results.joinIntoString(separator);
}
} // namespace

NamLibraryView::NamLibraryView()
{
    setTitle("NAM library");
    setOpaque(true);
    search.setTitle("Search captures");
    search.setTextToShowWhenEmpty("Search captures", muted);
    search.setFont(font(13.0f));
    centreTextInput(search, 9);
    search.onEscapeKey = [this] { setVisible(false); };
    const auto filterSelection = [this]
    {
        const auto* selection = entryAt(list.getSelectedRow());
        filter(selection != nullptr ? selection->file : juce::File {});
    };
    search.onTextChange = filterSelection;
    category.setTitle("Capture category");
    category.addItem("All categories", 1);
    for (std::size_t i = 0; i < namCategoryNames.size(); ++i)
        category.addItem(namCategoryNames[i], static_cast<int>(i) + 2);
    category.setSelectedId(1);
    category.onChange = filterSelection;
    favorites.setClickingTogglesState(true);
    favorites.onClick = filterSelection;
    add.onClick = [this] { importCaptures(); };
    refresh.onClick = [this] { refreshLibrary(); };
    close.onClick = [this] { setVisible(false); };
    load.onClick = [this] { loadSelected(list.getSelectedRow()); };
    favorite.onClick = [this]
    {
        if (const auto* entry = entryAt(list.getSelectedRow()))
            refreshLibrary([file = entry->file, enable = !entry->favorite]
            {
                NamLibrary::setFavorite(file, enable);
                return String {};
            });
    };

    for (auto* label : { &status, &details })
    {
        label->setFont(font(12.0f));
        label->setColour(juce::Label::textColourId, secondary);
        label->setMinimumHorizontalScale(0.85f);
    }
    status.setTitle("Library status");
    details.setTitle("Selected capture metadata");
    list.setRowHeight(45);
    list.setColour(juce::ListBox::backgroundColourId, recessed);
    list.setWantsKeyboardFocus(true);
    for (auto* control : std::array<juce::Component*, 11> {
             &search, &category, &favorites, &add, &refresh, &close, &load, &favorite, &status, &details, &list })
        addAndMakeVisible(*control);
}

NamLibraryView::~NamLibraryView()
{
    worker.removeAllJobs(true, -1);
    list.setModel(nullptr);
}

void NamLibraryView::open(Slot slot, double rate)
{
    target = slot;
    sampleRate = rate;
    setVisible(true);
    toFront(true);
    search.grabKeyboardFocus();
    refreshLibrary();
}

void NamLibraryView::updateSampleRate(double rate)
{
    if (sampleRate != rate)
    {
        sampleRate = rate;
        updateControls();
    }
}

void NamLibraryView::refreshLibrary(std::function<String()> change)
{
    if (working)
        return;
    working = true;
    status.setText(change ? "Updating library" : "Reading library", juce::dontSendNotification);
    status.setTooltip({});
    updateControls();
    const juce::Component::SafePointer<NamLibraryView> safe(this);
    worker.addJob(std::function<void()>([safe, change = std::move(change)]
    {
        String message;
        try
        {
            if (change)
                message = change();
        }
        catch (const std::exception& error)
        {
            message = String::fromUTF8(error.what());
        }
        if (NamLibrary::jobCancelled())
            return;
        auto result = NamLibrary::scan();
        if (NamLibrary::jobCancelled())
            return;
        if (message.isEmpty())
        {
            if (result.unavailable > 0)
                message = String(static_cast<int>(result.unavailable)) + " unreadable or unsupported captures skipped";
            else if (result.entries.empty())
                message = "Add .nam captures to start your library";
        }
        juce::MessageManager::callAsync([safe, result = std::move(result), message = std::move(message)]() mutable
        {
            if (safe == nullptr)
                return;
            const auto* selected = safe->entryAt(safe->list.getSelectedRow());
            const auto file = selected != nullptr ? selected->file : juce::File {};
            safe->library = std::move(result);
            safe->working = false;
            safe->status.setText(message, juce::dontSendNotification);
            safe->status.setTooltip(message);
            safe->filter(file);
        });
    }));
}

void NamLibraryView::importCaptures()
{
    if (working || choosing)
        return;
    chooser = std::make_unique<juce::FileChooser>("Add NAM captures",
        juce::File::getSpecialLocation(juce::File::userDocumentsDirectory), "*.nam", true, false, this);
    choosing = true;
    updateControls();
    const juce::Component::SafePointer<NamLibraryView> safe(this);
    chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles
                            | juce::FileBrowserComponent::canSelectMultipleItems, [safe](const juce::FileChooser& dialog)
    {
        if (safe == nullptr)
            return;
        safe->choosing = false;
        const auto files = dialog.getResults();
        if (!files.isEmpty())
            safe->refreshLibrary([files] { return importFiles(files); });
        else
            safe->updateControls();
    });
}

void NamLibraryView::filter(const juce::File& selection)
{
    const auto query = search.getText().trim();
    const auto selectedCategory = category.getSelectedId();
    visible.clear();
    auto selectedRow = -1;
    for (std::size_t i = 0; i < library.entries.size(); ++i)
    {
        const auto& entry = library.entries[i];
        if (favorites.getToggleState() && !entry.favorite)
            continue;
        if (selectedCategory > 1 && selectedCategory - 2 != static_cast<int>(entry.metadata.category))
            continue;
        if (query.isNotEmpty() && !entry.name().containsIgnoreCase(query)
            && !entry.file.getFileNameWithoutExtension().containsIgnoreCase(query)
            && !gearText(entry.metadata).containsIgnoreCase(query)
            && !String(entry.metadata.author).containsIgnoreCase(query)
            && !String(entry.metadata.categoryName()).containsIgnoreCase(query))
            continue;
        if (entry.file == selection)
            selectedRow = static_cast<int>(visible.size());
        visible.push_back(i);
    }
    list.updateContent();
    if (selectedRow >= 0)
        list.selectRow(selectedRow, false, true);
    else
        list.deselectAllRows();
    updateControls();
    repaint();
}

const NamLibraryEntry* NamLibraryView::entryAt(int row) const
{
    if (row < 0 || static_cast<std::size_t>(row) >= visible.size())
        return nullptr;
    return &library.entries[visible[static_cast<std::size_t>(row)]];
}

int NamLibraryView::getNumRows() { return static_cast<int>(visible.size()); }

String NamLibraryView::getNameForRow(int row)
{
    const auto* entry = entryAt(row);
    return entry != nullptr ? entry->name() : String {};
}

void NamLibraryView::paintListBoxItem(int row, Graphics& graphics, int width, int height, bool selected)
{
    if (const auto* entry = entryAt(row))
    {
        auto bounds = Rectangle<int>(0, 0, width, height).reduced(5, 2);
        if (selected)
        {
            graphics.setColour(amberDark);
            graphics.fillRoundedRectangle(bounds.toFloat(), controlRadius);
        }
        auto content = bounds.reduced(9, 3);
        if (entry->favorite)
        {
            auto star = content.removeFromRight(25);
            drawText(graphics, String::fromUTF8("★"), star, 15.0f, accent, juce::Justification::centred);
        }
        drawText(graphics, entry->name(), content.removeFromTop(17), 13.0f, foreground,
                 juce::Justification::centredLeft, true);
        auto info = String(entry->metadata.categoryName()) + separator + rateText(entry->metadata.sampleRate);
        const auto gear = gearText(entry->metadata);
        if (gear.isNotEmpty())
            info += separator + gear;
        drawText(graphics, info, content, 11.0f, secondary);
    }
}

void NamLibraryView::updateControls()
{
    const auto* entry = entryAt(list.getSelectedRow());
    const auto compatible = entry != nullptr && NamMetadata::supportsRate(sampleRate);
    load.setEnabled(!working && compatible);
    favorite.setEnabled(!working && entry != nullptr);
    favorite.setButtonText(entry != nullptr && entry->favorite ? "Remove favorite" : "Add favorite");
    add.setEnabled(!working && !choosing);
    refresh.setEnabled(!working && !choosing);
    String description;
    if (entry != nullptr)
    {
        if (!compatible)
            description = "NAM playback requires an audio rate from 22.05 to 192 kHz";
        else if (!entry->metadata.matchesRate(sampleRate))
            description = "Converts " + rateText(entry->metadata.sampleRate) + " to " + rateText(sampleRate);
        else if (!entry->metadata.author.empty())
            description = "Captured by " + String(entry->metadata.author);
        else
            description = entry->file.getFileName();
    }
    else if (visible.empty() && !library.entries.empty())
        description = "No matching captures";
    details.setText(description, juce::dontSendNotification);
    details.setTooltip(entry != nullptr ? entry->file.getFileName() : String {});
}

void NamLibraryView::loadSelected(int row)
{
    const auto* entry = entryAt(row);
    if (!working && entry != nullptr && NamMetadata::supportsRate(sampleRate) && onLoad)
    {
        const auto file = entry->file;
        setVisible(false);
        onLoad(target, file);
    }
}

void NamLibraryView::selectedRowsChanged(int) { updateControls(); }
void NamLibraryView::listBoxItemDoubleClicked(int row, const juce::MouseEvent&) { loadSelected(row); }
void NamLibraryView::returnKeyPressed(int row) { loadSelected(row); }

void NamLibraryView::paint(Graphics& graphics)
{
    graphics.fillAll(background);
    drawPanel(graphics, getLocalBounds());
    auto header = getLocalBounds().reduced(13, 9).removeFromTop(29);
    header.removeFromRight(227);
    const auto title = "NAM library" + separator + (target == Slot::amp2 ? "Amplifier 2" : "Amplifier");
    drawText(graphics, title, header, 16.0f, foreground, juce::Justification::centredLeft, true);
}

void NamLibraryView::resized()
{
    auto body = getLocalBounds().reduced(11, 8);
    auto header = body.removeFromTop(30);
    close.setBounds(header.removeFromRight(57));
    header.removeFromRight(5);
    add.setBounds(header.removeFromRight(103));
    header.removeFromRight(5);
    refresh.setBounds(header.removeFromRight(63));
    body.removeFromTop(7);
    auto filters = body.removeFromTop(31);
    favorites.setBounds(filters.removeFromRight(83));
    filters.removeFromRight(5);
    category.setBounds(filters.removeFromRight(147));
    filters.removeFromRight(5);
    search.setBounds(filters);
    body.removeFromTop(7);
    auto buttons = body.removeFromBottom(30);
    load.setBounds(buttons.removeFromRight(106));
    buttons.removeFromRight(5);
    favorite.setBounds(buttons.removeFromRight(117));
    details.setBounds(buttons);
    status.setBounds(body.removeFromBottom(21));
    body.removeFromBottom(4);
    list.setBounds(body);
}
} // namespace cyfrin::ui
