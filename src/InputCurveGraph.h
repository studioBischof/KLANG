#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

#include "PluginProcessor.h"
#include "KlangTheme.h"
#include "UiFont.h"
#include "ui/UiInteraction.h"
#include "ui/UiAccessibility.h"

namespace inputcurveui
{
inline juce::String formatCurveValue(int shape, float amount)
{
    if (shape <= 0 || std::abs(amount) <= 0.0005f)
        return "0.00";

    const juce::String number(std::abs(amount), 2);
    return (amount < 0.0f ? juce::String("-") : juce::String("+")) + number;
}

inline juce::String formatStretchValue(float stretch)
{
    if (std::abs(stretch) <= 0.0005f)
        return "0.00";

    const juce::String number(std::abs(stretch), 2);
    return (stretch > 0.0f ? juce::String("+") : juce::String("-")) + number;
}

inline juce::String shapeLongName(int shape, float amount = 0.0f)
{
    switch (shape)
    {
    case 1:
        if (std::abs(amount) <= 0.0005f)
            return "Curve";
        return amount < 0.0f ? "Logarithmic" : "Exponential";
    case 2:
        return amount < -0.0005f ? "Inverted S-curve" : "S-curve";
    default: return "Linear";
    }
}
} // namespace inputcurveui

// Input Curves page of the Mod Matrix section: transfer curve display with
// 2D draggable handles (vertical = shape strength, horizontal = stretch /
// compress), live raw/shaped MIDI marker and parameter editing.
class InputCurveGraph : public juce::Component, private juce::Timer
{
public:
    struct Handle
    {
        float x = 0.5f;   // domain coordinates (bipolar -1..1, else 0..1)
        float y = 0.5f;
        float refU = 0.5f; // base curve coordinate driven by vertical drag
    };

    explicit InputCurveGraph(MacroSixAudioProcessor& processorIn)
        : processor(processorIn)
    {
        polyui::interaction::declare(*this, polyui::interaction::Cursor::Hand,
                                     polyui::interaction::Hover::None);
        setMouseCursor(juce::MouseCursor::NormalCursor);
        setWantsKeyboardFocus(false);
        for (int s = 0; s < inputcurve::sourceCount; ++s)
        {
            shapeParams[(size_t) s] = dynamic_cast<juce::AudioParameterChoice*>(
                processor.apvts.getParameter(inputcurve::kShapeParamIds[s]));
            amountParams[(size_t) s] = dynamic_cast<juce::RangedAudioParameter*>(
                processor.apvts.getParameter(inputcurve::kAmountParamIds[s]));
            stretchParams[(size_t) s] = dynamic_cast<juce::RangedAudioParameter*>(
                processor.apvts.getParameter(inputcurve::kStretchParamIds[s]));
            shapeRaw[(size_t) s] = processor.apvts.getRawParameterValue(
                inputcurve::kShapeParamIds[s]);
            amountRaw[(size_t) s] = processor.apvts.getRawParameterValue(
                inputcurve::kAmountParamIds[s]);
            stretchRaw[(size_t) s] = processor.apvts.getRawParameterValue(
                inputcurve::kStretchParamIds[s]);
        }
        setSourceIndex(0);
        startTimerHz(30);
    }

    ~InputCurveGraph() override { stopTimer(); }

    void setSourceIndex(int index)
    {
        index = juce::jlimit(0, inputcurve::sourceCount - 1, index);

        if (index == sourceIndex && liveInitialised)
            return;

        sourceIndex = index;
        liveInitialised = true;
        setTitle(juce::String(inputcurve::kSourceNames[(size_t) sourceIndex])
                 + " curve");
        setDescription("Transfer curve for the selected controller. Drag the "
                       "handle up/down to change the strength and left/right "
                       "to stretch or compress it, double-click to reset.");
        lastRaw = -999.0f;
        lastShape = -1;
        lastAmount = -1.0f;
        lastStretch = -999.0f;
        repaint();
    }

    int getSourceIndex() const noexcept { return sourceIndex; }

    // --- State helpers -------------------------------------------------------
    int currentShape() const
    {
        const auto* raw = shapeRaw[(size_t) sourceIndex];
        return raw != nullptr
                   ? juce::jlimit(0, inputcurve::kShapeCount - 1,
                                  juce::roundToInt(raw->load()))
                   : 0;
    }

    float currentAmount() const
    {
        const auto* raw = amountRaw[(size_t) sourceIndex];
        if (raw == nullptr)
            return 0.0f;

        const float value = raw->load();
        return juce::jlimit(-1.0f, 1.0f, value);
    }

    float currentStretch() const
    {
        const auto* raw = stretchRaw[(size_t) sourceIndex];
        return raw != nullptr
                   ? juce::jlimit(-1.0f, 1.0f, raw->load())
                   : 0.0f;
    }

    juce::Rectangle<float> plotArea() const
    {
        return getLocalBounds().toFloat().reduced(12.0f, 10.0f);
    }

    float toPixelX(float value) const
    {
        const auto plot = plotArea();
        const float t = isBipolar() ? (value * 0.5f + 0.5f) : value;
        return plot.getX() + juce::jlimit(0.0f, 1.0f, t) * plot.getWidth();
    }

    float toPixelY(float value) const
    {
        const auto plot = plotArea();
        const float t = isBipolar() ? (value * 0.5f + 0.5f) : value;
        return plot.getBottom() - juce::jlimit(0.0f, 1.0f, t) * plot.getHeight();
    }

    bool isBipolar() const noexcept
    {
        return sourceIndex == inputcurve::kPitchBend;
    }

    // Handle geometry on the warped curve. The handle sits at a fixed base
    // coordinate u (0.5 for EXP/LOG, 0.25/0.75 for S); stretching moves its
    // x position via inverseWarpInput.
    std::vector<Handle> handlesFor(int shape, float amount,
                                   float stretch) const
    {
        std::vector<Handle> points;
        if (shape <= 0)
            return points; // LIN is not adjustable

        auto baseY = [shape, amount](float u)
        {
            return inputcurve::shapeValue(u, shape, amount, 0.0f);
        };

        if (shape == 2)
        {
            const float u = 0.25f;
            const float x = inputcurve::inverseWarpInput(u, stretch);
            const float y = baseY(u);

            if (isBipolar())
            {
                points.push_back({ x, y, u });
                points.push_back({ -x, -y, u });
            }
            else
            {
                points.push_back({ x, y, u });
                const float uR = 0.75f;
                points.push_back(
                    { inputcurve::inverseWarpInput(uR, stretch),
                      baseY(uR), uR });
            }
        }
        else
        {
            const float u = 0.5f;
            const float x = inputcurve::inverseWarpInput(u, stretch);
            const float y = baseY(u);
            points.push_back({ x, y, u });

            if (isBipolar())
                points.push_back({ -x, -y, u });
        }

        return points;
    }

    float shapeOutput(float raw, int shape, float amount,
                      float stretch) const
    {
        return inputcurve::apply(raw, shape, amount, stretch);
    }

    void paint(juce::Graphics& g) override
    {
        const auto bounds = getLocalBounds().toFloat();
        if (bounds.getWidth() <= 1.0f || bounds.getHeight() <= 1.0f)
            return;

        const auto ink = klangtheme::film::whitePrimary();
        g.setColour(klangtheme::graph::wellFor(this));
        g.fillRect(bounds);
        g.setColour(ink.withAlpha(klangtheme::film::alpha::displayBorder));
        g.drawRect(bounds.reduced(0.5f), 1.0f);

        const auto plot = plotArea();
        const int shape = currentShape();
        const float amount = currentAmount();
        const float stretch = currentStretch();

        // Subtle quarter grid.
        for (int i = 1; i < 4; ++i)
        {
            const float fx = plot.getX() + plot.getWidth() * (float) i / 4.0f;
            const float fy = plot.getY() + plot.getHeight() * (float) i / 4.0f;
            g.setColour(ink.withAlpha(0.08f));
            g.fillRect(fx, plot.getY(), 1.0f, plot.getHeight());
            g.fillRect(plot.getX(), fy, plot.getWidth(), 1.0f);
        }

        const float dashRef = 0.30f;
        if (isBipolar())
        {
            drawDashedLine(g, { plot.getX(), plot.getBottom() },
                           { plot.getRight(), plot.getY() },
                           ink.withAlpha(dashRef), 1.0f);
            g.setColour(ink.withAlpha(dashRef));
            g.fillRect(plot.getX(), plot.getCentreY(), plot.getWidth(), 1.0f);
            g.fillRect(plot.getCentreX(), plot.getY(), 1.0f, plot.getHeight());
        }
        else
        {
            drawDashedLine(g, { plot.getX(), plot.getBottom() },
                           { plot.getRight(), plot.getY() },
                           ink.withAlpha(dashRef), 1.0f);
        }

        // Curve.
        juce::Path path;
        const int segments = 72;
        for (int i = 0; i <= segments; ++i)
        {
            const float t = (float) i / (float) segments;
            const float x = isBipolar() ? -1.0f + 2.0f * t : t;
            const float y = inputcurve::apply(x, shape, amount, stretch);
            const juce::Point<float> p(toPixelX(x), toPixelY(y));
            if (i == 0)
                path.startNewSubPath(p);
            else
                path.lineTo(p);
        }
        g.setColour(ink);
        g.strokePath(path, juce::PathStrokeType(
                              2.0f, juce::PathStrokeType::curved,
                              juce::PathStrokeType::rounded));

        // Draggable handle(s).
        for (const auto& h : handlesFor(shape, amount, stretch))
        {
            const juce::Point<float> p(toPixelX(h.x), toPixelY(h.y));
            const float radius = (dragging ? 4.6f : 4.0f);
            g.setColour(ink);
            g.fillEllipse(p.x - radius, p.y - radius, radius * 2.0f,
                          radius * 2.0f);
        }

        // Live raw/shaped MIDI marker: hollow ring on the linear reference
        // (input) and filled dot on the curve (shaped output).
        const float raw = processor.getInputCurveSignal(sourceIndex);
        const bool showLive = isBipolar() || raw > 0.0005f;

        if (showLive)
        {
            const float clampedRaw =
                isBipolar() ? juce::jlimit(-1.0f, 1.0f, raw)
                            : juce::jlimit(0.0f, 1.0f, raw);
            const float inputY = clampedRaw;
            const float outputY =
                shapeOutput(clampedRaw, shape, amount, stretch);
            const juce::Point<float> inPos(toPixelX(clampedRaw),
                                           toPixelY(inputY));
            const juce::Point<float> outPos(toPixelX(clampedRaw),
                                            toPixelY(outputY));

            if (std::abs(inPos.y - outPos.y) > 0.5f)
            {
                g.setColour(ink.withAlpha(0.44f));
                g.fillRect(inPos.x - 0.5f,
                           juce::jmin(inPos.y, outPos.y), 1.0f,
                           std::abs(inPos.y - outPos.y));
            }

            g.setColour(ink);
            g.drawEllipse(inPos.x - 4.3f, inPos.y - 4.3f, 8.6f, 8.6f, 1.4f);
            g.fillEllipse(outPos.x - 2.9f, outPos.y - 2.9f, 5.8f, 5.8f);
        }
    }

    // --- Mouse editing -------------------------------------------------------
    void mouseDown(const juce::MouseEvent& e) override
    {
        // Only start a drag on one of the handles; a click elsewhere in the
        // graph must not jump the curve. 16 px radius = 32 px hit target.
        float bestDistance = 16.0f;
        bool hitHandle = false;
        float hitRefU = 0.5f;

        for (const auto& h :
             handlesFor(currentShape(), currentAmount(), currentStretch()))
        {
            const juce::Point<float> p(toPixelX(h.x), toPixelY(h.y));
            const float distance = p.getDistanceFrom(e.position);
            if (distance < bestDistance)
            {
                bestDistance = distance;
                hitHandle = true;
                hitRefU = h.refU;
            }
        }

        if (! hitHandle)
            return;

        beginEdit();
        dragging = true;
        dragShape = currentShape();
        dragAmount = currentAmount();
        dragStretch = currentStretch();
        dragRefU = hitRefU;
        repaint();
    }

    void mouseDrag(const juce::MouseEvent& e) override
    {
        if (! dragging)
            return;

        applyDragPoint(e.position);
    }

    void mouseUp(const juce::MouseEvent&) override
    {
        if (! dragging)
            return;

        dragging = false;
        endEdit();
        repaint();
    }

    void mouseDoubleClick(const juce::MouseEvent&) override
    {
        // Reset the current shape to its default strength and centred
        // stretch; the toggle mode stays as selected.
        keyboardActivate();
        repaint();
    }

    // --- Keyboard / accessibility --------------------------------------------
    bool canAcceptTabFocus() const
    {
        return isVisible() && isEnabled();
    }

    bool keyboardTabArrow(int delta)
    {
        if (delta == 0 || currentShape() <= 0)
            return false;

        // The shape comes from the LIN/CURVE/S toggle; arrows adjust the
        // vertical amount within the selected mode (CURVE crosses zero
        // between logarithmic and exponential, S-curve crosses zero to flip
        // its orientation).
        const float lo = -1.0f;
        const float hi = 1.0f;
        writeAmount(juce::jlimit(lo, hi,
                                 currentAmount() + (float) delta * 0.05f));
        repaint();
        return true;
    }

    bool keyboardActivate()
    {
        // Reset the active shape to its default strength and centred
        // stretch; the mode itself stays.
        if (currentShape() > 0)
        {
            writeAmount(inputcurve::kDefaultAmount);
            writeStretch(0.0f);
            repaint();
        }
        return true;
    }

    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override
    {
        return polyui::makeActionAccessibility(
            *this, juce::AccessibilityRole::button,
            [this] { keyboardActivate(); },
            [this] { return getTitle().isNotEmpty() ? getTitle()
                                                    : juce::String("Input curve"); },
            [this] {
                return getDescription().isNotEmpty()
                           ? getDescription()
                           : juce::String("Controller response curve graph");
            },
            [this] {
                auto text =
                    inputcurveui::shapeLongName(currentShape(),
                                                currentAmount())
                    + " "
                    + inputcurveui::formatCurveValue(currentShape(),
                                                     currentAmount());
                if (currentShape() > 0)
                    text += ", stretch "
                            + inputcurveui::formatStretchValue(
                                currentStretch());
                return text;
            },
            false);
    }

private:
    void drawDashedLine(juce::Graphics& g, juce::Point<float> a,
                        juce::Point<float> b, juce::Colour colour,
                        float thickness) const
    {
        const juce::Point<float> delta = b - a;
        const float length = delta.getDistanceFromOrigin();
        if (length <= 0.0f)
            return;

        const auto dir = delta / length;
        constexpr float dash = 3.5f;
        constexpr float gap = 3.5f;
        g.setColour(colour);
        for (float t = 0.0f; t < length; t += dash + gap)
        {
            const float end = juce::jmin(length, t + dash);
            g.drawLine(juce::Line<float>(a.x + dir.x * t, a.y + dir.y * t,
                                         a.x + dir.x * end,
                                         a.y + dir.y * end),
                       thickness);
        }
    }

    void beginEdit()
    {
        draggingGesture = true;
        if (auto* amount = amountParams[(size_t) sourceIndex])
            amount->beginChangeGesture();
        if (auto* stretch = stretchParams[(size_t) sourceIndex])
            stretch->beginChangeGesture();
    }

    void endEdit()
    {
        if (! draggingGesture)
            return;

        draggingGesture = false;
        if (auto* amount = amountParams[(size_t) sourceIndex])
            amount->endChangeGesture();
        if (auto* stretch = stretchParams[(size_t) sourceIndex])
            stretch->endChangeGesture();
    }

    void applyDragPoint(juce::Point<float> pos)
    {
        const auto plot = plotArea();
        if (plot.getHeight() <= 1.0f || dragShape <= 0)
            return;

        const float nx = (pos.x - plot.getX()) / plot.getWidth();
        const float ny = (plot.getBottom() - pos.y) / plot.getHeight();

        float xMag = 0.0f;
        float yMag = 0.0f;

        if (isBipolar())
        {
            const float bx = juce::jlimit(-1.0f, 1.0f, nx * 2.0f - 1.0f);
            const float by = juce::jlimit(-1.0f, 1.0f, ny * 2.0f - 1.0f);
            xMag = std::abs(bx);
            yMag = std::abs(by);
        }
        else
        {
            xMag = juce::jlimit(0.0f, 1.0f, nx);
            yMag = juce::jlimit(0.0f, 1.0f, ny);
        }

        // Horizontal drag: stretch/compress via the Möbius input warp.
        float k = 1.0f;
        if (dragShape == 2)
        {
            if (dragRefU > 0.5f)
            {
                // Right S handle (u = 0.75), k in [1/3, 3] -> x in [0.5, 0.9].
                const float x = juce::jlimit(0.5f, 0.9f, xMag);
                k = x / (3.0f * (1.0f - x));
            }
            else
            {
                // Left S handle / bipolar magnitude (u = 0.25),
                // k in [1/3, 3] -> x in [0.1, 0.5].
                const float x = juce::jlimit(0.1f, 0.5f, xMag);
                k = 3.0f * x / (1.0f - x);
            }
        }
        else
        {
            // EXP/LOG handle sits at base u = 0.5; k in [1/3, 3] ->
            // x in [0.25, 0.75].
            const float x = juce::jlimit(0.25f, 0.75f, xMag);
            k = x / (1.0f - x);
        }
        k = juce::jlimit(1.0f / inputcurve::kStretchBase,
                         inputcurve::kStretchBase, k);
        const float stretch = juce::jlimit(
            -1.0f, 1.0f,
            std::log(k) / std::log(inputcurve::kStretchBase));

        // Vertical drag: strength of the active shape.
        float amount = dragAmount;
        if (dragShape == 2)
        {
            const float base25 =
                inputcurve::shapeValue(0.25f, 2, 1.0f, 0.0f);
            if (dragRefU > 0.5f)
            {
                const float base75 =
                    inputcurve::shapeValue(0.75f, 2, 1.0f, 0.0f);
                amount = (yMag - 0.75f)
                         / juce::jmax(0.0001f, base75 - 0.75f);
            }
            else
            {
                amount = (0.25f - yMag)
                         / juce::jmax(0.0001f, 0.25f - base25);
            }
            amount = juce::jlimit(-1.0f, 1.0f, amount);
        }
        else if (dragShape == 1)
        {
            // Continuous power family: y(0.5) = 0.5^(4^amount). Positive
            // amount = exponential (below diagonal), negative = logarithmic
            // (above diagonal), zero = linear.
            const float target = juce::jlimit(0.01f, 0.99f, yMag);
            const float p = juce::jlimit(
                1.0f / inputcurve::kExponentBase,
                inputcurve::kExponentBase,
                std::log(target) / std::log(0.5f));
            amount = juce::jlimit(
                -1.0f, 1.0f,
                std::log(p) / std::log(inputcurve::kExponentBase));
        }

        if (std::abs(amount - dragAmount) > 0.0005f)
        {
            dragAmount = amount;
            writeAmount(amount);
        }
        if (std::abs(stretch - dragStretch) > 0.0005f)
        {
            dragStretch = stretch;
            writeStretch(stretch);
        }
    }

    void writeAmount(float amount)
    {
        auto* param = amountParams[(size_t) sourceIndex];
        if (param == nullptr)
            return;

        if (std::abs(currentAmount() - amount) > 0.0005f)
            param->setValueNotifyingHost(param->convertTo0to1(amount));
    }

    void writeStretch(float stretch)
    {
        auto* param = stretchParams[(size_t) sourceIndex];
        if (param == nullptr)
            return;

        if (std::abs(currentStretch() - stretch) > 0.0005f)
            param->setValueNotifyingHost(param->convertTo0to1(stretch));
    }

    void timerCallback() override
    {
        if (! isShowing())
            return;

        const float raw = processor.getInputCurveSignal(sourceIndex);
        const int shape = currentShape();
        const float amount = currentAmount();
        const float stretch = currentStretch();

        if (std::abs(raw - lastRaw) > 0.0005f || shape != lastShape
            || std::abs(amount - lastAmount) > 0.0005f
            || std::abs(stretch - lastStretch) > 0.0005f)
        {
            lastRaw = raw;
            lastShape = shape;
            lastAmount = amount;
            lastStretch = stretch;
            repaint();
        }
    }

    MacroSixAudioProcessor& processor;
    std::array<juce::AudioParameterChoice*, inputcurve::sourceCount> shapeParams{};
    std::array<juce::RangedAudioParameter*, inputcurve::sourceCount> amountParams{};
    std::array<juce::RangedAudioParameter*, inputcurve::sourceCount> stretchParams{};
    std::array<std::atomic<float>*, inputcurve::sourceCount> shapeRaw{};
    std::array<std::atomic<float>*, inputcurve::sourceCount> amountRaw{};
    std::array<std::atomic<float>*, inputcurve::sourceCount> stretchRaw{};
    int sourceIndex = 0;
    bool liveInitialised = false;
    bool dragging = false;
    bool draggingGesture = false;
    int dragShape = 0;
    float dragAmount = 0.0f;
    float dragStretch = 0.0f;
    float dragRefU = 0.5f;
    float lastRaw = -999.0f;
    int lastShape = -1;
    float lastAmount = -1.0f;
    float lastStretch = -999.0f;
};

// "CURVE" / "STRETCH" captions and bipolar value readouts under the graph.
class InputCurveReadout : public juce::Component
{
public:
    InputCurveReadout()
    {
        setInterceptsMouseClicks(false, false);
    }

    void setCurve(int shapeIn, float amountIn, float stretchIn)
    {
        if (shapeIn == shape && std::abs(amountIn - amount) < 0.0005f
            && std::abs(stretchIn - stretch) < 0.0005f)
            return;

        shape = shapeIn;
        amount = amountIn;
        stretch = stretchIn;
        repaint();
    }

    void paint(juce::Graphics& g) override
    {
        const auto bounds = getLocalBounds().toFloat();
        const auto ink = klangtheme::film::whitePrimary();
        const bool shaped = shape > 0;
        const float shownAmount = amount;

        auto drawCaption = [&](const juce::String& text, float x)
        {
            g.setColour(ink.withAlpha(0.90f));
            g.setFont(klangfont::filmLabelMediumFont(
                klangtheme::film::typography::labelScale,
                klangtheme::film::typography::trackingValue));
            g.drawText(text,
                       juce::Rectangle<float>(x, bounds.getY(), 70.0f,
                                              bounds.getHeight()),
                       juce::Justification::centredLeft, false);
        };

        auto drawValue = [&](const juce::String& text, float right)
        {
            g.setColour(ink);
            g.setFont(klangfont::filmNumeralFont(
                klangtheme::film::typography::valueScale, false));
            g.drawText(text,
                       juce::Rectangle<float>(right - 70.0f, bounds.getY(),
                                              70.0f, bounds.getHeight()),
                       juce::Justification::centredRight, false);
        };

        if (! shaped)
        {
            drawCaption("AMOUNT", 0.0f);
            drawValue("0.00", bounds.getWidth());
            return;
        }

        drawCaption("AMOUNT", 0.0f);
        drawValue(inputcurveui::formatCurveValue(shape, shownAmount), 100.0f);
        drawCaption("STRETCH", 110.0f);
        drawValue(inputcurveui::formatStretchValue(stretch),
                  bounds.getWidth());
    }

private:
    int shape = 0;
    float amount = inputcurve::kDefaultAmount;
    float stretch = 0.0f;
};
