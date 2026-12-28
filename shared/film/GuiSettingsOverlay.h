#pragma once

// Film-only GUI OPTIONS overlay (KLANG). Included by
// shared/film/PolyWidgetsFamily.h inside namespace polyui; the legacy theme,
// style/CRT controls and highlight picker are not part of the Film overlay.
// Created class names stay in namespace polyui.

class GuiSettingsOverlay : public juce::Component
{
public:
    explicit GuiSettingsOverlay(const GuiSettingsTexts& textsIn = {})
        : texts(textsIn)
    {
        setTitle("GUI OPTIONS");
        setDescription("GUI options overlay");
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
                g.setColour(klangtheme::color::text::labelGray);
                const float textX =
                    (float) linkArea.getX() + (float) linkBorder.getLeft();
                g.fillRect(textX + linkInk.getX(),
                           (float) linkArea.getBottom() - 1.0f,
                           linkInk.getWidth(), 1.0f);
            }

            // Section title hairlines, matching MacroSixSectionFrame in the
            // Master FX overlay.
            const auto drawTitleRule = [&g](const juce::Label& label,
                                            int endX)
            {
                if (! label.isVisible() || label.getText().isEmpty())
                    return;

                const auto bounds = label.getBounds();
                const auto font = label.getFont();
                const float captionWidth =
                    juce::GlyphArrangement::getStringWidth(font,
                                                           label.getText());
                const float lineStart =
                    (float) bounds.getX() + captionWidth
                    + (float) designtokens::titleRuleTextGap;
                const float lineEnd = (float) endX;

                if (lineEnd > lineStart)
                {
                    g.setColour(klangtheme::color::border::hairline);
                    g.drawHorizontalLine(
                        bounds.getY() + designtokens::titleRuleOffset,
                        lineStart, lineEnd);
                }
            };

            constexpr int columnGap = 24;
            const int pad = klangtheme::film::layout::overlayPadding;
            const int innerWidth = panel.getWidth() - 2 * pad;
            const int columnWidth = (innerWidth - columnGap) / 2;
            const int leftEnd = pad + columnWidth;
            const int rightEnd = panel.getWidth() - pad;
            drawTitleRule(numbersCaption, leftEnd);
            drawTitleRule(animationsCaption, rightEnd);
            drawTitleRule(folderCaption, leftEnd);
            drawTitleRule(mcpCaption, rightEnd);

            // Update notice is a clickable link: underline it like the project
            // link when a newer GitHub release is available.
            if (updateLabel.isVisible() && updateLabel.getText().isNotEmpty())
            {
                const auto updateArea = updateLabel.getBounds();
                const auto updateBorder = updateLabel.getBorderSize();
                const juce::Font updateFont { updateLabel.getFont() };
                juce::GlyphArrangement updateGlyphs;
                updateGlyphs.addLineOfText(updateFont, updateLabel.getText(),
                                           0.0f, 0.0f);
                const auto updateInk = updateGlyphs.getBoundingBox(
                    0, updateGlyphs.getNumGlyphs(), true);

                if (updateInk.getWidth() > 0.0f)
                {
                    g.setColour(accent);
                    const float textX =
                        (float) updateArea.getX()
                        + (float) updateBorder.getLeft();
                    g.fillRect(textX + updateInk.getX(),
                               (float) updateArea.getBottom() - 1.0f,
                               updateInk.getWidth(), 1.0f);
                }
            }
        };

        title.setText(texts.title, juce::dontSendNotification);
        title.setFont(juce::Font(klangfont::options(
            designtokens::typography::overlayTitle, juce::Font::bold)));
        title.setColour(juce::Label::textColourId, text);
        title.setJustificationType(juce::Justification::centredLeft);
        panel.addAndMakeVisible(title);

        numbersCaption.setText(texts.valueLabels, juce::dontSendNotification);
        styleCaptionLabel(numbersCaption);
        panel.addAndMakeVisible(numbersCaption);

        animationsCaption.setText(texts.animations, juce::dontSendNotification);
        styleCaptionLabel(animationsCaption);
        panel.addAndMakeVisible(animationsCaption);

        folderCaption.setText(texts.folder, juce::dontSendNotification);
        styleCaptionLabel(folderCaption);
        panel.addAndMakeVisible(folderCaption);

        mcpCaption.setText(texts.mcp, juce::dontSendNotification);
        styleCaptionLabel(mcpCaption);
        panel.addAndMakeVisible(mcpCaption);

        mcpStatusLabel.setFont(juce::Font(
            klangfont::options(designtokens::typography::valueCompact)));
        mcpStatusLabel.setColour(juce::Label::textColourId, dimText);
        mcpStatusLabel.setJustificationType(
            juce::Justification::centredLeft);
        mcpStatusLabel.setInterceptsMouseClicks(false, false);
        panel.addAndMakeVisible(mcpStatusLabel);

        mcpHintLabel.setText(texts.mcpHint, juce::dontSendNotification);
        mcpHintLabel.setFont(juce::Font(
            klangfont::options(designtokens::typography::description)));
        mcpHintLabel.setColour(juce::Label::textColourId, dimText);
        mcpHintLabel.setJustificationType(juce::Justification::topLeft);
        mcpHintLabel.setInterceptsMouseClicks(false, false);
        panel.addAndMakeVisible(mcpHintLabel);

        hintLabel.setText(texts.hint, juce::dontSendNotification);
        hintLabel.setFont(juce::Font(klangfont::options(designtokens::typography::body)));
        hintLabel.setColour(juce::Label::textColourId, dimText);
        hintLabel.setJustificationType(juce::Justification::centredLeft);
        panel.addAndMakeVisible(hintLabel);

        // Film renderer status: visible only while the CPU fallback is active
        // (GPU unavailable, compiled off or forced via gui-state.json).
        renderStatusTitle.setText(texts.cpuFallbackTitle,
                                  juce::dontSendNotification);
        renderStatusTitle.setFont(juce::Font(klangfont::options(
            designtokens::typography::valueCompact, juce::Font::bold)));
        renderStatusTitle.setColour(
            juce::Label::textColourId,
            klangtheme::ui::colour::textPrimary);
        renderStatusTitle.setJustificationType(
            juce::Justification::centredLeft);
        renderStatusTitle.setInterceptsMouseClicks(false, false);
        panel.addAndMakeVisible(renderStatusTitle);
        renderStatusTitle.setVisible(false);

        renderStatusDetail.setText(texts.cpuFallbackDetail,
                                   juce::dontSendNotification);
        renderStatusDetail.setFont(juce::Font(
            klangfont::options(designtokens::typography::valueCompact)));
        renderStatusDetail.setColour(juce::Label::textColourId, dimText);
        renderStatusDetail.setJustificationType(
            juce::Justification::centredLeft);
        renderStatusDetail.setInterceptsMouseClicks(false, false);
        panel.addAndMakeVisible(renderStatusDetail);
        renderStatusDetail.setVisible(false);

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
        setup(mcpOffButton, texts.mcpOff);
        setup(mcpOnButton, texts.mcpOn);
        setup(copyMcpButton, texts.mcpCopy);
        setup(closeButton, texts.close);

        mcpOffButton.setV05SegmentGroup(0, 2, false);
        mcpOnButton.setV05SegmentGroup(1, 2, false);
        mcpOffButton.setTooltip("MCP server off - no AI control");
        mcpOnButton.setTooltip("Start the local MCP server for AI control");
        rescanButton.setTooltip(
            "Reload presets, tooltips, tutorials and UI style from Documents/KLANG");
        openFolderButton.setTooltip("Open the KLANG user folder (Documents/KLANG)");
        rescanButton.onClick = [this] { if (onRescan) onRescan(); };
        openFolderButton.onClick = [this] { if (onOpenFolder) onOpenFolder(); };
        copyMcpButton.setTooltip("Copy the MCP server URL to the clipboard");
        copyMcpButton.onClick = [this]
        {
            if (mcpCopyUrl.isNotEmpty())
                juce::SystemClipboard::copyTextToClipboard(mcpCopyUrl);
        };
        mcpOffButton.onClick = [this]
        {
            if (onMcpEnabledSelected) onMcpEnabledSelected(false);
        };
        mcpOnButton.onClick = [this]
        {
            if (onMcpEnabledSelected) onMcpEnabledSelected(true);
        };

        closeButton.setColour(juce::TextButton::textColourOffId, text);

        versionLabel.setJustificationType(juce::Justification::centredLeft);
        versionLabel.setFont(juce::Font(klangfont::options(
            designtokens::typography::body, juce::Font::bold)));
        versionLabel.setColour(juce::Label::textColourId, text);
        versionLabel.setMinimumHorizontalScale(1.0f);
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

        // Shown only when GitHub reports a newer release: sits on the same
        // row as the version number, clickable to the project landing page.
        updateLabel.setFont(juce::Font(klangfont::options(designtokens::typography::body)));
        updateLabel.setColour(juce::Label::textColourId, accent);
        updateLabel.setTooltip("Open project landing page");
        updateLabel.onClick = [this]
        {
            if (updateUrl.isNotEmpty())
                juce::URL(updateUrl).launchInDefaultBrowser();
        };
        panel.addAndMakeVisible(updateLabel);
        updateLabel.setVisible(false);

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

        hideButton.onClick = [this] { if (onNumbersModeSelected) onNumbersModeSelected(0); };
        dragButton.onClick = [this] { if (onNumbersModeSelected) onNumbersModeSelected(1); };
        animOffButton.onClick = [this] { if (onAnimationModeSelected) onAnimationModeSelected(0); };
        animOnButton.onClick = [this] { if (onAnimationModeSelected) onAnimationModeSelected(1); };
        animIconButton.onClick = [this] { if (onAnimationModeSelected) onAnimationModeSelected(2); };
        closeButton.onClick = [this] { if (onClose) onClose(); };
    }

    std::function<void(int)> onThemeSelected;
    std::function<void(int)> onNumbersModeSelected;
    std::function<void(int)> onAnimationModeSelected;
    std::function<void()> onClose;
    std::function<void()> onRescan;
    std::function<void()> onOpenFolder;
    std::function<void(bool)> onMcpEnabledSelected;
    // Legacy overlay API kept for source compatibility of editor callbacks
    // (not used by the Film overlay).
    std::function<void()> onLoadTheme;
    std::function<void()> onSaveTheme;
    std::function<void()> onResetStyle;
    std::function<void(float, float, float)> onTextStyleChanged;
    std::function<void(int, int, int)> onHighlightColorChanged;
    std::function<void(bool)> onHighlightFollowTextStyleChanged;
    std::function<void(juce::Colour)> onBackdropColorChanged;
    std::function<void(bool, float, float, float)> onMonitorChanged;

    // Film renderer notice: shown whenever the runtime uses the CPU fallback
    // instead of the GPU post-process. `forced` marks the deliberate
    // gui-state.json CPU mode.
    void setFilmRendererStatus(bool cpuFallback, bool forced)
    {
        const bool changed = renderStatusVisible != cpuFallback;
        renderStatusVisible = cpuFallback;
        renderStatusTitle.setVisible(cpuFallback);
        renderStatusDetail.setVisible(cpuFallback);

        if (cpuFallback)
        {
            renderStatusTitle.setText(
                forced ? texts.cpuFallbackForcedTitle
                       : texts.cpuFallbackTitle,
                juce::dontSendNotification);
            renderStatusDetail.setText(texts.cpuFallbackDetail,
                                       juce::dontSendNotification);
        }

        if (changed)
            resized();

        repaint();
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

    // Landing page opened by the "a new version is on GitHub" notice.
    void setUpdateUrl(const juce::String& url) { updateUrl = url; }

    // Shows/hides the update notice next to the version number. Pass an empty
    // string to hide it (current version is up to date or the check failed).
    void setUpdateAvailable(const juce::String& latestTag)
    {
        const bool wasVisible = updateLabel.isVisible();
        const auto trimmed = latestTag.trim();

        if (trimmed.isEmpty())
        {
            updateLabel.setText({}, juce::dontSendNotification);
            updateLabel.setVisible(false);
        }
        else
        {
            updateLabel.setText(
                juce::String(juce::CharPointer_UTF8(
                    "\xE2\x80\x93 an update is available on GitHub: "))
                    + trimmed,
                juce::dontSendNotification);
            updateLabel.setVisible(true);
        }

        if (wasVisible != updateLabel.isVisible())
            resized();

        repaint();
    }

    // MCP server switch and status/URL shown below USER FOLDER.
    void setMcpState(bool enabled, const juce::String& statusText,
                     const juce::String& copyUrl = {})
    {
        if (copyUrl.isNotEmpty())
            mcpCopyUrl = copyUrl;

        mcpOffButton.setToggleState(! enabled, juce::dontSendNotification);
        mcpOnButton.setToggleState(enabled, juce::dontSendNotification);
        mcpOffButton.repaint();
        mcpOnButton.repaint();
        mcpStatusLabel.setText(statusText, juce::dontSendNotification);
        mcpStatusLabel.setColour(
            juce::Label::textColourId,
            enabled ? accent : dimText);
        repaint();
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
        juce::ignoreUnused(themeIndex);
        hideButton.setToggleState(numbersMode == 0, juce::dontSendNotification);
        dragButton.setToggleState(numbersMode == 1, juce::dontSendNotification);
        animOffButton.setToggleState(animationMode == 0,
                                     juce::dontSendNotification);
        animOnButton.setToggleState(animationMode == 1,
                                    juce::dontSendNotification);
        animIconButton.setToggleState(animationMode == 2,
                                      juce::dontSendNotification);

        versionLabel.setColour(juce::Label::textColourId, text);
        hintLabel.setColour(juce::Label::textColourId, dimText);
        renderStatusTitle.setColour(
            juce::Label::textColourId,
            klangtheme::ui::colour::textPrimary);
        renderStatusDetail.setColour(juce::Label::textColourId, dimText);
        linkLabel.setColour(juce::Label::textColourId, accent);
        updateLabel.setColour(juce::Label::textColourId, accent);
        mcpStatusLabel.setColour(
            juce::Label::textColourId,
            mcpOnButton.getToggleState() ? accent : dimText);
        mcpHintLabel.setColour(juce::Label::textColourId, dimText);
        creditsTitle.setColour(juce::Label::textColourId, accent);

        for (auto& line : creditLines)
            line.setColour(juce::Label::textColourId, dimText);

        for (auto& line : creditLinesRight)
            line.setColour(juce::Label::textColourId, dimText);

        repaint();
    }

    void paint(juce::Graphics& g) override
    {
        g.fillAll(roles::scrim());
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
        constexpr float baseHeight = 364.0f;
        constexpr float creditsBase = 380.0f;
        const float statusHeight = renderStatusVisible ? 40.0f : 0.0f;
        const float virtHeight =
            (creditsVisible ? (float)(creditsBase + creditsHeight) : baseHeight)
            + statusHeight;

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
                        .reduced(klangtheme::film::layout::overlayPadding);

        title.setBounds(body.removeFromTop(20));
        body.removeFromTop(18);

        // All overlay buttons derive from the section button height token
        // (26 px in film design pixels). This overlay's virtual 660-px canvas
        // is scaled by filmEditorHeight / editorHeight (~1.0747) at the
        // reference window, so the virtual row height is 24 px -> 25.8 px
        // ~ 26 px and scales with the rest of the UI like the sections.
        const int buttonRowH = juce::jmax(
            1, juce::roundToInt(
                   (float) klangtheme::ui::layout::buttonHeight
                   * (float) designtokens::editorHeight
                   / (float) klangtheme::ui::layout::editorHeight));

        constexpr int gap = 10;
        const auto buttonFont = juce::Font(klangfont::options(
            juce::jmin(designtokens::typography::buttonMax,
                       (float) buttonRowH
                           * designtokens::typography::heightRatio)));
        const auto textWidth = [&buttonFont](const juce::String& text)
        {
            return juce::roundToInt(
                juce::GlyphArrangement::getStringWidth(buttonFont, text));
        };

        // Prominent CPU-fallback notice at the top of the options panel,
        // before VALUE LABELS. The 40 virtual px are accounted for in
        // statusHeight above.
        if (renderStatusVisible)
        {
            body.removeFromTop(2);
            renderStatusTitle.setBounds(body.removeFromTop(14));
            renderStatusDetail.setBounds(body.removeFromTop(16));
            body.removeFromTop(8);
        }

        // Two-column settings grid:
        //   VALUE LABELS | ANIMATIONS
        //   USER FOLDER  | MCP SERVER
        // followed by the full-width VERSION footer and THANKS credits block.
        constexpr int columnGap = 24;
        const int columnWidth = (body.getWidth() - columnGap) / 2;

        body.removeFromTop(2);
        const auto hintFont = hintLabel.getFont();
        const auto wrappedHint =
            preventWidowLine(texts.hint, hintFont, (float) columnWidth);
        const int hintLines = juce::jmax(
            1, juce::StringArray::fromLines(wrappedHint).size());
        const int hintHeight = hintLines * 16;
        auto topRow =
            body.removeFromTop(14 + 8 + buttonRowH + 8 + hintHeight);
        auto numbersColumn = topRow.removeFromLeft(columnWidth);
        topRow.removeFromLeft(columnGap);
        auto animationsColumn = topRow.removeFromLeft(columnWidth);

        numbersCaption.setBounds(numbersColumn.removeFromTop(14));
        numbersColumn.removeFromTop(8);

        auto numbersRow = numbersColumn.removeFromTop(buttonRowH);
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

        numbersColumn.removeFromTop(8);
        hintLabel.setText(wrappedHint, juce::dontSendNotification);
        hintLabel.setJustificationType(juce::Justification::topLeft);
        hintLabel.setBounds(numbersColumn.removeFromTop(hintHeight));

        animationsCaption.setBounds(animationsColumn.removeFromTop(14));
        animationsColumn.removeFromTop(8);

        auto animationsRow = animationsColumn.removeFromTop(buttonRowH);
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

        body.removeFromTop(10);
        constexpr int mcpHintHeight = 32;
        auto secondRow = body.removeFromTop(
            14 + 8 + buttonRowH + 4 + 16 + 6 + mcpHintHeight);
        auto folderColumn = secondRow.removeFromLeft(columnWidth);
        secondRow.removeFromLeft(columnGap);
        auto mcpColumn = secondRow.removeFromLeft(columnWidth);

        folderCaption.setBounds(folderColumn.removeFromTop(14));
        folderColumn.removeFromTop(8);

        auto folderRow = folderColumn.removeFromTop(buttonRowH);
        const int folderLabelW = juce::jmax(
            textWidth(rescanButton.getButtonText()),
            textWidth(openFolderButton.getButtonText()));
        const int folderWidth = juce::jmin(
            juce::jmax(folderLabelW + 40, 120),
            juce::jmax(1, (folderRow.getWidth() - gap) / 2));
        rescanButton.setBounds(folderRow.removeFromLeft(folderWidth));
        folderRow.removeFromLeft(gap);
        openFolderButton.setBounds(folderRow.removeFromLeft(folderWidth));

        // MCP server: off/on toggle, Copy URL and the local endpoint URL (or
        // an error status when the port is already in use).
        mcpCaption.setBounds(mcpColumn.removeFromTop(14));
        mcpColumn.removeFromTop(8);

        auto mcpRow = mcpColumn.removeFromTop(buttonRowH);
        {
            const auto measureFont = juce::Font(klangfont::options(
                juce::jmin(designtokens::typography::buttonMax,
                           (float) mcpRow.getHeight()
                               * designtokens::typography::heightRatio)));
            const int labelW = juce::jmax(
                juce::roundToInt(juce::GlyphArrangement::getStringWidth(
                    measureFont, mcpOffButton.getButtonText())),
                juce::roundToInt(juce::GlyphArrangement::getStringWidth(
                    measureFont, mcpOnButton.getButtonText())));
            const int cellWidth = juce::jmin(
                labelW + 28, juce::jmax(1, mcpRow.getWidth() / 3));
            mcpOffButton.setBounds(mcpRow.removeFromLeft(cellWidth));
            mcpOnButton.setBounds(mcpRow.removeFromLeft(cellWidth));
            mcpRow.removeFromLeft(gap);
            const int copyWidth = juce::jmin(
                textWidth(copyMcpButton.getButtonText()) + 28,
                juce::jmax(1, mcpRow.getWidth()));
            copyMcpButton.setBounds(mcpRow.removeFromLeft(copyWidth));
        }

        mcpColumn.removeFromTop(4);
        mcpStatusLabel.setBounds(mcpColumn.removeFromTop(16));
        mcpColumn.removeFromTop(6);
        mcpHintLabel.setText(
            preventWidowLine(texts.mcpHint, mcpHintLabel.getFont(),
                             (float) columnWidth),
            juce::dontSendNotification);
        mcpHintLabel.setBounds(mcpColumn.removeFromTop(mcpHintHeight));

        // The version/URL/credits footer is only supporting text: give it
        // clearly more air below the last menu row.
        body.removeFromTop(14);
        auto aboutRow = body.removeFromTop(40);
        auto versionRow = aboutRow.removeFromTop(18);
        {
            const int versionWidth = juce::jmin(
                versionRow.getWidth(),
                juce::roundToInt(
                    juce::GlyphArrangement::getStringWidth(
                        versionLabel.getFont(), versionLabel.getText()))
                    + 12);
            versionLabel.setBounds(versionRow.removeFromLeft(versionWidth));

            if (updateLabel.isVisible())
            {
                const int updateWidth = juce::jmin(
                    versionRow.getWidth(),
                    juce::roundToInt(juce::GlyphArrangement::getStringWidth(
                        updateLabel.getFont(), updateLabel.getText()))
                        + 4);
                updateLabel.setBounds(
                    versionRow.removeFromLeft(juce::jmax(0, updateWidth)));
            }
        }
        aboutRow.removeFromTop(2); // link sits closer to its version number
        {
            const int linkWidth = juce::jmin(
                aboutRow.getWidth(),
                juce::roundToInt(juce::GlyphArrangement::getStringWidth(
                    linkLabel.getFont(), linkLabel.getText()))
                    + 4);
            linkLabel.setBounds(
                aboutRow.removeFromTop(18).removeFromLeft(
                    juce::jmax(0, linkWidth)));
        }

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

    juce::Label title;
    juce::Label numbersCaption;
    juce::Label animationsCaption;
    juce::Label folderCaption;
    juce::Label mcpCaption;
    PolyOverlayPanel panel;
    GuiSettingsButton hideButton;
    GuiSettingsButton dragButton;
    GuiSettingsButton animOffButton;
    GuiSettingsButton animOnButton;
    GuiSettingsButton animIconButton;
    FlashTextButton rescanButton;
    FlashTextButton openFolderButton;
    GuiSettingsButton mcpOffButton;
    GuiSettingsButton mcpOnButton;
    FlashTextButton copyMcpButton;
    FlashTextButton closeButton;
    GuiSettingsTexts texts;
    juce::Label versionLabel;
    juce::Label hintLabel;
    juce::Label renderStatusTitle;
    juce::Label renderStatusDetail;
    juce::Label mcpStatusLabel;
    juce::Label mcpHintLabel;
    bool renderStatusVisible = false;
    MacroSixLinkLabel linkLabel;
    MacroSixLinkLabel updateLabel;
    juce::String linkUrl;
    juce::String updateUrl;
    juce::String mcpCopyUrl;
    juce::Label creditsTitle;
    std::array<juce::Label, 6> creditLines;
    std::array<juce::Label, 6> creditLinesRight;
    bool creditsVisible = false;
    int creditLineCount = 0;
    int creditLineCountRight = 0;
};
