#pragma once

#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>

#include <array>
#include <atomic>
#include <cmath>
#include <string_view>
#include <unordered_map>

// Master effect chain that sits between the voice mix and the final master
// volume:
//
//   amp (clean input gain) -> IR (convolution) -> comp (stereo) -> tape
//
// Every stage except the amp gain can be bypassed through its enable parameter.
// The class reads its values directly from the AudioProcessorValueTreeState, so
// the processor only has to feed it the mixed block.
class MasterFxChain
{
public:
    explicit MasterFxChain(juce::AudioProcessorValueTreeState& state);
    ~MasterFxChain() = default;

    void prepare(double sampleRate, int samplesPerBlock);
    void reset();

    // Host transport tempo, used by the synced wow/flutter rates. Values
    // outside the musical range are clamped.
    void setHostTempo(double bpm) { hostBpm = juce::jlimit(20.0, 300.0, bpm); }

    // Runtime-only Auto Gain assistants. While active, a change of the
    // relevant stage controls starts a short one-shot measurement; the
    // resulting gain is handed to the editor once (consume...), which writes
    // it into the normal Makeup/Output parameter. Input level changes alone
    // never retrigger the measurement.
    void setCompressorAutoGain(bool enabled) noexcept
    {
        compAutoGainRequested.store(enabled, std::memory_order_relaxed);
    }
    bool getCompressorAutoGain() const noexcept
    {
        return compAutoGainRequested.load(std::memory_order_relaxed);
    }
    bool consumeCompressorAutoGainValue(float& valueDb) noexcept
    {
        if (! compAutoGainValueReady.exchange(false, std::memory_order_acq_rel))
            return false;

        valueDb = compAutoGainValue.load(std::memory_order_relaxed);
        return true;
    }

    void setTapeAutoGain(bool enabled) noexcept
    {
        tapeAutoGainRequested.store(enabled, std::memory_order_relaxed);
    }
    bool getTapeAutoGain() const noexcept
    {
        return tapeAutoGainRequested.load(std::memory_order_relaxed);
    }
    bool consumeTapeAutoGainValue(float& valueDb) noexcept
    {
        if (! tapeAutoGainValueReady.exchange(false, std::memory_order_acq_rel))
            return false;

        valueDb = tapeAutoGainValue.load(std::memory_order_relaxed);
        return true;
    }

    // Additive modulation from the mod matrix. The processor aggregates the
    // per-voice values once per block and forwards them here; they are applied
    // on top of the parameters read in processTape().
    // Direct Multi parameter modulation delta (actual units) added in
    // readParam() for the listed Master FX parameters.
    void setParameterModulation(const char* id, float delta)
    {
        if (auto it = paramModDeltas.find(std::string_view(id));
            it != paramModDeltas.end())
            it->second = delta;
    }

    void setTapeModulation(float drive, float sat, float bias, float inGain,
                           float outGain, float wowDepth, float wowRate,
                           float wowVar, float wowDrift, float flutterDepth,
                           float flutterRate)
    {
        tapeDriveMod = drive;
        tapeSatMod = sat;
        tapeBiasMod = bias;
        tapeInGainMod = inGain;
        tapeOutGainMod = outGain;
        wowDepthMod = wowDepth;
        wowRateMod = wowRate;
        wowVarMod = wowVar;
        wowDriftMod = wowDrift;
        flutterDepthMod = flutterDepth;
        flutterRateMod = flutterRate;
    }

    // Test/inspection probe for the hysteresis core: runs the model with the
    // given parameters over an alternating field and returns the largest |M|
    // observed. Used by the unit tests to guard the |M| <= 20 invariant.
    static double tapeHysteresisProbeMaxMagnitude(double drive, double sat,
                                                  double width,
                                                  double fieldMagnitude,
                                                  double sampleRate);

    void process(juce::AudioBuffer<float>& buffer, int numSamples);

    // Live metering taps for the Master FX overlay (audio thread writes per
    // block, message thread reads). Peaks are linear, gain reduction in dB
    // (positive number = amount of reduction).
    float peekVoiceSumPeak() const noexcept
    {
        return voiceSumPeak.load(std::memory_order_relaxed);
    }
    float peekCompressorInputPeak() const noexcept
    {
        return compressorInputPeak.load(std::memory_order_relaxed);
    }
    float peekCompressorGainReductionDb() const noexcept
    {
        return compressorGainReductionDb.load(std::memory_order_relaxed);
    }

private:
    // Hysteresis model ported from ChowTape (Jatin Chowdhury, GPLv3); see
    // https://github.com/jatinchowdhury18/AnalogTapeModel
    //
    // RK2 midpoint solver of the tape magnetisation model. The state is kept
    // in double precision because the model is numerically sensitive at audio
    // rates; only the caller's input/output values are float.
    struct TapeHysteresis
    {
        void prepare(double sampleRate);
        void reset();

        // width is the hysteresis loop width (tapeBias: 0 = clean, 1 = max).
        void cook(double drive, double sat, double width);

        // Advances the model by one sample and returns M for the field H.
        double process(double H);

        // Advances two channels sample-synchronously (one model each). On
        // SSE2 targets both channels share one double-precision vector per
        // operation; the per-channel arithmetic is identical to process(),
        // so the results are bit-exact with two scalar runs. Falls back to
        // two scalar runs where SSE2 is unavailable.
        void processPair(TapeHysteresis& other, double* x0, double* x1,
                         int numSamples, double inGain, double makeup);

        // Parameters (updated by cook()).
        double M_s = 1.0, a = 0.25, c = 0.17, k = 0.47875, nc = 0.83;
        static constexpr double alpha = 1.6e-3;

        // Cached terms.
        double M_s_oa = 0.0, M_s_oa_talpha = 0.0, M_s_oa_tc = 0.0,
               M_s_oa_tc_talpha = 0.0, M_s_oaSq_tc_talpha = 0.0,
               M_s_oaSq_tc_talphaSq = 0.0;

        // State.
        double M_n1 = 0.0, H_n1 = 0.0, H_d_n1 = 0.0;
        double T = 1.0 / 48000.0;

    private:
        double hysteresisFunc(double M, double H, double H_d) const;
    };

    struct Compressor
    {
        void prepare(double sr);
        void reset();
        // The side-chain high-pass is fixed at 20 Hz (DC / subsonic protection
        // for the detector); it is no longer exposed as a parameter.
        void setParameters(float thresholdDb, float ratio,
                           float attackMs, float releaseMs);

        // Feedback topology: the detector looks at the previously compressed
        // signal, which makes the response program dependent.
        float process(float x) noexcept;

        // Shared-gain helper for stereo-linked mode: takes the detector
        // sample (typically max(|L|, |R|)), updates the envelope and returns
        // the gain without multiplying the audio signal.
        float processGain(float detectorSample) noexcept;

        double sampleRate = 48000.0;
        float attackCoeff = 0.0f;
        float releaseCoeff = 0.0f;
        float hpfCoeff = 0.0f;

        float thresholdDb = -20.0f;
        float ratio = 2.0f;

        float envelope = 0.0f;
        float feedbackGain = 1.0f;

        // Two cascaded one-pole low-pass stages, used as a 2-pole high-pass
        // in front of the detector.
        float lp1 = 0.0f;
        float lp2 = 0.0f;
    };

    // One complete tape loss filter state (speed-dependent FIR + head bump),
    // kept per channel. bypass selects the "Off" mode, which passes the signal
    // through without touching the FIR / head bump. Two of these are kept so a
    // speed change can crossfade from the old to the new response instead of
    // clicking.
    struct TapeLossState
    {
        bool bypass = true;
        std::array<juce::dsp::FIR::Filter<double>, 2> fir;
        std::array<juce::dsp::IIR::Filter<double>, 2> bump;

        void reset();
    };

    // Precomputed coefficients for the two non-off tape speeds (0 = 30 ips,
    // 1 = 15 ips) so switching tapeSpeed never allocates on the audio thread.
    struct TapeLossCoefficients
    {
        juce::dsp::FIR::Coefficients<double>::Ptr fir;
        juce::dsp::IIR::Coefficients<double>::Ptr bump;
    };

    // Cached APVTS raw-parameter pointers (resolved once in the constructor)
    // so the audio thread does not run a parameter-map lookup for every
    // readParam()/readBool() call.
    std::unordered_map<std::string_view, std::atomic<float>*> cachedParams;
    std::unordered_map<std::string_view, float> paramModDeltas;
    float readParam(const char* id, float fallback) const;
    bool readBool(const char* id, bool fallback) const;

    void prepareTapeLossCoefficients();

    int selectedIrPreset() const;
    bool loadIr(int presetIndex);
    void processSumVolume(juce::AudioBuffer<float>& buffer, int numSamples);
    void processIr(juce::AudioBuffer<float>& buffer, int numSamples, bool enabled);
    void processCompressor(juce::AudioBuffer<float>& buffer, int numSamples);
    void processTape(juce::AudioBuffer<float>& buffer, int numSamples,
                     bool enabled);

    // Builds the loss filter coefficients for the given speed mode into one of
    // the two state sets and clears its history. mode: 0 = Off, 1 = 30 ips,
    // 2 = 15 ips.
    void configureTapeLoss(int stateIndex, int speedMode);
    void processTapeLoss(juce::AudioBuffer<double>& buffer, int numSamples);

    juce::AudioProcessorValueTreeState& apvts;

    juce::dsp::Convolution convolution;
    double lastConvSampleRate = -1.0;
    int lastConvBlockSize = -1;
    juce::AudioBuffer<float> wetBuffer;

    // IR wet-path pre-delay (one line per channel) and the low cut that
    // follows the convolution. Both only ever touch wetBuffer.
    std::array<juce::dsp::DelayLine<
                   float, juce::dsp::DelayLineInterpolationTypes::Linear>,
               2> irPreDelayLine;
    std::array<juce::dsp::IIR::Filter<float>, 2> irLowCutFilter;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear>
        irPreDelaySmooth;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear>
        irLowCutSmooth;

    int loadedIrPreset = -1;
    bool irAvailable = false;
    bool irStageRunning = false;

    double currentSampleRate = 48000.0;
    int maximumBlockSize = 0;
    double hostBpm = 120.0;

    // Neutral input gain of the summed voices into the master effect chain
    // (Sum Volume, no saturation).
    // Live metering taps (linear peak before the compressor, positive dB
    // gain reduction for the current block).
    std::atomic<float> voiceSumPeak{ 0.0f };
    std::atomic<float> compressorInputPeak{ 0.0f };
    std::atomic<float> compressorGainReductionDb{ 0.0f };
    // Ballistic smoothing for the meter taps (fast attack, slow release) so
    // block-phase peak changes of a steady sine do not flicker the display.
    float compressorInputMeter = 0.0f;
    float compressorGainReductionMeter = 0.0f;
    float meterAttackCoeff = 0.0f;
    float meterReleaseCoeff = 0.0f;

    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> ampSmooth;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> irMixSmooth;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> compMakeupMidSmooth;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> compEnableSmooth;

    // Runtime-only compressor Auto Gain assistant: one-shot measurement
    // triggered by control changes, latched until the controls change again.
    std::atomic<bool> compAutoGainRequested { false };
    std::atomic<bool> compAutoGainValueReady { false };
    std::atomic<float> compAutoGainValue { 0.0f };
    bool compAutoGainWasActive = false;
    bool compAutoPrevEnabled = false;
    float compAutoPrevThr = 0.0f;
    float compAutoPrevRatio = 0.0f;
    float compAutoPrevAttack = 0.0f;
    float compAutoPrevRelease = 0.0f;
    bool compAutoMeasuring = false;
    int compAutoSettleRemaining = 0;
    int compAutoMeasureSamples = 0;
    double compAutoInPower = 0.0;
    double compAutoCompPower = 0.0;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> tapeDriveSmooth;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> tapeSatSmooth;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> tapeBiasSmooth;
    // 0 = saturation/hysteresis bypassed, 1 = full model (see processTape).
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> tapeSatWetSmooth;
    // 0 = IPS Off (no tone shelf), 1 = IPS 15/30 (shelf active).
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> tapeToneSmooth;
    // 0 = saturation bypassed (no DC blocker needed), 1 = hysteresis active.
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> tapeDcBlockSmooth;

    // Crossfade between the dry input and the processed tape stage, so
    // toggling the stage does not click.
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> tapeEnableSmooth;
    juce::AudioBuffer<float> tapeDryBuffer;

    // Runtime-only tape Auto Gain assistant: one-shot measurement triggered by
    // control changes, latched until the controls change again.
    std::atomic<bool> tapeAutoGainRequested { false };
    std::atomic<bool> tapeAutoGainValueReady { false };
    std::atomic<float> tapeAutoGainValue { 0.0f };
    bool tapeAutoGainWasActive = false;
    bool tapeAutoPrevEnabled = false;
    float tapeAutoPrevDrive = 0.0f;
    float tapeAutoPrevSat = 0.0f;
    float tapeAutoPrevBias = 0.0f;
    float tapeAutoPrevInGain = 0.0f;
    int tapeAutoPrevSpeed = 0;
    bool tapeAutoMeasuring = false;
    int tapeAutoSettleRemaining = 0;
    int tapeAutoMeasureSamples = 0;
    double tapeAutoInPower = 0.0;
    double tapeAutoPreOutPower = 0.0;

    // Additive mod-matrix modulation for the tape block (updated per block).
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

    // Wow/flutter: a modulated fractional delay after the tape saturation.
    // The depth slew values use multiplicative smoothing like ChowTape; they
    // are clamped to a small minimum so they never have to reach zero.
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> wowDepthSmooth;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> flutterDepthSmooth;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> wowGateSmooth;
    juce::AudioBuffer<float> delayBuffer;
    int delayWriteIndex = 0;
    double wowPhase = 0.0;
    double flutterPhase = 0.0;
    double flutterPhase2 = 0.0;
    double flutterPhase3 = 0.0;

    // Wow variance: Ornstein-Uhlenbeck noise added to the wow LFO.
    double ohNoiseState = 0.0;
    double ohNoiseLp = 0.0;
    double ohNoiseLpCoeff = 0.0;
    juce::Random wowRandom;

    bool delayActive = false;
    int delayWarmupSamples = 0;
    bool tapeStageRunning = false;
    // True while the hysteresis/oversampling block is skipped because
    // saturation is fully bypassed; used to reset the model on re-entry.
    bool tapeHysteresisBypassed = false;

    std::array<TapeHysteresis, 2> tapeHyst;

    // 2x oversampling around the hysteresis to avoid aliasing.
    juce::dsp::Oversampling<double> tapeOversampling{
        2, 2, juce::dsp::Oversampling<double>::filterHalfBandPolyphaseIIR};

    // High-shelf "brilliance" compensation, one per channel.
    juce::dsp::IIR::Filter<double> tapeToneFilter[2];
    juce::AudioBuffer<double> tapeDoubleBuffer;

    // Cached IIR coefficient objects. Both filters' coefficients are pure
    // functions of values that change only on knob moves (IR low cut) or
    // sample-rate changes (tape tone shelf), so the per-block assignment
    // reuses the same object instead of allocating a new
    // ReferenceCountedObject on the audio thread every block.
    juce::dsp::IIR::Coefficients<float>::Ptr irLowCutCoeffs;
    float irLowCutCoeffsHz = -1.0f;
    juce::dsp::IIR::Coefficients<double>::Ptr tapeToneCoeffs;

    // --- Idle bypass -----------------------------------------------------
    // After kIdleGateSeconds of bitwise-zero input every state variable of
    // the IR and tape stages is exactly zero: the convolution buffers after
    // the <= 565 ms IR tail, the pre-delay line after its capacity, the
    // hysteresis and its oversampler with H = 0, and the DC/tone/loss/head
    // bump filters flushed to zero by the denormal FTZ mode (the slowest is
    // the 20 Hz IR low-cut at <= 1.55 s). While the gate is active those
    // two stages are skipped and resume bit-exactly on the next non-zero
    // block. The compressor envelope needs ~27 s to reach exactly zero, so
    // the compressor and the cheap amp stage keep running on silence.
    // Wow/flutter phases, the OU noise draws and the per-block drift draw
    // keep advancing exactly like the running path, so a later re-entry is
    // identical. Any smoother ramp or stage transition observed during the
    // silence falls back to the full path for that block.
    // KLANG_NO_IDLE_BYPASS=1 disables the bypass for A/B null tests.
    static constexpr double kIdleGateSeconds = 2.0;
    int idleGateSamples = 96000;
    int idleSilentSamples = 0;
    bool idleBypassActive = false;

    void advanceIrSilence(juce::AudioBuffer<float>& buffer, int numSamples,
                          bool enabled);
    void advanceTapeSilence(juce::AudioBuffer<float>& buffer, int numSamples,
                            bool enabled);

    // One-pole DC blocker after the hysteresis stage (per channel).
    double dcBlockCoeff = 0.0;
    double dcBlockState[2] = { 0.0, 0.0 };

    // Tape speed loss filter (ChowTape port, native rate, after hysteresis).
    // tapeLossActive selects the state that currently drives the output; a
    // speed change builds the other state and crossfades over
    // tapeLossFadeLength samples.
    std::array<TapeLossState, 2> tapeLoss;
    std::array<TapeLossCoefficients, 2> tapeLossCoeffs;
    int tapeLossActive = 0;
    int tapeLossFadeCount = 0;
    int tapeLossFadeLength = 1024;
    int tapeSpeedMode = 1; // 0 = Off, 1 = 30 ips, 2 = 15 ips
    juce::AudioBuffer<double> tapeLossFadeBuffer;

    // Stereo-mode compressor state: one L/R-linked detector and one shared
    // gain for both channels.
    Compressor compStereo;
    bool wasCompEnabled = false;
};
