#pragma once

#include <juce_dsp/juce_dsp.h>

/**
    2x oversampling for one mono filter lane.

    This is the polyphase IIR halfband from JUCE's dsp::Oversampling,
    unrolled into a per-sample form so it can wrap the per-sample voice
    filter. Up and down use the same allpass coefficients; the down path
    keeps the one-sample delay that the second branch needs.
*/
class FilterOversampler
{
public:
    static constexpr int maxStages = 16;

    void prepare()
    {
        auto structure = juce::dsp::FilterDesign<float>::
            designIIRLowpassHalfBandPolyphaseAllpassMethod (0.1f, -100.0f);

        numStages = 0;

        for (int i = 0; i < structure.directPath.size(); ++i)
            add (structure.directPath.getObjectPointer (i)->coefficients[0]);

        // The first delayed coefficient is the unit delay, not an allpass.
        for (int i = 1; i < structure.delayedPath.size(); ++i)
            add (structure.delayedPath.getObjectPointer (i)->coefficients[0]);

        jassert (numStages > 0 && numStages <= maxStages);

        directStages = numStages - numStages / 2;
        reset();
    }

    void reset() noexcept
    {
        for (auto& s : upState)
            s = 0.0f;

        for (auto& s : downState)
            s = 0.0f;

        downDelay = 0.0f;
    }

    // One input sample at the base rate -> two samples at twice the rate.
    inline void up (float x, float& even, float& odd) noexcept
    {
        float in = x;

        for (int i = 0; i < directStages; ++i)
        {
            const float a = coeffs[i];
            const float y = a * in + upState[i];
            upState[i] = in - a * y;
            in = y;
        }

        even = in;

        in = x;

        for (int i = directStages; i < numStages; ++i)
        {
            const float a = coeffs[i];
            const float y = a * in + upState[i];
            upState[i] = in - a * y;
            in = y;
        }

        odd = in;
    }

    // The two filtered samples at twice the rate -> one sample at the base rate.
    inline float down (float even, float odd) noexcept
    {
        float in = even;

        for (int i = 0; i < directStages; ++i)
        {
            const float a = coeffs[i];
            const float y = a * in + downState[i];
            downState[i] = in - a * y;
            in = y;
        }

        const float direct = in;

        in = odd;

        for (int i = directStages; i < numStages; ++i)
        {
            const float a = coeffs[i];
            const float y = a * in + downState[i];
            downState[i] = in - a * y;
            in = y;
        }

        const float out = 0.5f * (downDelay + direct);
        downDelay = in;
        return out;
    }

private:
    void add (float coefficient)
    {
        if (numStages < maxStages)
            coeffs[numStages++] = coefficient;
    }

    float coeffs[maxStages]{};
    float upState[maxStages]{};
    float downState[maxStages]{};
    float downDelay = 0.0f;
    int numStages = 0;
    int directStages = 0;
};
