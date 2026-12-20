#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include <array>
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

// Compact square Solo button used under the compressor makeup knobs.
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
        juce::ignoreUnused(highlighted);

        const auto r = getLocalBounds();
        const bool on = getToggleState();

        const auto font = juce::Font(klangfont::options(
            juce::jmin(designtokens::typography::buttonMax,
                       (float)getHeight() * designtokens::typography::heightRatio)));

if (editorUsesNewTheme()) {
        const auto rf = r.toFloat();
        g.setColour(down ? klangtheme::color::surface::controlWell
                               .withMultipliedBrightness(1.02f)
                         : (on ? klangtheme::segmented::activeFill
                               : klangtheme::segmented::inactiveFill));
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
                    std::function<int()> soloSource = {},
                    std::function<void(int)> soloSink = {},
                    std::function<int()> monoSource = {},
                    std::function<void(int)> monoSink = {})
        : hoverTips(*this), meter(std::move(peakSource))
    {
        compSoloSource = std::move(soloSource);
        onCompSoloChanged = std::move(soloSink);
        compMonoSource = std::move(monoSource);
        onCompMonoChanged = std::move(monoSink);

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

        irToggle.setDrawsBox(false);
        compToggle.setDrawsBox(false);
        tapeToggle.setDrawsBox(false);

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

        // The compressor frame carries its own MID / SIDE sub-captions.
        setupCaption(compMidCaption, "MID");
        setupCaption(compSideCaption, "SIDE");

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

        compThrMid = addKnob(state, "compThrMid", "Mid Thresh");
        compRatioMid = addKnob(state, "compRatioMid", "Mid Ratio");
        compAttackMid = addKnob(state, "compAttackMid", "Mid Attack");
        compReleaseMid = addKnob(state, "compReleaseMid", "Mid Release");

        compThrSide = addKnob(state, "compThrSide", "Side Thresh");
        compRatioSide = addKnob(state, "compRatioSide", "Side Ratio");
        compAttackSide = addKnob(state, "compAttackSide", "Side Attack");
        compReleaseSide = addKnob(state, "compReleaseSide", "Side Release");

        compMakeupMid = addKnob(state, "compMakeupMid", "Mid Makeup");
        compMakeupSide = addKnob(state, "compMakeupSide", "Side Makeup");

        // Solo monitoring under the two makeup knobs: solo Mid or Side for
        // quick level/character checks, then click again to return to full
        // Mid+Side monitoring. Runtime-only (not stored in presets).
        auto setupSoloButton = [this](CompSoloButton& button,
                                      const juce::String& tip)
        {
            button.setTooltip(tip);
            panel.addAndMakeVisible(button);
        };
        setupSoloButton(compSoloMid,
                        "Solo the Mid channel (click again for Mid + Side)");
        setupSoloButton(compSoloSide,
                        "Solo the Side channel (click again for Mid + Side)");
        compSoloMid.onClick = [this] { toggleCompSolo(1); };
        compSoloSide.onClick = [this] { toggleCompSolo(2); };

        // Stereo / M/S mode toggle: two stacked segments in the centre gap
        // between the MID and SIDE columns. Stereo uses one linked detector;
        // M/S enables the independent Mid/Side dynamics.
        auto setupModeButton = [this](MacroSixPushButton& button, int mode)
        {
            // V05: vertical segmented group (Stereo top, M/S bottom).
            button.setV05SegmentGroup(mode, 2, true);
            // Previous look (used by the Terminal / Inverse / Atari themes).
            button.setDrawsBox(false);
            button.setCalmText(true);
            // The active mode is marked by an inverse fill instead of an
            // underline: the Stereo/M/S choice steers the whole compressor
            // routing, so it should stand out at a glance.
            button.setInverseActive(true);
            button.setClickingTogglesState(false);
            panel.addAndMakeVisible(button);
            button.onClick = [this, mode]
            {
                if (compModeAttachment != nullptr)
                    compModeAttachment->setValueAsCompleteGesture((float) mode);
            };
        };
        setupModeButton(compModeStereo, 0);
        setupModeButton(compModeMs, 1);

        // UI-only Link between the Mid and Side control pairs. Dragging either
        // knob moves its partner by the same delta while preserving the
        // current offset; enabling it never changes a parameter value, and
        // host automation stays per-parameter. It is only a control link, not
        // a dynamics link, and is available in M/S mode only. Runtime-only
        // (not stored in presets), like the Solo monitoring buttons.
        compLinkButton.setCalmText(true);
        compLinkButton.setDrawsBox(true);
        compLinkButton.setClickingTogglesState(true);
        panel.addAndMakeVisible(compLinkButton);
        compLinkButton.onClick = [this]
        {
            compLinkEnabled = compLinkButton.getToggleState();
            panel.repaint();
        };
        setupCompLink(state);

        // Mono check under Link: runtime-only monitoring that folds the
        // master FX chain output to mono.
        panel.addAndMakeVisible(compMonoButton);
        compMonoButton.onClick = [this] { toggleCompMono(); };

        hoverTips.addAnchor(
            &compLinkButton,
            "Knob link only: dragging one Mid/Side control moves its partner; "
            "the audio detectors stay independent.");
        hoverTips.addAnchor(
            &compModeStereo,
            "Stereo mode: one linked detector (max(|L|, |R|)) and shared gain "
            "for the whole stereo signal (normal stereo compressor). "
            "Threshold refers to L/R peaks; centred material sits up to 6 dB "
            "lower here than at the M/S Mid detector (L + R).");
        hoverTips.addAnchor(
            &compModeMs,
            "M/S mode: independent Mid (L + R) and Side (L - R) dynamics for "
            "creative width processing. The Mid detector is up to 6 dB hotter "
            "on centred material than Stereo's L/R detector, so the same "
            "Threshold value reduces more; Side is not directly comparable "
            "to Mid either.");
        hoverTips.addAnchor(
            &compMonoButton,
            "Mono check: fold the master FX output to mono (monitoring only, "
            "not saved).");

        setupCompMode(state);

        tapeDrive = addKnob(state, "tapeDrive", "Drive");
        tapeSaturation = addKnob(state, "tapeSaturation", "Saturation");
        tapeBias = addKnob(state, "tapeBias", "Bias");
        tapeInGain = addKnob(state, "tapeInGain", "Input");
        tapeOutGain = addKnob(state, "tapeOutGain", "Output");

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
                            compMakeupSide, tapeInGain, tapeOutGain, wowDepth,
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
        lastCompSoloMode = compSoloSource ? compSoloSource() : 0;
        updateCompSoloButtons();
        lastCompMono = compMonoSource ? compMonoSource() : 0;
        updateCompMonoButton();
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
        return juce::isPositiveAndBelow(index, irBox.getNumItems())
                   ? irBox.getItemText(index)
                   : juce::String();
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

    void resized() override
    {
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

        // Body-local column grid: 9 columns in 3 groups. The MID/SIDE gap is
        // wider to hold the centred LINK control; ER/COMP keep the normal gap.
        auto colX = [](int index)
        {
            return index * designtokens::masterFx::colW
                   + (index >= 3 ? designtokens::masterFx::groupGap : 0)
                   + (index >= 6 ? designtokens::masterFx::midSideGap : 0);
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

        if (ampVolume != nullptr)
            ampVolume->setBounds(ampX, topRowY, knobCellW,
                                 designtokens::masterFx::cellH);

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
            masterVolume->setBounds(masterX, topRowY, knobCellW,
                                    designtokens::masterFx::cellH);

        const int masterVisibleRight =
            masterX + (knobCellW + masterVisibleW) / 2;
        const int meterX =
            masterVisibleRight + designtokens::masterFx::meterGap;
        constexpr int meterW = 14;
        constexpr int meterH = 28;
        meter.setBounds(meterX, pad + 42, meterW, meterH);
        topRowRight = meterX + meterW;

        // Row B: ER / comp mid / comp side, inside the two upper frames.
        frameEr.setBounds(pad, pad + 114, 276, 174);
        frameComp.setBounds(pad + 296, pad + 114, 636, 174);
        frameTape.setBounds(pad, pad + 312, 572, 188);

        // Centre column between MID and SIDE (84 px gap): a vertical
        // Stereo / M/S toggle, then Link, then Mono. Mono shares the exact
        // row and height of the Mid Solo button (row C, y=235..263).
        constexpr int compCentreX = 586;
        constexpr int compCentreWidth = 56;
        compModeStereo.setBounds(pad + compCentreX, pad + 149,
                                 compCentreWidth, 22);
        compModeMs.setBounds(pad + compCentreX, pad + 171,
                             compCentreWidth, 22);
        compLinkButton.setBounds(pad + compCentreX, pad + 201,
                                 compCentreWidth, 24);
        compMonoButton.setBounds(pad + compCentreX, pad + 235,
                                 compCentreWidth, 28);

        compMidCaption.setBounds(pad + 306, pad + 138, 276, 14);
        compSideCaption.setBounds(pad + 666, pad + 138, 276, 14);

        placeKnob(irPreDelay, 0, 160);
        placeKnob(irLowCut, 1, 160);
        placeKnob(irMix, 2, 160);
        placeKnob(compThrMid, 3, 160);
        placeKnob(compRatioMid, 4, 160);
        placeKnob(compMakeupMid, 5, 160);
        placeKnob(compThrSide, 6, 160);
        placeKnob(compRatioSide, 7, 160);
        placeKnob(compMakeupSide, 8, 160);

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
        placeKnob(compAttackSide, 6, 222);
        placeKnob(compReleaseSide, 7, 222);
        compSoloMid.setBounds(cell(5, 222).reduced(8, 13));
        compSoloSide.setBounds(cell(8, 222).reduced(8, 13));

        // Row D: tape. No group separation inside the tape section: Drive sits
        // directly on the 92 px grid after Saturation (276 instead of col3's
        // 296), and the IPS box plus Output follow 20 px to the left.
        placeKnob(tapeInGain, 0, 336);
        placeKnob(tapeBias, 1, 336);
        placeKnob(tapeSaturation, 2, 336);
        if (tapeDrive != nullptr)
            tapeDrive->setBounds(pad + 276, pad + 336, 92, 54);
        if (tapeOutGain != nullptr)
            tapeOutGain->setBounds(pad + 460, pad + 336, 92, 54);

        // IPS speed: one box with three segments, separators drawn by the
        // panel between the segments. The box follows the compact tape row.
        ipsOffButton.setBounds(pad + 364, pad + 344, 33, 24);
        ipsFifteenButton.setBounds(pad + 397, pad + 344, 34, 24);
        ipsThirtyButton.setBounds(pad + 431, pad + 344, 33, 24);
        ipsCaption.setBounds(pad + 368, pad + 376, 92, 14);

        // Row E: wow / flutter. Same rule: Drift directly after Variance, and
        // the whole flutter group follows 20 px to the left.
        wowCaption.setBounds(pad + 10, pad + 406, 358, 20);
        flutterCaption.setBounds(pad + 368, pad + 406, 184, 20);
        wowSyncToggle.setBounds(pad + 114, pad + 406, 48, 20);
        flutterSyncToggle.setBounds(pad + 482, pad + 406, 48, 20);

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

        // Bottom-aligned with the Tape frame so the panel needs no empty band
        // underneath (panelH ends one pad below the Tape frame).
        closeButton.setBounds(pad + 836, pad + 472, 100, 28);
    }

    void visibilityChanged() override
    {
        // Never restore a stale hover explanation when the overlay reopens.
        if (! isVisible())
            hoverTips.hideTip();
    }

    void mouseDown(const juce::MouseEvent& e) override
    {
        if (!visiblePanelBounds.contains(e.getPosition()) && onClose != nullptr)
            onClose();
    }

private:
    // Painted on the panel layer: the small chain chevrons and the single IPS
    // speed box with its two separators.
    void paintPanelDecoration(juce::Graphics& g)
    {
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
        g.fillRect(pad + 296, pad + 114, 636, 174);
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

        // Stereo / M/S mode box in the compressor centre gap.
        const juce::Rectangle<int> compModeBox(pad + 586, pad + 149, 56, 44);
        g.setColour(background);
        g.fillRect(compModeBox);
        g.setColour(outline);
        g.drawRect(compModeBox, 1);
        g.drawHorizontalLine(pad + 171, (float)(pad + 586),
                             (float)(pad + 642));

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

        const int soloMode = compSoloSource ? compSoloSource()
                                            : lastCompSoloMode;

        if (soloMode != lastCompSoloMode)
        {
            lastCompSoloMode = soloMode;
            updateCompSoloButtons();
        }

        const int monoMode = compMonoSource ? compMonoSource() : lastCompMono;

        if (monoMode != lastCompMono)
        {
            lastCompMono = monoMode;
            updateCompMonoButton();
        }
    }

    void toggleCompSolo(int mode)
    {
        const int current = compSoloSource ? compSoloSource()
                                           : lastCompSoloMode;
        const int next = current == mode ? 0 : mode;
        lastCompSoloMode = next;

        if (onCompSoloChanged != nullptr)
            onCompSoloChanged(next);

        updateCompSoloButtons();
    }

    void updateCompSoloButtons()
    {
        compSoloMid.setToggleState(lastCompSoloMode == 1,
                                   juce::dontSendNotification);
        compSoloSide.setToggleState(lastCompSoloMode == 2,
                                    juce::dontSendNotification);
    }

    void toggleCompMono()
    {
        const int current = compMonoSource ? compMonoSource() : lastCompMono;
        const int next = current == 0 ? 1 : 0;
        lastCompMono = next;

        if (onCompMonoChanged != nullptr)
            onCompMonoChanged(next);

        updateCompMonoButton();
    }

    void updateCompMonoButton()
    {
        compMonoButton.setToggleState(lastCompMono != 0,
                                      juce::dontSendNotification);
    }

    static void setCompKnobEnabled(MacroSixKnob* knob, bool shouldEnable)
    {
        if (knob != nullptr)
            knob->setControlEnabled(shouldEnable);
    }

    void updateCompModeLabels(bool msMode)
    {
        compMidCaption.setText(msMode ? "MID" : "STEREO",
                               juce::dontSendNotification);

        auto setTitle = [msMode](MacroSixKnob* knob, const char* midText,
                                 const char* stereoText)
        {
            if (knob != nullptr)
                knob->setTitleText(msMode ? midText : stereoText);
        };

        setTitle(compThrMid, "Mid Thresh", "Thresh");
        setTitle(compRatioMid, "Mid Ratio", "Ratio");
        setTitle(compAttackMid, "Mid Attack", "Attack");
        setTitle(compReleaseMid, "Mid Release", "Release");
        setTitle(compMakeupMid, "Mid Makeup", "Makeup");
    }

    void applyCompMode(int mode)
    {
        currentCompMode = juce::jlimit(0, 1, mode);
        const bool msMode = currentCompMode == 1;

        compModeStereo.setToggleState(! msMode, juce::dontSendNotification);
        compModeMs.setToggleState(msMode, juce::dontSendNotification);

        // Stereo mode uses the first control pair and greys out the Side
        // controls, the Side caption and the M/S-only monitoring buttons.
        setCompKnobEnabled(compThrSide, msMode);
        setCompKnobEnabled(compRatioSide, msMode);
        setCompKnobEnabled(compAttackSide, msMode);
        setCompKnobEnabled(compReleaseSide, msMode);
        setCompKnobEnabled(compMakeupSide, msMode);
        compSideCaption.setAlpha(msMode ? 1.0f : 0.35f);
        compSoloMid.setEnabled(msMode);
        compSoloMid.setAlpha(msMode ? 1.0f : 0.35f);
        compSoloSide.setEnabled(msMode);
        compSoloSide.setAlpha(msMode ? 1.0f : 0.35f);

        compLinkButton.setEnabled(msMode);
        compLinkButton.setAlpha(msMode ? 1.0f : 0.35f);

        if (! msMode)
        {
            compLinkButton.setToggleState(false, juce::dontSendNotification);
            compLinkEnabled = false;

            if (lastCompSoloMode != 0)
            {
                lastCompSoloMode = 0;

                if (onCompSoloChanged != nullptr)
                    onCompSoloChanged(0);

                updateCompSoloButtons();
            }
        }

        updateCompModeLabels(msMode);
        panel.repaint();
    }

    void setupCompMode(juce::AudioProcessorValueTreeState& state)
    {
        auto* ranged = dynamic_cast<juce::RangedAudioParameter*>(
            state.getParameter("compMode"));

        if (ranged == nullptr)
        {
            compModeStereo.setVisible(false);
            compModeMs.setVisible(false);
            applyCompMode(0);
            return;
        }

        compModeAttachment = std::make_unique<juce::ParameterAttachment>(
            *ranged,
            [this](float value)
            {
                applyCompMode(juce::roundToInt(value));
            },
            state.undoManager);
        compModeAttachment->sendInitialUpdate();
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

    void setupCompLink(juce::AudioProcessorValueTreeState& state)
    {
        struct Entry
        {
            MacroSixKnob* mid;
            MacroSixKnob* side;
            const char* midId;
            const char* sideId;
        };

        const std::array<Entry, 5> entries { {
            { compThrMid, compThrSide, "compThrMid", "compThrSide" },
            { compRatioMid, compRatioSide, "compRatioMid", "compRatioSide" },
            { compAttackMid, compAttackSide, "compAttackMid", "compAttackSide" },
            { compReleaseMid, compReleaseSide, "compReleaseMid", "compReleaseSide" },
            { compMakeupMid, compMakeupSide, "compMakeupMid", "compMakeupSide" }
        } };

        for (size_t i = 0; i < entries.size(); ++i)
        {
            const auto& entry = entries[i];
            auto& pair = compLinkPairs[i];
            pair.midKnob = entry.mid;
            pair.sideKnob = entry.side;
            pair.midParam = dynamic_cast<juce::RangedAudioParameter*>(
                state.getParameter(entry.midId));
            pair.sideParam = dynamic_cast<juce::RangedAudioParameter*>(
                state.getParameter(entry.sideId));
            pair.midValue = state.getRawParameterValue(entry.midId);
            pair.sideValue = state.getRawParameterValue(entry.sideId);

            if (pair.midKnob == nullptr || pair.sideKnob == nullptr
                || pair.midParam == nullptr || pair.sideParam == nullptr
                || pair.midValue == nullptr || pair.sideValue == nullptr)
                continue;

            const int index = (int)i;
            pair.midKnob->onUserValueChange =
                [this, index](double previousValue, double newValue)
                {
                    handleCompLinkChange(index, true, previousValue, newValue);
                };
            pair.sideKnob->onUserValueChange =
                [this, index](double previousValue, double newValue)
                {
                    handleCompLinkChange(index, false, previousValue, newValue);
                };
        }
    }

    static void setLinkedParamValue(juce::RangedAudioParameter* param,
                                    const juce::NormalisableRange<float>& range,
                                    double value)
    {
        if (param == nullptr)
            return;

        const float clamped =
            juce::jlimit(range.start, range.end, (float)value);
        const float snapped = range.snapToLegalValue(clamped);
        const float normalised = param->convertTo0to1(snapped);

        if (std::abs(param->getValue() - normalised) > 1.0e-7f)
            param->setValueNotifyingHost(normalised);
    }

    void handleCompLinkChange(int pairIndex, bool midIsSource,
                              double previousSourceValue,
                              double newSourceValue)
    {
        if (! compLinkEnabled || applyingCompLink)
            return;

        if (! juce::isPositiveAndBelow(pairIndex,
                                       (int)compLinkPairs.size()))
            return;

        auto& pair = compLinkPairs[(size_t)pairIndex];
        auto* sourceParam = midIsSource ? pair.midParam : pair.sideParam;
        auto* targetParam = midIsSource ? pair.sideParam : pair.midParam;
        auto* targetRaw = midIsSource ? pair.sideValue : pair.midValue;

        if (sourceParam == nullptr || targetParam == nullptr
            || targetRaw == nullptr)
            return;

        double delta = newSourceValue - previousSourceValue;

        if (delta == 0.0)
            return;

        const auto sourceRange = sourceParam->getNormalisableRange();
        const auto targetRange = targetParam->getNormalisableRange();
        const double sourceStart = (double)sourceRange.start;
        const double sourceEnd = (double)sourceRange.end;
        const double targetStart = (double)targetRange.start;
        const double targetEnd = (double)targetRange.end;
        const double targetCurrent = (double)targetRaw->load();

        // Move the partner by the same delta and keep the current offset.
        // Limit the delta so neither knob leaves its range.
        if (delta > 0.0)
        {
            delta = juce::jmin(delta, targetEnd - targetCurrent);
            delta = juce::jmin(delta, sourceEnd - previousSourceValue);
        }
        else
        {
            delta = juce::jmax(delta, targetStart - targetCurrent);
            delta = juce::jmax(delta, sourceStart - previousSourceValue);
        }

        const double sourceTarget = previousSourceValue + delta;
        const double targetTarget = targetCurrent + delta;

        const juce::ScopedValueSetter<bool> guard(applyingCompLink, true);

        // If the partner reached its limit first, pull the source back too so
        // the offset stays intact up to the edge.
        if (std::abs(sourceTarget - newSourceValue) > 1.0e-6)
            setLinkedParamValue(sourceParam, sourceRange, sourceTarget);

        if (std::abs(targetTarget - targetCurrent) > 1.0e-6)
            setLinkedParamValue(targetParam, targetRange, targetTarget);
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
    juce::Label compMidCaption;
    juce::Label compSideCaption;
    juce::Label wowCaption;
    juce::Label flutterCaption;
    juce::Label irLabel;
    juce::Label ipsCaption;
    PresetComboBox irBox;
    juce::TextButton irPrevButton{ "<" };
    juce::TextButton irNextButton{ ">" };

    std::vector<std::unique_ptr<MacroSixKnob>> knobs;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>>
        toggleAttachments;

    MacroSixPushButton irToggle{ "ER" };
    MacroSixPushButton compToggle{ "COMP" };
    MacroSixPushButton tapeToggle{ "TAPE" };
    MacroSixPushButton compModeStereo{ "Stereo" };
    MacroSixPushButton compModeMs{ "M/S" };
    MacroSixPushButton compLinkButton{ "Link" };
    CompSoloButton compSoloMid{ "Mid Solo" };
    CompSoloButton compSoloSide{ "Side Solo" };
    CompSoloButton compMonoButton{ "Mono" };
    std::unique_ptr<juce::ParameterAttachment> compModeAttachment;
    int currentCompMode = 0;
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
    MacroSixKnob* compThrSide = nullptr;
    MacroSixKnob* compRatioSide = nullptr;
    MacroSixKnob* compAttackSide = nullptr;
    MacroSixKnob* compReleaseSide = nullptr;
    MacroSixKnob* compMakeupMid = nullptr;
    MacroSixKnob* compMakeupSide = nullptr;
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

    struct CompLinkPair
    {
        MacroSixKnob* midKnob = nullptr;
        MacroSixKnob* sideKnob = nullptr;
        juce::RangedAudioParameter* midParam = nullptr;
        juce::RangedAudioParameter* sideParam = nullptr;
        std::atomic<float>* midValue = nullptr;
        std::atomic<float>* sideValue = nullptr;
    };
    std::array<CompLinkPair, 5> compLinkPairs{};
    bool compLinkEnabled = false;
    bool applyingCompLink = false;

    bool lastWowSync = false;
    bool lastFlutterSync = false;
    bool lastMasterFxOn = true;
    int lastCompSoloMode = 0;
    int lastCompMono = 0;
    std::function<int()> compSoloSource;
    std::function<void(int)> onCompSoloChanged;
    std::function<int()> compMonoSource;
    std::function<void(int)> onCompMonoChanged;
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
