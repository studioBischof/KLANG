#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_dsp/juce_dsp.h>

#include <sst/filters.h>
#include <sst/basic-blocks/modulators/ADSREnvelope.h>

#include "core/ModelCatalog.h"
#include "engines/OscillatorEngine.h"
#include "engines/braids/BraidsEngine.h"
#include "engines/plaits/PlaitsEngine.h"

#include "FilterOversampler.h"
#include "KlangMulticorePool.h"
#include "Mseg.h"
#include "MasterFx.h"

#include <array>
#include <atomic>
#include <cmath>
#include <cstring>
#include <memory>
#include <vector>

#if defined(KLANG_CLAP_PROTOTYPE) && KLANG_CLAP_PROTOTYPE
#include <clap-juce-extensions/clap-juce-extensions.h>
#endif

#include "EnvelopeDisplay.h"

// Short UI label for a mod-matrix source/destination entry (accepts either
// the full "Section/Name" choice string or the bare leaf). Long names are
// abbreviated so the Film slot titles never have to be condensed.
juce::String modSlotDisplayName(const juce::String& fullOrLeaf);

// Input response curves (Mod Matrix -> Input Curves page): velocity,
// aftertouch, mod wheel and pitch bend each get a transfer curve applied at
// the source before any matrix slot or fixed velocity/bend routing reads it.
namespace inputcurve
{
inline constexpr int sourceCount = 6;
inline constexpr int kVelocity = 0;
inline constexpr int kAftertouch = 1;
inline constexpr int kModWheel = 2;
inline constexpr int kPitchBend = 3;
inline constexpr int kExpression = 4;
inline constexpr int kFoot = 5;

// Display order of the source dropdown (alphabetical by label).
inline constexpr int kSourceDisplayOrder[sourceCount] = {
    kAftertouch, kExpression, kFoot, kModWheel, kPitchBend, kVelocity
};

inline constexpr const char* kShapeParamIds[sourceCount] = {
    "velocityCurveShape", "aftertouchCurveShape", "modWheelCurveShape",
    "pitchBendCurveShape", "expressionCurveShape", "footCurveShape"
};
inline constexpr const char* kAmountParamIds[sourceCount] = {
    "velocityCurveAmount", "aftertouchCurveAmount", "modWheelCurveAmount",
    "pitchBendCurveAmount", "expressionCurveAmount", "footCurveAmount"
};
inline constexpr const char* kStretchParamIds[sourceCount] = {
    "velocityCurveStretch", "aftertouchCurveStretch", "modWheelCurveStretch",
    "pitchBendCurveStretch", "expressionCurveStretch", "footCurveStretch"
};
inline constexpr const char* kSourceNames[sourceCount] = {
    "VELOCITY", "AFTERTOUCH", "MOD WHEEL", "PITCH BEND", "EXPRESSION",
    "FOOT"
};
// Toggle modes: 0 Linear, 1 Curve (continuous logarithmic <-> exponential,
// signed amount), 2 S-curve (amount magnitude 0..1).
inline constexpr const char* kShapeNames[3] = { "LINEAR", "CURVE", "S-CURVE" };
inline constexpr int kShapeCount = 3;

inline constexpr float kDefaultAmount = 0.6f;
// Full-scale exponent for EXP/LOG: p = kExponentBase ^ amount (1..4).
inline constexpr float kExponentBase = 4.0f;
// Steepness of the full S curve (normalised tanh sigmoid).
inline constexpr float kSigmoidSteepness = 4.0f;
// Horizontal stretch/compress range: k = kStretchBase ^ stretch (1/3..3).
inline constexpr float kStretchBase = 3.0f;

// Möbius horizontal warp: k = 1 (stretch 0) is the exact identity; k > 1
// shifts the curve to the right (stretch), k < 1 to the left (compress).
inline float warpInput(float x, float stretch) noexcept
{
    const float cx = juce::jlimit(0.0f, 1.0f, x);

    if (stretch == 0.0f || cx <= 0.0f || cx >= 1.0f)
        return cx;

    const float k =
        std::pow(kStretchBase, juce::jlimit(-1.0f, 1.0f, stretch));
    return cx / (cx + k * (1.0f - cx));
}

// Inverse of warpInput: the graph x position whose warped value is u.
inline float inverseWarpInput(float u, float stretch) noexcept
{
    const float cu = juce::jlimit(0.0f, 1.0f, u);

    if (stretch == 0.0f || cu <= 0.0f || cu >= 1.0f)
        return cu;

    const float k =
        std::pow(kStretchBase, juce::jlimit(-1.0f, 1.0f, stretch));
    return (cu * k) / (1.0f - cu + cu * k);
}

// Normalised S reference curve at full amount.
inline float sCurveBase(float x) noexcept
{
    const float cx = juce::jlimit(0.0f, 1.0f, x);
    const float k = kSigmoidSteepness;
    const float s = 0.5f
                    + 0.5f * std::tanh(k * (2.0f * cx - 1.0f))
                          / std::tanh(k);
    return juce::jlimit(0.0f, 1.0f, s);
}

// Shape indices: 0 Linear, 1 Curve (power, signed amount: negative =
// logarithmic/concave above the diagonal, positive = exponential/convex
// below it), 2 S-curve (uses |amount|).
// Input x is the magnitude 0..1; the caller restores the sign for bipolar
// sources (pitch bend), keeping the curve symmetric around the centre.
// Stretch (bipolar -1..1) warps the horizontal axis before the vertical
// shape is applied; LIN ignores both amount and stretch.
inline float shapeValue(float x, int shape, float amount,
                        float stretch = 0.0f) noexcept
{
    if (shape <= 0)
        return x;

    const float cx = juce::jlimit(0.0f, 1.0f, x);
    const float u = warpInput(cx, stretch);

    if (shape == 1)
    {
        const float a = juce::jlimit(-1.0f, 1.0f, amount);
        if (a == 0.0f)
            return u;

        return std::pow(u, std::pow(kExponentBase, a));
    }

    if (shape == 2)
    {
        // Signed amount: positive bends the S below the diagonal on the left
        // and above it on the right; negative flips it (above left, below
        // right) while keeping (0,0), (0.5,0.5) and (1,1) fixed.
        const float a = juce::jlimit(-1.0f, 1.0f, amount);
        if (std::abs(a) <= 0.0001f)
            return u;

        return u + (sCurveBase(u) - u) * a;
    }

    return u;
}

inline float apply(float value, int shape, float amount,
                   float stretch = 0.0f) noexcept
{
    if (shape <= 0)
        return value;

    const float mag = std::fabs(value);
    const float shaped = shapeValue(mag, shape, amount, stretch);
    return value < 0.0f ? -shaped : shaped;
}
} // namespace inputcurve

// Surge-style ADSR using the same envelope code as Surge XT's EGs.
class SurgeVoiceEnvelope
{
public:
    static constexpr int kBlockSize = 8;

    struct SRProvider
    {
        float samplerate = 48000.0f;

        float envelope_rate_linear_nowrap(float v) const noexcept
        {
            return std::exp2(-v) * (float)kBlockSize / samplerate;
        }
    };

    SurgeVoiceEnvelope() : env(&provider)
    {
        lastStage = (int) env.s_complete;
    }

    void setSampleRate(double sr)
    {
        provider.samplerate = (float)sr;
        env.onSampleRateChanged();
    }

    void setParameters(const juce::ADSR::Parameters& p)
    {
        params = p;
        updateNormTimes();
    }

    void setDigital(bool shouldBeDigital)
    {
        if (digital == shouldBeDigital)
            return;

        digital = shouldBeDigital;
        lastStage = (int) env.stage;
        stageStart = lastOutput;
    }

    // Surge shapes: 0 = curve up, 1 = linear, 2 = curve down.
    void setShapes(int attack, int decay, int release)
    {
        // Early-out: processBlock calls this for every voice of every
        // block; with unchanged choices the writes below would be no-ops.
        if (attackShape == attack && decayShape == decay
            && releaseShape == release)
            return;

        attackShape = juce::jlimit(0, 2, attack);
        decayShape = juce::jlimit(0, 2, decay);
        releaseShape = juce::jlimit(0, 2, release);
    }

    void setSlow(bool shouldBeSlow)
    {
        if (slow == shouldBeSlow)
            return;

        slow = shouldBeSlow;
        updateNormTimes();
    }

    void reset()
    {
        gate = false;
        lastOutput = 0.0f;
        stageStart = 0.0f;
        lastStage = (int) env.s_complete;
        env.immediatelySilence();
    }

    void noteOn()
    {
        gate = true;
        lastOutput = 0.0f;
        stageStart = 0.0f;
        lastStage = (int) env.s_attack;
        env.attackFrom(0.0f, attackNorm, attackShape, digital);
    }

    void noteOnFromCurrent()
    {
        const float start = juce::jlimit(0.0f, 1.0f, lastOutput);
        gate = true;
        lastOutput = start;
        stageStart = start;
        lastStage = (int) env.s_attack;
        env.attackFrom(start, attackNorm, attackShape, digital);
    }

    void noteOff() { gate = false; }

    float getNextSample()
    {
        env.process(attackNorm, decayNorm, params.sustain, releaseNorm,
                    attackShape, decayShape, releaseShape, gate);

        if (digital)
        {
            lastStage = (int) env.stage;
            lastOutput = env.output;
            stageStart = lastOutput;
            return lastOutput;
        }

        if (lastStage != (int) env.stage)
        {
            lastStage = (int) env.stage;
            stageStart = lastOutput;
        }

        // "Linear" keeps the native analog response. Curve up/down bend it
        // without changing the sustain level or the stage endpoints.
        const bool plain = attackShape == 1 && decayShape == 1 && releaseShape == 1;
        lastOutput = plain ? env.output : shapeAnalogOutput();
        return lastOutput;
    }

    bool isActive() const
    {
        return env.stage != env.s_complete && env.stage != env.s_eoc;
    }

    // True while the key/gate is still held (not only a release tail).
    bool isGateHeld() const noexcept { return gate; }

    float currentLevel() const noexcept { return lastOutput; }

    // Live display position for the envelope graph: stage index
    // (0 Attack, 1 Decay, 2 Sustain, 3 Release) and progress 0..1 inside
    // that stage. Returns false when the envelope is idle.
    bool getDisplayPosition(int& stageIndex, float& progress,
                            float& level) const noexcept
    {
        level = juce::jlimit(0.0f, 1.0f, lastOutput);

        const int stage = (int) env.stage;

        switch (stage)
        {
        case (int) env.s_attack:
            stageIndex = 0;
            progress = env.phase;
            break;

        case (int) env.s_decay:
        {
            stageIndex = 1;

            if (digital)
            {
                progress = env.phase;
            }
            else
            {
                // The analog decay has no linear phase; recover progress from
                // the raw envelope output exactly like shapeAnalogOutput().
                const float target =
                    juce::jlimit(0.0f, 1.0f, params.sustain);
                const float span = juce::jmax(1.0e-4f, stageStart - target);
                progress =
                    juce::jlimit(0.0f, 1.0f, (stageStart - env.output) / span);
            }
            break;
        }

        case (int) env.s_sustain:
            stageIndex = 2;
            progress = 0.5f;
            break;

        case (int) env.s_release:
        case (int) env.s_analog_residual_release:
            stageIndex = 3;
            progress = env.phase;
            break;

        default:
            return false;
        }

        progress = juce::jlimit(0.0f, 0.9999f, progress);
        return true;
    }

    // Full mutable-state comparison/copy used to share identical lockstep
    // envelope processing between unison voices. The embedded envelope keeps
    // pointing at this object's SRProvider after copyStateFrom().
    bool sameState(const SurgeVoiceEnvelope& o) const noexcept
    {
        if (params.attack != o.params.attack
            || params.decay != o.params.decay
            || params.sustain != o.params.sustain
            || params.release != o.params.release
            || attackNorm != o.attackNorm || decayNorm != o.decayNorm
            || releaseNorm != o.releaseNorm || attackShape != o.attackShape
            || decayShape != o.decayShape || releaseShape != o.releaseShape
            || digital != o.digital || slow != o.slow || gate != o.gate
            || lastOutput != o.lastOutput || stageStart != o.stageStart
            || lastStage != o.lastStage
            || provider.samplerate != o.provider.samplerate)
            return false;

        const auto& a = env;
        const auto& b = o.env;

        if (a.output != b.output || a.outputCubed != b.outputCubed
            || a.eoc_output != b.eoc_output || a.outBlock0 != b.outBlock0
            || a.current != b.current || a.eoc_countdown != b.eoc_countdown
            || a.stage != b.stage || a.isDigital != b.isDigital
            || a.phase != b.phase || a.start != b.start
            || a.v_c1 != b.v_c1 || a.v_c1_delayed != b.v_c1_delayed
            || a.discharge != b.discharge
            || a.coeff_offset != b.coeff_offset || a.rFrom != b.rFrom)
            return false;

        for (int i = 0; i < kBlockSize; ++i)
            if (a.outputCache[i] != b.outputCache[i]
                || a.outputCacheCubed[i] != b.outputCacheCubed[i])
                return false;

        return true;
    }

    void copyStateFrom(const SurgeVoiceEnvelope& o) noexcept
    {
        params = o.params;
        attackNorm = o.attackNorm;
        decayNorm = o.decayNorm;
        releaseNorm = o.releaseNorm;
        attackShape = o.attackShape;
        decayShape = o.decayShape;
        releaseShape = o.releaseShape;
        digital = o.digital;
        slow = o.slow;
        gate = o.gate;
        lastOutput = o.lastOutput;
        stageStart = o.stageStart;
        lastStage = o.lastStage;
        provider.samplerate = o.provider.samplerate;

        auto& a = env;
        const auto& b = o.env;

        a.output = b.output;
        a.outputCubed = b.outputCubed;
        a.eoc_output = b.eoc_output;
        a.outBlock0 = b.outBlock0;
        a.current = b.current;
        a.eoc_countdown = b.eoc_countdown;
        a.stage = b.stage;
        a.isDigital = b.isDigital;
        a.phase = b.phase;
        a.start = b.start;
        a.v_c1 = b.v_c1;
        a.v_c1_delayed = b.v_c1_delayed;
        a.discharge = b.discharge;
        a.coeff_offset = b.coeff_offset;
        a.rFrom = b.rFrom;

        for (int i = 0; i < kBlockSize; ++i)
        {
            a.outputCache[i] = b.outputCache[i];
            a.outputCacheCubed[i] = b.outputCacheCubed[i];
        }

        a.srProvider = &provider;
    }

private:
    static float shapedProgress(int shape, float progress, bool rising) noexcept
    {
        const float p = juce::jlimit(0.0f, 1.0f, progress);

        if (shape == 0)
            return rising ? std::sqrt(p) : 1.0f - std::sqrt(1.0f - p);

        if (shape == 2)
        {
            if (rising)
                return p * p * p;

            const float q = 1.0f - p;
            return 1.0f - q * q * q;
        }

        return p;
    }

    float shapeAnalogOutput()
    {
        const int stage = (int) env.stage;
        const float raw = juce::jlimit(0.0f, 1.0f, env.output);

        if (stage == (int) env.s_attack)
        {
            const float span = juce::jmax(1.0e-4f, 1.0f - stageStart);
            const float progress = juce::jlimit(0.0f, 1.0f,
                                                (raw - stageStart) / span);
            return juce::jlimit(0.0f, 1.0f,
                                stageStart + span * shapedProgress(
                                                          attackShape, progress, true));
        }

        if (stage == (int) env.s_decay)
        {
            const float target = juce::jlimit(0.0f, 1.0f, params.sustain);
            const float span = juce::jmax(1.0e-4f, stageStart - target);
            const float progress = juce::jlimit(0.0f, 1.0f,
                                                (stageStart - raw) / span);
            return stageStart + (target - stageStart)
                                    * shapedProgress(decayShape, progress, false);
        }

        if (stage == (int) env.s_release
            || stage == (int) env.s_analog_residual_release)
        {
            const float span = juce::jmax(1.0e-4f, stageStart);
            const float progress = juce::jlimit(0.0f, 1.0f,
                                                (stageStart - raw) / span);
            return stageStart * (1.0f - shapedProgress(
                                             releaseShape, progress, false));
        }

        return env.output;
    }

    void updateNormTimes()
    {
        attackNorm = normForSeconds(params.attack);
        decayNorm = normForSeconds(params.decay);
        releaseNorm = normForSeconds(params.release);
    }

    float normForSeconds(float seconds) const
    {
        const float l = std::log2(juce::jmax(1.0e-5f, seconds));

        // Fast maps a 32 s setting to 32 s; Slow maps the same knob
        // position into Surge's two-minute envelope range.
        return juce::jlimit(0.0f, 1.0f,
                            (l + 8.0f) / (slow ? 13.0f : 14.90689059561f));
    }

    SRProvider provider;
    sst::basic_blocks::modulators::ADSREnvelope<
        SRProvider, kBlockSize,
        sst::basic_blocks::modulators::TwoMinuteRange>
        env;
    juce::ADSR::Parameters params{};
    float attackNorm = 0.0f, decayNorm = 0.0f, releaseNorm = 0.0f;
    int attackShape = 1, decayShape = 1, releaseShape = 1;
    bool digital = true, slow = false, gate = false;
    float lastOutput = 0.0f, stageStart = 0.0f;
    int lastStage = 0;
};

class KlangMcp;

// Mod-matrix destination helpers shared with the editor.
// Choice index <-> stable destination id (sortedModDests), parameter id ->
// destination id for the Multi Edit drag targets, and a short label for chips.
int modDestIdForChoice(int choiceIndex);
int modDestChoiceIndexForId(int id);
int modSourceIdForChoice(int choiceIndex);
int modSourceChoiceIndexForId(int id);
void annotateModChoiceStableIds(juce::ValueTree& state);
int modDestIdForParameterId(const juce::String& parameterId);
juce::String modParamIdForDestId(int destId);
bool isDirectMultiParamId(const juce::String& parameterId);
int modDestIdForName(const juce::String& name);
juce::String modDestShortLabel(int destId);

class MacroSixAudioProcessor : public juce::AudioProcessor,
                               private juce::AsyncUpdater
#if defined(KLANG_CLAP_PROTOTYPE) && KLANG_CLAP_PROTOTYPE
    , public clap_juce_extensions::clap_juce_audio_processor_capabilities
#endif
{
public:
    MacroSixAudioProcessor();
    ~MacroSixAudioProcessor() override;

#if defined(KLANG_CLAP_PROTOTYPE) && KLANG_CLAP_PROTOTYPE
    bool supportsDirectEvent(uint16_t spaceId, uint16_t type) override;
    void handleDirectEvent(const clap_event_header_t* event, int sampleOffset) override;
    bool supportsOutboundEvents() override { return true; }
    void addOutboundEventsToQueue(const clap_output_events* outEvents,
                                  const juce::MidiBuffer& midiBuffer,
                                  int sampleOffset) override;
    bool supportsVoiceInfo() override { return true; }
    bool voiceInfoGet(clap_voice_info* info) override;
#endif

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "KLANG"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 2.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* stateData, int sizeInBytes) override;

    // Prepares an incoming state by filling in parameters that are missing in
    // older presets/states with their defaults.
    juce::ValueTree prepareState(const juce::ValueTree& state);

    // Host state / startup / Init loading: replaces the tree and clears the
    // undo history (a host project load starts a fresh history).
    void loadState(const juce::ValueTree& state);

    // User preset switch: applies the prepared state as one undoable action
    // and updates the existing parameter ValueTree in place so the undo
    // history survives the preset change and earlier parameter actions stay
    // valid. Preset metadata (preset/description/tutorial) is part of the
    // snapshot.
    void loadPresetState(const juce::ValueTree& state,
                         const juce::String& presetName,
                         const juce::String& actionName);

    // Applies a full state snapshot without clearing the undo history. Global
    // editor/theme properties stay at their current values.
    void applyStatePreservingUndoHistory(const juce::ValueTree& state);

    bool shouldSelectDefaultPreset() const noexcept
    {
        return defaultPresetLoaded && !hostStateRestored;
    }

    bool hasHostStateRestored() const noexcept { return hostStateRestored; }

    // --- Multi modulation targets -------------------------------------------
    // A matrix slot whose destination choice is "Multi" (stable dest id 84)
    // fans its source out to up to 16 destinations with individual depths.
    // The target list lives in the APVTS state tree (child MODMULTI), not in
    // host parameters; UI editing happens in the Multi Edit mode, remote
    // editing through MCP.
    static constexpr int kMultiDestId = 84;
    static constexpr int kMultiSlotCount = 12;
    static constexpr int kMultiMaxTargets = 16;
    struct MultiTarget
    {
        int dest = 0;
        float amount = 0.0f; // continuous: -100..+100; trigger: threshold 0..100
        // Non-empty for button/toggle targets (isTrigger) or direct parameter
        // targets (continuous, e.g. unison, filter mod amounts).
        juce::String paramId;
        bool isTrigger = true;
    };
    struct MultiSlot
    {
        int count = 0;
        std::array<MultiTarget, kMultiMaxTargets> targets{};
    };
    static constexpr int kMultiMaxTriggers =
        kMultiSlotCount * kMultiMaxTargets;
    void getMultiSlot(int slot, MultiSlot& out) const;
    bool addOrUpdateMultiTarget(int slot, int destId, float amount);
    bool removeMultiTarget(int slot, int destId);
    bool removeMultiTargetAt(int slot, int index);
    bool addOrUpdateMultiTrigger(int slot, const juce::String& paramId,
                                 float thresholdPercent);
    bool removeMultiTrigger(int slot, const juce::String& paramId);
    bool addOrUpdateMultiParam(int slot, const juce::String& paramId,
                               float amount);
    void clearMultiSlot(int slot);
    void setMultiSlot(int slot, const MultiSlot& data);
    juce::uint32 getMultiRevision() const noexcept
    {
        return multiRevision.load(std::memory_order_relaxed);
    }
    // Live value of the source driving a Multi matrix slot (updated on the
    // audio thread, -1..+1) for the live modulation view in the editor.
    float getMultiLiveSource(int slot) const noexcept
    {
        return slot >= 0 && slot < kMultiSlotCount
                   ? multiLiveSource[(size_t) slot].load(
                         std::memory_order_relaxed)
                   : 0.0f;
    }

    // Incremented once per processed audio block so the editor can tell a
    // stale live value (audio suspended / plugin idle) from a fresh one.
    juce::uint32 getMultiAudioBlockCounter() const noexcept
    {
        return multiAudioBlockCounter.load(std::memory_order_relaxed);
    }

    static constexpr int kMacroCount = 3;
    // Global MIDI CC assignment for the three macro sources. channel is
    // 0 = all channels or 1..16; cc is -1 = off or 0..127.
    void setMacroMidiAssignment(int macroIndex, int channel, int cc);
    void syncMacroMidiAssignmentsFromState();
    int getMacroMidiChannel(int macroIndex) const noexcept
    {
        return macroIndex >= 0 && macroIndex < kMacroCount
                   ? macroMidiChannel[(size_t) macroIndex].load(
                         std::memory_order_relaxed)
                   : 0;
    }
    int getMacroMidiCC(int macroIndex) const noexcept
    {
        return macroIndex >= 0 && macroIndex < kMacroCount
                   ? macroMidiCC[(size_t) macroIndex].load(
                         std::memory_order_relaxed)
                   : -1;
    }

    // Incremented on every setStateInformation() call that actually loads a
    // host state. The editor uses it to re-apply the global GUI state after
    // every host restore instead of only once at startup.
    juce::uint32 getHostStateGeneration() const noexcept
    {
        return hostStateGeneration.load(std::memory_order_relaxed);
    }

    // Incremented whenever a full state is applied (host restore, preset
    // load, undo/redo of a preset step). Editors use it to distinguish an
    // external state restore from a local model switch when reconciling the
    // per-model oscTrim defaults.
    juce::uint32 getStateLoadGeneration() const noexcept
    {
        return stateLoadGeneration.load(std::memory_order_relaxed);
    }

    // ---- MSEG LFO shape (lfoIndex 0..2 = LFO 1..3) -------------------------
    // Edits come from the message thread; the audio thread reads lock-free
    // snapshots from the per-LFO store. Every change bumps msegRevision so the
    // editor can refresh its preview/overlay when a preset or host state
    // replaced the curve.
    juce::uint32 getMsegRevision() const noexcept
    {
        return msegRevision.load(std::memory_order_relaxed);
    }

    void setMsegCurve(int lfoIndex, const klang::mseg::Curve& curve);

    // Real-time editing path: updates the audio store and revision without
    // touching the ValueTree property (used while dragging in the editor; the
    // committed state is written once on mouse-up / close via setMsegPreset).
    void setMsegCurveLive(int lfoIndex, const klang::mseg::Curve& curve);

    klang::mseg::Curve getMsegCurve(int lfoIndex) const;

    juce::String getMsegPresetName(int lfoIndex) const;

    void setMsegPreset(int lfoIndex, const klang::mseg::Curve& curve,
                       const juce::String& presetName);

    void syncMsegFromState();

    // 0..1 phase of an LFO for the editor preview playhead (updated by the
    // audio thread; 0 when the LFO is idle).
    float getLfoDisplayPhase(int lfoIndex) const noexcept;

    void clearDefaultPresetLoaded() noexcept { defaultPresetLoaded = false; }

    void killLatchedNotes() noexcept
    {
        latchKillRequested.store(true, std::memory_order_relaxed);
    }

    void beginPresetFadeOut() noexcept
    {
        presetFadeRequested.store(true, std::memory_order_relaxed);
    }

    void endPresetFadeOut() noexcept
    {
        presetFadeRequested.store(false, std::memory_order_relaxed);
    }

    // Local MCP server (Settings -> MCP SERVER). The server is owned by the
    // processor so it keeps running while the editor window is closed.
    bool setMcpEnabled(bool enabled);
    bool isMcpRunning() const;
    juce::String getMcpStatusText() const;
    juce::String getMcpUrl() const;

    // Multicore voices (Settings -> MULTICORE). Global per plugin instance and
    // persisted in Documents/KLANG/ui/gui-state.json (never part of a preset).
    // Etappe A: state/persistence only; the worker pool follows in Etappe C.
    enum class MulticoreMode { Off = 0, Auto = 1, Manual = 2 };

    MulticoreMode getMulticoreMode() const noexcept;
    int getMulticoreThreads() const noexcept;
    // Requested worker thread count: 0 when off, Auto resolves to a
    // conservative value from the CPU count, Manual returns its setting.
    int getMulticoreWorkerCount() const noexcept;
    // Message-thread setters: update the atomics (audio-thread safe) and
    // persist multicoreMode / multicoreThreads into gui-state.json.
    void setMulticoreConfig(MulticoreMode mode, int threads);
    void setMulticoreMode(MulticoreMode mode);
    void reloadMulticoreConfigFromGuiState();

    // Thread-safe MIDI injection for MCP note tools; merged on the audio
    // thread at the start of the next processBlock.
    void injectMcpMidiMessage(const juce::MidiMessage& message,
                              int sampleOffset = 0);

    int readScopeSamples(float* dest, int maxSamples) const;

    // Most recent filtered-signal samples (post voice filter, pre master FX)
    // for the live spectrum area in the FILTER response graph.
    int readFilterSpectrumSamples(float* dest, int maxSamples) const;
    float getFilterSpectrumPeak() const noexcept
    {
        return filterSpectrumPeak.load(std::memory_order_relaxed);
    }

    // Lets the scope end its greeting as soon as a note arrives, even if the
    // displayed (e.g. post-filter) signal is still silent.
    juce::uint32 getNoteOnCount() const noexcept
    {
        return noteOnCount.load(std::memory_order_relaxed);
    }

    // Raw (un-curved) incoming signal of the four input curve sources, for
    // the live markers in the Input Curves graph. Values persist until the
    // next MIDI event (velocity: last note-on, pitch bend: centred at 0).
    float getInputCurveSignal(int source) const noexcept
    {
        return source >= 0 && source < inputcurve::sourceCount
                   ? inputCurveSignal[(size_t) source].load(
                         std::memory_order_relaxed)
                   : 0.0f;
    }

    // Test/snapshot hook: injects a raw signal value without MIDI timing.
    void setInputCurveSignalForTests(int source, float value) noexcept
    {
        if (source >= 0 && source < inputcurve::sourceCount)
            inputCurveSignal[(size_t) source].store(value,
                                                    std::memory_order_relaxed);
    }

    // Current step of the built-in sequencer (for the running light).
    int getSeqStep() const noexcept { return seqIndex; }
    // Last MIDI note used as the sequencer root (for note-name step readouts).
    int getSeqRootNote() const noexcept
    {
        return seqRootNote.load(std::memory_order_relaxed);
    }
    double getScopeSampleRate() const { return currentSampleRate; }
    double getFilterSpectrumSampleRate() const { return currentSampleRate; }
    double getScopeLfoSampleRate() const { return scopeLfoSampleRate.load(); }
    int getScopeLfoIndex() const { return scopeLfoIndex.load(); }
    void setScopeLfoIndex(int index) { scopeLfoIndex.store(juce::jlimit(1, 3, index)); }

    // Source currently stored in the scope buffer: 0 = PRE/POST, 1 = LFO1,
    // 2 = LFO2, 3 = LFO3, -1 = nothing recorded yet (or history was cleared).
    int getScopeRecordedSource() const
    {
        return scopeRecordedSource.load(std::memory_order_relaxed);
    }

    // Monotonic change counter for the scope ring buffer. Bumped on every
    // pushed sample and when the history is reset (source switch), so the
    // message thread can skip repaints when nothing new arrived without
    // polling the ring itself.
    juce::uint64 getScopeRevision() const
    {
        return scopeRevision.load(std::memory_order_acquire);
    }

    // Filter spectrum publishing is only needed while a response-graph
    // consumer is actually showing the live spectrum animation. Disabled by
    // default so idle/editor-less processing skips the per-sample ring stores.
    void setFilterSpectrumConsumerActive(bool active) noexcept
    {
        filterSpectrumConsumerActive.store(active, std::memory_order_relaxed);
    }
    // Cached APVTS scope switches: avoids two parameter-map lookups on every
    // scope repaint/vblank tick.
    int getScopeMode() const noexcept
    {
        if (cachedParam.p_scopeLfo != nullptr
            && cachedParam.p_scopeLfo->load() > 0.5f)
            return 2;

        if (cachedParam.p_scopePost != nullptr
            && cachedParam.p_scopePost->load() > 0.5f)
            return 1;

        return 0;
    }

    float getScopeFrequency() const
    {
        if (cachedParam.p_scopeLfo != nullptr
            && cachedParam.p_scopeLfo->load() > 0.5f)
        {
            const int index = scopeLfoIndex.load();

            if (index == 2)
                return scopeLfo2Rate.load();

            if (index == 3)
                return scopeLfo3Rate.load();

            return scopeLfo1Rate.load();
        }

        return scopeFrequency.load();
    }
    float consumeOutputPeak() { return outputPeak.exchange(0.0f, std::memory_order_acq_rel); }
    // Non-consuming peak read for additional meters (e.g. the master FX
    // overlay); the main meter keeps using consumeOutputPeak().
    float peekOutputPeak() const { return outputPeak.load(std::memory_order_relaxed); }
    float peekVoiceSumPeak() const noexcept { return masterFx.peekVoiceSumPeak(); }
    float peekCompressorInputPeak() const noexcept
    {
        return masterFx.peekCompressorInputPeak();
    }
    float peekCompressorGainReductionDb() const noexcept
    {
        return masterFx.peekCompressorGainReductionDb();
    }

    // Live envelope playhead snapshot for the editor graphs (audio thread
    // writes after each block, message thread reads on its repaint timer).
    const klangenv::EnvelopeDisplayState& getEnvelopeDisplayState() const noexcept
    {
        return envelopeDisplay;
    }

    // Safety telemetry: counts how often the audio path hit a guard. These
    // counters never alter the signal path; they exist so the audio-safety
    // check can prove the guards (non-finite reset, filter reset, hard clamp)
    // were never needed in normal operation.
    juce::uint64 getSafetyNonFiniteCount() const
    {
        return safetyNonFiniteCount.load(std::memory_order_relaxed);
    }
    juce::uint64 getSafetyFilterResetCount() const
    {
        return safetyFilterResetCount.load(std::memory_order_relaxed);
    }
    juce::uint64 getSafetyClampCount() const
    {
        return safetyClampCount.load(std::memory_order_relaxed);
    }
    void resetSafetyCounters()
    {
        safetyNonFiniteCount.store(0, std::memory_order_relaxed);
        safetyFilterResetCount.store(0, std::memory_order_relaxed);
        safetyClampCount.store(0, std::memory_order_relaxed);
    }

    // Runtime-only Auto Gain assistants: the editor toggles them and polls the
    // one-shot values to write them into the normal Makeup/Output parameters.
    void setCompressorAutoGain(bool enabled)
    {
        masterFx.setCompressorAutoGain(enabled);
    }
    bool getCompressorAutoGain() const
    {
        return masterFx.getCompressorAutoGain();
    }
    bool consumeCompressorAutoGainValue(float& valueDb)
    {
        return masterFx.consumeCompressorAutoGainValue(valueDb);
    }
    void setTapeAutoGain(bool enabled)
    {
        masterFx.setTapeAutoGain(enabled);
    }
    bool getTapeAutoGain() const
    {
        return masterFx.getTapeAutoGain();
    }
    bool consumeTapeAutoGainValue(float& valueDb)
    {
        return masterFx.consumeTapeAutoGainValue(valueDb);
    }

    juce::UndoManager undoManager;
    juce::AudioProcessorValueTreeState apvts;

    bool defaultPresetLoaded = false;
    bool hostStateRestored = false;
    std::atomic<juce::uint32> stateLoadGeneration { 0 };
    std::atomic<juce::uint32> hostStateGeneration { 0 };

    // Multi modulation targets: written on the message thread under
    // multiLock, read on the audio thread through a try-locked snapshot.
    mutable juce::SpinLock multiLock;
    std::array<MultiSlot, kMultiSlotCount> multiSlots{};
    std::array<MultiSlot, kMultiSlotCount> multiAudioCache{};
    std::array<std::atomic<float>, kMultiSlotCount> multiLiveSource{};
    std::array<float, kMultiSlotCount> multiLivePrev{};
    std::atomic<juce::uint32> multiAudioBlockCounter { 0 };
    std::atomic<juce::uint32> multiRevision { 0 };

    struct MultiTriggerPlan
    {
        int slot = 0;
        float threshold = 0.5f;
        juce::RangedAudioParameter* param = nullptr;
        int action = 0; // 0 = parameter, 1 = Kill, 2/3 = Auto Gain, 4 = glide
        bool choiceParam = false; // multi-state targets scale by live level
    };
    std::array<MultiTriggerPlan, kMultiMaxTriggers> multiTriggerPlans{};
    int multiTriggerPlanCount = 0;
    std::array<MultiTriggerPlan, kMultiMaxTriggers> multiTriggerAudio{};
    int multiTriggerAudioCount = 0;
    std::array<std::atomic<bool>, kMultiMaxTriggers> multiTriggerFired{};
    std::array<std::atomic<float>, kMultiMaxTriggers> multiTriggerLevel{};
    std::array<float, kMultiMaxTriggers> multiTriggerLevelPrev{};
    std::array<bool, kMultiMaxTriggers> multiTriggerGatePrev{};
    std::array<bool, kMultiMaxTriggers> multiTriggerAppliedGate{};
    std::array<int, kMultiMaxTriggers> multiTriggerAppliedChoice{};

    // Normal mod-matrix destinations for the Multi Edit targets (ids 85..118).
    static constexpr int kMatrixDestSlots = 46;
    std::array<float, kMatrixDestSlots> directMatrixValues{};
    std::array<float, kMatrixDestSlots> matrixDestValues{};
    std::array<std::atomic<float>, kMatrixDestSlots> matrixDestLevels{};
    std::array<float, kMatrixDestSlots> matrixDestLevelPrev{};
    std::array<bool, kMatrixDestSlots> matrixDestAppliedGate{};
    std::array<int, kMatrixDestSlots> matrixDestAppliedChoice{};

    void writeMultiToState();
    void syncMultiFromState();
    void rebuildMultiTriggers();
    void handleAsyncUpdate() override;
    float directParamDeltaNorm(const juce::String& paramId) const;
    float multiParamDeltaNorm(const juce::String& paramId) const;
    float modulatedParamActualWithDelta(const juce::String& paramId,
                                        float baseActual,
                                        float deltaNorm) const;
    float modulatedParamActual(const juce::String& paramId,
                               float baseActual) const;
    static constexpr int kFilterChunkSize = 16;

    // One-shot startup animations per plug-in instance (not persisted and not
    // restarted when the editor window is closed and reopened by the host).
    bool claimFilmIntroOnce()
    {
        return ! filmIntroClaimed.exchange(true, std::memory_order_acq_rel);
    }
    bool claimScopeIntroOnce()
    {
        return ! scopeIntroClaimed.exchange(true, std::memory_order_acq_rel);
    }

private:
    friend class KlangMcp;

    std::unique_ptr<KlangMcp> mcp;
    juce::CriticalSection mcpMidiLock;
    juce::MidiBuffer mcpPendingMidi;

    // Multicore setting snapshot for the audio thread. Only message-thread
    // code writes these; the render path (Etappe C) reads them atomically.
    static constexpr int kMulticoreMinThreads = 2;
    // 4 workers + the audio thread cap the useful gain (serial Master FX and
    // per-chunk handoff); more lanes oversubscribe typical CPUs and hurt
    // stability. Manual 8/16 settings are clamped to this limit on load.
    static constexpr int kMulticoreMaxThreads = 4;
    static constexpr int kDefaultMulticoreThreads = 4;
    std::atomic<int> multicoreModeIndex { (int) MulticoreMode::Off };
    std::atomic<int> multicoreThreadsSetting { kDefaultMulticoreThreads };
    std::atomic<int> multicoreAutoWorkers { 0 };
    klang::MulticorePool multicorePool;
    int nextStackId = 1;
    void writeMulticoreConfigToGuiState() const;
    void ensureMulticorePoolForCurrentSetting();

    static constexpr int kMaxVoices = 32;
    static constexpr int kRingSize = 32768;
    static constexpr int kFilterSpectrumRingSize = 16384;

    static constexpr int kFilterDelayLength =
        sst::filters::utilities::MAX_FB_COMB + sst::filters::utilities::SincTable::FIRipol_N;

    struct DividedLfoState
    {
        double phase = 0.0;
        float randomValue = 0.0f;
        float randomPrevious = 0.0f;
        float randomTarget = 0.0f;
    };

    // Advances one rate-divided copy of an LFO and returns its current value.
    static float advanceDividedLfo(DividedLfoState& state, double phaseInc,
                                   float rateScale, int numSamples, int shape,
                                   bool sampleHold, bool smoothRandom,
                                   float shapeExponent, float rounding,
                                   juce::Random& random,
                                   const klang::mseg::Curve* mseg = nullptr,
                                   bool oneShot = false);


    struct Voice
    {
        // Only one engine renders at a time. Both are kept alive so a family
        // switch can fade over without reallocating on the audio thread.
        BraidsEngine braids;
        PlaitsEngine plaits;
        OscFamily family = OscFamily::Braids;

        SurgeVoiceEnvelope env;
        SurgeVoiceEnvelope filterEnv;
        SurgeVoiceEnvelope auxEnv;

        sst::filters::FilterCoefficientMaker<> coeffMaker;
        sst::filters::QuadFilterUnitState filterState{};
        sst::filters::QuadFilterUnitState filterStateR{};
        FilterOversampler filterOversampler;
        FilterOversampler filterOversamplerR;
        float delayBufferData[4][kFilterDelayLength]{};
        float delayBufferDataR[4][kFilterDelayLength]{};

        bool active = false;
        int note = -1;
        float velocity = 0.0f;

        // Voice stealing: fade the old note out briefly, then restart the
        // envelope from zero so the new note always gets its full attack.
        bool stealing = false;
        float stealFadeGain = 1.0f;
        float stealFadeDelta = 0.0f;
        int pendingNote = -1;
        float pendingVelocity = 0.0f;
        // Position of this voice inside its unison stack: -1 … +1. 0 for a
        // single voice, so detune and unison pan stay neutral without unison.
        float unisonPos = 0.0f;
        float pendingUnisonPos = 0.0f;
        // Note-stack identity for the multicore work split. All unison voices
        // started by one note-on share one id; a stealing voice keeps its old
        // id until the pending note takes over.
        int stackId = 0;
        int pendingStackId = 0;
        // 1/sqrt(unison) so a stack keeps roughly the level of one voice.
        float unisonGain = 1.0f;
        float pendingUnisonGain = 1.0f;
        // Phase offset of this voice relative to the shared free-running LFO
        // clock (0 for the main voice, spread for the other unison members).
        // Stored per note so switching Free on/off while notes are held can
        // shift the phases cleanly.
        double lfoFreeOffset = 0.0;
        double lfo2FreeOffset = 0.0;
        double lfo3FreeOffset = 0.0;
        double pendingLfoFreeOffset = 0.0;
        double pendingLfo2FreeOffset = 0.0;
        double pendingLfo3FreeOffset = 0.0;
        bool filterNeedsCoeffs = false;
        // Mirrors coeffMaker's private FirstRun flag so coefficient sharing can
        // verify that two voices start from an identical maker state.
        bool coeffMakerFirstRun = true;
        // Last input state used to build the filter target coefficients. When
        // it repeats, MakeCoeffs can be replaced by feeding the cached target
        // (fromDirectLast) through FromDirect, keeping the smoothing sequence
        // bit-identical while skipping the expensive coefficient math.
        bool coeffTargetValid = false;
        float coeffTargetNoteNum = 0.0f;
        float coeffTargetResonance = 0.0f;
        int coeffTargetType = -1;
        int coeffTargetSubType = -1;
        float coeffTargetSampleRate = -1.0f;
        float noteFadeGain = 1.0f;
        float noteFadeDelta = 0.0f;
        int shape = -1;

        // Current engine parameters and gate state for this voice.
        float harmonicsValue = 0.5f;
        float timbreValue = 0.5f;
        float morphValue = 0.5f;
        float colorValue = 0.0f;
        float plaitsDecayValue = 0.5f;
        float plaitsLpgColourValue = 1.0f;
        float plaitsLevelValue = 1.0f;
        float plaitsFmAmountValue = 0.0f;
        float plaitsTimbreAmountValue = 0.0f;
        float plaitsMorphAmountValue = 0.0f;
        float plaitsAuxOscLevelValue = 0.0f;
        float plaitsFmSignalValue = 0.0f;
        float plaitsNote = 60.0f;
        float plaitsPitchOffset = 0.0f;
        bool plaitsGate = false;
        int plaitsRetriggerBlocks = 0;

        // Short fade around a Braids <-> Plaits switch so the model change does
        // not click. The voice output is multiplied by familyGain.
        OscFamily pendingFamily = OscFamily::Braids;
        bool familySwitchPending = false;
        bool familyFadingOut = false;
        float familyGain = 1.0f;
        float familyGainDelta = 0.0f;

        // Per-voice envelope parameters last applied to each envelope. Used
        // by the ADSR mod-matrix destinations to avoid redundant
        // setParameters() calls while still reapplying after base changes.
        struct AppliedEnvParams
        {
            float attack = -1.0f;
            float decay = -1.0f;
            float sustain = -1.0f;
            float release = -1.0f;

            void reset() noexcept
            {
                attack = decay = sustain = release = -1.0f;
            }
        };

        AppliedEnvParams appliedAmpEnvParams;
        AppliedEnvParams appliedFilterEnvParams;
        AppliedEnvParams appliedAuxEnvParams;

        // Rising-edge state for the EnvTrig1/2/3 destinations.
        std::array<bool, 3> envTrigActive{ true, true, true };
        std::array<int, 3> envTrigLockout{ 2, 2, 2 };

        double lfoPhase = 0.0;
        double lfoPhaseInc = 0.0;
        float lfoFadeGain = 0.0f;
        float lfoDelayRemaining = 0.0f;
        float lfoOutGain = 1.0f;
        bool lfoFadingOut = false;
        float lfoRandomValue = 0.0f;
        float lfoRandomPrevious = 0.0f;
        float lfoRandomTarget = 0.0f;
        float random1Value = 0.0f;
        float lfoFadeInc = 0.0f;

        double lfo2Phase = 0.0;
        double lfo2PhaseInc = 0.0;
        float lfo2FadeGain = 0.0f;
        float lfo2DelayRemaining = 0.0f;
        float lfo2OutGain = 1.0f;
        bool lfo2FadingOut = false;
        float lfo2RandomValue = 0.0f;
        float lfo2RandomPrevious = 0.0f;
        float lfo2RandomTarget = 0.0f;
        float lfo2FadeInc = 0.0f;

        double lfo3Phase = 0.0;
        double lfo3PhaseInc = 0.0;
        float lfo3FadeGain = 0.0f;
        float lfo3DelayRemaining = 0.0f;
        float lfo3OutGain = 1.0f;
        bool lfo3FadingOut = false;
        float lfo3RandomValue = 0.0f;
        float lfo3RandomPrevious = 0.0f;
        float lfo3RandomTarget = 0.0f;
        float lfo3FadeInc = 0.0f;

        // Half/quarter-rate copies of LFO1/LFO2/LFO3 for the extended mod sources.
        DividedLfoState lfoDiv2;
        DividedLfoState lfoDiv4;
        DividedLfoState lfo2Div2;
        DividedLfoState lfo2Div4;
        DividedLfoState lfo3Div2;
        DividedLfoState lfo3Div4;

        float panMod = 0.0f;
        float ampGain = 1.0f;
        // Per-sample slew of the voice Amp Volume target: hard LFO steps and
        // mod-matrix amplitude jumps become short ramps instead of clicks.
        float ampGainState = 1.0f;
        bool ampGainStateValid = false;
        // Per-voice saturation (Amp Sat) DC blocker / cached curve terms.
        double ampSatDcState[2] = { 0.0, 0.0 };
        float ampSatCachedGain = -1.0f;
        float ampSatCachedSat = -1.0f;
        float ampSatCachedBiasOffset = 0.0f;
        float ampSatCachedTanhGainDrive = 1.0f;

        // Depth of the modulation sources themselves (0..2, 1 = normal).
        float lfoStrength = 1.0f;
        float lfo2Strength = 1.0f;
        float lfo3Strength = 1.0f;
        float envAStrength = 1.0f;
        float envFStrength = 1.0f;
        float envXStrength = 1.0f;

        // Rate scaling from the LFO1Ramp / LFO2Ramp / LFO3Ramp destinations.
        float lfoRateScale = 1.0f;
        float lfo2RateScale = 1.0f;
        float lfo3RateScale = 1.0f;
        float lfoRoundMod = 0.0f;
        float lfo2RoundMod = 0.0f;
        float lfo3RoundMod = 0.0f;
        float lfoDelayModValue = 0.0f;
        float lfoFadeModValue = 0.0f;
        float lfoFadeOutModValue = 0.0f;
        float lfo2DelayModValue = 0.0f;
        float lfo2FadeModValue = 0.0f;
        float lfo2FadeOutModValue = 0.0f;
        float lfo3DelayModValue = 0.0f;
        float lfo3FadeModValue = 0.0f;
        float lfo3FadeOutModValue = 0.0f;
        float lastLfoDelayMod = 0.0f;
        float lastLfo2DelayMod = 0.0f;
        float lastLfo3DelayMod = 0.0f;

        // Portamento: current pitch in semitones and its ramp to the target.
        float glideNote = 60.0f;
        float glideTarget = 60.0f;
        float glideStep = 0.0f;
        float glideTimeScale = 1.0f;
        bool triggerModActive = true;
        int triggerModLockout = 0;
        bool plaitsModTriggerPending = false;

        uint32_t noiseRng = 0x9e3779b9u;
        float pink0 = 0.0f;
        float pink1 = 0.0f;
        float pink2 = 0.0f;
        float noiseLp = 0.0f;
        float noiseLp2 = 0.0f;
        // Brown noise leaky integrator and DC blocker.
        float noiseBrown = 0.0f;
        float noiseBrownDc = 0.0f;
        // TPT state-variable filter state for the noise BP/HP modes.
        float noiseSvfIc1 = 0.0f;
        float noiseSvfIc2 = 0.0f;
                    int noiseSign = 0;
        float noiseModValue = 0.0f;
        float noiseFilterModValue = 0.0f;

        double ratio = 2.0;
        // Heap-allocated so the 128 KB resampling ring does not bloat the
        // per-voice state that is touched on every sample/chunk.
        std::unique_ptr<float[]> ring;
        std::unique_ptr<float[]> ringRight;
        int writeIndex = 0;
        int readIndex = 0;
        double frac = 0.0;
        float internalDetuneCents = 0.0f;
        float internalPanSpread = 0.0f;
        float panCenter = 0.0f;
        bool stereoFilterActive = false;

        juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> velocitySmooth;
        juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> filterNoteSmooth;
        juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> lfoAmpSmooth;
        juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> lfo2AmpSmooth;
        juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> lfo3AmpSmooth;
        juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> clapDriveSmooth;
        bool filterSmoothInitialized = false;

        // CLAP polyphonic modulation state (note-id addressed, per voice).
        // The modulation amounts are normalized deltas in the parameter's
        // 0..1 range, as sent by Bitwig in CLAP_EVENT_PARAM_MOD.
        enum ClapTarget : int
        {
            CT_Cutoff = 0,
            CT_Resonance,
            CT_Drive,
            CT_FilterAttack,
            CT_FilterDecay,
            CT_FilterSustain,
            CT_FilterRelease,
            CT_AmpAttack,
            CT_AmpDecay,
            CT_AmpSustain,
            CT_AmpRelease,
            CT_Harmonics,
            CT_Timbre,
            CT_Color,
            CT_Morph,
            CT_NoiseLevel,
            CT_NoiseFilter,
            CT_Tuning,
            CT_FineTuning,
            CT_Detune,
            CT_VoiceAmp,
            CT_Pan,
            CT_LfoRate,
            CT_LfoDelay,
            CT_LfoFade,
            CT_LfoFadeOut,
            CT_Lfo2Rate,
            CT_Lfo2Delay,
            CT_Lfo2Fade,
            CT_Lfo2FadeOut,
            CT_BendRange,
            CT_OscFm,
            CT_OscTrigger,
            CT_EnvAmpStrength,
            CT_EnvFilterStrength,
            CT_EnvAuxStrength,
            CT_EnvAmpTrig,
            CT_EnvFilterTrig,
            CT_EnvAuxTrig,
            CT_SeqNotes,
            CT_SeqPitch,
            CT_PlaitsDecay,
            CT_PlaitsLpgColour,
            CT_PlaitsLevel,
            CT_PlaitsFmAmount,
            CT_PlaitsTimbreAmount,
            CT_PlaitsMorphAmount,
            CT_AuxAttack,
            CT_AuxDecay,
            CT_AuxSustain,
            CT_AuxRelease,
            CT_LfoRound,
            CT_Lfo2Round,
            CT_SeqRange,
            CT_GlideTime,
            CT_Spread,
            CT_AuxOscLevel,
            CT_Lfo3Rate,
            CT_Lfo3Delay,
            CT_Lfo3Fade,
            CT_Lfo3FadeOut,
            CT_Lfo3Round,
            CT_Count
        };
        static constexpr int kClapTargetCount = (int)CT_Count;

        int32_t clapNoteId = -1;
        int16_t clapPort = 0;
        int16_t clapChannel = 0;
        int16_t clapKey = -1;
        std::array<float, kClapTargetCount> clapMod{};
        uint64_t clapModMask = 0;
        int32_t pendingClapNoteId = -1;
        int16_t pendingClapPort = 0;
        int16_t pendingClapChannel = 0;
        int16_t pendingClapKey = -1;
        std::array<float, kClapTargetCount> pendingClapMod{};
        uint64_t pendingClapModMask = 0;
        std::array<float, 4> lastClapFilterEnv{ -1.0f, -1.0f, -1.0f, -1.0f };
        std::array<float, 4> lastClapAmpEnv{ -1.0f, -1.0f, -1.0f, -1.0f };
        std::array<float, 4> lastClapAuxEnv{ -1.0f, -1.0f, -1.0f, -1.0f };
        float clapDriveGain = 1.0f;
        float clapFilterMakeup = 1.0f;
        bool perVoiceDriveActive = false;
        bool perVoiceMakeupActive = false;
        bool clapEnvModActive = false;
        int makeupFilterKey = -1;
        float makeupDrive = -1.0f;
        float makeupCutoffHz = -1.0f;
        float makeupResonance = -1.0f;

        static constexpr uint64_t clapBit(int target) noexcept
        {
            return uint64_t{ 1 } << (unsigned)target;
        }

        void setClapMod(int target, float amount) noexcept
        {
            clapMod[(size_t)target] = amount;
            const auto bit = clapBit(target);

            if (amount != 0.0f)
                clapModMask |= bit;
            else
                clapModMask &= ~bit;
        }

        void setPendingClapMod(int target, float amount) noexcept
        {
            pendingClapMod[(size_t)target] = amount;
            const auto bit = clapBit(target);

            if (amount != 0.0f)
                pendingClapModMask |= bit;
            else
                pendingClapModMask &= ~bit;
        }

        void setClapMods(
            const std::array<float, kClapTargetCount>& mods) noexcept
        {
            clapMod = mods;
            clapModMask = 0;

            for (int i = 0; i < kClapTargetCount; ++i)
                if (mods[(size_t)i] != 0.0f)
                    clapModMask |= clapBit(i);
        }

        Voice()
            : ring(std::make_unique<float[]>(kRingSize)),
              ringRight(std::make_unique<float[]>(kRingSize))
        {
            braids.reset();
            plaits.reset();
        }
    };

    // Per-block LFO parameters passed to the per-chunk LFO evaluator. Kept
    // outside processBlock so the hot chunk/sample loops stay compact.
    struct VoiceLfoSettings
    {
        int lfoShape = 0;
        float lfoCurve = 0.0f;
        float lfoRound = 0.0f;
        float lfoAmount = 0.0f;
        float lfoToAmp = 0.0f;
        bool sampleHoldLfo = false;
        bool smoothRandomLfo = false;
        bool lfoMono = false;
        bool lfoFree = false;
        float lfoFade = 0.0f;
        float lfoFadeOut = 0.0f;
        float lfoOutInc = 1.0f;
        float lfoBaseExponent = 1.0f;
        const klang::mseg::Curve* lfoMseg = nullptr;
        bool lfoOneShot = false;

        int lfo2Shape = 0;
        float lfo2Curve = 0.0f;
        float lfo2Round = 0.0f;
        float lfo2Amount = 0.0f;
        float lfo2ToAmp = 0.0f;
        bool sampleHoldLfo2 = false;
        bool smoothRandomLfo2 = false;
        bool lfo2Mono = false;
        bool lfo2Free = false;
        float lfo2Fade = 0.0f;
        float lfo2FadeOut = 0.0f;
        float lfo2OutInc = 1.0f;
        float lfo2BaseExponent = 1.0f;
        const klang::mseg::Curve* lfo2Mseg = nullptr;
        bool lfo2OneShot = false;

        int lfo3Shape = 0;
        float lfo3Curve = 0.0f;
        float lfo3Round = 0.0f;
        float lfo3Amount = 0.0f;
        float lfo3ToAmp = 0.0f;
        bool sampleHoldLfo3 = false;
        bool smoothRandomLfo3 = false;
        bool lfo3Mono = false;
        bool lfo3Free = false;
        float lfo3Fade = 0.0f;
        float lfo3FadeOut = 0.0f;
        float lfo3OutInc = 1.0f;
        float lfo3BaseExponent = 1.0f;
        const klang::mseg::Curve* lfo3Mseg = nullptr;
        bool lfo3OneShot = false;

        float sampleRate = 48000.0f;
        bool modUsesLfo1 = false;
        bool modUsesLfo1Div2 = false;
        bool modUsesLfo1Div4 = false;
        bool modUsesLfo2 = false;
        bool modUsesLfo2Div2 = false;
        bool modUsesLfo2Div4 = false;
        bool modUsesLfo3 = false;
        bool modUsesLfo3Div2 = false;
        bool modUsesLfo3Div4 = false;
        int scopeLfoMode = 0;
        bool scopeLfoIsGlobal = false;
        int scopeVoiceIndex = -1;

        float monoLfoNorm = 0.0f;
        float monoLfoOctaves = 0.0f;
        float monoLfoDiv2Norm = 0.0f;
        float monoLfoDiv4Norm = 0.0f;
        float monoLfo2Norm = 0.0f;
        float monoLfo2Octaves = 0.0f;
        float monoLfo2Div2Norm = 0.0f;
        float monoLfo2Div4Norm = 0.0f;
        float monoLfo3Norm = 0.0f;
        float monoLfo3Octaves = 0.0f;
        float monoLfo3Div2Norm = 0.0f;
        float monoLfo3Div4Norm = 0.0f;
    };

    struct VoiceLfoValues
    {
        float lfoNorm = 0.0f;
        float lfoOctaves = 0.0f;
        float lfo2Norm = 0.0f;
        float lfo2Octaves = 0.0f;
        float lfo3Norm = 0.0f;
        float lfo3Octaves = 0.0f;
        float lfoDiv2Norm = 0.0f;
        float lfoDiv4Norm = 0.0f;
        float lfo2Div2Norm = 0.0f;
        float lfo2Div4Norm = 0.0f;
        float lfo3Div2Norm = 0.0f;
        float lfo3Div4Norm = 0.0f;
    };

#if defined(_MSC_VER)
    __declspec(noinline)
#endif
    void evaluateChunkLfos(int n, const int* activeVoices, int activeVoiceCount,
                           const VoiceLfoSettings& s,
                           std::array<VoiceLfoValues, kMaxVoices>& out,
                           bool publishDisplay = true);

    void publishEnvelopeDisplayState() noexcept;

    std::array<Voice, kMaxVoices> voices;

    // MSEG shape data per LFO (message-thread writes, audio-thread snapshots).
    std::array<klang::mseg::Store, 3> msegStores;
    std::array<juce::String, 3> msegPresetNames;
    std::array<std::atomic<float>, 3> lfoDisplayPhase{};
    std::atomic<juce::uint32> msegRevision{ 0 };
    klang::mseg::Curve snapshotMseg(int lfoIndex) const;
    klangenv::EnvelopeDisplayState envelopeDisplay;
    int nextVoice = 0;
    int lastVoiceCount = 12;

    sst::filters::QuadFilterUnitState paraFilterState{};
    sst::filters::QuadFilterUnitState paraFilterStateR{};
    FilterOversampler paraFilterOversampler;
    FilterOversampler paraFilterOversamplerR;
    float paraDelayBufferData[4][kFilterDelayLength]{};
    float paraDelayBufferDataR[4][kFilterDelayLength]{};
    int lastFilterMode = 0;
    bool paraFilterReady = false;
    bool filterOversamplingActive = false;
    bool lastFilterOversampling = false;

    std::array<bool, 128> keyHeld{};
    std::array<bool, 128> noteSustained{};
    std::array<bool, 128> latchHeld{};
    std::array<bool, 128> latchedNotes{};

#if defined(KLANG_CLAP_PROTOTYPE) && KLANG_CLAP_PROTOTYPE
    struct ClapInputEvent
    {
        enum class Kind { NoteOn, NoteOff, NoteChoke, ParamMod };
        Kind kind = Kind::NoteOn;
        int time = 0;
        int32_t noteId = -1;
        int16_t port = 0;
        int16_t channel = 0;
        int16_t key = -1;
        float velocity = 0.0f;
        uint32_t paramId = 0;
        double amount = 0.0;
    };

    struct ClapEndedNote
    {
        int32_t noteId = -1;
        int16_t port = 0;
        int16_t channel = 0;
        int16_t key = -1;
        uint32_t time = 0;
    };

    struct ClapPendingMod
    {
        int32_t noteId = -1;
        std::array<float, Voice::kClapTargetCount> mods{};
        uint64_t modsMask = 0;

        void setMod(int target, float amount) noexcept
        {
            mods[(size_t)target] = amount;
            const auto bit = Voice::clapBit(target);

            if (amount != 0.0f)
                modsMask |= bit;
            else
                modsMask &= ~bit;
        }
    };

    static constexpr int kClapMaxInputEvents = 512;
    static constexpr int kClapMaxEndedNotes = 64;
    static constexpr int kClapPendingModSlots = 64;
    static constexpr int kClapKeyQueueLength = 32;

    std::array<ClapInputEvent, kClapMaxInputEvents> clapInputEvents{};
    int clapInputEventCount = 0;
    std::array<ClapEndedNote, kClapMaxEndedNotes> clapEndedNotes{};
    int clapEndedCount = 0;
    std::array<ClapPendingMod, kClapPendingModSlots> clapPendingMods{};
    std::array<int16_t, 128> clapPendingLookup{};
    int clapPendingModNext = 0;
    std::array<float, Voice::kClapTargetCount> clapGlobalMods{};
    std::array<uint32_t, Voice::kClapTargetCount> clapTargetParamIds{};
    std::array<std::pair<uint32_t, uint8_t>, Voice::kClapTargetCount>
        clapTargetLookup{};
    // FIFO of active note ids per MIDI key, so a NOTE_OFF with note_id=-1
    // releases the oldest matching note instead of every voice on that key.
    std::array<std::array<int32_t, kClapKeyQueueLength>, 128> clapKeyNoteIds{};
    std::array<int, 128> clapKeyNoteCount{};
    std::array<int, 128> clapKeyNoteHead{};

    void processClapInputEvents();
    void queueClapNoteEnd(const Voice& v, uint32_t time);
    void applyClapParamMod(const ClapInputEvent& e);
    bool lookupPendingClapMod(int32_t noteId,
                              std::array<float, Voice::kClapTargetCount>& mods);
    void storePendingClapMod(int32_t noteId,
                             const std::array<float, Voice::kClapTargetCount>& mods);
    void updatePendingClapMod(int32_t noteId, int target, float amount);
    int findPendingClapSlot(int32_t noteId);
    int createPendingClapSlot(int32_t noteId);
    void pushClapKeyNote(int key, int32_t noteId);
    int32_t popClapKeyNote(int key, bool removeNoteId = false,
                           int32_t noteIdToRemove = -1);
    void clearClapKeyNotes();
#endif
    bool latchWasEnabled = false;
    bool lastKillParameter = false;
    std::atomic<bool> latchKillRequested{ false };
    std::atomic<bool> filmIntroClaimed{ false };
    std::atomic<bool> scopeIntroClaimed{ false };
    bool sustainPedal = false;
    double currentSampleRate = 48000.0;
    double testSignalPhase = 0.0;
    int lastFilterType = -1;

    float lastAmpAttack = -1.0f, lastAmpDecay = -1.0f;
    float lastAmpSustain = -1.0f, lastAmpRelease = -1.0f;
    float lastFilterAttack = -1.0f, lastFilterDecay = -1.0f;
    float lastFilterSustain = -1.0f, lastFilterRelease = -1.0f;
    float lastAuxAttack = -1.0f, lastAuxDecay = -1.0f;
    float lastAuxSustain = -1.0f, lastAuxRelease = -1.0f;
    bool lastInternalEnvModActive = false;

    bool lastLfoFreeState = false;
    bool lastLfo2FreeState = false;
    bool lastLfo3FreeState = false;
    double globalLfoPhase = 0.0;
    float globalLfoRandom = 0.0f;
    float globalLfoRandomPrevious = 0.0f;
    float globalLfoRandomTarget = 0.0f;
    float globalLfoFadeGain = 0.0f;
    float globalLfoDelayRemaining = 0.0f;
    float globalLfoOutGain = 1.0f;
    bool globalLfoFadingOut = false;
    float globalLfoRateScale = 1.0f;
    float globalLfoRoundMod = 0.0f;
    float globalLfoDelayMod = 0.0f;
    float globalLfoFadeMod = 0.0f;
    float globalLfoFadeOutMod = 0.0f;
    float lastGlobalLfoDelayMod = 0.0f;

    double globalLfo2Phase = 0.0;
    float globalLfo2Random = 0.0f;
    float globalLfo2RandomPrevious = 0.0f;
    float globalLfo2RandomTarget = 0.0f;
    float globalLfo2FadeGain = 0.0f;
    float globalLfo2DelayRemaining = 0.0f;
    float globalLfo2OutGain = 1.0f;
    bool globalLfo2FadingOut = false;
    float globalLfo2RateScale = 1.0f;
    float globalLfo2RoundMod = 0.0f;
    float globalLfo2DelayMod = 0.0f;
    float globalLfo2FadeMod = 0.0f;
    float globalLfo2FadeOutMod = 0.0f;
    float lastGlobalLfo2DelayMod = 0.0f;

    double globalLfo3Phase = 0.0;
    float globalLfo3Random = 0.0f;
    float globalLfo3RandomPrevious = 0.0f;
    float globalLfo3RandomTarget = 0.0f;
    float globalLfo3FadeGain = 0.0f;
    float globalLfo3DelayRemaining = 0.0f;
    float globalLfo3OutGain = 1.0f;
    bool globalLfo3FadingOut = false;
    float globalLfo3RateScale = 1.0f;
    float globalLfo3RoundMod = 0.0f;
    float globalLfo3DelayMod = 0.0f;
    float globalLfo3FadeMod = 0.0f;
    float globalLfo3FadeOutMod = 0.0f;
    float lastGlobalLfo3DelayMod = 0.0f;

    DividedLfoState globalLfoDiv2;
    DividedLfoState globalLfoDiv4;
    DividedLfoState globalLfo2Div2;
    DividedLfoState globalLfo2Div4;
    DividedLfoState globalLfo3Div2;
    DividedLfoState globalLfo3Div4;

    // Tape modulation. The tape stage runs on the master bus, not per voice,
    // so the per-voice mod matrix values are aggregated here once per block
    // (from the most recent voice, like the mono LFO rate) and forwarded to
    // MasterFxChain.
    float tapeDriveMod = 0.0f;
    float tapeSatMod = 0.0f;
    float tapeBiasMod = 0.0f;
    float tapeInGainMod = 0.0f;
    float tapeOutGainMod = 0.0f;
    float wowDepthMod = 0.0f;
    float wowRateMod = 0.0f;
    float wowVarMod = 0.0f;
    float wowDriftMod = 0.0f;
    float flutterDepthMod = 0.0f;
    float flutterRateMod = 0.0f;

    float modWheel = 0.0f;
    float aftertouch = 0.0f;
    float pitchBend = 0.0f;
    float expressionPedal = 0.0f;
    float footPedal = 0.0f;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> pitchBendSmooth;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> expressionSmooth;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> footSmooth;
    std::array<std::atomic<float>, inputcurve::sourceCount> inputCurveSignal {};
    std::array<std::atomic<int>, kMacroCount> macroMidiChannel { { 0, 0, 0 } };
    std::array<std::atomic<int>, kMacroCount> macroMidiCC { { 16, 17, 18 } };

    static constexpr int kScopeBufferSize = 32768;
    std::atomic<juce::uint32> noteOnCount{0};
    // Atomic so the message thread can read the ring without locking the audio
    // thread; ordering is provided by the release/acquire write position.
    std::array<std::atomic<float>, kScopeBufferSize> scopeBuffer;
    // Audio-thread-only ring cursors; published atomically once per block
    // (publishScopeHistory) instead of touching three atomics per sample.
    int scopeWriteCursor = 0;
    int scopeValidCursor = 0;
    bool scopeHistoryDirty = false;
    std::atomic<int> scopeWritePos{0};
    // Number of samples written since the last source switch. The scope must
    // not show data from a different source (or from before the switch).
    std::atomic<int> scopeValidSamples{0};
    // Only the audio thread bumps this (plain load/store, no locked RMW).
    std::atomic<juce::uint64> scopeRevision{0};
    std::array<std::atomic<float>, kFilterSpectrumRingSize> filterSpectrumBuffer;
    std::atomic<int> filterSpectrumWritePos{0};
    int filterSpectrumWriteCursor = 0;
    float filterSpectrumBlockPeak = 0.0f;
    std::atomic<float> filterSpectrumPeak{0.0f};
    std::atomic<bool> filterSpectrumConsumerActive{false};
    bool filterSpectrumWasActiveAudio = false;
    std::atomic<int> scopeRecordedSource{-1};
    std::atomic<int> scopeVoice{-1};
    std::atomic<float> scopeFrequency{261.63f};
    std::atomic<float> scopeLfo1Rate{1.0f};
    std::atomic<float> scopeLfo2Rate{1.0f};
    std::atomic<float> scopeLfo3Rate{1.0f};
    std::atomic<double> scopeLfoSampleRate{48000.0};
    std::atomic<int> scopeLfoIndex{1};
    std::atomic<float> outputPeak{0.0f};
    // Safety telemetry (audio thread increments, message/test thread reads).
    std::atomic<juce::uint64> safetyNonFiniteCount{0};
    std::atomic<juce::uint64> safetyFilterResetCount{0};
    std::atomic<juce::uint64> safetyClampCount{0};

    // Output safety stage (0 latency): 20 Hz DC/subsonic high-pass (2nd-order
    // biquad) followed by a memoryless soft ceiling at about -0.1 dBFS.
    // Signals below the knee are bit-identical to the unstaged signal; the
    // stage only touches DC/subsonic content and peaks near 0 dBFS.
    struct OutputSafetyHpfState
    {
        double x1 = 0.0, x2 = 0.0, y1 = 0.0, y2 = 0.0;
    };
    double outputHpfB0 = 1.0, outputHpfB1 = 0.0, outputHpfB2 = 0.0;
    double outputHpfA1 = 0.0, outputHpfA2 = 0.0;
    // Post-master FX DC/subsonic guard: a 20 Hz high-pass (same coefficients
    // as the per-voice stage) plus a 20 Hz low-pass detector. It only engages
    // for large DC/subsonic content (> ~-16 dBFS) so normal material and
    // level-invariant relations stay bit-identical.
    std::array<OutputSafetyHpfState, 2> outputSafetyHpf {};
    std::array<OutputSafetyHpfState, 2> outputSafetyHpf2 {};
    std::array<OutputSafetyHpfState, 2> outputSafetyHpf3 {};
    std::array<OutputSafetyHpfState, 2> outputSafetyHpf4 {};
    std::array<OutputSafetyHpfState, 2> outputSafetyLp {};
    double outputLpB0 = 0.0, outputLpB1 = 0.0, outputLpB2 = 0.0;
    double outputHpfDcEstimate[2] = { 0.0, 0.0 };
    double outputHpfGate[2] = { 0.0, 0.0 };
    // Post-ceiling ultrasonic low-pass (12 kHz, 2nd order). It only engages
    // while the soft ceiling is actively limiting; otherwise the signal is
    // passed bit-identical.
    std::array<OutputSafetyHpfState, 2> outputPostLp {};
    double outputPostLpB0 = 1.0, outputPostLpB1 = 0.0, outputPostLpB2 = 0.0;
    double outputPostLpA1 = 0.0, outputPostLpA2 = 0.0;
    double outputPostLpGate = 0.0;

    juce::Random random;
    // Separate stream for the rate-divided LFO copies so their extra random
    // draws never alter the existing noise/S&H sequences.
    juce::Random dividedLfoRandom;
    // Isolated random streams for LFO3 so adding it never shifts the existing
    // LFO1/LFO2, RAND or noise sequences.
    juce::Random lfo3Rng;
    juce::Random lfo3DividedRng;

    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> gainSmooth;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> driveGainSmooth;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> oscTrimSmooth;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> presetFadeSmooth;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> ampSatSmooth;
    double ampSatDcBlockCoeff = 0.0;
    float ampGainSlewPerSample = 0.0f;

    // Filter type/compensation switches fade the output out, apply the new
    // topology, reset the states and fade back in (prevents the ladder click).
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> filterSwitchSmooth;
    int activeFilterType = -1;
    int activeFilterSubtype = -1;
    bool filterSwitchPending = false;

    // Amp -> IR -> compressor -> tape, inserted after the voice mix. The
    // master volume ("gain") is applied separately after this chain.
    MasterFxChain masterFx;

    std::atomic<bool> presetFadeRequested{ false };
    bool presetFadeOutActive = false;
    int presetFadeOutAgeSamples = 0;

    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    void startNote(int midiNote, float velocity, int32_t clapNoteId = -1,
                   int16_t clapChannel = 0, int16_t clapPort = 0);
    void stopNote(int midiNote);
    void releaseVoicesForNote(int midiNote, int32_t clapNoteId = -1);
    void releaseSustainedNotes();
    void maybeTriggerGlobalLfoFadeOut();
    void startVoiceNow(Voice& v, int midiNote, float velocity, bool fadeIn = false,
                       int fillSamples = 0, float unisonPos = 0.0f,
                       int glideFromNote = -1, float unisonGain = 1.0f,
                       double lfoFreeOffset = 0.0,
                       double lfo2FreeOffset = 0.0,
                       double lfo3FreeOffset = 0.0,
                       float driveGainCurrent = -1.0f);
    void renderEngineBlock(Voice& v);
    void configureVoiceEngine(Voice& v, OscTrigger triggerMode);
    void switchVoiceFamily(Voice& v, int fillSamples);
    static OscillatorEngine& engineFor(Voice& v);
    static OscParameters parametersFor(const Voice& v);
    int availableSamples(const Voice& v) const;
    float readResampled(Voice& v);
    void readResampledStereo(Voice& v, float& left, float& right);
    void resetFilter(Voice& v);
    void syncRightFilterFromLeft(Voice& v);
    void resetParaphonicFilter();
    void startGlide(Voice& v, int midiNote, int fromNote = -1);
    int lastGlideNote = 60;
    bool legatoGlideAvailable = false;

    struct CachedParameters
    {
        // Mod-matrix slot parameters (source/dest/amount/enabled for the
        // 10 slots), cached like the single parameters so the per-block
        // read does not run 40 string-table lookups.
        std::array<std::atomic<float>*, 12> p_modSource{};
        std::array<std::atomic<float>*, 12> p_modDest{};
        std::array<std::atomic<float>*, 12> p_modAmount{};
        std::array<std::atomic<float>*, 12> p_modEnabled{};
        std::array<std::atomic<float>*, inputcurve::sourceCount>
            p_inputCurveShape{};
        std::array<std::atomic<float>*, inputcurve::sourceCount>
            p_inputCurveAmount{};
        std::array<std::atomic<float>*, inputcurve::sourceCount>
            p_inputCurveStretch{};
        std::array<std::atomic<float>*, kMacroCount> p_macro{};

        std::atomic<float>* p_ampAttack = nullptr;
        std::atomic<float>* p_ampAttackCurve = nullptr;
        std::atomic<float>* p_ampDecay = nullptr;
        std::atomic<float>* p_ampDecayCurve = nullptr;
        std::atomic<float>* p_ampEnvMode = nullptr;
        std::atomic<float>* p_ampRelease = nullptr;
        std::atomic<float>* p_ampReleaseCurve = nullptr;
        std::atomic<float>* p_ampSustain = nullptr;
        std::atomic<float>* p_auxAttack = nullptr;
        std::atomic<float>* p_auxAttackCurve = nullptr;
        std::atomic<float>* p_auxDecay = nullptr;
        std::atomic<float>* p_auxDecayCurve = nullptr;
        std::atomic<float>* p_auxEnvMode = nullptr;
        std::atomic<float>* p_auxRelease = nullptr;
        std::atomic<float>* p_auxReleaseCurve = nullptr;
        std::atomic<float>* p_auxSustain = nullptr;
        std::atomic<float>* p_bendRange = nullptr;
        std::atomic<float>* p_cascadeLpSubtype = nullptr;
        std::atomic<float>* p_cascadeSubtype = nullptr;
        std::atomic<float>* p_color = nullptr;
        std::atomic<float>* p_cutoff = nullptr;
        std::atomic<float>* p_detune = nullptr;
        std::atomic<float>* p_diodeSubtype = nullptr;
        std::atomic<float>* p_drive = nullptr;
        std::atomic<float>* p_envMode = nullptr;
        std::atomic<float>* p_filterAttack = nullptr;
        std::atomic<float>* p_filterAttackCurve = nullptr;
        std::atomic<float>* p_filterDecay = nullptr;
        std::atomic<float>* p_filterDecayCurve = nullptr;
        std::atomic<float>* p_filterEnvAmount = nullptr;
        std::atomic<float>* p_filterMode = nullptr;
        std::atomic<float>* p_filterRelease = nullptr;
        std::atomic<float>* p_filterReleaseCurve = nullptr;
        std::atomic<float>* p_filterSubtype = nullptr;
        std::atomic<float>* p_filterSustain = nullptr;
        std::atomic<float>* p_filterType = nullptr;
        std::atomic<float>* p_fineTuning = nullptr;
        std::atomic<float>* p_gain = nullptr;
        std::atomic<float>* p_glide = nullptr;
        std::atomic<float>* p_glideAlways = nullptr;
        std::atomic<float>* p_glideTime = nullptr;
        std::atomic<float>* p_harmonics = nullptr;
        std::atomic<float>* p_keytrack = nullptr;
        std::atomic<float>* p_ladderSubtype = nullptr;
        std::atomic<float>* p_latch = nullptr;
        std::atomic<float>* p_latchKill = nullptr;
        std::atomic<float>* p_lfo2Amount = nullptr;
        std::atomic<float>* p_lfo2Curve = nullptr;
        std::atomic<float>* p_lfo2Delay = nullptr;
        std::atomic<float>* p_lfo2Division = nullptr;
        std::atomic<float>* p_lfo2Fade = nullptr;
        std::atomic<float>* p_lfo2FadeOut = nullptr;
        std::atomic<float>* p_lfo2Free = nullptr;
        std::atomic<float>* p_lfo2OneShot = nullptr;
        std::atomic<float>* p_lfo2Mode = nullptr;
        std::atomic<float>* p_lfo2Rate = nullptr;
        std::atomic<float>* p_lfo2Round = nullptr;
        std::atomic<float>* p_lfo2Shape = nullptr;
        std::atomic<float>* p_lfo2Sync = nullptr;
        std::atomic<float>* p_lfo2ToAmp = nullptr;
        std::atomic<float>* p_lfo3Amount = nullptr;
        std::atomic<float>* p_lfo3Curve = nullptr;
        std::atomic<float>* p_lfo3Delay = nullptr;
        std::atomic<float>* p_lfo3Division = nullptr;
        std::atomic<float>* p_lfo3Fade = nullptr;
        std::atomic<float>* p_lfo3FadeOut = nullptr;
        std::atomic<float>* p_lfo3Free = nullptr;
        std::atomic<float>* p_lfo3OneShot = nullptr;
        std::atomic<float>* p_lfo3Mode = nullptr;
        std::atomic<float>* p_lfo3Rate = nullptr;
        std::atomic<float>* p_lfo3Round = nullptr;
        std::atomic<float>* p_lfo3Shape = nullptr;
        std::atomic<float>* p_lfo3Sync = nullptr;
        std::atomic<float>* p_lfo3ToAmp = nullptr;
        std::atomic<float>* p_lfoAmount = nullptr;
        std::atomic<float>* p_lfoCurve = nullptr;
        std::atomic<float>* p_lfoDelay = nullptr;
        std::atomic<float>* p_lfoDivision = nullptr;
        std::atomic<float>* p_lfoFade = nullptr;
        std::atomic<float>* p_lfoFadeOut = nullptr;
        std::atomic<float>* p_lfoFree = nullptr;
        std::atomic<float>* p_lfoOneShot = nullptr;
        std::atomic<float>* p_lfoMode = nullptr;
        std::atomic<float>* p_lfoRate = nullptr;
        std::atomic<float>* p_lfoRound = nullptr;
        std::atomic<float>* p_lfoShape = nullptr;
        std::atomic<float>* p_lfoSync = nullptr;
        std::atomic<float>* p_lfoToAmp = nullptr;
        std::atomic<float>* p_morph = nullptr;
        std::atomic<float>* p_noiseLevel = nullptr;
        std::atomic<float>* p_noiseTilt = nullptr;
        std::atomic<float>* p_noiseColor = nullptr;
        std::atomic<float>* p_noiseFilterMode = nullptr;
        std::atomic<float>* p_auxOscLevel = nullptr;
        std::atomic<float>* p_oscTrim = nullptr;
        std::atomic<float>* p_obxd2Subtype = nullptr;
        std::atomic<float>* p_obxd4Subtype = nullptr;
        std::atomic<float>* p_oscTrigger = nullptr;
        std::atomic<float>* p_oscFm = nullptr;
        std::atomic<float>* p_oscTriggerGate = nullptr;
        std::atomic<float>* p_envAmpStrength = nullptr;
        std::atomic<float>* p_envFilterStrength = nullptr;
        std::atomic<float>* p_envAuxStrength = nullptr;
        std::atomic<float>* p_envAmpTrig = nullptr;
        std::atomic<float>* p_envFilterTrig = nullptr;
        std::atomic<float>* p_envAuxTrig = nullptr;
        std::atomic<float>* p_seqNotes = nullptr;
        std::atomic<float>* p_seqPitch = nullptr;
        std::atomic<float>* p_plaitsDecay = nullptr;
        std::atomic<float>* p_plaitsLpgColour = nullptr;
        std::atomic<float>* p_plaitsLevel = nullptr;
        std::atomic<float>* p_plaitsFmAmount = nullptr;
        std::atomic<float>* p_plaitsTimbreAmount = nullptr;
        std::atomic<float>* p_plaitsMorphAmount = nullptr;
        std::atomic<float>* p_resonance = nullptr;
        std::atomic<float>* p_scopeLfo = nullptr;
        std::atomic<float>* p_scopePost = nullptr;
        std::atomic<float>* p_seqDivision = nullptr;
        std::atomic<float>* p_seqNotesMode = nullptr;
        std::atomic<float>* p_seqRange = nullptr;
        std::atomic<float>* p_seqRate = nullptr;
        std::atomic<float>* p_seqSync = nullptr;
        std::atomic<float>* p_shape = nullptr;
        std::atomic<float>* p_spread = nullptr;
        std::atomic<float>* p_stealMode = nullptr;
        std::atomic<float>* p_timbre = nullptr;
        std::atomic<float>* p_tuning = nullptr;
        std::atomic<float>* p_unison = nullptr;
        std::atomic<float>* p_velocityToAmp = nullptr;
        std::atomic<float>* p_velocityToCutoff = nullptr;
        std::atomic<float>* p_ampVolume = nullptr;
        std::atomic<float>* p_ampSat = nullptr;
        std::atomic<float>* p_pan = nullptr;
        std::atomic<float>* p_voiceCount = nullptr;
        std::atomic<float>* p_xpanderSubtype = nullptr;
    };
    CachedParameters cachedParam;

    // Cached raw parameter pointers for the sequencer steps. Resolved off the
    // audio thread so the per-chunk step logic neither allocates Strings nor
    // does map lookups in processBlock.
    std::array<std::atomic<float>*, 5> seqStepParams{};
    std::array<std::atomic<float>*, 5> seqStepOnParams{};
    void cacheParameterPointers();

    // Immutable parameter metadata cached once in cacheParameterPointers();
    // the per-block lookups would otherwise run string-table searches.
    juce::NormalisableRange<float> lfoRateRange;
    juce::NormalisableRange<float> lfo2RateRange;
    juce::NormalisableRange<float> lfo3RateRange;
    juce::RangedAudioParameter* cachedCutoffParam = nullptr;
#if defined(KLANG_CLAP_PROTOTYPE) && KLANG_CLAP_PROTOTYPE
    juce::NormalisableRange<float> clapFilterAttackRange;
    juce::NormalisableRange<float> clapFilterDecayRange;
    juce::NormalisableRange<float> clapFilterReleaseRange;
    juce::NormalisableRange<float> clapAmpAttackRange;
    juce::NormalisableRange<float> clapAmpDecayRange;
    juce::NormalisableRange<float> clapAmpReleaseRange;
    juce::NormalisableRange<float> clapAuxAttackRange;
    juce::NormalisableRange<float> clapAuxDecayRange;
    juce::NormalisableRange<float> clapAuxReleaseRange;
    juce::NormalisableRange<float> clapTuningRange;
#endif

    // Two-pole noise lowpass coefficients, indexed by the normalised noise
    // filter cutoff (0 = dark, 1 = fully open white noise), rebuilt in
    // prepareToPlay for the current sample rate. The last entry is 1.0 so the
    // open position passes white noise bit-exactly.
    static constexpr int kNoiseFilterTableSize = 1024;
    std::array<float, kNoiseFilterTableSize + 1> noiseFilterCoeffTable{};
    // TPT SVF coefficients (fixed Q) for the noise filter's BP/HP modes,
    // indexed by the same normalised cutoff as the legacy lowpass table.
    std::array<float, kNoiseFilterTableSize + 1> noiseFilterSvfa1Table{};
    std::array<float, kNoiseFilterTableSize + 1> noiseFilterSvfa2Table{};
    std::array<float, kNoiseFilterTableSize + 1> noiseFilterSvfa3Table{};

    // Buchla-style step sequencer (lives behind AMP ENV).
    float seqPhase = 0.0f;
    int seqIndex = 0;
    float seqValue = 0.0f;
    float seqRangeOffset = 0.0f;
    float glideTimeScale = 1.0f;

    // SEQ T (or the sequencer NOTES button): the sequencer sends notes of its
    // own. The last played key is the root, so the sequence transposes while
    // playing.
    std::atomic<int> seqRootNote{ 60 };
    int seqNote = -1;
    bool seqNoteActive = false;
    bool seqNoteModeActive = false;
    // True while note mode is active (NOTES button or SEQ T routed to
    // Notes/Pitch) and the sequencer is running: incoming MIDI notes only set
    // the sequence root instead of starting voices.
    bool seqMidiRootOnly = false;
    bool seqPendingNoteValid = false;
    int seqPendingNote = 60;
    bool lastTransportPlaying = false;

    // Scope ring buffer (audio thread only). Each write counts towards the
    // valid history, so switching the displayed source can hide old contents.
    // Only the buffer itself is written per sample; write position, valid
    // count and revision are published once per block in publishScopeHistory().
    void pushScopeSample(float value)
    {
        scopeBuffer[(size_t) scopeWriteCursor].store(
            std::isfinite(value) ? value : 0.0f, std::memory_order_relaxed);
        scopeWriteCursor = (scopeWriteCursor + 1) & (kScopeBufferSize - 1);

        if (scopeValidCursor < kScopeBufferSize)
            ++scopeValidCursor;

        scopeHistoryDirty = true;
    }

    void publishScopeHistory()
    {
        if (! scopeHistoryDirty)
            return;

        scopeHistoryDirty = false;
        scopeWritePos.store(scopeWriteCursor, std::memory_order_release);
        scopeValidSamples.store(scopeValidCursor, std::memory_order_release);
        scopeRevision.store(scopeRevision.load(std::memory_order_relaxed) + 1,
                            std::memory_order_relaxed);
    }

    void resetScopeHistory()
    {
        scopeWriteCursor = 0;
        scopeValidCursor = 0;
        scopeHistoryDirty = false;
        scopeWritePos.store(0, std::memory_order_release);
        scopeValidSamples.store(0, std::memory_order_release);
        scopeRevision.store(scopeRevision.load(std::memory_order_relaxed) + 1,
                            std::memory_order_relaxed);
    }

    void pushFilterSpectrumSample(float value)
    {
        const float clean = std::isfinite(value) ? value : 0.0f;
        filterSpectrumBuffer[(size_t) filterSpectrumWriteCursor].store(
            clean, std::memory_order_relaxed);
        filterSpectrumWriteCursor =
            (filterSpectrumWriteCursor + 1) & (kFilterSpectrumRingSize - 1);
        filterSpectrumBlockPeak =
            juce::jmax(filterSpectrumBlockPeak, std::abs(clean));
    }

    void commitFilterSpectrumWrite()
    {
        filterSpectrumWritePos.store(filterSpectrumWriteCursor,
                                     std::memory_order_release);
        filterSpectrumPeak.store(filterSpectrumBlockPeak,
                                 std::memory_order_relaxed);
        filterSpectrumBlockPeak = 0.0f;
    }
};
