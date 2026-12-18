#pragma once

#include <cmath>
#include <cstring>

#include "braids/macro_oscillator.h"
#include "engines/OscillatorEngine.h"

class BraidsEngine final : public OscillatorEngine
{
public:
    static constexpr int kBlock = 24;
    static constexpr double kSampleRate = 96000.0;

    BraidsEngine() { reset(); }

    OscFamily family() const noexcept override { return OscFamily::Braids; }
    double sampleRate() const noexcept override { return kSampleRate; }
    int blockSize() const noexcept override { return kBlock; }
    int modelCount() const noexcept override { return modelcatalog::braidsCount; }

    void reset() override
    {
        // Braids' Init() does not clear every internal buffer.
        std::memset(&osc, 0, sizeof(osc));
        osc.Init();
        shape = 0;
        parameters = {};
        lastPitch = -1;
        lastTimbre = -1.0f;
        lastColor = -1.0f;
        applyShape();
        osc.set_internal_spread(0.0f, 0.0f, 0.0f);
    }

    void setModel(int familyModel) override
    {
        const int clamped = familyModel < 0 ? 0
                                            : (familyModel >= modelCount() ? modelCount() - 1
                                                                           : familyModel);

        if (clamped != shape)
        {
            shape = clamped;
            applyShape();
        }
    }

    void setParameters(const OscParameters& next) override
    {
        parameters = next;
        osc.set_internal_spread(clampRange(parameters.internalDetuneCents, 0.0f, 100.0f),
                                clampRange(parameters.internalPanSpread, 0.0f, 1.0f),
                                clampRange(parameters.panCenter, -1.0f, 1.0f));

        const int pitch = (int) std::lround(
            std::fmax(0.0f, std::fmin(16383.0f, parameters.pitchSemis * 128.0f)));

        if (pitch != lastPitch)
        {
            lastPitch = pitch;
            osc.set_pitch((int16_t) pitch);
        }

        if (parameters.timbre != lastTimbre || parameters.color != lastColor)
        {
            lastTimbre = parameters.timbre;
            lastColor = parameters.color;

            const auto toInt16 = [](float value)
            {
                return (int16_t) std::lround(clamp01(value) * 32767.0f);
            };

            osc.set_parameters(toInt16(parameters.timbre), toInt16(parameters.color));
        }
    }

    void trigger(OscTrigger mode) override
    {
        // Physical/percussive Braids shapes (PLUK … SNAR) need the exciter
        // strike on every note-on. Free-running phase mode must not suppress
        // it; otherwise DRUM, KICK, SNARE and their siblings only sound on the
        // first voice/model switch and stay silent on later notes.
        constexpr int firstStruckShape =
            (int) braids::MACRO_OSC_SHAPE_PLUCKED;
        constexpr int lastStruckShape =
            (int) braids::MACRO_OSC_SHAPE_SNARE;
        const bool struckShape =
            shape >= firstStruckShape && shape <= lastStruckShape;

        if (mode != OscTrigger::Gate || struckShape)
            osc.Strike();
    }

    bool hasInternalStereoSources() const noexcept override
    {
        switch (shape)
        {
        case braids::MACRO_OSC_SHAPE_TRIPLE_SAW:
        case braids::MACRO_OSC_SHAPE_TRIPLE_SQUARE:
        case braids::MACRO_OSC_SHAPE_TRIPLE_TRIANGLE:
        case braids::MACRO_OSC_SHAPE_TRIPLE_SINE:
        case braids::MACRO_OSC_SHAPE_BUZZ:
        case braids::MACRO_OSC_SHAPE_WAVE_PARAPHONIC:
            return true;
        default:
            return false;
        }
    }

    void renderBlock(float* out) override
    {
        osc.Render(syncBuffer, braidsBuffer, kBlock);
        convertInt16BlockToFloat(braidsBuffer, out);
    }

    void renderBlockStereo(float* outLeft, float* outRight) override
    {
        if (! hasInternalStereoSources())
        {
            renderBlock(outLeft);
            std::memcpy(outRight, outLeft, sizeof(float) * kBlock);
            return;
        }

        osc.RenderStereo(syncBuffer, braidsBufferLeft, braidsBufferRight,
                         kBlock);
        convertInt16BlockToFloat(braidsBufferLeft, outLeft);
        convertInt16BlockToFloat(braidsBufferRight, outRight);
    }

private:
    static float clamp01(float value) noexcept
    {
        return value < 0.0f ? 0.0f : (value > 1.0f ? 1.0f : value);
    }

    static float clampRange(float value, float lo, float hi) noexcept
    {
        return value < lo ? lo : (value > hi ? hi : value);
    }

    void applyShape()
    {
        osc.set_shape((braids::MacroOscillatorShape) shape);
    }

    braids::MacroOscillator osc;
    int16_t braidsBuffer[kBlock] {};
    int16_t braidsBufferLeft[kBlock] {};
    int16_t braidsBufferRight[kBlock] {};
    uint8_t syncBuffer[kBlock] {};

    int shape = 0;
    OscParameters parameters;
    int lastPitch = -1;
    float lastTimbre = -1.0f;
    float lastColor = -1.0f;
};
