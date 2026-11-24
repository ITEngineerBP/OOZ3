#include "Browser.h"

namespace ooz3
{
using namespace juce;

namespace
{
    constexpr int headerHeight = 44, footerHeight = 44, categoryWidth = 168, pad = 14;

    /** Every space-separated word of `query` must appear in the name or category. */
    bool matches (const String& query, const String& name, const String& category)
    {
        for (auto& word : StringArray::fromTokens (query, " ", ""))
            if (word.isNotEmpty() && ! name.containsIgnoreCase (word) && ! category.containsIgnoreCase (word))
                return false;
        return true;
    }
}

//==============================================================================
class SoundBrowser::CategoryModel final : public ListBoxModel
{
public:
    explicit CategoryModel (SoundBrowser& b) : owner (b) {}

    int getNumRows() override { return owner.categories.size(); }

    void paintListBoxItem (int row, Graphics& g, int w, int h, bool selected) override
    {
        if (! isPositiveAndBelow (row, owner.categories.size()))
            return;

        auto r = Rectangle<int> (w, h).reduced (2, 0).toFloat();
        if (selected)
        {
            g.setColour (theme::ink);
            g.fillRect (r);
        }
        const int count = owner.categoryCounts[row];
        g.setColour (selected ? theme::pointer : count == 0 ? theme::rule.darker (0.25f) : theme::ink);
        g.setFont (theme::medium (14.0f));
        g.drawText (owner.categories[row], r.withTrimmedLeft (8.0f).withTrimmedRight (36.0f), Justification::centredLeft);
        g.setFont (theme::medium (12.0f));
        g.drawText (String (count), r.withTrimmedRight (8.0f), Justification::centredRight);
    }

    void selectedRowsChanged (int row) override
    {
        if (owner.suppressActivation || ! isPositiveAndBelow (row, owner.categories.size()))
            return;
        owner.selectedCategory = owner.categories[row];
        owner.rebuildItems();
    }

private:
    SoundBrowser& owner;
};

//==============================================================================
class SoundBrowser::ItemModel final : public ListBoxModel
{
public:
    explicit ItemModel (SoundBrowser& b) : owner (b) {}

    int getNumRows() override { return (int) owner.items.size(); }

    void paintListBoxItem (int row, Graphics& g, int w, int h, bool selected) override
    {
        if (! isPositiveAndBelow (row, (int) owner.items.size()))
            return;

        const auto& item = owner.items[(size_t) row];
        const bool current = owner.isCurrent (item);
        auto r = Rectangle<int> (w, h).reduced (2, 0).toFloat();

        const bool lit = selected || current;
        if (lit)
        {
            g.setColour (theme::ink);
            g.fillRect (r);
        }
        else if (row == owner.hoverRow)
        {
            g.setColour (theme::ink);
            g.drawRect (r, 1.0f);
        }

        // Category column (right-aligned) when the list mixes categories.
        float tagWidth = 0.0f;
        if (owner.selectedCategory == "All" || owner.search.getText().isNotEmpty())
        {
            tagWidth = 70.0f;
            g.setColour (lit ? theme::pointer : theme::ink2);
            g.setFont (theme::medium (12.0f));
            g.drawText (item.category, r.withTrimmedRight (10.0f), Justification::centredRight);
        }

        g.setColour (lit ? theme::pointer : theme::ink);
        g.setFont (current ? theme::semi (14.0f) : theme::medium (14.0f));
        g.drawText (item.name, r.withTrimmedLeft (10.0f).withTrimmedRight (tagWidth + 10.0f), Justification::centredLeft, true);
    }

    void selectedRowsChanged (int row) override
    {
        // Right-click selects too; that opens the context menu instead of loading.
        if (! owner.suppressActivation && row >= 0 && ! ModifierKeys::currentModifiers.isPopupMenu())
            owner.activate (row, false);
    }

    void listBoxItemClicked (int row, const MouseEvent& e) override
    {
        if (e.mods.isPopupMenu())
            owner.showItemMenu (row);
    }

    void listBoxItemDoubleClicked (int row, const MouseEvent&) override { owner.activate (row, true); }
    void returnKeyPressed (int row) override { owner.activate (row, true); }

    String getTooltipForRow (int row) override
    {
        if (! isPositiveAndBelow (row, (int) owner.items.size()))
            return {};
        return owner.mode == Mode::Presets ? "Click to audition, double-click to load and close"
                                           : "Click to load into the sample oscillator";
    }

private:
    SoundBrowser& owner;
};

//==============================================================================
SoundBrowser::SoundBrowser (OOZ3AudioProcessor& p)
    : proc (p),
      categoryModel (std::make_unique<CategoryModel> (*this)),
      itemModel (std::make_unique<ItemModel> (*this))
{
    setWantsKeyboardFocus (true);

    modeTabs.onChange = [this] (int index) { setMode (index == 0 ? Mode::Presets : Mode::Samples); };

    search.setTextToShowWhenEmpty ("Search sounds", theme::ink2);
    search.setFont (theme::medium (14.0f));
    search.setIndents (34, 0); // room for the magnifier painted underneath
    search.setColour (TextEditor::backgroundColourId, Colours::transparentBlack);
    search.setJustification (Justification::centredLeft);
    search.onTextChange = [this] { rebuildCategories(); rebuildItems(); };
    search.onEscapeKey = [this]
    {
        if (search.isEmpty())
            return close();
        search.clear();
        rebuildCategories();
        rebuildItems();
    };
    search.onReturnKey = [this]
    {
        if (! items.empty())
            activate (jmax (0, itemList.getSelectedRow()), true);
    };

    closeButton.setTooltip ("Close the browser (Esc)");
    closeButton.onClick = [this] { close(); };

    saveButton.setTooltip ("Save the current sound as a user preset");
    saveButton.onClick = [this] { if (onSaveRequested) onSaveRequested(); };
    folderButton.onClick = [this]
    {
        auto folder = mode == Mode::Presets ? PresetManager::getUserFolder() : proc.getLibrary().getRoot();
        folder.createDirectory();
        folder.startAsProcess();
    };
    rescanButton.setTooltip ("Pick up preset files added outside OOZ3");
    rescanButton.onClick = [this] { proc.getPresets().rescanUserPresets(); refresh(); };
    clearSampleButton.onClick = [this] { proc.loadSample ({}); refresh(); };

    for (auto* list : { &categoryList, &itemList })
    {
        list->setColour (ListBox::backgroundColourId, Colours::transparentBlack);
        list->setColour (ListBox::outlineColourId, Colours::transparentBlack);
        list->getVerticalScrollBar().setColour (ScrollBar::thumbColourId, theme::ink2);
    }
    categoryList.setModel (categoryModel.get());
    itemList.setModel (itemModel.get());
    categoryList.setRowHeight (28);
    itemList.setRowHeight (28);
    itemList.addMouseListener (this, true); // hover highlight

    for (Component* c : std::initializer_list<Component*> { &modeTabs, &search, &closeButton, &saveButton, &folderButton,
                                                             &rescanButton, &clearSampleButton, &categoryList, &itemList })
        addAndMakeVisible (c);

    setMode (Mode::Presets);
}

SoundBrowser::~SoundBrowser()
{
    categoryList.setModel (nullptr);
    itemList.setModel (nullptr);
}

//==============================================================================
void SoundBrowser::open (Mode m)
{
    if (m != mode)
        modeTabs.setSelected (m == Mode::Presets ? 0 : 1); // calls setMode
    else
    {
        rebuildCategories();
        rebuildItems();
    }

    setVisible (true);
    toFront (false);
    if (isShowing())
        itemList.grabKeyboardFocus();
}

void SoundBrowser::close()
{
    setVisible (false);
    if (onClosed)
        onClosed();
}

void SoundBrowser::setSearchText (const String& text)
{
    search.setText (text, true);
}

void SoundBrowser::setMode (Mode m)
{
    mode = m;
    selectedCategory = "All";

    // Open on the current sound's category so its neighbours are in view.
    if (mode == Mode::Presets)
    {
        auto& pm = proc.getPresets();
        if (pm.getCurrentIndex() > 0)
            selectedCategory = pm.get (pm.getCurrentIndex()).category;
    }
    else if (const auto file = proc.getSamples().getFile(); file.isAChildOf (proc.getLibrary().getRoot()))
    {
        selectedCategory = file.getParentDirectory().getFileName();
    }

    const bool presets = mode == Mode::Presets;
    saveButton.setVisible (presets);
    rescanButton.setVisible (presets);
    clearSampleButton.setVisible (! presets);
    folderButton.setTooltip (presets ? "Open the user presets folder" : "Open the factory sample folder");

    rebuildCategories();
    rebuildItems();
    resized();
    repaint();
}

void SoundBrowser::rebuildCategories()
{
    const auto query = search.getText().trim();
    categories = { "All" };
    categoryCounts = { 0 };

    auto count = [&] (const String& category, const String& name)
    {
        if (! matches (query, name, category))
            return;
        categories.addIfNotAlreadyThere (category);
        categoryCounts.resize (categories.size());
        categoryCounts.getReference (categories.indexOf (category))++;
        categoryCounts.getReference (0)++;
    };

    if (mode == Mode::Presets)
    {
        auto& pm = proc.getPresets();
        for (auto& c : pm.getCategories())
            categories.add (c);
        categories.addIfNotAlreadyThere (PresetManager::userCategory);
        categoryCounts.insertMultiple (1, 0, categories.size() - 1);
        for (int i = 0; i < pm.size(); ++i)
            count (pm.get (i).category, pm.get (i).name);
    }
    else
    {
        const auto& lib = proc.getLibrary();
        for (auto& c : lib.getCategories())
            categories.add (c);
        categoryCounts.insertMultiple (1, 0, categories.size() - 1);
        for (auto& c : lib.getCategories())
            for (auto& f : lib.getFiles (c))
                count (c, f.getFileNameWithoutExtension());
    }

    // A search that finds nothing in the current category looks everywhere instead.
    if (! categories.contains (selectedCategory)
        || (query.isNotEmpty() && categoryCounts[categories.indexOf (selectedCategory)] == 0))
        selectedCategory = "All";

    suppressActivation = true;
    categoryList.updateContent();
    categoryList.selectRow (categories.indexOf (selectedCategory));
    categoryList.repaint();
    suppressActivation = false;
}

void SoundBrowser::rebuildItems()
{
    const auto query = search.getText().trim();
    const bool all = selectedCategory == "All";
    items.clear();

    if (mode == Mode::Presets)
    {
        auto& pm = proc.getPresets();
        for (int i = 0; i < pm.size(); ++i)
        {
            const auto& p = pm.get (i);
            if ((all || p.category == selectedCategory) && matches (query, p.name, p.category))
                items.push_back ({ p.name, p.category, i, {} });
        }
        lastPresetCount = pm.size();
        lastPresetIndex = pm.getCurrentIndex();
        totalItems = pm.size();
    }
    else
    {
        const auto& lib = proc.getLibrary();
        totalItems = 0;
        for (auto& c : lib.getCategories())
        {
            totalItems += (int) lib.getFiles (c).size();
            if (all || c == selectedCategory)
                for (auto& f : lib.getFiles (c))
                    if (matches (query, f.getFileNameWithoutExtension(), c))
                        items.push_back ({ f.getFileNameWithoutExtension(), c, -1, f });
        }
        lastSample = proc.getSamples().getFile();
    }

    itemList.updateContent();
    selectCurrentItem();
    itemList.repaint();
    repaint();
}

bool SoundBrowser::isCurrent (const Item& item) const
{
    return mode == Mode::Presets ? item.presetIndex == proc.getPresets().getCurrentIndex()
                                 : item.file == proc.getSamples().getFile();
}

void SoundBrowser::selectCurrentItem()
{
    int row = -1;
    for (size_t i = 0; i < items.size(); ++i)
        if (isCurrent (items[i]))
            row = (int) i;

    suppressActivation = true;
    if (row >= 0)
        itemList.selectRow (row);
    else
        itemList.deselectAllRows();
    suppressActivation = false;
}

void SoundBrowser::activate (int row, bool closeAfter)
{
    if (! isPositiveAndBelow (row, (int) items.size()))
        return;

    const auto& item = items[(size_t) row];
    if (mode == Mode::Presets)
    {
        proc.getPresets().load (item.presetIndex);
        lastPresetIndex = item.presetIndex;
    }
    else
    {
        const auto error = proc.loadSample (item.file.getFullPathName());
        if (error.isNotEmpty())
            AlertWindow::showMessageBoxAsync (MessageBoxIconType::WarningIcon, "Couldn't load sample", error);
        else if (auto* on = proc.getState().getParameter (ids::smpOn); on != nullptr && on->getValue() < 0.5f)
        {
            on->beginChangeGesture();
            on->setValueNotifyingHost (1.0f);
            on->endChangeGesture();
        }
        lastSample = item.file;
    }

    itemList.repaint();
    if (closeAfter)
        close();
}

void SoundBrowser::showItemMenu (int row)
{
    if (mode != Mode::Presets || ! isPositiveAndBelow (row, (int) items.size()))
        return;

    const int index = items[(size_t) row].presetIndex;
    PopupMenu menu;
    menu.addItem (1, "Load");
    menu.addItem (2, "Delete...", proc.getPresets().isUserPreset (index));
    menu.showMenuAsync (PopupMenu::Options().withMousePosition(),
                        [safe = SafePointer<SoundBrowser> (this), index] (int result)
                        {
                            if (safe == nullptr)
                                return;
                            if (result == 1)
                                safe->proc.getPresets().load (index);
                            else if (result == 2 && safe->onDeleteRequested)
                                safe->onDeleteRequested (index);
                        });
}

void SoundBrowser::refresh()
{
    if (mode == Mode::Presets)
    {
        auto& pm = proc.getPresets();
        if (pm.size() != lastPresetCount)
        {
            rebuildCategories();
            rebuildItems();
        }
        else if (pm.getCurrentIndex() != lastPresetIndex)
        {
            lastPresetIndex = pm.getCurrentIndex();
            selectCurrentItem();
            itemList.repaint();
        }
    }
    else if (proc.getSamples().getFile() != lastSample)
    {
        lastSample = proc.getSamples().getFile();
        selectCurrentItem();
        itemList.repaint();
    }
}

void SoundBrowser::setHoverRow (int row)
{
    if (row != hoverRow)
    {
        hoverRow = row;
        itemList.repaint();
    }
}

void SoundBrowser::mouseMove (const MouseEvent& e)
{
    if (e.eventComponent != &itemList && ! itemList.isParentOf (e.eventComponent))
        return setHoverRow (-1);
    const auto pos = e.getEventRelativeTo (&itemList).getPosition();
    setHoverRow (itemList.getRowContainingPosition (pos.x, pos.y));
}

void SoundBrowser::mouseExit (const MouseEvent&)
{
    setHoverRow (-1);
}

bool SoundBrowser::keyPressed (const KeyPress& key)
{
    if (key == KeyPress::escapeKey)
    {
        close();
        return true;
    }
    return false;
}

//==============================================================================
void SoundBrowser::resized()
{
    auto b = getLocalBounds().withWidth (contentWidth).reduced (pad);

    headerArea = b.removeFromTop (headerHeight);
    {
        // Mode switch over the category column, search over the list, close at the far right.
        auto h = headerArea.reduced (0, 6);
        modeTabs.setBounds (h.removeFromLeft (categoryWidth));
        h.removeFromLeft (pad);
        closeButton.setBounds (h.removeFromRight (36));
        h.removeFromRight (12);
        search.setBounds (h);
    }

    footerArea = b.removeFromBottom (footerHeight);
    {
        auto f = footerArea.reduced (0, 8);
        for (auto* button : { &saveButton, &rescanButton, &clearSampleButton, &folderButton })
            if (button->isVisible())
            {
                button->setBounds (f.removeFromRight (button == &saveButton ? 96 : 110));
                f.removeFromRight (8);
            }
    }

    b.removeFromTop (6);
    categoryList.setBounds (b.removeFromLeft (categoryWidth).reduced (0, 4).withTrimmedRight (4));
    b.removeFromLeft (pad);
    itemList.setBounds (b.reduced (0, 4).withTrimmedRight (4));
}

void SoundBrowser::paintOverChildren (Graphics& g)
{
    // Close button: a vector cross (the text glyph was too small).
    const auto c = closeButton.getBounds().toFloat().getCentre();
    g.setColour (theme::ink);
    constexpr float r = 5.0f;
    g.drawLine (c.x - r, c.y - r, c.x + r, c.y + r, 1.6f);
    g.drawLine (c.x - r, c.y + r, c.x + r, c.y - r, 1.6f);

    // Short filtered lists: say how much of the library is showing, just under the last row.
    if (! items.empty() && (int) items.size() < totalItems)
    {
        const auto list = itemList.getBounds();
        const int y = list.getY() + (int) items.size() * itemList.getRowHeight() + 10;
        if (y + 20 <= list.getBottom())
        {
            g.setColour (theme::ink2);
            g.setFont (theme::medium (12.5f));
            g.drawText (String ((int) items.size()) + " of " + String (totalItems)
                            + (mode == Mode::Presets ? " presets" : " samples"),
                        Rectangle<int> (list.getX(), y, list.getWidth(), 20), Justification::centred);
        }
    }
}

void SoundBrowser::paint (Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();

    g.setColour (theme::panel);
    g.fillRect (bounds.withWidth ((float) contentWidth));
    g.setColour (theme::band);
    g.fillRect (bounds.withTop ((float) stepY).withLeft ((float) contentWidth));
    g.setColour (theme::ink);
    g.fillRect (Rectangle<float> ((float) contentWidth - 2.0f, 0.0f, 2.0f, bounds.getHeight()));

    auto well = [&g] (Rectangle<int> r)
    {
        g.setColour (theme::field);
        g.fillRect (r);
        g.setColour (theme::ink2);
        g.drawRect (r, 1);
    };
    well (categoryList.getBounds().expanded (0, 4).withTrimmedRight (-4));
    well (itemList.getBounds().expanded (0, 4).withTrimmedRight (-4));

    // Search field background + magnifier (the editor itself is transparent).
    {
        const auto s = search.getBounds().toFloat();
        g.setColour (theme::field);
        g.fillRoundedRectangle (s, 2.0f);
        const auto c = Point<float> (s.getX() + 17.0f, s.getCentreY() - 1.0f);
        g.setColour (theme::ink2);
        g.drawEllipse (Rectangle<float> (10.0f, 10.0f).withCentre (c), 1.5f);
        g.drawLine ({ c.translated (3.5f, 3.5f), c.translated (7.5f, 7.5f) }, 1.8f);
    }

    // Footer: count + hint.
    const auto dot = String::fromUTF8 ("  \xc2\xb7  ");
    const auto hint = String ((int) items.size()) + (items.size() == 1 ? " sound" : " sounds") + dot
                    + (mode == Mode::Presets ? String ("double-click to load and close")
                                             : String ("click to load"));
    g.setColour (theme::ink2);
    g.setFont (theme::medium (12.5f));
    g.drawText (hint, footerArea.withTrimmedLeft (4), Justification::centredLeft);

    if (items.empty())
    {
        g.setColour (theme::ink2);
        g.setFont (theme::medium (14.0f));
        g.drawText (mode == Mode::Samples && ! proc.getLibrary().isAvailable() ? "Sample library not found (reinstall OOZ3)"
                    : selectedCategory == PresetManager::userCategory && search.isEmpty() ? "No user presets yet - press Save as... to make one"
                                                                                          : "No sounds match",
                    itemList.getBounds(), Justification::centred);
    }
}
} // namespace ooz3
