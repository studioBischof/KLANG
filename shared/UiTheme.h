#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include "UiFont.h"
#include "KlangTheme.h"
#include "ui/UiInteraction.h"

#include <cmath>
#include <functional>

#ifndef KLANG_NEW_THEME
 #define KLANG_NEW_THEME 0
#endif

// Experimental video background theme. Off by default; see
// docs/video-theme.md for how to regenerate the frames and enable it.
#ifndef KLANG_VIDEO_THEME
 #define KLANG_VIDEO_THEME 0
#endif

namespace polytheme
{

// Shared slider base used by both plug-ins.
class MacroSixSlider : public juce::Slider
{
public:
    MacroSixSlider()
    {
        // Right-click should drag the control, not open a popup menu.
        setPopupMenuEnabled(false);
    }

    std::function<void(bool)> onRightMouse;
    // Called before a local mouse/wheel edit starts (e.g. to leave Morph
    // mode before the first value change).
    std::function<void()> onUserEditStart;

    void setDisplayDecimals(int d) { decimals = d; }
    // Scales the Shift/right-button fine-drag speed (1.0 = normal speed;
    // default 0.25 = four times slower).
    void setFineDragFactor(double factor)
    {
        fineDragFactor = factor > 0.0 ? factor : 1.0;
    }
    void setDisplayScale(double s) { displayScale = s; }
    void setDisplayOffset(double o) { displayOffset = o; }
    void setNormalisedDisplay(bool shouldUse) { normalisedDisplay = shouldUse; }
    void setAbsoluteDisplay(bool shouldUse) { absoluteDisplay = shouldUse; }
    void setPercentDecimals(int d) { percentDecimals = d; }
    void setShowZeroCentre(bool shouldShow) { showZeroCentre = shouldShow; }
    bool showsZeroCentre() const noexcept { return showZeroCentre; }
    void setShowZeroMarkerOnly(bool shouldShow) { showZeroMarkerOnly = shouldShow; }
    bool showsZeroMarkerOnly() const noexcept { return showZeroMarkerOnly; }
    void setCentreValue(double v) { centreValue = v; }
    double getCentreValue() const noexcept { return centreValue; }
    void setThumbWidth(float width) { thumbWidth = width; }
    float getThumbWidth() const noexcept { return thumbWidth; }

    // True while a value change was triggered by a local mouse gesture
    // (drag, wheel or double-click), so controls can implement UI-only links
    // that ignore host automation and preset loads.
    bool isUserChangeActive() const noexcept { return userChangeActive; }

    // Arrow-key fine step (the keyboard equivalent of a Shift-drag): moves by
    // about 0.1 % of the parameter range per press in proportion space, so
    // skewed ranges keep their normal mapping. The step is never finer than
    // the smallest legal interval or displayed unit. direction > 0 increases
    // the value. Returns true whenever the slider accepted the key (including
    // at the range limits, so the key is consumed while hovering).
    bool arrowStep(int direction)
    {
        if (! isEnabled() || direction == 0 || getMaximum() <= getMinimum())
            return false;

        if (onUserEditStart != nullptr)
            onUserEditStart();

        const double current = getValue();
        const double currentProportion = valueToProportionOfLength(current);

        const auto proportionForValue = [this](double value)
        {
            return valueToProportionOfLength(
                juce::jlimit(getMinimum(), getMaximum(), value));
        };

        // Symmetric distance so the step stays usable at both range ends
        // (forward-only would collapse to zero at the maximum).
        const auto stepDistance = [&](double valueStep)
        {
            const double forward =
                std::abs(proportionForValue(current + valueStep)
                         - currentProportion);
            const double backward =
                std::abs(proportionForValue(current - valueStep)
                         - currentProportion);
            return juce::jmax(forward, backward);
        };

        double stepProportion = 0.001;
        const double interval = getInterval();

        if (normalisedDisplay)
        {
            const double percentStep =
                std::pow(10.0, -juce::jmax(0, percentDecimals)) / 100.0;
            stepProportion = juce::jmax(stepProportion, percentStep);
        }
        else
        {
            const double displayStep =
                std::pow(10.0, -juce::jmax(0, decimals))
                / juce::jmax(0.0001, displayScale);
            if (displayStep > 0.0)
                stepProportion =
                    juce::jmax(stepProportion, stepDistance(displayStep));
        }

        stepProportion = juce::jlimit(0.0, 1.0, stepProportion);

        const double nextProportion = juce::jlimit(
            0.0, 1.0, currentProportion + (double) direction * stepProportion);
        double nextValue = juce::jlimit(
            getMinimum(), getMaximum(),
            proportionOfLengthToValue(nextProportion));

        const bool wasUserChangeActive = userChangeActive;
        userChangeActive = true;

        bool changed = false;

        if (std::abs(nextValue - current) > 1.0e-12)
        {
            setValue(nextValue, juce::sendNotificationSync);
            changed = std::abs(getValue() - current) > 1.0e-12;
        }

        // Snapping to a coarse interval can land back on the current value
        // (especially at the range ends); advance by one legal interval then.
        if (! changed && interval > 0.0)
        {
            const double stepped = juce::jlimit(
                getMinimum(), getMaximum(),
                current + (double) direction * interval);

            if (std::abs(stepped - current) > 1.0e-12)
                setValue(stepped, juce::sendNotificationSync);
        }

        userChangeActive = wasUserChangeActive;
        return true;
    }
    void setValueLabels(juce::StringArray labels)
    {
        valueLabels = std::move(labels);
        updateText();
    }

    void setValueSuffix(juce::String suffix)
    {
        valueSuffix = std::move(suffix);
        updateText();
    }

    juce::String getTextFromValue(double value) override
    {
        if (textFromValueFunction != nullptr)
            return textFromValueFunction(value);

        auto withSuffix = [this](juce::String text)
        {
            return valueSuffix.isEmpty() ? text : text + valueSuffix;
        };

        if (!valueLabels.isEmpty())
        {
            const int index = juce::jlimit(0, valueLabels.size() - 1,
                                           juce::roundToInt(value));
            return valueLabels[index];
        }

        if (normalisedDisplay)
        {
            const double percent = valueToProportionOfLength(value) * 100.0;

            if (percentDecimals <= 0)
                return withSuffix(juce::String(juce::roundToInt(percent)));

            return withSuffix(juce::String(percent, percentDecimals));
        }

        if (absoluteDisplay)
        {
            const auto scaled = std::abs(value) * displayScale;

            if (decimals > 0)
                return withSuffix(juce::String(scaled, decimals));

            return withSuffix(juce::String(juce::roundToInt(scaled)));
        }

        const auto scaled = value * displayScale + displayOffset;

        if (decimals > 0)
            return withSuffix(juce::String(scaled, decimals));

        return withSuffix(juce::String(juce::roundToInt(scaled)));
    }

    double getValueFromText(const juce::String& text) override
    {
        if (valueFromTextFunction != nullptr)
            return valueFromTextFunction(text);

        if (!valueLabels.isEmpty())
        {
            const int index = valueLabels.indexOf(text.trim(), true);
            return index >= 0 ? (double)index : getValue();
        }

        if (normalisedDisplay)
            return proportionOfLengthToValue(
                juce::jlimit(0.0, 1.0, text.getDoubleValue() / 100.0));

        return (text.getDoubleValue() - displayOffset) / displayScale;
    }

    void paint(juce::Graphics& g) override
    {
        juce::Slider::paint(g);
    }

    void mouseDown(const juce::MouseEvent& e) override
    {
        if (onUserEditStart != nullptr)
            onUserEditStart();
        userChangeActive = true;
        rightButtonActive = e.mods.isPopupMenu();

        if (rightButtonActive && onRightMouse != nullptr)
            onRightMouse(true);

        juce::Slider::mouseDown(e);

        dragActive = true;
        fineDrag = e.mods.isShiftDown() || e.mods.isPopupMenu();
        dragValue = getValue();
        dragMouse = e.getPosition();
    }

    void mouseDrag(const juce::MouseEvent& e) override
    {
        if (!dragActive)
        {
            juce::Slider::mouseDrag(e);
            return;
        }

        const bool shiftNow = e.mods.isShiftDown() || e.mods.isPopupMenu();

        // Rebase when Shift or the right button is pressed or released during
        // the drag so the value does not jump.
        if (shiftNow != fineDrag)
        {
            fineDrag = shiftNow;
            dragValue = getValue();
            dragMouse = e.getPosition();
        }

        const int extent = dragExtent();

        if (fineDrag)
        {
            const double pixelDelta = isHorizontal()
                                          ? (double)(e.getPosition().x - dragMouse.x)
                                          : (double)(dragMouse.y - e.getPosition().y);
            const double fineExtent = (double) dragExtent();
            const double normalStepPerPixel =
                (1.0 / fineExtent) * (isRotary() ? 0.5 : 1.0);

            if (normalisedDisplay)
            {
                double fineProportionStep = 0.001 * fineDragFactor;

                // Shift/right-button must always be finer than a normal drag,
                // also on very wide sliders.
                fineProportionStep = juce::jmin(
                    fineProportionStep, normalStepPerPixel * fineDragFactor);

                double proportion =
                    valueToProportionOfLength(dragValue)
                    + pixelDelta * fineProportionStep;
                proportion = juce::jlimit(0.0, 1.0, proportion);

                setValue(proportionOfLengthToValue(proportion),
                         juce::sendNotificationSync);
            }
            else
            {
                const double rangeSpan = getMaximum() - getMinimum();
                const double displayStep =
                    std::pow(10.0, -juce::jmax(0, decimals))
                    / juce::jmax(0.0001, displayScale);
                const double interval = getInterval();

                // Start from a tenth of the control's interval per pixel, but
                // never let a small-range/high-display-precision control make
                // fine drag faster than a normal drag: fine mode is capped at
                // fineDragFactor of the normal per-pixel travel.
                double fineStep = juce::jmax(
                    juce::jmax(rangeSpan / 10000.0, displayStep),
                    interval > 0.0 ? interval * 0.1 : 0.0)
                    * fineDragFactor;
                fineStep = juce::jmin(
                    fineStep,
                    normalStepPerPixel * rangeSpan * fineDragFactor);

                setValue(juce::jlimit(getMinimum(), getMaximum(),
                                      dragValue + pixelDelta * fineStep),
                         juce::sendNotificationSync);
            }
        }
        else
        {
            double delta = isHorizontal()
                               ? (double)(e.getPosition().x - dragMouse.x)
                                     / (double)extent
                               : (double)(dragMouse.y - e.getPosition().y)
                                     / (double)extent;

            if (isRotary())
                delta *= 0.5;

            double proportion = valueToProportionOfLength(dragValue) + delta;
            proportion = juce::jlimit(0.0, 1.0, proportion);

            setValue(proportionOfLengthToValue(proportion), juce::sendNotificationSync);
        }
    }

    void mouseUp(const juce::MouseEvent& e) override
    {
        dragActive = false;
        fineDrag = false;
        juce::Slider::mouseUp(e);

        if (rightButtonActive)
        {
            rightButtonActive = false;

            if (onRightMouse != nullptr)
                onRightMouse(false);
        }

        userChangeActive = false;
    }

    void mouseWheelMove(const juce::MouseEvent& e,
                        const juce::MouseWheelDetails& wheel) override
    {
        if (onUserEditStart != nullptr)
            onUserEditStart();
        const bool wasUserChangeActive = userChangeActive;
        userChangeActive = true;
        juce::Slider::mouseWheelMove(e, wheel);
        userChangeActive = wasUserChangeActive;
    }

private:
    int dragExtent() const
    {
        if (isHorizontal())
        {
            int extent = getWidth();
            const auto pos = getTextBoxPosition();

            if (pos == juce::Slider::TextBoxLeft || pos == juce::Slider::TextBoxRight)
                extent -= getTextBoxWidth();

            return juce::jmax(1, extent);
        }

        int extent = getHeight();
        const auto pos = getTextBoxPosition();

        if (pos == juce::Slider::TextBoxAbove || pos == juce::Slider::TextBoxBelow)
            extent -= getTextBoxHeight();

        return juce::jmax(1, extent);
    }

    double fineDragFactor = 0.25;
    int decimals = 2;
    int percentDecimals = 0;
    double displayScale = 1.0;
    double displayOffset = 0.0;
    bool normalisedDisplay = false;
    bool absoluteDisplay = false;
    bool showZeroCentre = false;
    bool showZeroMarkerOnly = false;
    double centreValue = 0.0;
    float thumbWidth = 11.0f;
    juce::StringArray valueLabels;
    juce::String valueSuffix;
    bool dragActive = false;
    bool fineDrag = false;
    bool rightButtonActive = false;
    bool userChangeActive = false;
    double dragValue = 0.0;
    juce::Point<int> dragMouse;
};

// --- Theme palette / state -------------------------------------------------

struct Palette
{
    juce::Colour background;
    juce::Colour panel;
    juce::Colour control;
    juce::Colour text;
    juce::Colour dimText;
    juce::Colour accent;
    juce::Colour outline;
};

// Shared theme state. Both plugins read these colours, so a palette change
// here immediately applies to polyBraids and polyPlaits.
inline juce::Colour background { 0xff1b1d22 };
inline juce::Colour panel { 0xff14161a };
inline juce::Colour control { 0xff2a2e36 };
inline juce::Colour text { 0xffe8ecf2 };
inline juce::Colour dimText { 0xff8a919e };
inline juce::Colour accent { 0xff6fd6c0 };
inline juce::Colour outline { 0xff3a3f4a };
// Base highlight colour (captions, active controls, meters). Stored per theme;
// the factory defaults reproduce each theme's previous effective accent. When
// highlightFollowTextStyle is enabled the highlight runs through the same
// tint/brightness styling as text, lines and fills; the selected colour stays
// the base value.
inline juce::Colour highlightColor { 0xff84ffe5 };
inline bool highlightFollowTextStyle = true;
// Final page background colour (per theme). The BACKGROUND sliders edit its
// HSB components; tint is no longer separate because COLOR determines hue.
inline juce::Colour backdropColor { 0xff1b1d22 };
inline int activeTheme = 0;
inline bool atariLook = false;
// The optional experimental video theme uses the inverse palette but replaces
// the page background with the looping clip. Editors query this flag to
// show/hide the backdrop.
inline bool videoBackground = false;
// Optional global styling of fonts and lines. Brightness is a factor around
// 1.0; a tint hue below zero keeps the palette's own colours. Saturation
// 0..1 controls how strongly the tint colour is applied (0 = neutral/grey for
// colours that already had a hue).
inline float textBrightness = 1.0f;
inline float textTintHue = -1.0f;
inline float textSaturation = 0.45f;
// Styling for the page background and its fills. The brightness is the
// target HSB value: 1 = white (Atari), 0 = black. The sliders show it on a
// -100..100 scale; 0 is half brightness.
inline float backdropBrightness = 1.0f;
inline float backdropBaseValue = 1.0f;
inline float backdropTintHue = -1.0f;
inline float backdropSaturation = 0.35f;
// Popup menu surface: the palette control fill without the fill brightness
// adjustment, so menus stay readable when the text/fill brightness is lowered.
inline juce::Colour menuSurface { 0xff2a2e36 };

// Applies only the font/line tint to a palette colour. Hue and saturation are
// changed, the value is kept so dark lines stay dark. Pure black (Atari
// text/outlines) is lifted to a dark tint instead of staying black, so the
// colour is visible there too.
inline juce::Colour stylizeStrokeColour(juce::Colour colour)
{
    if (textTintHue >= 0.0f)
    {
        const auto saturation = juce::jlimit(0.0f, 1.0f, textSaturation);
        float value = colour.getBrightness();

        if (saturation > 0.0f && value < 0.06f)
            value = 0.45f;

        colour = juce::Colour::fromHSV(
            juce::jlimit(0.0f, 1.0f, textTintHue / 360.0f), saturation,
            value, colour.getAlpha());
    }

    return colour;
}

// Applies the font/line tint and brightness to a palette colour.
inline juce::Colour stylizeTextColour(juce::Colour colour)
{
    return stylizeStrokeColour(colour).withMultipliedBrightness(
        juce::jlimit(0.4f, 1.6f, textBrightness));
}

// Applies only the background tint (hue/saturation); the value is handled
// separately so the brightness control can set an absolute background value.
inline juce::Colour stylizeBackdropTint(juce::Colour colour)
{
    if (backdropTintHue >= 0.0f)
        colour = juce::Colour::fromHSV(
            juce::jlimit(0.0f, 1.0f, backdropTintHue / 360.0f),
            juce::jlimit(0.0f, 1.0f, backdropSaturation),
            colour.getBrightness(), colour.getAlpha());

    return colour;
}

inline juce::Colour setBackdropValue(juce::Colour colour, float value)
{
    return juce::Colour::fromHSV(colour.getHue(), colour.getSaturation(),
                                 juce::jlimit(0.0f, 1.0f, value),
                                 colour.getAlpha());
}

// Selectable themes. Display order is Dark, Mid-Dark, Cream (optional Video
// last, compiled in only when KLANG_VIDEO_THEME is enabled).
inline constexpr int themeDark = 0;
inline constexpr int themePaper = 1;
inline constexpr int themeMidDark = 2;
inline constexpr int themeVideo = 3;
// Film shares the next free slot (4 when the experimental Video theme is
// compiled in, otherwise 3).
inline constexpr int themeFilm = KLANG_FILM_THEME ? (KLANG_VIDEO_THEME ? 4 : 3) : -1;

inline int themeCount()
{
    return 3 + (KLANG_VIDEO_THEME ? 1 : 0) + (KLANG_FILM_THEME ? 1 : 0);
}

inline int clampTheme(int index)
{
    return juce::jlimit(0, themeCount() - 1, index);
}

// Slot of the next theme in the title-click cycle. Film is appended so the
// existing Dark/Mid-Dark/Cream order keeps working unchanged: Dark ->
// Mid-Dark -> Cream -> Film -> Dark.
inline int nextThemeSlot(int current)
{
    const int theme = clampTheme(current);

    if (KLANG_FILM_THEME)
    {
#if KLANG_VIDEO_THEME
        if (theme == themeDark) return themeMidDark;
        if (theme == themeMidDark) return themePaper;
        if (theme == themePaper) return themeVideo;
        if (theme == themeVideo) return themeFilm;
        if (theme == themeFilm) return themeDark;
#else
        if (theme == themeFilm) return themeDark;
        if (theme == themeDark) return themeMidDark;
        if (theme == themeMidDark) return themePaper;
        if (theme == themePaper) return themeFilm;
#endif
        return themeDark;
    }

    switch (theme)
    {
    case themeDark:  return themeMidDark;
    case themeMidDark: return themePaper;
    case themePaper: return KLANG_VIDEO_THEME ? themeVideo : themeDark;
    default:         return themeDark;
    }
}

// Maps the optional legacy video theme to the look-and-feel branch it paints
// with: dark/V05 0, inverse-style 1 (Video).
inline int stylingThemeIndex(int index)
{
    if (KLANG_FILM_THEME && index == themeFilm)
        return 0;

    switch (index)
    {
    case themeVideo:    return 1;
    default:            return 0;
    }
}

// (Mid-Dark uses the V05 styling index like Dark and Cream.)

inline Palette paletteFor(int index)
{
    if (KLANG_FILM_THEME && index == themeFilm)
    {
        return { klangtheme::film::colour::bg,
                 klangtheme::film::colour::sidePanel,
                 klangtheme::film::colour::sideWell,
                 klangtheme::film::colour::textPrimary,
                 klangtheme::film::colour::textLabel,
                 klangtheme::film::colour::textPrimary,
                 klangtheme::film::colour::sideHairline };
    }

    switch (clampTheme(index))
    {
    case themePaper:
        // Cream / Architectural.
        return { klangtheme::paper::bg,
                 klangtheme::paper::panel,
                 klangtheme::paper::controlWell,
                 klangtheme::paper::primaryWhite,
                 klangtheme::paper::labelGray,
                 klangtheme::paper::primaryWhite,
                 klangtheme::paper::hairline };
    case themeMidDark:
        // Mid-Dark palette between Dark and Cream.
        return { klangtheme::midDark::bg,
                 klangtheme::midDark::panel,
                 klangtheme::midDark::controlWell,
                 klangtheme::midDark::primaryWhite,
                 klangtheme::midDark::labelGray,
                 klangtheme::midDark::activeText,
                 klangtheme::midDark::hairline };
    case themeVideo:
        // Optional experimental Video: inverse palette with dark ground and
        // light strokes.
        return { juce::Colour(0xff2a2a2a), juce::Colour(0xff151515),
                 juce::Colour(0xff3a3a3a), juce::Colour(0xfff7f7f7),
                 juce::Colour(0xffa8a8a8), juce::Colour(0xfffdfdfd),
                 juce::Colour(0xffbcbcbc) };
    default:
#if KLANG_NEW_THEME
        // The V05 theme replaces the old Dark palette.
        return { klangtheme::base::bg::saturnBlack,
                 klangtheme::base::surface::panel,
                 klangtheme::base::surface::controlWell,
                 klangtheme::base::text::primaryWhite,
                 klangtheme::base::text::labelGray,
                 klangtheme::base::text::primaryWhite,
                 klangtheme::base::border::hairline };
#else
        return { juce::Colour(0xff1b1d22), juce::Colour(0xff14161a),
                 juce::Colour(0xff2a2e36), juce::Colour(0xffe8ecf2),
                 juce::Colour(0xff8a919e), juce::Colour(0xff6fd6c0),
                 juce::Colour(0xff3a3f4a) };
#endif
    }
}

// Factory styling defaults per theme. These are the values a fresh install
// starts with and the target of the Reset button. Stored user adjustments in
// gui-state.json override them per theme.
struct ThemeStyleDefaults
{
    double textBrightness = 100.0;      // percent, 40..160
    double textSaturation = 45.0;       // percent, 0..100
    double textTint = -1.0;             // hue degrees or < 0 for Off
    double backdropBrightness = 0.0;    // percent, -100..100
    double backdropSaturation = 35.0;   // percent, 0..100
    double backdropTint = -1.0;         // hue degrees or < 0 for Off
    double monitorCurve = 0.0;          // percent, 0..15
    double monitorScan = 25.0;          // percent, 0..100
    double monitorGlow = 0.0;           // percent, 0..50
    bool highlightFollowTextStyle = true;
    bool monitorOn = false;             // per-theme CRT monitor switch
};

inline ThemeStyleDefaults themeStyleDefaults(int index)
{
    const int selected = clampTheme(index);
    // A flat background defaults to its own palette brightness (Atari white =
    // 100 %, dark grey = negative percentage).
    const double paletteBackdrop =
        200.0 * (double) paletteFor(selected).background.getBrightness() - 100.0;

    switch (selected)
    {
    case themeFilm:
        // Film: baked prototype defaults, white ink only.
        return { 100.0, 46.0, -1.0, paletteBackdrop, 35.0, -1.0,
                 0.0, 20.0, 15.0, true, false };
    case themeDark:
#if KLANG_NEW_THEME
        // V05 Neutral factory styling: the slots already carry the final V05
        // colours, so brightness 100 % / no tint keeps the factory look.
        return { 100.0, 46.0, -1.0, paletteBackdrop, 35.0, -1.0,
                 0.0, 20.0, 15.0, true, false };
#else
        return { 126.0, 46.0, -1.0, paletteBackdrop, 35.0, -1.0,
                 0.0, 20.0, 15.0, true, false };
#endif
    case themePaper:
        // Cream: slots carry the final Paper colours; neutral styling.
        return { 100.0, 46.0, -1.0, paletteBackdrop, 35.0, -1.0,
                 0.0, 20.0, 15.0, true, false };
    case themeMidDark:
        // Mid-Dark: slots carry the final Mid-Dark colours; neutral styling.
        return { 100.0, 46.0, -1.0, paletteBackdrop, 35.0, -1.0,
                 0.0, 20.0, 15.0, true, false };
    default:
        // Optional experimental video theme keeps the old inverse styling.
        return { 100.0, 0.0, 69.0, -76.0, 35.0, -1.0,
                 0.0, 12.0, 18.0, true, false };
    }
}

inline juce::Colour themeDefaultHighlightColour(int index)
{
    const int selected = clampTheme(index);
    const auto defaults = themeStyleDefaults(selected);
    const auto palette = paletteFor(selected);
    auto colour = palette.accent;

    if (defaults.textTint >= 0.0)
    {
        const float saturation = juce::jlimit(
            0.0f, 1.0f, (float) defaults.textSaturation / 100.0f);
        float value = colour.getBrightness();

        if (saturation > 0.0f && value < 0.06f)
            value = 0.45f;

        colour = juce::Colour::fromHSV(
            juce::jlimit(0.0f, 1.0f, (float) defaults.textTint / 360.0f),
            saturation, value, colour.getAlpha());
    }

    return colour.withMultipliedBrightness(
        juce::jlimit(0.4f, 1.6f, (float) defaults.textBrightness / 100.0f));
}

inline juce::Colour themeDefaultBackdropColour(int index)
{
    const int selected = clampTheme(index);
    const auto defaults = themeStyleDefaults(selected);
    auto colour = paletteFor(selected).background;

    if (defaults.backdropTint >= 0.0)
        colour = juce::Colour::fromHSV(
            juce::jlimit(0.0f, 1.0f, (float) defaults.backdropTint / 360.0f),
            juce::jlimit(0.0f, 1.0f, (float) defaults.backdropSaturation / 100.0f),
            colour.getBrightness(), colour.getAlpha());

    const float targetValue = juce::jlimit(
        0.0f, 1.0f, ((float) defaults.backdropBrightness + 100.0f) / 200.0f);

    // No tint and the palette's own brightness: keep the slot exactly as it is
    // (avoids HSB round-trip noise on near-black / pure-white grounds).
    if (defaults.backdropTint < 0.0
        && std::abs(targetValue - colour.getBrightness()) < 0.001f)
        return colour;

    return setBackdropValue(colour, targetValue);
}

inline juce::String colourToHexString(juce::Colour colour)
{
    const auto hexByte = [](juce::uint8 value)
    {
        return juce::String::toHexString((int) value).paddedLeft('0', 2);
    };

    return hexByte(colour.getRed()) + hexByte(colour.getGreen())
           + hexByte(colour.getBlue());
}

inline juce::Colour colourFromHexString(const juce::String& raw,
                                        juce::Colour fallback)
{
    auto text = raw.trim().removeCharacters("#").trim();

    if (text.length() == 8)
        text = text.substring(2);

    if (text.length() != 6)
        return fallback;

    for (int i = 0; i < text.length(); ++i)
    {
        const auto c = text[i];

        if (! ((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f')
               || (c >= 'A' && c <= 'F')))
            return fallback;
    }

    const auto rgb = (juce::uint32) text.getHexValue32();
    return juce::Colour(0xff000000u | (rgb & 0x00ffffffu));
}

inline void applyPalette(int index)
{
    const int selected = clampTheme(index);
    // Legacy themes paint with their old styling branch. Keep activeTheme on
    // the styling index so every look-and-feel branch that checks for 1/2
    // keeps working unchanged.
    const int styling = stylingThemeIndex(selected);
    const auto p = paletteFor(selected);
    const float baseValue = juce::jmax(0.001f, p.background.getBrightness());
    backdropBaseValue = baseValue;
    // The background colour field already contains the exact RGB value; the
    // BRIGHTNESS and SATURATION sliders edit its HSB components directly.
    background = backdropColor.withAlpha(1.0f);
    // Fills belong to the text/line styling: knobs, combos and buttons share
    // the font/line tint and brightness so they do not stay at a fixed grey.
    panel = stylizeTextColour(p.panel);
    control = stylizeTextColour(p.control);
    text = stylizeTextColour(p.text);
    dimText = stylizeTextColour(p.dimText);
    // Tint, brightness and saturation style text, lines and fills. The
    // highlight colour optionally follows that styling; otherwise it stays
    // exactly as picked.
    accent = highlightFollowTextStyle ? stylizeTextColour(highlightColor)
                                      : highlightColor;
    outline = stylizeTextColour(p.outline);
    menuSurface = stylizeStrokeColour(p.control);
    activeTheme = styling;
    atariLook = activeTheme == 2;
    videoBackground = selected == themeVideo;
}

// Floor colour for modal overlay panels: a touch darker than the page/section
// tone, so framed sections read as raised cards. The pure-white Atari theme
// needs only a gentle step (otherwise the window turns grey), the dark themes
// take a stronger one.
inline juce::Colour overlayFloorColour()
{
    return background.darker(activeTheme == 2 ? 0.10f : 0.30f);
}

// --- Colour roles ----------------------------------------------------------
// Painting code asks for a role, never for a raw hex value or a theme branch.
// The seven base roles come from the palette; the derived roles define the
// alpha/theme exceptions in exactly one place.
namespace roles
{

// Base palette.
inline juce::Colour page()          { return polytheme::background; }
inline juce::Colour panelFill()     { return polytheme::panel; }
inline juce::Colour controlFill()   { return polytheme::control; }
inline juce::Colour textPrimary()   { return polytheme::text; }
inline juce::Colour textMuted()     { return polytheme::dimText; }
inline juce::Colour accentInk()     { return polytheme::accent; }
inline juce::Colour stroke()        { return polytheme::outline; }

// Derived fills.
inline juce::Colour trackFill()      { return accentInk().withAlpha(0.35f); }
inline juce::Colour selectionFill()  { return accentInk().withAlpha(0.25f); }
inline juce::Colour editorSelection(){ return accentInk().withAlpha(0.30f); }
inline juce::Colour accentMuted()   { return accentInk().withAlpha(0.40f); }
inline juce::Colour selectionWash()  { return accentInk().withAlpha(0.12f); }
inline juce::Colour accentWash()     { return accentInk().withAlpha(0.15f); }
inline juce::Colour rowHover()       { return accentInk().withAlpha(0.16f); }
inline juce::Colour rowSelected()    { return textPrimary().withAlpha(0.13f); }
inline juce::Colour rowStripe()      { return textPrimary().withAlpha(0.07f); }
inline juce::Colour accentSubtle()   { return accentInk().withAlpha(0.18f); }
inline juce::Colour accentStrong()   { return accentInk().withAlpha(0.75f); }
inline juce::Colour pressedWash()    { return accentInk().withAlpha(0.18f); }
inline juce::Colour disabledStroke() { return textMuted().withAlpha(0.50f); }
inline juce::Colour disabledInk()    { return textMuted().withAlpha(0.60f); }
inline juce::Colour faintStroke()    { return stroke().withAlpha(0.80f); }
// Dimmed zero marker of rotary knobs: the highlight (accent) colour faded
// towards the page, so the hue follows the per-theme highlight (e.g. weakened
// green in Terminal) instead of a fixed grey. Black/white highlights fade to
// grey against the opposite page.
inline juce::Colour zeroMarker()     { return accentInk().interpolatedWith(page(), 0.55f); }
inline juce::Colour scrim()          { return juce::Colours::black.withAlpha(0.60f); }
inline juce::Colour shadow()         { return juce::Colours::black.withAlpha(0.35f); }
inline juce::Colour backdropWash()   { return page().withAlpha(0.62f); }

// Saturation ring gradient: transparent at 0 dB, then fading towards the
// theme's contrast ink. Light themes (Atari) darken towards black; dark themes
// invert the direction and fade towards a light ink so the ring stays visible.
inline juce::Colour ringInk()
{
    if (background.getPerceivedBrightness() < 0.5f)
        return stylizeTextColour(juce::Colour(0xfff2f2f2));

    return juce::Colour(0xff0a0a0a);
}

inline juce::Colour ringTransparent() { return ringInk().withAlpha(0.0f); }

// Native popup menus keep the palette fill, unaffected by fill brightness.
inline juce::Colour menuFill() { return polytheme::menuSurface; }

// Highlighted rotary fill (amp volume).
inline juce::Colour controlHighlight()
{
    return stylizeTextColour(activeTheme == 2 ? juce::Colour(0xffe4e4e4)
                             : activeTheme == 1 ? juce::Colour(0xff4a4a4a)
                                                : juce::Colour(0xff363b44));
}

// Linear slider parts. Dark uses the colours configured on the slider itself;
// Atari and Inverse use their ink steps.
inline juce::Colour sliderWell(juce::Slider& slider)
{
    if (activeTheme == 0)
        return slider.findColour(juce::Slider::backgroundColourId);

    return stylizeTextColour(activeTheme == 2 ? juce::Colour(0xffe4e4e4)
                                              : juce::Colour(0xff3a3a3a));
}

inline juce::Colour sliderFill(juce::Slider& slider)
{
    if (activeTheme == 0)
        return slider.findColour(juce::Slider::trackColourId);

    return stylizeTextColour(activeTheme == 2 ? juce::Colour(0xffb3b3b3)
                                              : juce::Colour(0xffececec));
}

inline juce::Colour sliderThumb(juce::Slider& slider)
{
    if (activeTheme == 0)
        return slider.findColour(juce::Slider::thumbColourId);

    return stylizeTextColour(activeTheme == 2 ? juce::Colour(0xffffffff)
                                              : juce::Colour(0xff4a4a4a));
}

inline juce::Colour sliderMarker(juce::Slider& slider)
{
    if (activeTheme == 1)
        return stylizeTextColour(juce::Colour(0xff9a9a9a));

    return slider.findColour(juce::Slider::textBoxTextColourId).withAlpha(0.8f);
}

inline juce::Colour scrollTrack()
{
    return background.getPerceivedBrightness() < 0.5f
               ? juce::Colours::white.withAlpha(0.16f)
               : juce::Colours::black.withAlpha(0.14f);
}

// High-contrast scrollbar thumb: light on dark themes, dark on the bright
// Atari theme, so it is clearly visible in every theme.
inline juce::Colour scrollThumb(bool hovering, bool dragging)
{
    const auto ink =
        background.getPerceivedBrightness() < 0.5f
            ? stylizeTextColour(juce::Colour(0xfff2f2f2))
            : juce::Colour(0xff101010);
    const float alpha = (dragging || hovering) ? 1.0f : 0.90f;
    return ink.withAlpha(alpha);
}

// Level meter: Atari uses the slider fill grey instead of black.
inline juce::Colour meterFill()
{
    return activeTheme == 2 ? stylizeTextColour(juce::Colour(0xffb3b3b3))
                            : accentInk();
}

// LFO curve handle and its outline.
inline juce::Colour curveHandleFill()
{
    return activeTheme == 2
               ? stylizeTextColour(juce::Colour(0xffe4e4e4)).withAlpha(0.50f)
               : textMuted().withAlpha(0.50f);
}

// Dashed "add" placeholder in the mod matrix.
inline juce::Colour placeholderInk()
{
    return stylizeTextColour(juce::Colour(0xffb3b3b3));
}

// Disabled step in the sequencer strip.
inline juce::Colour stepOffFill()
{
    return background.getPerceivedBrightness() < 0.5f
               ? stylizeTextColour(juce::Colour(0xff2b2b2b))
               : stylizeTextColour(juce::Colour(0xffe4e4e4));
}

} // namespace roles

// --- Shared look-and-feel --------------------------------------------------

class SquareLookAndFeel : public juce::LookAndFeel_V4
{
public:
    juce::MouseCursor getMouseCursorFor(juce::Component& component) override
    {
        return polyui::interaction::resolveCursor(component);
    }

    // Open dropdown lists (native PopupMenus too) are clickable rows: hand
    // cursor on every enabled item, section separators stay normal.
    void preparePopupMenuWindow(juce::Component& window) override
    {
        for (auto* child : window.getChildren())
            if (child != nullptr && child->isEnabled())
                child->setMouseCursor(juce::MouseCursor::PointingHandCursor);
    }

    void drawComboBox(juce::Graphics& g, int width, int height, bool,
                      int buttonX, int buttonY, int buttonW, int buttonH,
                      juce::ComboBox& box) override
    {
        // Integer bounds so the border is as crisp and as wide as the
        // toggle backgrounds next to it.
        const auto full = juce::Rectangle<int>(0, 0, width, height);
        g.setColour(box.findColour(juce::ComboBox::backgroundColourId));
        g.fillRect(full);
        g.setColour(box.findColour(juce::ComboBox::outlineColourId));
        g.drawRect(full, 1);

        const float cx = (float)buttonX + (float)buttonW * 0.5f;
        const float cy = (float)buttonY + (float)buttonH * 0.5f;
        juce::Path arrow;
        arrow.startNewSubPath(cx - 4.0f, cy - 2.0f);
        arrow.lineTo(cx, cy + 2.0f);
        arrow.lineTo(cx + 4.0f, cy - 2.0f);
        g.setColour(box.findColour(juce::ComboBox::arrowColourId));
        g.strokePath(arrow, juce::PathStrokeType(1.5f));
    }

    void positionComboBoxText(juce::ComboBox& box, juce::Label& label) override
    {
        label.setBounds(2, 1, box.getWidth() - 20, box.getHeight() - 2);
    }

#if KLANG_CUSTOM_FONT
    juce::Font getTextButtonFont(juce::TextButton&, int buttonHeight) override
    {
        return klangfont::font(juce::jmin(15.0f,
                                         (float)buttonHeight * 0.85f));
    }

    juce::Font getComboBoxFont(juce::ComboBox&) override
    {
        return klangfont::font(13.0f);
    }

    juce::Font getPopupMenuFont() override
    {
        return klangfont::font(13.0f);
    }
#endif

    void drawButtonBackground(juce::Graphics& g, juce::Button& button,
                              const juce::Colour& backgroundColour,
                              bool highlighted, bool down) override
    {
        const auto full = button.getLocalBounds();
        auto fill = backgroundColour;

        // Pressed feedback only; hover is shown by the pointing-hand cursor.
        juce::ignoreUnused(highlighted);

        if (button.isEnabled() && down)
            fill = fill.overlaidWith(roles::pressedWash());

        g.setColour(fill);
        g.fillRect(full);
        g.setColour(button.getToggleState()
                        ? button.findColour(juce::TextButton::buttonOnColourId)
                        : button.findColour(juce::ComboBox::outlineColourId));
        g.drawRect(full, 1);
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

    void drawRotarySlider(juce::Graphics& g, int x, int y, int width, int height,
                          float sliderPosProportional, float rotaryStartAngle,
                          float rotaryEndAngle, juce::Slider& slider) override
    {
        const auto bounds = juce::Rectangle<int>(x, y, width, height).toFloat();

        // The saturation ring sits outside the knob outline in the free margin
        // of the slider bounds; the knob body keeps the same diameter as every
        // other rotary control.
        const bool hasSatRing = slider.getProperties().contains("polySatStart");
        const float radius =
            juce::jmin(bounds.getWidth(), bounds.getHeight()) * 0.5f - 1.5f;

        if (radius <= 0.0f)
            return;

        const float circleRadius = radius;

        const auto centre = bounds.getCentre();
        const auto circle =
            juce::Rectangle<float>(circleRadius * 2.0f, circleRadius * 2.0f)
                .withCentre(centre);

        // Optional grey highlight fill (set by MacroSixKnob::setHighlighted).
        const bool highlighted =
            (bool) slider.getProperties()["polyKnobHighlight"];

        if (highlighted)
        {
            const auto highlightFill = roles::controlHighlight();
            g.setColour(highlightFill);
        }
        else
        {
            g.setColour(control);
        }

        g.fillEllipse(circle);
        g.setColour(outline);
        g.drawEllipse(circle, 1.5f);

        const float angle =
            rotaryStartAngle
            + sliderPosProportional * (rotaryEndAngle - rotaryStartAngle);
        // Knobs with a permanent value in the middle keep their marker at the
        // rim so three-digit values have room.
        const bool centreValue =
            (bool) slider.getProperties()["polyCentreValue"];
        const float inner = circleRadius * (centreValue ? 0.48f : 0.35f);
        const float outer = circleRadius * 0.82f;
        const juce::Point<float> from(centre.x + std::sin(angle) * inner,
                                      centre.y - std::cos(angle) * inner);
        const juce::Point<float> to(centre.x + std::sin(angle) * outer,
                                    centre.y - std::cos(angle) * outer);

        // At the native zero position (centre for bipolar controls, left/end
        // for unipolar controls) the value marker is dimmed; the circle outline
        // keeps its normal colour. Controls whose neutral value is not zero
        // (Amp Volume: 0 dB = gain 1.0 in the centre) can mark it via
        // "polyZeroValue".
        const double zeroValue =
            slider.getProperties().contains("polyZeroValue")
                ? (double) slider.getProperties()["polyZeroValue"]
                : 0.0;
        const bool atZero = std::abs(slider.getValue() - zeroValue) <= 1.0e-6;
        g.setColour(atZero ? roles::zeroMarker() : accent);
        g.drawLine(juce::Line<float>(from, to), 2.5f);

        // Saturation ring: controls that mark a threshold (currently Amp
        // Volume) get a thin arc outside the knob outline with a clear gap.
        // It starts at the 0 dB threshold and ends at the maximum pointer
        // angle (t = 1.0), fading from transparent to the theme's contrast ink.
        if (hasSatRing)
        {
            const auto startValue =
                (float)slider.getProperties()["polySatStart"];
            const auto minValue = (float)slider.getMinimum();
            const auto maxValue = (float)slider.getMaximum();

            if (maxValue > minValue)
            {
                const float t0 = juce::jlimit(
                    0.0f, 1.0f, (startValue - minValue) / (maxValue - minValue));

                // The arc starts exactly at the saturation threshold (12
                // o'clock) fully transparent and fades towards the theme ink.
                // Near the start it lies slightly outside the slider bounds,
                // but is invisible there because the colour is transparent.
                constexpr float arcEndT = 1.0f;
                const float tStart = t0;
                const float tEnd = arcEndT;

                if (tEnd > tStart)
                {
                    const auto angleAt = [rotaryStartAngle, rotaryEndAngle](float t)
                    {
                        return rotaryStartAngle
                               + t * (rotaryEndAngle - rotaryStartAngle);
                    };

                    const float arcStart = angleAt(tStart);
                    const float arcEnd = angleAt(tEnd);
                    const float ringRadius = circleRadius + 4.5f;
                    const auto ringFade = roles::ringTransparent();
                    const auto ringInk = roles::ringInk();

                    constexpr int segments = 48;

                    for (int i = 0; i < segments; ++i)
                    {
                        const float p0 = (float)i / (float)segments;
                        const float p1 = (float)(i + 1) / (float)segments;
                        const float angle0 = arcStart + p0 * (arcEnd - arcStart);
                        const float angle1 = arcStart + p1 * (arcEnd - arcStart);

                        g.setColour(ringFade.interpolatedWith(
                            ringInk, (p0 + p1) * 0.5f));

                        const juce::Point<float> arcFrom(
                            centre.x + std::sin(angle0) * ringRadius,
                            centre.y - std::cos(angle0) * ringRadius);
                        const juce::Point<float> arcTo(
                            centre.x + std::sin(angle1) * ringRadius,
                            centre.y - std::cos(angle1) * ringRadius);
                        g.drawLine(juce::Line<float>(arcFrom, arcTo), 1.5f);
                    }
                }
            }
        }
    }

    void drawLinearSlider(juce::Graphics& g, int x, int y, int width, int height,
                          float sliderPos, float minSliderPos, float maxSliderPos,
                          juce::Slider::SliderStyle style, juce::Slider& slider) override
    {
        if (style != juce::Slider::LinearHorizontal
            && style != juce::Slider::LinearVertical)
        {
            juce::LookAndFeel_V4::drawLinearSlider(g, x, y, width, height, sliderPos,
                                                   minSliderPos, maxSliderPos, style,
                                                   slider);
            return;
        }

        const auto trackColour = roles::sliderWell(slider);
        const auto fillColour = roles::sliderFill(slider);
        // Inverse theme: the thumb sits slightly above the background instead
        // of being a hard black block.
        const auto thumbColour = roles::sliderThumb(slider);

        bool showMarker = false;
        bool fillFromMarker = false;
        float markerPos = 0.0f;
        float macroThumbWidth = 11.0f;
        const auto markerColour = roles::sliderMarker(slider);

        if (auto* macroSlider = dynamic_cast<MacroSixSlider*>(&slider))
        {
            macroThumbWidth = macroSlider->getThumbWidth();

            if (macroSlider->showsZeroCentre())
            {
                showMarker = true;
                fillFromMarker = ! macroSlider->showsZeroMarkerOnly();
                markerPos = slider.getPositionOfValue(macroSlider->getCentreValue());
            }
        }

        if (style == juce::Slider::LinearHorizontal)
        {
            const float trackHeight = 6.0f;
            auto track = juce::Rectangle<float>(
                (float)x, (float)y + (float)height * 0.5f - trackHeight * 0.5f,
                (float)width, trackHeight);

            g.setColour(trackColour);
            g.fillRect(track);
            g.setColour(fillColour);

            const float fillFrom = fillFromMarker ? markerPos : track.getX();
            const float fillLeft =
                juce::jlimit(track.getX(), track.getRight(),
                             juce::jmin(fillFrom, sliderPos));
            const float fillRight =
                juce::jlimit(track.getX(), track.getRight(),
                             juce::jmax(fillFrom, sliderPos));
            g.fillRect(track.withLeft(fillLeft).withRight(fillRight));
            g.setColour(outline);
            g.drawRect(track, 1.0f);

            // Centre mark behind the handle: it only shows above and below it.
            if (showMarker)
            {
                g.setColour(markerColour);
                g.fillRect(markerPos - 0.5f, 0.0f, 1.0f, (float)height);
            }

            const float thumbWidth = macroThumbWidth;
            // Rotated vertical-fader thumb: 11 px wide, 18 px high.
            const float thumbHeight = juce::jmin(18.0f, (float)height - 2.0f);
            float thumbX = sliderPos - thumbWidth * 0.5f;

            if ((bool) slider.getProperties()["polyFullTrack"])
                thumbX = juce::jlimit((float)x, (float)(x + width) - thumbWidth,
                                      thumbX);

            juce::Rectangle<float> thumb(
                thumbX,
                (float)y + (float)height * 0.5f - thumbHeight * 0.5f,
                thumbWidth, thumbHeight);

            g.setColour(thumbColour);
            g.fillRect(thumb);
            g.setColour(outline);
            g.drawRect(thumb, 1.0f);
        }
        else
        {
            const float trackWidth = 6.0f;
            auto track = juce::Rectangle<float>(
                (float)x + (float)width * 0.5f - trackWidth * 0.5f, (float)y,
                trackWidth, (float)height);

            g.setColour(trackColour);
            g.fillRect(track);
            g.setColour(fillColour);

            const float fillFrom = fillFromMarker ? markerPos : track.getBottom();
            const float fillTop =
                juce::jlimit(track.getY(), track.getBottom(),
                             juce::jmin(fillFrom, sliderPos));
            const float fillBottom =
                juce::jlimit(track.getY(), track.getBottom(),
                             juce::jmax(fillFrom, sliderPos));
            g.fillRect(track.withTop(fillTop).withBottom(fillBottom));
            g.setColour(outline);
            g.drawRect(track, 1.0f);

            if (showMarker)
            {
                g.setColour(markerColour);
                g.fillRect(1.0f, markerPos - 0.5f, (float)width - 2.0f, 1.0f);
            }

            const float thumbWidth = juce::jmin(18.0f, (float)width - 2.0f);
            const float thumbHeight = 11.0f;
            juce::Rectangle<float> thumb(
                (float)x + (float)width * 0.5f - thumbWidth * 0.5f,
                sliderPos - thumbHeight * 0.5f, thumbWidth, thumbHeight);

            g.setColour(thumbColour);
            g.fillRect(thumb);
            g.setColour(outline);
            g.drawRect(thumb, 1.0f);
        }
    }
};

inline juce::LookAndFeel_V4& squareLookAndFeel()
{
    static SquareLookAndFeel lookAndFeel;
    return lookAndFeel;
}

inline void styleComponentForTheme(juce::Component& c)
{
    if (auto* label = dynamic_cast<juce::Label*>(&c))
    {
        const bool caption = (bool) label->getProperties()["polyCaption"];
        const bool dimmed = (bool) label->getProperties()["polyCentreDimmed"];
        label->setColour(juce::Label::textColourId,
                         caption ? accent
                                 : (dimmed ? dimText.brighter(0.5f) : text));
    }
    else if (auto* slider = dynamic_cast<juce::Slider*>(&c))
    {
        slider->setColour(juce::Slider::backgroundColourId, outline);
        slider->setColour(juce::Slider::trackColourId, roles::trackFill());
        slider->setColour(juce::Slider::thumbColourId, accent);
        slider->setColour(juce::Slider::textBoxTextColourId, text);
        slider->setColour(juce::Slider::textBoxOutlineColourId,
                          juce::Colours::transparentBlack);
        slider->setColour(juce::Slider::textBoxBackgroundColourId,
                          juce::Colours::transparentBlack);
        slider->setColour(juce::Slider::textBoxHighlightColourId,
                          roles::selectionFill());
    }
    else if (auto* combo = dynamic_cast<juce::ComboBox*>(&c))
    {
        combo->setColour(juce::ComboBox::backgroundColourId, control);
        combo->setColour(juce::ComboBox::textColourId, text);
        combo->setColour(juce::ComboBox::outlineColourId, outline);
        combo->setColour(juce::ComboBox::arrowColourId, accent);
    }
    else if (auto* editor = dynamic_cast<juce::TextEditor*>(&c))
    {
        editor->setColour(juce::TextEditor::backgroundColourId,
                          juce::Colours::transparentBlack);
        editor->setColour(juce::TextEditor::textColourId,
                          atariLook ? text : dimText);
        editor->setColour(juce::TextEditor::outlineColourId,
                          juce::Colours::transparentBlack);
        editor->setColour(juce::TextEditor::highlightColourId,
                          roles::selectionFill());
        editor->applyFontToAllText(editor->getFont());
    }
    else if (auto* button = dynamic_cast<juce::TextButton*>(&c))
    {
        button->setColour(juce::TextButton::buttonColourId, control);
        button->setColour(juce::TextButton::buttonOnColourId, accent);
        button->setColour(juce::TextButton::textColourOffId, accent);
        button->setColour(juce::TextButton::textColourOnId, background);
        button->setColour(juce::ComboBox::outlineColourId, outline);
    }

    for (auto* child : c.getChildren())
        styleComponentForTheme(*child);
}

} // namespace polytheme
