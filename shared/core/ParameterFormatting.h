#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include <cmath>

// Shared value formatting for the plugin UI and for the host's parameter
// list. One parameter shows the same text in the editor, in the DAW
// automation lane and in host automation envelopes.
//
// Rules (docs/value-display-concept.md):
//  - no percent signs or percent scaling: unitless parameters use raw
//    normalised numbers (0.000 .. 1.000 or -1.000 .. +1.000)
//  - physical units where meaningful: dB, Hz/kHz, ms/s, st/ct, :1
//  - decimal places derive from the finest step reachable in fine mode
//    (the parameter interval mapped into display units)
//  - bipolar values (dB, st, ct, normalised +-1) carry a '+' for positives;
//    zero never carries a sign
namespace polyparam
{

inline bool isEnvelopeId(const juce::String& id)
{
    return id.startsWith("filter") || id.startsWith("amp")
        || id.startsWith("aux");
}

inline bool isEnvelopeTimeId(const juce::String& id)
{
    return isEnvelopeId(id)
        && (id.endsWith("Attack") || id.endsWith("Decay")
            || id.endsWith("Release"));
}

inline bool isTimeId(const juce::String& id)
{
    if (isEnvelopeTimeId(id))
        return true;

    return id == "irPreDelay" || id.startsWith("compAttack")
        || id.startsWith("compRelease") || id == "lfoDelay"
        || id == "lfoFade" || id == "lfoFadeOut" || id == "lfo2Delay"
        || id == "lfo2Fade" || id == "lfo2FadeOut" || id == "lfo3Delay"
        || id == "lfo3Fade" || id == "lfo3FadeOut" || id == "glideTime";
}

inline bool isNormalisedUnipolarId(const juce::String& id)
{
    if (id == "color" || id == "noiseLevel" || id == "noiseTilt"
        || id == "auxOscLevel" || id == "resonance" || id == "spread"
        || id == "filterSustain" || id == "ampSustain" || id == "auxSustain"
        || id == "envAmpTrig" || id == "envFilterTrig" || id == "envAuxTrig"
        || id == "lfoRound" || id == "lfo2Round" || id == "lfo3Round"
        || id == "irMix" || id == "tapeDrive" || id == "tapeSaturation"
        || id == "tapeBias" || id == "wowDepth" || id == "flutterDepth"
        || id == "wowVariance" || id == "wowDrift"
        || id == "oscTriggerGate" || id == "plaitsDecay"
        || id == "plaitsLpgColour" || id == "plaitsLevel")
        return true;

    return id.startsWith("seqStep") && ! id.startsWith("seqStepOn");
}

inline bool isNormalisedBipolarId(const juce::String& id)
{
    if (id == "harmonics" || id == "timbre" || id == "morph"
        || id == "oscFm" || id == "plaitsFmAmount"
        || id == "plaitsTimbreAmount" || id == "plaitsMorphAmount"
        || id == "keytrack" || id == "filterEnvAmount"
        || id == "velocityToCutoff" || id == "velocityToAmp"
        || id == "envAmpStrength" || id == "envFilterStrength"
        || id == "envAuxStrength" || id == "seqNotes" || id == "seqPitch"
        || id == "lfoCurve" || id == "lfo2Curve" || id == "lfo3Curve"
        || id == "lfoAmount" || id == "lfoToAmp" || id == "lfo2Amount"
        || id == "lfo2ToAmp" || id == "lfo3Amount" || id == "lfo3ToAmp"
        || id == "pan")
        return true;

    return id.startsWith("mod") && id.endsWith("Amount");
}

inline bool isDecibelId(const juce::String& id)
{
    return id == "oscTrim" || id == "drive" || id == "gain"
        || id == "ampVolume" || id == "sumVolume" || id == "tapeInGain"
        || id == "tapeOutGain" || id.startsWith("compThr")
        || id.startsWith("compMakeup");
}

inline bool isHertzId(const juce::String& id)
{
    return id == "cutoff" || id == "irLowCut" || id == "lfoRate"
        || id == "lfo2Rate" || id == "lfo3Rate" || id == "wowRate"
        || id == "seqRate";
}

inline bool isIntegerId(const juce::String& id)
{
    return id == "voiceCount" || id == "unison" || id == "seqRange";
}

inline int decimalsForStep(float step)
{
    if (! (step > 0.0f) || ! std::isfinite(step))
        return 3;

    const float logStep = -std::log10(step);
    const int decimals = (int) std::ceil(logStep - 1.0e-5f);
    return juce::jlimit(0, 3, decimals);
}

inline juce::String fixed(float value, int decimals, bool forcePlus = false)
{
    const double scale = std::pow(10.0, (double) juce::jmax(0, decimals));
    const double rounded = std::round((double) value * scale) / scale;

    if (std::abs(rounded) < 0.5 / scale)
    {
        if (decimals <= 0)
            return "0";

        return juce::String(0.0, decimals);
    }

    juce::String text;
    const bool positive = rounded > 0.0;

    if (forcePlus && positive)
        text += "+";

    if (decimals <= 0)
        text += juce::String((int) std::llround(rounded));
    else
        text += juce::String(rounded, decimals);

    return text;
}

inline juce::String withUnit(juce::String text, const char* unit)
{
    if (unit != nullptr && *unit != 0)
        text += juce::String(" ") + unit;

    return text;
}

inline juce::String formatEnvelopeTime(float seconds)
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
}

inline juce::String formatShortTime(float seconds, int decimals)
{
    const float clamped = juce::jmax(0.0f, seconds);

    if (clamped < 1.0f)
        return withUnit(fixed(clamped * 1000.0f, 0), "ms");

    return withUnit(fixed(clamped, decimals), "s");
}

inline juce::String formatFrequency(float hz)
{
    if (std::abs(hz) >= 999.5f)
        return withUnit(fixed(hz / 1000.0f, 2), "kHz");

    return withUnit(fixed(hz, 0), "Hz");
}

inline juce::String formatValue(const juce::String& id, float value,
                                const juce::NormalisableRange<float>& range)
{
    const float span = juce::jmax(1.0e-9f, range.end - range.start);
    const float interval = range.interval;

    if (isIntegerId(id))
        return juce::String(juce::roundToInt(value));

    if (isEnvelopeTimeId(id))
        return formatEnvelopeTime(value);

    if (id == "tuning")
        return withUnit(fixed(value * 12.0f, 0, true), "st");

    if (id == "fineTuning")
        return withUnit(fixed(value, 0, true), "ct");

    if (id == "bendRange")
        return withUnit(fixed(value, 0), "st");

    if (id == "detune")
        return withUnit(fixed(value, decimalsForStep(interval), false), "ct");

    if (id == "drive")
    {
        // 0..100 maps to 0..18 dB in 0.18 dB steps: two decimals keep every
        // detented step visible.
        return withUnit(fixed(value * 0.18f, 2, true), "dB");
    }

    if (id == "ampVolume" || id == "sumVolume")
    {
        const float db = 20.0f * std::log10(juce::jmax(0.001f, value));
        return withUnit(fixed(db, 2, true), "dB");
    }

    if (id == "tapeInGain")
        return withUnit(fixed(value, decimalsForStep(interval), true), "dB");

    if (id == "tapeOutGain")
        return withUnit(fixed(value - 15.0f,
                              decimalsForStep(interval), true), "dB");

    if (isDecibelId(id))
        return withUnit(fixed(value, decimalsForStep(interval), true), "dB");

    if (id == "cutoff" || id == "irLowCut")
        return formatFrequency(value);

    if (id == "lfoRate" || id == "lfo2Rate" || id == "lfo3Rate")
        return withUnit(fixed(value, decimalsForStep(interval)), "Hz");

    if (id == "wowRate" || id == "seqRate")
        return withUnit(fixed(value, decimalsForStep(interval)), "Hz");

    if (id == "flutterRate")
    {
        const float hz = 0.1f * std::pow(1000.0f, value);
        return withUnit(fixed(hz, hz < 10.0f ? 2 : 1), "Hz");
    }

    if (id == "lfoDelay" || id == "lfoFade" || id == "lfoFadeOut"
        || id == "lfo2Delay" || id == "lfo2Fade" || id == "lfo2FadeOut"
        || id == "lfo3Delay" || id == "lfo3Fade" || id == "lfo3FadeOut")
        return formatShortTime(value, decimalsForStep(interval));

    if (id == "glideTime")
        return formatShortTime(value, decimalsForStep(interval));

    if (id == "irPreDelay")
        return withUnit(fixed(value, decimalsForStep(interval)), "ms");

    if (id.startsWith("compAttack") || id.startsWith("compRelease"))
        return withUnit(fixed(value, decimalsForStep(interval)), "ms");

    if (id.startsWith("compRatio"))
        return fixed(value, decimalsForStep(interval)) + ":1";

    if (isNormalisedUnipolarId(id))
    {
        const float norm = range.convertTo0to1(value);
        const int decimals = decimalsForStep(interval / span);
        return fixed(norm, decimals);
    }

    if (isNormalisedBipolarId(id))
    {
        const float norm = range.convertTo0to1(value) * 2.0f - 1.0f;
        const int decimals = decimalsForStep(interval / span * 2.0f);
        return fixed(norm, decimals, true);
    }

    // Unknown/legacy float parameter: raw value, resolution from interval.
    return fixed(value, decimalsForStep(interval));
}

// Editor centre readouts for COARSE / FINE / BEND drop the unit when the
// compact display is used; the host and drag labels keep it.
inline juce::String formatValueCompact(const juce::String& id, float value,
                                       const juce::NormalisableRange<float>& range)
{
    auto text = formatValue(id, value, range);

    if (id == "tuning" || id == "bendRange")
    {
        if (text.endsWith(" st"))
            text = text.dropLastCharacters(3);
    }
    else if (id == "fineTuning")
    {
        if (text.endsWith(" ct"))
            text = text.dropLastCharacters(3);
    }

    return text;
}

inline float parseValue(const juce::String& id, const juce::String& text,
                        const juce::NormalisableRange<float>& range)
{
    const auto trimmed = text.trim();
    const auto lower = trimmed.toLowerCase();
    const float numeric = (float) trimmed.getDoubleValue();

    auto clamp = [&range](float v)
    {
        return juce::jlimit(range.start, range.end, v);
    };

    if (isIntegerId(id))
        return clamp((float) juce::roundToInt(numeric));

    if (isEnvelopeTimeId(id))
    {
        if (lower.endsWith("ms"))
            return clamp(trimmed.dropLastCharacters(2).getDoubleValue()
                         / 1000.0);

        if (lower.endsWith("s"))
            return clamp(trimmed.dropLastCharacters(1).getDoubleValue());

        return clamp(numeric);
    }

    if (id == "tuning")
        return clamp(numeric / 12.0f);

    if (id == "detune" || id == "fineTuning" || id == "bendRange")
        return clamp(numeric);

    if (id == "drive")
        return clamp(numeric / 0.18f);

    if (id == "ampVolume" || id == "sumVolume")
        return clamp(std::pow(10.0f, numeric / 20.0f));

    if (id == "tapeOutGain")
        return clamp(numeric + 15.0f);

    if (isDecibelId(id))
        return clamp(numeric);

    if (id == "cutoff" || id == "irLowCut")
    {
        if (lower.contains("khz") || lower.endsWith("k"))
            return clamp(numeric * 1000.0f);

        return clamp(numeric);
    }

    if (id == "flutterRate")
        return clamp(std::log(juce::jmax(0.1f, numeric) / 0.1f)
                     / std::log(1000.0f));

    if (id == "lfoDelay" || id == "lfoFade" || id == "lfoFadeOut"
        || id == "lfo2Delay" || id == "lfo2Fade" || id == "lfo2FadeOut"
        || id == "lfo3Delay" || id == "lfo3Fade" || id == "lfo3FadeOut"
        || id == "glideTime")
    {
        if (lower.endsWith("ms"))
            return clamp(trimmed.dropLastCharacters(2).getDoubleValue()
                         / 1000.0);

        if (lower.endsWith("s"))
            return clamp(trimmed.dropLastCharacters(1).getDoubleValue());

        // Legacy unitless input was milliseconds.
        return clamp(numeric / 1000.0f);
    }

    if (isNormalisedUnipolarId(id))
        return clamp(range.convertFrom0to1(
            juce::jlimit(0.0f, 1.0f, numeric)));

    if (isNormalisedBipolarId(id))
        return clamp(range.convertFrom0to1(
            juce::jlimit(0.0f, 1.0f, (numeric + 1.0f) * 0.5f)));

    return clamp(numeric);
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
