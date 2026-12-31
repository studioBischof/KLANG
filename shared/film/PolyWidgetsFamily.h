#pragma once

// Film-family widgets included by shared/core/ui/PolyWidgets.h inside
// namespace polyui. This header contains only Film/KLANG-only controls; legacy
// products get shared/legacy/PolyWidgetsFamily.h instead.

class LfoCurveSlider : public MacroSixSlider
{
public:
    LfoCurveSlider(juce::AudioProcessorValueTreeState& state,
                   const juce::String& paramID)
        : statePtr(&state), curveParamId(paramID)
    {
        setTitle(paramID.startsWith("lfo2") ? "LFO 2 curve"
                 : paramID.startsWith("lfo3") ? "LFO 3 curve"
                                              : "LFO 1 curve");
        setDescription("LFO curve shape");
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
            g.fillRect(box);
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
        g.drawRect(box.reduced(0.5f), juce::jmax(1.0f, klangtheme::geometry::strokeHairline));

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

    // Re-evaluates the curve/rounding mode from the shape parameter (called
    // by the editor's panel sync so a hidden/shown strip can never keep a
    // stale disabled state).
    void refreshShapeMode() { updateMode(); }

private:
    void updateMode()
    {
        const int shape = shapeParam != nullptr ? shapeParam->getIndex() : 0;

        if (shape == lastShape && attachment != nullptr)
            return;

        lastShape = shape;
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
    int lastShape = -1;
    bool roundMode = false;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>
        attachment;
    std::unique_ptr<juce::ParameterAttachment> shapeAttachment;
    juce::AudioParameterChoice* shapeParam = nullptr;
};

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
        g.setColour(klangtheme::ui::whitePrimary().withAlpha(
            klangtheme::ui::alpha::meterWell));
        g.fillRect(r);

        const auto inner = r.reduced(2.0f, 2.0f);
        if (inner.getWidth() <= 0.0f || inner.getHeight() <= 0.0f)
            return;

        const float db = juce::Decibels::gainToDecibels(displayLevel, -60.0f);
        const float norm = juce::jlimit(0.0f, 1.0f, (db + 60.0f) / 66.0f);
        const float fillH = inner.getHeight() * norm;

        if (fillH > 0.5f)
        {
            g.setColour(klangtheme::ui::whitePrimary());
            g.fillRect(inner.withTop(inner.getBottom() - fillH));
        }

        if (clipHold > 0)
        {
            // Overload bar at the very top edge (like the V05 meter), so
            // it stays visible above the level fill on the dim well.
            const float barH = (inner.getY() - r.getY())
                               + juce::jmin(1.5f, inner.getHeight() * 0.1f);
            g.setColour(klangtheme::ui::whitePrimary());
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
            g.setColour(klangtheme::ui::whitePrimary().withAlpha(
                down || flash ? 0.16f : 0.08f));
            g.fillRect(r);
        }

        // Prototype header settings: three hamburger lines, wider than tall
        // (16 x 2 px lines with 5 px centre spacing on the 1388 canvas ->
        // 14.1 x 1.8 px with 4.4 px centre spacing here), 86 % white.
        const auto ink = klangtheme::ui::whitePrimary().withAlpha(
            hot ? 1.0f : 0.86f);
        const float s = klangtheme::ui::layout::titlebarScale;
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

class ModSlotSwitch : public juce::Button,
                      private juce::Timer
{
public:
    ModSlotSwitch() : juce::Button("Mod slot enabled")
    {
        setClickingTogglesState(true);
        interaction::declare(*this, interaction::Cursor::Hand, interaction::Hover::None);
        setTitle("Mod slot enabled");
        setDescription("On/off switch");
    }

    ~ModSlotSwitch() override
    {
        stopTimer();
    }

    // Optional row interactions (mod matrix slot switch). Left unset for the
    // other uses of this switch so they keep the stock Button behaviour.
    std::function<void(juce::Point<int>)> onRightClick;
    std::function<bool()> onLongPressStart;
    std::function<void(juce::Point<int>)> onLongPressDrag;
    std::function<void()> onLongPressEnd;

    void mouseDown(const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu() && onRightClick != nullptr)
        {
            onRightClick(e.getScreenPosition());
            return;
        }

        if (onLongPressStart == nullptr || ! e.mods.isLeftButtonDown())
        {
            juce::Button::mouseDown(e);
            return;
        }

        stopTimer();
        pointerDown = true;
        longPressPending = true;
        longPressActive = false;
        pressScreen = e.getScreenPosition();
        lastScreen = pressScreen;
        startTimer(350);
    }

    void mouseDrag(const juce::MouseEvent& e) override
    {
        if (onLongPressStart == nullptr || ! pointerDown)
        {
            juce::Button::mouseDrag(e);
            return;
        }

        lastScreen = e.getScreenPosition();

        if (longPressActive)
        {
            if (onLongPressDrag != nullptr)
                onLongPressDrag(lastScreen);

            return;
        }

        if (longPressPending
            && lastScreen.getDistanceFrom(pressScreen) > 8)
        {
            stopTimer();
            longPressPending = false;
        }
    }

    void mouseUp(const juce::MouseEvent& e) override
    {
        if (onLongPressStart == nullptr)
        {
            juce::Button::mouseUp(e);
            return;
        }

        stopTimer();
        const bool wasActive = longPressActive;
        const bool wasDown = pointerDown;
        longPressPending = false;
        longPressActive = false;
        pointerDown = false;
        setMouseCursor(juce::MouseCursor::PointingHandCursor);

        if (wasActive)
        {
            if (onLongPressEnd != nullptr)
                onLongPressEnd();

            return;
        }

        if (wasDown && isEnabled() && contains(e.getPosition()))
            internalClickCallback(e.mods);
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
                    g.setColour(klangtheme::ui::whitePrimary());
                    g.fillRect(r);
                }
                else
                {
                    g.setColour(klangtheme::ui::whitePrimary().withAlpha(
                        klangtheme::ui::alpha::border));
                    g.drawRect(r.reduced(0.5f), 1.0f);
                }

                return;
            }

            // Film compact master-FX bar: flat bar, on = full ink, off = dim.
            g.setColour(klangtheme::ui::whitePrimary().withAlpha(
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
    void timerCallback() override
    {
        if (! longPressPending || ! pointerDown)
            return;

        stopTimer();
        longPressPending = false;

        if (onLongPressStart != nullptr && onLongPressStart())
        {
            longPressActive = true;
            setMouseCursor(juce::MouseCursor::DraggingHandCursor);

            if (onLongPressDrag != nullptr)
                onLongPressDrag(lastScreen);
        }
    }

    bool compactBar = false;
    bool pointerDown = false;
    bool longPressPending = false;
    bool longPressActive = false;
    juce::Point<int> pressScreen{};
    juce::Point<int> lastScreen{};
};

class DashedAddButton : public juce::Component,
                        public juce::SettableTooltipClient
{
public:
    DashedAddButton()
    {
        interaction::declare(*this, interaction::Cursor::Hand, interaction::Hover::None);
        setTitle("Add");
        setDescription("Add");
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
            const auto white = klangtheme::ui::whitePrimary();
            if (hovering)
            {
                g.setColour(white.withAlpha(klangtheme::ui::alpha::hover));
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
                    hovering ? klangtheme::ui::alpha::labelText
                             : klangtheme::ui::alpha::border));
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
            *this, juce::AccessibilityRole::button,
            [this] { if (onClick != nullptr) onClick(); },
            [this] {
                const auto text = getTitle();
                return text.isNotEmpty() ? text : juce::String("Add");
            },
            [] { return juce::String("Add"); }, {}, false);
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

class SectionPageSwitch : public juce::Component
{
public:
    SectionPageSwitch()
    {
        interaction::declare(*this, interaction::Cursor::Hand, interaction::Hover::None);
        setTitle("Section page");
        setDescription("Change section page");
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
            [this] { arrowStep(1); },
            [this] {
                const auto text = getTitle();
                return text.isNotEmpty() ? text : juce::String("Section page");
            },
            [] { return juce::String("Section page"); },
            [this] {
                return juce::String(active + 1) + " / "
                       + juce::String(pageCount);
            },
            false);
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
        setTitle("Section");
        setDescription("Section switch");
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
                (float) klangtheme::ui::listLayout::titleTextInset;
            const float centreY = (float) getHeight() * 0.5f;
            const float dy = centreY - ink.getCentreY();

            {
                juce::Graphics::ScopedSaveState state(g);
                g.setColour(klangtheme::ui::inkPrimary());
                g.addTransform(juce::AffineTransform::translation(
                    textX - ink.getX(), dy));
                glyphs.draw(g);
            }

            // Underline: 1.6 px, exactly in text width, at bottom - 3
            // (prototype title-dropdown geometry).
            g.setColour(klangtheme::ui::inkPrimary());
            g.fillRect(juce::Rectangle<float>(
                textX, (float) getHeight() - 3.0f, ink.getWidth(), 1.6f));

            if (hovered
                || (bool) getProperties().getWithDefault("filmForceHover",
                                                        false))
                klangtheme::ui::arrow::drawFlanking(
                    g, textX, textX + ink.getWidth(), centreY,
                    klangtheme::ui::inkPrimary());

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
                (float) klangtheme::ui::listLayout::titleTextInset;
            const float x = (float) e.getMouseDownX();
            const auto widths = titleInkWidths();
            const float textEnd =
                textX + widths[(size_t) juce::jlimit(0, titleCount - 1, active)];
            const int direction =
                klangtheme::ui::arrow::hitDirection(textX, textEnd, x);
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
            [this] { arrowStep(1); },
            [this] {
                const auto texts = currentTitleTexts();
                if (! texts.empty())
                {
                    const auto& text =
                        texts[(size_t) juce::jlimit(0, titleCount - 1, active)];
                    if (text.isNotEmpty())
                        return text.toUpperCase();
                }

                const auto text = getTitle();
                return text.isNotEmpty() ? text : juce::String("Section");
            },
            [] { return juce::String("Section switch"); },
            [this] {
                const auto texts = currentTitleTexts();
                if (! texts.empty())
                    return texts[(size_t) juce::jlimit(0, titleCount - 1,
                                                      active)];
                return juce::String();
            },
            false);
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

class FilmHairline : public juce::Component
{
public:
    FilmHairline() { setInterceptsMouseClicks(false, false); }

    void paint(juce::Graphics& g) override
    {
        g.setColour(klangtheme::ui::whitePrimary().withAlpha(
            klangtheme::ui::alpha::hairline));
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
        setTitle("Filter subtype");
        setDescription("Dropdown");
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
                klangtheme::ui::typography::labelScale, false,
                klangtheme::ui::typography::trackingLabel));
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
            labelText = "Type";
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
        setTitle(label.getText());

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

    ModelComboBox& comboBox() { return box; }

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
                return text.isNotEmpty() ? text : juce::String("Filter subtype");
            },
            [] { return juce::String("Dropdown"); },
            [this] { return box.getText(); }, false);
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

#include "GuiSettingsOverlay.h"

// Family-specific arrow-key dispatch hooks called by the shared helpers.
inline bool familyCanStepWithArrowKeys(juce::Component* component)
{
    if (auto* filter = dynamic_cast<FilterSubtypeChoice*>(component))
        return filter->canStepWithArrowKeys();
    if (auto* title = dynamic_cast<SectionTitleSwitch*>(component))
        return title->canStepWithArrowKeys();
    if (auto* page = dynamic_cast<SectionPageSwitch*>(component))
        return page->canStepWithArrowKeys();
    if (auto* modSlot = dynamic_cast<ModSlotSwitch*>(component))
        return modSlot->canStepWithArrowKeys();
    return false;
}

inline bool familyDispatchArrowKey(juce::Component* target,
                                   const juce::KeyPress& key, int delta,
                                   bool& handled)
{
    handled = false;
    if (auto* filter = dynamic_cast<FilterSubtypeChoice*>(target))
    {
        handled = true;
        return filter->arrowStepByKey(key);
    }
    if (auto* title = dynamic_cast<SectionTitleSwitch*>(target))
    {
        handled = true;
        return title->arrowStep(delta);
    }
    if (auto* page = dynamic_cast<SectionPageSwitch*>(target))
    {
        handled = true;
        return page->arrowStep(delta);
    }
    if (auto* modSlot = dynamic_cast<ModSlotSwitch*>(target))
    {
        handled = true;
        return modSlot->arrowStep();
    }
    return false;
}
