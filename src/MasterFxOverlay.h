#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include <array>
#include <atomic>
#include <cmath>
#include <functional>
#include <memory>
#include <vector>

#include "PluginLookAndFeel.h"
#include "ui/ExplanationTooltip.h"
#include "ui/FilmLayout.h"
#include "ui/PolyWidgets.h"

namespace polyui
{

// Click-through wash that greys the chain box while the master FX chain is
// bypassed, mirroring MasterFxDimOverlay on the main page.
class ChainDimWash : public juce::Component
{
public:
    ChainDimWash() { setInterceptsMouseClicks(false, false); }

    void paint(juce::Graphics& g) override
    {
        g.setColour(polytheme::roles::backdropWash());
        g.fillRoundedRectangle(getLocalBounds().toFloat(),
                               klangtheme::geometry::radiusControl);
    }
};

// Compact toggle button used for Auto Gain in the compressor row.
class CompSoloButton : public juce::Button
{
public:
    explicit CompSoloButton(const juce::String& text) : juce::Button(text)
    {
        setClickingTogglesState(false);
        interaction::declare(*this, interaction::Cursor::Hand,
                             interaction::Hover::None);
    }

    void paintButton(juce::Graphics& g, bool highlighted, bool down) override
    {
        const auto r = getLocalBounds();
        const bool on = getToggleState();

        // Same framed-button paint as every other Film chip (shared
        // helper in KlangLookAndFeel): identical frame, fill and hover.
        klangtheme::paintFilmFramedControlBackground(
            g, r.toFloat(), on, highlighted, down, isEnabled());
        g.setFont(klangfont::filmLabelMediumFont(
            klangtheme::film::typography::labelScale,
            klangtheme::film::typography::trackingValue));
        g.setColour(on ? klangtheme::segmented::activeText
                       : klangtheme::segmented::inactiveText);
        g.drawFittedText(getButtonText(), r.reduced(2, 0),
                         juce::Justification::centred, 1, 0.7f);
    }
};

// Film IR dropdown: same flat value-dropdown paint as
// KlangLookAndFeel::drawComboBox (underlined text, flanking hover arrows), but
// in the knob-label size (14 px), SemiBold and uppercase so it matches the
// "IR:" caption beside it. Other themes keep the normal combo paint.
class FilmIrComboBox : public PresetComboBox
{
public:
    // Same geometry as paint(): the IR field is 14 px SemiBold uppercase with
    // a configurable left inset, so arrow hit zones and text clicks match the
    // painted glyphs exactly (text clicks open the IR list, arrows step).
    void filmValueTextRange(float& textX, float& textEnd) const override
    {
        const auto font = klangfont::filmLabelFont(
            klangtheme::film::typography::labelScale, true,
            klangtheme::film::typography::trackingValue);
        const float leftInset = (float) (int) getProperties().getWithDefault(
            "filmTextLeftInset", 0);
        auto text = getText();

        if ((bool) getProperties().getWithDefault(
                "filmValueUpperCase", true))
            text = text.toUpperCase();

        const auto glyphs = klangtheme::film::dropdown::layoutValueText(
            font, text, getLocalBounds().toFloat(), leftInset);
        const auto ink = glyphs.getBoundingBox(0, glyphs.getNumGlyphs(), true);
        textX = ink.getX();
        textEnd = ink.getRight();
    }

    void paint(juce::Graphics& g) override
    {
        const auto bounds = getLocalBounds().toFloat();
        const auto ink = klangtheme::film::whitePrimary();
        const bool filmHovered =
            isMouseOver(true)
            || (bool) getProperties().getWithDefault("filmForceHover", false);
        auto text = getText();

        if ((bool) getProperties().getWithDefault("filmValueUpperCase", true))
            text = text.toUpperCase();

        const auto font = klangfont::filmLabelFont(
            klangtheme::film::typography::labelScale, true,
            klangtheme::film::typography::trackingValue);
        const float leftInset = (float) (int) getProperties().getWithDefault(
            "filmTextLeftInset", 0);
        auto glyphs = klangtheme::film::dropdown::layoutValueText(
            font, text, bounds, leftInset);
        const auto inkBox = glyphs.getBoundingBox(
            0, glyphs.getNumGlyphs(), true);

        g.setColour(findColour(juce::ComboBox::textColourId));
        glyphs.draw(g);

        g.setColour(ink.withAlpha(klangtheme::film::alpha::underline));
        g.fillRect(juce::Rectangle<float>(
            inkBox.getX(),
            bounds.getCentreY()
                + klangtheme::film::dropdown::valueUnderlineOffsetY,
            juce::jmax(1.0f, inkBox.getWidth()),
            klangtheme::film::dropdown::valueUnderlineThickness));

        if (filmHovered && getNumItems() > 1)
            klangtheme::film::arrow::drawFlanking(
                g, inkBox.getX(), inkBox.getRight(), bounds.getCentreY(), ink);
    }
};

// V05 chain direction chevron, drawn above the filled chainFrame card.
class ChainChevron : public juce::Component
{
public:
    ChainChevron() { setInterceptsMouseClicks(false, false); }

    void paint(juce::Graphics& g) override
    {
        const auto c = getLocalBounds().toFloat().getCentre();
        constexpr float halfHeight = 5.0f;
        constexpr float halfWidth = 3.0f;

        juce::Path chevron;
        chevron.startNewSubPath(c.x - halfWidth, c.y - halfHeight);
        chevron.lineTo(c.x + halfWidth, c.y);
        chevron.lineTo(c.x - halfWidth, c.y + halfHeight);

        g.setColour(klangtheme::color::text::labelGray);
        g.strokePath(chevron,
                     juce::PathStrokeType(1.6f, juce::PathStrokeType::curved,
                                          juce::PathStrokeType::rounded));
    }
};

// Compact compressor transfer-curve display for the COMP card: input/output
// dB curve with threshold, ratio and makeup, plus a live input-level marker
// and gain-reduction readout. Drawn in the same graph language as the main
// page infographics (dark well, fine grid, white curve, label-gray text).
class CompressorGraph : public juce::Component, private juce::Timer
{
public:
    CompressorGraph(juce::AudioProcessorValueTreeState& stateIn,
                    std::function<float()> inputPeakSource,
                    std::function<float()> gainReductionSource)
        : state(stateIn),
          inputPeak(std::move(inputPeakSource)),
          gainReduction(std::move(gainReductionSource))
    {
        setInterceptsMouseClicks(false, false);
        thresholdValue = state.getRawParameterValue("compThrMid");
        ratioValue = state.getRawParameterValue("compRatioMid");
        makeupValue = state.getRawParameterValue("compMakeupMid");
        compEnabledValue = state.getRawParameterValue("compEnabled");
        startTimerHz(30);
    }

    ~CompressorGraph() override { stopTimer(); }

    void refreshTheme() { repaint(); }

    void paint(juce::Graphics& g) override
    {
        const auto bounds = getLocalBounds().toFloat();

        if (bounds.getWidth() <= 4.0f || bounds.getHeight() <= 4.0f)
            return;

        const auto well = klangtheme::graph::wellFor(this);
        g.setColour(well);
        g.fillRoundedRectangle(bounds, 3.0f);
        g.setColour(klangHairline());
        g.drawRoundedRectangle(bounds.reduced(0.5f), 3.0f, 1.0f);

        auto plot = bounds.reduced(7.0f, 6.0f);
        auto textRow = plot.removeFromBottom(14.0f);

        if (plot.getWidth() <= 4.0f || plot.getHeight() <= 4.0f)
            return;

        const float thr = juce::jlimit(-30.0f, 0.0f,
            thresholdValue != nullptr ? thresholdValue->load() : -15.9f);
        const float ratio = juce::jlimit(1.0f, 10.0f,
            ratioValue != nullptr ? ratioValue->load() : 5.1f);
        const float makeup = juce::jlimit(-12.0f, 24.0f,
            makeupValue != nullptr ? makeupValue->load() : 1.1f);
        const bool enabled = compEnabledValue == nullptr
                             || compEnabledValue->load() > 0.5f;

        constexpr float kMinDb = -48.0f;
        constexpr float kMaxDb = 24.0f;

        auto mapX = [&](float db)
        {
            return plot.getX()
                   + juce::jlimit(0.0f, 1.0f, (db - kMinDb) / (kMaxDb - kMinDb))
                         * plot.getWidth();
        };
        auto mapY = [&](float db)
        {
            return plot.getBottom()
                   - juce::jlimit(0.0f, 1.0f, (db - kMinDb) / (kMaxDb - kMinDb))
                         * plot.getHeight();
        };

        // Fine grid.
        for (float db = -36.0f; db <= 12.0f; db += 12.0f)
        {
            g.setColour(klangHairline().withAlpha(0.55f));
            g.drawHorizontalLine(juce::roundToInt(mapY(db)),
                                 plot.getX(), plot.getRight());
            g.drawVerticalLine(juce::roundToInt(mapX(db)),
                               plot.getY(), plot.getBottom());
        }

        // 0 dB reference.
        g.setColour(klangHairline());
        g.drawHorizontalLine(juce::roundToInt(mapY(0.0f)),
                             plot.getX(), plot.getRight());

        // Threshold marker.
        const float thrX = mapX(thr);
        g.setColour(klangtheme::film::whitePrimary().withAlpha(0.28f));
        const float dash = 3.0f;
        for (float y = plot.getY(); y < plot.getBottom(); y += dash * 2.0f)
            g.drawLine(thrX, y, thrX, juce::jmin(y + dash, plot.getBottom()),
                       1.0f);

        // Transfer curve.
        juce::Path curve;
        bool started = false;

        for (int i = 0; i <= 64; ++i)
        {
            const float inDb = kMinDb + (kMaxDb - kMinDb) * (float) i / 64.0f;
            const float outDb = (inDb <= thr
                                     ? inDb
                                     : thr + (inDb - thr) / ratio)
                                + makeup;
            const float x = mapX(inDb);
            const float y = mapY(outDb);

            if (! started)
            {
                curve.startNewSubPath(x, y);
                started = true;
            }
            else
            {
                curve.lineTo(x, y);
            }
        }

        const auto curveColour = klangtheme::film::whitePrimary().withAlpha(
            enabled ? 1.0f : 0.35f);

        // Flat gradient fill under the curve (same language as the ADSR and
        // filter graphs: white at the plot top fading to transparent at the
        // bottom).
        juce::Path areaPath(curve);
        areaPath.lineTo(plot.getBottomRight());
        areaPath.lineTo(plot.getBottomLeft());
        areaPath.closeSubPath();

        const float fillAlpha = enabled ? 1.0f : 0.35f;
        juce::ColourGradient fill(
            klangtheme::film::colour::curveFillTop.withMultipliedAlpha(fillAlpha),
            plot.getX(), plot.getY(),
            klangtheme::film::colour::curveFillBottom.withMultipliedAlpha(fillAlpha),
            plot.getX(), plot.getBottom(), false);
        g.saveState();
        g.reduceClipRegion(plot.toNearestInt());
        g.setGradientFill(fill);
        g.fillPath(areaPath);
        g.restoreState();

        g.setColour(curveColour.withAlpha(0.12f));
        g.strokePath(curve, juce::PathStrokeType(4.0f));

        g.saveState();
        g.reduceClipRegion(plot.toNearestInt());
        g.setColour(curveColour);
        g.strokePath(curve, juce::PathStrokeType(
            1.4f, juce::PathStrokeType::curved,
            juce::PathStrokeType::rounded));
        g.restoreState();

        // Live input marker on the curve.
        const float peakDb = juce::Decibels::gainToDecibels(
            juce::jmax(1.0e-6f, displayedPeak), -120.0f);
        const float shownIn = juce::jlimit(kMinDb, kMaxDb, peakDb);
        const float shownOut = juce::jlimit(
            kMinDb, kMaxDb,
            (shownIn <= thr ? shownIn : thr + (shownIn - thr) / ratio)
                + makeup);
        const float markerX = mapX(shownIn);
        const float markerY = mapY(shownOut);

        if (enabled && displayedPeak > 1.0e-5f)
        {
            g.setColour(klangtheme::film::whitePrimary().withAlpha(0.35f));
            g.drawLine(markerX, plot.getBottom(), markerX, markerY, 1.0f);
            g.setColour(klangtheme::film::whitePrimary());
            g.fillEllipse(markerX - 2.6f, markerY - 2.6f, 5.2f, 5.2f);
        }

        // Readout: input level and live gain reduction.
        const auto textFont = klangfont::filmLabelMediumFont(9.4f, 0.02f);
        g.setFont(textFont);
        g.setColour(klangtheme::film::whitePrimary().withAlpha(0.65f));
        const juce::String inText =
            displayedPeak > 1.0e-5f
                ? "IN " + juce::String(peakDb, 1)
                : juce::String("IN --");
        const juce::String grText =
            displayedGr > 0.05f
                ? "GR -" + juce::String(displayedGr, 1)
                : juce::String("GR 0");
        g.drawText(inText, textRow.removeFromLeft(textRow.getWidth() * 0.5f),
                   juce::Justification::centredLeft, false);
        g.drawText(grText, textRow, juce::Justification::centredRight, false);
    }

private:
    static juce::Colour klangHairline()
    {
        return klangtheme::film::whitePrimary().withAlpha(0.18f);
    }

    void timerCallback() override
    {
        const float peak = inputPeak ? juce::jmax(0.0f, inputPeak()) : 0.0f;
        const float gr = gainReduction
                             ? juce::jmax(0.0f, gainReduction())
                             : 0.0f;

        // The audio-side meter already has fast attack / slow release. Here a
        // gentle symmetric low-pass settles the 30 Hz frame sampling; an
        // asymmetric "instant drop" here turned tiny source ripple into a
        // visible sawtooth jump on every frame.
        constexpr float meterBlend = 0.22f;
        displayedPeak += (peak - displayedPeak) * meterBlend;
        displayedGr += (gr - displayedGr) * meterBlend;

        if (displayedPeak < 1.0e-6f)
            displayedPeak = 0.0f;

        if (displayedGr < 0.002f)
            displayedGr = 0.0f;

        repaint();
    }

    juce::AudioProcessorValueTreeState& state;
    std::function<float()> inputPeak;
    std::function<float()> gainReduction;
    std::atomic<float>* thresholdValue = nullptr;
    std::atomic<float>* ratioValue = nullptr;
    std::atomic<float>* makeupValue = nullptr;
    std::atomic<float>* compEnabledValue = nullptr;
    float displayedPeak = 0.0f;
    float displayedGr = 0.0f;
};

// Overlay panel for the master FX chain (IR, compressor, tape). Mirrors the
// look of GuiSettingsOverlay: dimmed backdrop, framed panel, captioned rows.
// The knobs bind themselves to the APVTS; a parameter that is not registered
// yet is skipped instead of failing.
//
// The whole panel is laid out in virtual 920 x 590 coordinates and scaled
// uniformly with the editor, exactly like the main page (1220 x 696).
class MasterFxOverlay : public juce::Component, private juce::Timer
{
public:
    MasterFxOverlay(juce::AudioProcessorValueTreeState& state,
                    std::function<float()> peakSource,
                    std::function<int()> compAutoGainSource = {},
                    std::function<void(int)> compAutoGainSink = {},
                    std::function<int()> tapeAutoGainSource = {},
                    std::function<void(int)> tapeAutoGainSink = {},
                    std::function<float()> sumPeakSource = {},
                    std::function<float()> compInputPeakSource = {},
                    std::function<float()> compGainReductionSource = {})
        : hoverTips(*this),
          meter(std::move(peakSource)),
          sumMeter(std::move(sumPeakSource)),
          compGraph(state, std::move(compInputPeakSource),
                    std::move(compGainReductionSource))
    {
        this->compAutoGainSource = std::move(compAutoGainSource);
        onCompAutoGainChanged = std::move(compAutoGainSink);
        this->tapeAutoGainSource = std::move(tapeAutoGainSource);
        onTapeAutoGainChanged = std::move(tapeAutoGainSink);

        setTitle("MASTER FX CHAIN");
        setDescription("Master FX chain overlay");
        addAndMakeVisible(panel);
        panel.setDarkenedFloor(true);
        panel.addAndMakeVisible(meter);
        panel.addAndMakeVisible(sumMeter);
        panel.addAndMakeVisible(compGraph);

        panel.onPaint = [this](juce::Graphics& g) { paintPanelDecoration(g); };

        title.setText("MASTER FX CHAIN", juce::dontSendNotification);
        title.setFont(juce::Font(klangfont::options(
            designtokens::typography::overlayTitle, juce::Font::bold)));
        title.setColour(juce::Label::textColourId, text);
        title.setJustificationType(juce::Justification::centredLeft);
        title.setInterceptsMouseClicks(false, false);
        panel.addAndMakeVisible(title);

        // Chain on/off switches in row A. They mirror the title-bar buttons and
        // stay in sync through the parameter tree.
        auto setupToggle = [this, &state](juce::Button& button,
                                          const juce::String& paramID,
                                          const juce::String& tip)
        {
            button.setTooltip(tip);
            button.getProperties().set("tooltipKey", paramID);
            button.setClickingTogglesState(true);

            if (state.getParameter(paramID) == nullptr)
            {
                button.setVisible(false);
                return;
            }

            panel.addAndMakeVisible(button);
            toggleAttachments.push_back(std::make_unique<
                juce::AudioProcessorValueTreeState::ButtonAttachment>(
                    state, paramID, button));
        };

        setupToggle(irToggle, "irEnabled", "Enable early reflections");
        setupToggle(compToggle, "compEnabled", "Enable the master compressor");
        setupToggle(tapeToggle, "tapeEnabled", "Enable the tape stage");
        setupToggle(chainMasterSwitch, "masterFxEnabled",
                    "Enable the whole master FX chain");
        chainMasterSwitch.setCompactBar(true);
        setupToggle(wowSyncToggle, "wowSync",
                    "Wow rate follows host tempo as a musical division");
        setupToggle(flutterSyncToggle, "flutterSync",
                    "Flutter rate follows host tempo as a musical division");
        hoverTips.addAnchor(
            &wowSyncToggle,
            "Wow rate follows host tempo as a musical division.");
        hoverTips.addAnchor(
            &flutterSyncToggle,
            "Flutter rate follows host tempo as a musical division.");

        // Chain stages read as calmly as the title bar words: regular weight,
        // the underline alone marks "on" (see MacroSixPushButton::setCalmText).
        // The chain sits in one frame (drawn on the panel); the words inside
        // are boxless exactly like ER / COMP / TAPE in the title bar.
        irToggle.setCalmText(true);
        compToggle.setCalmText(true);
        tapeToggle.setCalmText(true);
        wowSyncToggle.setCalmText(true);
        flutterSyncToggle.setCalmText(true);
        wowSyncToggle.setV05MaxFontHeight(9.0f);
        flutterSyncToggle.setV05MaxFontHeight(9.0f);

        irToggle.setDrawsBox(false);
        compToggle.setDrawsBox(false);
        tapeToggle.setDrawsBox(false);

        // Film: ER / COMP / TAPE use the main title bar's stage look (white
        // 20 % fill / pressed 26 % + SemiBold white text when active, 82 %
        // ink when inactive) instead of the calm text-only branch.
        irToggle.getProperties().set("filmStage", true);
        compToggle.getProperties().set("filmStage", true);
        tapeToggle.getProperties().set("filmStage", true);

        // Section frames in the main page's TOS style. They are plain
        // decoration behind the controls, with no fill of their own.
        // The chain frame has no title: it mirrors the master FX box on the
        // main page, which is only an outline around the bar and stage words.
        setupFrame(chainFrame, "");
        setupFrame(frameEr, "EARLY REFLECTIONS IR");
        setupFrame(frameComp, "COMP");
        setupFrame(frameTape, "TAPE");

        setupCaption(irLabel, "IR");
        irLabel.setFont(juce::Font(klangfont::options(
            designtokens::typography::heading, juce::Font::bold)));
        setupCaption(ipsCaption, "IPS SPEED");

        setupCaption(wowCaption, "WOW");
        setupCaption(flutterCaption, "FLUTTER");

        irLabel.setJustificationType(juce::Justification::centredLeft);
        ipsCaption.setJustificationType(juce::Justification::centred);

        // IR selection is the stored host parameter "irModel". The custom
        // browser edits it through selectIrIndex(); ParameterAttachment keeps
        // the combo in sync with preset loads and host automation.
        irBox.setColour(juce::ComboBox::backgroundColourId, control);
        irBox.setColour(juce::ComboBox::textColourId, text);
        irBox.setColour(juce::ComboBox::outlineColourId, outline);
        irBox.setColour(juce::ComboBox::arrowColourId, accent);
        irBox.setTitle("Early reflections IR");
        irBox.setDescription("Impulse response selection");
        irBox.setLookAndFeel(&editorLookAndFeel());
        // Film draws the IR name uppercase (bold, knob-label size); the flag
        // also keeps PresetComboBox's hover-arrow text range in sync.
        irBox.getProperties().set("filmValueUpperCase", true);
        // Room for the left hover arrow between the "IR:" label and the
        // dropdown text (text starts 14 px inside the combo bounds).
        irBox.getProperties().set("filmTextLeftInset", 14);
        // Keyboard focus ring hugs the painted IR name instead of the whole
        // wide dropdown hit field.
        irBox.getProperties().set("filmFocusRingText", true);

        if (auto* param = dynamic_cast<juce::AudioParameterChoice*>(
                state.getParameter("irModel")))
        {
            irChoice = param;
            const auto names = param->getAllValueStrings();

            for (int i = 0; i < names.size(); ++i)
                irBox.addItem(names[i], i + 1);

            irBox.setSelectedId(param->getIndex() + 1,
                                juce::dontSendNotification);
            irAttachment = std::make_unique<juce::ParameterAttachment>(
                *param,
                [this](float newValue)
                {
                    const int index = juce::jlimit(
                        0, juce::jmax(0, irBox.getNumItems() - 1),
                        juce::roundToInt(newValue));
                    irBox.setSelectedId(index + 1, juce::dontSendNotification);
                },
                nullptr);
            irAttachment->sendInitialUpdate();
        }

        setComboTextFont(irBox, 13.0f);
        irBox.onChange = [this]
        {
            const int index = irBox.getSelectedId() - 1;

            if (index >= 0)
                selectIrIndex(index);
        };
        irBox.onShowPopup = [this]
        {
            if (onShowIrMenu != nullptr)
                onShowIrMenu();
        };
        panel.addAndMakeVisible(irBox);

        // Quick previous/next IR stepping, matching the model/choice buttons
        // on the main page.
        for (auto* button : { &irPrevButton, &irNextButton })
        {
            button->setColour(juce::TextButton::buttonColourId, control);
            button->setColour(juce::TextButton::buttonOnColourId, accent);
            button->setColour(juce::TextButton::textColourOffId, text);
            button->setColour(juce::TextButton::textColourOnId, background);
            button->setLookAndFeel(&editorLookAndFeel());
            interaction::declare(*button, interaction::Cursor::Hand,
                                 interaction::Hover::None);
            panel.addAndMakeVisible(*button);
        }

        irPrevButton.setTooltip("Previous IR");
        irNextButton.setTooltip("Next IR");
        irPrevButton.onClick = [this] { stepIr(-1); };
        irNextButton.onClick = [this] { stepIr(1); };

        irPreDelay = addKnob(state, "irPreDelay", "Pre Delay");
        irLowCut = addKnob(state, "irLowCut", "Low Cut");
        irMix = addKnob(state, "irMix", "Mix");
        sumVolume = addKnob(state, "sumVolume", "Voice Sum");
        masterVolume = addKnob(state, "gain", "Master Volume");

        // Both header knobs share the same body diameter.
        topKnobDiameter =
            (float) (designtokens::masterFx::cellH
                     - designtokens::knobLabelHeight)
            - 2.0f * (klangtheme::knob::outerRingMax + 1.0f);

        if (sumVolume != nullptr)
            sumVolume->setStandardRotaryDiameter(topKnobDiameter);
        if (masterVolume != nullptr)
            masterVolume->setStandardRotaryDiameter(topKnobDiameter);
        tapeSaturationValue = state.getRawParameterValue("tapeSaturation");

        compThrMid = addKnob(state, "compThrMid", "Thresh");
        compRatioMid = addKnob(state, "compRatioMid", "Ratio");
        compAttackMid = addKnob(state, "compAttackMid", "Attack");
        compReleaseMid = addKnob(state, "compReleaseMid", "Release");
        compMakeupMid = addKnob(state, "compMakeupMid", "Makeup");

        // Auto Gain: runtime-only one-shot assistant. While active, a change of
        // the compressor controls measures the required Makeup value once and
        // writes it into the Makeup parameter (the knob is greyed meanwhile).
        compAutoGainButton.setTooltip(
            "Sets Makeup automatically once for the current compressor settings");
        panel.addAndMakeVisible(compAutoGainButton);
        compAutoGainButton.onClick = [this] { toggleCompAutoGain(); };
        compAutoGainButton.getProperties().set("tooltipKey", "autoGainComp");

        hoverTips.addAnchor(
            &compAutoGainButton,
            "Sets Makeup automatically once for the current compressor settings.");

        tapeDrive = addKnob(state, "tapeDrive", "Drive");
        tapeSaturation = addKnob(state, "tapeSaturation", "Saturation");
        tapeBias = addKnob(state, "tapeBias", "Bias");
        tapeInGain = addKnob(state, "tapeInGain", "Input");
        tapeOutGain = addKnob(state, "tapeOutGain", "Output");

        // Tape Auto Gain under Saturation: runtime-only one-shot assistant.
        // Changing Drive/Saturation/Bias/Input measures the required Output
        // value once and writes it into the Output parameter.
        tapeAutoGainButton.setTooltip(
            "Sets Output automatically once for the current tape settings");
        panel.addAndMakeVisible(tapeAutoGainButton);
        tapeAutoGainButton.onClick = [this] { toggleTapeAutoGain(); };
        tapeAutoGainButton.getProperties().set("tooltipKey", "autoGainTape");

        hoverTips.addAnchor(
            &tapeAutoGainButton,
            "Sets Output automatically once for the current tape settings.");

        wowDepth = addKnob(state, "wowDepth", "Wow Depth");
        wowRate = addKnob(state, "wowRate", "Wow Rate");
        wowDivision = addKnob(state, "wowDivision", "Wow Rate");
        wowVariance = addKnob(state, "wowVariance", "Variance");
        wowDrift = addKnob(state, "wowDrift", "Drift");
        flutterDepth = addKnob(state, "flutterDepth", "Flutter Depth");
        flutterRate = addKnob(state, "flutterRate", "Flutter Rate");
        flutterDivision = addKnob(state, "flutterDivision", "Flutter Rate");

        const juce::StringArray divisionLabels{
            "128/1", "64/1", "32/1", "16/1", "8/1", "4/1", "2/1", "1/1",
            "1/2", "1/4", "1/8", "1/16", "1/32", "1/64", "1/128"};

        if (wowDivision != nullptr)
            wowDivision->setValueLabels(divisionLabels);

        if (flutterDivision != nullptr)
            flutterDivision->setValueLabels(divisionLabels);

        // Subtle grey-body highlights (see SquareLookAndFeel::drawRotarySlider).
        for (auto* knob : { sumVolume, masterVolume, irMix, compMakeupMid,
                            tapeInGain, tapeOutGain, wowDepth,
                            flutterDepth })
            if (knob != nullptr)
                knob->setHighlighted(true);

        setupIpsSpeed(state);

        // Undo/Redo at the far left of the top row, mirroring the title bar's
        // chevron buttons with UNDO/REDO micro captions.
        auto setupHistoryButton = [this](FlashTextButton& button,
                                         const juce::String& tip)
        {
            button.setTooltip(tip);
            button.setColour(juce::TextButton::buttonColourId, control);
            button.setColour(juce::TextButton::buttonOnColourId, accent);
            button.setColour(juce::TextButton::textColourOffId, accent);
            button.setColour(juce::TextButton::textColourOnId, background);
            button.setLookAndFeel(&editorLookAndFeel());
            panel.addAndMakeVisible(button);
        };
        setupHistoryButton(undoButton, "Undo");
        setupHistoryButton(redoButton, "Redo");
        undoButton.getProperties().set("filmHeaderButton", true);
        undoButton.getProperties().set("filmArrow", -1);
        redoButton.getProperties().set("filmHeaderButton", true);
        redoButton.getProperties().set("filmArrow", 1);
        // Film: UNDO/REDO captions appear only while hovering (title-bar rule).
        undoButton.addMouseListener(this, false);
        redoButton.addMouseListener(this, false);
        undoButton.onClick = [this]
        {
            if (onHistoryStep != nullptr)
                onHistoryStep(false);
        };
        redoButton.onClick = [this]
        {
            if (onHistoryStep != nullptr)
                onHistoryStep(true);
        };

        auto setupHistoryCaption = [this](juce::Label& label,
                                          const juce::String& caption)
        {
            label.setText(caption, juce::dontSendNotification);
            label.setFont(juce::Font(
                klangfont::options(designtokens::typography::micro)));
            label.setColour(juce::Label::textColourId, roles::accentStrong());
            label.setJustificationType(juce::Justification::centred);
            label.setInterceptsMouseClicks(false, false);
            panel.addAndMakeVisible(label);
        };
        setupHistoryCaption(undoCaption, "UNDO");
        setupHistoryCaption(redoCaption, "REDO");

        closeButton.setButtonText("Close");
        closeButton.setClickingTogglesState(false);
        closeButton.setTooltip("Close the master FX panel");
        closeButton.setColour(juce::TextButton::buttonColourId, control);
        closeButton.setColour(juce::TextButton::buttonOnColourId, accent);
        closeButton.setColour(juce::TextButton::textColourOffId, text);
        closeButton.setColour(juce::TextButton::textColourOnId, background);
        closeButton.setLookAndFeel(&editorLookAndFeel());
        panel.addAndMakeVisible(closeButton);
        closeButton.onClick = [this]
        {
            if (onClose != nullptr)
                onClose();
        };

        // Grey the chain box out while master FX is bypassed, like the wash on
        // the main page. Seeded from the current toggle state so a preset that
        // loads with the chain off starts washed.
        panel.addAndMakeVisible(chainDim);
        lastMasterFxOn = chainMasterSwitch.getToggleState();
        chainDim.setVisible(!lastMasterFxOn);

        panel.addAndMakeVisible(erCompChevron);
        panel.addAndMakeVisible(compTapeChevron);

        // Keep the rate/division knob swap in sync with the sync toggles
        // (also covers automation/preset loads via the button state).
        // Seed the cached state from the actual toggle state so the initial
        // visibility is correct even when a preset loads with sync already on.
        lastWowSync = wowSyncToggle.getToggleState();
        lastFlutterSync = flutterSyncToggle.getToggleState();
        lastCompAutoGain = compAutoGainSource ? compAutoGainSource() != 0 : false;
        updateCompAutoGainButton();
        updateCompAutoGainUi();
        lastTapeAutoGain = tapeAutoGainSource ? tapeAutoGainSource() != 0 : false;
        updateTapeAutoGainButton();
        updateTapeAutoGainUi();
        lastTapeHysteresisEnabled = tapeSaturationValue == nullptr
                                    || tapeSaturationValue->load() > 1.0e-6f;
        setCompKnobEnabled(tapeInGain, lastTapeHysteresisEnabled);
        setCompKnobEnabled(tapeDrive, lastTapeHysteresisEnabled);
        setCompKnobEnabled(tapeBias, lastTapeHysteresisEnabled);
        startTimerHz(30);
        updateSyncVisibility();
        refreshHistoryButtons(true);
    }

    std::function<void()> onClose;
    std::function<void()> onShowIrMenu;
    // Undo/Redo go through the editor's history step so preset switches keep
    // the same fade/sync path as the title-bar buttons.
    std::function<void(bool)> onHistoryStep;
    std::function<bool(bool)> canHistoryStep;

    void refreshHistoryButtons(bool force = false)
    {
        // Title-bar caption font (14 px Medium, 0.03 tracking). Kept in
        // sync here because the shared film font pass treats the captions
        // as regular labels and would otherwise reset the weight.
        const auto captionFont = klangfont::filmLabelMediumFont(
            klangtheme::film::typography::headerControlScale, 0.03f);

        if (undoCaption.getFont() != captionFont)
            undoCaption.setFont(captionFont);
        if (redoCaption.getFont() != captionFont)
            redoCaption.setFont(captionFont);

        const bool canUndo =
            canHistoryStep != nullptr && canHistoryStep(false);
        const bool canRedo =
            canHistoryStep != nullptr && canHistoryStep(true);

        if (! force && canUndo == lastCanUndo && canRedo == lastCanRedo)
            return;

        lastCanUndo = canUndo;
        lastCanRedo = canRedo;

        undoButton.setEnabled(canUndo);
        redoButton.setEnabled(canRedo);
        undoButton.setColour(juce::TextButton::textColourOffId,
                             canUndo ? accent : dimText);
        redoButton.setColour(juce::TextButton::textColourOffId,
                             canRedo ? accent : dimText);
        undoCaption.setColour(juce::Label::textColourId,
                              roles::accentStrong());
        redoCaption.setColour(juce::Label::textColourId,
                              roles::accentStrong());
    }

    juce::Rectangle<int> irComboAreaIn(const juce::Component& owner) const
    {
        return owner.getLocalArea(&irBox, irBox.getLocalBounds());
    }

    int selectedIrIndex() const
    {
        if (irChoice != nullptr)
            return irChoice->getIndex();

        return juce::jmax(0, irBox.getSelectedId() - 1);
    }
    void selectIrIndex(int index)
    {
        if (irChoice != nullptr)
        {
            const int count = irChoice->choices.size();
            index = juce::jlimit(0, juce::jmax(0, count - 1), index);

            if (irChoice->getIndex() != index)
                irChoice->setValueNotifyingHost(
                    irChoice->convertTo0to1((float) index));
        }

        irBox.setSelectedId(index + 1, juce::dontSendNotification);
    }
    void stepIr(int delta)
    {
        if (irChoice == nullptr || irChoice->choices.isEmpty())
            return;

        const int count = irChoice->choices.size();
        const int current = juce::jlimit(0, count - 1, irChoice->getIndex());
        selectIrIndex((current + delta % count + count) % count);
    }
    int irItemCount() const { return irBox.getNumItems(); }
    juce::String irItemText(int index) const
    {
        if (! juce::isPositiveAndBelow(index, irBox.getNumItems()))
            return {};

        return irBox.getItemText(index).toUpperCase();
    }

    void setValuesEnabled(bool shouldShow)
    {
        for (auto& knob : knobs)
            if (knob != nullptr)
                knob->setValuesEnabled(shouldShow);
    }

    void setExplanationTipsEnabled(bool enabled)
    {
        hoverTips.setEnabled(enabled);
    }

    void setTooltipTextProvider(
        std::function<juce::String(const juce::String&)> provider)
    {
        tooltipTextProvider = std::move(provider);
    }

    void paint(juce::Graphics& g) override
    {
        g.fillAll(polytheme::roles::scrim());
    }

    // Film layout follows the Feel prototype overlay: 920 x 682 sheet (the
    // 864-wide content plus uniform 28 px side margins, title left-aligned
    // and Close right-aligned with the cards), crimson hero top row, flat
    // grey section cards, prototype control positions.
    void resizedFilm()
    {
        constexpr int panelW = 920;
        constexpr int panelH = 682;
        const float scale = juce::jmin((float) getWidth() / 1388.0f,
                                       (float) getHeight() / 748.0f);
        const int ox = juce::roundToInt(((float) getWidth()
                                         - (float) panelW * scale) * 0.5f);
        const int oy = juce::roundToInt(((float) getHeight()
                                         - (float) panelH * scale) * 0.5f);

        panel.setBounds(ox, oy, panelW, panelH);
        panel.setTransform(juce::AffineTransform::scale(scale));
        visiblePanelBounds = { ox, oy, juce::roundToInt((float) panelW * scale),
                               juce::roundToInt((float) panelH * scale) };

        title.setFont(klangfont::filmLabelFont(
            klangtheme::film::typography::panelTitleScale, true,
            klangtheme::film::typography::trackingTitle));
        title.setBounds(klangtheme::film::layout::overlayContentInset,
                        klangtheme::film::layout::overlayPadding, 420, 22);

        // Film: Undo/Redo are keyboard-only (Ctrl+Z / Ctrl+Shift+Z); the
        // overlay header shows no history buttons or captions.
        undoButton.setVisible(false);
        redoButton.setVisible(false);
        undoCaption.setVisible(false);
        redoCaption.setVisible(false);

        const int chipH = klangtheme::film::layout::buttonHeight;

        // Undo/Redo stay 26 x 26 in the overlay (film::layout::buttonHeight,
        // §12) and use the title-bar look via the LookAndFeel (filmHeaderButton
        // + filmArrow: hover wash box + filled triangle).
        undoButton.setBounds(143, 71, chipH, chipH);
        redoButton.setBounds(177, 71, chipH, chipH);

        // Captions mirror the title bar: 14 px Medium, width measured from
        // the text (+10 px reserve, at least the button width), centred under
        // the button and visible only while the matching button is hovered.
        const auto historyCaptionFont = klangfont::filmLabelMediumFont(
            klangtheme::film::typography::headerControlScale, 0.03f);
        const auto placeHistoryCaption =
            [&](juce::Label& label, const juce::Button& button,
                const juce::String& text)
        {
            const int textW = juce::roundToInt(
                juce::GlyphArrangement::getStringWidth(historyCaptionFont, text));
            const int captionW = juce::jmax(button.getWidth(), textW + 10);
            label.setFont(historyCaptionFont);
            label.setBorderSize(juce::BorderSize<int>(0));
            label.setBounds(button.getX()
                                + (button.getWidth() - captionW) / 2,
                            button.getBottom() + 1, captionW, 16);
            label.setVisible(button.isMouseOver());
        };
        placeHistoryCaption(undoCaption, undoButton, "UNDO");
        placeHistoryCaption(redoCaption, redoButton, "REDO");

        if (sumVolume != nullptr)
            sumVolume->setBounds(170, 59, 104, 68);
        sumMeter.setBounds(257, 70, 14, 28);

        chainMasterSwitch.setTitle("Master FX chain");
        chainMasterSwitch.setDescription("Enable or bypass the whole master FX chain");
        irToggle.setTitle("ER");
        irToggle.setDescription("Toggle early reflections");
        compToggle.setTitle("COMP");
        compToggle.setDescription("Toggle the compressor");
        tapeToggle.setTitle("TAPE");
        tapeToggle.setDescription("Toggle the tape stage");

        chainMasterSwitch.setBounds(318, 70, 12, 28);
        irToggle.setBounds(336, 70, 56, 28);
        compToggle.setBounds(420, 70, 92, 28);
        tapeToggle.setBounds(538, 70, 80, 28);
        chainFrame.setVisible(false);
        chainDim.setBounds(336, 70, 282, 28);
        erCompChevron.setVisible(false);
        compTapeChevron.setVisible(false);

        if (masterVolume != nullptr)
            masterVolume->setBounds(662, 59, 120, 68);
        meter.setBounds(765, 70, 14, 28);

        frameEr.setVisible(false);
        frameComp.setVisible(false);
        frameTape.setVisible(false);

        // Prototype dropdown: "IR:" prefix inside the dropdown's left edge.
        // Both use the knob-label size (14 px) but SemiBold and uppercase,
        // centred vertically on the PRE DELAY / LOW CUT / MIX knob row.
        // Card gaps stay uniform at 12 px: header → row B, ER ↔ COMP and
        // row B → TAPE all share the same gutter.
        // Two-line Early Reflections card (IR + Mix, then Pre Delay under the
        // IR dropdown and Low Cut under Mix). The smaller ER card leaves more
        // width for the compressor graph, which now comes first in its card.
        constexpr int irCardLeft = klangtheme::film::layout::overlayContentInset;
        constexpr int irCardWidth = 300;
        constexpr int compCardLeft = irCardLeft + irCardWidth + 12;
        constexpr int compCardWidth = 864 - irCardWidth - 12;
        // The "IR:" label and IR dropdown share the vertical centre of the
        // MIX rotary circle to their right (MASTER FX overlay).
        constexpr int irTopRowY = 201;
        constexpr int irControlH = 36;
        const int irRowX = irCardLeft + klangtheme::film::layout::panelPadding;
        constexpr int irRowWidth = 160;
        constexpr int knobW = 100;
        constexpr int knobH = 72;

        irLabel.setVisible(true);
        irLabel.setText("IR:", juce::dontSendNotification);
        irLabel.setFont(klangfont::filmLabelFont(
            klangtheme::film::typography::labelScale, true,
            klangtheme::film::typography::trackingValue));
        irLabel.setJustificationType(juce::Justification::centredLeft);
        filmPlaceLabelValueRow(
            { irRowX, irTopRowY, irRowWidth, irControlH },
            irLabel, irBox, 36, 0);
        irPrevButton.setVisible(false);
        irNextButton.setVisible(false);

        float irTextX = 0.0f;
        float irTextEnd = 0.0f;
        irBox.filmValueTextRange(irTextX, irTextEnd);
        const int irDropdownCentreX =
            irBox.getX()
            + juce::roundToInt((irTextX + irTextEnd) * 0.5f);
        const int mixX = compCardLeft - 12 - klangtheme::film::layout::panelPadding
                         - knobW;

        if (irMix != nullptr)
            irMix->setBounds(mixX, 190, knobW, knobH);
        if (irPreDelay != nullptr)
            irPreDelay->setBounds(irDropdownCentreX - knobW / 2, 268,
                                  knobW, knobH);
        if (irLowCut != nullptr)
            irLowCut->setBounds(mixX, 268, knobW, knobH);

        // COMP: graph on the left, controls on the right.
        const int compKnobStart = compCardLeft + 240;
        if (compThrMid != nullptr)
            compThrMid->setBounds(compKnobStart, 186, 92, 72);
        if (compRatioMid != nullptr)
            compRatioMid->setBounds(compKnobStart + 92, 186, 92, 72);
        if (compMakeupMid != nullptr)
            compMakeupMid->setBounds(compKnobStart + 184, 186, 92, 72);
        if (compAttackMid != nullptr)
            compAttackMid->setBounds(compKnobStart, 264, 92, 72);
        if (compReleaseMid != nullptr)
            compReleaseMid->setBounds(compKnobStart + 92, 264, 92, 72);
        compAutoGainButton.setBounds(compKnobStart + 182, 269, 96, chipH);
        compGraph.setBounds(compCardLeft + klangtheme::film::layout::panelPadding,
                            186, 208, 150);

        // Tape card is back at the normal section width (110..974). Input and
        // Output are integrated inside it; Flutter stacks Rate+Sync under
        // Depth and places Output to the right of Depth.
        if (tapeInGain != nullptr)
            tapeInGain->setBounds(44, 408, 88, 72);
        if (tapeSaturation != nullptr)
            tapeSaturation->setBounds(132, 408, 88, 72);
        if (tapeDrive != nullptr)
            tapeDrive->setBounds(220, 408, 88, 72);
        if (tapeBias != nullptr)
            tapeBias->setBounds(308, 408, 88, 72);
        if (tapeOutGain != nullptr)
            tapeOutGain->setBounds(772, 408, 104, 72);
        tapeAutoGainButton.setBounds(216, 484, 96, chipH);

        ipsOffButton.setBounds(189, 547, 50, chipH);
        ipsThirtyButton.setBounds(239, 547, 50, chipH);
        ipsFifteenButton.setBounds(289, 547, 50, chipH);
        ipsCaption.setBounds(189, 580, 150, 18);

        wowCaption.setVisible(false);
        flutterCaption.setVisible(false);

        if (wowDepth != nullptr)
            wowDepth->setBounds(428, 408, 96, 72);
        if (wowRate != nullptr)
            wowRate->setBounds(524, 408, 96, 72);
        if (wowDivision != nullptr)
            wowDivision->setBounds(524, 408, 96, 72);
        wowSyncToggle.setBounds(524, 484, 60, chipH);
        wowSyncToggle.toFront(false);

        if (wowVariance != nullptr)
            wowVariance->setBounds(428, 536, 96, 72);
        if (wowDrift != nullptr)
            wowDrift->setBounds(524, 536, 96, 72);

        // Flutter: Depth top-left, Output to its right; Flutter Rate with the
        // Sync button beneath the Depth.
        if (flutterDepth != nullptr)
            flutterDepth->setBounds(660, 408, 104, 72);
        if (flutterRate != nullptr)
            flutterRate->setBounds(660, 484, 104, 72);
        if (flutterDivision != nullptr)
            flutterDivision->setBounds(660, 484, 104, 72);
        flutterSyncToggle.setBounds(664, 560, 60, chipH);
        flutterSyncToggle.toFront(false);

        closeButton.setBounds(782, 638, 110, chipH);

        // Explicit Tab order: top row left-to-right, then the section cards
        // in their visual order (ER -> COMP -> TAPE), each row left-to-right.
        int order = 0;
        const auto markOrder = [&order](juce::Component* component)
        {
            if (component != nullptr)
                component->getProperties().set("tabOrder", order++);
        };
        markOrder(sumVolume);
        markOrder(&chainMasterSwitch);
        markOrder(&irToggle);
        markOrder(&compToggle);
        markOrder(&tapeToggle);
        markOrder(masterVolume);
        markOrder(&irBox);
        markOrder(irPreDelay);
        markOrder(irLowCut);
        markOrder(irMix);
        markOrder(compThrMid);
        markOrder(compRatioMid);
        markOrder(compMakeupMid);
        markOrder(compAttackMid);
        markOrder(compReleaseMid);
        markOrder(&compAutoGainButton);
        markOrder(tapeInGain);
        markOrder(tapeSaturation);
        markOrder(tapeDrive);
        markOrder(tapeBias);
        markOrder(wowDepth);
        markOrder(wowRate);
        markOrder(wowDivision);
        markOrder(flutterDepth);
        markOrder(flutterRate);
        markOrder(flutterDivision);
        markOrder(tapeOutGain);
        markOrder(&tapeAutoGainButton);
        markOrder(&wowSyncToggle);
        markOrder(wowVariance);
        markOrder(wowDrift);
        markOrder(&ipsOffButton);
        markOrder(&ipsThirtyButton);
        markOrder(&ipsFifteenButton);
        markOrder(&flutterSyncToggle);
        markOrder(&closeButton);
    }

    void resized() override
    {
        resizedFilm();
    }

    void visibilityChanged() override
    {
        // Never restore a stale hover explanation when the overlay reopens.
        if (! isVisible())
        {
            hoverTips.hideTip();
            undoCaption.setVisible(false);
            redoCaption.setVisible(false);
        }
    }

    void mouseDown(const juce::MouseEvent& e) override
    {
        if (!visiblePanelBounds.contains(e.getPosition()) && onClose != nullptr)
            onClose();
    }

    // Film: UNDO/REDO captions follow the title-bar hover rule.
    void mouseEnter(const juce::MouseEvent& e) override
    {
        if (e.eventComponent == static_cast<juce::Component*>(&undoButton))
        {
            undoButton.getProperties().set("filmHovered", true);
            undoCaption.setVisible(true);
            undoButton.repaint();
        }
        else if (e.eventComponent == static_cast<juce::Component*>(&redoButton))
        {
            redoButton.getProperties().set("filmHovered", true);
            redoCaption.setVisible(true);
            redoButton.repaint();
        }
    }

    void mouseExit(const juce::MouseEvent& e) override
    {
        if (e.eventComponent == static_cast<juce::Component*>(&undoButton))
        {
            undoButton.getProperties().set("filmHovered", false);
            undoCaption.setVisible(false);
            undoButton.repaint();
        }
        else if (e.eventComponent == static_cast<juce::Component*>(&redoButton))
        {
            redoButton.getProperties().set("filmHovered", false);
            redoCaption.setVisible(false);
            redoButton.repaint();
        }
    }

private:
    // Painted on the panel layer: the small chain chevrons and the single IPS
    // speed box with its two separators.
    void paintPanelDecoration(juce::Graphics& g)
    {
        // Prototype geometry: crimson hero top row, flat grey section
        // cards, tape separators, chain triangles.
        const auto ink = klangtheme::film::whitePrimary();

        const int side = klangtheme::film::layout::overlayContentInset;
        g.setColour(klangtheme::film::colour::heroPanel);
        g.fillRect(side, 48, 864, 88);

        constexpr int irCardWidth = 300;
        constexpr int compCardLeft =
            klangtheme::film::layout::overlayContentInset + irCardWidth + 12;
        const int compCardWidth = 864 - irCardWidth - 12;

        g.setColour(klangtheme::film::colour::sidePanel);
        g.fillRect(side, 148, irCardWidth, 210);   // EARLY REFLECTIONS IR
        g.fillRect(compCardLeft, 148, compCardWidth, 210);   // COMP
        // TAPE is back at the normal section width (aligned with the
        // upper cards); Input and Output are integrated inside.
        g.fillRect(side, 370, 864, 256);   // TAPE
        g.setColour(ink.withAlpha(klangtheme::film::alpha::displayBorder));
        g.fillRect(412.0f, 384.0f, 1.0f, 228.0f);
        g.fillRect(644.0f, 384.0f, 1.0f, 228.0f);

        g.setFont(klangfont::filmLabelFont(
            klangtheme::film::typography::panelTitleScale, true,
            klangtheme::film::typography::trackingTitle));
        g.setColour(ink);
        const auto heading = [&g](const char* text, int x, int y, int w)
        {
            g.drawText(text, x, y, w, 20,
                       juce::Justification::centredLeft, false);
        };
        heading("EARLY REFLECTIONS IR",
                klangtheme::film::layout::overlayContentInset
                    + klangtheme::film::layout::panelPadding,
                160, 268);
        heading("COMP",
                compCardLeft + klangtheme::film::layout::panelPadding,
                160, 480);
        heading("TAPE", 44, 382, 200);
        heading("WOW", 428, 382, 160);
        heading("FLUTTER", 660, 382, 180);

        const auto tri = [&g, ink](float cx, float cy)
        {
            const float halfW = 3.8f;
            const float halfH = 4.8f;
            const float ox = halfW / 3.0f;
            juce::Path p;
            p.startNewSubPath(cx + ox + halfW, cy);
            p.lineTo(cx + ox - halfW, cy - halfH);
            p.lineTo(cx + ox - halfW, cy + halfH);
            p.closeSubPath();
            g.setColour(ink.withAlpha(klangtheme::film::alpha::stageArrow));
            g.fillPath(p);
        };
        tri(406.0f, 84.0f);
        tri(525.0f, 84.0f);

    }

    void timerCallback() override
    {
        refreshHistoryButtons();

        const bool wowSync = wowSyncToggle.getToggleState();
        const bool flutterSync = flutterSyncToggle.getToggleState();

        if (wowSync != lastWowSync || flutterSync != lastFlutterSync)
        {
            lastWowSync = wowSync;
            lastFlutterSync = flutterSync;
            updateSyncVisibility();
        }

        // Covers clicks, automation and preset loads alike.
        const bool masterFxOn = chainMasterSwitch.getToggleState();

        if (masterFxOn != lastMasterFxOn)
        {
            lastMasterFxOn = masterFxOn;
            chainDim.setVisible(!masterFxOn);
        }

        const bool autoGainOn = compAutoGainSource
            ? compAutoGainSource() != 0
            : lastCompAutoGain;

        if (autoGainOn != lastCompAutoGain)
        {
            lastCompAutoGain = autoGainOn;
            updateCompAutoGainButton();
            updateCompAutoGainUi();
        }

        const bool tapeAutoGainOn = tapeAutoGainSource
            ? tapeAutoGainSource() != 0
            : lastTapeAutoGain;

        if (tapeAutoGainOn != lastTapeAutoGain)
        {
            lastTapeAutoGain = tapeAutoGainOn;
            updateTapeAutoGainButton();
            updateTapeAutoGainUi();
        }

        const bool tapeHysteresisEnabled = tapeSaturationValue == nullptr
                                           || tapeSaturationValue->load() > 1.0e-6f;

        if (tapeHysteresisEnabled != lastTapeHysteresisEnabled)
        {
            lastTapeHysteresisEnabled = tapeHysteresisEnabled;
            setCompKnobEnabled(tapeInGain, tapeHysteresisEnabled);
            setCompKnobEnabled(tapeDrive, tapeHysteresisEnabled);
            setCompKnobEnabled(tapeBias, tapeHysteresisEnabled);
        }
    }

    void toggleCompAutoGain()
    {
        const int current = compAutoGainSource
            ? compAutoGainSource()
            : (lastCompAutoGain ? 1 : 0);
        const int next = current == 0 ? 1 : 0;
        lastCompAutoGain = next != 0;

        if (onCompAutoGainChanged != nullptr)
            onCompAutoGainChanged(next);

        updateCompAutoGainButton();
        updateCompAutoGainUi();
    }

    void toggleTapeAutoGain()
    {
        const int current = tapeAutoGainSource
            ? tapeAutoGainSource()
            : (lastTapeAutoGain ? 1 : 0);
        const int next = current == 0 ? 1 : 0;
        lastTapeAutoGain = next != 0;

        if (onTapeAutoGainChanged != nullptr)
            onTapeAutoGainChanged(next);

        updateTapeAutoGainButton();
        updateTapeAutoGainUi();
    }

    void updateCompAutoGainButton()
    {
        compAutoGainButton.setToggleState(lastCompAutoGain,
                                          juce::dontSendNotification);
    }

    void updateTapeAutoGainButton()
    {
        tapeAutoGainButton.setToggleState(lastTapeAutoGain,
                                          juce::dontSendNotification);
    }

    void updateCompAutoGainUi()
    {
        // While the assistant is active it writes Makeup; grey the knob out.
        setCompKnobEnabled(compMakeupMid, ! lastCompAutoGain);
    }

    void updateTapeAutoGainUi()
    {
        // While the assistant is active it writes Output; grey the knob out.
        setCompKnobEnabled(tapeOutGain, ! lastTapeAutoGain);
    }

    static void setCompKnobEnabled(MacroSixKnob* knob, bool shouldEnable)
    {
        if (knob != nullptr)
            knob->setControlEnabled(shouldEnable);
    }

    void updateSyncVisibility()
    {
        if (wowRate != nullptr) wowRate->setVisible(!lastWowSync);
        if (wowDivision != nullptr) wowDivision->setVisible(lastWowSync);
        if (flutterRate != nullptr) flutterRate->setVisible(!lastFlutterSync);
        if (flutterDivision != nullptr) flutterDivision->setVisible(lastFlutterSync);
    }

    // IPS speed as a three-segment radio group bound to tapeSpeed. Parameter
    // and display order both follow degradation strength: 0 = Off, 1 = 30 IPS,
    // 2 = 15 IPS (darkest).
    void setupIpsSpeed(juce::AudioProcessorValueTreeState& state)
    {
        auto* ranged = dynamic_cast<juce::RangedAudioParameter*>(
            state.getParameter("tapeSpeed"));

        if (ranged == nullptr)
        {
            ipsAvailable = false;
            ipsOffButton.setVisible(false);
            ipsFifteenButton.setVisible(false);
            ipsThirtyButton.setVisible(false);
            return;
        }

        ipsAvailable = true;

        ipsOffButton.setTooltip("Tape-speed colouration is off");
        ipsFifteenButton.setTooltip("Darker, warmer vintage tape colour at 15 IPS");
        ipsThirtyButton.setTooltip("Brighter, more extended tape colour at 30 IPS");
        ipsOffButton.getProperties().set("tooltipKey", "tapeSpeed");
        ipsFifteenButton.getProperties().set("tooltipKey", "tapeSpeed");
        ipsThirtyButton.getProperties().set("tooltipKey", "tapeSpeed");
        hoverTips.addAnchor(
            &ipsOffButton,
            "Tape-speed colouration is off.");
        hoverTips.addAnchor(
            &ipsFifteenButton,
            "Darker, warmer vintage tape colour at 15 IPS.");
        hoverTips.addAnchor(
            &ipsThirtyButton,
            "Brighter, more extended tape colour at 30 IPS.");

        auto setupSegment = [this](MacroSixPushButton& button, int displayIndex)
        {
            // V05: horizontal segmented group (Off / 15 / 30).
            button.setV05SegmentGroup(displayIndex, 3, false);
            // Previous look (used by the Terminal / Inverse / Atari themes).
            button.setDrawsBox(false);
            button.setCalmText(true);
            button.setClickingTogglesState(false);
            panel.addAndMakeVisible(button);

            button.onClick = [this, displayIndex]
            {
                if (tapeSpeedAttachment == nullptr)
                    return;

                tapeSpeedAttachment->setValueAsCompleteGesture(
                    (float) displayIndex);
            };
        };

        setupSegment(ipsOffButton, 0);
        setupSegment(ipsThirtyButton, 1);
        setupSegment(ipsFifteenButton, 2);

        tapeSpeedAttachment = std::make_unique<juce::ParameterAttachment>(
            *ranged,
            [this](float value)
            {
                // ParameterAttachment delivers the denormalised choice index.
                const int paramIndex =
                    juce::jlimit(0, 2, juce::roundToInt(value));

                ipsOffButton.setToggleState(paramIndex == 0,
                                            juce::dontSendNotification);
                ipsThirtyButton.setToggleState(paramIndex == 1,
                                               juce::dontSendNotification);
                ipsFifteenButton.setToggleState(paramIndex == 2,
                                                juce::dontSendNotification);
            },
            state.undoManager);

        tapeSpeedAttachment->sendInitialUpdate();
    }

    MacroSixKnob* addKnob(juce::AudioProcessorValueTreeState& state,
                          const juce::String& paramID,
                          const juce::String& labelText)
    {
        if (state.getParameter(paramID) == nullptr)
            return nullptr;

        auto knob = std::make_unique<MacroSixKnob>(
            state, paramID, labelText, MacroSixKnobStyle::Rotary);
        auto* raw = knob.get();
        panel.addAndMakeVisible(*knob);
        knobs.push_back(std::move(knob));

        hoverTips.addAnchor(
            raw,
            [this, paramID]
            {
                return tooltipTextProvider != nullptr
                           ? tooltipTextProvider(paramID)
                           : juce::String();
            });

        return raw;
    }

    void setupCaption(juce::Label& label, const juce::String& captionText)
    {
        label.setText(captionText, juce::dontSendNotification);
        styleCaptionLabel(label);
        // Captions span the full section width and may sit above a SYNC box;
        // they must never take the click away from the control beneath.
        label.setInterceptsMouseClicks(false, false);
        panel.addAndMakeVisible(label);
    }

    // Section frame in the main page's TOS style (1 px outline, accent title
    // with a hairline). Purely decorative, so it sits behind the controls.
    void setupFrame(MacroSixSectionFrame& frame, const juce::String& frameTitle)
    {
        frame.setTitle(frameTitle);

        // Film keeps the untitled chain strip on the overlay surface instead
        // of filling it like a side-panel card.
        if (frameTitle.isEmpty())
            frame.setFilmTransparent(true);

        panel.addAndMakeVisible(frame);
        frame.toBack();
    }

    HoverExplanationTipController hoverTips;
    std::function<juce::String(const juce::String&)> tooltipTextProvider;
    PolyOverlayPanel panel;
    PolyLevelMeter meter;
    PolyLevelMeter sumMeter;
    CompressorGraph compGraph;

    juce::Label title;
    MacroSixSectionFrame chainFrame;
    ChainDimWash chainDim;
    ChainChevron erCompChevron;
    ChainChevron compTapeChevron;
    MacroSixSectionFrame frameEr;
    MacroSixSectionFrame frameComp;
    MacroSixSectionFrame frameTape;
    juce::Label wowCaption;
    juce::Label flutterCaption;
    juce::Label irLabel;
    juce::Label ipsCaption;
    FilmIrComboBox irBox;
    juce::TextButton irPrevButton{ "<" };
    juce::TextButton irNextButton{ ">" };

    std::vector<std::unique_ptr<MacroSixKnob>> knobs;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>>
        toggleAttachments;

    MacroSixPushButton irToggle{ "ER" };
    MacroSixPushButton compToggle{ "COMP" };
    MacroSixPushButton tapeToggle{ "TAPE" };
    CompSoloButton compAutoGainButton{ "Auto Gain" };
    CompSoloButton tapeAutoGainButton{ "Auto Gain" };
    ModSlotSwitch chainMasterSwitch;
    MacroSixPushButton wowSyncToggle{ "Sync" };
    MacroSixPushButton flutterSyncToggle{ "Sync" };

    MacroSixPushButton ipsOffButton{ "Off" };
    MacroSixPushButton ipsFifteenButton{ "15" };
    MacroSixPushButton ipsThirtyButton{ "30" };
    std::unique_ptr<juce::ParameterAttachment> tapeSpeedAttachment;
    bool ipsAvailable = false;

    juce::AudioParameterChoice* irChoice = nullptr;
    std::unique_ptr<juce::ParameterAttachment> irAttachment;

    MacroSixKnob* irPreDelay = nullptr;
    MacroSixKnob* irLowCut = nullptr;
    MacroSixKnob* irMix = nullptr;
    MacroSixKnob* sumVolume = nullptr;
    float topKnobDiameter = 34.0f;
    MacroSixKnob* masterVolume = nullptr;
    MacroSixKnob* compThrMid = nullptr;
    MacroSixKnob* compRatioMid = nullptr;
    MacroSixKnob* compAttackMid = nullptr;
    MacroSixKnob* compReleaseMid = nullptr;
    MacroSixKnob* compMakeupMid = nullptr;
    MacroSixKnob* tapeDrive = nullptr;
    MacroSixKnob* tapeSaturation = nullptr;
    MacroSixKnob* tapeBias = nullptr;
    MacroSixKnob* tapeInGain = nullptr;
    MacroSixKnob* tapeOutGain = nullptr;
    MacroSixKnob* wowDepth = nullptr;
    MacroSixKnob* wowRate = nullptr;
    MacroSixKnob* wowDivision = nullptr;
    MacroSixKnob* wowVariance = nullptr;
    MacroSixKnob* wowDrift = nullptr;
    MacroSixKnob* flutterDepth = nullptr;
    MacroSixKnob* flutterRate = nullptr;
    MacroSixKnob* flutterDivision = nullptr;

    bool lastWowSync = false;
    bool lastFlutterSync = false;
    bool lastMasterFxOn = true;
    bool lastCompAutoGain = false;
    bool lastTapeAutoGain = false;
    bool lastTapeHysteresisEnabled = true;
    std::atomic<float>* tapeSaturationValue = nullptr;
    std::function<int()> compAutoGainSource;
    std::function<void(int)> onCompAutoGainChanged;
    std::function<int()> tapeAutoGainSource;
    std::function<void(int)> onTapeAutoGainChanged;
    juce::Rectangle<int> visiblePanelBounds;
    int topRowRight = 0;
    bool lastCanUndo = false;
    bool lastCanRedo = false;

    FlashTextButton undoButton{ "<" };
    FlashTextButton redoButton{ ">" };
    juce::Label undoCaption;
    juce::Label redoCaption;
    FlashTextButton closeButton;
};

} // namespace polyui
