#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <memory>

#include <algorithm>
#include <array>
#include <cmath>
#include <numeric>
#include <vector>

#include "../UiTheme.h"
#include "../ParameterFormatting.h"
#include "../PluginLookAndFeel.h"
#include "../DesignTokens.h"
#include "../UiFont.h"
#include "UiInteraction.h"

#ifndef KLANG_THEME_CUSTOMIZATION
 #define KLANG_THEME_CUSTOMIZATION 0
#endif

namespace polyui
{
using namespace polytheme;

enum class MacroSixKnobStyle
{
    Horizontal,
    Vertical,
    Rotary
};

inline void styleCaptionLabel(juce::Label& label)
{
    label.setFont(juce::Font(klangfont::options(designtokens::typography::heading, juce::Font::bold)));
    label.setColour(juce::Label::textColourId, accent);
    label.getProperties().set("polyCaption", true);
}

// JUCE keeps the combo's text label private; this sets its font so long item
// names fit instead of being cut off with an ellipsis.
inline void setComboTextFont(juce::ComboBox& box, float height)
{
    for (auto* child : box.getChildren())
        if (auto* label = dynamic_cast<juce::Label*>(child))
            label->setFont(juce::Font(klangfont::options(height)));
}

// ComboBox whose popup can be replaced by a custom menu. The preset list uses
// this to show folders as submenus instead of one flat list.
class PresetComboBox : public juce::ComboBox
{
public:
    PresetComboBox()
    {
        interaction::declare(*this, interaction::Cursor::Hand,
                             interaction::Hover::None);
    }

    void lookAndFeelChanged() override
    {
        juce::ComboBox::lookAndFeelChanged();
        interaction::setHandCursorRecursive(*this);
    }

    std::function<void()> onShowPopup;

    // Film theme: the hover arrows around the preset name step the preset
    // (left/right of the text); clicking the text opens the preset browser.
    std::function<void(int)> onFilmStep;

    void mouseEnter(const juce::MouseEvent&) override { repaint(); }
    void mouseExit(const juce::MouseEvent&) override { repaint(); }

    // Optional keyboard stepping for the closed combo: Up/Left call -1,
    // Down/Right call +1. When unset, the shared implementation steps through
    // the enabled combo items (wrapping around) and sends a change
    // notification, so KLANG's preset dropdown (onChange loads the preset)
    // works the same way as SCHLAG's browser-driven stepping.
    std::function<void(int)> onStepByKey;

    void showPopup() override
    {
        if (onShowPopup != nullptr)
        {
            onShowPopup();
            return;
        }

        juce::ComboBox::showPopup();
    }

    bool keyPressed (const juce::KeyPress& key) override
    {
        const auto k = key.getKeyCode();
        if (k == juce::KeyPress::upKey || k == juce::KeyPress::leftKey)
            return stepSelectionByKey (-1);
        if (k == juce::KeyPress::downKey || k == juce::KeyPress::rightKey)
            return stepSelectionByKey (1);
        if (k == juce::KeyPress::returnKey)
            return juce::ComboBox::keyPressed (key);
        // Space is deliberately not consumed: it must reach the DAW (e.g.
        // transport play/stop) instead of reopening the dropdown.
        return juce::ComboBox::keyPressed (key);
    }

    // Open the custom browser directly instead of going through ComboBox's
    // popup state machine. The base class marks its private "menuActive" flag
    // in mouseDown/mouseUp; since our overlay is a normal child component,
    // that flag was never cleared reliably and the second click closed the
    // menu again. Swallow the base mouseDown so it cannot schedule its popup.
    bool filmPresetTitle() const
    {
        return klangtheme::filmBase
               && (bool) getProperties().getWithDefault("filmPreset", false);
    }

    bool filmValueDropdown() const
    {
        return klangtheme::filmBase && ! filmPresetTitle();
    }

    // Same fitted text span as drawComboBox's value branch (fallback for a
    // preset combo used as a plain value dropdown).
    virtual void filmValueTextRange(float& textX, float& textEnd) const
    {
        const bool semiBold = (bool) getProperties().getWithDefault(
            "filmValueSemiBold", false);
        const auto font = klangfont::filmLabelFont(
            klangtheme::film::typography::minTextScale, semiBold,
            klangtheme::film::typography::trackingValue);
        const float leftInset = (float) (int) getProperties().getWithDefault(
            "filmTextLeftInset", 0);
        auto text = getText();

        if ((bool) getProperties().getWithDefault(
                "filmValueUpperCase", false))
            text = text.toUpperCase();

        const auto glyphs = klangtheme::film::dropdown::layoutValueText(
            font, text, getLocalBounds().toFloat(), leftInset, false,
            (bool) getProperties().getWithDefault("filmValueNoCondense", false)
                ? 1.0f
                : klangtheme::film::dropdown::valueTextMinScale);
        const auto ink = glyphs.getBoundingBox(0, glyphs.getNumGlyphs(), true);
        textX = ink.getX();
        textEnd = ink.getRight();
    }

    void mouseDown(const juce::MouseEvent& e) override
    {
        const bool noPresetArrows = (bool) getProperties().getWithDefault(
            "filmPresetNoArrows", false);

        if (filmPresetTitle() && onFilmStep != nullptr && ! noPresetArrows)
        {
            const auto font = klangfont::filmLabelFont(
                klangtheme::film::typography::presetScale, true, 0.02f);
            const auto inkW = juce::GlyphArrangement::getStringWidth(
                font, getText().toUpperCase());
            const float textX =
                (float) klangtheme::film::listLayout::presetTextInset;
            const float x = (float) e.x;

            if (x < textX - 2.0f)
            {
                filmStepPending = -1;
                return;
            }

            if (x > textX + inkW + 2.0f)
            {
                filmStepPending = 1;
                return;
            }
        }
        else if (filmValueDropdown() && getNumItems() > 1)
        {
            const float x = (float) e.x;
            float textX = 0.0f, textEnd = 0.0f;
            filmValueTextRange(textX, textEnd);
            const float leftArrowShift = (float) getProperties().getWithDefault(
                "filmLeftArrowShift", 0.0f);
            const int direction =
                klangtheme::film::arrow::hitDirectionWithLeftArrow(
                    textX, textEnd, x, leftArrowShift);

            if (direction != 0)
            {
                filmStepPending = direction;
                return;
            }

            if (getNumItems() <= 2)
            {
                filmStepPending = 2;
                return;
            }
        }

        if (onShowPopup == nullptr)
            juce::ComboBox::mouseDown(e);
    }

    void mouseUp(const juce::MouseEvent& e) override
    {
        if (filmStepPending != 0)
        {
            const int delta = filmStepPending == 2 ? 1 : filmStepPending;
            filmStepPending = 0;

            if (onFilmStep != nullptr)
                onFilmStep(delta);
            else
                stepSelection(delta);

            repaint();
            return;
        }

        if (onShowPopup != nullptr)
        {
            onShowPopup();
            return;
        }

        juce::ComboBox::mouseUp(e);
    }

private:
    int filmStepPending = 0;

    bool stepSelectionByKey (int delta)
    {
        return stepSelection (delta);
    }

    bool stepSelection (int delta)
    {
        if (onStepByKey != nullptr)
        {
            onStepByKey (delta);
            return true;
        }

        const int count = getNumItems();
        if (count <= 0)
            return false;

        int index = getSelectedItemIndex();
        if (index < 0)
            index = delta > 0 ? -1 : count;

        for (int n = 0; n < count; ++n)
        {
            index += delta;
            if (index < 0)
                index = count - 1;
            else if (index >= count)
                index = 0;

            const int itemId = getItemId (index);
            if (itemId != 0 && isItemEnabled (itemId))
            {
                setSelectedId (itemId, juce::sendNotificationSync);
                return true;
            }
        }

        return false;
    }
};

// V05 section title font: bold with the theme's section-title tracking.
inline juce::Font klangSectionTitleFont()
{
    if (klangtheme::filmBase)
        return klangfont::filmLabelFont(
            klangtheme::film::typography::panelTitleScale, true,
            klangtheme::film::typography::trackingTitle);

    return juce::Font(klangfont::options(designtokens::typography::heading,
                                        juce::Font::bold)
                          .withKerningFactor(
                              klangtheme::typography::trackingSectionTitle));
}

// TOS-style section frame: 1px outline, title at the top left and a hairline
// running from the title to the right edge.
class MacroSixSectionFrame : public juce::Component
{
public:
    explicit MacroSixSectionFrame(const juce::String& titleText = {})
    {
        setInterceptsMouseClicks(false, false);
        setTitle(titleText);
    }

    void setTitle(const juce::String& text)
    {
        title = text;
        repaint();
    }

    // Stops the title rule before a right-aligned title accessory.
    void setTitleLineRightInset(int inset)
    {
        titleLineRightInset = inset;
        repaint();
    }

    // Primary sections (OSC, FILTER, envelopes, VOICES) use the highlighted
    // Cream panel; secondary sections keep the normal panel.
    void setPrimarySection(bool shouldBePrimary)
    {
        primarySection = shouldBePrimary;
        repaint();
    }

    // Film: hero sections (OSC, FILTER, envelopes) are matte crimson, all
    // other sections matte anthracite.
    void setFilmHeroSection(bool shouldBeHero)
    {
        filmHeroSection = shouldBeHero;
        repaint();
    }

    // Film header helper frames (master FX chain) stay on the page background.
    void setFilmTransparent(bool shouldBeTransparent)
    {
        filmTransparent = shouldBeTransparent;
        repaint();
    }

    // Film FILTER: the filter-type dropdown replaces the static title.
    void setFilmHideTitle(bool shouldHide)
    {
        filmHideTitle = shouldHide;
        repaint();
    }

    void paint(juce::Graphics& g) override
    {
if (editorUsesNewTheme()) {
        if (klangtheme::filmBase)
        {
            if (filmTransparent)
                return;

            // Film: flat matte panel, no rounding or outer border.
            const auto rf = getLocalBounds().toFloat();
            g.setColour(klangtheme::filmPanelFill(filmHeroSection));
            g.fillRect(rf);

            if (title.isEmpty() || filmHideTitle)
                return;

            const auto titleFont = klangSectionTitleFont();
            g.setFont(titleFont);
            g.setColour(klangtheme::film::whitePrimary());

            // Film: 16 px SemiBold title in a 20 px header, 16 px content inset
            // (prototype panel padding, native canvas).
            // Static section titles are not underlined (only title/value
            // dropdowns are).
            constexpr int titleInset = 16;
            constexpr int titleTop = 16; // prototype: 20 px header at y=16..36
            constexpr int titleBoxHeight = 20;

            g.drawText(title, titleInset, titleTop,
                       getWidth() - titleInset * 2, titleBoxHeight,
                       juce::Justification::centredLeft, false);
            return;
        }

        // V05 card: filled rounded panel with a hairline outline.
        const auto rf = getLocalBounds().toFloat();
        g.setColour(primarySection ? klangtheme::sectionHighlight::primaryPanel()
                                   : klangtheme::color::surface::panel);
        g.fillRoundedRectangle(rf, klangtheme::geometry::radiusPanel);
        g.setColour(klangtheme::color::border::hairline);
        g.drawRoundedRectangle(rf.reduced(0.5f), klangtheme::geometry::radiusPanel,
                               klangtheme::geometry::strokeHairline);

        if (title.isEmpty())
            return;

        const auto titleFont = klangSectionTitleFont();
        g.setFont(titleFont);
        g.setColour(klangtheme::color::text::primaryWhite);

        constexpr int titleInset = designtokens::titleInsetX;
        constexpr int titleTop = designtokens::titleInsetY;

        g.drawText(title, titleInset, titleTop,
                   getWidth() - titleInset * 2,
                   designtokens::titleTextHeight,
                   juce::Justification::centredLeft, false);

        const float textWidth =
            juce::GlyphArrangement::getStringWidth(titleFont, title);
        const float lineStart = (float)titleInset + textWidth
                                + (float)designtokens::titleRuleTextGap;
        const float lineEnd =
            (float)getWidth() - (float)titleInset - (float)titleLineRightInset;

        if (lineEnd > lineStart)
        {
            g.setColour(klangtheme::color::border::hairline);
            g.drawHorizontalLine(designtokens::titleRuleY,
                                 lineStart, lineEnd);
        }
} else {
        // Draw on the integer bounds like the normal buttons: a float-aligned
        // 1 px stroke gets antialiased across two pixels and reads as a
        // noticeably thicker line, especially when the UI is scaled.
        g.setColour(outline);
        g.drawRect(getLocalBounds(), 1);

        if (title.isEmpty())
            return;

        const juce::Font titleFont(klangfont::options(designtokens::typography::heading, juce::Font::bold));
        g.setFont(titleFont);
        g.setColour(accent);

        constexpr int titleInset = designtokens::titleInsetX;
        constexpr int titleTop = designtokens::titleInsetY;

        g.drawText(title, titleInset, titleTop,
                   getWidth() - titleInset * 2,
                   designtokens::titleTextHeight,
                   juce::Justification::centredLeft, false);

        const float textWidth =
            juce::GlyphArrangement::getStringWidth(titleFont, title);
        const float lineStart = (float)titleInset + textWidth
                                + (float)designtokens::titleRuleTextGap;
        const float lineEnd =
            (float)getWidth() - (float)titleInset - (float)titleLineRightInset;

        if (lineEnd > lineStart)
        {
            g.setColour(outline);
            g.drawHorizontalLine(designtokens::titleRuleY,
                                 lineStart, lineEnd);
        }
}
    }

private:
    juce::String title;
    int titleLineRightInset = 0;
    bool primarySection = false;
    bool filmHeroSection = false;
    bool filmTransparent = false;
    bool filmHideTitle = false;
};

class MacroSixKnob : public juce::Component
{
public:
    MacroSixKnob(juce::AudioProcessorValueTreeState& state, const juce::String& paramID,
                 const juce::String& labelText,
                 MacroSixKnobStyle style = MacroSixKnobStyle::Horizontal)
        : style(style)
    {
        titleText = labelText.toUpperCase();
        knobParameterId = paramID;
        label.setText(titleText, juce::dontSendNotification);
        label.setJustificationType(style == MacroSixKnobStyle::Vertical
                                       || style == MacroSixKnobStyle::Rotary
                                           ? juce::Justification::centred
                                           : juce::Justification::centredLeft);
        styleCaptionLabel(label);
        label.setInterceptsMouseClicks(false, false);
        addAndMakeVisible(label);

        valueLabel.setJustificationType(juce::Justification::centred);
        valueLabel.setColour(juce::Label::textColourId, text);
        valueLabel.setFont(juce::Font(klangfont::options(designtokens::typography::value)));
        valueLabel.getProperties().set("filmNumeral", true);
        valueLabel.setInterceptsMouseClicks(false, false);
        addAndMakeVisible(valueLabel);

        if (style == MacroSixKnobStyle::Vertical)
        {
            slider.setSliderStyle(juce::Slider::LinearVertical);
            slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 48, 16);
        }
        else if (style == MacroSixKnobStyle::Rotary)
        {
            slider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
            slider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 42, 18);
            slider.setRotaryParameters(juce::MathConstants<float>::pi * 1.2f,
                                       juce::MathConstants<float>::pi * 2.8f,
                                       true);
            // Standard rotary diameter; rows with extra ring clearance keep the
            // same knob size as ordinary knob rows.
            slider.getProperties().set("klangStandardRotaryDiameter", 44.0f);
        }
        else
        {
            slider.setSliderStyle(juce::Slider::LinearHorizontal);
            slider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 58, 18);
        }

        slider.setColour(juce::Slider::backgroundColourId, outline);
        slider.setColour(juce::Slider::trackColourId, roles::trackFill());
        slider.setColour(juce::Slider::thumbColourId, accent);
        slider.setColour(juce::Slider::textBoxTextColourId, text);
        slider.setColour(juce::Slider::textBoxOutlineColourId,
                         juce::Colours::transparentBlack);
        slider.setColour(juce::Slider::textBoxBackgroundColourId,
                         juce::Colours::transparentBlack);
        slider.setColour(juce::Slider::textBoxHighlightColourId,
                         roles::selectionFill());
        slider.setLookAndFeel(&editorLookAndFeel());

        int decimals = 2;
        double centreValue = 0.0;

        if (auto* p = state.getParameter(paramID))
        {
            const auto range = p->getNormalisableRange();
            slider.setRange(range.start, range.end, range.interval);

            // Parameter ranges (including any skew) are copied by the
            // SliderAttachment when it is constructed below.
            decimals = range.interval >= 1.0f ? 0 : (range.end >= 1000.0f ? 1 : 3);

            if (paramID == "gain")
            {
                decimals = 1;
                slider.setValueSuffix(" dB");
                slider.setShowZeroMarkerOnly(true);
            }
            else if (paramID.startsWith("seqStep"))
            {
                // Sequencer steps are percentages; one decimal is plenty for
                // the readout under each step fader.
                decimals = 1;
            }
            else if (paramID.startsWith("compMakeup"))
            {
                // Makeup gains are dB values like the master gain.
                decimals = 1;
                slider.setValueSuffix(" dB");
            }
            else if (paramID == "tapeInGain" || paramID == "tapeOutGain")
            {
                // Tape input/output gains are dB values as well. The tape
                // output's neutral point is +15 dB (the stage compensates its
                // own level loss there), so the control ranges 30 dB around it
                // on both sides.
                decimals = 1;
                slider.setValueSuffix(" dB");

                if (paramID == "tapeOutGain")
                {
                    // Display is relative to the +15 dB null: the centre shows
                    // 0 dB, the ends read -30 / +30 dB.
                    centreValue = 15.0;
                    slider.setDisplayOffset(-15.0);
                }
            }

            // Envelope times and sustain are shown on a 0..100 scale.
            const bool isAdsrParam =
                paramID.startsWith("filter") || paramID.startsWith("amp")
                || paramID.startsWith("aux");

            if (isAdsrParam && (paramID.endsWith("Attack")
                                || paramID.endsWith("Decay")
                                || paramID.endsWith("Release")))
            {
                // Envelope times are shown as real time (ms/s), matching the
                // host/automation formatting in ParameterFormatting.h.
                slider.setNormalisedDisplay(true);
                decimals = 0;
                const auto rangeCopy = range;
                slider.textFromValueFunction = [paramID, rangeCopy](double value)
                {
                    return polyparam::formatValue(
                        paramID, (float) value, rangeCopy);
                };
                slider.valueFromTextFunction = [paramID, rangeCopy](
                                                   const juce::String& text)
                {
                    return (double) polyparam::parseValue(
                        paramID, text, rangeCopy);
                };
            }
            else if (isAdsrParam && paramID.endsWith("Sustain"))
            {
                slider.setNormalisedDisplay(true);
                slider.setPercentDecimals(0);
                decimals = 0;
            }
            else if (paramID == "cutoff" || paramID == "resonance"
                     || paramID == "spread")
            {
                slider.setNormalisedDisplay(true);
                slider.setPercentDecimals(paramID == "cutoff" ? 2 : 1);
                decimals = 0;
            }
            else if (paramID == "noiseTilt")
            {
                // 0 = new minimum (old 50 % cutoff point), 100 = fully open
                // white noise. The parameter stores 0.5..1.0 and the full knob
                // travel maps that old open half onto 0..100 %.
                slider.setNormalisedDisplay(true);
                slider.setPercentDecimals(0);
                decimals = 0;
                slider.getProperties().set("polyZeroValue", 1.0);
            }
            else if (paramID == "auxOscLevel")
            {
                // 0 = main output only, 50 = main + AUX, 100 = AUX only.
                // The centre tick marks the 50-50 mix position.
                slider.setNormalisedDisplay(true);
                slider.setPercentDecimals(2);
                slider.setValueSuffix("%");
                slider.setShowZeroCentre(true);
                slider.setShowZeroMarkerOnly(true);
                slider.setCentreValue(0.5);
                decimals = 0;
            }
            else if (paramID == "filterEnvAmount" || paramID == "velocityToCutoff"
                     || paramID == "keytrack" || paramID == "pan")
            {
                slider.setDisplayScale(100.0);
                decimals = 0;
                slider.setShowZeroCentre(true);
            }
            else if (paramID == "velocityToAmp")
            {
                slider.setDisplayScale(100.0);
                decimals = 0;
            }
            else if (paramID == "tuning")
            {
                // Stored as octaves, displayed as semitones (-24..+24).
                slider.setDisplayScale(12.0);
                decimals = 0;
                slider.setShowZeroCentre(true);
            }
            else if (paramID == "lfoRate" || paramID == "lfo2Rate"
                     || paramID == "lfo3Rate")
            {
                // Fine drag in 0.01 Hz steps; the text formatter shows Hz.
                decimals = 2;
            }
            else if (paramID == "ampVolume")
            {
                // Fine drag follows the perceived gain, not the linear value.
                slider.setNormalisedDisplay(true);
                // 0 dB sits at gain 1.0 in the middle: dim the marker there
                // like the zero markers on bipolar controls. Saturation starts
                // at the same point and fades towards the theme ink.
                slider.getProperties().set("polyZeroValue", 1.0);
                slider.getProperties().set("polySatStart", 1.0f);
            }
            else if (paramID == "detune")
            {
                // Detune is stored in 0.1-cent steps; one decimal is enough.
                decimals = 1;
            }
            else if (paramID == "irPreDelay")
            {
                // Stored in milliseconds; one decimal is plenty.
                decimals = 1;
                slider.setValueSuffix(" ms");
            }
            else if (paramID == "irLowCut")
            {
                decimals = 0;
                slider.setValueSuffix(" Hz");
            }
            else if (paramID == "irMix")
            {
                decimals = 1;
                slider.setValueSuffix(" %");
            }
            else if (paramID == "tapeBias" || paramID == "tapeSaturation"
                     || paramID == "tapeDrive" || paramID == "wowRate"
                     || paramID == "flutterRate")
            {
                decimals = 2;
            }
            else if (paramID.startsWith("compThr")
                     || paramID.startsWith("compOutput")
                     || paramID.startsWith("compRatio")
                     || paramID == "fxIrLevel"
                     || paramID == "tapeAmount")
            {
                decimals = 1;
            }
            else if (paramID == "lfoDelay" || paramID == "lfoFade"
                     || paramID == "lfoFadeOut" || paramID == "lfo2Delay"
                     || paramID == "lfo2Fade" || paramID == "lfo2FadeOut"
                     || paramID == "lfo3Delay" || paramID == "lfo3Fade"
                     || paramID == "lfo3FadeOut"
                     || paramID == "glideTime")
            {
                // Stored in seconds, displayed as milliseconds.
                slider.setDisplayScale(1000.0);
                slider.setValueSuffix(" ms");
                decimals = 0;
            }
            else if (paramID.startsWith("compAttack")
                     || paramID.startsWith("compRelease")
                     || paramID == "compLink"
                     || paramID == "compMix"
                     || paramID == "fxIrMix"
                     || paramID == "tapeMix")
            {
                decimals = 0;
            }

            if (range.start < 0.0f && range.end > 0.0f)
            {
                slider.setDoubleClickReturnValue(true, centreValue);
                slider.setCentreValue(centreValue);

                // Master Volume also marks 0 dB, like the Noise control; the
                // tape output marks its +15 dB neutral point.
                slider.setShowZeroCentre(true);
            }
        }

        addAndMakeVisible(slider);

        centreValueLabel.setJustificationType(juce::Justification::centred);
        centreValueLabel.setFont(juce::Font(
            klangfont::options(designtokens::typography::valueCompact,
                              juce::Font::bold)));
        centreValueLabel.getProperties().set("filmNumeral", true);
        centreValueLabel.getProperties().set("filmCentreNumeral", true);
        centreValueLabel.setColour(juce::Label::textColourId, text);
        centreValueLabel.setInterceptsMouseClicks(false, false);
        centreValueLabel.setBorderSize(juce::BorderSize<int>(0));
        centreValueLabel.setVisible(false);
        addAndMakeVisible(centreValueLabel);

        slider.setDisplayDecimals(decimals);
        attachment =
            std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
                state, paramID, slider);
        lastSliderValue = slider.getValue();

        // COARSE/FINE are small rotary knobs whose value sits in a 36 px
        // centre readout. Units do not fit there, so the editor shows the
        // number only. The host parameter list keeps the full "st"/"ct" text.
        if (paramID == "tuning")
        {
            slider.textFromValueFunction = [](double value)
            {
                return juce::String(juce::roundToInt(value * 12.0));
            };
        }
        else if (paramID == "fineTuning")
        {
            slider.textFromValueFunction = [](double value)
            {
                return juce::String(juce::roundToInt(value));
            };
        }
        else if (paramID == "bendRange")
        {
            slider.textFromValueFunction = [](double value)
            {
                return juce::String(juce::roundToInt(value));
            };
        }
        else if (paramID == "fxFilter")
        {
            // Master filter: stored 0..127 with 64 = neutral/open, displayed
            // symmetrically as -63 (LP) .. 0 .. +63 (HP).
            slider.textFromValueFunction = [](double value)
            {
                const int v = juce::jlimit(0, 127, juce::roundToInt(value));
                const int sym = v >= 64
                                    ? v - 64
                                    : juce::roundToInt((double)(v - 64) * 63.0 / 64.0);
                return sym > 0 ? "+" + juce::String(sym) : juce::String(sym);
            };
        }
        else if (paramID == "oscTrim")
        {
            slider.textFromValueFunction = [](double value)
            {
                if (std::abs(value) < 0.05)
                    return juce::String("0 dB");

                return juce::String(value > 0.0 ? "+" : "")
                       + juce::String(value, 1) + " dB";
            };
        }

        // Tape Bias defaults to 0 (clean). Pin the double-click target
        // explicitly so a host that cached an older default cannot override it.
        if (paramID == "tapeBias")
            slider.setDoubleClickReturnValue(true, 0.0);

        // SliderAttachment resets the double-click value to the parameter
        // default, so enforce the control's centre for bipolar controls after
        // attaching (0 dB normally, +15 dB for the tape output).
        if (slider.getMinimum() < 0.0 && slider.getMaximum() > 0.0)
            slider.setDoubleClickReturnValue(true, centreValue);

        slider.onDragStart = [this]
        {
            dragging = true;
            updateLabelText();
        };
        slider.onDragEnd = [this]
        {
            dragging = false;
            updateLabelText();
        };
        slider.onValueChange = [this]
        {
            const double newValue = slider.getValue();
            const double previousValue = lastSliderValue;
            lastSliderValue = newValue;

            updateCentreValue();

            if (dragging)
                updateLabelText();

            // Only local gestures feed UI-only links; host automation and
            // preset loads update the control without moving its partner.
            if (slider.isUserChangeActive() && onUserValueChange != nullptr
                && previousValue != newValue)
                onUserValueChange(previousValue, newValue);
        };

        // Centre readouts only show special (non-neutral) values: VOICES and
        // UNISON hide their neutral 1, COARSE/FINE/BEND hide 0. The pointer
        // marker still dims at the neutral position in the look-and-feel.
        centreValueWhenNonZero = paramID == "voiceCount"
                                 || paramID == "unison"
                                 || paramID == "tuning"
                                 || paramID == "fineTuning"
                                 || paramID == "bendRange";
        centreNeutralValue =
            (paramID == "voiceCount" || paramID == "unison")
                ? (double) slider.getMinimum()
                : 0.0;
        setCentreValueVisible(centreValueWhenNonZero);

        // VOICES defaults to 12; anchor that default at top centre so the
        // marker/arc sits at 12 o'clock exactly (range is 1..24).
        if (paramID == "voiceCount")
            slider.getProperties().set("klangRotaryAnchorValue", 12.0);

        slider.onRightMouse = [this](bool down)
        {
            rightShowing = down;
            updateCentreValue();
            updateLabelText();
        };

        // All controls replace their title with the value while dragging;
        // the settings overlay can switch this off globally.
        setValueInLabel(true);
        setLabelBelow(style == MacroSixKnobStyle::Vertical
                      || style == MacroSixKnobStyle::Rotary);

        // Sliders, rotary knobs and vertical faders keep the standard system
        // arrow cursor; only clickable controls use the pointing hand. The
        // inner slider maps its cursor by style through the look-and-feel.
        interaction::declare(*this, interaction::Cursor::Arrow,
                             interaction::Hover::Drag);
    }

    void setValueLabels(const juce::StringArray& labels)
    {
        slider.setValueLabels(labels);
    }

    // Formatted current value in the same notation used for drag readouts
    // (e.g. the sequencer step value strip).
    juce::String getValueText()
    {
        return slider.getTextFromValue(slider.getValue());
    }

    // Parameter ID this knob is attached to (used by UI regression checks
    // to find controls independently of their display captions).
    const juce::String& getParameterId() const noexcept
    {
        return knobParameterId;
    }

    // Hover arrow-key operation (see MacroSixContent / MacroSixEditor): the
    // knob and its inner slider delegate to MacroSixSlider's fine step.
    bool canStepWithArrowKeys() const
    {
        return isEnabled() && slider.isEnabled() && slider.isVisible()
               && slider.getMaximum() > slider.getMinimum();
    }

    bool arrowStepByKey(int delta)
    {
        if (! canStepWithArrowKeys())
            return false;

        return slider.arrowStep(delta);
    }

    void setTextBoxWidth(int width)
    {
        if (valueBelow || valueInLabel
            || slider.getTextBoxPosition() == juce::Slider::NoTextBox)
            return;

        const auto position = slider.getTextBoxPosition();
        slider.setTextBoxStyle(
            position, false, width,
            position == juce::Slider::TextBoxBelow ? 16 : 18);
    }

    // Horizontal sliders can use the full content width: the caller expands
    // the component by this inset on both sides, and the caption is pulled
    // back so it still starts at the content edge.
    static constexpr int fullTrackInset = designtokens::sliderTrackInset;

    void setFullWidthTrack(bool shouldUse)
    {
        fullWidthTrack = shouldUse;
        slider.getProperties().set("polyFullTrack", shouldUse);
        resized();
    }

    bool hasFullWidthTrack() const noexcept { return fullWidthTrack; }

    // Width the caption needs to sit centred underneath the circle.
    int getCaptionPreferredWidth() const
    {
        return juce::roundToInt(
            juce::GlyphArrangement::getStringWidth(label.getFont(), titleText));
    }

    // Updates the caption (used for model-dependent descriptions).
    void setTitleText(const juce::String& newTitle)
    {
        titleText = newTitle;
        updateLabelText();
    }

    // Shows the value while dragging even when the global numbers mode is
    // "Hidden"; the title returns as soon as the drag ends.
    void setForceDragValue(bool shouldUse)
    {
        forceDragValue = shouldUse;
        updateLabelText();
    }

    // Hides the caption but keeps the control usable; the freed space goes to
    // the slider.
    void setLabelVisible(bool shouldBeVisible)
    {
        showLabel = shouldBeVisible;
        label.setVisible(shouldBeVisible);
        resized();
    }

    // Called with the formatted value while dragging and with an empty string
    // when the drag ends.
    std::function<void(const juce::String&)> onDragText;

    // Called with (previousValue, newValue) after a local user gesture (drag,
    // wheel or double-click) changed the value. Host automation and preset
    // loads do not invoke it, so UI-only links can stay local.
    std::function<void(double, double)> onUserValueChange;

    // Aligns the knob circle inside its component (labels keep the full width).
    enum class RotaryAlign { Centre, Left, Right };

    void setRotaryAlign(RotaryAlign alignment)
    {
        rotaryAlign = alignment;
        resized();
    }

    // Caps the visible rotary body to a fixed diameter (used by the master FX
    // header so Amp Volume keeps the same size as Master Volume despite its
    // extra saturation ring clearance).
    void setStandardRotaryDiameter(float diameter)
    {
        slider.getProperties().set("klangStandardRotaryDiameter", diameter);
        slider.repaint();
    }

    // Film-only diameter override (e.g. AMP small 36 px / Volume 48 px)
    // while the other themes keep the shared diameter above.
    void setFilmStandardRotaryDiameter(float diameter)
    {
        slider.getProperties().set("klangFilmStandardRotaryDiameter", diameter);
        slider.repaint();
    }

    // Removes the rotary cell insets so the circle can use the full control
    // bounds (header ER mix knob in the V05 look).
    void setCompactRotary(bool shouldUse)
    {
        compactRotary = shouldUse;
        slider.getProperties().set("klangCompactRotary", shouldUse);
        resized();
        repaint();
    }

    // Caption alignment for the row edge knobs.
    void setCaptionJustification(juce::Justification justification)
    {
        captionJustification = justification;
        resized();
    }

    // Places the caption underneath the control instead of above it.
    void setLabelBelow(bool shouldBeBelow)
    {
        labelBelow = shouldBeBelow;

        if (shouldBeBelow)
            label.setJustificationType(captionJustification);
        else
            label.setJustificationType(style == MacroSixKnobStyle::Vertical
                                           || style == MacroSixKnobStyle::Rotary
                                               ? juce::Justification::centred
                                               : juce::Justification::centredLeft);

        resized();
    }

    // While the control is being dragged its caption is replaced by the
    // current value; the caption returns as soon as the drag ends.
    void setValueInLabel(bool shouldUse)
    {
        valueInLabel = shouldUse;

        if (valueInLabel)
        {
            slider.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
        }
        else
        {
            if (style == MacroSixKnobStyle::Vertical)
                slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 48, 16);
            else if (style == MacroSixKnobStyle::Rotary)
                slider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 42, 18);
            else
                slider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 58, 18);
        }

        updateLabelText();
    }

    void setValuesEnabled(bool shouldShow)
    {
        valuesEnabled = shouldShow;
        updateCentreValue();
        updateLabelText();
        repaint();
    }

    // Film header sliders sit on the dark page ground and need a light track
    // plus the single 0-dB marker (prototype title bar master volume).
    void setFilmOnDark(bool shouldUse)
    {
        slider.getProperties().set("filmOnDark", shouldUse);
        slider.getProperties().set("filmHeaderSlider", shouldUse);
    }

    // Subtle grey fill for the knob body (a per-control highlight, not a
    // theme role). Drawn by SquareLookAndFeel::drawRotarySlider.
    void setHighlighted(bool shouldHighlight)
    {
        slider.getProperties().set("polyKnobHighlight", shouldHighlight);
        slider.repaint();
    }

    // Marks a neutral value that is not 0 (e.g. a centred bypass stage such as
    // the master filter at 64) so its value marker dims there like the native
    // zero marker on bipolar controls.
    void setZeroMarkerValue(double value)
    {
        slider.getProperties().set("polyZeroValue", value);
        slider.repaint();
    }

    // Greys the whole control out and stops mouse interaction, including the
    // inner slider. Used by mode-dependent controls (e.g. Side controls in
    // Stereo compressor mode).
    void setControlEnabled(bool shouldEnable)
    {
        setEnabled(shouldEnable);
        setInterceptsMouseClicks(shouldEnable, shouldEnable);
        setAlpha(shouldEnable ? 1.0f : 0.35f);
        slider.setEnabled(shouldEnable);
        slider.setInterceptsMouseClicks(shouldEnable, false);
    }

    // Slower fine drag with Shift / right mouse button (1.0 = normal speed).
    void setFineDragFactor(double factor)
    {
        slider.setFineDragFactor(factor);
    }

    // Shows the current value permanently inside a rotary knob.
    void setCentreValueVisible(bool shouldShow)
    {
        centreValueVisible = shouldShow;
        slider.getProperties().set("polyCentreValue", shouldShow);
        centreValueLabel.setVisible(shouldShow);
        updateCentreValue();
        resized();
    }

    // Centre-readout knobs hide their value at the neutral position: VOICES/
    // UNISON at their minimum (1), COARSE/FINE/BEND at 0.
    void setCentreValueWhenNonZero(bool shouldUse)
    {
        centreValueWhenNonZero = shouldUse;
        updateCentreValue();
    }

    // Film Voices row: PAN SPREAD uses a two-line caption (prototype). The
    // label area grows to two 16 px lines and the text is top-centred so
    // single-line neighbours keep the same baseline.
    void setTwoLineCaption(bool shouldUse)
    {
        twoLineCaption = shouldUse;
        label.setJustificationType((shouldUse && klangtheme::filmBase)
                                       ? juce::Justification::centredTop
                                       : juce::Justification::centred);
        // Two-line film caption extends below the knob bounds (the knob
        // body keeps the single-line position, the label moves down).
        setPaintingIsUnclipped(shouldUse && klangtheme::filmBase);
        resized();
    }

    // Dim the centre value, e.g. when Unison is limited by the voice count.
    void setCentreValueDimmed(bool shouldDim)
    {
        if (centreValueDimmed == shouldDim)
            return;

        centreValueDimmed = shouldDim;
        centreValueLabel.getProperties().set("polyCentreDimmed", shouldDim);
        centreValueLabel.setColour(juce::Label::textColourId,
                                   shouldDim ? dimText.brighter(0.5f) : text);
    }

    // Horizontal/vertical sliders: no permanent value box, instead the value
    // appears centred underneath while dragging.
    void setValueBelow(bool shouldShow)
    {
        valueBelow = shouldShow;

        if (valueBelow)
        {
            slider.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
        }
        else
        {
            if (style == MacroSixKnobStyle::Vertical)
                slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 48, 16);
            else if (style == MacroSixKnobStyle::Rotary)
                slider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 42, 18);
            else
                slider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 58, 18);
        }

        resized();
        updateLabelText();
    }

    void resized() override
    {
        auto r = getLocalBounds();
        juce::Rectangle<int> labelArea;
        juce::Rectangle<int> valueArea;

        if (showLabel)
        {
            const int singleLabelHeight =
                (style == MacroSixKnobStyle::Vertical && editorUsesNewTheme()
                     ? designtokens::knobLabelHeightV05
                     : designtokens::knobLabelHeight);
            const int labelHeight =
                (twoLineCaption && klangtheme::filmBase)
                    ? 32
                    : singleLabelHeight;

            if (twoLineCaption && klangtheme::filmBase && labelBelow)
            {
                // Keep the slider area (body size/centre) as with a
                // single-line caption; the two-line label starts below
                // the body and extends past the component bottom. First line
                // aligns with the single-line captions of the neighbouring
                // knobs (top line sits 4 px higher than the old +2 offset).
                labelArea = { r.getX(), r.getBottom() - singleLabelHeight - 10,
                              r.getWidth(), labelHeight };
                r = r.withBottom(r.getBottom() - singleLabelHeight);
            }
            else
            {
                labelArea = labelBelow ? r.removeFromBottom(labelHeight)
                                       : r.removeFromTop(labelHeight);
            }
        }

        if (fullWidthTrack && style == MacroSixKnobStyle::Horizontal && showLabel)
            labelArea = labelArea.reduced(0, 0);

        if (valueBelow)
        {
            if (compactRotary && editorUsesNewTheme()
                && klangtheme::filmBase)
            {
                // Compact header knob: the value sits centred below the
                // bounds (painted unclipped into the header gap); the
                // slider keeps its full row height.
                valueArea = { r.getX(), r.getBottom() + 2, r.getWidth(),
                              designtokens::knobValueHeight };
                setPaintingIsUnclipped(true);
            }
            else
            {
                valueArea = r.removeFromBottom(
                    designtokens::knobValueHeight);
            }
        }

        if (style == MacroSixKnobStyle::Vertical)
        {
            const int verticalInsetY =
                editorUsesNewTheme() ? designtokens::knobVerticalInsetYV05
                                     : designtokens::knobVerticalInsetY;
            slider.setBounds(r.reduced(designtokens::knobVerticalInsetX,
                                       verticalInsetY));
        }
        else if (style == MacroSixKnobStyle::Rotary)
        {
            const int diameter = juce::jmin(r.getWidth(), r.getHeight());
            auto area = r;

            if (rotaryAlign == RotaryAlign::Left)
                area = r.withWidth(juce::jmax(1, diameter));
            else if (rotaryAlign == RotaryAlign::Right)
                area = r.withLeft(r.getRight() - juce::jmax(1, diameter));

            if (compactRotary)
                slider.setBounds(area);
            else
                slider.setBounds(area.reduced(designtokens::knobRotaryInsetX,
                                              designtokens::knobRotaryInsetY));

            // The caption belongs to its circle. At the row edges it starts at
            // the circle and grows inward, so it never leaves the content area.
            if (showLabel)
            {
                if (rotaryAlign == RotaryAlign::Left)
                {
                    labelArea.setLeft(area.getX());
                    label.setJustificationType(juce::Justification::centredLeft);
                }
                else if (rotaryAlign == RotaryAlign::Right)
                {
                    labelArea.setRight(area.getRight());
                    label.setJustificationType(juce::Justification::centredRight);
                }
                else
                {
                    label.setJustificationType(captionJustification);
                }
            }
        }
        else
        {
            const int horizontalInset = fullWidthTrack
                                            ? 0
                                            : designtokens::knobHorizontalInsetX;
            // Film macro rows are compact (19 px slider area); shrink the
            // vertical inset so the 16 px thumb keeps its prototype height.
            const int verticalInset =
                (klangtheme::filmBase && r.getHeight() < 30)
                    ? 1
                    : designtokens::knobHorizontalInsetY;
            r.reduce(horizontalInset, verticalInset);
            slider.setBounds(r.removeFromTop(designtokens::knobHorizontalSliderHeight));
        }

        if (centreValueVisible
            || (twoLineCaption && klangtheme::filmBase))
        {
            auto valueBounds = slider.getBounds().withSizeKeepingCentre(
                designtokens::knobCentreValueWidth,
                designtokens::knobCentreValueHeight);
            // Film: centre readout digits sit 1.5 px above the rotary circle
            // centre with the old -1 offset (the ring arc's optical centre is
            // the geometric centre, not its bounding box). Offset 0 puts the
            // digit ink centre within 0.5 px of the circle centre for both
            // 2- and 3-character readouts.
            const int centreOffset =
                klangtheme::filmBase
                    ? 0
                    : designtokens::knobCentreValueOffsetY;
            valueBounds.translate(0, centreOffset);
            centreValueLabel.setBounds(valueBounds);
        }

        label.setBounds(labelArea);
        valueLabel.setBounds(valueArea);
    }

private:
    void updateCentreValue()
    {
        if (! centreValueVisible)
            return;

        const double value = slider.getValue();
        const bool atNeutral =
            std::abs(value - centreNeutralValue)
            <= 1.0e-9 * juce::jmax(1.0, std::abs(centreNeutralValue));

        // Hidden value labels: centre readouts also disappear; only Shift or
        // a right-button drag may reveal them temporarily.
        const bool shiftDown =
            juce::ModifierKeys::getCurrentModifiers().isShiftDown();
        const bool valuesVisible = valuesEnabled || rightShowing || shiftDown;

        centreValueLabel.setVisible(centreValueVisible && valuesVisible
                                    && (! centreValueWhenNonZero
                                        || ! atNeutral));
        const auto text = slider.getTextFromValue(value);
        centreValueLabel.setText(text, juce::dontSendNotification);

        // Film centre readout (prototype): Chakra Petch SemiBold 16 px, or
        // 12.5 px for three-character values such as "-12".
        if (klangtheme::filmBase)
            centreValueLabel.setFont(klangfont::filmNumeralFont(
                text.length() >= 3
                    ? klangtheme::film::typography::valueCentreCompactScale
                    : klangtheme::film::typography::valueCentreScale,
                false));
    }

    void updateLabelText()
    {
        const auto valueText = slider.getTextFromValue(slider.getValue());
        const bool shiftDown =
            juce::ModifierKeys::getCurrentModifiers().isShiftDown();

        // Film two-line caption (PAN SPREAD): while adjusting, the value
        // replaces the caption below the knob (like every other knob) instead
        // of appearing in the centre readout.
        if (twoLineCaption && klangtheme::filmBase)
        {
            const bool showDragValue =
                rightShowing || (dragging && (valuesEnabled || shiftDown));
            const auto newText =
                showDragValue ? valueText : titleText;
            const bool textChanged = newText != label.getText();

            centreValueLabel.setVisible(false);
            label.setText(newText, juce::dontSendNotification);

            // The two-line label extends below this component's bounds (the
            // knob row is only 86 px high while the caption reaches 8 px
            // below it). When the text collapses to a one-line value, the
            // parent must invalidate the whole label area too, otherwise the
            // lower line ("SPREAD") stays behind as stale pixels.
            if (textChanged)
                if (auto* parentComponent = getParentComponent())
                    parentComponent->repaint(
                        parentComponent->getLocalArea(this,
                                                      label.getBounds()));

            if (onDragText != nullptr)
                onDragText(showDragValue ? valueText : juce::String());

            return;
        }
        const bool showValue =
            valueInLabel && !centreValueVisible
            && (rightShowing || (dragging && (valuesEnabled || shiftDown)));

        if (valueBelow)
        {
            // Film header controls (ER mix compact knob, master slider):
            // values appear while adjusting only when Value Labels are shown
            // or Shift/right-click asks for them.
            const bool showHeaderValue =
                rightShowing || (dragging && (valuesEnabled || shiftDown));

            if (compactRotary && klangtheme::filmBase)
            {
                // The compact title-bar knob is only 24 px wide; its value
                // readout is placed by the editor in a dedicated label
                // directly below the knob (centered, full width).
                valueLabel.setText({}, juce::dontSendNotification);

                if (onDragText != nullptr)
                    onDragText(showHeaderValue ? valueText : juce::String());
            }
            else
            {
                valueLabel.setText(showHeaderValue ? valueText : juce::String(),
                                   juce::dontSendNotification);
            }
        }

        if (showValue)
        {
            label.setText(valueText, juce::dontSendNotification);

            if (onDragText != nullptr
                && ! (compactRotary && klangtheme::filmBase))
                onDragText(valueText);
        }
        else
        {
            label.setText(titleText, juce::dontSendNotification);

            if (onDragText != nullptr
                && ! (compactRotary && klangtheme::filmBase))
                onDragText({});
        }
    }

    juce::Label label;
    juce::Label valueLabel;
    juce::Label centreValueLabel;
    MacroSixSlider slider;
    MacroSixKnobStyle style;
    juce::String titleText;
    juce::String knobParameterId;
    bool labelBelow = false;
    bool compactRotary = false;
    bool twoLineCaption = false;
    bool valueInLabel = false;
    bool forceDragValue = false;
    bool valueBelow = false;
    bool fullWidthTrack = false;
    bool valuesEnabled = true;
    bool dragging = false;
    bool rightShowing = false;
    bool showLabel = true;
    bool centreValueVisible = false;
    bool centreValueDimmed = false;
    bool centreValueWhenNonZero = false;
    double centreNeutralValue = 0.0;
    double lastSliderValue = 0.0;
    RotaryAlign rotaryAlign = RotaryAlign::Centre;
    juce::Justification captionJustification = juce::Justification::centred;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
};

class ModelComboBox : public juce::ComboBox
{
public:
    ModelComboBox()
    {
        interaction::declare(*this, interaction::Cursor::Hand,
                             interaction::Hover::None);
    }

    void lookAndFeelChanged() override
    {
        juce::ComboBox::lookAndFeelChanged();
        interaction::setHandCursorRecursive(*this);
    }

    // Keyboard operation like the preset combo: Up/Left and Down/Right step
    // through the enabled items (wrapping around, skipping separators, empty
    // slots and filtered-out entries); a change notification updates the
    // attached parameter, so the closed dropdown works without opening it.
    bool keyPressed (const juce::KeyPress& key) override
    {
        const auto k = key.getKeyCode();
        if (k == juce::KeyPress::upKey || k == juce::KeyPress::leftKey)
            return stepItemByKey (-1);
        if (k == juce::KeyPress::downKey || k == juce::KeyPress::rightKey)
            return stepItemByKey (1);
        if (k == juce::KeyPress::homeKey)
            return selectEdgeItem (false);
        if (k == juce::KeyPress::endKey)
            return selectEdgeItem (true);
        if (k == juce::KeyPress::returnKey)
            return juce::ComboBox::keyPressed (key);
        // Space is deliberately not consumed: it must reach the DAW (e.g.
        // transport play/stop) instead of reopening the dropdown.
        return juce::ComboBox::keyPressed (key);
    }

    using ModelItemFactory =
        std::function<std::unique_ptr<juce::PopupMenu::CustomComponent>(int index,
                                                                       float scale)>;

    // When set, the combo opens an external browser overlay instead of the
    // native popup. Same pattern as PresetComboBox: swallow the base mouse
    // handling so JUCE's private "menu active" flag cannot close the overlay.
    std::function<void()> onShowPopup;

    // Optional keyboard stepping for the closed combo. When set, arrow keys
    // and Home/End use the same displayed order as the custom popup instead of
    // the combo's raw item order.
    std::function<void(int)> onStepByKey;
    std::function<void(bool)> onSelectEdgeByKey;

    // Editor installs this once; every ModelComboBox with a known parameter
    // then opens the shared in-editor list overlay, so the CRT effect applies.
    inline static std::function<void(ModelComboBox&)> globalPopupHook;
    inline static void* globalHookOwner = nullptr;
    juce::String parameterId;

    bool hasGlobalHook() const
    {
        return globalPopupHook != nullptr && parameterId.isNotEmpty();
    }

    void showPopup() override
    {
        if (onShowPopup != nullptr)
        {
            onShowPopup();
            return;
        }

        if (hasGlobalHook())
        {
            globalPopupHook(*this);
            return;
        }

        if (!useModelDescriptions || modelItemFactory == nullptr)
        {
            juce::ComboBox::showPopup();
            return;
        }

        juce::PopupMenu menu;
        menu.setLookAndFeel(&editorLookAndFeel());
        const float scale = juce::jmax(1.0f, popupScale);
        const int count = getNumItems();

        for (int i = 0; i < count; ++i)
        {
            if (itemFilter && ! itemFilter(i))
                continue;

            if (auto item = modelItemFactory(i, scale))
            {
                // Same behaviour as the standard combo popups: the selected
                // entry carries a tick on the left.
                item->getProperties().set("ticked", (i + 1) == getSelectedId());
                menu.addCustomItem(i + 1, std::move(item));
            }
            else
                menu.addItem(i + 1, getItemText(i));
        }

        juce::Component::SafePointer<ModelComboBox> safeThis(this);

        auto options = juce::PopupMenu::Options()
                           .withTargetComponent(this)
                           .withMaximumNumColumns(1)
                           .withInitiallySelectedItem(getSelectedId())
                           .withStandardItemHeight(juce::roundToInt(34.0f * scale));

        if (popupMinimumWidth > 0.0f)
            options = options.withMinimumWidth(
                juce::roundToInt(popupMinimumWidth * scale));

        menu.showMenuAsync(
            options,
            [safeThis](int result)
            {
                if (safeThis != nullptr)
                {
                    // The base class sets menuActive before calling showPopup();
                    // reset it here, otherwise the combo cannot be reopened.
                    safeThis->hidePopup();

                    if (result > 0)
                        safeThis->setSelectedId(result, juce::sendNotificationSync);
                }
            });
    }

    // Film theme: every dropdown draws the same flanking hover triangles
    // (see drawComboBox in KlangLookAndFeel) and steps on click. Title and
    // value hit geometry is computed here with the same font/layout helpers
    // as the LookAndFeel paint code.
    void mouseEnter(const juce::MouseEvent&) override { repaint(); }
    void mouseExit(const juce::MouseEvent&) override { repaint(); }

    bool filmTitleDropdown() const
    {
        return klangtheme::filmBase
               && (bool) getProperties().getWithDefault("filmTitleDropdown",
                                                        false);
    }

    bool filmTitleValue() const
    {
        return klangtheme::filmBase
               && (bool) getProperties().getWithDefault("filmTitleValue",
                                                        false);
    }

    bool filmValueDropdown() const
    {
        return klangtheme::filmBase && ! filmTitleDropdown()
               && ! filmTitleValue()
               && ! (bool) getProperties().getWithDefault("filmPreset", false);
    }

    // Closed Film model title: short Braids codes are prefixed with
    // "Model: " (painted uppercase); the open list shows the bare names.
    juce::String filmDisplayText() const
    {
        const auto text = getText();

        if (! filmTitleValue())
            return text;

        return klangtheme::film::modelField::title(
            text,
            (bool) getProperties().getWithDefault("filmModelPrefix", false));
    }

    // Computes the film title-row text geometry in local coordinates:
    // filmTitleDropdown = left-aligned at x = 16, filmTitleValue =
    // right-aligned ending 16 px from the right edge.
    void filmTextRange(float& textX, float& textEnd) const
    {
        const auto font = klangfont::filmLabelFont(
            klangtheme::film::typography::panelTitleScale, true,
            klangtheme::film::typography::trackingTitle);
        const float textW = juce::GlyphArrangement::getStringWidth(
            font, filmDisplayText().toUpperCase());

        if ((bool) getProperties().getWithDefault("filmTitleValue", false))
        {
            textEnd = (float) getWidth()
                      - (float) klangtheme::film::listLayout::titleTextInset;
            textX = textEnd - textW;
        }
        else
        {
            textX = (float) klangtheme::film::listLayout::titleTextInset;
            textEnd = textX + textW;
        }
    }

    // Same fitted text span as drawComboBox's value branch, so hit zones
    // match the drawn text (including narrow mod-matrix cells).
    void filmValueTextRange(float& textX, float& textEnd) const
    {
        const bool semiBold = (bool) getProperties().getWithDefault(
            "filmValueSemiBold", false);
        const auto font = klangfont::filmLabelFont(
            klangtheme::film::typography::minTextScale, semiBold,
            klangtheme::film::typography::trackingValue);
        const float leftInset = (float) (int) getProperties().getWithDefault(
            "filmTextLeftInset", 0);
        auto text = getText();

        if ((bool) getProperties().getWithDefault(
                "filmValueUpperCase", false))
            text = text.toUpperCase();

        const bool rightAlign = (bool) getProperties().getWithDefault(
            "filmValueRightAlign", false);
        const auto glyphs = klangtheme::film::dropdown::layoutValueText(
            font, text, getLocalBounds().toFloat(), leftInset, rightAlign,
            (bool) getProperties().getWithDefault("filmValueNoCondense", false)
                ? 1.0f
                : klangtheme::film::dropdown::valueTextMinScale);
        const auto ink = glyphs.getBoundingBox(0, glyphs.getNumGlyphs(), true);
        textX = ink.getX();
        textEnd = ink.getRight();
    }

    bool filmTitleControl() const
    {
        return filmTitleDropdown() || filmTitleValue();
    }

    void mouseDown(const juce::MouseEvent& e) override
    {
        if (klangtheme::filmBase)
        {
            const float x = (float) e.x;

            if (filmTitleControl())
            {
                float textX = 0.0f, textEnd = 0.0f;
                filmTextRange(textX, textEnd);
                const int direction =
                    klangtheme::film::arrow::hitDirection(textX, textEnd, x);

                if (direction != 0)
                {
                    filmStepPending = direction;
                    return;
                }

                // Prototype title dropdown: up to two entries toggle
                // directly; three or more open the list. Title values
                // (model) always open their list on text click.
                if (filmTitleDropdown() && getNumItems() <= 2)
                {
                    filmStepPending = 2; // cycle marker
                    return;
                }
            }
            else if (filmValueDropdown() && getNumItems() > 1)
            {
                float textX = 0.0f, textEnd = 0.0f;
                filmValueTextRange(textX, textEnd);
                const float leftArrowShift = (float)
                    getProperties().getWithDefault("filmLeftArrowShift", 0.0f);
                const int direction =
                    klangtheme::film::arrow::hitDirectionWithLeftArrow(
                        textX, textEnd, x, leftArrowShift);

                if (direction != 0)
                {
                    filmStepPending = direction;
                    return;
                }

                if (getNumItems() <= 2)
                {
                    filmStepPending = 2; // toggle marker
                    return;
                }
            }
        }

        if (onShowPopup == nullptr && ! hasGlobalHook())
            juce::ComboBox::mouseDown(e);
    }

    void mouseUp(const juce::MouseEvent& e) override
    {
        if (filmStepPending != 0)
        {
            const int pending = filmStepPending;
            filmStepPending = 0;
            stepItemByKey(pending == 2 ? 1 : pending);
            repaint();
            return;
        }

        if (onShowPopup != nullptr)
        {
            onShowPopup();
            return;
        }

        if (hasGlobalHook())
        {
            globalPopupHook(*this);
            return;
        }

        juce::ComboBox::mouseUp(e);
    }

    int filmStepPending = 0;

    void setModelItemFactory(ModelItemFactory factory)
    {
        modelItemFactory = std::move(factory);
    }

    // Optional filter so the popup can show only one engine's models while the
    // ComboBox still owns the full 63-entry parameter list.
    std::function<bool(int)> itemFilter;

    bool useModelDescriptions = false;
    float popupScale = 1.0f;
    float popupMinimumWidth = 0.0f;

private:
    bool acceptsKeyboardItem (int index) const
    {
        if (index < 0 || index >= getNumItems())
            return false;
        if (itemFilter && ! itemFilter (index))
            return false;
        const int itemId = getItemId (index);
        return itemId != 0 && isItemEnabled (itemId);
    }

    bool stepItemByKey (int delta)
    {
        if (onStepByKey != nullptr)
        {
            onStepByKey (delta);
            return true;
        }

        const int count = getNumItems();
        if (count <= 0)
            return false;

        int index = getSelectedItemIndex();
        if (index < 0)
            index = delta > 0 ? -1 : count;

        for (int n = 0; n < count; ++n)
        {
            index += delta;
            if (index < 0)
                index = count - 1;
            else if (index >= count)
                index = 0;

            if (acceptsKeyboardItem (index))
            {
                setSelectedItemIndex (index, juce::sendNotificationSync);
                return true;
            }
        }
        return false;
    }

    bool selectEdgeItem (bool last)
    {
        if (onSelectEdgeByKey != nullptr)
        {
            onSelectEdgeByKey (last);
            return true;
        }

        const int count = getNumItems();
        for (int n = 0; n < count; ++n)
        {
            const int index = last ? count - 1 - n : n;
            if (acceptsKeyboardItem (index))
            {
                setSelectedItemIndex (index, juce::sendNotificationSync);
                return true;
            }
        }
        return false;
    }

    ModelItemFactory modelItemFactory;
};

// Case-insensitive alphabetical ordering with numeric runs compared as
// numbers (6 dB before 12 dB, LFO 2 before LFO 10).
inline int compareChoiceLabels(const juce::String& a, const juce::String& b)
{
    int i = 0;
    int j = 0;

    while (i < a.length() && j < b.length())
    {
        const auto ca = a[i];
        const auto cb = b[j];

        if (juce::CharacterFunctions::isDigit(ca)
            && juce::CharacterFunctions::isDigit(cb))
        {
            int ia = i;
            int jb = j;

            while (ia < a.length() && juce::CharacterFunctions::isDigit(a[ia]))
                ++ia;

            while (jb < b.length() && juce::CharacterFunctions::isDigit(b[jb]))
                ++jb;

            const auto na = a.substring(i, ia).getLargeIntValue();
            const auto nb = b.substring(j, jb).getLargeIntValue();

            if (na != nb)
                return na < nb ? -1 : 1;

            i = ia;
            j = jb;
        }
        else
        {
            const auto la = juce::CharacterFunctions::toLowerCase(ca);
            const auto lb = juce::CharacterFunctions::toLowerCase(cb);

            if (la != lb)
                return la < lb ? -1 : 1;

            ++i;
            ++j;
        }
    }

    if (i < a.length())
        return 1;

    if (j < b.length())
        return -1;

    return 0;
}

class MacroSixChoice : public juce::Component
{
public:
    MacroSixChoice(juce::AudioProcessorValueTreeState& stateIn, const juce::String& paramID,
                   const juce::String& labelText)
        : state(stateIn), paramId(paramID)
    {
        box.parameterId = paramID;

        // Film: value texts of the filter subtype dropdowns and the three
        // envelope mode dropdowns always read uppercase.
        if (paramID == "filterSubtype" || paramID == "ladderSubtype"
            || paramID == "obxd2Subtype" || paramID == "obxd4Subtype"
            || paramID == "diodeSubtype" || paramID == "xpanderSubtype"
            || paramID == "cascadeLpSubtype" || paramID == "cascadeSubtype"
            || paramID == "envMode" || paramID == "auxEnvMode"
            || paramID == "ampEnvMode")
            box.getProperties().set("filmValueUpperCase", true);

        // Film: env-mode rows are right-aligned; the section builder adds
        // right arrow room so the value ends flush with the content edge.
        // The value text is SemiBold while the left label uses Regular.
        if (paramID == "envMode" || paramID == "auxEnvMode"
            || paramID == "ampEnvMode")
        {
            getProperties().set("filmValueRightAlign", true);
            box.getProperties().set("filmValueSemiBold", true);
        }
        label.setText(labelText.toUpperCase(), juce::dontSendNotification);
        label.setJustificationType(juce::Justification::centredLeft);
        styleCaptionLabel(label);
        addAndMakeVisible(label);

        box.setColour(juce::ComboBox::backgroundColourId, control);
        box.setColour(juce::ComboBox::textColourId, text);
        box.setColour(juce::ComboBox::outlineColourId, outline);
        box.setColour(juce::ComboBox::arrowColourId, accent);
        box.setLookAndFeel(&editorLookAndFeel());

        // Film title-row dropdowns: filter type sits in the section header
        // (filmTitleDropdown), the oscillator model on the right of the OSC
        // header (filmTitleValue). Both are drawn by the LookAndFeel.
        if (paramID == "filterType")
            box.getProperties().set("filmTitleDropdown", true);
        else if (paramID == "shape" || paramID == "lfoShape"
                 || paramID == "lfo2Shape" || paramID == "lfo3Shape")
            box.getProperties().set("filmTitleValue", true);

        if (auto* choice =
                dynamic_cast<juce::AudioParameterChoice*>(state.getParameter(paramID)))
        {
            choices = choice->choices;
            box.addItemList(choices, 1);
        }

        for (auto* button : { &prevButton, &nextButton })
        {
            button->setColour(juce::TextButton::buttonColourId, control);
            button->setColour(juce::TextButton::buttonOnColourId, accent);
            button->setColour(juce::TextButton::textColourOffId, text);
            button->setColour(juce::TextButton::textColourOnId, background);
            button->setLookAndFeel(&editorLookAndFeel());
            button->setVisible(false);
            button->getProperties().set("filmHeaderButton", true);
            interaction::declare(*button, interaction::Cursor::Hand,
                                 interaction::Hover::None);
            addChildComponent(*button);
        }

        prevButton.getProperties().set("filmArrow", -1);
        nextButton.getProperties().set("filmArrow", 1);

        prevButton.onClick = [this]
        {
            if (stepCallback != nullptr)
                stepCallback (-1);
        };

        nextButton.onClick = [this]
        {
            if (stepCallback != nullptr)
                stepCallback (1);
        };

        addMouseListener(this, true);

        addAndMakeVisible(box);
        attachment =
            std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(
                state, paramID, box);
    }

    // Shows the items alphabetically while keeping the parameter indices. The
    // standard combo attachment works with item indices, so it is replaced by
    // a ParameterAttachment that maps the sorted positions back to the
    // parameter values.
    void setSortedItems(bool shouldSort)
    {
        if (! shouldSort || choices.isEmpty())
            return;

        auto* ranged =
            dynamic_cast<juce::RangedAudioParameter*>(state.getParameter(paramId));

        if (ranged == nullptr)
            return;

        std::vector<int> order((size_t) choices.size());
        std::iota(order.begin(), order.end(), 0);
        std::sort(order.begin(), order.end(), [this](int a, int b)
        {
            return compareChoiceLabels(choices[a], choices[b]) < 0;
        });

        displayToParam = order;
        attachment.reset();
        box.clear(juce::dontSendNotification);

        for (int paramIndex : order)
            box.addItem(choices[paramIndex], paramIndex + 1);

        sortedAttachment = std::make_unique<juce::ParameterAttachment>(
            *ranged,
            [this](float newValue)
            {
                const int count = (int) displayToParam.size();

                if (count <= 0)
                    return;

                const int paramIndex =
                    juce::jlimit(0, count - 1, juce::roundToInt(newValue));
                const auto it =
                    std::find(displayToParam.begin(), displayToParam.end(), paramIndex);

                box.setSelectedItemIndex(it == displayToParam.end()
                                             ? 0
                                             : (int)(it - displayToParam.begin()),
                                         juce::dontSendNotification);
            },
            state.undoManager);

        box.onChange = [this, ranged]
        {
            const int itemIndex = box.getSelectedItemIndex();

            if (! juce::isPositiveAndBelow(itemIndex, (int) displayToParam.size()))
                return;

            const int count = (int) displayToParam.size();
            const int paramIndex = displayToParam[(size_t) itemIndex];
            ranged->setValueNotifyingHost(
                (float) paramIndex / (float) juce::jmax(1, count - 1));
        };

        sortedAttachment->sendInitialUpdate();
    }

    // Steps through the sorted display order for choices whose < / > buttons
    // should cycle exactly like the opened dropdown (for example LFO Shape).
    void stepDisplayedItem(int delta)
    {
        const int count = box.getNumItems();

        if (count <= 0)
            return;

        int index = box.getSelectedItemIndex();

        if (index < 0)
            index = delta > 0 ? -1 : count;

        index = ((index + delta) % count + count) % count;
        box.setSelectedItemIndex(index, juce::sendNotificationSync);
    }

    void resized() override
    {
        // Film title-row dropdowns fill their header bounds; the caption and
        // the square step buttons are replaced by hover triangles drawn by
        // the LookAndFeel (prototype layout).
        const bool filmTitle =
            klangtheme::filmBase
            && ((bool) box.getProperties().getWithDefault(
                    "filmTitleDropdown", false)
                || (bool) box.getProperties().getWithDefault(
                       "filmTitleValue", false));

        if (filmTitle)
        {
            label.setVisible(false);
            prevButton.setVisible(false);
            nextButton.setVisible(false);
            box.setBounds(getLocalBounds());
            return;
        }

        // Film env-mode rows: label on the left, dropdown on the right on the
        // same 28 px line (like the early-reflections dropdown), with the
        // measured label width so nothing overlaps.
        if (klangtheme::filmBase && showLabel
            && (paramId == "envMode" || paramId == "auxEnvMode"
                || paramId == "ampEnvMode"))
        {
            prevButton.setVisible(false);
            nextButton.setVisible(false);

            const auto filmFont = klangfont::filmLabelFont(
                klangtheme::film::typography::labelScale, false,
                klangtheme::film::typography::trackingLabel);
            label.setFont(filmFont);
            label.setBorderSize(juce::BorderSize<int>(0));
            label.setJustificationType(juce::Justification::centredLeft);

            const int bleed = (int) getProperties().getWithDefault(
                "filmLeftBleed", 0);
            const auto r = getLocalBounds();
            const int contentX = r.getX() + bleed;
            const int labelW = juce::roundToInt(
                juce::GlyphArrangement::getStringWidth(
                    filmFont, label.getText().toUpperCase()));
            constexpr int labelGap = 10;
            const int boxX = contentX + labelW + labelGap;

            label.setBounds(contentX, r.getY(), labelW, r.getHeight());
            box.getProperties().set("filmTextLeftInset", 14);
            box.getProperties().set("filmValueRightAlign", true);
            box.setBounds(boxX, r.getY(),
                          juce::jmax(1, r.getRight() - boxX), r.getHeight());
            return;
        }

        if (klangtheme::filmBase)
        {
            // Film value/panel dropdowns: the combo spans the full row
            // including the left arrow room (the section builder widens the
            // component left by that amount, see filmLeftBleed). Caption and
            // value text stay flush with the section content edge; hover
            // triangles flank the text and are hit-tested inside the combo.
            prevButton.setVisible(false);
            nextButton.setVisible(false);
            label.setVisible(showLabel);
            label.setBorderSize(juce::BorderSize<int>(0));

            const int bleed = (int) getProperties().getWithDefault(
                "filmLeftBleed", 0);
            auto r = getLocalBounds();

            if (showLabel)
            {
                const int labelH =
                    compact ? designtokens::choiceLabelHeightCompact
                            : designtokens::choiceLabelHeight;
                label.setBounds(r.getX() + bleed, r.getY(),
                                r.getWidth() - bleed, labelH);
                r.removeFromTop(labelH);
            }

            const int boxH =
                compact ? designtokens::choiceBoxHeightCompact
                        : designtokens::choiceBoxHeight;
            box.getProperties().set("filmTextLeftInset", bleed);
            box.setBounds(r.getX(), r.getY(), r.getWidth(), boxH);

            return;
        }

        label.setVisible(showLabel);
        updateStepButtonVisibility();

        auto r = getLocalBounds();

        if (showLabel)
        {
            if (compact)
                label.setBounds(r.removeFromTop(designtokens::choiceLabelHeightCompact));
            else
                label.setBounds(r.removeFromTop(designtokens::choiceLabelHeight));
        }

        if (compact)
            box.setBounds(r.removeFromTop(designtokens::choiceBoxHeightCompact));
        else
            box.setBounds(r.removeFromTop(designtokens::choiceBoxHeight));

        if (stepCallback != nullptr)
        {
            auto row = getLocalBounds();

            if (showLabel)
            {
                if (compact)
                    row.removeFromTop(designtokens::choiceLabelHeightCompact);
                else
                    row.removeFromTop(designtokens::choiceLabelHeight);
            }

            row = row.removeFromTop(compact ? designtokens::choiceBoxHeightCompact
                                            : designtokens::choiceBoxHeight);
            nextButton.setBounds(row.removeFromRight(26));
            row.removeFromRight(2);
            prevButton.setBounds(row.removeFromRight(26));
            row.removeFromRight(5);
            box.setBounds(row);
        }
    }

    void setPopupScale(float scale) { box.popupScale = scale; }
    void setCompact(bool shouldBeCompact) { compact = shouldBeCompact; }
    void setOnShowPopup(std::function<void()> callback)
    {
        onShowPopup = std::move(callback);

        if (onShowPopup != nullptr)
            box.onShowPopup = [this]
            {
                if (onShowPopup != nullptr)
                    onShowPopup();
            };
        else
            box.onShowPopup = nullptr;
    }

    // Film panel dropdowns draw their hover triangles inside the combo itself;
    // the external step buttons belong to the other looks only.
    void updateStepButtonVisibility()
    {
        if (klangtheme::filmBase)
        {
            prevButton.setVisible(false);
            nextButton.setVisible(false);
            return;
        }

        const bool show = stepCallback != nullptr;
        prevButton.setVisible(show);
        nextButton.setVisible(show);
    }

    void mouseEnter(const juce::MouseEvent&) override
    {
        if (klangtheme::filmBase)
            return;

        hovered = true;
        updateStepButtonVisibility();
    }

    void mouseMove(const juce::MouseEvent&) override
    {
        if (klangtheme::filmBase)
            return;

        updateStepButtonVisibility();
    }

    void mouseExit(const juce::MouseEvent&) override
    {
        if (klangtheme::filmBase)
            return;

        // Re-check after the event settles: exit events also fire when
        // moving between children, and a stuck hover flag must not keep
        // the arrows visible after the pointer has left.
        juce::Component::SafePointer<MacroSixChoice> safeThis(this);
        juce::Timer::callAfterDelay(1, [safeThis]
        {
            if (safeThis != nullptr)
            {
                safeThis->hovered = false;
                safeThis->updateStepButtonVisibility();
            }
        });
    }

    void setStepCallback(std::function<void(int)> callback)
    {
        stepCallback = std::move(callback);

        if (stepCallback != nullptr)
            box.onStepByKey = [this](int delta)
            {
                if (stepCallback != nullptr)
                    stepCallback(delta);
            };
        else
            box.onStepByKey = nullptr;

        updateStepButtonVisibility();
        resized();
    }

    // Keyboard-only hooks for choices whose closed-combo arrow keys need a
    // different order than the combo's item list (model menu, filter menu).
    void setKeyStepCallback(std::function<void(int)> callback)
    {
        box.onStepByKey = std::move(callback);
    }

    void setKeyEdgeCallback(std::function<void(bool)> callback)
    {
        box.onSelectEdgeByKey = std::move(callback);
    }

    // Hover arrow-key operation: the whole choice (caption and bleed area
    // included) steps the inner dropdown through its existing key handler,
    // so sorted/display orders and popup rules stay identical.
    bool canStepWithArrowKeys() const
    {
        return isEnabled() && box.isEnabled() && box.isVisible()
               && box.getNumItems() > 0;
    }

    bool arrowStepByKey(const juce::KeyPress& key)
    {
        if (! canStepWithArrowKeys())
            return false;

        return box.keyPressed(key);
    }

    juce::Component& comboBox() { return box; }
    juce::Component& previousStepButton() { return prevButton; }
    juce::Component& nextStepButton() { return nextButton; }
    void setLabelVisible(bool shouldBeVisible)
    {
        showLabel = shouldBeVisible;
        label.setVisible(shouldBeVisible);
        resized();
    }
    void setModelDescriptions(bool shouldUse) { box.useModelDescriptions = shouldUse; }
    void setModelPopupWidth(float width) { box.popupMinimumWidth = width; }
    void setModelItemFactory(ModelComboBox::ModelItemFactory factory)
    {
        box.setModelItemFactory(std::move(factory));
    }
    void setModelFilter(std::function<bool(int)> filter)
    {
        box.itemFilter = std::move(filter);
    }

private:
    juce::AudioProcessorValueTreeState& state;
    juce::Label label;
    ModelComboBox box;
    juce::StringArray choices;
    juce::String paramId;
    std::vector<int> displayToParam;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> attachment;
    std::unique_ptr<juce::ParameterAttachment> sortedAttachment;
    juce::TextButton prevButton { "<" }, nextButton { ">" };
    std::function<void(int)> stepCallback;
    std::function<void()> onShowPopup;
    bool compact = false;
    bool showLabel = true;
    bool hovered = false;
};

class MacroSixToggle : public juce::Component
{
public:
    MacroSixToggle(juce::AudioProcessorValueTreeState& state,
                   const juce::String& paramID, const juce::String& labelText)
    {
        label.setText(labelText, juce::dontSendNotification);
        label.setJustificationType(juce::Justification::centredLeft);
        styleCaptionLabel(label);
        addAndMakeVisible(label);

        interaction::declare(*this, interaction::Cursor::Hand, interaction::Hover::None);

        if (auto* choice =
                dynamic_cast<juce::AudioParameterChoice*>(state.getParameter(paramID)))
        {
            choiceParam = choice;
            numChoices = juce::jmax(2, choice->choices.size());

            attachment = std::make_unique<juce::ParameterAttachment>(
                *choice,
                [this](float value)
                {
                    // ParameterAttachment delivers the denormalised value.
                    currentIndex =
                        juce::jlimit(0, numChoices - 1, juce::roundToInt(value));
                    repaint();
                },
                nullptr);

            attachment->sendInitialUpdate();
        }
    }

    void resized() override
    {
        auto r = getLocalBounds();
        const int switchWidth = juce::jmin(
            designtokens::toggleSwitchMaxWidth,
            juce::roundToInt((float)r.getWidth()
                             * designtokens::toggleSwitchWidthRatio));
        auto switchArea = showLabel ? r.removeFromRight(switchWidth) : r;
        label.setBounds(r.withTrimmedRight(designtokens::toggleLabelRightTrim));
        switchBounds = showLabel
                           ? switchArea.withSizeKeepingCentre(
                                 switchArea.getWidth(),
                                 designtokens::toggleSwitchHeight)
                           : switchArea;
    }

    void mouseExit(const juce::MouseEvent&) override
    {
        if (hovered)
        {
            hovered = false;
            repaint();
        }
    }

    // Hides the caption and lets the switch use the whole component.
    void setLabelVisible(bool shouldBeVisible)
    {
        showLabel = shouldBeVisible;
        label.setVisible(shouldBeVisible);
        resized();
    }

    void paint(juce::Graphics& g) override
    {
        if (numChoices < 2)
            return;

        auto bounds = switchBounds;

if (editorUsesNewTheme() && klangtheme::filmBase) {
        const auto r = bounds.toFloat();
        if (r.getWidth() <= 1.0f || r.getHeight() <= 1.0f)
            return;

        const int count = juce::jlimit(2, 4, numChoices);
        const auto filmLabel = [this](int index)
        {
            auto label = choiceName(index).toUpperCase();
            // Compact Film toggle labels: RETRIG reads clearly without
            // squeezing the neighbouring cell.
            if (label == "RETRIGGER")
                label = "RETRIG";
            return label;
        };
        const auto measureFont = klangfont::filmLabelFont(
            klangtheme::film::typography::minTextScale, true,
            klangtheme::film::typography::trackingValue);
        float textWidths[4] = {};
        float totalTextW = 0.0f;
        for (int i = 0; i < count; ++i)
        {
            textWidths[i] = juce::GlyphArrangement::getStringWidth(
                measureFont, filmLabel(i).toUpperCase());
            totalTextW += textWidths[i];
        }
        const bool equalSecond =
            count == 2
            && (bool) getProperties().getWithDefault("filmEqualSecondCell",
                                                      false);
        const bool splitEven =
            count == 2
            && (bool) getProperties().getWithDefault("filmSplitEven", false);
        float cellWidths[4] = {};
        if (splitEven)
        {
            // Exact 50/50 split (centreline in the middle of the control).
            cellWidths[0] = r.getWidth() * 0.5f;
            cellWidths[1] = r.getWidth() - cellWidths[0];
        }
        else if (equalSecond)
        {
            // Same right-hand label across different toggle widths (e.g.
            // FREE|RETRIG and CURRENT|RETRIG) gets the same cell width; the
            // left cell absorbs the remaining group width.
            const float secondW = juce::jlimit(
                1.0f, juce::jmax(1.0f, r.getWidth() - 1.0f),
                textWidths[1] + 16.0f);
            cellWidths[0] = juce::jmax(1.0f, r.getWidth() - secondW);
            cellWidths[1] = secondW;
        }
        else
        {
            const float extraPerCell =
                juce::jmax(0.0f,
                           (r.getWidth() - totalTextW) / (float) count);
            float used = 0.0f;
            for (int i = 0; i < count; ++i)
            {
                cellWidths[i] =
                    i == count - 1
                        ? juce::jmax(1.0f, r.getWidth() - used)
                        : textWidths[i] + extraPerCell;
                used += cellWidths[i];
            }
        }
        float cellX = r.getX();

        for (int i = 0; i < count; ++i)
        {
            const float cellW = cellWidths[i];
            const auto cell = juce::Rectangle<float>(
                cellX, r.getY(), cellW, r.getHeight());
            cellX += cellW;
            const bool active = i == currentIndex;
            klangtheme::paintFilmSegmentedCell(
                g, cell, active, hovered, false, i, count, false,
                isEnabled());
            g.setFont(klangfont::filmLabelFont(
                klangtheme::film::typography::minTextScale, active,
                klangtheme::film::typography::trackingValue));
            g.setColour(active ? klangtheme::segmented::activeText
                               : klangtheme::segmented::inactiveText);
            g.drawFittedText(filmLabel(i),
                             cell.toNearestInt().reduced(1, 0),
                             juce::Justification::centred, 1, 0.7f);
        }
        return;
    }

if (editorUsesNewTheme()) {
        const auto r = bounds.toFloat();

        if (r.getWidth() <= 1.0f || r.getHeight() <= 1.0f)
            return;

        const bool second = currentIndex > 0;
        const auto toggleHeight =
            juce::jmin(designtokens::typography::toggleMax,
                       (float)getHeight() * designtokens::typography::heightRatio);
        const auto normalFont = juce::Font(klangfont::options(toggleHeight));
        const auto boldFont =
            juce::Font(klangfont::options(toggleHeight, juce::Font::bold));

        {
            juce::Graphics::ScopedSaveState ss(g);
            juce::Path clip;
            clip.addRoundedRectangle(r, klangtheme::geometry::radiusControl);
            g.reduceClipRegion(clip);

            g.setColour(klangtheme::buttonFill());
            g.fillRect(r);

            const float cellW = r.getWidth() * 0.5f;

            for (int i = 0; i < 2; ++i)
            {
                const auto cell = juce::Rectangle<float>(
                    r.getX() + (float) i * cellW, r.getY(), cellW, r.getHeight());
                const bool active = (i == 1) == second;

                if (active)
                {
                    g.setColour(klangtheme::buttonActiveFill());
                    g.fillRect(cell);
                    g.setColour(klangtheme::segmented::activeBorder);
                    g.drawRect(cell.reduced(0.5f), klangtheme::geometry::strokeHairline);
                    g.setColour(klangtheme::color::border::bevelTop);
                    g.drawHorizontalLine((int) std::round(cell.getY()) + 1,
                                         cell.getX() + 1.0f,
                                         cell.getRight() - 1.0f);
                }

                if (i > 0)
                {
                    g.setColour(klangtheme::color::border::hairline);
                    g.drawVerticalLine((int) std::round(cell.getX()),
                                       r.getY(), r.getBottom());
                }

                g.setFont(active ? boldFont : normalFont);
                g.setColour(active ? klangtheme::segmented::activeText
                                   : klangtheme::segmented::inactiveText);
                g.drawFittedText(choiceName(i), cell.toNearestInt(),
                                 juce::Justification::centred, 1, 0.8f);
            }

            g.setColour(klangtheme::color::border::hairline);
            g.drawRoundedRectangle(r.reduced(0.5f),
                                   klangtheme::geometry::radiusControl,
                                   klangtheme::geometry::strokeHairline);
        }
} else {
        g.setColour(outline);
        g.drawRect(bounds, 1);

        const bool second = currentIndex > 0;
        const int midX = bounds.getX() + bounds.getWidth() / 2;
        auto left = bounds.withRight(midX).reduced(1, 0);
        auto right = bounds.withLeft(midX + 1).reduced(1, 0);

        g.setColour(outline);
        g.drawVerticalLine(midX, (float)bounds.getY(), (float)bounds.getBottom());

        // Restrained toggle: active side is set in bold and marked with a 2px
        // underline instead of a filled block.
        const auto toggleHeight =
            juce::jmin(designtokens::typography::toggleMax,
                       (float)getHeight() * designtokens::typography::heightRatio);
        const auto normalFont = juce::Font(klangfont::options(toggleHeight));
        const auto boldFont =
            juce::Font(klangfont::options(toggleHeight, juce::Font::bold));

        auto drawSide = [&](const juce::String& labelText,
                            juce::Rectangle<int> area, bool active)
        {
            const auto& font = active ? boldFont : normalFont;
            g.setFont(font);
            g.setColour(active ? polytheme::text : dimText);
            g.drawFittedText(labelText, area, juce::Justification::centred, 1, 0.8f);

            if (active)
            {
                const float width =
                    juce::GlyphArrangement::getStringWidth(font, labelText);
                const float centreX = (float)area.getCentreX();
                const float underlineY = (float)area.getBottom() - 5.0f;

                g.fillRect(juce::Rectangle<float>(
                    centreX - width * 0.5f, underlineY, width, 2.0f));
            }
        };

        drawSide(choiceName(0), left, !second);
        drawSide(choiceName(1), right, second);
}
    }

    void mouseEnter(const juce::MouseEvent&) override
    {
        if (! hovered)
        {
            hovered = true;
            repaint();
        }
    }

    void mouseDown(const juce::MouseEvent& e) override
    {
        if (attachment == nullptr || choiceParam == nullptr
            || !switchBounds.contains(e.getPosition()))
            return;

        if (onUserEditStart != nullptr)
            onUserEditStart();
        const int next = currentIndex > 0 ? 0 : 1;
        attachment->setValueAsCompleteGesture((float)next);
    }

    // Called before a local click toggles the state. Used by SCHLAG to leave
    // Morph mode before the first user parameter edit.
    std::function<void()> onUserEditStart;

    // Hover arrow-key operation: any arrow key steps the choice (up/left
    // previous, down/right next, wrapping; with two choices this toggles).
    bool canStepWithArrowKeys() const
    {
        return isEnabled() && attachment != nullptr && choiceParam != nullptr
               && numChoices >= 2;
    }

    bool arrowStep(int delta)
    {
        if (! canStepWithArrowKeys() || delta == 0)
            return false;

        const int count = numChoices;
        const int start = juce::jlimit(0, count - 1, currentIndex);
        const int next = ((start + delta) % count + count) % count;

        if (onUserEditStart != nullptr)
            onUserEditStart();

        attachment->setValueAsCompleteGesture((float) next);
        return true;
    }

private:
    juce::String choiceName(int index) const
    {
        if (choiceParam != nullptr && index < choiceParam->choices.size())
            return choiceParam->choices[index];

        return {};
    }

    juce::Label label;
    juce::AudioParameterChoice* choiceParam = nullptr;
    std::unique_ptr<juce::ParameterAttachment> attachment;
    juce::Rectangle<int> switchBounds;
    int numChoices = 0;
    int currentIndex = 0;
    bool showLabel = true;
    bool hovered = false;
};
inline void drawCurveIcon(juce::Graphics& g, juce::Rectangle<float> icon,
                          int shapeIndex, bool ascending,
                          juce::Colour colour = accent)
{
    if (icon.getWidth() < 4.0f || icon.getHeight() < 4.0f)
        return;

    const float left = icon.getX();
    const float right = icon.getRight();
    const float top = icon.getY();
    const float bottom = icon.getBottom();
    const float w = icon.getWidth();
    const float h = icon.getHeight();

    juce::Path path;

    if (shapeIndex == 0)
    {
        // Linear.
        path.startNewSubPath(left, ascending ? bottom : top);
        path.lineTo(right, ascending ? top : bottom);
    }
    else if (ascending)
    {
        path.startNewSubPath(left, bottom);

        if (shapeIndex == 1)
        {
            // Curve up: rises strongly, then levels off.
            path.cubicTo(left, top, left + w * 0.45f, top, right, top);
        }
        else
        {
            // Curve down: stays low, then rises steeply.
            path.cubicTo(left + w * 0.55f, bottom, right, bottom, right, top);
        }
    }
    else
    {
        path.startNewSubPath(left, top);

        if (shapeIndex == 1)
        {
            // Curve up: holds the level, then falls steeply.
            path.cubicTo(left + w * 0.55f, top, right, top, right, bottom);
        }
        else
        {
            // Curve down: falls quickly, then flattens out.
            path.cubicTo(left, top + h * 0.55f, left, bottom, right, bottom);
        }
    }

    g.setColour(colour);
    g.strokePath(path, juce::PathStrokeType(
                           1.6f, juce::PathStrokeType::curved,
                           juce::PathStrokeType::rounded));
}

inline void drawPulseIcon(juce::Graphics& g, juce::Rectangle<float> icon,
                          bool rounded, juce::Colour colour = accent)
{
    if (icon.getWidth() < 4.0f || icon.getHeight() < 4.0f)
        return;

    const float left = icon.getX();
    const float right = icon.getRight();
    const float top = icon.getY() + 2.0f;
    const float bottom = icon.getBottom() - 2.0f;
    const float w = right - left;
    const float riseX = left + w * 0.28f;
    const float fallX = right - w * 0.28f;
    const float low = bottom;
    const float high = top;

    juce::Path path;

    if (! rounded)
    {
        path.startNewSubPath(left, low);
        path.lineTo(riseX, low);
        path.lineTo(riseX, high);
        path.lineTo(fallX, high);
        path.lineTo(fallX, low);
        path.lineTo(right, low);
    }
    else
    {
        const float radius = juce::jmin(w * 0.18f, (bottom - top) * 0.35f);

        path.startNewSubPath(left, low);
        path.lineTo(riseX - radius, low);
        path.quadraticTo(riseX, low, riseX, low - radius);
        path.lineTo(riseX, high + radius);
        path.quadraticTo(riseX, high, riseX + radius, high);
        path.lineTo(fallX - radius, high);
        path.quadraticTo(fallX, high, fallX, high + radius);
        path.lineTo(fallX, low - radius);
        path.quadraticTo(fallX, low, fallX + radius, low);
        path.lineTo(right, low);
    }

    g.setColour(colour);
    g.strokePath(path, juce::PathStrokeType(
                           1.6f, juce::PathStrokeType::curved,
                           juce::PathStrokeType::rounded));
}

class EnvelopeShapeButton : public juce::Component
{
public:
    EnvelopeShapeButton(juce::AudioProcessorValueTreeState& state,
                        const juce::String& paramID, bool shouldAscend)
        : ascending(shouldAscend)
    {
        interaction::declare(*this, interaction::Cursor::Hand, interaction::Hover::None);

        if (auto* choice =
                dynamic_cast<juce::AudioParameterChoice*>(state.getParameter(paramID)))
        {
            choiceParam = choice;
            numChoices = juce::jmax(1, choice->choices.size());

            attachment = std::make_unique<juce::ParameterAttachment>(
                *choice,
                [this](float normalised)
                {
                    updateFromNormalised(normalised);
                },
                nullptr);
            attachment->sendInitialUpdate();
        }
    }

    void paint(juce::Graphics& g) override
    {
        auto bounds = getLocalBounds();

        if (dragging)
        {
            // Pressed feedback only; hover is the cursor change.
            g.setColour(roles::selectionWash());
            g.fillRect(bounds);
        }

        // All envelope curve icons (Attack, Decay/Release) share the same
        // colour. On the Paper look the accent is already the soft grey ink
        // (#6D6962), so use it directly; dark/legacy themes keep the slightly
        // dimmed accent so the icons read at equal brightness.
        const bool paperLook =
            editorUsesNewTheme()
            && klangtheme::color::surface::panel.getPerceivedBrightness() > 0.5f;
        const auto iconColour = paperLook ? klangtheme::paper::envelopeShape
                                           : accent.darker(0.30f);
        drawCurveIcon(g, bounds.reduced(3, 4).toFloat(), currentIndex,
                      ascending, iconColour);
    }

    void mouseDown(const juce::MouseEvent&) override
    {
        dragging = true;
        repaint();
    }

    void mouseUp(const juce::MouseEvent& e) override
    {
        dragging = false;
        repaint();

        if (choiceParam == nullptr || attachment == nullptr
            || !getLocalBounds().contains(e.getPosition()))
            return;

        cycle();
    }

    // Advances to the next shape: linear -> curve up -> curve down.
    void cycle()
    {
        if (choiceParam == nullptr || attachment == nullptr)
            return;

        const int next = numChoices > 0 ? (currentIndex + 1) % numChoices : 0;
        currentIndex = next;
        repaint();
        attachment->setValueAsCompleteGesture((float)next);
    }

private:
    void updateFromNormalised(float value)
    {
        if (choiceParam == nullptr)
            return;

        // ParameterAttachment delivers the denormalised value.
        currentIndex = juce::jlimit(0, juce::jmax(0, numChoices - 1),
                                    juce::roundToInt(value));
        repaint();
    }

    juce::AudioParameterChoice* choiceParam = nullptr;
    std::unique_ptr<juce::ParameterAttachment> attachment;
    int numChoices = 0;
    int currentIndex = 0;
    bool ascending = true;
    bool dragging = false;
};

// Continuous LFO shape control. Saw/Triangle use the curve parameter; Pulse
// and S&H use the rounding parameter (sharp left, rounded right).
class LfoCurveSlider : public MacroSixSlider
{
public:
    LfoCurveSlider(juce::AudioProcessorValueTreeState& state,
                   const juce::String& paramID)
        : statePtr(&state), curveParamId(paramID)
    {
        roundParamId = paramID == "lfo2Curve" ? "lfo2Round"
                     : paramID == "lfo3Curve" ? "lfo3Round"
                                              : "lfoRound";

        setSliderStyle(juce::Slider::LinearHorizontal);
        setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
        setDoubleClickReturnValue(true, 0.0);
        interaction::declare(*this, interaction::Cursor::Arrow, interaction::Hover::Drag);
        setInterceptsMouseClicks(true, false);

        const auto shapeID = paramID == "lfo2Curve" ? "lfo2Shape"
                           : paramID == "lfo3Curve" ? "lfo3Shape"
                                                    : "lfoShape";

        if (auto* shape =
                dynamic_cast<juce::AudioParameterChoice*>(state.getParameter(shapeID)))
        {
            shapeParam = shape;
            shapeAttachment = std::make_unique<juce::ParameterAttachment>(
                *shape,
                [this](float)
                {
                    updateMode();
                },
                nullptr);
            shapeAttachment->sendInitialUpdate();
        }

        updateMode();
    }

    void paint(juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();

        if (r.getWidth() < 20.0f || r.getHeight() < 10.0f)
            return;

if (editorUsesNewTheme()) {
        // Inactive/disabled shapes blend into the panel background; active
        // shapes use the recessed dropdown/control-well fill (beige in Paper).
        // The handle is an opaque active-button fill (white in Paper) that
        // acts like a glass over the beige, while the icons are drawn on top
        // so they stay visible through the handle.
        const bool active = isEnabled();
        const auto iconColour = active ? klangtheme::color::text::primaryWhite
                                       : klangtheme::color::text::mutedGray;

        const auto frame = r.reduced(0.5f);

        if (klangtheme::filmBase)
        {
            // Film curve strip: flat recessed well (sideWell), no frame or
            // handle unless the selected shape supports a curve.
            g.setColour(klangtheme::color::surface::controlWell);
            g.fillRect(r);
        }
        else
        {
            const auto frameFill = active ? klangtheme::color::surface::controlWell
                                          : klangtheme::color::surface::panel;
            const auto frameBorder =
                active ? klangtheme::segmented::activeBorder
                       : klangtheme::color::border::hairline;
            g.setColour(frameFill);
            g.fillRoundedRectangle(frame, klangtheme::geometry::radiusControl);
            g.setColour(frameBorder);
            g.drawRoundedRectangle(frame, klangtheme::geometry::radiusControl,
                                   klangtheme::geometry::strokeHairline);
        }

        const float centreY = r.getCentreY();
        const float handleSize = r.getHeight();
        const float trackLeft = r.getX() + handleSize * 0.5f;
        const float trackRight = r.getRight() - handleSize * 0.5f;

        if (trackRight <= trackLeft)
            return;

        float thumbX = trackLeft;
        juce::Rectangle<float> box;

        if (active)
        {
            const float proportion = (float)((getValue() - getMinimum())
                                             / juce::jmax(1.0e-9, getMaximum() - getMinimum()));
            thumbX = trackLeft + proportion * (trackRight - trackLeft);
            box = juce::Rectangle<float>(handleSize, handleSize)
                      .withCentre({ thumbX, centreY });

            g.setColour(klangtheme::segmented::activeFill);
            g.fillRoundedRectangle(box, klangtheme::geometry::radiusControl);
        }

        if (roundMode)
        {
            auto drawPulseAt = [&](float centreX, bool rounded)
            {
                auto icon = juce::Rectangle<float>(0.0f, 0.0f, 14.0f, 16.0f)
                                .withCentre({ centreX, centreY });
                drawPulseIcon(g, icon, rounded, iconColour);
            };

            // Left: sharp pulse, right: rounded pulse.
            drawPulseAt(trackLeft, false);
            drawPulseAt(trackRight, true);
        }
        else
        {
            auto drawAt = [&](float centreX, int shape, bool ascending)
            {
                auto icon = juce::Rectangle<float>(0.0f, 0.0f, 14.0f, 16.0f)
                                .withCentre({ centreX, centreY });
                drawCurveIcon(g, icon, shape, ascending, iconColour);
            };

            // Left: curved down, centre: straight, right: curved up.
            drawAt(trackLeft, 2, true);
            drawAt(r.getCentreX(), 0, true);
            drawAt(trackRight, 1, true);
        }

        // Disabled shapes (Sine / Random Smooth have no curve/rounding
        // parameter) keep the curve previews but hide the handle completely.
        if (! active)
            return;

        g.setColour(klangtheme::segmented::activeBorder);
        g.drawRoundedRectangle(box.reduced(0.5f), klangtheme::geometry::radiusControl,
                               klangtheme::geometry::strokeHairline);

        // Short top/bottom edge marks; the middle stays open.
        const float markerLen = box.getHeight() * 0.125f;
        const float markerInset = klangtheme::geometry::strokeHairline;
        g.setColour(klangtheme::color::text::primaryWhite);
        g.fillRect(juce::Rectangle<float>(thumbX - 0.5f,
                                          box.getY() + markerInset,
                                          1.0f, markerLen));
        g.fillRect(juce::Rectangle<float>(thumbX - 0.5f,
                                          box.getBottom() - markerInset - markerLen,
                                          1.0f, markerLen));
} else {
        const bool active = isEnabled();
        const auto frameColour = active ? roles::stroke() : roles::disabledStroke();
        const auto iconColour = active ? roles::accentInk() : roles::disabledInk();

        g.setColour(frameColour);
        g.drawRect(r.reduced(0.5f), 1.0f);

        const float centreY = r.getCentreY();
        constexpr float handleWidth = 26.0f;
        const float trackLeft = handleWidth * 0.5f;
        const float trackRight = r.getWidth() - handleWidth * 0.5f;

        if (trackRight <= trackLeft)
            return;

        if (roundMode)
        {
            auto drawPulseAt = [&](float centreX, bool rounded)
            {
                auto icon = juce::Rectangle<float>(0.0f, 0.0f, 14.0f, 16.0f)
                                .withCentre({ centreX, centreY });
                drawPulseIcon(g, icon, rounded, iconColour);
            };

            // Left: sharp pulse, right: rounded pulse.
            drawPulseAt(trackLeft, false);
            drawPulseAt(trackRight, true);
        }
        else
        {
            auto drawAt = [&](float centreX, int shape, bool ascending)
            {
                auto icon = juce::Rectangle<float>(0.0f, 0.0f, 14.0f, 16.0f)
                                .withCentre({ centreX, centreY });
                drawCurveIcon(g, icon, shape, ascending, iconColour);
            };

            // Left: curved down, centre: straight, right: curved up.
            // All three run from bottom-left to top-right, like the ADSR icons.
            drawAt(trackLeft, 2, true);
            drawAt(r.getCentreX(), 0, true);
            drawAt(trackRight, 1, true);
        }

        if (! active)
            return;

        const float proportion = (float)((getValue() - getMinimum())
                                         / juce::jmax(1.0e-9, getMaximum() - getMinimum()));
        const float thumbX = trackLeft + proportion * (trackRight - trackLeft);

        auto box = juce::Rectangle<float>(handleWidth, r.getHeight() - 2.0f)
                       .withCentre({ thumbX, centreY });

        // In the two dark themes the handle stays translucent but uses a
        // darker grey; only the light (Atari) theme keeps the pale block.
        const auto handleFill = roles::curveHandleFill();
        g.setColour(handleFill);
        g.fillRect(box);
        g.setColour(roles::faintStroke());
        g.drawRect(box, 1.0f);

        // No continuous handle line: mark only the top and bottom of the handle.
        g.setColour(accent);
        g.drawVerticalLine((int)std::round(thumbX), box.getY(),
                           box.getY() + 4.0f);
        g.drawVerticalLine((int)std::round(thumbX), box.getBottom() - 4.0f,
                           box.getBottom());
}
    }

private:
    void updateMode()
    {
        const int shape = shapeParam != nullptr ? shapeParam->getIndex() : 0;
        const bool useRound = shape == 3 || shape == 5;
        const bool active = useRound || shape == 1 || shape == 2 || shape == 4;

        if (attachment == nullptr || useRound != roundMode)
        {
            roundMode = useRound;
            attachment.reset();

            if (roundMode)
                setRange(0.0, 1.0, 0.001);
            else
                setRange(-1.0, 1.0, 0.001);

            setDoubleClickReturnValue(true, 0.0);

            if (statePtr != nullptr)
                attachment = std::make_unique<
                    juce::AudioProcessorValueTreeState::SliderAttachment>(
                    *statePtr, roundMode ? roundParamId : curveParamId, *this);
        }

        setEnabled(active);
        setInterceptsMouseClicks(active, false);
        interaction::declare(*this, interaction::Cursor::Arrow, interaction::Hover::Drag);
        repaint();
    }

    juce::AudioProcessorValueTreeState* statePtr = nullptr;
    juce::String curveParamId;
    juce::String roundParamId;
    bool roundMode = false;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>
        attachment;
    std::unique_ptr<juce::ParameterAttachment> shapeAttachment;
    juce::AudioParameterChoice* shapeParam = nullptr;
};

// Square push button: active state is shown with bold text and a 2px
// underline instead of a filled block (used for latched toggles).
// Validated segmented-group lookup shared by MacroSixPushButton (main page,
// master FX overlay) and GuiSettingsButton (settings overlay). A group only
// matches when every cell 0..count-1 lives under the same parent, is visible,
// shares the split axis alignment and sits contiguously next to its
// neighbours; unrelated rows (or hidden duplicate groups) are never mixed.
template <typename ButtonT>
inline std::vector<ButtonT*> collectAdjacentSegmentGroup(ButtonT& self)
{
    std::vector<ButtonT*> empty;
    const int count = self.getSegmentCount();

    if (count <= 1)
        return empty;

    auto* parent = self.getParentComponent();

    if (parent == nullptr)
        return empty;

    const bool vertical = self.isSegmentVertical();
    const auto selfBounds = self.getBounds();
    std::vector<ButtonT*> cells((size_t) count, nullptr);

    for (auto* child : parent->getChildren())
    {
        auto* cell = dynamic_cast<ButtonT*>(child);

        if (cell == nullptr || ! cell->isVisible())
            continue;

        if (cell->getSegmentCount() != count
            || cell->isSegmentVertical() != vertical)
            continue;

        const auto b = cell->getBounds();

        if (vertical)
        {
            if (std::abs(b.getX() - selfBounds.getX()) > 1
                || std::abs(b.getWidth() - selfBounds.getWidth()) > 1)
                continue;
        }
        else
        {
            if (std::abs(b.getY() - selfBounds.getY()) > 1
                || std::abs(b.getHeight() - selfBounds.getHeight()) > 1)
                continue;
        }

        const int index = cell->getSegmentIndex();

        if (index >= 0 && index < count)
            cells[(size_t) index] = cell;
    }

    const int selfIndex = self.getSegmentIndex();

    if (selfIndex < 0 || selfIndex >= count
        || cells[(size_t) selfIndex] != &self)
        return empty;

    for (int i = 0; i < count; ++i)
    {
        if (cells[(size_t) i] == nullptr)
            return empty;

        if (i > 0)
        {
            const auto a = cells[(size_t) (i - 1)]->getBounds();
            const auto b = cells[(size_t) i]->getBounds();
            const int gap = vertical ? (b.getY() - a.getBottom())
                                     : (b.getX() - a.getRight());

            if (gap < -2 || gap > 2)
                return empty;
        }
    }

    return cells;
}

class MacroSixPushButton : public juce::Button, private juce::Timer
{
public:
    explicit MacroSixPushButton(const juce::String& text) : juce::Button(text)
    {
        interaction::declare(*this, interaction::Cursor::Hand, interaction::Hover::None);
    }

    ~MacroSixPushButton() override { stopTimer(); }

    // Film: gently pulses the active fill (e.g. LATCH while latched) without
    // changing the button geometry or text weight.
    void setFilmActivePulse(bool shouldPulse)
    {
        activePulse = shouldPulse;
        updatePulseTimer();
        repaint();
    }

    void buttonStateChanged() override
    {
        updatePulseTimer();
        repaint();
    }

    void timerCallback() override
    {
        if (activePulse && getToggleState())
            repaint();
        else
            stopTimer();
    }

    // Latched toggles in the title bar are only a word with an underline, so
    // they can be switched to "text only" without their frame. Everything
    // else keeps the boxed look.
    void setDrawsBox(bool shouldDrawBox)
    {
        drawsBox = shouldDrawBox;
        repaint();
    }

    // Chain stage words (ER / COMP / TAPE) read like normal labels: regular
    // weight, "on" is marked by the underline alone. Switches that should stay
    // loud (IPS / SYNC) keep the bold-on look.
    // V05: optional per-control font cap for dense button rows.
    void setV05MaxFontHeight(float height)
    {
        v05MaxFontHeight = height;
        repaint();
    }

    void setCalmText(bool shouldUseCalmText)
    {
        calmText = shouldUseCalmText;
        repaint();
    }

    // Inverse active state: filled accent with background text and no
    // underline. Used by LATCH so its latched state stands out on the page.
    void setInverseActive(bool shouldInvertWhenActive)
    {
        inverseActive = shouldInvertWhenActive;
        repaint();
    }

    // Always draw the label bold, independent of the toggle state (e.g. the
    // "FX:" entry that opens the master FX overlay).
    void setBoldText(bool shouldBeBold)
    {
        boldText = shouldBeBold;
        repaint();
    }

    // V05: red recording dot on the left while active (LATCH).
    void setRedDotWhenActive(bool shouldShowDot)
    {
        redDotWhenActive = shouldShowDot;
        repaint();
    }

    // V05: paints this button as one cell of a segmented group (index/count,
    // vertical or horizontal). Overrides the boxed/text-only look when enabled.
    void setV05SegmentGroup(int index, int count, bool vertical)
    {
        segmentIndex = index;
        segmentCount = count;
        segmentVertical = vertical;
        repaint();
    }

    int getSegmentIndex() const noexcept { return segmentIndex; }
    int getSegmentCount() const noexcept { return segmentCount; }
    bool isSegmentVertical() const noexcept { return segmentVertical; }

    // Hover arrow-key operation: clicking toggles flip on any arrow; segmented
    // cells step to the neighbouring cell of the same validated group (based
    // on the currently selected cell, so held/repeated keys walk the group).
    bool canStepWithArrowKeys() const
    {
        return isEnabled()
               && (getClickingTogglesState() || segmentCount > 1);
    }

    bool arrowStep(int delta)
    {
        if (! canStepWithArrowKeys() || delta == 0)
            return false;

        if (segmentCount > 1)
        {
            auto group = collectAdjacentSegmentGroup(*this);

            if (group.empty())
                return false;

            int startIndex = juce::jlimit(0, segmentCount - 1, segmentIndex);

            for (auto* cell : group)
            {
                if (cell->getToggleState())
                {
                    startIndex =
                        juce::jlimit(0, segmentCount - 1,
                                     cell->getSegmentIndex());
                    break;
                }
            }

            const int count = (int) group.size();
            const int targetIndex =
                ((startIndex + delta) % count + count) % count;

            if (auto* cell = group[(size_t) targetIndex])
            {
                cell->triggerClick();
                return true;
            }

            return false;
        }

        if (getClickingTogglesState())
        {
            triggerClick();
            return true;
        }

        return false;
    }

    // Momentary inverse feedback, e.g. for the kill button.
    void flashFor(int milliseconds = 50)
    {
        flashing = true;
        repaint();

        juce::Component::SafePointer<MacroSixPushButton> safeThis(this);
        juce::Timer::callAfterDelay(
            milliseconds,
            [safeThis]
            {
                if (safeThis != nullptr)
                {
                    safeThis->flashing = false;
                    safeThis->repaint();
                }
            });
    }

    void paintButton(juce::Graphics& g, bool highlighted, bool down) override
    {
        const auto r = getLocalBounds();
        const bool on = getToggleState();
        const bool inverseOn = on && inverseActive;

        if (activePulse && on && klangtheme::filmBase && ! isTimerRunning())
            startTimerHz(30);

        juce::ignoreUnused(highlighted);

if (editorUsesNewTheme() && klangtheme::filmBase)
{
        // Film title bar controls: frameless FX: label and stage buttons.
        const auto rf = r.toFloat();
        const bool stage = (bool) getProperties().getWithDefault(
            "filmStage", false);
        const bool fxTitle = (bool) getProperties().getWithDefault(
            "filmFxTitle", false);

        if (stage)
        {
            if (on)
            {
                // Prototype: active stage is a white-translucent fill
                // (20 %, pressed 26 %) with white bold text.
                g.setColour(klangtheme::film::whitePrimary().withAlpha(
                    down ? klangtheme::film::alpha::stagePressed
                         : klangtheme::film::alpha::activeFill));
                g.fillRect(rf);
            }

            if (highlighted && isEnabled() && ! on)
            {
                g.setColour(klangtheme::film::whitePrimary().withAlpha(
                    klangtheme::film::alpha::hover));
                g.fillRect(rf);
            }
            else if (highlighted && on)
            {
                g.setColour(klangtheme::film::whitePrimary().withAlpha(
                    klangtheme::film::alpha::stageHover));
                g.fillRect(rf);
            }

            if (down && isEnabled())
            {
                g.setColour(klangtheme::film::whitePrimary().withAlpha(
                    klangtheme::film::alpha::pressed));
                g.fillRect(rf);
            }

            g.setFont(klangfont::filmLabelFont(
                klangtheme::film::typography::minTextScale, true, 0.05f));
            g.setColour(klangtheme::film::whitePrimary().withAlpha(
                getAlpha() < 0.99f ? 0.38f : (on ? 1.0f : 0.82f)));
            g.drawFittedText(getButtonText(), r.reduced(1, 0),
                             juce::Justification::centred, 1, 0.85f);
            return;
        }

        if ((bool) getProperties().getWithDefault("filmSaveButton", false))
        {
            // SAVE / SAVE AS in the same filled style as the FX stages.
            g.setColour(klangtheme::film::colour::stageButtonActive);
            g.fillRect(rf);

            if (highlighted && isEnabled())
            {
                g.setColour(klangtheme::film::whitePrimary().withAlpha(
                    klangtheme::film::alpha::stageHover));
                g.fillRect(rf);
            }

            if (down && isEnabled())
            {
                g.setColour(klangtheme::film::whitePrimary().withAlpha(
                    klangtheme::film::alpha::pressed));
                g.fillRect(rf);
            }

            g.setFont(klangfont::filmLabelMediumFont(
                klangtheme::film::typography::headerControlScale, 0.05f));
            g.setColour(klangtheme::film::whitePrimary().withAlpha(
                getAlpha() < 0.99f ? 0.38f : 1.0f));
            g.drawFittedText(getButtonText(), r.reduced(1, 0),
                             juce::Justification::centred, 1, 0.85f);
            return;
        }

        if (fxTitle)
        {
            if (highlighted)
            {
                g.setColour(klangtheme::film::whitePrimary().withAlpha(
                    klangtheme::film::alpha::hover));
                g.fillRect(rf);
            }

            const int textInset = (int) getProperties().getWithDefault(
                "filmFxTitleInset", 0);
            const int textExtra = (int) getProperties().getWithDefault(
                "filmFxTitleTextExtra", 0);
            auto textRect = r.reduced(1, 0).withTrimmedLeft(textInset);
            textRect.setWidth(textRect.getWidth() + textExtra);
            const auto font = klangfont::filmLabelFont(
                klangtheme::film::typography::fxTitleScale, true, 0.02f);
            g.setFont(font);
            g.setColour(klangtheme::film::whitePrimary());
            g.drawFittedText(getButtonText(), textRect,
                             juce::Justification::centredLeft, 1, 0.85f);

            // Underline only "FX", not the colon (prototype detail).
            const auto fxWidth =
                juce::GlyphArrangement::getStringWidth(font, "FX");
            const auto textWidth =
                juce::GlyphArrangement::getStringWidth(font, getButtonText());
            const float startX =
                (float) r.getX() + 1.0f + (float) textInset;
            g.fillRect(juce::Rectangle<float>(startX,
                                              (float) r.getBottom() - 4.0f,
                                              fxWidth, 1.4f));
            juce::ignoreUnused(textWidth);
            return;
        }

        if (! drawsBox && segmentCount == 0)
        {
            if (highlighted && isEnabled())
            {
                g.setColour(klangtheme::film::whitePrimary().withAlpha(
                    klangtheme::film::alpha::hover));
                g.fillRect(rf);
            }

            g.setFont(klangfont::filmLabelFont(
                klangtheme::film::typography::minTextScale, on || boldText,
                klangtheme::film::typography::trackingValue));
            g.setColour(klangtheme::film::whitePrimary().withAlpha(
                on ? 1.0f : (calmText ? klangtheme::film::alpha::mutedText
                                      : klangtheme::film::alpha::labelText)));
            g.drawFittedText(getButtonText(), r.reduced(2, 0),
                             juce::Justification::centred, 1, 0.85f);
            return;
        }
}

if (editorUsesNewTheme()) {
        auto font = juce::Font(klangfont::options(
            juce::jmin(v05MaxFontHeight,
                       (float)getHeight() * designtokens::typography::heightRatio)));

        if (klangtheme::filmBase)
            font = klangfont::filmLabelFont(
                klangtheme::film::typography::minTextScale,
                (on && !calmText) || boldText,
                klangtheme::film::typography::trackingValue);

        if (on && !calmText && ! klangtheme::filmBase)
            font = font.boldened();

        if (boldText && ! klangtheme::filmBase)
            font = font.boldened();

        g.setFont(font);

        if (segmentCount > 0)
        {
            if (klangtheme::filmBase)
            {
                // One shared segmented-cell painter: uniform frame + dividers
                // and the same fill/hover/press washes as framed buttons.
                klangtheme::paintFilmSegmentedCell(
                    g, r.toFloat(), on, highlighted, down, segmentIndex,
                    segmentCount, segmentVertical, isEnabled());
                g.setFont(font);
                g.setColour(flashing
                                ? klangtheme::buttonFlashText()
                                : (on ? klangtheme::segmented::activeText
                                      : klangtheme::segmented::inactiveText));
                g.drawFittedText(getButtonText(), r.reduced(1, 0),
                                 juce::Justification::centred, 1, 0.7f);
                return;
            }

            const auto rf = r.toFloat();
            const bool active = on;
            const float rad = klangtheme::geometry::radiusControl;
            const bool roundTL = segmentVertical ? segmentIndex == 0
                                                 : segmentIndex == 0;
            const bool roundTR = segmentVertical ? segmentIndex == 0
                                                 : segmentIndex == segmentCount - 1;
            const bool roundBL = segmentVertical ? segmentIndex == segmentCount - 1
                                                 : segmentIndex == 0;
            const bool roundBR = segmentVertical ? segmentIndex == segmentCount - 1
                                                 : segmentIndex == segmentCount - 1;

            juce::Path bg;
            bg.addRoundedRectangle(rf.getX(), rf.getY(), rf.getWidth(),
                                   rf.getHeight(), rad, rad, roundTL, roundTR,
                                   roundBL, roundBR);

            g.setColour((down || flashing)
                            ? klangtheme::buttonPressedFill()
                            : (active ? klangtheme::buttonActiveFill()
                                      : klangtheme::buttonFill()));
            g.fillPath(bg);

            if (klangtheme::filmBase && highlighted && isEnabled() && ! down)
            {
                g.setColour(klangtheme::film::whitePrimary().withAlpha(0.08f));
                g.fillPath(bg);
            }

            if (active && !down && !flashing && ! klangtheme::filmBase)
            {
                g.setColour(klangtheme::color::border::bevelTop);
                g.drawHorizontalLine((int) std::round(rf.getY()) + 1,
                                     rf.getX() + 1.0f, rf.getRight() - 1.0f);
            }

            if (segmentIndex > 0 && ! klangtheme::filmBase)
            {
                g.setColour(klangtheme::color::border::hairline);

                if (segmentVertical)
                    g.drawHorizontalLine((int) std::round(rf.getY()),
                                         rf.getX(), rf.getRight());
                else
                    g.drawVerticalLine((int) std::round(rf.getX()),
                                       rf.getY(), rf.getBottom());
            }

            const auto bf = rf.reduced(klangtheme::filmBase ? 0.8f : 0.5f);
            juce::Path border;
            border.addRoundedRectangle(bf.getX(), bf.getY(), bf.getWidth(),
                                       bf.getHeight(), rad, rad, roundTL,
                                       roundTR, roundBL, roundBR);
            g.setColour(active ? klangtheme::segmented::activeBorder
                               : klangtheme::segmented::inactiveBorder);

            if (klangtheme::filmBase)
            {
                // Film segments: one uniform 1 px frame (no double lines at
                // cell boundaries) with hairline dividers in the same ink.
                const float lw = 1.0f;
                const bool last = segmentIndex == segmentCount - 1;

                if (segmentVertical)
                {
                    g.fillRect(rf.getX(), rf.getY(), rf.getWidth(), lw);
                    if (last)
                        g.fillRect(rf.getX(), rf.getBottom() - lw,
                                   rf.getWidth(), lw);
                    g.fillRect(rf.getX(), rf.getY(), lw, rf.getHeight());
                    g.fillRect(rf.getRight() - lw, rf.getY(), lw,
                               rf.getHeight());
                }
                else
                {
                    g.fillRect(rf.getX(), rf.getY(), rf.getWidth(), lw);
                    g.fillRect(rf.getX(), rf.getBottom() - lw, rf.getWidth(),
                               lw);
                    // Start edge always (outer frame for the first cell,
                    // divider for the following cells); end edge only on
                    // the last cell so no line is drawn twice.
                    g.fillRect(rf.getX(), rf.getY(), lw, rf.getHeight());

                    if (last)
                        g.fillRect(rf.getRight() - lw, rf.getY(), lw,
                                   rf.getHeight());
                }
            }
            else
            {
                g.strokePath(border,
                             juce::PathStrokeType(
                                 klangtheme::geometry::strokeHairline));
            }

            g.setColour(flashing
                            ? klangtheme::buttonFlashText()
                            : (active ? klangtheme::segmented::activeText
                                      : klangtheme::segmented::inactiveText));
            g.drawFittedText(getButtonText(), r.reduced(1, 0),
                             juce::Justification::centred, 1, 0.7f);
            return;
        }

        if (drawsBox)
        {
            const auto rf = r.toFloat();

            if (klangtheme::filmBase)
            {
                if (flashing)
                {
                    g.setColour(klangtheme::buttonFlashFill());
                    g.fillRect(rf);
                    g.setColour(klangtheme::color::text::primaryWhite);
                    g.drawRect(rf.reduced(klangtheme::film::frame::inset),
                               klangtheme::film::frame::thickness);
                }
                else
                {
                    klangtheme::paintFilmFramedControlBackground(
                        g, rf, on, highlighted, down, isEnabled());

                    if (activePulse && on && ! down)
                    {
                        const double nowMs =
                            juce::Time::getMillisecondCounterHiRes();
                        const float phase = 0.5f + 0.5f * (float) std::cos(
                            juce::MathConstants<double>::twoPi
                            * std::fmod(nowMs, 1400.0) / 1400.0);
                        g.setColour(klangtheme::film::whitePrimary().withAlpha(
                            0.05f + 0.11f * phase));
                        g.fillRect(rf);
                    }
                }
            }
            else
            {
                const auto fillColour = flashing
                    ? klangtheme::buttonFlashFill()
                    : (down
                           ? klangtheme::buttonPressedFill()
                           : (on ? klangtheme::buttonActiveFill()
                                 : klangtheme::buttonFill()));
                const auto borderColour = flashing
                    ? klangtheme::color::text::primaryWhite
                    : (on ? klangtheme::segmented::activeBorder
                          : klangtheme::segmented::inactiveBorder);

                g.setColour(fillColour);
                g.fillRoundedRectangle(rf,
                                       klangtheme::geometry::radiusControl);
                g.setColour(borderColour);
                g.drawRoundedRectangle(
                    rf.reduced(0.5f), klangtheme::geometry::radiusControl,
                    klangtheme::geometry::strokeHairline);

                if (on && ! down && ! flashing)
                {
                    g.setColour(klangtheme::color::border::bevelTop);
                    g.drawHorizontalLine((int) std::round(rf.getY()) + 1,
                                         rf.getX() + 1.0f,
                                         rf.getRight() - 1.0f);
                }
            }

            auto textBounds = r;
            if (redDotWhenActive && on)
            {
                // Keep a clear gap between the red recording dot and the
                // button text: lay out dot + gap + text as one centred group.
                const float dotSize = 8.0f;
                const float gap = 5.0f;
                const float textW = juce::GlyphArrangement::getStringWidth(font, getButtonText());
                const float total = dotSize + gap + textW;
                const float startX = rf.getX() + juce::jmax(4.0f, (rf.getWidth() - total) * 0.5f);
                const auto dot = juce::Rectangle<float>(dotSize, dotSize)
                                     .withCentre({ startX + dotSize * 0.5f,
                                                   rf.getCentreY() });
                // Film red panels: white recording dot (red would vanish on
                // the crimson background); other themes keep the red dot.
                g.setColour(klangtheme::filmBase
                                ? klangtheme::film::whitePrimary()
                                : klangtheme::color::accent::red);
                g.fillEllipse(dot);

                textBounds = juce::Rectangle<int>(
                    juce::roundToInt(startX + dotSize + gap), r.getY(),
                    juce::jmax(1, juce::roundToInt(textW + 1.0f)), r.getHeight());
            }

            g.setColour(flashing
                            ? klangtheme::buttonFlashText()
                            : (on ? klangtheme::segmented::activeText
                                  : klangtheme::segmented::inactiveText));
            g.drawFittedText(getButtonText(), textBounds,
                             (redDotWhenActive && on) ? juce::Justification::centredLeft
                                                      : juce::Justification::centred,
                             1, 0.7f);
            return;
        }

        // Text-only words (ER / COMP / TAPE / FX:): no frame, underline active.
        g.setColour(flashing
                        ? klangtheme::color::text::primaryWhite
                        : (on ? klangtheme::color::text::primaryWhite
                              : (calmText ? klangtheme::color::text::mutedGray
                                          : klangtheme::color::text::labelGray)));
        g.drawFittedText(getButtonText(), r.reduced(2, 0),
                         juce::Justification::centred, 1, 0.7f);

        if (on && !inverseOn)
        {
            const float width =
                juce::GlyphArrangement::getStringWidth(font, getButtonText());
            g.setColour(klangtheme::color::text::primaryWhite);
            g.fillRect(juce::Rectangle<float>(
                (float)r.getCentreX() - width * 0.5f,
                (float)r.getBottom() - 5.0f, width, 2.0f));
        }
} else {
        if (inverseOn)
        {
            g.setColour(accent);
            g.fillRect(r);
        }

        if (down)
        {
            g.setColour(roles::pressedWash());
            g.fillRect(r);
        }

        auto font = juce::Font(klangfont::options(
            juce::jmin(designtokens::typography::buttonMax,
                       (float)getHeight() * designtokens::typography::heightRatio)));

        if (on && !calmText)
            font = font.boldened();

        if (boldText)
            font = font.boldened();

        if (flashing)
        {
            g.setColour(accent);
            g.fillRect(r);
        }

        if (drawsBox)
        {
            g.setColour(outline);
            g.drawRect(r, 1);
        }

        g.setFont(font);

        if (flashing || inverseOn)
            g.setColour(polytheme::background);
        else if (calmText && !on)
            g.setColour(polytheme::dimText);
        else
            g.setColour(polytheme::text);

        g.drawFittedText(getButtonText(), r.reduced(2, 0),
                         juce::Justification::centred, 1, 0.7f);

        if (on && !inverseOn)
        {
            const float width =
                juce::GlyphArrangement::getStringWidth(font, getButtonText());
            g.setColour(accent);
            g.fillRect(juce::Rectangle<float>(
                (float)r.getCentreX() - width * 0.5f,
                (float)r.getBottom() - 5.0f, width, 2.0f));
        }
}
    }

private:
    void updatePulseTimer()
    {
        const bool shouldRun = activePulse && klangtheme::filmBase
                               && getToggleState();
        if (shouldRun && ! isTimerRunning())
            startTimerHz(30);
        else if (! shouldRun && isTimerRunning())
            stopTimer();
    }

    bool flashing = false;
    bool drawsBox = true;
    bool calmText = false;
    bool boldText = false;
    bool inverseActive = false;
    bool redDotWhenActive = false;
    bool activePulse = false;
    float v05MaxFontHeight = designtokens::typography::buttonMax;
    int segmentIndex = 0;
    int segmentCount = 0;
    bool segmentVertical = false;
};

// Panel frame shared by the modal overlays: solid background, 1px outline and
// a 2px accent strip along the top edge. The overlay itself only paints the
// dimmed backdrop.
class PolyOverlayPanel : public juce::Component
{
public:
    // Optional extra drawing on top of the frame (e.g. the settings panel's
    // link underline).
    std::function<void(juce::Graphics&)> onPaint;

    // Master-FX uses a slightly darker floor than its section cards, so the
    // framed sections stand out (see overlayFloorColour()).
    void setDarkenedFloor(bool shouldDarken)
    {
        darkenedFloor = shouldDarken;
        repaint();
    }

    // Film Settings overlay: light-grey side-panel floor like the Scope
    // section, instead of the dark open-list sheet.
    void setFilmSideFloor(bool shouldUse)
    {
        filmSideFloor = shouldUse;
        repaint();
    }

    juce::Colour getFloorColour() const
    {
        if (filmSideFloor && klangtheme::filmBase)
            return klangtheme::film::colour::sidePanel;

        // V05: Settings and Master FX overlay windows use the theme's primary
        // highlight section background. Legacy themes keep their modal floor.
        if (editorUsesNewTheme())
            return klangtheme::sectionHighlight::highlightPanel();

        return darkenedFloor ? overlayFloorColour() : background;
    }

    void paint(juce::Graphics& g) override
    {
        const auto bounds = getLocalBounds();

if (editorUsesNewTheme()) {
        const auto rf = bounds.toFloat();

        if (klangtheme::filmBase)
        {
            // Film overlays sit on a dimmed backdrop and stay borderless.
            g.setColour(getFloorColour());
            g.fillRect(rf);
        }
        else
        {
            g.setColour(getFloorColour());
            g.fillRoundedRectangle(rf, klangtheme::geometry::radiusPanel);
            g.setColour(klangtheme::color::border::hairline);
            g.drawRoundedRectangle(rf.reduced(0.5f),
                                   klangtheme::geometry::radiusPanel,
                                   klangtheme::geometry::strokeHairline);
        }
} else {
        g.setColour(getFloorColour());
        g.fillRect(bounds);
        g.setColour(outline);
        g.drawRect(bounds, 1);
        g.setColour(accent);
        g.fillRect(bounds.getX(), bounds.getY(), bounds.getWidth(), 2);
}

        if (onPaint != nullptr)
            onPaint(g);
    }

private:
    bool darkenedFloor = false;
    bool filmSideFloor = false;
};

// Shared output meter. The peak source is polled at 30 Hz; a clip condition
// holds a small marker at the top for 30 ticks and the bar decays by 0.92 per
// tick. Named PolyLevelMeter to stay clear of the local LevelMeter classes in
// the plug-in editors.
class PolyLevelMeter : public juce::Component, private juce::Timer
{
public:
    explicit PolyLevelMeter(std::function<float()> peakSource = {})
        : getPeak(std::move(peakSource))
    {
        setInterceptsMouseClicks(false, false);
        startTimerHz(30);
    }

    ~PolyLevelMeter() override { stopTimer(); }

    void paint(juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();

if (editorUsesNewTheme() && klangtheme::filmBase) {
        // Film header meter: borderless well (14 % white) with white level.
        // No frame or contour (prototype title bar).
        g.setColour(klangtheme::film::whitePrimary().withAlpha(
            klangtheme::film::alpha::meterWell));
        g.fillRect(r);

        const auto inner = r.reduced(2.0f, 2.0f);
        if (inner.getWidth() <= 0.0f || inner.getHeight() <= 0.0f)
            return;

        const float db = juce::Decibels::gainToDecibels(displayLevel, -60.0f);
        const float norm = juce::jlimit(0.0f, 1.0f, (db + 60.0f) / 66.0f);
        const float fillH = inner.getHeight() * norm;

        if (fillH > 0.5f)
        {
            g.setColour(klangtheme::film::whitePrimary());
            g.fillRect(inner.withTop(inner.getBottom() - fillH));
        }

        if (clipHold > 0)
        {
            // Overload bar at the very top edge (like the V05 meter), so
            // it stays visible above the level fill on the dim well.
            const float barH = (inner.getY() - r.getY())
                               + juce::jmin(1.5f, inner.getHeight() * 0.1f);
            g.setColour(klangtheme::film::whitePrimary());
            g.fillRect(juce::Rectangle<float>(r.getX(), r.getY(),
                                              r.getWidth(), barH));
        }
} else if (editorUsesNewTheme()) {
        // V05 header meter: rounded recessed bar, white fill, white overload
        // bar at the top edge (clipped by the rounded frame).
        const auto frame = r.reduced(0.5f);
        g.setColour(klangtheme::color::surface::controlWell);
        g.fillRoundedRectangle(r, klangtheme::geometry::radiusControl);
        g.setColour(klangtheme::color::border::hairline);
        g.drawRoundedRectangle(frame, klangtheme::geometry::radiusControl,
                               klangtheme::geometry::strokeHairline);

        const auto inner = r.reduced(2.0f);

        if (inner.getWidth() <= 0.0f || inner.getHeight() <= 0.0f)
            return;

        const float db = juce::Decibels::gainToDecibels(displayLevel, -60.0f);
        const float norm = juce::jlimit(0.0f, 1.0f, (db + 60.0f) / 66.0f);
        const float fillH = inner.getHeight() * norm;

        if (fillH > 0.5f)
        {
            juce::Graphics::ScopedSaveState ss(g);
            juce::Path clip;
            clip.addRoundedRectangle(inner, klangtheme::geometry::radiusControl * 0.5f);
            g.reduceClipRegion(clip);
            g.setColour(klangtheme::color::indicator::ink);
            g.fillRect(inner.withTop(inner.getBottom() - fillH));
        }

        if (clipHold > 0)
        {
            const float barH = inner.getY() - r.getY()
                               + juce::jmin(1.5f, inner.getHeight() * 0.1f);
            juce::Graphics::ScopedSaveState ss(g);
            juce::Path clip;
            clip.addRoundedRectangle(r, klangtheme::geometry::radiusControl);
            g.reduceClipRegion(clip);
            g.setColour(klangtheme::color::indicator::ink);
            g.fillRect(juce::Rectangle<float>(r.getX(), r.getY(),
                                              r.getWidth(), barH));
        }
} else {
        const auto outer = getLocalBounds();
        g.setColour(control);
        g.fillRect(outer);
        g.setColour(outline);
        g.drawRect(outer.reduced(1), 1);

        auto bar = r.reduced(3.0f);
        const float db = juce::Decibels::gainToDecibels(displayLevel, -60.0f);
        const float norm = juce::jlimit(0.0f, 1.0f, (db + 60.0f) / 66.0f);
        const float height = bar.getHeight() * norm;

        // Atari theme: use the same grey as the slider fill instead of black.
        g.setColour(roles::meterFill());
        g.fillRect(bar.withTop(bar.getBottom() - height));

        if (clipHold > 0)
        {
            g.setColour(accent);
            g.fillRect(r.getX() + 1.0f, r.getY() + 1.0f,
                       r.getWidth() - 2.0f, 3.0f);
        }
}
    }

    // Polls the peak source immediately. Offline snapshots call this when no
    // message loop is running; the regular timer uses the same update path.
    void refreshFromPeak() { updateFromPeak(); }

private:
    void timerCallback() override { updateFromPeak(); }

    void updateFromPeak()
    {
        const float peak = getPeak != nullptr ? getPeak() : 0.0f;
        const float oldLevel = displayLevel;
        const int oldClipHold = clipHold;

        displayLevel = juce::jmax(peak, displayLevel * 0.92f);

        if (displayLevel < 1.0e-5f)
            displayLevel = 0.0f;

        // Overload = output pinned at the safety ceiling (0.9886 =
        // -0.1 dBFS, post-limiter clamp), so >= 1.0 could never trigger
        // since the ceiling stage was introduced. 0.98 is the ceiling
        // zone (within ~0.2 dB); hold behaviour is unchanged (30 ticks).
        if (peak >= 0.98f)
            clipHold = 30;
        else if (clipHold > 0)
            --clipHold;

        // Idle/silent meters (and settled clip markers) must not invalidate
        // the canvas 30 times per second; in the Film GPU path every
        // invalidation would also run a full-screen post-process frame.
        if (std::abs(displayLevel - oldLevel) > 1.0e-5f
            || clipHold != oldClipHold)
            repaint();
    }

    std::function<float()> getPeak;
    float displayLevel = 0.0f;
    int clipHold = 0;
};

// Text button with a short, uniform inverse flash on click. Buttons that stay
// active (toggles) are left alone; momentary buttons all animate the same way.
class FlashTextButton : public juce::TextButton
{
public:
    FlashTextButton() : juce::TextButton()
    {
        interaction::declare(*this, interaction::Cursor::Hand,
                             interaction::Hover::None);
    }

    explicit FlashTextButton(const juce::String& text) : juce::TextButton(text)
    {
        interaction::declare(*this, interaction::Cursor::Hand,
                             interaction::Hover::None);
    }

    int flashLengthMs = 50;

protected:
    void clicked() override
    {
        setToggleState(true, juce::dontSendNotification);
        juce::TextButton::clicked();

        juce::Component::SafePointer<FlashTextButton> safeThis(this);
        juce::Timer::callAfterDelay(
            flashLengthMs,
            [safeThis]
            {
                if (safeThis != nullptr)
                    safeThis->setToggleState(false, juce::dontSendNotification);
            });
    }
};

// V05 header settings button: framed control with a filled gear icon instead
// of the "..." text. Flag OFF keeps the normal FlashTextButton painting.
class SettingsGearButton : public FlashTextButton
{
public:
    using FlashTextButton::FlashTextButton;

    void paintButton(juce::Graphics& g, bool highlighted, bool down) override
    {
if (editorUsesNewTheme() && klangtheme::filmBase) {
        const auto r = getLocalBounds().toFloat();
        const bool flash = getToggleState();
        const bool hot = highlighted || down || flash;

        if (hot)
        {
            g.setColour(klangtheme::film::whitePrimary().withAlpha(
                down || flash ? 0.16f : 0.08f));
            g.fillRect(r);
        }

        // Prototype header settings: three hamburger lines, wider than tall
        // (16 x 2 px lines with 5 px centre spacing on the 1388 canvas ->
        // 14.1 x 1.8 px with 4.4 px centre spacing here), 86 % white.
        const auto ink = klangtheme::film::whitePrimary().withAlpha(
            hot ? 1.0f : 0.86f);
        const float s = klangtheme::film::layout::titlebarScale;
        const float lineW = 16.0f * s;
        const float lineH = juce::jmax(1.0f, 2.0f * s);
        const float gap = 5.0f * s;
        const float cy = r.getCentreY();
        const float cx = r.getCentreX();

        g.setColour(ink);
        // Exact float positions (no flooring): the three line centres are
        // exactly `gap` apart, like the prototype.
        g.fillRect(juce::Rectangle<float>(
            cx - lineW * 0.5f, cy - gap - lineH * 0.5f, lineW, lineH));
        g.fillRect(juce::Rectangle<float>(
            cx - lineW * 0.5f, cy - lineH * 0.5f, lineW, lineH));
        g.fillRect(juce::Rectangle<float>(
            cx - lineW * 0.5f, cy + gap - lineH * 0.5f, lineW, lineH));

        return;
}
else if (editorUsesNewTheme()) {
        const auto r = getLocalBounds().toFloat();
        const bool flash = getToggleState();
        const bool hot = highlighted || down || flash;

        const auto fillColour =
            (down || flash) ? klangtheme::buttonPressedFill()
                            : klangtheme::buttonFill();

        g.setColour(fillColour);
        g.fillRoundedRectangle(r, klangtheme::geometry::radiusControl);
        g.setColour(klangtheme::color::border::hairline);
        g.drawRoundedRectangle(r.reduced(0.5f), klangtheme::geometry::radiusControl,
                               klangtheme::geometry::strokeHairline);

        const auto ink = hot ? klangtheme::color::text::labelGray
                             : klangtheme::color::text::mutedGray;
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
} else {
        FlashTextButton::paintButton(g, highlighted, down);
}
    }
};

class MacroSixChoiceButton : public juce::TextButton
{
public:
    MacroSixChoiceButton(juce::AudioProcessorValueTreeState& state,
                         const juce::String& paramID)
    {
        setClickingTogglesState(false);
        interaction::declare(*this, interaction::Cursor::Hand, interaction::Hover::None);

        if (auto* choice =
                dynamic_cast<juce::AudioParameterChoice*>(state.getParameter(paramID)))
        {
            choiceParam = choice;
            numChoices = juce::jmax(1, choice->choices.size());

            attachment = std::make_unique<juce::ParameterAttachment>(
                *choice,
                [this](float normalised)
                {
                    updateFromNormalised(normalised);
                },
                nullptr);
            attachment->sendInitialUpdate();
        }

        onClick = [this] { trigger(); };
    }

private:
    void updateFromNormalised(float normalised)
    {
        if (choiceParam == nullptr)
            return;

        juce::ignoreUnused(normalised);
        currentIndex = juce::jlimit(0, numChoices - 1,
                                    choiceParam->getIndex());

        if (currentIndex < choiceParam->choices.size())
            setButtonText(choiceParam->choices[currentIndex]);
    }

    void setIndex(int index)
    {
        if (choiceParam == nullptr || attachment == nullptr)
            return;

        index = juce::jlimit(0, numChoices - 1, index);
        attachment->setValueAsCompleteGesture((float)index);
    }

    void trigger()
    {
        if (choiceParam == nullptr)
            return;

        if (numChoices <= 2)
        {
            setIndex(currentIndex == 0 ? 1 : 0);
            return;
        }

        juce::PopupMenu menu;
        menu.setLookAndFeel(&editorLookAndFeel());

        for (int i = 0; i < numChoices; ++i)
            menu.addItem(i + 1, choiceParam->choices[i], true,
                         i == currentIndex);

        juce::Component::SafePointer<MacroSixChoiceButton> safeThis(this);
        menu.showMenuAsync(
            juce::PopupMenu::Options().withTargetComponent(this),
            [safeThis](int result)
            {
                if (safeThis != nullptr && result > 0)
                    safeThis->setIndex(result - 1);
            });
    }

    juce::AudioParameterChoice* choiceParam = nullptr;
    std::unique_ptr<juce::ParameterAttachment> attachment;
    int numChoices = 0;
    int currentIndex = 0;
};
// Label that behaves like a hyperlink (used for the project URL).
class MacroSixLinkLabel : public juce::Label
{
public:
    std::function<void()> onClick;

    MacroSixLinkLabel()
    {
        interaction::declare(*this, interaction::Cursor::Hand, interaction::Hover::Underline);
        setJustificationType(juce::Justification::centredLeft);
    }

    void mouseUp(const juce::MouseEvent& e) override
    {
        if (contains(e.getPosition()) && onClick != nullptr)
            onClick();
    }
};

// Labels of the GUI options panel. They live in ui/settings.json so the
// wording can be changed without a rebuild.
struct GuiSettingsTexts
{
    juce::String title       { "GUI OPTIONS" };
    juce::String theme       { "THEME" };
    juce::String valueLabels { "VALUE LABELS" };
    juce::String hint        { "Values still appear while holding shift or the right mouse button." };
    juce::String film        { "Film" };
    juce::String paper       { "Cream" };
    juce::String midDark     { "Mid-Dark" };
    juce::String video       { "Video" };
    juce::String dark        { "Dark" };
    juce::String monitor     { "CRT MONITOR (GPU)" };
    juce::String monitorOn   { "On" };
    juce::String monitorOff  { "Off" };
    juce::String curvature   { "CURVATURE" };
    juce::String scanlines   { "SCANLINES" };
    juce::String glow        { "GLOW" };
    juce::String monitorHint { "CRT monitor look for the whole page." };
    juce::String textStyle   { "TEXT + LINES + FILLS" };
    juce::String highlight   { "HIGHLIGHT" };
    juce::String highlightColor { "HIGHLIGHT COLOR" };
    juce::String red         { "R" };
    juce::String green       { "G" };
    juce::String blue        { "B" };
    juce::String hex         { "HEX" };
    juce::String color       { "COLOR" };
    juce::String backdrop    { "BACKGROUND" };
    juce::String brightness  { "BRIGHTNESS" };
    juce::String saturation  { "SATURATION" };
    juce::String hue         { "HUE" };
    juce::String followTextStyle { "FOLLOW TEXT STYLING" };
    juce::String themeHint   { "Theme adjustments are saved separately." };
    juce::String loadTheme   { "Load Theme" };
    juce::String saveTheme   { "Save Theme" };
    juce::String reset       { "Reset Theme" };
    juce::String hidden      { "Hidden" };
    juce::String dragging    { "While Dragging" };
    juce::String animations  { "ANIMATIONS" };
    juce::String animationsOff { "Off" };
    juce::String animationsOn { "On" };
    juce::String animationsIcon { "Icon" };
    juce::String folder      { "USER FOLDER" };
    juce::String rescan      { "Rescan Folder" };
    juce::String openFolder  { "Open Folder" };
    juce::String close       { "Close" };
};

inline constexpr int guiSettingsSchemaVersion = 26;

inline juce::String guiSettingsTextsToJson(const GuiSettingsTexts& t)
{
    auto* root = new juce::DynamicObject();
    root->setProperty("version", guiSettingsSchemaVersion);
    root->setProperty("title", t.title);
    root->setProperty("theme", t.theme);
    root->setProperty("valueLabels", t.valueLabels);
    root->setProperty("hint", t.hint);
    root->setProperty("film", t.film);
    root->setProperty("paper", t.paper);
    root->setProperty("midDark", t.midDark);
    root->setProperty("video", t.video);
    root->setProperty("dark", t.dark);
    root->setProperty("monitor", t.monitor);
    root->setProperty("monitorOn", t.monitorOn);
    root->setProperty("monitorOff", t.monitorOff);
    root->setProperty("curvature", t.curvature);
    root->setProperty("scanlines", t.scanlines);
    root->setProperty("glow", t.glow);
    root->setProperty("monitorHint", t.monitorHint);
    root->setProperty("textStyle", t.textStyle);
    root->setProperty("highlight", t.highlight);
    root->setProperty("highlightColor", t.highlightColor);
    root->setProperty("red", t.red);
    root->setProperty("green", t.green);
    root->setProperty("blue", t.blue);
    root->setProperty("hex", t.hex);
    root->setProperty("color", t.color);
    root->setProperty("backdrop", t.backdrop);
    root->setProperty("brightness", t.brightness);
    root->setProperty("saturation", t.saturation);
    root->setProperty("hue", t.hue);
    root->setProperty("followTextStyle", t.followTextStyle);
    root->setProperty("themeHint", t.themeHint);
    root->setProperty("loadTheme", t.loadTheme);
    root->setProperty("saveTheme", t.saveTheme);
    root->setProperty("reset", t.reset);
    root->setProperty("hidden", t.hidden);
    root->setProperty("dragging", t.dragging);
    root->setProperty("animations", t.animations);
    root->setProperty("animationsOff", t.animationsOff);
    root->setProperty("animationsOn", t.animationsOn);
    root->setProperty("animationsIcon", t.animationsIcon);
    root->setProperty("folder", t.folder);
    root->setProperty("rescan", t.rescan);
    root->setProperty("openFolder", t.openFolder);
    root->setProperty("close", t.close);
    return juce::JSON::toString(juce::var(root), true);
}

inline GuiSettingsTexts loadGuiSettingsTexts(const juce::File& file,
                                             const GuiSettingsTexts& fallback = {})
{
    auto texts = fallback;

    if (! file.existsAsFile())
    {
        file.getParentDirectory().createDirectory();
        file.replaceWithText(guiSettingsTextsToJson(texts));
        return texts;
    }

    const auto parsed = juce::JSON::parse(file);

    if (auto* obj = parsed.getDynamicObject())
    {
        // Older files keep outdated captions ("FOLDER", "Rescan"); rewrite
        // them from the current defaults so the new wording applies.
        if ((int) obj->getProperty("version") < guiSettingsSchemaVersion)
        {
            file.replaceWithText(guiSettingsTextsToJson(texts));
            return texts;
        }

        auto take = [obj](const char* key, juce::String& target)
        {
            const auto value = obj->getProperty(key).toString();

            if (value.isNotEmpty())
                target = value;
        };

        take("title", texts.title);
        take("theme", texts.theme);
        take("valueLabels", texts.valueLabels);
        take("hint", texts.hint);
        take("film", texts.film);
        take("paper", texts.paper);
        take("midDark", texts.midDark);
        take("video", texts.video);
        take("dark", texts.dark);
        take("monitor", texts.monitor);
        take("monitorOn", texts.monitorOn);
        take("monitorOff", texts.monitorOff);
        take("curvature", texts.curvature);
        take("scanlines", texts.scanlines);
        take("glow", texts.glow);
        take("monitorHint", texts.monitorHint);
        take("textStyle", texts.textStyle);
        take("highlight", texts.highlight);
        take("highlightColor", texts.highlightColor);
        take("red", texts.red);
        take("green", texts.green);
        take("blue", texts.blue);
        take("hex", texts.hex);
        take("color", texts.color);
        take("backdrop", texts.backdrop);
        take("brightness", texts.brightness);
        take("saturation", texts.saturation);
        take("hue", texts.hue);
        take("followTextStyle", texts.followTextStyle);
        take("themeHint", texts.themeHint);
        take("loadTheme", texts.loadTheme);
        take("saveTheme", texts.saveTheme);
        take("reset", texts.reset);
        take("hidden", texts.hidden);
        take("dragging", texts.dragging);
        take("animations", texts.animations);
        take("animationsOff", texts.animationsOff);
        take("animationsOn", texts.animationsOn);
        take("animationsIcon", texts.animationsIcon);
        take("folder", texts.folder);
        take("rescan", texts.rescan);
        take("openFolder", texts.openFolder);
        take("close", texts.close);
    }

    return texts;
}

// Boxed button for the GUI options overlay. Active toggles keep the normal
// button fill and are marked with bold text plus an accent underline instead
// of the old inverse fill, matching the other latched switches in KLANG.
class GuiSettingsButton : public juce::TextButton
{
public:
    GuiSettingsButton()
    {
        interaction::declare(*this, interaction::Cursor::Hand,
                             interaction::Hover::None);
    }

    void paintButton(juce::Graphics& g, bool highlighted, bool down) override
    {
        juce::ignoreUnused(highlighted);
        const auto r = getLocalBounds();

        const bool on = getToggleState();
        auto font = juce::Font(klangfont::options(
            juce::jmin(designtokens::typography::buttonMax,
                       (float)getHeight() * designtokens::typography::heightRatio)));
        if (on)
            font = font.boldened();

        if (klangtheme::filmBase)
        {
            const auto rf = r.toFloat();

            if (segmentCount > 0)
            {
                klangtheme::paintFilmSegmentedCell(
                    g, rf, on, highlighted, down, segmentIndex, segmentCount,
                    segmentVertical, isEnabled());
                g.setFont(klangfont::filmLabelFont(
                    klangtheme::film::typography::minTextScale, on,
                    klangtheme::film::typography::trackingValue));
            }
            else
            {
                klangtheme::paintFilmFramedControlBackground(
                    g, rf, on, highlighted, down, isEnabled());
                g.setFont(klangfont::filmLabelMediumFont(
                    klangtheme::film::typography::labelScale,
                    klangtheme::film::typography::trackingValue));
            }

            g.setColour(on ? klangtheme::segmented::activeText
                           : klangtheme::segmented::inactiveText);
            g.drawFittedText(getButtonText(), r.reduced(2, 0),
                             juce::Justification::centred, 1, 0.7f);
            return;
        }

if (editorUsesNewTheme()) {
        if (segmentCount > 0)
        {
            const auto rf = r.toFloat();
            const float rad = klangtheme::geometry::radiusControl;
            const bool tl = segmentVertical ? segmentIndex == 0
                                            : segmentIndex == 0;
            const bool tr = segmentVertical ? segmentIndex == 0
                                            : segmentIndex == segmentCount - 1;
            const bool bl = segmentVertical ? segmentIndex == segmentCount - 1
                                            : segmentIndex == 0;
            const bool br = segmentVertical ? segmentIndex == segmentCount - 1
                                            : segmentIndex == segmentCount - 1;

            juce::Path bg;
            bg.addRoundedRectangle(rf.getX(), rf.getY(), rf.getWidth(),
                                   rf.getHeight(), rad, rad, tl, tr, bl, br);

            const bool pressed = isEnabled() && down;
            g.setColour(pressed
                            ? klangtheme::buttonPressedFill()
                            : (on ? klangtheme::buttonActiveFill()
                                  : klangtheme::buttonFill()));
            g.fillPath(bg);

            if (on && !pressed)
            {
                g.setColour(klangtheme::color::border::bevelTop);
                g.drawHorizontalLine((int) std::round(rf.getY()) + 1,
                                     rf.getX() + 1.0f, rf.getRight() - 1.0f);
            }

            if (segmentIndex > 0)
            {
                g.setColour(klangtheme::color::border::hairline);

                if (segmentVertical)
                    g.drawHorizontalLine((int) std::round(rf.getY()),
                                         rf.getX(), rf.getRight());
                else
                    g.drawVerticalLine((int) std::round(rf.getX()),
                                       rf.getY(), rf.getBottom());
            }

            const auto bf = rf.reduced(0.5f);
            juce::Path border;
            border.addRoundedRectangle(bf.getX(), bf.getY(), bf.getWidth(),
                                       bf.getHeight(), rad, rad, tl, tr, bl, br);
            g.setColour(on ? klangtheme::segmented::activeBorder
                           : klangtheme::segmented::inactiveBorder);
            g.strokePath(border,
                         juce::PathStrokeType(klangtheme::geometry::strokeHairline));

            g.setFont(font);
            g.setColour(on ? klangtheme::segmented::activeText
                           : klangtheme::segmented::inactiveText);
            g.drawFittedText(getButtonText(), r.reduced(2, 0),
                             juce::Justification::centred, 1, 0.7f);
            return;
        }

        const auto rf = r.toFloat();
        const auto fillColour =
            (isEnabled() && down)
                ? klangtheme::buttonPressedFill()
                : (on ? klangtheme::buttonActiveFill()
                      : klangtheme::buttonFill());
        const auto borderColour = on ? klangtheme::segmented::activeBorder
                                     : klangtheme::segmented::inactiveBorder;

        g.setColour(fillColour);
        g.fillRoundedRectangle(rf, klangtheme::geometry::radiusControl);
        g.setColour(borderColour);
        g.drawRoundedRectangle(rf.reduced(0.5f), klangtheme::geometry::radiusControl,
                               klangtheme::geometry::strokeHairline);

        if (on && !(isEnabled() && down))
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
        auto fill = findColour(juce::TextButton::buttonColourId);

        if (isEnabled() && down)
            fill = fill.overlaidWith(roles::pressedWash());

        g.setColour(fill);
        g.fillRect(r);
        g.setColour(outline);
        g.drawRect(r, 1);

        g.setFont(font);
        g.setColour(findColour(juce::TextButton::textColourOffId));
        g.drawFittedText(getButtonText(), r.reduced(2, 0),
                         juce::Justification::centred, 1, 0.7f);

        if (on)
        {
            const float width = juce::GlyphArrangement::getStringWidth(
                font, getButtonText());
            const float underlineY =
                (float)r.getBottom()
                - juce::jmax(3.0f, (float)r.getHeight() * 0.16f);
            g.setColour(accent);
            g.fillRect(juce::Rectangle<float>(
                (float)r.getCentreX() - width * 0.5f, underlineY,
                width, 2.0f));
        }
}
    }

    // V05: paints this button as one cell of a segmented group.
    void setV05SegmentGroup(int index, int count, bool vertical)
    {
        segmentIndex = index;
        segmentCount = count;
        segmentVertical = vertical;
        repaint();
    }

    int getSegmentIndex() const noexcept { return segmentIndex; }
    int getSegmentCount() const noexcept { return segmentCount; }
    bool isSegmentVertical() const noexcept { return segmentVertical; }

    // Hover arrow-key operation: segmented radio cells step to the neighbour
    // of the selected cell; binary toggles (e.g. MONITOR) flip on any arrow.
    bool canStepWithArrowKeys() const
    {
        return isEnabled() && (getClickingTogglesState() || segmentCount > 1);
    }

    bool arrowStep(int delta)
    {
        if (! canStepWithArrowKeys() || delta == 0)
            return false;

        if (segmentCount > 1)
        {
            auto group = collectAdjacentSegmentGroup(*this);

            if (group.empty())
                return false;

            int startIndex = juce::jlimit(0, segmentCount - 1, segmentIndex);

            for (auto* cell : group)
            {
                if (cell->getToggleState())
                {
                    startIndex =
                        juce::jlimit(0, segmentCount - 1,
                                     cell->getSegmentIndex());
                    break;
                }
            }

            const int count = (int) group.size();
            const int targetIndex =
                ((startIndex + delta) % count + count) % count;

            if (auto* cell = group[(size_t) targetIndex])
            {
                cell->triggerClick();
                return true;
            }

            return false;
        }

        if (getClickingTogglesState())
        {
            triggerClick();
            return true;
        }

        return false;
    }

private:
    int segmentIndex = 0;
    int segmentCount = 0;
    bool segmentVertical = false;
};

// Compact swatch/hex field for the per-theme highlight colour. Clicking it
// opens the RGB/hex picker below.
class HighlightColorButton : public juce::Button
{
public:
    HighlightColorButton() : juce::Button("Highlight Color")
    {
        setClickingTogglesState(false);
        interaction::declare(*this, interaction::Cursor::Hand,
                             interaction::Hover::None);
    }

    void setColourValue(juce::Colour colour)
    {
        colourValue = colour;
        repaint();
    }

    juce::Colour getColourValue() const noexcept { return colourValue; }

    void paintButton(juce::Graphics& g, bool highlighted, bool down) override
    {
        juce::ignoreUnused(highlighted);
        auto r = getLocalBounds();

if (editorUsesNewTheme()) {
        const auto rf = r.toFloat();
        const auto fill = down
            ? klangtheme::buttonPressedFill()
            : klangtheme::buttonFill();
        g.setColour(fill);
        g.fillRoundedRectangle(rf, klangtheme::geometry::radiusControl);
        g.setColour(klangtheme::color::border::hairline);
        g.drawRoundedRectangle(rf.reduced(0.5f), klangtheme::geometry::radiusControl,
                               klangtheme::geometry::strokeHairline);

        auto swatch = r.removeFromLeft(r.getHeight()).reduced(4).toFloat();
        g.setColour(colourValue);
        g.fillRoundedRectangle(swatch, klangtheme::geometry::radiusFaderCap);
        g.setColour(klangtheme::color::border::hairline);
        g.drawRoundedRectangle(swatch.reduced(0.5f),
                               klangtheme::geometry::radiusFaderCap,
                               klangtheme::geometry::strokeHairline);

        g.setColour(klangtheme::color::text::primaryWhite);
        g.setFont(juce::Font(klangfont::options(
            designtokens::typography::valueCompact, juce::Font::bold)));
        g.drawText(polytheme::colourToHexString(colourValue).toUpperCase(),
                   r.reduced(6, 0), juce::Justification::centredLeft, false);
} else {
        auto fill = polytheme::control;

        if (down)
            fill = fill.overlaidWith(roles::pressedWash());

        g.setColour(fill);
        g.fillRect(r);
        g.setColour(polytheme::outline);
        g.drawRect(r, 1);

        auto swatch = r.removeFromLeft(r.getHeight()).reduced(4);
        g.setColour(colourValue);
        g.fillRect(swatch);
        g.setColour(polytheme::outline);
        g.drawRect(swatch, 1);

        g.setColour(polytheme::text);
        g.setFont(juce::Font(klangfont::options(
            designtokens::typography::valueCompact, juce::Font::bold)));
        g.drawText(polytheme::colourToHexString(colourValue).toUpperCase(),
                   r.reduced(6, 0), juce::Justification::centredLeft, false);
}
    }

private:
    juce::Colour colourValue { polytheme::highlightColor };
};

// Popup colour picker for the highlight colour: RGB sliders for quick
// adjustment plus a hex field for exact values such as #84FFE5.
class HighlightColorPicker : public juce::Component
{
public:
    HighlightColorPicker()
    {
        title.setText("HIGHLIGHT COLOR", juce::dontSendNotification);
        styleCaptionLabel(title);
        addAndMakeVisible(title);

        hexLabel.setText("HEX", juce::dontSendNotification);
        styleCaptionLabel(hexLabel);
        addAndMakeVisible(hexLabel);

        hexEditor.setFont(juce::Font(klangfont::options(
            designtokens::typography::valueCompact)));
        hexEditor.setJustification(juce::Justification::centredLeft);
        hexEditor.setInputRestrictions(7, "0123456789abcdefABCDEF#");
        hexEditor.setIndents(6, 4);
        hexEditor.setText("#84FFE5", false);
        hexEditor.onTextChange = [this] { handleHexChange(); };
        hexEditor.onFocusLost = [this]
        {
            updating = true;
            hexEditor.setText(
                "#" + polytheme::colourToHexString(currentColour).toUpperCase(),
                false);
            updating = false;
        };
        addAndMakeVisible(hexEditor);

        auto setupChannel = [this](juce::Label& label, MacroSixSlider& slider,
                                   juce::Label& valueLabel,
                                   const juce::String& channelText)
        {
            label.setText(channelText, juce::dontSendNotification);
            label.setFont(juce::Font(klangfont::options(
                designtokens::typography::valueCompact, juce::Font::bold)));
            label.setJustificationType(juce::Justification::centredLeft);
            addAndMakeVisible(label);

            slider.setSliderStyle(juce::Slider::LinearHorizontal);
            slider.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
            slider.setRange(0.0, 255.0, 1.0);
            slider.setDisplayDecimals(0);
            slider.setValue(128.0, juce::dontSendNotification);
            slider.setLookAndFeel(&editorLookAndFeel());
            slider.setTooltip("Highlight Color " + channelText);
            slider.onValueChange = [this] { handleRgbChange(); };
            slider.onDragStart = [this]
            {
                if (onAdjustingChanged != nullptr)
                    onAdjustingChanged(true);
            };
            slider.onDragEnd = [this]
            {
                flushPending();
                if (onAdjustingChanged != nullptr)
                    onAdjustingChanged(false);
            };
            addAndMakeVisible(slider);

            valueLabel.setFont(juce::Font(klangfont::options(
                designtokens::typography::valueCompact)));
            valueLabel.setJustificationType(juce::Justification::centredRight);
            valueLabel.setText("0", juce::dontSendNotification);
            addAndMakeVisible(valueLabel);
        };

        setupChannel(redLabel, redSlider, redValue, "R");
        setupChannel(greenLabel, greenSlider, greenValue, "G");
        setupChannel(blueLabel, blueSlider, blueValue, "B");

        auto setupHsb = [this](juce::Label& label, MacroSixSlider& slider,
                               juce::Label& valueLabel,
                               const juce::String& channelText)
        {
            label.setText(channelText, juce::dontSendNotification);
            label.setFont(juce::Font(klangfont::options(
                designtokens::typography::valueCompact, juce::Font::bold)));
            label.setJustificationType(juce::Justification::centredLeft);
            addAndMakeVisible(label);

            slider.setSliderStyle(juce::Slider::LinearHorizontal);
            slider.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
            slider.setRange(0.0, 360.0, 1.0);
            slider.setDisplayDecimals(0);
            slider.setLookAndFeel(&editorLookAndFeel());
            slider.setTooltip("Highlight Color " + channelText);
            slider.onValueChange = [this] { handleHsbChange(); };
            slider.onDragStart = [this]
            {
                if (onAdjustingChanged != nullptr)
                    onAdjustingChanged(true);
            };
            slider.onDragEnd = [this]
            {
                flushPending();
                if (onAdjustingChanged != nullptr)
                    onAdjustingChanged(false);
            };
            addAndMakeVisible(slider);

            valueLabel.setFont(juce::Font(klangfont::options(
                designtokens::typography::valueCompact)));
            valueLabel.setJustificationType(juce::Justification::centredRight);
            valueLabel.setText("0", juce::dontSendNotification);
            addAndMakeVisible(valueLabel);
        };

        setupHsb(hueLabel, hueSlider, hueValue, "HUE");
        hueSlider.setRange(0.0, 360.0, 1.0);
        setupHsb(brightnessLabel, brightnessSlider, brightnessValue,
                 "BRIGHTNESS");
        brightnessSlider.setRange(0.0, 100.0, 1.0);
        setupHsb(saturationLabel, saturationSlider, saturationValue,
                 "SATURATION");
        saturationSlider.setRange(0.0, 100.0, 1.0);

        followButton.setButtonText("FOLLOW TEXT STYLING");
        followButton.setClickingTogglesState(true);
        followButton.setColour(juce::TextButton::buttonColourId, control);
        followButton.setColour(juce::TextButton::textColourOffId, accent);
        followButton.setLookAndFeel(&editorLookAndFeel());
        followButton.onClick = [this]
        {
            if (onFollowTextStyleChanged != nullptr)
                onFollowTextStyleChanged(followButton.getToggleState());
        };
        addAndMakeVisible(followButton);

        closeButton.setButtonText("Close");
        closeButton.setLookAndFeel(&editorLookAndFeel());
        closeButton.onClick = [this]
        {
            if (onClose != nullptr)
                onClose();
        };
        addAndMakeVisible(closeButton);

        setColourValue(polytheme::highlightColor);
        applyTheme();
    }

    void setColourValue(juce::Colour colour)
    {
        colour = colour.withAlpha(1.0f);

        // Ignore the echo of a colour this picker has just produced itself; it
        // would erase the remembered hue or saturation at black/greys.
        if (colour == currentColour)
            return;

        currentColour = colour;
        const auto saturation = colour.getSaturation();

        if (saturation > 0.0001f)
            currentHue = colour.getHue();

        updating = true;

        const auto r = (int) colour.getRed();
        const auto g = (int) colour.getGreen();
        const auto b = (int) colour.getBlue();

        if (! redSlider.isMouseButtonDown()
            && juce::roundToInt(redSlider.getValue()) != r)
            redSlider.setValue((double) r, juce::dontSendNotification);
        if (! greenSlider.isMouseButtonDown()
            && juce::roundToInt(greenSlider.getValue()) != g)
            greenSlider.setValue((double) g, juce::dontSendNotification);
        if (! blueSlider.isMouseButtonDown()
            && juce::roundToInt(blueSlider.getValue()) != b)
            blueSlider.setValue((double) b, juce::dontSendNotification);

        redValue.setText(juce::String(r), juce::dontSendNotification);
        greenValue.setText(juce::String(g), juce::dontSendNotification);
        blueValue.setText(juce::String(b), juce::dontSendNotification);

        if (! hueSlider.isMouseButtonDown())
            hueSlider.setValue((double)(currentHue * 360.0f),
                               juce::dontSendNotification);
        if (! brightnessSlider.isMouseButtonDown())
            brightnessSlider.setValue(
                (double)(colour.getBrightness() * 100.0f),
                juce::dontSendNotification);
        if (! saturationSlider.isMouseButtonDown())
            saturationSlider.setValue((double)(saturation * 100.0f),
                                      juce::dontSendNotification);
        updateHsbValueLabels();

        const auto hex = "#" + polytheme::colourToHexString(colour).toUpperCase();

        if (! hexEditor.hasKeyboardFocus(false)
            && hexEditor.getText().toUpperCase() != hex)
            hexEditor.setText(hex, false);

        updating = false;
        repaint();
    }

    juce::Colour getColourValue() const noexcept { return currentColour; }

    void setCloseText(const juce::String& text)
    {
        closeButton.setButtonText(text.isNotEmpty() ? text : "Close");
    }

    void setTitleText(const juce::String& text)
    {
        if (text.isNotEmpty())
            title.setText(text, juce::dontSendNotification);
    }

    void setFollowTextStyleText(const juce::String& text)
    {
        if (text.isNotEmpty())
            followButton.setButtonText(text);
    }

    void setFollowTextStyle(bool follow)
    {
        followButton.setToggleState(follow, juce::dontSendNotification);
    }

    bool getFollowTextStyle() const noexcept
    {
        return followButton.getToggleState();
    }

    void setDefaultColour(juce::Colour colour)
    {
        redSlider.setDoubleClickReturnValue(true, (double) colour.getRed());
        greenSlider.setDoubleClickReturnValue(true, (double) colour.getGreen());
        blueSlider.setDoubleClickReturnValue(true, (double) colour.getBlue());
        hueSlider.setDoubleClickReturnValue(true,
                                            (double) colour.getHue() * 360.0);
        brightnessSlider.setDoubleClickReturnValue(
            true, (double) colour.getBrightness() * 100.0);
        saturationSlider.setDoubleClickReturnValue(
            true, (double) colour.getSaturation() * 100.0);
    }

    void applyTheme()
    {
        polytheme::styleComponentForTheme(*this);

        // The shared TextEditor styling makes editors borderless; the hex
        // field needs a visible box inside the picker.
        hexEditor.setColour(juce::TextEditor::backgroundColourId, control);
        hexEditor.setColour(juce::TextEditor::textColourId, text);
        hexEditor.setColour(juce::TextEditor::outlineColourId, outline);
        hexEditor.setColour(juce::TextEditor::focusedOutlineColourId, accent);
        hexEditor.setColour(juce::TextEditor::highlightColourId,
                            roles::selectionFill());
        hexEditor.applyColourToAllText(text, true);
        for (auto* label : { &redLabel, &greenLabel, &blueLabel, &hueLabel,
                             &brightnessLabel, &saturationLabel })
            label->setColour(juce::Label::textColourId, accent);
        for (auto* value : { &redValue, &greenValue, &blueValue, &hueValue,
                             &brightnessValue, &saturationValue })
            value->setColour(juce::Label::textColourId, text);
        followButton.setColour(juce::TextButton::buttonColourId, control);
        followButton.setColour(juce::TextButton::textColourOffId, accent);
        repaint();
    }

    std::function<void(juce::Colour)> onColourChanged;
    std::function<void()> onClose;
    std::function<void(bool)> onAdjustingChanged;
    std::function<void(bool)> onFollowTextStyleChanged;

    void paint(juce::Graphics& g) override
    {
        const auto r = getLocalBounds();
if (editorUsesNewTheme()) {
        const auto rf = r.toFloat();
        g.setColour(klangtheme::color::surface::panel);
        g.fillRoundedRectangle(rf, klangtheme::geometry::radiusControl);
        g.setColour(klangtheme::color::border::hairline);
        g.drawRoundedRectangle(rf.reduced(0.5f), klangtheme::geometry::radiusControl,
                               klangtheme::geometry::strokeHairline);
} else {
        g.setColour(polytheme::menuSurface);
        g.fillRect(r);
        g.setColour(outline);
        g.drawRect(r, 1);
        g.setColour(accent);
        g.fillRect(r.getX(), r.getY(), r.getWidth(), 2);
}
    }

    void resized() override
    {
        auto body = getLocalBounds().reduced(10, 10);
        title.setBounds(body.removeFromTop(14));
        body.removeFromTop(8);

        auto hexRow = body.removeFromTop(26);
        hexLabel.setBounds(hexRow.removeFromLeft(34));
        hexEditor.setBounds(hexRow);
        body.removeFromTop(8);

        auto layoutChannel = [&body](juce::Label& label, MacroSixSlider& slider,
                                     juce::Label& value, int labelWidth)
        {
            auto row = body.removeFromTop(24);
            label.setBounds(row.removeFromLeft(labelWidth));
            row.removeFromLeft(2);
            value.setBounds(row.removeFromRight(34));
            row.removeFromRight(4);
            slider.setBounds(row);
            body.removeFromTop(4);
        };

        layoutChannel(redLabel, redSlider, redValue, 22);
        layoutChannel(greenLabel, greenSlider, greenValue, 22);
        layoutChannel(blueLabel, blueSlider, blueValue, 22);

        body.removeFromTop(2);
        layoutChannel(hueLabel, hueSlider, hueValue, 78);
        layoutChannel(brightnessLabel, brightnessSlider, brightnessValue, 78);
        layoutChannel(saturationLabel, saturationSlider, saturationValue, 78);

        body.removeFromTop(2);
        followButton.setBounds(body.removeFromTop(
            klangtheme::filmBase ? 24 : 26));

        body.removeFromTop(4);
        closeButton.setBounds(body.removeFromBottom(24));
    }

private:
    void handleRgbChange()
    {
        if (updating)
            return;

        const auto r = (int) juce::roundToInt(redSlider.getValue());
        const auto g = (int) juce::roundToInt(greenSlider.getValue());
        const auto b = (int) juce::roundToInt(blueSlider.getValue());

        redValue.setText(juce::String(r), juce::dontSendNotification);
        greenValue.setText(juce::String(g), juce::dontSendNotification);
        blueValue.setText(juce::String(b), juce::dontSendNotification);

        currentColour = juce::Colour((juce::uint8) r, (juce::uint8) g,
                                     (juce::uint8) b);
        const auto saturation = currentColour.getSaturation();

        if (saturation > 0.0001f)
            currentHue = currentColour.getHue();

        updating = true;
        hueSlider.setValue((double)(currentHue * 360.0f),
                           juce::dontSendNotification);
        brightnessSlider.setValue(
            (double)(currentColour.getBrightness() * 100.0f),
            juce::dontSendNotification);
        saturationSlider.setValue((double)(saturation * 100.0f),
                                  juce::dontSendNotification);
        updateHsbValueLabels();

        if (! hexEditor.hasKeyboardFocus(false))
            hexEditor.setText(
                "#" + polytheme::colourToHexString(currentColour).toUpperCase(),
                false);

        updating = false;
        repaint();

        if (onColourChanged != nullptr)
            onColourChanged(currentColour);
    }

    void handleHsbChange()
    {
        if (updating)
            return;

        currentHue = juce::jlimit(0.0f, 1.0f,
                                  (float) hueSlider.getValue() / 360.0f);
        const auto brightness = juce::jlimit(
            0.0f, 1.0f, (float) brightnessSlider.getValue() / 100.0f);
        const auto saturation = juce::jlimit(
            0.0f, 1.0f, (float) saturationSlider.getValue() / 100.0f);
        const auto colour =
            juce::Colour::fromHSV(currentHue, saturation, brightness, 1.0f);

        updateHsbValueLabels();

        const auto r = (int) colour.getRed();
        const auto g = (int) colour.getGreen();
        const auto b = (int) colour.getBlue();
        updating = true;
        redSlider.setValue((double) r, juce::dontSendNotification);
        greenSlider.setValue((double) g, juce::dontSendNotification);
        blueSlider.setValue((double) b, juce::dontSendNotification);
        redValue.setText(juce::String(r), juce::dontSendNotification);
        greenValue.setText(juce::String(g), juce::dontSendNotification);
        blueValue.setText(juce::String(b), juce::dontSendNotification);

        if (! hexEditor.hasKeyboardFocus(false))
            hexEditor.setText(
                "#" + polytheme::colourToHexString(colour).toUpperCase(), false);
        updating = false;

        const bool changed = colour != currentColour;
        currentColour = colour;
        repaint();

        if (changed && onColourChanged != nullptr)
            onColourChanged(currentColour);
    }

    void updateHsbValueLabels()
    {
        const auto hueDegrees =
            juce::roundToInt(hueSlider.getValue()) % 360;
        hueValue.setText(juce::String(hueDegrees)
                             + juce::String::fromUTF8("\xc2\xb0"),
                         juce::dontSendNotification);
        brightnessValue.setText(
            juce::String(juce::roundToInt(brightnessSlider.getValue())) + "%",
            juce::dontSendNotification);
        saturationValue.setText(
            juce::String(juce::roundToInt(saturationSlider.getValue())) + "%",
            juce::dontSendNotification);
    }

    void handleHexChange()
    {
        if (updating)
            return;

        auto text = hexEditor.getText().trim().removeCharacters("#").trim();

        if (text.length() != 6)
            return;

        for (int i = 0; i < text.length(); ++i)
        {
            const auto c = text[i];

            if (! ((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f')
                   || (c >= 'A' && c <= 'F')))
                return;
        }

        const auto rgb = (juce::uint32) text.getHexValue32();
        const auto colour = juce::Colour(0xff000000u | (rgb & 0x00ffffffu));

        if (colour == currentColour)
            return;

        const auto saturation = colour.getSaturation();

        if (saturation > 0.0001f)
            currentHue = colour.getHue();

        updating = true;
        redSlider.setValue((double) colour.getRed(),
                           juce::dontSendNotification);
        greenSlider.setValue((double) colour.getGreen(),
                             juce::dontSendNotification);
        blueSlider.setValue((double) colour.getBlue(),
                            juce::dontSendNotification);
        redValue.setText(juce::String((int) colour.getRed()),
                         juce::dontSendNotification);
        greenValue.setText(juce::String((int) colour.getGreen()),
                           juce::dontSendNotification);
        blueValue.setText(juce::String((int) colour.getBlue()),
                          juce::dontSendNotification);
        hueSlider.setValue((double)(currentHue * 360.0f),
                           juce::dontSendNotification);
        brightnessSlider.setValue(
            (double)(colour.getBrightness() * 100.0f),
            juce::dontSendNotification);
        saturationSlider.setValue((double)(saturation * 100.0f),
                                  juce::dontSendNotification);
        updateHsbValueLabels();
        updating = false;

        currentColour = colour;
        repaint();

        if (onColourChanged != nullptr)
            onColourChanged(currentColour);
    }

    void flushPending()
    {
        // The overlay coalesces style changes; mouse-up still triggers its
        // flush through the normal drag-end path.
    }

    juce::Label title;
    juce::Label hexLabel;
    juce::TextEditor hexEditor;
    juce::Label redLabel, greenLabel, blueLabel;
    juce::Label redValue, greenValue, blueValue;
    juce::Label hueLabel, brightnessLabel, saturationLabel;
    juce::Label hueValue, brightnessValue, saturationValue;
    MacroSixSlider redSlider, greenSlider, blueSlider;
    MacroSixSlider hueSlider, brightnessSlider, saturationSlider;
    GuiSettingsButton followButton;
    FlashTextButton closeButton;
    juce::Colour currentColour { 0x00000000 };
    float currentHue = 0.0f;
    bool updating = false;
};

class GuiSettingsOverlay : public juce::Component,
                           private juce::Timer
{
public:
    explicit GuiSettingsOverlay(const GuiSettingsTexts& textsIn = {})
        : texts(textsIn)
    {
        panel.setFilmSideFloor(true);
        addAndMakeVisible(panel);

        // The link underline belongs to the panel now that the link is a child
        // of the scaled panel.
        panel.onPaint = [this](juce::Graphics& g)
        {
            const auto linkArea = linkLabel.getBounds();
            const auto linkBorder = linkLabel.getBorderSize();
            const juce::Font linkFont { linkLabel.getFont() };
            juce::GlyphArrangement linkGlyphs;
            linkGlyphs.addLineOfText(linkFont, linkLabel.getText(), 0.0f, 0.0f);
            const auto linkInk = linkGlyphs.getBoundingBox(
                0, linkGlyphs.getNumGlyphs(), true);

            if (linkInk.getWidth() > 0.0f)
            {
if (editorUsesNewTheme()) {
                g.setColour(klangtheme::color::text::labelGray);
}
                const float textX =
                    (float) linkArea.getX() + (float) linkBorder.getLeft();
                g.fillRect(textX + linkInk.getX(),
                           (float) linkArea.getBottom() - 1.0f,
                           linkInk.getWidth(), 1.0f);
            }

            // Section title hairlines, matching MacroSixSectionFrame in the
            // Master FX overlay: the rule starts after the caption text and
            // runs to the end of its section (stopping before the MONITOR
            // switch in the third column).
            const auto drawTitleRule = [&g](const juce::Label& label,
                                            int endX)
            {
                if (!label.isVisible() || label.getText().isEmpty())
                    return;

                const auto bounds = label.getBounds();
                const auto font = label.getFont();
                const float captionWidth =
                    juce::GlyphArrangement::getStringWidth(font,
                                                           label.getText());
                const float lineStart =
                    (float)bounds.getX() + captionWidth
                    + (float)designtokens::titleRuleTextGap;
                const float lineEnd = (float)endX;

                if (lineEnd > lineStart)
                {
if (editorUsesNewTheme()) {
                    g.setColour(klangtheme::color::border::hairline);
} else {
                    g.setColour(outline);
}
                    g.drawHorizontalLine(
                        bounds.getY() + designtokens::titleRuleOffset,
                        lineStart, lineEnd);
                }
            };

            const int fullEnd = panel.getWidth() - 24;
            drawTitleRule(themeCaption, fullEnd);
            drawTitleRule(textStyleCaption, brightnessSlider.getRight());
            drawTitleRule(backdropCaption, backdropBrightnessSlider.getRight());
            drawTitleRule(monitorCaption, monitorToggle.getX() - 8);
            drawTitleRule(numbersCaption, fullEnd);
            drawTitleRule(animationsCaption, fullEnd);
            drawTitleRule(folderCaption, fullEnd);
        };

        title.setText(texts.title, juce::dontSendNotification);
        title.setFont(juce::Font(klangfont::options(
            designtokens::typography::overlayTitle, juce::Font::bold)));
        title.setColour(juce::Label::textColourId, text);
        title.setJustificationType(juce::Justification::centredLeft);
        panel.addAndMakeVisible(title);

        themeCaption.setText(texts.theme, juce::dontSendNotification);
        styleCaptionLabel(themeCaption);
        panel.addAndMakeVisible(themeCaption);

        numbersCaption.setText(texts.valueLabels, juce::dontSendNotification);
        styleCaptionLabel(numbersCaption);
        panel.addAndMakeVisible(numbersCaption);

        animationsCaption.setText(texts.animations, juce::dontSendNotification);
        styleCaptionLabel(animationsCaption);
        panel.addAndMakeVisible(animationsCaption);

        folderCaption.setText(texts.folder, juce::dontSendNotification);
        styleCaptionLabel(folderCaption);
        panel.addAndMakeVisible(folderCaption);

        hintLabel.setText(texts.hint, juce::dontSendNotification);
        hintLabel.setFont(juce::Font(klangfont::options(designtokens::typography::body)));
        hintLabel.setColour(juce::Label::textColourId, dimText);
        hintLabel.setJustificationType(juce::Justification::centredLeft);
        panel.addAndMakeVisible(hintLabel);

        // Hint and reset sit in one row below the theme sliders; the note is
        // left-aligned while the reset button lines up with the right edge of
        // the "While Dragging" button above.
        styleHintLabel.setText(texts.themeHint, juce::dontSendNotification);
        styleHintLabel.setFont(juce::Font(klangfont::options(
            designtokens::typography::valueCompact)));
        styleHintLabel.setColour(juce::Label::textColourId, dimText);
        styleHintLabel.setJustificationType(juce::Justification::centredLeft);
        panel.addAndMakeVisible(styleHintLabel);

        textStyleCaption.setText(texts.textStyle, juce::dontSendNotification);
        styleCaptionLabel(textStyleCaption);
        panel.addAndMakeVisible(textStyleCaption);

        highlightCaption.setText(texts.highlight, juce::dontSendNotification);
        styleCaptionLabel(highlightCaption);
        panel.addAndMakeVisible(highlightCaption);

        highlightButton.setTooltip(texts.highlightColor);
        interaction::declare(highlightButton, interaction::Cursor::Hand,
                             interaction::Hover::None);
        panel.addAndMakeVisible(highlightButton);

        brightnessCaption.setText(texts.brightness, juce::dontSendNotification);
        styleCaptionLabel(brightnessCaption);
        panel.addAndMakeVisible(brightnessCaption);

        tintCaption.setText(texts.hue, juce::dontSendNotification);
        styleCaptionLabel(tintCaption);
        panel.addAndMakeVisible(tintCaption);

        textSaturationCaption.setText(texts.saturation,
                                      juce::dontSendNotification);
        styleCaptionLabel(textSaturationCaption);
        panel.addAndMakeVisible(textSaturationCaption);

        backdropCaption.setText(texts.backdrop, juce::dontSendNotification);
        styleCaptionLabel(backdropCaption);
        panel.addAndMakeVisible(backdropCaption);

        backdropBrightnessCaption.setText(texts.brightness,
                                          juce::dontSendNotification);
        styleCaptionLabel(backdropBrightnessCaption);
        panel.addAndMakeVisible(backdropBrightnessCaption);

        backdropTintCaption.setText(texts.hue, juce::dontSendNotification);
        styleCaptionLabel(backdropTintCaption);
        panel.addAndMakeVisible(backdropTintCaption);

        backdropSaturationCaption.setText(texts.saturation,
                                          juce::dontSendNotification);
        styleCaptionLabel(backdropSaturationCaption);
        panel.addAndMakeVisible(backdropSaturationCaption);

        auto setupTextSlider = [this](MacroSixSlider& s, double minimum,
                                      double maximum, double initial)
        {
            s.setSliderStyle(juce::Slider::LinearHorizontal);
            s.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
            s.setRange(minimum, maximum, 1.0);
            s.setDisplayDecimals(0);
            s.setDoubleClickReturnValue(true, initial);
            s.setValue(initial, juce::dontSendNotification);
            s.setPopupMenuEnabled(false);
            s.setLookAndFeel(&editorLookAndFeel());
            panel.addAndMakeVisible(s);
        };

        const auto tintText = [](double value)
        {
            return value < 0.0
                       ? juce::String("Off")
                       : juce::String(juce::roundToInt(value))
                             + juce::String::fromUTF8("\xc2\xb0");
        };

        setupTextSlider(brightnessSlider, 40.0, 160.0, 100.0);
        brightnessSlider.setValueSuffix("%");
        brightnessSlider.setShowZeroCentre(true);
        brightnessSlider.setShowZeroMarkerOnly(true);
        brightnessSlider.setCentreValue(100.0);
        brightnessSlider.onValueChange = [this] { notifyTextStyle(); };

        setupTextSlider(tintSlider, -1.0, 360.0, -1.0);
        tintSlider.textFromValueFunction = tintText;
        tintSlider.onValueChange = [this] { notifyTextStyle(); };
        tintSlider.updateText();

        setupTextSlider(textSaturationSlider, 0.0, 100.0, 45.0);
        textSaturationSlider.setValueSuffix("%");
        textSaturationSlider.onValueChange = [this] { notifyTextStyle(); };

        setupTextSlider(backdropBrightnessSlider, -100.0, 100.0, 100.0);
        backdropBrightnessSlider.setValueSuffix("%");
        backdropBrightnessSlider.onValueChange = [this]
        {
            notifyBackdropFromSliders();
        };

        setupTextSlider(backdropTintSlider, 0.0, 360.0, 0.0);
        backdropTintSlider.textFromValueFunction = tintText;
        backdropTintSlider.onValueChange = [this]
        {
            notifyBackdropFromSliders();
        };
        backdropTintSlider.updateText();

        setupTextSlider(backdropSaturationSlider, 0.0, 100.0, 35.0);
        backdropSaturationSlider.setValueSuffix("%");
        backdropSaturationSlider.onValueChange = [this]
        {
            notifyBackdropFromSliders();
        };

        // Monitor column: CRT look on top of the plain page. Off by default;
        // the toggle sits in the caption row, the three sliders mirror the
        // colour columns below it.
        monitorCaption.setText(texts.monitor, juce::dontSendNotification);
        styleCaptionLabel(monitorCaption);
        panel.addAndMakeVisible(monitorCaption);

        monitorToggle.setButtonText(texts.monitorOn);
        monitorToggle.setClickingTogglesState(true);
        monitorToggle.setColour(juce::TextButton::buttonColourId, control);
        monitorToggle.setColour(juce::TextButton::buttonOnColourId, accent);
        monitorToggle.setColour(juce::TextButton::textColourOffId, dimText);
        monitorToggle.setColour(juce::TextButton::textColourOnId, background);
        monitorToggle.setLookAndFeel(&editorLookAndFeel());
        monitorToggle.setTooltip(texts.monitorHint);
        interaction::declare(monitorToggle, interaction::Cursor::Hand,
                             interaction::Hover::None);
        panel.addAndMakeVisible(monitorToggle);

        curveCaption.setText(texts.curvature, juce::dontSendNotification);
        styleCaptionLabel(curveCaption);
        panel.addAndMakeVisible(curveCaption);

        scanCaption.setText(texts.scanlines, juce::dontSendNotification);
        styleCaptionLabel(scanCaption);
        panel.addAndMakeVisible(scanCaption);

        glowCaption.setText(texts.glow, juce::dontSendNotification);
        styleCaptionLabel(glowCaption);
        panel.addAndMakeVisible(glowCaption);

        setupTextSlider(curveSlider, 0.0, 15.0, 0.0);
        curveSlider.setValueSuffix("%");
        curveSlider.onValueChange = [this] { notifyMonitor(); };

        setupTextSlider(scanSlider, 0.0, 100.0, 25.0);
        scanSlider.setValueSuffix("%");
        scanSlider.onValueChange = [this] { notifyMonitor(); };

        setupTextSlider(glowSlider, 0.0, 50.0, 0.0);
        glowSlider.setValueSuffix("%");
        glowSlider.onValueChange = [this] { notifyMonitor(); };

        auto bindValueLabel = [this](MacroSixSlider& slider, juce::Label& label,
                                     const juce::String& title)
        {
            label.setJustificationType(juce::Justification::centredLeft);

            slider.onDragStart = [this, &slider, &label, title]
            {
                beginValueDisplay(slider, label, title);
            };
            slider.onDragEnd = [this] { endValueDisplay(); };
            slider.onRightMouse = [this, &slider, &label, title](bool down)
            {
                if (down)
                    beginValueDisplay(slider, label, title);
                else
                    endValueDisplay();
            };
        };

        bindValueLabel(brightnessSlider, brightnessCaption, texts.brightness);
        bindValueLabel(tintSlider, tintCaption, texts.hue);
        bindValueLabel(textSaturationSlider, textSaturationCaption,
                       texts.saturation);
        bindValueLabel(backdropBrightnessSlider, backdropBrightnessCaption,
                       texts.brightness);
        bindValueLabel(backdropTintSlider, backdropTintCaption, texts.hue);
        bindValueLabel(backdropSaturationSlider, backdropSaturationCaption,
                       texts.saturation);

        bindValueLabel(curveSlider, curveCaption, texts.curvature);
        bindValueLabel(scanSlider, scanCaption, texts.scanlines);
        bindValueLabel(glowSlider, glowCaption, texts.glow);

        brightnessSlider.setTooltip(texts.textStyle + ": " + texts.brightness);
        tintSlider.setTooltip(texts.textStyle + ": " + texts.hue);
        textSaturationSlider.setTooltip(texts.textStyle + ": "
                                        + texts.saturation);
        backdropBrightnessSlider.setTooltip(texts.backdrop + ": "
                                            + texts.brightness);
        backdropTintSlider.setTooltip(texts.backdrop + ": " + texts.color
                                      + " / " + texts.hue);
        backdropSaturationSlider.setTooltip(texts.backdrop + ": "
                                            + texts.saturation);
        curveSlider.setTooltip(texts.monitor + ": " + texts.curvature);
        scanSlider.setTooltip(texts.monitor + ": " + texts.scanlines);
        glowSlider.setTooltip(texts.monitor + ": " + texts.glow);

        auto setup = [this](juce::TextButton& button, const juce::String& text)
        {
            button.setButtonText(text);
            button.setClickingTogglesState(false);
            button.setColour(juce::TextButton::buttonColourId, control);
            button.setColour(juce::TextButton::buttonOnColourId, accent);
            button.setColour(juce::TextButton::textColourOffId, accent);
            button.setColour(juce::TextButton::textColourOnId, background);
            button.setLookAndFeel(&editorLookAndFeel());
            interaction::declare(button, interaction::Cursor::Hand,
                                 interaction::Hover::None);
            panel.addAndMakeVisible(button);
        };

        // Display order: Film (when compiled in) first, then Dark, Mid-Dark,
        // Cream. The experimental video theme stays last when compiled in.
#if KLANG_FILM_THEME
        setup(filmButton, texts.film);
#if KLANG_VIDEO_THEME
        filmButton.setV05SegmentGroup(0, 5, false);
        darkButton.setV05SegmentGroup(1, 5, false);
        midDarkButton.setV05SegmentGroup(2, 5, false);
        paperButton.setV05SegmentGroup(3, 5, false);
        videoButton.setV05SegmentGroup(4, 5, false);
#else
        filmButton.setV05SegmentGroup(0, 4, false);
        darkButton.setV05SegmentGroup(1, 4, false);
        midDarkButton.setV05SegmentGroup(2, 4, false);
        paperButton.setV05SegmentGroup(3, 4, false);
#endif
#elif KLANG_VIDEO_THEME
        darkButton.setV05SegmentGroup(0, 4, false);
        midDarkButton.setV05SegmentGroup(1, 4, false);
        paperButton.setV05SegmentGroup(2, 4, false);
        videoButton.setV05SegmentGroup(3, 4, false);
#else
        darkButton.setV05SegmentGroup(0, 3, false);
        midDarkButton.setV05SegmentGroup(1, 3, false);
        paperButton.setV05SegmentGroup(2, 3, false);
#endif
        setup(darkButton, texts.dark);
        setup(midDarkButton, texts.midDark);
        setup(paperButton, texts.paper);
#if KLANG_VIDEO_THEME
        setup(videoButton, texts.video);
#endif
        setup(hideButton, texts.hidden);
        setup(dragButton, texts.dragging);
        hideButton.setV05SegmentGroup(0, 2, false);
        dragButton.setV05SegmentGroup(1, 2, false);
        setup(animOffButton, texts.animationsOff);
        setup(animOnButton, texts.animationsOn);
        setup(animIconButton, texts.animationsIcon);
        animOffButton.setV05SegmentGroup(0, 3, false);
        animOnButton.setV05SegmentGroup(1, 3, false);
        animIconButton.setV05SegmentGroup(2, 3, false);
        animOffButton.setTooltip("Hide live graph animations completely");
        animOnButton.setTooltip(
            "Always show live graph animations (learning aid for beginners)");
        animIconButton.setTooltip(
            "Show a hover icon in each graph to toggle its animation");
        setup(rescanButton, texts.rescan);
        setup(openFolderButton, texts.openFolder);
        setup(loadThemeButton, texts.loadTheme);
        setup(saveThemeButton, texts.saveTheme);
        setup(resetStyleButton, texts.reset);
        setup(closeButton, texts.close);

        highlightPicker.setCloseText(texts.close);
        highlightPicker.setTitleText(texts.highlightColor);
        highlightPicker.setFollowTextStyleText(texts.followTextStyle);
        highlightPicker.onFollowTextStyleChanged = [this](bool follow)
        {
            if (onHighlightFollowTextStyleChanged != nullptr)
                onHighlightFollowTextStyleChanged(follow);
        };
        highlightPicker.onColourChanged = [this](juce::Colour colour)
        {
            highlightButton.setColourValue(colour);
            highlightColorPending = true;

            if (! isTimerRunning())
                startTimerHz(60);
        };
        highlightPicker.onClose = [this] { hideHighlightPicker(); };
        highlightPicker.onAdjustingChanged = [this](bool adjusting)
        {
            if (! adjusting)
                flushPendingStyle();

            setAdjustingStyle(adjusting);
        };
        panel.addAndMakeVisible(highlightPicker);
        highlightPicker.setVisible(false);
        highlightButton.onClick = [this]
        {
            if (highlightPicker.isVisible())
                hideHighlightPicker();
            else
                showHighlightPicker();
        };

        rescanButton.setTooltip(
            "Reload presets, tooltips, tutorials and UI style from Documents/KLANG");
        openFolderButton.setTooltip("Open the KLANG user folder (Documents/KLANG)");
        loadThemeButton.setTooltip("Load a theme XML file into the selected slot");
        saveThemeButton.setTooltip("Save the selected slot as a theme XML file");
        resetStyleButton.setTooltip("Reset the selected slot to its saved default");
#if KLANG_VIDEO_THEME
        videoButton.setTooltip("Inverse palette with the looping video backdrop");
#endif
#if KLANG_FILM_THEME
        filmButton.setTooltip("Film theme: 2D film grain, matte crimson panels, white ink");
        filmButton.onClick = [this]
        {
            hideHighlightPicker();
            if (onThemeSelected) onThemeSelected(polytheme::themeFilm);
        };
#endif
        rescanButton.onClick = [this] { if (onRescan) onRescan(); };
        openFolderButton.onClick = [this] { if (onOpenFolder) onOpenFolder(); };
        loadThemeButton.onClick = [this] { if (onLoadTheme) onLoadTheme(); };
        saveThemeButton.onClick = [this] { if (onSaveTheme) onSaveTheme(); };
        resetStyleButton.onClick = [this] { if (onResetStyle) onResetStyle(); };

        closeButton.setColour(juce::TextButton::textColourOffId, text);

        versionLabel.setJustificationType(juce::Justification::centredLeft);
        versionLabel.setFont(juce::Font(klangfont::options(designtokens::typography::body)));
        versionLabel.setColour(juce::Label::textColourId, dimText);
        panel.addAndMakeVisible(versionLabel);

        linkLabel.setFont(juce::Font(klangfont::options(designtokens::typography::body)));
        linkLabel.setColour(juce::Label::textColourId, accent);
        linkLabel.setTooltip("Open project page");
        linkLabel.onClick = [this]
        {
            if (linkUrl.isNotEmpty())
                juce::URL(linkUrl).launchInDefaultBrowser();
        };
        panel.addAndMakeVisible(linkLabel);

        // Optional open-source credits under the project link. Hidden unless a
        // plugin supplies them, so the shared overlay stays generic.
        creditsTitle.setFont(
            juce::Font(klangfont::options(designtokens::typography::heading, juce::Font::bold)));
        creditsTitle.setColour(juce::Label::textColourId, accent);
        creditsTitle.setJustificationType(juce::Justification::centredLeft);
        creditsTitle.setInterceptsMouseClicks(false, false);
        panel.addAndMakeVisible(creditsTitle);
        creditsTitle.setVisible(false);

        for (auto& line : creditLines)
        {
            line.setFont(juce::Font(klangfont::options(
                designtokens::typography::valueCompact)));
            line.setColour(juce::Label::textColourId, dimText);
            line.setJustificationType(juce::Justification::centredLeft);
            line.setInterceptsMouseClicks(false, false);
            panel.addAndMakeVisible(line);
            line.setVisible(false);
        }

        for (auto& line : creditLinesRight)
        {
            line.setFont(juce::Font(klangfont::options(
                designtokens::typography::valueCompact)));
            line.setColour(juce::Label::textColourId, dimText);
            line.setJustificationType(juce::Justification::centredLeft);
            line.setInterceptsMouseClicks(false, false);
            panel.addAndMakeVisible(line);
            line.setVisible(false);
        }

        darkButton.onClick = [this]
        {
            hideHighlightPicker();
            if (onThemeSelected) onThemeSelected(polytheme::themeDark);
        };
        monitorToggle.onClick = [this] { notifyMonitor(); };
        midDarkButton.onClick = [this]
        {
            hideHighlightPicker();
            if (onThemeSelected) onThemeSelected(polytheme::themeMidDark);
        };
        paperButton.onClick = [this]
        {
            hideHighlightPicker();
            if (onThemeSelected) onThemeSelected(polytheme::themePaper);
        };
#if KLANG_VIDEO_THEME
        videoButton.onClick = [this]
        {
            hideHighlightPicker();
            if (onThemeSelected) onThemeSelected(polytheme::themeVideo);
        };
#endif
        hideButton.onClick = [this] { if (onNumbersModeSelected) onNumbersModeSelected(0); };
        dragButton.onClick = [this] { if (onNumbersModeSelected) onNumbersModeSelected(1); };
        animOffButton.onClick = [this] { if (onAnimationModeSelected) onAnimationModeSelected(0); };
        animOnButton.onClick = [this] { if (onAnimationModeSelected) onAnimationModeSelected(1); };
        animIconButton.onClick = [this] { if (onAnimationModeSelected) onAnimationModeSelected(2); };
        closeButton.onClick = [this] { if (onClose) onClose(); };

#if ! KLANG_THEME_CUSTOMIZATION
        // Theme customization is an internal build option: hide the style
        // columns, highlight picker and load/save/reset row by default.
        for (auto* component :
             { static_cast<juce::Component*>(&textStyleCaption),
               static_cast<juce::Component*>(&highlightCaption),
               static_cast<juce::Component*>(&highlightButton),
               static_cast<juce::Component*>(&brightnessCaption),
               static_cast<juce::Component*>(&brightnessSlider),
               static_cast<juce::Component*>(&tintCaption),
               static_cast<juce::Component*>(&tintSlider),
               static_cast<juce::Component*>(&textSaturationCaption),
               static_cast<juce::Component*>(&textSaturationSlider),
               static_cast<juce::Component*>(&backdropCaption),
               static_cast<juce::Component*>(&backdropBrightnessCaption),
               static_cast<juce::Component*>(&backdropBrightnessSlider),
               static_cast<juce::Component*>(&backdropTintCaption),
               static_cast<juce::Component*>(&backdropTintSlider),
               static_cast<juce::Component*>(&backdropSaturationCaption),
               static_cast<juce::Component*>(&backdropSaturationSlider),
               static_cast<juce::Component*>(&monitorCaption),
               static_cast<juce::Component*>(&monitorToggle),
               static_cast<juce::Component*>(&curveCaption),
               static_cast<juce::Component*>(&curveSlider),
               static_cast<juce::Component*>(&scanCaption),
               static_cast<juce::Component*>(&scanSlider),
               static_cast<juce::Component*>(&glowCaption),
               static_cast<juce::Component*>(&glowSlider),
               static_cast<juce::Component*>(&styleHintLabel),
               static_cast<juce::Component*>(&loadThemeButton),
               static_cast<juce::Component*>(&saveThemeButton),
               static_cast<juce::Component*>(&resetStyleButton),
               static_cast<juce::Component*>(&highlightPicker) })
            component->setVisible(false);
#endif
    }

    std::function<void(int)> onThemeSelected;
    std::function<void(int)> onNumbersModeSelected;
    std::function<void(int)> onAnimationModeSelected;
    std::function<void()> onClose;
    std::function<void()> onRescan;
    std::function<void()> onOpenFolder;
    // Per-theme XML load/save and reset to factory defaults.
    std::function<void()> onLoadTheme;
    std::function<void()> onSaveTheme;
    std::function<void()> onResetStyle;
    // Brightness in percent (40..160), saturation in percent (0..100) and
    // tint hue in degrees; a negative hue means "Off".
    std::function<void(float, float, float)> onTextStyleChanged;
    // Highlight colour picker: RGB channels in 0..255.
    std::function<void(int, int, int)> onHighlightColorChanged;
    // Whether the highlight colour follows the text tint/brightness styling.
    std::function<void(bool)> onHighlightFollowTextStyleChanged;
    // Background colour picker: exact RGB value after BRIGHTNESS/SATURATION
    // adjustments were folded into the colour.
    std::function<void(juce::Colour)> onBackdropColorChanged;
    // CRT monitor look: enabled flag plus curvature, scanline and glow depth
    // in percent (0..15 / 0..100 / 0..50). Per theme like the colour controls.
    std::function<void(bool, float, float, float)> onMonitorChanged;

    void setHighlightColor(juce::Colour colour)
    {
        highlightButton.setColourValue(colour);
        highlightPicker.setColourValue(colour);
    }

    void setHighlightFollowTextStyle(bool follow)
    {
        highlightPicker.setFollowTextStyle(follow);
    }

    void setTextStyle(float brightnessPercent, float saturationPercent,
                      float tintHue)
    {
        // Leave the slider the user is currently dragging alone; writing it
        // back mid-drag can fight the mouse movement.
        if (activeValueSlider != &brightnessSlider)
            brightnessSlider.setValue(brightnessPercent,
                                      juce::dontSendNotification);

        if (activeValueSlider != &textSaturationSlider)
            textSaturationSlider.setValue(saturationPercent,
                                          juce::dontSendNotification);

        if (activeValueSlider != &tintSlider)
        {
            tintSlider.setValue(tintHue, juce::dontSendNotification);
            tintSlider.updateText();
        }
    }

    void setBackdropColor(juce::Colour colour, juce::Colour defaultColour)
    {
        colour = colour.withAlpha(1.0f);

        // Ignore the echo of a colour the BACKGROUND sliders have just
        // produced themselves (the editor stores it as hex and hands the
        // same bytes straight back on every theme reapply). Writing the
        // slider positions back from that colour would re-derive HSB from
        // its 8-bit channels, which is lossy: at a dark value of e.g.
        // 15/255 the channel spread is only a few LSBs, so the recomputed
        // hue jumps by tens of degrees and the HUE slider visibly moved
        // while SATURATION was being dragged. The member starts out
        // transparent black (like the highlight picker's colour) so the
        // first genuine update after construction is never mistaken for
        // an echo. A genuinely different colour - theme load/switch,
        // reset - still syncs all three sliders below. While a backdrop
        // slider is being dragged, isBackdropSliderActive() additionally
        // keeps any incoming colour from moving the sliders at all.
        const bool echoOfSliderColour = colour == backdropColor;
        backdropColor = colour;

        if (! echoOfSliderColour
            && backdropColor.getSaturation() > 0.0001f
            && ! isBackdropSliderActive())
            backdropHue = backdropColor.getHue();

        if (! echoOfSliderColour)
            updateBackdropSlidersFromColour();

        const auto defaultBrightness =
            200.0 * (double) defaultColour.getBrightness() - 100.0;
        const auto defaultSaturation =
            100.0 * (double) defaultColour.getSaturation();
        backdropBrightnessSlider.setDoubleClickReturnValue(
            true, defaultBrightness);
        backdropTintSlider.setDoubleClickReturnValue(
            true, (double) defaultColour.getHue() * 360.0);
        backdropSaturationSlider.setDoubleClickReturnValue(
            true, defaultSaturation);
    }

    void setMonitorState(bool enabled, float curvePercent,
                         float scanPercent, float glowPercent)
    {
        monitorToggle.setToggleState(enabled, juce::dontSendNotification);
        monitorToggle.setButtonText(texts.monitorOn);
        updateMonitorSliderState(enabled);

        curveSlider.setValue(curvePercent, juce::dontSendNotification);
        scanSlider.setValue(scanPercent, juce::dontSendNotification);
        glowSlider.setValue(glowPercent, juce::dontSendNotification);
    }

    // Version string and project page shown at the bottom of the panel.
    void setAboutInfo(const juce::String& versionText, const juce::String& url)
    {
        versionLabel.setText(versionText, juce::dontSendNotification);

        if (url.isNotEmpty())
        {
            linkUrl = url;
            linkLabel.setText(url, juce::dontSendNotification);
        }
    }

    // Optional open-source credits, shown as a section below the project link.
    // Pass an empty list to keep the section hidden (default for polyPlaits).
    // With second-column lines the credits are laid out in two columns so
    // the block does not grow further downwards.
    void setOpenSourceCredits(const juce::String& heading,
                              const juce::StringArray& lines,
                              const juce::StringArray& secondColumnLines = juce::StringArray())
    {
        creditsTitle.setText(heading, juce::dontSendNotification);
        creditsTitle.setVisible(lines.size() > 0 || secondColumnLines.size() > 0);

        creditLineCount = juce::jmin((int)creditLines.size(), lines.size());

        for (int i = 0; i < (int)creditLines.size(); ++i)
        {
            const bool used = i < creditLineCount;
            creditLines[(size_t)i].setText(
                used ? lines[i] : juce::String(), juce::dontSendNotification);
            creditLines[(size_t)i].setVisible(used);
        }

        creditLineCountRight =
            juce::jmin((int)creditLinesRight.size(), secondColumnLines.size());

        for (int i = 0; i < (int)creditLinesRight.size(); ++i)
        {
            const bool used = i < creditLineCountRight;
            creditLinesRight[(size_t)i].setText(
                used ? secondColumnLines[i] : juce::String(),
                juce::dontSendNotification);
            creditLinesRight[(size_t)i].setVisible(used);
        }

        creditsVisible = creditLineCount > 0 || creditLineCountRight > 0;
        resized();
    }

    void setState(int themeIndex, int numbersMode, int animationMode)
    {
#if KLANG_FILM_THEME
        filmButton.setToggleState(themeIndex == polytheme::themeFilm,
                                  juce::dontSendNotification);
#endif
        darkButton.setToggleState(themeIndex == polytheme::themeDark,
                                  juce::dontSendNotification);
        midDarkButton.setToggleState(themeIndex == polytheme::themeMidDark,
                                  juce::dontSendNotification);
        paperButton.setToggleState(themeIndex == polytheme::themePaper,
                                   juce::dontSendNotification);
#if KLANG_VIDEO_THEME
        videoButton.setToggleState(themeIndex == polytheme::themeVideo,
                                    juce::dontSendNotification);
#endif
        hideButton.setToggleState(numbersMode == 0, juce::dontSendNotification);
        dragButton.setToggleState(numbersMode == 1, juce::dontSendNotification);
        animOffButton.setToggleState(animationMode == 0,
                                     juce::dontSendNotification);
        animOnButton.setToggleState(animationMode == 1,
                                    juce::dontSendNotification);
        animIconButton.setToggleState(animationMode == 2,
                                      juce::dontSendNotification);

        // Double-clicking a slider restores the factory default of the
        // currently selected theme.
        const auto defaults = polytheme::themeStyleDefaults(themeIndex);
        highlightPicker.setDefaultColour(
            polytheme::themeDefaultHighlightColour(themeIndex));
        highlightPicker.applyTheme();
        const auto defaultBackdrop =
            polytheme::themeDefaultBackdropColour(themeIndex);
        brightnessSlider.setDoubleClickReturnValue(true, defaults.textBrightness);
        textSaturationSlider.setDoubleClickReturnValue(true, defaults.textSaturation);
        tintSlider.setDoubleClickReturnValue(true, defaults.textTint);
        backdropBrightnessSlider.setDoubleClickReturnValue(
            true,
            200.0 * (double) defaultBackdrop.getBrightness() - 100.0);
        backdropTintSlider.setDoubleClickReturnValue(
            true, (double) defaultBackdrop.getHue() * 360.0);
        backdropSaturationSlider.setDoubleClickReturnValue(
            true, 100.0 * (double) defaultBackdrop.getSaturation());
        curveSlider.setDoubleClickReturnValue(true, defaults.monitorCurve);
        scanSlider.setDoubleClickReturnValue(true, defaults.monitorScan);
        glowSlider.setDoubleClickReturnValue(true, defaults.monitorGlow);

        versionLabel.setColour(juce::Label::textColourId, dimText);
        hintLabel.setColour(juce::Label::textColourId, dimText);
        styleHintLabel.setColour(juce::Label::textColourId, dimText);
        linkLabel.setColour(juce::Label::textColourId, accent);
        creditsTitle.setColour(juce::Label::textColourId, accent);

        for (auto& line : creditLines)
            line.setColour(juce::Label::textColourId, dimText);

        for (auto& line : creditLinesRight)
            line.setColour(juce::Label::textColourId, dimText);

        repaint();
    }

    void paint(juce::Graphics& g) override
    {
        // While a colour slider is being dragged, leave the rest of the
        // editor undimmed so the change can be judged on the real UI.
        if (! adjustingStyle)
            g.fillAll(roles::scrim());
    }

    void visibilityChanged() override
    {
        if (! isVisible())
            hideHighlightPicker();
    }

    void resized() override
    {
        constexpr float virtWidth = 660.0f;
        constexpr int creditLineHeight = 15;
        constexpr int creditLineGap = 2;
        const int creditRows = juce::jmax(creditLineCount, creditLineCountRight);
        const int creditsHeight =
            creditsVisible
                ? 14 + 6 + creditRows * creditLineHeight
                      + (creditRows > 0 ? (creditRows - 1) * creditLineGap : 0)
                : 0;
#if KLANG_THEME_CUSTOMIZATION
        constexpr float baseHeight = 610.0f;
        constexpr float creditsBase = 618.0f;
#else
        constexpr float baseHeight = 410.0f;
        constexpr float creditsBase = 426.0f; // +8 px air below the project link
#endif
        const float virtHeight =
            creditsVisible ? (float)(creditsBase + creditsHeight) : baseHeight;

        // Same scale factor as the main page (1220 x 696), so the overlay
        // grows and shrinks exactly with the editor content.
        const float scale = juce::jmin(
            (float)getWidth() / (float)designtokens::editorWidth,
            (float)getHeight() / (float)designtokens::editorHeight);
        const int ox = juce::roundToInt(((float)getWidth() - virtWidth * scale) * 0.5f);
        const int oy = juce::roundToInt(((float)getHeight() - virtHeight * scale) * 0.5f);

        panel.setBounds(ox, oy, (int)virtWidth, (int)virtHeight);
        panel.setTransform(juce::AffineTransform::scale(scale));
        visiblePanelBounds = { ox, oy, juce::roundToInt(virtWidth * scale),
                               juce::roundToInt(virtHeight * scale) };

        auto body = juce::Rectangle<int>(0, 0, (int)virtWidth, (int)virtHeight)
                        .reduced(24);

        title.setBounds(body.removeFromTop(20));
        body.removeFromTop(18);

        themeCaption.setBounds(body.removeFromTop(14));
        body.removeFromTop(8);

        // All overlay buttons derive from the section button height token
        // (26 px in film design pixels). This overlay's virtual 660-px canvas
        // is scaled by filmEditorHeight / editorHeight (~1.0747) at the
        // reference window, so the virtual row height is 24 px -> 25.8 px
        // ≈ 26 px and scales with the rest of the UI like the sections.
        const int buttonRowH =
            klangtheme::filmBase
                ? juce::jmax(1, juce::roundToInt(
                                    (float) klangtheme::film::layout::buttonHeight
                                    * (float) designtokens::editorHeight
                                    / (float) klangtheme::film::layout::editorHeight))
                : 30;

        auto themeRow = body.removeFromTop(buttonRowH);
        constexpr int gap = 10;
        const auto buttonFont = juce::Font(klangfont::options(
            juce::jmin(designtokens::typography::buttonMax,
                       (float) themeRow.getHeight()
                           * designtokens::typography::heightRatio)));
        const auto textWidth = [&buttonFont](const juce::String& text)
        {
            return juce::roundToInt(
                juce::GlyphArrangement::getStringWidth(buttonFont, text));
        };
        int themeLabelW = juce::jmax(textWidth(darkButton.getButtonText()),
                                     textWidth(midDarkButton.getButtonText()));
        themeLabelW = juce::jmax(themeLabelW,
                                 textWidth(paperButton.getButtonText()));
#if KLANG_FILM_THEME
        themeLabelW = juce::jmax(themeLabelW,
                                 textWidth(filmButton.getButtonText()));
#endif
        constexpr int themeCells =
            3 + (KLANG_FILM_THEME ? 1 : 0) + (KLANG_VIDEO_THEME ? 1 : 0);
        const int themeWidth = juce::jmin(
            juce::jmax(themeLabelW + 40, 104),
            juce::jmax(1, themeRow.getWidth() / themeCells));
        auto placeTheme = [&](juce::TextButton& button)
        {
            button.setBounds(themeRow.removeFromLeft(themeWidth));
        };
#if KLANG_FILM_THEME
        placeTheme(filmButton);
#endif
        placeTheme(darkButton);
        placeTheme(midDarkButton);
        placeTheme(paperButton);
#if KLANG_VIDEO_THEME
        themeLabelW = juce::jmax(themeLabelW,
                                 textWidth(videoButton.getButtonText()));
        placeTheme(videoButton);
#endif

#if KLANG_THEME_CUSTOMIZATION
        body.removeFromTop(14);

        // Title row is 30 px high so the MONITOR button can use the standard
        // button height; the slider rows start below it.
        auto styleBlock = body.removeFromTop(158);
        constexpr int styleGap = 20;
        const int styleWidth = (styleBlock.getWidth() - styleGap * 2) / 3;
        auto textColumn = styleBlock.removeFromLeft(styleWidth);
        styleBlock.removeFromLeft(styleGap);
        auto backdropColumn = styleBlock.removeFromLeft(styleWidth);
        styleBlock.removeFromLeft(styleGap);
        auto monitorColumn = styleBlock;

        auto layoutStyleColumn = [this](juce::Rectangle<int> column,
                                        juce::Label& caption,
                                        bool withHighlight,
                                        juce::Label& hueLabel,
                                        MacroSixSlider& hue,
                                        juce::Label& brightnessLabel,
                                        MacroSixSlider& brightness,
                                        juce::Label& saturationLabel,
                                        MacroSixSlider& saturation)
        {
            caption.setBounds(column.removeFromTop(14));
            column.removeFromTop(22);

            if (withHighlight)
            {
                auto row = column.removeFromTop(
                    klangtheme::filmBase ? buttonRowH : 26);
                highlightCaption.setBounds(row.removeFromLeft(80));
                highlightButton.setBounds(row);
                column.removeFromTop(6);
            }
            // Without the highlight row (BACKGROUND) the HUE row follows
            // the caption gap directly, lining up with the MONITOR
            // column's first slider row instead of the text column's.

            auto row = column.removeFromTop(26);
            hueLabel.setBounds(row.removeFromLeft(80));
            hue.setBounds(row);

            column.removeFromTop(6);

            row = column.removeFromTop(26);
            brightnessLabel.setBounds(row.removeFromLeft(80));
            brightness.setBounds(row);

            column.removeFromTop(6);

            row = column.removeFromTop(26);
            saturationLabel.setBounds(row.removeFromLeft(80));
            saturation.setBounds(row);
        };

        layoutStyleColumn(textColumn, textStyleCaption, true, tintCaption,
                          tintSlider, brightnessCaption, brightnessSlider,
                          textSaturationCaption, textSaturationSlider);
        layoutStyleColumn(backdropColumn, backdropCaption, false,
                          backdropTintCaption, backdropTintSlider,
                          backdropBrightnessCaption, backdropBrightnessSlider,
                          backdropSaturationCaption, backdropSaturationSlider);

        constexpr int pickerWidth = 232;
        constexpr int pickerHeight = 306;
        highlightPicker.setBounds(
            juce::jmin((int) virtWidth - 24 - pickerWidth,
                       highlightButton.getRight() + 8),
            juce::jmax(0, highlightButton.getY() - 2), pickerWidth,
            pickerHeight);

        // Monitor column: caption row with its own ON switch, then the same
        // three slider rows as the colour columns. The switch uses the standard
        // 30 px button height.
        {
            auto captionCell = monitorColumn.removeFromTop(buttonRowH);
            monitorCaption.setBounds(captionCell.withHeight(14));
            monitorToggle.setBounds(captionCell.getRight() - 46,
                                    captionCell.getY(), 46, buttonRowH);
            monitorColumn.removeFromTop(6);

            auto row = monitorColumn.removeFromTop(26);
            curveCaption.setBounds(row.removeFromLeft(80));
            curveSlider.setBounds(row);
            monitorColumn.removeFromTop(6);

            row = monitorColumn.removeFromTop(26);
            scanCaption.setBounds(row.removeFromLeft(80));
            scanSlider.setBounds(row);
            monitorColumn.removeFromTop(6);

            row = monitorColumn.removeFromTop(26);
            glowCaption.setBounds(row.removeFromLeft(80));
            glowSlider.setBounds(row);
        }

        // One row under the sliders: note on the left, theme actions on the right.
        body.removeFromTop(8);
        auto styleHintRow = body.removeFromTop(buttonRowH);
        constexpr int themeActionWidth = 104;
        resetStyleButton.setBounds(styleHintRow.removeFromRight(110));
        styleHintRow.removeFromRight(gap);
        saveThemeButton.setBounds(styleHintRow.removeFromRight(themeActionWidth));
        styleHintRow.removeFromRight(gap);
        loadThemeButton.setBounds(styleHintRow.removeFromRight(themeActionWidth));
        styleHintRow.removeFromRight(gap);
        styleHintLabel.setBounds(styleHintRow);

        body.removeFromTop(10);
#else
        body.removeFromTop(18);
#endif
        numbersCaption.setBounds(body.removeFromTop(14));
        body.removeFromTop(8);

        auto numbersRow = body.removeFromTop(buttonRowH);
if (editorUsesNewTheme()) {
        // Compact 2-cell segmented toggle: both cells equal width from the
        // widest label + padding, left-aligned; the rest of the row stays free.
        {
            const auto measureFont = juce::Font(klangfont::options(
                juce::jmin(designtokens::typography::buttonMax,
                           (float) numbersRow.getHeight()
                               * designtokens::typography::heightRatio)));
            const int labelW = juce::jmax(
                juce::roundToInt(juce::GlyphArrangement::getStringWidth(
                    measureFont, hideButton.getButtonText())),
                juce::roundToInt(juce::GlyphArrangement::getStringWidth(
                    measureFont, dragButton.getButtonText())));
            const int cellWidth = juce::jmin(
                labelW + 28, juce::jmax(1, numbersRow.getWidth() / 2));
            hideButton.setBounds(numbersRow.removeFromLeft(cellWidth));
            dragButton.setBounds(numbersRow.removeFromLeft(cellWidth));
        }
} else {
        const int numbersWidth = (numbersRow.getWidth() - gap) / 2;
        hideButton.setBounds(numbersRow.removeFromLeft(numbersWidth));
        numbersRow.removeFromLeft(gap);
        dragButton.setBounds(numbersRow);
}

        body.removeFromTop(10);
        hintLabel.setBounds(body.removeFromTop(18));

        body.removeFromTop(10);
        animationsCaption.setBounds(body.removeFromTop(14));
        body.removeFromTop(8);

        auto animationsRow = body.removeFromTop(buttonRowH);
        if (editorUsesNewTheme())
        {
            const auto measureFont = juce::Font(klangfont::options(
                juce::jmin(designtokens::typography::buttonMax,
                           (float) animationsRow.getHeight()
                               * designtokens::typography::heightRatio)));
            const int labelW =
                juce::jmax(textWidth(animOffButton.getButtonText()),
                           juce::jmax(textWidth(animOnButton.getButtonText()),
                                      textWidth(animIconButton.getButtonText())));
            const int cellWidth = juce::jmin(
                labelW + 28,
                juce::jmax(1, animationsRow.getWidth() / 3));
            animOffButton.setBounds(animationsRow.removeFromLeft(cellWidth));
            animOnButton.setBounds(animationsRow.removeFromLeft(cellWidth));
            animIconButton.setBounds(animationsRow.removeFromLeft(cellWidth));
        }
        else
        {
            const int cellWidth =
                (animationsRow.getWidth() - gap * 2) / 3;
            animOffButton.setBounds(animationsRow.removeFromLeft(cellWidth));
            animationsRow.removeFromLeft(gap);
            animOnButton.setBounds(animationsRow.removeFromLeft(cellWidth));
            animationsRow.removeFromLeft(gap);
            animIconButton.setBounds(animationsRow);
        }

        body.removeFromTop(10);
        folderCaption.setBounds(body.removeFromTop(14));
        body.removeFromTop(8);

        auto folderRow = body.removeFromTop(buttonRowH);
        const int folderLabelW = juce::jmax(
            textWidth(rescanButton.getButtonText()),
            textWidth(openFolderButton.getButtonText()));
        const int folderWidth = juce::jmin(
            juce::jmax(folderLabelW + 40, 120),
            juce::jmax(1, (folderRow.getWidth() - gap) / 2));
        rescanButton.setBounds(folderRow.removeFromLeft(folderWidth));
        folderRow.removeFromLeft(gap);
        openFolderButton.setBounds(folderRow.removeFromLeft(folderWidth));

        body.removeFromTop(10);
        auto aboutRow = body.removeFromTop(40);
        versionLabel.setBounds(aboutRow.removeFromTop(18));
        aboutRow.removeFromTop(2); // link sits closer to its version number
        linkLabel.setBounds(aboutRow.removeFromTop(18));

        if (creditsVisible)
        {
            body.removeFromTop(14); // clearer separation before credits
            auto creditsBlock = body.removeFromTop(creditsHeight);
            creditsTitle.setBounds(creditsBlock.removeFromTop(14));
            creditsBlock.removeFromTop(6);

            if (creditLineCountRight > 0)
            {
                // Two columns: each column carries its own lines, rows are
                // aligned across the columns. The left column is narrower
                // than half the block (the credit lines are short), which
                // keeps the columns close together and leaves clear space
                // before the Close button at the bottom right.
                constexpr int columnGap = 12;
                const int leftWidth =
                    (creditsBlock.getWidth() - columnGap) * 40 / 100;
                auto leftColumn = creditsBlock.removeFromLeft(leftWidth);
                creditsBlock.removeFromLeft(columnGap);
                auto rightColumn = creditsBlock;

                for (int i = 0; i < creditLineCount; ++i)
                {
                    creditLines[(size_t)i].setBounds(
                        leftColumn.removeFromTop(creditLineHeight));

                    if (i + 1 < creditLineCount)
                        leftColumn.removeFromTop(creditLineGap);
                }

                for (int i = 0; i < creditLineCountRight; ++i)
                {
                    creditLinesRight[(size_t)i].setBounds(
                        rightColumn.removeFromTop(creditLineHeight));

                    if (i + 1 < creditLineCountRight)
                        rightColumn.removeFromTop(creditLineGap);
                }
            }
            else
            {
                for (int i = 0; i < creditLineCount; ++i)
                {
                    creditLines[(size_t)i].setBounds(
                        creditsBlock.removeFromTop(creditLineHeight));

                    if (i + 1 < creditLineCount)
                        creditsBlock.removeFromTop(creditLineGap);
                }
            }
        }

        // The Close button sits in the bottom-right corner of the panel
        // content (same 24-virt margin as the other panel edges), not tied
        // to the last credits line.
        closeButton.setBounds(body.getRight() - 120,
                              body.getBottom() - buttonRowH, 120,
                              buttonRowH);
    }

    void mouseDown(const juce::MouseEvent& e) override
    {
        if (!visiblePanelBounds.contains(e.getPosition()) && onClose != nullptr)
            onClose();
    }

private:
    juce::Rectangle<int> visiblePanelBounds;

    void showHighlightPicker()
    {
        highlightPicker.setVisible(true);
        highlightPicker.toFront(false);
    }

    void hideHighlightPicker()
    {
        if (highlightPicker.isVisible())
            highlightPicker.setVisible(false);
    }

    bool isBackdropSliderActive() const
    {
        return activeValueSlider == &backdropBrightnessSlider
            || activeValueSlider == &backdropTintSlider
            || activeValueSlider == &backdropSaturationSlider;
    }

    void updateBackdropSlidersFromColour()
    {
        // Same rule as in setBackdropColor(): never write slider positions
        // back while a BACKGROUND slider is being dragged. The colour then
        // came from those very sliders (through the editor's hex
        // round-trip), and re-deriving HSB from its 8-bit channels is
        // lossy, so it would move the two sliders the user is not touching
        // - most visibly HUE on dark backgrounds, where a 1-LSB channel
        // difference already shifts the hue by tens of degrees. External
        // changes (theme load/switch) still update all three sliders
        // because no backdrop slider is active then.
        if (isBackdropSliderActive())
            return;

        backdropBrightnessSlider.setValue(
            200.0 * (double) backdropColor.getBrightness() - 100.0,
            juce::dontSendNotification);

        backdropTintSlider.setValue((double) backdropHue * 360.0,
                                    juce::dontSendNotification);
        backdropTintSlider.updateText();

        backdropSaturationSlider.setValue(
            100.0 * (double) backdropColor.getSaturation(),
            juce::dontSendNotification);
    }

    void notifyTextStyle()
    {
        updateActiveValue();

        // Coalesce bursts of slider steps: the full theme restyle is too
        // expensive to run on every mouse event. The timer applies the latest
        // values at ~60 Hz instead.
        textStylePending = true;

        if (! isTimerRunning())
            startTimerHz(60);
    }

    void notifyBackdropFromSliders()
    {
        updateActiveValue();

        backdropHue = juce::jlimit(
            0.0f, 1.0f, (float) backdropTintSlider.getValue() / 360.0f);
        const auto saturation = juce::jlimit(
            0.0f, 1.0f, (float) backdropSaturationSlider.getValue() / 100.0f);
        const auto value = juce::jlimit(
            0.0f, 1.0f,
            ((float) backdropBrightnessSlider.getValue() + 100.0f) / 200.0f);
        backdropColor = juce::Colour::fromHSV(
            backdropHue, saturation, value, 1.0f);
        backdropColorPending = true;

        if (! isTimerRunning())
            startTimerHz(60);
    }

    void notifyMonitor()
    {
        updateActiveValue();
        updateMonitorSliderState(monitorToggle.getToggleState());

        if (onMonitorChanged != nullptr)
            onMonitorChanged(monitorToggle.getToggleState(),
                             (float) curveSlider.getValue(),
                             (float) scanSlider.getValue(),
                             (float) glowSlider.getValue());
    }

    void timerCallback() override
    {
        if (textStylePending)
        {
            textStylePending = false;

            if (onTextStyleChanged != nullptr)
                onTextStyleChanged((float) brightnessSlider.getValue(),
                                   (float) textSaturationSlider.getValue(),
                                   (float) tintSlider.getValue());
        }

        if (backdropColorPending)
        {
            backdropColorPending = false;

            if (onBackdropColorChanged != nullptr)
                onBackdropColorChanged(backdropColor);
        }

        if (highlightColorPending)
        {
            highlightColorPending = false;

            if (onHighlightColorChanged != nullptr)
            {
                const auto colour = highlightPicker.getColourValue();
                onHighlightColorChanged((int) colour.getRed(),
                                        (int) colour.getGreen(),
                                        (int) colour.getBlue());
            }
        }

        if (! textStylePending && ! backdropColorPending
            && ! highlightColorPending)
            stopTimer();
    }

    // Applies the last pending step immediately (used on mouse-up so the final
    // value is never dropped when the drag ends between two timer ticks).
    void flushPendingStyle()
    {
        if (textStylePending || backdropColorPending || highlightColorPending)
            timerCallback();
    }

    void beginValueDisplay(MacroSixSlider& slider, juce::Label& label,
                           const juce::String& title)
    {
        activeValueSlider = &slider;
        activeValueLabel = &label;
        activeValueTitle = title;
        label.setText(slider.getTextFromValue(slider.getValue()),
                      juce::dontSendNotification);
        setAdjustingStyle(true);
    }

    void endValueDisplay()
    {
        flushPendingStyle();

        if (activeValueLabel != nullptr)
            activeValueLabel->setText(activeValueTitle,
                                      juce::dontSendNotification);

        activeValueSlider = nullptr;
        activeValueLabel = nullptr;
        activeValueTitle.clear();
        setAdjustingStyle(false);
    }

    void updateActiveValue()
    {
        if (activeValueSlider != nullptr && activeValueLabel != nullptr)
            activeValueLabel->setText(
                activeValueSlider->getTextFromValue(
                    activeValueSlider->getValue()),
                juce::dontSendNotification);
    }

    void updateMonitorSliderState(bool enabled)
    {
        for (auto* slider : { &curveSlider, &scanSlider, &glowSlider })
        {
            slider->setEnabled(enabled);
            slider->setAlpha(enabled ? 1.0f : 0.35f);
        }

        for (auto* caption : { &curveCaption, &scanCaption, &glowCaption })
            caption->setAlpha(enabled ? 1.0f : 0.35f);
    }

    void setAdjustingStyle(bool shouldAdjust)
    {
        if (adjustingStyle != shouldAdjust)
        {
            adjustingStyle = shouldAdjust;
            repaint();
        }
    }

    juce::Label title;
    juce::Label themeCaption;
    juce::Label textStyleCaption;
    juce::Label highlightCaption;
    HighlightColorButton highlightButton;
    HighlightColorPicker highlightPicker;
    juce::Label brightnessCaption;
    juce::Label tintCaption;
    juce::Label textSaturationCaption;
    juce::Label backdropCaption;
    juce::Label backdropBrightnessCaption;
    juce::Label backdropTintCaption;
    juce::Label backdropSaturationCaption;
    juce::Label numbersCaption;
    juce::Label animationsCaption;
    juce::Label folderCaption;
    juce::Label monitorCaption;
    juce::Label curveCaption;
    juce::Label scanCaption;
    juce::Label glowCaption;
    PolyOverlayPanel panel;
    GuiSettingsButton monitorToggle;
#if KLANG_FILM_THEME
    GuiSettingsButton filmButton;
#endif
    GuiSettingsButton darkButton;
    GuiSettingsButton midDarkButton;
    GuiSettingsButton paperButton;
#if KLANG_VIDEO_THEME
    GuiSettingsButton videoButton;
#endif
    GuiSettingsButton hideButton;
    GuiSettingsButton dragButton;
    GuiSettingsButton animOffButton;
    GuiSettingsButton animOnButton;
    GuiSettingsButton animIconButton;
    MacroSixSlider brightnessSlider;
    MacroSixSlider tintSlider;
    MacroSixSlider textSaturationSlider;
    MacroSixSlider backdropBrightnessSlider;
    MacroSixSlider backdropTintSlider;
    MacroSixSlider backdropSaturationSlider;
    // Transparent black until the first setBackdropColor() syncs the
    // sliders; see the echo guard there.
    juce::Colour backdropColor { 0x00000000 };
    float backdropHue = 0.0f;
    MacroSixSlider curveSlider;
    MacroSixSlider scanSlider;
    MacroSixSlider glowSlider;
    FlashTextButton rescanButton;
    FlashTextButton openFolderButton;
    FlashTextButton loadThemeButton;
    FlashTextButton saveThemeButton;
    FlashTextButton resetStyleButton;
    FlashTextButton closeButton;
    GuiSettingsTexts texts;
    juce::Label versionLabel;
    juce::Label hintLabel;
    juce::Label styleHintLabel;
    MacroSixLinkLabel linkLabel;
    juce::String linkUrl;
    juce::Label creditsTitle;
    std::array<juce::Label, 6> creditLines;
    std::array<juce::Label, 6> creditLinesRight;
    bool creditsVisible = false;
    int creditLineCount = 0;
    int creditLineCountRight = 0;
    bool adjustingStyle = false;
    bool textStylePending = false;
    bool backdropColorPending = false;
    bool highlightColorPending = false;
    MacroSixSlider* activeValueSlider = nullptr;
    juce::Label* activeValueLabel = nullptr;
    juce::String activeValueTitle;
};

// Two section titles side by side; the active one is underlined and the rest
// of the row is ruled like a normal section title.
// Vertical bar toggle for the mod matrix: dark when the slot is active, grey
// when it is bypassed.
class ModSlotSwitch : public juce::Button
{
public:
    ModSlotSwitch() : juce::Button("Mod slot enabled")
    {
        setClickingTogglesState(true);
        interaction::declare(*this, interaction::Cursor::Hand, interaction::Hover::None);
    }

    // Compact bar for the master FX group in the title bar: the vertical bar
    // keeps a small inset above and below (mod matrix rows use 1 px).
    void setCompactBar(bool shouldUseCompactBar)
    {
        compactBar = shouldUseCompactBar;
        repaint();
    }

    // Hover arrow-key operation: any arrow key toggles the switch.
    bool canStepWithArrowKeys() const { return isEnabled(); }

    bool arrowStep()
    {
        if (! canStepWithArrowKeys())
            return false;

        triggerClick();
        return true;
    }

    void paintButton(juce::Graphics& g, bool highlighted, bool /*down*/) override
    {
        juce::ignoreUnused(highlighted);
        const auto r = getLocalBounds().toFloat();
        const float barWidth = juce::jmin(6.0f, r.getWidth());
        // Mod matrix rows keep their 1 px inset; the compact master FX bar
        // gets a slightly larger one so it reads as a bar inside the frame
        // instead of a divider touching the top and bottom lines.
        const float barInset =
            klangtheme::filmBase ? 2.0f : (compactBar ? 4.0f : 1.0f);
        const float barHeight = juce::jmax(1.0f, r.getHeight() - barInset * 2.0f);
        const auto bar = juce::Rectangle<float>(
            r.getCentreX() - barWidth * 0.5f,
            r.getY() + barInset,
            barWidth, barHeight);

if (editorUsesNewTheme()) {
        if (klangtheme::filmBase)
        {
            if (! compactBar)
            {
                // Film mod-matrix row switch: the bounds are the exact
                // 4 x 16 bar cell. On = filled white bar, off = hollow
                // hairline outline (prototype disabled row).
                if (getToggleState())
                {
                    g.setColour(klangtheme::film::whitePrimary());
                    g.fillRect(r);
                }
                else
                {
                    g.setColour(klangtheme::film::whitePrimary().withAlpha(
                        klangtheme::film::alpha::border));
                    g.drawRect(r.reduced(0.5f), 1.0f);
                }

                return;
            }

            // Film compact master-FX bar: flat bar, on = full ink, off = dim.
            g.setColour(klangtheme::film::whitePrimary().withAlpha(
                getToggleState() ? 1.0f : 0.32f));
            g.fillRect(bar);
            return;
        }

        // V05 status bar: indicator ink when active, dashed border tone when
        // inactive, slightly rounded (prototype mod-matrix slot).
        g.setColour(getToggleState() ? klangtheme::color::indicator::ink
                                     : klangtheme::color::border::dashed);
        g.fillRoundedRectangle(bar, 1.0f);
} else {
        // On/off bars (master FX, mod matrix slots, overlay) use the accent
        // colour; the off state keeps the same hue at reduced alpha.
        if (getToggleState())
            g.setColour(roles::accentInk());
        else
            g.setColour(roles::trackFill());

        g.fillRect(bar);
}
    }

private:
    bool compactBar = false;
};

// Dashed placeholder that adds another row/slot to a section on demand.
class DashedAddButton : public juce::Component,
                        public juce::SettableTooltipClient
{
public:
    DashedAddButton()
    {
        interaction::declare(*this, interaction::Cursor::Hand, interaction::Hover::None);
    }

    std::function<void()> onClick;

    void paint(juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat().reduced(1.0f);
        const float dashes[] = { 6.0f, 4.0f };

if (klangtheme::filmBase)
        {
            // Film: thin hairline across the row with a centred "+", no
            // dashed box (prototype add-row). Hover brightens the whole row
            // area (soft white wash) plus both lines and the plus.
            const auto white = klangtheme::film::whitePrimary();
            if (hovering)
            {
                g.setColour(white.withAlpha(klangtheme::film::alpha::hover));
                g.fillRect(getLocalBounds().toFloat());
            }
            const float centreX = (float) getWidth() * 0.5f;
            const float centreY = (float) getHeight() * 0.5f;
            const float inset = 10.0f;
            const float gap = 16.0f;
            const float left = inset;
            const float right = (float) getWidth() - inset;

            if (right > left + gap * 2.0f + 2.0f)
            {
                g.setColour(white.withAlpha(
                    hovering ? klangtheme::film::alpha::labelText
                             : klangtheme::film::alpha::border));
                g.fillRect(left, centreY - 0.5f,
                           centreX - gap - left, 1.0f);
                g.fillRect(centreX + gap, centreY - 0.5f,
                           right - (centreX + gap), 1.0f);
            }

            const float arm = 11.0f;
            const float thickness = 1.6f;
            g.setColour(white.withAlpha(hovering ? 1.0f : 0.82f));
            g.fillRect(centreX - arm * 0.5f, centreY - thickness * 0.5f,
                       arm, thickness);
            g.fillRect(centreX - thickness * 0.5f, centreY - arm * 0.5f,
                       thickness, arm);
        }
else if (editorUsesNewTheme()) {
        // V05 dashed add slot: rounded dashed outline, 11 px plus icon; the
        // outline and plus brighten to labelGray on hover.
        juce::Path outline;
        outline.addRoundedRectangle(r, klangtheme::geometry::radiusControl);
        juce::Path dashed;
        juce::PathStrokeType(1.2f).createDashedStroke(dashed, outline, dashes, 2);

        const auto ink = hovering ? klangtheme::color::text::labelGray
                                  : klangtheme::color::border::dashed;
        g.setColour(ink);
        g.fillPath(dashed);

        const float centreX = r.getCentreX();
        const float centreY = r.getCentreY();
        constexpr float arm = 11.0f;
        constexpr float thickness = 2.0f;

        g.fillRect(centreX - arm * 0.5f, centreY - thickness * 0.5f,
                   arm, thickness);
        g.fillRect(centreX - thickness * 0.5f, centreY - arm * 0.5f,
                   thickness, arm);
} else {
        // Dimmed palette tone. Goes through the font/line styling so the
        // placeholder follows a custom tint like the rest of the matrix.
        g.setColour(roles::placeholderInk());
        g.drawDashedLine(juce::Line<float>(r.getTopLeft(), r.getTopRight()),
                         dashes, 2, 1.2f);
        g.drawDashedLine(juce::Line<float>(r.getTopRight(), r.getBottomRight()),
                         dashes, 2, 1.2f);
        g.drawDashedLine(juce::Line<float>(r.getBottomRight(), r.getBottomLeft()),
                         dashes, 2, 1.2f);
        g.drawDashedLine(juce::Line<float>(r.getBottomLeft(), r.getTopLeft()),
                         dashes, 2, 1.2f);

        const float centreX = r.getCentreX();
        const float centreY = r.getCentreY();
        constexpr float arm = 13.0f;
        constexpr float thickness = 4.0f;

        g.fillRect(centreX - arm * 0.5f, centreY - thickness * 0.5f,
                   arm, thickness);
        g.fillRect(centreX - thickness * 0.5f, centreY - arm * 0.5f,
                   thickness, arm);
}
    }

    void mouseUp(const juce::MouseEvent& e) override
    {
        if (e.mouseWasClicked() && onClick != nullptr)
            onClick();
    }

    void mouseEnter(const juce::MouseEvent&) override { setHovering(true); }
    void mouseExit(const juce::MouseEvent&) override { setHovering(false); }
    void mouseMove(const juce::MouseEvent&) override
    {
        setHovering(contains(getMouseXYRelative()));
    }

private:
    void setHovering(bool shouldHover)
    {
        if (hovering == shouldHover)
            return;

        hovering = shouldHover;
        repaint();
    }

    bool hovering = false;
};

// Page index in a section title row. Unlike SectionTitleSwitch the whole row
// is clickable, so the page can be changed without aiming at the number.
class SectionPageSwitch : public juce::Component
{
public:
    SectionPageSwitch()
    {
        interaction::declare(*this, interaction::Cursor::Hand, interaction::Hover::None);
    }

    void setPageCount(int count)
    {
        pageCount = juce::jmax(1, count);
        active = juce::jlimit(0, pageCount - 1, active);
        repaint();
    }

    void setActivePage(int index)
    {
        active = juce::jlimit(0, pageCount - 1, index);
        repaint();
    }

    int getActivePage() const noexcept { return active; }

    // Width of the page numbers plus their connector, used by the section
    // title so the rule stops with the same gap as on the left.
    float getContentWidth() const
    {
        if (pageCount < 2)
            return 0.0f;

        const juce::Font font = editorUsesNewTheme()
            ? klangSectionTitleFont()
            : juce::Font(klangfont::options(designtokens::typography::heading,
                                            juce::Font::bold));
        float totalWidth = pageGap * (float) (pageCount - 1);

        for (int i = 0; i < pageCount; ++i)
        {
            juce::GlyphArrangement glyphs;
            glyphs.addLineOfText(font, juce::String(i + 1), 0.0f, 0.0f);
            totalWidth += glyphs.getBoundingBox(0, glyphs.getNumGlyphs(), true)
                              .getWidth();
        }

        return totalWidth;
    }

    std::function<void(int)> onSelect;

    void paint(juce::Graphics& g) override
    {
        if (pageCount < 2)
            return;

        const juce::Font font = editorUsesNewTheme()
            ? klangSectionTitleFont()
            : juce::Font(klangfont::options(designtokens::typography::heading,
                                            juce::Font::bold));
        g.setFont(font);

        struct PageGlyphs
        {
            juce::GlyphArrangement glyphs;
            juce::Rectangle<float> ink;
        };

        std::vector<PageGlyphs> pages((size_t) pageCount);
        constexpr float gap = pageGap;
        float totalWidth = gap * (float) (pageCount - 1);

        for (int i = 0; i < pageCount; ++i)
        {
            auto& page = pages[(size_t) i];
            page.glyphs.addLineOfText(font, juce::String(i + 1), 0.0f, 0.0f);
            page.ink = page.glyphs.getBoundingBox(0, page.glyphs.getNumGlyphs(),
                                                  true);
            totalWidth += page.ink.getWidth();
        }

        float x = (float) getWidth() - 10.0f - totalWidth;
        const float textCentre = (float) getHeight() * 0.5f;

        for (int i = 0; i < pageCount; ++i)
        {
            auto& page = pages[(size_t) i];
            const float dy = textCentre - page.ink.getCentreY();

            {
                juce::Graphics::ScopedSaveState state(g);
if (editorUsesNewTheme()) {
                g.setColour(i == active ? klangtheme::color::text::primaryWhite
                                        : klangtheme::color::text::mutedGray);
} else {
                g.setColour(accent);
}
                g.addTransform(juce::AffineTransform::translation(
                    x - page.ink.getX(), dy));
                page.glyphs.draw(g);
            }

            if (i == active)
            {
if (editorUsesNewTheme()) {
                g.setColour(klangtheme::color::text::primaryWhite);
                g.fillRect(x, (float) getHeight() - 2.0f,
                           page.ink.getWidth(),
                           klangtheme::geometry::strokeTabIndicator);
} else {
                g.fillRect(x, (float) getHeight() - 2.0f,
                           page.ink.getWidth(), 2.0f);
}
            }

            x += page.ink.getWidth();

            if (i < pageCount - 1)
            {
if (editorUsesNewTheme()) {
                g.setColour(klangtheme::color::border::hairline);
} else {
                g.setColour(outline);
}
                g.drawHorizontalLine(juce::roundToInt(textCentre),
                                     x + 4.0f, x + gap - 4.0f);
                x += gap;
            }
        }
    }

    void mouseDown(const juce::MouseEvent&) override
    {
        if (pageCount < 2)
            return;

        // The whole title row toggles; no need to hit the number itself.
        const int wanted = (active + 1) % pageCount;

        if (wanted != active)
        {
            active = wanted;
            repaint();

            if (onSelect != nullptr)
                onSelect(active);
        }
    }

    // Hover arrow-key operation (previous/next page, wrapping).
    bool canStepWithArrowKeys() const
    {
        return isEnabled() && pageCount >= 2;
    }

    bool arrowStep(int delta)
    {
        if (! canStepWithArrowKeys() || delta == 0)
            return false;

        const int wanted = ((active + delta) % pageCount + pageCount) % pageCount;

        if (wanted != active)
        {
            active = wanted;
            repaint();

            if (onSelect != nullptr)
                onSelect(active);
        }

        return true;
    }

private:
    static constexpr float pageGap = 16.0f;
    int pageCount = 1;
    int active = 0;
};

class SectionTitleSwitch : public juce::Component
{
public:
    SectionTitleSwitch()
    {
        interaction::declare(*this, interaction::Cursor::Hand, interaction::Hover::None);
    }

    void setTitles(const juce::String& first, const juce::String& second)
    {
        titleA = first;
        titleB = second;
        titleCount = 2;
        active = juce::jlimit(0, titleCount - 1, active);
        repaint();
    }

    void setTitles(const juce::String& first, const juce::String& second,
                   const juce::String& third)
    {
        titleA = first;
        titleB = second;
        titleC = third;
        titleCount = 3;
        active = juce::jlimit(0, titleCount - 1, active);
        repaint();
    }

    void setActiveIndex(int index)
    {
        active = juce::jlimit(0, titleCount - 1, index);
        repaint();
    }

    int getActiveIndex() const noexcept { return active; }
    int getTitleCount() const noexcept { return titleCount; }

    // Film theme: show only the active title as an underlined dropdown
    // (prototype section-title logic). Clicking cycles through up to three
    // entries; hover triangles step left/right. Inactive in other themes.
    void setFilmDropdownMode(bool shouldUse)
    {
        filmDropdownMode = shouldUse;
        repaint();
    }

    bool isFilmDropdownActive() const noexcept
    {
        return filmDropdownMode && klangtheme::filmBase && ! singleTitle;
    }

    // Hover arbitration with a neighbouring control (Film OSC header):
    // while suppressed, this switch yields hit-testing entirely so the
    // control below receives enter/move/down events in the overlap zone.
    void setHitTestSuppressed(bool suppressed)
    {
        if (suppressed != hitTestSuppressed)
        {
            hitTestSuppressed = suppressed;
            repaint();
        }
    }

    bool hitTest(int x, int y) override
    {
        return ! hitTestSuppressed && juce::Component::hitTest(x, y);
    }

    void mouseEnter(const juce::MouseEvent&) override
    {
        hovered = true;
        repaint();
    }

    void mouseExit(const juce::MouseEvent&) override
    {
        hovered = false;
        repaint();
    }

    // Draws only titleA as a plain heading (no underline, no connector) and
    // disables switching. Used for the NOISE title on models without AUX OSC.
    void setSingleTitleMode(bool single)
    {
        if (singleTitle == single)
            return;

        singleTitle = single;
        repaint();
    }

    // Temporarily shows a value in place of the front/left title while the
    // control is dragged. The connector line, right title and underline stay
    // in place. An empty string restores the normal title.
    void setPrimaryTextOverride(const juce::String& text)
    {
        if (primaryOverride == text)
            return;

        primaryOverride = text;
        repaint();
    }

    // Same for the rear/right title (NOISE when AUX OSC is the front title).
    void setSecondaryTextOverride(const juce::String& text)
    {
        if (secondaryOverride == text)
            return;

        secondaryOverride = text;
        repaint();
    }

    // Override for the third title (TRIM when AUX OSC and NOISE lead).
    void setTertiaryTextOverride(const juce::String& text)
    {
        if (tertiaryOverride == text)
            return;

        tertiaryOverride = text;
        repaint();
    }

    std::function<void(int)> onSelect;

    // Effective text per title (drag-value override wins over the base title).
    std::vector<juce::String> currentTitleTexts() const
    {
        std::vector<juce::String> texts;

        for (int i = 0; i < titleCount; ++i)
        {
            const juce::String& base = i == 0 ? titleA
                                     : i == 1 ? titleB
                                              : titleC;
            const juce::String& overrideText = i == 0 ? primaryOverride
                                             : i == 1 ? secondaryOverride
                                                      : tertiaryOverride;
            texts.push_back(overrideText.isNotEmpty() ? overrideText : base);
        }

        return texts;
    }

    // Ink widths of the current titles, measured exactly as in paint().
    std::vector<float> titleInkWidths() const
    {
        const juce::Font font =
            editorUsesNewTheme()
                ? klangSectionTitleFont()
                : juce::Font(klangfont::options(designtokens::typography::heading,
                                                juce::Font::bold));
        std::vector<float> widths;

        for (auto& text : currentTitleTexts())
        {
            juce::GlyphArrangement glyphs;
            glyphs.addLineOfText(font, text, 0.0f, 0.0f);
            widths.push_back(glyphs.getBoundingBox(
                                 0, glyphs.getNumGlyphs(), true)
                                 .getWidth());
        }

        return widths;
    }

    // Left edge of each title: outer titles sit on the row edges, a third
    // (middle) title is centred in the gap between them.
    std::vector<float> titleLefts() const
    {
        const auto widths = titleInkWidths();
        std::vector<float> lefts((size_t) titleCount, 0.0f);

        if (titleCount > 1)
            lefts[(size_t) titleCount - 1] =
                (float)getWidth() - 1.0f - widths[(size_t) titleCount - 1];

        if (titleCount > 2)
        {
            const float firstRight = widths[0];
            const float lastLeft = lefts[(size_t) titleCount - 1];

            lefts[1] = (firstRight + lastLeft - widths[1]) * 0.5f;
        }

        return lefts;
    }

    void paint(juce::Graphics& g) override
    {
        if (isFilmDropdownActive())
        {
            const juce::Font font = klangSectionTitleFont();
            const auto texts = currentTitleTexts();
            const juce::String text =
                texts[(size_t) juce::jlimit(0, titleCount - 1, active)]
                    .toUpperCase();

            juce::GlyphArrangement glyphs;
            glyphs.addLineOfText(font, text, 0.0f, 0.0f);
            const auto ink = glyphs.getBoundingBox(
                0, glyphs.getNumGlyphs(), true);

            const float textX =
                (float) klangtheme::film::listLayout::titleTextInset;
            const float centreY = (float) getHeight() * 0.5f;
            const float dy = centreY - ink.getCentreY();

            {
                juce::Graphics::ScopedSaveState state(g);
                g.setColour(klangtheme::film::inkPrimary());
                g.addTransform(juce::AffineTransform::translation(
                    textX - ink.getX(), dy));
                glyphs.draw(g);
            }

            // Underline: 1.6 px, exactly in text width, at bottom - 3
            // (prototype title-dropdown geometry).
            g.setColour(klangtheme::film::inkPrimary());
            g.fillRect(juce::Rectangle<float>(
                textX, (float) getHeight() - 3.0f, ink.getWidth(), 1.6f));

            if (hovered
                || (bool) getProperties().getWithDefault("filmForceHover",
                                                        false))
                klangtheme::film::arrow::drawFlanking(
                    g, textX, textX + ink.getWidth(), centreY,
                    klangtheme::film::inkPrimary());

            return;
        }

        const juce::Font font =
            editorUsesNewTheme()
                ? klangSectionTitleFont()
                : juce::Font(klangfont::options(designtokens::typography::heading,
                                                juce::Font::bold));
        g.setFont(font);
if (! editorUsesNewTheme()) {
        g.setColour(accent);
}

        struct DrawnTitle
        {
            juce::GlyphArrangement glyphs;
            juce::Rectangle<float> ink;
            juce::Rectangle<float> underline;
        };

        std::vector<DrawnTitle> titles((size_t) titleCount);

        for (int i = 0; i < titleCount; ++i)
        {
            const juce::String& base = i == 0 ? titleA
                                     : i == 1 ? titleB
                                              : titleC;
            const juce::String& overrideText = i == 0 ? primaryOverride
                                             : i == 1 ? secondaryOverride
                                                      : tertiaryOverride;
            const juce::String text = overrideText.isNotEmpty() ? overrideText
                                                                : base;
            auto& drawn = titles[(size_t) i];
            drawn.glyphs.addLineOfText(font, text, 0.0f, 0.0f);
            drawn.ink = drawn.glyphs.getBoundingBox(
                0, drawn.glyphs.getNumGlyphs(), true);
        }

        // All titles share one baseline so they always sit at the same height.
        const float textCentre = (float)getHeight() * 0.5f;
        const float dy = textCentre - titles[0].ink.getCentreY();

        if (singleTitle)
        {
            juce::Graphics::ScopedSaveState state(g);
if (editorUsesNewTheme()) {
            g.setColour(active == 0 ? klangtheme::color::text::primaryWhite
                                    : klangtheme::color::text::mutedGray);
}
            g.addTransform(juce::AffineTransform::translation(
                -titles[0].ink.getX(), dy));
            titles[0].glyphs.draw(g);
            return;
        }

        const bool film = klangtheme::filmBase;
        const float underlineHeight =
            editorUsesNewTheme()
                ? (film ? 1.6f : klangtheme::geometry::strokeTabIndicator) : 2.0f;
        const float underlineBottom =
            film ? (float) getHeight() - 3.0f : (float) getHeight() - 2.0f;

        auto drawTitle = [&](int index, float targetLeft)
        {
            auto& drawn = titles[(size_t) index];
            juce::Graphics::ScopedSaveState state(g);
if (editorUsesNewTheme()) {
            g.setColour(index == active ? klangtheme::color::text::primaryWhite
                                        : klangtheme::color::text::mutedGray);
}
            g.addTransform(juce::AffineTransform::translation(
                targetLeft - drawn.ink.getX(), dy));
            drawn.glyphs.draw(g);
            drawn.underline = { targetLeft, underlineBottom,
                                drawn.ink.getWidth(), underlineHeight };
        };

        // The outer titles sit on the row edges; a third title is centred in
        // the remaining gap between them.
        const auto lefts = titleLefts();

        for (int i = 0; i < titleCount; ++i)
            drawTitle(i, lefts[(size_t) i]);

if (editorUsesNewTheme()) {
        g.setColour(klangtheme::color::text::primaryWhite);
} else {
        g.setColour(accent);
}
        g.fillRect(titles[(size_t) active].underline);

        const float connectorGap = titleCount > 2 ? 5.0f : 8.0f;

        for (int i = 0; i < titleCount - 1; ++i)
        {
            const float lineStart = titles[(size_t) i].underline.getRight()
                                    + connectorGap;
            const float lineEnd = titles[(size_t) i + 1].underline.getX()
                                  - connectorGap;

            if (lineEnd > lineStart)
            {
                // The connector points exactly at the middle of the lettering.
if (editorUsesNewTheme()) {
                g.setColour(klangtheme::color::border::hairline);
} else {
                g.setColour(outline);
}
                g.drawHorizontalLine((int)std::round(textCentre), lineStart,
                                     lineEnd);
            }
        }
    }

    void mouseDown(const juce::MouseEvent& e) override
    {
        if (singleTitle || titleCount < 2)
            return;

        if (isFilmDropdownActive())
        {
            // Prototype title dropdowns: hover triangles step, clicking the
            // title text cycles through the entries.
            const float textX =
                (float) klangtheme::film::listLayout::titleTextInset;
            const float x = (float) e.getMouseDownX();
            const auto widths = titleInkWidths();
            const float textEnd =
                textX + widths[(size_t) juce::jlimit(0, titleCount - 1, active)];
            const int direction =
                klangtheme::film::arrow::hitDirection(textX, textEnd, x);
            // Arrow zones step back/forward; clicking the title text cycles
            // to the next entry (same rule as the OSC family switch).
            const int delta = direction != 0 ? direction : 1;

            const int wanted =
                (active + delta + titleCount) % titleCount;

            active = wanted;
            repaint();

            if (onSelect != nullptr)
                onSelect(active);

            return;
        }

        // Direct selection: a click on a title activates that title
        // (clicking the active title does nothing). A click on the
        // connector line between titles cycles to the next view.
        const auto lefts = titleLefts();
        const auto widths = titleInkWidths();
        const float x = (float)e.getMouseDownX();

        int wanted = -1;

        for (int i = 0; i < titleCount; ++i)
        {
            const float left = lefts[(size_t) i];
            const float right = left + widths[(size_t) i];

            if (x >= left && x <= right)
            {
                wanted = i;
                break;
            }
        }

        if (wanted < 0)
            wanted = (active + 1) % titleCount;

        if (wanted != active)
        {
            active = wanted;
            repaint();

            if (onSelect != nullptr)
                onSelect(active);
        }
    }

    // Hover arrow-key operation: steps through the same titles the click
    // zoned handles (wrapping); the Film title dropdown follows the same
    // cycle logic as its title-text click.
    bool canStepWithArrowKeys() const
    {
        return isEnabled() && ! singleTitle && titleCount >= 2;
    }

    bool arrowStep(int delta)
    {
        if (! canStepWithArrowKeys() || delta == 0)
            return false;

        const int wanted = ((active + delta) % titleCount + titleCount)
                           % titleCount;

        if (wanted != active)
        {
            active = wanted;
            repaint();

            if (onSelect != nullptr)
                onSelect(active);
        }

        return true;
    }

private:
    juce::String titleA { "AMP ENV" };
    juce::String titleB { "SEQ" };
    juce::String titleC;
    juce::String primaryOverride;
    juce::String secondaryOverride;
    juce::String tertiaryOverride;
    int active = 0;
    int titleCount = 2;
    bool singleTitle = false;
    bool filmDropdownMode = false;
    bool hovered = false;
    bool hitTestSuppressed = false;
};

// Running light for the step sequencer: five boxes, the current step filled.
class SeqStepLight : public juce::Component, private juce::Timer
{
public:
    explicit SeqStepLight(std::function<int()> stepProvider)
        : getStep(std::move(stepProvider))
    {
        interaction::declare(*this, interaction::Cursor::Hand, interaction::Hover::None);
        startTimerHz(30);
    }

    ~SeqStepLight() override { stopTimer(); }

    std::function<bool(int)> isStepEnabled;
    std::function<void(int)> onStepClicked;
    std::function<juce::String(int)> valueTextForStep;

    // While a sequencer fader is being dragged the running-light row turns
    // into a value readout under the five faders.
    void setShowValues(bool shouldShow)
    {
        if (showValues == shouldShow)
            return;

        showValues = shouldShow;
        repaint();
    }

    void paint(juce::Graphics& g) override
    {
        const int count = 5;
        const int cellWidth = getWidth() / count;

        if (showValues && valueTextForStep != nullptr)
        {
            g.setFont(juce::Font(klangfont::options(
                designtokens::typography::small, juce::Font::bold)));

            for (int i = 0; i < count; ++i)
            {
                const juce::Rectangle<int> cell(i * cellWidth, 0, cellWidth,
                                                getHeight());
                const bool enabled = isStepEnabled == nullptr || isStepEnabled(i);
                g.setColour(enabled ? text : dimText);
                g.drawFittedText(valueTextForStep(i), cell.reduced(1, 0),
                                 juce::Justification::centred, 1, 0.7f);
            }

            return;
        }

        const int size = juce::jmin(10, juce::jmax(6, cellWidth - 8));
        const int active = getStep != nullptr ? getStep() : 0;
        // Same softly rounded corner as the KLANG logo full stop.
        const float radius = juce::jmin(2.0f, (float) size * 0.3f);

        for (int i = 0; i < count; ++i)
        {
            juce::Rectangle<int> cell(i * cellWidth, 0, cellWidth, getHeight());
            auto box = juce::Rectangle<int>(0, 0, size, size).withCentre(
                cell.getCentre());
            const auto rounded = box.toFloat();

            const bool enabled =
                isStepEnabled == nullptr || isStepEnabled(i);

            if (! enabled)
            {
                // Skipped step: pale grey on the light panel, a darker grey on
                // the dark ones so it stays below the active accent.
                g.setColour(roles::stepOffFill());
                g.fillRoundedRectangle(rounded, radius);
            }
            else if (i == active)
            {
                g.setColour(accent);
                g.fillRoundedRectangle(rounded, radius);
            }
            else
            {
                g.setColour(outline);
                g.drawRoundedRectangle(rounded.reduced(0.5f), radius, 1.0f);
            }
        }
    }

    void mouseDown(const juce::MouseEvent& e) override
    {
        const int cellWidth = juce::jmax(1, getWidth() / 5);
        const int index = juce::jlimit(0, 4, e.x / cellWidth);

        if (onStepClicked != nullptr)
            onStepClicked(index);
    }

private:
    void timerCallback() override
    {
        // The running light only changes when the sequencer advances or a
        // step enable/value display changes. Polling at 30 Hz and repainting
        // unconditionally invalidated the whole canvas (and triggered a full
        // Film post-process frame) even on a stopped/slow sequence.
        const int active = getStep != nullptr ? getStep() : 0;
        std::array<bool, 5> enabled {};

        for (int i = 0; i < 5; ++i)
            enabled[(size_t) i] = isStepEnabled == nullptr
                                      || isStepEnabled(i);

        bool changed = ! haveLightState || active != lastActive
                       || showValues != lastShowValues
                       || enabled != lastEnabled;
        lastActive = active;
        lastShowValues = showValues;
        lastEnabled = enabled;
        haveLightState = true;

        if (changed)
            repaint();
    }

    std::function<int()> getStep;
    bool showValues = false;
    bool haveLightState = false;
    int lastActive = 0;
    bool lastShowValues = false;
    std::array<bool, 5> lastEnabled {};
};

// Invisible strip over the sequencer faders: dragging the mouse across it
// draws the step values in one gesture.
class SeqFaderStrip : public juce::Component
{
public:
    SeqFaderStrip()
    {
        setInterceptsMouseClicks(true, false);
        interaction::declare(*this, interaction::Cursor::Arrow,
                             interaction::Hover::Drag);
    }

    std::function<void(int step, float value)> onPaintValue;
    std::function<void(bool)> onEditingChanged;

    void mouseDown(const juce::MouseEvent& e) override
    {
        if (onEditingChanged != nullptr)
            onEditingChanged(true);

        paintAt(e.position);
    }

    void mouseDrag(const juce::MouseEvent& e) override { paintAt(e.position); }

    void mouseUp(const juce::MouseEvent&) override
    {
        if (onEditingChanged != nullptr)
            onEditingChanged(false);
    }

private:
    void paintAt(juce::Point<float> p)
    {
        const float cellWidth = (float)getWidth() / 5.0f;
        const int step = juce::jlimit(0, 4, (int)(p.x / juce::jmax(1.0f, cellWidth)));
        const float value = juce::jlimit(
            0.0f, 1.0f, 1.0f - p.y / juce::jmax(1.0f, (float)getHeight()));

        if (onPaintValue != nullptr)
            onPaintValue(step, value);
    }
};

class MacroSixContent : public juce::Component
{
public:
    MacroSixContent()
    {
        // The editor focuses the content while an arrow-operable control is
        // hovered, so arrow keys can be routed to it; plain clicks on empty
        // content space may focus it too without side effects.
        setWantsKeyboardFocus(true);
    }

    // Optional: a double click on empty title-bar space toggles the editor's
    // fullscreen size. Child controls consume their own mouse events, so the
    // callback only fires on the bare background. Left unset this does nothing,
    // which keeps the other plug-ins that share this widget unchanged.
    std::function<void()> onTitleBarDoubleClick;

    // Optional overlay painted after all children (section emphasis tint).
    std::function<void(juce::Graphics&)> onPaintOverChildren;

    // Optional arrow-key hook: the editor handles Up/Down/Left/Right here
    // for the control currently hovered by the mouse pointer.
    std::function<bool(const juce::KeyPress&)> onKeyPressed;

    bool keyPressed(const juce::KeyPress& key) override
    {
        if (onKeyPressed != nullptr)
            return onKeyPressed(key);

        return false;
    }

    void mouseDoubleClick(const juce::MouseEvent& e) override
    {
        if (e.position.y < 56.0f && onTitleBarDoubleClick != nullptr)
            onTitleBarDoubleClick();
    }

    void paintOverChildren(juce::Graphics& g) override
    {
        if (onPaintOverChildren != nullptr)
            onPaintOverChildren(g);
    }
};

class HorizontalSeparator : public juce::Component
{
public:
    void paint(juce::Graphics& g) override
    {
        g.setColour(outline);
        g.fillRect(0, getHeight() / 2, getWidth(), 1);
    }
};

// Film section hairline (20 % white ink), used for the VOICES row dividers.
class FilmHairline : public juce::Component
{
public:
    FilmHairline() { setInterceptsMouseClicks(false, false); }

    void paint(juce::Graphics& g) override
    {
        g.setColour(klangtheme::film::whitePrimary().withAlpha(
            klangtheme::film::alpha::hairline));
        g.fillRect(0, 0, getWidth(), 1);
    }
};

class FilterSubtypeChoice : public juce::Component
{
public:
    explicit FilterSubtypeChoice(juce::AudioProcessorValueTreeState& s)
        : state(s)
    {
        // Film: the value text is right-aligned; the section builder adds right
        // arrow room so the text can end flush with the section content edge.
        getProperties().set("filmValueRightAlign", true);
        label.setJustificationType(juce::Justification::centredLeft);
        styleCaptionLabel(label);
        addAndMakeVisible(label);

        box.setColour(juce::ComboBox::backgroundColourId, control);
        box.setColour(juce::ComboBox::textColourId, text);
        box.setColour(juce::ComboBox::outlineColourId, outline);
        box.setColour(juce::ComboBox::arrowColourId, accent);
        box.setLookAndFeel(&editorLookAndFeel());
        box.getProperties().set("filmValueUpperCase", true);
        box.getProperties().set("filmValueSemiBold", true);
        addAndMakeVisible(box);

        // Prev/next step buttons (Film: visible on hover, like the
        // other dropdowns' arrows).
        for (auto* button : { &prevButton, &nextButton })
        {
            button->setColour(juce::TextButton::buttonColourId, control);
            button->setColour(juce::TextButton::buttonOnColourId, accent);
            button->setColour(juce::TextButton::textColourOffId, text);
            button->setColour(juce::TextButton::textColourOnId, background);
            button->setLookAndFeel(&editorLookAndFeel());
            button->setVisible(false);
            button->getProperties().set("filmHeaderButton", true);
            addAndMakeVisible(*button);
        }

        prevButton.getProperties().set("filmArrow", -1);
        nextButton.getProperties().set("filmArrow", 1);

        const auto step = [this](int delta)
        {
            const int count = box.getNumItems();

            if (count <= 0)
                return;

            int index = box.getSelectedItemIndex();

            if (index < 0)
                index = delta > 0 ? -1 : count;

            index = ((index + delta) % count + count) % count;
            box.setSelectedItemIndex(index, juce::sendNotificationSync);
        };

        prevButton.onClick = [this, step] { step(-1); };
        nextButton.onClick = [this, step] { step(1); };

        addMouseListener(this, true);

        setFilterType(0);
    }

    // Optional exception from alphabetical sorting for individual parameters.
    // Default: only K35 Saturation keeps its parameter order.
    void setKeepParameterOrderPredicate(
        std::function<bool(const juce::String&)> predicate)
    {
        keepParameterOrderPredicate = std::move(predicate);
        currentType = -1;
        setFilterType(0);
    }

    void mouseEnter(const juce::MouseEvent&) override
    {
        if (klangtheme::filmBase)
            return;

        hovered = true;
        resized();
    }

    void mouseMove(const juce::MouseEvent&) override
    {
        if (klangtheme::filmBase)
            return;

        resized();
    }

    void mouseExit(const juce::MouseEvent&) override
    {
        if (klangtheme::filmBase)
            return;

        juce::Component::SafePointer<FilterSubtypeChoice> safeThis(this);
        juce::Timer::callAfterDelay(1, [safeThis]
        {
            if (safeThis != nullptr)
            {
                safeThis->hovered = false;
                safeThis->resized();
            }
        });
    }

    void resized() override
    {
        auto r = getLocalBounds();

        if (klangtheme::filmBase)
        {
            // Prototype: label on the left and the dropdown value on the same
            // 28 px line (measured label width + gap; the combo keeps its own
            // left arrow room). The section builder widens the component left
            // by filmLeftBleed, so the label still sits on the content edge.
            label.setFont(klangfont::filmLabelFont(
                klangtheme::film::typography::labelScale, false,
                klangtheme::film::typography::trackingLabel));
            label.setBorderSize(juce::BorderSize<int>(0));
            label.setJustificationType(juce::Justification::centredLeft);

            const int bleed = (int) getProperties().getWithDefault(
                "filmLeftBleed", 0);
            const auto r = getLocalBounds();
            const int contentX = r.getX() + bleed;
            const int labelW = juce::roundToInt(
                juce::GlyphArrangement::getStringWidth(
                    label.getFont(), label.getText().toUpperCase()));
            constexpr int labelGap = 10;
            const int boxX = contentX + labelW + labelGap;

            label.setBounds(contentX, r.getY(), labelW, r.getHeight());
            box.getProperties().set("filmTextLeftInset", 14);
            box.getProperties().set("filmValueRightAlign", true);
            box.setBounds(boxX, r.getY(),
                          juce::jmax(1, r.getRight() - boxX), r.getHeight());
            prevButton.setVisible(false);
            nextButton.setVisible(false);
            return;
        }

        prevButton.setVisible(false);
        nextButton.setVisible(false);
        label.setBounds(r.removeFromTop(18));
        box.setBounds(r.removeFromTop(28));
    }

    void setFilterType(int type)
    {
        type = juce::jlimit(0, 15, type);

        if (type == currentType)
            return;

        currentType = type;

        const char* labelText = "Saturation";
        const char* paramID = "filterSubtype";

        switch (type)
        {
        case 1:
            labelText = "Comp";
            paramID = "ladderSubtype";
            break;
        case 2:
        case 6:
        case 7:
        case 8:
            labelText = "Type";
            paramID = "obxd2Subtype";
            break;
        case 3:
            labelText = "Slope";
            paramID = "obxd4Subtype";
            break;
        case 4:
            labelText = "Slope";
            paramID = "diodeSubtype";
            break;
        case 9:
            labelText = "Mode";
            paramID = "xpanderSubtype";
            break;
        case 10:
            labelText = "Variant";
            paramID = "cascadeLpSubtype";
            break;
        case 11:
        case 12:
        case 13:
        case 14:
        case 15:
            labelText = "Variant";
            paramID = "cascadeSubtype";
            break;
        default:
            // 0 (LP K35) and 5 (HP K35): Saturation.
            break;
        }

        label.setText(juce::String(labelText).toUpperCase(),
                      juce::dontSendNotification);

        box.parameterId = paramID;
        sortedAttachment.reset();
        displayToParam.clear();
        box.clear(juce::dontSendNotification);
        box.onChange = nullptr;

        if (auto* choice =
                dynamic_cast<juce::AudioParameterChoice*>(state.getParameter(paramID)))
        {
            displayToParam.resize((size_t) choice->choices.size());
            std::iota(displayToParam.begin(), displayToParam.end(), 0);

            // K35 Saturation is ordinal (No -> Extreme), so keep the
            // parameter order for this one menu; all other subtype menus
            // stay alphabetical unless the predicate opts them out too.
            const bool keepParameterOrder =
                keepParameterOrderPredicate != nullptr
                && keepParameterOrderPredicate(juce::String(paramID));

            if (! keepParameterOrder)
                std::sort(displayToParam.begin(), displayToParam.end(),
                          [choice](int a, int b)
                          {
                              return compareChoiceLabels(choice->choices[a],
                                                         choice->choices[b]) < 0;
                          });

            for (int paramIndex : displayToParam)
                box.addItem(choice->choices[paramIndex], paramIndex + 1);

            if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*>(
                    state.getParameter(paramID)))
            {
                sortedAttachment =
                    std::make_unique<juce::ParameterAttachment>(
                        *ranged,
                        [this](float newValue)
                        {
                            const int count = (int) displayToParam.size();

                            if (count <= 0)
                                return;

                            const int paramIndex = juce::jlimit(
                                0, count - 1, juce::roundToInt(newValue));
                            const auto it = std::find(displayToParam.begin(),
                                                      displayToParam.end(),
                                                      paramIndex);
                            box.setSelectedItemIndex(
                                it == displayToParam.end()
                                    ? 0
                                    : (int) (it - displayToParam.begin()),
                                juce::dontSendNotification);
                        },
                        state.undoManager);

                box.onChange = [this, ranged]
                {
                    const int itemIndex = box.getSelectedItemIndex();

                    if (! juce::isPositiveAndBelow(
                            itemIndex, (int) displayToParam.size()))
                        return;

                    const int count = (int) displayToParam.size();
                    const int paramIndex = displayToParam[(size_t) itemIndex];
                    ranged->setValueNotifyingHost(
                        (float) paramIndex / (float) juce::jmax(1, count - 1));
                };

                sortedAttachment->sendInitialUpdate();
            }
        }

        if (klangtheme::filmBase)
            resized(); // dropdown width follows the new text
    }

    // Hover arrow-key operation: caption and bleed area step the active
    // subtype dropdown through its existing key handler (sorted display
    // order, notifications and filtering stay unchanged).
    bool canStepWithArrowKeys() const
    {
        return isEnabled() && box.isEnabled() && box.isVisible()
               && box.getNumItems() > 0;
    }

    bool arrowStepByKey(const juce::KeyPress& key)
    {
        if (! canStepWithArrowKeys())
            return false;

        return box.keyPressed(key);
    }

private:
    juce::AudioProcessorValueTreeState& state;
    juce::Label label;
    ModelComboBox box;
    juce::TextButton prevButton { "<" }, nextButton { ">" };
    bool hovered = false;
    std::vector<int> displayToParam;
    std::unique_ptr<juce::ParameterAttachment> sortedAttachment;
    std::function<bool(const juce::String&)> keepParameterOrderPredicate =
        [](const juce::String& id) { return id == "filterSubtype"; };
    int currentType = -1;
};

class LogoLabel : public juce::Label
{
public:
    std::function<void()> onClick;

    // Draws the square full stop right after the label text: red in the
    // V05 themes (Dark/Paper), in the theme accent colour for legacy themes.
    // Kept off by default so other LogoLabels stay untouched.
    void setShowTitleDot(bool shouldShow)
    {
        showTitleDot = shouldShow;
        repaint();
    }

    // Draws the three sine waves right after the label text, same colours as
    // the full stop. Used by the header logo test build.
    void setShowTitleWaves(bool shouldShow)
    {
        showTitleWaves = shouldShow;
        repaint();
    }

    void paint(juce::Graphics& g) override
    {
        juce::Label::paint(g);

        if ((! showTitleDot && ! showTitleWaves) || getText().isEmpty())
            return;

        const auto font = getFont();
        const auto justification = getJustificationType();
        const auto textArea = getBorderSize().subtractedFrom(getLocalBounds());
        const float textWidth =
            juce::GlyphArrangement::getStringWidth(font, getText());
        const float size =
            font.getHeight() * klangtheme::geometry::headerTitleDotScale;

        float textX = (float) textArea.getX();

        if (justification.testFlags(juce::Justification::horizontallyCentred))
            textX = (float) textArea.getCentreX() - textWidth * 0.5f;
        else if (justification.testFlags(juce::Justification::right))
            textX = (float) textArea.getRight() - textWidth;

        float textTop = (float) textArea.getCentreY() - font.getHeight() * 0.5f;

        if (justification.testFlags(juce::Justification::top))
            textTop = (float) textArea.getY();
        else if (justification.testFlags(juce::Justification::bottom))
            textTop = (float) textArea.getBottom() - font.getHeight();

        const float baseline = textTop + font.getAscent();

        if (showTitleDot)
        {
            const juce::Rectangle<float> dot(textX + textWidth + 1.0f,
                                             baseline - size, size, size);
            g.setColour(editorUsesNewTheme() ? klangtheme::color::accent::red
                                             : accent);
            g.fillRoundedRectangle(dot, juce::jmin(2.0f, size * 0.3f));
        }

        if (showTitleWaves)
            paintTitleWaves(g, font, textX, textWidth, baseline);
    }

    void mouseUp(const juce::MouseEvent& e) override
    {
        if (contains(e.getPosition()) && onClick != nullptr)
            onClick();
    }

private:
    // Sine-wave mark drawn from the same 204 x 222 geometry as
    // design/logo/klang-waves.svg: one full period, shared start/end point,
    // amplitudes 100 / 74 / 50, attenuation 38 % / 62 % / 100 %.
    void paintTitleWaves(juce::Graphics& g, const juce::Font& font,
                         float textX, float textWidth, float baseline)
    {
        const float fontHeight = font.getHeight();
        const float waveHeight = fontHeight
                                 * klangtheme::geometry::headerTitleWaveHeightScale;
        const float gap = fontHeight
                          * klangtheme::geometry::headerTitleWaveGapScale;
        const float boxX = textX + textWidth + gap;
        // Centre on the cap height: approx. 0.30 x font height above baseline.
        const float boxY = baseline - fontHeight * 0.30f - waveHeight * 0.5f;
        const float s = waveHeight / 222.0f;

        const auto waveColour = editorUsesNewTheme()
                                    ? klangtheme::color::accent::red
                                    : accent;

        struct Wave
        {
            float amplitude;
            float opacity;
            float strokeUnits;
        };
        static constexpr Wave waves[] = {
            { 100.0f, 0.38f,
              klangtheme::geometry::headerTitleWaveStrokeUnits },
            { 74.0f, 0.62f,
              klangtheme::geometry::headerTitleWaveStrokeUnits },
            { 50.0f, 1.0f,
              klangtheme::geometry::headerTitleWaveStrokeUnits }
        };

        constexpr float x0 = 7.0f;
        constexpr float x1 = 197.0f;
        constexpr float midY = 111.0f;
        constexpr float period = x1 - x0;
        constexpr float quarter = period / 4.0f;
        const float k = juce::MathConstants<float>::twoPi / period;

        const auto mapX = [boxX, s](float x) { return boxX + x * s; };
        const auto mapY = [boxY, s](float y) { return boxY + y * s; };

        for (const auto& wave : waves)
        {
            const juce::PathStrokeType stroke(
                juce::jmax(1.0f, wave.strokeUnits * s),
                juce::PathStrokeType::curved,
                juce::PathStrokeType::rounded);

            juce::Path path;
            path.startNewSubPath(mapX(x0), mapY(midY));

            for (int i = 0; i < 4; ++i)
            {
                const float t0 = (float) i / 4.0f;
                const float t1 = (float) (i + 1) / 4.0f;
                const float xa = x0 + period * t0;
                const float xb = x0 + period * t1;
                const float ya = midY
                                 + wave.amplitude
                                       * std::sin(juce::MathConstants<float>::twoPi
                                                  * t0);
                const float yb = midY
                                 + wave.amplitude
                                       * std::sin(juce::MathConstants<float>::twoPi
                                                  * t1);
                const float ma = wave.amplitude * k
                                 * std::cos(juce::MathConstants<float>::twoPi
                                            * t0);
                const float mb = wave.amplitude * k
                                 * std::cos(juce::MathConstants<float>::twoPi
                                            * t1);

                path.cubicTo(mapX(xa + quarter / 3.0f),
                             mapY(ya + ma * (quarter / 3.0f)),
                             mapX(xb - quarter / 3.0f),
                             mapY(yb - mb * (quarter / 3.0f)),
                             mapX(xb), mapY(yb));
            }

            g.setColour(waveColour.withAlpha(wave.opacity));
            g.strokePath(path, stroke);
        }
    }

    bool showTitleDot = false;
    bool showTitleWaves = false;
};

class FullscreenButton : public FlashTextButton
{
public:
    explicit FullscreenButton(juce::AudioProcessorEditor& editorToUse)
        : editor(editorToUse)
    {
        setButtonText("Size");
        setTooltip("Fill the screen with the editor");
        onClick = [this] { toggleFullscreen(); };
    }

    // Public entry point so the editor can trigger it from a title-bar
    // double click; the button itself is no longer shown.
    void toggleFullscreen() { toggle(); }

private:
    // Resolve the usable area of the display the editor is on right now.
    // Queried on every toggle so resolution changes and monitor switches are
    // picked up without any cached screen dimensions.
    juce::Rectangle<int> currentDisplayArea() const
    {
        auto& displays = juce::Desktop::getInstance().getDisplays();
        const auto screenBounds = editor.getScreenBounds();
        auto* display =
            displays.getDisplayForPoint(screenBounds.getCentre());

        if (display == nullptr)
            display = displays.getDisplayForRect(screenBounds);

        if (display == nullptr)
            display = displays.getPrimaryDisplay();

        if (display == nullptr)
            return {};

        return display->userArea.reduced(12);
    }

    void toggle()
    {
        if (!fullscreen)
        {
            storedWidth = editor.getWidth();
            storedHeight = editor.getHeight();

            const auto area = currentDisplayArea();

            if (area.getWidth() <= 0 || area.getHeight() <= 0)
                return;

            // Preserve the current editor aspect: normally that is the
            // 1220 x 696 content, but a docked tutorial widens the window by
            // its side section and must stay visible in fullscreen too.
            const float baseWidth =
                (float) juce::jmax(1, editor.getWidth());
            const float baseHeight =
                (float) juce::jmax(1, editor.getHeight());
            const float scale =
                juce::jmin((float) area.getWidth() / baseWidth,
                           (float) area.getHeight() / baseHeight);

            editor.setSize(juce::roundToInt(baseWidth * scale),
                           juce::roundToInt(baseHeight * scale));
            fullscreen = true;
        }
        else
        {
            // Restore the normal size, clamped to the display the editor is
            // on now (it may have been moved or the resolution changed while
            // fullscreen).
            const auto area = currentDisplayArea();
            float restoreWidth = (float) juce::jmax(1, storedWidth);
            float restoreHeight = (float) juce::jmax(1, storedHeight);

            if (area.getWidth() > 0 && area.getHeight() > 0)
            {
                const float fit =
                    juce::jmin(1.0f,
                               (float) area.getWidth() / restoreWidth,
                               (float) area.getHeight() / restoreHeight);

                if (fit < 0.999f)
                {
                    restoreWidth *= fit;
                    restoreHeight *= fit;
                }
            }

            editor.setSize(juce::jmax(1, juce::roundToInt(restoreWidth)),
                           juce::jmax(1, juce::roundToInt(restoreHeight)));
            fullscreen = false;
        }
    }

    juce::AudioProcessorEditor& editor;
    bool fullscreen = false;
    int storedWidth = designtokens::editorWidth;
    int storedHeight = designtokens::editorHeight;
};

template <typename Info>
class ModelMenuItem : public juce::PopupMenu::CustomComponent
{
public:
    ModelMenuItem(const Info& modelInfo, float scale, float nameWidth = 60.0f)
        : CustomComponent(true), info(modelInfo), uiScale(scale),
          nameWidth(nameWidth)
    {
        interaction::declare(*this, interaction::Cursor::Hand,
                             interaction::Hover::List);
    }

    void getIdealSize(int& width, int& height) override
    {
        const int pad = juce::roundToInt(12.0f * uiScale);
        const int namePixels = juce::roundToInt(nameWidth * uiScale);
        const juce::Font font(
            klangfont::options(designtokens::typography::popupRow * uiScale));
        const int descPixels = juce::roundToInt(
            juce::GlyphArrangement::getStringWidth(font, info.description));

        width = pad * 2 + namePixels + descPixels
                + juce::roundToInt(8.0f * uiScale)
                + juce::roundToInt(16.0f * uiScale);   // reserved indicator column
        height = juce::roundToInt(34.0f * uiScale);
    }

    void paint(juce::Graphics& g) override
    {
        // Exception to cursor-only hover: open model dropdown rows keep their
        // hover highlight.
        if (isMouseOver())
            g.fillAll(roles::accentWash());

        const int pad = juce::roundToInt(12.0f * uiScale);
        const int namePixels = juce::roundToInt(nameWidth * uiScale);
        const bool ticked = (bool) getProperties()["ticked"];

        // Reserve the indicator column for every row so all texts align; the
        // white indicator bar itself sits flush on the left edge and does not
        // indent the text.
        const int nameOffset = juce::roundToInt(16.0f * uiScale);

        if (ticked)
        {
            const float barW = 4.0f * uiScale;
            const float barH = juce::jmin(18.0f * uiScale,
                                          (float) getHeight() - 8.0f * uiScale);
            const auto bar = juce::Rectangle<float>(
                0.0f, (float) getHeight() * 0.5f - barH * 0.5f, barW, barH);
            g.setColour(editorUsesNewTheme()
                            ? klangtheme::color::indicator::ink
                            : text);
            g.fillRoundedRectangle(bar, 1.0f * uiScale);
        }

        g.setColour(text);
        g.setFont(juce::Font(klangfont::options(
            designtokens::typography::popupRow * uiScale, juce::Font::bold)));
        g.drawText(info.name, pad + nameOffset, 0, namePixels, getHeight(),
                   juce::Justification::centredLeft);

        g.setColour(dimText);
        g.setFont(juce::Font(klangfont::options(
            designtokens::typography::popupRow * uiScale)));
        g.drawFittedText(info.description, pad + nameOffset + namePixels, 0,
                         getWidth() - pad * 2 - namePixels - nameOffset, getHeight(),
                         juce::Justification::centredLeft, 1, 0.9f);
    }

    void mouseEnter(const juce::MouseEvent&) override { repaint(); }
    void mouseExit(const juce::MouseEvent&) override { repaint(); }

private:
    const Info& info;
    float uiScale;
    float nameWidth;
};

// --- Hover arrow-key operation ----------------------------------------------

// Maps Up/Left to -1 and Down/Right to +1. Other keys (including Home/End,
// which stay keyboard-focus-only on combos) are not hover-arrow keys.
inline bool arrowKeyDelta(const juce::KeyPress& key, int& delta)
{
    const int code = key.getKeyCode();

    if (code == juce::KeyPress::upKey || code == juce::KeyPress::leftKey)
    {
        delta = -1;
        return true;
    }

    if (code == juce::KeyPress::downKey || code == juce::KeyPress::rightKey)
    {
        delta = 1;
        return true;
    }

    delta = 0;
    return false;
}

// Slider/knob arrow direction: Right/Up increase, Left/Down decrease (unlike
// list stepping above, Up is not "previous" here).
inline int sliderArrowDirection(const juce::KeyPress& key)
{
    const int code = key.getKeyCode();

    if (code == juce::KeyPress::upKey || code == juce::KeyPress::rightKey)
        return 1;

    if (code == juce::KeyPress::downKey || code == juce::KeyPress::leftKey)
        return -1;

    return 0;
}

inline bool isArrowOperableControl(juce::Component* component)
{
    if (component == nullptr || ! component->isVisible()
        || ! component->isEnabled())
        return false;

    if (auto* combo = dynamic_cast<PresetComboBox*>(component))
        return combo->getNumItems() > 0;

    if (auto* combo = dynamic_cast<ModelComboBox*>(component))
        return combo->getNumItems() > 0;

    if (auto* choice = dynamic_cast<MacroSixChoice*>(component))
        return choice->canStepWithArrowKeys();

    if (auto* filter = dynamic_cast<FilterSubtypeChoice*>(component))
        return filter->canStepWithArrowKeys();

    if (auto* title = dynamic_cast<SectionTitleSwitch*>(component))
        return title->canStepWithArrowKeys();

    if (auto* page = dynamic_cast<SectionPageSwitch*>(component))
        return page->canStepWithArrowKeys();

    if (auto* toggle = dynamic_cast<MacroSixToggle*>(component))
        return toggle->canStepWithArrowKeys();

    if (auto* modSlot = dynamic_cast<ModSlotSwitch*>(component))
        return modSlot->canStepWithArrowKeys();

    if (auto* push = dynamic_cast<MacroSixPushButton*>(component))
        return push->canStepWithArrowKeys();

    if (auto* settings = dynamic_cast<GuiSettingsButton*>(component))
        return settings->canStepWithArrowKeys();

    if (auto* knob = dynamic_cast<MacroSixKnob*>(component))
        return knob->canStepWithArrowKeys();

    if (auto* slider = dynamic_cast<juce::Slider*>(component))
        return slider->isEnabled() && slider->isVisible()
               && slider->getMaximum() > slider->getMinimum();

    return false;
}

// Walks from the component under the mouse up to the nearest allowed root and
// returns the first arrow-operable control below that root (never the root
// itself). Components outside every allowed root (popups, tutorial panels,
// dialogs) resolve to nullptr.
template <typename RootPredicate>
inline juce::Component* resolveArrowOperableComponent(
    juce::Component* start, RootPredicate&& isAllowedRoot)
{
    if (start == nullptr)
        return nullptr;

    juce::Component* root = nullptr;

    for (auto* c = start; c != nullptr; c = c->getParentComponent())
    {
        if (isAllowedRoot(c))
        {
            root = c;
            break;
        }
    }

    if (root == nullptr)
        return nullptr;

    for (auto* c = start; c != nullptr; c = c->getParentComponent())
    {
        if (c == root)
            break;

        if (isArrowOperableControl(c))
            return c;
    }

    return nullptr;
}

inline bool stepSliderByArrowKey(juce::Slider& slider, int delta)
{
    if (! slider.isEnabled() || delta == 0
        || slider.getMaximum() <= slider.getMinimum())
        return false;

    if (auto* macroSlider = dynamic_cast<MacroSixSlider*>(&slider))
        return macroSlider->arrowStep(delta);

    // Generic juce::Slider fallback (none of the KLANG controls need it today,
    // but shared widgets in other plug-ins may).
    const double current = slider.getValue();
    const double proportion = slider.valueToProportionOfLength(current);
    double next = slider.proportionOfLengthToValue(
        juce::jlimit(0.0, 1.0, proportion + (double) delta * 0.001));

    if (std::abs(next - current) < 1.0e-12)
    {
        const double interval = slider.getInterval();
        const double span = slider.getMaximum() - slider.getMinimum();
        next = current
               + (double) delta
                     * (interval > 0.0 ? interval : span * 0.001);
    }

    next = juce::jlimit(slider.getMinimum(), slider.getMaximum(), next);
    slider.setValue(next, juce::sendNotificationSync);
    return true;
}

inline bool dispatchArrowKeyToControl(juce::Component* target,
                                      const juce::KeyPress& key, int delta)
{
    if (target == nullptr || ! target->isShowing() || ! target->isEnabled())
        return false;

    if (auto* choice = dynamic_cast<MacroSixChoice*>(target))
        return choice->arrowStepByKey(key);

    if (auto* filter = dynamic_cast<FilterSubtypeChoice*>(target))
        return filter->arrowStepByKey(key);

    if (auto* title = dynamic_cast<SectionTitleSwitch*>(target))
        return title->arrowStep(delta);

    if (auto* page = dynamic_cast<SectionPageSwitch*>(target))
        return page->arrowStep(delta);

    if (auto* toggle = dynamic_cast<MacroSixToggle*>(target))
        return toggle->arrowStep(delta);

    if (auto* modSlot = dynamic_cast<ModSlotSwitch*>(target))
        return modSlot->arrowStep();

    if (auto* push = dynamic_cast<MacroSixPushButton*>(target))
        return push->arrowStep(delta);

    if (auto* settings = dynamic_cast<GuiSettingsButton*>(target))
        return settings->arrowStep(delta);

    if (auto* knob = dynamic_cast<MacroSixKnob*>(target))
    {
        const int direction = sliderArrowDirection(key);
        return direction != 0 && knob->arrowStepByKey(direction);
    }

    if (auto* slider = dynamic_cast<juce::Slider*>(target))
    {
        const int direction = sliderArrowDirection(key);
        return direction != 0 && stepSliderByArrowKey(*slider, direction);
    }

    if (auto* combo = dynamic_cast<PresetComboBox*>(target))
        return combo->keyPressed(key);

    if (auto* combo = dynamic_cast<ModelComboBox*>(target))
        return combo->keyPressed(key);

    return false;
}

} // namespace polyui


