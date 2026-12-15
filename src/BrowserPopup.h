#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <algorithm>
#include <functional>
#include <utility>
#include <vector>

#include "UiTheme.h"
#include "DesignTokens.h"
#include "UiFont.h"
#include "ui/UiInteraction.h"

// Theme-aware replacement for the native juce::PopupMenu preset dropdown.
//
// The popup is a two-column flyout: the left column lists every folder (plus
// entries that live directly in the bank root), the right column shows the
// contents of the folder selected on the left. The full folder structure stays
// visible on the left; the right side "opens" just the selected folder.
//
// The popup is a full-editor overlay so clicks outside the panel, Escape and a
// second click on the combo all dismiss it. Colours are read from the global
// polytheme palette at paint time, so a theme switch is picked up by a repaint.
namespace polyui
{
using namespace polytheme;

// One browser row. The tree is shared by the preset and filter menus; id is
// the flat preset index or the filter-type parameter index, name the text.
struct BrowserEntry
{
    juce::String folder;      // relative folder key; empty at root
    juce::String name;        // display name
    juce::String description; // optional second line (model menu)
    int id = -1;              // flat preset index / filter-type index
};

struct BrowserFolderNode
{
    juce::String name;
    juce::String key;
    std::vector<BrowserFolderNode> folders;
    std::vector<BrowserEntry> entries;

    bool isEmpty() const
    {
        return entries.empty() && folders.empty();
    }

    BrowserFolderNode& getOrCreateFolder(const juce::String& folderName,
                                        const juce::String& folderKey)
    {
        for (auto& folder : folders)
            if (folder.key == folderKey)
                return folder;

        folders.push_back({});
        auto& created = folders.back();
        created.name = folderName;
        created.key = folderKey;
        return created;
    }
};

// Mirrors MacroSixEditor::collectPresetFiles(): the flat order (folders first,
// files alphabetical, root Init pinned to the top) becomes the tree order, so
// the popup and the prev/next buttons stay in sync via BrowserEntry::id.
inline BrowserFolderNode buildPresetTree(const std::vector<juce::File>& files,
                                        const juce::File& root)
{
    BrowserFolderNode tree;

    for (int i = 0; i < (int) files.size(); ++i)
    {
        const auto& file = files[(size_t) i];
        auto relative = file.isAChildOf(root)
                            ? file.getRelativePathFrom(root)
                            : file.getFileName();
        relative = relative.replaceCharacter('\\', '/');

        auto parts = juce::StringArray::fromTokens(relative, "/", "");
        parts.removeEmptyStrings();

        if (parts.isEmpty())
            continue;

        auto* node = &tree;
        juce::String folderKey;

        for (int part = 0; part < parts.size() - 1; ++part)
        {
            folderKey = folderKey.isEmpty() ? parts[part]
                                            : folderKey + "/" + parts[part];
            node = &node->getOrCreateFolder(parts[part], folderKey);
        }

        BrowserEntry entry;
        entry.folder = node->key;
        entry.name = file.getFileNameWithoutExtension();
        entry.id = i;
        node->entries.push_back(std::move(entry));
    }

    return tree;
}

// Filter-type menu: the same two-column browser. Only families with several
// filter variants get a folder; single filters stay as root entries. Root
// entries, folder entries and folders are sorted alphabetically.
// ids are indices into the filterType choice parameter.
inline BrowserFolderNode buildFilterTree(const juce::StringArray& filterNames)
{
    BrowserFolderNode tree;

    auto addEntry = [&filterNames] (BrowserFolderNode& node, int id)
    {
        if (! juce::isPositiveAndBelow(id, filterNames.size()))
            return;

        BrowserEntry entry;
        entry.folder = node.key;
        entry.name = filterNames[id];
        entry.id = id;
        node.entries.push_back(std::move(entry));
    };

    // Single filter types: no folder, shown directly in the left column.
    for (int id : { 1, 4, 9 })
        addEntry(tree, id);

    struct Group
    {
        const char* key;
        const char* label;
        std::initializer_list<int> ids;
    };

    const Group groups[] = {
        { "k35", "K35", { 0, 5 } },
        { "obxd", "OB-Xd", { 2, 3, 6, 7, 8 } },
        { "cascade", "Cascade 24 dB", { 10, 11, 12, 13, 14, 15 } },
    };

    for (const auto& group : groups)
    {
        auto& folder = tree.getOrCreateFolder(group.label, group.key);

        for (int id : group.ids)
            addEntry(folder, id);
    }

    const auto byName = [] (const BrowserEntry& a, const BrowserEntry& b)
    {
        return a.name.compareIgnoreCase(b.name) < 0;
    };

    std::sort(tree.entries.begin(), tree.entries.end(), byName);

    for (auto& folder : tree.folders)
        std::sort(folder.entries.begin(), folder.entries.end(), byName);

    std::sort(tree.folders.begin(), tree.folders.end(),
              [] (const BrowserFolderNode& a, const BrowserFolderNode& b)
              {
                  return a.name.compareIgnoreCase(b.name) < 0;
              });

    return tree;
}

inline bool findFolderKeyForId(const BrowserFolderNode& node, int id,
                                     juce::String& folderKey)
{
    for (const auto& entry : node.entries)
        if (entry.id == id)
        {
            folderKey = entry.folder;
            return true;
        }

    for (const auto& folder : node.folders)
        if (findFolderKeyForId(folder, id, folderKey))
            return true;

    return false;
}

inline const BrowserFolderNode* findFolderByKey(const BrowserFolderNode& node,
                                               const juce::String& key)
{
    if (node.key == key)
        return &node;

    for (const auto& folder : node.folders)
        if (auto* found = findFolderByKey(folder, key))
            return found;

    return nullptr;
}

// Square scrollbar thumb in the theme accent (JUCE's default is a rounded
// grey pill, which reads as a foreign OS widget next to the square UI).
class PresetPopupScrollLookAndFeel : public juce::LookAndFeel_V4
{
public:
    void drawScrollbar(juce::Graphics& g, juce::ScrollBar&, int x, int y,
                       int width, int height, bool isScrollbarVertical,
                       int thumbStartPosition, int thumbSize, bool isMouseOver,
                       bool isMouseDown) override
    {
        auto thumb = isScrollbarVertical
                         ? juce::Rectangle<int>(x + 2, y + thumbStartPosition,
                                                juce::jmax(2, width - 4), thumbSize)
                         : juce::Rectangle<int>(x + thumbStartPosition, y + 2,
                                                thumbSize, juce::jmax(2, height - 4));

        g.setColour(polytheme::roles::scrollThumb(isMouseOver, isMouseDown));
        g.fillRect(thumb);
    }
};

class BrowserPopup : public juce::Component
{
public:
    BrowserPopup()
    {
        setWantsKeyboardFocus(true);

        for (auto* viewport : { &leftViewport, &rightViewport })
        {
            viewport->setScrollBarsShown(true, false, true, false);
            viewport->setLookAndFeel(&scrollLookAndFeel);
            viewport->getVerticalScrollBar().setLookAndFeel(&scrollLookAndFeel);
        }

        leftViewport.setViewedComponent(&leftList, false);
        rightViewport.setViewedComponent(&rightList, false);
        addAndMakeVisible(leftViewport);
        addAndMakeVisible(rightViewport);
    }

    ~BrowserPopup() override
    {
        for (auto* viewport : { &leftViewport, &rightViewport })
        {
            viewport->getVerticalScrollBar().setLookAndFeel(nullptr);
            viewport->setLookAndFeel(nullptr);
        }
    }

    std::function<void(int)> onEntryChosen;
    // Right-click on an entry or folder (preset browser). The browser stays
    // open; the click position is in screen coordinates.
    std::function<void(int, juce::Point<int>)> onEntryContextMenu;
    std::function<void(const juce::String&, juce::Point<int>)> onFolderContextMenu;
    std::function<void()> onClosed;

    // Left column caption and empty-state text. The preset menu leaves these
    // at the defaults; the filter menu sets "FILTERS".
    juce::String leftHeaderTitle { "PRESETS" };
    juce::String emptyEntryText { "No presets" };
    juce::String emptyFolderText { "Empty folder" };
    juce::String noFolderText { "Empty folder" };
    bool openFirstFolderIfUnselected { true };

    void setRowHeightOverride(int height) { rowHeightOverride = height; }
    void setMinimumPanelWidth(int width) { minPanelWidthOverride = width; }
    void setRowFontSizes(float rowSize, float descriptionSize)
    {
        rowFontSizeOverride = rowSize;
        descriptionFontSizeOverride = descriptionSize;
    }

    // Opens the flyout with a fresh tree. anchorInParent is the target combo's
    // bounds in this overlay's coordinate space. The selected item's folder is
    // shown on the right, the item is marked and scrolled into view.
    void open(BrowserFolderNode tree, int selectedIdIn,
              juce::Rectangle<int> anchorInParent)
    {
        root = std::move(tree);
        anchorRect = anchorInParent;
        selectedId = selectedIdIn;
        selectedFolder = nullptr;
        submenuHoverActive = false;
        contextMenuActive = false;
        closeOnPointerLeave = false;
        ++hoverCollapseGeneration;
        ++contextLeaveGeneration;
        leftHover = -1;
        rightHover = -1;
        leftHighlight = -1;
        rightHighlight = -1;

        uiScale = juce::jlimit(0.75f, 2.5f, (float) anchorRect.getHeight() / 28.0f);
        rowHeight = rowHeightOverride > 0
                        ? scaled (rowHeightOverride)
                        : juce::jmax(18, scaled(designtokens::presetPopup::rowH));
        headerHeight = scaled(designtokens::presetPopup::headerH);

        for (auto* viewport : { &leftViewport, &rightViewport })
            viewport->setScrollBarThickness(juce::jmax(6, scaled(8)));

        rebuildLeftRows();

        // Select the folder that holds the current preset. Root entries have no
        // folder; in that case show the first folder so the right pane is not
        // blank (the current root preset is still marked on the left).
        juce::String folderKey;
        if (selectedId >= 0)
            findFolderKeyForId(root, selectedId, folderKey);

        selectedEntryFolderKey = folderKey;

        const BrowserFolderNode* folder =
            folderKey.isNotEmpty() ? findFolderByKey(root, folderKey) : nullptr;

        if (folder == nullptr && openFirstFolderIfUnselected
            && ! root.folders.empty())
            folder = &root.folders.front();

        selectedFolder = folder;
        rebuildRightRows();

        rightHighlight = rightRowForId(selectedId);

        const bool presetInRightPane =
            rightHighlight >= 0
            && rightRows[(size_t) rightHighlight].entry != nullptr
            && rightRows[(size_t) rightHighlight].entry->id == selectedId;

        if (rightHighlight < 0 && ! rightRows.empty())
            rightHighlight = 0;

        leftHighlight = folder != nullptr ? leftRowForFolderKey(folder->key)
                                          : leftRowForId(selectedId);

        if (leftHighlight < 0 && ! leftRows.empty())
            leftHighlight = 0;

        activeColumn = presetInRightPane ? 1 : 0;

        // The height is fixed when the popup opens so switching folders only
        // changes the right list, not the panel geometry.
        const int maxHeight = juce::jmin(getHeight() - scaled(16),
                                         scaled(designtokens::presetPopup::panelMaxH));
        const int leftHeight = (int) leftRows.size() * rowHeight;
        const int rightHeight = (int) rightRows.size() * rowHeight;
        const int desired = juce::jmax(leftHeight, rightHeight) + scaled(4)
                            + headerHeight + scaled(4);
        panelHeight = juce::jlimit(juce::jmin(scaled(80), maxHeight),
                                   juce::jmax(1, maxHeight), desired);

        setVisible(true);
        toFront(true);
        layout();

        leftViewport.setViewPosition(0, 0);
        rightViewport.setViewPosition(0, 0);
        scrollRowIntoView(0, leftHighlight, false);

        if (presetInRightPane)
            scrollRowIntoView(1, rightHighlight, true);

        grabKeyboardFocus();
    }

    void close()
    {
        if (! isVisible())
            return;

        setVisible(false);
        leftHover = -1;
        rightHover = -1;
        submenuHoverActive = false;
        contextMenuActive = false;
        closeOnPointerLeave = false;
        ++hoverCollapseGeneration;
        ++contextLeaveGeneration;
        leftHighlight = -1;
        rightHighlight = -1;

        if (onClosed != nullptr)
            onClosed();
    }

    // While a context menu is shown on top of the browser, keep the browser
    // (including a hover-opened right column) open. After the context menu
    // closes, the browser closes once the pointer leaves the whole panel.
    void setContextMenuActive(bool active)
    {
        if (contextMenuActive == active)
            return;

        contextMenuActive = active;
        ++hoverCollapseGeneration;

        if (active)
        {
            closeOnPointerLeave = true;
            ++contextLeaveGeneration;
            return;
        }

        scheduleContextCloseCheck();
    }

    // The popup reads polytheme colours while painting, so the editor only
    // needs to trigger a repaint when the theme changes.
    void applyTheme()
    {
        leftList.repaint();
        rightList.repaint();
        repaint();
    }

    void paint(juce::Graphics& g) override
    {
        if (panelRect.isEmpty())
            return;

        // Soft drop shadow, panel fill, 1 px outline and the accent rule along
        // the top edge, matching the other in-editor popups.
        g.setColour(polytheme::roles::shadow());
        g.fillRect(panelRect.translated(0, scaled(2)).expanded(scaled(2), scaled(1)));
        g.setColour(background);
        g.fillRect(panelRect);
        g.setColour(outline);
        g.drawRect(panelRect, 1);
        g.setColour(accent);
        g.fillRect(panelRect.getX() + 1, panelRect.getY() + 1,
                   panelRect.getWidth() - 2, scaled(2));

        const auto inner = panelRect.reduced(1).withTrimmedTop(scaled(2));
        const int headerBottom = inner.getY() + headerHeight;

        // Column divider (only with an open folder) and the hairline under the
        // captions.
        g.setColour(outline);

        if (selectedFolder != nullptr)
            g.fillRect(dividerX, inner.getY(), 1, inner.getHeight());

        g.fillRect(inner.getX(), headerBottom, inner.getWidth(), 1);

        g.setFont(headerFont());
        g.setColour(dimText);
        g.drawText(leftHeaderTitle, leftHeaderBounds().reduced(scaled(10), 0),
                   juce::Justification::centredLeft, true);

        if (selectedFolder != nullptr)
        {
            g.setColour(accent);
            g.drawText(selectedFolder->name,
                       rightHeaderBounds().reduced(scaled(10), 0),
                       juce::Justification::centredLeft, true);
        }
    }

    void resized() override
    {
        layout();
    }

    void mouseDown(const juce::MouseEvent& e) override
    {
        if (! panelRect.contains(e.getPosition()))
            close();
    }

    void mouseMove(const juce::MouseEvent& e) override
    {
        if (! contextMenuActive && closeOnPointerLeave)
        {
            if (! panelRect.contains(e.getPosition()))
            {
                scheduleContextCloseCheck();
                return;
            }

            ++contextLeaveGeneration;
        }

        if (selectedFolder == nullptr)
            return;

        const auto rightArea = rightViewport.getBounds()
                                   .getUnion(rightHeaderBounds());

        if (rightArea.contains(e.getPosition()))
            ++hoverCollapseGeneration;
        else
            scheduleHoverCollapse();
    }

    void mouseExit(const juce::MouseEvent&) override
    {
        if (contextMenuActive)
            return;

        if (closeOnPointerLeave)
        {
            scheduleContextCloseCheck();
            return;
        }

        scheduleHoverCollapse();
    }

    bool keyPressed(const juce::KeyPress& key) override
    {
        if (key == juce::KeyPress::escapeKey)
        {
            close();
            return true;
        }

        if (key == juce::KeyPress::upKey)
        {
            moveHighlight(activeColumn, -1);
            return true;
        }

        if (key == juce::KeyPress::downKey)
        {
            moveHighlight(activeColumn, 1);
            return true;
        }

        if (key == juce::KeyPress::homeKey)
        {
            setHighlight(activeColumn, 0, true);
            return true;
        }

        if (key == juce::KeyPress::endKey)
        {
            setHighlight(activeColumn, (int) rowsFor(activeColumn).size() - 1,
                         true);
            return true;
        }

        if (key == juce::KeyPress::returnKey)
        {
            activateHighlighted();
            return true;
        }

        if (key == juce::KeyPress::leftKey)
        {
            focusLeftColumn();
            return true;
        }

        if (key == juce::KeyPress::rightKey)
        {
            openHighlightedFolder();
            return true;
        }

        return false;
    }

private:
    struct Row
    {
        bool isFolder = false;
        const BrowserFolderNode* folder = nullptr;
        const BrowserEntry* entry = nullptr;
        int depth = 0;
    };

    // Row list inside one column viewport. It only paints and reports clicks;
    // selection, folder state and scrolling live in BrowserPopup.
    class ColumnList : public juce::Component
    {
    public:
        ColumnList(BrowserPopup& ownerIn, int columnIn)
            : owner(ownerIn), column(columnIn)
        {
            polyui::interaction::declare(
                *this, polyui::interaction::Cursor::Arrow,
                polyui::interaction::Hover::Wash);
        }

        void paint(juce::Graphics& g) override { owner.paintColumn(g, column); }

        void mouseMove(const juce::MouseEvent& e) override
        {
            if (owner.contextMenuActive)
                return;

            owner.setHoverRow(column, owner.rowIndexAt(column, e.y));
        }

        void mouseExit(const juce::MouseEvent&) override
        {
            if (owner.contextMenuActive)
                return;

            owner.setHoverRow(column, -1);

            if (owner.closeOnPointerLeave)
                owner.scheduleContextCloseCheck();
        }

        void mouseDown(const juce::MouseEvent& e) override
        {
            if (e.mods.isPopupMenu())
            {
                // Right-click must not activate/load the entry.
                owner.handleRowContextClick(column, owner.rowIndexAt(column, e.y),
                                            e.getScreenPosition());
                return;
            }

            owner.handleRowClick(column, owner.rowIndexAt(column, e.y));
        }

        void mouseWheelMove(const juce::MouseEvent&,
                            const juce::MouseWheelDetails& wheel) override
        {
            owner.scrollByPixels(column,
                                 -wheel.deltaY * (float) owner.rowHeight * 2.5f);
        }

    private:
        BrowserPopup& owner;
        int column = 0;
    };

    int scaled(float value) const
    {
        return juce::jmax(1, juce::roundToInt(value * uiScale));
    }

    juce::Font rowFont(bool bold) const
    {
        const float size = rowFontSizeOverride > 0.0f
                               ? rowFontSizeOverride
                               : designtokens::typography::popupRow;
        return juce::Font(klangfont::options(
            size * uiScale, bold ? juce::Font::bold : juce::Font::plain));
    }

    juce::Font descriptionFont() const
    {
        const float size = descriptionFontSizeOverride > 0.0f
                               ? descriptionFontSizeOverride
                               : designtokens::typography::description;
        return juce::Font(klangfont::options(
            size * uiScale, juce::Font::plain));
    }

    juce::Colour descriptionColour() const
    {
        // Dark themes get a dimmer second line; Atari is already light-on-dark
        // ink and keeps the normal dim colour.
        return polytheme::atariLook ? dimText : dimText.darker(0.3f);
    }

    juce::Font headerFont() const
    {
        return juce::Font(klangfont::options(
            designtokens::typography::popupHeader * uiScale,
            juce::Font::bold));
    }

    // --- Row model ---------------------------------------------------------

    std::vector<Row>& rowsFor(int column)
    {
        return column == 0 ? leftRows : rightRows;
    }

    const std::vector<Row>& rowsFor(int column) const
    {
        return column == 0 ? leftRows : rightRows;
    }

    int& highlightFor(int column)
    {
        return column == 0 ? leftHighlight : rightHighlight;
    }

    int& hoverFor(int column)
    {
        return column == 0 ? leftHover : rightHover;
    }

    juce::Viewport& viewportFor(int column)
    {
        return column == 0 ? leftViewport : rightViewport;
    }

    ColumnList& listFor(int column)
    {
        return column == 0 ? leftList : rightList;
    }

    const ColumnList& listFor(int column) const
    {
        return column == 0 ? leftList : rightList;
    }

    juce::Rectangle<int> leftHeaderBounds() const
    {
        return { leftViewport.getX(), leftViewport.getY() - headerHeight,
                 leftViewport.getWidth(), headerHeight };
    }

    juce::Rectangle<int> rightHeaderBounds() const
    {
        return { rightViewport.getX(), rightViewport.getY() - headerHeight,
                 rightViewport.getWidth(), headerHeight };
    }

    void rebuildLeftRows()
    {
        leftRows.clear();

        // Root entries first (Init), then the whole folder tree, indented.
        for (const auto& entry : root.entries)
        {
            Row row;
            row.entry = &entry;
            leftRows.push_back(row);
        }

        appendFolderRows(root, 0);
    }

    void appendFolderRows(const BrowserFolderNode& node, int depth)
    {
        for (const auto& folder : node.folders)
        {
            Row row;
            row.isFolder = true;
            row.folder = &folder;
            row.depth = depth;
            leftRows.push_back(row);

            // Nested folders stay visible; the flyout never hides structure.
            appendFolderRows(folder, depth + 1);
        }
    }

    void rebuildRightRows()
    {
        rightRows.clear();

        if (selectedFolder == nullptr)
            return;

        // Presets of the selected folder first, then its subfolders as rows.
        // The latter can be opened in place once nested folders appear.
        for (const auto& entry : selectedFolder->entries)
        {
            Row row;
            row.entry = &entry;
            rightRows.push_back(row);
        }

        for (const auto& folder : selectedFolder->folders)
        {
            Row row;
            row.isFolder = true;
            row.folder = &folder;
            rightRows.push_back(row);
        }
    }

    int leftRowForFolderKey(const juce::String& key) const
    {
        for (int i = 0; i < (int) leftRows.size(); ++i)
            if (leftRows[(size_t) i].folder != nullptr
                && leftRows[(size_t) i].folder->key == key)
                return i;

        return -1;
    }

    int leftRowForId(int id) const
    {
        for (int i = 0; i < (int) leftRows.size(); ++i)
            if (leftRows[(size_t) i].entry != nullptr
                && leftRows[(size_t) i].entry->id == id)
                return i;

        return -1;
    }

    int rightRowForId(int id) const
    {
        for (int i = 0; i < (int) rightRows.size(); ++i)
            if (rightRows[(size_t) i].entry != nullptr
                && rightRows[(size_t) i].entry->id == id)
                return i;

        return -1;
    }

    // --- Interaction -------------------------------------------------------

    // Shows the contents of a folder on the right. The folder row stays
    // selected in the left column, whether the folder was clicked there or a
    // subfolder row on the right.
    void selectFolder(const BrowserFolderNode* folder, bool focusRight)
    {
        if (folder == nullptr || folder == selectedFolder)
        {
            if (folder != nullptr && focusRight && ! rightRows.empty())
                activeColumn = 1;

            return;
        }

        selectedFolder = folder;
        rebuildRightRows();

        leftHighlight = leftRowForFolderKey(folder->key);
        rightHighlight = rightRowForId(selectedId);

        if (rightHighlight < 0 && ! rightRows.empty())
            rightHighlight = 0;

        activeColumn = focusRight && ! rightRows.empty() ? 1 : 0;

        layout();

        rightViewport.setViewPosition(0, 0);

        // Only centre the current preset when it actually lives in this folder;
        // otherwise start at the top of the new list.
        const bool currentInFolder =
            rightHighlight >= 0
            && rightRows[(size_t) rightHighlight].entry != nullptr
            && rightRows[(size_t) rightHighlight].entry->id == selectedId;

        if (currentInFolder)
            scrollRowIntoView(1, rightHighlight, true);

        scrollRowIntoView(0, leftHighlight, false);
        leftList.repaint();
        rightList.repaint();
        repaint();
    }

    void handleRowContextClick(int column, int rowIndex,
                               juce::Point<int> screenPosition)
    {
        if (! juce::isPositiveAndBelow(rowIndex, (int) rowsFor(column).size()))
            return;

        const auto& row = rowsFor(column)[(size_t) rowIndex];

        auto markContextRow = [this, column, rowIndex]
        {
            // Keep the right-clicked row visibly selected and hovered while the
            // context menu is open, even when the mouse moves onto the menu.
            activeColumn = column;
            highlightFor(column) = rowIndex;
            hoverFor(column) = rowIndex;
            leftList.repaint();
            rightList.repaint();
        };

        if (row.isFolder)
        {
            if (row.folder != nullptr && onFolderContextMenu != nullptr)
            {
                markContextRow();
                onFolderContextMenu(row.folder->key, screenPosition);
            }

            return;
        }

        if (row.entry == nullptr || onEntryContextMenu == nullptr)
            return;

        const int entryId = row.entry->id;

        // Keep the browser open beneath the context menu; the editor tells us
        // when the menu closed so the pointer-leave check can resume.
        markContextRow();
        onEntryContextMenu(entryId, screenPosition);
    }

    void handleRowClick(int column, int rowIndex)
    {
        if (! juce::isPositiveAndBelow(rowIndex, (int) rowsFor(column).size()))
            return;

        grabKeyboardFocus();
        activeColumn = column;
        highlightFor(column) = rowIndex;
        submenuHoverActive = false;
        ++hoverCollapseGeneration;

        const auto& row = rowsFor(column)[(size_t) rowIndex];

        if (row.isFolder)
            selectFolder(row.folder, column == 1);
        else
            activateEntry(row.entry);
    }

    void activateEntry(const BrowserEntry* entry)
    {
        if (entry == nullptr)
            return;

        const int chosenId = entry->id;
        close();

        if (onEntryChosen != nullptr)
            onEntryChosen(chosenId);
    }

    void activateHighlighted()
    {
        const auto column = activeColumn;
        const int rowIndex = highlightFor(column);

        if (! juce::isPositiveAndBelow(rowIndex, (int) rowsFor(column).size()))
            return;

        const auto row = rowsFor(column)[(size_t) rowIndex];
        submenuHoverActive = false;
        ++hoverCollapseGeneration;

        if (row.isFolder)
            selectFolder(row.folder, column == 1);
        else
            activateEntry(row.entry);
    }

    // Left: back to the folder list, highlight the active folder.
    void focusLeftColumn()
    {
        if (activeColumn == 0)
            return;

        activeColumn = 0;

        if (selectedFolder != nullptr)
        {
            const int index = leftRowForFolderKey(selectedFolder->key);

            if (index >= 0)
            {
                leftHighlight = index;
                scrollRowIntoView(0, index, false);
            }
        }

        leftList.repaint();
        rightList.repaint();
    }

    // Right: open the highlighted folder in the right column.
    void openHighlightedFolder()
    {
        const auto column = activeColumn;
        const int rowIndex = highlightFor(column);
        const auto& rows = rowsFor(column);

        if (! juce::isPositiveAndBelow(rowIndex, (int) rows.size()))
            return;

        const auto& row = rows[(size_t) rowIndex];

        if (row.isFolder)
            selectFolder(row.folder, true);
    }

    void moveHighlight(int column, int delta)
    {
        auto& rows = rowsFor(column);

        if (rows.empty())
            return;

        activeColumn = column;
        const int current = highlightFor(column);
        const int next =
            current < 0 ? (delta > 0 ? 0 : (int) rows.size() - 1)
                        : juce::jlimit(0, (int) rows.size() - 1, current + delta);
        setHighlight(column, next, true);
    }

    void setHighlight(int column, int rowIndex, bool scrollIntoView)
    {
        auto& rows = rowsFor(column);

        if (rows.empty())
        {
            highlightFor(column) = -1;
            return;
        }

        activeColumn = column;
        highlightFor(column) = juce::jlimit(0, (int) rows.size() - 1, rowIndex);

        if (scrollIntoView)
            scrollRowIntoView(column, highlightFor(column), false);

        leftList.repaint();
        rightList.repaint();
    }

    void setHoverRow(int column, int rowIndex)
    {
        if (hoverFor(column) == rowIndex)
            return;

        hoverFor(column) = rowIndex;
        listFor(column).repaint();

        // Submenus open on hover, like a native menu. Clicking still works.
        if (rowIndex >= 0)
        {
            const auto& rows = rowsFor(column);

            if (juce::isPositiveAndBelow(rowIndex, (int) rows.size()))
            {
                const auto& row = rows[(size_t) rowIndex];

                if (row.isFolder && row.folder != nullptr)
                {
                    submenuHoverActive = true;
                    ++hoverCollapseGeneration;
                    selectFolder(row.folder, column == 1);
                    return;
                }
            }
        }

        scheduleHoverCollapse();
    }

    void scheduleContextCloseCheck()
    {
        if (! closeOnPointerLeave || contextMenuActive)
            return;

        const int generation = ++contextLeaveGeneration;
        juce::Component::SafePointer<BrowserPopup> safeThis(this);

        juce::Timer::callAfterDelay(140, [safeThis, generation]
        {
            auto* self = safeThis.getComponent();

            if (self == nullptr || generation != self->contextLeaveGeneration
                || self->contextMenuActive || ! self->closeOnPointerLeave)
                return;

            const auto mouse = juce::Desktop::getInstance()
                                   .getMainMouseSource()
                                   .getScreenPosition()
                                   .roundToInt();
            const auto local = self->getLocalPoint(nullptr, mouse);

            if (! self->panelRect.contains(local))
                self->close();
        });
    }

    void scheduleHoverCollapse()
    {
        if (contextMenuActive || closeOnPointerLeave
            || selectedFolder == nullptr || ! submenuHoverActive)
            return;

        const int generation = ++hoverCollapseGeneration;
        juce::Component::SafePointer<BrowserPopup> safeThis(this);

        juce::Timer::callAfterDelay(140, [safeThis, generation]
        {
            auto* self = safeThis.getComponent();

            if (self == nullptr || generation != self->hoverCollapseGeneration)
                return;

            if (self->selectedFolder == nullptr)
                return;

            const auto mouse = juce::Desktop::getInstance()
                                   .getMainMouseSource()
                                   .getScreenPosition()
                                   .roundToInt();
            const auto local = self->getLocalPoint(nullptr, mouse);
            const auto rightArea = self->rightViewport.getBounds()
                                       .getUnion(self->rightHeaderBounds());

            if (rightArea.contains(local))
                return;

            self->collapseHoverSubmenu();
        });
    }

    void collapseHoverSubmenu()
    {
        if (! submenuHoverActive || selectedFolder == nullptr)
            return;

        submenuHoverActive = false;
        selectedFolder = nullptr;
        rightHighlight = -1;
        activeColumn = 0;
        rebuildRightRows();
        layout();
        leftList.repaint();
        rightList.repaint();
        repaint();
    }

    // --- Scrolling ---------------------------------------------------------

    int rowIndexAt(int column, int y) const
    {
        if (rowHeight <= 0)
            return -1;

        const int index = y / rowHeight;
        return juce::isPositiveAndBelow(index, (int) rowsFor(column).size())
                   ? index
                   : -1;
    }

    juce::Rectangle<int> rowBounds(int column, int rowIndex) const
    {
        return { 0, rowIndex * rowHeight, listFor(column).getWidth(), rowHeight };
    }

    void scrollByPixels(int column, float deltaY)
    {
        auto& viewport = viewportFor(column);
        const int maxY =
            juce::jmax(0, listFor(column).getHeight() - viewport.getHeight());
        const int y = juce::jlimit(0, maxY,
                                   viewport.getViewPositionY()
                                       + juce::roundToInt(deltaY));
        viewport.setViewPosition(0, y);
    }

    void scrollRowIntoView(int column, int rowIndex, bool centre)
    {
        if (rowIndex < 0 || rowHeight <= 0)
            return;

        auto& viewport = viewportFor(column);
        const int viewHeight = viewport.getHeight();

        if (viewHeight <= 0)
            return;

        const int y = rowIndex * rowHeight;
        int position = viewport.getViewPositionY();

        if (centre)
            position = y - juce::jmax(0, (viewHeight - rowHeight) / 2);
        else if (y < position)
            position = y;
        else if (y + rowHeight > position + viewHeight)
            position = y + rowHeight - viewHeight;

        const int maxY =
            juce::jmax(0, listFor(column).getHeight() - viewHeight);
        viewport.setViewPosition(0, juce::jlimit(0, maxY, position));
    }

    // --- Layout ------------------------------------------------------------

    void updateListSize(int column)
    {
        auto& viewport = viewportFor(column);
        const int contentHeight =
            (int) rowsFor(column).size() * rowHeight + scaled(4);
        const bool needsScrollbar = contentHeight > viewport.getHeight();
        const int contentWidth =
            juce::jmax(1, viewport.getWidth()
                              - (needsScrollbar
                                     ? viewport.getScrollBarThickness()
                                     : 0));

        listFor(column).setSize(contentWidth,
                                juce::jmax(viewport.getHeight(), contentHeight));
    }

    void layout()
    {
        if (getWidth() <= 0 || getHeight() <= 0)
            return;

        const int margin = scaled(designtokens::presetPopup::margin);
        const int gap = scaled(designtokens::presetPopup::gap);
        const auto area = getLocalBounds().reduced(margin);

        if (area.isEmpty())
            return;

        int width;

        // Folder trees start at the dropdown width and expand when a folder
        // is open; flat lists (model/choice) keep their content-driven width.
        if (! root.folders.empty())
        {
            const int baseWidth = selectedFolder != nullptr
                                      ? designtokens::presetPopup::panelW
                                      : 200;
            width = juce::jmax(anchorRect.getWidth(), scaled(baseWidth));
            width = juce::jmin(width, area.getWidth());
        }
        else
        {
            width = juce::jmax(anchorRect.getWidth(),
                               scaled(minPanelWidthOverride > 0
                                          ? minPanelWidthOverride
                                          : 200));
            width = juce::jmin(width, area.getWidth());
            width = juce::jmax(width,
                               juce::jmin(anchorRect.getWidth(), area.getWidth()));
        }

        // Height follows the visible rows; a closed submenu only needs the
        // left list, so the panel does not keep empty space from a previous
        // right column.
        const int visibleRightRows =
            selectedFolder != nullptr ? (int) rightRows.size() : 0;
        const int visibleRows = juce::jmax((int) leftRows.size(), visibleRightRows);
        const int desiredHeight = visibleRows * rowHeight + scaled(4)
                                  + headerHeight + scaled(4);
        const int maxHeight = juce::jmin(area.getHeight(),
                                         scaled(designtokens::presetPopup::panelMaxH));
        const int height = juce::jlimit(juce::jmin(scaled(80), maxHeight),
                                        juce::jmax(1, maxHeight), desiredHeight);

        const int x = juce::jlimit(area.getX(),
                                   juce::jmax(area.getX(), area.getRight() - width),
                                   anchorRect.getX());
        int y = anchorRect.getBottom() + gap;

        if (y + height > area.getBottom())
        {
            const int above = anchorRect.getY() - gap - height;

            if (above >= area.getY())
                y = above;
            else
                y = juce::jmax(area.getY(), area.getBottom() - height);
        }

        panelRect = { x, y, width, height };

        const auto inner = panelRect.reduced(1).withTrimmedTop(scaled(2));
        auto columns = inner.withTrimmedTop(headerHeight);

        const int contentWidth = columns.getWidth();
        int leftWidth = juce::roundToInt((float) contentWidth * 0.42f);
        leftWidth = juce::jmax(scaled(80), leftWidth);
        leftWidth = juce::jmin(leftWidth,
                               juce::jmax(0, contentWidth - scaled(110)));
        leftWidth = juce::jmin(leftWidth, contentWidth);

        const auto fullColumns = columns;
        auto leftRect = columns.removeFromLeft(leftWidth);
        const auto rightRect = columns.withTrimmedLeft(1);

        if (selectedFolder != nullptr)
        {
            dividerX = leftRect.getRight();
            leftViewport.setBounds(leftRect);
            rightViewport.setVisible(true);
            rightViewport.setBounds(rightRect);

            updateListSize(0);
            updateListSize(1);

            leftViewport.setViewPosition(leftViewport.getViewPosition());
            rightViewport.setViewPosition(rightViewport.getViewPosition());
        }
        else
        {
            dividerX = -1;
            leftViewport.setBounds(fullColumns);
            rightViewport.setVisible(false);
            rightViewport.setBounds({});

            updateListSize(0);
        }

        repaint();
    }

    // --- Painting ----------------------------------------------------------

    void paintColumn(juce::Graphics& g, int column)
    {
        const auto& rows = rowsFor(column);

        if (rows.empty())
        {
            g.setFont(rowFont(false));
            g.setColour(dimText);
            g.drawText(column == 0
                           ? emptyEntryText
                           : (selectedFolder == nullptr ? noFolderText : emptyFolderText),
                       listFor(column).getLocalBounds().reduced(scaled(10), 0),
                       juce::Justification::centredLeft, true);
            return;
        }

        const auto clip = g.getClipBounds();

        for (int i = 0; i < (int) rows.size(); ++i)
        {
            const auto bounds = rowBounds(column, i);

            if (! clip.intersects(bounds))
                continue;

            const auto& row = rows[(size_t) i];
            const bool isCurrentEntry =
                row.entry != nullptr && row.entry->id == selectedId;
            const bool isSelectedFolder =
                row.isFolder && selectedFolder != nullptr
                && row.folder == selectedFolder;
            const bool highlighted = column == activeColumn
                                     && i == highlightFor(column);
            const bool hovered = i == hoverFor(column);

            if (isCurrentEntry || isSelectedFolder)
            {
                g.setColour(polytheme::roles::rowHover());
                g.fillRect(bounds);
                g.setColour(accent);
                g.fillRect(bounds.getX(), bounds.getY(), scaled(2),
                           bounds.getHeight());

                // 1 px separator so two adjacent selected rows (current entry
                // and its folder) do not merge into one green block. Use the
                // normal theme line colour; the panel colour was almost
                // invisible on the light Atari ground.
                g.setColour(outline);
                g.fillRect(bounds.getX(), bounds.getBottom() - 1,
                           bounds.getWidth(), 1);
            }
            else if (highlighted || hovered)
            {
                // Derived from the text colour so the row highlight stays
                // visible on the light Atari ground as well.
                g.setColour(highlighted ? polytheme::roles::rowSelected()
                                        : polytheme::roles::rowStripe());
                g.fillRect(bounds);
            }

            const int indent = scaled(10) + row.depth * scaled(14);

            if (row.isFolder)
            {
                const bool containsCurrent =
                    row.folder != nullptr
                    && selectedEntryFolderKey.isNotEmpty()
                    && (selectedEntryFolderKey == row.folder->key
                        || selectedEntryFolderKey.startsWith (row.folder->key + "/"));

                g.setFont(rowFont(containsCurrent));
                g.setColour(accent);
                g.drawText(row.folder != nullptr ? row.folder->name
                                                 : juce::String(),
                           indent, bounds.getY(),
                           bounds.getWidth() - indent - scaled(24),
                           bounds.getHeight(),
                           juce::Justification::centredLeft, true);

                // Small ">" marks folders that open in the other column.
                drawChevron(g, { bounds.getRight() - scaled(20), bounds.getY(),
                                 scaled(10), bounds.getHeight() },
                            isSelectedFolder ? accent : dimText);
            }
            else if (row.entry != nullptr)
            {
                auto textArea = bounds.withTrimmedLeft(indent)
                                      .withTrimmedRight(scaled(26));

                if (row.entry->description.isNotEmpty())
                {
                    auto nameArea = textArea.removeFromTop(
                        juce::roundToInt((float) bounds.getHeight() * 0.55f));

                    g.setFont(rowFont(isCurrentEntry));
                    g.setColour(isCurrentEntry ? accent : text);
                    g.drawText(row.entry->name, nameArea,
                               juce::Justification::centredLeft, true);

                    g.setFont(descriptionFont());
                    g.setColour(isCurrentEntry ? accent.withAlpha(0.75f)
                                               : descriptionColour());
                    g.drawText(row.entry->description, textArea,
                               juce::Justification::centredLeft, true);
                }
                else
                {
                    g.setFont(rowFont(isCurrentEntry));
                    g.setColour(isCurrentEntry ? accent : text);
                    g.drawText(row.entry->name, textArea,
                               juce::Justification::centredLeft, true);
                }

                if (isCurrentEntry)
                {
                    const auto tickArea = juce::Rectangle<int>(
                        bounds.getRight() - scaled(24), bounds.getY(),
                        scaled(16), bounds.getHeight());
                    drawTick(g, tickArea, accent);
                }
            }
        }
    }

    void drawChevron(juce::Graphics& g, juce::Rectangle<int> area,
                     juce::Colour colour) const
    {
        const auto centre = area.toFloat().getCentre();
        const float size = (float) scaled(3);

        juce::Path chevron;
        chevron.startNewSubPath(centre.x - size * 0.6f, centre.y - size * 1.2f);
        chevron.lineTo(centre.x + size * 0.6f, centre.y);
        chevron.lineTo(centre.x - size * 0.6f, centre.y + size * 1.2f);

        g.setColour(colour);
        g.strokePath(chevron, juce::PathStrokeType(
                                  juce::jmax(1.0f, 1.4f * uiScale),
                                  juce::PathStrokeType::curved,
                                  juce::PathStrokeType::rounded));
    }

    void drawTick(juce::Graphics& g, juce::Rectangle<int> area,
                  juce::Colour colour) const
    {
        const auto bounds = area.toFloat();
        const auto centre = bounds.getCentre();
        const float width = bounds.getWidth() * 0.62f;
        const float height = bounds.getHeight() * 0.52f;

        juce::Path tick;
        tick.startNewSubPath(centre.x - width * 0.5f, centre.y);
        tick.lineTo(centre.x - width * 0.12f, centre.y + height * 0.42f);
        tick.lineTo(centre.x + width * 0.5f, centre.y - height * 0.5f);

        g.setColour(colour);
        g.strokePath(tick, juce::PathStrokeType(
                                juce::jmax(1.2f, 1.7f * uiScale),
                                juce::PathStrokeType::curved,
                                juce::PathStrokeType::rounded));
    }

    BrowserFolderNode root;
    const BrowserFolderNode* selectedFolder = nullptr;
    int contextLeaveGeneration = 0;
    bool contextMenuActive = false;
    bool closeOnPointerLeave = false;
    std::vector<Row> leftRows;
    std::vector<Row> rightRows;
    juce::Rectangle<int> anchorRect;
    juce::Rectangle<int> panelRect;
    float uiScale = 1.0f;
    int rowHeight = 26;
    int rowHeightOverride = 0;
    int minPanelWidthOverride = 0;
    float rowFontSizeOverride = 0.0f;
    float descriptionFontSizeOverride = 0.0f;
    int headerHeight = 26;
    int panelHeight = 0;
    int dividerX = 0;
    int selectedId = -1;
    juce::String selectedEntryFolderKey;
    bool submenuHoverActive = false;
    int hoverCollapseGeneration = 0;
    int leftHover = -1;
    int rightHover = -1;
    int leftHighlight = -1;
    int rightHighlight = -1;
    int activeColumn = 0;

    juce::Viewport leftViewport;
    juce::Viewport rightViewport;
    ColumnList leftList { *this, 0 };
    ColumnList rightList { *this, 1 };
    PresetPopupScrollLookAndFeel scrollLookAndFeel;
};

} // namespace polyui
