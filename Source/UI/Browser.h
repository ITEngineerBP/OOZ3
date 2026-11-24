#pragma once

#include "../PluginProcessor.h"
#include "Components.h"

namespace ooz3
{
/**
    Sound browser drawer over the sources and mix (filter, effects and routing stay live): every preset and sample,
    filtered by category and a search box.

    Presets: click to audition (loads immediately), double-click / Enter to load and close.
    Samples: click to load into the sample oscillator (and switch it on).
*/
class SoundBrowser final : public juce::Component
{
public:
    enum class Mode { Presets, Samples };

    /** The lower part is a little wider, so the drawer ends on a column rule in both halves of the panel. */
    static constexpr int drawerWidth = 685, contentWidth = 664, stepY = 400;

    explicit SoundBrowser (OOZ3AudioProcessor&);
    ~SoundBrowser() override;

    void open (Mode);
    void close();
    Mode getMode() const noexcept { return mode; }

    /** Called from the editor's timer while visible: follows preset/sample changes made elsewhere. */
    void refresh();

    /** Hooks into the preset bar's dialogs. */
    std::function<void()> onSaveRequested;
    std::function<void (int presetIndex)> onDeleteRequested;
    std::function<void()> onClosed;

    void paint (juce::Graphics&) override;
    bool hitTest (int x, int y) override { return x < contentWidth || y >= stepY; }
    void paintOverChildren (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;

    /** For tests and the snapshot tool. */
    void setSearchText (const juce::String&);
    int getNumShownItems() const noexcept { return (int) items.size(); }

private:
    struct Item
    {
        juce::String name, category;
        int presetIndex = -1; // presets
        juce::File file;      // samples
    };

    class CategoryModel;
    class ItemModel;

    void setMode (Mode);
    void rebuildCategories();
    void rebuildItems();
    void selectCurrentItem();
    bool isCurrent (const Item&) const;
    void activate (int row, bool closeAfter);
    void showItemMenu (int row);

    OOZ3AudioProcessor& proc;
    Mode mode = Mode::Presets;

    TabBar modeTabs { { "Presets", "Samples" } };
    juce::TextEditor search;
    juce::TextButton closeButton; // cross drawn in paintOverChildren
    juce::TextButton saveButton { "Save as..." }, folderButton { "Open folder" }, rescanButton { "Rescan" },
                     clearSampleButton { "Clear sample" };

    std::unique_ptr<CategoryModel> categoryModel;
    std::unique_ptr<ItemModel> itemModel;
    juce::ListBox categoryList, itemList;

    juce::StringArray categories; // [0] = "All"
    juce::Array<int> categoryCounts;
    juce::String selectedCategory { "All" };
    std::vector<Item> items;
    int totalItems = 0; // everything in the current mode, before filtering

    bool suppressActivation = false;
    int hoverRow = -1; // item list row under the mouse
    void setHoverRow (int row);
    int lastPresetCount = -1, lastPresetIndex = -1;
    juce::File lastSample;

    juce::Rectangle<int> headerArea, footerArea;
};
} // namespace ooz3
