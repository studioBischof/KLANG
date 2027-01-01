#pragma once

// Legacy theme family (V05 Dark / Mid-Dark / Cream): palettes, palette
// overrides, legacy helpers and theme reset. Included by
// shared/core/KlangTheme.h via the family include path (schlag_ui adds
// shared/legacy). Film products never see this header.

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

// --- Section emphasis overlay (Legacy) --------------------------------------
namespace sectionHighlight
{
inline const juce::Colour darkTint { 0xffa5cdff };
inline constexpr float darkAlpha = 0.118f;
inline const juce::Colour midDarkTint { 0xffa9c3ff };
inline constexpr float midDarkAlpha = 0.145f;
inline const juce::Colour creamDim { 0xff000000 };
inline constexpr float creamDimAlpha = 0.10f;
inline const juce::Colour creamPrimaryPanel { 0xfff4f1ec };

inline juce::Colour primaryPanel()
{
    return creamBase ? creamPrimaryPanel : color::surface::panel;
}

inline juce::Colour highlightPanel()
{
    if (creamBase)
        return creamPrimaryPanel;

    const auto tint = midDarkBase ? midDarkTint : darkTint;
    const float alpha = midDarkBase ? midDarkAlpha : darkAlpha;
    return color::surface::panel.interpolatedWith(tint, alpha);
}
} // namespace sectionHighlight

inline bool filmHeroFor(const juce::Component* component)
{
    return component != nullptr
           && (bool) component->getProperties().getWithDefault(
               "filmHero", false);
}

inline juce::Colour filmPanelFill(bool hero)
{
    return hero ? sectionHighlight::primaryPanel() : color::surface::panel;
}

inline juce::Colour filmDisplayWell(const juce::Component*)
{
    return color::surface::controlWell;
}

namespace graph
{
inline const juce::Colour creamWell { 0xffe4e1db };
inline juce::Colour well()
{
    return creamBase ? creamWell : color::surface::controlWell;
}
inline juce::Colour wellFor(const juce::Component*)
{
    return well();
}
} // namespace graph

inline bool lightSurface()
{
    return creamBase
           || color::surface::panel.getPerceivedBrightness() > 0.5f;
}

// --- Dropdown / overlay surfaces (Legacy) -----------------------------------
inline juce::Colour dropdownFill()
{
    return lightSurface() ? color::surface::controlCap
                          : color::surface::controlWell;
}

inline juce::Colour overlayFill()
{
    return lightSurface() ? color::surface::controlCap
                          : color::surface::overlay;
}

inline juce::Colour overlayOutline()
{
    return lightSurface()
               ? color::text::primaryWhite.withAlpha(dropdown::creamOutlineAlpha)
               : color::border::dashed;
}

inline juce::Colour overlayShadowColour()
{
    if (lightSurface())
        return juce::Colours::black.withAlpha(dropdown::creamShadowAlpha);

    if (midDarkBase)
        return juce::Colours::black.withAlpha(dropdown::midDarkShadowAlpha);

    return juce::Colours::black.withAlpha(dropdown::darkShadowAlpha);
}

inline float overlayShadowRadius()
{
    if (lightSurface())
        return dropdown::creamShadowRadius;

    return midDarkBase ? dropdown::midDarkShadowRadius
                       : dropdown::darkShadowRadius;
}

inline float overlayShadowOffsetX()
{
    if (lightSurface())
        return dropdown::creamShadowOffsetX;

    return midDarkBase ? dropdown::midDarkShadowOffsetX
                       : dropdown::darkShadowOffsetX;
}

inline float overlayShadowOffsetY()
{
    if (lightSurface())
        return dropdown::creamShadowOffsetY;

    return midDarkBase ? dropdown::midDarkShadowOffsetY
                       : dropdown::darkShadowOffsetY;
}

inline juce::Colour overlayScrollTrack()
{
    return lightSurface() ? color::surface::controlWell
                          : color::border::hairline;
}

// --- Button faces (Legacy) --------------------------------------------------
inline juce::Colour buttonFill() { return segmented::inactiveFill; }
inline juce::Colour buttonActiveFill() { return segmented::activeFill; }

inline juce::Colour buttonPressedFill()
{
    return color::surface::controlWell.withMultipliedBrightness(1.02f);
}

inline juce::Colour buttonFlashFill() { return color::text::primaryWhite; }
inline juce::Colour buttonFlashText() { return color::bg::saturnBlack; }

// Optional runtime palette overrides per theme slot (0 Dark, 1 Cream,
// 2 Mid-Dark), loaded from Documents/KLANG/ui/theme-palettes.json.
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

// --- Theme reset (Legacy) ---------------------------------------------------
inline void resetColours(int themeSlot = 0)
{
    filmBase = false;
    creamBase = themeSlot == paperBaseSlot;
    midDarkBase = themeSlot == midDarkBaseSlot;

    geometry::radiusPanel = 6.0f;
    geometry::radiusControl = 4.0f;
    geometry::radiusScope = 4.0f;
    geometry::radiusFaderCap = 2.0f;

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

// --- UiTheme hooks ----------------------------------------------------------
inline ThemeSeed themeSeedFor(int index)
{
    if (index == midDarkBaseSlot)
        return { midDark::bg, midDark::panel, midDark::controlWell,
                 midDark::primaryWhite, midDark::labelGray,
                 midDark::activeText, midDark::hairline };

    if (index == paperBaseSlot)
        return { paper::bg, paper::panel, paper::controlWell,
                 paper::primaryWhite, paper::labelGray,
                 paper::primaryWhite, paper::hairline };

    return { base::bg::saturnBlack, base::surface::panel,
             base::surface::controlWell, base::text::primaryWhite,
             base::text::labelGray, base::text::primaryWhite,
             base::border::hairline };
}

inline int themeSlotCount() { return 3; }

inline int themeNextSlot(int current)
{
    const int theme = juce::jlimit(0, 2, current);

    switch (theme)
    {
    case 0: return 2;
    case 2: return 1;
    default: return 0;
    }
}

// --- Shared-widget token facade (Legacy) ------------------------------------
// Shared widgets in shared/core read these family tokens. The legacy family
// maps them to neutral V05 values; the Film-specific layout branches guarded
// by klangtheme::filmBase are not taken in legacy builds.
namespace ui
{
namespace colour
{
inline juce::Colour bg = color::bg::saturnBlack;
inline const juce::Colour curveGlow { 0xfffbf8f2 };
inline juce::Colour sidePanel = color::surface::panel;
inline juce::Colour stageButtonActive = color::surface::controlCap;
inline juce::Colour textPrimary = color::text::primaryWhite;
} // namespace colour

namespace alpha
{
inline constexpr float hairline      = 0.20f;
inline constexpr float displayBorder = 0.30f;
inline constexpr float disabled      = 0.32f;
inline constexpr float border        = 0.42f;
inline constexpr float mutedText     = 0.60f;
inline constexpr float labelText     = 0.82f;
inline constexpr float hover         = 0.08f;
inline constexpr float stageHover    = 0.10f;
inline constexpr float curveGlowWash = 0.10f;
inline constexpr float rowHover      = 0.14f;
inline constexpr float meterWell     = 0.14f;
inline constexpr float pressed       = 0.16f;
inline constexpr float activeFill    = 0.20f;
inline constexpr float stagePressed  = 0.26f;
inline constexpr float stageArrow    = 0.78f;
inline constexpr float divider       = 0.16f;
inline constexpr float listDesc      = 0.62f;
inline constexpr float underline     = 0.48f;
} // namespace alpha

namespace frame
{
inline constexpr float thickness = 1.0f;
inline constexpr float inset     = 0.5f;
} // namespace frame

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

namespace layout
{
inline constexpr float titlebarScale = 1.0f;
inline constexpr int editorWidth = 1388;
inline constexpr int editorHeight = 748;
inline constexpr int columnWidth = 260;
inline constexpr int edgeMargin = 24;
inline constexpr int panelPadding = 16;
inline constexpr int panelContentWidth = columnWidth - 2 * panelPadding;
inline constexpr int buttonHeight = 26;
inline constexpr int sectionHeaderHeight = 20;
inline constexpr int contentTopGraph = 50;
inline constexpr int contentTopDefault = 44;
inline constexpr int graphHeight = 140;
inline constexpr int blockGap = 10;
inline constexpr int rowGap = 8;
inline constexpr int overlayPadding = 24;
inline constexpr int overlayPaddingWide = 32;
inline constexpr int overlayContentInset = 28;
inline constexpr int minHitSize = 32;
inline constexpr int knobStandardDiameter = 42;
inline constexpr int knobSmallDiameter = 36;
inline constexpr int knobLargeDiameter = 48;
} // namespace layout

namespace state
{
inline constexpr float disabledTextMin = 0.42f;
inline constexpr float disabledTextMax = 0.50f;
inline constexpr float disabledIcon    = 0.32f;
inline constexpr float focusVisible    = 0.82f;
} // namespace state

namespace listLayout
{
inline constexpr int titleTextInset  = 16;
inline constexpr int presetTextInset = 18;
inline constexpr int arrowRoom       = 12;
inline constexpr int valueArrowRoom  = 12;
} // namespace listLayout

namespace modelField
{
inline constexpr const char* prefix = "Model: ";
inline juce::String title(const juce::String& modelName, bool withPrefix)
{
    return withPrefix ? juce::String(prefix) + modelName : modelName;
}
} // namespace modelField

namespace dropdown
{
inline constexpr float glow = 0.50f;
inline constexpr float desaturation = 0.0f;
inline constexpr int fadeMs = 140;
inline constexpr float valueTextMinScale = 0.7f;
inline constexpr float valueUnderlineOffsetY = 8.0f;
inline constexpr float valueUnderlineThickness = 2.0f;
inline constexpr int minColumnWidth = 130;

inline juce::GlyphArrangement layoutValueText(const juce::Font& font,
                                              const juce::String& text,
                                              juce::Rectangle<float> bounds,
                                              float leftInset,
                                              bool rightAlign = false,
                                              float minimumHorizontalScale
                                                  = valueTextMinScale,
                                              bool smallEllipsis = false)
{
    juce::GlyphArrangement glyphs;
    const float maxWidth = juce::jmax(1.0f,
                                      bounds.getWidth() - leftInset
                                          - (float) listLayout::valueArrowRoom);

    // Small ellipsis (mod-matrix slots): three dots in a horizontally
    // squeezed font (0.62x) after manually curtailed text, since the
    // shaped-text ellipsis glyph is as wide as "..." in IBM Plex.
    if (smallEllipsis && !rightAlign
        && juce::GlyphArrangement::getStringWidth(font, text) > maxWidth)
    {
        const auto suffixFont = font.withHorizontalScale(
            font.getHorizontalScale() * 0.62f);
        const juce::String suffix = "...";
        const float suffixWidth = juce::GlyphArrangement::getStringWidth(
            suffixFont, suffix);

        auto cut = text;
        while (cut.isNotEmpty()
               && juce::GlyphArrangement::getStringWidth(font, cut)
                      + suffixWidth
                  > maxWidth)
            cut = cut.dropLastCharacters(1);

        while (cut.endsWithChar(' '))
            cut = cut.dropLastCharacters(1);

        const float textWidth = juce::GlyphArrangement::getStringWidth(
            font, cut);

        if (cut.isNotEmpty())
            glyphs.addFittedText(font, cut,
                                 bounds.getX() + leftInset, bounds.getY(),
                                 juce::jmax(1.0f, maxWidth - suffixWidth),
                                 bounds.getHeight(),
                                 juce::Justification::centredLeft,
                                 1, 1.0f);

        glyphs.addFittedText(suffixFont, suffix,
                             bounds.getX() + leftInset + textWidth,
                             bounds.getY(), suffixWidth,
                             bounds.getHeight(),
                             juce::Justification::centredLeft,
                             1, 1.0f);
        return glyphs;
    }

    glyphs.addFittedText(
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

namespace arrow
{
inline constexpr float textGap = 8.0f;
inline constexpr float hitReach = textGap * 2.0f;
inline constexpr float triangleLength = 7.0f;
inline constexpr float triangleHalfWidth = triangleLength * 0.5f;
inline constexpr float triangleHalfHeight = 4.6f;

inline void drawTriangle(juce::Graphics& g, float centreX, float centreY,
                         bool pointsLeft, juce::Colour ink)
{
    const float dir = pointsLeft ? -1.0f : 1.0f;
    juce::Path triangle;
    triangle.startNewSubPath(centreX + dir * triangleHalfWidth, centreY);
    triangle.lineTo(centreX - dir * triangleHalfWidth,
                    centreY - triangleHalfHeight);
    triangle.lineTo(centreX - dir * triangleHalfWidth,
                    centreY + triangleHalfHeight);
    triangle.closeSubPath();
    g.setColour(ink);
    g.fillPath(triangle);
}

inline void drawFlanking(juce::Graphics& g, float textX, float textEnd,
                         float centreY, juce::Colour ink)
{
    drawTriangle(g, textX - textGap, centreY, true, ink);
    drawTriangle(g, textEnd + textGap, centreY, false, ink);
}

inline int hitDirection(float textX, float textEnd, float x)
{
    if (x >= textX - hitReach && x < textX)
        return -1;
    if (x > textEnd && x <= textEnd + hitReach)
        return 1;
    return 0;
}

inline int hitDirectionWithLeftArrow(float textX, float textEnd, float x,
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

namespace typography
{
inline constexpr float fxTitleScale = 16.0f;
inline constexpr float headerControlScale = 14.0f;
inline constexpr float labelScale = 14.0f;
inline constexpr float minTextScale = 14.0f;
inline constexpr float panelTitleScale = 16.0f;
inline constexpr float presetScale = 20.0f;
inline constexpr float valueCentreCompactScale = 12.5f;
inline constexpr float valueCentreScale = 16.0f;
inline constexpr float trackingLabel = 0.10f;
inline constexpr float trackingTitle = 0.08f;
inline constexpr float trackingValue = 0.02f;
} // namespace typography

inline juce::Colour whitePrimary() { return color::text::primaryWhite; }
inline juce::Colour inkPrimary() { return whitePrimary(); }
} // namespace ui

// Legacy builds never enter the shared widgets' filmBase branches; these
// stubs keep the shared header's Film paint calls well-formed while the Film
// implementations live in shared/film.
inline void paintFilmFramedControlBackground(juce::Graphics&,
                                             juce::Rectangle<float>,
                                             bool, bool, bool, bool = true) {}
inline void paintFilmSegmentedCell(juce::Graphics&,
                                   juce::Rectangle<float>,
                                   bool, bool, bool, int, int, bool,
                                   bool = true) {}
