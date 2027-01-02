#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "PluginProcessor.h"

#include "UiTheme.h"
#include "ui/ExplanationTooltip.h"
#include "ui/PolyWidgets.h"
#include "ui/PresetDialog.h"
#include "ui/UiSectionBuilder.h"
#include "ui/BrowserPopup.h"
#include "MasterFxOverlay.h"
#include "MsegEditorOverlay.h"
#include "TutorialOverlay.h"
#include "FilterResponseGraph.h"
#include "EnvelopeGraph.h"
#include "InputCurveGraph.h"
#include "FilmEffect.h"
#include "GithubUpdateCheck.h"

// The GPU CRT path needs the patched juce_opengl component-render hook. The
// option is only defined for the KLANG target; treat it as off elsewhere.
#ifndef KLANG_CRT_GPU
 #define KLANG_CRT_GPU 0
#endif

#if KLANG_CRT_GPU
 #include "MonitorEffectGL.h"
#endif

using namespace polyui;

#include <array>
#include <cmath>
#include <functional>
#include <map>
#include <memory>
#include <set>
#include <vector>

// Chevron between the master FX chain stages. Painted rather than set as a
// ">" label so it stays legible at the small height of the title row.
class FxChainArrow : public juce::Component
{
public:
    FxChainArrow()
    {
        setInterceptsMouseClicks(true, false);
        polyui::interaction::declare(*this, polyui::interaction::Cursor::Hand,
                                     polyui::interaction::Hover::None);
        setTitle("Open master FX chain");
        setDescription("Open the master FX overlay");
    }

    std::function<void()> onClick;

    void mouseUp(const juce::MouseEvent&) override
    {
        if (onClick != nullptr)
            onClick();
    }

    bool activateWithKey(const juce::KeyPress& key)
    {
        if (key.getKeyCode() != juce::KeyPress::returnKey
            && key.getKeyCode() != juce::KeyPress::spaceKey)
            return false;

        if (onClick != nullptr)
            onClick();

        return true;
    }

    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override
    {
        return polyui::makeActionAccessibility(
            *this, juce::AccessibilityRole::button,
            [this] { if (onClick != nullptr) onClick(); },
            [] { return juce::String("Open master FX chain"); },
            [] { return juce::String("Open the master FX overlay"); },
            {}, false);
    }

    void mouseEnter(const juce::MouseEvent&) override { repaint(); }
    void mouseExit(const juce::MouseEvent&) override { repaint(); }

    void paint(juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat();
        const auto centre = r.getCentre();

        // Film: filled stage-direction triangle, off-white ink (prototype
        // 3.8 x 4.8 scaled by 0.879 for the 1220 canvas).
        const float halfHeight = 4.2f;
        const float halfWidth = 3.3f;
        juce::Path triangle;
        triangle.startNewSubPath(centre.x - halfWidth, centre.y - halfHeight);
        triangle.lineTo(centre.x + halfWidth, centre.y);
        triangle.lineTo(centre.x - halfWidth, centre.y + halfHeight);
        triangle.closeSubPath();
        g.setColour(klangtheme::film::whitePrimary().withAlpha(0.85f));
        g.fillPath(triangle);
    }
};

// Translucent wash over the master FX controls while the chain is bypassed.
// Never takes mouse clicks, so the master bar below it stays clickable.
class MasterFxDimOverlay : public juce::Component
{
public:
    MasterFxDimOverlay() { setInterceptsMouseClicks(false, false); }

    void paint(juce::Graphics& g) override
    {
        g.setColour(polytheme::roles::backdropWash());
        g.fillRect(getLocalBounds());
    }
};

// Film model dropdown list: in-canvas list opening under the OSC model
// field, in the grouped layout of the classic KLANG model menu. Entries
// are grouped by model type with a heading row per group; each entry
// shows the model name with its one-line description underneath, and the
// full description (with origin) in a tooltip card beside the hovered row.
// Width is capped at two columns (530 px), height at 470 px; the list
// scrolls when the family has more entries than fit.
class FilmModelListOverlay : public juce::Component
{
public:
    struct Entry
    {
        juce::String name;
        juce::String description;
        juce::String group;
        int globalIndex = 0;
    };

    FilmModelListOverlay()
    {
        setInterceptsMouseClicks(true, true);
        setVisible(false);
    }

    std::function<void(int)> onSelect;

    // Film backdrop halo: reports (listRect in content/design coordinates,
    // open) so the editor postprocess can blur/glow around the list.
    std::function<void(juce::Rectangle<int>, juce::Rectangle<int>, bool)>
        onHaloChanged;

    void showList(juce::Rectangle<int> fieldRect, float fieldTextX,
                  std::vector<Entry> entriesIn, int selectedGlobalIndex)
    {
        entries = std::move(entriesIn);
        selectedEntry = -1;

        for (int i = 0; i < (int) entries.size(); ++i)
            if (entries[(size_t) i].globalIndex == selectedGlobalIndex)
                selectedEntry = i;

        // Build display rows: a heading row whenever the group changes.
        rows.clear();

        juce::String lastGroup;

        for (int i = 0; i < (int) entries.size(); ++i)
        {
            const auto& entry = entries[(size_t) i];

            if (entry.group.isNotEmpty() && entry.group != lastGroup)
            {
                rows.push_back({ true, entry.group, -1, headingH });
                lastGroup = entry.group;
            }

            rows.push_back({ false, {}, i, entryH });
        }

        hoveredRow = -1;
        scrollPx = 0;

        const auto nameFont = klangfont::filmLabelFont(
            klangtheme::film::typography::listTitleScale, true,
            klangtheme::film::typography::trackingValue);
        const auto descFont = klangfont::filmLabelFont(
            klangtheme::film::typography::listDescriptionScale, false,
            klangtheme::film::typography::trackingValue);
        float widest = 0.0f;

        for (const auto& entry : entries)
        {
            widest = juce::jmax(
                widest,
                juce::GlyphArrangement::getStringWidth(
                    nameFont, entry.name.toUpperCase()));
            widest = juce::jmax(
                widest,
                juce::GlyphArrangement::getStringWidth(
                    descFont, oneLine(entry.description)));
        }

        const float maxListW = 360.0f; // narrower than two columns; long
                                       // descriptions truncate (tooltip shows all)
        int listW = juce::roundToInt(widest) + 8 + 14;
        listW = juce::jlimit(180, (int) maxListW, listW);

        // Film dropdown rule: the list window opens flush with the left edge
        // of the field text (first glyph); only the canvas clamp may shift it
        // left when there is not enough room. Row content keeps its own 8 px
        // inner padding.
        const int listX = juce::jlimit(
            8, juce::jmax(8, getWidth() - 8 - listW),
            juce::roundToInt(fieldTextX));
        listW = juce::jmin(listW, getWidth() - 8 - listX);

        const int listY = fieldRect.getBottom() + 2;
        const int totalH = totalHeight();
        const int availH = juce::jmax(entryH, getHeight() - 8 - listY);
        const int maxH = juce::jmin(470, availH);

        listRect = { listX, listY, listW, juce::jmin(totalH, maxH) };

        if (selectedEntry >= 0)
            ensureRowVisible(rowOfEntry(selectedEntry));

        setVisible(true);
        toFront(true);
        grabKeyboardFocus();

        if (onHaloChanged)
            onHaloChanged(listRect, {}, true);

        repaint();
    }

    void hideList()
    {
        const bool wasVisible = isVisible();
        setVisible(false);
        hoveredRow = -1;

        if (wasVisible && onHaloChanged && ! listRect.isEmpty())
            onHaloChanged(listRect, {}, false);
    }

    void paint(juce::Graphics& g) override
    {
        if (listRect.isEmpty())
            return;

        g.setColour(klangtheme::film::colour::openList);
        g.fillRect(listRect);

        {
            juce::Graphics::ScopedSaveState state(g);
            g.reduceClipRegion(listRect);

            int y = listRect.getY() - scrollPx;

        for (int r = 0; r < (int) rows.size(); ++r)
        {
            const auto& row = rows[(size_t) r];
            const int rowBottom = y + row.height;

            if (rowBottom > listRect.getY() && y < listRect.getBottom())
            {
                const auto rowRect = juce::Rectangle<int>(
                    listRect.getX(), y, listRect.getWidth(), row.height);

                if (row.isHeading)
                {
                    // Group heading: larger, with breathing room above it
                    // (text sits in the lower part of the taller heading row).
                    g.setFont(klangfont::filmLabelFont(
                        klangtheme::film::typography::listTitleScale, true,
                        0.04f));
                    g.setColour(klangtheme::film::whitePrimary());
                    g.drawText(row.heading.toUpperCase(),
                               listRect.getX() + 8, y + 14,
                               listRect.getWidth() - 16, 20,
                               juce::Justification::centredLeft, false);
                    g.setColour(juce::Colours::white.withAlpha(
                        klangtheme::film::alpha::hairline));
                    g.fillRect(listRect.getX() + 8, rowBottom - 1,
                               listRect.getWidth() - 16, 1);
                }
                else
                {
                    const auto& entry = entries[(size_t) row.entryIndex];
                    const bool isSelected = row.entryIndex == selectedEntry;

                    // Film dropdown path rule: the selected entry is always
                    // tinted with the Highlight Color (old-theme rule); hover
                    // adds the 14 % white wash on top, and the white marker
                    // bar stays as the selection marker.
                    if (isSelected)
                    {
                        g.setColour(polytheme::roles::rowHover());
                        g.fillRect(rowRect);
                    }

                    if (r == hoveredRow)
                    {
                        g.setColour(juce::Colours::white.withAlpha(
                            klangtheme::film::alpha::rowHover));
                        g.fillRect(rowRect);
                    }

                    if (isSelected)
                    {
                        // Marker bar over the full two-line row (name +
                        // description), white (red would vanish against the
                        // red hero panel behind the list edge).
                        g.setColour(klangtheme::film::whitePrimary());
                        g.fillRect(listRect.getX(), y, 3, row.height);
                    }

                    // All model titles are SemiBold; the selection is
                    // recognised by the white marker bar alone.
                    g.setFont(klangfont::filmLabelFont(
                        klangtheme::film::typography::listTitleScale, true,
                        klangtheme::film::typography::trackingValue));
                    // All list text is full white; only the selected title
                    // is additionally bold.
                    g.setColour(klangtheme::film::whitePrimary());
                    g.drawText(entry.name.toUpperCase(),
                               listRect.getX() + 8, y + 4,
                               listRect.getWidth() - 16, 20,
                               juce::Justification::centredLeft, true);

                    g.setFont(klangfont::filmLabelFont(
                        klangtheme::film::typography::listDescriptionScale,
                        false, klangtheme::film::typography::trackingValue));
                    // Descriptions stay a step darker than the titles.
                    g.setColour(klangtheme::film::whitePrimary().withAlpha(
                        klangtheme::film::alpha::listDesc));
                    g.drawText(oneLine(entry.description),
                               listRect.getX() + 8, y + 24,
                               listRect.getWidth() - 16, 18,
                               juce::Justification::centredLeft, true);
                }
            }

            y = rowBottom;
        }

        const int totalH = totalHeight();

        if (totalH > listRect.getHeight())
        {
            const float thumbH =
                (float) listRect.getHeight() * (float) listRect.getHeight()
                / (float) totalH;
            const float thumbY =
                (float) listRect.getY()
                + (float) scrollPx / (float) totalH
                      * (float) listRect.getHeight();
            g.setColour(juce::Colours::white.withAlpha(
                klangtheme::film::alpha::displayBorder));
            g.fillRect(juce::Rectangle<float>(
                           (float) (listRect.getRight() - 3), thumbY, 3.0f,
                           thumbH));
        }
        }

        paintTooltip(g);
    }

    void mouseMove(const juce::MouseEvent& e) override
    {
        const int row = rowAt(e.getPosition());

        if (row != hoveredRow)
        {
            hoveredRow = row;
            repaint();
        }
    }

    void mouseDown(const juce::MouseEvent& e) override
    {
        const int row = rowAt(e.getPosition());

        if (row >= 0 && ! rows[(size_t) row].isHeading
            && onSelect != nullptr)
        {
            const int globalIndex =
                entries[(size_t) rows[(size_t) row].entryIndex].globalIndex;
            hideList();
            onSelect(globalIndex);
            return;
        }

        hideList();
    }

    void mouseWheelMove(const juce::MouseEvent&,
                        const juce::MouseWheelDetails& wheel) override
    {
        scrollByPx(-juce::roundToInt(wheel.deltaY * 3.0f * (float) entryH));
    }

    bool keyPressed(const juce::KeyPress& key) override
    {
        if (key == juce::KeyPress::escapeKey)
        {
            hideList();
            return true;
        }

        if (key == juce::KeyPress::downKey || key == juce::KeyPress::upKey)
        {
            const int delta = key == juce::KeyPress::downKey ? 1 : -1;
            int current = hoveredRow >= 0 ? hoveredRow
                                          : rowOfEntry(selectedEntry);
            int next = current;

            do
            {
                next = juce::jlimit(0, (int) rows.size() - 1, next + delta);
            }
            while (next != current
                   && rows[(size_t) next].isHeading);

            if (next != current)
            {
                hoveredRow = next;
                ensureRowVisible(next);
                repaint();
            }

            return true;
        }

        if (key == juce::KeyPress::returnKey && hoveredRow >= 0
            && ! rows[(size_t) hoveredRow].isHeading
            && onSelect != nullptr)
        {
            const int globalIndex =
                entries[(size_t) rows[(size_t) hoveredRow].entryIndex]
                    .globalIndex;
            hideList();
            onSelect(globalIndex);
            return true;
        }

        return false;
    }

private:
    struct Row
    {
        bool isHeading = false;
        juce::String heading;
        int entryIndex = -1;
        int height = 38;
    };

    static constexpr int headingH = 40;
    static constexpr int entryH = 48;

    static juce::String oneLine(const juce::String& text)
    {
        return text.replaceCharacter('\n', ' ').trim();
    }

    int totalHeight() const
    {
        int total = 0;
        for (const auto& row : rows)
            total += row.height;
        return total;
    }

    int rowOfEntry(int entryIndex) const
    {
        for (int r = 0; r < (int) rows.size(); ++r)
            if (rows[(size_t) r].entryIndex == entryIndex)
                return r;

        return -1;
    }

    int rowTop(int rowIndex) const
    {
        int top = 0;
        for (int r = 0; r < rowIndex && r < (int) rows.size(); ++r)
            top += rows[(size_t) r].height;
        return top;
    }

    void ensureRowVisible(int rowIndex)
    {
        if (rowIndex < 0)
            return;

        const int top = rowTop(rowIndex);
        const int h = rows[(size_t) rowIndex].height;
        const int maxOffset =
            juce::jmax(0, totalHeight() - listRect.getHeight());

        if (top < scrollPx)
            scrollPx = top;
        else if (top + h > scrollPx + listRect.getHeight())
            scrollPx = top + h - listRect.getHeight();

        scrollPx = juce::jlimit(0, maxOffset, scrollPx);
    }

    int rowAt(juce::Point<int> pos) const
    {
        if (! listRect.contains(pos))
            return -1;

        int y = listRect.getY() - scrollPx;

        for (int r = 0; r < (int) rows.size(); ++r)
        {
            const int h = rows[(size_t) r].height;

            if (pos.y >= y && pos.y < y + h)
                return r;

            y += h;
        }

        return -1;
    }

    void scrollByPx(int deltaPx)
    {
        const int maxOffset =
            juce::jmax(0, totalHeight() - listRect.getHeight());
        scrollPx = juce::jlimit(0, maxOffset, scrollPx + deltaPx);
        repaint();
    }

    // Full description of the hovered entry in a tooltip card beside the
    // list (flipped to the left when there is no room on the right).
    void paintTooltip(juce::Graphics& g) const
    {
        if (hoveredRow < 0 || rows[(size_t) hoveredRow].isHeading)
            return;

        const auto& entry =
            entries[(size_t) rows[(size_t) hoveredRow].entryIndex];

        if (entry.description.isEmpty())
            return;

        // Tooltip only when the one-line description is actually truncated
        // in the row; fully visible descriptions need no card.
        {
            const auto descFont = klangfont::filmLabelFont(
                klangtheme::film::typography::presetListDescriptionScale, false,
                klangtheme::film::typography::trackingValue);
            const float descW = juce::GlyphArrangement::getStringWidth(
                descFont, oneLine(entry.description));

            if (descW <= (float) (listRect.getWidth() - 16))
                return;
        }

        const auto font = klangfont::filmLabelFont(
            klangtheme::film::typography::minTextScale, false,
            klangtheme::film::typography::trackingValue);
        const int cardW = juce::jmin(300, getWidth() - 16);
        const int textW = juce::jmax(40, cardW - 20);

        juce::AttributedString attributed;
        attributed.setWordWrap(juce::AttributedString::byWord);
        attributed.setJustification(juce::Justification::topLeft);
        attributed.append(entry.description, font,
                          klangtheme::film::whitePrimary().withAlpha(0.9f));

        juce::TextLayout layout;
        layout.createLayout(attributed, (float) textW, 10000.0f);
        const int cardH = juce::roundToInt(layout.getHeight()) + 16;

        int cardX = listRect.getRight() + 10;

        if (cardX + cardW > getWidth() - 8)
            cardX = listRect.getX() - cardW - 10;

        cardX = juce::jlimit(8, juce::jmax(8, getWidth() - 8 - cardW), cardX);

        const int rowY = listRect.getY() + rowTop(hoveredRow) - scrollPx;
        const int cardY = juce::jlimit(
            8, juce::jmax(8, getHeight() - 8 - cardH), rowY);

        g.setColour(klangtheme::film::colour::openList);
        g.fillRect(cardX, cardY, cardW, cardH);

        juce::Graphics::ScopedSaveState state(g);
        g.reduceClipRegion(juce::Rectangle<int>(cardX, cardY, cardW, cardH));
        layout.draw(g, juce::Rectangle<float>((float) (cardX + 10),
                                                  (float) (cardY + 8),
                                                  (float) textW,
                                                  (float) cardH));
    }

    std::vector<Entry> entries;
    std::vector<Row> rows;
    juce::Rectangle<int> listRect;
    int selectedEntry = -1;
    int hoveredRow = -1;
    int scrollPx = 0;
};

class MultiEditSurface;
class MultiEditBar;

class MacroSixEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit MacroSixEditor(MacroSixAudioProcessor&);
    ~MacroSixEditor() override;

    void paint(juce::Graphics&) override;
    void paintOverChildren(juce::Graphics&) override;
    void resized() override;
    bool keyPressed(const juce::KeyPress& key) override;
    void visibilityChanged() override;
    // KLANG is Film-only: snapshots always render the Film theme. The index
    // argument is kept for the existing snapshot CLI call sites.
    void setThemeForSnapshot(int index);
    // True while the runtime Film post-process uses the CPU fallback (GPU
    // unavailable/disabled or forced via gui-state.json filmCpuFallback).
    bool isFilmCpuFallbackActive() const;
    // Development helper: write the raw UI without the Film post-process so
    // bloom algorithms can be compared offline on an identical base image.
    void setFilmPostProcessForSnapshot(bool enabled);
    // Snapshot verification: opens the Input Curves page of the Mod Matrix
    // section with the given source selected.
    void showInputCurvesForSnapshot(int source = 0);
    // Forces the Value Labels mode for offline snapshots (0 hidden, 1 drag).
    void setNumbersModeForSnapshot(int mode) { setNumbersMode(mode, false); }
    // Opens the film OSC model dropdown list (snapshot verification).
    void showModelListForSnapshot();
    // Opens the preset browser list (snapshot verification).
    void showPresetListForSnapshot();
    // Polls the level meter once so offline snapshots show a live level.
    void refreshLevelMeterForSnapshot();
    // Refreshes the live graph displays (filter spectrum, envelope playheads)
    // once for offline snapshots without a running message loop.
    void refreshGraphDisplaysForSnapshot();
    // Applies the globally stored animation toggles to the graph components.
    void applyGraphAnimationSettings();

    juce::String selectedPresetName() const;
    void syncPresetSelection();
    void syncTutorialOverlayFromState();
    void showTutorialOverlay(const juce::String& tutorialId);
    void bringTutorialOverlayToFront();
    void toggleTutorialDocked();
    void setTutorialDocked(bool shouldDock);
    void updateTutorialDockBounds();
    juce::Rectangle<int> overlayAreaBounds() const;
    float contentScale() const;
    // X coordinate (in editor coordinates) of a field's first glyph: the
    // local text start converted through the content transform. Used so
    // film dropdown windows open flush with the field text.
    int filmTextLeftX(juce::Component& component, int localTextX) const;
    // True for pre-trim exact Film window sizes (724/792 high, at exact
    // width or at the 1388:748 aspect width) left over from earlier builds.
    bool isLegacyFilmExactSize() const;
    void rememberLoadedPresetFile(const juce::File& file);
    bool presetFileChangedSinceLoad(const juce::File& file) const;
    void savePresetToFile(const juce::File& file);
    void loadPresetFromFile(const juce::File& file);

    // Machine-readable geometry of the current layout. Used by KLANGRender
    // --dump-layout / --verify-layout and by the spacing acceptance protocol.
    juce::var dumpLayout() const;
    juce::var dumpInteraction() const;

    // Keyboard-focus / accessibility verification hooks (KLANGRender checks).
    juce::Component* getTabFocusTargetForTest() const noexcept
    {
        return tabFocusTarget.getComponent();
    }
    juce::Component* getTabFocusRootForTest() const;
    bool isTabFocusVisibleForTest() const noexcept { return tabFocusVisible; }
    bool simulateTabKeyForTest(bool reverse) { return handleTabKey(reverse); }
    bool simulateFocusedControlKeyForTest(const juce::KeyPress& key)
    {
        return dispatchTabFocusKey(key);
    }
    void clearTabFocusForTest() { clearTabFocusHighlight(); }
    bool openSettingsOverlayForTest();
    bool openMasterFxOverlayForTest();
    bool openMsegEditorForTest(int lfoIndex = 0);
    MsegEditorOverlay* getMsegEditorOverlayForTest() const noexcept
    {
        return msegEditorOverlay.get();
    }
    void showMsegPanelForSnapshot(int lfoIndex = 0);
    void closeOverlaysForTest();

    // Mod-matrix row actions (copy/paste/remove/reorder) verification hooks.
    void copyModSlotForTest(int slot) { copyModSlot(slot); }
    void pasteModSlotForTest(int slot) { pasteModSlot(slot); }
    void removeModRowForTest(int slot) { removeModRow(slot); }
    void moveModRowForTest(int fromSlot, int toSlot)
    {
        moveModRow(fromSlot, toSlot);
    }
    bool hasModSlotClipboardForTest() const noexcept
    {
        return modSlotClipboardValid;
    }
    bool beginModSlotDragForTest(int slot) { return beginModSlotDrag(slot); }
    void updateModSlotDragForTest(juce::Point<int> screenPosition)
    {
        updateModSlotDrag(screenPosition);
    }
    void endModSlotDragForTest() { endModSlotDrag(); }
    int visibleModSlotCountForTest() const noexcept { return modVisibleSlots; }

private:
    static constexpr int kModSlotCount = 12;
    static constexpr int kModPageSize = 6;

    void timerCallback() override;
    void mouseEnter(const juce::MouseEvent&) override;
    void mouseExit(const juce::MouseEvent&) override;
    void setTheme(int index, bool saveToState);
    void updateModelText();
    juce::String modelTextFor(const juce::String& source) const;
    void updateHistoryButtons();
    void applyTheme();
    void applyMonitorSettings(bool saveState);
    void updateSettingsRenderStatus();
#if KLANG_CRT_GPU
    void ensureGpuMonitorEffect();
#endif
    void setNumbersMode(int mode, bool saveToState);
    void applyNumbersMode();
    void setTooltipsEnabled(bool enabled, bool saveToState);
    void applyTooltipSetting();
    void syncMidiSettingsUi();
    void registerExplanationAnchor(juce::Component* anchor,
                                   const juce::String& text,
                                   std::function<int()> maxWidthProvider = {},
                                   const juce::String& tooltipKey = {});
    void registerDynamicExplanationAnchor(
        juce::Component* anchor, std::function<juce::String()> textProvider,
        std::function<int()> maxWidthProvider = {},
        const juce::String& tooltipKey = {},
        std::function<juce::String()> titleProvider = {});
    void registerControlTooltipAnchors();
    void registerTooltipKey(juce::Component& component,
                            const juce::String& key);
    int explanationSectionWidthFor(juce::Component* component);
    juce::File controlTooltipsFile() const;
    void loadControlTooltips();
    void installControlTooltipsTemplate();
    juce::String controlTooltipText(const juce::String& key) const;
    juce::String filterTypeTooltipText(int filterType) const;
    juce::String ladderSubtypeTooltipText(int subtypeIndex) const;
    juce::String filterArtTooltipText(int filterType, int artIndex) const;
    juce::String envModeTooltipText(const juce::String& paramId,
                                    int modeIndex) const;
    juce::String noiseChoiceTooltipText(const juce::String& paramId,
                                        int choiceIndex) const;
    juce::String irModelTooltipText(int modelIndex) const;
    juce::String modMatrixEntryTooltipText(const juce::String& parameterId,
                                            int choiceIndex) const;
    juce::File openSourceCreditsFile() const;
    void loadOpenSourceCredits();
    void installOpenSourceCreditsTemplate(const juce::String& heading,
                                          const juce::StringArray& left,
                                          const juce::StringArray& right);

    juce::File presetDirectory() const;
    juce::File presetFolderFor(const juce::String& folderKey) const;
    juce::String presetFolderKey(const juce::File& folder) const;
    juce::String presetFolderKeyFor(const juce::File& file) const;
    bool isTutorialPresetFolder(const juce::File& folder) const;
    bool isTutorialPresetLocation(const juce::File& file) const;
    std::vector<PresetFolderOption> collectPresetFolderOptions() const;
    void collectPresetFolders(const juce::File& folder,
                              const juce::String& key,
                              const juce::String& label,
                              std::vector<PresetFolderOption>& out) const;
    juce::File selectedPresetFile() const;
    juce::File guiStateFile() const;
    void loadGuiState();
    void saveGuiState();
    void syncMulticoreSettingsUi();
    void refreshPresetList();
    bool selectPresetByName(const juce::String& fileName);
    juce::String presetKey(const juce::File& file) const;
    void collectPresetFiles(const juce::File& folder);
    void showPresetMenu();
    void showFilterMenu();
    void showModelMenu();
    void showChoiceMenu(ModelComboBox& box);
    void showSeqPatternMenu();
    void applySeqPattern(int index);
    void stepSeqPattern(int delta);
    void syncSeqPatternSelection();
    void revealSequencerIfNoteModeActive();
    float seqNoteDisplayDepth() const;
    juce::String formatSeqStepValue(float stepValue,
                                    const juce::String& fallback) const;
    void showModMenu(PresetComboBox& box, const juce::String& parameterId);
    void showIrMenu();
    void closeBrowserPopups();
    void stepFilterType(int delta);
    void selectFilterTypeEdge(bool last);
    bool loadPreset(const juce::File& file);
    void applyPresetLoad(const juce::File& file, const juce::ValueTree& state,
                         int theme);
    void syncAfterHistoryChange();
    void requestHistoryStep(bool redo);
    void writePreset(const juce::File& file);
    void writePreset(const juce::File& file, const juce::String& description,
                     bool detachTutorial = false,
                     const juce::StringArray& tags = {});
    void updatePresetSaveButtonState();
    void showSavePresetDialog(bool saveAs, bool restoringFromState = false);
    void persistSaveDialogState();
    void clearSaveDialogState();
    void restoreSaveDialogFromState();
    juce::String readPresetDescription(const juce::File& file) const;
    juce::StringArray readPresetTags(const juce::File& file) const;
    std::vector<juce::String> allKnownPresetTags() const;
    void showPresetContextMenu(int presetId, juce::Point<int> screenPosition);
    juce::LookAndFeel* presetContextMenuLookAndFeel();
    void showRenamePresetDialog(const juce::File& file);
    void renamePresetFile(const juce::File& file, const juce::File& target);
    void movePresetToFolder(const juce::File& file,
                            const juce::String& folderKey);
    void movePresetFile(const juce::File& file, const juce::File& target);
    void showDeletePresetDialog(const juce::File& file);
    void deletePresetFile(const juce::File& file);
    void showPresetFolderContextMenu(const juce::String& folderKey,
                                     juce::Point<int> screenPosition);
    void showRenamePresetFolderDialog(const juce::File& folder);
    void renamePresetFolder(const juce::File& folder, const juce::File& target);
    void showDeletePresetFolderDialog(const juce::File& folder);
    void deletePresetFolder(const juce::File& folder);
    void revealPresetFolder(const juce::File& folder);
    void revealPresetFile(const juce::File& file);
    void showPresetDialog(const juce::String& title,
                          const juce::String& message,
                          const juce::String& initialName,
                          const juce::String& acceptText,
                          std::function<void(const juce::String&)> onAccept);

    MacroSixAudioProcessor& processor;

    // Must outlive `content`: content holds a pointer to it while enabled.
    polyui::FilmEffect filmEffect;
    // Lightweight CPU fallback grain: a cached ARGB tile composited in
    // paintOverChildren instead of a full-frame ImageEffectFilter pass.
    juce::Image filmCpuGrainOverlay;
    bool filmCpuOverlayEnabled = false;
    void ensureFilmCpuGrainOverlay();
    // Film title-fade intro (150 ms ease-out from the canvas background).
    float filmIntroProgress = 1.0f;
    // Elapsed-time accumulation with per-tick clamping: a slow first
    // CPU/GL frame must not skip the whole fade in one jump.
    double filmIntroElapsedMs = 0.0;
    double filmIntroLastMs = 0.0;
    bool filmIntroActive = false;
    bool filmIntroPlayed = false;
    bool filmGpuSwitched = false; // GL film pass has taken over from CPU
    void startFilmIntro();
    void updateFilmIntro();
    double filmShownAtMs = 0.0; // last show time (exact-size enforcement window)
    void reconcileFilmWindowSize();
    // Dedicated 60 Hz clock for the short Film intro/halo fades. Keeping it
    // separate from the 150 ms editor timer means these fades animate at
    // frame rate without running the whole editor housekeeping at 60 Hz.
    struct FilmAnimationTimer final : public juce::Timer
    {
        std::function<void()> onTick;
        void timerCallback() override
        {
            if (onTick != nullptr)
                onTick();
        }
    };
    FilmAnimationTimer filmAnimationTimer;
    void filmAnimationTick();
    void startFilmAnimationClock();
    void stopFilmAnimationClock();
    // Film OSC header hover arbitration: the family title switch and the
    // model dropdown overlap between the family text end and the model
    // back-arrow. The current hover owner keeps hover (and hit-testing)
    // until the pointer leaves its sticky zone (behind its back-arrow on
    // the left or its forward-arrow on the right), so the two triangle
    // pairs cannot fight/flip in the overlap.
    enum class FilmHoverOwner
    {
        none,
        family,
        model
    };
    FilmHoverOwner filmHoverOwner = FilmHoverOwner::none;
    void updateFilmHoverOwner(const juce::MouseEvent&);
    struct FilmHoverListener final : public juce::MouseListener
    {
        MacroSixEditor& editor;
        explicit FilmHoverListener(MacroSixEditor& e) noexcept : editor(e) {}
        void mouseMove(const juce::MouseEvent& e) override
        {
            editor.updateFilmHoverOwner(e);
        }
        void mouseEnter(const juce::MouseEvent& e) override
        {
            editor.updateFilmHoverOwner(e);
        }
        void mouseExit(const juce::MouseEvent& e) override
        {
            if (e.eventComponent == &editor.content)
                editor.updateFilmHoverOwner(e);
        }
    };
    FilmHoverListener filmHoverListener { *this };
    // Hover-based arrow-key operation for dropdowns, switches, toggles and
    // sliders. The global mouse listener tracks which arrow-operable control
    // sits under the pointer; while one is hovered, `content` takes keyboard
    // focus and routes Up/Down/Left/Right to it. The previously focused
    // control is restored when the pointer leaves all arrow targets.
    bool isHoverArrowAllowedRoot(const juce::Component* component) const;
    bool isHoverArrowBlocked() const;
    bool isHoverArrowFocusRestorable(juce::Component* component) const;
    juce::Component* hoverArrowComponentUnderMouse() const;
    void updateHoverArrowTarget(juce::Component* componentUnderMouse);
    void ensureHoverArrowContentFocus();
    void scheduleHoverArrowRefresh();
    void applyHoverArrowRefresh();
    bool dispatchHoverArrowKey(const juce::KeyPress& key);

    // Keyboard-only focus navigation (Tab / Shift+Tab): highlights the
    // currently focused control with a white outline and routes arrow/Enter
    // keys to it without stealing the host's focus.
    bool handleTabKey(bool reverse);
    bool dispatchTabFocusKey(const juce::KeyPress& key);
    void clearTabFocusHighlight();
    void collectTabTargets(juce::Component& root,
                           std::vector<juce::Component*>& out);
    juce::Component* tabFocusRoot() const;
    struct FocusMouseListener final : public juce::MouseListener
    {
        MacroSixEditor& editor;
        explicit FocusMouseListener(MacroSixEditor& e) noexcept : editor(e) {}
        void mouseDown(const juce::MouseEvent&) override
        {
            editor.clearTabFocusHighlight();
        }
    };
    FocusMouseListener focusMouseListener { *this };
    juce::Component::SafePointer<juce::Component> tabFocusTarget;
    bool tabFocusVisible = false;

    struct HoverArrowMouseListener final : public juce::MouseListener
    {
        MacroSixEditor& editor;
        explicit HoverArrowMouseListener(MacroSixEditor& e) noexcept
            : editor(e) {}
        void mouseMove(const juce::MouseEvent& e) override
        {
            editor.updateHoverArrowTarget(e.eventComponent);
        }
        void mouseEnter(const juce::MouseEvent& e) override
        {
            editor.updateHoverArrowTarget(e.eventComponent);
        }
        void mouseExit(const juce::MouseEvent&) override
        {
            editor.scheduleHoverArrowRefresh();
        }
        void mouseUp(const juce::MouseEvent& e) override
        {
            editor.updateHoverArrowTarget(e.eventComponent);
        }
        void mouseDrag(const juce::MouseEvent& e) override
        {
            editor.updateHoverArrowTarget(e.eventComponent);
        }
    };
    HoverArrowMouseListener hoverArrowMouseListener { *this };
    juce::Component::SafePointer<juce::Component> hoverArrowTarget;
    juce::Component::SafePointer<juce::Component> hoverArrowRememberedFocus;
    bool hoverArrowRefreshPending = false;
    // Dropdown backdrop halo state (prototype postprocess rules): rect in
    // film design coordinates, amount fades 0 <-> 0.54 over 140 ms.
    juce::Rectangle<int> filmHaloRectDesign;
    juce::Rectangle<int> filmHaloRectDesign2;
    float filmHaloAmount = 0.0f;
    float filmHaloTarget = 0.0f;
    double filmHaloLastMs = 0.0;
    void setFilmHaloTarget(juce::Rectangle<int> designRect,
                           juce::Rectangle<int> designRect2, bool open);
    void onFilmHaloChanged(juce::Rectangle<int> windowRect,
                           juce::Rectangle<int> windowRect2, bool open);
    void applyFilmHaloNow();
    void updateFilmHaloFade();
#if KLANG_CRT_GPU
    std::unique_ptr<polyui::MonitorEffectGL> monitorGLEffect;
#endif

    MacroSixContent content;
    FullscreenButton fullscreenButton;
    LogoLabel titleLabel;
    LogoLabel subtitleLabel;
    int currentTheme = polytheme::themeFilm; // KLANG is Film-only
    bool filmThemeApplied = false;
    int numbersMode = 1;
    int animationMode = 2; // 0 Off, 1 On, 2 Icon (hover toggle)
    bool tooltipsEnabled = true;
    bool monitorGpu = true; // internal: false after GL fallback
    bool filmCpuFallbackForced = false; // gui-state.json filmCpuFallback
    bool filmSnapshotMode = false; // snapshots keep the full CPU film reference
    double gpuStartedAt = 0.0;
    bool guiStateDirty = false;
    juce::uint32 lastHostStateGeneration = 0;
    juce::String lastPresetProperty;
    juce::String currentPresetDescription;
    juce::StringArray currentPresetTags;
    std::vector<juce::String> presetDescriptions;
    std::vector<juce::StringArray> presetTags;
    std::map<juce::String, juce::String> controlTooltips;
    std::set<juce::Component*> explanationAnchorComponents;
    juce::String lastLoadedPresetPath;
    juce::int64 lastLoadedPresetMtime = 0;
    juce::int64 lastLoadedPresetSize = -1;
    int presetLoadGeneration = 0;
    bool historyStepPending = false;
    MacroSixChoice* modelChoice = nullptr;
    MacroSixPushButton lfoFreeButton{ "Free" };
    MacroSixPushButton lfoModeButton{ "Mono LFO" };
    MacroSixPushButton lfoSyncButton{ "Synced" };
    MacroSixPushButton lfoOneShotButton{ "1Shot" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>
        lfoFreeAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>
        lfoModeAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>
        lfoSyncAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>
        lfoOneShotAttachment;
    std::unique_ptr<MacroSixKnob> lfoDivisionKnob;
    bool lastLfoSync = false;
    MacroSixPushButton lfo2FreeButton{ "Free" };
    MacroSixPushButton lfo2ModeButton{ "Mono LFO" };
    MacroSixPushButton lfo2SyncButton{ "Synced" };
    MacroSixPushButton lfo2OneShotButton{ "1Shot" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>
        lfo2FreeAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>
        lfo2ModeAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>
        lfo2SyncAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>
        lfo2OneShotAttachment;
    std::unique_ptr<MacroSixKnob> lfo2DivisionKnob;
    bool lastLfo2Sync = false;
    MacroSixPushButton lfo3FreeButton{ "Free" };
    MacroSixPushButton lfo3ModeButton{ "Mono LFO" };
    MacroSixPushButton lfo3SyncButton{ "Synced" };
    MacroSixPushButton lfo3OneShotButton{ "1Shot" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>
        lfo3FreeAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>
        lfo3ModeAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>
        lfo3SyncAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>
        lfo3OneShotAttachment;
    std::unique_ptr<MacroSixKnob> lfo3DivisionKnob;
    bool lastLfo3Sync = false;
    SectionTitleSwitch lfoTitleSwitch;
    int lfoPanelMode = 0;
    void setLfoPanelMode(int mode, bool store);
    void applyLfoFilmPresentation();

    // MACRO OSC: one family-parameterised body. Braids shows TIMBRE + COLOR,
    // Plaits shows HARMONICS + TIMBRE + MORPH; the third slot stays hidden for
    // Braids so the section geometry never moves.
    SectionTitleSwitch macroOscTitleSwitch;
    std::array<juce::Label, 3> macroSlotTitle;
    std::array<juce::Label, 3> macroSlotDescription;
    std::array<juce::String, 3> macroSlotTitleText;
    std::array<int, 3> macroKnobIndex { 1, 2, -1 };
    std::array<std::unique_ptr<MacroSixKnob>, 4> macroKnobs;
    std::unique_ptr<MacroSixKnob> noiseKnob;
    std::unique_ptr<MacroSixKnob> auxOscKnob;
    std::unique_ptr<MacroSixKnob> oscTrimSlider;
    // Film OSC row: rotary TRIM in the tuning row, horizontal NOISE FILTER
    // slider, noise row labels and the tuning divider (see
    // layoutMacroOscBody film branch).
    std::unique_ptr<MacroSixKnob> filmTrimKnob;
    std::unique_ptr<MacroSixKnob> noiseTiltSlider;
    std::unique_ptr<MacroSixChoice> noiseColorChoice;
    std::unique_ptr<MacroSixChoice> noiseFilterModeChoice;
    juce::Label filmNoiseLevelLabel;
    juce::Label filmNoiseFilterLabel;
    polyui::HorizontalSeparator filmDivider;
    // Film OSC model dropdown list opening under the model field.
    std::unique_ptr<FilmModelListOverlay> filmModelList;
    void showFilmModelList();
    // Film SCOPE header: title label + PRE/POST/LFO segment (the scope
    // component itself is only the display well in the film theme).
    juce::Label scopeTitleLabel;
    MacroSixPushButton scopePreButton{ "PRE" };
    MacroSixPushButton scopePostButton{ "POST" };
    MacroSixPushButton scopeLfoButton{ "LFO" };
    void syncScopePathButtons();
    SectionTitleSwitch noiseTitleSwitch;
    juce::Label noiseOscDescription;
    enum class NoiseSliderView
    {
        AuxOsc = 0,
        Noise = 1,
        Trim = 2
    };
    NoiseSliderView noiseSliderView = NoiseSliderView::AuxOsc;
    NoiseSliderView effectiveNoiseSliderViewFor(int model) const;
    void loadNoiseSliderViewFromState();
    void setNoiseSliderView(NoiseSliderView view, bool store);
    std::unique_ptr<MacroSixKnob> noiseTiltKnob;
    juce::Label noiseTiltCaption;
    juce::Label noiseTiltValue;
    juce::Label modelDescriptionLabel;
    juce::Label macroTuningLabel;
    std::unique_ptr<MacroSixKnob> tuningKnob;
    std::unique_ptr<MacroSixKnob> fineTuningKnob;
    std::unique_ptr<MacroSixKnob> bendRangeKnob;
    // Session memory for the oscTrim slider: calibrated per-model defaults plus
    // the user's manual overrides for the running session. Model switches
    // restore the remembered value; external state restores (preset/host)
    // overwrite the memory with the stored trim.
    std::array<float, modelcatalog::count> modelTrimMemory {};
    juce::uint32 lastOscTrimStateGeneration = 0;
    int oscTrimTrackedModel = -1;
    float oscTrimTrackedValue = 0.0f;
    bool applyingModelTrim = false;
    int currentModelIndex() const;
    void initOscTrimTracking();
    void setOscTrimParameter(float trimDb);
    void reconcileOscTrimTracking();
    int macroFamily = -1;
    void layoutMacroOscBody(juce::Rectangle<int> frame);
    void selectFamily(OscFamily family);
    void applyNoiseOscControls();
    MacroSixKnob* macroKnobForSlot(int slot) const;

    FlashTextButton prevModelButton{ "<" };
    FlashTextButton nextModelButton{ ">" };
    FilterSubtypeChoice* filterSubtypeControl = nullptr;
    std::unique_ptr<FilterResponseGraph> filterResponseGraph;
    std::unique_ptr<EnvelopeGraph> filterEnvGraph;
    std::unique_ptr<EnvelopeGraph> auxEnvGraph;
    std::unique_ptr<EnvelopeGraph> ampEnvGraph;
    int lastFilterType = -1;
    PresetComboBox presetBox;
    FlashTextButton prevPresetButton{ "<" };
    FlashTextButton nextPresetButton{ ">" };
    FlashTextButton presetSaveButton{ "Save" };
    FlashTextButton presetSaveAsButton{ "Save As" };
    MacroSixPushButton glideButton{ "Glide" };
    MacroSixPushButton glideAlwaysButton{ "Always" };
    std::unique_ptr<MacroSixKnob> glideTimeKnob;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> glideAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>
        glideAlwaysAttachment;
    // Film VOICES layout: three-way glide switch, horizontal glide-time
    // slider, row captions and hairline dividers replacing the generic rows.
    MacroSixPushButton filmGlideOffButton{ "OFF" };
    MacroSixPushButton filmGlideButton{ "PORTAMENTO" };
    MacroSixPushButton filmGlideAlwaysButton{ "ALWAYS" };
    std::unique_ptr<MacroSixKnob> filmGlideTimeSlider;
    juce::Label filmVoicePhaseLabel;
    juce::Label filmStealModeLabel;
    juce::Label filmGlideLabel;
    juce::Label filmGlideTimeLabel;
    juce::Label filmHoldLabel;
    polyui::FilmHairline filmVoicesDivider1;
    polyui::FilmHairline filmVoicesDivider2;
    bool filmGlideOn = false;
    bool filmGlideAlwaysOn = false;
    std::unique_ptr<juce::ParameterAttachment> filmGlideAttachment;
    std::unique_ptr<juce::ParameterAttachment> filmGlideAlwaysAttachment;
    void syncFilmGlideButtons();
    void setFilmGlideMode(int mode);
    void layoutFilmVoices();
    // Returns true when the value is shown inline behind the title (or no
    // value is active); false when the centred/replacing fallback is shown.
    bool updateFilmSliderLabel(juce::Label& label,
                               const juce::String& title,
                               const juce::String& valueText,
                               bool centredFallback = true);
    MacroSixPushButton latchButton{ "LATCH" };
    MacroSixPushButton killButton{ "KILL" };
    // Master FX chain section in the title bar, left to right as in the
    // mockup: [bar] ER (mix) > Comp > Tape ... . The bar is the master
    // bypass in the mod-slot switch style, the "..." button opens the
    // overlay. Parameter IDs stay irEnabled/irMix/compEnabled/tapeEnabled/
    // masterFxEnabled.
    ModSlotSwitch masterFxSwitch;
    MacroSixPushButton erButton{ "ER" };
    std::unique_ptr<MacroSixKnob> erMixKnob;
    FxChainArrow fxChainArrow1;
    FxChainArrow fxChainArrow2;
    MacroSixPushButton compButton{ "COMP" };
    MacroSixPushButton tapeButton{ "TAPE" };
    MacroSixPushButton fxTitleButton{ "FX:" };
    // Frame around the whole chain plus the grey wash used while it is off.
    MacroSixSectionFrame masterFxFrame;
    MasterFxDimOverlay masterFxDim;
    bool lastMasterFxOn = true;
    void updateMasterFxDim();
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>
        masterFxAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> erAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>
        compAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>
        tapeAttachment;
    SettingsGearButton settingsButton{ juce::String::fromUTF8(
        "\xe2\x80\xa2\xe2\x80\xa2\xe2\x80\xa2") };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> latchAttachment;
    FlashTextButton undoButton{ "<" };
    FlashTextButton redoButton{ ">" };
    juce::Label undoLabel;
    juce::Label redoLabel;
    juce::Label erMixValueLabel;
    std::vector<juce::File> presetFiles;
    // Shared two-column browser used by the preset and filter menus.
    std::unique_ptr<BrowserPopup> presetBrowser;
    std::unique_ptr<BrowserPopup> filterBrowser;
    // Dedicated LookAndFeel for the Film preset context menu: larger menu
    // text matching the open dropdown list.
    std::unique_ptr<juce::LookAndFeel_V4> filmPresetMenuLookAndFeel;
    std::unique_ptr<BrowserPopup> modelBrowser;
    std::unique_ptr<BrowserPopup> choiceBrowser;
    std::unique_ptr<BrowserPopup> seqPatternBrowser;
    std::unique_ptr<BrowserPopup> modBrowser;
    std::unique_ptr<BrowserPopup> irBrowser;
    // Mode-A hover tips for closed combos (content coords, scale 1).
    std::unique_ptr<polyui::HoverExplanationTipController> hoverExplanationTips;
    juce::String choiceParamId;
    juce::String modBrowserParamId;
    juce::Component::SafePointer<PresetComboBox> modBrowserCombo;
    MacroSixChoice* filterTypeChoice = nullptr;
    MacroSixKnob* masterVolume = nullptr;
    std::unique_ptr<GuiSettingsOverlay> settingsOverlay;
    klangupdate::GithubUpdateChecker updateChecker;
    std::unique_ptr<MasterFxOverlay> masterFxOverlay;
    // MSEG LFO shape: read-only preview in the LFO panel + editor overlay.
    std::unique_ptr<MsegPreview> msegPreview;
    std::unique_ptr<MsegEditorOverlay> msegEditorOverlay;
    int msegPreviewLfo = 0;
    void updateMsegPanelVisibility();
    void openMsegEditor(int lfoIndex);
    void closeMsegEditor();
    std::unique_ptr<TutorialOverlay> tutorialOverlay;
    std::unique_ptr<TutorialImageViewer> tutorialImageViewer;
    bool tutorialDocked = false;
    int tutorialPreDockWidth = 0;
    int tutorialPreDockHeight = 0;
    static constexpr int tutorialDockBaseWidth = 390;
    std::unique_ptr<juce::Component> scope;
    std::unique_ptr<juce::Component> levelMeter;

    std::vector<std::unique_ptr<juce::Component>> controls;
    std::array<std::vector<juce::Component*>, 5> columns;
    std::array<juce::Label, 5> sectionLabels;
    // Original label/text-editor fonts swapped while the Film theme is active
    // (per editor instance; restored when switching back).
    std::map<juce::Component*, juce::Font> filmFontBackups;

    // Both mod combos use a custom popup so sections appear as submenus.
    std::array<PresetComboBox, kModSlotCount> modSourceBox;
    std::array<PresetComboBox, kModSlotCount> modDestBox;
    juce::Label modSourceHeader;
    juce::Label modDestHeader;
    juce::Label modAmountHeader;
    HorizontalSeparator modSeparator;
    std::array<MacroSixSlider, kModSlotCount> modAmountSlider;
    std::array<juce::Label, kModSlotCount> modAmountValue;
    std::array<ModSlotSwitch, kModSlotCount> modSlotSwitch;
    std::array<std::unique_ptr<juce::ParameterAttachment>,
               kModSlotCount> modSlotSwitchAttachment;
    // Keeps the source/dest combos in sync with preset/automation changes. A
    // plain combo attachment cannot be used because the item text is the leaf
    // name while the item id stays the choice index + 1.
    std::array<std::unique_ptr<juce::ParameterAttachment>, kModSlotCount> modSourceAttachment;
    std::array<std::unique_ptr<juce::ParameterAttachment>, kModSlotCount> modDestAttachment;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>,
               kModSlotCount> modAmountAttachment;

    // Multi Edit mode: a slot whose DEST is "Multi" shows a neutral EDIT
    // button instead of the Amount slider. Clicking it enters the mode; the
    // DONE button in the bottom Multi Edit bar leaves it.
    std::array<std::unique_ptr<juce::Button>, kModSlotCount> modMultiEditButton;
    std::array<std::unique_ptr<juce::Button>, kModSlotCount> modMultiShowButton;
    std::array<bool, kModSlotCount> multiShowState{};
    std::array<float, kModSlotCount> multiLiveLast{};
    // Live preview on a normal matrix row while its Amount slider is hovered
    // or dragged (white live marks on the destination control, like Multi SHOW).
    int modAmountHoverSlot = -1;
    int modAmountDragSlot = -1;
    int modAmountPreviewSlot = -1;
    void setModAmountHoverSlot(int slot, bool over);
    void setModAmountDragSlot(int slot, bool active);
    void updateModAmountPreview();
    juce::uint32 multiLiveRevision = 0;
    mutable juce::uint32 multiAudioBlocksSeen = 0;
    mutable double multiAudioLastBlockMs = 0.0;
    bool multiLastFxOverlayVisible = false;
    std::unique_ptr<MultiEditSurface> multiEditSurface;
    std::unique_ptr<MultiEditBar> multiEditBar;
    int multiEditSlot = -1;
    juce::uint32 multiEditRevision = 0;
    bool slotIsMultiDestination(int slot) const;
    void startMultiEdit(int slot);
    void stopMultiEdit();
    void refreshMultiEditUI();
    void updateMultiEditBounds();
    // Enclosing section frame (editor-local coordinates) for a control; used
    // by Multi Edit to let horizontal slider markers overshoot the track up
    // to the typical section gap before the panel edge.
    juce::Rectangle<int> sectionBoundsForControl(
        const juce::Component* control) const;
    void bringMultiEditToFront();
    void tickMultiLive();
    float multiLiveValueForDisplay(int slot) const;
    void updateMultiRowButtons();
    std::unique_ptr<juce::Timer> multiLiveTimer;
    juce::String multiSourceName(int slot) const;

    // The matrix starts with one row and grows on demand. Once a page is full,
    // the title switch exposes the next page of slots.
    SectionPageSwitch modPageSwitch;
    // Film: the section title is the page dropdown: "MOD MATRIX" (becomes
    // "MOD MATRIX 1" / "MOD MATRIX 2" once a second page exists) followed by
    // "INPUT CURVES".
    SectionTitleSwitch modMatrixTitleSwitch;
    DashedAddButton modAddButton;
    int modVisibleSlots = 1;
    std::array<bool, kModSlotCount> modMultiRowState{};
    int modPage = 0;
    int modPageCount = 1;
    bool modShowInputCurves = false;
    int modCurveSource = 0;
    void syncModMatrixSlots();
    void updateModSlotVisuals(int index);

    // Mod-matrix row clipboard / context actions: Copy/Paste/Remove on the
    // left slot switch, plus long-press drag to reorder rows.
    struct ModSlotSnapshot
    {
        int sourceIndex = 0;
        int destIndex = 0;
        float amountNorm = 0.5f;
        bool enabled = true;
        MacroSixAudioProcessor::MultiSlot multi{};
    };
    ModSlotSnapshot modSlotClipboard;
    bool modSlotClipboardValid = false;
    int modSlotDragIndex = -1;
    ModSlotSnapshot readModSlot(int slot) const;
    ModSlotSnapshot defaultModSlot() const;
    void writeModSlot(int slot, const ModSlotSnapshot& snapshot);
    void refreshModSlotControls(int slot);
    void copyModSlot(int slot);
    void pasteModSlot(int slot);
    void removeModRow(int slot);
    void moveModRow(int fromSlot, int toSlot);
    void remapModRowStateForMove(int fromSlot, int toSlot);
    void showModSlotContextMenu(int slot, juce::Point<int> screenPosition);
    bool beginModSlotDrag(int slot);
    void updateModSlotDrag(juce::Point<int> screenPosition);
    void endModSlotDrag();

    friend class MultiEditSurface;
    friend class MultiEditBar;

    // Input Curves page (Mod Matrix section): source value dropdown, curve
    // graph with live MIDI marker, LIN/EXP/LOG/S segment and readout.
    ModelComboBox inputCurveSourceBox;
    std::unique_ptr<InputCurveGraph> inputCurveGraph;
    InputCurveReadout inputCurveReadout;
    MacroSixPushButton curveLinButton { "LINEAR" };
    MacroSixPushButton curveCurveButton { "CURVE" };
    MacroSixPushButton curveSButton { "S-CURVE" };
    std::array<std::unique_ptr<juce::ParameterAttachment>,
               inputcurve::sourceCount * 3>
        inputCurveAttachments;
    std::unique_ptr<BrowserPopup> inputCurveSourceBrowser;
    void syncInputCurveControls();
    void setInputCurveShape(int shape);
    void showInputCurveSourceMenu();
    void layoutInputCurveControls(juce::Rectangle<int> contentFrame);

    juce::Label tuningLabel;
    juce::Label harmonicsTitle;
    juce::Label timbreTitle;
    juce::Label morphTitle;
    juce::Label masterTitle;





    // Voices section built from ui/voices.json (defaults when missing).
    std::unique_ptr<UiSectionBuilder> voicesSection;
    std::unique_ptr<UiSectionBuilder> filterSection;
    std::unique_ptr<UiSectionBuilder> filterEnvSection;
    std::unique_ptr<UiSectionBuilder> auxEnvSection;
    std::unique_ptr<UiSectionBuilder> ampEnvSection;
    std::unique_ptr<UiSectionBuilder> ampSection;
    // AMP SAT switch above the Volume knob (toggles the saturation ring and
    // the master-FX amp saturation stage).
    MacroSixPushButton ampSatButton { "SAT" };
    MacroSixKnob* ampVolumeKnob = nullptr;
    std::unique_ptr<juce::ParameterAttachment> ampSatAttachment;
    std::unique_ptr<UiSectionBuilder> lfoSection;
    std::unique_ptr<UiSectionBuilder> lfo2Section;
    std::unique_ptr<UiSectionBuilder> lfo3Section;
    std::unique_ptr<UiSectionBuilder> macroOscSection;
    std::unique_ptr<UiSectionBuilder> modMatrixSection;
    std::unique_ptr<UiSectionBuilder> scopeSection;
    std::unique_ptr<UiSectionBuilder> filterModsSection;
    std::unique_ptr<PresetNameDialog> presetDialog;

    // Sequencer panel behind the AMP ENV section.
    SectionTitleSwitch ampEnvTitleSwitch;
    SectionTitleSwitch filterEnvTitleSwitch;
    int envPanelMode = 0;
    void setEnvPanelMode(int mode, bool store);
    std::array<std::unique_ptr<MacroSixKnob>, 5> seqFaders;
    std::unique_ptr<SeqStepLight> seqLight;
    std::unique_ptr<SeqFaderStrip> seqStrip;
    std::unique_ptr<MacroSixKnob> seqRangeKnob;
    std::unique_ptr<MacroSixKnob> seqRateKnob;
    std::unique_ptr<MacroSixKnob> seqDivisionKnob;
    MacroSixPushButton seqSyncButton{ "Sync" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>
        seqSyncAttachment;
    MacroSixPushButton seqNotesButton{ "NOTES" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>
        seqNotesAttachment;
    ModelComboBox seqPatternCombo;
    int seqNoteSourceChoice = -1;
    int seqNoteDestNotesChoice = -1;
    int seqNoteDestPitchChoice = -1;
    int seqPanelMode = 0;
    void setSeqPanelMode(int mode, bool store);
    void layoutGlideRow(juce::Rectangle<int> frame);
    void layoutModMatrixSection(juce::Rectangle<int> frame, const UiNodeSpec& node);
    void updateFilmHeroRoles();
    juce::File voicesSectionFile() const;
    juce::File uiSectionFile(const juce::String& fileName) const;
    void installFactoryPresets();
    void installFactoryTutorials();

    int lastModel = -1;
    juce::String lastUnisonCaption;
    // Save / Save As dialog persistence: 0 none, 1 Save, 2 Save As.
    int activeSaveDialogMode = 0;
    juce::String activeSaveDialogTargetKey;
    juce::String lastSaveDialogSignature;
};
