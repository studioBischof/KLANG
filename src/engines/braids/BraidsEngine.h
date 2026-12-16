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

    void renderBlock(float* out) override
    {
        osc.Render(syncBuffer, braidsBuffer, kBlock);
        convertInt16BlockToFloat(braidsBuffer, out);
    }

private:
    static float clamp01(float value) noexcept
    {
        return value < 0.0f ? 0.0f : (value > 1.0f ? 1.0f : value);
    }

    void applyShape()
    {
        osc.set_shape((braids::MacroOscillatorShape) shape);
    }

    braids::MacroOscillator osc;
    int16_t braidsBuffer[kBlock] {};
    uint8_t syncBuffer[kBlock] {};

    int shape = 0;
    OscParameters parameters;
    int lastPitch = -1;
    float lastTimbre = -1.0f;
    float lastColor = -1.0f;
};
