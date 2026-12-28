#pragma once

// Legacy theme family wiring (V05 Dark / Mid-Dark / Cream, SCHLAG and other
// products with the old design language). Included by
// shared/core/PluginLookAndFeel.h after the shared runtime state.

// True for a theme slot painted with the V05/klangtheme look.
inline bool themeUsesNewLook(int themeIndex)
{
    return themeIndex == polytheme::themeDark
        || themeIndex == polytheme::themePaper
        || themeIndex == polytheme::themeMidDark;
}

inline bool themeUsesFilmTheme(int themeIndex)
{
    juce::ignoreUnused(themeIndex);
    return false;
}

inline bool editorUsesNewTheme()
{
    return editorNewLookActive();
}

inline bool editorUsesFilmTheme()
{
    return false;
}

// Palette adapter for the legacy themes: V05 slots for Dark/Paper/Mid-Dark,
// polytheme::applyPalette for the remaining old styling slots.
inline void applyEditorPalette(int themeIndex)
{
    const bool newLook = themeUsesNewLook(themeIndex);
    editorNewLookActive() = newLook;
    editorFilmActive() = false;
    klangfont::filmFontActive() = false;
    klangtheme::resetColours(themeIndex);
    klangtheme::applyPaletteOverrides(themeIndex);

    if (newLook)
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
        klangtheme::syncActivePaletteFromSlots();
        klangtheme::klangLookAndFeel().refreshColourScheme();
        return;
    }

    polytheme::applyPalette(themeIndex);
    klangtheme::syncActivePaletteFromSlots();
    klangtheme::klangLookAndFeel().refreshColourScheme();
}
