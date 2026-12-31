#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <vector>

#include "../DesignTokens.h"
#include "../UiFont.h"
#include "../UiTheme.h"
#include "../PluginLookAndFeel.h"

// Explanation tips for dropdowns (design-system §14.6, binding for all
// polyui::BrowserPopup menus and the combos that open them):
//
// - The tip/card shows ONLY the description text. No title line (the item
//   name is already visible in the list / closed combo) and no speech-bubble
//   triangle pointing at the row — the square retro look has no triangles.
// - Mode A (hover over the closed dropdown): a tip below the combo after
//   explanationHoverDelayMs, flipping above it when there is no room below.
// - Mode B (open list, row highlighted/hovered): a card directly beside the
//   panel (explanationGap seam), aligned to the row, flipping to the left
//   side when the panel touches the right window edge, clamped vertically.
// - Both are optional: HoverExplanationTipController::setEnabled and
//   BrowserPopup::setExplanationTipsEnabled gate every tip. Empty text
//   never shows anything, so callers can register anchors/texts
//   unconditionally and fill the wording later.
//
// The box itself paints exactly like a popup panel (§14.4): flat page fill,
// 1 px outline, hard shadow strip below the box only, popupRow font.
namespace polyui
{
using namespace polytheme;

class ExplanationTip : public juce::Component
{
public:
    ExplanationTip()
    {
        setInterceptsMouseClicks(false, false);
    }

    void setText(const juce::String& newText)
    {
        if (text != newText)
        {
            text = newText;
            repaint();
        }
    }

    const juce::String& getText() const noexcept { return text; }

    // Optional heading above the body (bold white uppercase, on its own
    // line directly above the body). Empty = description-only tip as before.
    void setTitle(const juce::String& newTitle)
    {
        if (title != newTitle)
        {
            title = newTitle;
            repaint();
        }
    }

    const juce::String& getTitle() const noexcept { return title; }

    void setFontScale(float scale) { fontScale = juce::jmax(0.5f, scale); }
    float getFontScale() const noexcept { return fontScale; }

    juce::Font tipFont() const
    {
        return juce::Font(klangfont::options(
            designtokens::typography::popupRow * fontScale));
    }

    int paddingX() const { return juce::jmax(4, juce::roundToInt(10.0f * fontScale)); }
    int paddingY() const { return juce::jmax(3, juce::roundToInt(6.0f * fontScale)); }

    // Width that fits the text on one line (padding included, plus a 2 px
    // rounding guard so the layout below does not wrap at the exact fit).
    static int widthForText(const juce::String& tipText, const juce::Font& font,
                            float scale)
    {
        const int padX = juce::jmax(4, juce::roundToInt(10.0f * scale));
        const int textWidth = juce::roundToInt(
            juce::GlyphArrangement::getStringWidth(font, tipText));

        return textWidth + 2 * padX + 2;
    }

    // Tip width follows the measured text length, capped (design-system
    // §14.2 measure-and-cap principle): short texts shrink to one line,
    // longer texts wrap at the cap instead of sprawling across the editor.
    static int widthForTextCapped(const juce::String& tipText,
                                  const juce::Font& font, float scale,
                                  int maxWidth)
    {
        return juce::jmin(maxWidth, widthForText(tipText, font, scale));
    }

    // Wrapped-text height for a fixed outer width (padding included), so
    // callers can measure before placing the tip.
    static int heightForText(const juce::String& tipText, int width,
                             const juce::Font& font, float scale,
                             const juce::String& tipTitle = {})
    {
        const int padX = juce::jmax(4, juce::roundToInt(10.0f * scale));
        const int padY = juce::jmax(3, juce::roundToInt(6.0f * scale));

        auto attributed = attributedFor(tipText, tipTitle, font,
                                        juce::Colours::black,
                                        juce::Colours::white);

        juce::TextLayout layout;
        layout.createLayout(attributed,
                            (float) juce::jmax(20, width - 2 * padX), 100000.0f);

        return juce::roundToInt(layout.getHeight()) + 2 * padY;
    }

    void paint(juce::Graphics& g) override
    {
        const auto box = getLocalBounds();

        if (box.isEmpty() || (text.isEmpty() && title.isEmpty()))
            return;

if (editorUsesNewTheme()) {
        // V05 side card: overlay sheet surface distinct from the hover/active
        // row tone, with a stronger contour so the overlay hierarchy reads at
        // a glance (Cream sheet + ink contour, Dark #1A1E21 + hairline).
        const auto rf = box.toFloat();
        g.setColour(klangtheme::overlayFill());
        g.fillRoundedRectangle(rf, klangtheme::geometry::radiusControl);

        if (! klangtheme::filmBase)
        {
            g.setColour(klangtheme::overlayOutline());
            g.drawRoundedRectangle(rf.reduced(0.5f), klangtheme::geometry::radiusControl,
                                   klangtheme::geometry::strokeHairline);
        }

        const auto textArea = box.reduced(paddingX(), paddingY());
        const auto font = tipFont();
        auto attributed = attributedFor(text, title, font,
                                        klangtheme::color::text::labelGray,
                                        klangtheme::color::text::primaryWhite);

        juce::TextLayout layout;
        layout.createLayout(attributed,
                            (float) juce::jmax(20, textArea.getWidth()),
                            (float) juce::jmax(1, textArea.getHeight()));
        layout.draw(g, textArea.toFloat());
} else {
        // Shadow strip below the box, like the popup panels (§14.4).
        g.setColour(roles::shadow());
        g.fillRect(box.translated(0, juce::jmax(1, juce::roundToInt(2.0f * fontScale))));

        g.setColour(background);
        g.fillRect(box);
        g.setColour(outline);
        g.drawRect(box, 1);

        const auto textArea = box.reduced(paddingX(), paddingY());
        const auto font = tipFont();
        auto attributed = attributedFor(text, title, font,
                                        roles::textPrimary(),
                                        roles::textPrimary());

        juce::TextLayout layout;
        layout.createLayout(attributed,
                            (float) juce::jmax(20, textArea.getWidth()),
                            (float) juce::jmax(1, textArea.getHeight()));
        layout.draw(g, textArea.toFloat());
}
    }

private:
    // Title run (bold, uppercase, on its own line) plus body.
    static juce::AttributedString attributedFor(const juce::String& body,
                                                const juce::String& tipTitle,
                                                const juce::Font& font,
                                                juce::Colour bodyColour,
                                                juce::Colour titleColour)
    {
        juce::AttributedString attributed;
        attributed.setWordWrap(juce::AttributedString::byWord);
        attributed.setJustification(juce::Justification::topLeft);

        if (tipTitle.isNotEmpty())
            attributed.append(tipTitle.toUpperCase()
                                  + (body.isNotEmpty() ? "\n" : ""),
                              font.boldened(), titleColour);

        attributed.append(body, font, bodyColour);
        return attributed;
    }

    juce::String text;
    juce::String title;
    float fontScale = 1.0f;
};

struct ExplanationPlacement
{
    juce::Rectangle<int> rect;
    bool flipped = false;
};

// Mode B: beside the panel, top aligned to the marked row. Prefers the
// right side (gap px from the panel edge); flips left when the card would
// leave the bounds on the right. Vertically clamped into the bounds.
inline ExplanationPlacement placeExplanationCardBeside(
    const juce::Rectangle<int>& panel, int rowTop, int width, int height,
    const juce::Rectangle<int>& bounds, int gap)
{
    ExplanationPlacement placement;
    int x = panel.getRight() + gap;

    if (x + width > bounds.getRight())
    {
        x = panel.getX() - gap - width;
        placement.flipped = true;
    }

    x = juce::jlimit(bounds.getX(),
                     juce::jmax(bounds.getX(), bounds.getRight() - width), x);
    const int y = juce::jlimit(bounds.getY(),
                               juce::jmax(bounds.getY(), bounds.getBottom() - height),
                               rowTop);

    placement.rect = { x, y, width, height };
    return placement;
}

// Mode A: below the anchor, flipping above it when there is no room below.
inline juce::Rectangle<int> placeExplanationTipBelowOrAbove(
    const juce::Rectangle<int>& anchor, int width, int height,
    const juce::Rectangle<int>& bounds, int gap, bool* flippedAbove = nullptr)
{
    int y = anchor.getBottom() + gap;
    bool above = false;

    if (y + height > bounds.getBottom())
    {
        y = anchor.getY() - gap - height;
        above = true;
    }

    y = juce::jlimit(bounds.getY(),
                     juce::jmax(bounds.getY(), bounds.getBottom() - height), y);
    const int x = juce::jlimit(bounds.getX(),
                               juce::jmax(bounds.getX(), bounds.getRight() - width),
                               anchor.getX());

    if (flippedAbove != nullptr)
        *flippedAbove = above;

    return { x, y, width, height };
}

// Mode A driver: watches registered anchors (closed combos) and shows an
// ExplanationTip below/above the hovered anchor after the hover delay.
// Register with addAnchor(). The provider is queried when the tip opens,
// so texts can be filled in later without rewiring.
//
// The tip dismisses immediately when the pointer leaves the anchor area or
// when any mouse button is clicked anywhere in the parent; it stays visible
// for as long as the pointer remains over the anchor.
//
// Registered anchors should have their native JUCE tooltip cleared by the
// caller (see MacroSixEditor::registerExplanationAnchor), otherwise the
// native tooltip window would show the same text a second time.
class HoverExplanationTipController : private juce::Timer,
                                      public juce::MouseListener
{
public:
    explicit HoverExplanationTipController(juce::Component& parentComponent)
        : parent(parentComponent)
    {
        parent.addAndMakeVisible(tip);
        tip.setVisible(false);
        // Deep listener on the whole parent: moving onto another control or
        // clicking anywhere (not only on the anchor) dismisses the tip.
        parent.addMouseListener(this, true);
    }

    ~HoverExplanationTipController() override
    {
        stopTimer();
        parent.removeMouseListener(this);

        for (auto& entry : entries)
            if (entry.anchor != nullptr)
                entry.anchor->removeMouseListener(this);
    }

    HoverExplanationTipController(const HoverExplanationTipController&) = delete;
    HoverExplanationTipController& operator=(const HoverExplanationTipController&) = delete;

    // maxWidthProvider returns the design-space width cap for this anchor
    // (the width of the section column it sits in); 0/empty keeps the
    // absolute explanationCardW cap.
    void addAnchor(juce::Component* anchor,
                   std::function<juce::String()> textProvider,
                   std::function<int()> maxWidthProvider = {},
                   std::function<juce::String()> titleProvider = {},
                   std::function<int()> textLeftProvider = {})
    {
        if (anchor == nullptr)
            return;

        entries.push_back({ anchor, std::move(textProvider),
                            std::move(maxWidthProvider),
                            std::move(titleProvider),
                            std::move(textLeftProvider) });
        anchor->addMouseListener(this, true);
    }

    void addAnchor(juce::Component* anchor, const juce::String& text)
    {
        addAnchor(anchor, [text] { return text; });
    }

    void setEnabled(bool shouldEnable)
    {
        enabled = shouldEnable;

        if (! enabled)
            hideTip();
    }

    bool isEnabled() const noexcept { return enabled; }

    void setFontScale(float scale) { fontScale = juce::jmax(0.5f, scale); }

    void hideTip()
    {
        stopTimer();
        currentAnchor = nullptr;
        tip.setTitle({});
        tip.setVisible(false);
    }

    void mouseEnter(const juce::MouseEvent& e) override
    {
        if (! enabled)
            return;

        if (auto* anchor = findAnchor(e.eventComponent))
        {
            // After a click or auto-dismiss the tip stays hidden until the
            // pointer actually leaves the anchor and re-enters it.
            if (suppressedAnchor != nullptr)
            {
                if (suppressedAnchor == anchor)
                    return;

                suppressedAnchor = nullptr;
            }

            if (currentAnchor == anchor)
            {
                // Re-entering a child of the same anchor must not restart the
                // hover delay while the tip is already showing.
                if (! tip.isVisible() && ! isTimerRunning())
                    startTimer(designtokens::presetPopup::explanationHoverDelayMs);

                return;
            }

            hideTip();
            currentAnchor = anchor;
            startTimer(designtokens::presetPopup::explanationHoverDelayMs);
        }
    }

    void mouseExit(const juce::MouseEvent& e) override
    {
        const auto screenPos = e.getScreenPosition().toFloat();
        clearSuppressedWhenAwayFrom(screenPos);

        if (currentAnchor != nullptr
            && ! isScreenPointOverCurrentAnchor(screenPos))
            hideTip();
    }

    void mouseMove(const juce::MouseEvent& e) override
    {
        const auto screenPos = e.getScreenPosition().toFloat();
        clearSuppressedWhenAwayFrom(screenPos);

        if (currentAnchor != nullptr
            && ! isScreenPointOverCurrentAnchor(screenPos))
            hideTip();
    }

    void mouseDown(const juce::MouseEvent&) override
    {
        // Opening the dropdown (or any click anywhere in the parent) dismisses
        // the hover tip; the open list takes over with the mode-B card.
        dismissCurrentAnchor();
    }

private:
    // Transform-safe hit test: convert the screen position into the anchor's
    // local space so scaled parents (the Master FX panel uses a scale
    // transform) do not report a stale screen rectangle.
    static bool isScreenPointOverAnchor(const juce::Component* anchor,
                                        juce::Point<float> screenPos)
    {
        if (anchor == nullptr)
            return false;

        const auto local = anchor->getLocalPoint(nullptr, screenPos);
        return anchor->getLocalBounds().toFloat().contains(local);
    }

    bool isScreenPointOverCurrentAnchor(juce::Point<float> screenPos) const
    {
        return isScreenPointOverAnchor(currentAnchor.getComponent(),
                                       screenPos);
    }

    void dismissCurrentAnchor()
    {
        if (currentAnchor != nullptr)
            suppressedAnchor = currentAnchor;

        hideTip();
    }

    void clearSuppressedWhenAwayFrom(juce::Point<float> screenPos)
    {
        if (suppressedAnchor != nullptr
            && ! isScreenPointOverAnchor(suppressedAnchor.getComponent(),
                                         screenPos))
            suppressedAnchor = nullptr;
    }

    struct Entry
    {
        juce::Component::SafePointer<juce::Component> anchor;
        std::function<juce::String()> provider;
        std::function<int()> maxWidthProvider;
        std::function<juce::String()> titleProvider;
        std::function<int()> textLeftProvider;
    };

    juce::Component* findAnchor(juce::Component* component) const
    {
        for (auto* c = component; c != nullptr && c != &parent;
             c = c->getParentComponent())
            for (const auto& entry : entries)
                if (entry.anchor == c)
                    return c;

        return nullptr;
    }

    const Entry* findEntry(juce::Component* anchor) const
    {
        for (const auto& entry : entries)
            if (entry.anchor == anchor)
                return &entry;

        return nullptr;
    }

    juce::String textFor(juce::Component* anchor) const
    {
        const auto* entry = findEntry(anchor);
        return entry != nullptr && entry->provider != nullptr
                   ? entry->provider()
                   : juce::String();
    }

    juce::String titleFor(juce::Component* anchor) const
    {
        const auto* entry = findEntry(anchor);
        return entry != nullptr && entry->titleProvider != nullptr
                   ? entry->titleProvider()
                   : juce::String();
    }

    void timerCallback() override
    {
        stopTimer();

        if (! enabled)
            return;

        if (currentAnchor == nullptr)
            return;

        // The pointer may have left without a final move event (e.g. the host
        // took focus during the hover delay): never show a stale tip.
        const auto pointer = juce::Desktop::getInstance()
                                 .getMainMouseSource()
                                 .getScreenPosition();

        if (! isScreenPointOverCurrentAnchor(pointer))
        {
            hideTip();
            return;
        }

        const juce::String text = textFor(currentAnchor);
        const juce::String title = titleFor(currentAnchor);

        if (text.isEmpty() && title.isEmpty())
            return;

        tip.setFontScale(fontScale);
        tip.setText(text);
        tip.setTitle(title);

        auto anchorRect = parent.getLocalArea(
            currentAnchor, currentAnchor->getLocalBounds());

        // Align the tip's text left edge with the visible value/title text
        // of the hovered control instead of the control's outer bounds.
        if (const auto* entry = findEntry(currentAnchor);
            entry != nullptr && entry->textLeftProvider != nullptr)
        {
            const int localTextLeft = entry->textLeftProvider();

            if (localTextLeft >= 0)
                anchorRect.setX(anchorRect.getX() + localTextLeft
                                - tip.paddingX());
        }

        // Width cap: the section column the anchor sits in (the dropdowns
        // inside a section can be far narrower than their section), never
        // wider than the absolute card cap or the parent itself.
        int maxWidth = juce::roundToInt(
            designtokens::presetPopup::explanationCardW * fontScale);

if (! editorUsesNewTheme()) {
        if (const auto* entry = findEntry(currentAnchor);
            entry != nullptr && entry->maxWidthProvider != nullptr)
        {
            const int sectionWidth =
                juce::roundToInt(entry->maxWidthProvider() * fontScale);

            if (sectionWidth > 0)
                maxWidth = juce::jmin(maxWidth, sectionWidth);
        }
}

        maxWidth = juce::jmin(maxWidth,
                              juce::jmax(juce::roundToInt(60.0f * fontScale),
                                         parent.getWidth() - 12));

        int width = ExplanationTip::widthForTextCapped(
            text, tip.tipFont(), fontScale, maxWidth);

        if (title.isNotEmpty())
            width = juce::jmax(
                width,
                juce::jmin(maxWidth,
                           ExplanationTip::widthForText(
                               title.toUpperCase(),
                               tip.tipFont().boldened(), fontScale)));

        const int height = ExplanationTip::heightForText(
            text, width, tip.tipFont(), fontScale, title);
        const int gap = juce::jmax(
            1, juce::roundToInt(designtokens::presetPopup::explanationHoverGap * fontScale));

        tip.setBounds(placeExplanationTipBelowOrAbove(
            anchorRect, width, height, parent.getLocalBounds(), gap));
        tip.setVisible(true);
        tip.toFront(false);
    }

    juce::Component& parent;
    ExplanationTip tip;
    std::vector<Entry> entries;
    juce::Component::SafePointer<juce::Component> currentAnchor;
    juce::Component::SafePointer<juce::Component> suppressedAnchor;
    bool enabled = true;
    float fontScale = 1.0f;
};

} // namespace polyui
