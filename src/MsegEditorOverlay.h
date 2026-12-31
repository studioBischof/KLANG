#pragma once

// MSEG LFO shape UI: the read-only preview well inside the LFO panel and the
// editor overlay ("MSEG EDITOR"). Layout (Film sheet 920 x 496):
//   title top-left + four LFO knobs + PRESET [<] name [>] SAVE top-right,
//   864 x 312 curve canvas (y = 92), bottom toolbar (TOOL cells, Y range
//   -1..+1 | 0..+1, SNAP grid, RESET, CLOSE), hint line below.
// Gestures follow Bitwig's Curves editor: click a line to add a point,
// double-click empty space to add, double-click a point to delete, drag in
// empty space for a marquee, Alt-drag a segment to bend it, right-click for
// copy/duplicate/paste/repeat/delete, 1..7 switch tools. Keyboard: hovering a
// control routes arrows/Enter/Space to it; Tab / Shift+Tab moves a visible
// focus ring through all overlay controls and traps focus in the overlay.

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <memory>
#include <vector>

#include "Mseg.h"
#include "PluginProcessor.h"
#include "UiTheme.h"
#include "ui/PolyWidgets.h"

namespace polyui
{

using MsegCurve = klang::mseg::Curve;
using MsegPoint = klang::mseg::Point;

// ---- panel preview ---------------------------------------------------------
class MsegPreview : public juce::Component
{
public:
    explicit MsegPreview(MacroSixAudioProcessor& p) : processor(p)
    {
        setTitle("MSEG preview");
        setDescription("Multi-segment LFO shape. Click to open the MSEG editor.");
        setMouseCursor(juce::MouseCursor::PointingHandCursor);
        setWantsKeyboardFocus(false);
    }

    void setLfoIndex(int index)
    {
        lfoIndex = juce::jlimit(0, 2, index);
        seenRevision = processor.getMsegRevision();
        cached = processor.getMsegCurve(lfoIndex);
        repaint();
    }

    std::function<void(int)> onOpen;

    // Static panel display: only redraw when the stored curve revision changes
    // (no playhead/animation here; the animated preview lives in the MSEG
    // editor overlay).
    void refresh()
    {
        const auto rev = processor.getMsegRevision();

        if (rev != seenRevision || cached.count < 2)
        {
            seenRevision = rev;
            cached = processor.getMsegCurve(lfoIndex);
            repaint();
        }
    }

    void paint(juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat();

        if (r.getWidth() < 8.0f || r.getHeight() < 8.0f)
            return;

        const auto ink = klangtheme::film::colour::textPrimary;
        const auto white = juce::Colours::white;

        g.setColour(klangtheme::film::colour::sideWell);
        g.fillRect(r);

        if (hover)
        {
            g.setColour(white.withAlpha(0.08f));
            g.fillRect(r);
        }

        const MsegCurve curve = (processor.getMsegRevision() != seenRevision || cached.count < 2)
                                    ? processor.getMsegCurve(lfoIndex)
                                    : cached;
        cached = curve;
        seenRevision = processor.getMsegRevision();

        const auto plot = r.reduced(4.0f, 2.0f);
        const bool uni = curve.unipolar;
        const float zeroY = uni ? plot.getBottom() : plot.getCentreY();
        auto yFor = [&](float v)
        {
            return uni ? plot.getBottom() - v * plot.getHeight()
                       : zeroY - v * (plot.getHeight() * 0.5f);
        };

        // Zero line: only needed when the curve can go negative (bipolar);
        // unipolar runs 0..+1 and sits on the plot bottom without a baseline.
        if (! uni)
        {
            g.setColour(white.withAlpha(0.26f));
            g.fillRect(plot.getX(), zeroY - 0.5f, plot.getWidth(), 1.0f);
        }

        // curve (filled with the same white-to-transparent gradient as the
        // filter and envelope displays)
        juce::Path path;
        juce::Path fillPath;

        for (int i = 0; i <= 160; ++i)
        {
            const float ph = (float) i / 160.0f;
            const float v = klang::mseg::evaluate(curve, ph);
            const float x = plot.getX() + ph * plot.getWidth();
            const float y = yFor(v);

            if (i == 0)
            {
                path.startNewSubPath(x, y);
                fillPath.startNewSubPath(x, zeroY);
                fillPath.lineTo(x, y);
            }
            else
            {
                path.lineTo(x, y);
                fillPath.lineTo(x, y);
            }
        }

        fillPath.lineTo(plot.getRight(), zeroY);
        fillPath.closeSubPath();

        juce::ColourGradient previewFill(
            klangtheme::film::colour::curveFillTop.withMultipliedAlpha(0.7f),
            plot.getX(), plot.getY(),
            klangtheme::film::colour::curveFillBottom,
            plot.getX(), plot.getBottom(), false);
        g.setGradientFill(previewFill);
        g.fillPath(fillPath);

        g.setColour(ink.withAlpha(0.20f));
        g.strokePath(path, juce::PathStrokeType(3.0f, juce::PathStrokeType::curved));

        g.setColour(ink);
        g.strokePath(path, juce::PathStrokeType(1.6f, juce::PathStrokeType::curved));

        // point markers
        g.setColour(ink);

        for (int i = 0; i < curve.count; ++i)
        {
            const auto& p = curve.points[(size_t) i];
            const float x = plot.getX() + p.x * plot.getWidth();
            const float y = yFor(p.y);
            g.fillRect(x - 1.1f, y - 1.1f, 2.2f, 2.2f);
        }

        // EDIT affordance (only visible on hover): centred over the curve with
        // a darkened backing chip so it reads as "click the graph to edit".
        if (hover)
        {
            const auto font = klangfont::filmLabelFont(14.0f, true, 0.06f);
            const float tw = juce::GlyphArrangement::getStringWidth(font, "EDIT");
            const float chipW = tw + 14.0f;
            const float chipH = 20.0f;
            const juce::Rectangle<float> chip(
                r.getCentreX() - chipW * 0.5f,
                r.getCentreY() - chipH * 0.5f,
                chipW, chipH);
            g.setColour(klangtheme::film::colour::bg.withAlpha(0.72f));
            g.fillRect(chip);
            g.setColour(white.withAlpha(0.95f));
            g.setFont(font);
            g.drawText("EDIT", chip, juce::Justification::centred, false);
        }
    }

    void mouseEnter(const juce::MouseEvent&) override
    {
        hover = true;
        repaint();
    }

    void mouseExit(const juce::MouseEvent&) override
    {
        hover = false;
        repaint();
    }

    void mouseUp(const juce::MouseEvent& e) override
    {
        if (e.mouseWasClicked() && onOpen != nullptr)
            onOpen(lfoIndex);
    }

private:
    MacroSixAudioProcessor& processor;
    int lfoIndex = 0;
    juce::uint32 seenRevision = 0;
    MsegCurve cached;
    bool hover = false;
};

// ---- editor overlay --------------------------------------------------------
class MsegEditorOverlay : public juce::Component, private juce::Timer
{
public:
    explicit MsegEditorOverlay(MacroSixAudioProcessor& p) : processor(p)
    {
        setWantsKeyboardFocus(true);
        setTitle("MSEG editor");
        setDescription("Editor for the multi-segment LFO shape");
        setOpaque(false);

        // Host for the four LFO knobs in the editor header (logical sheet
        // coordinates, scaled with the sheet like the Master FX panel).
        knobHost.setInterceptsMouseClicks(false, true);
        addAndMakeVisible(knobHost);
        // Clicks on the knob children also clear the overlay focus ring.
        knobHost.addMouseListener(this, true);
    }

    ~MsegEditorOverlay() override { stopTimer(); }

    std::function<void()> onClose;
    std::function<juce::LookAndFeel*()> menuLookAndFeel;

    int getLfoIndex() const noexcept { return lfoIndex; }
    bool isEditorOpen() const noexcept { return lfoIndex >= 0; }

    void open(int index)
    {
        lfoIndex = juce::jlimit(0, 2, index);
        selection.clear();
        undoStack.clear();
        redoStack.clear();
        presetListOpen = false;
        presetHoverRow = -1;
        tabFocusIndex = -1;
        promptKind = PromptKind::none;
        activeTool = 0;
        dragMode = DragMode::none;
        updateSheetTransform();
        layoutHeaderButtons();
        rebuildLfoKnobs(lfoIndex);
        placeKnobHost();
        reloadPresets();
        refreshFromProcessor();
        updatePromptEditorVisibility();
        setVisible(true);
        toFront(true);
        grabKeyboardFocus();
        startTimerHz(60);
        repaint();
    }

    void closeEditor()
    {
        if (isEditorOpen())
            finishEditor(true);
    }

    // Keyboard/Tab-focus verification hooks (KLANGRender --audit-interaction).
    int getTabFocusIndexForTest() const noexcept { return tabFocusIndex; }
    int getTabbableCountForTest() const noexcept { return kTargetCount; }
    bool dispatchKeyForTest(const juce::KeyPress& key) { return keyPressed(key); }

    // Called from the editor timer when the processor state changed (preset
    // load / host restore / undo of a preset step).
    void tick()
    {
        if (! isVisible() || lfoIndex < 0)
            return;

        if (processor.getMsegRevision() != seenRevision && dragMode == DragMode::none)
            refreshFromProcessor();

        repaint();
    }

    void refreshFromProcessor()
    {
        if (lfoIndex < 0)
            return;

        curve = processor.getMsegCurve(lfoIndex);
        presetName = processor.getMsegPresetName(lfoIndex);
        seenRevision = processor.getMsegRevision();
        savedCurve = baseCurveForPreset(presetName);
        clampSelection();
        repaint();
    }

    void paint(juce::Graphics& g) override
    {
        updateSheetTransform();
        g.fillAll(klangtheme::film::colour::bg.withAlpha(0.70f));

        g.saveState();
        g.addTransform(juce::AffineTransform::translation(sheetX, sheetY)
                           .scaled(sheetScale));
        paintSheet(g);
        g.restoreState();
    }

    void resized() override
    {
        updateSheetTransform();
        layoutHeaderButtons();
        placeKnobHost();
        layoutPromptEditor();
    }

    void layoutHeaderButtons()
    {
        const float titleRight =
            28.0f + textWidth(titleFont(), "MSEG EDITOR");
        const float buttonW = 58.0f;
        const float buttonH = 26.0f;
        const float gap = 6.0f;
        // The rotary circle sits 25 px below the 64 px row top (14 px caption
        // below the 50 px knob area); centre UNDO/REDO on the same height.
        const float knobCentreY = (float) kKnobRow.getY() + 25.0f;
        undoRect = { titleRight + 22.0f, knobCentreY - buttonH * 0.5f,
                     buttonW, buttonH };
        redoRect = { undoRect.getRight() + gap,
                     knobCentreY - buttonH * 0.5f, buttonW, buttonH };
    }

private:
    enum class DragMode { none, maybeInsert, point, bend, marquee, pencil, shape };
    enum class PromptKind { none, saveAs, saveAsOverwrite, rename, deleteConfirm };

    struct ClipPoint
    {
        float dx = 0.0f;
        float y = 0.0f;
        float curve = 0.0f;
    };

    MacroSixAudioProcessor& processor;
    int lfoIndex = -1;
    MsegCurve curve;
    MsegCurve savedCurve;
    juce::String presetName = klang::mseg::kInitName;
    juce::uint32 seenRevision = 0;

    // sheet transform (overlay local px -> 920 x 516 design px)
    float sheetScale = 1.0f;
    float sheetX = 0.0f;
    float sheetY = 0.0f;

    // LFO knobs in the header (RATE / DELAY / IN / OUT for the open LFO).
    juce::Component knobHost;
    std::array<std::unique_ptr<MacroSixKnob>, 4> lfoKnobs;

    // editor state
    std::vector<int> selection;
    std::vector<MsegCurve> undoStack;
    std::vector<MsegCurve> redoStack;
    std::vector<ClipPoint> clipboard;
    float clipWidth = 0.0f;
    bool clipboardValid = false;
    int activeTool = 0; // 0 pointer, 1 pencil, 2..6 shape helpers
    bool snapOn = true;
    int snapGrid = 16; // divisions across the cycle (4/8/16/32)

    // hover
    int hoverPoint = -1;
    int hoverHandle = -1;
    int hoverSegment = -1; // segment under the cursor (for the red grip)
    bool hoverCurve = false;
    bool hoverReset = false;
    bool hoverClose = false;
    int hoverTool = -1;
    bool hoverSnap = false;
    int hoverPresetArrow = 0;
    bool hoverPresetField = false;
    int hoverYMode = -1; // 0 bipolar cell, 1 unipolar cell

    // Keyboard/Tab focus model: logical indices into the drawn controls so
    // the overlay keeps a single visible focus ring and routes arrows/Enter
    // to the focused (or hovered) control without real child components.
    static constexpr int kTargetKnobFirst = 0;   // 0..3 RATE/DELAY/IN/OUT
    static constexpr int kTargetPresetLeft = 4;
    static constexpr int kTargetPresetValue = 5;
    static constexpr int kTargetPresetRight = 6;
    static constexpr int kTargetSave = 7;
    static constexpr int kTargetUndo = 8;
    static constexpr int kTargetRedo = 9;
    static constexpr int kTargetToolFirst = 10;  // 10..16 seven tools
    static constexpr int kTargetYBi = 17;
    static constexpr int kTargetYUni = 18;
    static constexpr int kTargetSnap = 19;
    static constexpr int kTargetReset = 20;
    static constexpr int kTargetClose = 21;
    static constexpr int kTargetCount = 22;
    int tabFocusIndex = -1;
    juce::Rectangle<float> yModeBiRect;
    juce::Rectangle<float> yModeUniRect;

    // drag
    DragMode dragMode = DragMode::none;
    bool dragMoved = false;
    bool dragUndoPushed = false;
    juce::Point<float> dragStartPixel;
    juce::Point<float> dragCurrentPixel;
    MsegCurve dragStartCurve;
    int dragPointIndex = -1;
    int dragSegment = -1;
    // Segments bent by an Alt-drag (multi-selection bends the same side of
    // every selected point: outgoing = right side, incoming = left side).
    std::vector<int> dragBendSegments;
    float dragStartCurveValue = 0.0f;
    bool dragShift = false;
    bool dragAlt = false;
    std::vector<MsegPoint> pencilPoints;
    float pencilStartX = 0.0f;
    float pencilEndX = 0.0f;
    int shapeCellStart = 0;
    int shapeCellEnd = 0;
    float shapeAmplitude = 1.0f;
    // Bipolar shape tools: drawing in the negative Y half mirrors the whole
    // pattern vertically (+/-1); unipolar always stays positive.
    float shapePolarity = 1.0f;
    std::array<float, 16> shapeCellAmps{};
    juce::Rectangle<float> marqueeRect;

    // preset list
    std::vector<klang::mseg::PresetEntry> presets;
    bool presetListOpen = false;
    int presetHoverRow = -1;
    double clickInsertedAtMs = -1.0;
    float clickInsertedX = -1.0f;

    // prompt dialog
    PromptKind promptKind = PromptKind::none;
    juce::String promptText;
    juce::String promptError;
    juce::String promptContextName;
    std::unique_ptr<juce::TextEditor> promptEditor;
    juce::Rectangle<float> promptSheetRect;
    juce::Rectangle<int> promptConfirmLocal;
    juce::Rectangle<int> promptCancelLocal;

    // computed hit rects (sheet design px)
    juce::Rectangle<float> undoRect;
    juce::Rectangle<float> redoRect;
    bool hoverUndo = false;
    bool hoverRedo = false;
    juce::Rectangle<float> saveRect { 826.0f, 14.0f, 66.0f, 26.0f };
    bool hoverSave = false;
    juce::Rectangle<float> presetValueRect;
    juce::Rectangle<float> presetLeftArrowRect;
    juce::Rectangle<float> presetRightArrowRect;
    juce::Rectangle<float> closeRect { 782.0f, 424.0f, 110.0f, 26.0f };
    juce::Rectangle<float> resetRect { 686.0f, 424.0f, 84.0f, 26.0f };
    juce::Rectangle<float> snapValueRect;
    float snapLabelRight = 0.0f;
    float toolGroupX = 0.0f;
    float toolGroupW = 0.0f;
    static constexpr float kToolCellW = 28.0f;
    static constexpr float kToolbarY = 424.0f;
    static constexpr float kToolbarH = 26.0f;
    static constexpr int kToolCount = 7;
    static constexpr float kSheetW = 920.0f;
    static constexpr float kSheetH = 496.0f;

    inline static const juce::Rectangle<float> kCanvas { 28.0f, 92.0f, 864.0f, 312.0f };
    // Vertical range spans the full inner well height so -1..+1 reaches the
    // top and bottom frame; only the horizontal ends keep room for markers.
    inline static const juce::Rectangle<float> kPlot { 34.0f, 93.0f, 852.0f, 310.0f };
    inline static const juce::Rectangle<int> kKnobRow { 328, 10, 264, 64 };

    // ---- helpers ----------------------------------------------------------
    juce::Font titleFont() const
    {
        return klangfont::filmLabelFont(16.0f, true, 0.08f);
    }
    juce::Font labelFont() const
    {
        return klangfont::filmLabelMediumFont(14.0f, 0.02f);
    }
    juce::Font regularFont() const
    {
        return klangfont::filmLabelFont(14.0f, false, 0.02f);
    }
    juce::Font semiFont() const
    {
        return klangfont::filmLabelFont(14.0f, true, 0.02f);
    }
    juce::Font numeralFont() const
    {
        return klangfont::filmNumeralFont(15.5f);
    }

    static float textWidth(const juce::Font& f, const juce::String& t)
    {
        return juce::GlyphArrangement::getStringWidth(f, t);
    }

    static void paintText(juce::Graphics& g, const juce::String& txt,
                          juce::Rectangle<float> area, const juce::Font& font,
                          juce::Colour colour,
                          juce::Justification just = juce::Justification::centredLeft,
                          float tracking = 0.0f)
    {
        juce::ignoreUnused(tracking);
        g.setColour(colour);
        g.setFont(font);
        g.drawText(txt, area, just, false);
    }

    void updateSheetTransform()
    {
        const float w = (float) juce::jmax(1, getWidth());
        const float h = (float) juce::jmax(1, getHeight());
        sheetScale = juce::jmin(w / 1388.0f, h / 748.0f);

        if (sheetScale <= 0.0f)
            sheetScale = 1.0f;

        sheetX = (w - kSheetW * sheetScale) * 0.5f;
        sheetY = (h - kSheetH * sheetScale) * 0.5f;
    }

    void layoutLfoKnobs()
    {
        juce::Component* comps[4] = { lfoKnobs[0].get(), lfoKnobs[1].get(),
                                      lfoKnobs[2].get(), lfoKnobs[3].get() };
        filmPlaceKnobs(kKnobRow, comps, 4);
    }

    void rebuildLfoKnobs(int lfoIdx)
    {
        for (auto& k : lfoKnobs)
            k.reset();

        const char* captions[4] = { "RATE", "DELAY", "IN", "OUT" };
        const char* bases[4] = { "Rate", "Delay", "Fade", "FadeOut" };
        const juce::String num =
            lfoIdx <= 0 ? juce::String() : juce::String(lfoIdx + 1);

        for (int i = 0; i < 4; ++i)
        {
            const juce::String paramId = "lfo" + num + bases[i];
            auto knob = std::make_unique<MacroSixKnob>(
                processor.apvts, paramId, captions[i],
                MacroSixKnobStyle::Rotary);
            knob->setTextBoxWidth(42);
            knob->setFilmStandardRotaryDiameter(42.0f);
            knob->setTitleText(captions[i]);
            knob->setControlWantsKeyboardFocus(false);
            knobHost.addAndMakeVisible(*knob);
            lfoKnobs[(size_t) i] = std::move(knob);
        }

        layoutLfoKnobs();
    }

    void placeKnobHost()
    {
        knobHost.setBounds(juce::roundToInt(sheetX), juce::roundToInt(sheetY),
                           (int) kSheetW, (int) kSheetH);
        knobHost.setTransform(juce::AffineTransform::scale(sheetScale));
    }

    juce::Point<float> toSheet(juce::Point<float> local) const
    {
        return { (local.x - sheetX) / juce::jmax(0.0001f, sheetScale),
                 (local.y - sheetY) / juce::jmax(0.0001f, sheetScale) };
    }

    juce::Rectangle<int> toLocalRect(juce::Rectangle<float> sheetR) const
    {
        return { juce::roundToInt(sheetX + sheetR.getX() * sheetScale),
                 juce::roundToInt(sheetY + sheetR.getY() * sheetScale),
                 juce::roundToInt(sheetR.getWidth() * sheetScale),
                 juce::roundToInt(sheetR.getHeight() * sheetScale) };
    }

    juce::Rectangle<float> focusTargetRect(int target) const
    {
        if (target >= kTargetKnobFirst && target < kTargetKnobFirst + 4)
        {
            auto& knob = lfoKnobs[(size_t) target];
            return knob != nullptr ? knob->getBounds().toFloat()
                                   : juce::Rectangle<float>{};
        }

        if (target == kTargetPresetLeft)
            return presetLeftArrowRect;
        if (target == kTargetPresetValue)
            return presetValueRect;
        if (target == kTargetPresetRight)
            return presetRightArrowRect;
        if (target == kTargetSave)
            return saveRect;
        if (target == kTargetUndo)
            return undoRect;
        if (target == kTargetRedo)
            return redoRect;

        if (target >= kTargetToolFirst && target < kTargetToolFirst + kToolCount)
            return { toolGroupX + kToolCellW * (float) (target - kTargetToolFirst),
                     kToolbarY, kToolCellW, kToolbarH };

        switch (target)
        {
        case kTargetYBi: return yModeBiRect;
        case kTargetYUni: return yModeUniRect;
        case kTargetSnap: return snapValueRect;
        case kTargetReset: return resetRect;
        case kTargetClose: return closeRect;
        default: return {};
        }
    }

    int focusTargetAtSheet(juce::Point<float> pos) const
    {
        for (int target = 0; target < kTargetCount; ++target)
        {
            const auto r = focusTargetRect(target);

            if (! r.isEmpty() && r.contains(pos))
                return target;
        }

        return -1;
    }

    int hoverFocusTargetUnderMouse() const
    {
        if (! isVisible() || lfoIndex < 0 || promptKind != PromptKind::none
            || presetListOpen)
            return -1;

        const auto local = getMouseXYRelative().toFloat();

        if (! getLocalBounds().toFloat().contains(local))
            return -1;

        return focusTargetAtSheet(toSheet(local));
    }

    void cycleTabFocus(bool reverse)
    {
        const int step = reverse ? kTargetCount - 1 : 1;
        int next = tabFocusIndex < 0 ? (reverse ? kTargetCount - 1 : 0)
                                     : (tabFocusIndex + step) % kTargetCount;

        for (int attempt = 0; attempt < kTargetCount; ++attempt)
        {
            if (! focusTargetRect(next).isEmpty())
                break;

            next = (next + step) % kTargetCount;
        }

        tabFocusIndex = next;
        repaint();
    }

    void clearTabFocus()
    {
        if (tabFocusIndex < 0)
            return;

        tabFocusIndex = -1;
        repaint();
    }

    void openPresetList()
    {
        reloadPresets();
        presetHoverRow = -1;

        for (int i = 0; i < (int) presets.size(); ++i)
        {
            if (presets[(size_t) i].name.equalsIgnoreCase(presetName))
            {
                presetHoverRow = i;
                break;
            }
        }

        if (presetHoverRow < 0 && ! presets.empty())
            presetHoverRow = 0;

        presetListOpen = ! presets.empty();
        repaint();
    }

    void stepSnap(int delta)
    {
        static constexpr int values[] = { 0, 4, 8, 16, 32 }; // 0 = OFF
        constexpr int count = (int) (sizeof(values) / sizeof(values[0]));
        int index = 0;

        if (snapOn)
            for (int i = 1; i < count; ++i)
                if (values[i] == snapGrid)
                    index = i;

        index = ((index + delta) % count + count) % count;

        if (values[index] == 0)
        {
            snapOn = false;
        }
        else
        {
            snapOn = true;
            snapGrid = values[index];
        }

        repaint();
    }

    void selectTool(int index, bool moveFocus)
    {
        activeTool = juce::jlimit(0, kToolCount - 1, index);

        if (moveFocus && tabFocusIndex >= kTargetToolFirst
            && tabFocusIndex < kTargetToolFirst + kToolCount)
            tabFocusIndex = kTargetToolFirst + activeTool;

        repaint();
    }

    void showSnapMenuAtTarget()
    {
        const auto r = snapValueRect;
        const juce::Point<int> local(
            juce::roundToInt(sheetX + r.getCentreX() * sheetScale),
            juce::roundToInt(sheetY + r.getBottom() * sheetScale));
        showSnapMenu(localPointToGlobal(local));
    }

    bool handleTargetArrow(int target, const juce::KeyPress& key)
    {
        if (target < 0 || target >= kTargetCount)
            return false;

        if (target >= kTargetKnobFirst && target < kTargetKnobFirst + 4)
        {
            const int direction = polyui::sliderArrowDirection(key);
            auto& knob = lfoKnobs[(size_t) target];

            if (direction == 0 || knob == nullptr)
                return false;

            if (knob->arrowStepByKey(direction))
            {
                repaint();
                return true;
            }

            return false;
        }

        int delta = 0;
        const bool arrow = polyui::arrowKeyDelta(key, delta);

        if (target >= kTargetToolFirst
            && target < kTargetToolFirst + kToolCount)
        {
            if (! arrow)
                return false;

            const int base = target - kTargetToolFirst;
            const int next = (base + delta + kToolCount) % kToolCount;
            selectTool(next, tabFocusIndex == target);
            return true;
        }

        switch (target)
        {
        case kTargetPresetLeft:
        case kTargetPresetValue:
        case kTargetPresetRight:
            if (arrow)
            {
                stepPreset(delta);
                return true;
            }
            return false;
        case kTargetYBi:
        case kTargetYUni:
            if (arrow)
            {
                setUnipolar(delta > 0);
                return true;
            }
            return false;
        case kTargetSnap:
            if (arrow)
            {
                stepSnap(delta);
                return true;
            }
            return false;
        default:
            return false;
        }
    }

    bool activateTarget(int target, const juce::KeyPress& key)
    {
        const int code = key.getKeyCode();

        if (code != juce::KeyPress::returnKey && code != juce::KeyPress::spaceKey)
            return false;

        if (target < 0 || target >= kTargetCount)
            return false;

        if (target >= kTargetKnobFirst && target < kTargetKnobFirst + 4)
            return false;

        if (target >= kTargetToolFirst
            && target < kTargetToolFirst + kToolCount)
        {
            selectTool(target - kTargetToolFirst, true);
            return true;
        }

        switch (target)
        {
        case kTargetPresetLeft: stepPreset(-1); return true;
        case kTargetPresetValue: openPresetList(); return true;
        case kTargetPresetRight: stepPreset(1); return true;
        case kTargetSave: saveCurrentPreset(); return true;
        case kTargetUndo: undo(); return true;
        case kTargetRedo: redo(); return true;
        case kTargetYBi: setUnipolar(false); return true;
        case kTargetYUni: setUnipolar(true); return true;
        case kTargetSnap: showSnapMenuAtTarget(); return true;
        case kTargetReset: resetToSavedPreset(); return true;
        case kTargetClose: closeEditor(); return true;
        default: return false;
        }
    }

    float yMin() const { return curve.unipolar ? 0.0f : -1.0f; }
    float yMax() const { return 1.0f; }

    juce::Point<float> valueToPixel(float phase, float value) const
    {
        const float x = kPlot.getX() + phase * kPlot.getWidth();
        const float y = curve.unipolar
                            ? kPlot.getBottom() - value * kPlot.getHeight()
                            : kPlot.getCentreY() - value * kPlot.getHeight() * 0.5f;
        return { x, y };
    }

    float pixelToPhase(float x) const
    {
        return juce::jlimit(0.0f, 1.0f, (x - kPlot.getX()) / kPlot.getWidth());
    }

    float pixelToValue(float y) const
    {
        if (curve.unipolar)
            return juce::jlimit(0.0f, 1.0f,
                                (kPlot.getBottom() - y) / kPlot.getHeight());

        return juce::jlimit(-1.0f, 1.0f,
                            (kPlot.getCentreY() - y) / (kPlot.getHeight() * 0.5f));
    }

    float snapStep() const
    {
        return snapOn ? 1.0f / (float) juce::jmax(1, snapGrid) : 0.0f;
    }

    float snapPhase(float phase) const
    {
        phase = juce::jlimit(0.0f, 1.0f, phase);
        const float step = snapStep();

        if (step <= 0.0f)
            return phase;

        return juce::jlimit(0.0f, 1.0f, std::round(phase / step) * step);
    }

    float quantizeValue(float value, bool shiftHeld) const
    {
        value = juce::jlimit(yMin(), yMax(), value);

        if (snapOn && ! shiftHeld)
        {
            // value grid: 1/8 steps (0 included)
            value = std::round(value * 8.0f) / 8.0f;
            value = juce::jlimit(yMin(), yMax(), value);
        }

        return value;
    }

    float snapDisplayValue() const
    {
        return snapPhase(processor.getLfoDisplayPhase(juce::jmax(0, lfoIndex)));
    }

    bool isDirty() const
    {
        return ! klang::mseg::curvesEqual(curve, savedCurve);
    }

    MsegCurve baseCurveForPreset(const juce::String& name) const
    {
        if (name.equalsIgnoreCase(klang::mseg::kInitName))
            return klang::mseg::defaultCurve();

        for (const auto& entry : presets)
        {
            if (! entry.builtin && entry.name.equalsIgnoreCase(name))
            {
                MsegCurve c;

                if (klang::mseg::loadPresetFile(entry.file, c))
                    return c;
            }
        }

        return klang::mseg::defaultCurve();
    }

    void reloadPresets()
    {
        presets = klang::mseg::scanPresets();
    }

    bool isSelected(int index) const
    {
        return std::find(selection.begin(), selection.end(), index)
               != selection.end();
    }

    void clampSelection()
    {
        selection.erase(std::remove_if(selection.begin(), selection.end(),
                                       [this](int i)
                                       { return i < 0 || i >= curve.count; }),
                        selection.end());
        std::sort(selection.begin(), selection.end());
        selection.erase(std::unique(selection.begin(), selection.end()),
                        selection.end());
    }

    void selectOnly(int index)
    {
        selection.clear();

        if (index >= 0 && index < curve.count)
            selection.push_back(index);
    }

    void toggleSelection(int index)
    {
        if (index < 0 || index >= curve.count)
            return;

        auto it = std::find(selection.begin(), selection.end(), index);

        if (it != selection.end())
            selection.erase(it);
        else
            selection.push_back(index);

        std::sort(selection.begin(), selection.end());
    }

    void pushUndo()
    {
        undoStack.push_back(curve);

        if (undoStack.size() > 64)
            undoStack.erase(undoStack.begin());

        redoStack.clear();
    }

    void undo()
    {
        if (undoStack.empty())
            return;

        redoStack.push_back(curve);
        curve = undoStack.back();
        undoStack.pop_back();
        clampSelection();
        applyLive();
    }

    void redo()
    {
        if (redoStack.empty())
            return;

        undoStack.push_back(curve);
        curve = redoStack.back();
        redoStack.pop_back();
        clampSelection();
        applyLive();
    }

    void applyLive(bool commitState = true)
    {
        klang::mseg::sanitize(curve);
        clampSelection();

        if (lfoIndex >= 0)
        {
            if (commitState)
                processor.setMsegPreset(lfoIndex, curve, presetName);
            else
                processor.setMsegCurveLive(lfoIndex, curve);

            seenRevision = processor.getMsegRevision();
        }

        repaint();
    }

    void finishEditor(bool notify)
    {
        stopTimer();

        // Commit any live (in-drag) edits into the persisted state.
        if (lfoIndex >= 0)
        {
            klang::mseg::sanitize(curve);
            processor.setMsegPreset(lfoIndex, curve, presetName);
        }

        promptKind = PromptKind::none;
        updatePromptEditorVisibility();
        presetListOpen = false;
        lfoIndex = -1;
        setVisible(false);

        if (notify && onClose != nullptr)
            onClose();
    }

    // ---- geometry / hit tests --------------------------------------------
    juce::Point<float> pointPixel(int index) const
    {
        const auto& p = curve.points[(size_t) index];
        return valueToPixel(p.x, p.y);
    }

    int hitPoint(juce::Point<float> pos) const
    {
        int best = -1;
        float bestD = 8.0f * 8.0f;

        for (int i = 0; i < curve.count; ++i)
        {
            const auto pp = pointPixel(i);
            const float d = pp.getDistanceSquaredFrom(pos);

            if (d <= bestD)
            {
                bestD = d;
                best = i;
            }
        }

        return best;
    }

    // Cursor hit resolution: points win over handles when they are closer, so
    // the grab always lands on the square under the pointer and never on a
    // segment handle that merely sits next to it.
    void pickPointerHit(juce::Point<float> pos, int& outPoint,
                        int& outHandle) const
    {
        outPoint = -1;
        outHandle = -1;

        const int pt = hitPoint(pos);
        const int hd = hitHandle(pos);

        if (pt < 0 && hd < 0)
            return;

        float dp = 1.0e9f;

        if (pt >= 0)
            dp = pointPixel(pt).getDistanceFrom(pos);

        float dh = 1.0e9f;

        if (hd >= 0)
        {
            float hx = 0.0f, hy = 0.0f;
            handlePixel(hx, hy, hd);
            dh = juce::Point<float>(hx, hy).getDistanceFrom(pos);
        }

        if (pt >= 0 && (hd < 0 || dp <= dh))
            outPoint = pt;
        else
            outHandle = hd;
    }

    int handlePixel(float& outX, float& outY, int segment) const
    {
        const auto& a = curve.points[(size_t) segment];
        const auto& b = curve.points[(size_t) (segment + 1)];
        const float midX = (a.x + b.x) * 0.5f;
        const float midY = klang::mseg::evaluate(curve, midX);
        const auto pp = valueToPixel(midX, midY);
        outX = pp.x;
        outY = pp.y;
        return segment;
    }

    int hitHandle(juce::Point<float> pos) const
    {
        int best = -1;
        float bestD = 8.0f * 8.0f;

        for (int s = 0; s + 1 < curve.count; ++s)
        {
            // Very narrow segments hide their handle; bend them with Alt+drag
            // so no stray circle crowds the neighbouring squares.
            const float spanPx = (curve.points[(size_t) (s + 1)].x
                                  - curve.points[(size_t) s].x)
                                 * kPlot.getWidth();

            if (spanPx < 10.0f)
                continue;

            float hx = 0.0f, hy = 0.0f;
            handlePixel(hx, hy, s);
            const float dx = pos.x - hx;
            const float dy = pos.y - hy;
            const float d = dx * dx + dy * dy;

            if (d <= bestD)
            {
                bestD = d;
                best = s;
            }
        }

        return best;
    }

    bool nearCurve(juce::Point<float> pos) const
    {
        if (! kPlot.contains(pos))
            return false;

        const float phase = pixelToPhase(pos.x);
        const float y = kPlot.getCentreY()
                        - klang::mseg::evaluate(curve, phase)
                              * kPlot.getHeight() * 0.5f;
        return std::abs(pos.y - y) <= 10.0f;
    }

    // Bending a segment side next to a selected point with multiple points
    // selected bends the same side (left/incoming or right/outgoing) of every
    // selected point together. Without a matching selection it bends only the
    // grabbed segment.
    std::vector<int> bendTargetsFor(int seg, float phaseX) const
    {
        std::vector<int> segs;

        if (selection.size() > 1 && seg >= 0 && seg + 1 < curve.count)
        {
            const bool leftSel = isSelected(seg);
            const bool rightSel = isSelected(seg + 1);
            int side = 0; // 1 = right/outgoing side, -1 = left/incoming side

            if (leftSel && ! rightSel)
                side = 1;
            else if (rightSel && ! leftSel)
                side = -1;
            else if (leftSel && rightSel)
            {
                const float mid = 0.5f
                                  * (curve.points[(size_t) seg].x
                                     + curve.points[(size_t) (seg + 1)].x);
                side = phaseX < mid ? 1 : -1;
            }

            if (side == 1)
            {
                for (int i : selection)
                    if (i >= 0 && i < curve.count - 1)
                        segs.push_back(i);
            }
            else if (side == -1)
            {
                for (int i : selection)
                    if (i > 0 && i < curve.count)
                        segs.push_back(i - 1);
            }
        }

        if (segs.empty() && seg >= 0 && seg + 1 < curve.count)
            segs.push_back(seg);

        return segs;
    }

    int segmentAtPhase(float phase) const
    {
        for (int i = 0; i + 1 < curve.count; ++i)
            if (phase <= curve.points[(size_t) (i + 1)].x)
                return i;

        return juce::jmax(0, curve.count - 2);
    }

    int toolCellAt(juce::Point<float> pos) const
    {
        if (pos.y < kToolbarY || pos.y > kToolbarY + kToolbarH)
            return -1;

        if (pos.x < toolGroupX || pos.x > toolGroupX + toolGroupW)
            return -1;

        return juce::jlimit(0, kToolCount - 1,
                            (int) ((pos.x - toolGroupX) / kToolCellW));
    }

    int presetListRowAt(juce::Point<float> pos) const
    {
        constexpr float listW = 236.0f;
        const float x0 = 892.0f - listW;
        const float y0 = 48.0f;

        if (pos.x < x0 || pos.x > x0 + listW)
            return -1;

        if (pos.y >= y0 && pos.y < y0 + (float) presets.size() * 28.0f)
            return (int) ((pos.y - y0) / 28.0f);

        return -1;
    }

    juce::Rectangle<float> presetRowRect(int row) const
    {
        const float x0 = 892.0f - 236.0f;
        return { x0, 48.0f + (float) row * 28.0f, 236.0f, 28.0f };
    }

    juce::Rectangle<float> presetListRect() const
    {
        const float h = (float) presets.size() * 28.0f;
        return { 892.0f - 236.0f, 48.0f, 236.0f, h };
    }

    // ---- drawing ----------------------------------------------------------
    void drawFramedButton(juce::Graphics& g, juce::Rectangle<float> r,
                          const juce::String& label, bool hovered,
                          bool activeFill = false, bool enabled = true)
    {
        const auto white = juce::Colours::white;

        if (! enabled)
        {
            g.setColour(white.withAlpha(0.18f));
            g.drawRect(r.reduced(0.5f), 1.0f);
            paintText(g, label, r, labelFont(), white.withAlpha(0.32f),
                      juce::Justification::centred);
            return;
        }

        if (activeFill)
        {
            g.setColour(white.withAlpha(0.20f));
            g.fillRect(r);
        }
        else if (hovered)
        {
            g.setColour(white.withAlpha(0.08f));
            g.fillRect(r);
        }

        g.setColour(white.withAlpha(0.42f));
        g.drawRect(r.reduced(0.5f), 1.0f);

        paintText(g, label, r, activeFill ? semiFont() : labelFont(),
                  activeFill || hovered ? klangtheme::film::colour::textPrimary
                                        : white.withAlpha(0.82f),
                  juce::Justification::centred);
    }

    void drawToolIcon(juce::Graphics& g, int tool, juce::Rectangle<float> cell,
                      juce::Colour col)
    {
        const float cx = cell.getCentreX();
        const float cy = cell.getCentreY();

        auto P = [cx, cy](float x, float y)
        { return juce::Point<float>(cx + x, cy + y); };

        auto stroke = [&](std::initializer_list<juce::Point<float>> pts,
                          float width = 1.5f)
        {
            juce::Path p;

            for (size_t i = 0; i < pts.size(); ++i)
            {
                const auto pt = *(pts.begin() + (long) i);

                if (i == 0)
                    p.startNewSubPath(pt.x, pt.y);
                else
                    p.lineTo(pt.x, pt.y);
            }

            g.setColour(col);
            g.strokePath(p, juce::PathStrokeType(width, juce::PathStrokeType::mitered,
                                                 juce::PathStrokeType::butt));
        };

        switch (tool)
        {
        case 0:
        {
            juce::Path p;
            const juce::Point<float> pts[] = {
                P(-4.5f, -6.5f), P(-4.5f, 4.2f), P(-1.8f, 1.8f), P(0.5f, 6.5f),
                P(2.5f, 5.6f), P(0.2f, 1.0f), P(3.6f, 0.8f)
            };
            p.startNewSubPath(pts[0]);

            for (size_t i = 1; i < 7; ++i)
                p.lineTo(pts[i]);

            p.closeSubPath();
            g.setColour(col);
            g.fillPath(p);
            break;
        }
        case 1:
        {
            // tilted pencil: solid tip, outlined body, eraser line
            auto pen = [cx, cy](float s, float v)
            {
                constexpr float k = 0.70710678f;
                return juce::Point<float>(cx + (s + v) * k, cy + (-s + v) * k);
            };
            const float hw = 2.0f;

            juce::Path body;
            const auto b0 = pen(-4.0f, -hw);
            const auto b1 = pen(4.6f, -hw);
            const auto b2 = pen(4.6f, hw);
            const auto b3 = pen(-4.0f, hw);
            body.startNewSubPath(b0);
            body.lineTo(b1);
            body.lineTo(b2);
            body.lineTo(b3);
            body.closeSubPath();
            g.setColour(col);
            g.strokePath(body, juce::PathStrokeType(1.4f, juce::PathStrokeType::mitered));

            juce::Path tip;
            const auto t0 = pen(-7.8f, 0.0f);
            const auto t1 = pen(-4.0f, -hw);
            const auto t2 = pen(-4.0f, hw);
            tip.startNewSubPath(t0);
            tip.lineTo(t1);
            tip.lineTo(t2);
            tip.closeSubPath();
            g.fillPath(tip);

            const auto e0 = pen(2.8f, -hw);
            const auto e1 = pen(2.8f, hw);
            g.drawLine(e0.x, e0.y, e1.x, e1.y, 1.3f);
            break;
        }
        case 2:
            stroke({ P(-6, 4), P(-2, 4), P(-2, -4), P(2, -4), P(2, 4), P(6, 4) });
            break;
        case 3:
            stroke({ P(-6, 4), P(-4.5f, 4), P(-4.5f, -4), P(-1.5f, -4),
                     P(-1.5f, 4), P(1.5f, 4), P(1.5f, -4), P(4.5f, -4),
                     P(4.5f, 4), P(6, 4) },
                   1.4f);
            break;
        case 4:
            stroke({ P(-5.5f, 4), P(5, -4), P(5, 4) });
            break;
        case 5:
            stroke({ P(-5, -4), P(4.5f, 4), P(4.5f, -4) });
            break;
        default:
            stroke({ P(-6, 4), P(0, -4), P(6, 4) });
            break;
        }
    }

    void paintPresetField(juce::Graphics& g)
    {
        const auto ink = klangtheme::film::colour::textPrimary;
        const auto white = juce::Colours::white;
        const auto shownName = presetName + (isDirty() ? "*" : "");
        const auto f = titleFont();
        const float valueW = textWidth(f, shownName);
        const float labelW = textWidth(labelFont(), "PRESET");
        // Layout: PRESET  [<]  <name>  [>]  SAVE. The left arrow sits right
        // between the caption and the dropdown value, so the caption shifts
        // leftwards to keep room for the 18 px arrow cell; the right arrow
        // sits between the value and SAVE.
        const float arrowCell = 18.0f;
        const float arrowGap = 6.0f;
        const float rightArrowX = saveRect.getX() - 12.0f - arrowCell;
        const float valueRight = rightArrowX - arrowGap;
        const float valueLeft = valueRight - valueW;
        const float leftArrowX = valueLeft - arrowGap - arrowCell;
        const float labelRight = leftArrowX - 8.0f;
        const float labelLeft = labelRight - labelW;

        presetValueRect = { valueLeft - 4.0f, 12.0f, valueW + 8.0f, 28.0f };
        presetLeftArrowRect = { leftArrowX, 13.0f, arrowCell, 28.0f };
        presetRightArrowRect = { rightArrowX, 13.0f, arrowCell, 28.0f };

        if (hoverPresetField)
        {
            // Highlight only the dropdown value, never the PRESET caption.
            g.setColour(white.withAlpha(0.08f));
            g.fillRect(valueLeft - 8.0f, 12.0f, valueW + 16.0f, 26.0f);
        }

        paintText(g, shownName, { valueLeft, 16.0f, valueW + 2.0f, 22.0f }, f,
                  ink, juce::Justification::centredLeft);

        g.setColour(white.withAlpha(0.48f));
        g.fillRect(valueLeft, 35.0f, valueW, 2.0f);

        paintText(g, "PRESET",
                  { labelLeft, 16.0f, labelW + 2.0f, 22.0f },
                  labelFont(), white.withAlpha(0.60f),
                  juce::Justification::centredLeft);

        // hover/focus arrows: [<] between PRESET and the value, [>] right of it
        const bool focusPreset =
            tabFocusIndex >= kTargetPresetLeft
            && tabFocusIndex <= kTargetPresetRight;

        if (hoverPresetField || hoverPresetArrow != 0 || focusPreset)
        {
            auto drawArrow = [&](float x, float y, bool left)
            {
                juce::Path t;
                const float len = 7.0f;
                const float half = 4.2f;

                if (left)
                {
                    // apex on the left, base on the right
                    t.startNewSubPath(x - len * 0.5f, y);
                    t.lineTo(x + len * 0.5f, y - half);
                    t.lineTo(x + len * 0.5f, y + half);
                }
                else
                {
                    // apex on the right, base on the left
                    t.startNewSubPath(x + len * 0.5f, y);
                    t.lineTo(x - len * 0.5f, y - half);
                    t.lineTo(x - len * 0.5f, y + half);
                }

                t.closeSubPath();
                g.setColour(white.withAlpha(0.9f));
                g.fillPath(t);
            };

            // Both step arrows flank the whole preset field while it is
            // hovered (or one of the arrow cells is hovered).
            for (int dir : { -1, 1 })
            {
                const auto& cell = dir < 0 ? presetLeftArrowRect
                                           : presetRightArrowRect;

                if (hoverPresetArrow == dir)
                {
                    g.setColour(white.withAlpha(0.10f));
                    g.fillRect(cell.reduced(1.0f, 3.0f));
                }

                drawArrow(cell.getCentreX(), cell.getCentreY(), dir < 0);
            }
        }
    }

    void paintCanvas(juce::Graphics& g)
    {
        const auto well = klangtheme::film::colour::sideWell;
        const auto ink = klangtheme::film::colour::textPrimary;
        const auto white = juce::Colours::white;
        const bool uni = curve.unipolar;
        const float zeroY = uni ? kPlot.getBottom() : kPlot.getCentreY();

        g.setColour(well);
        g.fillRect(kCanvas);
        g.setColour(white.withAlpha(0.30f));
        g.drawRect(kCanvas.reduced(0.5f), 1.0f);

        // grid: follows the active snap division count (default 16)
        {
            const int divs = snapOn ? juce::jlimit(4, 32, snapGrid) : 16;

            for (int i = 1; i < divs; ++i)
            {
                const float x = kPlot.getX() + kPlot.getWidth() * (float) i / (float) divs;
                g.setColour(white.withAlpha(i % 4 == 0 ? 0.14f : 0.065f));
                g.fillRect(x - 0.5f, kCanvas.getY() + 1.0f, 1.0f,
                           kCanvas.getHeight() - 2.0f);
            }
        }

        // horizontal value grid: 1/8 steps across the full Y range when snap
        // is on (bipolar -0.875..+0.875, unipolar 0.125..0.875)
        if (snapOn)
        {
            for (int i = (uni ? 1 : -7); i <= 7; ++i)
            {
                if (i == 0)
                    continue;

                const float value = (float) i * 0.125f;
                const float y = uni ? kPlot.getBottom() - value * kPlot.getHeight()
                                    : kPlot.getCentreY()
                                          - value * kPlot.getHeight() * 0.5f;
                g.setColour(white.withAlpha(0.045f));
                g.fillRect(kPlot.getX(), y - 0.5f, kPlot.getWidth(), 1.0f);
            }
        }

        if (uni)
        {
            for (float v : { 0.25f, 0.5f, 0.75f })
            {
                const float y = kPlot.getBottom() - v * kPlot.getHeight();
                g.setColour(white.withAlpha(0.07f));
                g.fillRect(kPlot.getX(), y - 0.5f, kPlot.getWidth(), 1.0f);
            }
        }
        else
        {
            for (float v : { -0.5f, 0.5f })
            {
                const float y = kPlot.getCentreY() - v * kPlot.getHeight() * 0.5f;
                g.setColour(white.withAlpha(0.07f));
                g.fillRect(kPlot.getX(), y - 0.5f, kPlot.getWidth(), 1.0f);
            }
        }

        g.setColour(white.withAlpha(0.30f));
        g.fillRect(kPlot.getX(), zeroY - 0.5f, kPlot.getWidth(), 1.0f);

        // curve polyline
        constexpr int samples = 320;
        juce::Path curvePath;
        juce::Path fillPath;

        for (int i = 0; i <= samples; ++i)
        {
            const float ph = (float) i / (float) samples;
            const float val = klang::mseg::evaluate(curve, ph);
            const auto pp = valueToPixel(ph, val);

            if (i == 0)
            {
                curvePath.startNewSubPath(pp.x, pp.y);
                fillPath.startNewSubPath(pp.x, zeroY);
                fillPath.lineTo(pp.x, pp.y);
            }
            else
            {
                curvePath.lineTo(pp.x, pp.y);
                fillPath.lineTo(pp.x, pp.y);
            }
        }

        fillPath.lineTo(kPlot.getRight(), zeroY);
        fillPath.closeSubPath();

        // white-to-transparent vertical gradient like the filter response and
        // envelope displays (18 % white at the plot top fading out downward)
        juce::ColourGradient fillGrad(
            klangtheme::film::colour::curveFillTop.withMultipliedAlpha(0.7f),
            kPlot.getX(), kPlot.getY(),
            klangtheme::film::colour::curveFillBottom,
            kPlot.getX(), kPlot.getBottom(), false);
        g.setGradientFill(fillGrad);
        g.fillPath(fillPath);

        // glow + crisp curve
        g.setColour(ink.withAlpha(0.16f));
        g.strokePath(curvePath, juce::PathStrokeType(5.0f, juce::PathStrokeType::curved));
        g.setColour(ink);
        g.strokePath(curvePath, juce::PathStrokeType(2.0f, juce::PathStrokeType::curved));

        // segment grips: red ring on both sides of a selected single point,
        // on the hovered line, on the hovered/active handle; not permanently
        // on every segment (no stray circles beside dense point markers)
        for (int s = 0; s + 1 < curve.count; ++s)
        {
            const bool hovered = (s == hoverHandle);
            const bool lineHover = (s == hoverSegment);
            const bool dragged =
                dragMode == DragMode::bend
                && (dragSegment == s
                    || std::find(dragBendSegments.begin(), dragBendSegments.end(), s)
                           != dragBendSegments.end());
            const bool selectedSide =
                (selection.size() == 1
                 && (selection[0] == s || selection[0] == s + 1));

            if (! hovered && ! lineHover && ! dragged && ! selectedSide)
                continue;

            float hx = 0.0f, hy = 0.0f;
            handlePixel(hx, hy, s);
            const bool hot = hovered || dragged || selectedSide;
            const float r = hot ? 4.2f : 3.8f;

            // dark halo + crimson ring so the segment grip stands out clearly
            // against the white curve and the square point markers
            g.setColour(klangtheme::film::colour::bg.withAlpha(0.55f));
            g.drawEllipse(hx - r, hy - r, r * 2.0f, r * 2.0f, 3.4f);
            g.setColour(hot ? klangtheme::film::colour::logoRed.brighter(0.18f)
                            : klangtheme::film::colour::logoRed);
            g.drawEllipse(hx - r, hy - r, r * 2.0f, r * 2.0f,
                          hot ? 2.0f : 1.7f);
        }

        // points
        for (int i = 0; i < curve.count; ++i)
        {
            const auto pp = pointPixel(i);
            const bool sel = isSelected(i);
            const float half = 3.5f;

            if (sel)
            {
                g.setColour(ink);
                g.drawRect(juce::Rectangle<float>(pp.x - 6.5f, pp.y - 6.5f, 13.0f, 13.0f), 1.3f);
                g.setColour(well);
                g.fillRect(pp.x - half - 1.0f, pp.y - half - 1.0f, 9.0f, 9.0f);
                g.setColour(white);
            }
            else
            {
                g.setColour(klangtheme::film::colour::bg.withAlpha(0.55f));
                g.fillRect(pp.x - half - 1.0f, pp.y - half - 1.0f, 9.0f, 9.0f);
                g.setColour(ink);
            }

            g.fillRect(pp.x - half, pp.y - half, 7.0f, 7.0f);
        }

        // hover ghost for insert (pointer tool, not dragging); also offered
        // right under the red segment grip, where a double-click inserts a
        // point and a second double-click removes it again
        if (dragMode == DragMode::none && activeTool == 0 && hoverCurve
            && hoverPoint < 0)
        {
            const auto mouse = getMouseXYRelative();
            const auto sheet = toSheet({ (float) mouse.x, (float) mouse.y });
            const float ph = snapPhase(pixelToPhase(sheet.x));
            const auto gp = valueToPixel(ph, klang::mseg::evaluate(curve, ph));
            g.setColour(ink.withAlpha(0.70f));
            g.drawRect(juce::Rectangle<float>(gp.x - 3.5f, gp.y - 3.5f, 7.0f, 7.0f), 1.3f);
        }

        // playhead: only the vertical bar scrolling left to right (no dot on
        // the curve)
        const float phase = processor.getLfoDisplayPhase(juce::jmax(0, lfoIndex));
        const float phX = valueToPixel(phase, 0.0f).x;
        g.setColour(white.withAlpha(0.50f));
        g.fillRect(phX - 0.5f, kCanvas.getY() + 1.0f, 1.0f, kCanvas.getHeight() - 2.0f);

        // marquee
        if (dragMode == DragMode::marquee && dragMoved)
        {
            g.setColour(white.withAlpha(0.06f));
            g.fillRect(marqueeRect);
            g.setColour(ink.withAlpha(0.47f));
            g.drawRect(marqueeRect, 1.0f);
        }
    }

    void paintReadout(juce::Graphics& g)
    {
        const auto ink = klangtheme::film::colour::textPrimary;
        const auto white = juce::Colours::white;
        const float centreY = kToolbarY + kToolbarH * 0.5f;

        struct Run
        {
            juce::String text;
            juce::Font font;
            juce::Colour colour;
            bool value;
        };

        std::vector<std::vector<Run>> groups;
        auto cap = [&](const juce::String& t)
        { return Run { t, labelFont(), white.withAlpha(0.90f), false }; };
        auto val = [&](const juce::String& t)
        { return Run { t, numeralFont(), ink, true }; };

        auto fmtSigned = [](float v)
        {
            if (std::abs(v) < 0.0005f)
                return juce::String("0.000");

            return (v > 0.0f ? juce::String("+") : juce::String("-"))
                   + juce::String(std::abs(v), 3, false);
        };

        if (selection.empty())
        {
            groups.push_back({ cap(juce::String(curve.count) + " POINTS") });
        }
        else if (selection.size() == 1)
        {
            const int idx = selection[0];
            const auto& p = curve.points[(size_t) idx];
            groups.push_back({ cap("P" + juce::String(idx + 1)) });
            groups.push_back({ cap("X"), val(juce::String(p.x, 3, false)) });
            groups.push_back({ cap("Y"), val(fmtSigned(p.y)) });
            groups.push_back({ cap("C"), val(fmtSigned(p.curve)) });
        }
        else
        {
            const auto& a = curve.points[(size_t) selection.front()];
            const auto& b = curve.points[(size_t) selection.back()];
            groups.push_back({ cap(juce::String((int) selection.size()) + " POINTS") });
            groups.push_back({ cap("X"),
                               val(juce::String(a.x, 3, false) + "-"
                                   + juce::String(b.x, 3, false)) });
        }

        const float gapPair = 5.0f;
        const float gapGroup = 16.0f;
        float total = 0.0f;

        for (const auto& grp : groups)
        {
            for (size_t k = 0; k < grp.size(); ++k)
            {
                total += textWidth(grp[k].font, grp[k].text);

                if (k > 0)
                    total += gapPair;
            }
        }

        total += gapGroup * (float) (groups.size() - 1);
        const float freeLeft = toolGroupX + toolGroupW;
        const float freeRight = snapLabelRight - textWidth(labelFont(), "SNAP") - 8.0f;
        float x = (freeLeft + freeRight) * 0.5f - total * 0.5f;

        for (size_t gi = 0; gi < groups.size(); ++gi)
        {
            if (gi > 0)
                x += gapGroup;

            for (size_t k = 0; k < groups[gi].size(); ++k)
            {
                if (k > 0)
                    x += gapPair;

                const auto& run = groups[gi][k];
                const float w = textWidth(run.font, run.text);
                g.setColour(run.colour);
                g.setFont(run.font);
                g.drawText(run.text,
                           juce::Rectangle<float>(x, centreY - 10.0f, w + 2.0f, 20.0f),
                           juce::Justification::centredLeft, false);
                x += w;
            }
        }
    }

    void paintToolbar(juce::Graphics& g)
    {
        const auto ink = klangtheme::film::colour::textPrimary;
        const auto white = juce::Colours::white;
        const float cy = kToolbarY + kToolbarH * 0.5f;

        // TOOL label + cells
        const auto lf = labelFont();
        const float labelW = textWidth(lf, "TOOL");
        paintText(g, "TOOL", { 28.0f, kToolbarY, labelW + 2.0f, kToolbarH }, lf,
                  white.withAlpha(0.60f));
        toolGroupX = 28.0f + labelW + 12.0f;
        toolGroupW = kToolCellW * (float) kToolCount;

        const auto group = juce::Rectangle<float>(toolGroupX, kToolbarY, toolGroupW,
                                                  kToolbarH);
        g.setColour(white.withAlpha(0.42f));
        g.drawRect(group.reduced(0.5f), 1.0f);

        for (int i = 0; i < kToolCount; ++i)
        {
            const auto cell = juce::Rectangle<float>(
                toolGroupX + kToolCellW * (float) i, kToolbarY, kToolCellW, kToolbarH);
            const bool active = i == activeTool;

            if (active)
            {
                g.setColour(white.withAlpha(0.20f));
                g.fillRect(cell.reduced(1.0f));
            }
            else if (i == hoverTool)
            {
                g.setColour(white.withAlpha(0.08f));
                g.fillRect(cell.reduced(1.0f));
            }

            if (i > 0)
            {
                g.setColour(white.withAlpha(0.42f));
                g.fillRect(cell.getX() - 0.5f, kToolbarY + 0.5f, 1.0f, kToolbarH - 1.0f);
            }

            drawToolIcon(g, i, cell, active ? ink : white.withAlpha(0.82f));
        }

        // right side: CLOSE, RESET, SNAP
        drawFramedButton(g, closeRect, "CLOSE", hoverClose);
        drawFramedButton(g, resetRect, "RESET", hoverReset);

        const auto nf = numeralFont();
        const juce::String snapText =
            snapOn ? juce::String(snapGrid) : juce::String("OFF");
        const float valW = textWidth(nf, snapText);
        const float valRight = resetRect.getX() - 22.0f;
        const float valLeft = valRight - valW;
        snapValueRect = { valLeft - 4.0f, kToolbarY, valW + 8.0f, kToolbarH };

        if (hoverSnap)
        {
            g.setColour(white.withAlpha(0.08f));
            g.fillRect(valLeft - 10.0f, kToolbarY, valW + 20.0f, kToolbarH);
        }

        paintText(g, snapText, { valLeft, cy - 10.0f, valW + 2.0f, 20.0f }, nf, ink);

        g.setColour(white.withAlpha(0.48f));
        g.fillRect(valLeft, cy + 8.0f, valW, 2.0f);

        const float snapLblW = textWidth(lf, "SNAP");
        snapLabelRight = valLeft - 8.0f;
        paintText(g, "SNAP", { snapLabelRight - snapLblW, kToolbarY, snapLblW + 2.0f, kToolbarH },
                  lf, white.withAlpha(0.60f));

        paintAxisToggle(g);
    }

    // Toolbar centre: Y-range toggle (+/- bipolar vs positive-only). Replaces
    // the old point-coordinate readout.
    void paintAxisToggle(juce::Graphics& g)
    {
        const auto ink = klangtheme::film::colour::textPrimary;
        const auto white = juce::Colours::white;
        const auto lf = labelFont();
        const float freeLeft = toolGroupX + toolGroupW;
        const float freeRight = snapLabelRight - textWidth(lf, "SNAP") - 8.0f;
        const float cellW = 78.0f;
        const float totalW = cellW * 2.0f;
        const float captionW = textWidth(lf, "Y");
        const float groupX = (freeLeft + freeRight) * 0.5f
                             - (totalW + captionW + 10.0f) * 0.5f
                             + captionW + 10.0f;

        paintText(g, "Y",
                  { groupX - 10.0f - captionW, kToolbarY, captionW + 2.0f, kToolbarH },
                  lf, white.withAlpha(0.60f));

        yModeBiRect = { groupX, kToolbarY, cellW, kToolbarH };
        yModeUniRect = { groupX + cellW, kToolbarY, cellW, kToolbarH };

        const auto group = juce::Rectangle<float>(groupX, kToolbarY, totalW, kToolbarH);
        g.setColour(white.withAlpha(0.42f));
        g.drawRect(group.reduced(0.5f), 1.0f);
        g.fillRect(groupX + cellW - 0.5f, kToolbarY + 0.5f, 1.0f, kToolbarH - 1.0f);

        auto cell = [&](juce::Rectangle<float> r, const juce::String& label,
                        bool active, bool hovered)
        {
            if (active)
            {
                g.setColour(white.withAlpha(0.20f));
                g.fillRect(r.reduced(1.0f));
            }
            else if (hovered)
            {
                g.setColour(white.withAlpha(0.08f));
                g.fillRect(r.reduced(1.0f));
            }

            paintText(g, label, r, active ? semiFont() : regularFont(),
                      active || hovered ? ink : white.withAlpha(0.82f),
                      juce::Justification::centred);
        };

        cell(yModeBiRect, "-1..+1", ! curve.unipolar, hoverYMode == 0);
        cell(yModeUniRect, "0..+1", curve.unipolar, hoverYMode == 1);
    }

    void setUnipolar(bool uni)
    {
        if (curve.unipolar == uni)
            return;

        pushUndo();
        curve.unipolar = uni;
        klang::mseg::sanitize(curve);
        clampSelection();
        applyLive(true);
    }

    void paintPresetList(juce::Graphics& g)
    {
        if (! presetListOpen || presets.empty())
            return;

        const auto ink = klangtheme::film::colour::textPrimary;
        const auto white = juce::Colours::white;
        const auto rect = presetListRect();

        g.setColour(klangtheme::film::colour::openList);
        g.fillRect(rect);

        for (int i = 0; i < (int) presets.size(); ++i)
        {
            const auto row = presetRowRect(i);
            const auto& entry = presets[(size_t) i];
            const bool active = entry.name.equalsIgnoreCase(presetName);

            if (active)
            {
                g.setColour(white.withAlpha(0.20f));
                g.fillRect(row);
            }
            else if (i == presetHoverRow)
            {
                g.setColour(white.withAlpha(0.08f));
                g.fillRect(row);
            }

            paintText(g, entry.name.toUpperCase(),
                      row.withTrimmedLeft(14.0f).withTrimmedRight(10.0f),
                      active ? semiFont() : regularFont(),
                      active ? ink : ink.withAlpha(0.88f));
        }

        const float sepY = rect.getY() + (float) presets.size() * 28.0f + 6.5f;
        juce::ignoreUnused(sepY);
    }

    void paintPrompt(juce::Graphics& g)
    {
        if (promptKind == PromptKind::none)
            return;

        const auto ink = klangtheme::film::colour::textPrimary;
        const auto white = juce::Colours::white;
        const bool namePrompt =
            promptKind == PromptKind::saveAs || promptKind == PromptKind::saveAsOverwrite
            || promptKind == PromptKind::rename;
        // Sheet is vertically centred on the editor sheet (centre y = 248):
        // name dialogs need room for title, input field, helper/error line and
        // the two buttons; confirm dialogs for body + buttons.
        promptSheetRect = namePrompt ? juce::Rectangle<float>(250.0f, 163.0f, 420.0f, 170.0f)
                                     : juce::Rectangle<float>(270.0f, 182.0f, 380.0f, 132.0f);

        g.setColour(klangtheme::film::colour::menuSurface);
        g.fillRect(promptSheetRect);
        g.setColour(white.withAlpha(0.28f));
        g.drawRect(promptSheetRect.reduced(0.5f), 1.0f);

        juce::String title = "SAVE MSEG SHAPE";

        if (promptKind == PromptKind::rename)
            title = "RENAME SHAPE";
        else if (promptKind == PromptKind::deleteConfirm)
            title = "DELETE SHAPE";
        else if (promptKind == PromptKind::saveAsOverwrite)
            title = "OVERWRITE SHAPE";

        paintText(g, title, { promptSheetRect.getX() + 24.0f, promptSheetRect.getY() + 14.0f,
                              promptSheetRect.getWidth() - 48.0f, 22.0f },
                  titleFont(), ink);

        juce::String body;

        if (promptKind == PromptKind::saveAsOverwrite)
            body = "Overwrite existing shape \"" + promptContextName + "\"?";
        else if (promptKind == PromptKind::deleteConfirm)
            body = "Really delete \"" + promptContextName + "\"?";

        if (body.isNotEmpty())
            paintText(g, body,
                      { promptSheetRect.getX() + 24.0f, promptSheetRect.getY() + 48.0f,
                        promptSheetRect.getWidth() - 48.0f, 22.0f },
                      regularFont(), ink.withAlpha(0.88f));

        if (promptError.isNotEmpty())
            paintText(g, promptError,
                      { promptSheetRect.getX() + 24.0f, promptSheetRect.getY() + 88.0f,
                        promptSheetRect.getWidth() - 48.0f, 18.0f },
                      regularFont(), ink.withAlpha(0.90f));

        const float btnY = promptSheetRect.getBottom() - 24.0f - 26.0f;
        const auto cancelR = juce::Rectangle<float>(
            promptSheetRect.getRight() - 24.0f - 96.0f - 12.0f - 84.0f, btnY, 84.0f, 26.0f);
        const auto confirmR = juce::Rectangle<float>(
            promptSheetRect.getRight() - 24.0f - 96.0f, btnY, 96.0f, 26.0f);
        promptCancelLocal = toLocalRect(cancelR);
        promptConfirmLocal = toLocalRect(confirmR);
        drawFramedButton(g, cancelR, "CANCEL", false);
        drawFramedButton(g, confirmR,
                         promptKind == PromptKind::deleteConfirm ? "DELETE" : "OK",
                         false);
    }

    void paintSheet(juce::Graphics& g)
    {
        const auto ink = klangtheme::film::colour::textPrimary;

        g.setColour(klangtheme::film::colour::sidePanel);
        g.fillRect(0.0f, 0.0f, kSheetW, kSheetH);

        paintText(g, "MSEG EDITOR", { 28.0f, 14.0f, 300.0f, 26.0f }, titleFont(), ink);
        drawFramedButton(g, undoRect, "UNDO", hoverUndo, false,
                         ! undoStack.empty());
        drawFramedButton(g, redoRect, "REDO", hoverRedo, false,
                         ! redoStack.empty());
        paintPresetField(g);
        drawFramedButton(g, saveRect, "SAVE", hoverSave);
        paintCanvas(g);
        paintToolbar(g);
        paintText(g,
                  "SHIFT: NO SNAP \u00B7 ALT+DRAG LINE: BEND \u00B7 ALT+DRAG END: TILT"
                  " \u00B7 CTRL+Z: UNDO \u00B7 CTRL+C/V/D: COPY \u00B7 DEL: DELETE",
                  { 28.0f, 465.0f, 864.0f, 16.0f }, regularFont(),
                  juce::Colours::white.withAlpha(0.58f),
                  juce::Justification::centred);
        paintPresetList(g);
        paintPrompt(g);

        if (tabFocusIndex >= 0 && promptKind == PromptKind::none
            && ! presetListOpen)
        {
            const auto r = focusTargetRect(tabFocusIndex);

            if (! r.isEmpty())
            {
                g.setColour(juce::Colours::white.withAlpha(
                    klangtheme::film::state::focusVisible));
                const auto ring =
                    (tabFocusIndex >= kTargetKnobFirst
                     && tabFocusIndex < kTargetKnobFirst + 4)
                        ? r
                        : r.expanded(2.0f);
                g.drawRect(ring, 2.0f);
            }
        }
    }

    // ---- editing helpers --------------------------------------------------
    void removeInteriorPointsInRange(MsegCurve& c, float from, float to) const
    {
        if (c.count < 3)
            return;

        std::vector<MsegPoint> kept;

        for (int i = 0; i < c.count; ++i)
        {
            const bool anchor = (i == 0 || i == c.count - 1);

            if (! anchor && c.points[(size_t) i].x >= from - 1.0e-4f
                && c.points[(size_t) i].x <= to + 1.0e-4f)
                continue;

            kept.push_back(c.points[(size_t) i]);
        }

        c.count = 0;

        for (const auto& p : kept)
            if (c.count < klang::mseg::kMaxPoints)
                c.points[(size_t) c.count++] = p;
    }

    void setCurveFromVector(MsegCurve& target, std::vector<MsegPoint> pts) const
    {
        std::sort(pts.begin(), pts.end(),
                  [](const MsegPoint& a, const MsegPoint& b) { return a.x < b.x; });

        target.count = 0;

        for (const auto& p : pts)
            if (target.count < klang::mseg::kMaxPoints)
                target.points[(size_t) target.count++] = p;

        klang::mseg::sanitize(target);
    }

    void insertPointOnCurve(float phase, float value, bool onCurve)
    {
        float x = snapPhase(phase);

        // avoid colliding with an existing point
        for (int i = 0; i < curve.count; ++i)
            if (std::abs(curve.points[(size_t) i].x - x) < 0.5f * 1.0f / 512.0f)
                return;

        if (x <= 0.005f || x >= 0.995f)
            return;

        if (curve.count >= klang::mseg::kMaxPoints)
            return;

        pushUndo();
        MsegPoint p;
        p.x = x;
        p.y = onCurve ? klang::mseg::evaluate(curve, x) : quantizeValue(value, false);
        p.curve = 0.0f;

        std::vector<MsegPoint> pts(curve.points.begin(),
                                   curve.points.begin() + curve.count);
        pts.push_back(p);
        setCurveFromVector(curve, std::move(pts));

        // select the inserted point (find closest X)
        int best = 0;
        float bestD = 2.0f;

        for (int i = 0; i < curve.count; ++i)
        {
            const float d = std::abs(curve.points[(size_t) i].x - x);

            if (d < bestD)
            {
                bestD = d;
                best = i;
            }
        }

        selectOnly(best);
        applyLive();
    }

    void deleteSelected()
    {
        if (selection.empty())
            return;

        std::vector<MsegPoint> kept;

        for (int i = 0; i < curve.count; ++i)
        {
            const bool anchor = (i == 0 || i == curve.count - 1);

            if (! anchor && isSelected(i))
                continue;

            kept.push_back(curve.points[(size_t) i]);
        }

        if ((int) kept.size() < 2)
            return;

        pushUndo();
        setCurveFromVector(curve, std::move(kept));
        selection.clear();
        applyLive();
    }

    bool selectionBlock(int& i0, int& i1) const
    {
        if (selection.empty())
            return false;

        i0 = selection.front();
        i1 = selection.back();
        return i1 > i0 && curve.points[(size_t) i1].x > curve.points[(size_t) i0].x;
    }

    void copySelection()
    {
        int i0 = 0, i1 = 0;

        if (! selectionBlock(i0, i1))
            return;

        clipboard.clear();
        const float baseX = curve.points[(size_t) i0].x;

        for (int i = i0; i <= i1; ++i)
        {
            const auto& p = curve.points[(size_t) i];
            ClipPoint cp;
            cp.dx = p.x - baseX;
            cp.y = p.y;
            cp.curve = p.curve;
            clipboard.push_back(cp);
        }

        clipWidth = curve.points[(size_t) i1].x - baseX;
        clipboardValid = ! clipboard.empty();
    }

    bool pasteClipboardAt(float startPhase, bool asDuplicate)
    {
        if (! clipboardValid || clipboard.empty())
            return false;

        float start = snapPhase(startPhase);

        if (! asDuplicate && start + clipWidth > 1.0f + 1.0e-4f)
            start = juce::jmax(0.0f, 1.0f - clipWidth);

        if (start < 0.0f || start + clipWidth > 1.0f + 1.0e-4f)
            return false;

        MsegCurve work = curve;
        removeInteriorPointsInRange(work, start, start + clipWidth);
        std::vector<MsegPoint> pts(work.points.begin(),
                                   work.points.begin() + work.count);

        for (const auto& cp : clipboard)
        {
            MsegPoint p;
            p.x = start + cp.dx;
            p.y = cp.y;
            p.curve = cp.curve;

            if (p.x <= 0.0001f)
            {
                if (! pts.empty())
                {
                    pts.front().y = p.y;
                    pts.front().curve = p.curve;
                }

                continue;
            }

            if (p.x >= 0.9999f)
            {
                if (! pts.empty())
                {
                    pts.back().y = p.y;
                    pts.back().curve = p.curve;
                }

                continue;
            }

            pts.push_back(p);
        }

        if ((int) pts.size() > klang::mseg::kMaxPoints)
            return false;

        if (! asDuplicate)
            pushUndo();

        setCurveFromVector(curve, std::move(pts));
        selection.clear();
        applyLive();
        return true;
    }

    bool buildRepeat(int copies, MsegCurve& out) const
    {
        int i0 = 0, i1 = 0;

        if (! selectionBlock(i0, i1) || copies < 2)
            return false;

        const float x0 = curve.points[(size_t) i0].x;
        const float width = curve.points[(size_t) i1].x - x0;
        const float blockEnd = x0 + width * (float) copies;

        if (blockEnd > 1.0f + 1.0e-4f)
            return false;

        std::vector<MsegPoint> pts;

        for (int i = 0; i < i0; ++i)
            pts.push_back(curve.points[(size_t) i]);

        for (int k = 0; k < copies; ++k)
        {
            for (int j = i0; j <= i1; ++j)
            {
                MsegPoint p = curve.points[(size_t) j];
                p.x += width * (float) k;

                if (k > 0 && j == i0 && ! pts.empty())
                {
                    // seam: the next copy starts where the previous ended
                    pts.back() = p;
                    continue;
                }

                if (p.x > 1.0f + 1.0e-4f)
                    continue;

                pts.push_back(p);
            }
        }

        for (int i = i1 + 1; i + 1 < curve.count; ++i)
            if (curve.points[(size_t) i].x > blockEnd + 1.0e-4f)
                pts.push_back(curve.points[(size_t) i]);

        if ((int) pts.size() > klang::mseg::kMaxPoints || pts.size() < 2)
            return false;

        out = curve;
        out.count = 0;

        for (const auto& p : pts)
            out.points[(size_t) out.count++] = p;

        return klang::mseg::sanitize(out);
    }

    int maxRepeatToEnd() const
    {
        int i0 = 0, i1 = 0;

        if (! selectionBlock(i0, i1))
            return 1;

        const float x0 = curve.points[(size_t) i0].x;
        const float width = curve.points[(size_t) i1].x - x0;

        if (width <= 1.0e-5f)
            return 1;

        int maxCopies = (int) std::floor((1.0f - x0) / width + 1.0e-4f);

        for (int copies = maxCopies; copies >= 2; --copies)
        {
            MsegCurve tmp;

            if (buildRepeat(copies, tmp))
                return copies;
        }

        return 1;
    }

    void applyRepeat(int copies)
    {
        MsegCurve out;

        if (! buildRepeat(copies, out))
            return;

        pushUndo();
        curve = out;
        selection.clear();
        applyLive();
    }

    // Shape helpers: the pointer height sets the amplitude of the pattern.
    // Distance from the zero line maps to 0..1 (snapped to 1/8 when snap is
    // on, like point dragging).
    float shapeAmplitudeForY(float y, bool freeMode) const
    {
        float amp = curve.unipolar ? pixelToValue(y)
                                   : std::abs(pixelToValue(y));

        if (snapOn && ! freeMode)
            amp = std::round(amp * 8.0f) / 8.0f;

        return juce::jlimit(0.0f, 1.0f, amp);
    }

    void applyShapePattern(int cLo, int cHi)
    {
        constexpr int kGrid = 16;
        cLo = juce::jlimit(0, kGrid - 1, cLo);
        cHi = juce::jlimit(0, kGrid - 1, cHi);

        if (cHi < cLo)
            std::swap(cLo, cHi);

        const float a = (float) cLo / (float) kGrid;
        const float b = (float) (cHi + 1) / (float) kGrid;
        const float eps = 1.0f / 256.0f;

        // restore the drag-start curve, then replace points in [a, b]
        curve = dragStartCurve;
        removeInteriorPointsInRange(curve, a, b);

        std::vector<MsegPoint> pts(curve.points.begin(),
                                   curve.points.begin() + curve.count);
        int budget = klang::mseg::kMaxPoints - (int) pts.size() + 2;

        auto add = [&](float x, float y)
        {
            if (x <= 0.0005f || x >= 0.9995f || budget <= 0)
                return;

            budget--;
            MsegPoint p;
            p.x = x;
            p.y = juce::jlimit(yMin(), yMax(), y);
            p.curve = 0.0f;
            pts.push_back(p);
        };

        for (int cell = cLo; cell <= cHi; ++cell)
        {
            const float ca = (float) cell / (float) kGrid;
            const float cb = (float) (cell + 1) / (float) kGrid;
            const float mid = (ca + cb) * 0.5f;
            const float storedAmp = shapeCellAmps[(size_t) juce::jlimit(0, 15, cell)];
            const float amp = storedAmp >= 0.0f ? storedAmp : 1.0f;
            const float dir = curve.unipolar ? 1.0f : shapePolarity;
            const float high = dir * amp;
            const float low = curve.unipolar ? 0.0f : -dir * amp;

            switch (activeTool)
            {
            case 2: // step: high plateau per cell
                add(ca, low);
                add(ca + eps, high);
                add(cb - eps, high);
                add(cb, low);
                break;
            case 3: // half step: half-width plateau
                add(ca, low);
                add(ca + eps, high);
                add(mid - eps, high);
                add(mid, low);
                break;
            case 4: // saw up
                add(ca, low);
                add(cb - eps, high);
                add(cb, low);
                break;
            case 5: // saw down
                add(ca, high);
                add(cb - eps, low);
                add(cb, high);
                break;
            case 6: // triangle
                add(ca, low);
                add(mid, high);
                add(cb, low);
                break;
            default:
                break;
            }
        }

        (void) a;
        (void) b;
        setCurveFromVector(curve, std::move(pts));
    }

    // ---- presets ----------------------------------------------------------
    void loadPresetEntry(int index)
    {
        if (index < 0 || index >= (int) presets.size())
            return;

        const auto entry = presets[(size_t) index];
        MsegCurve next;

        if (entry.builtin)
        {
            next = klang::mseg::defaultCurve();
        }
        else if (! klang::mseg::loadPresetFile(entry.file, next))
        {
            return;
        }

        pushUndo();
        curve = next;
        presetName = entry.builtin ? juce::String(klang::mseg::kInitName)
                                   : entry.name;
        savedCurve = curve;
        selection.clear();
        presetListOpen = false;
        applyLive();
    }

    void stepPreset(int delta)
    {
        if (presets.empty())
            return;

        int current = 0;

        for (int i = 0; i < (int) presets.size(); ++i)
            if (presets[(size_t) i].name.equalsIgnoreCase(presetName))
                current = i;

        const int count = (int) presets.size();
        const int next = ((current + delta) % count + count) % count;
        loadPresetEntry(next);
    }

    void resetToSavedPreset()
    {
        MsegCurve target = savedCurve;

        if (! presetName.equalsIgnoreCase(klang::mseg::kInitName))
        {
            for (const auto& entry : presets)
            {
                if (! entry.builtin && entry.name.equalsIgnoreCase(presetName))
                {
                    MsegCurve loaded;

                    if (klang::mseg::loadPresetFile(entry.file, loaded))
                        target = loaded;

                    break;
                }
            }
        }

        pushUndo();
        curve = target;
        savedCurve = target;
        selection.clear();
        applyLive();
    }

    void openPrompt(PromptKind kind, const juce::String& initialText,
                    const juce::String& context)
    {
        promptKind = kind;
        promptContextName = context;
        promptError.clear();
        promptText = initialText;
        presetListOpen = false;

        const bool namePrompt = kind == PromptKind::saveAs || kind == PromptKind::rename
                                || kind == PromptKind::saveAsOverwrite;

        if (namePrompt && kind != PromptKind::saveAsOverwrite)
        {
            if (promptEditor == nullptr)
            {
                promptEditor = std::make_unique<juce::TextEditor>();
                promptEditor->setColour(juce::TextEditor::backgroundColourId,
                                        klangtheme::film::colour::openList);
                promptEditor->setColour(juce::TextEditor::textColourId,
                                        klangtheme::film::colour::textPrimary);
                promptEditor->setColour(juce::TextEditor::outlineColourId,
                                        juce::Colours::white.withAlpha(0.24f));
                promptEditor->setColour(juce::TextEditor::focusedOutlineColourId,
                                        juce::Colours::white.withAlpha(0.70f));
                promptEditor->setColour(juce::TextEditor::highlightColourId,
                                        juce::Colours::white.withAlpha(0.25f));
                promptEditor->setColour(
                    juce::TextEditor::highlightedTextColourId,
                    klangtheme::film::colour::textPrimary);
                promptEditor->getProperties().set("filmDarkTextEditor", true);
                promptEditor->setFont(klangfont::filmLabelFont(16.0f, false, 0.02f));
                promptEditor->setIndents(10, 6);
                promptEditor->setJustification(juce::Justification::centredLeft);
                promptEditor->onReturnKey = [this]
                {
                    confirmPrompt();
                    return true;
                };
                promptEditor->onEscapeKey = [this]
                {
                    cancelPrompt();
                    return true;
                };
                addChildComponent(*promptEditor);
            }

            promptEditor->setText(promptText, false);
            promptEditor->setVisible(true);
            promptEditor->toFront(false);
            layoutPromptEditor();
            promptEditor->grabKeyboardFocus();
            promptEditor->selectAll();
        }
        else
        {
            updatePromptEditorVisibility();
        }

        repaint();
    }

    void updatePromptEditorVisibility()
    {
        if (promptEditor != nullptr)
            promptEditor->setVisible(promptKind == PromptKind::saveAs
                                     || promptKind == PromptKind::rename);
    }

    void layoutPromptEditor()
    {
        if (promptEditor == nullptr || ! promptEditor->isVisible())
            return;

        const juce::Rectangle<float> editSheet(250.0f + 24.0f, 163.0f + 48.0f,
                                               420.0f - 48.0f, 32.0f);
        promptEditor->setBounds(toLocalRect(editSheet));
    }

    void cancelPrompt()
    {
        promptKind = PromptKind::none;
        promptError.clear();
        updatePromptEditorVisibility();
        grabKeyboardFocus();
        repaint();
    }

    void confirmPrompt()
    {
        if (promptKind == PromptKind::none)
            return;

        if (promptKind == PromptKind::saveAs || promptKind == PromptKind::rename)
        {
            if (promptEditor != nullptr)
                promptText = promptEditor->getText().trim();

            const auto error = klang::validatePresetNameInput(promptText);

            if (error.isNotEmpty())
            {
                promptError = error;
                repaint();
                return;
            }

            const auto target = klang::mseg::fileForPresetName(promptText);

            if (target == juce::File{})
            {
                promptError = "This name cannot be used for a shape.";
                repaint();
                return;
            }

            if (promptKind == PromptKind::saveAs && target.existsAsFile())
            {
                promptContextName = promptText;
                openPrompt(PromptKind::saveAsOverwrite, {}, promptText);
                return;
            }

            if (promptKind == PromptKind::rename)
            {
                juce::File source;

                for (const auto& entry : presets)
                {
                    if (! entry.builtin && entry.name.equalsIgnoreCase(promptContextName))
                    {
                        source = entry.file;
                        break;
                    }
                }

                if (source == juce::File{} || ! source.existsAsFile())
                {
                    cancelPrompt();
                    return;
                }

                if (target.existsAsFile()
                    && target.getFullPathName() != source.getFullPathName())
                {
                    promptError = "A shape with that name already exists.";
                    repaint();
                    return;
                }

                if (! source.moveFileTo(target))
                {
                    promptError = "Could not rename the shape file.";
                    repaint();
                    return;
                }

                if (presetName.equalsIgnoreCase(promptContextName))
                {
                    presetName = promptText;

                    if (lfoIndex >= 0)
                    {
                        processor.setMsegPreset(lfoIndex, curve, presetName);
                        seenRevision = processor.getMsegRevision();
                    }
                }

                reloadPresets();
                cancelPrompt();
                return;
            }

            // SAVE AS (not overwrite)
            savePresetToFileNamed(promptText);
            return;
        }

        if (promptKind == PromptKind::saveAsOverwrite)
        {
            savePresetToFileNamed(promptText);
            return;
        }

        if (promptKind == PromptKind::deleteConfirm)
        {
            juce::File file;

            for (const auto& entry : presets)
            {
                if (! entry.builtin && entry.name.equalsIgnoreCase(promptContextName))
                {
                    file = entry.file;
                    break;
                }
            }

            if (file != juce::File{} && file.existsAsFile())
                file.deleteFile();

            if (presetName.equalsIgnoreCase(promptContextName))
            {
                presetName = klang::mseg::kInitName;
                savedCurve = klang::mseg::defaultCurve();

                if (lfoIndex >= 0)
                {
                    processor.setMsegPreset(lfoIndex, curve, presetName);
                    seenRevision = processor.getMsegRevision();
                }
            }

            reloadPresets();
            cancelPrompt();
        }
    }

    void saveCurrentPreset()
    {
        // Straight SAVE overwrites the current user preset; INIT (or a preset
        // without a file) asks for a name first. Right-click / Shift-click on
        // SAVE always opens the name prompt (Save As).
        for (const auto& entry : presets)
        {
            if (! entry.builtin && entry.name.equalsIgnoreCase(presetName)
                && entry.file.existsAsFile())
            {
                savePresetToFileNamed(entry.name);
                return;
            }
        }

        openPrompt(PromptKind::saveAs,
                   presetName.equalsIgnoreCase(klang::mseg::kInitName)
                       ? juce::String("SHAPE 1")
                       : presetName,
                   {});
    }

    void savePresetToFileNamed(const juce::String& name)
    {
        const auto target = klang::mseg::fileForPresetName(name);

        if (target == juce::File{} || ! klang::mseg::savePresetFile(target, name, curve))
        {
            promptError = "Could not save the shape file.";
            repaint();
            return;
        }

        presetName = name;
        savedCurve = curve;

        if (lfoIndex >= 0)
        {
            processor.setMsegPreset(lfoIndex, curve, presetName);
            seenRevision = processor.getMsegRevision();
        }

        reloadPresets();
        cancelPrompt();
    }

    void showPresetRowContextMenu(int row, juce::Point<int> screenPos)
    {
        if (row < 0 || row >= (int) presets.size())
            return;

        const auto entry = presets[(size_t) row];

        if (entry.builtin || ! entry.file.existsAsFile())
            return;

        juce::PopupMenu menu;

        if (auto* lf = menuLookAndFeel != nullptr ? menuLookAndFeel() : nullptr)
            menu.setLookAndFeel(lf);

        menu.addItem(1, "Rename");
        menu.addItem(2, "Show File in OS");
        menu.addItem(3, "Delete Preset");

        juce::Component::SafePointer<MsegEditorOverlay> safeThis(this);
        const auto name = entry.name;

        menu.showMenuAsync(
            juce::PopupMenu::Options()
                .withTargetScreenArea(juce::Rectangle<int>(screenPos.x, screenPos.y, 1, 1))
                .withMinimumWidth(170),
            [safeThis, name](int result)
            {
                if (safeThis == nullptr)
                    return;

                if (result == 1)
                    safeThis->openPrompt(PromptKind::rename, name, name);
                else if (result == 2)
                {
                    for (const auto& e : safeThis->presets)
                        if (! e.builtin && e.name.equalsIgnoreCase(name))
                            e.file.revealToUser();
                }
                else if (result == 3)
                    safeThis->openPrompt(PromptKind::deleteConfirm, {}, name);
            });
    }

    void showCanvasContextMenu(juce::Point<int> screenPos)
    {
        int i0 = 0, i1 = 0;
        const bool block = selectionBlock(i0, i1);
        bool deletable = false;

        for (int i : selection)
            if (i > 0 && i < curve.count - 1)
                deletable = true;

        MsegCurve tmp;
        const bool canDup = block && buildRepeat(2, tmp)
                            && (curve.points[(size_t) i1].x * 2.0f
                                    - curve.points[(size_t) i0].x
                                <= 1.0f + 1.0e-4f);
        const bool canRep2 = block && buildRepeat(2, tmp);
        const bool canRep4 = block && buildRepeat(4, tmp);
        const bool canRepEnd = block && maxRepeatToEnd() > 1;

        juce::PopupMenu menu;

        if (auto* lf = menuLookAndFeel != nullptr ? menuLookAndFeel() : nullptr)
            menu.setLookAndFeel(lf);

        menu.addItem(1, "Copy", ! selection.empty());
        menu.addItem(2, "Duplicate", canDup);
        menu.addItem(3, "Paste at Playhead", clipboardValid);
        menu.addSeparator();
        menu.addItem(4, "Repeat x2", canRep2);
        menu.addItem(5, "Repeat x4", canRep4);
        menu.addItem(6, "Repeat to End", canRepEnd);
        menu.addSeparator();
        menu.addItem(7, "Delete", deletable);

        juce::Component::SafePointer<MsegEditorOverlay> safeThis(this);

        menu.showMenuAsync(
            juce::PopupMenu::Options()
                .withTargetScreenArea(juce::Rectangle<int>(screenPos.x, screenPos.y, 1, 1))
                .withMinimumWidth(190),
            [safeThis](int result)
            {
                if (safeThis == nullptr)
                    return;

                auto& self = *safeThis;

                if (result == 1)
                    self.copySelection();
                else if (result == 2)
                    self.duplicateSelection();
                else if (result == 3)
                    self.pasteAtPlayhead();
                else if (result == 4)
                    self.applyRepeat(2);
                else if (result == 5)
                    self.applyRepeat(4);
                else if (result == 6)
                    self.applyRepeat(self.maxRepeatToEnd());
                else if (result == 7)
                    self.deleteSelected();
            });
    }

    void showSnapMenu(juce::Point<int> screenPos)
    {
        juce::PopupMenu menu;

        if (auto* lf = menuLookAndFeel != nullptr ? menuLookAndFeel() : nullptr)
            menu.setLookAndFeel(lf);

        menu.addItem(1, "OFF", true, ! snapOn);
        menu.addItem(2, "4", true, snapOn && snapGrid == 4);
        menu.addItem(3, "8", true, snapOn && snapGrid == 8);
        menu.addItem(4, "16", true, snapOn && snapGrid == 16);
        menu.addItem(5, "32", true, snapOn && snapGrid == 32);

        juce::Component::SafePointer<MsegEditorOverlay> safeThis(this);

        menu.showMenuAsync(
            juce::PopupMenu::Options()
                .withTargetScreenArea(juce::Rectangle<int>(screenPos.x, screenPos.y, 1, 1))
                .withMinimumWidth(140),
            [safeThis](int result)
            {
                if (safeThis == nullptr)
                    return;

                if (result == 1)
                {
                    safeThis->snapOn = false;
                }
                else if (result >= 2)
                {
                    safeThis->snapOn = true;
                    safeThis->snapGrid = result == 2 ? 4 : (result == 3 ? 8
                                                     : result == 4 ? 16 : 32);
                }

                safeThis->repaint();
            });
    }

    void duplicateSelection()
    {
        int i0 = 0, i1 = 0;

        if (! selectionBlock(i0, i1))
            return;

        copySelection();

        const float start = curve.points[(size_t) i1].x;

        if (start >= 1.0f - 1.0e-4f || start + clipWidth > 1.0f + 1.0e-4f)
            return;

        pushUndo();
        pasteClipboardAt(start, true);
    }

    void pasteAtPlayhead()
    {
        if (! clipboardValid)
            return;

        pasteClipboardAt(snapDisplayValue(), false);
    }

    // ---- mouse ------------------------------------------------------------
    void mouseDown(const juce::MouseEvent& e) override
    {
        updateSheetTransform();
        const auto pos = toSheet(e.position);
        clearTabFocus();

        if (promptKind != PromptKind::none)
        {
            if (promptConfirmLocal.contains(e.getPosition()))
                confirmPrompt();
            else if (promptCancelLocal.contains(e.getPosition()))
                cancelPrompt();
            return;
        }

        if (presetListOpen)
        {
            const int row = presetListRowAt(pos);

            if (row >= 0 && row < (int) presets.size())
            {
                if (e.mods.isPopupMenu())
                    showPresetRowContextMenu(row, e.getScreenPosition());
                else
                    loadPresetEntry(row);

                return;
            }

            if (! presetListRect().contains(pos))
                presetListOpen = false;

            repaint();
            return;
        }

        if (pos.x < 0.0f || pos.x > kSheetW || pos.y < 0.0f || pos.y > kSheetH)
        {
            closeEditor();
            return;
        }

        // header UNDO / REDO buttons left of the LFO knobs
        if (undoRect.contains(pos))
        {
            undo();
            return;
        }

        if (redoRect.contains(pos))
        {
            redo();
            return;
        }

        // header SAVE button (behind the preset field)
        if (saveRect.contains(pos))
        {
            if (e.mods.isPopupMenu() || e.mods.isShiftDown())
                openPrompt(PromptKind::saveAs,
                           presetName.equalsIgnoreCase(klang::mseg::kInitName)
                               ? juce::String("SHAPE 1")
                               : presetName,
                           {});
            else
                saveCurrentPreset();

            return;
        }

        // header preset field
        if (presetValueRect.contains(pos) || presetLeftArrowRect.contains(pos)
            || presetRightArrowRect.contains(pos))
        {
            if (e.mods.isPopupMenu())
            {
                showPresetFieldContextMenu(e.getScreenPosition());
                return;
            }

            if (presetLeftArrowRect.contains(pos))
                stepPreset(-1);
            else if (presetRightArrowRect.contains(pos))
                stepPreset(1);
            else
            {
                openPresetList();
            }

            return;
        }

        // toolbar
        if (pos.y >= kToolbarY && pos.y <= kToolbarY + kToolbarH)
        {
            const int cell = toolCellAt(pos);

            if (cell >= 0)
            {
                activeTool = cell;
                repaint();
                return;
            }

            if (closeRect.contains(pos))
            {
                closeEditor();
                return;
            }

            if (resetRect.contains(pos))
            {
                resetToSavedPreset();
                return;
            }

            if (snapValueRect.contains(pos))
            {
                showSnapMenu(e.getScreenPosition());
                return;
            }

            if (yModeBiRect.contains(pos))
            {
                setUnipolar(false);
                return;
            }

            if (yModeUniRect.contains(pos))
            {
                setUnipolar(true);
                return;
            }

            return;
        }

        if (! kPlot.contains(pos))
            return;

        // canvas
        if (e.mods.isPopupMenu())
        {
            const int pt = hitPoint(pos);

            if (pt >= 0 && ! isSelected(pt))
                selectOnly(pt);

            showCanvasContextMenu(e.getScreenPosition());
            return;
        }

        dragStartPixel = pos;
        dragCurrentPixel = pos;
        dragMoved = false;
        dragUndoPushed = false;
        dragShift = e.mods.isShiftDown();
        dragAlt = e.mods.isAltDown();
        dragBendSegments.clear();

        if (e.getNumberOfClicks() >= 2)
        {
            const int pt = hitPoint(pos);

            if (pt >= 0)
            {
                // Click-on-line inserts on mouseUp; a double-click right after
                // that must not delete the point it just created.
                const bool justInserted =
                    clickInsertedAtMs >= 0.0
                    && juce::Time::getMillisecondCounterHiRes() - clickInsertedAtMs < 500.0
                    && std::abs(curve.points[(size_t) pt].x - clickInsertedX) < 0.02f;

                if (justInserted)
                    return;

                if (pt > 0 && pt < curve.count - 1)
                {
                    selection = { pt };
                    deleteSelected();
                }

                return;
            }

            if (e.mods.isAltDown())
            {
                // Alt+double-click resets the curvature to linear (all bent
                // sides when a multi-selection is active). Plain double-click
                // on the line/under the red grip inserts a point.
                const float phaseX = pixelToPhase(pos.x);
                const int seg = segmentAtPhase(phaseX);
                pushUndo();

                for (int target : bendTargetsFor(seg, phaseX))
                    if (target >= 0 && target + 1 < curve.count)
                        curve.points[(size_t) target].curve = 0.0f;

                applyLive();
                return;
            }

            insertPointOnCurve(pixelToPhase(pos.x), pixelToValue(pos.y),
                               nearCurve(pos));
            return;
        }

        if (activeTool == 1)
        {
            pushUndo();
            dragUndoPushed = true;
            dragStartCurve = curve;
            dragMode = DragMode::pencil;
            pencilPoints.clear();
            pencilStartX = snapPhase(pixelToPhase(pos.x));
            pencilEndX = pencilStartX;
            const MsegPoint p { pencilStartX,
                                quantizeValue(pixelToValue(pos.y), dragShift),
                                0.0f };

            if (p.x > 0.0005f && p.x < 0.9995f)
                pencilPoints.push_back(p);

            repaint();
            return;
        }

        if (activeTool >= 2)
        {
            dragStartCurve = curve;
            shapeCellStart = juce::jlimit(
                0, 15, (int) std::floor(pixelToPhase(pos.x) * 16.0f));
            shapeCellEnd = shapeCellStart;
            shapeCellAmps.fill(-1.0f);
            shapeAmplitude = shapeAmplitudeForY(pos.y, dragShift);
            shapePolarity =
                (! curve.unipolar && pixelToValue(pos.y) < 0.0f) ? -1.0f : 1.0f;
            shapeCellAmps[(size_t) shapeCellStart] = shapeAmplitude;
            dragMode = DragMode::shape;
            applyShapePattern(shapeCellStart, shapeCellEnd);
            repaint();
            return;
        }

        // pointer tool: points win over the Alt bend gesture so Alt+drag can
        // tilt a multi-selection by its outer point
        int pickPt = -1;
        int pickHandle = -1;
        pickPointerHit(pos, pickPt, pickHandle);

        if (pickPt >= 0)
        {
            if (dragShift)
            {
                if (! isSelected(pickPt))
                {
                    toggleSelection(pickPt);
                    repaint();
                    return;
                }

                // Already selected: start a normal point drag. Shift+drag on
                // an outer point of a multi-selection tilts the group; a
                // Shift-click without movement toggles it off on mouseUp.
            }
            else if (! isSelected(pickPt))
            {
                selectOnly(pickPt);
            }

            dragMode = DragMode::point;
            dragPointIndex = pickPt;
            dragStartCurve = curve;
            repaint();
            return;
        }

        if (e.mods.isAltDown())
        {
            const int seg =
                pickHandle >= 0 ? pickHandle : segmentAtPhase(pixelToPhase(pos.x));
            dragMode = DragMode::bend;
            dragSegment = seg;
            dragBendSegments = bendTargetsFor(seg, pixelToPhase(pos.x));
            dragStartCurveValue = curve.points[(size_t) seg].curve;
            dragStartCurve = curve;
            return;
        }

        if (pickHandle >= 0)
        {
            dragMode = DragMode::bend;
            dragSegment = pickHandle;
            dragBendSegments = bendTargetsFor(pickHandle, pixelToPhase(pos.x));
            dragStartCurveValue = curve.points[(size_t) pickHandle].curve;
            dragStartCurve = curve;
            return;
        }

        if (nearCurve(pos))
        {
            dragMode = DragMode::maybeInsert;
            return;
        }

        dragMode = DragMode::marquee;
        marqueeRect = { pos.x, pos.y, 0.0f, 0.0f };
        repaint();
    }

    void mouseDrag(const juce::MouseEvent& e) override
    {
        if (dragMode == DragMode::none || promptKind != PromptKind::none)
            return;

        const auto pos = toSheet(e.position);
        const float dx = pos.x - dragStartPixel.x;
        const float dy = pos.y - dragStartPixel.y;

        if (! dragMoved && (std::abs(dx) > 2.5f || std::abs(dy) > 2.5f))
            dragMoved = true;

        dragCurrentPixel = pos;
        const bool freeSnap = e.mods.isShiftDown() || dragShift;

        auto ensureUndo = [this]()
        {
            if (! dragUndoPushed)
            {
                pushUndo();
                dragUndoPushed = true;
            }
        };

        switch (dragMode)
        {
        case DragMode::point:
        {
            if (! dragMoved)
                return;

            ensureUndo();
            curve = dragStartCurve;

            // Alt + drag one end of a multi-point selection: tilt/shear the
            // selection around the opposite end (Shift stays "no grid"). The
            // grabbed end follows the pointer vertically (X locks) and every
            // other selected point moves in Y proportionally to its X distance
            // between the two ends, so the group aligns to the line between
            // the outer points.
            if (selection.size() >= 2
                && (selection.front() == dragPointIndex
                    || selection.back() == dragPointIndex)
                && (e.mods.isAltDown() || dragAlt))
            {
                const int i0 = selection.front();
                const int i1 = selection.back();
                const int anchor = dragPointIndex == i0 ? i1 : i0;
                const float xa = dragStartCurve.points[(size_t) anchor].x;
                const float xd = dragStartCurve.points[(size_t) dragPointIndex].x;
                const float span = xd - xa;

                if (std::abs(span) > 1.0e-6f)
                {
                    const auto& dragged =
                        dragStartCurve.points[(size_t) dragPointIndex];
                    const float targetY = quantizeValue(
                        pixelToValue(pos.y),
                        e.mods.isShiftDown() || dragShift);
                    float deltaY = targetY - dragged.y;

                    // Clamp the ramp delta once so every selected point stays
                    // inside -1..+1 while the ramp stays perfectly linear.
                    float dyMin = -4.0f;
                    float dyMax = 4.0f;

                    for (int i : selection)
                    {
                        if (i < 0 || i >= dragStartCurve.count)
                            continue;

                        const auto& p = dragStartCurve.points[(size_t) i];
                        const float frac = (p.x - xa) / span;

                        if (std::abs(frac) < 1.0e-6f)
                            continue;

                        const float lo = (yMin() - p.y) / frac;
                        const float hi = (yMax() - p.y) / frac;
                        dyMin = juce::jmax(dyMin, juce::jmin(lo, hi));
                        dyMax = juce::jmin(dyMax, juce::jmax(lo, hi));
                    }

                    if (dyMin <= dyMax)
                        deltaY = juce::jlimit(dyMin, dyMax, deltaY);

                    for (int i : selection)
                    {
                        if (i < 0 || i >= curve.count || i >= dragStartCurve.count)
                            continue;

                        const auto& p = dragStartCurve.points[(size_t) i];
                        const float frac = (p.x - xa) / span;
                        curve.points[(size_t) i].y =
                            juce::jlimit(yMin(), yMax(), p.y + frac * deltaY);
                    }

                    applyLive(false);
                    break;
                }
            }

            // Single interior point: it may pass its neighbours in either
            // direction. Every point that lies in the way between the start X
            // and the new X is removed automatically (symmetric left/right);
            // dragging back before releasing restores them because the drag
            // always rebuilds from the drag-start curve.
            if (selection.size() == 1 && dragPointIndex > 0
                && dragPointIndex < dragStartCurve.count - 1)
            {
                const auto& orig =
                    dragStartCurve.points[(size_t) dragPointIndex];
                const float targetX =
                    freeSnap ? pixelToPhase(pos.x)
                             : snapPhase(pixelToPhase(pos.x));
                const float targetY =
                    quantizeValue(pixelToValue(pos.y), freeSnap);
                const float gap = 4.0f * klang::mseg::kMinPointGap;
                float x = juce::jlimit(gap, 1.0f - gap, targetX);

                std::vector<MsegPoint> kept;

                // Two passes settle the case where keeping the safe distance
                // to a remaining neighbour moves the point back before a
                // neighbour that was briefly passed.
                for (int pass = 0; pass < 2; ++pass)
                {
                    kept.clear();
                    kept.reserve((size_t) dragStartCurve.count);

                    for (int i = 0; i < dragStartCurve.count; ++i)
                    {
                        if (i == dragPointIndex)
                            continue;

                        const auto& p = dragStartCurve.points[(size_t) i];
                        const bool anchor =
                            (i == 0 || i == dragStartCurve.count - 1);

                        if (! anchor)
                        {
                            if (x > orig.x && p.x > orig.x && p.x <= x)
                                continue;

                            if (x < orig.x && p.x < orig.x && p.x >= x)
                                continue;
                        }

                        kept.push_back(p);
                    }

                    float leftFree = 0.0f;
                    float rightFree = 1.0f;

                    for (const auto& p : kept)
                    {
                        if (p.x < x)
                            leftFree = juce::jmax(leftFree, p.x);
                        else if (p.x > x)
                            rightFree = juce::jmin(rightFree, p.x);
                    }

                    const float lo = leftFree + gap;
                    const float hi = rightFree - gap;
                    float clamped = x;

                    if (hi > lo)
                        clamped = juce::jlimit(lo, hi, x);
                    else
                        clamped = 0.5f * (leftFree + rightFree);

                    clamped = juce::jlimit(gap, 1.0f - gap, clamped);

                    if (std::abs(clamped - x) < 1.0e-6f)
                    {
                        x = clamped;
                        break;
                    }

                    x = clamped;
                }

                MsegPoint dragged = orig;
                dragged.x = x;
                dragged.y = targetY;

                auto insertAt = std::upper_bound(
                    kept.begin(), kept.end(), x,
                    [](float value, const MsegPoint& p)
                    { return value < p.x; });
                const int newIndex = (int) (insertAt - kept.begin());
                kept.insert(insertAt, dragged);

                curve.count = 0;

                for (const auto& p : kept)
                    if (curve.count < klang::mseg::kMaxPoints)
                        curve.points[(size_t) curve.count++] = p;

                selection.clear();
                selection.push_back(newIndex);
                applyLive(false);
                break;
            }

            const float rawDx = (pos.x - dragStartPixel.x) / kPlot.getWidth();
            const float rawDy =
                (dragStartPixel.y - pos.y) * (2.0f / kPlot.getHeight());

            const auto& primary = dragStartCurve.points[(size_t) juce::jlimit(
                0, dragStartCurve.count - 1, dragPointIndex)];

            // Snap the group delta through the grabbed point so all selected
            // points keep their relative spacing (scaling/shifting a group).
            float deltaPhase = rawDx;
            float deltaVal = rawDy;

            if (! freeSnap)
            {
                deltaPhase = snapPhase(primary.x + rawDx) - primary.x;
                deltaVal = std::round((primary.y + rawDy) * 8.0f) / 8.0f
                           - primary.y;
            }

            // Plain multi-selection drag: every selected point follows the
            // pointer until it reaches its own limit (neighbour, 0/1 or
            // -1/+1). A point at a boundary stops there while the others keep
            // moving; ordering and minimum spacing stay valid.
            const float dragGap = 4.0f * klang::mseg::kMinPointGap;
            const int n = dragStartCurve.count;
            std::vector<float> targetX((size_t) n, 0.0f);
            std::vector<float> leftLim((size_t) n, 0.0f);
            std::vector<float> rightLim((size_t) n, 1.0f);
            std::vector<char> movableX((size_t) n, 0);

            auto clampToLimits = [](float value, float lo, float hi)
            {
                if (hi <= lo)
                    return 0.5f * (lo + hi);

                return juce::jlimit(lo, hi, value);
            };

            for (int i = 0; i < n; ++i)
            {
                targetX[(size_t) i] = dragStartCurve.points[(size_t) i].x;

                if (i <= 0 || i >= n - 1 || ! isSelected(i))
                    continue;

                movableX[(size_t) i] = 1;
                float leftLimit = dragGap;
                float rightLimit = 1.0f - dragGap;

                for (int j = i - 1; j >= 0; --j)
                {
                    if (! isSelected(j))
                    {
                        leftLimit = dragStartCurve.points[(size_t) j].x + dragGap;
                        break;
                    }
                }

                for (int j = i + 1; j < n; ++j)
                {
                    if (! isSelected(j))
                    {
                        rightLimit = dragStartCurve.points[(size_t) j].x - dragGap;
                        break;
                    }
                }

                leftLim[(size_t) i] = leftLimit;
                rightLim[(size_t) i] = juce::jmax(leftLimit, rightLimit);
                targetX[(size_t) i] = clampToLimits(
                    dragStartCurve.points[(size_t) i].x + deltaPhase,
                    leftLim[(size_t) i], rightLim[(size_t) i]);
            }

            // keep order and minimum spacing against already placed neighbours
            for (int i = 1; i < n; ++i)
            {
                if (! movableX[(size_t) i])
                    continue;

                const float minX = targetX[(size_t) (i - 1)] + dragGap;
                targetX[(size_t) i] = clampToLimits(
                    juce::jmax(targetX[(size_t) i], minX),
                    leftLim[(size_t) i], rightLim[(size_t) i]);
            }

            for (int i = n - 2; i >= 0; --i)
            {
                if (! movableX[(size_t) i])
                    continue;

                const float maxX = targetX[(size_t) (i + 1)] - dragGap;
                targetX[(size_t) i] = clampToLimits(
                    juce::jmin(targetX[(size_t) i], maxX),
                    leftLim[(size_t) i], rightLim[(size_t) i]);
            }

            for (int i = 0; i < n; ++i)
            {
                const auto& orig = dragStartCurve.points[(size_t) i];

                if (! isSelected(i))
                {
                    if (i < curve.count)
                        curve.points[(size_t) i] = orig;

                    continue;
                }

                MsegPoint np = orig;

                if (movableX[(size_t) i])
                    np.x = targetX[(size_t) i];

                // per-point Y clamp: a point pegged at the range limit stays
                // there while the rest keep following the drag
                np.y = juce::jlimit(yMin(), yMax(), orig.y + deltaVal);
                curve.points[(size_t) i] = np;
            }

            applyLive(false);
            break;
        }
        case DragMode::bend:
        {
            if (! dragMoved)
                return;

            ensureUndo();
            curve = dragStartCurve;
            const float delta = (dragStartPixel.y - pos.y) / 100.0f;

            if (dragBendSegments.empty() && dragSegment >= 0)
                dragBendSegments.push_back(dragSegment);

            for (int seg : dragBendSegments)
            {
                if (seg < 0 || seg + 1 >= curve.count || seg + 1 >= dragStartCurve.count)
                    continue;

                curve.points[(size_t) seg].curve = juce::jlimit(
                    -1.0f, 1.0f, dragStartCurve.points[(size_t) seg].curve + delta);
            }

            applyLive(false);
            break;
        }
        case DragMode::maybeInsert:
        {
            if (! dragMoved)
                return;

            dragMode = DragMode::marquee;
            marqueeRect = { dragStartPixel.x, dragStartPixel.y, 0.0f, 0.0f };
            marqueeRect = marqueeRect.getUnion(
                juce::Rectangle<float>(pos.x, pos.y, 1.0f, 1.0f));
            repaint();
            break;
        }
        case DragMode::marquee:
        {
            if (! dragMoved)
                return;

            marqueeRect = juce::Rectangle<float>(
                juce::jmin(dragStartPixel.x, pos.x),
                juce::jmin(dragStartPixel.y, pos.y),
                std::abs(pos.x - dragStartPixel.x),
                std::abs(pos.y - dragStartPixel.y));
            repaint();
            break;
        }
        case DragMode::pencil:
        {
            const float x = snapPhase(pixelToPhase(pos.x));
            const float y = quantizeValue(pixelToValue(pos.y), freeSnap);

            // With snap on, points land on the visible grid (1/grid); with
            // snap off, a 1/48 cycle step lets a freehand stroke cover the
            // whole axis within the point budget.
            const float minStep = snapOn ? juce::jmax(0.001f, 1.0f / (float) snapGrid)
                                         : 1.0f / 48.0f;
            const int maxPencil = klang::mseg::kMaxPoints - 4;

            if (pencilPoints.empty() || x > pencilPoints.back().x + minStep * 0.5f)
            {
                if ((int) pencilPoints.size() < maxPencil
                    && x > 0.0005f && x < 0.9995f)
                    pencilPoints.push_back({ x, y, 0.0f });
            }
            else
            {
                pencilPoints.back().y = y;
            }

            pencilEndX = x;

            curve = dragStartCurve;
            const float from = juce::jmin(pencilStartX, pencilEndX);
            const float to = juce::jmax(pencilStartX, pencilEndX);
            removeInteriorPointsInRange(curve, from, to);
            std::vector<MsegPoint> pts(curve.points.begin(),
                                       curve.points.begin() + curve.count);
            pts.insert(pts.end(), pencilPoints.begin(), pencilPoints.end());
            setCurveFromVector(curve, std::move(pts));
            applyLive(false);
            break;
        }
        case DragMode::shape:
        {
            const int cell = juce::jlimit(
                0, 15, (int) std::floor(pixelToPhase(pos.x) * 16.0f));
            const float amp = shapeAmplitudeForY(pos.y, freeSnap);
            shapePolarity =
                (! curve.unipolar && pixelToValue(pos.y) < 0.0f) ? -1.0f : 1.0f;

            // Each cell freezes its height once the pointer moves on; only
            // the current (last) cell still follows the pointer height.
            if (cell != shapeCellEnd)
            {
                const int from = shapeCellEnd;
                const int to = cell;

                if (to > from)
                {
                    for (int k = from + 1; k < to; ++k)
                        if (shapeCellAmps[(size_t) k] < 0.0f)
                            shapeCellAmps[(size_t) k] = amp;
                }
                else
                {
                    for (int k = to + 1; k < from; ++k)
                        if (shapeCellAmps[(size_t) k] < 0.0f)
                            shapeCellAmps[(size_t) k] = amp;
                }

                if (shapeCellAmps[(size_t) cell] < 0.0f)
                    shapeCellAmps[(size_t) cell] = amp;

                shapeCellEnd = cell;
            }

            shapeAmplitude = amp;
            shapeCellAmps[(size_t) cell] = amp;

            const int lo = juce::jmin(shapeCellStart, cell);
            const int hi = juce::jmax(shapeCellStart, cell);
            applyShapePattern(lo, hi);
            applyLive(false);
            break;
        }
        default:
            break;
        }
    }

    void mouseUp(const juce::MouseEvent& e) override
    {
        if (dragMode == DragMode::none)
            return;

        const auto pos = toSheet(e.position);
        const auto mode = dragMode;
        const bool moved = dragMoved;
        dragMode = DragMode::none;

        if (mode == DragMode::maybeInsert && ! moved)
        {
            insertPointOnCurve(pixelToPhase(pos.x), pixelToValue(pos.y), true);
            clickInsertedAtMs = juce::Time::getMillisecondCounterHiRes();
            clickInsertedX = snapPhase(pixelToPhase(pos.x));
        }
        else if (mode == DragMode::marquee)
        {
            if (moved)
            {
                const auto r = marqueeRect;

                if (! dragShift)
                    selection.clear();

                for (int i = 0; i < curve.count; ++i)
                {
                    const auto pp = pointPixel(i);

                    if (r.contains(pp) && ! isSelected(i))
                        selection.push_back(i);
                }

                std::sort(selection.begin(), selection.end());
            }
            else if (! dragShift)
            {
                selection.clear();
            }

            repaint();
        }
        else if ((mode == DragMode::point || mode == DragMode::bend
                  || mode == DragMode::pencil || mode == DragMode::shape)
                 && moved)
        {
            applyLive();
        }
        else if (mode == DragMode::point && ! moved && dragShift
                 && dragPointIndex >= 0)
        {
            // Shift-click on an already selected point toggles it off again.
            toggleSelection(dragPointIndex);
            repaint();
        }

        dragPointIndex = -1;
        dragSegment = -1;
        dragBendSegments.clear();
    }

    void mouseMove(const juce::MouseEvent& e) override
    {
        if (dragMode != DragMode::none)
            return;

        updateSheetTransform();
        const auto pos = toSheet(e.position);

        int newHoverPoint = -1;
        int newHoverHandle = -1;
        int newHoverSegment = -1;
        bool newHoverCurve = false;
        bool newHoverReset = resetRect.contains(pos);
        bool newHoverClose = closeRect.contains(pos);
        bool newHoverSave = saveRect.contains(pos);
        bool newHoverUndo = ! undoStack.empty() && undoRect.contains(pos);
        bool newHoverRedo = ! redoStack.empty() && redoRect.contains(pos);
        int newHoverTool = toolCellAt(pos);
        bool newHoverSnap = snapValueRect.contains(pos);
        bool newHoverPreset = presetValueRect.contains(pos);
        int newHoverPresetArrow = 0;
        int newHoverYMode = -1;

        if (yModeBiRect.contains(pos))
            newHoverYMode = 0;
        else if (yModeUniRect.contains(pos))
            newHoverYMode = 1;

        if (presetLeftArrowRect.contains(pos))
            newHoverPresetArrow = -1;
        else if (presetRightArrowRect.contains(pos))
            newHoverPresetArrow = 1;

        if (kPlot.contains(pos) && activeTool == 0)
        {
            pickPointerHit(pos, newHoverPoint, newHoverHandle);
            newHoverCurve = nearCurve(pos);

            if (newHoverCurve && newHoverPoint < 0)
                newHoverSegment = segmentAtPhase(pixelToPhase(pos.x));
        }

        if (presetListOpen)
        {
            const int row = presetListRowAt(pos);
            const bool inside = presetListRect().contains(pos);

            if (row != presetHoverRow)
            {
                presetHoverRow = row;
                repaint();
            }
            else if (! inside && hoverPresetField)
            {
                hoverPresetField = false;
                repaint();
            }
            else
            {
                presetHoverRow = row;
                hoverPresetField = false;
            }
        }
        else
        {
            presetHoverRow = -1;
        }

        const bool newHoverPresetField =
            newHoverPreset || newHoverPresetArrow != 0 || presetListOpen;

        if (newHoverPoint != hoverPoint || newHoverHandle != hoverHandle
            || newHoverSegment != hoverSegment
            || newHoverCurve != hoverCurve || newHoverReset != hoverReset
            || newHoverClose != hoverClose || newHoverSave != hoverSave
            || newHoverUndo != hoverUndo || newHoverRedo != hoverRedo
            || newHoverTool != hoverTool
            || newHoverSnap != hoverSnap
            || newHoverPresetField != hoverPresetField
            || newHoverPresetArrow != hoverPresetArrow
            || newHoverYMode != hoverYMode)
        {
            hoverPoint = newHoverPoint;
            hoverHandle = newHoverHandle;
            hoverSegment = newHoverSegment;
            hoverCurve = newHoverCurve;
            hoverReset = newHoverReset;
            hoverClose = newHoverClose;
            hoverSave = newHoverSave;
            hoverUndo = newHoverUndo;
            hoverRedo = newHoverRedo;
            hoverTool = newHoverTool;
            hoverSnap = newHoverSnap;
            hoverPresetField = newHoverPresetField;
            hoverPresetArrow = newHoverPresetArrow;
            hoverYMode = newHoverYMode;
            repaint();
        }

        // cursor
        if (newHoverHandle >= 0)
            setMouseCursor(juce::MouseCursor::DraggingHandCursor);
        else if (kPlot.contains(pos) && (activeTool == 1 || activeTool >= 2))
            setMouseCursor(juce::MouseCursor::CrosshairCursor);
        else if (newHoverPoint >= 0 || newHoverReset || newHoverClose
                 || newHoverSave || newHoverUndo || newHoverRedo
                 || newHoverTool >= 0 || newHoverSnap
                 || newHoverPreset || newHoverPresetArrow != 0
                 || presetHoverRow >= 0 || newHoverSegment >= 0
                 || newHoverYMode >= 0)
            setMouseCursor(juce::MouseCursor::PointingHandCursor);
        else
            setMouseCursor(juce::MouseCursor::NormalCursor);
    }

    void mouseExit(const juce::MouseEvent&) override
    {
        if (hoverPoint >= 0 || hoverHandle >= 0 || hoverSegment >= 0
            || hoverCurve || hoverReset || hoverClose || hoverSave
            || hoverUndo || hoverRedo
            || hoverTool >= 0 || hoverSnap || hoverPresetField
            || hoverPresetArrow != 0 || hoverYMode >= 0)
        {
            hoverPoint = hoverHandle = hoverTool = hoverSegment = hoverYMode = -1;
            hoverCurve = hoverReset = hoverClose = hoverSave = hoverSnap =
                hoverPresetField = hoverUndo = hoverRedo = false;
            hoverPresetArrow = 0;
            repaint();
        }
    }

    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override
    {
    }

    // right-click in the header preset field: same preset list context for the
    // current user preset
    void showPresetFieldContextMenu(juce::Point<int> screenPos)
    {
        reloadPresets();

        for (int i = 0; i < (int) presets.size(); ++i)
        {
            if (! presets[(size_t) i].builtin
                && presets[(size_t) i].name.equalsIgnoreCase(presetName))
            {
                showPresetRowContextMenu(i, screenPos);
                return;
            }
        }
    }

    bool keyPressed(const juce::KeyPress& key) override
    {
        if (lfoIndex < 0)
            return false;

        if (promptKind != PromptKind::none)
        {
            if (key.getKeyCode() == juce::KeyPress::escapeKey)
            {
                cancelPrompt();
                return true;
            }

            return false;
        }

        const auto mods = key.getModifiers();
        const int code = key.getKeyCode();

        if (code == juce::KeyPress::escapeKey)
        {
            if (presetListOpen)
            {
                presetListOpen = false;
                presetHoverRow = -1;
            }
            else if (tabFocusIndex >= 0)
                tabFocusIndex = -1;
            else if (! selection.empty())
                selection.clear();
            else
                closeEditor();

            repaint();
            return true;
        }

        if (presetListOpen)
        {
            const int count = (int) presets.size();
            const int step = (code == juce::KeyPress::upKey
                              || code == juce::KeyPress::leftKey)
                                 ? -1
                                 : (code == juce::KeyPress::downKey
                                    || code == juce::KeyPress::rightKey)
                                       ? 1
                                       : 0;

            if (step != 0 && count > 0)
            {
                presetHoverRow =
                    presetHoverRow < 0
                        ? (step > 0 ? 0 : count - 1)
                        : (presetHoverRow + step + count) % count;
                repaint();
                return true;
            }

            if (code == juce::KeyPress::returnKey
                || code == juce::KeyPress::spaceKey)
            {
                if (presetHoverRow >= 0 && presetHoverRow < count)
                    loadPresetEntry(presetHoverRow);

                presetListOpen = false;
                repaint();
                return true;
            }

            // Tab/Esc are handled above; any other key dismisses the list.
            presetListOpen = false;
            presetHoverRow = -1;
            repaint();
            return true;
        }

        if (code == juce::KeyPress::tabKey)
        {
            cycleTabFocus(mods.isShiftDown());
            return true;
        }

        if (mods.isCommandDown())
        {
            if (code == 'Z' || code == 'z')
            {
                if (mods.isShiftDown())
                    redo();
                else
                    undo();

                return true;
            }

            if (code == 'C' || code == 'c')
            {
                copySelection();
                return true;
            }

            if (code == 'V' || code == 'v')
            {
                pasteAtPlayhead();
                return true;
            }

            if (code == 'D' || code == 'd')
            {
                duplicateSelection();
                return true;
            }

            if (code == 'A' || code == 'a')
            {
                selection.clear();

                for (int i = 0; i < curve.count; ++i)
                    selection.push_back(i);

                repaint();
                return true;
            }
        }

        // Keyboard routing: focused control (Tab) takes priority; otherwise
        // the control under the pointer receives arrows/Enter/Space.
        auto handleTarget = [this, &key](int target)
        {
            if (target < 0)
                return false;

            return handleTargetArrow(target, key)
                   || activateTarget(target, key);
        };

        if (tabFocusIndex >= 0 && handleTarget(tabFocusIndex))
            return true;

        if (handleTarget(hoverFocusTargetUnderMouse()))
            return true;

        if (code == juce::KeyPress::deleteKey || code == juce::KeyPress::backspaceKey)
        {
            deleteSelected();
            return true;
        }

        if (code >= '1' && code <= '7')
        {
            activeTool = code - '1';
            repaint();
            return true;
        }

        return false;
    }

    void timerCallback() override { tick(); }
};

} // namespace polyui
