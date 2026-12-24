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
#include "KlangTheme.h"
#include "UiTheme.h"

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

    explicit FilterResponseGraph(juce::AudioProcessorValueTreeState& stateIn)
        : state(stateIn)
    {
        setInterceptsMouseClicks(false, false);

        refreshFromParameters();
        startTimerHz(30);
    }

    ~FilterResponseGraph() override { stopTimer(); }

    void paint(juce::Graphics& g) override
    {
        const auto bounds = getLocalBounds().toFloat();

        if (bounds.getWidth() <= 1.0f || bounds.getHeight() <= 1.0f)
            return;

        const float radius = klangtheme::geometry::radiusControl;
        g.setColour(klangtheme::color::surface::controlWell);
        g.fillRoundedRectangle(bounds, radius);
        g.setColour(klangtheme::color::border::hairline);
        g.drawRoundedRectangle(bounds.reduced(0.5f), radius,
                               klangtheme::geometry::strokeHairline);

        const auto plot = bounds.reduced(5.0f);
        if (plot.getWidth() <= 1.0f || plot.getHeight() <= 1.0f)
            return;

        // Subtle log-frequency guide grid (100 Hz / 1 kHz / 10 kHz).
        juce::Graphics::ScopedSaveState saveState(g);
        juce::Path clipPath;
        clipPath.addRoundedRectangle(plot, 3.0f);
        g.reduceClipRegion(clipPath);

        g.setColour(klangtheme::color::border::hairline.withAlpha(0.35f));
        for (float hz : { 100.0f, 1000.0f, 10000.0f })
        {
            const float t = std::log(hz / 20.0f) / std::log(1000.0f);
            const float x = plot.getX() + juce::jlimit(0.0f, 1.0f, t) * plot.getWidth();
            g.drawVerticalLine(juce::roundToInt(x), plot.getY(), plot.getBottom());
        }

        // 0 dB reference line.
        const float zeroNorm = (0.0f - kMinDb) / (kMaxDb - kMinDb);
        const float zeroY = plot.getBottom() - zeroNorm * plot.getHeight();
        g.setColour(klangtheme::color::border::hairline);
        g.drawHorizontalLine(juce::roundToInt(zeroY), plot.getX(), plot.getRight());

        if (curve.empty())
            return;

        juce::Path path;
        const int count = (int) curve.size();
        for (int i = 0; i < count; ++i)
        {
            const float x = plot.getX()
                            + (float) i / (float) juce::jmax(1, count - 1)
                                  * plot.getWidth();
            const float y = plot.getBottom()
                            - juce::jlimit(0.0f, 1.0f, curve[(size_t) i])
                                  * plot.getHeight();

            if (i == 0)
                path.startNewSubPath(x, y);
            else
                path.lineTo(x, y);
        }

        g.setColour(klangtheme::color::text::primaryWhite);
        g.strokePath(path, juce::PathStrokeType(
                               1.35f, juce::PathStrokeType::curved,
                               juce::PathStrokeType::rounded));
    }

    void timerCallback() override { refreshFromParameters(); }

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

        const auto dbCurve = measureCurveDb(m);
        curve.resize(dbCurve.size());

        for (size_t i = 0; i < dbCurve.size(); ++i)
        {
            const float normalized =
                (juce::jlimit(kMinDb, kMaxDb, dbCurve[i]) - kMinDb)
                / (kMaxDb - kMinDb);
            curve[i] = juce::jlimit(0.0f, 1.0f, normalized);
        }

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

private:
    static constexpr float kMinDb = -36.0f;
    static constexpr float kMaxDb = 18.0f;
    static constexpr int kCurvePoints = 128;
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
        ResponseCalculator() : fft(13), fftSize(1 << 13),
                               delayBuffer(4 * kDelayLineSize, 0.0f)
        {
        }

        std::vector<float> measureDb(const Measurement& m)
        {
            const float sampleRate = m.oversampled ? 96000.0f : 48000.0f;
            const float driveGain =
                juce::Decibels::decibelsToGain(m.drive01 * 18.0f);

            std::vector<float> sweep(fftSize, 0.0f);
            const float startHz = 20.0f;
            const float endHz = 20000.0f;
            const float beta = (float) fftSize / std::log(endHz / startHz);

            for (int i = 0; i < fftSize; ++i)
            {
                const float phase =
                    2.0f * juce::MathConstants<float>::pi * beta * startHz
                    * (std::pow(endHz / startHz, (float) i / (float) fftSize)
                       - 1.0f);
                sweep[(size_t) i] = kBaseInputAmplitude
                                    * std::sin((phase
                                                + juce::MathConstants<float>::pi
                                                      / 180.0f)
                                               / sampleRate);
            }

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

            std::vector<float> filtered(fftSize, 0.0f);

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
                    const float in = sweep[(size_t) i] * driveGain;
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
                    filtered[(size_t) i] = sweep[(size_t) i];
            }

            const int fftDataSize = fftSize * 2;
            std::vector<float> sweepFFT((size_t) fftDataSize, 0.0f);
            std::copy(sweep.begin(), sweep.end(), sweepFFT.begin());
            fft.performFrequencyOnlyForwardTransform(sweepFFT.data(), true);

            std::vector<float> filtFFT((size_t) fftDataSize, 0.0f);
            std::copy(filtered.begin(), filtered.end(), filtFFT.begin());
            fft.performFrequencyOnlyForwardTransform(filtFFT.data(), true);

            const int fftOutSize = fftSize / 2 + 1;
            std::vector<float> magnitudeDb((size_t) fftOutSize, -120.0f);

            for (int i = 0; i < fftOutSize; ++i)
            {
                const float denominator = sweepFFT[(size_t) i];

                if (denominator > 1.0e-12f)
                    magnitudeDb[(size_t) i] = juce::Decibels::gainToDecibels(
                        (filtFFT[(size_t) i] / denominator) * m.makeupGain);
            }

            // Light frequency smoothing so one noisy FFT bin does not wiggle
            // the visible curve.
            const float smoothFactor =
                std::sqrt(std::pow(2.0f, 1.0f / 12.0f));
            std::vector<float> smoothed((size_t) fftOutSize, -120.0f);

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

            std::vector<float> result((size_t) kCurvePoints, -120.0f);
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
        juce::dsp::FFT fft;
        const int fftSize;
        std::vector<float> delayBuffer;
    };

    juce::AudioProcessorValueTreeState& state;
    std::vector<float> curve;
    Key lastKey {};
    bool haveKey = false;
};
