#pragma once

// Film family theme wiring (KLANG and future Film-only products).
// Included by shared/core/PluginLookAndFeel.h after the shared runtime state.

inline bool themeUsesNewLook(int themeIndex)
{
    juce::ignoreUnused(themeIndex);
    return true;
}

inline bool themeUsesFilmTheme(int themeIndex)
{
    juce::ignoreUnused(themeIndex);
    return true;
}

inline bool editorUsesNewTheme()
{
    return true;
}

inline bool editorUsesFilmTheme()
{
    return true;
}

inline void applyEditorPalette(int themeIndex)
{
    editorNewLookActive() = true;
    editorFilmActive() = true;
    klangfont::filmFontActive() = true;
    klangtheme::resetColours(themeIndex);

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
    syncActivePaletteFromSlots();
    klangLookAndFeel().refreshColourScheme();
}
