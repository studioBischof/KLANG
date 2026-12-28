#pragma once

// Legacy-only widgets included by shared/core/ui/PolyWidgets.h inside
// namespace polyui. The highlight colour picker belongs to the legacy theme
// customization controls (not part of the Film GUI OPTIONS overlay).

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

// Shared core widgets cover all legacy controls used by SCHLAG (MacroSixKnob,
// MacroSixChoice, MacroSixToggle, MacroSixPushButton, MacroSixSectionFrame,
// PresetComboBox, ModelComboBox, MacroSixLinkLabel); the family arrow hooks
// below stay no-ops.
inline bool familyCanStepWithArrowKeys(juce::Component*) { return false; }

inline bool familyDispatchArrowKey(juce::Component*,
                                   const juce::KeyPress&, int,
                                   bool& handled)
{
    handled = false;
    return false;
}
