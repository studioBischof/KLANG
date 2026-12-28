#pragma once

// Minimal LookAndFeel draft for the V05 "Matte Hardware / Sony Esprit" surface.
// It reads only slots from KlangTheme.h — no juce::Colour literals and no raw
// geometry. This is the single place where slot values turn into JUCE painting
// behaviour; components stay literal-free by asking the look-and-feel.

#include <juce_gui_basics/juce_gui_basics.h>

#include <cmath>

#include "KlangTheme.h"
// Only for polytheme::MacroSixSlider (zero-centre marker / thumb width /
// centre value in drawLinearSlider); no polytheme colours are used here.
#include "UiTheme.h"

namespace klangtheme
{

// Clips the rendered popup-menu window image to the dropdown corner radius so
// full-bleed rows (first/last row touching the window edge) still end in clean
// rounded corners.
class PopupMenuRoundMask : public juce::ImageEffectFilter
{
public:
    void applyEffect(juce::Image& sourceImage, juce::Graphics& destContext,
                     float scaleFactor, float alpha) override
    {
        const int w = sourceImage.getWidth();
        const int h = sourceImage.getHeight();

        if (w > 0 && h > 0)
        {
            juce::Image mask(juce::Image::ARGB, w, h, true);
            {
                juce::Graphics mg(mask);
                mg.setColour(juce::Colours::white);
                mg.fillRoundedRectangle(0.0f, 0.0f, (float) w, (float) h,
                                        geometry::radiusControl * scaleFactor);
            }

            juce::Image::BitmapData srcData(sourceImage,
                                            juce::Image::BitmapData::readWrite);
            juce::Image::BitmapData maskData(mask,
                                             juce::Image::BitmapData::readOnly);

            for (int y = 0; y < h; ++y)
            {
                for (int x = 0; x < w; ++x)
                {
                    const auto* maskPixel =
                        reinterpret_cast<const juce::PixelARGB*>(
                            maskData.getPixelPointer(x, y));
                    const auto maskAlpha = maskPixel->getAlpha();

                    if (maskAlpha < 255)
                    {
                        auto* pixel =
                            reinterpret_cast<juce::PixelARGB*>(
                                srcData.getPixelPointer(x, y));
                        pixel->multiplyAlpha((int) maskAlpha);
                    }
                }
            }
        }

        destContext.setOpacity(alpha);
        destContext.drawImageAt(sourceImage, 0, 0);
    }
};

// Runtime colour palette. Default-constructed from the static V05 Dark slots
// (so the plugin is pixel-identical until someone changes it); the isolated
// design preview switches the active palette to test light variants.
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
    bool creamList = creamBase;

    bool lightSurface() const
    {
        return ! filmBase
               && (creamList || panel.getPerceivedBrightness() > 0.5f);
    }

    // Closed dropdown control surface: Dark = recessed well, Cream = lighter
    // control cap (#F6F4EF).
    juce::Colour dropdownFill() const
    {
        return lightSurface() ? controlCap : controlWell;
    }

    // Open dropdown/overlay sheet: Cream = light sheet (#F6F4EF), Dark =
    // #1A1E21 (a tick above panelSurface).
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

    // Button faces: inactive/idle = recessed fill, active = lighter fill.
    juce::Colour buttonFill() const
    {
        return segmented.inactiveFill;
    }

    juce::Colour buttonActiveFill() const
    {
        return segmented.activeFill;
    }

    juce::Colour buttonPressedFill() const
    {
        if (filmBase)
            return film::whitePrimary().withAlpha(film::alpha::pressed);

        return controlWell.withMultipliedBrightness(1.02f);
    }
};

inline Palette& activePalette()
{
    static Palette palette;
    return palette;
}

// Shared Film framed-button background (single buttons/chips): square 1.0 px
// frame at 0.5 px inset, active 20 % fill, hover +8 %, pressed +16 % overlay.
// Used by the LookAndFeel and by custom buttons that paint themselves.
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

// Shared Film segmented-control cell background: same fill/alpha rules as the
// framed button, with one uniform frame around the group (single divider
// between adjacent cells instead of doubled cell borders).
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

// Rebuilds the runtime palette from the current klangtheme colour slots.
// The plugin's user styling writes those slots; the standalone preview can
// still override activePalette() directly for its palette variants.
inline void syncActivePaletteFromSlots()
{
    Palette palette;
    activePalette() = palette;
}

class KlangLookAndFeel : public juce::LookAndFeel_V4
{
public:
    KlangLookAndFeel()
    {
        refreshColourScheme();
    }

    juce::MouseCursor getMouseCursorFor(juce::Component& component) override
    {
        return polyui::interaction::resolveCursor(component);
    }

    // Re-applies the JUCE colour IDs used by the native widgets/menus from the
    // active runtime palette (preview can switch it; plugin default = V05 Dark).
    void applyPaletteColours()
    {
        const auto& p = activePalette();

        setColour(juce::TextButton::buttonColourId, p.buttonFill());
        setColour(juce::TextButton::buttonOnColourId, p.buttonActiveFill());
        setColour(juce::TextButton::textColourOffId, p.segmented.inactiveText);
        setColour(juce::TextButton::textColourOnId, p.segmented.activeText);

        setColour(juce::ComboBox::backgroundColourId, p.dropdownFill());
        setColour(juce::ComboBox::textColourId, p.textPrimary);
        setColour(juce::ComboBox::outlineColourId, p.hairline);
        setColour(juce::ComboBox::arrowColourId, p.textLabel);

        setColour(juce::Slider::backgroundColourId, p.hairline);
        setColour(juce::Slider::trackColourId, p.segmented.activeFill);
        setColour(juce::Slider::thumbColourId, p.knobPointer);
        setColour(juce::Slider::textBoxTextColourId, p.textPrimary);
        setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        setColour(juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);

        setColour(juce::Label::textColourId, p.textPrimary);

        // Dropdown lists use the open overlay sheet (Cream: light sheet, Dark:
        // #1A1E21 a tick above panelSurface).
        setColour(juce::PopupMenu::backgroundColourId, p.overlayFill());
        setColour(juce::PopupMenu::textColourId, p.textPrimary);
        setColour(juce::PopupMenu::highlightedBackgroundColourId, p.rowHighlight);
        setColour(juce::PopupMenu::highlightedTextColourId, p.textPrimary);
    }

    void refreshColourScheme() { applyPaletteColours(); }

    // V05 text fields: rounded recessed well with hairline (focus: activeBorder).
    void fillTextEditorBackground(juce::Graphics& g, int width, int height,
                                  juce::TextEditor&) override
    {
        if (filmBase)
        {
            g.setColour(film::colour::sideWell);
            g.fillRect(0, 0, width, height);
            return;
        }

        g.setColour(activePalette().controlWell);
        g.fillRoundedRectangle(juce::Rectangle<int>(0, 0, width, height).toFloat(),
                               geometry::radiusControl);
    }

    void drawTextEditorOutline(juce::Graphics& g, int width, int height,
                               juce::TextEditor& editor) override
    {
        const bool focused = editor.hasKeyboardFocus(true);

        if (filmBase)
        {
            g.setColour(focused ? film::whitePrimary()
                                : film::colour::sideHairline);
            g.drawRect(0, 0, width, height, 1);
            return;
        }

        g.setColour(focused ? activePalette().segmented.activeBorder : activePalette().hairline);
        g.drawRoundedRectangle(
            juce::Rectangle<int>(0, 0, width, height).toFloat().reduced(0.5f),
            geometry::radiusControl, geometry::strokeHairline);
    }

    // Popup menus open with the overlay sheet surface and contour: rounded
    // corners, radiusControl (Cream ink contour, Dark hairline).
    void drawPopupMenuBackground(juce::Graphics& g, int width, int height) override
    {
        const auto bounds = juce::Rectangle<float>(
            0.0f, 0.0f, (float) width, (float) height);

        if (filmBase)
        {
            // Film: flat dark sheet, no outline (design rules: open lists have
            // no border).
            g.setColour(film::colour::openList);
            g.fillRect(bounds);
            return;
        }

        g.setColour(findColour(juce::PopupMenu::backgroundColourId));
        g.fillRoundedRectangle(bounds, geometry::radiusControl);
        g.setColour(activePalette().overlayOutline());
        g.drawRoundedRectangle(bounds.reduced(0.5f), geometry::radiusControl,
                               geometry::strokeHairline);
    }

    // Keep the popup window non-opaque so the rounded corners stay transparent
    // and the square window edges do not show around the rounded background.
    // The mask effect clips every pixel of the window (including highlighted
    // rows) to the dropdown corner radius.
    void preparePopupMenuWindow(juce::Component& menuWindow) override
    {
        menuWindow.setOpaque(false);
        menuWindow.setComponentEffect(filmBase ? nullptr : &popupMask());

        // Trim any leftover empty strip below the last row so the last row ends
        // flush with the bottom edge of the menu (the top row already starts at
        // the top edge with border size 0).
        int childBottom = 0;

        for (auto* child : menuWindow.getChildren())
            childBottom = juce::jmax(childBottom, child->getBottom());

        if (childBottom > 1 && childBottom <= menuWindow.getHeight())
            menuWindow.setSize(menuWindow.getWidth(), childBottom);

        // Open dropdown lists are clickable rows: hand cursor on every enabled
        // item, section separators stay normal.
        for (auto* child : menuWindow.getChildren())
            if (child != nullptr && child->isEnabled())
                child->setMouseCursor(juce::MouseCursor::PointingHandCursor);
    }

    static PopupMenuRoundMask& popupMask()
    {
        static PopupMenuRoundMask mask;
        return mask;
    }

    // No extra padding above/below the rows: the first and last row reach the
    // top and bottom window edge (corners are rounded by the window mask).
    int getPopupMenuBorderSize() override
    {
        return 0;
    }

    // Full-bleed highlighted rows.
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

        if (filmBase)
        {
            const float textHeight = popupMenuTextHeight > 0.0f
                                         ? popupMenuTextHeight
                                         : film::typography::minTextScale;
            font = klangfont::filmLabelFont(
                textHeight, isTicked,
                film::typography::trackingValue);
        }
        else if (isTicked)
            font = font.boldened();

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
            g.setColour(filmBase ? film::whitePrimary()
                                 : activePalette().accentRed);
            g.fillRoundedRectangle(
                juce::Rectangle<float>((float) area.getX(),
                                       iconArea.getCentreY() - barH * 0.5f,
                                       barW, barH),
                filmBase ? 0.0f : 1.0f);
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

    // Segmented button cells: clear contrast + border difference between the
    // active and inactive states (risk.2). The active cell gets a filled,
    // lighter cap and a brighter border with a top bevel; the inactive cell
    // keeps the recessed well with only the hairline.
    void drawButtonBackground(juce::Graphics& g, juce::Button& button,
                              const juce::Colour& backgroundColour,
                              bool highlighted, bool down) override
    {
        const auto bounds = button.getLocalBounds().toFloat();
        const bool on = button.getToggleState();
        juce::ignoreUnused(backgroundColour);

        if (filmBase)
        {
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

        const auto fill   = on ? activePalette().buttonActiveFill() : activePalette().buttonFill();
        const auto border = on ? activePalette().segmented.activeBorder : activePalette().segmented.inactiveBorder;

        g.setColour(fill);
        g.fillRoundedRectangle(bounds, geometry::radiusControl);
        g.setColour(border);
        g.drawRoundedRectangle(bounds.reduced(0.5f), geometry::radiusControl,
                               geometry::strokeHairline);

        if (on && ! filmBase)
        {
            // Top bevel: subtle hardware light edge (V05 only; Film is flat).
            g.setColour(activePalette().bevelTop);
            g.drawHorizontalLine((int)std::round(bounds.getY()) + 1,
                                 bounds.getX() + 1.0f, bounds.getRight() - 1.0f);
        }

        if (down)
        {
            // Pressed feedback: Dark brightens the well slightly, Cream flips
            // to the darker well (#D8D4CC); no bevel.
            g.setColour(activePalette().buttonPressedFill());
            g.fillRoundedRectangle(bounds, geometry::radiusControl);
        }
    }

    // Film title bar: frameless text buttons (uppercase IBM Plex Medium) and
    // filled triangular arrow buttons for undo/redo/preset navigation.
    void drawButtonText(juce::Graphics& g, juce::TextButton& button,
                        bool isMouseOverButton, bool isButtonDown) override
    {
        if (! filmBase)
        {
            juce::LookAndFeel_V4::drawButtonText(g, button, isMouseOverButton,
                                                 isButtonDown);
            return;
        }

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
                                 : film::whitePrimary().withAlpha(0.32f);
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
            button.isEnabled() ? 0.92f : 0.38f));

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

    // Dropdown: recessed well, hairline border, right-hand chevron indicator.
    // Both variants in the preview share this look; the popup menu uses the
    // same dark theme via the LookAndFeel colour scheme.
    void drawComboBox(juce::Graphics& g, int width, int height, bool isButtonDown,
                      int, int, int, int, juce::ComboBox& box) override
    {
        juce::ignoreUnused(isButtonDown);
        const auto bounds = juce::Rectangle<int>(0, 0, width, height).toFloat();

        if (filmBase)
        {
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
            auto glyphs = film::dropdown::layoutValueText(
                font, text, bounds, leftInset, rightAlign,
                noCondense ? 1.0f : film::dropdown::valueTextMinScale);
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

        g.setColour(activePalette().dropdownFill());
        g.fillRoundedRectangle(bounds, geometry::radiusControl);
        g.setColour(activePalette().hairline);
        g.drawRoundedRectangle(bounds.reduced(0.5f), geometry::radiusControl,
                               geometry::strokeHairline);

        const float cx = (float) width - 14.0f;
        const float cy = bounds.getCentreY();
        juce::Path arrow;
        arrow.startNewSubPath(cx - 4.0f, cy - 2.0f);
        arrow.lineTo(cx, cy + 2.0f);
        arrow.lineTo(cx + 4.0f, cy - 2.0f);

        g.setColour(box.findColour(juce::ComboBox::arrowColourId));
        g.strokePath(arrow, juce::PathStrokeType(knob::pointerThickness,
                                                 juce::PathStrokeType::curved,
                                                 juce::PathStrokeType::rounded));
    }

    void positionComboBoxText(juce::ComboBox& box, juce::Label& label) override
    {
        if (filmBase)
        {
            // Every Film dropdown (title, value, preset) is painted directly
            // by drawComboBox from one glyph/underline/arrow geometry; the
            // JUCE label must never draw a second copy (and its default
            // border is not part of the Film text insets).
            label.setVisible(false);
            return;
        }

        label.setVisible(true);
        label.setBounds(8, 1, box.getWidth() - 28, box.getHeight() - 2);
        label.setFont(juce::Font(klangfont::options(
            typography::base * typography::valueControlScale)));
        label.setJustificationType(juce::Justification::centredLeft);
    }

    juce::Font getTextButtonFont(juce::TextButton& button, int buttonHeight) override
    {
        if (klangfont::filmFontActive())
        {
            juce::ignoreUnused(button, buttonHeight);
            return klangfont::filmLabelMediumFont(film::typography::labelScale, 0.02f);
        }
#if KLANG_CUSTOM_FONT
        return klangfont::font(juce::jmin(15.0f,
                                         (float)buttonHeight * 0.85f));
#else
        return juce::LookAndFeel_V4::getTextButtonFont(button, buttonHeight);
#endif
    }

    juce::Font getComboBoxFont(juce::ComboBox& box) override
    {
        if (klangfont::filmFontActive())
        {
            if ((bool) box.getProperties().getWithDefault("filmPreset", false))
                return klangfont::filmLabelFont(
                    klangtheme::film::typography::presetScale, true, 0.02f);

            return klangfont::filmLabelFont(film::typography::minTextScale, false, film::typography::trackingValue);
        }
#if KLANG_CUSTOM_FONT
        return klangfont::font(13.0f);
#else
        return juce::LookAndFeel_V4::getComboBoxFont(box);
#endif
    }

    // Optional larger menu text (e.g. the Film preset context menu, which
    // matches the open dropdown list font size). 0 keeps the usual 14 px.
    void setPopupMenuTextHeight(float height)
    {
        popupMenuTextHeight = juce::jmax(0.0f, height);
    }

    float getPopupMenuTextHeight() const noexcept
    {
        return popupMenuTextHeight;
    }

    void getIdealPopupMenuItemSize(const juce::String& text,
                                   const bool isSeparator,
                                   int standardMenuItemHeight,
                                   int& idealWidth, int& idealHeight) override
    {
        juce::LookAndFeel_V4::getIdealPopupMenuItemSize(
            text, isSeparator, standardMenuItemHeight, idealWidth, idealHeight);

        if (! isSeparator && filmBase && popupMenuTextHeight > 0.0f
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
        if (klangfont::filmFontActive())
        {
            const float textHeight = popupMenuTextHeight > 0.0f
                                         ? popupMenuTextHeight
                                         : film::typography::minTextScale;
            return klangfont::filmLabelFont(textHeight, false,
                                            film::typography::trackingValue);
        }
#if KLANG_CUSTOM_FONT
        return klangfont::font(13.0f);
#else
        return juce::LookAndFeel_V4::getPopupMenuFont();
#endif
    }

    juce::Label* createSliderTextBox(juce::Slider& slider) override
    {
        auto* label = juce::LookAndFeel_V4::createSliderTextBox(slider);

        if (slider.isRotary())
        {
            label->setJustificationType(juce::Justification::centredLeft);
            label->setBorderSize(juce::BorderSize<int>(0));
        }

        return label;
    }

    juce::Label* createComboBoxTextBox(juce::ComboBox& box) override
    {
        auto* label = juce::LookAndFeel_V4::createComboBoxTextBox(box);
        label->setBorderSize(juce::BorderSize<int>(0, 4, 0, 4));
        label->setJustificationType(juce::Justification::centredLeft);
        label->setColour(juce::Label::textColourId,
                         box.findColour(juce::ComboBox::textColourId));
        return label;
    }

    juce::Slider::SliderLayout getSliderLayout(juce::Slider& slider) override
    {
        auto layout = juce::LookAndFeel_V4::getSliderLayout(slider);

        // Full-width tracks: no thumb-radius inset. The thumb itself is
        // clamped inside the track in drawLinearSlider.
        if (slider.isHorizontal()
            && slider.getTextBoxPosition() == juce::Slider::NoTextBox
            && (bool) slider.getProperties()["polyFullTrack"])
            layout.sliderBounds = slider.getLocalBounds();

        return layout;
    }

    // V05 "Matte Hardware" fader: recessed rounded groove, active fill, matte
    // cap with contact shadow and centre line / notch. Tick marks are only
    // drawn when the component bounds leave room for them.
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

        if (filmBase)
        {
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
                g.setColour(thumbColour);
                g.fillRect(juce::Rectangle<float>(thumbW, thumbH)
                               .withCentre({ valueX, centreY }));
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

        // Zero-centre marker line only for bipolar sliders (showsZeroCentre);
        // unipolar sliders get no line through the slider.
        bool showMarker = false;
        bool fillFromMarker = false;
        float markerPos = 0.0f;
        float macroThumbWidth = 0.0f;

        if (auto* macroSlider = dynamic_cast<polytheme::MacroSixSlider*>(&slider))
        {
            macroThumbWidth = macroSlider->getThumbWidth();

            if (macroSlider->showsZeroCentre())
            {
                showMarker = true;
                fillFromMarker = ! macroSlider->showsZeroMarkerOnly();
                markerPos = slider.getPositionOfValue(macroSlider->getCentreValue());
            }
        }

        const auto bounds = juce::Rectangle<float>((float) x, (float) y,
                                                   (float) width, (float) height);
        const float trackThickness =
            (fader::trackWidthMin + fader::trackWidthMax) * 0.5f;
        const float tickLenBase =
            (fader::tickLengthMin + fader::tickLengthMax) * 0.5f;
        constexpr int numTicks = 11;

        // Shared horizontal cap dimensions: the vertical fader cap is the same
        // cap rotated by 90 degrees (height along track = horizontal width,
        // width across = horizontal height).
        const float requestedCapW = macroThumbWidth > 0.0f
            ? macroThumbWidth : (float) fader::capHorizontalWidth;
        const float baseCapW = juce::jmin(requestedCapW,
                                          (float) fader::capHorizontalWidth);
        const float baseCapH = (float) fader::capHorizontalHeight;

        if (style == juce::Slider::LinearHorizontal)
        {
            const float capW = juce::jmin(baseCapW,
                                          juce::jmax(1.0f, (float) width));
            // Reserve 1 px at the bottom for the contact shadow.
            const float capH = juce::jmin(baseCapH,
                                          juce::jmax(1.0f, (float) height - 2.0f));
            const float inset = juce::jmin(capW * 0.5f + 2.0f,
                                           juce::jmax(0.0f, (float) width * 0.5f - 1.0f));
            const float trackLeft = bounds.getX() + inset;
            const float trackRight = bounds.getRight() - inset;

            if (trackRight <= trackLeft)
                return;

            const float centreY = bounds.getCentreY();
            const auto track = juce::Rectangle<float>(
                trackLeft, centreY - trackThickness * 0.5f,
                trackRight - trackLeft, trackThickness);

            // Recessed groove (lighter hairline edge so it reads on the dark
            // page background as well).
            g.setColour(activePalette().controlWell);
            g.fillRoundedRectangle(track, 1.0f);
            g.setColour(activePalette().hairline);
            g.drawRoundedRectangle(track, 1.0f, geometry::strokeHairline);

            // Active fill: bipolar from the marker/centre or unipolar from min.
            const float valueX = juce::jlimit(trackLeft, trackRight, sliderPos);
            const float fillFrom = fillFromMarker
                ? juce::jlimit(trackLeft, trackRight, markerPos)
                : trackLeft;
            g.setColour(activePalette().segmented.activeFill);
            g.fillRoundedRectangle(
                juce::Rectangle<float>(juce::jmin(fillFrom, valueX), track.getY(),
                                       std::abs(valueX - fillFrom),
                                       track.getHeight()),
                1.0f);

            // Tick marks beside the groove (relative to the track, not the
            // cap), clamped to the bounds; drawn for every slider.
            {
                const float tickInner = trackThickness * 0.5f + 1.5f;
                const float spaceAbove = centreY - bounds.getY();
                const float spaceBelow = bounds.getBottom() - centreY;
                const float tickLen = juce::jmin(
                    tickLenBase,
                    juce::jmin(spaceAbove, spaceBelow) - tickInner - 0.5f);

                if (tickLen >= 1.0f)
                {
                    g.setColour(activePalette().tickScale);

                    for (int t = 0; t < numTicks; ++t)
                    {
                        const float tx = trackLeft
                            + (float) t / (float) (numTicks - 1)
                                  * (trackRight - trackLeft);

                        // Only the tick directly under the full-height marker
                        // line is omitted; when the marker sits elsewhere
                        // (e.g. Master Volume 0 dB right of centre), the middle
                        // ticks stay visible.
                        if (showMarker && std::abs(tx - markerPos) < 1.0f)
                            continue;

                        g.fillRect(tx - fader::tickThickness * 0.5f,
                                   centreY - tickInner - tickLen,
                                   fader::tickThickness, tickLen);
                        g.fillRect(tx - fader::tickThickness * 0.5f,
                                   centreY + tickInner,
                                   fader::tickThickness, tickLen);
                    }
                }
            }

            // Zero-centre / marker line (bipolar sliders only), in the same
            // colour as the tick marks and kept inside the bounds.
            if (showMarker)
            {
                const float mx = juce::jlimit(bounds.getX(),
                                              juce::jmax(bounds.getX(),
                                                         bounds.getRight() - 1.0f),
                                              markerPos);
                g.setColour(activePalette().tickScale);
                g.fillRect(mx, bounds.getY(), 1.0f, bounds.getHeight());
            }

            // Matte cap with tight contact shadow.
            const auto cap = juce::Rectangle<float>(capW, capH)
                                 .withCentre({ valueX, centreY });
            g.setColour(activePalette().contactShadow);
            g.fillRoundedRectangle(cap.translated(0.0f, 1.0f),
                                   geometry::radiusFaderCap);
            g.setColour(activePalette().controlCap);
            g.fillRoundedRectangle(cap, geometry::radiusFaderCap);
            g.setColour(activePalette().capEdge);
            g.drawRoundedRectangle(cap, geometry::radiusFaderCap,
                                   geometry::strokeHairline);

            // Vertical centre line on the cap.
            const float centreLineH = juce::jmax(0.0f, cap.getHeight() - 4.0f);
            g.setColour(activePalette().knobPointer);
            g.fillRect(juce::Rectangle<float>(
                valueX - fader::capCentreLine * 0.5f,
                cap.getY() + juce::jmax(0.0f, (cap.getHeight() - centreLineH) * 0.5f),
                juce::jmin(fader::capCentreLine, cap.getWidth()),
                centreLineH));
        }
        else
        {
            // V05 uses a wider, slightly lower cap across the track; the
            // vertical cap is still the horizontal cap rotated by 90 degrees.
            const float capW = juce::jmin(fader::capVerticalAcrossV05,
                                          juce::jmax(1.0f, (float) width - 2.0f));
            const float capH = juce::jmin(fader::capVerticalAlongV05,
                                          juce::jmax(1.0f, (float) height - 2.0f));
            // Keep the travel as long as possible: the cap ends sit flush with
            // the slider bounds instead of leaving an extra 2 px gap above and
            // below (ADSR / sequencer faders).
            const float inset = juce::jmin(capH * 0.5f,
                                           juce::jmax(0.0f, (float) height * 0.5f - 1.0f));
            const float trackTop = bounds.getY() + inset;
            const float trackBottom = bounds.getBottom() - inset;

            if (trackBottom <= trackTop)
                return;

            const float centreX = bounds.getCentreX();
            const auto track = juce::Rectangle<float>(
                centreX - trackThickness * 0.5f, trackTop,
                trackThickness, trackBottom - trackTop);

            // Recessed groove (lighter hairline edge so it reads on the dark
            // page background as well).
            g.setColour(activePalette().controlWell);
            g.fillRoundedRectangle(track, 1.0f);
            g.setColour(activePalette().hairline);
            g.drawRoundedRectangle(track, 1.0f, geometry::strokeHairline);

            // Active fill: bipolar from the marker/centre or unipolar from min.
            const float valueY = juce::jlimit(trackTop, trackBottom, sliderPos);
            const float fillFrom = fillFromMarker
                ? juce::jlimit(trackTop, trackBottom, markerPos)
                : trackBottom;
            g.setColour(activePalette().segmented.activeFill);
            g.fillRoundedRectangle(
                track.withTop(juce::jmin(fillFrom, valueY))
                     .withBottom(juce::jmax(fillFrom, valueY)),
                1.0f);

            // Tick marks beside the groove (relative to the track, not the
            // cap), clamped to the bounds; drawn for every slider.
            {
                const float tickInner = trackThickness * 0.5f + 1.5f;
                const float spaceLeft = centreX - bounds.getX();
                const float spaceRight = bounds.getRight() - centreX;
                const float tickLen = juce::jmin(
                    tickLenBase,
                    juce::jmin(spaceLeft, spaceRight) - tickInner - 0.5f);

                if (tickLen >= 1.0f)
                {
                    g.setColour(activePalette().tickScale);

                    for (int t = 0; t < numTicks; ++t)
                    {
                        const float ty = trackTop
                            + (float) t / (float) (numTicks - 1)
                                  * (trackBottom - trackTop);

                        // Only the tick directly under the marker line is
                        // omitted (see horizontal branch).
                        if (showMarker && std::abs(ty - markerPos) < 1.0f)
                            continue;

                        g.fillRect(centreX + tickInner,
                                   ty - fader::tickThickness * 0.5f,
                                   tickLen, fader::tickThickness);
                        g.fillRect(centreX - tickInner - tickLen,
                                   ty - fader::tickThickness * 0.5f,
                                   tickLen, fader::tickThickness);
                    }
                }
            }

            // Zero-centre / marker line (bipolar sliders only), in the same
            // colour as the tick marks and kept inside the bounds.
            if (showMarker)
            {
                const float my = juce::jlimit(bounds.getY(),
                                              juce::jmax(bounds.getY(),
                                                         bounds.getBottom() - 1.0f),
                                              markerPos);
                g.setColour(activePalette().tickScale);
                g.fillRect(bounds.getX(), my, bounds.getWidth(), 1.0f);
            }

            // Matte cap with tight contact shadow.
            const auto cap = juce::Rectangle<float>(capW, capH)
                                 .withCentre({ centreX, valueY });
            g.setColour(activePalette().contactShadow);
            g.fillRoundedRectangle(cap.translated(0.0f, 1.0f),
                                   geometry::radiusFaderCap);
            g.setColour(activePalette().controlCap);
            g.fillRoundedRectangle(cap, geometry::radiusFaderCap);
            g.setColour(activePalette().capEdge);
            g.drawRoundedRectangle(cap, geometry::radiusFaderCap,
                                   geometry::strokeHairline);

            // Recessed horizontal notch with a knobPointer line inside.
            const float notchW = juce::jmax(1.0f, cap.getWidth() - 6.0f);
            const float notchH = juce::jmin(4.0f,
                                            juce::jmax(1.0f, cap.getHeight() - 4.0f));
            const auto notch = juce::Rectangle<float>(centreX - notchW * 0.5f,
                                                      valueY - notchH * 0.5f,
                                                      notchW, notchH);
            g.setColour(activePalette().wellInner);
            g.fillRoundedRectangle(notch, 1.0f);

            const auto notchInner = notch.reduced(1.0f, 1.0f);

            if (notchInner.getWidth() > 0.0f && notchInner.getHeight() > 0.0f)
            {
                g.setColour(activePalette().knobPointer);
                g.fillRect(notchInner);
            }
        }
    }

    // Matte rotary knob: narrow dark recess, softly graded cylinder body with a
    // fine top light edge, optional recessed centre readout and a short, bold
    // pointer bar with rounded ends.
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

        if (filmBase
            && slider.getProperties().contains(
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

        if (filmBase)
        {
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

        // 1. Knob body (subtle 3D, matte).
        // Narrow dark recess plus a contact shadow offset slightly downwards.
        const auto recess = circle.expanded(knob::outerRingMax);
        g.setColour(activePalette().contactShadow);
        g.fillEllipse(recess.translated(0.0f, 1.0f));
        g.setColour(activePalette().wellInner);
        g.fillEllipse(recess);

        // Matte cylinder body with a very flat vertical gradient.
        // TODO(step4): Highlight-Fill-Ton
        const auto bodyBase = knobHighlight
            ? activePalette().controlCap.withMultipliedBrightness(1.10f)
            : activePalette().controlCap;
        const auto bodyTop = bodyBase.withMultipliedBrightness(
            1.0f + gradient::knobFaceTopDelta);
        const auto bodyBottom = bodyBase.withMultipliedBrightness(
            1.0f + gradient::knobFaceBottomDelta);
        juce::ColourGradient bodyGradient(bodyTop, centre.x, circle.getY(),
                                          bodyBottom, centre.x, circle.getBottom(),
                                          false);
        g.setGradientFill(bodyGradient);
        g.fillEllipse(circle);

        // Fine 1px top light edge for edge definition.
        {
            juce::Path topEdge;
            const float edgeRadius = circle.getWidth() * 0.5f - 1.0f;
            const float half = juce::MathConstants<float>::halfPi;
            topEdge.addCentredArc(centre.x, centre.y, edgeRadius, edgeRadius,
                                  0.0f, -half, half, true);
            g.setColour(activePalette().bevelTop);
            g.strokePath(topEdge, juce::PathStrokeType(geometry::strokeHairline));
        }

        const float angle = rotaryStartAngle
                            + sliderPosProportional * (rotaryEndAngle - rotaryStartAngle);

        // Volume outer ring: fixed arc from the centre position (12 o'clock) to
        // the maximum knob position, fading from transparent to full white.
        if (volumeRing)
        {
            const float centreAngle = rotaryStartAngle
                                      + 0.5f * (rotaryEndAngle - rotaryStartAngle);
            const float sweep = rotaryEndAngle - centreAngle;

            if (sweep > 0.001f)
            {
                const float ringRadius = circle.getWidth() * 0.5f
                                         + knob::outerRingMax
                                         + knob::outerRingGap;
                constexpr int segments = 48;
                const auto ink = activePalette().indicatorInk;

                for (int i = 0; i < segments; ++i)
                {
                    const float p0 = (float) i / (float) segments;
                    const float p1 = (float) (i + 1) / (float) segments;
                    const float a0 = centreAngle + p0 * sweep;
                    const float a1 = centreAngle + p1 * sweep;
                    g.setColour(ink.withAlpha((p0 + p1) * 0.5f));
                    const juce::Point<float> from(centre.x + std::sin(a0) * ringRadius,
                                                  centre.y - std::cos(a0) * ringRadius);
                    const juce::Point<float> to(centre.x + std::sin(a1) * ringRadius,
                                                centre.y - std::cos(a1) * ringRadius);
                    g.drawLine(juce::Line<float>(from, to), knob::outerRingMin);
                }
            }
        }

        // Saturation ring (polySatStart, e.g. Amp Volume): thin arc outside the
        // knob outline, starting fully transparent at the threshold and fading
        // towards the theme ink, up to the maximum pointer angle (t = 1.0).
        // Distinct from the klangVolumeRing property.
        if (hasSatRing)
        {
            const auto startValue = (float) slider.getProperties()["polySatStart"];
            const auto minValue = (float) slider.getMinimum();
            const auto maxValue = (float) slider.getMaximum();

            if (maxValue > minValue)
            {
                const float t0 = juce::jlimit(
                    0.0f, 1.0f, (startValue - minValue) / (maxValue - minValue));
                constexpr float arcEndT = 1.0f;
                const float tStart = t0;
                const float tEnd = arcEndT;

                if (tEnd > tStart)
                {
                    const auto angleAt = [rotaryStartAngle, rotaryEndAngle](float t)
                    {
                        return rotaryStartAngle
                               + t * (rotaryEndAngle - rotaryStartAngle);
                    };

                    const float arcStart = angleAt(tStart);
                    const float arcEnd = angleAt(tEnd);
                    const float ringRadius = circle.getWidth() * 0.5f
                                             + knob::outerRingMax
                                             + knob::outerRingGap;
                    const auto ringInk = activePalette().indicatorInk;
                    const auto ringFade = ringInk.withAlpha(0.0f);

                    constexpr int segments = 48;

                    for (int i = 0; i < segments; ++i)
                    {
                        const float p0 = (float) i / (float) segments;
                        const float p1 = (float) (i + 1) / (float) segments;
                        const float angle0 = arcStart + p0 * (arcEnd - arcStart);
                        const float angle1 = arcStart + p1 * (arcEnd - arcStart);

                        g.setColour(ringFade.interpolatedWith(
                            ringInk, (p0 + p1) * 0.5f));

                        const juce::Point<float> arcFrom(
                            centre.x + std::sin(angle0) * ringRadius,
                            centre.y - std::cos(angle0) * ringRadius);
                        const juce::Point<float> arcTo(
                            centre.x + std::sin(angle1) * ringRadius,
                            centre.y - std::cos(angle1) * ringRadius);
                        g.drawLine(juce::Line<float>(arcFrom, arcTo), 1.5f);
                    }
                }
            }
        }

        // 2. Pointer: short, bold bar with rounded ends, from the rim inward.
        const auto direction = juce::Point<float>(std::sin(angle), -std::cos(angle));
        const float inner = centreReadout ? 0.56f : 0.42f;
        const float innerDistance =
            radius * inner
            + (centreReadout ? knob::centreReadoutPointerInset : 0.0f);
        const auto from = centre + direction * innerDistance;
        const auto to   = centre + direction * (radius * 0.90f);

        juce::Path pointer;
        pointer.startNewSubPath(from);
        pointer.lineTo(to);

        // At the centre position the volume knob effectively does nothing, so its
        // marker is dimmed there.
        bool atCentre = false;
        if (volumeRing)
        {
            const double range = (double) slider.getMaximum()
                                 - (double) slider.getMinimum();
            const double prop = range > 0.0
                ? ((double) slider.getValue() - (double) slider.getMinimum()) / range
                : 0.0;
            atCentre = std::abs(prop - 0.5) <= 0.005;
        }

        // At the native zero value (centre for bipolar, left/end for unipolar
        // controls) the pointer is dimmed. Controls whose neutral value is not
        // zero can mark it via "polyZeroValue".
        const double zeroValue =
            slider.getProperties().contains("polyZeroValue")
                ? (double) slider.getProperties()["polyZeroValue"]
                : 0.0;
        const bool atZero = std::abs(slider.getValue() - zeroValue) <= 1.0e-6;

        g.setColour((atCentre || atZero) ? activePalette().knobPointerDim
                                         : activePalette().knobPointer);
        g.strokePath(pointer,
                     juce::PathStrokeType(2.75f,
                                          juce::PathStrokeType::curved,
                                          juce::PathStrokeType::rounded));
    }

    float popupMenuTextHeight = 0.0f;
};

inline KlangLookAndFeel& klangLookAndFeel()
{
    static KlangLookAndFeel lookAndFeel;
    return lookAndFeel;
}

} // namespace klangtheme
