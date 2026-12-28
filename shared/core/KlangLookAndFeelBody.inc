    KlangLookAndFeel()
    {
        refreshColourScheme();
    }

    juce::MouseCursor getMouseCursorFor(juce::Component& component) override
    {
        return polyui::interaction::resolveCursor(component);
    }

    void applyPaletteColours()
    {
        const auto& p = activePalette();

        setColour(juce::TextButton::buttonColourId, p.buttonFill());
        setColour(juce::TextButton::buttonOnColourId, p.buttonActiveFill());
        setColour(juce::TextButton::textColourOffId, p.segmented.inactiveText);
        setColour(juce::TextButton::textColourOnId, p.segmented.activeText);

        setColour(juce::ComboBox::backgroundColourId, p.dropdownFill());
        setColour(juce::ComboBox::textColourId, p.textPrimary);
        setColour(juce::ComboBox::outlineColourId, p.hairline);
        setColour(juce::ComboBox::arrowColourId, p.textLabel);

        setColour(juce::Slider::backgroundColourId, p.hairline);
        setColour(juce::Slider::trackColourId, p.segmented.activeFill);
        setColour(juce::Slider::thumbColourId, p.knobPointer);
        setColour(juce::Slider::textBoxTextColourId, p.textPrimary);
        setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        setColour(juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);

        setColour(juce::Label::textColourId, p.textPrimary);

        // Dropdown lists use the open overlay sheet (Cream: light sheet, Dark:
        // #1A1E21 a tick above panelSurface).
        setColour(juce::PopupMenu::backgroundColourId, p.overlayFill());
        setColour(juce::PopupMenu::textColourId, p.textPrimary);
        setColour(juce::PopupMenu::highlightedBackgroundColourId, p.rowHighlight);
        setColour(juce::PopupMenu::highlightedTextColourId, p.textPrimary);
    }

    void refreshColourScheme() { applyPaletteColours(); }

    int getPopupMenuBorderSize() override
    {
        return 0;
    }

    void preparePopupMenuWindow(juce::Component& menuWindow) override
    {
        menuWindow.setOpaque(false);
        applyPopupFamilyMask(menuWindow);

        // Trim any leftover empty strip below the last row so the last row ends
        // flush with the bottom edge of the menu (the top row already starts at
        // the top edge with border size 0).
        int childBottom = 0;

        for (auto* child : menuWindow.getChildren())
            childBottom = juce::jmax(childBottom, child->getBottom());

        if (childBottom > 1 && childBottom <= menuWindow.getHeight())
            menuWindow.setSize(menuWindow.getWidth(), childBottom);

        // Open dropdown lists are clickable rows: hand cursor on every enabled
        // item, section separators stay normal.
        for (auto* child : menuWindow.getChildren())
            if (child != nullptr && child->isEnabled())
                child->setMouseCursor(juce::MouseCursor::PointingHandCursor);
    }

    void setPopupMenuTextHeight(float height)
    {
        popupMenuTextHeight = juce::jmax(0.0f, height);
    }

    float getPopupMenuTextHeight() const noexcept
    {
        return popupMenuTextHeight;
    }

    juce::Label* createSliderTextBox(juce::Slider& slider) override
    {
        auto* label = juce::LookAndFeel_V4::createSliderTextBox(slider);

        if (slider.isRotary())
        {
            label->setJustificationType(juce::Justification::centredLeft);
            label->setBorderSize(juce::BorderSize<int>(0));
        }

        return label;
    }

    juce::Label* createComboBoxTextBox(juce::ComboBox& box) override
    {
        auto* label = juce::LookAndFeel_V4::createComboBoxTextBox(box);
        label->setBorderSize(juce::BorderSize<int>(0, 4, 0, 4));
        label->setJustificationType(juce::Justification::centredLeft);
        label->setColour(juce::Label::textColourId,
                         box.findColour(juce::ComboBox::textColourId));
        return label;
    }

    juce::Slider::SliderLayout getSliderLayout(juce::Slider& slider) override
    {
        auto layout = juce::LookAndFeel_V4::getSliderLayout(slider);

        // Full-width tracks: no thumb-radius inset. The thumb itself is
        // clamped inside the track in drawLinearSlider.
        if (slider.isHorizontal()
            && slider.getTextBoxPosition() == juce::Slider::NoTextBox
            && (bool) slider.getProperties()["polyFullTrack"])
            layout.sliderBounds = slider.getLocalBounds();

        return layout;
    }

    float popupMenuTextHeight = 0.0f;
