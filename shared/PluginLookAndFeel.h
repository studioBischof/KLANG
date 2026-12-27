#pragma once

// Hidden switch between the current UI LookAndFeel (polytheme /
// squareLookAndFeel) and the new theme (klangtheme / klangLookAndFeel).
// See CMake option KLANG_NEW_THEME.
//
// The new V05 look covers the Dark and Paper themes: Terminal and Atari keep
// their previous palettes and look-and-feel. All new-theme paint/layout
// branches are gated at runtime through editorUsesNewTheme().

#include "UiTheme.h"
#include "KlangLookAndFeel.h"

#ifndef KLANG_NEW_THEME
 #define KLANG_NEW_THEME 0
#endif

// True for a theme slot that is painted with the V05/klangtheme look (Dark,
// Paper and Mid-Dark).
inline bool themeUsesNewLook(int themeIndex)
{
#if KLANG_NEW_THEME
    return themeIndex == polytheme::themeDark
        || themeIndex == polytheme::themePaper
        || themeIndex == polytheme::themeMidDark;
#else
    juce::ignoreUnused(themeIndex);
    return false;
#endif
}

// True for the Film theme slot (compiled in only with KLANG_FILM_THEME).
inline bool themeUsesFilmTheme(int themeIndex)
{
#if KLANG_FILM_THEME
    return themeIndex == polytheme::themeFilm;
#else
    juce::ignoreUnused(themeIndex);
    return false;
#endif
}

// True while the editor is showing a V05 or Film theme. Runtime state set by
// applyEditorPalette from the selectable theme index; polytheme's activeTheme
// holds the old styling index (1 for Terminal), so it cannot be reused for
// this check.
inline bool& editorNewLookActive()
{
    static bool active = false;
    return active;
}

// True while the Film theme slot is active.
inline bool& editorFilmActive()
{
    static bool active = false;
    return active;
}

inline bool editorUsesNewTheme()
{
#if KLANG_NEW_THEME
    return editorNewLookActive();
#else
    return false;
#endif
}

inline bool editorUsesFilmTheme()
{
#if KLANG_NEW_THEME && KLANG_FILM_THEME
    return editorFilmActive();
#else
    return false;
#endif
}

inline juce::LookAndFeel_V4& editorLookAndFeel()
{
#if KLANG_NEW_THEME
    if (editorUsesNewTheme())
        return klangtheme::klangLookAndFeel();
#endif
    return polytheme::squareLookAndFeel();
}

// Re-points every component that used one of the editor LookAndFeel singletons
// to the currently active one (call after switching themes).
inline void refreshEditorLookAndFeel(juce::Component& component)
{
    auto& current = component.getLookAndFeel();
    auto* target = &editorLookAndFeel();

    if (&current != target
        && (&current == &polytheme::squareLookAndFeel()
            || &current == &klangtheme::klangLookAndFeel()))
        component.setLookAndFeel(target);

    for (auto* child : component.getChildren())
        refreshEditorLookAndFeel(*child);
}

// Palette adapter: Dark and Paper use the klangtheme slots (V05); Terminal,
// Atari and the optional video theme keep the previous polytheme look.
//
// For the V05 themes the Settings style controls (TEXT + LINES + FILLS
// and BACKGROUND) are applied to the klangtheme slots: text/line/fill slots
// run through the same tint/brightness styling as the old themes, while
// BACKGROUND replaces the page ground. The factory slots of the active base
// (V05 Dark or Cream) are restored on every call before the user styling
// is applied, so switching to Terminal / Atari starts from their old palettes
// untouched.
inline void applyEditorPalette(int themeIndex)
{
    const bool film = themeUsesFilmTheme(themeIndex);
    editorNewLookActive() = themeUsesNewLook(themeIndex) || film;
    editorFilmActive() = film;
    klangfont::filmFontActive() = film;
    klangtheme::resetColours(themeIndex);

    if (! film)
        klangtheme::applyPaletteOverrides(themeIndex);

#if KLANG_NEW_THEME
    if (film)
    {
        // Film: fixed white-ink palette, no user text/line/fill styling.
        using namespace klangtheme;
        namespace fc = klangtheme::film::colour;
        polytheme::background = fc::bg;
        polytheme::panel = fc::sidePanel;
        polytheme::control = fc::sideWell;
        polytheme::text = fc::textPrimary;
        polytheme::dimText = fc::textMuted;
        polytheme::accent = fc::textPrimary;
        polytheme::outline = fc::sideHairline;
        polytheme::menuSurface = fc::openList;
        polytheme::backdropColor = fc::bg;
        polytheme::backdropBrightness = fc::bg.getBrightness();
        polytheme::backdropSaturation = fc::bg.getSaturation();
        polytheme::backdropTintHue = -1.0f;
        polytheme::activeTheme = 0; // keep dark-mode branches in roles::*
        polytheme::atariLook = false;
        polytheme::videoBackground = false;
        syncActivePaletteFromSlots();
        klangLookAndFeel().refreshColourScheme();
        return;
    }

    if (themeUsesNewLook(themeIndex))
    {
        const auto style = [](juce::Colour colour)
        {
            return polytheme::stylizeTextColour(colour);
        };

        using namespace klangtheme;

        color::bg::saturnBlack = polytheme::backdropColor.withAlpha(1.0f);

        color::surface::topbar      = style(color::surface::topbar);
        color::surface::panel       = style(color::surface::panel);
        color::surface::controlWell = style(color::surface::controlWell);
        color::surface::controlCap  = style(color::surface::controlCap);
        color::surface::overlay     = style(color::surface::overlay);

        color::border::hairline  = style(color::border::hairline);
        color::border::capEdge   = style(color::border::capEdge);
        color::border::bevelTop  = style(color::border::bevelTop);
        color::border::wellInner = style(color::border::wellInner);
        color::border::dashed    = style(color::border::dashed);

        color::text::primaryWhite = style(color::text::primaryWhite);
        color::text::labelGray    = style(color::text::labelGray);
        color::text::mutedGray    = style(color::text::mutedGray);
        color::tick::scale        = style(color::tick::scale);
        color::indicator::ink     = style(color::indicator::ink);

        segmented::bed            = style(segmented::bed);
        segmented::inactiveFill   = style(segmented::inactiveFill);
        segmented::inactiveBorder = style(segmented::inactiveBorder);
        segmented::inactiveText   = style(segmented::inactiveText);
        segmented::activeFill     = style(segmented::activeFill);
        segmented::activeBorder   = style(segmented::activeBorder);
        segmented::activeText     = style(segmented::activeText);
        list::rowHighlight        = style(list::rowHighlight);

        // Components that still read the shared polytheme palette/roles use
        // the same styled values while a V05 theme is active.
        polytheme::background  = color::bg::saturnBlack;
        polytheme::panel       = color::surface::panel;
        polytheme::control     = color::surface::controlWell;
        polytheme::text        = color::text::primaryWhite;
        polytheme::dimText     = color::text::labelGray;
        polytheme::outline     = color::border::hairline;
        // Popup/dropdown lists use the open overlay sheet surface.
        polytheme::menuSurface = overlayFill();
        // HIGHLIGHT colour / Follow Text Styling drives the caption accent.
        polytheme::accent = polytheme::highlightFollowTextStyle
                                ? style(polytheme::highlightColor)
                                : polytheme::highlightColor;
        // Dark basis so the roles::* branches stay in dark mode.
        polytheme::activeTheme = 0;
        polytheme::atariLook = false;
        polytheme::videoBackground = false;
        klangtheme::syncActivePaletteFromSlots();
        klangtheme::klangLookAndFeel().refreshColourScheme();
        return;
    }
#endif

    polytheme::applyPalette(themeIndex);

#if KLANG_NEW_THEME
    klangtheme::syncActivePaletteFromSlots();
    klangtheme::klangLookAndFeel().refreshColourScheme();
#endif
}
