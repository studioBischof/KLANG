#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <memory>
#include <utility>

namespace polyui
{

// Small callback-based AccessibilityValueInterface for custom controls that
// expose their value as text/numeric without being a juce::Slider/ComboBox.
class CallbackValueInterface final : public juce::AccessibilityValueInterface
{
public:
    CallbackValueInterface(std::function<juce::String()> textIn,
                           std::function<double()> valueIn = {},
                           std::function<void(double)> setValueIn = {},
                           std::function<juce::AccessibilityValueInterface::AccessibleValueRange()> rangeIn = {})
        : textCallback(std::move(textIn)),
          valueCallback(std::move(valueIn)),
          setValueCallback(std::move(setValueIn)),
          rangeCallback(std::move(rangeIn))
    {
    }

    bool isReadOnly() const override { return ! setValueCallback; }

    double getCurrentValue() const override
    {
        return valueCallback ? valueCallback() : 0.0;
    }

    juce::String getCurrentValueAsString() const override
    {
        return textCallback ? textCallback() : juce::String();
    }

    void setValue(double newValue) override
    {
        if (setValueCallback)
            setValueCallback(newValue);
    }

    void setValueAsString(const juce::String& newValue) override
    {
        if (setValueCallback)
            setValueCallback(newValue.getDoubleValue());
    }

    juce::AccessibilityValueInterface::AccessibleValueRange getRange() const override
    {
        return rangeCallback
                   ? rangeCallback()
                   : juce::AccessibilityValueInterface::AccessibleValueRange();
    }

private:
    std::function<juce::String()> textCallback;
    std::function<double()> valueCallback;
    std::function<void(double)> setValueCallback;
    std::function<juce::AccessibilityValueInterface::AccessibleValueRange()> rangeCallback;
};

// Generic AccessibilityHandler for the custom KLANG controls: exposes a
// dynamic title/description, optional value text, optional checked state and
// a press action routed back to the same callback as a mouse click.
class ActionAccessibilityHandler final : public juce::AccessibilityHandler
{
public:
    ActionAccessibilityHandler(juce::Component& component,
                               juce::AccessibilityRole accessibilityRole,
                               std::function<void()> pressIn,
                               std::function<juce::String()> titleIn = {},
                               std::function<juce::String()> descriptionIn = {},
                               std::function<juce::String()> valueTextIn = {},
                               bool checkableIn = false,
                               std::function<bool()> checkedIn = {})
        : juce::AccessibilityHandler(
              component, accessibilityRole, makeActions(std::move(pressIn)),
              valueTextIn
                  ? Interfaces(std::make_unique<CallbackValueInterface>(
                        std::move(valueTextIn)))
                  : Interfaces()),
          title(std::move(titleIn)),
          description(std::move(descriptionIn)),
          checkable(checkableIn),
          checked(std::move(checkedIn))
    {
    }

    juce::String getTitle() const override
    {
        const auto t = title ? title() : juce::String();
        return t.isNotEmpty() ? t
                              : juce::AccessibilityHandler::getTitle();
    }

    juce::String getDescription() const override
    {
        const auto d = description ? description() : juce::String();
        return d.isNotEmpty() ? d
                              : juce::AccessibilityHandler::getDescription();
    }

    juce::AccessibleState getCurrentState() const override
    {
        auto state = juce::AccessibilityHandler::getCurrentState();

        if (checkable)
        {
            state = state.withCheckable();

            if (checked && checked())
                state = state.withChecked();
        }

        return state;
    }

private:
    static juce::AccessibilityActions makeActions(std::function<void()> press)
    {
        juce::AccessibilityActions actions;

        if (press)
            actions.addAction(juce::AccessibilityActionType::press,
                              std::move(press));

        return actions;
    }

    std::function<juce::String()> title;
    std::function<juce::String()> description;
    bool checkable = false;
    std::function<bool()> checked;
};

inline std::unique_ptr<juce::AccessibilityHandler> makeActionAccessibility(
    juce::Component& component, juce::AccessibilityRole role,
    std::function<void()> press = {},
    std::function<juce::String()> title = {},
    std::function<juce::String()> description = {},
    std::function<juce::String()> valueText = {},
    bool checkable = false, std::function<bool()> checked = {})
{
    return std::make_unique<ActionAccessibilityHandler>(
        component, role, std::move(press), std::move(title),
        std::move(description), std::move(valueText), checkable,
        std::move(checked));
}

} // namespace polyui
