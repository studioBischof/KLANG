#pragma once

// Film theme LookAndFeel (KLANG and future Film-only products).
// Physically separate from the legacy V05 LookAndFeel: the shared runtime
// wiring lives in core/KlangLookAndFeelBody.inc, this header implements only
// the Film paint paths. The include path resolves "KlangLookAndFeel.h" to this
// file for klang_ui_film and to shared/legacy for schlag_ui.

#include <juce_gui_basics/juce_gui_basics.h>

#include <cmath>

#include "KlangTheme.h"
// Only for polytheme::MacroSixSlider (centre value in slider/rotary paint).
#include "UiTheme.h"

namespace klangtheme
{

struct Palette
{
    juce::Colour bg = color::bg::saturnBlack;
    juce::Colour topbar = color::surface::topbar;
    juce::Colour panel = color::surface::panel;
    juce::Colour controlWell = color::surface::controlWell;
    juce::Colour controlCap = color::surface::controlCap;
    juce::Colour hairline = color::border::hairline;
    juce::Colour capEdge = color::border::capEdge;
    juce::Colour bevelTop = color::border::bevelTop;
    juce::Colour wellInner = color::border::wellInner;
    juce::Colour dashed = color::border::dashed;
    juce::Colour textPrimary = color::text::primaryWhite;
    juce::Colour textLabel = color::text::labelGray;
    juce::Colour textMuted = color::text::mutedGray;
    juce::Colour tickScale = color::tick::scale;
    juce::Colour accentRed = color::accent::red;
    juce::Colour accentRedMuted = color::accent::redMuted;
    juce::Colour scopeBg = color::scope::bg;
    juce::Colour scopeGrid = color::scope::gridZero;
    juce::Colour scopeTrace = color::scope::trace;

    struct Segmented
    {
        juce::Colour bed = klangtheme::segmented::bed;
        juce::Colour inactiveFill = klangtheme::segmented::inactiveFill;
        juce::Colour inactiveBorder = klangtheme::segmented::inactiveBorder;
        juce::Colour inactiveText = klangtheme::segmented::inactiveText;
        juce::Colour activeFill = klangtheme::segmented::activeFill;
        juce::Colour activeBorder = klangtheme::segmented::activeBorder;
        juce::Colour activeText = klangtheme::segmented::activeText;
    } segmented;

    juce::Colour contactShadow = fader::contactShadow;
    juce::Colour knobPointer = color::text::primaryWhite;
    juce::Colour knobPointerDim = color::text::knobPointerDim;
    juce::Colour indicatorInk = color::indicator::ink;
    juce::Colour knobBodyBevel = knob::bodyBevel;
    juce::Colour rowHighlight = list::rowHighlight;
    juce::Colour overlay = color::surface::overlay;
    bool creamList = false;

    bool lightSurface() const { return false; }

    juce::Colour dropdownFill() const
    {
        return lightSurface() ? controlCap : controlWell;
    }

    juce::Colour overlayFill() const
    {
        return lightSurface() ? controlCap : overlay;
    }

    juce::Colour overlayOutline() const
    {
        return lightSurface()
                   ? textPrimary.withAlpha(dropdown::creamOutlineAlpha)
                   : dashed;
    }

    juce::Colour buttonFill() const { return segmented.inactiveFill; }
    juce::Colour buttonActiveFill() const { return segmented.activeFill; }

    juce::Colour buttonPressedFill() const
    {
        return film::whitePrimary().withAlpha(film::alpha::pressed);
    }
};

inline Palette& activePalette()
{
    static Palette palette;
    return palette;
}

// Shared Film framed-button background (single buttons/chips): square 1.0 px
// frame at 0.5 px inset, active 20 % fill, hover +8 %, pressed +16 % overlay.
inline void paintFilmFramedControlBackground(juce::Graphics& g,
                                             juce::Rectangle<float> bounds,
                                             bool active, bool highlighted,
                                             bool down,
                                             bool enabled = true)
{
    const auto& p = activePalette();
    g.setColour(active ? p.buttonActiveFill() : p.buttonFill());
    g.fillRect(bounds);

    if (highlighted && enabled && ! down)
    {
        g.setColour(film::whitePrimary().withAlpha(film::alpha::hover));
        g.fillRect(bounds);
    }

    g.setColour(active ? p.segmented.activeBorder
                       : p.segmented.inactiveBorder);
    g.drawRect(bounds.reduced(film::frame::inset), film::frame::thickness);

    if (down && enabled)
    {
        g.setColour(film::whitePrimary().withAlpha(film::alpha::pressed));
        g.fillRect(bounds);
    }
}

// Shared Film segmented-control cell background.
inline void paintFilmSegmentedCell(juce::Graphics& g,
                                   juce::Rectangle<float> bounds,
                                   bool active, bool highlighted, bool down,
                                   int segmentIndex, int segmentCount,
                                   bool vertical, bool enabled = true)
{
    const auto& p = activePalette();
    const bool pressed = down && enabled;
    g.setColour(pressed ? p.buttonPressedFill()
                        : (active ? p.buttonActiveFill() : p.buttonFill()));
    g.fillRect(bounds);

    if (highlighted && enabled && ! pressed)
    {
        g.setColour(film::whitePrimary().withAlpha(film::alpha::hover));
        g.fillRect(bounds);
    }

    g.setColour(active ? p.segmented.activeBorder
                       : p.segmented.inactiveBorder);
    const float t = film::frame::thickness;
    const bool last = segmentIndex >= segmentCount - 1;

    g.fillRect(bounds.getX(), bounds.getY(), bounds.getWidth(), t);
    g.fillRect(bounds.getX(), bounds.getBottom() - t, bounds.getWidth(), t);

    if (vertical)
    {
        g.fillRect(bounds.getX(), bounds.getY(), t, bounds.getHeight());
        g.fillRect(bounds.getRight() - t, bounds.getY(), t, bounds.getHeight());
    }
    else
    {
        g.fillRect(bounds.getX(), bounds.getY(), t, bounds.getHeight());

        if (last)
            g.fillRect(bounds.getRight() - t, bounds.getY(), t,
                       bounds.getHeight());
    }

    if (pressed)
    {
        g.setColour(film::whitePrimary().withAlpha(film::alpha::pressed));
        g.fillRect(bounds);
    }
}

inline void syncActivePaletteFromSlots()
{
    Palette palette;
    activePalette() = palette;
}

inline void applyPopupFamilyMask(juce::Component&) {}

class KlangLookAndFeel : public juce::LookAndFeel_V4
{
public:
#include "KlangLookAndFeelBody.inc"

    void fillTextEditorBackground(juce::Graphics& g, int width, int height,
                                  juce::TextEditor& editor) override
    {
        // Overlay dialogs can opt into the dark open-list fill for a
        // high-contrast white-on-charcoal input (MSEG save/rename prompt);
        // all other editors keep the standard sideWell fill.
        g.setColour((bool) editor.getProperties().getWithDefault(
                        "filmDarkTextEditor", false)
                        ? film::colour::openList
                        : film::colour::sideWell);
        g.fillRect(0, 0, width, height);
    }

    void drawTextEditorOutline(juce::Graphics& g, int width, int height,
                               juce::TextEditor& editor) override
    {
        const bool focused = editor.hasKeyboardFocus(true);
        g.setColour(focused ? film::whitePrimary()
                            : film::colour::sideHairline);
        g.drawRect(0, 0, width, height, 1);
    }

    void drawPopupMenuBackground(juce::Graphics& g, int width, int height) override
    {
        const auto bounds = juce::Rectangle<float>(
            0.0f, 0.0f, (float) width, (float) height);
        g.setColour(film::colour::openList);
        g.fillRect(bounds);
    }

    void drawPopupMenuItem(juce::Graphics& g, const juce::Rectangle<int>& area,
                           bool isSeparator, bool isActive, bool isHighlighted,
                           bool isTicked, bool hasSubMenu, const juce::String& text,
                           const juce::String& shortcutKeyText,
                           const juce::Drawable* icon,
                           const juce::Colour* textColourToUse) override

    {
        if (isSeparator)
        {
            auto r = area.reduced(5, 0);
            r.removeFromTop(juce::roundToInt(((float) r.getHeight() * 0.5f) - 0.5f));
            g.setColour(findColour(juce::PopupMenu::textColourId).withAlpha(0.3f));
            g.fillRect(r.removeFromTop(1));
            return;
        }

        auto textColour = (textColourToUse == nullptr
                               ? findColour(juce::PopupMenu::textColourId)
                               : *textColourToUse);

        if (isHighlighted && isActive)
        {
            g.setColour(findColour(juce::PopupMenu::highlightedBackgroundColourId));
            g.fillRect(area);
        }

        // Only the ticked/current entry gets the red bar and bold text. Its
        // text colour stays the normal popup text colour (like the KLANG
        // browser list); selected rows are never tinted red.
        auto r = area.reduced(1);
        r.reduce(juce::jmin(5, area.getWidth() / 20), 0);

        auto font = getPopupMenuFont();

        auto maxFontHeight = (float) r.getHeight() / 1.3f;

        if (font.getHeight() > maxFontHeight)
            font.setHeight(maxFontHeight);

        const float textHeight = popupMenuTextHeight > 0.0f
                                     ? popupMenuTextHeight
                                     : film::typography::minTextScale;
        font = klangfont::filmLabelFont(
            textHeight, isTicked,
            film::typography::trackingValue);

        g.setFont(font);

        auto iconArea = r.removeFromLeft(juce::roundToInt(maxFontHeight)).toFloat();

        if (icon != nullptr)
        {
            icon->drawWithin(g, iconArea,
                             juce::RectanglePlacement::centred
                                 | juce::RectanglePlacement::onlyReduceInSize,
                             1.0f);
            r.removeFromLeft(juce::roundToInt(maxFontHeight * 0.5f));
        }
        else if (isTicked)
        {
            // Vertical red bar flush with the left popup edge (same accent as
            // the selected row in the preset browser, instead of a tick); it
            // must not shift the text away from the normal row text position
            // used by all other items.
            constexpr float barW = 3.0f;
            const float barH = juce::jmin(18.0f, iconArea.getHeight() - 6.0f);
            g.setColour(film::whitePrimary());
            g.fillRoundedRectangle(
                juce::Rectangle<float>((float) area.getX(),
                                       iconArea.getCentreY() - barH * 0.5f,
                                       barW, barH),
                0.0f);
        }

        // Restore the normal popup text colour after the red tick bar (or
        // the icon draw) so the selected row stays white and bold, never red.
        g.setColour(textColour.withMultipliedAlpha(isActive ? 1.0f : 0.5f));

        if (hasSubMenu)
        {
            auto arrowH = 0.6f * getPopupMenuFont().getAscent();

            auto x = static_cast<float>(r.removeFromRight((int) arrowH).getX());
            auto halfH = static_cast<float>(r.getCentreY());

            juce::Path path;
            path.startNewSubPath(x, halfH - arrowH * 0.5f);
            path.lineTo(x + arrowH * 0.6f, halfH);
            path.lineTo(x, halfH + arrowH * 0.5f);

            g.strokePath(path, juce::PathStrokeType(2.0f));
        }

        r.removeFromRight(3);
        g.drawFittedText(text, r, juce::Justification::centredLeft, 1);

        if (shortcutKeyText.isNotEmpty())
        {
            auto f2 = font;
            f2.setHeight(f2.getHeight() * 0.75f);
            f2.setHorizontalScale(0.95f);
            g.setFont(f2);

            g.drawText(shortcutKeyText, r, juce::Justification::centredRight, true);
        }
    }

    void drawButtonBackground(juce::Graphics& g, juce::Button& button,
                              const juce::Colour& backgroundColour,
                              bool highlighted, bool down) override
    {
        const auto bounds = button.getLocalBounds().toFloat();
        const bool on = button.getToggleState();
        juce::ignoreUnused(backgroundColour);

        if ((bool) button.getProperties().getWithDefault(
                    "filmHeaderButton", false))
            {
                const bool arrowButton =
                    (int) button.getProperties().getWithDefault("filmArrow", 0)
                    != 0;
                // Disabled arrow buttons (e.g. REDO without redo history)
                // still get the hover wash; JUCE keeps `highlighted` false
                // for disabled buttons, so check the pointer directly.
                const bool hoveredNow =
                    highlighted
                    || (bool) button.getProperties().getWithDefault(
                        "filmHovered", false)
                    || (arrowButton && button.isMouseOver(true));

                // SAVE / SAVE AS: stage-button fill only while hovered/pressed.
                if ((bool) button.getProperties().getWithDefault(
                        "filmSaveButton", false)
                    && (highlighted || down) && button.isEnabled())
                {
                    g.setColour(film::colour::stageButtonActive);
                    g.fillRect(bounds);
                }

                // Title bar controls are frameless: hover/press only via a
                // fill highlight.
                if (down && button.isEnabled())
                {
                    g.setColour(film::whitePrimary().withAlpha(film::alpha::pressed));
                    g.fillRect(bounds);
                }
                else if (hoveredNow && button.isEnabled())
                {
                    g.setColour(film::whitePrimary().withAlpha(film::alpha::hover));
                    g.fillRect(bounds);
                }
                else if (arrowButton && hoveredNow)
                {
                    // Inactive/disabled history arrow: hover feedback stays,
                    // just the arrow ink remains dimmed.
                    g.setColour(film::whitePrimary().withAlpha(
                        film::alpha::hover));
                    g.fillRect(bounds);
                }

                return;
            }

            // Film framed controls: shared square frame (1.0 px inset 0.5),
            // active 20 % fill, hover +8 %, pressed +16 %.
            paintFilmFramedControlBackground(g, bounds, on, highlighted, down,
                                             button.isEnabled());
            return;
    }

    void drawButtonText(juce::Graphics& g, juce::TextButton& button,
                        bool isMouseOverButton, bool isButtonDown) override
    {
        const auto bounds = button.getLocalBounds().toFloat();
        const auto arrow = (int) button.getProperties().getWithDefault(
            "filmArrow", 0);

        if (arrow != 0)
        {
            const auto ink = button.isEnabled()
                                 ? film::whitePrimary()
                                       .withAlpha(isButtonDown ? 1.0f
                                                               : (isMouseOverButton
                                                                      ? 1.0f
                                                                      : 0.9f))
                                 : film::whitePrimary().withAlpha(
                                       film::state::disabledIcon);
            const auto c = bounds.getCentre();
            const float halfH = 4.6f;
            const float halfW = 3.5f;

            juce::Path triangle;

            if (arrow < 0)
            {
                triangle.startNewSubPath(c.x + halfW, c.y - halfH);
                triangle.lineTo(c.x - halfW, c.y);
                triangle.lineTo(c.x + halfW, c.y + halfH);
            }
            else
            {
                triangle.startNewSubPath(c.x - halfW, c.y - halfH);
                triangle.lineTo(c.x + halfW, c.y);
                triangle.lineTo(c.x - halfW, c.y + halfH);
            }

            triangle.closeSubPath();
            g.setColour(ink);
            g.fillPath(triangle);
            return;
        }

        const bool header = (bool) button.getProperties().getWithDefault(
            "filmHeaderButton", false);

        if (! header)
        {
            juce::LookAndFeel_V4::drawButtonText(g, button, isMouseOverButton,
                                                 isButtonDown);
            return;
        }

        const bool saveButton = (bool) button.getProperties().getWithDefault(
            "filmSaveButton", false);
        const auto font =
            saveButton
                ? klangfont::filmLabelFont(
                      klangtheme::film::typography::panelTitleScale,
                      true, 0.05f)
                : klangfont::filmLabelMediumFont(
                      klangtheme::film::typography::headerControlScale, 0.06f);
        g.setFont(font);
        g.setColour(film::whitePrimary().withAlpha(
            button.isEnabled() ? 0.92f : film::state::disabledTextMin));

        // Arrow buttons (undo/redo, steppers): filled triangle, no border.
        const int arrowDir = (int) button.getProperties()
                                 .getWithDefault("filmArrow", 0);

        if (arrowDir != 0)
        {
            const auto c = bounds.getCentre();
            const float halfH = juce::jmin(7.0f, bounds.getHeight() * 0.28f);
            const float halfW = halfH * 0.85f;
            const float dir = arrowDir < 0 ? -1.0f : 1.0f;
            juce::Path triangle;
            triangle.startNewSubPath(c.x + dir * halfW, c.y);
            triangle.lineTo(c.x - dir * halfW, c.y - halfH);
            triangle.lineTo(c.x - dir * halfW, c.y + halfH);
            triangle.closeSubPath();
            g.fillPath(triangle);
            return;
        }

        auto text = button.getButtonText().toUpperCase();
        g.drawFittedText(text, button.getLocalBounds().reduced(2, 0),
                         juce::Justification::centred, 1, 0.85f);
    }

    void drawComboBox(juce::Graphics& g, int width, int height, bool isButtonDown,
                      int, int, int, int, juce::ComboBox& box) override
    {
        juce::ignoreUnused(isButtonDown);
        const auto bounds = juce::Rectangle<int>(0, 0, width, height).toFloat();

            const bool preset = (bool) box.getProperties()
                                      .getWithDefault("filmPreset", false);
            const bool filmHovered =
                box.isMouseOver(true)
                || (bool) box.getProperties().getWithDefault(
                       "filmForceHover", false);
            const auto ink = film::whitePrimary();

            if (preset)
            {
                // Title bar preset: uppercase SemiBold. Fixed character cap
                // (presetTitleMaxChars = 20) plus pixel budget: longer titles
                // end with "..." instead of being hard-clipped; the full name
                // is shown by the hover tooltip (explanation anchor in the
                // editor).
                const auto font = klangfont::filmLabelFont(
                    klangtheme::film::typography::presetScale, true, 0.02f);
                auto text = box.getText().toUpperCase();
                const int maxChars =
                    film::listLayout::presetTitleMaxChars;

                if (text.length() > maxChars)
                    text = text.substring(0, maxChars) + "...";

                // No hover-arrow reserve any more: only a small right margin
                // keeps the text off the box edge (195 px at 217 px width).
                const float textBudget = juce::jmax(
                    8.0f,
                    bounds.getWidth() - (float) film::listLayout::presetTextInset
                        - 4.0f);
                juce::GlyphArrangement glyphs;
                glyphs.addCurtailedLineOfText(font, text, 0.0f, 0.0f,
                                              textBudget, true);
                const auto inkBox = glyphs.getBoundingBox(
                    0, glyphs.getNumGlyphs(), true);
                // Left-aligned at the preset field's inset; the wider
                // Prev/Next gap comes from the box position, and the curtailed
                // text still ends at the column-2 right edge.
                const float textX =
                    bounds.getX() + (float) film::listLayout::presetTextInset;
                const float textCentreY = bounds.getCentreY();
                const float textTop =
                    textCentreY - inkBox.getHeight() * 0.5f - inkBox.getY();

                g.setColour(ink);
                g.setFont(font);
                {
                    juce::Graphics::ScopedSaveState state(g);
                    g.addTransform(juce::AffineTransform::translation(
                        textX - inkBox.getX(), textTop));
                    glyphs.draw(g);
                }

                // Underline: 1.6 px (prototype value), snug under the
                // lettering, but never below the control bounds (the film
                // title row is 25 px high).
                const float underlineY = juce::jmin(
                    textTop + inkBox.getHeight() + 2.0f,
                    bounds.getBottom() - 2.6f);
                g.setColour(ink);
                g.fillRect(juce::Rectangle<float>(
                    textX, underlineY,
                    juce::jmax(1.0f, inkBox.getWidth()), 1.6f));

            if (filmHovered
                && ! (bool) box.getProperties().getWithDefault(
                    "filmPresetNoArrows", false))
            {
                const float arrowGap = 11.4f;
                const float halfW = 3.0f;
                const float halfH = 4.0f;

                    const auto drawArrow = [&](float cx, bool left)
                    {
                        const float dir = left ? -1.0f : 1.0f;
                        juce::Path p;
                        p.startNewSubPath(cx + dir * halfW, textCentreY);
                        p.lineTo(cx - dir * halfW, textCentreY - halfH);
                        p.lineTo(cx - dir * halfW, textCentreY + halfH);
                        p.closeSubPath();
                        g.setColour(ink.withAlpha(0.85f));
                        g.fillPath(p);
                    };

                    drawArrow(textX - arrowGap, true);
                    drawArrow(textX + inkBox.getWidth() + arrowGap, false);
                }

                return;
            }

            const bool titleDropdown =
                (bool) box.getProperties().getWithDefault(
                    "filmTitleDropdown", false);
            const bool titleValue =
                (bool) box.getProperties().getWithDefault(
                    "filmTitleValue", false);

            if (titleDropdown || titleValue)
            {
                // Section-header dropdowns (prototype): 16 px SemiBold,
                // tracking 0.08, uppercase, underline 1.6 px at bottom - 3 in
                // exact textwidth. Title dropdowns are left-aligned (text at
                // x = 16, leaving room for the hover triangle); title values
                // (oscillator model) are right-aligned ending 16 px from the
                // right edge. Hover triangles sit 8 px from the text.
                const auto font = klangfont::filmLabelFont(
                    klangtheme::film::typography::panelTitleScale, true,
                    klangtheme::film::typography::trackingTitle);
                const auto text = (titleValue
                                       ? klangtheme::film::modelField::title(
                                             box.getText(),
                                             (bool) box.getProperties()
                                                 .getWithDefault(
                                                     "filmModelPrefix", false))
                                       : box.getText())
                                      .toUpperCase();

                juce::GlyphArrangement glyphs;

                if (titleDropdown)
                {
                    // Closed section titles (e.g. filter type): same
                    // ~24-character budget as the preset dropdown, with
                    // "..." curtailing beyond it (and never past the
                    // control's own right triangle reserve).
                    const float budgetByBounds = juce::jmax(
                        8.0f,
                        bounds.getWidth()
                            - (float) film::listLayout::titleTextInset - 14.4f);
                    const float budget24 =
                        juce::GlyphArrangement::getStringWidth(
                            font, juce::String("2 MasterFX Lab Stereo Co"));
                    glyphs.addCurtailedLineOfText(
                        font, text, 0.0f, 0.0f,
                        juce::jmin(budgetByBounds, budget24), true);
                }
                else
                {
                    glyphs.addLineOfText(font, text, 0.0f, 0.0f);
                }
                const auto inkBox = glyphs.getBoundingBox(
                    0, glyphs.getNumGlyphs(), true);

                const float textEnd =
                    titleValue ? bounds.getRight()
                                      - (float) film::listLayout::titleTextInset
                               : bounds.getX()
                                     + (float) film::listLayout::titleTextInset
                                     + inkBox.getWidth();
                const float textX = titleValue
                                        ? textEnd - inkBox.getWidth()
                                        : bounds.getX()
                                              + (float) film::listLayout::titleTextInset;
                const float centreY = bounds.getCentreY();
                const float textTop =
                    centreY - inkBox.getHeight() * 0.5f - inkBox.getY();

                g.setColour(ink);
                g.setFont(font);
                {
                    juce::Graphics::ScopedSaveState state(g);
                    g.addTransform(juce::AffineTransform::translation(
                        textX - inkBox.getX(), textTop));
                    glyphs.draw(g);
                }

                g.fillRect(juce::Rectangle<float>(
                    textX, bounds.getBottom() - 3.0f,
                    juce::jmax(1.0f, inkBox.getWidth()), 1.6f));

                if (filmHovered)
                {
                    // All title dropdowns/values (filter type, OSC family,
                    // envelope titles, model): the two step triangles flank
                    // the current title text and step back/forward.
                    film::arrow::drawFlanking(g, textX, textEnd, centreY, ink);
                }

                return;
            }

            // Panel value dropdown: flat underlined text, no box, no chevron.
            // Text, underline and flanking hover arrows all derive from one
            // fitted glyph layout, so the underline matches the drawn ink
            // exactly and the arrows sit 8 px left/right of it.
            auto text = box.getText();

            if ((bool) box.getProperties().getWithDefault(
                    "filmValueUpperCase", false))
                text = text.toUpperCase();

            const bool valueSemiBold = (bool) box.getProperties().getWithDefault(
                "filmValueSemiBold", false);
            const auto font = klangfont::filmLabelFont(
                film::typography::minTextScale, valueSemiBold,
                film::typography::trackingValue);
            const float leftInset = (float) (int) box.getProperties()
                                            .getWithDefault(
                                                "filmTextLeftInset", 0);
            const bool rightAlign = (bool) box.getProperties().getWithDefault(
                "filmValueRightAlign", false);
            const bool noCondense = (bool) box.getProperties().getWithDefault(
                "filmValueNoCondense", false);
            const bool smallEllipsis = (bool) box.getProperties()
                                           .getWithDefault(
                                               "filmValueSmallEllipsis", false);
            auto glyphs = film::dropdown::layoutValueText(
                font, text, bounds, leftInset, rightAlign,
                noCondense ? 1.0f : film::dropdown::valueTextMinScale,
                smallEllipsis);
            const auto inkBox = glyphs.getBoundingBox(
                0, glyphs.getNumGlyphs(), true);

            g.setColour(box.findColour(juce::ComboBox::textColourId));
            glyphs.draw(g);

            g.setColour(ink.withAlpha(film::alpha::underline));
            g.fillRect(juce::Rectangle<float>(
                inkBox.getX(),
                bounds.getCentreY() + film::dropdown::valueUnderlineOffsetY,
                juce::jmax(1.0f, inkBox.getWidth()),
                film::dropdown::valueUnderlineThickness));

            if (filmHovered && box.getNumItems() > 1)
            {
                const float leftArrowShift = (float)
                    box.getProperties().getWithDefault("filmLeftArrowShift",
                                                       0.0f);

                if (leftArrowShift > 0.0f)
                {
                    film::arrow::drawTriangle(
                        g, inkBox.getX() - film::arrow::textGap
                               - leftArrowShift,
                        bounds.getCentreY(), true, ink);
                    film::arrow::drawTriangle(
                        g, inkBox.getRight() + film::arrow::textGap,
                        bounds.getCentreY(), false, ink);
                }
                else
                {
                    film::arrow::drawFlanking(g, inkBox.getX(),
                                              inkBox.getRight(),
                                              bounds.getCentreY(), ink);
                }
            }

            return;
    }

    void positionComboBoxText(juce::ComboBox& box, juce::Label& label) override
    {
        juce::ignoreUnused(box);
        label.setVisible(false);
    }

    juce::Font getTextButtonFont(juce::TextButton&, int) override
    {
        return klangfont::filmLabelMediumFont(film::typography::labelScale, 0.02f);
    }

    juce::Font getComboBoxFont(juce::ComboBox& box) override
    {
        if ((bool) box.getProperties().getWithDefault("filmPreset", false))
            return klangfont::filmLabelFont(
                klangtheme::film::typography::presetScale, true, 0.02f);

        return klangfont::filmLabelFont(film::typography::minTextScale, false,
                                        film::typography::trackingValue);
    }

    void getIdealPopupMenuItemSize(const juce::String& text,
                                   const bool isSeparator,
                                   int standardMenuItemHeight,
                                   int& idealWidth, int& idealHeight) override
    {
        juce::LookAndFeel_V4::getIdealPopupMenuItemSize(
            text, isSeparator, standardMenuItemHeight, idealWidth, idealHeight);

        if (! isSeparator && popupMenuTextHeight > 0.0f
            && standardMenuItemHeight <= 0)
        {
            const auto font = getPopupMenuFont();
            idealHeight = juce::roundToInt(font.getHeight() * 1.55f);
            idealWidth = juce::GlyphArrangement::getStringWidthInt(font, text)
                         + idealHeight * 2;
        }
    }

    juce::Font getPopupMenuFont() override
    {
        const float textHeight = popupMenuTextHeight > 0.0f
                                     ? popupMenuTextHeight
                                     : film::typography::minTextScale;
        return klangfont::filmLabelFont(textHeight, false,
                                        film::typography::trackingValue);
    }

    void drawLinearSlider(juce::Graphics& g, int x, int y, int width, int height,
                          float sliderPos, float minSliderPos, float maxSliderPos,
                          juce::Slider::SliderStyle style, juce::Slider& slider) override
    {
        if (style != juce::Slider::LinearHorizontal
            && style != juce::Slider::LinearVertical)
        {
            juce::LookAndFeel_V4::drawLinearSlider(g, x, y, width, height, sliderPos,
                                                   minSliderPos, maxSliderPos, style,
                                                   slider);
            return;
        }

        // Film: flat square slider. 3 px dark groove, off-white fill and
            // a rectangular off-white thumb; no rounding, ticks or shadows.
            juce::ignoreUnused(minSliderPos, maxSliderPos);
            const auto bounds = juce::Rectangle<float>(
                (float) x, (float) y, (float) width, (float) height);

            if (bounds.getWidth() <= 0.0f || bounds.getHeight() <= 0.0f)
                return;

            bool bipolar = false;
            float centreValue = 0.0f;

            if (auto* macroSlider = dynamic_cast<polytheme::MacroSixSlider*>(&slider))
            {
                bipolar = macroSlider->showsZeroCentre()
                          && ! macroSlider->showsZeroMarkerOnly();
                centreValue = (float) macroSlider->getCentreValue();
            }

            const bool onDark = (bool) slider.getProperties()
                                      .getWithDefault("filmOnDark", false);
            const float trackThickness = 3.0f;
            const auto trackColour = film::colour::track;
            const auto fillColour = film::whitePrimary();
            const auto thumbColour = film::whitePrimary();

            if (style == juce::Slider::LinearHorizontal)
            {
                const float centreY = bounds.getCentreY();
                const auto track = juce::Rectangle<float>(
                    bounds.getX(), centreY - trackThickness * 0.5f,
                    bounds.getWidth(), trackThickness);
                g.setColour(onDark ? juce::Colours::white.withAlpha(0.28f)
                                   : trackColour);
                g.fillRect(track);

                // Title bar master volume: a single 0-dB marker at 80 %,
                // no scale ticks (prototype design rules).
                if ((bool) slider.getProperties().getWithDefault(
                        "filmHeaderSlider", false))
                {
                    const int maxP = slider.getMaximum();
                    const int minP = slider.getMinimum();
                    if (maxP > minP)
                    {
                        const float zeroNorm =
                            juce::jlimit(0.0f, 1.0f, (0.0f - (float) minP)
                                                        / (float) (maxP - minP));
                        const float markerX =
                            track.getX() + zeroNorm * track.getWidth();
                        // Through-going 0 dB line: centred on the track and
                        // protruding equally above and below the 4 x 16 thumb
                        // (drawn before the thumb, so the thumb covers the
                        // middle when it sits at 0 dB).
                        const float thumbHForMarker =
                            juce::jmin(16.0f, bounds.getHeight());
                        const float markerH = thumbHForMarker + 12.0f;
                        g.setColour(film::whitePrimary().withAlpha(0.75f));
                        g.fillRect(markerX - 0.75f,
                                   centreY - markerH * 0.5f, 1.5f, markerH);
                    }
                }

                const float valueX = juce::jlimit(track.getX(), track.getRight(),
                                                  sliderPos);
                float fillFrom = track.getX();

                if (bipolar)
                    fillFrom = juce::jlimit(track.getX(), track.getRight(),
                                            slider.getPositionOfValue(centreValue));

                g.setColour(fillColour);
                g.fillRect(juce::Rectangle<float>(
                    juce::jmin(fillFrom, valueX), track.getY(),
                    std::abs(valueX - fillFrom), track.getHeight()));

                const float thumbW = 4.0f;
                const float thumbH = juce::jmin(16.0f, bounds.getHeight());
                // Full-width tracks reach the component edges; keep the
                // thumb inside the track so its full width stays visible at
                // the minimum and maximum instead of being clipped in half.
                float thumbX = valueX - thumbW * 0.5f;

                if ((bool) slider.getProperties()["polyFullTrack"]
                    && track.getWidth() >= thumbW)
                    thumbX = juce::jlimit(track.getX(),
                                          track.getRight() - thumbW, thumbX);

                g.setColour(thumbColour);
                g.fillRect(juce::Rectangle<float>(thumbX,
                                                  centreY - thumbH * 0.5f,
                                                  thumbW, thumbH));
                return;
            }

            // Vertical (envelope/sequencer faders).
            const float centreX = bounds.getCentreX();
            const auto track = juce::Rectangle<float>(
                centreX - trackThickness * 0.5f, bounds.getY(),
                trackThickness, bounds.getHeight());
            g.setColour(trackColour);
            g.fillRect(track);

            const float valueY = juce::jlimit(track.getY(), track.getBottom(),
                                              sliderPos);
            float fillFrom = track.getBottom();

            if (bipolar)
                fillFrom = juce::jlimit(track.getY(), track.getBottom(),
                                        slider.getPositionOfValue(centreValue));

            g.setColour(fillColour);
            g.fillRect(juce::Rectangle<float>(
                track.getX(), juce::jmin(fillFrom, valueY), track.getWidth(),
                std::abs(fillFrom - valueY)));

            const float thumbW = juce::jmin(18.0f, bounds.getWidth());
            const float thumbH = 4.0f;
            g.setColour(thumbColour);
            g.fillRect(juce::Rectangle<float>(thumbW, thumbH)
                           .withCentre({ centreX, valueY }));
            return;
    }

    void drawRotarySlider(juce::Graphics& g, int x, int y, int width, int height,
                          float sliderPosProportional, float rotaryStartAngle,
                          float rotaryEndAngle, juce::Slider& slider) override
    {
        const auto bounds = juce::Rectangle<int>(x, y, width, height).toFloat();

        const bool centreReadout =
            (bool) slider.getProperties()["klangCentreReadout"]
            || (bool) slider.getProperties()["polyCentreValue"];
        const bool volumeRing = (bool) slider.getProperties()["klangVolumeRing"];
        const bool knobHighlight = (bool) slider.getProperties()["polyKnobHighlight"];
        const bool hasSatRing = slider.getProperties().contains("polySatStart");
        const bool compactRotary =
            (bool) slider.getProperties()["klangCompactRotary"];

        // Optional non-linear visual mapping so a specific anchor value (the
        // parameter default, e.g. VOICES = 12) sits exactly at the rotary's
        // top centre instead of the arithmetic midpoint of min..max.
        if (slider.getProperties().contains("klangRotaryAnchorValue"))
        {
            const float anchor =
                (float) slider.getProperties()["klangRotaryAnchorValue"];
            const float minV = (float) slider.getMinimum();
            const float maxV = (float) slider.getMaximum();

            if (anchor > minV && anchor < maxV && maxV > minV)
            {
                const float v = minV
                                + sliderPosProportional * (maxV - minV);
                sliderPosProportional =
                    v <= anchor
                        ? 0.5f * (v - minV) / (anchor - minV)
                        : 0.5f + 0.5f * (v - anchor) / (maxV - anchor);
            }
        }

        // Inset the knob inside its bounds so recess + contact shadow stay
        // fully inside (diameter = min - 6, recess = min - 2, shadow bottom
        // touches the component bottom edge). The volume knob needs extra room
        // for the outer ring; a saturation ring adds just enough for its arc.
        // The compact header mix knob keeps the white bar's 4 px top/bottom gap.
        const float padding = volumeRing
            ? 8.0f
            : (compactRotary
                   ? knob::outerRingMax + knob::headerMixBarGap
                   : (knob::outerRingMax + 1.0f
                      + (hasSatRing ? knob::outerRingGap + 1.0f : 0.0f)));
        const float available = juce::jmin(bounds.getWidth(), bounds.getHeight())
                                - 2.0f * padding;
        // Never exceed the component bounds: recess + contact shadow stay
        // fully visible even on small knobs (no forced minimum overshoot).
        float standardDiameter =
            (float) slider.getProperties()["klangStandardRotaryDiameter"];

        if (slider.getProperties().contains(
                "klangFilmStandardRotaryDiameter"))
            standardDiameter = (float) slider.getProperties()
                                    ["klangFilmStandardRotaryDiameter"];
        float diameter = juce::jmax(1.0f, available);

        if (standardDiameter > 0.0f)
            diameter = juce::jmin(diameter, standardDiameter);
        if (diameter <= 0.0f)
            return;

        const auto centre = bounds.getCentre();
        const auto circle = juce::Rectangle<float>(diameter, diameter).withCentre(centre);
        const float radius = juce::jmax(0.0f, diameter * 0.5f - knob::outerRingMax);
            if (compactRotary)
                diameter = juce::jmax(
                    1.0f, juce::jmin(bounds.getWidth(), bounds.getHeight())
                              - 3.0f);

            // Film knob: thin white rim (clipped at the 270/288-degree sweep
            // base), thick value arc from start/centre, capsule marker and no
            // body fill, gradient or shadow.
            const float R = diameter * 0.5f - 0.5f;
            const float angle = rotaryStartAngle
                                + sliderPosProportional
                                      * (rotaryEndAngle - rotaryStartAngle);
            const bool bipolar =
                [&slider]()
                {
                    if (auto* macro =
                            dynamic_cast<polytheme::MacroSixSlider*>(&slider))
                        return macro->showsZeroCentre()
                               && ! macro->showsZeroMarkerOnly();
                    return false;
                }();
            const float fillA = bipolar ? juce::jmin(rotaryStartAngle
                                                         + 0.5f * (rotaryEndAngle
                                                                   - rotaryStartAngle),
                                                     angle)
                                        : rotaryStartAngle;
            const float fillB = bipolar ? juce::jmax(rotaryStartAngle
                                                         + 0.5f * (rotaryEndAngle
                                                                   - rotaryStartAngle),
                                                     angle)
                                        : angle;

            {
                const auto ink = film::whitePrimary();
                const bool atZero = std::abs(sliderPosProportional) <= 1.0e-4f;

                // Stroke widths at prototype values: section knobs use
                // rim 1.5 / arc 3.2 / marker 2.4; the compact header mix
                // knob (Ø 20) mirrors the prototype title-bar knob
                // (rim 1.5 / arc 3.0 / marker 2.3).
                const float rimW = 1.5f;
                const float arcW = compactRotary ? 3.0f : 3.2f;
                const float markerW = compactRotary ? 2.3f : 2.4f;

                // Rim and value arc as annular sectors: the ends are
                // radial faces aligned with the sweep/value angle (no
                // horizontal clip cut at the sweep ends).
                const auto annularSector = [&centre](float a0, float a1,
                                                     float rOuter, float rInner)
                {
                    const int steps = juce::jmax(
                        2, (int) std::ceil(std::abs(a1 - a0)
                                           / (juce::MathConstants<float>::pi / 48.0f)));
                    juce::Path p;

                    for (int i = 0; i <= steps; ++i)
                    {
                        const float a = a0 + (a1 - a0) * (float) i / (float) steps;
                        const juce::Point<float> q(
                            centre.x + std::sin(a) * rOuter,
                            centre.y - std::cos(a) * rOuter);
                        if (i == 0)
                            p.startNewSubPath(q);
                        else
                            p.lineTo(q);
                    }

                    for (int i = steps; i >= 0; --i)
                    {
                        const float a = a0 + (a1 - a0) * (float) i / (float) steps;
                        p.lineTo(centre.x + std::sin(a) * rInner,
                                 centre.y - std::cos(a) * rInner);
                    }

                    p.closeSubPath();
                    return p;
                };

                g.setColour(ink.withAlpha(0.62f));
                g.fillPath(annularSector(rotaryStartAngle, rotaryEndAngle,
                                         R + rimW * 0.5f, R - rimW * 0.5f));

                if (std::abs(fillB - fillA) > 0.01f)
                {
                    g.setColour(ink);
                    g.fillPath(annularSector(fillA, fillB,
                                             R + arcW * 0.5f, R - arcW * 0.5f));
                }

                // Capsule marker near the rim. Centre-readout knobs use a
                // shorter marker but keep the same distance to the outer rim
                // as the other Film knobs; their inner end reaches 2 px
                // further in so the short bar stays readable.
                const float markerInner =
                    centreReadout ? R * 0.72f - 3.0f : R * 0.48f - 1.0f;
                const float markerOuter = R * 0.84f - 1.0f;
                const juce::Point<float> dir(std::sin(angle), -std::cos(angle));
                const juce::Point<float> from = centre + dir * markerInner;
                const juce::Point<float> to = centre + dir * markerOuter;
                juce::Path marker;
                marker.startNewSubPath(from);
                marker.lineTo(to);
                g.setColour(ink.withAlpha(atZero ? 0.55f : 1.0f));
                g.strokePath(marker, juce::PathStrokeType(
                                          markerW, juce::PathStrokeType::curved,
                                          juce::PathStrokeType::rounded));
            }

            // Optional outer arcs (volume / saturation rings) in flat white.
            // Prototype: a clearly thicker ring, pulled a quarter closer to
            // the knob arc (8.5 px -> 6.4 px centre offset).
            constexpr float ringStroke = 3.2f;
            const float ringR = R + 6.4f;
            const auto drawRing = [&](float t0, float t1, bool fade)
            {
                const float a0 = rotaryStartAngle
                                 + t0 * (rotaryEndAngle - rotaryStartAngle);
                const float a1 = rotaryStartAngle
                                 + t1 * (rotaryEndAngle - rotaryStartAngle);
                const int steps = juce::jmax(
                    2, (int) std::ceil(std::abs(a1 - a0)
                                       / (juce::MathConstants<float>::pi
                                          / 48.0f)));
                juce::Path p;
                for (int i = 0; i <= steps; ++i)
                {
                    const float a = a0 + (a1 - a0) * (float) i / (float) steps;
                    const juce::Point<float> q(
                        centre.x + std::sin(a) * ringR,
                        centre.y - std::cos(a) * ringR);
                    if (i == 0)
                        p.startNewSubPath(q);
                    else
                        p.lineTo(q);
                }
                if (! fade)
                {
                    g.setColour(film::whitePrimary());
                    g.strokePath(p, juce::PathStrokeType(ringStroke));
                }
                else
                {
                    // Fade in from transparent at the start position.
                    const auto ink = film::whitePrimary();
                    for (int i = 0; i < steps; ++i)
                    {
                        const float p0 = (float) i / (float) steps;
                        const float p1 = (float) (i + 1) / (float) steps;
                        const float aa = a0 + (a1 - a0) * p0;
                        const float ab = a0 + (a1 - a0) * p1;
                        const juce::Point<float> q0(
                            centre.x + std::sin(aa) * ringR,
                            centre.y - std::cos(aa) * ringR);
                        const juce::Point<float> q1(
                            centre.x + std::sin(ab) * ringR,
                            centre.y - std::cos(ab) * ringR);
                        g.setColour(ink.withAlpha((p0 + p1) * 0.5f));
                        g.drawLine(juce::Line<float>(q0, q1), ringStroke);
                    }
                }
            };

            if (volumeRing)
            {
                // Fixed arc from centre position (12 o'clock) to maximum.
                drawRing(0.5f, 1.0f, true);
            }

            if (hasSatRing)
            {
                const auto startValue =
                    (float) slider.getProperties()["polySatStart"];
                const float minV = (float) slider.getMinimum();
                const float maxV = (float) slider.getMaximum();
                if (maxV > minV)
                {
                    const float t0 = juce::jlimit(0.0f, 1.0f,
                                                  (startValue - minV)
                                                      / (maxV - minV));
                    drawRing(t0, 1.0f, true);
                }
            }
            return;
    }

};

inline KlangLookAndFeel& klangLookAndFeel()
{
    static KlangLookAndFeel lookAndFeel;
    return lookAndFeel;
}

} // namespace klangtheme
