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
        // linear final mix: Chords (4) and Swarm (8), plus models with a
        // native stereo image (String Machine and stereo Palette engines).
        return model == 6 || model == 8 || hasNativeStereoOutput();
    }

    bool hasNativeStereoOutput() const noexcept override
    {
        return modelcatalog::isNativeStereoModel(
            modelcatalog::globalIndex(OscFamily::Plaits, model));
    }

    void renderBlock(float* out) override
    {
        renderFrames();

        int16_t raw[kBlock];

        for (int i = 0; i < kBlock; ++i)
            raw[i] = frames[i].out;

        convertInt16BlockToFloat(raw, out);

        if (auxOscMixingActive())
        {
            int16_t rawAux[kBlock];
            float auxOut[kBlock];

            for (int i = 0; i < kBlock; ++i)
                rawAux[i] = frames[i].aux;

            convertInt16BlockToFloat(rawAux, auxOut);

            // 0..0.5 fades AUX in while the main output stays at full level;
            // 0.5..1 fades the main output out while AUX stays at full level.
            // 0 = main only (default), 0.5 = both at native level, 1 = AUX only.
            const float t = clamp01(parameters.auxOscLevel);
            const float mainGain = t <= 0.5f ? 1.0f : 2.0f - 2.0f * t;
            const float auxGain = t <= 0.5f ? 2.0f * t : 1.0f;

            for (int i = 0; i < kBlock; ++i)
                out[i] = out[i] * mainGain + auxOut[i] * auxGain;
        }

        applyModelGain(out, nullptr);
    }

    void renderBlockStereo(float* outLeft, float* outRight) override
    {
        const bool nativeStereo = hasNativeStereoOutput();
        const bool internalSpread = usesInternalStereoSpread();

        if (! nativeStereo && ! internalSpread)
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

        // Native-stereo models carry their own L/R image but do not know the
        // outer synth-voice pan. Apply the same equal-power balance the mono
        // path applies per voice (existing Chords/Swarm pan inside the engine).
        if (nativeStereo)
        {
            const float pan = clampBipolar(parameters.panCenter);
            const float leftGain = std::sqrt(0.5f * (1.0f - pan));
            const float rightGain = std::sqrt(0.5f * (1.0f + pan));

            for (int i = 0; i < kBlock; ++i)
            {
                outLeft[i] *= leftGain;
                outRight[i] *= rightGain;
            }
        }

        applyModelGain(outLeft, outRight);
    }

private:
    bool usesInternalStereoSpread() const noexcept
    {
        // Chords (6) and Swarm (8) consume AUX as the right channel when the
        // internal pan spread is active; the free-running spread path still
        // needs renderBlockStereo() even at spread 0 for the processor layout.
        return (model == 6 || model == 8)
               && clamp01(parameters.internalPanSpread) > 1.0e-6f;
    }

    bool auxOscMixingActive() const noexcept
    {
        if (! modelcatalog::hasAuxOscillator(
                modelcatalog::globalIndex(OscFamily::Plaits, model)))
            return false;

        if (usesInternalStereoSpread())
            return false;

        return clamp01(parameters.auxOscLevel) > 1.0e-6f;
    }

    void renderFrames()
    {
        // Engine registry order in the vendored Plaits voice:
        //   0 = VirtualAnalogVCF, 1 = PhaseDistortion, 2..4 = SixOp banks A/B/C,
        //   5 = WaveTerrain, 6 = StringMachine, 7 = Chiptune,
        //   8 = VirtualAnalog, 9 = Waveshaping, 10 = FM, 11 = Grain,
        //   12 = Additive, 13 = Wavetable, 14 = Chord, 15 = Speech,
        //   16 = Swarm, 17 = Noise, 18 = Particle, 19 = String,
        //   20 = Modal, 21 = BassDrum, 22 = Snare, 23 = HiHat.
        // Family model order matches modelcatalog: 0..15 are the original
        // models (engines 8..23), 16..23 are the Plaits v1.2 orange bank
        // (engines 0..7).
        const bool percussive = isTriggeredModel(model);

        plaits::Patch patch {};
        patch.note = 0.0f;
        patch.harmonics = clamp01(parameters.harmonics);
        patch.timbre = clamp01(parameters.timbre);
        patch.morph = clamp01(parameters.morph);
        patch.frequency_modulation_amount = clampBipolar(parameters.fmAmount);
        patch.timbre_modulation_amount = clampBipolar(parameters.timbreAmount);
        patch.morph_modulation_amount = clampBipolar(parameters.morphAmount);
        patch.engine = engineIndexForModel(model);
        patch.decay = clamp01(parameters.decay);
        patch.lpg_colour = clamp01(parameters.lpgColour);
        patch.internal_detune_cents =
            clampRange(parameters.internalDetuneCents, 0.0f, 100.0f);
        patch.internal_pan_spread =
            clamp01(parameters.internalPanSpread);
        patch.pan_center = clampBipolar(parameters.panCenter);
        patch.internal_stereo =
            (model == 6 || model == 8) && patch.internal_pan_spread > 1.0e-6f;
        patch.aux_osc_level = clamp01(parameters.auxOscLevel);
        patch.native_stereo = hasNativeStereoOutput();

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
    // Per-model trigger semantics. Original tonal models free-run and are
    // shaped by KLANG's amplifier envelope; physical/percussive models and
    // engines that switch mode or need per-note articulation on a patched
    // TRIG get trigger_patched/level_patched in the Plaits voice.
    static constexpr bool kTriggeredModel[modelcatalog::plaitsCount] = {
        // Classic VA .. Particle (free-running tonal models 0..10)
        false, false, false, false, false, false, false, false, false, false,
        false,
        // String, Modal, Bass Drum, Snare, Hi-Hat
        true, true, true, true, true,
        // Plaits v1.2: VA + VCF, Phase Distortion, 6-Op FM A,B,C,
        // Wave Terrain, String Machine, Chiptune
        false, false, true, true, true, false, false, true,
        // Plaits Palette: Natural Speech, Glisson, GENDY, Scanned, Pulsar,
        // Loopback, Lockstep, Tapfield, Phase Weave, Sideband Bank,
        // Undertow, Reed Pipe, Phase Flock, Rulefield, Spectral Spiral,
        // Bytebeat, Diatonic Chord, Scale Stack, Wavetable Diatonic Chord,
        // Wavetable Scale Stack, Shakers, Brass, Helix, Skins, Circuit Zaps,
        // Metalwork, Analog Clap, Analog Percussion, Freshets Formant,
        // BubbleTime, ZxPhase48k, ZxPulse48k, Acid, Supersaw Chords.
        true, false, false, false, false, false, false, false, false, false,
        false, true, false, false, false, false, false, false, false, false,
        true, true, false, true, true, true, true, true, false, false,
        false, false, true, false,
        // Appended String (stereo) variant (reuses the String engine).
        true
    };

    static bool isTriggeredModel(int familyModel) noexcept
    {
        const int clamped = familyModel < 0 ? 0
                                            : (familyModel >= modelcatalog::plaitsCount
                                                   ? modelcatalog::plaitsCount - 1
                                                   : familyModel);
        return kTriggeredModel[clamped];
    }

    static int engineIndexForModel(int familyModel) noexcept
    {
        const int clamped = familyModel < 0 ? 0
                                            : (familyModel >= modelcatalog::plaitsCount
                                                   ? modelcatalog::plaitsCount - 1
                                                   : familyModel);

        if (clamped == 58)
            return 19; // String (stereo) reuses the stock String engine

        if (clamped >= 24)
            return clamped; // Plaits Palette engines: engines 24..57

        if (clamped >= 16)
            return clamped - 16; // Plaits v1.2 orange bank: engines 0..7

        return 8 + clamped; // original 16 models: engines 8..23
    }

    // Model order matches modelcatalog::plaitsCount / plaitsModelInfo():
    // Classic VA, Waveshaping, 2-Op FM, Formant, Harmonic, Wavetable, Chords,
    // Speech, Swarm, Noise, Particle, String, Modal, Bass Drum, Snare, Hi-Hat,
    // VA + VCF, Phase Distortion, 6-Op FM A/B/C, Wave Terrain, String Machine,
    // Chiptune.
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
        6.0f, 1.0f, 5.2f, 0.0f, 3.0f,
        // Plaits v1.2: VA + VCF / Phase Distortion / 6-Op FM A,B,C /
        // Wave Terrain / String Machine / Chiptune
        1.0f, 0.0f, 2.0f, 2.0f, 2.0f, 2.0f, 5.0f, 0.0f,
        // Plaits Palette engines (Rubato Labs, community):
        // Natural Speech, Glisson, GENDY, Scanned, Pulsar, Loopback, Lockstep,
        // Tapfield, Phase Weave, Sideband Bank, Undertow, Reed Pipe,
        // Phase Flock, Rulefield, Spectral Spiral, Bytebeat, Diatonic Chord,
        // Scale Stack, Wavetable Diatonic Chord, Wavetable Scale Stack,
        // Shakers, Brass, Helix, Skins, Circuit Zaps, Metalwork, Analog Clap,
        // Analog Percussion, Freshets Formant, BubbleTime, ZxPhase48k,
        // ZxPulse48k, Acid, Supersaw Chords.
        1.5f, 2.5f, 2.0f, 0.0f, 1.0f, 3.0f, 5.0f, 2.5f, 3.5f, 1.0f,
        0.0f, 4.0f, 5.0f, 1.0f, 1.5f, 1.0f, 1.5f, 2.5f, 0.0f, 0.0f,
        1.0f, 2.0f, 5.0f, 2.0f, 4.0f, 2.5f, 0.0f, 4.0f, 0.0f, 2.5f,
        2.0f, 0.0f, 4.0f, 5.0f,
        // String (stereo): initially the same trim as String; calibrated with
        // tools/osc_level_check.cpp.
        6.0f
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

    static float clampRange(float value, float lo, float hi) noexcept
    {
        return value < lo ? lo : (value > hi ? hi : value);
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
