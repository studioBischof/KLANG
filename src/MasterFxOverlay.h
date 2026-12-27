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
if (editorUsesNewTheme()) {
        g.fillRoundedRectangle(getLocalBounds().toFloat(),
                               klangtheme::geometry::radiusControl);
} else {
        g.fillRect(getLocalBounds());
}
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

        if (klangtheme::filmBase)
        {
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
            return;
        }

        const auto font = juce::Font(klangfont::options(
            juce::jmin(designtokens::typography::buttonMax,
                       (float)getHeight() * designtokens::typography::heightRatio)));

if (editorUsesNewTheme()) {
        const auto rf = r.toFloat();
        g.setColour(down ? klangtheme::buttonPressedFill()
                         : (on ? klangtheme::buttonActiveFill()
                               : klangtheme::buttonFill()));
        g.fillRoundedRectangle(rf, klangtheme::geometry::radiusControl);
        g.setColour(on ? klangtheme::segmented::activeBorder
                       : klangtheme::segmented::inactiveBorder);
        g.drawRoundedRectangle(rf.reduced(0.5f), klangtheme::geometry::radiusControl,
                               klangtheme::geometry::strokeHairline);

        if (on && !down)
        {
            g.setColour(klangtheme::color::border::bevelTop);
            g.drawHorizontalLine((int) std::round(rf.getY()) + 1,
                                 rf.getX() + 1.0f, rf.getRight() - 1.0f);
        }

        g.setFont(font);
        g.setColour(on ? klangtheme::segmented::activeText
                       : klangtheme::segmented::inactiveText);
        g.drawFittedText(getButtonText(), r.reduced(2, 0),
                         juce::Justification::centred, 1, 0.7f);
} else {
        if (down)
        {
            g.setColour(polytheme::roles::pressedWash());
            g.fillRect(r);
        }

        g.setColour(polytheme::outline);
        g.drawRect(r, 1);

        g.setFont(font);
        g.setColour(on ? polytheme::text : polytheme::dimText);
        g.drawFittedText(getButtonText(), r.reduced(2, 0),
                         juce::Justification::centred, 1, 0.7f);

        if (on)
        {
            const float width =
                juce::GlyphArrangement::getStringWidth(font, getButtonText());
            g.setColour(polytheme::accent);
            g.fillRect(juce::Rectangle<float>(
                (float)r.getCentreX() - width * 0.5f,
                (float)r.getBottom() - 5.0f, width, 2.0f));
        }
}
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
        if (! klangtheme::filmBase)
        {
            PresetComboBox::paint(g);
            return;
        }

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
if (editorUsesNewTheme()) {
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
} else {
        juce::ignoreUnused(g);
}
    }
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
                    std::function<void(int)> tapeAutoGainSink = {})
        : hoverTips(*this), meter(std::move(peakSource))
    {
        this->compAutoGainSource = std::move(compAutoGainSource);
        onCompAutoGainChanged = std::move(compAutoGainSink);
        this->tapeAutoGainSource = std::move(tapeAutoGainSource);
        onTapeAutoGainChanged = std::move(tapeAutoGainSink);

        addAndMakeVisible(panel);
        panel.setDarkenedFloor(true);
        panel.addAndMakeVisible(meter);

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
        setupToggle(wowSyncToggle, "wowSync", "Tempo-sync the wow rate");
        setupToggle(flutterSyncToggle, "flutterSync",
                    "Tempo-sync the flutter rate");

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
        irBox.setLookAndFeel(&editorLookAndFeel());
        // Film draws the IR name uppercase (bold, knob-label size); the flag
        // also keeps PresetComboBox's hover-arrow text range in sync.
        irBox.getProperties().set("filmValueUpperCase", true);
        // Room for the left hover arrow between the "IR:" label and the
        // dropdown text (text starts 14 px inside the combo bounds).
        irBox.getProperties().set("filmTextLeftInset", 14);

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
        ampVolume = addKnob(state, "ampVolume", "Amp Volume");
        masterVolume = addKnob(state, "gain", "Master Volume");

        // Both header knobs share the same body diameter; the top-row cells
        // get extra vertical room (see resized) so Amp Volume's saturation
        // ring fits without shrinking its body.
        constexpr float topKnobDiameter =
            (float) (designtokens::masterFx::cellH
                     - designtokens::knobLabelHeight)
            - 2.0f * (klangtheme::knob::outerRingMax + 1.0f);

        if (ampVolume != nullptr)
            ampVolume->setStandardRotaryDiameter(topKnobDiameter);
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
            "Auto Gain: set Makeup once for the current compressor settings "
            "(one-shot, holds until controls change)");
        panel.addAndMakeVisible(compAutoGainButton);
        compAutoGainButton.onClick = [this] { toggleCompAutoGain(); };

        hoverTips.addAnchor(
            &compAutoGainButton,
            "Auto Gain: while active, changing Threshold, Ratio, Attack or "
            "Release measures the required Makeup once and writes it into "
            "the Makeup knob. The value then stays fixed until the controls "
            "change again; input level changes do not affect it.");

        tapeDrive = addKnob(state, "tapeDrive", "Drive");
        tapeSaturation = addKnob(state, "tapeSaturation", "Saturation");
        tapeBias = addKnob(state, "tapeBias", "Bias");
        tapeInGain = addKnob(state, "tapeInGain", "Input");
        tapeOutGain = addKnob(state, "tapeOutGain", "Output");

        // Tape Auto Gain under Saturation: runtime-only one-shot assistant.
        // Changing Drive/Saturation/Bias/Input measures the required Output
        // value once and writes it into the Output parameter.
        tapeAutoGainButton.setTooltip(
            "Auto Gain: set Output once for the current tape settings "
            "(one-shot, holds until controls change)");
        panel.addAndMakeVisible(tapeAutoGainButton);
        tapeAutoGainButton.onClick = [this] { toggleTapeAutoGain(); };

        hoverTips.addAnchor(
            &tapeAutoGainButton,
            "Tape Auto Gain: while active, changing Drive, Saturation, Bias, "
            "Input or Speed measures the required Output gain once and writes "
            "it into the Output knob. The value then stays fixed until the "
            "controls change again; input level changes do not affect it.");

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
        for (auto* knob : { ampVolume, masterVolume, irMix, compMakeupMid,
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
        if (klangtheme::filmBase)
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
        }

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

        const auto text = irBox.getItemText(index);
        return klangtheme::filmBase ? text.toUpperCase() : text;
    }

    // Matches the settings overlay's "show values while dragging" switch.
    void setValuesEnabled(bool shouldShow)
    {
        for (auto& knob : knobs)
            if (knob != nullptr)
                knob->setValuesEnabled(shouldShow);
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
        title.setBounds(28, 24, 420, 22);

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

        if (ampVolume != nullptr)
            ampVolume->setBounds(213, 59, 104, 68);

        chainMasterSwitch.setBounds(312, 70, 12, 28);
        irToggle.setBounds(330, 70, 56, 28);
        compToggle.setBounds(414, 70, 92, 28);
        tapeToggle.setBounds(532, 70, 80, 28);
        chainFrame.setVisible(false);
        chainDim.setBounds(330, 70, 282, 28);
        erCompChevron.setVisible(false);
        compTapeChevron.setVisible(false);

        if (masterVolume != nullptr)
            masterVolume->setBounds(601, 59, 120, 68);
        meter.setBounds(704, 70, 14, 28);

        frameEr.setVisible(false);
        frameComp.setVisible(false);
        frameTape.setVisible(false);

        // Prototype dropdown: "IR:" prefix inside the dropdown's left edge.
        // Both use the knob-label size (14 px) but SemiBold and uppercase,
        // centred vertically on the PRE DELAY / LOW CUT / MIX knob row.
        // Card gaps stay uniform at 12 px: header → row B, ER ↔ COMP and
        // row B → TAPE all share the same gutter.
        constexpr int irKnobRowY = 216;
        constexpr int irKnobRowH = 72;
        const int irRowCentreY = irKnobRowY + irKnobRowH / 2;
        const int irControlH = 36;
        const int irControlY = irRowCentreY - irControlH / 2;

        irLabel.setVisible(true);
        irLabel.setText("IR:", juce::dontSendNotification);
        irLabel.setFont(klangfont::filmLabelFont(
            klangtheme::film::typography::labelScale, true,
            klangtheme::film::typography::trackingValue));
        irLabel.setJustificationType(juce::Justification::centredLeft);
        irLabel.setBounds(44, irControlY, 36, irControlH);
        irBox.setBounds(80, irControlY, 284, irControlH);
        irPrevButton.setVisible(false);
        irNextButton.setVisible(false);

        if (irPreDelay != nullptr)
            irPreDelay->setBounds(180, irKnobRowY, 100, irKnobRowH);
        if (irLowCut != nullptr)
            irLowCut->setBounds(260, irKnobRowY, 100, irKnobRowH);
        if (irMix != nullptr)
            irMix->setBounds(340, irKnobRowY, 100, irKnobRowH);

        if (compThrMid != nullptr)
            compThrMid->setBounds(484, 186, 92, 72);
        if (compRatioMid != nullptr)
            compRatioMid->setBounds(576, 186, 92, 72);
        if (compMakeupMid != nullptr)
            compMakeupMid->setBounds(668, 186, 92, 72);
        if (compAttackMid != nullptr)
            compAttackMid->setBounds(484, 264, 92, 72);
        if (compReleaseMid != nullptr)
            compReleaseMid->setBounds(576, 264, 92, 72);
        compAutoGainButton.setBounds(666, 269, 96, chipH);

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
        ipsFifteenButton.setBounds(239, 547, 50, chipH);
        ipsThirtyButton.setBounds(289, 547, 50, chipH);
        ipsCaption.setBounds(189, 580, 150, 18);

        wowCaption.setVisible(false);
        flutterCaption.setVisible(false);

        if (wowDepth != nullptr)
            wowDepth->setBounds(428, 408, 96, 72);
        if (wowRate != nullptr)
            wowRate->setBounds(524, 408, 96, 72);
        if (wowDivision != nullptr)
            wowDivision->setBounds(524, 408, 96, 72);
        wowSyncToggle.setBounds(524, 484, 96, chipH);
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
        flutterSyncToggle.setBounds(664, 560, 96, chipH);
        flutterSyncToggle.toFront(false);

        closeButton.setBounds(782, 638, 110, chipH);
    }

    void resized() override
    {
        if (klangtheme::filmBase)
        {
            resizedFilm();
            return;
        }

        frameEr.setVisible(true);
        frameComp.setVisible(true);
        frameTape.setVisible(true);
        chainFrame.setVisible(true);
        undoButton.setVisible(true);
        redoButton.setVisible(true);
        undoCaption.setVisible(true);
        redoCaption.setVisible(true);
        wowCaption.setVisible(true);
        flutterCaption.setVisible(true);
        irLabel.setVisible(true);
        irPrevButton.setVisible(true);
        irNextButton.setVisible(true);
        erCompChevron.setVisible(true);
        compTapeChevron.setVisible(true);
        constexpr int virtWidth = designtokens::masterFx::panelW;
        constexpr int virtHeight = designtokens::masterFx::panelH;
        constexpr int pad = designtokens::masterFx::pad;

        // Same scale factor as the main page (1220 x 696), so the overlay
        // grows and shrinks exactly with the editor content.
        const float scale = juce::jmin((float)getWidth() / 1220.0f,
                                       (float)getHeight() / 696.0f);
        const int ox = juce::roundToInt(
            ((float)getWidth() - (float)virtWidth * scale) * 0.5f);
        const int oy = juce::roundToInt(
            ((float)getHeight() - (float)virtHeight * scale) * 0.5f);

        panel.setBounds(ox, oy, virtWidth, virtHeight);
        panel.setTransform(juce::AffineTransform::scale(scale));
        visiblePanelBounds = { ox, oy,
                               juce::roundToInt((float)virtWidth * scale),
                               juce::roundToInt((float)virtHeight * scale) };

        // Body-local column grid: 6 columns in 2 groups (ER and COMP).
        auto colX = [](int index)
        {
            return index * designtokens::masterFx::colW
                   + (index >= 3 ? designtokens::masterFx::groupGap : 0);
        };

        auto cell = [colX, pad](int column, int rowY)
        {
            return juce::Rectangle<int>(pad + colX(column), pad + rowY,
                                        designtokens::masterFx::colW,
                                        designtokens::masterFx::cellH);
        };

        auto placeKnob = [&cell](MacroSixKnob* knob, int column, int rowY)
        {
            if (knob != nullptr)
                knob->setBounds(cell(column, rowY));
        };

        // Title.
        title.setBounds(pad, pad, 420, 24);

        // Row A: Undo/Redo, signal flow, master volume and meter. The row is
        // packed left with visible-edge gaps (R3 start); the remaining panel
        // width stays free instead of spreading the controls over the panel.
        constexpr int historyButtonW = 28;
        constexpr int historyButtonH = 28;
        constexpr int historyButtonGap = 2;
        constexpr int historyCaptionH = 12;
        const int historyBlockW =
            historyButtonW * 2 + historyButtonGap;
        const int topRowY = pad + 36;
        const int topRowControlY = pad + 42; // centred on the knobs

        undoButton.setBounds(pad, topRowControlY, historyButtonW,
                             historyButtonH);
        redoButton.setBounds(pad + historyButtonW + historyButtonGap,
                             topRowControlY, historyButtonW, historyButtonH);
        undoCaption.setBounds(undoButton.getX(),
                              topRowControlY + historyButtonH + 2,
                              historyButtonW, historyCaptionH);
        redoCaption.setBounds(redoButton.getX(),
                              topRowControlY + historyButtonH + 2,
                              historyButtonW, historyCaptionH);

        auto knobVisibleWidth = [](MacroSixKnob* knob, int cellWidth)
        {
            const int captionW =
                knob != nullptr ? knob->getCaptionPreferredWidth() : 0;
            return juce::jmin(cellWidth, juce::jmax(44, captionW));
        };

        constexpr int knobCellW = designtokens::masterFx::colW;
        constexpr int topRowGap = designtokens::masterFx::topRowGap;
        int x = pad + historyBlockW + topRowGap;

        const int ampVisibleW = knobVisibleWidth(ampVolume, knobCellW);
        const int ampX = x - (knobCellW - ampVisibleW) / 2;

        // Both header knobs get 8 px extra height centred on the same row so
        // the Amp Volume saturation ring fits while both bodies stay equal.
        const int topKnobY = topRowY - 4;
        const int topKnobH = designtokens::masterFx::cellH + 8;

        if (ampVolume != nullptr)
            ampVolume->setBounds(ampX, topKnobY, knobCellW, topKnobH);

        const int ampVisibleRight = ampX + (knobCellW + ampVisibleW) / 2;

        constexpr int chainSwitchW = 6;
        constexpr int chainErW = 40;
        constexpr int chainCompW = 70;
        constexpr int chainTapeW = 62;
        constexpr int chainChevronW = 13;
        constexpr int chainGap = designtokens::masterFx::chainGap;
        constexpr int chainPadX = designtokens::masterFx::chainPadX;
        constexpr int chainW = chainPadX + chainSwitchW + chainGap + chainErW
                               + chainGap + chainChevronW + chainGap
                               + chainCompW + chainGap + chainChevronW
                               + chainGap + chainTapeW + chainPadX;
        const int chainX = ampVisibleRight + topRowGap;

        chainFrame.setBounds(chainX, pad + 40, chainW, 32);
        chainDim.setBounds(chainX, pad + 40, chainW, 32);
        chainDim.toFront(false);

        int chainItemX = chainX + chainPadX;
        chainMasterSwitch.setBounds(chainItemX, pad + 44, chainSwitchW, 24);
        chainItemX += chainSwitchW + chainGap;
        irToggle.setBounds(chainItemX, pad + 44, chainErW, 24);
        chainItemX += chainErW + chainGap;
        erCompChevron.setBounds(chainItemX, pad + 40, chainChevronW, 32);
        chainItemX += chainChevronW + chainGap;
        compToggle.setBounds(chainItemX, pad + 44, chainCompW, 24);
        chainItemX += chainCompW + chainGap;
        compTapeChevron.setBounds(chainItemX, pad + 40, chainChevronW, 32);
        chainItemX += chainChevronW + chainGap;
        tapeToggle.setBounds(chainItemX, pad + 44, chainTapeW, 24);

        const int masterVisibleW =
            knobVisibleWidth(masterVolume, knobCellW);
        const int masterX = chainX + chainW + topRowGap
                            - (knobCellW - masterVisibleW) / 2;

        if (masterVolume != nullptr)
            masterVolume->setBounds(masterX, topKnobY, knobCellW, topKnobH);

        const int masterVisibleRight =
            masterX + (knobCellW + masterVisibleW) / 2;
        const int meterX =
            masterVisibleRight + designtokens::masterFx::meterGap;
        constexpr int meterW = 14;
        constexpr int meterH = 28;
        meter.setBounds(meterX, pad + 42, meterW, meterH);
        topRowRight = meterX + meterW;

        // Row B: ER and stereo compressor, inside the two upper frames.
        constexpr int contentW = 572;
        frameEr.setBounds(pad, pad + 114, 276, 174);
        frameComp.setBounds(pad + 296, pad + 114, 276, 174);
        frameTape.setBounds(pad, pad + 312, contentW, 188);

        placeKnob(irPreDelay, 0, 160);
        placeKnob(irLowCut, 1, 160);
        placeKnob(irMix, 2, 160);
        placeKnob(compThrMid, 3, 160);
        placeKnob(compRatioMid, 4, 160);
        placeKnob(compMakeupMid, 5, 160);

        // Row C: IR dropdown with < > step buttons + attack/release. The
        // row starts where the PRE DELAY caption text above begins: the
        // knob caption is centred in its column cell, so its text left
        // edge sits at the cell centre minus half the rendered caption
        // width. Label, dropdown and step buttons follow from there,
        // with a full 28 px for each step button.
        const juce::Font captionFont {
            klangfont::options(designtokens::typography::heading, juce::Font::bold) };
        const float preDelayCaptionW =
            juce::GlyphArrangement::getStringWidth(captionFont, "PRE DELAY");
        const int irRowLeft = pad + juce::roundToInt(
            ((float)designtokens::masterFx::colW - preDelayCaptionW) * 0.5f);
        irLabel.setBounds(irRowLeft, pad + 235, 24, 14);
        irBox.setBounds(irRowLeft + 20, pad + 229, 141, 26);
        irPrevButton.setBounds(irRowLeft + 166, pad + 229, 28, 26);
        irNextButton.setBounds(irRowLeft + 196, pad + 229, 28, 26);
        placeKnob(compAttackMid, 3, 222);
        placeKnob(compReleaseMid, 4, 222);

        // The freed Mid-Solo cell now holds the Auto Gain toggle.
        compAutoGainButton.setBounds(cell(5, 222).reduced(8, 13));

        // Row D: tape. No group separation inside the tape section: Drive sits
        // directly on the 92 px grid after Saturation (276 instead of col3's
        // 296), and the IPS box plus Output follow 20 px to the left.
        // Tape row: Input feeds the model; Saturation is the hysteresis master
        // (0 = bypassed), followed by Drive and Bias, which only matter while
        // Saturation is active.
        placeKnob(tapeInGain, 0, 336);
        placeKnob(tapeSaturation, 1, 336);
        placeKnob(tapeDrive, 2, 336);
        if (tapeBias != nullptr)
            tapeBias->setBounds(pad + 276, pad + 336, 92, 54);
        if (tapeOutGain != nullptr)
            tapeOutGain->setBounds(pad + 460, pad + 336, 92, 54);

        // Tape Auto Gain sits under Saturation, between the two tape rows.
        tapeAutoGainButton.setBounds(pad + 100, pad + 400, 76, 24);

        // IPS speed: one box with three segments, separators drawn by the
        // panel between the segments. The box follows the compact tape row.
        ipsOffButton.setBounds(pad + 364, pad + 344, 33, 24);
        ipsFifteenButton.setBounds(pad + 397, pad + 344, 34, 24);
        ipsThirtyButton.setBounds(pad + 431, pad + 344, 33, 24);
        ipsCaption.setBounds(pad + 368, pad + 376, 92, 14);

        // Row E: wow / flutter. Same rule: Drift directly after Variance, and
        // the whole flutter group follows 20 px to the left.
        wowCaption.setBounds(pad + 10, pad + 406, 170, 20);
        flutterCaption.setBounds(pad + 368, pad + 406, 184, 20);

        placeKnob(wowDepth, 0, 434);
        placeKnob(wowRate, 1, 434);
        placeKnob(wowDivision, 1, 434);       // same cell as wowRate
        placeKnob(wowVariance, 2, 434);
        if (wowDrift != nullptr)
            wowDrift->setBounds(pad + 276, pad + 434, 92, 54);
        if (flutterDepth != nullptr)
            flutterDepth->setBounds(pad + 368, pad + 434, 92, 54);
        if (flutterRate != nullptr)
            flutterRate->setBounds(pad + 460, pad + 434, 92, 54);
        if (flutterDivision != nullptr)
            flutterDivision->setBounds(pad + 460, pad + 434, 92, 54);

        // Small Sync buttons sit right of the knob circle, vertically centred
        // on it, with a 7 px gap to the knob recess (same feel as the IR
        // dropdown's step buttons).
        wowSyncToggle.setBounds(pad + 164, pad + 445, 28, 18);
        flutterSyncToggle.setBounds(pad + 532, pad + 445, 28, 18);
        wowSyncToggle.toFront(false);
        flutterSyncToggle.toFront(false);

        // Close sits in a footer row below the Tape frame, right-aligned with
        // the sections. The panel height includes this footer.
        closeButton.setBounds(pad + contentW - 100,
                              pad + 312 + 188 + 12, 100, 28);
    }

    void visibilityChanged() override
    {
        // Never restore a stale hover explanation when the overlay reopens.
        if (! isVisible())
        {
            hoverTips.hideTip();

            if (klangtheme::filmBase)
            {
                undoCaption.setVisible(false);
                redoCaption.setVisible(false);
            }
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
        if (! klangtheme::filmBase)
            return;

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
        if (! klangtheme::filmBase)
            return;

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
        if (klangtheme::filmBase)
        {
            // Prototype geometry: crimson hero top row, flat grey section
            // cards, tape separators, chain triangles.
            const auto ink = klangtheme::film::whitePrimary();

            g.setColour(klangtheme::film::colour::heroPanel);
            g.fillRect(28, 48, 864, 88);

            g.setColour(klangtheme::film::colour::sidePanel);
            g.fillRect(28, 148, 426, 210);   // EARLY REFLECTIONS IR
            g.fillRect(466, 148, 426, 210);   // COMP
            // TAPE is back at the normal section width (aligned with the
            // upper cards); Input and Output are integrated inside.
            g.fillRect(28, 370, 864, 256);   // TAPE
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
            heading("EARLY REFLECTIONS IR", 44, 160, 390);
            heading("COMP", 482, 160, 390);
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
            tri(399.0f, 84.0f);
            tri(519.0f, 84.0f);

            return;
        }

if (editorUsesNewTheme()) {
        // V05: cards come from the filled MacroSixSectionFrame children, the
        // chevrons are ChainChevron children and the Stereo/M-S / IPS boxes are
        // drawn by the segmented buttons themselves.
        juce::ignoreUnused(g);
        return;
} else {
        constexpr int pad = designtokens::masterFx::pad;

        // The complete signal-flow row sits on its own card, like the three
        // section cards below it. 6 px above the knob circles, 6 px below the
        // caption cells and 10 px right of the meter.
        const int cardWidth =
            (topRowRight > pad ? topRowRight + 10 : pad + 604) - pad;
        g.setColour(background);
        g.fillRect(pad, pad + 30, cardWidth, 66);
        g.setColour(outline);
        g.drawRect(pad, pad + 30, cardWidth, 66, 1);

        // The section cards keep the normal page tone; the panel around them
        // is slightly darker (PolyOverlayPanel::setDarkenedFloor), so the
        // framed sections read as raised panels.
        g.setColour(background);
        g.fillRect(pad, pad + 114, 276, 174);
        g.fillRect(pad + 296, pad + 114, 276, 174);
        g.fillRect(pad, pad + 312, 572, 188);

        // Chain direction chevrons between ER/COMP and COMP/TAPE, centred in
        // the 32 px chain box at y=40. Same proportions as the title bar's
        // painted chevrons (FxChainArrow).
        auto drawChevron = [&g](float bodyX)
        {
            constexpr float halfHeight = 5.0f;
            constexpr float halfWidth = 3.0f;
            const float centreY = (float)(pad + 40 + 16);

            juce::Path chevron;
            chevron.startNewSubPath(bodyX - halfWidth, centreY - halfHeight);
            chevron.lineTo(bodyX + halfWidth, centreY);
            chevron.lineTo(bodyX - halfWidth, centreY + halfHeight);

            g.setColour(text);
            g.strokePath(chevron, juce::PathStrokeType(
                                       1.6f, juce::PathStrokeType::curved,
                                       juce::PathStrokeType::rounded));
        };

        drawChevron((float) erCompChevron.getBounds().getCentreX());
        drawChevron((float) compTapeChevron.getBounds().getCentreX());

        if (ipsAvailable)
        {
            const juce::Rectangle<int> box(pad + 364, pad + 344, 100, 24);
            g.setColour(background);
            g.fillRect(box);
            g.setColour(outline);
            g.drawRect(box, 1);
            g.drawVerticalLine(pad + 397, (float)(pad + 344),
                               (float)(pad + 368));
            g.drawVerticalLine(pad + 431, (float)(pad + 344),
                               (float)(pad + 368));
        }
}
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

    // IPS speed as a three-segment radio group bound to tapeSpeed. The
    // parameter order is 0 = Off, 1 = 30 IPS, 2 = 15 IPS; display order is
    // OFF / 15 / 30, so the display index maps to {0, 2, 1}.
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

        ipsOffButton.setTooltip("Tape speed off");
        ipsFifteenButton.setTooltip("15 IPS tape speed");
        ipsThirtyButton.setTooltip("30 IPS tape speed");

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

                // Display order OFF / 15 / 30 maps to tapeSpeed 0 / 2 / 1.
                const int paramIndex = displayIndex == 1
                                           ? 2
                                           : (displayIndex == 2 ? 1 : 0);
                tapeSpeedAttachment->setValueAsCompleteGesture(
                    (float)paramIndex);
            };
        };

        setupSegment(ipsOffButton, 0);
        setupSegment(ipsFifteenButton, 1);
        setupSegment(ipsThirtyButton, 2);

        tapeSpeedAttachment = std::make_unique<juce::ParameterAttachment>(
            *ranged,
            [this](float value)
            {
                // ParameterAttachment delivers the denormalised choice index.
                const int paramIndex =
                    juce::jlimit(0, 2, juce::roundToInt(value));
                const int displayIndex = paramIndex == 1
                                             ? 2
                                             : (paramIndex == 2 ? 1 : 0);

                ipsOffButton.setToggleState(displayIndex == 0,
                                            juce::dontSendNotification);
                ipsFifteenButton.setToggleState(displayIndex == 1,
                                                juce::dontSendNotification);
                ipsThirtyButton.setToggleState(displayIndex == 2,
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
        panel.addAndMakeVisible(*knob);
        knobs.push_back(std::move(knob));
        return knobs.back().get();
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
    PolyOverlayPanel panel;
    PolyLevelMeter meter;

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
    MacroSixKnob* ampVolume = nullptr;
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
