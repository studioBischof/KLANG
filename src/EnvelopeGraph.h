#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

#include "DesignTokens.h"
#include "KlangTheme.h"
#include "EnvelopeDisplay.h"
#include "GraphToggleButton.h"
#include "UiFont.h"
#include "UiTheme.h"
#include "ui/UiInteraction.h"

// Interactive ADSR envelope display for the FILTER / AUX / AMP envelope
// panels. It mirrors the current envelope parameters, shows the Analog /
// Digital mode, and lets the user cycle the per-stage shape (Linear ->
// Curve Up -> Curve Down) by clicking the Attack, Decay or Release segment.
class EnvelopeGraph : public juce::Component,
                      private juce::Timer
{
public:
    EnvelopeGraph(juce::AudioProcessorValueTreeState& stateIn,
                  const klangenv::EnvelopeDisplayState& displayStateIn,
                  int envelopeIndexIn, const juce::String& prefix,
                  const juce::String& envModeParamId)
        : state(stateIn),
          displayState(displayStateIn),
          envelopeIndex(envelopeIndexIn),
          attackId(prefix + "Attack"),
          decayId(prefix + "Decay"),
          sustainId(prefix + "Sustain"),
          releaseId(prefix + "Release"),
          attackCurveId(prefix + "AttackCurve"),
          decayCurveId(prefix + "DecayCurve"),
          releaseCurveId(prefix + "ReleaseCurve"),
          modeId(envModeParamId)
    {
        polyui::interaction::declare(*this, polyui::interaction::Cursor::Hand,
                                     polyui::interaction::Hover::None);
        setWantsKeyboardFocus(false);
        setMouseCursor(juce::MouseCursor::NormalCursor);
        lastSlotValues.fill(-1.0f);
        lastSlotVelocity.fill(0.0f);
        refreshFromParameters();
        timerRateHz = kIdleTimerHz;
        startTimerHz(timerRateHz);
    }

    ~EnvelopeGraph() override { stopTimer(); }

    void resized() override { curvePathValid = false; }

    void paint(juce::Graphics& g) override
    {
        const auto bounds = getLocalBounds().toFloat();

        if (bounds.getWidth() <= 1.0f || bounds.getHeight() <= 1.0f)
            return;

        const float radius = klangtheme::geometry::radiusControl;
        const auto wellColour = klangtheme::graph::wellFor(this);

        if (klangtheme::filmBase)
        {
            g.setColour(wellColour);
            g.fillRect(bounds);
            g.setColour(klangtheme::film::whitePrimary().withAlpha(
                klangtheme::film::alpha::displayBorder));
            g.drawRect(bounds.reduced(0.5f), 1.0f);
        }
        else
        {
            g.setColour(wellColour);
            g.fillRoundedRectangle(bounds, radius);
            g.setColour(klangtheme::color::border::hairline);
            g.drawRoundedRectangle(bounds.reduced(0.5f), radius,
                                   klangtheme::geometry::strokeHairline);
        }

        auto inner = klangtheme::filmBase
                         ? bounds.reduced(0.5f)
                         : bounds.reduced(6.0f);
        if (inner.getWidth() <= 1.0f || inner.getHeight() <= 1.0f)
            return;

        // Film: no A/D/S/R letters in the graph (knob captions below carry
        // the stage names, like the prototype) — the plot uses the full
        // inner box right up to the frame edges so the envelope emerges from
        // the lower corners. Other themes keep the label strip.
        auto labels = klangtheme::filmBase
                          ? juce::Rectangle<float>()
                          : inner.removeFromBottom(10.0f);
        const auto plot = inner;

        // Segment dividers and labels.
        for (int i = 1; i < 4; ++i)
        {
            const float x = plot.getX()
                            + segmentBounds[(size_t) i] * plot.getWidth();
            g.setColour(klangtheme::color::text::primaryWhite.withAlpha(
                klangtheme::film::alpha::divider));
            g.drawVerticalLine(juce::roundToInt(x), plot.getY(),
                               plot.getBottom());
        }

        g.setFont(juce::Font(klangfont::options(8.0f, juce::Font::bold)));
        g.setColour(klangtheme::color::text::labelGray);

        static constexpr const char* segmentLabels[] = { "A", "D", "S", "R" };
        for (int i = 0; ! klangtheme::filmBase && i < 4; ++i)
        {
            const float mid =
                (segmentBounds[(size_t) i] + segmentBounds[(size_t) i + 1])
                * 0.5f;
            const float x = plot.getX() + mid * plot.getWidth();
            g.drawText(segmentLabels[i],
                       juce::Rectangle<float>(x - 8.0f, labels.getY(), 16.0f,
                                              labels.getHeight())
                           .toNearestInt(),
                       juce::Justification::centred, false);
        }

        // Hovered clickable segment: accent-red wash first, then the curve,
        // then a crisp red outline on top.
        auto segmentRect = [&](int segment)
        {
            const float x0 = plot.getX()
                             + segmentBounds[(size_t) segment] * plot.getWidth();
            const float x1 =
                plot.getX()
                + segmentBounds[(size_t) segment + 1] * plot.getWidth();
            return juce::Rectangle<float>(x0 + 0.5f, plot.getY() + 0.5f,
                                          juce::jmax(0.0f, x1 - x0 - 1.0f),
                                          plot.getHeight() - 1.0f);
        };

        const int hoveredSegment = effectiveHoverSegment();
        const bool hovering = hoveredSegment == 0 || hoveredSegment == 1
                              || hoveredSegment == 3;

        if (hovering)
        {
            // Only gently brighten the hovered segment's background; the
            // curve line itself carries the red highlight.
            g.setColour(klangtheme::color::text::primaryWhite.withAlpha(0.06f));
            g.fillRoundedRectangle(segmentRect(hoveredSegment), 3.0f);
        }

        if (points.size() >= 2)
        {
            const auto strokeWidth = juce::PathStrokeType(
                1.35f, juce::PathStrokeType::curved,
                juce::PathStrokeType::rounded);

            const auto pointToLocal = [&plot](const juce::Point<float>& p)
            {
                return juce::Point<float>(
                    plot.getX() + p.x * plot.getWidth(),
                    plot.getBottom() - p.y * plot.getHeight());
            };

            if (! curvePathValid)
            {
                cachedCurvePath.clear();

                for (size_t i = 0; i < points.size(); ++i)
                {
                    const auto local = pointToLocal(points[i]);

                    if (i == 0)
                        cachedCurvePath.startNewSubPath(local);
                    else
                        cachedCurvePath.lineTo(local);
                }

                curvePathValid = true;
            }

            if (klangtheme::filmBase)
            {
                // Flat gradient fill under the curve (prototype envelope
                // uses the same fill at 70 % strength).
                juce::Path areaPath(cachedCurvePath);
                areaPath.lineTo(plot.getBottomRight());
                areaPath.lineTo(plot.getBottomLeft());
                areaPath.closeSubPath();

                juce::ColourGradient fill(
                    klangtheme::film::colour::curveFillTop
                        .withMultipliedAlpha(0.7f),
                    plot.getX(), plot.getY(),
                    klangtheme::film::colour::curveFillBottom,
                    plot.getX(), plot.getBottom(), false);
                g.setGradientFill(fill);
                g.fillPath(areaPath);

                g.setColour(klangtheme::film::inkGlow().withAlpha(
                    klangtheme::film::alpha::curveGlowWash));
                g.strokePath(cachedCurvePath,
                             juce::PathStrokeType(
                                 5.0f, juce::PathStrokeType::curved,
                                 juce::PathStrokeType::rounded));
            }

            g.setColour(klangtheme::color::text::primaryWhite);
            g.strokePath(cachedCurvePath, strokeWidth);

            if (hovering)
            {
                juce::Path segmentPath;
                bool started = false;

                for (const auto& p : points)
                {
                    if (p.x < segmentBounds[(size_t) hoveredSegment] - 1.0e-4f
                        || p.x > segmentBounds[(size_t) hoveredSegment + 1]
                                     + 1.0e-4f)
                        continue;

                    const auto local = pointToLocal(p);

                    if (! started)
                    {
                        segmentPath.startNewSubPath(local);
                        started = true;
                    }
                    else
                    {
                        segmentPath.lineTo(local);
                    }
                }

                if (started)
                {
                    if (klangtheme::filmBase)
                    {
                        // Film hover preview: one continuous, solid line. On
                        // hover it starts at its widest and pulses from there
                        // (both thickness and brightness/glow oscillate).
                        constexpr double pulsePeriodMs = 1100.0;
                        float pulse = 1.0f;

                        if (getProperties().contains("filmForcePulse"))
                        {
                            pulse = juce::jlimit(
                                0.0f, 1.0f,
                                (float) getProperties()["filmForcePulse"]);
                        }
                        else
                        {
                            const double nowMs =
                                juce::Time::getMillisecondCounterHiRes();
                            const double elapsedMs =
                                juce::jmax(0.0, nowMs - filmHoverPulseStartMs);
                            const double phase =
                                std::fmod(elapsedMs, pulsePeriodMs)
                                / pulsePeriodMs;
                            pulse = 0.5f
                                    + 0.5f
                                          * (float) std::cos(
                                              juce::MathConstants<double>::twoPi
                                              * phase);
                        }

                        const float hoverThickness = 2.8f + 1.6f * pulse;
                        const float inkAlpha = 0.72f + 0.28f * pulse;

                        g.setColour(klangtheme::film::inkGlow().withAlpha(
                            0.08f + 0.08f * pulse));
                        g.strokePath(
                            segmentPath,
                            juce::PathStrokeType(
                                6.0f + 0.8f * pulse,
                                juce::PathStrokeType::curved,
                                juce::PathStrokeType::rounded));
                        g.setColour(
                            klangtheme::film::whitePrimary().withAlpha(inkAlpha));
                        g.strokePath(
                            segmentPath,
                            juce::PathStrokeType(
                                hoverThickness, juce::PathStrokeType::curved,
                                juce::PathStrokeType::rounded));
                    }
                    else
                    {
                        // Other themes keep the dashed accent-red preview.
                        const float hoverThickness = 1.8f;
                        const juce::PathStrokeType dashStroke(
                            hoverThickness, juce::PathStrokeType::curved,
                            juce::PathStrokeType::rounded);
                        const float dashes[] = { 6.0f, 8.0f };
                        juce::Path dashed;
                        dashStroke.createDashedStroke(dashed, segmentPath,
                                                      dashes, 2);
                        g.setColour(klangtheme::color::accent::red);
                        g.fillPath(dashed);
                    }
                }
            }
        }

        // Live note playheads: one dot per active voice at its current stage
        // position, on the displayed envelope curve. Voices whose release has
        // completed leave a short tail that keeps moving out of the graph.
        if (animationEnabled && (livePointCount > 0 || ! leavingDots.empty()))
        {
            constexpr float dotRadius = 2.4f;
            const auto ink = klangtheme::color::text::primaryWhite;

            const auto pointForStageProgress =
                [this](float sp) -> juce::Point<float>
            {
                const int stage = juce::jlimit(0, 3, (int) sp);
                const float progress =
                    juce::jlimit(0.0f, 1.0f, sp - (float) stage);
                const float xNorm =
                    segmentBounds[(size_t) stage]
                    + progress
                          * (segmentBounds[(size_t) stage + 1]
                             - segmentBounds[(size_t) stage]);
                float yNorm = stateDisplay.sustain;

                if (stage == 0)
                    yNorm = shapeProgress(stateDisplay.attackCurve, progress,
                                          true, stateDisplay.digital);
                else if (stage == 1)
                    yNorm = 1.0f
                            + (stateDisplay.sustain - 1.0f)
                                  * shapeProgress(stateDisplay.decayCurve,
                                                  progress, false,
                                                  stateDisplay.digital);
                else if (stage == 3)
                    yNorm = stateDisplay.sustain
                            * (1.0f
                               - shapeProgress(stateDisplay.releaseCurve,
                                               progress, false,
                                               stateDisplay.digital));

                return { xNorm, yNorm };
            };

            g.setColour(ink);

            for (int i = 0; i < livePointCount; ++i)
            {
                const float sp = juce::jlimit(
                    0.0f, 3.9999f, liveStageProgress[(size_t) i]);
                const auto n = pointForStageProgress(sp);
                const float x = plot.getX() + n.x * plot.getWidth();
                const float y = plot.getBottom() - n.y * plot.getHeight();

                g.fillEllipse(x - dotRadius, y - dotRadius, dotRadius * 2.0f,
                              dotRadius * 2.0f);
            }

            if (! leavingDots.empty())
            {
                const auto releasePoint = [this](float p) -> juce::Point<float>
                {
                    p = juce::jlimit(0.0f, 1.0f, p);
                    const float xNorm =
                        segmentBounds[3]
                        + p * (segmentBounds[4] - segmentBounds[3]);
                    const float yNorm =
                        stateDisplay.sustain
                        * (1.0f
                           - shapeProgress(stateDisplay.releaseCurve, p,
                                           false, stateDisplay.digital));
                    return { xNorm, yNorm };
                };

                const auto endPoint = releasePoint(1.0f);
                const auto beforeEnd = releasePoint(0.98f);
                juce::Point<float> tangent {
                    (endPoint.x - beforeEnd.x) / 0.02f,
                    (endPoint.y - beforeEnd.y) / 0.02f
                };

                if ((! std::isfinite(tangent.x) || ! std::isfinite(tangent.y)
                     || (std::abs(tangent.x) < 1.0e-4f
                         && std::abs(tangent.y) < 1.0e-4f)))
                    tangent = { segmentBounds[4] - segmentBounds[3],
                                -stateDisplay.sustain };

                for (const auto& dot : leavingDots)
                {
                    float xNorm = 0.0f;
                    float yNorm = 0.0f;
                    float alpha = 1.0f;

                    if (dot.stageProgress <= 4.0f)
                    {
                        const auto n =
                            releasePoint(dot.stageProgress - 3.0f);
                        xNorm = n.x;
                        yNorm = n.y;
                    }
                    else
                    {
                        const float extra = dot.stageProgress - 4.0f;
                        xNorm = endPoint.x + tangent.x * extra;
                        yNorm = endPoint.y + tangent.y * extra;
                        // Walk visibly out of the corner first, then fade in
                        // the invisible area outside before being removed.
                        constexpr float fadeStart = 0.18f;
                        const float fadeRange =
                            juce::jmax(0.01f, exitExtraLimit - fadeStart);
                        alpha = extra <= fadeStart
                                    ? 1.0f
                                    : juce::jlimit(
                                          0.0f, 1.0f,
                                          1.0f - (extra - fadeStart) / fadeRange);
                    }

                    const float x = plot.getX() + xNorm * plot.getWidth();
                    const float y = plot.getBottom() - yNorm * plot.getHeight();
                    g.setColour(ink.withAlpha(alpha));
                    g.fillEllipse(x - dotRadius, y - dotRadius,
                                  dotRadius * 2.0f, dotRadius * 2.0f);
                }
            }
        }

        if (animationButtonVisible())
            klanggraph::paintToggleButton(g, animationButtonBounds(),
                                          klanggraph::ToggleIcon::Playhead,
                                          buttonHovered, animationEnabled);
    }

    std::function<void(bool)> onAnimationToggled;

    void setAnimationEnabled(bool enabled)
    {
        if (animationEnabled == enabled)
            return;

        animationEnabled = enabled;

        if (! animationEnabled)
        {
            livePointCount = 0;
            liveStageProgress.fill(-1.0f);
        }
        else
        {
            refreshFromParameters();
        }

        updateTimerRate();
        repaint();
    }

    bool isAnimationEnabled() const noexcept { return animationEnabled; }

    void setIconMode(bool enabled)
    {
        if (iconModeEnabled == enabled)
            return;

        iconModeEnabled = enabled;

        if (! iconModeEnabled)
            buttonHovered = false;

        repaint();
    }

    void mouseEnter(const juce::MouseEvent& e) override
    {
        graphHovered = true;
        updatePointerHover(e.position);
        repaint();
    }

    void mouseMove(const juce::MouseEvent& e) override
    {
        graphHovered = true;
        updatePointerHover(e.position);
    }

    void mouseDown(const juce::MouseEvent& e) override
    {
        graphHovered = true;
        updatePointerHover(e.position);
    }

    void mouseUp(const juce::MouseEvent& e) override
    {
        graphHovered = true;
        updatePointerHover(e.position);

        if (iconModeEnabled && buttonHovered)
        {
            toggleAnimation();
            return;
        }

        const int segment = segmentAt(e.position);
        if (segment < 0)
            return;

        const juce::String& id = segment == 0 ? attackCurveId
                                              : (segment == 1 ? decayCurveId
                                                              : releaseCurveId);
        auto* choice =
            dynamic_cast<juce::AudioParameterChoice*>(state.getParameter(id));

        if (choice == nullptr || choice->choices.isEmpty())
            return;

        const int next =
            (choice->getIndex() + 1) % choice->choices.size();
        choice->setValueNotifyingHost(choice->convertTo0to1((float) next));
        refreshFromParameters();
    }

    void mouseExit(const juce::MouseEvent&) override
    {
        graphHovered = false;
        buttonHovered = false;
        setHoverSegment(-1);
        setMouseCursor(juce::MouseCursor::NormalCursor);
        repaint();
    }

    void timerCallback() override
    {
        if (! isShowing())
            return;

        // Parameter polling stays at 30 Hz while idle; only the live playhead
        // dots and the Film hover pulse need 60 Hz.
        updateTimerRate();
        refreshFromParameters();
    }

    void refreshFromParameters()
    {
        bool changed = false;
        const double nowMs = juce::Time::getMillisecondCounterHiRes();
        const double dtSec =
            lastSlotRefreshMs > 0.0
                ? juce::jlimit(0.0, 0.1, (nowMs - lastSlotRefreshMs) / 1000.0)
                : 0.0;
        lastSlotRefreshMs = nowMs;

        const float attack = rawValue(attackId);
        const float decay = rawValue(decayId);
        const float sustain = rawValue(sustainId);
        const float release = rawValue(releaseId);
        const int attackCurve = juce::jlimit(0, 2, (int) rawValue(attackCurveId));
        const int decayCurve = juce::jlimit(0, 2, (int) rawValue(decayCurveId));
        const int releaseCurve =
            juce::jlimit(0, 2, (int) rawValue(releaseCurveId));
        const int mode = juce::jlimit(0, 3, (int) rawValue(modeId));

        const Key key { attack, decay, sustain, release, attackCurve,
                        decayCurve, releaseCurve, mode };

        if (! haveKey || ! (key == lastKey))
        {
            lastKey = key;
            haveKey = true;

            const float sustainNorm =
                juce::jlimit(0.0f, 1.0f, sustain / 100.0f);
            const float aNorm = normalisedTime(attackId, attack);
            const float dNorm = normalisedTime(decayId, decay);
            const float rNorm = normalisedTime(releaseId, release);

            const float wa = 0.15f + aNorm;
            const float wd = 0.15f + dNorm;
            const float ws = 0.42f;
            const float wr = 0.15f + rNorm;
            const float total = wa + wd + ws + wr;

            segmentBounds = { 0.0f, wa / total, (wa + wd) / total,
                              (wa + wd + ws) / total, 1.0f };

            stateDisplay.attackCurve = attackCurve;
            stateDisplay.decayCurve = decayCurve;
            stateDisplay.releaseCurve = releaseCurve;
            stateDisplay.sustain = sustainNorm;
            stateDisplay.digital = (mode & 1) != 0;

            rebuildCurve(attackCurve, decayCurve, releaseCurve, sustainNorm,
                         stateDisplay.digital);
            curvePathValid = false;
            changed = true;
        }

        // Live playhead dots (also update while parameters stay unchanged).
        if (! animationEnabled)
        {
            if (livePointCount != 0)
            {
                livePointCount = 0;
                liveStageProgress.fill(-1.0f);
                changed = true;
            }

            if (! leavingDots.empty())
            {
                leavingDots.clear();
                changed = true;
            }

            lastSlotValues.fill(-1.0f);
            lastSlotVelocity.fill(0.0f);
        }
        else
        {
            float rawSlots[klangenv::kMaxDisplayVoices] {};
            const int slotCount = displayState.readSlots(
                envelopeIndex, rawSlots, klangenv::kMaxDisplayVoices);
            const float fdt = (float) dtSec;

            // Track voices by slot: when a voice finishes its release, keep
            // its playhead as a leaving dot that wanders out of the graph
            // instead of popping away on the release endpoint.
            for (int i = 0; i < slotCount; ++i)
            {
                const float newValue = rawSlots[i];
                const float oldValue = lastSlotValues[(size_t) i];

                if (newValue >= 0.0f && oldValue >= 0.0f && fdt > 1.0e-4f)
                {
                    const float delta = newValue - oldValue;

                    if (delta > 0.0f && (int) oldValue == (int) newValue)
                        lastSlotVelocity[(size_t) i] = delta / fdt;
                    else if (delta <= 0.0f)
                        lastSlotVelocity[(size_t) i] = 0.0f;
                }

                // The Surge envelope stays in the analog residual release
                // stage with phase clamped at ~1 after the audible release:
                // treat reaching that endpoint (>=3.99) like the disappearance
                // so the playhead leaves the corner immediately instead of
                // sitting there for the residual tail.
                constexpr float releaseEndThreshold = 3.99f;
                const bool reachedReleaseEnd =
                    newValue >= 0.0f && newValue >= releaseEndThreshold;
                const bool disappearedAtRelease =
                    newValue < 0.0f && oldValue >= 3.0f
                    && oldValue < releaseEndThreshold;

                if (oldValue < releaseEndThreshold
                    && (reachedReleaseEnd || disappearedAtRelease))
                {
                    LeavingDot dot;
                    dot.stageProgress = 4.0f;
                    dot.velocity = exitBeyondSpeed;
                    leavingDots.push_back(dot);
                    changed = true;
                }

                lastSlotValues[(size_t) i] = newValue;
            }

            for (int i = slotCount; i < klangenv::kMaxDisplayVoices; ++i)
                lastSlotValues[(size_t) i] = -1.0f;

            if (! leavingDots.empty())
            {
                for (size_t i = 0; i < leavingDots.size();)
                {
                    auto& dot = leavingDots[i];
                    dot.stageProgress += exitBeyondSpeed * fdt;

                    if (dot.stageProgress >= 4.0f + exitExtraLimit)
                        leavingDots.erase(leavingDots.begin()
                                          + (std::ptrdiff_t) i);
                    else
                        ++i;

                    changed = true;
                }
            }

            float fresh[klangenv::kMaxDisplayVoices];
            int count = 0;

            for (int i = 0; i < slotCount; ++i)
                if (rawSlots[i] >= 0.0f && rawSlots[i] < 3.99f)
                    fresh[count++] = rawSlots[i];

            // Unison voices usually share the exact same envelope state;
            // keep only distinct playhead positions.
            float unique[klangenv::kMaxDisplayVoices];
            int uniqueCount = 0;

            for (int i = 0; i < count; ++i)
            {
                bool duplicate = false;

                for (int u = 0; u < uniqueCount; ++u)
                    if (std::abs(unique[u] - fresh[i]) < 1.0e-4f)
                    {
                        duplicate = true;
                        break;
                    }

                if (! duplicate)
                    unique[uniqueCount++] = fresh[i];
            }

            if (uniqueCount != livePointCount)
            {
                livePointCount = uniqueCount;
                std::copy(unique, unique + uniqueCount,
                          liveStageProgress.begin());
                changed = true;
            }
            else
            {
                for (int i = 0; i < uniqueCount; ++i)
                    if (unique[i] != liveStageProgress[(size_t) i])
                    {
                        std::copy(unique, unique + uniqueCount,
                                  liveStageProgress.begin());
                        changed = true;
                        break;
                    }
            }
        }

        // Keep the solid Film hover preview pulsing while a stage is hovered.
        if (filmPulseActive())
            changed = true;

        if (changed)
            repaint();
    }

private:
    struct Key
    {
        float attack;
        float decay;
        float sustain;
        float release;
        int attackCurve;
        int decayCurve;
        int releaseCurve;
        int mode;

        bool operator==(const Key& other) const noexcept
        {
            return attack == other.attack && decay == other.decay
                   && sustain == other.sustain && release == other.release
                   && attackCurve == other.attackCurve
                   && decayCurve == other.decayCurve
                   && releaseCurve == other.releaseCurve && mode == other.mode;
        }
    };

    struct DisplayState
    {
        int attackCurve = 1;
        int decayCurve = 1;
        int releaseCurve = 1;
        float sustain = 0.3f;
        bool digital = true;
    };

    float rawValue(const juce::String& id) const noexcept
    {
        auto* value = state.getRawParameterValue(id);
        return value != nullptr ? value->load() : 0.0f;
    }

    float normalisedTime(const juce::String& id, float raw) const noexcept
    {
        auto* parameter = state.getParameter(id);
        if (parameter == nullptr)
            return 0.5f;

        return juce::jlimit(0.0f, 1.0f, parameter->convertTo0to1(raw));
    }

    static float shapeProgress(int sourceShape, float progress,
                               bool rising, bool digital)
    {
        const float p = juce::jlimit(0.0f, 1.0f, progress);
        float sp = p;

        if (sourceShape == 1)
            sp = rising ? std::sqrt(p) : 1.0f - std::sqrt(1.0f - p);
        else if (sourceShape == 2)
            sp = rising ? p * p * p : 1.0f - std::pow(1.0f - p, 3.0f);

        if (! digital)
        {
            // Analog Fast keeps the rounded, exponential-like movement;
            // Digital Fast is the crisp linear/curve shape.
            const float analog =
                (1.0f - std::exp(-4.0f * p)) / (1.0f - std::exp(-4.0f));
            sp = 0.58f * sp + 0.42f * analog;
        }

        return juce::jlimit(0.0f, 1.0f, sp);
    }

    void rebuildCurve(int attackCurve, int decayCurve, int releaseCurve,
                      float sustain, bool digital)
    {
        points.clear();
        points.reserve(160);

        const auto appendStage = [this, digital](float x0, float x1, float y0,
                                                 float y1, int shape,
                                                 bool rising)
        {
            constexpr int count = 44;

            for (int i = 0; i <= count; ++i)
            {
                const float p = (float) i / (float) count;
                const float q = shapeProgress(shape, p, rising, digital);
                points.push_back({ x0 + (x1 - x0) * p,
                                   y0 + (y1 - y0) * q });
            }
        };

        appendStage(segmentBounds[0], segmentBounds[1], 0.0f, 1.0f,
                    attackCurve, true);
        appendStage(segmentBounds[1], segmentBounds[2], 1.0f, sustain,
                    decayCurve, false);

        constexpr int sustainPoints = 8;
        for (int i = 1; i <= sustainPoints; ++i)
        {
            const float p = (float) i / (float) sustainPoints;
            points.push_back(
                { segmentBounds[2]
                      + (segmentBounds[3] - segmentBounds[2]) * p,
                  sustain });
        }

        appendStage(segmentBounds[3], segmentBounds[4], sustain, 0.0f,
                    releaseCurve, false);
    }

    juce::Rectangle<float> plotBounds() const
    {
        const auto bounds = getLocalBounds().toFloat();

        if (klangtheme::filmBase)
            return bounds.reduced(0.5f);

        auto inner = bounds.reduced(6.0f);
        inner.removeFromBottom(10.0f);
        return inner;
    }

    juce::Rectangle<float> animationButtonBounds() const
    {
        return klanggraph::toggleButtonBounds(getLocalBounds().toFloat());
    }

    bool animationButtonVisible() const noexcept
    {
        return iconModeEnabled
               && (graphHovered
                   || (bool) getProperties().getWithDefault(
                       "filmForceHover", false));
    }

    // Hover segment from the pointer, or forced by a development snapshot
    // (see KLANGRender --snapshot-film-hover ... [segment] [pulse]).
    int effectiveHoverSegment() const
    {
        const int forced = (int) getProperties().getWithDefault(
            "filmForceHoverSegment", -1);
        return forced >= 0 ? forced : hoverSegment;
    }

    bool filmPulseActive() const
    {
        if (! klangtheme::filmBase)
            return false;

        const int segment = effectiveHoverSegment();
        return segment == 0 || segment == 1 || segment == 3;
    }

    bool needsFastTimer() const noexcept
    {
        return animationEnabled || filmPulseActive();
    }

    void updateTimerRate()
    {
        const int targetHz = needsFastTimer() ? kFastTimerHz : kIdleTimerHz;

        if (timerRateHz == targetHz)
            return;

        timerRateHz = targetHz;
        startTimerHz(timerRateHz);
    }

    void updatePointerHover(juce::Point<float> position)
    {
        const bool overButton =
            animationButtonVisible() && animationButtonBounds().contains(position);

        if (buttonHovered != overButton)
        {
            buttonHovered = overButton;
            repaint();
        }

        if (overButton)
        {
            setHoverSegment(-1);
            setMouseCursor(juce::MouseCursor::PointingHandCursor);
            return;
        }

        updateHover(position);
    }

    void toggleAnimation()
    {
        setAnimationEnabled(! animationEnabled);

        if (onAnimationToggled != nullptr)
            onAnimationToggled(animationEnabled);
    }

    int segmentAt(juce::Point<float> position) const
    {
        const auto plot = plotBounds();
        if (! plot.contains(position) || plot.getWidth() <= 1.0f)
            return -1;

        const float nx =
            juce::jlimit(0.0f, 0.9999f, (position.x - plot.getX()) / plot.getWidth());

        for (int segment : { 0, 1, 3 })
            if (nx >= segmentBounds[(size_t) segment]
                && nx < segmentBounds[(size_t) segment + 1])
                return segment;

        return -1;
    }

    void updateHover(juce::Point<float> position)
    {
        setHoverSegment(segmentAt(position));
    }

    void setHoverSegment(int segment)
    {
        if (hoverSegment == segment)
            return;

        // Restart the Film hover pulse at its widest state on every new hover.
        if (klangtheme::filmBase
            && (segment == 0 || segment == 1 || segment == 3))
            filmHoverPulseStartMs = juce::Time::getMillisecondCounterHiRes();

        hoverSegment = segment;
        setMouseCursor(segment >= 0
                           ? juce::MouseCursor::PointingHandCursor
                           : juce::MouseCursor::NormalCursor);
        updateTimerRate();
        repaint();
    }

    struct LeavingDot
    {
        float stageProgress = 4.0f; // 3 + release progress; >4 walks outside
        float velocity = 1.5f;      // release progress units per second
    };

    juce::AudioProcessorValueTreeState& state;
    const klangenv::EnvelopeDisplayState& displayState;
    int envelopeIndex = klangenv::kAmpEnvelope;
    juce::String attackId;
    juce::String decayId;
    juce::String sustainId;
    juce::String releaseId;
    juce::String attackCurveId;
    juce::String decayCurveId;
    juce::String releaseCurveId;
    juce::String modeId;

    DisplayState stateDisplay;
    std::array<float, 5> segmentBounds { 0.0f, 0.25f, 0.5f, 0.72f, 1.0f };
    std::vector<juce::Point<float>> points;
    std::array<float, klangenv::kMaxDisplayVoices> liveStageProgress {};
    std::vector<LeavingDot> leavingDots;
    std::array<float, klangenv::kMaxDisplayVoices> lastSlotValues {};
    std::array<float, klangenv::kMaxDisplayVoices> lastSlotVelocity {};
    double lastSlotRefreshMs = 0.0;
    static constexpr float exitExtraLimit = 0.62f;
    static constexpr float exitBeyondSpeed = 3.2f;
    juce::Path cachedCurvePath;
    bool curvePathValid = false;
    int livePointCount = 0;
    Key lastKey {};
    bool haveKey = false;
    static constexpr int kIdleTimerHz = 30;
    static constexpr int kFastTimerHz = 60;

    int hoverSegment = -1;
    double filmHoverPulseStartMs = 0.0;
    int timerRateHz = 0;
    bool animationEnabled = false;
    bool iconModeEnabled = false;
    bool graphHovered = false;
    bool buttonHovered = false;
};
