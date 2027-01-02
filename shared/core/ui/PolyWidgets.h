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
#include "UiAccessibility.h"
#include "TextWrap.h"

#ifndef KLANG_THEME_CUSTOMIZATION
 #define KLANG_THEME_CUSTOMIZATION 0
#endif

#ifndef KLANG_UI_THEME_FAMILY_FILM
 #define KLANG_UI_THEME_FAMILY_FILM 0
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
            klangtheme::ui::typography::minTextScale, semiBold,
            klangtheme::ui::typography::trackingValue);
        const float leftInset = (float) (int) getProperties().getWithDefault(
            "filmTextLeftInset", 0);
        auto text = getText();

        if ((bool) getProperties().getWithDefault(
                "filmValueUpperCase", false))
            text = text.toUpperCase();

        const auto glyphs = klangtheme::ui::dropdown::layoutValueText(
            font, text, getLocalBounds().toFloat(), leftInset, false,
            (bool) getProperties().getWithDefault("filmValueNoCondense", false)
                ? 1.0f
                : klangtheme::ui::dropdown::valueTextMinScale);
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
                klangtheme::ui::typography::presetScale, true, 0.02f);
            const auto inkW = juce::GlyphArrangement::getStringWidth(
                font, getText().toUpperCase());
            const float textX =
                (float) klangtheme::ui::listLayout::presetTextInset;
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
                klangtheme::ui::arrow::hitDirectionWithLeftArrow(
                    textX, textEnd, x, leftArrowShift);

            if (direction != 0)
            {
                filmStepPending = direction;
                return;
            }

            if (getNumItems() <= 3)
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
            klangtheme::ui::typography::panelTitleScale, true,
            klangtheme::ui::typography::trackingTitle);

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
            g.setColour(klangtheme::ui::whitePrimary());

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
        setTitle(labelText.isNotEmpty() ? labelText.toUpperCase() : paramID);
        setDescription("Knob");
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

        double centreValue = 0.0;

        if (auto* p = state.getParameter(paramID))
        {
            const auto range = p->getNormalisableRange();
            slider.setRange(range.start, range.end, range.interval);

            // One formatter for host and editor (ParameterFormatting.h):
            // numeric-only values with units where meaningful and decimals
            // derived from the finest reachable step.
            const auto rangeCopy = range;
            const bool compactCentreUnit =
                paramID == "tuning" || paramID == "fineTuning"
                || paramID == "bendRange";
            slider.textFromValueFunction =
                [paramID, rangeCopy, compactCentreUnit](double value)
            {
                return compactCentreUnit
                           ? polyparam::formatValueCompact(
                                 paramID, (float) value, rangeCopy)
                           : polyparam::formatValue(
                                 paramID, (float) value, rangeCopy);
            };
            slider.valueFromTextFunction = [paramID, rangeCopy](
                                               const juce::String& text)
            {
                return (double) polyparam::parseValue(
                    paramID, text, rangeCopy);
            };

            // Fine drag and arrow keys work in proportion space for every
            // APVTS control, independent of the displayed unit/scale.
            slider.setNormalisedDisplay(true);
            slider.setPercentDecimals(3);

            if (paramID == "gain")
            {
                // Master Volume marks 0 dB like the other bipolar controls.
                slider.setShowZeroMarkerOnly(true);
            }
            else if (paramID == "tapeOutGain")
            {
                // Display is relative to the +15 dB null: the centre shows
                // 0 dB, the ends read -30 / +30 dB.
                centreValue = 15.0;
            }
            else if (paramID == "noiseTilt")
            {
                slider.getProperties().set("polyZeroValue", 1.0);
            }
            else if (paramID == "auxOscLevel")
            {
                // 0 = main output only, 0.5 = main + AUX, 1 = AUX only.
                slider.setShowZeroCentre(true);
                slider.setShowZeroMarkerOnly(true);
                slider.setCentreValue(0.5);
            }
            else if (paramID == "filterEnvAmount"
                     || paramID == "velocityToCutoff"
                     || paramID == "keytrack" || paramID == "pan")
            {
                slider.setShowZeroCentre(true);
            }
            else if (paramID == "tuning")
            {
                slider.setShowZeroCentre(true);
            }
            else if (paramID == "ampVolume")
            {
                // 0 dB sits at gain 1.0 in the middle: dim the marker there
                // like the zero markers on bipolar controls. The saturation
                // ring is toggled from the editor via setSaturationRing()
                // (controlled by the Amp Sat button / ampSat parameter).
                slider.getProperties().set("polyZeroValue", 1.0);
            }

            if (range.start < 0.0f && range.end > 0.0f)
            {
                slider.setDoubleClickReturnValue(true, centreValue);
                slider.setCentreValue(centreValue);

                // Bipolar ranges mark their 0 dB / 0 value.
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

        attachment =
            std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
                state, paramID, slider);
        lastSliderValue = slider.getValue();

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

        // VOICES defaults to 16; anchor that default at top centre so the
        // marker/arc sits at 12 o'clock exactly (range is 1..32).
        if (paramID == "voiceCount")
            slider.getProperties().set("klangRotaryAnchorValue", 16.0);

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
    // (e.g. the sequencer step value strip), including optional display
    // providers such as note names in sequencer note mode.
    juce::String getValueText()
    {
        const double value = slider.getValue();
        const auto defaultText = slider.getTextFromValue(value);
        return valueTextProvider
                   ? valueTextProvider(value, defaultText)
                   : defaultText;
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

    // Overlays that route keyboard input through their own focus ring can
    // stop the inner slider from grabbing keyboard focus on mouse-down, so
    // Tab/arrow keys stay with the overlay component.
    void setControlWantsKeyboardFocus(bool wantsFocus)
    {
        slider.setWantsKeyboardFocus(wantsFocus);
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
        setTitle(titleText.replace("\n", " "));
        updateLabelText();
    }

    // Optional display transform for the value readout (centre value and drag
    // label): gets the raw value and the default text, returns what to show.
    // Used e.g. for Unison on multi-source models to show the effective count.
    void setValueTextProvider(
        std::function<juce::String(double, const juce::String&)> provider)
    {
        valueTextProvider = std::move(provider);
        updateCentreValue();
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

    // Enables/removes the outer saturation ring (Amp Volume, controlled by the
    // Amp Sat switch). Saturation starts at 0 dB (gain 1.0) and fades towards
    // the maximum pointer angle.
    void setSaturationRing(bool shouldShow)
    {
        const bool hasRing =
            slider.getProperties().contains("polySatStart");

        if (shouldShow == hasRing)
            return;

        if (shouldShow)
            slider.getProperties().set("polySatStart", 1.0f);
        else
            slider.getProperties().remove("polySatStart");

        slider.repaint();
        repaint();
    }

    bool hasSaturationRing() const
    {
        return slider.getProperties().contains("polySatStart");
    }

    // Centre of the rotary circle in the component's parent coordinates (used
    // to place controls above a knob, e.g. the AMP SAT button).
    juce::Point<int> getRotaryCentreInParent() const
    {
        return getPosition() + slider.getBounds().getCentre();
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
        setAlpha(shouldEnable ? 1.0f
                              : (klangtheme::filmBase
                                     ? klangtheme::ui::state::disabledTextMin
                                     : 0.35f));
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

            // Film design rule: rotary captions keep a fixed distance from
            // the knob circle instead of the component bottom: 6 px between
            // the circle's outer edge and the top of the caption area. This
            // keeps every section consistent regardless of cell height and
            // aligns a two-line caption's first line with single-line
            // neighbours (e.g. PAN / SPREAD next to VOICES).
            if (showLabel && labelBelow && klangtheme::filmBase
                && ! compactRotary)
            {
                const auto sb = slider.getBounds().toFloat();
                float padding = 3.0f; // outerRingMax + 1, as in the painter
                if ((bool) slider.getProperties()["klangVolumeRing"])
                    padding = 8.0f;

                const float avail = juce::jmax(
                    1.0f, juce::jmin(sb.getWidth(), sb.getHeight())
                              - 2.0f * padding);
                float cap = 0.0f;

                if (slider.getProperties().contains(
                        "klangFilmStandardRotaryDiameter"))
                    cap = (float) slider.getProperties()[
                        "klangFilmStandardRotaryDiameter"];
                else if (slider.getProperties().contains(
                             "klangStandardRotaryDiameter"))
                    cap = (float) slider.getProperties()[
                        "klangStandardRotaryDiameter"];

                const float dia = cap > 0.0f ? juce::jmin(avail, cap) : avail;
                const float circleBottom = sb.getCentreY() + dia * 0.5f;
                const int labelTop = juce::roundToInt(circleBottom + 6.0f);
                labelArea.setY(labelTop);

                if (labelTop + labelArea.getHeight() > getHeight())
                    setPaintingIsUnclipped(true);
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

    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override
    {
        return makeActionAccessibility(
            *this, juce::AccessibilityRole::slider, {},
            [this] {
                const auto text = titleText.replace("\n", " ");
                return text.isNotEmpty() ? text : knobParameterId;
            },
            [] { return juce::String("Knob"); },
            [this]
            {
                const double value = slider.getValue();
                const auto defaultText = slider.getTextFromValue(value);
                return valueTextProvider
                           ? valueTextProvider(value, defaultText)
                           : defaultText;
            },
            false);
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
        const auto defaultText = slider.getTextFromValue(value);
        const auto text = valueTextProvider
                              ? valueTextProvider(value, defaultText)
                              : defaultText;
        centreValueLabel.setText(text, juce::dontSendNotification);

        // Film centre readout (prototype): Chakra Petch SemiBold 16 px, or
        // 12.5 px for three-character values such as "-12".
        if (klangtheme::filmBase)
            centreValueLabel.setFont(klangfont::filmNumeralFont(
                text.length() >= 3
                    ? klangtheme::ui::typography::valueCentreCompactScale
                    : klangtheme::ui::typography::valueCentreScale,
                false));
    }

    void updateLabelText()
    {
        const double value = slider.getValue();
        const auto defaultText = slider.getTextFromValue(value);
        const auto valueText = valueTextProvider
                                   ? valueTextProvider(value, defaultText)
                                   : defaultText;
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
    std::function<juce::String(double, const juce::String&)> valueTextProvider;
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
    // "Model " (painted uppercase); the open list shows the bare names.
    juce::String filmDisplayText() const
    {
        const auto text = getText();

        if (! filmTitleValue())
            return text;

        return klangtheme::ui::modelField::title(
            text,
            (bool) getProperties().getWithDefault("filmModelPrefix", false));
    }

    // Computes the film title-row text geometry in local coordinates:
    // filmTitleDropdown = left-aligned at x = 16, filmTitleValue =
    // right-aligned ending 16 px from the right edge.
    void filmTextRange(float& textX, float& textEnd) const
    {
        const auto font = klangfont::filmLabelFont(
            klangtheme::ui::typography::panelTitleScale, true,
            klangtheme::ui::typography::trackingTitle);
        const float textW = juce::GlyphArrangement::getStringWidth(
            font, filmDisplayText().toUpperCase());

        if ((bool) getProperties().getWithDefault("filmTitleValue", false))
        {
            textEnd = (float) getWidth()
                      - (float) klangtheme::ui::listLayout::titleTextInset;
            textX = textEnd - textW;
        }
        else
        {
            textX = (float) klangtheme::ui::listLayout::titleTextInset;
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
            klangtheme::ui::typography::minTextScale, semiBold,
            klangtheme::ui::typography::trackingValue);
        const float leftInset = (float) (int) getProperties().getWithDefault(
            "filmTextLeftInset", 0);
        auto text = getText();

        if ((bool) getProperties().getWithDefault(
                "filmValueUpperCase", false))
            text = text.toUpperCase();

        const bool rightAlign = (bool) getProperties().getWithDefault(
            "filmValueRightAlign", false);
        const auto glyphs = klangtheme::ui::dropdown::layoutValueText(
            font, text, getLocalBounds().toFloat(), leftInset, rightAlign,
            (bool) getProperties().getWithDefault("filmValueNoCondense", false)
                ? 1.0f
                : klangtheme::ui::dropdown::valueTextMinScale,
            (bool) getProperties().getWithDefault("filmValueSmallEllipsis",
                                                  false));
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
                    klangtheme::ui::arrow::hitDirection(textX, textEnd, x);

                if (direction != 0)
                {
                    filmStepPending = direction;
                    return;
                }

                // Prototype title dropdown: up to three entries toggle
                // directly; four or more open the list. Title values
                // (model) always open their list on text click.
                if (filmTitleDropdown() && getNumItems() <= 3)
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
                    klangtheme::ui::arrow::hitDirectionWithLeftArrow(
                        textX, textEnd, x, leftArrowShift);

                if (direction != 0)
                {
                    filmStepPending = direction;
                    return;
                }

                if (getNumItems() <= 3)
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
            || paramID == "ampEnvMode" || paramID == "noiseColor"
            || paramID == "noiseFilterMode")
            box.getProperties().set("filmValueUpperCase", true);

        // Film noise title-row choices: semi-bold like the section-title
        // dropdowns. (The left arrow room is the standard film value-
        // dropdown inset, see resized().)
        if (paramID == "noiseColor" || paramID == "noiseFilterMode")
            box.getProperties().set("filmValueSemiBold", true);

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
        setTitle(label.getText().isNotEmpty() ? label.getText() : paramID);
        setDescription("Dropdown");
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
                klangtheme::ui::typography::labelScale, false,
                klangtheme::ui::typography::trackingLabel);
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
            // Film value/panel dropdowns (standard rule): the combo spans
            // the full row including the left arrow room. The inset defaults
            // to valueArrowRoom so every manually placed dropdown also
            // reserves it; the section builder widens its components left by
            // the same amount and sets filmLeftBleed explicitly. Caption and
            // value text stay flush with the section content edge; hover
            // triangles flank the text and are hit-tested inside the combo.
            prevButton.setVisible(false);
            nextButton.setVisible(false);
            label.setVisible(showLabel);
            label.setBorderSize(juce::BorderSize<int>(0));

            const int bleed = (int) getProperties().getWithDefault(
                "filmLeftBleed", klangtheme::ui::listLayout::valueArrowRoom);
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

    bool activateWithKey(const juce::KeyPress& key)
    {
        if (! canStepWithArrowKeys())
            return false;

        if (key.getKeyCode() == juce::KeyPress::returnKey
            || key.getKeyCode() == juce::KeyPress::spaceKey)
            return box.keyPressed(juce::KeyPress(juce::KeyPress::returnKey));

        return false;
    }

    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override
    {
        return makeActionAccessibility(
            *this, juce::AccessibilityRole::comboBox,
            [this] { box.keyPressed(juce::KeyPress(juce::KeyPress::returnKey)); },
            [this] {
                const auto text = label.getText();
                return text.isNotEmpty() ? text : paramId;
            },
            [] { return juce::String("Dropdown"); },
            [this] { return box.getText(); }, false);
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
        setTitle(labelText.isNotEmpty() ? labelText.toUpperCase() : "Toggle");
        setDescription("Toggle");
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
            klangtheme::ui::typography::minTextScale, true,
            klangtheme::ui::typography::trackingValue);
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
                klangtheme::ui::typography::minTextScale, active,
                klangtheme::ui::typography::trackingValue));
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

    bool activateWithKey(const juce::KeyPress& key)
    {
        if (key.getKeyCode() != juce::KeyPress::returnKey
            && key.getKeyCode() != juce::KeyPress::spaceKey)
            return false;

        return arrowStep(1);
    }

    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override
    {
        return makeActionAccessibility(
            *this, juce::AccessibilityRole::toggleButton,
            [this] { arrowStep(1); },
            [this] {
                const auto text = label.getText();
                return text.isNotEmpty() ? text : juce::String("Toggle");
            },
            [] { return juce::String("Toggle"); },
            [this] { return choiceName(currentIndex); }, true,
            [this] { return numChoices == 2 && currentIndex != 0; });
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
        : ascending(shouldAscend), parameterId(paramID)
    {
        interaction::declare(*this, interaction::Cursor::Hand, interaction::Hover::None);
        auto title = juce::String("Envelope curve");
        if (paramID.containsIgnoreCase("attack"))
            title = "Attack curve";
        else if (paramID.containsIgnoreCase("decay"))
            title = "Decay curve";
        else if (paramID.containsIgnoreCase("release"))
            title = "Release curve";
        setTitle(title);
        setDescription("Envelope curve shape");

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
#if KLANG_UI_THEME_FAMILY_FILM
        juce::ignoreUnused(paperLook);
        const auto iconColour = accent.darker(0.30f);
#else
        const auto iconColour = paperLook ? klangtheme::paper::envelopeShape
                                           : accent.darker(0.30f);
#endif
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
    void cycle() { step(1); }

    void step(int delta)
    {
        if (choiceParam == nullptr || attachment == nullptr || numChoices <= 0
            || delta == 0)
            return;

        const int next = ((currentIndex + delta) % numChoices + numChoices)
                         % numChoices;
        currentIndex = next;
        repaint();
        attachment->setValueAsCompleteGesture((float)next);
    }

    bool canStepWithArrowKeys() const
    {
        return isEnabled() && choiceParam != nullptr && attachment != nullptr;
    }

    bool arrowStep(int delta)
    {
        if (! canStepWithArrowKeys() || delta == 0)
            return false;

        step(delta);
        return true;
    }

    bool activateWithKey(const juce::KeyPress& key)
    {
        if (key.getKeyCode() != juce::KeyPress::returnKey
            && key.getKeyCode() != juce::KeyPress::spaceKey)
            return false;

        return arrowStep(1);
    }

    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override
    {
        return makeActionAccessibility(
            *this, juce::AccessibilityRole::button,
            [this] { step(1); },
            [this] { return getTitle(); },
            [] { return juce::String("Envelope curve shape"); },
            [this] {
                if (choiceParam != nullptr
                    && juce::isPositiveAndBelow(currentIndex,
                                                choiceParam->choices.size()))
                    return choiceParam->choices[currentIndex];
                return juce::String();
            },
            false);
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

    juce::String parameterId;
    juce::AudioParameterChoice* choiceParam = nullptr;
    std::unique_ptr<juce::ParameterAttachment> attachment;
    int numChoices = 0;
    int currentIndex = 0;
    bool ascending = true;
    bool dragging = false;
};

// Continuous LFO shape control. Saw/Triangle use the curve parameter; Pulse
// and S&H use the rounding parameter (sharp left, rounded right).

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
               && (getClickingTogglesState() || segmentCount > 1
                   || (bool) getProperties().getWithDefault(
                       "arrowToggleSelf", false));
    }

    bool arrowStep(int delta)
    {
        if (! canStepWithArrowKeys() || delta == 0)
            return false;

        // Independent on/off buttons that happen to be laid out as a row
        // (e.g. SCHLAG's RANDOM "Selected Voices" switches) toggle themselves
        // instead of walking a radio group.
        if ((bool) getProperties().getWithDefault("arrowToggleSelf", false))
        {
            triggerClick();
            return true;
        }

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
                g.setColour(klangtheme::ui::whitePrimary().withAlpha(
                    down ? klangtheme::ui::alpha::stagePressed
                         : klangtheme::ui::alpha::activeFill));
                g.fillRect(rf);
            }

            if (highlighted && isEnabled() && ! on)
            {
                g.setColour(klangtheme::ui::whitePrimary().withAlpha(
                    klangtheme::ui::alpha::hover));
                g.fillRect(rf);
            }
            else if (highlighted && on)
            {
                g.setColour(klangtheme::ui::whitePrimary().withAlpha(
                    klangtheme::ui::alpha::stageHover));
                g.fillRect(rf);
            }

            if (down && isEnabled())
            {
                g.setColour(klangtheme::ui::whitePrimary().withAlpha(
                    klangtheme::ui::alpha::pressed));
                g.fillRect(rf);
            }

            g.setFont(klangfont::filmLabelFont(
                klangtheme::ui::typography::minTextScale, true, 0.05f));
            g.setColour(klangtheme::ui::whitePrimary().withAlpha(
                getAlpha() < 0.99f ? klangtheme::ui::state::disabledTextMin
                                   : (on ? 1.0f : 0.82f)));
            g.drawFittedText(getButtonText(), r.reduced(1, 0),
                             juce::Justification::centred, 1, 0.85f);
            return;
        }

        if ((bool) getProperties().getWithDefault("filmSaveButton", false))
        {
            // SAVE / SAVE AS in the same filled style as the FX stages.
            g.setColour(klangtheme::ui::colour::stageButtonActive);
            g.fillRect(rf);

            if (highlighted && isEnabled())
            {
                g.setColour(klangtheme::ui::whitePrimary().withAlpha(
                    klangtheme::ui::alpha::stageHover));
                g.fillRect(rf);
            }

            if (down && isEnabled())
            {
                g.setColour(klangtheme::ui::whitePrimary().withAlpha(
                    klangtheme::ui::alpha::pressed));
                g.fillRect(rf);
            }

            g.setFont(klangfont::filmLabelMediumFont(
                klangtheme::ui::typography::headerControlScale, 0.05f));
            g.setColour(klangtheme::ui::whitePrimary().withAlpha(
                getAlpha() < 0.99f ? klangtheme::ui::state::disabledTextMin
                                   : 1.0f));
            g.drawFittedText(getButtonText(), r.reduced(1, 0),
                             juce::Justification::centred, 1, 0.85f);
            return;
        }

        if (fxTitle)
        {
            if (highlighted)
            {
                g.setColour(klangtheme::ui::whitePrimary().withAlpha(
                    klangtheme::ui::alpha::hover));
                g.fillRect(rf);
            }

            const int textInset = (int) getProperties().getWithDefault(
                "filmFxTitleInset", 0);
            const int textExtra = (int) getProperties().getWithDefault(
                "filmFxTitleTextExtra", 0);
            auto textRect = r.reduced(1, 0).withTrimmedLeft(textInset);
            textRect.setWidth(textRect.getWidth() + textExtra);
            const auto font = klangfont::filmLabelFont(
                klangtheme::ui::typography::fxTitleScale, true, 0.02f);
            g.setFont(font);
            g.setColour(klangtheme::ui::whitePrimary());
            g.drawFittedText(getButtonText(), textRect,
                             juce::Justification::centredLeft, 1, 0.85f);
            return;
        }

        if (! drawsBox && segmentCount == 0)
        {
            if (highlighted && isEnabled())
            {
                g.setColour(klangtheme::ui::whitePrimary().withAlpha(
                    klangtheme::ui::alpha::hover));
                g.fillRect(rf);
            }

            g.setFont(klangfont::filmLabelFont(
                klangtheme::ui::typography::minTextScale, on || boldText,
                klangtheme::ui::typography::trackingValue));
            g.setColour(klangtheme::ui::whitePrimary().withAlpha(
                on ? 1.0f : (calmText ? klangtheme::ui::alpha::mutedText
                                      : klangtheme::ui::alpha::labelText)));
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
                klangtheme::ui::typography::minTextScale,
                (on && !calmText) || boldText,
                klangtheme::ui::typography::trackingValue);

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
                g.setColour(klangtheme::ui::whitePrimary().withAlpha(0.08f));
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
                    g.drawRect(rf.reduced(klangtheme::ui::frame::inset),
                               klangtheme::ui::frame::thickness);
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
                        g.setColour(klangtheme::ui::whitePrimary().withAlpha(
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
                                ? klangtheme::ui::whitePrimary()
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
            return klangtheme::ui::colour::sidePanel;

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

// Label that behaves like a hyperlink (used for the project URL).
class MacroSixLinkLabel : public juce::Label
{
public:
    std::function<void()> onClick;

    MacroSixLinkLabel()
    {
        interaction::declare(*this, interaction::Cursor::Hand, interaction::Hover::Underline);
        setJustificationType(juce::Justification::centredLeft);
        setDescription("Link");
    }

    void mouseUp(const juce::MouseEvent& e) override
    {
        if (contains(e.getPosition()) && onClick != nullptr)
            onClick();
    }

    bool activateWithKey(const juce::KeyPress& key)
    {
        if (key.getKeyCode() != juce::KeyPress::returnKey
            && key.getKeyCode() != juce::KeyPress::spaceKey)
            return false;

        if (onClick != nullptr)
            onClick();

        return true;
    }

    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override
    {
        return makeActionAccessibility(
            *this, juce::AccessibilityRole::hyperlink,
            [this] { if (onClick != nullptr) onClick(); },
            [this] {
                const auto text = getText();
                return text.isNotEmpty() ? text : juce::String("Link");
            },
            [] { return juce::String("Link"); }, {}, false);
    }
};

// Labels of the GUI options panel. They live in ui/settings.json so the
// wording can be changed without a rebuild.
struct GuiSettingsTexts
{
    juce::String title       { "SETTINGS" };
    juce::String theme       { "THEME" };
    juce::String valueLabels { "VALUE LABELS" };
    juce::String hint        { "Values still appear while holding shift or the right mouse button." };
    juce::String film        { "Film" };
    juce::String paper       { "Cream" };
    juce::String midDark     { "Mid-Dark" };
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
    juce::String tooltips    { "TOOLTIPS" };
    juce::String tooltipsOff { "Off" };
    juce::String tooltipsOn  { "On" };
    juce::String folder      { "USER FOLDER" };
    juce::String rescan      { "Rescan Folder" };
    juce::String openFolder  { "Open Folder" };
    juce::String multicore   { "MULTICORE" };
    juce::String multicoreOff { "Off" };
    juce::String multicoreOn { "On" };
    juce::String multicoreSingle { "Single thread (reference path)" };
    juce::String multicoreThreads { "worker threads" };
    juce::String multicoreHint {
        "Spreads active note stacks across CPU worker threads. Off keeps the single-thread reference path." };
    juce::String mcp         { "MCP SERVER" };
    juce::String mcpOff      { "Off" };
    juce::String mcpOn       { "On" };
    juce::String mcpCopy     { "Copy URL" };
    juce::String mcpHint     { "Local HTTP endpoint for AI control.\nCopy the URL into your MCP client." };
    juce::String close       { "Close" };
    juce::String cpuFallbackTitle { "FILM RENDERER: CPU FALLBACK!" };
    juce::String cpuFallbackForcedTitle { "FILM RENDERER: CPU FALLBACK (FORCED)!" };
    juce::String cpuFallbackDetail {
        "GPU mode is not active: grain only, no glow. The Film design is not reproduced 100 %." };
};

inline constexpr int guiSettingsSchemaVersion = 36;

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
    root->setProperty("tooltips", t.tooltips);
    root->setProperty("tooltipsOff", t.tooltipsOff);
    root->setProperty("tooltipsOn", t.tooltipsOn);
    root->setProperty("folder", t.folder);
    root->setProperty("rescan", t.rescan);
    root->setProperty("openFolder", t.openFolder);
    root->setProperty("multicore", t.multicore);
    root->setProperty("multicoreOff", t.multicoreOff);
    root->setProperty("multicoreOn", t.multicoreOn);
    root->setProperty("multicoreSingle", t.multicoreSingle);
    root->setProperty("multicoreThreads", t.multicoreThreads);
    root->setProperty("multicoreHint", t.multicoreHint);
    root->setProperty("mcp", t.mcp);
    root->setProperty("mcpOff", t.mcpOff);
    root->setProperty("mcpOn", t.mcpOn);
    root->setProperty("mcpCopy", t.mcpCopy);
    root->setProperty("mcpHint", t.mcpHint);
    root->setProperty("close", t.close);
    root->setProperty("cpuFallbackTitle", t.cpuFallbackTitle);
    root->setProperty("cpuFallbackForcedTitle", t.cpuFallbackForcedTitle);
    root->setProperty("cpuFallbackDetail", t.cpuFallbackDetail);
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
        take("tooltips", texts.tooltips);
        take("tooltipsOff", texts.tooltipsOff);
        take("tooltipsOn", texts.tooltipsOn);
        take("folder", texts.folder);
        take("rescan", texts.rescan);
        take("openFolder", texts.openFolder);
        take("multicore", texts.multicore);
        take("multicoreOff", texts.multicoreOff);
        take("multicoreOn", texts.multicoreOn);
        take("multicoreSingle", texts.multicoreSingle);
        take("multicoreThreads", texts.multicoreThreads);
        take("multicoreHint", texts.multicoreHint);
        take("mcp", texts.mcp);
        take("mcpOff", texts.mcpOff);
        take("mcpOn", texts.mcpOn);
        take("mcpCopy", texts.mcpCopy);
        take("mcpHint", texts.mcpHint);
        take("close", texts.close);
        take("cpuFallbackTitle", texts.cpuFallbackTitle);
        take("cpuFallbackForcedTitle", texts.cpuFallbackForcedTitle);
        take("cpuFallbackDetail", texts.cpuFallbackDetail);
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
                    klangtheme::ui::typography::minTextScale, on,
                    klangtheme::ui::typography::trackingValue));
            }
            else
            {
                klangtheme::paintFilmFramedControlBackground(
                    g, rf, on, highlighted, down, isEnabled());
                g.setFont(klangfont::filmLabelMediumFont(
                    klangtheme::ui::typography::labelScale,
                    klangtheme::ui::typography::trackingValue));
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

// Popup colour picker for the highlight colour: RGB sliders for quick
// adjustment plus a hex field for exact values such as #84FFE5.


// Two section titles side by side; the active one is underlined and the rest
// of the row is ruled like a normal section title.
// Vertical bar toggle for the mod matrix: dark when the slot is active, grey
// when it is bypassed.

// Dashed placeholder that adds another row/slot to a section on demand.

// Page index in a section title row. Unlike SectionTitleSwitch the whole row
// is clickable, so the page can be changed without aiming at the number.


// Running light for the step sequencer: five boxes, the current step filled.

// Invisible strip over the sequencer faders: dragging the mouse across it
// draws the step values in one gesture.



// Film section hairline (20 % white ink), used for the VOICES row dividers.




#include "PolyWidgetsFamily.h"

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

    if (auto* combo = dynamic_cast<juce::ComboBox*>(component))
        return combo->getNumItems() > 0;

    if (auto* choice = dynamic_cast<MacroSixChoice*>(component))
        return choice->canStepWithArrowKeys();

    if (familyCanStepWithArrowKeys(component))
        return true;

    if (auto* shape = dynamic_cast<EnvelopeShapeButton*>(component))
        return shape->canStepWithArrowKeys();

    if (auto* toggle = dynamic_cast<MacroSixToggle*>(component))
        return toggle->canStepWithArrowKeys();

    if (auto* push = dynamic_cast<MacroSixPushButton*>(component))
        return push->canStepWithArrowKeys();

    if (auto* settings = dynamic_cast<GuiSettingsButton*>(component))
        return settings->canStepWithArrowKeys();

    if (auto* knob = dynamic_cast<MacroSixKnob*>(component))
        return knob->canStepWithArrowKeys();

    if (auto* slider = dynamic_cast<juce::Slider*>(component))
        return slider->isEnabled() && slider->isVisible()
               && slider->getMaximum() > slider->getMinimum();

    // Plain JUCE buttons only respond to hover arrows when they are real
    // on/off toggles (action buttons like Save/Delete stay click-only).
    if (auto* button = dynamic_cast<juce::Button*>(component))
        return button->getClickingTogglesState();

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

// Steps a plain juce::ComboBox (e.g. SCHLAG's pattern selector) by one item,
// wrapping around and skipping separators/disabled entries. Sends a change
// notification so the combo's onChange runs like after a mouse selection.
inline bool stepGenericComboBoxByArrow(juce::ComboBox& combo, int delta)
{
    if (! combo.isEnabled() || delta == 0)
        return false;

    const int count = combo.getNumItems();

    if (count <= 0)
        return false;

    int index = combo.getSelectedItemIndex();

    if (index < 0)
        index = delta > 0 ? -1 : count;

    for (int n = 0; n < count; ++n)
    {
        index = ((index + delta) % count + count) % count;
        const int id = combo.getItemId(index);

        if (id > 0 && combo.isItemEnabled(id))
        {
            if (combo.getSelectedItemIndex() != index)
                combo.setSelectedItemIndex(index, juce::sendNotificationSync);

            return true;
        }
    }

    return false;
}

inline bool dispatchArrowKeyToControl(juce::Component* target,
                                      const juce::KeyPress& key, int delta)
{
    if (target == nullptr || ! target->isShowing() || ! target->isEnabled())
        return false;

    if (auto* choice = dynamic_cast<MacroSixChoice*>(target))
        return choice->arrowStepByKey(key);

    bool familyHandled = false;
    const bool familyResult =
        familyDispatchArrowKey(target, key, delta, familyHandled);
    if (familyHandled)
        return familyResult;

    if (auto* shape = dynamic_cast<EnvelopeShapeButton*>(target))
        return shape->arrowStep(delta);

    if (auto* toggle = dynamic_cast<MacroSixToggle*>(target))
        return toggle->arrowStep(delta);

    if (auto* push = dynamic_cast<MacroSixPushButton*>(target))
        return push->arrowStep(delta);

    if (auto* settings = dynamic_cast<GuiSettingsButton*>(target))
        return settings->arrowStep(delta);

    if (auto* button = dynamic_cast<juce::Button*>(target))
    {
        if (! button->getClickingTogglesState())
            return false;

        button->triggerClick();
        return true;
    }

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

    if (auto* combo = dynamic_cast<juce::ComboBox*>(target))
        return stepGenericComboBoxByArrow(*combo, delta);

    return false;
}

// Enter/Space activation for both standard JUCE controls and the custom
// clickable controls (choices, toggles, section switches, add row, links).
inline bool activateControlWithKey(juce::Component* target,
                                   const juce::KeyPress& key)
{
    if (target == nullptr || ! target->isVisible()
        || ! target->isEnabled())
        return false;

    const bool activate = key.getKeyCode() == juce::KeyPress::returnKey
                          || key.getKeyCode() == juce::KeyPress::spaceKey;

    if (! activate)
        return false;

    if (auto* choice = dynamic_cast<MacroSixChoice*>(target))
        return choice->activateWithKey(key);

#if KLANG_UI_THEME_FAMILY_FILM
    if (auto* filter = dynamic_cast<FilterSubtypeChoice*>(target))
        return filter->activateWithKey(key);

    if (auto* title = dynamic_cast<SectionTitleSwitch*>(target))
        return title->activateWithKey(key);

    if (auto* page = dynamic_cast<SectionPageSwitch*>(target))
        return page->activateWithKey(key);

    if (auto* add = dynamic_cast<DashedAddButton*>(target))
        return add->activateWithKey(key);
#endif

    if (auto* toggle = dynamic_cast<MacroSixToggle*>(target))
        return toggle->activateWithKey(key);

    if (auto* shape = dynamic_cast<EnvelopeShapeButton*>(target))
        return shape->activateWithKey(key);

    if (auto* link = dynamic_cast<MacroSixLinkLabel*>(target))
        return link->activateWithKey(key);

    if (auto* button = dynamic_cast<juce::Button*>(target))
    {
        button->triggerClick();
        return true;
    }

    if (auto* combo = dynamic_cast<juce::ComboBox*>(target))
        return combo->keyPressed(key);

    return false;
}

} // namespace polyui


