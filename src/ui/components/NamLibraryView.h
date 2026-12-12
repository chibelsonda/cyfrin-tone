#pragma once

#include "core/graph/Rack.h"
#include "features/neural-modeling/NamLibrary.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <memory>

namespace cyfrin::ui
{
class NamLibraryView final : public juce::Component, private juce::ListBoxModel
{
public:
    NamLibraryView();
    ~NamLibraryView() override;

    void open(Slot slot, double rate);
    void updateSampleRate(double rate);
    void paint(juce::Graphics& graphics) override;
    void resized() override;

    std::function<void(Slot, const juce::File&)> onLoad;

private:
    int getNumRows() override;
    juce::String getNameForRow(int row) override;
    void paintListBoxItem(int row, juce::Graphics& graphics, int width, int height, bool selected) override;
    void selectedRowsChanged(int) override;
    void listBoxItemDoubleClicked(int row, const juce::MouseEvent&) override;
    void returnKeyPressed(int row) override;

    const NamLibraryEntry* entryAt(int row) const;
    void filter(const juce::File& selection);
    void updateControls();
    void loadSelected(int row);
    void importCaptures();
    void refreshLibrary(std::function<juce::String()> change = {});

    juce::TextEditor search;
    juce::ComboBox category;
    juce::TextButton favorites { "Favorites" }, add { juce::String::fromUTF8("Add captures…") },
        refresh { "Refresh" }, close { "Close" };
    juce::TextButton load { "Load capture" }, favorite { "Add favorite" };
    juce::Label status, details;
    NamLibrary::Listing library;
    std::vector<std::size_t> visible;
    juce::ListBox list { "NAM captures", this };
    std::unique_ptr<juce::FileChooser> chooser;
    juce::ThreadPool worker { 1 };
    Slot target = Slot::amp;
    double sampleRate = 48000.0;
    bool working = false;
    bool choosing = false;
};
} // namespace cyfrin::ui
