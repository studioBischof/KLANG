#pragma once

// Declared interaction policy for custom-drawn controls.
//
// The rule from DESIGN-SYSTEM.md §9:
//   - pointing hand for clickable controls and areas (buttons, links,
//     dropdowns, hidden hit areas)
//   - vertical double arrow for rotary and vertical drag controls
//   - horizontal double arrow for horizontal sliders
//   - hover never paints a fill, except open dropdown lists show a row
//     highlight; only pressed states may use a wash
//
// Every custom interactive class declares its policy once in the constructor.
// The editor look-and-feels route standard JUCE controls (Button, Slider,
// ComboBox) through resolveCursor(), so they need no per-instance setup.
// KLANGRender --audit-interaction walks the component tree and fails when an
// interactive component contradicts the rule.

#include <juce_gui_basics/juce_gui_basics.h>

namespace polyui
{
namespace interaction
{

enum class Cursor
{
    Arrow,
    Hand,
    UpDown,
    LeftRight
};

enum class Hover
{
    None,
    Drag,
    Underline,
    List
};

inline const char* cursorToken(Cursor cursor)
{
    switch (cursor)
    {
    case Cursor::Hand: return "hand";
    case Cursor::UpDown: return "updown";
    case Cursor::LeftRight: return "leftright";
    case Cursor::Arrow:
    default: return "arrow";
    }
}

inline juce::MouseCursor mouseCursorFor(Cursor cursor)
{
    switch (cursor)
    {
    case Cursor::Hand: return juce::MouseCursor::PointingHandCursor;
    case Cursor::UpDown: return juce::MouseCursor::UpDownResizeCursor;
    case Cursor::LeftRight: return juce::MouseCursor::LeftRightResizeCursor;
    case Cursor::Arrow:
    default: return juce::MouseCursor::NormalCursor;
    }
}

inline const char* cursorTokenForMouseCursor(const juce::MouseCursor& cursor)
{
    if (cursor == juce::MouseCursor::PointingHandCursor)
        return "hand";
    if (cursor == juce::MouseCursor::UpDownResizeCursor)
        return "updown";
    if (cursor == juce::MouseCursor::LeftRightResizeCursor)
        return "leftright";
    if (cursor == juce::MouseCursor::IBeamCursor)
        return "ibeam";
    return "arrow";
}

inline juce::MouseCursor mouseCursorForSliderStyle(juce::Slider::SliderStyle style)
{
    switch (style)
    {
    case juce::Slider::LinearHorizontal:
    case juce::Slider::LinearBar:
    case juce::Slider::TwoValueHorizontal:
    case juce::Slider::ThreeValueHorizontal:
        return juce::MouseCursor::LeftRightResizeCursor;

    case juce::Slider::LinearVertical:
    case juce::Slider::LinearBarVertical:
    case juce::Slider::TwoValueVertical:
    case juce::Slider::ThreeValueVertical:
    case juce::Slider::Rotary:
    case juce::Slider::RotaryHorizontalDrag:
    case juce::Slider::RotaryVerticalDrag:
    case juce::Slider::RotaryHorizontalVerticalDrag:
        return juce::MouseCursor::UpDownResizeCursor;

    case juce::Slider::IncDecButtons:
        return juce::MouseCursor::PointingHandCursor;

    default:
        return juce::MouseCursor::NormalCursor;
    }
}

inline void setHandCursorRecursive(juce::Component& component)
{
    component.setMouseCursor(juce::MouseCursor::PointingHandCursor);

    for (auto* child : component.getChildren())
        if (child != nullptr)
            setHandCursorRecursive(*child);
}

inline const char* hoverToken(Hover hover)
{
    switch (hover)
    {
    case Hover::Drag: return "drag";
    case Hover::Underline: return "underline";
    case Hover::List: return "list";
    case Hover::None:
    default: return "none";
    }
}

inline void declare(juce::Component& component, Cursor cursor, Hover hover)
{
    component.getProperties().set("polyCursor", cursorToken(cursor));
    component.getProperties().set("polyHover", hoverToken(hover));

    if (cursor == Cursor::Hand)
        setHandCursorRecursive(component);
    else
        component.setMouseCursor(mouseCursorFor(cursor));
}

inline bool isDeclared(const juce::Component& component)
{
    return component.getProperties().contains("polyCursor");
}

inline juce::String cursorName(const juce::Component& component)
{
    const auto value = component.getProperties()["polyCursor"].toString();
    return value.isEmpty() ? juce::String("arrow") : value;
}

// Resolves the cursor shown for a component under the mouse: an explicit
// policy declaration wins, then standard JUCE controls map by kind/style,
// then explicit custom cursors apply, and the remaining levels inherit from
// the parent (like JUCE's ParentCursor, also for default-normal children such
// as the text label inside a ComboBox).
inline juce::MouseCursor resolveCursor(juce::Component& component)
{
    for (auto* current = &component; current != nullptr;
         current = current->getParentComponent())
    {
        if (isDeclared(*current))
            return current->getMouseCursor();

        if (auto* slider = dynamic_cast<juce::Slider*>(current))
            return mouseCursorForSliderStyle(slider->getSliderStyle());

        if (dynamic_cast<juce::Button*>(current) != nullptr
            || dynamic_cast<juce::ComboBox*>(current) != nullptr)
            return juce::MouseCursor::PointingHandCursor;

        const auto own = current->getMouseCursor();
        if (own != juce::MouseCursor::NormalCursor
            && own != juce::MouseCursor::ParentCursor)
            return own;
    }

    return juce::MouseCursor::NormalCursor;
}

// The cursor that is actually active on the component, even if it was set
// without a policy declaration. Used by the audit to catch undeclared hands.
inline juce::String actualCursorName(const juce::Component& component)
{
    if (isDeclared(component))
        return cursorName(component);

    return juce::String(cursorTokenForMouseCursor(
        resolveCursor(const_cast<juce::Component&>(component))));
}

inline juce::String hoverName(const juce::Component& component)
{
    const auto value = component.getProperties()["polyHover"].toString();
    return value.isEmpty() ? juce::String("none") : value;
}

// Standard-control category for the audit dump (empty for custom components).
inline const char* standardKindName(const juce::Component& component)
{
    if (dynamic_cast<const juce::Slider*>(&component) != nullptr)
        return "slider";
    if (dynamic_cast<const juce::Button*>(&component) != nullptr)
        return "button";
    if (dynamic_cast<const juce::ComboBox*>(&component) != nullptr)
        return "combo";
    if (dynamic_cast<const juce::TextEditor*>(&component) != nullptr)
        return "editor";
    return "";
}

inline bool isStandardInteractive(const juce::Component& component)
{
    return standardKindName(component)[0] != '\0';
}

} // namespace interaction
} // namespace polyui
