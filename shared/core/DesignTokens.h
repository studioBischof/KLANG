#pragma once

// Single source of truth for spacing, panel geometry and control heights.
//
// Geometry values are consumed by the column plan (UiColumnPlan.h) and the
// section builder. JSON describes content only; it never overrides a frame
// height. The values below are the target system (T3/T4).
//
// Rules (see briefing §4):
//   - No layout literal outside this header.
//   - A token describes the system, not a single section.
//   - Exceptions are named and local (canvas, fill, overlay).

namespace designtokens
{

// ---- Editor surface -------------------------------------------------------
inline constexpr int editorWidth  = 1220;
inline constexpr int editorHeight = 696;
inline constexpr int edgeMargin   = 18;   // (1220 - 5*224 - 4*16) / 2
inline constexpr int headerHeight = 64;

inline constexpr int columnWidth  = 224;
inline constexpr int columnGap    = 16;
inline constexpr int columnBottom = 678;  // editorHeight - edgeMargin
inline constexpr int sectionGap   = 16;

// ---- Section frame and bands ---------------------------------------------
inline constexpr int frameStroke  = 1;
inline constexpr int sectionInsetX = 12;

// Title and content share one left edge.
inline constexpr int titleInsetX  = 12;
// Default juce::Label text inset; custom-painted title rows use it too so
// labels and switch titles start on the same left edge.
inline constexpr int labelTextInsetLeft = 5;
inline constexpr int titleInsetY  = 11;
inline constexpr int titleSwitchInsetY = 9;
inline constexpr int titleTextHeight = 13;
inline constexpr int titleRuleOffset = 6;   // rule y = titleInsetY + 6
inline constexpr int titleRuleY = titleInsetY + titleRuleOffset;   // rule line y below frame top
inline constexpr int titleRuleTextGap = 8;  // rule starts after the text

// Band model (T3/T4): every content section starts its first row here.
inline constexpr int contentTop    = 32;
inline constexpr int contentBottom = 14;

// ---- Row heights (design-system.md §6) -------------------------------------
inline constexpr int rowToggle       = 28;   // toggle / switch row
inline constexpr int rowChoice       = 28;   // choice / dropdown without title
inline constexpr int rowChoiceTitled = 46;   // choice / dropdown with title
inline constexpr int rowSlider       = 42;   // titled horizontal slider
inline constexpr int rowKnobs        = 64;   // knob row / knob grid
inline constexpr int rowTitle        = 18;   // caption row

// ---- Choice / dropdown ----------------------------------------------------
inline constexpr int choiceLabelHeight       = 18;
inline constexpr int choiceLabelHeightCompact = 16;
inline constexpr int choiceBoxHeight         = 28;
inline constexpr int choiceBoxHeightCompact  = 24;

// ---- Toggle / switch ------------------------------------------------------
inline constexpr int   toggleSwitchMaxWidth   = 132;
inline constexpr float toggleSwitchWidthRatio = 0.62f;
inline constexpr int   toggleLabelRightTrim   = 6;
inline constexpr int   toggleSwitchHeight     = 20;
// Horizontal slider track inset = 2 px padding + 11 px thumb radius.
inline constexpr int   sliderTrackInset       = 13;

// ---- Knob internals -------------------------------------------------------
inline constexpr int knobLabelHeight          = 14;
// V05 Dark theme: the vertical fader label row is tighter; the old themes keep
// the previous height.
inline constexpr int knobLabelHeightV05       = 11;
inline constexpr int knobValueHeight          = 16;
inline constexpr int knobVerticalInsetX       = 4;
inline constexpr int knobVerticalInsetY       = 5;
// V05 Dark theme: the vertical envelope/sequencer faders use the full cell
// height; the old themes keep the previous inset.
inline constexpr int knobVerticalInsetYV05    = 0;
inline constexpr int knobRotaryInsetX         = 2;
inline constexpr int knobRotaryInsetY         = 0;
inline constexpr int knobHorizontalInsetX     = 2;
inline constexpr int knobHorizontalInsetY     = 4;
inline constexpr int knobHorizontalSliderHeight = 30;
inline constexpr int knobCentreValueWidth     = 36;
inline constexpr int knobCentreValueHeight    = 16;
inline constexpr int knobCentreValueOffsetY   = -1;

// ---- Section builder grids ------------------------------------------------
inline constexpr int knobRowGap2      = 6;   // two or more knobs per row
inline constexpr int knobRowGap3      = 1;   // three knobs are deliberately tight
inline constexpr int knobGridColumns  = 2;
inline constexpr int gridInnerGap     = 6;
inline constexpr int curveSwitchWidth = 22;
inline constexpr int curveSwitchHeight = 40;
inline constexpr int curveVerticalTrim = 14;
// V05 Dark envelope fader row: slightly taller than the JSON row height, with a
// tighter gap to the Env Mode choice row below it. The row also starts a little
// higher under the title so the free space above and below the faders is halved.
inline constexpr int vSliderRowTopTrimV05 = 6;
inline constexpr int vSliderRowExtraV05  = 12;
// Extra row height for the AMP knob row so the Amp Volume ring has clearance
// while its knob keeps the standard 44 px diameter.
inline constexpr int knobRingRowExtraV05 = 8;
inline constexpr int vSliderChoiceGapV05 = 2;
// V05 Dark sequencer: taller step faders; the step light and sync/range/rate
// controls move down with them.
inline constexpr int seqFaderHeightV05   = 165;

// ---- Overlays: own grids, shared vocabulary -------------------------------
namespace masterFx
{
inline constexpr int panelW = 620;
inline constexpr int panelH = 588;
inline constexpr int pad = 24;
inline constexpr int colW = 92;
inline constexpr int groupGap = 20;
inline constexpr int midSideGap = 84;  // legacy token (no M/S columns)
inline constexpr int cellH = 54;
// Top row (Undo/Redo, Amp Volume, chain, Master Volume, meter): packed left
// with visible-edge gaps; the rest of the panel width stays free (R3 start).
inline constexpr int topRowGap = 16;   // between top-row groups / history block
inline constexpr int chainPadX = 12;   // chain frame inner horizontal padding
inline constexpr int chainGap = 8;     // between chain switch, stages, chevrons
inline constexpr int meterGap = 8;     // master knob caption -> level meter
}

// V05 Dark header FX chain: the ER mix knob fills the bar height.
inline constexpr int erMixKnobWidthV05  = 28;
inline constexpr int erMixKnobHeightV05 = 44;

namespace presetPopup
{
inline constexpr int rowH = 26;
inline constexpr int twoLineRowH = 48;  // 21 px name + 21 px description + 3 px top/bottom
inline constexpr int sectionH = 30;     // divider + section title row
inline constexpr int headerH = 26;
inline constexpr int margin = 8;
inline constexpr int gap = 3;
inline constexpr int panelW = 460;
// Global dropdown/list height limit (film design rule): every open list,
// including native popup menus, is capped at this height and scrolls beyond
// it instead of covering the full window/screen height.
inline constexpr int panelMaxH = 470;

// Explanation tips (design-system §14.6): description only, no title and no
// speech-bubble triangle. The side card sits directly beside the panel
// (2 px seam so the two 1 px outlines stay separate); the hover tip sits
// below the closed dropdown and flips above it at the window edge. Tip
// width follows the measured text length, capped at the width of the
// section column it belongs to and at explanationCardW.
inline constexpr int explanationCardW = 240;
inline constexpr int explanationGap = 2;
inline constexpr int explanationHoverGap = 3;
inline constexpr int explanationHoverDelayMs = 500;
// Maximum time a hover explanation stays on screen while the pointer rests on
// its anchor. It dismisses earlier on pointer leave or any click.
inline constexpr int explanationHoverVisibleMs = 4000;
}

// ---- Typography -----------------------------------------------------------
// Roles, not raw numbers. Sizes are in points at scale 1.0.
// T1 keeps the current values; a later typography pass only changes a role,
// never a single label.
namespace typography
{
inline constexpr float display       = 26.0f;  // app title, bold
inline constexpr float subtitle      = 12.0f;  // app subtitle
inline constexpr float heading       = 11.0f;  // captions, section titles, switches, bold
inline constexpr float description   = 11.0f;  // explanatory text, regular
inline constexpr float body          = 13.0f;  // values, popup rows, long text
inline constexpr float value         = 13.0f;  // knob value
inline constexpr float valueCompact  = 12.0f;  // centre value, dense numeric labels
inline constexpr float small         = 10.0f;  // scope axis, dense metadata
inline constexpr float micro         = 9.0f;   // undo/redo captions
inline constexpr float buttonMax     = 15.0f;  // push button, clamped by height
// V05 LFO row: the three equal-width boxes (Mono LFO / Synced / Free) need
// slightly smaller type so "Mono LFO" keeps clear side margins.
inline constexpr float buttonMaxLfoRow = 13.0f;
inline constexpr float toggleMax     = 13.0f;  // toggle switch text, clamped by height
inline constexpr float heightRatio   = 0.85f;  // dynamic text height factor
inline constexpr float overlayTitle  = 15.0f;  // master FX / settings title
inline constexpr float dialogTitle   = 19.0f;  // modal dialog title
inline constexpr float dialogBody    = 15.0f;  // modal dialog text
inline constexpr float popupRow      = 16.0f;  // dropdown / preset browser row
inline constexpr float popupSection  = 16.0f;  // group heading inside popup menus (same size as row titles, bold)
inline constexpr float popupHeader   = 10.0f;  // preset browser column header
}

// Fixed text slots: text never changes the layout. The model description
// reserves two lines of height but is drawn as one line inside that block.
inline constexpr int descriptionLines      = 2;
inline constexpr int descriptionHeight     = 34;
inline constexpr int descriptionAdvance    = 38;

} // namespace designtokens
