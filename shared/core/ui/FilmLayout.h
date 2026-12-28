#pragma once

// Small geometry helpers for Film section layouts. They keep the prototype
// rhythm (16 px panel padding, 20 px header rows, 8/10 px block gaps) in one
// place and give LFO/Voices/Mod-Matrix/Sequencer layouts readable builders.
// Header-only and shared by film and legacy targets (legacy never enters the
// film branches, but compiles the shared section builder).

#include <juce_gui_basics/juce_gui_basics.h>

#include "../KlangTheme.h"
#include "UiLayout.h"

namespace polyui
{

// Content rectangle inside a panel frame (horizontal panel padding only;
// vertical anchoring stays with the caller/frame).
inline juce::Rectangle<int> filmContentRect(
    const juce::Rectangle<int>& frame,
    int horizontalPadding = klangtheme::ui::layout::panelPadding)
{
    const int w = juce::jmax(0, frame.getWidth() - 2 * horizontalPadding);
    return { frame.getX() + horizontalPadding, frame.getY(), w,
             frame.getHeight() };
}

// Header row at y = frameTop + 16 (20 px high). bleedLeft/Right extend the
// hit/control bounds into the panel padding without moving the 16 px text
// inset (default title-dropdown bleed: 16 px left, 0 px right).
inline juce::Rectangle<int> filmHeaderRow(
    const juce::Rectangle<int>& frame, int bleedLeft = 0,
    int bleedRight = 0, int top = klangtheme::ui::space::md,
    int height = klangtheme::ui::layout::sectionHeaderHeight)
{
    const int x = frame.getX() + klangtheme::ui::layout::panelPadding;
    const int w =
        frame.getWidth() - 2 * klangtheme::ui::layout::panelPadding;
    return { x - bleedLeft, frame.getY() + top,
             juce::jmax(0, w + bleedLeft + bleedRight), height };
}

// Removes the next row from a vertical body rectangle, optionally with a gap
// before/after it.
inline juce::Rectangle<int> filmRow(juce::Rectangle<int>& body, int height,
                                    int gapBefore = 0, int gapAfter = 0)
{
    body.removeFromTop(gapBefore);
    auto row = body.removeFromTop(height);
    body.removeFromTop(gapAfter);
    return row;
}

// Expands a visual target to the Film minimum hit target (32 x 32) around
// the same centre without moving or resizing the painted control.
inline juce::Rectangle<int> filmHitBounds(
    const juce::Rectangle<int>& visual,
    int minSize = klangtheme::ui::layout::minHitSize)
{
    const int w = juce::jmax(visual.getWidth(), minSize);
    const int h = juce::jmax(visual.getHeight(), minSize);
    return { visual.getCentreX() - w / 2, visual.getCentreY() - h / 2, w, h };
}

// Equal-column knob placement for a row (fixed 42 px knobs are sized by the
// caller). Optional lastExtraWidth keeps the wider PAN SPREAD cell centred.
inline void filmPlaceKnobs(juce::Rectangle<int> row,
                           juce::Component* const* knobs, int count,
                           int lastExtraWidth = 0)
{
    if (count <= 0 || knobs == nullptr)
        return;

    const int itemWidth = row.getWidth() / count;

    for (int i = 0; i < count; ++i)
    {
        auto* knob = knobs[(size_t) i];

        if (knob == nullptr)
            continue;

        const int compWidth =
            i == count - 1 ? itemWidth + lastExtraWidth : itemWidth;
        const int centreX = row.getX() + i * itemWidth + itemWidth / 2;
        knob->setBounds(centreX - compWidth / 2, row.getY(), compWidth,
                        row.getHeight());
    }
}

// Label on the left, value/control on the right of one row.
inline void filmPlaceLabelValueRow(juce::Rectangle<int> row,
                                   juce::Label& label,
                                   juce::Component& value, int labelWidth,
                                   int gap = klangtheme::ui::space::xs)
{
    auto labelArea = row.removeFromLeft(juce::jmax(0, labelWidth));
    row.removeFromLeft(juce::jmax(0, gap));
    label.setBounds(labelArea);
    value.setBounds(row);
}

// Segmented cells with a uniform gap; uses the prototype's fractional
// rounding so left/right edges stay identical to the manual row math.
inline void filmPlaceSegmented(juce::Rectangle<int> row,
                               juce::Component* const* cells, int count,
                               int gap = klangtheme::ui::space::xs)
{
    if (count <= 0 || cells == nullptr)
        return;

    const float itemWidth =
        ((float) row.getWidth() - (float) (gap * (count - 1)))
        / (float) count;

    for (int c = 0; c < count; ++c)
    {
        auto* cell = cells[(size_t) c];

        if (cell == nullptr)
            continue;

        const int left = juce::roundToInt(
            (float) row.getX() + (float) c * (itemWidth + (float) gap));
        const int right =
            c == count - 1
                ? row.getRight()
                : juce::roundToInt((float) row.getX()
                                   + (float) (c + 1) * itemWidth
                                   + (float) (c * gap));
        cell->setBounds(left, row.getY(), right - left, row.getHeight());
    }
}

// 1 px hairline divider placed at the body edge (body width, x).
inline void filmDivider(juce::Component& divider, juce::Rectangle<int>& body,
                        int gapBefore = 0, int gapAfter = 0)
{
    body.removeFromTop(gapBefore);
    divider.setBounds(body.getX(), body.getY(), body.getWidth(), 1);
    body.removeFromTop(1 + gapAfter);
}

inline void filmDivider(juce::Component& divider, juce::Rectangle<int> bounds)
{
    divider.setBounds(bounds.getX(), bounds.getY(), bounds.getWidth(), 1);
}

} // namespace polyui
