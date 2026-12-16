#pragma once

#include "core/ModelCatalog.h"

// Final values for one render block. The processor resolves envelopes, LFOs
// and the mod matrix before handing these to the engine, so an engine never
// needs to know about modulation source or destination ids.
struct OscParameters
{
    float pitchSemis = 60.0f;   // final note including glide, tuning, unison
    float timbre = 0.5f;        // 0..1
    float color = 0.0f;         // 0..1 (Braids)
    float harmonics = 0.5f;     // 0..1 (Plaits)
    float morph = 0.5f;         // 0..1 (Plaits)
    bool gate = false;
    // Plaits-specific input shaping (see PlaitsEngine::renderBlock).
    float fmSignal = 0.0f;          // -1..1 FM modulation signal
    float decay = 0.5f;             // 0..1 internal decay time
    float lpgColour = 1.0f;         // 0..1 LPG brightness (1 = transparent)
    float level = 1.0f;             // 0..1 level/accent input
    float fmAmount = 0.0f;          // -1..1 FM attenuverter
    float timbreAmount = 0.0f;      // -1..1 timbre attenuverter
    float morphAmount = 0.0f;       // -1..1 morph attenuverter
};

enum class OscTrigger
{
    Fresh,  // clear the engine state and start cleanly
    Gate,   // keep the running engine alive and send a rising gate edge
    Mod     // a modulation-driven retrigger
};

class OscillatorEngine
{
public:
    virtual ~OscillatorEngine() = default;

    virtual OscFamily family() const noexcept = 0;
    virtual double sampleRate() const noexcept = 0;
    virtual int blockSize() const noexcept = 0;
    virtual int modelCount() const noexcept = 0;

    // Clears all DSP state and selects the initial model.
    virtual void reset() = 0;

    virtual void setModel(int familyModel) = 0;
    virtual void setParameters(const OscParameters& parameters) = 0;

    // Starts or retriggers the oscillator.
    virtual void trigger(OscTrigger mode) = 0;

    // Renders exactly blockSize() samples at sampleRate() into out, -1..1.
    virtual void renderBlock(float* out) = 0;
};
