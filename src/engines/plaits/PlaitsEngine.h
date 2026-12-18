#pragma once

#include <cmath>
#include <cstring>

#include "engines/OscillatorEngine.h"
#include "plaits/dsp/voice.h"

class PlaitsEngine final : public OscillatorEngine
{
public:
    static constexpr int kBlock = 24;
    static constexpr int kRamSize = 16384;
    static constexpr double kSampleRate = 47872.34;

    PlaitsEngine() { reset(); }

    OscFamily family() const noexcept override { return OscFamily::Plaits; }
    double sampleRate() const noexcept override { return kSampleRate; }
    int blockSize() const noexcept override { return kBlock; }
    int modelCount() const noexcept override { return modelcatalog::plaitsCount; }

    void reset() override
    {
        allocator.Init(ram, sizeof(ram));
        osc.Init(&allocator);
        model = 0;
        parameters = {};
        retriggerBlocks = 0;
        modelGainCurrent = modelGainTarget = gainForModel(model);
    }

    void setModel(int familyModel) override
    {
        model = familyModel < 0 ? 0
                                : (familyModel >= modelCount() ? modelCount() - 1
                                                               : familyModel);
        modelGainTarget = gainForModel(model);
    }

    void setParameters(const OscParameters& next) override { parameters = next; }

    void trigger(OscTrigger mode) override
    {
        if (mode == OscTrigger::Gate)
        {
            // Keep the running engine alive; flush the gate so it still sees a
            // rising edge for the new note.
            retriggerBlocks = 6;
        }
        else
        {
            osc.Init(&allocator);
            retriggerBlocks = 0;
        }
    }

    bool hasInternalStereoSources() const noexcept override
    {
        // Plaits models whose internal sources are independent until the
        // linear final mix: Chords (4) and Swarm (8).
        return model == 6 || model == 8;
    }

    void renderBlock(float* out) override
    {
        renderFrames();

        int16_t raw[kBlock];

        for (int i = 0; i < kBlock; ++i)
            raw[i] = frames[i].out;

        convertInt16BlockToFloat(raw, out);
        applyModelGain(out, nullptr);
    }

    void renderBlockStereo(float* outLeft, float* outRight) override
    {
        if (! hasInternalStereoSources())
        {
            renderBlock(outLeft);
            std::memcpy(outRight, outLeft, sizeof(float) * kBlock);
            return;
        }

        renderFrames();

        int16_t rawLeft[kBlock];
        int16_t rawRight[kBlock];

        for (int i = 0; i < kBlock; ++i)
        {
            rawLeft[i] = frames[i].out;
            rawRight[i] = frames[i].aux;
        }

        convertInt16BlockToFloat(rawLeft, outLeft);
        convertInt16BlockToFloat(rawRight, outRight);
        applyModelGain(outLeft, outRight);
    }

private:
    void renderFrames()
    {
        // Engine registry order in the vendored Plaits voice:
        //   8 = VirtualAnalog, 9 = Waveshaping, 10 = FM, 11 = Grain,
        //   12 = Additive, 13 = Wavetable, 14 = Chord, 15 = Speech,
        //   16 = Swarm, 17 = Noise, 18 = Particle, 19 = String,
        //   20 = Modal, 21 = BassDrum, 22 = Snare, 23 = HiHat.
        constexpr int kEngineBase = 8;
        const bool percussive = model >= 11; // string, modal, drum models

        plaits::Patch patch {};
        patch.note = 0.0f;
        patch.harmonics = clamp01(parameters.harmonics);
        patch.timbre = clamp01(parameters.timbre);
        patch.morph = clamp01(parameters.morph);
        patch.frequency_modulation_amount = clampBipolar(parameters.fmAmount);
        patch.timbre_modulation_amount = clampBipolar(parameters.timbreAmount);
        patch.morph_modulation_amount = clampBipolar(parameters.morphAmount);
        patch.engine = kEngineBase + model;
        patch.decay = clamp01(parameters.decay);
        patch.lpg_colour = clamp01(parameters.lpgColour);
        patch.internal_detune_cents =
            juce::jlimit(0.0f, 100.0f, parameters.internalDetuneCents);
        patch.internal_pan_spread =
            clamp01(parameters.internalPanSpread);
        patch.pan_center = clampBipolar(parameters.panCenter);
        patch.internal_stereo =
            hasInternalStereoSources() && patch.internal_pan_spread > 1.0e-6f;

        float trigger = parameters.gate ? 1.0f : 0.0f;

        if (retriggerBlocks > 0)
        {
            --retriggerBlocks;
            trigger = 0.0f;
        }

        plaits::Modulations modulations {};
        modulations.engine = 0.0f;
        modulations.note = parameters.pitchSemis;
        modulations.frequency = parameters.fmSignal * 60.0f;
        modulations.harmonics = 0.0f;
        modulations.timbre = 0.0f;
        modulations.morph = 0.0f;
        modulations.trigger = trigger;
        modulations.level = clamp01(parameters.level);
        modulations.frequency_patched = true;
        modulations.timbre_patched = false;
        modulations.morph_patched = false;

        // Tonal models run free and are shaped by the plugin envelopes. String,
        // modal and drum models get a gate so their exciters/one-shots fire.
        modulations.trigger_patched = percussive;
        modulations.level_patched = percussive;

        osc.Render(patch, modulations, frames, kBlock);
    }

    void applyModelGain(float* out, float* outRight)
    {
        // Per-model trim: lift models whose base level sits below the Braids
        // family. Ramp across the block so a model switch cannot step.
        const float gainStart = modelGainCurrent;
        if (gainStart == modelGainTarget)
        {
            for (int i = 0; i < kBlock; ++i)
            {
                out[i] *= gainStart;

                if (outRight != nullptr)
                    outRight[i] *= gainStart;
            }
        }
        else
        {
            const float step = (modelGainTarget - gainStart) / (float) kBlock;

            for (int i = 0; i < kBlock; ++i)
            {
                const float gain = gainStart + step * (float) (i + 1);
                out[i] *= gain;

                if (outRight != nullptr)
                    outRight[i] *= gain;
            }

            modelGainCurrent = modelGainTarget;
        }
    }
    // Model order matches modelcatalog::plaitsCount / plaitsModelInfo():
    // Classic VA, Waveshaping, 2-Op FM, Formant, Harmonic, Wavetable, Chords,
    // Speech, Swarm, Noise, Particle, String, Modal, Bass Drum, Snare, Hi-Hat.
    //
    // Measured with tools/osc_level_check.cpp. The Braids family sits around
    // -7 dBFS RMS; these trims lift the Plaits models towards a common base
    // level so the filter/amp drive does not have to compensate. Values are
    // capped so the measured peaks stay at or below full scale.
    static constexpr float kModelGainDb[modelcatalog::plaitsCount] = {
        // Classic VA / Waveshaping / 2-Op FM
        0.5f, 0.4f, 0.0f,
        // Formant / Harmonic / Wavetable / Chords / Speech
        3.1f, 1.9f, 4.8f, 2.0f, 3.9f,
        // Swarm / Noise / Particle
        0.0f, 0.0f, 0.6f,
        // String / Modal / Bass Drum / Snare / Hi-Hat
        6.0f, 1.0f, 5.2f, 0.0f, 3.0f
    };

    static float gainForModel(int index) noexcept
    {
        const int clamped = index < 0 ? 0
                                      : (index >= modelcatalog::plaitsCount
                                             ? modelcatalog::plaitsCount - 1
                                             : index);
        return std::pow(10.0f, kModelGainDb[clamped] * 0.05f);
    }

    static float clamp01(float value) noexcept
    {
        return value < 0.0f ? 0.0f : (value > 1.0f ? 1.0f : value);
    }

    static float clampBipolar(float value) noexcept
    {
        return value < -1.0f ? -1.0f : (value > 1.0f ? 1.0f : value);
    }

    plaits::Voice osc;
    stmlib::BufferAllocator allocator;
    alignas(16) char ram[kRamSize] {};
    plaits::Voice::Frame frames[kBlock] {};

    int model = 0;
    int retriggerBlocks = 0;
    float modelGainCurrent = 1.0f;
    float modelGainTarget = 1.0f;
    OscParameters parameters;
};
