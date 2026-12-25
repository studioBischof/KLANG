#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <array>
#include <cmath>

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
    const auto* lfo = processor.apvts.getRawParameterValue("scopeLfo");

    if (lfo != nullptr && lfo->load() > 0.5f)
        return 2;

    const auto* post = processor.apvts.getRawParameterValue("scopePost");
    return (post != nullptr && post->load() > 0.5f) ? 1 : 0;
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

            if (isActive)
            {
                const float width =
                    juce::GlyphArrangement::getStringWidth(font, labels[i]);
                const float right = (float)textArea.getRight();
                const float underlineY = (float)area.getBottom() - 2.0f;
                g.fillRect(juce::Rectangle<float>(
                    right - width, underlineY, width, 2.0f));
            }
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
          vblankAttachment(this, [this] { handleVBlank(); })
    {
        setInterceptsMouseClicks(true, true);
        interaction::declare(*this, interaction::Cursor::Hand, interaction::Hover::None);
        addAndMakeVisible(pathSwitch);
        // Start with the 60 Hz fallback until the first vblank arrives; once
        // vblank is driving the scope the timer drops to a 2 Hz watchdog (see
        // handleVBlank()/timerCallback() below) instead of waking 60x/s.
        clockMode = ClockMode::Fallback;
        startTimerHz(ScopeFramePacer::fallbackHz);
    }

    ~ScopeComponentT() override { stopTimer(); }

    void mouseDown(const juce::MouseEvent&) override
    {
        setScopeMode(processor, (scopeModeFor(processor) + 1) % 3);
        pathSwitch.repaint();
        repaint();
    }

    void resized() override
    {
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

    void paint(juce::Graphics& g) override
    {
        // A note ends the greeting immediately, even while the displayed
        // signal is still silent (for example behind a slow filter envelope).
        const auto noteOns = processor.getNoteOnCount();

        if (noteOns != lastNoteOnCount)
        {
            lastNoteOnCount = noteOns;
            hasSound = true;
            finishWelcome();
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
        // the plot in the remaining area.
        if (framed)
            plot.removeFromTop(12.0f);

        // Mid-Dark: a very subtle background grid (same idea as the filter
        // curve grid) keeps the idle scope from reading as a blank panel.
        // Drawn behind the welcome text and waveform using the theme's scope
        // grid colour; other themes keep their existing empty scope.
        if (editorUsesNewTheme() && klangtheme::midDarkBase)
        {
            g.setColour(klangtheme::color::scope::gridZero.withAlpha(0.75f));

            for (int i = 1; i < 4; ++i)
            {
                const float t = (float) i / 4.0f;
                const float x = std::round(plot.getX() + t * plot.getWidth());
                const float y = std::round(plot.getY() + t * plot.getHeight());
                g.fillRect(juce::Rectangle<float>(x, plot.getY(), 1.0f,
                                                  plot.getHeight()));
                g.fillRect(juce::Rectangle<float>(plot.getX(), y, plot.getWidth(),
                                                  1.0f));
            }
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
        // necessary so the display stays reasonably close to "live".
        int readCount = 0;

        if (lfoMode)
            readCount = juce::jlimit(64, (int)samples.size(), window + 8);
        else
            readCount = juce::jlimit(
                8192, (int)samples.size(),
                window + (int)(period * 2.0) + 8);

        const int count = processor.readScopeSamples(samples.data(), readCount);

        if (count < 64)
        {
            if (!lfoMode)
                paintWelcome(g, plot);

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
                paintWelcome(g, plot);
                return;
            }

            // From the first note on the greeting is gone for good.
            hasSound = true;
            finishWelcome();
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
                bool armed = false;

                for (int i = 1; i < count - window; ++i)
                {
                    if (samples[(size_t)i] < -threshold)
                        armed = true;
                    else if (armed && samples[(size_t)i] > threshold)
                        return i;
                }

                return -1;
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

        // LFO traces can span up to 32,000 samples while the plot is only a
        // few hundred pixels wide. Plotting one vertex per sample at up to
        // 120 fps saturates the message thread and starves the audio engine.
        // Decimate to at most ~2 points per pixel; this keeps the visible
        // waveform and trigger shape while making paint cost independent of
        // the LFO period.
        const int maxPoints =
            lfoMode ? juce::jmax(64, (int)std::ceil(plot.getWidth()) * 2)
                    : juce::jmax(1, available);
        const int step =
            juce::jmax(1, (available + maxPoints - 1) / maxPoints);

        juce::Path path;
        path.preallocateSpace((maxPoints + 2) * 3);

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

        g.setColour(accent);
        g.strokePath(path, juce::PathStrokeType(1.2f));
    }

private:
    // Until the first note the scope greets with a scrolling line of text.
    void paintWelcome(juce::Graphics& g, juce::Rectangle<float> plot)
    {
        if (hasSound || welcomeDone)
            return;

        // The greeting waits a moment after the editor opens, so the window has
        // settled before the word starts moving.
        if (welcomeStartMs <= 0.0)
            welcomeStartMs = juce::Time::getMillisecondCounterHiRes();

        if (welcomeWord.isEmpty())
        {
            static const juce::StringArray words{
                "HELLO", "HALLO", "HOLA", "CIAO",
                juce::String::fromUTF8("OL\xC3\x81"), "HEJ",
                "BONJOUR", "SALUT", "AHOJ", "HEI",
                juce::String::fromUTF8("CZE\xC5\x9A\xC4\x86"), "MERHABA"
            };

            const auto word =
                words[juce::Random::getSystemRandom().nextInt(words.size())];

            // No space glyphs between the letters and no extra tracking: the
            // greeting uses the font's natural, much tighter spacing.
            welcomeWord = word;
        }

        welcomeActive = true;

        // Build the glyph outline once per plot height instead of every frame.
        if (welcomeGlyphPath.isEmpty()
            || std::abs(welcomeGlyphHeight - plot.getHeight()) > 0.5f)
        {
            juce::GlyphArrangement glyphs;
            glyphs.addLineOfText(
                juce::Font(klangfont::options(
                    100.0f, juce::Font::bold | juce::Font::italic)),
                welcomeWord, 0.0f, 0.0f);

            juce::Path path;
            glyphs.createPath(path);

            const auto bounds = path.getBounds();

            if (bounds.getWidth() <= 0.0f || bounds.getHeight() <= 0.0f)
                return;

            path.applyTransform(juce::AffineTransform::scale(
                plot.getHeight() * 0.84f / bounds.getHeight()));

            welcomeGlyphPath = std::move(path);
            welcomeGlyphHeight = plot.getHeight();
        }

        const auto bounds = welcomeGlyphPath.getBounds();

        // One pass takes about 2.2 s, after a 3 s pause.
        constexpr double delayMs = 3000.0;
        constexpr double passMs = 2200.0;
        const float cycle = bounds.getWidth() + plot.getWidth() + 40.0f;

        const double elapsed = juce::Time::getMillisecondCounterHiRes()
                               - welcomeStartMs - delayMs;

        if (elapsed <= 0.0)
            return;

        const float x = plot.getRight() + 20.0f
                        - (float)(elapsed * (double)cycle / passMs);

        // The greeting runs through only once; afterwards the scope stays empty
        // until the first note arrives.
        if (x + bounds.getWidth() < plot.getX() - 20.0f)
        {
            finishWelcome();
            return;
        }

        // A little below the centre so the letters keep clear of PRE/POST.
        const auto transform = juce::AffineTransform::translation(
            x - bounds.getX(), plot.getCentreY() + 6.0f - bounds.getCentreY());

        juce::Graphics::ScopedSaveState state(g);
        g.reduceClipRegion(plot.toNearestInt());
        g.setColour(accent);
        g.fillPath(welcomeGlyphPath, transform);
    }

    void finishWelcome()
    {
        if (! welcomeActive)
            return;

        welcomeActive = false;
        welcomeDone = true;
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
        const bool welcomeFrames = !hasSound && !welcomeDone;

        if (repaintGate.update(processor.getScopeRevision(), mode, lfoIndex,
                               recordedSource, welcomeFrames))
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

    void handleVBlank()
    {
        // Vblank has taken over; stop the 60 Hz fallback wakes.
        startWatchdogClock();

        const double now = juce::Time::getMillisecondCounterHiRes();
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
    bool welcomeDone = false;
    bool welcomeActive = false;
    double welcomeStartMs = 0.0;
    juce::uint32 lastNoteOnCount = 0;
    juce::String welcomeWord;
    juce::Path welcomeGlyphPath;
    float welcomeGlyphHeight = -1.0f;
    int lastPathSwitchMode = -1;
    std::array<float, 32768> scopeData{};
};

} // namespace polyui
