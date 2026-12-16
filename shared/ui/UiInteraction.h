#pragma once

// Declared interaction policy for custom-drawn controls.
//
// The rule from DESIGN-SYSTEM.md §9:
//   - pointer for drag controls (sliders, knobs, curve sliders)
//   - pointing hand on hover for clickable controls and areas
//   - hover never paints a fill, except open dropdown lists show a row
//     highlight; only pressed states may use a wash
//
// Every custom interactive class declares its policy once in the constructor.
// KLANGRender --audit-interaction walks the component tree and fails when an
// interactive component has no declaration or contradicts the rule.

#include <juce_gui_basics/juce_gui_basics.h>

namespace polyui
{
namespace interaction
{

enum class Cursor
{
    Arrow,
    Hand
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
    return cursor == Cursor::Hand ? "hand" : "arrow";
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
        component.setMouseCursor(juce::MouseCursor::NormalCursor);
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

// The cursor that is actually active on the component, even if it was set
// without a policy declaration. Used by the audit to catch undeclared hands.
inline juce::String actualCursorName(const juce::Component& component)
{
    if (isDeclared(component))
        return cursorName(component);

    const auto cursor = const_cast<juce::Component&>(component).getMouseCursor();
    return cursor == juce::MouseCursor::PointingHandCursor
               ? juce::String("hand")
               : juce::String("arrow");
}

inline juce::String hoverName(const juce::Component& component)
{
    const auto value = component.getProperties()["polyHover"].toString();
    return value.isEmpty() ? juce::String("none") : value;
}

inline bool isStandardInteractive(const juce::Component& component)
{
    return dynamic_cast<const juce::Button*>(&component) != nullptr
           || dynamic_cast<const juce::Slider*>(&component) != nullptr
           || dynamic_cast<const juce::ComboBox*>(&component) != nullptr
           || dynamic_cast<const juce::TextEditor*>(&component) != nullptr;
}

} // namespace interaction
} // namespace polyui
