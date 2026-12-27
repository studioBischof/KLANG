#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <sst/filters.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <numeric>
#include <vector>

#include "DesignTokens.h"
#include "GraphToggleButton.h"
#include "KlangTheme.h"
#include "PluginProcessor.h"
#include "UiTheme.h"
#include "ui/UiInteraction.h"

// Live filter response display for the FILTER section.
//
// The curve is measured through the same sst-filters units and coefficients
// that KLANG uses in the audio path, including filter type, subtype (slope /
// saturation / variant), cutoff, resonance, drive input gain and the filter
// makeup. A short logarithmic sweep + FFT keeps the graph close to the real
// response instead of using an idealised textbook curve.
class FilterResponseGraph : public juce::Component,
                            private juce::Timer
{
public:
    using FilterType = sst::filters::FilterType;
    using FilterSubType = sst::filters::FilterSubType;

    struct Measurement
    {
        FilterType type = sst::filters::fut_none;
        FilterSubType subtype = sst::filters::st_Standard;
        float cutoffHz = 1000.0f;
        float resonance = 0.0f;
        float drive01 = 0.0f;
        float makeupGain = 1.0f;
        bool oversampled = false;
    };

    explicit FilterResponseGraph(MacroSixAudioProcessor& processorIn)
        : processor(processorIn), state(processorIn.apvts)
    {
        polyui::interaction::declare(*this, polyui::interaction::Cursor::Hand,
                                     polyui::interaction::Hover::None);
        setInterceptsMouseClicks(true, true);
        setWantsKeyboardFocus(false);
        setMouseCursor(juce::MouseCursor::NormalCursor);

        spectrumLevels.assign((size_t) kCurvePoints, 0.0f);

        for (int i = 0; i < kSpectrumFftSize; ++i)
            spectrumWindow[(size_t) i] =
                0.5f
                - 0.5f
                      * std::cos(2.0f * juce::MathConstants<float>::pi
                                 * (float) i
                                 / (float) (kSpectrumFftSize - 1));

        refreshFromParameters();
        timerRateHz = kIdleTimerHz;
        startTimerHz(timerRateHz);
    }

    ~FilterResponseGraph() override
    {
        processor.setFilterSpectrumConsumerActive(false);
        stopTimer();
    }

    void resized() override { responsePathValid = false; }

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

        auto plot = bounds.reduced(5.0f);
        if (klangtheme::filmBase)
        {
            // Lines reach the left/right frame edges without a gap.
            plot.setX(bounds.getX() + 0.5f);
            plot.setWidth(juce::jmax(1.0f, bounds.getWidth() - 1.0f));
        }
        if (plot.getWidth() <= 1.0f || plot.getHeight() <= 1.0f)
            return;

        juce::Graphics::ScopedSaveState saveState(g);
        juce::Path clipPath;

        if (klangtheme::filmBase)
            clipPath.addRectangle(plot);
        else
            clipPath.addRoundedRectangle(plot, 3.0f);

        g.reduceClipRegion(clipPath);

        // 0 dB reference line.
        const float zeroNorm = (0.0f - kMinDb) / (kMaxDb - kMinDb);
        const float zeroY = plot.getBottom() - zeroNorm * plot.getHeight();
        g.setColour(klangtheme::color::text::primaryWhite.withAlpha(0.24f));
        g.drawHorizontalLine(juce::roundToInt(zeroY), plot.getX(), plot.getRight());

        // Live spectrum of the filtered signal as a filled background area.
        bool hasSpectrum = false;
        for (float level : spectrumLevels)
            if (level > 0.002f)
            {
                hasSpectrum = true;
                break;
            }

        if (animationEnabled && hasSpectrum && ! spectrumLevels.empty())
        {
            juce::Path spectrumPath;
            const int pointCount = (int) spectrumLevels.size();

            for (int i = 0; i < pointCount; ++i)
            {
                const float x =
                    plot.getX()
                    + (float) i / (float) juce::jmax(1, pointCount - 1)
                          * plot.getWidth();
                const float y =
                    plot.getBottom()
                    - juce::jlimit(0.0f, 1.0f, spectrumLevels[(size_t) i])
                          * plot.getHeight();

                if (i == 0)
                    spectrumPath.startNewSubPath(x, y);
                else
                    spectrumPath.lineTo(x, y);
            }

            juce::Path spectrumFill(spectrumPath);
            spectrumFill.lineTo(plot.getBottomRight());
            spectrumFill.lineTo(plot.getBottomLeft());
            spectrumFill.closeSubPath();

            // Spectrum backdrop under the white response curve. Film
            // shows it a bit stronger (the curve fill sits on top).
            const auto ink = klangtheme::color::text::primaryWhite;
            const float topA = klangtheme::filmBase ? 0.22f : 0.12f;
            const float bottomA = klangtheme::filmBase ? 0.05f : 0.02f;
            juce::ColourGradient spectrumGradient(
                ink.withAlpha(topA), plot.getX(), plot.getY(),
                ink.withAlpha(bottomA), plot.getX(), plot.getBottom(), false);
            g.setGradientFill(spectrumGradient);
            g.fillPath(spectrumFill);

            g.setColour(ink.withAlpha(klangtheme::filmBase ? 0.32f : 0.20f));
            g.strokePath(spectrumPath,
                         juce::PathStrokeType(
                             0.8f, juce::PathStrokeType::curved,
                             juce::PathStrokeType::rounded));
        }

        if (! curve.empty())
        {
            if (! responsePathValid)
            {
                cachedResponsePath.clear();
                const int count = (int) curve.size();

                for (int i = 0; i < count; ++i)
                {
                    const float x =
                        plot.getX()
                        + (float) i
                              / (float) juce::jmax(1, count - 1)
                              * plot.getWidth();
                    const float y =
                        plot.getBottom()
                        - juce::jlimit(0.0f, 1.0f, curve[(size_t) i])
                              * plot.getHeight();

                    if (i == 0)
                        cachedResponsePath.startNewSubPath(x, y);
                    else
                        cachedResponsePath.lineTo(x, y);
                }

                responsePathValid = true;
            }

            if (klangtheme::filmBase)
            {
                // Flat gradient fill under the curve (prototype: 18 %
                // white at the plot top fading to transparent at the
                // bottom), then the soft halo and the crisp core line.
                juce::Path areaPath(cachedResponsePath);
                areaPath.lineTo(plot.getBottomRight());
                areaPath.lineTo(plot.getBottomLeft());
                areaPath.closeSubPath();

                juce::ColourGradient fill(
                    klangtheme::film::colour::curveFillTop,
                    plot.getX(), plot.getY(),
                    klangtheme::film::colour::curveFillBottom,
                    plot.getX(), plot.getBottom(), false);
                g.setGradientFill(fill);
                g.fillPath(areaPath);

                g.setColour(klangtheme::film::inkGlow().withAlpha(
                    klangtheme::film::alpha::curveGlowWash));
                g.strokePath(cachedResponsePath,
                             juce::PathStrokeType(
                                 5.0f, juce::PathStrokeType::curved,
                                 juce::PathStrokeType::rounded));
            }

            g.setColour(klangtheme::color::text::primaryWhite);
            g.strokePath(cachedResponsePath,
                         juce::PathStrokeType(
                             1.35f, juce::PathStrokeType::curved,
                             juce::PathStrokeType::rounded));
        }

        if (animationButtonVisible())
            klanggraph::paintToggleButton(g, animationButtonBounds(),
                                          klanggraph::ToggleIcon::Spectrum,
                                          buttonHovered, animationEnabled);
    }

    std::function<void(bool)> onAnimationToggled;

    void setAnimationEnabled(bool enabled)
    {
        if (animationEnabled == enabled)
            return;

        animationEnabled = enabled;
        processor.setFilterSpectrumConsumerActive(animationEnabled);

        if (! animationEnabled)
        {
            std::fill(spectrumLevels.begin(), spectrumLevels.end(), 0.0f);
            spectrumNonZero = false;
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
            toggleAnimation();
    }

    void mouseExit(const juce::MouseEvent&) override
    {
        graphHovered = false;
        buttonHovered = false;
        setMouseCursor(juce::MouseCursor::NormalCursor);
        repaint();
    }

    void timerCallback() override
    {
        if (! isShowing())
            return;

        // Idle parameter/curve polling at 30 Hz; the live spectrum animation
        // keeps the full 60 Hz.
        updateTimerRate();
        refreshFromParameters();

        if (animationEnabled)
            refreshSpectrum();
    }

    void updateTimerRate()
    {
        const int targetHz = animationEnabled ? kFastTimerHz : kIdleTimerHz;

        if (timerRateHz == targetHz)
            return;

        timerRateHz = targetHz;
        startTimerHz(timerRateHz);
    }

    void decaySpectrum()
    {
        bool changed = false;
        bool anyLeft = false;

        for (float& level : spectrumLevels)
        {
            const float old = level;
            level *= 0.90f;

            if (level < 0.004f)
                level = 0.0f;
            else
                anyLeft = true;

            if (std::abs(level - old) > 1.0e-4f)
                changed = true;
        }

        spectrumNonZero = anyLeft;

        if (changed)
            repaint();
    }

    void refreshSpectrum()
    {
        if (! animationEnabled)
            return;

        // Fast idle path: no fresh signal in the last block -> let the display
        // fade out without touching the ring buffer or running an FFT.
        if (processor.getFilterSpectrumPeak() < 1.0e-6f)
        {
            if (spectrumNonZero)
                decaySpectrum();

            return;
        }

        const int count = processor.readFilterSpectrumSamples(
            spectrumScratch.data(), kSpectrumFftSize);

        float maxAbs = 0.0f;
        for (int i = 0; i < count; ++i)
            maxAbs = juce::jmax(maxAbs, std::abs(spectrumScratch[(size_t) i]));

        if (maxAbs < 1.0e-6f)
        {
            decaySpectrum();
            return;
        }

        for (int i = 0; i < kSpectrumFftSize; ++i)
        {
            const float sample =
                i < count ? spectrumScratch[(size_t) i] : 0.0f;
            spectrumScratch[(size_t) i] =
                sample * spectrumWindow[(size_t) i];
        }

        for (int i = kSpectrumFftSize; i < kSpectrumFftSize * 2; ++i)
            spectrumScratch[(size_t) i] = 0.0f;

        spectrumFft.performFrequencyOnlyForwardTransform(
            spectrumScratch.data(), true);

        const double sampleRate =
            juce::jmax(8000.0, processor.getFilterSpectrumSampleRate());
        const float binHz = (float) sampleRate / (float) kSpectrumFftSize;
        const int fftOutSize = kSpectrumFftSize / 2 + 1;
        const float normalization = 4.0f / (float) kSpectrumFftSize;
        const float stepOctaves =
            std::log2(1000.0f) / (float) (kCurvePoints - 1);
        const float bandFactor =
            std::pow(2.0f, stepOctaves * 0.5f);
        bool changed = false;
        bool anyLevel = false;

        for (int i = 0; i < kCurvePoints; ++i)
        {
            const float t = (float) i / (float) (kCurvePoints - 1);
            const float hz = 20.0f * std::pow(1000.0f, t);

            int lo = (int) std::floor((hz / bandFactor) / binHz);
            int hi = (int) std::ceil((hz * bandFactor) / binHz);
            lo = juce::jlimit(1, fftOutSize - 1, lo);
            hi = juce::jlimit(1, fftOutSize - 1, hi);

            if (hi <= lo)
            {
                const int centre =
                    juce::jlimit(1, fftOutSize - 1,
                                 (int) std::lround(hz / binHz));
                lo = juce::jmax(1, centre - 1);
                hi = juce::jmin(fftOutSize - 1, centre + 1);
            }

            float magnitude = 0.0f;
            for (int b = lo; b <= hi; ++b)
                magnitude =
                    juce::jmax(magnitude, spectrumScratch[(size_t) b]);

            const float db = juce::Decibels::gainToDecibels(
                magnitude * normalization, kSpectrumMinDb);
            const float target =
                juce::jlimit(0.0f, 1.0f,
                             (db - kSpectrumMinDb)
                                 / (kSpectrumMaxDb - kSpectrumMinDb));

            const float old = spectrumLevels[(size_t) i];
            float next = target > old
                             ? old + (target - old) * 0.65f
                             : old * 0.90f;

            if (next < 0.004f)
                next = 0.0f;

            if (std::abs(next - old) > 1.0e-4f)
                changed = true;

            spectrumLevels[(size_t) i] = next;

            if (next > 0.0f)
                anyLevel = true;
        }

        spectrumNonZero = anyLevel;

        if (changed)
            repaint();
    }

    // Reads the current parameters and re-measures the curve only when a
    // relevant value changed.
    void refreshFromParameters()
    {
        Measurement m;
        if (! buildMeasurement(state, m))
            return;

        const auto key = Key { m.type, m.subtype, m.cutoffHz, m.resonance,
                               m.drive01, m.makeupGain };
        if (haveKey && key == lastKey)
            return;

        lastKey = key;
        haveKey = true;

        const auto& dbCurve = calculator.measureDb(m);
        curve.resize(dbCurve.size());

        for (size_t i = 0; i < dbCurve.size(); ++i)
        {
            const float normalized =
                (juce::jlimit(kMinDb, kMaxDb, dbCurve[i]) - kMinDb)
                / (kMaxDb - kMinDb);
            curve[i] = juce::jlimit(0.0f, 1.0f, normalized);
        }

        responsePathValid = false;
        repaint();
    }

    // Resolves the filter type/subtype selection and effective cutoff exactly
    // as the audio path does in PluginProcessor.cpp.
    static bool buildMeasurement(juce::AudioProcessorValueTreeState& state,
                                 Measurement& m)
    {
        auto* filterTypeValue = state.getRawParameterValue("filterType");
        auto* cutoffValue = state.getRawParameterValue("cutoff");
        auto* resonanceValue = state.getRawParameterValue("resonance");
        auto* driveValue = state.getRawParameterValue("drive");

        if (filterTypeValue == nullptr || cutoffValue == nullptr
            || resonanceValue == nullptr || driveValue == nullptr)
            return false;

        const auto valueOf = [&state](const char* id) -> float
        {
            auto* value = state.getRawParameterValue(id);
            return value != nullptr ? value->load() : 0.0f;
        };

        const int filterType = juce::jlimit(0, 15, (int) filterTypeValue->load());
        const float cutoffHz = cutoffValue->load();
        const float resonance =
            juce::jlimit(0.0f, 1.0f, resonanceValue->load());
        const float drive01 =
            juce::jlimit(0.0f, 1.0f, driveValue->load() / 100.0f);

        m = {};
        m.cutoffHz = cutoffHz;
        m.resonance = resonance;
        m.drive01 = drive01;

        switch (filterType)
        {
        case 1:
        {
            m.type = sst::filters::fut_vintageladder;
            static constexpr int ladderOrder[6] = { 1, 3, 5, 0, 2, 4 };
            const int uiIndex =
                juce::jlimit(0, 5, (int) valueOf("ladderSubtype"));
            m.subtype = (FilterSubType) ladderOrder[uiIndex];
            break;
        }
        case 2:
            m.type = sst::filters::fut_obxd_2pole_lp;
            m.subtype = (FilterSubType) juce::jlimit(
                0, 1, (int) valueOf("obxd2Subtype"));
            break;
        case 3:
            m.type = sst::filters::fut_obxd_4pole;
            m.subtype = (FilterSubType) juce::jlimit(
                0, 4, (int) valueOf("obxd4Subtype"));
            break;
        case 4:
            m.type = sst::filters::fut_diode;
            m.subtype = (FilterSubType) juce::jlimit(
                0, 3, (int) valueOf("diodeSubtype"));
            break;
        case 5:
            m.type = sst::filters::fut_k35_hp;
            m.subtype = (FilterSubType) juce::jlimit(
                0, 4, (int) valueOf("filterSubtype"));
            break;
        case 6:
            m.type = sst::filters::fut_obxd_2pole_hp;
            m.subtype = (FilterSubType) juce::jlimit(
                0, 1, (int) valueOf("obxd2Subtype"));
            break;
        case 7:
            m.type = sst::filters::fut_obxd_2pole_bp;
            m.subtype = (FilterSubType) juce::jlimit(
                0, 1, (int) valueOf("obxd2Subtype"));
            break;
        case 8:
            m.type = sst::filters::fut_obxd_2pole_n;
            m.subtype = (FilterSubType) juce::jlimit(
                0, 1, (int) valueOf("obxd2Subtype"));
            break;
        case 9:
            m.type = sst::filters::fut_obxd_xpander;
            m.subtype = (FilterSubType) juce::jlimit(
                0, 14, (int) valueOf("xpanderSubtype"));
            break;
        case 10:
            m.type = sst::filters::fut_cytomic_cascade_lp;
            m.subtype = (FilterSubType) juce::jlimit(
                0, 3, (int) valueOf("cascadeLpSubtype"));
            break;
        case 11:
            m.type = sst::filters::fut_cytomic_cascade_hp;
            m.subtype = (FilterSubType) juce::jlimit(
                0, 1, (int) valueOf("cascadeSubtype"));
            break;
        case 12:
            m.type = sst::filters::fut_cytomic_cascade_bp;
            m.subtype = (FilterSubType) juce::jlimit(
                0, 1, (int) valueOf("cascadeSubtype"));
            break;
        case 13:
            m.type = sst::filters::fut_cytomic_cascade_n;
            m.subtype = (FilterSubType) juce::jlimit(
                0, 1, (int) valueOf("cascadeSubtype"));
            break;
        case 14:
            m.type = sst::filters::fut_cytomic_cascade_pk;
            m.subtype = (FilterSubType) juce::jlimit(
                0, 1, (int) valueOf("cascadeSubtype"));
            break;
        case 15:
            m.type = sst::filters::fut_cytomic_cascade_ap;
            m.subtype = (FilterSubType) juce::jlimit(
                0, 1, (int) valueOf("cascadeSubtype"));
            break;
        default:
            m.type = sst::filters::fut_k35_lp;
            m.subtype = (FilterSubType) juce::jlimit(
                0, 4, (int) valueOf("filterSubtype"));
            break;
        }

        m.oversampled = (m.type == sst::filters::fut_k35_lp
                         || m.type == sst::filters::fut_k35_hp);

        float effectiveCutoffHz = cutoffHz;
        if (filterType == 6 || filterType == 7)
        {
            if (auto* cutoffRanged = dynamic_cast<juce::RangedAudioParameter*>(
                    state.getParameter("cutoff")))
            {
                const float norm = cutoffRanged->convertTo0to1(cutoffHz);
                effectiveCutoffHz =
                    20.0f + 1980.0f * std::pow(norm, 2.044f);
            }
        }
        m.cutoffHz = effectiveCutoffHz;

        // Keep in sync with filterMakeupFor() in PluginProcessor.cpp.
        m.makeupGain = makeupFor(m.type, (int) m.subtype, drive01,
                                 effectiveCutoffHz, resonance);
        return true;
    }

    // Public helper used by the headless filter-response probe and tests.
    static std::vector<float> measureCurveDb(const Measurement& m)
    {
        ResponseCalculator calc;
        return calc.measureDb(m);
    }

    static float makeupFor(FilterType type, int subtype, float drive01,
                           float cutoffHz, float resonance)
    {
        if (type == sst::filters::fut_obxd_2pole_bp)
            return kBandpassMakeup;

        if (type == sst::filters::fut_obxd_xpander && subtype >= 0
            && subtype <= 3)
            return juce::Decibels::decibelsToGain(kXpanderLpMakeupDb[subtype]);

        const float d = juce::jlimit(0.0f, 1.0f, drive01);
        const float lowCut = juce::jlimit(0.0f, 1.0f, (1000.0f - cutoffHz) / 900.0f);
        const float res = juce::jlimit(0.0f, 1.0f, resonance);

        if (type == sst::filters::fut_obxd_2pole_hp)
            return juce::Decibels::decibelsToGain(-1.5f + (-1.0f * lowCut));

        if (type == sst::filters::fut_k35_lp)
            return juce::Decibels::decibelsToGain(-7.5f + 3.0f * d);

        if (type == sst::filters::fut_k35_hp)
        {
            const float extra = -4.0f * lowCut * (1.0f - 0.3f * res)
                                - 1.0f * lowCut;
            return juce::Decibels::decibelsToGain(-6.0f + 0.5f * d + extra);
        }

        if (type == sst::filters::fut_cytomic_cascade_lp)
            return juce::Decibels::decibelsToGain(-2.0f);

        if (type == sst::filters::fut_cytomic_cascade_hp)
            return juce::Decibels::decibelsToGain(-2.0f + (-1.5f * lowCut));

        if (type == sst::filters::fut_cytomic_cascade_bp)
            return juce::Decibels::decibelsToGain(-5.0f);

        if (type == sst::filters::fut_cytomic_cascade_n)
            return juce::Decibels::decibelsToGain(-8.0f);

        if (type == sst::filters::fut_cytomic_cascade_pk)
            return juce::Decibels::decibelsToGain(-9.0f);

        if (type == sst::filters::fut_cytomic_cascade_ap)
            return juce::Decibels::decibelsToGain(-7.5f);

        return 1.0f;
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

    void updatePointerHover(juce::Point<float> position)
    {
        const bool overButton =
            animationButtonVisible() && animationButtonBounds().contains(position);

        if (buttonHovered != overButton)
        {
            buttonHovered = overButton;
            repaint();
        }

        setMouseCursor(overButton ? juce::MouseCursor::PointingHandCursor
                                  : juce::MouseCursor::NormalCursor);
    }

    void toggleAnimation()
    {
        setAnimationEnabled(! animationEnabled);

        if (onAnimationToggled != nullptr)
            onAnimationToggled(animationEnabled);
    }

private:
    static constexpr float kMinDb = -36.0f;
    static constexpr float kMaxDb = 18.0f;
    static constexpr int kCurvePoints = 128;
    static constexpr int kSpectrumFftOrder = 11;
    static constexpr int kSpectrumFftSize = 1 << kSpectrumFftOrder;
    static constexpr float kSpectrumMinDb = -60.0f;
    static constexpr float kSpectrumMaxDb = 0.0f;
    static constexpr float kBaseInputAmplitude = 0.25f;
    static constexpr float kBandpassMakeup = 2.0f;
    static constexpr float kXpanderLpMakeupDb[4] = { -4.0f, -2.6f, -1.3f, 0.0f };
    static constexpr size_t kDelayLineSize =
        sst::filters::utilities::MAX_FB_COMB
        + sst::filters::utilities::SincTable::FIRipol_N;

    struct Key
    {
        FilterType type;
        FilterSubType subtype;
        float cutoffHz;
        float resonance;
        float drive01;
        float makeupGain;

        bool operator==(const Key& other) const noexcept
        {
            return type == other.type && subtype == other.subtype
                   && cutoffHz == other.cutoffHz
                   && resonance == other.resonance
                   && drive01 == other.drive01
                   && makeupGain == other.makeupGain;
        }
    };

    class ResponseCalculator
    {
    public:
        static constexpr int kFftOrder = 12;
        static constexpr int kFftSize = 1 << kFftOrder;

        ResponseCalculator()
            : fft(kFftOrder),
              fftSize(kFftSize),
              delayBuffer(4 * kDelayLineSize, 0.0f),
              filtered((size_t) kFftSize, 0.0f),
              filtFFT((size_t) kFftSize * 2, 0.0f),
              magnitudeDb((size_t) (kFftSize / 2 + 1), -120.0f),
              smoothed((size_t) (kFftSize / 2 + 1), -120.0f),
              result((size_t) kCurvePoints, -120.0f)
        {
        }

        const std::vector<float>& measureDb(const Measurement& m)
        {
            const float sampleRate = m.oversampled ? 96000.0f : 48000.0f;
            const float driveGain =
                juce::Decibels::decibelsToGain(m.drive01 * 18.0f);

            // The input sweep only depends on the sample rate; its FFT is
            // cached so live cutoff drags only transform the filtered signal.
            const auto& sweep = getSweep(m.oversampled);

            std::fill(delayBuffer.begin(), delayBuffer.end(), 0.0f);

            sst::filters::QuadFilterUnitState filterState {};
            for (int i = 0; i < 4; ++i)
                filterState.DB[i] = delayBuffer.data()
                                    + (size_t) i * kDelayLineSize;

            auto* filterUnit =
                sst::filters::GetQFPtrFilterUnit(m.type, m.subtype);

            sst::filters::FilterCoefficientMaker<> coefMaker;
            coefMaker.setSampleRateAndBlockSize(sampleRate, 512);

            const float pitch =
                12.0f * std::log2(juce::jmax(20.0f, m.cutoffHz) / 440.0f);
            coefMaker.MakeCoeffs(pitch, juce::jlimit(0.0f, 1.0f, m.resonance),
                                 m.type, m.subtype, nullptr, false);
            coefMaker.updateState(filterState);

            std::fill(filtered.begin(), filtered.end(), 0.0f);

            if (filterUnit != nullptr)
            {
                std::fill(filterState.R,
                          &filterState.R[sst::filters::n_filter_registers],
                          SIMD_MM(setzero_ps)());

                for (int i = 0; i < 4; ++i)
                {
                    filterState.WP[i] = 0;
                    filterState.active[i] = 0;
                }
                filterState.active[0] = 0xFFFFFFFF;

                for (int i = 0; i < fftSize; ++i)
                {
                    const float in = sweep.time[(size_t) i] * driveGain;
                    const auto y = filterUnit(
                        &filterState, SIMD_MM(set_ps1)(in));
                    alignas(16) float out[4];
                    SIMD_MM(store_ps)(out, y);
                    filtered[(size_t) i] = out[0];
                }
            }
            else
            {
                for (int i = 0; i < fftSize; ++i)
                    filtered[(size_t) i] = sweep.time[(size_t) i];
            }

            std::fill(filtFFT.begin(), filtFFT.end(), 0.0f);
            std::copy(filtered.begin(), filtered.end(), filtFFT.begin());
            fft.performFrequencyOnlyForwardTransform(filtFFT.data(), true);

            const int fftOutSize = fftSize / 2 + 1;
            std::fill(magnitudeDb.begin(), magnitudeDb.end(), -120.0f);

            for (int i = 0; i < fftOutSize; ++i)
            {
                const float denominator = sweep.spectrum[(size_t) i];

                if (denominator > 1.0e-12f)
                    magnitudeDb[(size_t) i] = juce::Decibels::gainToDecibels(
                        (filtFFT[(size_t) i] / denominator) * m.makeupGain);
            }

            // Light frequency smoothing so one noisy FFT bin does not wiggle
            // the visible curve.
            const float smoothFactor =
                std::sqrt(std::pow(2.0f, 1.0f / 12.0f));
            std::fill(smoothed.begin(), smoothed.end(), -120.0f);

            for (int i = 0; i < fftOutSize; ++i)
            {
                const int i1 = juce::jmax(0, (int) ((float) i / smoothFactor));
                const int i2 = juce::jmin(fftOutSize - 1,
                                          (int) ((float) i * smoothFactor) + 1);

                if (i2 > i1)
                {
                    float sum = 0.0f;
                    for (int k = i1; k < i2; ++k)
                        sum += magnitudeDb[(size_t) k];
                    smoothed[(size_t) i] = sum / (float) (i2 - i1);
                }
                else
                {
                    smoothed[(size_t) i] = magnitudeDb[(size_t) i];
                }
            }

            std::fill(result.begin(), result.end(), -120.0f);
            // The FFT has fftSize real input samples; its non-negative bins
            // cover 0 .. sampleRate/2 with spacing sampleRate / fftSize.
            const float binHz = sampleRate / (float) fftSize;

            for (int i = 0; i < kCurvePoints; ++i)
            {
                const float t = (float) i / (float) (kCurvePoints - 1);
                const float hz = 20.0f * std::pow(1000.0f, t);
                const float bin = hz / binHz;
                const int b0 = juce::jlimit(0, fftOutSize - 1, (int) std::floor(bin));
                const int b1 = juce::jmin(fftOutSize - 1, b0 + 1);
                const float frac = juce::jlimit(0.0f, 1.0f, bin - (float) b0);
                result[(size_t) i] = smoothed[(size_t) b0]
                                     + (smoothed[(size_t) b1]
                                        - smoothed[(size_t) b0]) * frac;
            }

            return result;
        }

    private:
        struct SweepData
        {
            bool ready = false;
            std::vector<float> time;
            std::vector<float> spectrum;
        };

        const SweepData& getSweep(bool oversampled)
        {
            SweepData& data = oversampled ? sweep96 : sweep48;

            if (data.ready)
                return data;

            const float sampleRate = oversampled ? 96000.0f : 48000.0f;
            const float startHz = 20.0f;
            const float endHz = 20000.0f;
            const float beta = (float) fftSize / std::log(endHz / startHz);

            data.time.assign((size_t) fftSize, 0.0f);

            for (int i = 0; i < fftSize; ++i)
            {
                const float phase =
                    2.0f * juce::MathConstants<float>::pi * beta * startHz
                    * (std::pow(endHz / startHz, (float) i / (float) fftSize)
                       - 1.0f);
                data.time[(size_t) i] =
                    kBaseInputAmplitude
                    * std::sin((phase + juce::MathConstants<float>::pi / 180.0f)
                               / sampleRate);
            }

            data.spectrum.assign((size_t) (fftSize * 2), 0.0f);
            std::copy(data.time.begin(), data.time.end(),
                      data.spectrum.begin());
            fft.performFrequencyOnlyForwardTransform(data.spectrum.data(), true);
            data.ready = true;
            return data;
        }

        juce::dsp::FFT fft;
        const int fftSize;
        std::vector<float> delayBuffer;
        std::vector<float> filtered;
        std::vector<float> filtFFT;
        std::vector<float> magnitudeDb;
        std::vector<float> smoothed;
        std::vector<float> result;
        SweepData sweep48;
        SweepData sweep96;
    };

    static constexpr int kIdleTimerHz = 30;
    static constexpr int kFastTimerHz = 60;

    MacroSixAudioProcessor& processor;
    juce::AudioProcessorValueTreeState& state;
    std::vector<float> curve;
    Key lastKey {};
    bool haveKey = false;
    int timerRateHz = 0;
    ResponseCalculator calculator;
    juce::dsp::FFT spectrumFft { kSpectrumFftOrder };
    std::array<float, kSpectrumFftSize> spectrumWindow {};
    std::array<float, kSpectrumFftSize * 2> spectrumScratch {};
    std::vector<float> spectrumLevels;
    juce::Path cachedResponsePath;
    bool responsePathValid = false;
    bool spectrumNonZero = false;
    bool animationEnabled = false;
    bool iconModeEnabled = false;
    bool graphHovered = false;
    bool buttonHovered = false;
};
