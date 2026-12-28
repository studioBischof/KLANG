#pragma once

// Legacy theme LookAndFeel (V05 Dark / Mid-Dark / Cream, SCHLAG and other
// products with the old design language). Physically separate from the Film
// LookAndFeel: the shared runtime wiring lives in
// core/KlangLookAndFeelBody.inc, this header implements only the V05 paint
// paths.

#include <juce_gui_basics/juce_gui_basics.h>

#include <cmath>

#include "KlangTheme.h"
// Only for polytheme::MacroSixSlider (zero-centre marker / thumb width /
// centre value in drawLinearSlider); no polytheme colours are used here.
#include "UiTheme.h"

namespace klangtheme
{

// Clips the rendered popup-menu window image to the dropdown corner radius.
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

inline PopupMenuRoundMask& popupMask()
{
    static PopupMenuRoundMask mask;
    return mask;
}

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
        return creamList || panel.getPerceivedBrightness() > 0.5f;
    }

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
        return controlWell.withMultipliedBrightness(1.02f);
    }
};

inline Palette& activePalette()
{
    static Palette palette;
    return palette;
}

inline void syncActivePaletteFromSlots()
{
    Palette palette;
    activePalette() = palette;
}

inline void applyPopupFamilyMask(juce::Component& menuWindow)
{
    menuWindow.setComponentEffect(&popupMask());
}

class KlangLookAndFeel : public juce::LookAndFeel_V4
{
public:
#include "KlangLookAndFeelBody.inc"

    void fillTextEditorBackground(juce::Graphics& g, int width, int height,
                                  juce::TextEditor&) override
    {
        g.setColour(activePalette().controlWell);
        g.fillRoundedRectangle(juce::Rectangle<int>(0, 0, width, height).toFloat(),
                               geometry::radiusControl);
    }

    void drawTextEditorOutline(juce::Graphics& g, int width, int height,
                               juce::TextEditor& editor) override
    {
        const bool focused = editor.hasKeyboardFocus(true);
        g.setColour(focused ? activePalette().segmented.activeBorder
                            : activePalette().hairline);
        g.drawRoundedRectangle(
            juce::Rectangle<int>(0, 0, width, height).toFloat().reduced(0.5f),
            geometry::radiusControl, geometry::strokeHairline);
    }

    void drawPopupMenuBackground(juce::Graphics& g, int width, int height) override
    {
        const auto bounds = juce::Rectangle<float>(
            0.0f, 0.0f, (float) width, (float) height);
        g.setColour(findColour(juce::PopupMenu::backgroundColourId));
        g.fillRoundedRectangle(bounds, geometry::radiusControl);
        g.setColour(activePalette().overlayOutline());
        g.drawRoundedRectangle(bounds.reduced(0.5f), geometry::radiusControl,
                               geometry::strokeHairline);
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

        if (isTicked)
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
            g.setColour(activePalette().accentRed);
            g.fillRoundedRectangle(
                juce::Rectangle<float>((float) area.getX(),
                                       iconArea.getCentreY() - barH * 0.5f,
                                       barW, barH),
                1.0f);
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

    void drawButtonText(juce::Graphics& g, juce::TextButton& button,
                        bool isMouseOverButton, bool isButtonDown) override
    {
        juce::LookAndFeel_V4::drawButtonText(g, button, isMouseOverButton,
                                             isButtonDown);
    }

    void drawComboBox(juce::Graphics& g, int width, int height, bool isButtonDown,
                      int, int, int, int, juce::ComboBox& box) override
    {
        juce::ignoreUnused(isButtonDown);
        const auto bounds = juce::Rectangle<int>(0, 0, width, height).toFloat();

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
        juce::ignoreUnused(box);
        label.setVisible(true);
        label.setBounds(8, 1, box.getWidth() - 28, box.getHeight() - 2);
        label.setFont(juce::Font(klangfont::options(
            typography::base * typography::valueControlScale)));
        label.setJustificationType(juce::Justification::centredLeft);
    }

    juce::Font getTextButtonFont(juce::TextButton& button, int buttonHeight) override
    {
        return juce::LookAndFeel_V4::getTextButtonFont(button, buttonHeight);
    }

    juce::Font getComboBoxFont(juce::ComboBox& box) override
    {
        return juce::LookAndFeel_V4::getComboBoxFont(box);
    }

    juce::Font getPopupMenuFont() override
    {
        return juce::LookAndFeel_V4::getPopupMenuFont();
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

        float diameter = juce::jmax(1.0f, available);

        if (standardDiameter > 0.0f)
            diameter = juce::jmin(diameter, standardDiameter);
        if (diameter <= 0.0f)
            return;

        const auto centre = bounds.getCentre();
        const auto circle = juce::Rectangle<float>(diameter, diameter).withCentre(centre);
        const float radius = juce::jmax(0.0f, diameter * 0.5f - knob::outerRingMax);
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

};

inline KlangLookAndFeel& klangLookAndFeel()
{
    static KlangLookAndFeel lookAndFeel;
    return lookAndFeel;
}

} // namespace klangtheme
