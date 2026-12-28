#pragma once

// Runtime LookAndFeel wiring shared by the editor and the headless renderer.
// The theme-family hooks (themeUsesNewLook, themeUsesFilmTheme,
// editorUsesNewTheme, editorUsesFilmTheme, applyEditorPalette) come from the
// active family header (film/PluginLookAndFeelFamily.h or
// legacy/PluginLookAndFeelFamily.h) through the include path, so each product
// compiles only its own family's palette/theme code.

#include "UiTheme.h"
#include "KlangLookAndFeel.h"

// True while the editor is showing the V05 look (legacy family) or Film.
inline bool& editorNewLookActive()
{
    static bool active = false;
    return active;
}

// True while the Film family is active.
inline bool& editorFilmActive()
{
    static bool active = false;
    return active;
}

#include "PluginLookAndFeelFamily.h"

inline juce::LookAndFeel_V4& editorLookAndFeel()
{
    if (editorUsesNewTheme())
        return klangtheme::klangLookAndFeel();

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
