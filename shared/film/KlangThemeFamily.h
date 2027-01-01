#pragma once

// Film theme family: palette tokens, film-specific helpers and theme reset.
// Included by shared/core/KlangTheme.h via the family include path
// (klang_ui_film adds shared/film). Legacy products never see this header.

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

// Shared 4 px spacing scale (design system §5).
namespace space
{
inline constexpr int xxs = 4;
inline constexpr int xs  = 8;
inline constexpr int sm  = 12;
inline constexpr int md  = 16;
inline constexpr int lg  = 20;
inline constexpr int xl  = 24;
inline constexpr int xxl = 32;
} // namespace space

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
inline constexpr int sectionHeaderHeight = 20; // title / title-dropdown row
inline constexpr int contentTopGraph = 50;    // first graph row (FILTER / envelopes)
inline constexpr int contentTopDefault = 44;  // other content rows
inline constexpr int graphHeight = 140;       // filter response / envelope display
inline constexpr int blockGap = 10;           // graph -> knob row
inline constexpr int rowGap = 8;              // compact row spacing
inline constexpr int overlayPadding = 24;        // title top / settings sheet inset
inline constexpr int overlayPaddingWide = 32;    // wide modal / tutorial inset
inline constexpr int overlayContentInset = 28;   // master FX card side margin / title x
inline constexpr int minHitSize = 32;            // minimum interactive hit target
inline constexpr int knobStandardDiameter = 42;
inline constexpr int knobSmallDiameter = 36;
inline constexpr int knobLargeDiameter = 48;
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

// Interaction/state rules shared by Film controls.
namespace state
{
inline constexpr float disabledTextMin = 0.42f; // disabled label/caption ink range
inline constexpr float disabledTextMax = 0.50f;
inline constexpr float disabledIcon    = 0.32f; // disabled icon / arrow ink
inline constexpr float focusVisible    = 0.82f; // keyboard focus outline alpha
} // namespace state

// Framed controls (buttons, chips, segmented cells) share one geometry:
// 1.0 px frame inset 0.5 px, square corners.
namespace frame
{
inline constexpr float thickness = 1.0f;
inline constexpr float inset     = 0.5f;
} // namespace frame

// Closed Film model title field: for the cryptic four-character Braids model
// names the title is prefixed with "Model " (painted uppercase, e.g.
// "MODEL SUB-"); the open model list shows the bare name. Long descriptive
// Plaits names stay unprefixed so the title keeps its single-line fit.
namespace modelField
{
inline constexpr const char* prefix = "Model ";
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
// the preset box next to the prev/next buttons; the pixel budget is enforced
// by drawComboBox, so longer titles are curtailed with "...").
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
                                                   = valueTextMinScale,
                                               bool smallEllipsis = false)
{
    juce::GlyphArrangement glyphs;
    const float maxWidth = juce::jmax (1.0f,
                                       bounds.getWidth() - leftInset
                                           - (float) listLayout::valueArrowRoom);

    // Small ellipsis (mod-matrix slots): the shaped-text ellipsis glyph is
    // as wide as "..." in IBM Plex (9.1 px at 14 px), so draw three dots in
    // a horizontally squeezed font (0.62x, ~5.6 px) after manually curtailed
    // text. Left-aligned only; the caller sets filmValueSmallEllipsis.
    if (smallEllipsis && ! rightAlign
        && juce::GlyphArrangement::getStringWidth (font, text) > maxWidth)
    {
        const auto suffixFont = font.withHorizontalScale (
            font.getHorizontalScale() * 0.62f);
        const juce::String suffix = "...";
        const float suffixWidth = juce::GlyphArrangement::getStringWidth (
            suffixFont, suffix);

        auto cut = text;
        while (cut.isNotEmpty()
               && juce::GlyphArrangement::getStringWidth (font, cut)
                      + suffixWidth
                  > maxWidth)
            cut = cut.dropLastCharacters(1);

        while (cut.endsWithChar (' '))
            cut = cut.dropLastCharacters(1);

        const float textWidth = juce::GlyphArrangement::getStringWidth (
            font, cut);

        if (cut.isNotEmpty())
            glyphs.addFittedText (font, cut,
                                  bounds.getX() + leftInset, bounds.getY(),
                                  juce::jmax (1.0f, maxWidth - suffixWidth),
                                  bounds.getHeight(),
                                  juce::Justification::centredLeft,
                                  1, 1.0f);

        glyphs.addFittedText (suffixFont, suffix,
                              bounds.getX() + leftInset + textWidth,
                              bounds.getY(), suffixWidth,
                              bounds.getHeight(),
                              juce::Justification::centredLeft,
                              1, 1.0f);
        return glyphs;
    }

    glyphs.addFittedText (
        font, text,
        bounds.getX() + leftInset, bounds.getY(),
        maxWidth,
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

// --- Section emphasis (Film) ------------------------------------------------
namespace sectionHighlight
{
inline juce::Colour primaryPanel() { return film::colour::heroPanel; }
inline juce::Colour highlightPanel() { return film::colour::openList; }
} // namespace sectionHighlight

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
    return filmHeroFor(component) ? film::colour::heroWell
                                  : film::colour::sideWell;
}

namespace graph
{
inline juce::Colour well() { return film::colour::sideWell; }
inline juce::Colour wellFor(const juce::Component* component)
{
    return filmDisplayWell(component);
}
} // namespace graph

inline bool lightSurface() { return false; }

// --- Dropdown / overlay surfaces (Film) -------------------------------------
inline juce::Colour dropdownFill()
{
    return color::surface::controlWell;
}

inline juce::Colour overlayFill() { return film::colour::openList; }

inline juce::Colour overlayOutline()
{
    return film::whitePrimary().withAlpha(0.85f);
}

inline juce::Colour overlayShadowColour()
{
    return juce::Colours::transparentBlack;
}

inline float overlayShadowRadius() { return 0.0f; }
inline float overlayShadowOffsetX() { return 0.0f; }
inline float overlayShadowOffsetY() { return 0.0f; }

inline juce::Colour overlayScrollTrack()
{
    return juce::Colours::white.withAlpha(0.18f);
}

// --- Button faces (Film) ----------------------------------------------------
inline juce::Colour buttonFill() { return segmented::inactiveFill; }
inline juce::Colour buttonActiveFill() { return segmented::activeFill; }

inline juce::Colour buttonPressedFill()
{
    return film::colour::textPrimary.withAlpha(0.12f);
}

inline juce::Colour buttonFlashFill() { return color::text::primaryWhite; }
inline juce::Colour buttonFlashText() { return color::bg::saturnBlack; }

// --- Theme reset (Film-only) ------------------------------------------------
inline void resetColours(int themeSlot = 0)
{
    juce::ignoreUnused(themeSlot);
    filmBase = true;
    creamBase = false;
    midDarkBase = false;

    geometry::radiusPanel = 0.0f;
    geometry::radiusControl = 0.0f;
    geometry::radiusScope = 0.0f;
    geometry::radiusFaderCap = 0.0f;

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
}

// --- UiTheme hooks ----------------------------------------------------------
inline ThemeSeed themeSeedFor(int index)
{
    juce::ignoreUnused(index);
    return { film::colour::bg, film::colour::sidePanel,
             film::colour::sideWell, film::colour::textPrimary,
             film::colour::textLabel, film::colour::textPrimary,
             film::colour::sideHairline };
}

inline int themeSlotCount() { return 4; }
inline int themeNextSlot(int current)
{
    juce::ignoreUnused(current);
    return filmBaseSlot;
}

// --- Shared-widget token facade (Film) --------------------------------------
// Shared widgets live in shared/core and ask klangtheme::ui for family tokens;
// the Film family maps them to the Film design tokens above.
namespace ui
{
namespace alpha = film::alpha;
namespace arrow = film::arrow;
namespace colour = film::colour;
namespace dropdown = film::dropdown;
namespace frame = film::frame;
namespace layout = film::layout;
namespace listLayout = film::listLayout;
namespace modelField = film::modelField;
namespace space = film::space;
namespace state = film::state;
namespace typography = film::typography;
using film::whitePrimary;
using film::inkPrimary;
} // namespace ui
