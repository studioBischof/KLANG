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

    // The fixed 0.1 / -100 dB design yields six allpass stages, split three
    // and three between the two up/down branches. Unrolling those stages keeps
    // the per-sample path free of loop overhead.
    static constexpr int fastStages = 6;
    static constexpr int fastDirectStages = 3;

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
        if (directStages == fastDirectStages && numStages == fastStages)
        {
            float in = x;

            {
                const float a = coeffs[0];
                const float y = a * in + upState[0];
                upState[0] = in - a * y;
                in = y;
            }
            {
                const float a = coeffs[1];
                const float y = a * in + upState[1];
                upState[1] = in - a * y;
                in = y;
            }
            {
                const float a = coeffs[2];
                const float y = a * in + upState[2];
                upState[2] = in - a * y;
                in = y;
            }

            even = in;
            in = x;

            {
                const float a = coeffs[3];
                const float y = a * in + upState[3];
                upState[3] = in - a * y;
                in = y;
            }
            {
                const float a = coeffs[4];
                const float y = a * in + upState[4];
                upState[4] = in - a * y;
                in = y;
            }
            {
                const float a = coeffs[5];
                const float y = a * in + upState[5];
                upState[5] = in - a * y;
                in = y;
            }

            odd = in;
            return;
        }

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
        if (directStages == fastDirectStages && numStages == fastStages)
        {
            float in = even;

            {
                const float a = coeffs[0];
                const float y = a * in + downState[0];
                downState[0] = in - a * y;
                in = y;
            }
            {
                const float a = coeffs[1];
                const float y = a * in + downState[1];
                downState[1] = in - a * y;
                in = y;
            }
            {
                const float a = coeffs[2];
                const float y = a * in + downState[2];
                downState[2] = in - a * y;
                in = y;
            }

            const float direct = in;
            in = odd;

            {
                const float a = coeffs[3];
                const float y = a * in + downState[3];
                downState[3] = in - a * y;
                in = y;
            }
            {
                const float a = coeffs[4];
                const float y = a * in + downState[4];
                downState[4] = in - a * y;
                in = y;
            }
            {
                const float a = coeffs[5];
                const float y = a * in + downState[5];
                downState[5] = in - a * y;
                in = y;
            }

            const float out = 0.5f * (downDelay + direct);
            downDelay = in;
            return out;
        }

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
