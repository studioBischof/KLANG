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

#include "DesignTokens.h"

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
inline const juce::Colour hairline     { 0xffCFCAC0 };
inline const juce::Colour capEdge      { 0xffC2BDB3 };
inline const juce::Colour bevelTop     { 0x80FFFFFF };
inline const juce::Colour wellInner    { 0xffB7B1A6 };
inline const juce::Colour dashed       { 0xff9D978C };
inline const juce::Colour primaryWhite { 0xff6D6962 };
inline const juce::Colour labelGray    { 0xff6D6962 };
inline const juce::Colour mutedGray    { 0xff9A958C };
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
inline const juce::Colour segInactiveBorder { 0xffCFCAC0 };
inline const juce::Colour segInactiveText   { 0xff9A958C };
inline const juce::Colour segActiveFill     { 0xffF6F4EF };
inline const juce::Colour segActiveBorder   { 0xffC2BDB3 };
inline const juce::Colour segActiveText     { 0xff6D6962 };
namespace list { inline const juce::Colour rowHighlight { 0xffD8D4CC }; }
} // namespace paper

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
inline constexpr float radiusPanel    = 6.0f; // soft module edge
inline constexpr float radiusControl  = 4.0f; // buttons, dropdowns, segmented container
inline constexpr float radiusScope    = 4.0f; // 2D display cut-out
inline constexpr float radiusFaderCap = 2.0f; // precise hardware cap
inline constexpr float strokeHairline     = 1.0f;
inline constexpr float strokeTabIndicator = 1.5f;
// Header "KLANG" full stop: square edge length relative to the title font height.
inline constexpr float headerTitleDotScale = 0.24f;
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

// List rows in dropdowns (darker in Cream, lighter in Dark).
namespace list { inline juce::Colour rowHighlight = base::list::rowHighlight; }

// Restores the factory colour slots (V05 Dark, or Cream when paper is
// true). Called before the user styling from the Settings theme controls
// (TEXT + LINES + FILLS / BACKGROUND) is applied.
inline void resetColours(bool paperTheme = false)
{
    if (paperTheme)
    {
        color::bg::saturnBlack = paper::bg;
        color::surface::topbar = paper::topbar;
        color::surface::panel = paper::panel;
        color::surface::controlWell = paper::controlWell;
        color::surface::controlCap = paper::controlCap;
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
