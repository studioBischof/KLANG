#pragma once

// Shared APVTS parameter inspection/mutation helpers for the MCP tool
// handlers of KLANG and SCHLAG.

#include "McpServer.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <cmath>

namespace klangmcp
{
inline juce::String parameterId(const juce::RangedAudioParameter& param)
{
    if (auto* withId =
            dynamic_cast<const juce::AudioProcessorParameterWithID*>(&param))
        return withId->paramID;

    return param.getName(128);
}

inline juce::RangedAudioParameter* findParameter(
    juce::AudioProcessorValueTreeState& apvts, const juce::String& id)
{
    return apvts.getParameter(id);
}

inline float actualParameterValue(const juce::RangedAudioParameter& param)
{
    return param.convertFrom0to1(param.getValue());
}

inline float defaultParameterValue(const juce::RangedAudioParameter& param)
{
    return param.convertFrom0to1(param.getDefaultValue());
}

inline juce::var parameterInfo(const juce::RangedAudioParameter& param,
                               bool includeChoices = true)
{
    auto* obj = new juce::DynamicObject();
    obj->setProperty("id", parameterId(param));
    obj->setProperty("name", param.getName(128));
    const float value = actualParameterValue(param);
    obj->setProperty("value",
                     dynamic_cast<const juce::AudioParameterChoice*>(&param)
                         ? juce::var(juce::roundToInt(value))
                         : juce::var((double) value));
    obj->setProperty("normalized", (double) param.getValue());

    const auto& range = param.getNormalisableRange();
    obj->setProperty("min", (double) range.start);
    obj->setProperty("max", (double) range.end);
    obj->setProperty("default", (double) defaultParameterValue(param));
    obj->setProperty("label", param.getLabel());

    if (const auto* choice =
            dynamic_cast<const juce::AudioParameterChoice*>(&param))
    {
        obj->setProperty("type", "choice");

        if (includeChoices)
        {
            juce::Array<juce::var> choices;

            for (const auto& text : choice->choices)
                choices.add(text);

            obj->setProperty("choices", choices);
        }
    }
    else if (dynamic_cast<const juce::AudioParameterBool*>(&param) != nullptr)
    {
        obj->setProperty("type", "bool");
        obj->setProperty("value", value > 0.5f);
    }
    else
    {
        obj->setProperty("type", "float");
        obj->setProperty("step",
                         (double) juce::jmax(0.0f, range.interval));
    }

    return juce::var(obj);
}

inline juce::var allParametersInfo(juce::AudioProcessorValueTreeState& apvts,
                                   const juce::String& filter = {},
                                   bool includeChoices = true)
{
    juce::Array<juce::var> parameters;
    const auto wanted = filter.trim().toLowerCase();

    for (auto* raw : apvts.processor.getParameters())
    {
        if (auto* param = dynamic_cast<juce::RangedAudioParameter*>(raw))
        {
            const auto id = parameterId(*param);
            const auto name =
                param->getName(128).toLowerCase();

            if (wanted.isNotEmpty() && ! id.toLowerCase().contains(wanted)
                && ! name.contains(wanted))
                continue;

            parameters.add(parameterInfo(*param, includeChoices));
        }
    }

    return parameters;
}

inline bool setParameterValue(juce::RangedAudioParameter& param,
                              const juce::var& value,
                              juce::String& error)
{
    const auto& range = param.getNormalisableRange();
    float actual = 0.0f;

    if (auto* choice = dynamic_cast<juce::AudioParameterChoice*>(&param))
    {
        int index = -1;

        if (value.isString())
        {
            const auto text = value.toString().trim();

            for (int i = 0; i < choice->choices.size(); ++i)
                if (choice->choices[i].equalsIgnoreCase(text))
                {
                    index = i;
                    break;
                }

            if (index < 0)
            {
                bool numeric = false;

                if (text.containsOnly("0123456789+-"))
                {
                    index = text.getIntValue();
                    numeric = true;
                }

                if (! numeric)
                {
                    error = "Unknown choice \"" + text + "\" for parameter "
                            + parameterId(param);
                    return false;
                }
            }
        }
        else if (value.isBool())
        {
            index = (bool) value ? 1 : 0;
        }
        else if (value.isDouble() || value.isInt())
        {
            index = juce::roundToInt((double) value);
        }
        else
        {
            error = "Expected a choice name or index for "
                    + parameterId(param);
            return false;
        }

        if (index < 0 || index >= choice->choices.size())
        {
            error = "Choice index out of range for parameter "
                    + parameterId(param);
            return false;
        }

        actual = (float) index;
    }
    else if (dynamic_cast<juce::AudioParameterBool*>(&param) != nullptr)
    {
        bool on = false;

        if (value.isBool())
            on = (bool) value;
        else if (value.isString())
        {
            const auto text = value.toString().trim().toLowerCase();

            if (text == "true" || text == "on" || text == "yes"
                || text == "1")
                on = true;
            else if (text == "false" || text == "off" || text == "no"
                     || text == "0")
                on = false;
            else
            {
                error = "Expected true/false for parameter "
                        + parameterId(param);
                return false;
            }
        }
        else if (value.isDouble() || value.isInt())
            on = (double) value > 0.5;
        else
        {
            error = "Expected true/false for parameter "
                    + parameterId(param);
            return false;
        }

        actual = on ? 1.0f : 0.0f;
    }
    else
    {
        double numeric = 0.0;

        if (value.isBool())
            numeric = (bool) value ? 1.0 : 0.0;
        else if (value.isDouble() || value.isInt())
            numeric = (double) value;
        else if (value.isString())
        {
            if (! value.toString().trim().containsOnly("0123456789.eE+-"))
            {
                error = "Expected a number for parameter "
                        + parameterId(param);
                return false;
            }

            numeric = value.toString().getDoubleValue();
        }
        else
        {
            error = "Expected a number for parameter "
                    + parameterId(param);
            return false;
        }

        if (! std::isfinite(numeric))
        {
            error = "Non-finite value for parameter " + parameterId(param);
            return false;
        }

        actual = juce::jlimit(range.start, range.end, (float) numeric);
    }

    param.setValueNotifyingHost(param.convertTo0to1(actual));
    return true;
}

inline juce::var setParametersResult(
    juce::AudioProcessorValueTreeState& apvts,
    const juce::String& id, const juce::var& value)
{
    auto* obj = new juce::DynamicObject();
    obj->setProperty("id", id);

    auto* param = findParameter(apvts, id);

    if (param == nullptr)
    {
        obj->setProperty("ok", false);
        obj->setProperty("error", "Unknown parameter: " + id);
        return juce::var(obj);
    }

    juce::String error;
    const bool ok = setParameterValue(*param, value, error);
    obj->setProperty("ok", ok);

    if (ok)
    {
        const float actual = actualParameterValue(*param);
        obj->setProperty("value",
                         dynamic_cast<juce::AudioParameterChoice*>(param)
                             ? juce::var(juce::roundToInt(actual))
                             : juce::var((double) actual));
        obj->setProperty("normalized",
                         (double) param->getValue());
    }
    else
    {
        obj->setProperty("error", error);
    }

    return juce::var(obj);
}

inline ToolResult applyParameterBatch(
    juce::AudioProcessorValueTreeState& apvts, const juce::var& arguments)
{
    auto* args = arguments.getDynamicObject();

    if (args == nullptr || ! args->hasProperty("parameters"))
        return ToolResult::error("Missing \"parameters\" array");

    const auto entries = args->getProperty("parameters");
    juce::Array<juce::var> results;
    bool allOk = true;

    if (auto* array = entries.getArray())
    {
        for (const auto& entry : *array)
        {
            juce::String id;
            juce::var value;

            if (auto* obj = entry.getDynamicObject())
            {
                id = obj->getProperty("id").toString();
                value = obj->getProperty("value");
            }

            auto* result = new juce::DynamicObject();
            result->setProperty("id", id);
            auto* param = findParameter(apvts, id);

            if (param == nullptr)
            {
                result->setProperty("ok", false);
                result->setProperty("error", "Unknown parameter: " + id);
                allOk = false;
            }
            else
            {
                juce::String error;
                const bool ok = setParameterValue(*param, value, error);
                result->setProperty("ok", ok);

                if (ok)
                {
                    const float actual = actualParameterValue(*param);
                    result->setProperty(
                        "value",
                        dynamic_cast<juce::AudioParameterChoice*>(param)
                            ? juce::var(juce::roundToInt(actual))
                            : juce::var((double) actual));
                }
                else
                {
                    result->setProperty("error", error);
                    allOk = false;
                }
            }

            results.add(juce::var(result));
        }
    }
    else if (auto* obj = entries.getDynamicObject())
    {
        for (const auto& property : obj->getProperties())
        {
            const auto id = property.name.toString();
            auto* param = findParameter(apvts, id);
            auto* result = new juce::DynamicObject();
            result->setProperty("id", id);

            if (param == nullptr)
            {
                result->setProperty("ok", false);
                result->setProperty("error", "Unknown parameter: " + id);
                allOk = false;
            }
            else
            {
                juce::String error;
                const bool ok =
                    setParameterValue(*param, property.value, error);
                result->setProperty("ok", ok);

                if (ok)
                    result->setProperty(
                        "value",
                        (double) actualParameterValue(*param));
                else
                {
                    result->setProperty("error", error);
                    allOk = false;
                }
            }

            results.add(juce::var(result));
        }
    }
    else
    {
        return ToolResult::error(
            "\"parameters\" must be an array or object");
    }

    // Flush parameter changes into the APVTS ValueTree on the message thread.
    apvts.copyState();

    auto* out = new juce::DynamicObject();
    out->setProperty("ok", allOk);
    out->setProperty("results", results);
    return ToolResult::okJson(juce::var(out));
}
} // namespace klangmcp
