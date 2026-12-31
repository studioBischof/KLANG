#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

#include "../UiTheme.h"
#include "../UiFont.h"
#include "../PluginLookAndFeel.h"
#include "UiInteraction.h"

namespace polyui
{
using namespace polytheme;

// Scope modes: 0 = PRE, 1 = POST, 2 = LFO (the selected LFO tab).
template <typename ProcessorType>
int scopeModeFor(ProcessorType& processor)
{
    return processor.getScopeMode();
}

template <typename ProcessorType>
void setScopeMode(ProcessorType& processor, int mode)
{
    mode = juce::jlimit(0, 2, mode);

    if (auto* lfo = processor.apvts.getParameter("scopeLfo"))
        lfo->setValueNotifyingHost(mode == 2 ? 1.0f : 0.0f);

    if (mode < 2)
        if (auto* post = processor.apvts.getParameter("scopePost"))
            post->setValueNotifyingHost(mode == 1 ? 1.0f : 0.0f);
}

// Dirty tracking for the scope waveform. The component only repaints when a
// new sample arrived (revision changed), the displayed mode/source/LFO index
// changed, or the welcome animation still needs frames. Kept as a small value
// type so the repaint gating can be regression-tested without a window.
struct ScopeRepaintGate
{
    juce::uint64 lastRevision = 0;
    int lastMode = -1;
    int lastLfoIndex = -1;
    int lastRecordedSource = -2;
    bool hasState = false;

    bool update(juce::uint64 revision, int mode, int lfoIndex,
                int recordedSource, bool welcomeNeedsFrames) noexcept
    {
        const bool changed =
            !hasState || revision != lastRevision || mode != lastMode
            || recordedSource != lastRecordedSource
            || (mode >= 2 && lfoIndex != lastLfoIndex)
            || welcomeNeedsFrames;

        hasState = true;
        lastRevision = revision;
        lastMode = mode;
        lastLfoIndex = lfoIndex;
        lastRecordedSource = recordedSource;
        return changed;
    }
};

// VBlank pacing: keep an even number of display refreshes per scope frame and
// aim for about 60 fps. On a 120/240 Hz display this paints every 2nd/4th
// vblank (even spacing, no micro-stutter); on a 60 Hz display every vblank.
struct ScopeFramePacer
{
    static constexpr int targetFps = 60;
    static constexpr double targetIntervalMs = 1000.0 / (double)targetFps;
    static constexpr double watchdogTimeoutMs = 150.0;
    static constexpr int fallbackHz = 60;
    static constexpr int watchdogHz = 2;

    double vblankPeriodMs = 0.0;
    int skip = 1;
    int phase = 0;

    void observeVBlank(double deltaMs) noexcept
    {
        if (!(deltaMs > 0.5 && deltaMs < 50.0))
            return;

        vblankPeriodMs = vblankPeriodMs <= 0.0
                             ? deltaMs
                             : vblankPeriodMs
                                   + (deltaMs - vblankPeriodMs) * 0.05;

        const int newSkip = juce::jmax(
            1, (int)std::floor(targetIntervalMs / vblankPeriodMs + 0.25
                               + 1.0e-9));

        if (newSkip != skip)
        {
            skip = newSkip;
            phase = 0;
        }
    }

    bool shouldPaintOnVBlank() noexcept
    {
        if (++phase < skip)
            return false;

        phase = 0;
        return true;
    }
};

// Version label shown by the scope's laser-written intro ("v" + version,
// trailing ".0" stripped like the settings about text in PluginEditor.cpp).
inline juce::String scopeVersionLabel()
{
#if defined(POLY_VERSION_STRING)
    auto version = juce::String(POLY_VERSION_STRING);

    if (version.endsWith(".0"))
        version = version.dropLastCharacters(2);

    return "v" + version;
#else
    return "v1.6.13";
#endif
}

template <typename ProcessorType>
class ScopePathSwitchT : public juce::Component
{
public:
    explicit ScopePathSwitchT(ProcessorType& p)
        : processor(p)
    {
        interaction::declare(*this, interaction::Cursor::Hand, interaction::Hover::None);
    }

    void mouseEnter(const juce::MouseEvent&) override { repaint(); }
    void mouseExit(const juce::MouseEvent&) override { repaint(); }
    void mouseMove(const juce::MouseEvent&) override { repaint(); }

    void paint(juce::Graphics& g) override
    {
        auto r = getLocalBounds();
        const int active = scopeModeFor(processor);
        static const juce::StringArray labels{ "PRE", "POST", "LFO" };

        const auto normalFont = juce::Font(klangfont::options(designtokens::typography::small));
        const auto boldFont = juce::Font(
            klangfont::options(designtokens::typography::small, juce::Font::bold));
        const int cellWidth = juce::jmax(1, r.getWidth() / labels.size());

        for (int i = 0; i < labels.size(); ++i)
        {
            const int x0 = r.getX() + i * cellWidth;
            const int x1 = i == labels.size() - 1 ? r.getRight()
                                                  : r.getX() + (i + 1) * cellWidth;
            juce::Rectangle<int> area(x0, r.getY(), x1 - x0, r.getHeight());
            const bool isActive = i == active;
            const auto& font = isActive ? boldFont : normalFont;
            const auto textArea = area.withTrimmedRight(2);

            g.setFont(font);
            g.setColour(isActive ? polytheme::accent
                                 : polytheme::roles::accentMuted());
            g.drawText(labels[i], textArea, juce::Justification::centredRight,
                       false);
        }
    }

    void mouseDown(const juce::MouseEvent& e) override
    {
        const int mode = juce::jlimit(
            0, 2, e.getPosition().x * 3 / juce::jmax(1, getWidth()));
        setScopeMode(processor, mode);
        repaint();
    }

private:
    ProcessorType& processor;
};

template <typename ProcessorType>
class ScopeComponentT : public juce::Component, private juce::Timer
{
public:
    explicit ScopeComponentT(ProcessorType& p)
        : pathSwitch(p), processor(p),
          vblankAttachment(this,
                           [this](double timestampSec)
                           {
                               handleVBlank(timestampSec);
                           })
    {
        setInterceptsMouseClicks(true, true);
        setTitle("Scope");
        setDescription("Scope waveform display");
        interaction::declare(*this, interaction::Cursor::Hand, interaction::Hover::None);
        addAndMakeVisible(pathSwitch);
        // Start with the 60 Hz fallback until the first vblank arrives; once
        // vblank is driving the scope the timer drops to a 2 Hz watchdog (see
        // handleVBlank()/timerCallback() below) instead of waking 60x/s.
        clockMode = ClockMode::Fallback;
        startTimerHz(ScopeFramePacer::fallbackHz);
        // One-shot per plug-in instance: closing/reopening the editor window
        // must not replay the version intro. Disabled for now (the intro felt
        // too playful); the implementation stays behind this switch.
        if (! scopeVersionIntroEnabled || ! processor.claimScopeIntroOnce())
            introDone = true;
    }

    static constexpr bool scopeVersionIntroEnabled = false;

    ~ScopeComponentT() override { stopTimer(); }

    void mouseDown(const juce::MouseEvent&) override
    {
        setScopeMode(processor, (scopeModeFor(processor) + 1) % 3);
        pathSwitch.repaint();
        repaint();
    }

    void resized() override
    {
        // Film: the editor owns the header (SCOPE title + PRE/POST/LFO
        // segment); this component is only the display well.
        if (klangtheme::filmBase && framed)
        {
            pathSwitch.setVisible(false);
            return;
        }

        pathSwitch.setVisible(true);
        const int switchWidth = juce::jmin(102, getWidth());

        // Same text box as the frame title (y 11…24): the PRE/POST/LFO labels
        // sit on the title line, not above it.
        if (framed)
            pathSwitch.setBounds(getWidth() - switchWidth,
                                 designtokens::titleInsetY, switchWidth,
                                 designtokens::titleTextHeight);
        else
            pathSwitch.setBounds(getWidth() - switchWidth, 3, switchWidth, 16);
    }

    // When the scope lives inside a section frame the frame supplies border and
    // title, so only the waveform is drawn.
    void setFramed(bool shouldBeFramed)
    {
        framed = shouldBeFramed;
        resized();
        repaint();
    }

    // Headless snapshot helper (RenderTest): pin the intro animation to a
    // fixed elapsed time so mid-write frames can be captured. Negative = live.
    void setIntroElapsedForSnapshot(double elapsedMs)
    {
        introSnapshotElapsedMs = elapsedMs;
        repaint();
    }

    void paint(juce::Graphics& g) override
    {
        // Film uses the editor-owned PRE/POST/LFO header segment. Keep the
        // legacy in-scope path switch hidden even when the theme is applied
        // after the component was constructed.
        const bool showPathSwitch = ! (klangtheme::filmBase && framed);
        if (pathSwitch.isVisible() != showPathSwitch)
            pathSwitch.setVisible(showPathSwitch);

        // A note ends the version intro immediately, even while the displayed
        // signal is still silent (for example behind a slow filter envelope).
        const auto noteOns = processor.getNoteOnCount();

        if (noteOns != lastNoteOnCount)
        {
            lastNoteOnCount = noteOns;
            hasSound = true;
            finishIntro();
        }

        auto r = getLocalBounds().toFloat();

        if (!framed)
        {
            g.setColour(panel);
            g.fillRect(r);
            g.setColour(outline);
            g.drawRect(r.reduced(0.5f), 1.0f);

            g.setColour(dimText);
            g.setFont(juce::Font(klangfont::options(designtokens::typography::small)));
            g.drawText("SCOPE", 8, 5, 60, 12, juce::Justification::centredLeft);
        }

        auto plot = framed ? r.reduced(8.0f, 6.0f) : r.reduced(6.0f, 22.0f);

        // Leave room for the PRE/POST/LFO switch above the waveform and centre
        // the plot in the remaining area. Film bounds are already the display
        // rect itself (editor layout), so the well fills them edge to edge.
        if (framed && ! (klangtheme::filmBase))
            plot.removeFromTop(12.0f);
        else if (framed && klangtheme::filmBase)
            plot = r;

        if (editorUsesNewTheme() && klangtheme::filmBase)
        {
            // Film scope: recessed matte well, no frame line (the prototype
            // display edge comes only from the well/panel colour step), with
            // a minimal horizontal centre guide (grid removed).
            g.setColour(klangtheme::film::colour::sideWell);
            g.fillRect(plot);
            const float y = std::round(plot.getCentreY());
            g.setColour(klangtheme::film::whitePrimary().withAlpha(0.18f));
            g.fillRect(juce::Rectangle<float>(plot.getX(), y, plot.getWidth(),
                                              1.0f));
        }
        else if (editorUsesNewTheme() && klangtheme::midDarkBase)
        {
            // Mid-Dark: a subtle horizontal centre line keeps the idle scope from
            // reading as a blank panel. Drawn behind the welcome text and waveform
            // using the theme's scope grid colour.
            g.setColour(klangtheme::color::scope::gridZero.withAlpha(0.75f));
            const float y = std::round(plot.getCentreY());
            g.fillRect(juce::Rectangle<float>(plot.getX(), y, plot.getWidth(),
                                              1.0f));
        }

        const int scopeMode = scopeModeFor(processor);
        const bool lfoMode = scopeMode >= 2;

        // Never draw samples recorded for another source (e.g. the PRE audio
        // trace) after switching to LFO. The audio thread clears the buffer,
        // but the display can repaint before the next audio block arrives.
        const int recordedSource = processor.getScopeRecordedSource();
        const int expectedSource =
            lfoMode ? processor.getScopeLfoIndex() : 0;

        if (recordedSource >= 0 && recordedSource != expectedSource)
            return;

        const double sampleRate = lfoMode ? processor.getScopeLfoSampleRate()
                                          : processor.getScopeSampleRate();
        const float frequency = juce::jmax(0.01f, processor.getScopeFrequency());
        const double period = sampleRate / (double)frequency;

        int window = (int)(period * 3.0);
        window = juce::jlimit(64, lfoMode ? 32000 : 8192, window);

        // Reuse the member buffer instead of zero-initialising 128 KB on the
        // message thread for every repaint.
        auto& samples = scopeData;

        // Keep enough history for the trigger search, but not more than
        // necessary so the display stays reasonably close to "live". The
        // search needs two extra periods before the displayed window; the old
        // 8192-sample minimum delayed the visible trace by ~170 ms at 48 kHz.
        int readCount = 0;

        if (lfoMode)
            readCount = juce::jlimit(64, (int)samples.size(), window + 8);
        else
            readCount = juce::jlimit(
                64, (int)samples.size(),
                window + (int)(period * 2.0) + 8);

        const int count = processor.readScopeSamples(samples.data(), readCount);

        if (count < 64)
        {
            if (!lfoMode)
                paintVersionIntro(g, plot);

            return;
        }

        // `window` stays the nominal span of the plot. When less history is
        // available (right after a source switch) the trace grows in from the
        // right instead of stretching the few samples over the whole plot.
        const int sampleSpan = window;

        float peak = 1.0f;
        float posPeak = 0.0f;
        float negPeak = 0.0f;

        if (!lfoMode)
        {
            float mean = 0.0f;
            for (int i = 0; i < count; ++i)
                mean += samples[(size_t)i];
            mean /= (float)count;

            for (int i = 0; i < count; ++i)
            {
                samples[(size_t)i] -= mean;
                posPeak = juce::jmax(posPeak, samples[(size_t)i]);
                negPeak = juce::jmax(negPeak, -samples[(size_t)i]);
            }

            peak = juce::jmax(posPeak, negPeak);

            if (peak < 1.0e-6f)
            {
                paintVersionIntro(g, plot);
                return;
            }

            // From the first note on the intro is gone for good.
            hasSound = true;
            finishIntro();
        }

        // The LFO trace deliberately keeps its absolute zero line. Removing a
        // per-window mean here would make the whole waveform drift up and down
        // while the fade in/out changes the amplitude.
        int trigger = juce::jmax(0, count - window - 1);

        if (!lfoMode)
        {
            // Plaits/Braids waveforms can cross zero several times per cycle. A
            // low threshold would pick a different wiggle almost every frame,
            // so the picture would never settle. Trigger on a high level (75 %
            // of the smaller peak) instead: for periodic tones this is the main
            // upstroke and gives a stable image. Quiet/noisy models fall back to
            // the old low threshold.
            auto findTrigger = [&](float threshold)
            {
                // Use the newest matching trigger in the search history so
                // the drawn window ends at the live audio instead of replaying
                // a ~170 ms old buffer region.
                bool armed = false;
                int found = -1;
                const int limit = count - window;

                for (int i = 1; i < limit; ++i)
                {
                    if (samples[(size_t)i] < -threshold)
                        armed = true;
                    else if (armed && samples[(size_t)i] > threshold)
                    {
                        found = i;
                        armed = false;
                    }
                }

                return found;
            };

            const float usablePeak = juce::jmin(posPeak, negPeak);
            trigger = findTrigger(juce::jmax(0.002f, usablePeak * 0.75f));

            if (trigger < 0)
                trigger = findTrigger(juce::jmax(0.0005f, peak * 0.05f));

            if (trigger < 0)
                trigger = juce::jmax(0, count - window - 1);
        }

        if (trigger + window >= count)
            trigger = juce::jmax(0, count - window - 1);

        g.setColour(outline);
        g.drawHorizontalLine((int)plot.getCentreY(), plot.getX(), plot.getRight());

        const float displayGain =
            lfoMode ? (plot.getHeight() * 0.45f)
                    : (plot.getHeight() * 0.45f) / juce::jmax(0.05f, peak);

        const int available = juce::jlimit(0, sampleSpan + 1, count - trigger);
        const float xStep =
            plot.getWidth() / (float)juce::jmax(1, sampleSpan);

        // Audio and LFO traces can both span thousands of samples while the
        // plot is only a few hundred pixels wide. Plotting one vertex per
        // sample at up to 60 fps needlessly bloats the path (and at 120 fps in
        // some hosts starves the message thread). Decimate to at most ~2
        // points per pixel; the visible waveform and trigger shape stay
        // intact while paint cost becomes independent of the period.
        auto& path = scopePath;
        path.clear();
        const int maxPoints =
            juce::jmax(64, (int)std::ceil(plot.getWidth()) * 2);
        path.preallocateSpace((maxPoints + 2) * 3);

        if (lfoMode)
        {
            // Sample at fixed screen columns instead of decimating the moving
            // ring buffer on a sliding sample grid. Sharp MSEG transitions
            // (e.g. the Vibrato valley) then scroll left as the exact same
            // shape instead of snapping between different decimation phases.
            const int columns = juce::jmax(2, maxPoints);

            // Advance the scroll position fractionally with elapsed time
            // instead of snapping to the newest published sample. The
            // audio thread publishes in block-sized steps, which made the
            // trace jump sideways; on steep slopes that reads as flicker.
            // The phase re-syncs whenever the target jumps backwards
            // (source switch / history reset) or falls far behind.
            const double targetNewest = (double) juce::jmax(0, available - 1);
            const auto nowMs = juce::Time::getMillisecondCounter();

            if (smoothedScrollNewest < 0.0
                || smoothedScrollNewest > targetNewest
                || targetNewest - smoothedScrollNewest > (double) sampleSpan)
            {
                smoothedScrollNewest = targetNewest;
            }
            else
            {
                const double dtSec =
                    (double) juce::jmax<juce::int64>(0, nowMs - lastScrollPaintMs)
                        / 1000.0;
                smoothedScrollNewest += dtSec * sampleRate;

                if (smoothedScrollNewest > targetNewest)
                    smoothedScrollNewest = targetNewest;
            }

            lastScrollPaintMs = nowMs;
            const float newestOffset = (float) smoothedScrollNewest;

            // Bridge true discontinuities (e.g. the phase reset on a mono
            // LFO retrigger) in the display copy only. A one-sample jump
            // otherwise draws as a near-vertical stroke that crawls between
            // columns as the ring scrolls and reads as flicker/breaks.
            // Genuine MSEG slopes move by at most ~0.08 per ring sample at
            // the subsampled scope rate, while a retrigger jump is ~0.65 in
            // a single sample, so a 0.12 threshold separates the two. The
            // ramp spans about ten screen columns (~60 ms here): clearly
            // steep, but a calm continuous diagonal instead of a flickering
            // vertical. The ring buffer and the audio path are untouched.
            if (available >= 4)
            {
                const float samplesPerColumn =
                    (float) juce::jmax(1, sampleSpan)
                        / (float) juce::jmax(1, columns - 1);
                int bridge = (int) std::lround(10.0f * samplesPerColumn);
                bridge = juce::jlimit(
                    2, juce::jmax(2, available / 8), bridge);

                constexpr float jumpThreshold = 0.12f;
                const int lastIndex = trigger + available - 1;

                for (int i = trigger; i < lastIndex; ++i)
                {
                    const float before = samples[(size_t) i];
                    const float after = samples[(size_t) (i + 1)];

                    if (std::abs(after - before) <= jumpThreshold)
                        continue;

                    const int rampStart = juce::jmax(
                        trigger, i - bridge / 2);
                    const int rampEnd = juce::jmin(
                        lastIndex, rampStart + bridge);
                    const float startValue =
                        samples[(size_t) rampStart];
                    const float endValue = samples[(size_t) rampEnd];
                    const float span =
                        (float) juce::jmax(1, rampEnd - rampStart);

                    for (int k = rampStart; k <= rampEnd; ++k)
                    {
                        const float t =
                            (float) (k - rampStart) / span;
                        samples[(size_t) k] =
                            startValue + (endValue - startValue) * t;
                    }

                    i = rampEnd;
                }
            }

            // Mild centred box blur over about one screen column, display
            // copy only. It takes the remaining sub-pixel crawl out of
            // sharp corners (MSEG peaks/valleys) without meaningfully
            // altering the trace: genuine slopes span >= ~320 ring
            // samples per LFO cycle, so a sine loses < 0.1 % amplitude
            // and a cusp peak rounds by ~1-2 % of full scale over half a
            // column. The audio (PRE/POST) branch is unaffected.
            if (available >= 3)
            {
                const float samplesPerColumn =
                    (float) juce::jmax(1, sampleSpan)
                        / (float) juce::jmax(1, columns - 1);
                const int radius = juce::jmax(
                    1, (int) std::lround(0.5f * samplesPerColumn));

                for (int i = 0; i < available; ++i)
                    scopeSmooth[(size_t) i] =
                        samples[(size_t) (trigger + i)];

                double sum = 0.0;

                for (int k = 0;
                     k <= juce::jmin(available - 1, radius); ++k)
                    sum += (double) scopeSmooth[(size_t) k];

                for (int i = 0; i < available; ++i)
                {
                    const int lo = juce::jmax(0, i - radius);
                    const int hi = juce::jmin(available - 1, i + radius);
                    samples[(size_t) (trigger + i)] =
                        (float) (sum / (double) (hi - lo + 1));

                    if (i - radius >= 0)
                        sum -= (double) scopeSmooth[(size_t) (i - radius)];

                    if (i + radius + 1 < available)
                        sum += (double) scopeSmooth[(size_t) (i + radius + 1)];
                }
            }

            bool started = false;
            float previousY = 0.0f;
            // Display slew limit: no column-to-column step may exceed
            // ~10 % of the plot height. Near-vertical segments disappear
            // into sub-pixel rasterisation and crawl with the fractional
            // scroll position, which reads as flicker at steep MSEG
            // corners and retrigger resets; the clamp turns them into
            // short stable ramps. Genuine slopes (<= ~0.06 value per
            // column here, ~3 % of the plot height) are far below the
            // limit and pass through unchanged.
            const float maxColumnStep = plot.getHeight() * 0.10f;

            for (int column = 0; column < columns; ++column)
            {
                const float x = plot.getX()
                                + plot.getWidth() * (float) column
                                      / (float) (columns - 1);
                const float offset =
                    newestOffset - (plot.getRight() - x) / xStep;

                if (offset < 0.0f)
                    continue;

                const float clamped = juce::jlimit(0.0f, newestOffset, offset);
                const int i0 = (int) std::floor(clamped);
                const int i1 = juce::jmin(available - 1, i0 + 1);
                const float frac = clamped - (float) i0;
                const float v0 = samples[(size_t)(trigger + i0)];
                const float v1 = samples[(size_t)(trigger + i1)];
                const float value = v0 + (v1 - v0) * frac;
                float y = plot.getCentreY()
                                - juce::jlimit(-peak * 1.2f, peak * 1.2f,
                                               value)
                                      * displayGain;

                if (started)
                    y = juce::jlimit(previousY - maxColumnStep,
                                     previousY + maxColumnStep, y);

                previousY = y;

                if (! started)
                {
                    path.startNewSubPath(x, y);
                    started = true;
                }
                else
                {
                    path.lineTo(x, y);
                }
            }
        }
        else
        {
            // Audio traces can span thousands of samples while the plot is
            // only a few hundred pixels wide. Decimate to at most ~2 points
            // per pixel while keeping the trigger shape intact.
            const int step =
                juce::jmax(1, (available + maxPoints - 1) / maxPoints);
            int lastDrawn = -1;
            const auto addPoint = [&](int sampleOffset)
            {
                const int index = trigger + sampleOffset;
                const float x =
                    plot.getRight() - (float)(available - 1 - sampleOffset) * xStep;
                const float y = plot.getCentreY()
                                - juce::jlimit(-peak * 1.2f, peak * 1.2f,
                                               samples[(size_t)index])
                                      * displayGain;

                if (lastDrawn < 0)
                    path.startNewSubPath(x, y);
                else
                    path.lineTo(x, y);

                lastDrawn = sampleOffset;
            };

            for (int i = 0; i < available; i += step)
                addPoint(i);

            if (available > 0 && lastDrawn != available - 1)
                addPoint(available - 1);
        }

        g.setColour(accent);
        g.strokePath(path, juce::PathStrokeType(1.2f));
    }

private:
    // One closed glyph contour, resampled at uniform arc length and stored in
    // origin-centred plot coordinates. These samples are both the morph
    // targets and the final hollow outline polyline.
    struct IntroContour
    {
        std::vector<juce::Point<float>> points;
    };

    // Flattened contour before arc-length resampling.
    struct IntroRawContour
    {
        std::vector<juce::Point<float>> points;
        std::vector<float> cumulative;
        float length = 0.0f;
    };

    static juce::Point<float> introRawPointAt(const IntroRawContour& contour,
                                              float distance)
    {
        const auto found = std::lower_bound(contour.cumulative.begin(),
                                            contour.cumulative.end(),
                                            distance);

        if (found == contour.cumulative.end())
            return contour.points.back();

        const size_t index = (size_t) (found - contour.cumulative.begin());

        if (index == 0)
            return contour.points.front();

        const float d0 = contour.cumulative[index - 1];
        const float d1 = contour.cumulative[index];
        const float t = d1 > d0 ? juce::jlimit(0.0f, 1.0f,
                                               (distance - d0) / (d1 - d0))
                                : 0.0f;
        return contour.points[index - 1]
               + (contour.points[index] - contour.points[index - 1]) * t;
    }

    // Build the version glyph outlines once per plot size, scaled to fit the
    // display and centred on the origin. Each contour is flattened and then
    // resampled at uniform arc length so the intro can morph a sampled sine
    // wave directly into the hollow lettering.
    void buildVersionGlyphPath(juce::Rectangle<float> plot)
    {
        introGlyphPlotWidth = plot.getWidth();
        introGlyphPlotHeight = plot.getHeight();
        introContours.clear();
        introSampleCount = 0;
        introGlyphBounds = {};

        if (introVersionText.isEmpty())
            introVersionText = scopeVersionLabel();

        juce::GlyphArrangement glyphs;

        // Film: thin, slightly condensed IBM Plex Medium matching the KLANG
        // wordmark; other themes fall back to the regular bold UI font.
        const juce::Font glyphFont =
            klangtheme::filmBase
                ? klangfont::filmLabelMediumFont(100.0f, 0.02f)
                : juce::Font(klangfont::options(100.0f, juce::Font::bold));
        glyphs.addLineOfText(glyphFont, introVersionText, 0.0f, 0.0f);

        juce::Path path;
        glyphs.createPath(path);

        // Slightly narrower than tall (elongated lettering like the wordmark).
        constexpr float glyphAspectX = 0.82f;
        path.applyTransform(juce::AffineTransform::scale(glyphAspectX, 1.0f));

        const auto raw = path.getBounds();

        if (raw.getWidth() <= 0.0f || raw.getHeight() <= 0.0f)
            return;

        const float maxWidth = plot.getWidth() * 0.74f;
        const float maxHeight = plot.getHeight() * 0.56f;
        const float scale =
            juce::jmin(maxWidth / raw.getWidth(), maxHeight / raw.getHeight());

        if (! (scale > 0.0f))
            return;

        const auto centre = raw.getCentre();
        // JUCE's raw AffineTransform constructor is row-major:
        // (mat00, mat01, mat02, mat10, mat11, mat12).
        path.applyTransform(juce::AffineTransform(
            scale, 0.0f, -centre.x * scale,
            0.0f, scale, -centre.y * scale));
        introGlyphBounds = path.getBounds();

        // Flatten each glyph contour into a polyline; PathFlatteningIterator
        // emits connected line segments, so a jump in the start point marks
        // the next contour.
        juce::PathFlatteningIterator it(path, juce::AffineTransform(), 0.2f);
        std::vector<juce::Point<float>> current;
        std::vector<IntroRawContour> rawContours;

        const auto pushContour = [&]()
        {
            if (current.size() < 2)
            {
                current.clear();
                return;
            }

            if (current.back().getDistanceFrom(current.front()) > 0.01f)
                current.push_back(current.front());

            IntroRawContour contour;
            contour.points = std::move(current);
            current.clear();
            contour.cumulative.resize(contour.points.size(), 0.0f);

            for (size_t i = 1; i < contour.points.size(); ++i)
                contour.cumulative[i] =
                    contour.cumulative[i - 1]
                    + contour.points[i].getDistanceFrom(
                        contour.points[i - 1]);

            contour.length = contour.cumulative.back();

            if (contour.length < 1.0f)
                return;

            rawContours.push_back(std::move(contour));
        };

        bool havePrevious = false;
        float prevX = 0.0f;
        float prevY = 0.0f;

        while (it.next())
        {
            const bool startsNew =
                ! havePrevious
                || std::abs(it.x1 - prevX) > 0.01f
                || std::abs(it.y1 - prevY) > 0.01f;

            if (startsNew)
            {
                pushContour();
                current.emplace_back(it.x1, it.y1);
            }

            current.emplace_back(it.x2, it.y2);
            prevX = it.x2;
            prevY = it.y2;
            havePrevious = true;
        }

        pushContour();

        if (rawContours.empty())
        {
            introGlyphBounds = {};
            return;
        }

        constexpr float sampleSpacing = 1.25f;
        int sampleTotal = 0;

        for (const auto& rawContour : rawContours)
        {
            const int steps = juce::jmax(
                2, (int) std::ceil(rawContour.length / sampleSpacing));

            IntroContour contour;
            contour.points.reserve((size_t) steps + 1);

            for (int i = 0; i <= steps; ++i)
            {
                const float distance =
                    rawContour.length * (float) i / (float) steps;
                contour.points.push_back(
                    introRawPointAt(rawContour, distance));
            }

            sampleTotal += (int) contour.points.size();
            introContours.push_back(std::move(contour));
        }

        introSampleCount = sampleTotal;
    }

    // Until the first note (and only once per plug-in instance) the scope
    // briefly opens the hollow plugin version outline from the centre, holds
    // it and closes it back toward the centre. Runs once, never loops.
    void paintVersionIntro(juce::Graphics& g, juce::Rectangle<float> plot)
    {
        if (hasSound || introDone)
            return;

        const double nowMs = juce::Time::getMillisecondCounterHiRes();

        if (introStartMs <= 0.0)
            introStartMs = nowMs;

        const double elapsed = introSnapshotElapsedMs >= 0.0
                                   ? introSnapshotElapsedMs
                                   : nowMs - introStartMs;

        constexpr double openMs = 650.0;
        constexpr double holdMs = 1000.0;
        constexpr double closeMs = 550.0;
        constexpr double holdEndMs = openMs + holdMs;
        constexpr double totalMs = holdEndMs + closeMs;

        if (elapsed >= totalMs)
        {
            finishIntro();
            return;
        }

        if (std::abs(introGlyphPlotWidth - plot.getWidth()) > 0.5f
            || std::abs(introGlyphPlotHeight - plot.getHeight()) > 0.5f)
            buildVersionGlyphPath(plot);

        if (introContours.empty())
            return;

        const float centreX = plot.getCentreX();
        const float centreY = plot.getCentreY();

        // Vertical unfold envelope: the outline opens symmetrically upward
        // and downward out of the horizontal centre line (ease-out), holds,
        // then folds back onto the centre line. The horizontal width stays
        // the full original glyph width the whole time.
        float verticalScale = 1.0f;
        float traceAlpha = 1.0f;

        if (elapsed < openMs)
        {
            const float t = (float) juce::jlimit(0.0, 1.0, elapsed / openMs);
            const float eased = 1.0f - std::pow(1.0f - t, 3.0f);
            verticalScale = eased;
            const float a = juce::jlimit(0.0f, 1.0f, t / 0.18f);
            traceAlpha = a * a * (3.0f - 2.0f * a);
        }
        else if (elapsed > holdEndMs)
        {
            const float t = (float) juce::jlimit(
                0.0, 1.0, (elapsed - holdEndMs) / closeMs);
            const float eased = t * t * (3.0f - 2.0f * t);
            verticalScale = 1.0f - eased;
            const float fade =
                juce::jlimit(0.0f, 1.0f, (t - 0.72f) / 0.28f);
            traceAlpha = 1.0f - fade * fade * (3.0f - 2.0f * fade);
        }

        const bool film = klangtheme::filmBase;
        const juce::Colour ink =
            film ? klangtheme::film::whitePrimary() : accent;
        const juce::Colour glow =
            film ? klangtheme::film::inkGlow() : accent;

        juce::Path outlinePath;

        for (const auto& contour : introContours)
        {
            bool started = false;

            for (const auto& target : contour.points)
            {
                const float x = centreX + target.x;
                const float y = centreY + target.y * verticalScale;

                if (! started)
                {
                    outlinePath.startNewSubPath(x, y);
                    started = true;
                }
                else
                {
                    outlinePath.lineTo(x, y);
                }
            }
        }

        // Delicate oscilloscope trace: thin luminous line with a soft
        // phosphor bloom, no filled glyphs and no heavy point markers.
        if (traceAlpha > 0.0f && ! outlinePath.isEmpty())
        {
            juce::Graphics::ScopedSaveState traceState(g);
            g.reduceClipRegion(plot.toNearestInt());

            g.setColour(glow.withAlpha(0.05f * traceAlpha));
            g.strokePath(outlinePath,
                         juce::PathStrokeType(3.0f,
                                              juce::PathStrokeType::curved,
                                              juce::PathStrokeType::rounded));
            g.setColour(glow.withAlpha(0.11f * traceAlpha));
            g.strokePath(outlinePath,
                         juce::PathStrokeType(1.5f,
                                              juce::PathStrokeType::curved,
                                              juce::PathStrokeType::rounded));
            g.setColour(ink.withAlpha(0.88f * traceAlpha));
            g.strokePath(outlinePath,
                         juce::PathStrokeType(0.78f,
                                              juce::PathStrokeType::curved,
                                              juce::PathStrokeType::rounded));
        }
    }

    void finishIntro()
    {
        introDone = true;
    }

    // Repaint pacing: driving the scope from a free-running 60 Hz timer
    // drifts against the display's vsync (the timer period is an integer
    // number of milliseconds and the message-thread delivery jitters), so
    // a paint periodically slips past its vsync slot and the previous
    // frame stays up for an extra slot - a visible micro-stutter roughly
    // once a second. The VBlankAttachment therefore drives repaints in
    // display phase whenever the peer delivers vblank events. The 60 Hz
    // timer only runs before the first vblank and when vblank events stop;
    // while vblank is active a 2 Hz watchdog checks that they still arrive.
    void repaintScope()
    {
        // pathSwitch only changes when the scope mode changes; repainting it
        // on every scope frame rebuilds fonts and measures glyphs needlessly.
        const int mode = scopeModeFor(processor);

        if (mode != lastPathSwitchMode)
        {
            lastPathSwitchMode = mode;
            pathSwitch.repaint();
        }

        const int lfoIndex = processor.getScopeLfoIndex();
        const int recordedSource = processor.getScopeRecordedSource();
        const bool introFrames = !hasSound && !introDone;

        if (repaintGate.update(processor.getScopeRevision(), mode, lfoIndex,
                               recordedSource, introFrames))
            repaint();
    }

    void startFallbackClock()
    {
        if (clockMode != ClockMode::Fallback)
        {
            clockMode = ClockMode::Fallback;
            startTimerHz(ScopeFramePacer::fallbackHz);
        }
    }

    void startWatchdogClock()
    {
        if (clockMode != ClockMode::Watchdog)
        {
            clockMode = ClockMode::Watchdog;
            startTimerHz(ScopeFramePacer::watchdogHz);
        }
    }

    void handleVBlank(double timestampSec)
    {
        if (! isShowing() || ! isVisible())
            return;

        // Vblank has taken over; stop the 60 Hz fallback wakes.
        startWatchdogClock();

        // Use the timestamp captured by JUCE's vblank thread (same monotonic
        // clock as getMillisecondCounterHiRes) instead of the time when the
        // async update reaches the message thread. Delivery jitter must not
        // disturb the measured refresh period or the watchdog window.
        const double now = timestampSec > 0.0
                               ? timestampSec * 1000.0
                               : juce::Time::getMillisecondCounterHiRes();
        const double delta =
            vblankSeen && lastVBlankMs > 0.0 ? now - lastVBlankMs : 0.0;
        vblankSeen = true;
        lastVBlankMs = now;

        if (delta > 0.0)
            framePacer.observeVBlank(delta);

        if (!framePacer.shouldPaintOnVBlank())
            return;

        repaintScope();
    }

    void timerCallback() override
    {
        if (! isShowing() || ! isVisible())
            return;

        const double now = juce::Time::getMillisecondCounterHiRes();

        if (vblankSeen
            && now - lastVBlankMs < ScopeFramePacer::watchdogTimeoutMs)
        {
            startWatchdogClock();
            return; // The vblank callback is driving the repaint already.
        }

        // No recent vblank (peers without vblank support, minimised windows
        // or a stopped callback): take over at 60 Hz again.
        startFallbackClock();
        repaintScope();
    }

    enum class ClockMode
    {
        Fallback,
        Watchdog
    };

    ScopePathSwitchT<ProcessorType> pathSwitch;
    ProcessorType& processor;
    juce::VBlankAttachment vblankAttachment;
    ClockMode clockMode = ClockMode::Fallback;
    bool vblankSeen = false;
    double lastVBlankMs = 0.0;
    ScopeFramePacer framePacer;
    ScopeRepaintGate repaintGate;
    bool framed = false;
    bool hasSound = false;
    bool introDone = false;
    double introStartMs = 0.0;
    double introSnapshotElapsedMs = -1.0;
    juce::uint32 lastNoteOnCount = 0;
    juce::String introVersionText;
    std::vector<IntroContour> introContours;
    int introSampleCount = 0;
    juce::Rectangle<float> introGlyphBounds;
    float introGlyphPlotWidth = -1.0f;
    float introGlyphPlotHeight = -1.0f;
    int lastPathSwitchMode = -1;
    std::array<float, 32768> scopeData{};
    std::array<float, 32768> scopeSmooth{};
    juce::Path scopePath;
    // Fractional LFO scroll position (ring-sample domain), advanced by
    // elapsed time at the scope sample rate so block-wise publishing does
    // not step the trace. -1 = resync to the newest published sample.
    double smoothedScrollNewest = -1.0;
    juce::int64 lastScrollPaintMs = 0;
};

} // namespace polyui
