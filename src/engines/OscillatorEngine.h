#pragma once

#include <emmintrin.h>

#include <cstring>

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
    // Internal multi-voice spread (supported Braids/Plaits models only).
    float internalDetuneCents = 0.0f;
    float internalPanSpread = 0.0f;
    float panCenter = 0.0f;         // synth-voice pan applied inside the engine
    // Plaits AUX OSC blend (0..1). 0 = main output only (default), 0.5 =
    // main + AUX at native post-processed level, 1 = AUX output only.
    float auxOscLevel = 0.0f;
};

enum class OscTrigger
{
    Fresh,  // clear the engine state and start cleanly
    Gate,   // keep the running engine alive and send a rising gate edge
    Mod     // a modulation-driven retrigger
};

// Converts an engine block of 24 signed 16-bit samples to float in -1..1.
// Multiplication by the exact power-of-two reciprocal is bit-identical to
// dividing by 32768.0f.
inline void convertInt16BlockToFloat(const int16_t* src, float* dst) noexcept
{
    const __m128 scale = _mm_set1_ps(1.0f / 32768.0f);

    for (int i = 0; i < 24; i += 8)
    {
        const __m128i x =
            _mm_loadu_si128(reinterpret_cast<const __m128i*>(src + i));
        const __m128i lo =
            _mm_srai_epi32(_mm_unpacklo_epi16(x, x), 16);
        const __m128i hi =
            _mm_srai_epi32(_mm_unpackhi_epi16(x, x), 16);

        _mm_storeu_ps(dst + i, _mm_mul_ps(_mm_cvtepi32_ps(lo), scale));
        _mm_storeu_ps(dst + i + 4, _mm_mul_ps(_mm_cvtepi32_ps(hi), scale));
    }
}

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

    // True when the current model has independent internal sources that are
    // spread across stereo by the engine (Pan Spread / Detune on those
    // sources) and therefore needs renderBlockStereo().
    virtual bool hasInternalStereoSources() const noexcept { return false; }

    // True when the model itself carries a fixed stereo image (for example
    // Plaits String Machine or the stereo-capable Plaits Palette engines).
    // Such models always render stereo, without waiting for Pan Spread > 0.
    virtual bool hasNativeStereoOutput() const noexcept { return false; }

    // Stereo variant for engines with internal spreadable sources. Mono
    // engines simply duplicate the mono block.
    virtual void renderBlockStereo(float* outLeft, float* outRight)
    {
        renderBlock(outLeft);
        if (outRight != nullptr)
            std::memcpy(outRight, outLeft,
                        sizeof(float) * (size_t) blockSize());
    }
};
