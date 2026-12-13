#pragma once

// Declared interaction policy for custom-drawn controls.
//
// The rule from DESIGN-SYSTEM.md §9:
//   - arrow for controls that already look interactive (buttons, toggles,
//     sliders) and for drag controls
//   - hand only for clickable targets that are not obvious from their shape
//   - hover wash only for clickable targets; never for drag controls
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
    Wash,
    LookAndFeel,
    Drag,
    Underline
};

inline const char* cursorToken(Cursor cursor)
{
    return cursor == Cursor::Hand ? "hand" : "arrow";
}

inline const char* hoverToken(Hover hover)
{
    switch (hover)
    {
    case Hover::Wash: return "wash";
    case Hover::LookAndFeel: return "lookandfeel";
    case Hover::Drag: return "drag";
    case Hover::Underline: return "underline";
    case Hover::None:
    default: return "none";
    }
}

inline void declare(juce::Component& component, Cursor cursor, Hover hover)
{
    component.getProperties().set("polyCursor", cursorToken(cursor));
    component.getProperties().set("polyHover", hoverToken(hover));
    component.setMouseCursor(cursor == Cursor::Hand
                                 ? juce::MouseCursor::PointingHandCursor
                                 : juce::MouseCursor::NormalCursor);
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
