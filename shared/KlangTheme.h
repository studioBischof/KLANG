#pragma once

// KLANG central theme — the single source of truth for colour slots, geometry,
// typography and control material, derived from design/DESIGN_TOKENS_V05.md
// ("Matte Hardware / Sony Esprit" studio surface).
//
// Contract:
//   - This header contains ONLY named constants/slots. Components never write a
//     juce::Colour literal (0xff…), a raw pixel size or a raw font size inline;
//     they read a slot from here.
//   - Section layout geometry (columns, row heights, insets) is NOT redefined
//     here. It stays in shared/DesignTokens.h and is re-exported as
//     klangtheme::layout, so one header covers everything and the existing
//     section plan keeps working unchanged.
//   - All values are "weiche Richtwerte" (soft guidance), matching the V05
//     draft's precision note: exchangeable slots, not fixed end values.

#include <juce_gui_basics/juce_gui_basics.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <string>
#include <vector>

#include "DesignTokens.h"

#ifndef KLANG_FILM_THEME
 #define KLANG_FILM_THEME 0
#endif
#ifndef KLANG_VIDEO_THEME
 #define KLANG_VIDEO_THEME 0
#endif

namespace klangtheme
{

// --- Section layout geometry (preserved) ------------------------------------
// Columns, row heights, insets and the section plan all come from
// shared/DesignTokens.h and are unchanged by this theme.
namespace layout = designtokens;

// --- Colour slots ------------------------------------------------------------
// Factory V05 values. The slots below are runtime copies so the Settings
// style controls (TEXT + LINES + FILLS / BACKGROUND) can derive the live
// colours for the Dark theme without touching other themes.
namespace base
{
namespace bg { inline const juce::Colour saturnBlack { 0xff0e0f11 }; }
namespace surface
{
inline const juce::Colour topbar      { 0xff15171a };
inline const juce::Colour panel       { 0xff17191c };
inline const juce::Colour controlWell { 0xff111215 };
inline const juce::Colour controlCap  { 0xff22252a };
// Open dropdown/overlay sheet: one tick above the panel surface.
inline const juce::Colour overlay     { 0xff1a1e21 };
}
namespace border
{
inline const juce::Colour hairline  { 0xff2a2d32 };
inline const juce::Colour capEdge   { 0xff2a2d32 };
inline const juce::Colour bevelTop  { 0x73343840 };
inline const juce::Colour wellInner { 0xff090a0c };
inline const juce::Colour dashed    { 0xff3a3e45 };
}
namespace text
{
inline const juce::Colour primaryWhite { 0xffeef0f4 };
inline const juce::Colour labelGray    { 0xff989da6 };
inline const juce::Colour mutedGray    { 0xff626770 };
}
namespace tick { inline const juce::Colour scale { 0xff454952 }; }
namespace accent
{
inline const juce::Colour red      { 0xffd93b3b };
inline const juce::Colour redMuted { 0x40d93b3b };
}
namespace scope
{
inline const juce::Colour bg       { 0xff060708 };
inline const juce::Colour gridZero { 0xff1a1d22 };
inline const juce::Colour trace    { 0xffeef0f4 };
}
namespace indicator { inline const juce::Colour ink { 0xffeef0f4 }; }
namespace fader { inline const juce::Colour contactShadow { 0x73000000 }; }
namespace segmented
{
inline const juce::Colour bed            { 0xff111215 };
inline const juce::Colour inactiveFill   { 0xff111215 };
inline const juce::Colour inactiveBorder { 0xff2a2d32 };
inline const juce::Colour inactiveText   { 0xff989da6 };
inline const juce::Colour activeFill     { 0xff2a2e35 };
inline const juce::Colour activeBorder   { 0xff3e434c };
inline const juce::Colour activeText     { 0xffeef0f4 };
}
// List rows in dropdowns: Dark gets lighter on hover/selection, Cream darker.
namespace list { inline const juce::Colour rowHighlight { 0xff2a2e35 }; }
} // namespace base

// "Paper" (Cream / Architectural) factory palette, from
// design/DESIGN_COLOURS_WARM_PAPER.md.
namespace paper
{
inline const juce::Colour bg           { 0xffE5E2DC };
inline const juce::Colour topbar       { 0xffEAE7E1 };
inline const juce::Colour panel        { 0xffEFECE6 };
inline const juce::Colour controlWell  { 0xffD8D4CC };
inline const juce::Colour controlCap   { 0xffF6F4EF };
inline const juce::Colour overlay      { 0xffF6F4EF };
inline const juce::Colour hairline     { 0xffCFCAC0 };
inline const juce::Colour capEdge      { 0xffC2BDB3 };
inline const juce::Colour bevelTop     { 0x80FFFFFF };
inline const juce::Colour wellInner    { 0xffB7B1A6 };
inline const juce::Colour dashed       { 0xff9D978C };
inline const juce::Colour primaryWhite { 0xff6D6962 };
inline const juce::Colour labelGray    { 0xff635F59 };
inline const juce::Colour mutedGray    { 0xff807B73 };
inline const juce::Colour knobPointerDim { 0xffADA8A0 };
inline const juce::Colour tickScale    { 0xffB8B2A7 };
inline const juce::Colour accentRed    { 0xffC8372D };
inline const juce::Colour accentRedMuted { 0x40C8372D };
inline const juce::Colour scopeBg      { 0xffF6F4EF };
inline const juce::Colour scopeGrid    { 0xffCFCAC0 };
inline const juce::Colour scopeTrace   { 0xff6D6962 };
inline const juce::Colour indicatorInk { 0xff6D6962 };
inline const juce::Colour envelopeShape { 0xff9F9A91 };
inline const juce::Colour contactShadow { 0x1F000000 };
inline const juce::Colour segBed            { 0xffD8D4CC };
inline const juce::Colour segInactiveFill   { 0xffD8D4CC };
inline const juce::Colour segInactiveBorder { 0xffABA59A };
inline const juce::Colour segInactiveText   { 0xff9A958C };
inline const juce::Colour segActiveFill     { 0xffF6F4EF };
inline const juce::Colour segActiveBorder   { 0xffC2BDB3 };
inline const juce::Colour segActiveText     { 0xff6D6962 };
namespace list { inline const juce::Colour rowHighlight { 0xffD8D4CC }; }
} // namespace paper

// "Mid-Dark" (between Dark and Cream) factory palette.
namespace midDark
{
inline const juce::Colour bg              { 0xff23272e };
inline const juce::Colour topbar          { 0xff272b33 };
inline const juce::Colour panel           { 0xff2d323b };
inline const juce::Colour controlWell     { 0xff20242b };
inline const juce::Colour controlCap      { 0xff343a44 };
inline const juce::Colour overlay         { 0xff313640 };
inline const juce::Colour hairline        { 0xff434a56 };
inline const juce::Colour capEdge         { 0xff434a56 };
inline const juce::Colour bevelTop        { 0x734e5768 };
inline const juce::Colour wellInner       { 0xff16191e };
inline const juce::Colour dashed          { 0xff525b6c };
inline const juce::Colour primaryWhite    { 0xffd8dde6 };
inline const juce::Colour labelGray       { 0xff9aa3b2 };
inline const juce::Colour mutedGray       { 0xff748091 };
inline const juce::Colour activeText      { 0xfff0f3f8 };
inline const juce::Colour knobPointerDim  { 0xff748091 };
inline const juce::Colour tickScale       { 0xff606a7b };
inline const juce::Colour accentRed       { 0xffd93b3b };
inline const juce::Colour accentRedMuted  { 0x40d93b3b };
inline const juce::Colour scopeBg         { 0xff16191e };
inline const juce::Colour scopeGrid       { 0xff3c4452 };
inline const juce::Colour scopeTrace      { 0xfff0f3f8 };
inline const juce::Colour indicatorInk    { 0xfff0f3f8 };
inline const juce::Colour contactShadow   { 0x59000000 };
inline const juce::Colour segBed            { 0xff20242b };
inline const juce::Colour segInactiveFill   { 0xff20242b };
inline const juce::Colour segInactiveBorder { 0xff434a56 };
inline const juce::Colour segInactiveText   { 0xff9aa3b2 };
inline const juce::Colour segActiveFill     { 0xff4a5260 };
inline const juce::Colour segActiveBorder   { 0xff667082 };
inline const juce::Colour segActiveText     { 0xfff0f3f8 };
namespace list { inline const juce::Colour rowHighlight { 0xff4a5260 }; }
} // namespace midDark

// "Film" factory palette (2D film grain / matte panel look, white-ink mode).
// Derived from the NeuerLook prototype tokens. Hero panels are matte crimson,
// side panels matte anthracite; ink is warm off-white. The prototype runtime
// helpers (inkPrimary, heroWellFill, ...) live in the film namespace.
namespace film
{
namespace colour
{
inline const juce::Colour bg             { 0xff141517 }; // deep black anthracite frame/gutter
inline const juce::Colour heroPanel      { 0xffac2f25 }; // matte crimson (20 % desaturated)
inline const juce::Colour heroPanelDeep  { 0xffa32c23 };
inline const juce::Colour sidePanel      { 0xff74777c }; // cool matte anthracite
inline const juce::Colour heroWell       { 0xff95251d }; // recessed field on crimson
inline const juce::Colour sideWell       { 0xff5e6166 }; // recessed field on anthracite
inline const juce::Colour heroHairline   { 0x33ffffff }; // 20 % white divider
inline const juce::Colour sideHairline   { 0x33ffffff };
inline const juce::Colour textPrimary    { 0xfff5f2ed }; // warm off-white ink
inline const juce::Colour textLabel      { 0xe6f5f2ed }; // 90 % white label ink
inline const juce::Colour textMuted      { 0x99f5f2ed }; // 60 % white secondary ink
inline const juce::Colour track          { 0x4d000000 }; // flat slider groove (30 % black)
inline const juce::Colour trackFill      { 0xfff5f2ed };
inline const juce::Colour thumb          { 0xfff5f2ed };
inline const juce::Colour curve          { 0xfffbf8f2 };
inline const juce::Colour curveGlow      { 0xfffff4e4 };
inline const juce::Colour grid           { 0x2effffff }; // 18 % white display grid
inline const juce::Colour curveFillTop   { 0x2effffff };
inline const juce::Colour curveFillBottom{ 0x00ffffff };
inline const juce::Colour menuSurface    { 0xff1d2024 };
inline const juce::Colour openList       { 0xff242122 }; // dark open dropdown/tooltip sheet
inline const juce::Colour menuHighlight  { 0x24ffffff }; // 14 % white row highlight
inline const juce::Colour logoRed        { 0xffc34444 }; // KLANG wave mark accent
inline const juce::Colour stageButtonActive { 0xff5c5f64 }; // active FX stage in title bar
} // namespace colour

// Film effect defaults baked into the Film theme build (prototype editor bar
// removed; values are fixed for now, only white-ink mode is implemented).
namespace grain
{
inline constexpr int tileSize = 256;
inline constexpr float opacity = 0.04f; // 0 .. 0.25
inline constexpr juce::uint32 seed = 0x4b4c414eU; // "KLAN"
} // namespace grain

namespace glow
{
inline constexpr float haloWidth = 9.5f;
inline constexpr float haloAlpha = 0.19f;
inline constexpr float coreWidth = 2.0f;
inline constexpr float readoutHaloRadius = 1.8f;
inline constexpr float readoutHaloAlpha = 0.15f;
inline constexpr float whiteMax = 0.50f;
inline constexpr float defaultWhiteFactor = 0.20f;
inline constexpr float defaultBlackFactor = 0.50f;
} // namespace glow

namespace whiteBrightness
{
inline constexpr float minFactor = 0.20f;
inline constexpr float maxFactor = 1.50f;
inline constexpr float defaultFactor = 1.00f;
} // namespace whiteBrightness

// Open dropdown/tooltip glow default (fixed for the Film test build).
namespace dropdown
{
inline constexpr float glow = 0.50f;
inline constexpr float desaturation = 0.0f;
inline constexpr int fadeMs = 140;
} // namespace dropdown

namespace intro
{
inline constexpr int durationMs = 500; // spans GL warm-up + first presented frames
} // namespace intro

// Film editor metrics on the prototype canvas (1388 px wide, prototype
// layout 1:1; editor window resizes on theme switch, all other themes
// keep the 1220 x 696 V05 canvas). Panels end at y = 724 like the
// prototype, 24 px above the canvas bottom (= edgeMargin, same as the
// side margins). The canvas keeps its fixed 1388:748 proportion when
// the window is resized (uniform scaling, no stretching).
namespace layout
{
inline constexpr float titlebarScale = 1.0f; // prototype px, no scaling
inline constexpr int editorWidth = 1388;
inline constexpr int editorHeight = 748; // min design height = columnBottom 724 + edgeMargin 24 (dynamic in taller host panels)
inline constexpr int headerHeight = 64;
inline constexpr int panelTop = 76;
inline constexpr int edgeMargin = 24;
inline constexpr int columnWidth = 260;
inline constexpr int columnGap = 10;
inline constexpr int columnBottom = 724;
inline constexpr int panelPadding = 16; // section frame padding on all sides
inline constexpr int panelContentWidth = columnWidth - 2 * panelPadding; // 228: filter title dropdown list width, reused by its lower value menus
inline constexpr int controlHeight = 28;
inline constexpr int buttonHeight = 26; // framed toggles/chips/overlay buttons
} // namespace layout

// Flanking hover arrows shared by every Film dropdown and dropdown-style
// section title (filter type, envelope titles, OSC family/model, panel value
// dropdowns, mod-matrix values): two borderless filled triangles (7 x 9.2 px)
// 8 px left and right of the current text; the left ones step back, the right
// ones step forward in the list. Clicking the text itself keeps its own action
// (open list / cycle).
namespace arrow
{
inline constexpr float textGap = 8.0f;       // text edge -> triangle centre
inline constexpr float hitReach = textGap * 2.0f; // hit width beside the text
inline constexpr float triangleLength = 7.0f;
inline constexpr float triangleHalfWidth = triangleLength * 0.5f;
inline constexpr float triangleHalfHeight = 4.6f;

inline void drawTriangle (juce::Graphics& g, float centreX, float centreY,
                          bool pointsLeft, juce::Colour ink)
{
    const float dir = pointsLeft ? -1.0f : 1.0f;
    juce::Path triangle;
    triangle.startNewSubPath (centreX + dir * triangleHalfWidth, centreY);
    triangle.lineTo (centreX - dir * triangleHalfWidth,
                     centreY - triangleHalfHeight);
    triangle.lineTo (centreX - dir * triangleHalfWidth,
                     centreY + triangleHalfHeight);
    triangle.closeSubPath();
    g.setColour (ink);
    g.fillPath (triangle);
}

// Draws the shared left/right step triangles around a text span.
inline void drawFlanking (juce::Graphics& g, float textX, float textEnd,
                          float centreY, juce::Colour ink)
{
    drawTriangle (g, textX - textGap, centreY, true, ink);
    drawTriangle (g, textEnd + textGap, centreY, false, ink);
}

// -1 = previous, +1 = next, 0 = on the text or outside the arrow zones.
inline int hitDirection (float textX, float textEnd, float x)
{
    if (x >= textX - hitReach && x < textX)
        return -1;
    if (x > textEnd && x <= textEnd + hitReach)
        return 1;
    return 0;
}

// Same as hitDirection, but the left arrow can sit further left than the
// usual text gap (e.g. beyond a neighbouring slot on/off bar).
inline int hitDirectionWithLeftArrow (float textX, float textEnd, float x,
                                      float leftArrowShift)
{
    const float leftArrowX = textX - textGap - leftArrowShift;

    if (x >= leftArrowX - textGap && x < leftArrowX + textGap)
        return -1;

    if (x > textEnd && x <= textEnd + hitReach)
        return 1;

    return 0;
}
} // namespace arrow

// Film alpha roles for white-ink controls (divide by 255 in the colour
// literals above, kept together so every control uses the same washes).
namespace alpha
{
inline constexpr float hairline      = 0.20f; // dividers / hairlines
inline constexpr float displayBorder = 0.30f; // display outlines
inline constexpr float disabled      = 0.32f; // disabled ink
inline constexpr float border        = 0.42f; // framed controls + dropdown underline (alt)
inline constexpr float mutedText     = 0.60f; // secondary / inactive text
inline constexpr float labelText     = 0.82f; // labels and inactive segment text
inline constexpr float hover         = 0.08f; // title controls / push hover wash
inline constexpr float stageHover    = 0.10f; // hovered active FX stage
inline constexpr float curveGlowWash = 0.10f; // envelope/filter curve glow halo
inline constexpr float rowHover      = 0.14f; // open-list row hover wash
inline constexpr float meterWell     = 0.14f; // level-meter well fill
inline constexpr float pressed       = 0.16f; // pressed wash / track fill / path highlight
inline constexpr float activeFill    = 0.20f; // active segment / stage fill
inline constexpr float stagePressed  = 0.26f; // pressed active FX stage
inline constexpr float stageArrow    = 0.78f; // master-FX chain direction triangles
inline constexpr float divider       = 0.16f; // graph segment dividers
inline constexpr float listDesc      = 0.62f; // description text in lists
inline constexpr float underline     = 0.48f; // panel value dropdown underline
} // namespace alpha

// Framed controls (buttons, chips, segmented cells) share one geometry:
// 1.0 px frame inset 0.5 px, square corners.
namespace frame
{
inline constexpr float thickness = 1.0f;
inline constexpr float inset     = 0.5f;
} // namespace frame

// Closed Film model title field: for the cryptic four-character Braids model
// names the title is prefixed with "Model: " (painted uppercase, e.g.
// "MODEL: SUB-"); the open model list shows the bare name. Long descriptive
// Plaits names stay unprefixed so the title keeps its single-line fit.
namespace modelField
{
inline constexpr const char* prefix = "Model: ";
inline juce::String title (const juce::String& modelName, bool withPrefix)
{
    return withPrefix ? juce::String (prefix) + modelName : modelName;
}
} // namespace modelField

// Open dropdown/list geometry shared by the dropdown painters and the
// browser/list overlays. Field text insets are the horizontal distance from
// the field's left edge to its first glyph (also the dropdown opening anchor).
namespace listLayout
{
inline constexpr int titleTextInset  = 16; // section-title / title-value fields
inline constexpr int presetTextInset = 18; // titlebar preset field
// Maximum characters shown in the Film title-bar preset field (computed for
// the 217 px box next to the preset prev/next buttons: with the freed arrow
// reserve the text budget is 195 px; 21 chars fit fully (194.3 px), from the
// 22nd character the title is curtailed with "...").
inline constexpr int presetTitleMaxChars = 21;
inline constexpr int rowIndent       = 10; // first text column inside a list
inline constexpr int nestedIndent    = 14; // extra indent per folder depth
inline constexpr int markerWidth     = 3;  // selection marker bar
inline constexpr int scrollbarWidth  = 3;
inline constexpr int hoverRowHeight  = 48; // two-line model/preset list rows
// Panel value dropdowns reserve this horizontal room on both sides of their
// text for the flanking hover triangles. The left room is taken from the
// section padding (components are widened left by this amount so the arrows
// sit beside text that stays flush with the section content edge).
inline constexpr int valueArrowRoom  = 12;
} // namespace listLayout

// Panel value dropdown typography and underline metrics shared by the paint
// code and the click/hit geometry (one source for both).
namespace dropdown
{
inline constexpr float valueTextMinScale = 0.7f;
inline constexpr float valueUnderlineOffsetY = 8.0f;
inline constexpr float valueUnderlineThickness = 2.0f;
// General Film dropdown-width rule: each list level is at least half a
// section wide; beyond that its longest label decides the width.
inline constexpr int minColumnWidth = layout::columnWidth / 2; // 130 px

inline juce::GlyphArrangement layoutValueText (const juce::Font& font,
                                               const juce::String& text,
                                               juce::Rectangle<float> bounds,
                                               float leftInset,
                                               bool rightAlign = false,
                                               float minimumHorizontalScale
                                                   = valueTextMinScale)
{
    juce::GlyphArrangement glyphs;
    glyphs.addFittedText (
        font, text,
        bounds.getX() + leftInset, bounds.getY(),
        juce::jmax (1.0f,
                    bounds.getWidth() - leftInset
                        - (float) listLayout::valueArrowRoom),
        bounds.getHeight(),
        rightAlign ? juce::Justification::centredRight
                   : juce::Justification::centredLeft,
        1, minimumHorizontalScale);
    return glyphs;
}
} // namespace dropdown

namespace typography
{
inline constexpr float listTitleScale       = 18.0f;
inline constexpr float listDescriptionScale = 17.0f;
inline constexpr float presetListTitleScale = 16.0f;
inline constexpr float presetListDescriptionScale = 15.0f;
inline constexpr float headerTitleScale = 26.0f;
inline constexpr float presetScale = 20.0f;
inline constexpr float valueScale = 15.5f;
inline constexpr float valueCentreScale = 16.0f;
inline constexpr float valueCentreCompactScale = 12.5f;
inline constexpr float minTextScale = 14.0f;
inline constexpr float headerSubtitleScale = 12.5f;
inline constexpr float headerControlScale = 14.0f;
inline constexpr float fxTitleScale = 16.0f;
inline constexpr float panelTitleScale = 16.0f;
inline constexpr float labelScale = 14.0f;
inline constexpr float descriptionScale = 14.0f;
inline constexpr float envAxisLabelScale = 14.0f;
inline constexpr float trackingLabel = 0.10f;
inline constexpr float trackingTitle = 0.08f;
inline constexpr float trackingValue = 0.02f;
} // namespace typography

// Fixed white-ink runtime values (the prototype TEXT toggle is not exposed).
inline float whiteLevelState() noexcept
{
    return whiteBrightness::defaultFactor;
}

inline void setWhiteLevel(float) noexcept
{
    // Film test build uses the fixed factory white level (1.00x).
}

inline float whiteLevel() noexcept
{
    return whiteLevelState();
}

inline juce::Colour scaleWhite(juce::Colour c, float factor)
{
    if (factor == 1.0f)
        return c;

    const auto alpha = c.getAlpha();
    return c.withAlpha(1.0f).withMultipliedBrightness(factor).withAlpha(alpha);
}

inline juce::Colour whitePrimary()
{
    return scaleWhite(colour::textPrimary, whiteLevelState());
}

inline juce::Colour whiteLabel()
{
    return scaleWhite(colour::textLabel, whiteLevelState());
}

inline juce::Colour whiteMuted()
{
    return scaleWhite(colour::textMuted, whiteLevelState());
}

// Film uses white ink only (prototype "white mode"): hero panels crimson,
// side panels anthracite.
inline juce::Colour inkPrimary() { return whitePrimary(); }
inline juce::Colour inkLabel() { return whiteLabel(); }
inline juce::Colour inkMuted() { return whiteMuted(); }
inline juce::Colour inkGlow() { return scaleWhite(colour::curveGlow, whiteLevelState()); }
inline juce::Colour controlInk() { return whitePrimary(); }
inline juce::Colour sliderInk() { return whitePrimary(); }
inline juce::Colour sliderTrackBack() { return colour::track; }
inline juce::Colour panelHairline(bool) { return colour::heroHairline; }
inline juce::Colour displayWellFill() { return colour::heroWell; }
inline juce::Colour curveInk() { return scaleWhite(colour::curve, whiteLevelState()); }
inline juce::Colour curveFillTopInk() { return scaleWhite(colour::curveFillTop, whiteLevelState()); }
inline juce::Colour curveFillBottomInk() { return scaleWhite(colour::curveFillBottom, whiteLevelState()); }
} // namespace film

// True while the active V05 base is Paper/Cream or Mid-Dark; set by
// resetColours(). Dropdown list surfaces branch on this (Dark and Mid-Dark
// use recessed wells, Cream the panel-like sheet).
inline bool creamBase = false;
inline bool midDarkBase = false;
// True while the Film theme slot is active (set by resetColours()).
inline bool filmBase = false;

// Colour slots match the selectable theme slots (Dark 0, Cream 1, Mid-Dark 2).
inline constexpr int paperBaseSlot = 1;
inline constexpr int midDarkBaseSlot = 2;
// Film uses the next free slot (Video keeps slot 3 when compiled in).
inline constexpr int filmBaseSlot = KLANG_VIDEO_THEME ? 4 : 3;

namespace color
{

// color.bg.saturn_black — global main background. Runtime-styled: follows the
// BACKGROUND colour setting while the Dark theme is active.
namespace bg { inline juce::Colour saturnBlack = base::bg::saturnBlack; }

// color.surface.* — header bar, module cards, recessed wells, matte caps.
namespace surface
{
inline juce::Colour topbar      = base::surface::topbar; // header bar
inline juce::Colour panel       = base::surface::panel; // primary module cards
inline juce::Colour controlWell = base::surface::controlWell; // recessed fields, dropdowns, segmented bed
inline juce::Colour controlCap  = base::surface::controlCap; // matte button / fader / knob cap
inline juce::Colour overlay     = base::surface::overlay;    // open dropdown / overlay sheet
}

// color.border.* - edges and strokes.
namespace border
{
inline juce::Colour hairline  = base::border::hairline; // 1px panel & control outer edge
inline juce::Colour capEdge   = base::border::capEdge; // hairline around caps
inline juce::Colour bevelTop  = base::border::bevelTop; // subtle top light edge
inline juce::Colour wellInner = base::border::wellInner; // dark inner edge of recessed wells
inline juce::Colour dashed    = base::border::dashed; // mod-matrix add slot
}

// color.text.* — text roles.
namespace text
{
inline juce::Colour primaryWhite = base::text::primaryWhite; // active titles, values, active tabs, pointer
inline juce::Colour labelGray    = base::text::labelGray; // parameter labels, secondary text
inline juce::Colour mutedGray    = base::text::mutedGray; // inactive tabs, help text
inline juce::Colour knobPointerDim = base::text::mutedGray; // dimmed zero-position knob pointer
}

// color.tick.scale — fader & header scale ticks.
namespace tick { inline juce::Colour scale = base::tick::scale; }

// color.accent.* - exchangeable signal accent (FX status, mod slot, peak/marker).
namespace accent
{
inline juce::Colour red      = base::accent::red;
inline juce::Colour redMuted = base::accent::redMuted; // 25 %
}

// Indicator fill: meter body, switch/selection bars and outer volume/sat ring.
namespace indicator { inline juce::Colour ink = base::indicator::ink; }

// color.scope.* - 2D scope (light display with dark trace in Paper).
namespace scope
{
inline juce::Colour bg       = base::scope::bg; // deep-black / light display background
inline juce::Colour gridZero = base::scope::gridZero; // optional 1px zero line
inline juce::Colour trace    = base::scope::trace;
}

} // namespace color

// --- Section emphasis overlay ------------------------------------------------
// Painted over the section frame and its controls so the panel, buttons and
// knobs move together:
//   Dark / Mid-Dark: lift the five primary sections
//     (OSC, FILTER, FILTER ENVELOPE, AMP ENVELOPE, VOICES).
//     Dark panel #17191C -> #282E37, Mid-Dark #2D323B -> #3F4757.
//   Cream: dim the five secondary sections (SCOPE, FILTER MODS, LFO,
//     MOD MATRIX, AMP) by 10 % brightness; their buttons stay slightly lighter
//     than the dimmed panel. #EFECE6 -> #D7D4CF.
namespace sectionHighlight
{
inline const juce::Colour darkTint { 0xffa5cdff };
inline constexpr float darkAlpha = 0.118f;
inline const juce::Colour midDarkTint { 0xffa9c3ff };
inline constexpr float midDarkAlpha = 0.145f;
inline const juce::Colour creamDim { 0xff000000 };
inline constexpr float creamDimAlpha = 0.10f;
inline const juce::Colour creamPrimaryPanel { 0xfff4f1ec };

// Cream paints the primary section frames one step brighter (#F4F1EC);
// Dark / Mid-Dark use the normal panel plus the overlay tint above.
inline juce::Colour primaryPanel()
{
    if (filmBase)
        return film::colour::heroPanel;

    return creamBase ? creamPrimaryPanel : color::surface::panel;
}

// Final visible primary section background (including the Dark/Mid-Dark
// overlay lift). Used by the Settings and Master FX overlay floors.
inline juce::Colour highlightPanel()
{
    if (filmBase)
        return film::colour::openList;

    if (creamBase)
        return creamPrimaryPanel;

    const auto tint = midDarkBase ? midDarkTint : darkTint;
    const float alpha = midDarkBase ? midDarkAlpha : darkAlpha;
    return color::surface::panel.interpolatedWith(tint, alpha);
}
} // namespace sectionHighlight

// Hero/side role assigned to section controls by UiSectionBuilder.
inline bool filmHeroFor(const juce::Component* component)
{
    return component != nullptr
           && (bool) component->getProperties().getWithDefault(
               "filmHero", false);
}

inline juce::Colour filmPanelFill(bool hero)
{
    return hero ? film::colour::heroPanel : film::colour::sidePanel;
}

inline juce::Colour filmDisplayWell(const juce::Component* component)
{
    if (! filmBase)
        return color::surface::controlWell;

    return filmHeroFor(component) ? film::colour::heroWell
                                  : film::colour::sideWell;
}

// Display wells (filter response, envelope graphs): Cream gets a slightly
// lighter graph background than the recessed controlWell so the top graphics
// sit closer to the bright primary sections.
namespace graph
{
inline const juce::Colour creamWell { 0xffe4e1db };
inline juce::Colour well()
{
    if (filmBase)
        return film::colour::sideWell;

    return creamBase ? creamWell : color::surface::controlWell;
}

inline juce::Colour wellFor(const juce::Component* component)
{
    return filmBase ? filmDisplayWell(component) : well();
}
}

// --- Gradient deltas (luminance steps; flat, matte, no sheen) ----------------
// Applied with juce::Colour::withMultipliedBrightness(1.0f + delta).
namespace gradient
{
inline constexpr float panelVerticalTopDelta    =  0.02f; // +2% top
inline constexpr float panelVerticalBottomDelta = -0.02f; // -2% bottom
inline constexpr float controlVerticalTopDelta    =  0.03f;
inline constexpr float controlVerticalBottomDelta = -0.03f;
inline constexpr float knobFaceTopDelta           =  0.04f;
inline constexpr float knobFaceBottomDelta        = -0.04f;
inline constexpr float vignetteAmount = 0.0f; // disabled
inline constexpr float glowAmount     = 0.0f; // disabled
}

// --- Geometry (complements klangtheme::layout) -------------------------------
namespace geometry
{
// Runtime radii: V05 defaults, set to 0 by resetColours() for the Film theme.
inline float radiusPanel    = 6.0f; // soft module edge
inline float radiusControl  = 4.0f; // buttons, dropdowns, segmented container
inline float radiusScope    = 4.0f; // 2D display cut-out
inline float radiusFaderCap = 2.0f; // precise hardware cap
inline constexpr float strokeHairline     = 1.0f;
inline constexpr float strokeTabIndicator = 1.5f;
// Header "KLANG" full stop: square edge length relative to the title font height.
inline constexpr float headerTitleDotScale = 0.24f;
// Header "KLANG" sine-wave mark (204 x 222 viewBox): height and gap to the G
// are relative to the title font height; 24 px height / 2.2 px gap at 26 px.
inline constexpr float headerTitleWaveHeightScale = 0.923f;
inline constexpr float headerTitleWaveGapScale    = 0.0846f;
inline constexpr float headerTitleWaveAspect      = 204.0f / 222.0f;
// All three waves share the bolder 12-unit stroke (~1.3 px at 24 px) so the
// mark stays legible in the synthesizer header.
inline constexpr float headerTitleWaveStrokeUnits = 12.0f; // in viewBox units
inline constexpr int   panelGapMin     = 8;
inline constexpr int   panelGapMax     = 10;
inline constexpr int   panelPaddingMin = 12;
inline constexpr int   panelPaddingMax = 14;
}

// --- Typography (roles; scales around a ~12–13 px base) ----------------------
namespace typography
{
inline constexpr float base = 13.0f; // reference size

inline constexpr float headerLogoScale     = 1.55f;
inline constexpr float headerSubtitleScale = 0.78f;
inline constexpr float sectionTitleScale   = 0.85f;
inline constexpr float labelParamScale     = 0.80f;
inline constexpr float labelHelperScale    = 0.78f;
inline constexpr float valueControlScale   = 1.00f;
inline constexpr float valueKnobCentreScale = 0.92f;

// CSS-style weights (JUCE exposes bold directly; the rest are guidance for the
// look-and-feel when the custom font is enabled).
inline constexpr int weightRegular  = 400;
inline constexpr int weightMedium   = 500;
inline constexpr int weightSemiBold = 600;
inline constexpr int weightBold     = 700;

// Tracking (em, positive = wider). Maps to FontOptions extra kerning.
inline constexpr float trackingHeaderLogo    = 0.06f;
inline constexpr float trackingHeaderSubtitle = 0.03f;
inline constexpr float trackingSectionTitle   = 0.08f;
inline constexpr float trackingLabelParam     = 0.06f;
inline constexpr float trackingLabelHelper    = 0.01f;
inline constexpr float trackingValueControl   = 0.01f;
inline constexpr float lineHeightHelper       = 1.25f;
}

// --- Knob material & minimum sizes (DESIGN_TOKENS_V05 risk.3) ----------------
// Labels and value arcs must never collide, so:
//   - standard knobs and centre-readout knobs: >= 36 px
//   - mini knobs (Noise Filter, Mod Amount, Glide Time): >= 24 px
namespace knob
{
inline constexpr float minStandardPx      = 36.0f;
inline constexpr float minCentreReadoutPx = 36.0f; // == layout::knobCentreValueWidth
inline constexpr float minMiniPx          = 24.0f;

// material.knob — matte cylinder body, 1px outer bevel, minimal top bevel.
inline constexpr float outerRingMin    = 1.5f;
inline constexpr float outerRingMax    = 2.0f;
// Clearance between the knob recess edge and the outer volume/saturation
// ring, so the ring sits visibly outside the knob instead of hugging it.
inline constexpr float outerRingGap    = 3.0f;
inline constexpr float pointerThickness = 1.5f;
inline constexpr float pointerReach    = 0.45f; // rim to ~45% radius
// Centre-readout knobs pull the pointer's inner end outward by 1 px so the
// centred value (especially its minus sign) never touches the marker.
inline constexpr float centreReadoutPointerInset = 1.0f;
// Header FX-chain mix knob: outer recess keeps the same 4 px top/bottom gap
// inside the 28 px chain bar as the white leading switch bar.
inline constexpr float headerMixBarGap = 4.0f;
inline const juce::Colour bodyBevel { 0xff32363e }; // 1px outer bevel
}

// --- Fader material ----------------------------------------------------------
namespace fader
{
inline constexpr float trackWidthMin = 3.0f;
inline constexpr float trackWidthMax = 4.0f;
inline constexpr float tickThickness = 1.0f;
inline constexpr float tickLengthMin = 3.0f;
inline constexpr float tickLengthMax = 4.0f;
inline constexpr float capVerticalAcrossV05 = 22.0f; // V05 vertical faders: wider cap across the track
inline constexpr float capVerticalAlongV05  = 9.0f;  // V05 vertical faders: cap height along the track
inline constexpr float capVerticalWidth    = 12.0f;
inline constexpr float capVerticalHeight   = 20.0f;
inline constexpr float capHorizontalWidth  = 10.0f;
inline constexpr float capHorizontalHeight = 18.0f;
inline constexpr float capCentreLine   = 1.5f; // primary_white (optional accent.red)
inline constexpr float contactShadowMin = 1.0f;
inline constexpr float contactShadowMax = 2.0f; // #000000 @ 45%, tight, no blur
inline juce::Colour contactShadow  = base::fader::contactShadow; // tight, no blur
}

// --- Scope -------------------------------------------------------------------
namespace scope
{
inline constexpr float strokeWidthMin = 1.25f;
inline constexpr float strokeWidthMax = 1.5f;
// 2D planar, AA on, no scanlines/curvature, no afterglow/bloom (fx_policy).
}

// --- Segmented toggles -------------------------------------------------------
// Active vs inactive must be clearly distinct (DESIGN_TOKENS_V05 risk.2): the
// active cell is a filled, lighter cap with a brighter 1px border and a top
// bevel; the inactive cell stays in the recessed well with only the hairline.
// Never rely on the flat dark-grey delta alone.
namespace segmented
{
inline juce::Colour bed            = base::segmented::bed;
inline juce::Colour inactiveFill   = base::segmented::inactiveFill;
inline juce::Colour inactiveBorder = base::segmented::inactiveBorder;
inline juce::Colour inactiveText   = base::segmented::inactiveText;
inline juce::Colour activeFill     = base::segmented::activeFill;
inline juce::Colour activeBorder   = base::segmented::activeBorder;
inline juce::Colour activeText     = base::segmented::activeText;
}

// List rows in dropdowns (darker in Cream, lighter in Dark/Mid-Dark).
namespace list { inline juce::Colour rowHighlight = base::list::rowHighlight; }

// Optional runtime palette overrides per theme slot (0 Dark, 1 Cream,
// 2 Mid-Dark), loaded from Documents/KLANG/ui/theme-palettes.json so palette
// colour tweaks do not require a rebuild. Unknown/missing keys keep the
// factory values.
using PaletteOverrideMap = std::map<std::string, juce::Colour>;

inline std::array<PaletteOverrideMap, 5>& paletteOverrides()
{
    static std::array<PaletteOverrideMap, 5> overrides;
    return overrides;
}

inline void applyPaletteOverrides(int themeSlot)
{
    if (themeSlot < 0 || themeSlot >= (int) paletteOverrides().size())
        return;

    const auto& map = paletteOverrides()[(size_t) themeSlot];

    if (map.empty())
        return;

    const auto set = [&map](const char* key, juce::Colour& target)
    {
        const auto it = map.find(key);

        if (it != map.end())
            target = it->second;
    };

    set("bg", color::bg::saturnBlack);
    set("topbar", color::surface::topbar);
    set("panel", color::surface::panel);
    set("controlWell", color::surface::controlWell);
    set("controlCap", color::surface::controlCap);
    set("overlay", color::surface::overlay);
    set("hairline", color::border::hairline);
    set("capEdge", color::border::capEdge);
    set("bevelTop", color::border::bevelTop);
    set("wellInner", color::border::wellInner);
    set("dashed", color::border::dashed);
    set("textPrimary", color::text::primaryWhite);
    set("textLabel", color::text::labelGray);
    set("textMuted", color::text::mutedGray);
    set("knobPointerDim", color::text::knobPointerDim);
    set("tickScale", color::tick::scale);
    set("accentRed", color::accent::red);
    set("accentRedMuted", color::accent::redMuted);
    set("indicatorInk", color::indicator::ink);
    set("scopeBg", color::scope::bg);
    set("scopeGrid", color::scope::gridZero);
    set("scopeTrace", color::scope::trace);
    set("contactShadow", fader::contactShadow);
    set("segBed", segmented::bed);
    set("segInactiveFill", segmented::inactiveFill);
    set("segInactiveBorder", segmented::inactiveBorder);
    set("segInactiveText", segmented::inactiveText);
    set("segActiveFill", segmented::activeFill);
    set("segActiveBorder", segmented::activeBorder);
    set("segActiveText", segmented::activeText);
    set("rowHighlight", list::rowHighlight);
}

// True on light V05 surfaces (Cream/Paper, or light preview variants).
inline bool lightSurface()
{
    if (filmBase)
        return false;

    return creamBase
           || color::surface::panel.getPerceivedBrightness() > 0.5f;
}

// Open dropdown/overlay sheet styling. Cream floats a light sheet above the
// panel with a broad soft shadow and a 1 px ink contour; Dark lifts its sheet
// a tick above panelSurface with a fine hairline and a deep, tight contact
// shadow.
namespace dropdown
{
    inline constexpr float creamShadowOffsetX = 4.0f;
    inline constexpr float creamShadowOffsetY = 10.0f;
    inline constexpr float creamShadowRadius    = 14.0f;
    inline constexpr float creamShadowAlpha     = 0.17f;
    inline constexpr float creamOutlineAlpha    = 0.40f;
    inline constexpr float darkShadowOffsetX    = 2.0f;
    inline constexpr float darkShadowOffsetY    = 4.0f;
    inline constexpr float darkShadowRadius     = 7.0f;
    inline constexpr float darkShadowAlpha      = 0.72f;
    inline constexpr float midDarkShadowOffsetX = 3.0f;
    inline constexpr float midDarkShadowOffsetY = 6.0f;
    inline constexpr float midDarkShadowRadius  = 10.0f;
    inline constexpr float midDarkShadowAlpha   = 0.45f;
    inline constexpr float longMenuScrimAlpha   = 0.09f; // all V05 themes
}

// Closed dropdown control surface: Dark keeps the recessed well, Cream the
// light control cap (#F6F4EF).
inline juce::Colour dropdownFill()
{
    return lightSurface() ? color::surface::controlCap
                          : color::surface::controlWell;
}

// Open dropdown list / popup / tooltip surface: Cream sheet (#F6F4EF, ~3 %
// lighter than the panel), Dark overlay (#1A1E21, a tick above panelSurface).
inline juce::Colour overlayFill()
{
    if (filmBase)
        return film::colour::openList;

    return lightSurface() ? color::surface::controlCap
                          : color::surface::overlay;
}

// 1 px contour of an overlay sheet: light ink wash in Cream, a fine edge in
// Dark. Film uses the prototype's crisp white menu outline.
inline juce::Colour overlayOutline()
{
    if (filmBase)
        return film::whitePrimary().withAlpha(0.85f);

    return lightSurface()
               ? color::text::primaryWhite.withAlpha(dropdown::creamOutlineAlpha)
               : color::border::dashed;
}

inline juce::Colour overlayShadowColour()
{
    if (filmBase)
        return juce::Colours::transparentBlack;

    if (lightSurface())
        return juce::Colours::black.withAlpha(dropdown::creamShadowAlpha);

    if (midDarkBase)
        return juce::Colours::black.withAlpha(dropdown::midDarkShadowAlpha);

    return juce::Colours::black.withAlpha(dropdown::darkShadowAlpha);
}

inline float overlayShadowRadius()
{
    if (filmBase)
        return 0.0f;

    if (lightSurface())
        return dropdown::creamShadowRadius;

    return midDarkBase ? dropdown::midDarkShadowRadius
                       : dropdown::darkShadowRadius;
}

inline float overlayShadowOffsetX()
{
    if (filmBase)
        return 0.0f;

    if (lightSurface())
        return dropdown::creamShadowOffsetX;

    return midDarkBase ? dropdown::midDarkShadowOffsetX
                       : dropdown::darkShadowOffsetX;
}

inline float overlayShadowOffsetY()
{
    if (filmBase)
        return 0.0f;

    if (lightSurface())
        return dropdown::creamShadowOffsetY;

    return midDarkBase ? dropdown::midDarkShadowOffsetY
                       : dropdown::darkShadowOffsetY;
}

// Scrollbar track on an overlay list: must contrast with overlayFill().
inline juce::Colour overlayScrollTrack()
{
    if (filmBase)
        return juce::Colours::white.withAlpha(0.18f);

    return lightSurface() ? color::surface::controlWell
                          : color::border::hairline;
}

// Button faces: inactive/idle = recessed fill (dark well in Dark, #D8D4CC in
// Cream), active = lighter fill (#2A2E35 in Dark, #F6F4EF in Cream). Pressed
// feedback brightens the well slightly, as before.
inline juce::Colour buttonFill()
{
    return segmented::inactiveFill;
}

inline juce::Colour buttonActiveFill()
{
    return segmented::activeFill;
}

inline juce::Colour buttonPressedFill()
{
    if (filmBase)
        return film::colour::textPrimary.withAlpha(0.12f);

    return color::surface::controlWell.withMultipliedBrightness(1.02f);
}

// Momentary click flash (inverse feedback) fill and ink.
inline juce::Colour buttonFlashFill()
{
    return color::text::primaryWhite;
}

inline juce::Colour buttonFlashText()
{
    return color::bg::saturnBlack;
}

// Restores the factory colour slots for a V05 theme slot (Dark 0, Cream 1,
// Mid-Dark 2; other slots use the Dark base). Called before the user styling
// from the Settings theme controls (TEXT + LINES + FILLS / BACKGROUND) is
// applied.
inline void resetColours(int themeSlot = 0)
{
    filmBase = KLANG_FILM_THEME && themeSlot == filmBaseSlot;
    creamBase = ! filmBase && themeSlot == paperBaseSlot;
    midDarkBase = ! filmBase && themeSlot == midDarkBaseSlot;

    geometry::radiusPanel = filmBase ? 0.0f : 6.0f;
    geometry::radiusControl = filmBase ? 0.0f : 4.0f;
    geometry::radiusScope = filmBase ? 0.0f : 4.0f;
    geometry::radiusFaderCap = filmBase ? 0.0f : 2.0f;

    if (filmBase)
    {
        using namespace film;
        color::bg::saturnBlack = colour::bg;
        color::surface::topbar = colour::bg;
        color::surface::panel = colour::sidePanel;
        color::surface::controlWell = colour::sideWell;
        color::surface::controlCap = colour::sideWell;
        color::surface::overlay = colour::openList;
        color::border::hairline = colour::sideHairline;
        color::border::capEdge = colour::sideHairline;
        color::border::bevelTop = juce::Colours::transparentBlack;
        color::border::wellInner = juce::Colour(0x40000000);
        color::border::dashed = juce::Colour(0x40ffffff);
        color::text::primaryWhite = colour::textPrimary;
        color::text::labelGray = colour::textLabel;
        color::text::mutedGray = colour::textMuted;
        color::text::knobPointerDim = juce::Colour(0x66f5f2ed);
        color::tick::scale = juce::Colour(0x4df5f2ed);
        color::accent::red = colour::logoRed;
        color::accent::redMuted = colour::logoRed.withAlpha(0.25f);
        color::indicator::ink = colour::textPrimary;
        color::scope::bg = colour::bg;
        color::scope::gridZero = colour::grid;
        color::scope::trace = colour::textPrimary;
        fader::contactShadow = juce::Colours::transparentBlack;
        segmented::bed = juce::Colours::transparentBlack;
        segmented::inactiveFill = juce::Colours::transparentBlack;
        segmented::inactiveBorder = juce::Colour(0x6bf5f2ed);
        segmented::inactiveText = juce::Colour(0xd1f5f2ed);
        segmented::activeFill = juce::Colour(0x33f5f2ed);
        segmented::activeBorder = juce::Colour(0x6bf5f2ed);
        segmented::activeText = colour::textPrimary;
        list::rowHighlight = colour::menuHighlight;
        return;
    }

    if (midDarkBase)
    {
        color::bg::saturnBlack = midDark::bg;
        color::surface::topbar = midDark::topbar;
        color::surface::panel = midDark::panel;
        color::surface::controlWell = midDark::controlWell;
        color::surface::controlCap = midDark::controlCap;
        color::surface::overlay = midDark::overlay;
        color::border::hairline = midDark::hairline;
        color::border::capEdge = midDark::capEdge;
        color::border::bevelTop = midDark::bevelTop;
        color::border::wellInner = midDark::wellInner;
        color::border::dashed = midDark::dashed;
        color::text::primaryWhite = midDark::primaryWhite;
        color::text::labelGray = midDark::labelGray;
        color::text::mutedGray = midDark::mutedGray;
        color::text::knobPointerDim = midDark::knobPointerDim;
        color::tick::scale = midDark::tickScale;
        color::accent::red = midDark::accentRed;
        color::accent::redMuted = midDark::accentRedMuted;
        color::indicator::ink = midDark::indicatorInk;
        color::scope::bg = midDark::scopeBg;
        color::scope::gridZero = midDark::scopeGrid;
        color::scope::trace = midDark::scopeTrace;
        fader::contactShadow = midDark::contactShadow;
        segmented::bed = midDark::segBed;
        segmented::inactiveFill = midDark::segInactiveFill;
        segmented::inactiveBorder = midDark::segInactiveBorder;
        segmented::inactiveText = midDark::segInactiveText;
        segmented::activeFill = midDark::segActiveFill;
        segmented::activeBorder = midDark::segActiveBorder;
        segmented::activeText = midDark::segActiveText;
        list::rowHighlight = midDark::list::rowHighlight;
        return;
    }

    if (creamBase)
    {
        color::bg::saturnBlack = paper::bg;
        color::surface::topbar = paper::topbar;
        color::surface::panel = paper::panel;
        color::surface::controlWell = paper::controlWell;
        color::surface::controlCap = paper::controlCap;
        color::surface::overlay = paper::overlay;
        color::border::hairline = paper::hairline;
        color::border::capEdge = paper::capEdge;
        color::border::bevelTop = paper::bevelTop;
        color::border::wellInner = paper::wellInner;
        color::border::dashed = paper::dashed;
        color::text::primaryWhite = paper::primaryWhite;
        color::text::labelGray = paper::labelGray;
        color::text::mutedGray = paper::mutedGray;
        color::text::knobPointerDim = paper::knobPointerDim;
        color::tick::scale = paper::tickScale;
        color::accent::red = paper::accentRed;
        color::accent::redMuted = paper::accentRedMuted;
        color::indicator::ink = paper::indicatorInk;
        color::scope::bg = paper::scopeBg;
        color::scope::gridZero = paper::scopeGrid;
        color::scope::trace = paper::scopeTrace;
        fader::contactShadow = paper::contactShadow;
        segmented::bed = paper::segBed;
        segmented::inactiveFill = paper::segInactiveFill;
        segmented::inactiveBorder = paper::segInactiveBorder;
        segmented::inactiveText = paper::segInactiveText;
        segmented::activeFill = paper::segActiveFill;
        segmented::activeBorder = paper::segActiveBorder;
        segmented::activeText = paper::segActiveText;
        list::rowHighlight = paper::list::rowHighlight;
        return;
    }

    color::bg::saturnBlack = base::bg::saturnBlack;
    color::surface::topbar = base::surface::topbar;
    color::surface::panel = base::surface::panel;
    color::surface::controlWell = base::surface::controlWell;
    color::surface::controlCap = base::surface::controlCap;
    color::surface::overlay = base::surface::overlay;
    color::border::hairline = base::border::hairline;
    color::border::capEdge = base::border::capEdge;
    color::border::bevelTop = base::border::bevelTop;
    color::border::wellInner = base::border::wellInner;
    color::border::dashed = base::border::dashed;
    color::text::primaryWhite = base::text::primaryWhite;
    color::text::labelGray = base::text::labelGray;
    color::text::mutedGray = base::text::mutedGray;
    color::text::knobPointerDim = base::text::mutedGray;
    color::tick::scale = base::tick::scale;
    color::accent::red = base::accent::red;
    color::accent::redMuted = base::accent::redMuted;
    color::indicator::ink = base::indicator::ink;
    color::scope::bg = base::scope::bg;
    color::scope::gridZero = base::scope::gridZero;
    color::scope::trace = base::scope::trace;
    fader::contactShadow = base::fader::contactShadow;
    segmented::bed = base::segmented::bed;
    segmented::inactiveFill = base::segmented::inactiveFill;
    segmented::inactiveBorder = base::segmented::inactiveBorder;
    segmented::inactiveText = base::segmented::inactiveText;
    segmented::activeFill = base::segmented::activeFill;
    segmented::activeBorder = base::segmented::activeBorder;
    segmented::activeText = base::segmented::activeText;
    list::rowHighlight = base::list::rowHighlight;
}

} // namespace klangtheme
