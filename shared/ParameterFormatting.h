#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include <cmath>

// Shared value formatting for the plugin UI and for the host's parameter
// list. Keeping both on the same function avoids the situation where the
// editor shows "50" while the DAW automation lane shows "0.500".
namespace polyparam
{

inline bool isEnvelopeId(const juce::String& id)
{
    return id.startsWith("filter") || id.startsWith("amp")
        || id.startsWith("aux");
}

inline juce::String formatValue(const juce::String& id, float value,
                                const juce::NormalisableRange<float>& range)
{
    auto fixed = [](float v, int decimals)
    {
        // juce::String(v, 0) means "use significant digits", not "no
        // decimals", so round explicitly for the integer case.
        if (decimals <= 0)
            return juce::String(juce::roundToInt(v));

        return juce::String(v, decimals);
    };

    auto withUnit = [](juce::String text, const char* unit)
    {
        if (unit != nullptr && *unit != 0)
            text += juce::String(" ") + unit;

        return text;
    };

    // Envelope times are stored in seconds (log range ~3.9 ms .. 32 s).
    // Show real time with enough decimals to reflect the fine-drag resolution:
    // <10 ms two decimals, <100 ms one decimal, below 1 s integer ms, from
    // 1 s two decimals in seconds.
    auto formatEnvelopeTime = [&](float seconds)
    {
        const float clamped = juce::jmax(0.0f, seconds);

        if (clamped < 1.0f)
        {
            const float ms = clamped * 1000.0f;

            if (ms < 10.0f)
                return withUnit(fixed(ms, 2), "ms");

            if (ms < 100.0f)
                return withUnit(fixed(ms, 1), "ms");

            return withUnit(fixed(ms, 0), "ms");
        }

        return withUnit(fixed(clamped, 2), "s");
    };

    // Fine noise mix: keep the raw +-0.5 range, three decimals for trimming.
    if (id == "noise")
        return fixed(value, 3);

    // Coarse is stored in octaves but was always meant to read in semitones.
    if (id == "tuning")
        return withUnit(fixed(value * 12.0f, 0), "st");

    if (id == "fineTuning")
        return withUnit(fixed(value, 0), "ct");

    if (id == "bendRange")
        return withUnit(fixed(value, 0), "st");

    if (id == "oscTrim")
    {
        if (std::abs(value) < 0.05f)
            return juce::String("0 dB");

        return (value > 0.0f ? juce::String("+") : juce::String())
               + withUnit(fixed(value, 1), "dB");
    }

    if (id == "cutoff")
        return withUnit(fixed(value, 0), "Hz");

    // Noise filter cutoff is stored 0.5..1 (log sweep ~775 Hz..20 kHz from the
    // old 50 % point to open) and shown remapped to 0..100 %: the new 0 % is
    // the old 50 % position, 100 % is fully open.
    if (id == "noiseTilt")
        return fixed(range.convertTo0to1(value) * 100.0f, 0);

    // AUX OSC blend: 0 = main only, 50 = main + AUX, 100 = AUX only.
    if (id == "auxOscLevel")
        return fixed(range.convertTo0to1(value) * 100.0f, 2) + "%";

    if (id == "resonance")
        return fixed(range.convertTo0to1(value) * 100.0f, 1);

    if (id == "spread")
        return fixed(range.convertTo0to1(value) * 100.0f, 0);

    if (id == "filterEnvAmount" || id == "velocityToCutoff"
        || id == "velocityToAmp")
        return fixed(value * 100.0f, 0);

    if (id == "keytrack" || id == "pan")
        return fixed(value * 100.0f, 0);

    if (id == "drive")
        return withUnit(fixed(value * 0.18f, 1), "dB");

    if (id == "detune")
        return fixed(value, 1);

    if (id == "gain")
        return withUnit(fixed(value, 1), "dB");

    // Amp is a linear input gain. 1.0 is the neutral 0 dB point; the lower
    // end is clamped to -60 dB instead of printing -inf.
    if (id == "ampVolume")
    {
        const float db = 20.0f * std::log10(juce::jmax(0.001f, value));
        return withUnit(fixed(db, 1), "dB");
    }

    if (id == "irLowCut")
        return withUnit(fixed(value, 0), "Hz");

    if (id == "irPreDelay")
        return withUnit(fixed(value, 1), "ms");

    if (id == "irMix")
        return fixed(value, 0);

    if (id.startsWith("compRelease") || id.startsWith("compAttack"))
        return withUnit(fixed(value, 0), "ms");

    if (id.startsWith("compThr") || id.startsWith("compMakeup"))
        return withUnit(fixed(value, 1), "dB");

    if (id == "lfoRate" || id == "lfo2Rate" || id == "lfo3Rate")
        return withUnit(fixed(value, 2), "Hz");

    if (id == "lfoDelay" || id == "lfoFade" || id == "lfoFadeOut"
        || id == "lfo2Delay" || id == "lfo2Fade" || id == "lfo2FadeOut"
        || id == "lfo3Delay" || id == "lfo3Fade" || id == "lfo3FadeOut"
        || id == "glideTime")
        return withUnit(fixed(value * 1000.0f, 0), "ms");

    if (id == "wowRate")
        return withUnit(fixed(value, 2), "Hz");

    // Flutter is stored as 0..1 and mapped logarithmically to 0.1..100 Hz,
    // exactly like the DSP (0.1 * 1000^rate).
    if (id == "flutterRate")
    {
        const float hz = 0.1f * std::pow(1000.0f, value);
        return withUnit(fixed(hz, hz < 10.0f ? 2 : 1), "Hz");
    }

    if (id == "tapeInGain")
        return withUnit(fixed(value, 1), "dB");

    // The tape output's neutral point is +15 dB (the stage compensates its
    // own level loss there), so the display is relative to that null.
    if (id == "tapeOutGain")
        return withUnit(fixed(value - 15.0f, 1), "dB");

    if (id == "compLink" || id == "compMix"
        || id == "fxIrMix" || id == "tapeMix")
        return fixed(value, 0);

    if (id.startsWith("compOutput") || id.startsWith("compRatio")
        || id == "fxIrLevel" || id == "tapeAmount")
        return fixed(value, 1);

    if (id == "tapeBias" || id == "tapeSaturation" || id == "tapeDrive")
        return fixed(value, 2);

    if (isEnvelopeId(id)
        && (id.endsWith("Attack") || id.endsWith("Decay")
            || id.endsWith("Release")))
        return formatEnvelopeTime(value);

    if (isEnvelopeId(id) && id.endsWith("Sustain"))
        return fixed(value, 0);

    const int decimals = range.interval >= 1.0f ? 0
                       : (range.end >= 1000.0f ? 1 : 3);

    return fixed(value, decimals);
}

inline float parseValue(const juce::String& id, const juce::String& text,
                        const juce::NormalisableRange<float>& range)
{
    const float value = (float) text.getDoubleValue();

    auto clamp = [&range](float v)
    {
        return juce::jlimit(range.start, range.end, v);
    };

    if (id == "tuning")
        return clamp(value / 12.0f);

    if (id == "noiseTilt")
        return clamp(range.convertFrom0to1(
            juce::jlimit(0.0f, 1.0f, value / 100.0f)));

    if (id == "auxOscLevel")
        return clamp(value / 100.0f);

    if (id == "resonance" || id == "spread"
        || id == "filterEnvAmount" || id == "velocityToCutoff"
        || id == "velocityToAmp" || id == "keytrack" || id == "pan")
        return clamp(value / 100.0f);

    if (id == "ampVolume")
        return clamp(std::pow(10.0f, value / 20.0f));

    if (id == "drive")
        return clamp(value / 0.18f);

    if (id == "flutterRate")
        return clamp(std::log(juce::jmax(0.1f, value) / 0.1f)
                     / std::log(1000.0f));

    if (id == "lfoDelay" || id == "lfoFade" || id == "lfoFadeOut"
        || id == "lfo2Delay" || id == "lfo2Fade" || id == "lfo2FadeOut"
        || id == "lfo3Delay" || id == "lfo3Fade" || id == "lfo3FadeOut"
        || id == "glideTime")
        return clamp(value / 1000.0f);

    if (id == "tapeOutGain")
        return clamp(value + 15.0f);

    if (isEnvelopeId(id)
        && (id.endsWith("Attack") || id.endsWith("Decay")
            || id.endsWith("Release")))
    {
        const auto trimmed = text.trim();
        const auto lower = trimmed.toLowerCase();

        if (lower.endsWith("ms"))
            return clamp(trimmed.dropLastCharacters(2).getDoubleValue()
                         / 1000.0f);

        if (lower.endsWith("s"))
            return clamp(trimmed.dropLastCharacters(1).getDoubleValue());

        return clamp(trimmed.getDoubleValue());
    }

    return clamp(value);
}

// AudioParameterFloat whose text is formatted for the host (parameter list,
// automation lanes) with the same rules as the editor.
class PolyFloatParameter : public juce::AudioParameterFloat
{
public:
    PolyFloatParameter(const juce::ParameterID& parameterID,
                       const juce::String& parameterName,
                       juce::NormalisableRange<float> normalisableRange,
                       float defaultValue,
                       const juce::AudioParameterFloatAttributes& attributes = {})
        : juce::AudioParameterFloat(parameterID, parameterName,
                                    std::move(normalisableRange),
                                    defaultValue, attributes)
    {
    }

    // AudioParameterFloat passes and expects normalised values here.
    juce::String getText(float normalisedValue, int) const override
    {
        const auto& range = getNormalisableRange();
        return formatValue(getParameterID(), range.convertFrom0to1(normalisedValue),
                           range);
    }

    float getValueForText(const juce::String& text) const override
    {
        const auto& range = getNormalisableRange();
        return range.convertTo0to1(
            parseValue(getParameterID(), text, range));
    }
};

} // namespace polyparam
