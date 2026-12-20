// KLANG Theme V05 preview — an isolated, standalone GUI app for checking the
// design-token slots from shared/KlangTheme.h through shared/KlangLookAndFeel.h.
// It does not touch the synth plugin, UiTheme.h, polytheme or the main design.
//
// Dummy controls shown:
//   - Scope (2D, trace #EEF0F4)
//   - Standard knob + centre readout (>= 36 px)
//   - Mini knob (>= 24 px)
//   - Vertical fader with ticks
//   - Segmented toggle (active / inactive)

#include <juce_gui_basics/juce_gui_basics.h>

#include <array>
#include <cmath>
#include <iostream>
#include <memory>
#include <vector>

#include "KlangLookAndFeel.h"
#include "KlangTheme.h"

namespace
{
using namespace klangtheme;

juce::Font roleFont(float roleScale, int styleFlags, float tracking)
{
    return juce::Font(juce::FontOptions(typography::base * roleScale, styleFlags)
                          .withKerningFactor(tracking));
}

// Drawn diameter of the small MINI knob next to the vertical slider: 44x48 box
// minus the 14 px caption row, minus the LAF's inner padding of
// 2 * (outerRingMax + 2) = 8 px -> 26 px. The slider caps use this as length.
inline constexpr float miniKnobDiameter = 26.0f;

// Preview-only palette variants (runtime palette for the isolated prototype;
// the plugin never calls this). Index 0 restores the default V05 Dark slots.
void applyPreviewPalette(int variant)
{
    Palette p; // defaults = V05 Dark from the static slots

    if (variant == 1) // Brushed Silver
    {
        p.bg = juce::Colour(0xffE6E8EC);
        p.topbar = juce::Colour(0xffEDEEF1);
        p.panel = juce::Colour(0xffF1F2F4);
        p.hairline = juce::Colour(0xffCFD3DA);
        p.controlWell = juce::Colour(0xffDCDEE3);
        p.controlCap = juce::Colour(0xffF8F9FA);
        p.capEdge = juce::Colour(0xffBFC4CD);
        p.contactShadow = juce::Colour(0x1F000000);
        p.wellInner = juce::Colour(0xffB6BAC2);
        p.bevelTop = juce::Colour(0x80FFFFFF);
        p.dashed = juce::Colour(0xff9AA0AB);
        p.textPrimary = juce::Colour(0xff1B1D21);
        p.textLabel = juce::Colour(0xff444A54);
        p.textMuted = juce::Colour(0xff5E6470);
        p.tickScale = juce::Colour(0xffB4B9C1);
        p.accentRed = juce::Colour(0xffC93232);
        p.accentRedMuted = juce::Colour(0x40C93232);
        p.knobPointer = p.textPrimary;
        p.knobPointerDim = p.textMuted;
        p.indicatorInk = p.textPrimary;
        p.scopeBg = juce::Colour(0xff181A1E);
        p.scopeGrid = juce::Colour(0xff2B2E34);
        p.scopeTrace = juce::Colour(0xffF2F4F6);
        p.segmented.bed = p.controlWell;
        p.segmented.inactiveFill = juce::Colour(0xffDCDEE3);
        p.segmented.inactiveBorder = juce::Colour(0xffCFD3DA);
        p.segmented.inactiveText = juce::Colour(0xff5E6470);
        p.segmented.activeFill = juce::Colour(0xffF8F9FA);
        p.segmented.activeBorder = juce::Colour(0xffBFC4CD);
        p.segmented.activeText = juce::Colour(0xff1B1D21);
    }
    else if (variant == 2) // Cream
    {
        p.bg = juce::Colour(0xffE5E2DC);
        p.topbar = juce::Colour(0xffEAE7E1);
        p.panel = juce::Colour(0xffEFECE6);
        p.hairline = juce::Colour(0xffCFCAC0);
        p.controlWell = juce::Colour(0xffD8D4CC);
        p.controlCap = juce::Colour(0xffF6F4EF);
        p.capEdge = juce::Colour(0xffC2BDB3);
        p.contactShadow = juce::Colour(0x1F000000);
        p.wellInner = juce::Colour(0xffB7B1A6);
        p.bevelTop = juce::Colour(0x80FFFFFF);
        p.dashed = juce::Colour(0xff9D978C);
        p.textPrimary = juce::Colour(0xff211F1C);
        p.textLabel = juce::Colour(0xff4A463F);
        p.textMuted = juce::Colour(0xff6B665D);
        p.tickScale = juce::Colour(0xffB8B2A7);
        p.accentRed = juce::Colour(0xffC8372D);
        p.accentRedMuted = juce::Colour(0x40C8372D);
        p.knobPointer = p.textPrimary;
        p.knobPointerDim = p.textMuted;
        p.indicatorInk = juce::Colour(0xff6B665D);
        // Cream: inverted (light) scope with dark trace.
        p.scopeBg = juce::Colour(0xffF6F4EF);
        p.scopeGrid = p.hairline;
        p.scopeTrace = p.textPrimary;
        p.segmented.bed = p.controlWell;
        p.segmented.inactiveFill = juce::Colour(0xffD8D4CC);
        p.segmented.inactiveBorder = juce::Colour(0xffCFCAC0);
        p.segmented.inactiveText = juce::Colour(0xff6B665D);
        p.segmented.activeFill = juce::Colour(0xffF6F4EF);
        p.segmented.activeBorder = juce::Colour(0xffC2BDB3);
        p.segmented.activeText = juce::Colour(0xff211F1C);
    }
    else if (variant == 3) // Precision Putty
    {
        p.bg = juce::Colour(0xffD2D5DA);
        p.topbar = juce::Colour(0xffD8DBE0);
        p.panel = juce::Colour(0xffDFE1E5);
        p.hairline = juce::Colour(0xffB8BCC4);
        p.controlWell = juce::Colour(0xffC4C8CF);
        p.controlCap = juce::Colour(0xff26292E);
        p.capEdge = juce::Colour(0xff3E434C);
        p.contactShadow = juce::Colour(0x33000000);
        p.wellInner = juce::Colour(0xff9EA3AC);
        p.bevelTop = juce::Colour(0xff3F444D);
        p.dashed = juce::Colour(0xff8A909A);
        p.textPrimary = juce::Colour(0xff16181B);
        p.textLabel = juce::Colour(0xff2E3239);
        p.textMuted = juce::Colour(0xff4F545E);
        p.tickScale = juce::Colour(0xff9DA2AC);
        p.accentRed = juce::Colour(0xffD93B3B);
        p.accentRedMuted = juce::Colour(0x40D93B3B);
        p.knobPointer = juce::Colour(0xffEEF0F4);
        p.knobPointerDim = juce::Colour(0xffC8CCD4);
        p.indicatorInk = p.textPrimary;
        p.knobBodyBevel = juce::Colour(0xff4A4F58);
        p.scopeBg = juce::Colour(0xff121316);
        p.scopeGrid = juce::Colour(0xff262A30);
        p.scopeTrace = juce::Colour(0xffEEF0F4);
        p.segmented.bed = p.controlWell;
        p.segmented.inactiveFill = juce::Colour(0xffC4C8CF);
        p.segmented.inactiveBorder = juce::Colour(0xffB8BCC4);
        p.segmented.inactiveText = juce::Colour(0xff4F545E);
        p.segmented.activeFill = juce::Colour(0xff26292E);
        p.segmented.activeBorder = juce::Colour(0xff3E434C);
        p.segmented.activeText = juce::Colour(0xffEEF0F4);
    }
    else if (variant == 4) // Cream HiFi
    {
        p.bg = juce::Colour(0xffECE3D2);
        p.topbar = juce::Colour(0xffF1E9DA);
        p.panel = juce::Colour(0xffF6EFE1);
        p.hairline = juce::Colour(0xffD5C6AC);
        p.controlWell = juce::Colour(0xffDFD1B8);
        p.controlCap = juce::Colour(0xffFCF8EF);
        p.capEdge = juce::Colour(0xffC7B594);
        p.contactShadow = juce::Colour(0x2E000000);
        p.wellInner = juce::Colour(0xffB7A382);
        p.bevelTop = juce::Colour(0x80FFFFFF);
        p.dashed = juce::Colour(0xffA69270);
        p.textPrimary = juce::Colour(0xff2A231B);
        p.textLabel = juce::Colour(0xff4A3E2F);
        p.textMuted = juce::Colour(0xff7A6A55);
        p.tickScale = juce::Colour(0xffBFAD8E);
        p.accentRed = juce::Colour(0xffC65A1E);
        p.accentRedMuted = juce::Colour(0x40C65A1E);
        p.knobPointer = p.textPrimary;
        p.knobPointerDim = p.textMuted;
        p.indicatorInk = p.textLabel;
        p.knobBodyBevel = juce::Colour(0xff3A2F23);
        // Cream HiFi: smoked-glass scope with a warm amber trace.
        p.scopeBg = juce::Colour(0xff201A14);
        p.scopeGrid = juce::Colour(0xff3B2F22);
        p.scopeTrace = juce::Colour(0xffF2C879);
        p.segmented.bed = p.controlWell;
        p.segmented.inactiveFill = juce::Colour(0xffDFD1B8);
        p.segmented.inactiveBorder = juce::Colour(0xffD5C6AC);
        p.segmented.inactiveText = juce::Colour(0xff7A6A55);
        p.segmented.activeFill = juce::Colour(0xffFCF8EF);
        p.segmented.activeBorder = juce::Colour(0xffC7B594);
        p.segmented.activeText = juce::Colour(0xff2A231B);
    }

    activePalette() = p;
}

// Curve glyph for envelope shape switches: shape 0 = line, 1 = bowed upward,
// 2 = bowed downward. ascending = true draws bottom-left -> top-right.
void drawCurveGlyph(juce::Graphics& g, juce::Rectangle<float> icon,
                    int shapeIndex, bool ascending, juce::Colour colour)
{
    const float left = icon.getX();
    const float right = icon.getRight();
    const float top = icon.getY();
    const float bottom = icon.getBottom();
    const float w = icon.getWidth();
    const float h = icon.getHeight();

    juce::Path path;

    if (shapeIndex == 0)
    {
        path.startNewSubPath(left, ascending ? bottom : top);
        path.lineTo(right, ascending ? top : bottom);
    }
    else if (ascending)
    {
        path.startNewSubPath(left, bottom);
        if (shapeIndex == 1) // bowed up: rises strongly, then levels off
            path.cubicTo(left, top, left + w * 0.45f, top, right, top);
        else                 // bowed down: stays low, then rises steeply
            path.cubicTo(left + w * 0.55f, bottom, right, bottom, right, top);
    }
    else
    {
        path.startNewSubPath(left, top);
        if (shapeIndex == 1) // bowed up: holds level, then falls steeply
            path.cubicTo(left + w * 0.55f, top, right, top, right, bottom);
        else                 // bowed down: falls quickly, then flattens out
            path.cubicTo(left, top + h * 0.55f, left, bottom, right, bottom);
    }

    g.setColour(colour);
    g.strokePath(path, juce::PathStrokeType(1.6f, juce::PathStrokeType::curved,
                                            juce::PathStrokeType::rounded));
}

// ---------------------------------------------------------------------------
// Scope: 2D planar, sharp #EEF0F4 trace, no halo, no second tone.
// ---------------------------------------------------------------------------
class ScopePreview : public juce::Component
{
public:
    ScopePreview()
    {
        setMouseCursor(juce::MouseCursor::PointingHandCursor);
    }

    std::array<juce::Rectangle<float>, 3> labelRects() const
    {
        const auto r = getLocalBounds().toFloat();
        const auto font = roleFont(typography::sectionTitleScale, juce::Font::bold,
                                   typography::trackingSectionTitle);
        static const char* names[3] = { "PRE", "POST", "LFO" };
        constexpr float gap = 14.0f;
        const float top = r.getY() + 8.0f;
        const float height = 14.0f;
        float x = r.getRight() - 10.0f;

        std::array<juce::Rectangle<float>, 3> rects;
        for (int i = 2; i >= 0; --i)
        {
            const float w = juce::GlyphArrangement::getStringWidth(font, names[i]);
            rects[(size_t) i] = juce::Rectangle<float>(x - w, top, w, height);
            x -= w + gap;
        }
        return rects;
    }

    void mouseDown(const juce::MouseEvent& e) override
    {
        const auto rects = labelRects();
        for (int i = 0; i < 3; ++i)
        {
            if (rects[(size_t) i].expanded(2.0f, 2.0f).contains(e.position))
            {
                activeMode = i;
                repaint();
                return;
            }
        }
    }

    void paint(juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat();

        // 1px hairline outer edge + 1px dark inner edge, rounded scope cut-out.
        g.setColour(activePalette().hairline);
        g.fillRoundedRectangle(r, geometry::radiusScope);
        g.setColour(activePalette().scopeBg);
        g.fillRoundedRectangle(r.reduced(1.0f), geometry::radiusScope);

        // PRE / POST / LFO toggles top-right, styled like section titles: the
        // selected one is underlined.
        {
            const auto font = roleFont(typography::sectionTitleScale, juce::Font::bold,
                                       typography::trackingSectionTitle);
            static const char* names[3] = { "PRE", "POST", "LFO" };
            const auto rects = labelRects();
            g.setFont(font);
            for (int i = 0; i < 3; ++i)
            {
                const bool on = i == activeMode;
                g.setColour(on ? activePalette().textPrimary : activePalette().textMuted);
                g.drawText(names[i], rects[(size_t) i],
                           juce::Justification::centredLeft, false);
                if (on)
                {
                    g.setColour(activePalette().textPrimary);
                    g.fillRect(rects[(size_t) i].getX(),
                               rects[(size_t) i].getBottom()
                                   - geometry::strokeTabIndicator,
                               rects[(size_t) i].getWidth(),
                               geometry::strokeTabIndicator);
                }
            }
        }

        auto plot = r.reduced(10.0f, 10.0f);
        plot.removeFromTop(16.0f);

        // Optional zero line.
        g.setColour(activePalette().scopeGrid);
        g.drawHorizontalLine((int) plot.getCentreY(), plot.getX(), plot.getRight());

        // 2D waveform in exactly #EEF0F4.
        const float amp = plot.getHeight() * 0.38f;
        juce::Path path;
        constexpr int steps = 180;
        for (int i = 0; i <= steps; ++i)
        {
            const float t = (float) i / (float) steps;
            const float x = plot.getX() + t * plot.getWidth();
            const float y = plot.getCentreY()
                            - std::sin(t * 2.0f * juce::MathConstants<float>::twoPi) * amp;

            if (i == 0)
                path.startNewSubPath(x, y);
            else
                path.lineTo(x, y);
        }

        g.setColour(activePalette().scopeTrace);
        g.strokePath(path,
                     juce::PathStrokeType((scope::strokeWidthMin + scope::strokeWidthMax) * 0.5f,
                                          juce::PathStrokeType::curved,
                                          juce::PathStrokeType::rounded));

        g.setColour(activePalette().wellInner);
        g.drawRoundedRectangle(r.reduced(1.0f), geometry::radiusScope,
                               geometry::strokeHairline);
    }

private:
    int activeMode = 1; // POST selected (matches the reference)
};

// ---------------------------------------------------------------------------
// Horizontal slider: recessed track, matte cap + centre line.
// (Paired with a mini knob to mirror the NOISE / TRIM row.)
// ---------------------------------------------------------------------------
class HorizontalSliderPreview : public juce::Component
{
public:
    HorizontalSliderPreview()
    {
        setMouseCursor(juce::MouseCursor::LeftRightResizeCursor);
    }

    void paint(juce::Graphics& g) override
    {
        // Control area = top 50 px; the bottom 14 px hold the title / value.
        const auto r = getLocalBounds().withHeight(50).toFloat();
        const float trackW = (fader::trackWidthMin + fader::trackWidthMax) * 0.5f;
        // Horizontal cap: long side (across the track) = MINI knob diameter,
        // short side (along the track) = fader cap height.
        const float capW = fader::capVerticalHeight;
        const float capH = miniKnobDiameter;
        const float trackLeft = r.getX() + capW * 0.5f + 2.0f;
        const float trackRight = r.getRight() - capW * 0.5f - 2.0f;

        const float trackY = r.getCentreY() - trackW * 0.5f;
        const auto track = juce::Rectangle<float>(trackLeft, trackY,
                                                  trackRight - trackLeft, trackW);

        // Recessed groove, no light strip.
        g.setColour(activePalette().controlWell);
        g.fillRoundedRectangle(track, 1.0f);
        g.setColour(activePalette().wellInner);
        g.drawRoundedRectangle(track, 1.0f, geometry::strokeHairline);

        // Neutral fill starts at the centre and is dragged out in both
        // directions (bipolar): the lighter grey follows the value.
        const float valueX = trackLeft + value * (trackRight - trackLeft);
        const float midX = (trackLeft + trackRight) * 0.5f;
        g.setColour(activePalette().segmented.activeFill);
        g.fillRoundedRectangle(juce::Rectangle<float>(
                                   juce::jmin(midX, valueX), track.getY(),
                                   std::abs(valueX - midX), track.getHeight()),
                               1.0f);

        // Same tick markings as the vertical faders: 11 short dashes above
        // and below the track, kept clear of the cap footprint. The previous
        // centre line strokes are removed since they would collide with the
        // middle tick.
        const float tickLen =
            (fader::tickLengthMin + fader::tickLengthMax) * 0.5f;
        const float tickInner = capH * 0.5f + 4.0f;
        constexpr int numTicks = 11;
        const float trackMidY = track.getCentreY();
        g.setColour(activePalette().tickScale);
        for (int t = 0; t < numTicks; ++t)
        {
            const float tx = trackLeft
                             + (float) t / (float) (numTicks - 1)
                                   * (trackRight - trackLeft);
            g.fillRect(tx - fader::tickThickness * 0.5f,
                       trackMidY - tickInner - tickLen,
                       fader::tickThickness, tickLen);
            g.fillRect(tx - fader::tickThickness * 0.5f,
                       trackMidY + tickInner,
                       fader::tickThickness, tickLen);
        }

        // Matte cap with tight contact shadow.
        const auto cap = juce::Rectangle<float>(capW, capH)
                             .withCentre({ valueX, track.getCentreY() });
        g.setColour(activePalette().contactShadow);
        g.fillRoundedRectangle(cap.translated(0.0f, 1.0f), geometry::radiusFaderCap);

        g.setColour(activePalette().controlCap);
        g.fillRoundedRectangle(cap, geometry::radiusFaderCap);
        g.setColour(activePalette().capEdge);
        g.drawRoundedRectangle(cap, geometry::radiusFaderCap,
                               geometry::strokeHairline);

        // Vertical centre line on the cap.
        g.setColour(activePalette().knobPointer);
        g.fillRect(juce::Rectangle<float>(valueX - fader::capCentreLine * 0.5f,
                                          cap.getY() + 2.0f,
                                          fader::capCentreLine,
                                          cap.getHeight() - 4.0f));

        // Caption below: title, or the current value in white while dragging.
        const auto captionArea = juce::Rectangle<int>(getLocalBounds()).withTop(50);
        g.setFont(roleFont(typography::labelParamScale, juce::Font::plain,
                           typography::trackingLabelParam));
        g.setColour(dragging ? activePalette().textPrimary : activePalette().textLabel);
        g.drawText(dragging ? juce::String(juce::roundToInt(value * 100.0f))
                            : captionText,
                   captionArea, juce::Justification::centred, false);
    }

    void mouseDown(const juce::MouseEvent& e) override
    {
        dragging = true;
        setFromMouse(e);
    }

    void mouseDrag(const juce::MouseEvent& e) override { setFromMouse(e); }

    void mouseUp(const juce::MouseEvent&) override
    {
        dragging = false;
        repaint();
    }

    void mouseDoubleClick(const juce::MouseEvent&) override
    {
        value = 0.5f;
        dragging = false;
        repaint();
    }

private:
    void setFromMouse(const juce::MouseEvent& e)
    {
        const auto r = getLocalBounds().toFloat();
        const float capW = fader::capVerticalHeight;
        const float trackLeft = r.getX() + capW * 0.5f + 2.0f;
        const float trackRight = r.getRight() - capW * 0.5f - 2.0f;
        const float span = juce::jmax(1.0f, trackRight - trackLeft);
        value = juce::jlimit(0.0f, 1.0f, (e.position.x - trackLeft) / span);
        repaint();
    }

    float value = 0.68f;
    bool dragging = false;
    juce::String captionText{ "NOISE" };
};

// ---------------------------------------------------------------------------
// LFO shape slider: narrow bar, curve icons (curve left / ramp centre / curve
// right) and a movable runner frame with a fine centre marker.
// ---------------------------------------------------------------------------
class LfoShapeSlider : public juce::Component
{
public:
    LfoShapeSlider()
    {
        setMouseCursor(juce::MouseCursor::LeftRightResizeCursor);
    }

    void paint(juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat();
        const auto frame = r.reduced(0.5f);

        // Narrow recessed bar.
        g.setColour(activePalette().controlWell);
        g.fillRoundedRectangle(frame, geometry::radiusControl);
        g.setColour(activePalette().hairline);
        g.drawRoundedRectangle(frame, geometry::radiusControl,
                               geometry::strokeHairline);

        // Square runner: side = bar height.
        const float handleSize = r.getHeight();
        const float trackLeft = r.getX() + handleSize * 0.5f;
        const float trackRight = r.getRight() - handleSize * 0.5f;
        const float centreY = r.getCentreY();

        // Curve icons: curve left, ramp centre, curve right.
        drawIconAt(g, trackLeft, 2, centreY);
        drawIconAt(g, r.getCentreX(), 0, centreY);
        drawIconAt(g, trackRight, 1, centreY);

        // Movable runner / cursor frame: full height of the bar, same corner
        // radius as the bar/dropdown so it closes flush at the edge positions.
        const float thumbX = trackLeft + value * (trackRight - trackLeft);
        const auto box = juce::Rectangle<float>(handleSize, handleSize)
                             .withCentre({ thumbX, centreY });

        // More translucent runner fill so the curve/line icons underneath are
        // only lightly dimmed.
        g.setColour(activePalette().controlCap.withAlpha(0.25f));
        g.fillRoundedRectangle(box, geometry::radiusControl);
        g.setColour(activePalette().segmented.activeBorder);
        g.drawRoundedRectangle(box.reduced(0.5f), geometry::radiusControl,
                               geometry::strokeHairline);

        // Fine centre marker: short top/bottom edge marks, half the previous
        // length; the middle stays open (no continuous line through the runner).
        const float markerLen = box.getHeight() * 0.125f;
        const float markerInset = geometry::strokeHairline;
        g.setColour(activePalette().textPrimary);
        g.fillRect(juce::Rectangle<float>(thumbX - 0.5f,
                                          box.getY() + markerInset,
                                          1.0f, markerLen));
        g.fillRect(juce::Rectangle<float>(thumbX - 0.5f,
                                          box.getBottom() - markerInset - markerLen,
                                          1.0f, markerLen));
    }

    void mouseDown(const juce::MouseEvent& e) override { setFromMouse(e); }
    void mouseDrag(const juce::MouseEvent& e) override { setFromMouse(e); }

private:
    static void drawIconAt(juce::Graphics& g, float centreX, int shapeIndex,
                           float centreY)
    {
        const auto icon = juce::Rectangle<float>(0.0f, 0.0f, 14.0f, 16.0f)
                              .withCentre({ centreX, centreY });
        const float left = icon.getX();
        const float right = icon.getRight();
        const float top = icon.getY();
        const float bottom = icon.getBottom();
        const float w = icon.getWidth();

        juce::Path path;
        if (shapeIndex == 0)
        {
            // Linear ramp (bottom-left to top-right).
            path.startNewSubPath(left, bottom);
            path.lineTo(right, top);
        }
        else if (shapeIndex == 1)
        {
            // Curve up: rises strongly, then levels off.
            path.startNewSubPath(left, bottom);
            path.cubicTo(left, top, left + w * 0.45f, top, right, top);
        }
        else
        {
            // Curve down: stays low, then rises steeply.
            path.startNewSubPath(left, bottom);
            path.cubicTo(left + w * 0.55f, bottom, right, bottom, right, top);
        }

        g.setColour(activePalette().textLabel);
        g.strokePath(path, juce::PathStrokeType(1.6f, juce::PathStrokeType::curved,
                                                juce::PathStrokeType::rounded));
    }

    void setFromMouse(const juce::MouseEvent& e)
    {
        const auto r = getLocalBounds().toFloat();
        const float handleSize = r.getHeight();
        const float trackLeft = r.getX() + handleSize * 0.5f;
        const float trackRight = r.getRight() - handleSize * 0.5f;
        const float span = juce::jmax(1.0f, trackRight - trackLeft);
        value = juce::jlimit(0.0f, 1.0f, (e.position.x - trackLeft) / span);
        repaint();
    }

    float value = 0.5f;
};

// ---------------------------------------------------------------------------
// Rotary knob: standard knob with centre readout, or a flag-driven mini knob.
// ---------------------------------------------------------------------------
class ReadoutKnob : public juce::Component
{
public:
    ReadoutKnob(const juce::String& caption, bool mini, double initialValue,
                bool showCentreReadout)
        : isMini(mini),
          hasCaption(caption.isNotEmpty()),
          centreReadoutEnabled(showCentreReadout)
    {
        slider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        slider.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
        slider.setRange(0.0, 100.0, 1.0);
        slider.setValue(initialValue, juce::dontSendNotification);
        slider.setRotaryParameters(juce::MathConstants<float>::pi * 1.2f,
                                   juce::MathConstants<float>::pi * 2.8f, true);
        slider.setLookAndFeel(&klangLookAndFeel());
        if (isMini)
            slider.getProperties().set("klangMiniKnob", true);
        addAndMakeVisible(slider);

        captionText = caption;
        captionLabel.setText(caption, juce::dontSendNotification);
        captionLabel.setJustificationType(juce::Justification::centred);
        captionLabel.setColour(juce::Label::textColourId, activePalette().textLabel);
        captionLabel.setFont(roleFont(typography::labelParamScale, juce::Font::plain,
                                      typography::trackingLabelParam));
        captionLabel.setInterceptsMouseClicks(false, false);
        captionLabel.setVisible(hasCaption);
        addAndMakeVisible(captionLabel);

        if (centreReadoutEnabled)
        {
            slider.getProperties().set("klangCentreReadout", true);

            readout.setJustificationType(juce::Justification::centred);
            readout.setColour(juce::Label::textColourId, activePalette().textPrimary);
            readout.setFont(juce::Font(
                juce::FontOptions(typography::base * typography::valueKnobCentreScale)
                    .withFeatureEnabled(juce::FontFeatureTag("tnum"))));
            readout.setInterceptsMouseClicks(false, false);
            addAndMakeVisible(readout);
            updateReadout();
        }

        // Without a permanent centre readout, the caption shows the current
        // value in white while the knob is being dragged instead of the title.
        if (hasCaption && ! centreReadoutEnabled)
        {
            slider.onDragStart = [this]
            {
                dragging = true;
                updateCaption();
            };
            slider.onDragEnd = [this]
            {
                dragging = false;
                updateCaption();
            };
        }

        slider.onValueChange = [this]
        {
            if (centreReadoutEnabled)
                updateReadout();
            if (dragging)
                updateCaption();
        };
    }

    void updateCaption()
    {
        if (! hasCaption || centreReadoutEnabled)
            return;

        captionLabel.setText(dragging
                                 ? juce::String(juce::roundToInt(slider.getValue()))
                                 : captionText,
                             juce::dontSendNotification);
        captionLabel.setColour(juce::Label::textColourId,
                               dragging ? activePalette().textPrimary
                                        : activePalette().textLabel);
    }

    void resized() override
    {
        auto r = getLocalBounds();
        if (hasCaption)
            captionLabel.setBounds(r.removeFromBottom(14));

        if (centreReadoutEnabled)
            readout.setBounds(r.withSizeKeepingCentre(
                juce::roundToInt((float) r.getWidth() * 0.55f),
                juce::roundToInt((float) r.getHeight() * 0.55f)));

        slider.setBounds(r);
    }

    // Marks the knob with the fading outer volume ring.
    void setVolumeRing(bool shouldShow)
    {
        slider.getProperties().set("klangVolumeRing", shouldShow);
        slider.repaint();
    }

    void applyPalette()
    {
        captionLabel.setColour(juce::Label::textColourId,
                               dragging ? activePalette().textPrimary
                                        : activePalette().textLabel);
        readout.setColour(juce::Label::textColourId,
                          activePalette().textPrimary);
    }

private:
    void updateReadout()
    {
        readout.setText(juce::String(juce::roundToInt(slider.getValue())),
                        juce::dontSendNotification);
    }

    juce::Slider slider;
    juce::Label captionLabel;
    juce::Label readout;
    bool isMini = false;
    bool hasCaption = false;
    bool centreReadoutEnabled = false;
    bool dragging = false;
    juce::String captionText;
};

// ---------------------------------------------------------------------------
// MOD MATRIX: active row (status bar, SOURCE, DEST, AMOUNT mini knob) plus a
// dashed + add slot underneath.
// ---------------------------------------------------------------------------
class ModMatrixPreview : public juce::Component
{
public:
    ModMatrixPreview()
        : amountKnob("AMOUNT", true, 55.0, false)
    {
        const juce::StringArray sources{ "LFO1", "ENV 1", "Velocity", "Mod Wheel" };
        const juce::StringArray dests{ "Cutoff", "Resonance", "Pitch", "Timbre" };
        for (auto* combo : { &sourceCombo, &destCombo })
        {
            combo->setLookAndFeel(&klangLookAndFeel());
            addAndMakeVisible(*combo);
        }
        sourceCombo.addItemList(sources, 1);
        sourceCombo.setSelectedId(1, juce::dontSendNotification);
        destCombo.addItemList(dests, 1);
        destCombo.setSelectedId(1, juce::dontSendNotification);
        addAndMakeVisible(amountKnob);
        updateSlotState();
    }

    void applyPalette() { amountKnob.applyPalette(); }

    void updateSlotState()
    {
        const bool on = slotActive;
        const float alpha = on ? 1.0f : 0.50f;
        sourceCombo.setEnabled(on);
        destCombo.setEnabled(on);
        amountKnob.setEnabled(on);
        sourceCombo.setAlpha(alpha);
        destCombo.setAlpha(alpha);
        amountKnob.setAlpha(alpha);
    }

    void paint(juce::Graphics& g) override
    {
        const auto headerFont = roleFont(typography::labelHelperScale,
                                         juce::Font::plain,
                                         typography::trackingLabelHelper);
        g.setFont(headerFont);
        g.setColour(activePalette().textLabel);
        g.drawText("SOURCE", sourceHeader, juce::Justification::centredLeft, false);
        g.drawText("DEST", destHeader, juce::Justification::centredLeft, false);

        // Narrow status switch on the left, slightly rounded: red when active,
        // grey like the other red switches when inactive.
        g.setColour(slotActive ? activePalette().indicatorInk : activePalette().dashed);
        g.fillRoundedRectangle(statusBar.toFloat(), 1.0f);

        // Dashed + add slot: same height and corner radius as the dropdowns.
        // Brightens on hover.
        const auto slot = addSlot.toFloat().reduced(1.0f);
        const float dashes[] = { 6.0f, 4.0f };
        juce::Path outline;
        outline.addRoundedRectangle(slot, geometry::radiusControl);
        juce::Path dashed;
        juce::PathStrokeType(1.2f).createDashedStroke(dashed, outline, dashes, 2);

        const auto slotInk = hoveringAddSlot ? activePalette().textLabel
                                             : activePalette().dashed;
        g.setColour(slotInk);
        g.fillPath(dashed);

        const float cx = slot.getCentreX();
        const float cy = slot.getCentreY();
        constexpr float arm = 11.0f;
        constexpr float thickness = 2.0f;
        g.fillRect(cx - arm * 0.5f, cy - thickness * 0.5f, arm, thickness);
        g.fillRect(cx - thickness * 0.5f, cy - arm * 0.5f, thickness, arm);
    }

    void mouseDown(const juce::MouseEvent& e) override
    {
        if (statusBar.contains(e.getPosition()))
        {
            slotActive = ! slotActive;
            updateSlotState();
            repaint();
        }
    }

    void mouseMove(const juce::MouseEvent& e) override
    {
        const bool over = addSlot.contains(e.getPosition());
        if (over != hoveringAddSlot)
        {
            hoveringAddSlot = over;
            repaint(addSlot);
        }
    }

    void mouseExit(const juce::MouseEvent&) override
    {
        if (hoveringAddSlot)
        {
            hoveringAddSlot = false;
            repaint(addSlot);
        }
    }

    void resized() override
    {
        auto area = getLocalBounds();
        auto header = area.removeFromTop(14);
        auto row = area.removeFromTop(34);

        const int contentW = row.getWidth();
        constexpr int amountW = 48;
        constexpr int statusW = 6;
        constexpr int statusGap = 4;
        constexpr int gapSD = 6;
        constexpr int gapDA = 8;

        const int amountX = row.getX() + contentW - amountW;
        const int sourceX = row.getX() + statusW + statusGap;
        const int dropdownW = (amountX - sourceX - gapSD - gapDA) / 2;
        const int destX = sourceX + dropdownW + gapSD;

        statusBar = juce::Rectangle<int>(row.getX(), row.getY() + 3, statusW, 28);
        sourceCombo.setBounds(sourceX, row.getY() + 3, dropdownW, 28);
        destCombo.setBounds(destX, row.getY() + 3, dropdownW, 28);
        // Amount knob with its caption below (title "AMOUNT", value while dragging).
        amountKnob.setBounds(amountX, row.getY(), amountW, 48);

        sourceHeader = juce::Rectangle<int>(sourceX, header.getY(), dropdownW, 14);
        destHeader = juce::Rectangle<int>(destX, header.getY(), dropdownW, 14);
        addSlot = juce::Rectangle<int>(row.getX(), row.getY() + 54,
                                       contentW, 28);
    }

private:
    juce::ComboBox sourceCombo;
    juce::ComboBox destCombo;
    ReadoutKnob amountKnob;
    juce::Rectangle<int> statusBar;
    juce::Rectangle<int> sourceHeader;
    juce::Rectangle<int> destHeader;
    juce::Rectangle<int> addSlot;
    bool slotActive = true;
    bool hoveringAddSlot = false;
};

// ---------------------------------------------------------------------------
// FX chain toggle: framed like a dropdown (controlWell + hairline), height of
// a dropdown, width fitted to its content (status bar + text + chevrons).
// The white status bar marks the active chain (red is reserved for accents).
// ---------------------------------------------------------------------------
class FxChainPreview : public juce::Component
{
public:
    FxChainPreview()
    {
        setMouseCursor(juce::MouseCursor::PointingHandCursor);
    }

    static juce::Font wordFont(int styleFlags)
    {
        // Same size as the dropdown text (ComboBox text font).
        return juce::Font(juce::FontOptions(
            typography::base * typography::valueControlScale, styleFlags));
    }

    int preferredWidth() const
    {
        constexpr float leftPad = 8.0f;
        constexpr float barW = 6.0f;
        constexpr float barGap = 8.0f;
        constexpr float gap = 5.0f;
        constexpr float rightPad = 8.0f;

        const auto bold = wordFont(juce::Font::bold);
        const auto plain = wordFont(juce::Font::plain);

        float w = leftPad + barW + barGap;
        w += juce::GlyphArrangement::getStringWidth(bold, "FX:");
        w += 7.0f;
        w += juce::GlyphArrangement::getStringWidth(plain, "ER");
        w += gap + juce::GlyphArrangement::getStringWidth(plain, ">") + gap;
        w += juce::GlyphArrangement::getStringWidth(plain, "COMP");
        w += gap + juce::GlyphArrangement::getStringWidth(plain, ">") + gap;
        w += juce::GlyphArrangement::getStringWidth(plain, "TAPE");
        w += rightPad;
        return juce::roundToInt(std::ceil(w));
    }

    void mouseDown(const juce::MouseEvent&) override
    {
        chainActive = ! chainActive;
        repaint();
    }

    void paint(juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat();
        const auto frame = r.reduced(0.5f);

        // Frame like a dropdown: controlWell fill + hairline border.
        g.setColour(activePalette().controlWell);
        g.fillRoundedRectangle(r, geometry::radiusControl);
        g.setColour(activePalette().hairline);
        g.drawRoundedRectangle(frame, geometry::radiusControl,
                               geometry::strokeHairline);

        // Narrow status indicator inside the frame.
        const auto bar = juce::Rectangle<float>(r.getX() + 8.0f, r.getY() + 4.0f,
                                                6.0f, r.getHeight() - 8.0f);
        g.setColour(chainActive ? activePalette().indicatorInk : activePalette().dashed);
        g.fillRoundedRectangle(bar, 1.0f);

        float x = bar.getRight() + 8.0f;
        const auto boldFont = wordFont(juce::Font::bold);
        const auto plainFont = wordFont(juce::Font::plain);

        auto drawWord = [&](const juce::String& text, const juce::Font& font,
                            juce::Colour colour, bool underline)
        {
            const float w = juce::GlyphArrangement::getStringWidth(font, text);
            g.setFont(font);
            g.setColour(colour);
            g.drawText(text,
                       juce::Rectangle<float>(x, r.getY(), w + 2.0f, r.getHeight()),
                       juce::Justification::centredLeft, false);
            if (underline)
            {
                g.setColour(activePalette().textPrimary);
                g.fillRect(juce::Rectangle<float>(x, r.getBottom() - 6.0f, w, 2.0f));
            }
            x += w;
        };

        drawWord("FX:", boldFont, activePalette().textPrimary, false);
        x += 7.0f;

        const auto stageColour = chainActive ? activePalette().textPrimary
                                             : activePalette().textMuted;

        drawWord("ER", plainFont, stageColour, chainActive);
        x += 5.0f;
        drawWord(">", plainFont, activePalette().textMuted, false);
        x += 5.0f;
        drawWord("COMP", plainFont, stageColour, chainActive);
        x += 5.0f;
        drawWord(">", plainFont, activePalette().textMuted, false);
        x += 5.0f;
        drawWord("TAPE", plainFont, stageColour, chainActive);
    }

private:
    bool chainActive = true;
};

// ---------------------------------------------------------------------------
// FX chain / header test: SAVE and SAVE AS action buttons plus the chain bar.
// ---------------------------------------------------------------------------
class FxHeaderPreview : public juce::Component
{
public:
    FxHeaderPreview()
    {
        for (auto* b : { &saveButton, &saveAsButton })
        {
            b->setLookAndFeel(&klangLookAndFeel());
            addAndMakeVisible(*b);
        }
        addAndMakeVisible(fxChain);
    }

    void resized() override
    {
        auto area = getLocalBounds();
        auto top = area.removeFromTop(28);
        saveButton.setBounds(top.removeFromLeft(54));
        top.removeFromLeft(8);
        saveAsButton.setBounds(top.removeFromLeft(78));
        area.removeFromTop(12);
        // Same height as a dropdown (28 px), width fitted to its content.
        fxChain.setBounds(area.getX(), area.getY(), fxChain.preferredWidth(), 28);
    }

private:
    juce::TextButton saveButton{ "SAVE" };
    juce::TextButton saveAsButton{ "SAVE AS" };
    FxChainPreview fxChain;
};

// ---------------------------------------------------------------------------
// Envelope curve switch: cycles line / bowed up / bowed down. The attack
// switch rises (bottom -> top), decay and release fall (top -> bottom).
// ---------------------------------------------------------------------------
class CurveSwitchPreview : public juce::Component
{
public:
    CurveSwitchPreview(bool shouldAscend, int initialShape)
        : ascending(shouldAscend), shape(initialShape)
    {
        setMouseCursor(juce::MouseCursor::PointingHandCursor);
    }

    void paint(juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat();
        // Scaled-down icon so the curves do not look squeezed next to the
        // fader tick marks.
        const auto icon = juce::Rectangle<float>(0.0f, 0.0f, 15.0f, 46.0f)
                              .withCentre(r.getCentre());
        drawCurveGlyph(g, icon, shape, ascending, activePalette().textLabel);
    }

    void mouseDown(const juce::MouseEvent&) override
    {
        shape = (shape + 1) % 3;
        repaint();
    }

private:
    bool ascending;
    int shape;
};

// ---------------------------------------------------------------------------
// ADSR group: four vertical faders (A / D / S / R) with three envelope curve
// switches interleaved between them (attack rises, decay + release fall).
// ---------------------------------------------------------------------------
class AdsrGroupPreview : public juce::Component
{
public:
    AdsrGroupPreview()
    {
        setMouseCursor(juce::MouseCursor::UpDownResizeCursor);

        curves[0] = std::make_unique<CurveSwitchPreview>(true, 2);  // rising, bowed down
        curves[1] = std::make_unique<CurveSwitchPreview>(false, 1); // falling, bowed up
        curves[2] = std::make_unique<CurveSwitchPreview>(false, 0); // falling, line
        for (auto& c : curves)
            addAndMakeVisible(*c);
    }

    void paint(juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat();
        constexpr int count = 4;
        constexpr float curveW = 42.5f; // fader spacing 30 + 42.5 = 72.5 (= 1.25 x 58)
        constexpr float faderW = 30.0f;
        const float totalW = faderW * count + curveW * (count - 1);
        const float groupX = r.getX() + (r.getWidth() - totalW) * 0.5f;
        const float labelH = 14.0f;
        const float trackTop = r.getY() + 10.0f;
        const float trackBottom = r.getBottom() - labelH - 6.0f;
        const float trackH = juce::jmax(1.0f, trackBottom - trackTop);
        const float trackW = (fader::trackWidthMin + fader::trackWidthMax) * 0.5f;
        // Same knob size and track line as the vertical fader.
        const float capW = miniKnobDiameter;
        const float capH = fader::capVerticalHeight;

        static const char* labels[count] = { "A", "D", "S", "R" };

        for (int i = 0; i < count; ++i)
        {
            const float cx = groupX + (float) i * (faderW + curveW)
                             + faderW * 0.5f;
            const float centreY = trackBottom - values[(size_t) i] * trackH;

            const auto track = juce::Rectangle<float>(cx - trackW * 0.5f, trackTop,
                                                      trackW, trackH);
            g.setColour(activePalette().controlWell);
            g.fillRoundedRectangle(track, 1.0f);
            g.setColour(activePalette().wellInner);
            g.drawRoundedRectangle(track, 1.0f, geometry::strokeHairline);

            g.setColour(activePalette().segmented.activeFill);
            g.fillRoundedRectangle(track.withTop(centreY), 1.0f);

            // Side tick marks like the FADER card: 11 even dashes on both
            // sides of the track, kept clear of the cap footprint.
            g.setColour(activePalette().tickScale);
            const float sideTickLen =
                (fader::tickLengthMin + fader::tickLengthMax) * 0.5f;
            const float sideTickInner = capW * 0.5f + 4.0f;
            constexpr int numSideTicks = 11;
            for (int t = 0; t < numSideTicks; ++t)
            {
                const float ty = track.getY()
                                 + (float) t / (float) (numSideTicks - 1)
                                       * track.getHeight();
                g.fillRect(cx + sideTickInner, ty - fader::tickThickness * 0.5f,
                           sideTickLen, fader::tickThickness);
                g.fillRect(cx - sideTickInner - sideTickLen,
                           ty - fader::tickThickness * 0.5f,
                           sideTickLen, fader::tickThickness);
            }

            // Cap (same as the vertical fader): contact shadow, matte cap,
            // hairline, recessed horizontal notch with a primaryWhite line.
            const auto cap = juce::Rectangle<float>(capW, capH)
                                 .withCentre({ cx, centreY });
            g.setColour(activePalette().contactShadow);
            g.fillRoundedRectangle(cap.translated(0.0f, 1.0f),
                                   geometry::radiusFaderCap);
            g.setColour(activePalette().controlCap);
            g.fillRoundedRectangle(cap, geometry::radiusFaderCap);
            g.setColour(activePalette().capEdge);
            g.drawRoundedRectangle(cap, geometry::radiusFaderCap,
                                   geometry::strokeHairline);

            const auto notch = juce::Rectangle<float>(cap.getX() + 3.0f,
                                                      centreY - 2.0f,
                                                      cap.getWidth() - 6.0f, 4.0f);
            g.setColour(activePalette().wellInner);
            g.fillRoundedRectangle(notch, 1.0f);
            g.setColour(activePalette().knobPointer);
            g.fillRect(notch.reduced(1.0f, 1.0f));

            const bool showValue = dragIndex == i;
            g.setFont(roleFont(typography::labelParamScale, juce::Font::plain, 0.0f));
            g.setColour(showValue ? activePalette().textPrimary : activePalette().textLabel);
            g.drawText(showValue
                           ? juce::String(juce::roundToInt(values[(size_t) i] * 100.0f))
                           : juce::String(labels[i]),
                       juce::Rectangle<float>(cx - faderW * 0.5f,
                                              r.getBottom() - labelH, faderW, labelH),
                       juce::Justification::centred, false);
        }
    }

    void resized() override
    {
        const auto r = getLocalBounds().toFloat();
        constexpr int count = 4;
        constexpr float curveW = 42.5f; // fader spacing 30 + 42.5 = 72.5 (= 1.25 x 58)
        constexpr float faderW = 30.0f;
        const float totalW = faderW * count + curveW * (count - 1);
        const float groupX = r.getX() + (r.getWidth() - totalW) * 0.5f;
        const float labelH = 14.0f;
        const float trackTop = r.getY() + 10.0f;
        const float trackBottom = r.getBottom() - labelH - 6.0f;
        const float trackH = juce::jmax(1.0f, trackBottom - trackTop);

        for (int i = 0; i < 3; ++i)
        {
            const float curveX = groupX + (float) (i + 1) * faderW
                                 + (float) i * curveW;
            curves[(size_t) i]->setBounds(juce::roundToInt(curveX),
                                          juce::roundToInt(trackTop),
                                          juce::roundToInt(curveW),
                                          juce::roundToInt(trackH));
        }
    }

    void mouseDown(const juce::MouseEvent& e) override { setFromMouse(e); }
    void mouseDrag(const juce::MouseEvent& e) override { setFromMouse(e); }

    void mouseUp(const juce::MouseEvent&) override
    {
        dragIndex = -1;
        repaint();
    }

private:
    void setFromMouse(const juce::MouseEvent& e)
    {
        const auto r = getLocalBounds().toFloat();
        constexpr int count = 4;
        constexpr float curveW = 42.5f; // fader spacing 30 + 42.5 = 72.5 (= 1.25 x 58)
        constexpr float faderW = 30.0f;
        const float totalW = faderW * count + curveW * (count - 1);
        const float groupX = r.getX() + (r.getWidth() - totalW) * 0.5f;

        int best = 0;
        float bestDist = 1.0e9f;
        for (int i = 0; i < count; ++i)
        {
            const float cx = groupX + (float) i * (faderW + curveW)
                             + faderW * 0.5f;
            const float dist = std::abs(e.position.x - cx);
            if (dist < bestDist)
            {
                bestDist = dist;
                best = i;
            }
        }

        dragIndex = best;

        const float labelH = 14.0f;
        const float trackTop = r.getY() + 10.0f;
        const float trackBottom = r.getBottom() - labelH - 6.0f;
        const float trackH = juce::jmax(1.0f, trackBottom - trackTop);
        values[(size_t) best] =
            juce::jlimit(0.0f, 1.0f, (trackBottom - e.position.y) / trackH);
        repaint();
    }

    std::array<std::unique_ptr<CurveSwitchPreview>, 3> curves;
    std::array<float, 4> values{ { 0.72f, 0.45f, 0.40f, 0.20f } };
    int dragIndex = -1;
};

// ---------------------------------------------------------------------------
// Toggle button that is more clearly recognisable as active: filled active cap
// with the same border/bevel as the segmented toggles plus a red recording dot
// on the left (like the FX badge, at normal button width).
// ---------------------------------------------------------------------------
class ToggleIndicatorButton : public juce::Button
{
public:
    ToggleIndicatorButton(const juce::String& text, bool toggles)
        : juce::Button(text)
    {
        setMouseCursor(juce::MouseCursor::PointingHandCursor);
        if (toggles)
            setClickingTogglesState(true);
    }

    void paintButton(juce::Graphics& g, bool highlighted, bool down) override
    {
        juce::ignoreUnused(highlighted);
        const auto bounds = getLocalBounds().toFloat();
        const bool on = getToggleState();

        const auto fill = on ? activePalette().segmented.activeFill : activePalette().segmented.inactiveFill;
        const auto border = on ? activePalette().segmented.activeBorder : activePalette().segmented.inactiveBorder;

        g.setColour(fill);
        g.fillRoundedRectangle(bounds, geometry::radiusControl);
        g.setColour(border);
        g.drawRoundedRectangle(bounds.reduced(0.5f), geometry::radiusControl,
                               geometry::strokeHairline);

        if (on)
        {
            g.setColour(activePalette().bevelTop);
            g.drawHorizontalLine((int) std::round(bounds.getY()) + 1,
                                 bounds.getX() + 1.0f, bounds.getRight() - 1.0f);
        }

        if (down)
        {
            g.setColour(activePalette().controlWell.withMultipliedBrightness(1.02f));
            g.fillRoundedRectangle(bounds, geometry::radiusControl);
        }

        // Red recording dot on the left while active.
        if (on)
        {
            const float dotSize = 8.0f;
            const auto dot = juce::Rectangle<float>(dotSize, dotSize)
                                 .withCentre({ bounds.getX() + 14.0f,
                                               bounds.getCentreY() });
            g.setColour(activePalette().accentRed);
            g.fillEllipse(dot);
        }

        const auto fontHeight =
            juce::jmin(16.0f, (float) getHeight() * 0.85f);
        g.setFont(juce::Font(juce::FontOptions(fontHeight)));
        g.setColour(on ? activePalette().segmented.activeText : activePalette().segmented.inactiveText);
        g.drawFittedText(getButtonText(), getLocalBounds(),
                         juce::Justification::centred, 1, 0.8f);
    }
};

// ---------------------------------------------------------------------------
// Header volume level meter: white fill from the bottom up to the current
// level; when the level hits the top a thicker white over-load bar appears at
// the top edge, lingers briefly and then fades away.
// ---------------------------------------------------------------------------
class HeaderLevelMeter : public juce::Component, private juce::Timer
{
public:
    HeaderLevelMeter()
    {
        startTimerHz(30);
    }

    ~HeaderLevelMeter() override { stopTimer(); }

    void paint(juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat();
        const auto frame = r.reduced(0.5f);

        // Recessed narrow bar.
        g.setColour(activePalette().controlWell);
        g.fillRoundedRectangle(r, geometry::radiusControl);
        g.setColour(activePalette().hairline);
        g.drawRoundedRectangle(frame, geometry::radiusControl,
                               geometry::strokeHairline);

        const auto inner = r.reduced(2.0f);

        if (inner.getWidth() <= 0.0f || inner.getHeight() <= 0.0f)
            return;

        // White fill from the bottom up to the current level.
        const float fillH = inner.getHeight() * level;

        if (fillH > 0.5f)
        {
            juce::Graphics::ScopedSaveState ss(g);
            juce::Path clip;
            clip.addRoundedRectangle(inner, geometry::radiusControl * 0.5f);
            g.reduceClipRegion(clip);
            g.setColour(activePalette().indicatorInk);
            g.fillRect(inner.withTop(inner.getBottom() - fillH));
        }

        // Over-load bar at the top: reaches all the way to the top edge of the
        // frame (clipped by the outer rounded shape), lingers and fades out.
        const auto now = juce::Time::getMillisecondCounter();

        if (overloadUntilMs != 0 && now < overloadUntilMs)
        {
            const float remaining =
                (float) (overloadUntilMs - now) / (float) overloadLingerMs;
            const float alpha = juce::jlimit(0.0f, 1.0f, remaining * 4.0f);
            const float barH = inner.getY() - r.getY()
                               + juce::jmin(1.5f, inner.getHeight() * 0.1f);
            juce::Graphics::ScopedSaveState ss(g);
            juce::Path clip;
            clip.addRoundedRectangle(r, geometry::radiusControl);
            g.reduceClipRegion(clip);
            g.setColour(activePalette().indicatorInk.withAlpha(alpha));
            g.fillRect(juce::Rectangle<float>(r.getX(), r.getY(), r.getWidth(), barH));
        }
    }

private:
    void timerCallback() override
    {
        ++tick;

        // Demo signal: gentle wobble with an over-load spike every ~4 s.
        float next = 0.42f + 0.22f * std::sin((float) tick * 0.11f)
                     + 0.10f * std::sin((float) tick * 0.29f);

        if (tick % 120 == 0)
            next = 1.0f;

        level = juce::jlimit(0.0f, 1.0f, next);

        if (next >= 0.999f)
            overloadUntilMs = juce::Time::getMillisecondCounter() + overloadLingerMs;

        repaint();
    }

    static constexpr juce::uint32 overloadLingerMs = 700;
    float level = 0.0f;
    int tick = 0;
    juce::uint32 overloadUntilMs = 0;
};

// ---------------------------------------------------------------------------
// Header settings button: square, framed like a control; sliders (EQ-style)
// icon instead of three dots.
// ---------------------------------------------------------------------------
class HeaderSettingsButton : public juce::Button
{
public:
    HeaderSettingsButton() : juce::Button("settings")
    {
        setMouseCursor(juce::MouseCursor::PointingHandCursor);
    }

    void paintButton(juce::Graphics& g, bool highlighted, bool down) override
    {
        const auto r = getLocalBounds().toFloat();
        const bool hot = highlighted || down;

        const auto fillColour =
            down ? activePalette().controlWell.withMultipliedBrightness(1.02f)
                 : activePalette().controlWell;

        g.setColour(fillColour);
        g.fillRoundedRectangle(r, geometry::radiusControl);
        g.setColour(activePalette().hairline);
        g.drawRoundedRectangle(r.reduced(0.5f), geometry::radiusControl,
                               geometry::strokeHairline);

        // Filled gear icon (Zahnrad) with centre hole, in the darker muted
        // grey so it does not stick out too much; brighter on hover/press.
        const auto ink = hot ? activePalette().textLabel : activePalette().textMuted;
        const auto c = r.getCentre();
        const float unit = juce::jmin(r.getWidth(), r.getHeight());
        const float bodyR = unit * 0.19f;
        const float holeR = unit * 0.085f;
        const float toothW = unit * 0.11f;
        const float toothL = unit * 0.135f;
        constexpr int teeth = 8;

        juce::Path gear;
        gear.addEllipse(c.x - bodyR, c.y - bodyR, bodyR * 2.0f, bodyR * 2.0f);

        for (int i = 0; i < teeth; ++i)
        {
            const float angle =
                (float) i * juce::MathConstants<float>::twoPi / (float) teeth;
            juce::Path tooth;
            tooth.addRoundedRectangle(c.x + bodyR * 0.55f, c.y - toothW * 0.5f,
                                      toothL, toothW, toothW * 0.35f);
            tooth.applyTransform(juce::AffineTransform::rotation(angle, c.x, c.y));
            gear.addPath(tooth);
        }

        g.setColour(ink);
        g.fillPath(gear);

        g.setColour(fillColour);
        g.fillEllipse(c.x - holeR, c.y - holeR, holeR * 2.0f, holeR * 2.0f);
    }
};

// ---------------------------------------------------------------------------
// Complex preset dropdown list: sub-folders with '>' arrow, currently selected
// item (white bar + highlight) and a scrollbar for long lists. Hovering an
// entry shows a themed side tooltip card with its description.
// ---------------------------------------------------------------------------
class PresetListPreview : public juce::Component
{
public:
    struct Row
    {
        juce::String text;
        bool folder = false;
        bool selected = false;
        juce::String description;
    };

    PresetListPreview()
    {
        rows = {
            { "Braids", true, false, "Unterordner: klicken zum Aufklappen" },
            { "Plaits", true, false, "Unterordner: klicken zum Aufklappen" },
            { "Tutorial", true, false, "Unterordner: klicken zum Aufklappen" },
            { "Init", false, true, "Grundzustand des Synthesizers" },
            { "2 MasterFX Lab Stereo Copy...", false, false, "Master-FX-Kette, Stereo-Variante" },
            { "Bright Pad", false, false,
              juce::String::fromUTF8("Heller, weicher Fl\xc3\xa4" "chenklang") },
            { "Deep Bass", false, false, "Tiefer, satter Bass" },
            { "Glass Bell", false, false, "Glasklarer Glockenklang" },
            { "Hard Lead", false, false, "Kantige Lead-Stimme" },
            { "Soft Strings", false, false,
              juce::String::fromUTF8("Weiche Streicherfl\xc3\xa4" "che") },
            { "Twinkle Keys", false, false, "Funkelndes Tasten-Preset" },
            { "Warm Organ", false, false,
              juce::String::fromUTF8("Warme Orgel mit Rotation") },
            { "Wide Chorus", false, false, "Breiter Chorus-Effekt" },
            { "Zap FX", false, false, "Kurzer Zap-Effekt" }
        };

        for (int i = 0; i < (int) rows.size(); ++i)
            if (rows[(size_t) i].selected)
                selectedRow = i;
    }

    void paint(juce::Graphics& g) override
    {
        const auto bounds = getLocalBounds().toFloat();
        const auto r = bounds.withWidth(listWidth);

        // Popup-like panel with subtle contact shadow.
        g.setColour(activePalette().contactShadow);
        g.fillRoundedRectangle(r.translated(0.0f, 2.0f), geometry::radiusControl);
        g.setColour(activePalette().panel);
        g.fillRoundedRectangle(r, geometry::radiusControl);

        const int visible = juce::jmax(1, (int) (r.getHeight() / rowH));
        const int total = (int) rows.size();
        const int maxOffset = juce::jmax(0, total - visible);
        scrollOffset = juce::jlimit(0, maxOffset, scrollOffset);

        {
            juce::Graphics::ScopedSaveState ss(g);
            juce::Path clip;
            clip.addRoundedRectangle(r, geometry::radiusControl);
            g.reduceClipRegion(clip);

            const auto font = roleFont(typography::valueControlScale,
                                       juce::Font::plain, 0.0f);

            for (int i = 0; i < visible; ++i)
            {
                const int idx = scrollOffset + i;

                if (idx >= total)
                    break;

                const auto& row = rows[(size_t) idx];
                const auto rowArea = juce::Rectangle<float>(
                    r.getX(), r.getY() + (float) i * rowH, r.getWidth(), rowH);

                // Light-grey highlight follows the mouse; without hover it sits
                // on the currently selected entry.
                const int highlightIdx = hoveredRow >= 0 ? hoveredRow : selectedRow;

                if (idx == highlightIdx)
                {
                    g.setColour(activePalette().segmented.activeFill);
                    g.fillRect(rowArea);
                }

                if (row.selected)
                {
                    // Vertical indicator bar at the left (selected item).
                    constexpr float barW = 4.0f;
                    constexpr float barH = 18.0f;
                    g.setColour(activePalette().indicatorInk);
                    g.fillRoundedRectangle(
                        juce::Rectangle<float>(rowArea.getX() + 7.0f,
                                               rowArea.getCentreY() - barH * 0.5f,
                                               barW, barH),
                        1.0f);
                }

                g.setColour(activePalette().textPrimary);
                g.setFont(font);
                g.drawText(row.text,
                           rowArea.withTrimmedLeft(row.selected ? 15.0f : 12.0f)
                               .withTrimmedRight(22.0f),
                           juce::Justification::centredLeft, true);

                if (row.folder)
                {
                    // Sub-folder chevron '>'.
                    const float cx = rowArea.getRight() - 14.0f;
                    const float cy = rowArea.getCentreY();
                    juce::Path chev;
                    chev.startNewSubPath(cx - 2.0f, cy - 4.0f);
                    chev.lineTo(cx + 2.0f, cy);
                    chev.lineTo(cx - 2.0f, cy + 4.0f);

                    g.setColour(activePalette().textLabel);
                    g.strokePath(chev,
                                 juce::PathStrokeType(1.5f,
                                                      juce::PathStrokeType::curved,
                                                      juce::PathStrokeType::rounded));
                }
            }
        }

        // Crisp hairline frame.
        g.setColour(activePalette().hairline);
        g.drawRoundedRectangle(r.reduced(0.5f), geometry::radiusControl,
                               geometry::strokeHairline);

        // Scrollbar on the right.
        constexpr float trackW = 4.0f;
        const float trackX = r.getRight() - trackW - 3.0f;
        const auto track = juce::Rectangle<float>(trackX, r.getY() + 4.0f,
                                                  trackW, r.getHeight() - 8.0f);
        g.setColour(activePalette().controlWell);
        g.fillRoundedRectangle(track, trackW * 0.5f);

        const float thumbH = juce::jmax(
            18.0f, track.getHeight() * (float) visible / (float) total);
        const float maxThumbY = track.getHeight() - thumbH;
        const float proportion =
            maxOffset > 0 ? (float) scrollOffset / (float) maxOffset : 0.0f;
        const auto thumb = juce::Rectangle<float>(
            trackX, track.getY() + maxThumbY * proportion, trackW, thumbH);
        g.setColour(activePalette().textLabel);
        g.fillRoundedRectangle(thumb, trackW * 0.5f);

        // Right side: hovered-entry tooltip card, or the descriptive hint.
        const auto rightArea = juce::Rectangle<float>(
            listWidth + 4.0f, 0.0f,
            juce::jmax(0.0f, bounds.getWidth() - listWidth - 4.0f),
            bounds.getHeight());

        if (hoveredRow >= 0 && hoveredRow < total)
        {
            paintTooltip(g, rightArea);
        }
        else
        {
            g.setFont(roleFont(typography::labelHelperScale, juce::Font::plain,
                               typography::trackingLabelHelper));
            g.setColour(activePalette().textMuted);
            g.drawText(juce::String::fromUTF8(
                           "Preset-Dropdown: Ordner mit '>' \xc2\xb7 gew\xc3\xa4hlter Eintrag "
                           "(wei\xc3\x9f" "\xc3\xbf" "er Strich) \xc2\xb7 Scrollbar (Mausrad)"),
                       rightArea, juce::Justification::centredLeft, true);
        }
    }

    void mouseMove(const juce::MouseEvent& e) override
    {
        const int row = rowIndexAt(e.position);

        if (row != hoveredRow)
        {
            hoveredRow = row;
            repaint();
        }
    }

    void mouseExit(const juce::MouseEvent&) override
    {
        if (hoveredRow != -1)
        {
            hoveredRow = -1;
            repaint();
        }
    }

    void mouseWheelMove(const juce::MouseEvent&,
                        const juce::MouseWheelDetails& wheel) override
    {
        const int visible = juce::jmax(1, (int) ((float) getHeight() / rowH));
        const int maxOffset = juce::jmax(0, (int) rows.size() - visible);
        scrollOffset = juce::jlimit(
            0, maxOffset, scrollOffset + (wheel.deltaY > 0.0f ? -1 : 1));
        hoveredRow = rowIndexAt(getMouseXYRelative().toFloat());
        repaint();
    }

private:
    static constexpr float listWidth = 200.0f;
    static constexpr float rowH = 26.0f;

    int rowIndexAt(juce::Point<float> p) const
    {
        const auto list = juce::Rectangle<float>(0.0f, 0.0f, listWidth,
                                                 (float) getHeight());

        if (! list.contains(p))
            return -1;

        const int visible = juce::jmax(1, (int) (list.getHeight() / rowH));
        const int i = (int) std::floor((p.y - list.getY()) / rowH);

        if (i < 0 || i >= visible)
            return -1;

        const int idx = scrollOffset + i;
        return idx < (int) rows.size() ? idx : -1;
    }

    void paintTooltip(juce::Graphics& g, juce::Rectangle<float> rightArea) const
    {
        if (hoveredRow < 0 || hoveredRow >= (int) rows.size())
            return;

        const auto& row = rows[(size_t) hoveredRow];
        const int visual = hoveredRow - scrollOffset;
        const float rowCentreY = (float) visual * rowH + rowH * 0.5f;

        const float cardW = juce::jmin(320.0f, rightArea.getWidth());
        const float cardH = 48.0f;
        const float cardY = juce::jlimit(0.0f, (float) getHeight() - cardH,
                                         rowCentreY - cardH * 0.5f);
        const auto card = juce::Rectangle<float>(rightArea.getX(), cardY,
                                                 cardW, cardH);

        // Themed side card: recessed well fill + hairline, like the dropdown.
        g.setColour(activePalette().controlWell);
        g.fillRoundedRectangle(card, geometry::radiusControl);
        g.setColour(activePalette().hairline);
        g.drawRoundedRectangle(card.reduced(0.5f), geometry::radiusControl,
                               geometry::strokeHairline);

        auto inner = card.reduced(10.0f, 6.0f);
        g.setColour(activePalette().textPrimary);
        g.setFont(roleFont(typography::valueControlScale, juce::Font::bold, 0.0f));
        g.drawText(row.text, inner.removeFromTop(16.0f),
                   juce::Justification::centredLeft, true);

        g.setColour(activePalette().textLabel);
        g.setFont(roleFont(typography::labelHelperScale, juce::Font::plain,
                           typography::trackingLabelHelper));
        g.drawText(row.description, inner, juce::Justification::centredLeft, true);
    }

    std::vector<Row> rows;
    int selectedRow = 0;
    int scrollOffset = 0;
    int hoveredRow = -1;
};

// ---------------------------------------------------------------------------
// OSC model dropdown: long scrollable list with section headings, a model
// name plus a subdued one-line description per entry, hover highlight and a
// floating tooltip showing the full description text.
// ---------------------------------------------------------------------------
class OscModelDropdownPreview : public juce::Component
{
public:
    struct Entry
    {
        juce::String title;
        juce::String description;
        bool header = false;
    };

    OscModelDropdownPreview()
    {
        entries = {
            { "FILTER & COMB", {}, true },
            { "ZBPF", "Bandpass filter response excited by a waveform. - MI" },
            { "ZHPF", "Highpass filter response excited by a waveform. - MI" },
            { "ZLPF", "Lowpass filter response excited by a waveform. - MI" },
            { "ZPKF", "Peaking filter response excited by a waveform. - MI" },
            { "FORMANT & SPEECH", {}, true },
            { "SAM1", "SAM speech, word bank 1. Trigger restarts the word." },
            { "SAM2", "SAM speech, word bank 2. Trigger restarts the word. - Renaissance, Tom Burns" },
            { "VFOF", "FOF vowel speech synthesis. - MI" },
            { "VOSM", "Formant speech synthesis with a moving vocal tract. - MI" },
            { "NOISE & GRAINS", {}, true },
            { "Noise", "Variable-clock white noise through a resonant filter. - MI" },
            { "Particle", "Dust noise through all-pass or band-pass filter networks. - MI" },
            { "STRING & WIND", {}, true },
            { "String", "Inharmonic string model with a filtered noise exciter. - MI" },
            { "Modal", "Modal resonator bank with material selection. - MI" }
        };

        for (int i = 0; i < (int) entries.size(); ++i)
            if (! entries[(size_t) i].header && entries[(size_t) i].title == "SAM2")
                selectedEntry = i;
    }

    void paint(juce::Graphics& g) override
    {
        const auto bounds = getLocalBounds().toFloat();
        const float w = listWidth;

        // Closed dropdown field showing the current selection.
        {
            const auto field = juce::Rectangle<float>(0.0f, 0.0f, w, fieldH);
            g.setColour(activePalette().controlWell);
            g.fillRoundedRectangle(field, geometry::radiusControl);
            g.setColour(activePalette().hairline);
            g.drawRoundedRectangle(field.reduced(0.5f), geometry::radiusControl,
                                   geometry::strokeHairline);

            g.setColour(activePalette().textPrimary);
            g.setFont(roleFont(typography::valueControlScale, juce::Font::plain, 0.0f));
            g.drawText("SAM2", field.withTrimmedLeft(8.0f).withTrimmedRight(24.0f),
                       juce::Justification::centredLeft, true);

            const float cx = field.getRight() - 14.0f;
            const float cy = field.getCentreY();
            juce::Path arrow;
            arrow.startNewSubPath(cx - 4.0f, cy - 2.0f);
            arrow.lineTo(cx, cy + 2.0f);
            arrow.lineTo(cx + 4.0f, cy - 2.0f);
            g.setColour(activePalette().textLabel);
            g.strokePath(arrow, juce::PathStrokeType(knob::pointerThickness,
                                                     juce::PathStrokeType::curved,
                                                     juce::PathStrokeType::rounded));
        }

        const auto list = listRect();

        // Popup-like list panel.
        g.setColour(activePalette().contactShadow);
        g.fillRoundedRectangle(list.translated(0.0f, 2.0f),
                               geometry::radiusControl);
        g.setColour(activePalette().panel);
        g.fillRoundedRectangle(list, geometry::radiusControl);

        const float totalH = totalContentHeight();
        const float maxScroll = juce::jmax(0.0f, totalH - list.getHeight());
        scrollPx = juce::jlimit(0.0f, maxScroll, scrollPx);

        {
            juce::Graphics::ScopedSaveState ss(g);
            juce::Path clip;
            clip.addRoundedRectangle(list, geometry::radiusControl);
            g.reduceClipRegion(clip);

            const auto headerFont = roleFont(typography::labelParamScale,
                                             juce::Font::bold,
                                             typography::trackingSectionTitle);
            const auto titleFont = roleFont(typography::valueControlScale,
                                            juce::Font::plain, 0.0f);
            const auto descFont = roleFont(typography::labelHelperScale,
                                           juce::Font::plain,
                                           typography::trackingLabelHelper);

            const int highlightIdx = hoveredEntry >= 0 ? hoveredEntry : selectedEntry;
            float y = list.getY() - scrollPx;

            for (int i = 0; i < (int) entries.size(); ++i)
            {
                const auto& e = entries[(size_t) i];
                const float h = e.header ? headerH : modelH;
                const auto row = juce::Rectangle<float>(list.getX(), y,
                                                        list.getWidth(), h);
                y += h;

                if (row.getBottom() <= list.getY() || row.getY() >= list.getBottom())
                    continue;

                if (e.header)
                {
                    g.setFont(headerFont);
                    g.setColour(activePalette().textPrimary);
                    g.drawText(e.title, row.withTrimmedLeft(10.0f),
                               juce::Justification::centredLeft, false);

                    // Hairline underline below the section title so the
                    // sections are cleanly separated.
                    g.setColour(activePalette().hairline);
                    g.drawHorizontalLine((int) std::round(row.getBottom() - 2.0f),
                                         row.getX() + 10.0f,
                                         row.getRight() - 10.0f);
                    continue;
                }

                if (i == highlightIdx)
                {
                    g.setColour(activePalette().segmented.activeFill);
                    g.fillRect(row);
                }

                const bool selected = i == selectedEntry;
                if (selected)
                {
                    constexpr float barW = 4.0f;
                    constexpr float barH = 18.0f;
                    g.setColour(activePalette().indicatorInk);
                    g.fillRoundedRectangle(
                        juce::Rectangle<float>(row.getX() + 7.0f,
                                               row.getCentreY() - barH * 0.5f,
                                               barW, barH),
                        1.0f);
                }

                const float leftPad = selected ? 16.0f : 10.0f;
                const auto inner = row.withTrimmedLeft(leftPad).withTrimmedRight(18.0f);

                g.setFont(titleFont);
                g.setColour(activePalette().textPrimary);
                g.drawText(e.title, inner.withHeight(20.0f).translated(0.0f, 3.0f),
                           juce::Justification::centredLeft, true);

                g.setFont(descFont);
                g.setColour(activePalette().textLabel);
                g.drawText(e.description,
                           inner.withTop(inner.getY() + 21.0f).withHeight(14.0f),
                           juce::Justification::centredLeft, true);
            }
        }

        // Crisp hairline frame.
        g.setColour(activePalette().hairline);
        g.drawRoundedRectangle(list.reduced(0.5f), geometry::radiusControl,
                               geometry::strokeHairline);

        // Scrollbar on the right.
        constexpr float trackW = 4.0f;
        const float trackX = list.getRight() - trackW - 3.0f;
        const auto track = juce::Rectangle<float>(trackX, list.getY() + 4.0f,
                                                  trackW, list.getHeight() - 8.0f);
        g.setColour(activePalette().controlWell);
        g.fillRoundedRectangle(track, trackW * 0.5f);

        const float thumbH = juce::jmax(
            18.0f, track.getHeight() * list.getHeight() / juce::jmax(1.0f, totalH));
        const float maxThumbY = track.getHeight() - thumbH;
        const float proportion = maxScroll > 0.0f ? scrollPx / maxScroll : 0.0f;
        const auto thumb = juce::Rectangle<float>(
            trackX, track.getY() + maxThumbY * proportion, trackW, thumbH);
        g.setColour(activePalette().textLabel);
        g.fillRoundedRectangle(thumb, trackW * 0.5f);

        // Tooltip always beside the dropdown list (right-hand column), never
        // overlapping the list itself.
        const auto rightArea = juce::Rectangle<float>(
            listWidth + 6.0f, 0.0f,
            juce::jmax(0.0f, bounds.getWidth() - listWidth - 6.0f),
            bounds.getHeight());

        if (hoveredEntry >= 0 && hoveredEntry < (int) entries.size()
            && ! entries[(size_t) hoveredEntry].header)
        {
            paintTooltip(g, entries[(size_t) hoveredEntry], rightArea);
        }
        else
        {
            g.setFont(roleFont(typography::labelHelperScale, juce::Font::plain,
                               typography::trackingLabelHelper));
            g.setColour(activePalette().textMuted);
            g.drawText("OSC-Modell: Sektionen, Beschreibung, Tooltip neben der Liste",
                       rightArea, juce::Justification::centredLeft, true);
        }
    }

    void mouseMove(const juce::MouseEvent& e) override
    {
        const int idx = entryIndexAt(e.position);
        const int newHover =
            (idx >= 0 && ! entries[(size_t) idx].header) ? idx : -1;

        if (newHover != hoveredEntry)
        {
            hoveredEntry = newHover;
            repaint();
        }
    }

    void mouseExit(const juce::MouseEvent&) override
    {
        if (hoveredEntry != -1)
        {
            hoveredEntry = -1;
            repaint();
        }
    }

    void mouseWheelMove(const juce::MouseEvent&,
                        const juce::MouseWheelDetails& wheel) override
    {
        const auto list = listRect();
        const float maxScroll =
            juce::jmax(0.0f, totalContentHeight() - list.getHeight());
        scrollPx = juce::jlimit(0.0f, maxScroll,
                                scrollPx + (wheel.deltaY > 0.0f ? -26.0f : 26.0f));
        const int idx = entryIndexAt(getMouseXYRelative().toFloat());
        hoveredEntry = (idx >= 0 && ! entries[(size_t) idx].header) ? idx : -1;
        repaint();
    }

private:
    static constexpr float listWidth = 280.0f;
    static constexpr float fieldH = 28.0f;
    static constexpr float fieldGap = 6.0f;
    static constexpr float headerH = 22.0f;
    static constexpr float modelH = 38.0f;

    juce::Rectangle<float> listRect() const
    {
        return { 0.0f, fieldH + fieldGap,
                 listWidth,
                 juce::jmax(0.0f, (float) getHeight() - fieldH - fieldGap) };
    }

    float totalContentHeight() const
    {
        float h = 0.0f;

        for (const auto& e : entries)
            h += e.header ? headerH : modelH;

        return h;
    }

    int entryIndexAt(juce::Point<float> p) const
    {
        const auto list = listRect();

        if (! list.contains(p))
            return -1;

        float y = list.getY() - scrollPx;

        for (int i = 0; i < (int) entries.size(); ++i)
        {
            const auto& e = entries[(size_t) i];
            const float h = e.header ? headerH : modelH;

            if (p.y >= y && p.y < y + h)
                return i;

            y += h;
        }

        return -1;
    }

    void paintTooltip(juce::Graphics& g, const Entry& e,
                      juce::Rectangle<float> rightArea) const
    {
        // Vertical position aligned with the hovered entry row.
        float y = listRect().getY() - scrollPx;

        for (int i = 0; i < hoveredEntry && i < (int) entries.size(); ++i)
            y += entries[(size_t) i].header ? headerH : modelH;

        const float rowCentreY = y + modelH * 0.5f;
        const float cardW = rightArea.getWidth();
        const float cardH = juce::jmin(96.0f, (float) getHeight());
        const float cardY = juce::jlimit(0.0f, (float) getHeight() - cardH,
                                         rowCentreY - cardH * 0.5f);
        const auto card = juce::Rectangle<float>(rightArea.getX(), cardY,
                                                 cardW, cardH);

        g.setColour(activePalette().controlWell);
        g.fillRoundedRectangle(card, geometry::radiusControl);
        g.setColour(activePalette().hairline);
        g.drawRoundedRectangle(card.reduced(0.5f), geometry::radiusControl,
                               geometry::strokeHairline);

        auto inner = card.reduced(8.0f, 5.0f);
        g.setColour(activePalette().textPrimary);
        g.setFont(roleFont(typography::valueControlScale,
                           juce::Font::bold, 0.0f));
        g.drawText(e.title, inner.removeFromTop(15.0f),
                   juce::Justification::centredLeft, true);

        g.setColour(activePalette().textLabel);
        g.setFont(roleFont(typography::labelHelperScale, juce::Font::plain,
                           typography::trackingLabelHelper));
        g.drawFittedText(e.description, inner.toNearestInt(),
                         juce::Justification::topLeft, 6, 0.85f);
    }

    std::vector<Entry> entries;
    int selectedEntry = 0;
    int hoveredEntry = -1;
    float scrollPx = 0.0f;
};

// ---------------------------------------------------------------------------
// Joined segmented toggle: two or three adjacent buttons sharing one frame.
// Outer corners rounded, inner dividers square; active cell is the filled cap.
// Works horizontally and vertically.
// ---------------------------------------------------------------------------
class SegmentedGroupPreview : public juce::Component
{
public:
    SegmentedGroupPreview(juce::StringArray itemTexts, bool isVertical,
                          int initialIndex)
        : labels(std::move(itemTexts)),
          vertical(isVertical),
          activeIndex(juce::jlimit(0, juce::jmax(0, labels.size() - 1),
                                   initialIndex))
    {
        setMouseCursor(juce::MouseCursor::PointingHandCursor);
    }

    std::function<void(int)> onChange;

    void paint(juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat();
        const int count = labels.size();

        if (count <= 0 || r.getWidth() <= 1.0f || r.getHeight() <= 1.0f)
            return;

        juce::Graphics::ScopedSaveState ss(g);
        juce::Path clip;
        clip.addRoundedRectangle(r, geometry::radiusControl);
        g.reduceClipRegion(clip);

        g.setColour(activePalette().segmented.inactiveFill);
        g.fillRect(r);

        auto cellFor = [&](int i) -> juce::Rectangle<float>
        {
            if (vertical)
            {
                const float h = r.getHeight() / (float) count;
                return { r.getX(), r.getY() + (float) i * h, r.getWidth(), h };
            }

            const float w = r.getWidth() / (float) count;
            return { r.getX() + (float) i * w, r.getY(), w, r.getHeight() };
        };

        for (int i = 0; i < count; ++i)
        {
            const auto cell = cellFor(i);
            const bool active = i == activeIndex;

            if (active)
            {
                g.setColour(activePalette().segmented.activeFill);
                g.fillRect(cell);
                g.setColour(activePalette().segmented.activeBorder);
                g.drawRect(cell.reduced(0.5f), geometry::strokeHairline);

                g.setColour(activePalette().bevelTop);
                g.drawHorizontalLine((int) std::round(cell.getY()) + 1,
                                     cell.getX() + 1.0f, cell.getRight() - 1.0f);
            }

            if (i > 0)
            {
                g.setColour(activePalette().hairline);

                if (vertical)
                    g.drawHorizontalLine((int) std::round(cell.getY()),
                                         r.getX(), r.getRight());
                else
                    g.drawVerticalLine((int) std::round(cell.getX()),
                                       r.getY(), r.getBottom());
            }

            const float fontH = juce::jmin(15.0f, cell.getHeight() * 0.6f);
            g.setFont(roleFont(fontH / typography::base, juce::Font::plain, 0.0f));
            g.setColour(active ? activePalette().segmented.activeText : activePalette().segmented.inactiveText);
            g.drawFittedText(labels[i], cell.toNearestInt(),
                             juce::Justification::centred, 1, 0.85f);
        }

        // Outer frame around the whole joined group.
        g.setColour(activePalette().hairline);
        g.drawRoundedRectangle(r.reduced(0.5f), geometry::radiusControl,
                               geometry::strokeHairline);
    }

    void mouseDown(const juce::MouseEvent& e) override { setFromMouse(e); }
    void mouseDrag(const juce::MouseEvent& e) override { setFromMouse(e); }

private:
    void setFromMouse(const juce::MouseEvent& e)
    {
        const int count = labels.size();

        if (count <= 0)
            return;

        const auto r = getLocalBounds().toFloat();
        int idx = 0;

        if (vertical)
        {
            const float h = juce::jmax(1.0f, r.getHeight() / (float) count);
            idx = (int) std::floor((e.position.y - r.getY()) / h);
        }
        else
        {
            const float w = juce::jmax(1.0f, r.getWidth() / (float) count);
            idx = (int) std::floor((e.position.x - r.getX()) / w);
        }

        idx = juce::jlimit(0, count - 1, idx);

        if (idx != activeIndex)
        {
            activeIndex = idx;
            repaint();

            if (onChange != nullptr)
                onChange(activeIndex);
        }
    }

    juce::StringArray labels;
    bool vertical = false;
    int activeIndex = 0;
};

// ---------------------------------------------------------------------------
// Preview surface: header + eight token cards with the dummy controls.
// ---------------------------------------------------------------------------
class PreviewComponent : public juce::Component
{
public:
    PreviewComponent()
        : standardKnob("LEVEL", false, 64.0, true),
          miniKnob("MINI", true, 40.0, false),
          trimKnob("TRIM", true, 30.0, false),
          volumeKnob("VOLUME", false, 50.0, false)
    {
        volumeKnob.setVolumeRing(true);

        addAndMakeVisible(scope);
        addAndMakeVisible(standardKnob);
        addAndMakeVisible(miniKnob);
        addAndMakeVisible(trimKnob);
        addAndMakeVisible(volumeKnob);
        addAndMakeVisible(noiseSlider);
        addAndMakeVisible(lfoSlider);
        addAndMakeVisible(modMatrix);
        addAndMakeVisible(fxHeader);
        addAndMakeVisible(adsr);
        addAndMakeVisible(presetList);
        addAndMakeVisible(oscModel);
        addAndMakeVisible(levelMeter);
        addAndMakeVisible(settingsButton);

        addAndMakeVisible(segmentToggle);
        addAndMakeVisible(stereoMsToggle);
        addAndMakeVisible(ipsToggle);

        addAndMakeVisible(latchButton);
        addAndMakeVisible(killButton);
        latchButton.setToggleState(true, juce::dontSendNotification);

        // DROPDOWNS: variant A (full width) and variant B (prev/next).
        const juce::StringArray entries{ "CSAW", "SAM2", "LP Vintage Ladder" };
        for (auto* combo : { &comboA, &comboB })
        {
            combo->addItemList(entries, 1);
            combo->setLookAndFeel(&klangLookAndFeel());
            addAndMakeVisible(*combo);
        }
        comboA.setSelectedId(2, juce::dontSendNotification); // SAM2
        comboB.setSelectedId(1, juce::dontSendNotification); // CSAW

        for (auto* button : { &prevButton, &nextButton })
        {
            button->setLookAndFeel(&klangLookAndFeel());
            addAndMakeVisible(*button);
        }
        prevButton.setButtonText("<");
        nextButton.setButtonText(">");
        prevButton.onClick = [this] { stepSelection(-1); };
        nextButton.onClick = [this] { stepSelection(+1); };
    }

    void refreshPalette()
    {
        standardKnob.applyPalette();
        miniKnob.applyPalette();
        trimKnob.applyPalette();
        volumeKnob.applyPalette();
        modMatrix.applyPalette();

        std::function<void(juce::Component&)> repaintTree =
            [&repaintTree](juce::Component& c)
        {
            c.repaint();

            for (auto* child : c.getChildren())
                repaintTree(*child);
        };
        repaintTree(*this);
    }

    void stepSelection(int delta)
    {
        const int count = comboB.getNumItems();
        if (count <= 0)
            return;

        const int current = juce::jmax(0, comboB.getSelectedItemIndex());
        const int next = ((current + delta) % count + count) % count;
        comboB.setSelectedItemIndex(next, juce::sendNotificationSync);
    }

    void paint(juce::Graphics& g) override
    {
        g.fillAll(activePalette().bg);

        // Header.
        const auto headerTop = headerRect.withHeight(32);
        const auto headerBottom = headerRect.withY(headerRect.getY() + 32).withHeight(20);

        const auto logoFont = roleFont(typography::headerLogoScale, juce::Font::bold,
                                       typography::trackingHeaderLogo);
        g.setFont(logoFont);
        g.setColour(activePalette().textPrimary);
        g.drawText("KLANG", headerTop, juce::Justification::centredLeft, false);

        // Red square full stop right after the logo, where the period sits.
        {
            const float textWidth =
                juce::GlyphArrangement::getStringWidth(logoFont, "KLANG");
            const float textTop = (float) headerTop.getCentreY()
                                  - logoFont.getHeight() * 0.5f;
            const float baseline = textTop + logoFont.getAscent();
            const float size = logoFont.getHeight() * 0.30f;
            const auto dot = juce::Rectangle<float>(
                (float) headerTop.getX() + textWidth + 1.0f,
                baseline - size, size, size);
            g.setColour(activePalette().accentRed);
            g.fillEllipse(dot);
        }

        g.setFont(roleFont(typography::headerSubtitleScale, juce::Font::plain,
                           typography::trackingHeaderSubtitle));
        g.setColour(activePalette().textLabel);
        g.drawText("THEME V05  -  MATTE HARDWARE PREVIEW", headerBottom,
                   juce::Justification::centredLeft, false);

        // Single sparse accent::red spot outside knobs/faders: FX status badge
        // in the preview header. No other red elements are drawn.
        {
            const auto badgeInt = fxBadgeRect;
            const auto badge = badgeInt.toFloat();

            g.setColour(activePalette().controlWell);
            g.fillRoundedRectangle(badge, geometry::radiusControl);
            g.setColour(activePalette().hairline);
            g.drawRoundedRectangle(badge.reduced(0.5f), geometry::radiusControl,
                                   geometry::strokeHairline);

            const auto dot = juce::Rectangle<float>(8.0f, 8.0f)
                                 .withCentre({ badge.getX() + 14.0f,
                                               badge.getCentreY() });
            g.setColour(activePalette().accentRed);
            g.fillEllipse(dot);

            g.setFont(roleFont(typography::labelParamScale, juce::Font::bold,
                               typography::trackingLabelParam));
            g.setColour(activePalette().textPrimary);
            g.drawText("FX", badgeInt.withTrimmedLeft(26),
                       juce::Justification::centredLeft, false);
        }

        drawCard(g, scopeCard, "SCOPE 2D");
        drawCard(g, knobCard, "KNOBS");
        drawCard(g, segCard, "SEGMENTED TOGGLE");
        drawCard(g, dropdownCard, "DROPDOWNS");
        drawCard(g, noiseCard, "NOISE + TRIM");
        drawCard(g, lfoCard, "LFO SHAPE");
        drawCard(g, modCard, "MOD MATRIX");
        drawCard(g, fxCard, "FX CHAIN + HEADER");
        drawTwoPageCard(g, adsrCard, "ADSR", "ADSR2", adsrPageB);

        // Segmented helper note (explicit UTF-8 bytes for the umlaut).
        if (! segNoteRect.isEmpty())
        {
            g.setFont(roleFont(typography::labelHelperScale, juce::Font::plain,
                               typography::trackingLabelHelper));
            g.setColour(activePalette().textMuted);
            g.drawText(juce::String::fromUTF8(
                           "Aktiv = gef\xc3\xbc" "llte Kappe + hellere Kontur + obere Fase | "
                           "Inaktiv = eingelassenes Well + Haarlinie"),
                       segNoteRect, juce::Justification::centredLeft, true);
        }

        // Caption under the 3-way IPS toggle.
        if (! ipsCaptionRect.isEmpty())
        {
            g.setFont(roleFont(typography::labelParamScale, juce::Font::bold,
                               typography::trackingLabelParam));
            g.setColour(activePalette().textLabel);
            g.drawText("IPS SPEED", ipsCaptionRect,
                       juce::Justification::centred, false);
        }

        // Dropdown variant captions.
        if (! dropdownNoteA.isEmpty())
        {
            g.setFont(roleFont(typography::labelHelperScale, juce::Font::plain,
                               typography::trackingLabelHelper));
            g.setColour(activePalette().textMuted);
            g.drawText("Variante A - durchgehend (volle Breite, controlWell, hairline, Pfeil rechts)",
                       dropdownNoteA, juce::Justification::centredLeft, true);
            g.drawText("Variante B - Dropdown mit Prev/Next", dropdownNoteB,
                       juce::Justification::centredLeft, true);
        }

    }

    void resized() override
    {
        auto area = getLocalBounds();
        area.removeFromTop(16);
        area.removeFromLeft(16);
        area.removeFromRight(16);

        // The final three cards sit in a right-hand column so the window stays
        // short instead of growing taller than the screen.
        auto rightColumn = area.removeFromRight(380);
        area.removeFromRight(12);

        headerRect = area.removeFromTop(56);
        area.removeFromTop(12);

        // Header right-hand controls: settings button (rightmost), volume
        // level meter, then the FX badge.
        const int headerMidY = headerRect.getCentreY();
        settingsRect = juce::Rectangle<int>(headerRect.getRight() - 28,
                                            headerMidY - 14, 28, 28);
        // Same height as the settings button, a bit wider than before.
        meterRect = juce::Rectangle<int>(settingsRect.getX() - 10 - 16,
                                         headerMidY - 14, 16, 28);
        fxBadgeRect = juce::Rectangle<int>(meterRect.getX() - 10 - 68,
                                           headerMidY - 11, 68, 22);
        levelMeter.setBounds(meterRect);
        settingsButton.setBounds(settingsRect);

        auto row1 = area.removeFromTop(150);
        scopeCard = row1.removeFromLeft(420);
        row1.removeFromLeft(12);
        knobCard = row1;

        area.removeFromTop(12);
        segCard = area.removeFromTop(110);

        auto contentOf = [](juce::Rectangle<int> card)
        {
            auto c = card.reduced(12);
            c.removeFromTop(22);
            return c;
        };

        scope.setBounds(contentOf(scopeCard));

        auto kArea = contentOf(knobCard);
        const int knobCol = kArea.getWidth() / 3;
        auto stdArea = kArea.removeFromLeft(knobCol);
        auto volArea = kArea.removeFromLeft(knobCol);
        auto miniArea = kArea;
        standardKnob.setBounds(stdArea.withSizeKeepingCentre(88, 88));
        volumeKnob.setBounds(volArea.withSizeKeepingCentre(96, 96));
        miniKnob.setBounds(miniArea.withSizeKeepingCentre(44, 48));

        auto segArea = contentOf(segCard);
        constexpr int btnW = 112;
        constexpr int btnH = 28;
        constexpr int gap = 8;

        // Joined horizontal 3-way toggle (POLY | Free | Retrigger).
        const int segW = 330;
        segmentToggle.setBounds(segArea.getX(), segArea.getY(), segW, btnH);

        latchButton.setBounds(segArea.getX() + segW + 24, segArea.getY(),
                              btnW, btnH);
        killButton.setBounds(latchButton.getRight() + gap, segArea.getY(),
                             btnW, btnH);

        // Joined vertical 2-way toggle (Stereo / M/S) and 3-way toggle
        // (Off / 15 / 30) with caption below.
        const int vertX = killButton.getRight() + 20;
        stereoMsToggle.setBounds(vertX, segArea.getY(), 64, 56);
        const int ipsX = vertX + 64 + 16;
        ipsToggle.setBounds(ipsX, segArea.getY(), 162, btnH);
        ipsCaptionRect = juce::Rectangle<int>(ipsX, segArea.getY() + btnH + 4,
                                              162, 14);

        segNoteRect = segArea.withTop(segArea.getY() + btnH + 12);

        area.removeFromTop(12);
        dropdownCard = area.removeFromTop(300);

        auto dArea = contentOf(dropdownCard);
        constexpr int ddH = 28;
        constexpr int ddGap = 6;

        // Left half: variant A, variant B and the preset list (as before).
        auto leftCol = dArea.removeFromLeft(400);
        dArea.removeFromLeft(12);
        oscModel.setBounds(dArea);

        dropdownNoteA = leftCol.removeFromTop(16);
        comboA.setBounds(leftCol.removeFromTop(ddH));
        leftCol.removeFromTop(12);
        dropdownNoteB = leftCol.removeFromTop(16);

        // Variant B: dropdown left, two exact squares (height == dropdown height)
        // directly beside it with even compact spacing, same vertical line and the
        // same controlWell / hairline look as the dropdown (via KlangLookAndFeel).
        auto rowB = leftCol.removeFromTop(ddH);
        comboB.setBounds(rowB.removeFromLeft(400 - ddH - ddGap - ddH - ddGap / 2));
        rowB.removeFromLeft(ddGap);
        prevButton.setBounds(rowB.removeFromLeft(ddH));
        rowB.removeFromLeft(ddGap / 2); // gap between the two arrow buttons halved
        nextButton.setBounds(rowB.removeFromLeft(ddH));

        // Complex preset dropdown list (folders, selected item, scrollbar,
        // hover tooltip card on the right).
        leftCol.removeFromTop(8);
        presetList.setBounds(leftCol.removeFromTop(138));

        // NOISE + TRIM and LFO SHAPE sit side by side.
        area.removeFromTop(12);
        auto row3 = area.removeFromTop(110);
        noiseCard = row3.removeFromLeft(500);
        row3.removeFromLeft(12);
        lfoCard = row3;

        {
            auto nArea = contentOf(noiseCard);
            auto nRow = nArea.removeFromTop(64);
            constexpr int trimW = 44;
            constexpr int trimGap = 12;
            // 50 px control area + 14 px caption below (title / value).
            noiseSlider.setBounds(nRow.getX(), nRow.getY(),
                                  nRow.getWidth() - trimW - trimGap, 64);
            trimKnob.setBounds(nRow.getRight() - trimW, nRow.getY(), trimW, 64);
        }

        {
            auto lArea = contentOf(lfoCard);
            lfoSlider.setBounds(lArea.removeFromTop(32));
        }

        // Final cards stack in the right-hand column, aligned with the top of
        // the first content row; the ADSR card stretches to the window bottom.
        auto rc = rightColumn;
        rc.removeFromTop(56 + 12);
        modCard = rc.removeFromTop(160);
        rc.removeFromTop(12);
        fxCard = rc.removeFromTop(120);
        rc.removeFromTop(12);
        rc.removeFromBottom(16);
        adsrCard = rc;

        modMatrix.setBounds(contentOf(modCard));
        fxHeader.setBounds(contentOf(fxCard));
        adsr.setBounds(contentOf(adsrCard));

        // Clickable title rects for the two-page ADSR section header.
        const auto titleFont = roleFont(typography::sectionTitleScale,
                                        juce::Font::bold,
                                        typography::trackingSectionTitle);
        const int titleY = adsrCard.getY() + 12;
        const int titleH = 18;
        const int adsrAW = juce::roundToInt(
            juce::GlyphArrangement::getStringWidth(titleFont, "ADSR"));
        const int adsrBW = juce::roundToInt(
            juce::GlyphArrangement::getStringWidth(titleFont, "ADSR2"));
        adsrTitleA = juce::Rectangle<int>(adsrCard.getX() + 12, titleY,
                                          adsrAW, titleH).expanded(4, 4);
        adsrTitleB = juce::Rectangle<int>(adsrCard.getRight() - 12 - adsrBW, titleY,
                                          adsrBW, titleH).expanded(4, 4);
    }

    void mouseDown(const juce::MouseEvent& e) override
    {
        if (adsrTitleA.contains(e.getPosition()) && adsrPageB)
        {
            adsrPageB = false;
            repaint(adsrCard);
        }
        else if (adsrTitleB.contains(e.getPosition()) && ! adsrPageB)
        {
            adsrPageB = true;
            repaint(adsrCard);
        }
    }

private:
    void drawTwoPageCard(juce::Graphics& g, juce::Rectangle<int> card,
                         const juce::String& leftTitle,
                         const juce::String& rightTitle,
                         bool rightActive) const
    {
        const auto rf = card.toFloat();
        g.setColour(activePalette().panel);
        g.fillRoundedRectangle(rf, geometry::radiusPanel);
        g.setColour(activePalette().hairline);
        g.drawRoundedRectangle(rf.reduced(0.5f), geometry::radiusPanel,
                               geometry::strokeHairline);

        const auto titleFont = roleFont(typography::sectionTitleScale,
                                        juce::Font::bold,
                                        typography::trackingSectionTitle);
        const auto titleRect = card.reduced(12).withHeight(18);
        const float leftW =
            juce::GlyphArrangement::getStringWidth(titleFont, leftTitle);
        const float rightW =
            juce::GlyphArrangement::getStringWidth(titleFont, rightTitle);
        const float leftX = (float) titleRect.getX();
        const float rightX = (float) card.getRight() - 12.0f - rightW;

        g.setFont(titleFont);

        auto drawTitle = [&](const juce::String& text, float x, float w, bool active)
        {
            g.setColour(active ? activePalette().textPrimary : activePalette().textMuted);
            g.drawText(text, juce::Rectangle<float>(x, (float) titleRect.getY(),
                                                    w + 2.0f,
                                                    (float) titleRect.getHeight()),
                       juce::Justification::centredLeft, false);

            if (active)
            {
                g.setColour(activePalette().textPrimary);
                g.fillRect(juce::Rectangle<float>(
                    x, (float) titleRect.getBottom() - 2.0f, w,
                    geometry::strokeTabIndicator));
            }
        };

        drawTitle(leftTitle, leftX, leftW, ! rightActive);
        drawTitle(rightTitle, rightX, rightW, rightActive);

        // Hairline rule between the two titles.
        const float lineY = (float) titleRect.getCentreY();
        const float lineStart = leftX + leftW + 8.0f;
        const float lineEnd = rightX - 8.0f;

        if (lineEnd > lineStart)
        {
            g.setColour(activePalette().hairline);
            g.drawHorizontalLine((int) lineY, lineStart, lineEnd);
        }
    }

    void drawCard(juce::Graphics& g, juce::Rectangle<int> card,
                  const juce::String& title) const
    {
        const auto rf = card.toFloat();
        g.setColour(activePalette().panel);
        g.fillRoundedRectangle(rf, geometry::radiusPanel);
        g.setColour(activePalette().hairline);
        g.drawRoundedRectangle(rf.reduced(0.5f), geometry::radiusPanel,
                               geometry::strokeHairline);

        const auto titleFont = roleFont(typography::sectionTitleScale,
                                        juce::Font::bold,
                                        typography::trackingSectionTitle);
        const auto titleRect = card.reduced(12).withHeight(18);

        g.setFont(titleFont);
        g.setColour(activePalette().textPrimary);
        g.drawText(title, titleRect, juce::Justification::centredLeft, false);

        // Hairline rule after the title.
        const auto titleWidth = juce::GlyphArrangement::getStringWidth(titleFont, title);
        const float lineY = (float) titleRect.getCentreY();
        const float lineStart = (float) titleRect.getX() + titleWidth + 8.0f;
        const float lineEnd = (float) card.getRight() - 12.0f;

        if (lineEnd > lineStart)
        {
            g.setColour(activePalette().hairline);
            g.drawHorizontalLine((int) lineY, lineStart, lineEnd);
        }
    }

    ScopePreview scope;
    ReadoutKnob standardKnob;
    ReadoutKnob miniKnob;
    ReadoutKnob trimKnob;
    ReadoutKnob volumeKnob;
    HorizontalSliderPreview noiseSlider;
    LfoShapeSlider lfoSlider;
    SegmentedGroupPreview segmentToggle{ juce::StringArray{ "POLY", "Free", "Retrigger" }, false, 0 };
    SegmentedGroupPreview stereoMsToggle{ juce::StringArray{ "Stereo", "M/S" }, true, 0 };
    SegmentedGroupPreview ipsToggle{ juce::StringArray{ "Off", "15", "30" }, false, 0 };
    ToggleIndicatorButton latchButton{ "LATCH", true };
    ToggleIndicatorButton killButton{ "KILL", false };

    juce::ComboBox comboA;
    juce::ComboBox comboB;
    juce::TextButton prevButton{ "<" };
    juce::TextButton nextButton{ ">" };

    ModMatrixPreview modMatrix;
    FxHeaderPreview fxHeader;
    AdsrGroupPreview adsr;
    PresetListPreview presetList;
    OscModelDropdownPreview oscModel;

    HeaderLevelMeter levelMeter;
    HeaderSettingsButton settingsButton;

    juce::Rectangle<int> headerRect;
    juce::Rectangle<int> fxBadgeRect;
    juce::Rectangle<int> meterRect;
    juce::Rectangle<int> settingsRect;
    juce::Rectangle<int> scopeCard;
    juce::Rectangle<int> knobCard;
    juce::Rectangle<int> segCard;
    juce::Rectangle<int> segNoteRect;
    juce::Rectangle<int> ipsCaptionRect;
    juce::Rectangle<int> dropdownCard;
    juce::Rectangle<int> dropdownNoteA;
    juce::Rectangle<int> dropdownNoteB;
    juce::Rectangle<int> noiseCard;
    juce::Rectangle<int> lfoCard;
    juce::Rectangle<int> modCard;
    juce::Rectangle<int> fxCard;
    juce::Rectangle<int> adsrCard;
    juce::Rectangle<int> adsrTitleA;
    juce::Rectangle<int> adsrTitleB;
    bool adsrPageB = false;
};

// ---------------------------------------------------------------------------
// Scaling canvas: keeps the design at its fixed 1332x800 logical size and
// scales it uniformly to fit the window (letterboxed on saturnBlack), so all
// existing graphics scale together when the window is resized.
// ---------------------------------------------------------------------------
class PreviewCanvas : public juce::Component
{
public:
    static constexpr int designWidth  = 1332;
    static constexpr int designHeight = 800;

    PreviewCanvas()
    {
        addAndMakeVisible(preview);
        preview.setBounds(0, 0, designWidth, designHeight);
    }

    void refreshPalette()
    {
        preview.refreshPalette();
        repaint();
    }

    void paint(juce::Graphics& g) override
    {
        g.fillAll(activePalette().bg);
    }

    void resized() override
    {
        const float scale = juce::jmax(
            0.01f,
            juce::jmin((float) getWidth() / (float) designWidth,
                       (float) getHeight() / (float) designHeight));
        const float offsetX =
            ((float) getWidth() - (float) designWidth * scale) * 0.5f;
        const float offsetY =
            ((float) getHeight() - (float) designHeight * scale) * 0.5f;
        preview.setTransform(juce::AffineTransform::scale(scale)
                                 .translated(offsetX, offsetY));
    }

private:
    PreviewComponent preview;
};

// ---------------------------------------------------------------------------
// Preview window root: small palette toggle toolbar above the scaled canvas.
// ---------------------------------------------------------------------------
class PreviewRoot : public juce::Component
{
public:
    static constexpr int toolbarHeight = 40;

    PreviewRoot()
    {
        addAndMakeVisible(canvas);

        static const char* names[5] = { "V05 Dark", "Brushed Silver",
                                        "Cream", "Precision Putty",
                                        "Cream HiFi" };

        for (int i = 0; i < 5; ++i)
        {
            buttons[(size_t) i].setButtonText(names[i]);
            buttons[(size_t) i].setLookAndFeel(&klangLookAndFeel());
            buttons[(size_t) i].setClickingTogglesState(false);
            buttons[(size_t) i].onClick = [this, i] { setVariant(i); };
            addAndMakeVisible(buttons[(size_t) i]);
        }

        setVariant(0);
    }

    ~PreviewRoot() override
    {
        for (auto& button : buttons)
            button.setLookAndFeel(nullptr);
    }

    void setVariant(int index)
    {
        currentVariant = juce::jlimit(0, 4, index);
        applyPreviewPalette(currentVariant);
        klangLookAndFeel().applyPaletteColours();

        for (int i = 0; i < 5; ++i)
        {
            buttons[(size_t) i].setToggleState(i == currentVariant,
                                                juce::dontSendNotification);
            buttons[(size_t) i].repaint();
        }

        canvas.refreshPalette();
        repaint();
    }

    void paint(juce::Graphics& g) override
    {
        g.fillAll(activePalette().panel);
    }

    void resized() override
    {
        auto r = getLocalBounds();
        auto bar = r.removeFromTop(toolbarHeight);
        int x = bar.getX() + 8;

        for (auto& button : buttons)
        {
            button.setBounds(x, bar.getY() + 6, 148, 28);
            x += 156;
        }

        canvas.setBounds(r);
    }

private:
    PreviewCanvas canvas;
    std::array<juce::TextButton, 5> buttons;
    int currentVariant = 0;
};

// ---------------------------------------------------------------------------
// Window + application.
// ---------------------------------------------------------------------------
class PreviewWindow : public juce::DocumentWindow
{
public:
    PreviewWindow()
        : DocumentWindow("KLANG Theme V05 Preview",
                         activePalette().bg,
                         DocumentWindow::closeButton)
    {
        setUsingNativeTitleBar(true);
        setContentOwned(new PreviewRoot(), true);
        setResizable(true, false);
        setResizeLimits(600, 360 + PreviewRoot::toolbarHeight, 2720, 1600);
        centreWithSize(PreviewCanvas::designWidth,
                       PreviewCanvas::designHeight + PreviewRoot::toolbarHeight);
        setVisible(true);
    }

    void closeButtonPressed() override
    {
        juce::JUCEApplication::getInstance()->systemRequestedQuit();
    }
};

class PreviewApplication : public juce::JUCEApplication
{
public:
    const juce::String getApplicationName() override { return "KLANG Theme Preview"; }
    const juce::String getApplicationVersion() override { return "0.5"; }
    bool moreThanOneInstanceAllowed() override { return true; }

    void initialise(const juce::String& commandLine) override
    {
        const auto args = juce::StringArray::fromTokens(commandLine, true);
        const int snapIndex = args.indexOf("--snapshot");

        if (snapIndex >= 0)
        {
            const juce::String prefix = snapIndex + 1 < args.size()
                                            ? args[snapIndex + 1]
                                            : juce::String("klang_preview");

            static const char* suffixes[5] = { "_v05.png", "_silver.png",
                                               "_warm.png", "_putty.png",
                                               "_cream_hifi.png" };

            for (int i = 0; i < 5; ++i)
            {
                applyPreviewPalette(i);
                klangLookAndFeel().applyPaletteColours();

                PreviewComponent preview;
                preview.setSize(PreviewCanvas::designWidth,
                                PreviewCanvas::designHeight);
                preview.refreshPalette();

                const auto image =
                    preview.createComponentSnapshot(preview.getLocalBounds());
                const juce::File out(prefix + suffixes[i]);
                out.deleteFile();

                if (auto stream = out.createOutputStream())
                    juce::PNGImageFormat().writeImageToStream(image, *stream);

                std::cout << "preview snapshot -> " << out.getFullPathName()
                          << "\n";
            }

            quit();
            return;
        }

        window = std::make_unique<PreviewWindow>();
    }

    void shutdown() override
    {
        window = nullptr;
    }

    void systemRequestedQuit() override
    {
        quit();
    }

    void anotherInstanceStarted(const juce::String&) override {}

private:
    std::unique_ptr<PreviewWindow> window;
};

} // namespace

START_JUCE_APPLICATION(PreviewApplication)
