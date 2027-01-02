#include "MasterFx.h"

#include "EnvVar.h"
#include "IrCatalog.h"
#include "KlangIRsData.h"

#include <algorithm>
#include <cstdlib>
#include <limits>
#include <vector>

#if defined(_M_X64) || defined(_M_AMD64) || defined(__SSE2__) \
    || (defined(_M_IX86_FP) && _M_IX86_FP >= 2)
#define KLANG_MASTERFX_SSE2 1
#include <emmintrin.h>
#else
#define KLANG_MASTERFX_SSE2 0
#endif

namespace
{
struct IrBinaryResource
{
    const char* data = nullptr;
    int size = 0;
};

// Order matches klangir::presetNames() in IrCatalog.h.
IrBinaryResource irResourceFor(int presetIndex)
{
    switch (presetIndex)
    {
        case 0:
            return { KlangIRs::small_tiled_wav,
                     KlangIRs::small_tiled_wavSize };
        case 1:
            return { KlangIRs::small_wooden_wav,
                     KlangIRs::small_wooden_wavSize };
        case 2:
            return { KlangIRs::studio_a_wav, KlangIRs::studio_a_wavSize };
        case 3:
            return { KlangIRs::studio_b_close_wav,
                     KlangIRs::studio_b_close_wavSize };
        case 4:
        default:
            return { KlangIRs::studio_c_wav, KlangIRs::studio_c_wavSize };
    }
}

// The factory impulse responses embedded in resources/irs/ are already
// trimmed to the 565 ms IR window, faded to zero and normalised to unit energy
// per channel (sum of squares = 1). For broadband material the convolved wet
// signal therefore has roughly the same RMS as the dry input, which is what
// makes the equal-power dry/wet crossfade level-neutral.

// Wow/flutter delay line. The modulation is a modulated fractional delay
// after the hysteresis stage; the line also has to hold the largest delay the
// wow (offset + swing + variance noise) and flutter (offset + three partials)
// terms can request. The * 1000 / sampleRate factors in the LFO amplitudes
// cancel against the conversion in processTape(), so this is a plain sample
// count: 2 * 1000 (wow), 350 (flutter offset), 230 + 80 + 99 (flutter
// partials) and some headroom for the variance noise.
constexpr int kWowFlutterDelayCapacity = 4096;

constexpr double kWowDepthSlewMin = 0.001; // keeps multiplicative slew valid
constexpr double kWowNoiseCutoffHz = 10.0;

// Fixed physical tape dimensions of the speed-dependent loss filter, ported
// from ChowTape (Jatin Chowdhury, AnalogTapeModel, GPLv3). Only the tape speed
// is variable; everything else uses the original geometry.
constexpr double kTapeSpacing   = 2.0e-6;   // m
constexpr double kTapeThickness = 10.0e-6;  // m
constexpr double kTapeGap       = 5.0e-6;   // m
constexpr double kInchToMetre   = 0.0254;   // 1 ips = 0.0254 m/s

// Impulse response of the CHOWTape loss model at the given tape speed. The
// magnitude response (spacing, thickness and gap loss) is evaluated on the
// positive half of the spectrum, mirrored to a symmetric spectrum and turned
// into a symmetric linear-phase FIR with an inverse DFT.
std::vector<double> makeTapeLossTaps(double sampleRate, double speedIps)
{
    const int order = juce::jmax(
        2, (int)std::lround(64.0 * sampleRate / 44100.0));

    const double fs = juce::jmax(1.0, sampleRate);
    const double speed = juce::jmax(1.0, speedIps) * kInchToMetre;
    const double twoPi = juce::MathConstants<double>::twoPi;
    const double binWidth = fs / (double)order;

    std::vector<double> spectrum((size_t)order, 0.0);
    std::vector<double> taps((size_t)order, 0.0);

    for (int k = 0; k < order / 2; ++k)
    {
        const double freq = (double)k * binWidth;
        const double waveNumber =
            twoPi * juce::jmax(freq, 20.0) / speed;
        const double thickTimesK = waveNumber * kTapeThickness;
        const double kGapOverTwo = waveNumber * kTapeGap * 0.5;

        // Both denominators are positive (freq is clamped to >= 20 Hz).
        double h = std::exp(-waveNumber * kTapeSpacing);
        h *= (1.0 - std::exp(-thickTimesK)) / thickTimesK;
        h *= std::sin(kGapOverTwo) / kGapOverTwo;

        spectrum[(size_t)k] = h;
        spectrum[(size_t)(order - k - 1)] = h;
    }

    for (int n = 0; n < order / 2; ++n)
    {
        double acc = 0.0;

        for (int k = 0; k < order; ++k)
            acc += spectrum[(size_t)k]
                   * std::cos(twoPi * (double)k * (double)n / (double)order);

        acc /= (double)order;

        taps[(size_t) (order / 2) + (size_t) n] = acc;
        taps[(size_t) (order / 2) - (size_t) n] = acc;
    }

    return taps;
}

// Alpha-transform derivative used by the hysteresis solver.
double hysteresisDeriv(double xN, double xN1, double xdN1, double T)
{
    constexpr double dAlpha = 0.75;
    return ((1.0 + dAlpha) / T) * (xN - xN1) - dAlpha * xdN1;
}

// Odd, stateless input-drive saturation used by processAmp for Amp Volume
// above 0 dB (see the cached tanh terms there): the gain rise above unity
// feeds an increasingly driven tanh stage; normalising by tanh(g * drive)
// keeps the ceiling bounded while preserving the small-signal gain. A small
// positive bias makes the positive and negative half-waves compress
// differently, adding even harmonics (mainly the 2nd) for a warmer, rounder
// coloration; the DC offset is removed after the stage.
} // namespace

MasterFxChain::MasterFxChain(juce::AudioProcessorValueTreeState& state)
    : apvts(state)
{
    static constexpr const char* ids[] = {
        "sumVolume", "masterFxEnabled", "irEnabled", "irMix", "irPreDelay",
        "irLowCut", "irModel", "compEnabled", "compThrMid", "compRatioMid",
        "compAttackMid", "compReleaseMid", "compMakeupMid", "tapeEnabled",
        "tapeDrive", "tapeSaturation", "tapeBias", "tapeInGain", "tapeOutGain",
        "tapeSpeed", "wowDepth", "wowRate", "wowSync", "wowDivision",
        "wowVariance", "wowDrift", "flutterDepth", "flutterRate", "flutterSync",
        "flutterDivision" };

    cachedParams.reserve(std::size(ids));

    for (const auto* id : ids)
        cachedParams.emplace(std::string_view(id),
                             apvts.getRawParameterValue(id));

    for (const auto* id : { "sumVolume", "irPreDelay", "irLowCut", "irMix",
                            "compThrMid", "compRatioMid", "compAttackMid",
                            "compReleaseMid", "compMakeupMid", "tapeInGain",
                            "tapeOutGain" })
        paramModDeltas.emplace(std::string_view(id), 0.0f);
}

float MasterFxChain::readParam(const char* id, float fallback) const
{
    if (const auto it = cachedParams.find(std::string_view(id));
        it != cachedParams.end() && it->second != nullptr)
    {
        float value = it->second->load();

        if (const auto mod = paramModDeltas.find(std::string_view(id));
            mod != paramModDeltas.end())
            value += mod->second;

        return value;
    }

    return fallback;
}

bool MasterFxChain::readBool(const char* id, bool fallback) const
{
    return readParam(id, fallback ? 1.0f : 0.0f) > 0.5f;
}

void MasterFxChain::prepare(double sampleRate, int samplesPerBlock)
{
    currentSampleRate = sampleRate;
    maximumBlockSize = juce::jmax(1, samplesPerBlock);

    idleGateSamples = juce::roundToInt(sampleRate * kIdleGateSeconds);
    idleSilentSamples = 0;
    idleBypassActive = false;

    ampSmooth.reset(sampleRate, 0.02);
    ampSmooth.setCurrentAndTargetValue(
        juce::jlimit(0.0f, 2.0f, readParam("sumVolume", 1.0f)));
    voiceSumPeak.store(0.0f, std::memory_order_relaxed);
    compressorInputPeak.store(0.0f, std::memory_order_relaxed);
    compressorGainReductionDb.store(0.0f, std::memory_order_relaxed);
    compressorInputMeter = 0.0f;
    compressorGainReductionMeter = 0.0f;
    meterAttackCoeff = 1.0f - std::exp(
        -1.0f / (0.001f * juce::jmax(1.0f, (float) sampleRate)));
    meterReleaseCoeff = 1.0f - std::exp(
        -1.0f / (0.300f * juce::jmax(1.0f, (float) sampleRate)));

    irMixSmooth.reset(sampleRate, 0.05);
    irMixSmooth.setCurrentAndTargetValue(0.0f);

    tapeDriveSmooth.reset(sampleRate, 0.02);
    tapeDriveSmooth.setCurrentAndTargetValue(
        juce::jlimit(0.2f, 1.0f, readParam("tapeDrive", 0.2f)));
    tapeSatSmooth.reset(sampleRate, 0.02);
    tapeSatSmooth.setCurrentAndTargetValue(
        juce::jlimit(0.0f, 1.0f, readParam("tapeSaturation", 0.25f)));
    tapeBiasSmooth.reset(sampleRate, 0.02);
    tapeBiasSmooth.setCurrentAndTargetValue(
        juce::jlimit(0.0f, 1.0f, readParam("tapeBias", 0.0f)));

    wowDepthSmooth.reset(sampleRate, 0.05);
    flutterDepthSmooth.reset(sampleRate, 0.05);
    wowGateSmooth.reset(sampleRate, 0.01);

    const float wowDepth =
        juce::jlimit(0.0f, 1.0f, readParam("wowDepth", 0.0f));
    const float flutterDepth =
        juce::jlimit(0.0f, 1.0f, readParam("flutterDepth", 0.3f));

    // The slew values follow the same non-linear depth curves as the LFOs.
    wowDepthSmooth.setCurrentAndTargetValue((float)juce::jmax(
        kWowDepthSlewMin, std::pow((double)wowDepth, 3.0)));
    flutterDepthSmooth.setCurrentAndTargetValue((float)juce::jmax(
        kWowDepthSlewMin,
        std::sqrt(std::pow((double)flutterDepth, 3.0) * 81.0 / 625.0)));
    wowGateSmooth.setCurrentAndTargetValue(
        wowDepth > 1.0e-6f || flutterDepth > 1.0e-6f ? 1.0f : 0.0f);

    delayBuffer.setSize(2, kWowFlutterDelayCapacity, false, true, false);
    delayBuffer.clear();
    delayWriteIndex = 0;
    wowPhase = 0.0;
    flutterPhase = 0.0;
    flutterPhase2 = 0.0;
    flutterPhase3 = 0.0;
    delayActive = false;

    ohNoiseState = 0.0;
    ohNoiseLp = 0.0;
    ohNoiseLpCoeff = 1.0 - std::exp(
                                -juce::MathConstants<double>::twoPi
                                    * kWowNoiseCutoffHz
                                    / juce::jmax(1.0, sampleRate));

    tapeStageRunning = false;

    for (auto& hyst : tapeHyst)
        hyst.prepare(sampleRate * 2.0);

    // The hysteresis runs at twice the native rate, so its oversampling stage
    // has to be prepared for the largest block the host can send.
    tapeOversampling.initProcessing((size_t)maximumBlockSize);
    tapeDoubleBuffer.setSize(2, maximumBlockSize * 2, false, true, false);
    tapeDoubleBuffer.clear();

    dcBlockCoeff = 1.0 - std::exp(-juce::MathConstants<double>::twoPi * 35.0
                                  / juce::jmax(1.0, sampleRate));
    dcBlockState[0] = 0.0;
    dcBlockState[1] = 0.0;

    tapeLossFadeLength = juce::jmax(1024, maximumBlockSize);
    tapeLossFadeBuffer.setSize(2, tapeLossFadeLength, false, true, false);
    tapeLossFadeBuffer.clear();
    tapeLossFadeCount = 0;
    tapeLossActive = 0;
    tapeSpeedMode = juce::jlimit(
        0, 2, juce::roundToInt(readParam("tapeSpeed", 0.0f)));
    // All filter coefficient objects are prepared here, off the audio thread:
    // tape loss (both speed modes), the fixed tape tone shelf and the IR low
    // cut. processTape()/processIr() only assign the cached pointers or update
    // the preallocated low-cut coefficients in place.
    prepareTapeLossCoefficients();
    configureTapeLoss(0, tapeSpeedMode);
    tapeLoss[1].reset();
    tapeToneCoeffs = juce::dsp::IIR::Coefficients<double>::makeHighShelf(
        sampleRate, 7000.0, 0.707, juce::Decibels::decibelsToGain(6.0));

    tapeDryBuffer.setSize(2, maximumBlockSize, false, true, false);
    tapeDryBuffer.clear();

    wetBuffer.setSize(2, maximumBlockSize, false, true, false);
    wetBuffer.clear();

    // The wet path needs 50 ms of pre-delay plus the largest block the host
    // can send. Each channel uses its own (mono) delay line.
    const int maxPreDelaySamples =
        juce::roundToInt(0.050 * sampleRate) + maximumBlockSize;

    for (auto& line : irPreDelayLine)
    {
        line.setMaximumDelayInSamples(juce::jmax(4, maxPreDelaySamples));
        line.prepare(
            {sampleRate, (juce::uint32)maximumBlockSize, 1});
    }

    irPreDelaySmooth.reset(sampleRate, 0.02);
    irPreDelaySmooth.setCurrentAndTargetValue(
        juce::jlimit(0.0f, 50.0f, readParam("irPreDelay", 15.0f))
        * (float)sampleRate / 1000.0f);

    irLowCutSmooth.reset(sampleRate, 0.02);
    irLowCutSmooth.setCurrentAndTargetValue(
        juce::jlimit(20.0f, 1000.0f, readParam("irLowCut", 53.0f)));
    {
        const float initialLowCut = juce::jlimit(
            20.0f, (float)currentSampleRate * 0.45f,
            irLowCutSmooth.getCurrentValue());
        irLowCutCoeffs = juce::dsp::IIR::Coefficients<float>::makeHighPass(
            currentSampleRate, initialLowCut, 0.7071f);
        irLowCutCoeffsHz = initialLowCut;
    }

    // Fresh instances clear any stale filter state.
    irLowCutFilter[0] = juce::dsp::IIR::Filter<float>();
    irLowCutFilter[1] = juce::dsp::IIR::Filter<float>();

    compStereo.prepare(sampleRate);
    wasCompEnabled = false;

    compMakeupMidSmooth.reset(sampleRate, 0.02);
    compMakeupMidSmooth.setCurrentAndTargetValue(juce::jlimit(
        -12.0f, 24.0f, readParam("compMakeupMid", 1.1f)));
    compAutoGainWasActive = false;
    compAutoPrevEnabled = false;
    compAutoPrevThr = compAutoPrevRatio = 0.0f;
    compAutoPrevAttack = compAutoPrevRelease = 0.0f;
    compAutoMeasuring = false;
    compAutoSettleRemaining = 0;
    compAutoMeasureSamples = 0;
    compAutoInPower = 0.0;
    compAutoCompPower = 0.0;

    compEnableSmooth.reset(sampleRate, 0.02);
    const bool compActive = readBool("compEnabled", true)
                            && readBool("masterFxEnabled", true);
    compEnableSmooth.setCurrentAndTargetValue(compActive ? 1.0f : 0.0f);

    tapeEnableSmooth.reset(sampleRate, 0.03);
    tapeEnableSmooth.setCurrentAndTargetValue(
        readBool("tapeEnabled", true)
                && readBool("masterFxEnabled", true)
            ? 1.0f
            : 0.0f);
    tapeAutoGainWasActive = false;
    tapeAutoPrevEnabled = false;
    tapeAutoPrevDrive = tapeAutoPrevSat = tapeAutoPrevBias = 0.0f;
    tapeAutoPrevInGain = 0.0f;
    tapeAutoPrevSpeed = 0;
    tapeAutoMeasuring = false;
    tapeAutoSettleRemaining = 0;
    tapeAutoMeasureSamples = 0;
    tapeAutoInPower = 0.0;
    tapeAutoPreOutPower = 0.0;

    tapeSatWetSmooth.reset(sampleRate, 0.01);
    const float initialSat =
        juce::jlimit(0.0f, 1.0f, readParam("tapeSaturation", 0.25f));
    tapeSatWetSmooth.setCurrentAndTargetValue(initialSat <= 1.0e-6f ? 0.0f
                                                                   : 1.0f);

    tapeToneSmooth.reset(sampleRate, 0.02);
    tapeToneSmooth.setCurrentAndTargetValue(
        juce::jlimit(0, 2, juce::roundToInt(readParam("tapeSpeed", 0.0f)))
                == 0
            ? 0.0f
            : 1.0f);

    tapeDcBlockSmooth.reset(sampleRate, 0.01);
    tapeDcBlockSmooth.setCurrentAndTargetValue(initialSat <= 1.0e-6f ? 0.0f
                                                                    : 1.0f);

    const int selectedIr = selectedIrPreset();
    const bool reloadedIr = selectedIr != loadedIrPreset || !irAvailable;

    if (reloadedIr)
        loadIr(selectedIr);

    if (reloadedIr || lastConvSampleRate != sampleRate
        || lastConvBlockSize != maximumBlockSize)
    {
        juce::dsp::ProcessSpec spec;
        spec.sampleRate = sampleRate;
        spec.maximumBlockSize = (juce::uint32)maximumBlockSize;
        spec.numChannels = 2;
        convolution.prepare(spec);
        lastConvSampleRate = sampleRate;
        lastConvBlockSize = maximumBlockSize;
    }

    // Convolution::prepare() does not clear its FFT state, so a host re-entry
    // can otherwise produce a start-up noise burst.
    convolution.reset();
    irStageRunning = false;
}

void MasterFxChain::reset()
{
    convolution.reset();
    compStereo.reset();

    idleSilentSamples = 0;
    idleBypassActive = false;

    wetBuffer.clear();
    delayBuffer.clear();
    delayWriteIndex = 0;
    wowPhase = 0.0;
    flutterPhase = 0.0;
    flutterPhase2 = 0.0;
    flutterPhase3 = 0.0;
    delayActive = false;
    ohNoiseState = 0.0;
    ohNoiseLp = 0.0;
    tapeStageRunning = false;
    tapeHysteresisBypassed = false;
    irStageRunning = false;
    // The processor sets these again on the next block; clearing them avoids
    // stale modulation after a reset while the tape stage is not running.
    voiceSumPeak.store(0.0f, std::memory_order_relaxed);
    compressorInputPeak.store(0.0f, std::memory_order_relaxed);
    compressorGainReductionDb.store(0.0f, std::memory_order_relaxed);
    compressorInputMeter = 0.0f;
    compressorGainReductionMeter = 0.0f;
    tapeDriveMod = 0.0f;
    tapeSatMod = 0.0f;
    tapeBiasMod = 0.0f;
    tapeInGainMod = 0.0f;
    tapeOutGainMod = 0.0f;
    wowDepthMod = 0.0f;
    wowRateMod = 0.0f;
    wowVarMod = 0.0f;
    wowDriftMod = 0.0f;
    flutterDepthMod = 0.0f;
    flutterRateMod = 0.0f;

    for (auto& hyst : tapeHyst)
        hyst.reset();

    tapeOversampling.reset();

    // IIR::Filter has no reset(); constructing a fresh one clears its state.
    tapeToneFilter[0] = juce::dsp::IIR::Filter<double>();
    tapeToneFilter[1] = juce::dsp::IIR::Filter<double>();

    for (auto& line : irPreDelayLine)
        line.reset();

    irLowCutFilter[0] = juce::dsp::IIR::Filter<float>();
    irLowCutFilter[1] = juce::dsp::IIR::Filter<float>();

    tapeLossFadeCount = 0;
    tapeLossActive = 0;
    tapeSpeedMode = juce::jlimit(
        0, 2, juce::roundToInt(readParam("tapeSpeed", 0.0f)));
    configureTapeLoss(0, tapeSpeedMode);
    tapeLoss[1].reset();
    tapeLossFadeBuffer.clear();
    tapeToneSmooth.setCurrentAndTargetValue(tapeSpeedMode == 0 ? 0.0f : 1.0f);
    tapeDcBlockSmooth.setCurrentAndTargetValue(
        juce::jlimit(0.0f, 1.0f, readParam("tapeSaturation", 0.25f))
                <= 1.0e-6f
            ? 0.0f
            : 1.0f);

    dcBlockState[0] = 0.0;
    dcBlockState[1] = 0.0;
    compMakeupMidSmooth.setCurrentAndTargetValue(juce::jlimit(
        -12.0f, 24.0f, readParam("compMakeupMid", 1.1f)));
    compAutoGainWasActive = false;
    compAutoPrevEnabled = false;
    compAutoPrevThr = compAutoPrevRatio = 0.0f;
    compAutoPrevAttack = compAutoPrevRelease = 0.0f;
    compAutoMeasuring = false;
    compAutoSettleRemaining = 0;
    compAutoMeasureSamples = 0;
    compAutoInPower = 0.0;
    compAutoCompPower = 0.0;
    compEnableSmooth.reset(currentSampleRate, 0.02);
    compEnableSmooth.setCurrentAndTargetValue(
        readBool("compEnabled", true)
                && readBool("masterFxEnabled", true)
            ? 1.0f
            : 0.0f);
    tapeEnableSmooth.reset(currentSampleRate, 0.03);
    tapeEnableSmooth.setCurrentAndTargetValue(
        readBool("tapeEnabled", true)
                && readBool("masterFxEnabled", true)
            ? 1.0f
            : 0.0f);
    tapeAutoGainWasActive = false;
    tapeAutoPrevEnabled = false;
    tapeAutoPrevDrive = tapeAutoPrevSat = tapeAutoPrevBias = 0.0f;
    tapeAutoPrevInGain = 0.0f;
    tapeAutoPrevSpeed = 0;
    tapeAutoMeasuring = false;
    tapeAutoSettleRemaining = 0;
    tapeAutoMeasureSamples = 0;
    tapeAutoInPower = 0.0;
    tapeAutoPreOutPower = 0.0;
    wasCompEnabled = false;
}

int MasterFxChain::selectedIrPreset() const
{
    return juce::jlimit(
        0, klangir::presetCount - 1,
        juce::roundToInt(readParam("irModel",
                                   (float)klangir::defaultPresetIndex)));
}

bool MasterFxChain::loadIr(int presetIndex)
{
    loadedIrPreset = juce::jlimit(0, klangir::presetCount - 1, presetIndex);
    irAvailable = false;

    const auto resource = irResourceFor(loadedIrPreset);

    if (resource.data == nullptr || resource.size <= 0)
    {
        juce::Logger::writeToLog("MasterFx: IR resource missing for preset "
                                 + juce::String(loadedIrPreset)
                                 + " - IR stage disabled.");
        return false;
    }

    // The embedded WAVs are already trimmed/faded/normalised to unit energy per
    // channel. Convolution decodes and resamples the memory buffer on its
    // background thread and crossfades to the new engine, so switching presets
    // is wait-free on the audio thread.
    convolution.loadImpulseResponse(
        resource.data, (size_t)resource.size,
        juce::dsp::Convolution::Stereo::yes,
        juce::dsp::Convolution::Trim::yes,
        (size_t)0,
        juce::dsp::Convolution::Normalise::no);

    irAvailable = true;
    return true;
}

void MasterFxChain::process(juce::AudioBuffer<float>& buffer, int numSamples)
{
    if (numSamples <= 0 || buffer.getNumChannels() == 0)
        return;

    numSamples = juce::jmin(numSamples, buffer.getNumSamples());

    if (numSamples <= 0)
        return;

    // The IR selector is a regular host parameter, so pick up preset loads,
    // host automation and UI changes here. Convolution crossfades to the new
    // engine once it is ready.
    const int selectedIr = selectedIrPreset();

    if (selectedIr != loadedIrPreset)
        loadIr(selectedIr);

    // Bitwise-zero scan of the voice mix, early exit on the first non-zero
    // sample. Feeds only the idle bypass decision; with the bypass
    // disabled (KLANG_NO_IDLE_BYPASS) the scan is skipped entirely.
    static const bool idleBypassDisabled =
        klang::env::flag("KLANG_NO_IDLE_BYPASS");

    bool inputSilent = !idleBypassDisabled;

    if (inputSilent)
    {
        const int silentChannels = buffer.getNumChannels();

        for (int ch = 0; ch < silentChannels && inputSilent; ++ch)
        {
            const float* samples = buffer.getReadPointer(ch);

            for (int i = 0; i < numSamples; ++i)
            {
                if (samples[i] != 0.0f)
                {
                    inputSilent = false;
                    break;
                }
            }
        }
    }

    if (!inputSilent)
    {
        idleSilentSamples = 0;

        if (idleBypassActive)
            idleBypassActive = false;
    }
    else if (!idleBypassActive)
    {
        // Cap the counter at the gate threshold; once the bypass is active
        // the count no longer matters and cannot overflow.
        idleSilentSamples = juce::jmin(idleGateSamples,
                                       idleSilentSamples + numSamples);

        if (idleSilentSamples >= idleGateSamples)
            idleBypassActive = true;
    }

    const bool masterOn = readBool("masterFxEnabled", true);
    const bool irEnabled = readBool("irEnabled", true) && masterOn;

    processSumVolume(buffer, numSamples);

    if (idleBypassActive)
        advanceIrSilence(buffer, numSamples, irEnabled);
    else
        processIr(buffer, numSamples, irEnabled);

    // Always call: the compressor needs to see bypass transitions so it can
    // reset its detector before being enabled again.
    processCompressor(buffer, numSamples);

    const bool tapeOn = readBool("tapeEnabled", true) && masterOn;

    if (idleBypassActive)
        advanceTapeSilence(buffer, numSamples, tapeOn);
    else
        processTape(buffer, numSamples, tapeOn);

    // Last line of defence for every stage.
    for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
    {
        auto* samples = buffer.getWritePointer(ch);

        for (int i = 0; i < numSamples; ++i)
        {
            if (!std::isfinite(samples[i]))
                samples[i] = 0.0f;

            samples[i] = juce::jlimit(-4.0f, 4.0f, samples[i]);
        }
    }
}

void MasterFxChain::processSumVolume(juce::AudioBuffer<float>& buffer,
                                     int numSamples)
{
    // Neutral gain of the summed voices into the master effect chain. The
    // saturating voice amp lives per voice in the processor (Amp Volume +
    // Amp Sat).
    ampSmooth.setTargetValue(
        juce::jlimit(0.0f, 2.0f, readParam("sumVolume", 1.0f)));

    const int numChannels = buffer.getNumChannels();
    float blockPeak = 0.0f;

    for (int i = 0; i < numSamples; ++i)
    {
        const float gain = juce::jmax(0.0f, ampSmooth.getNextValue());

        for (int ch = 0; ch < numChannels; ++ch)
        {
            const float x = buffer.getSample(ch, i);
            const float y = x * gain;
            blockPeak = juce::jmax(blockPeak, std::abs(std::isfinite(y) ? y : 0.0f));
            buffer.setSample(ch, i, std::isfinite(y) ? y : 0.0f);
        }
    }

    voiceSumPeak.store(blockPeak, std::memory_order_relaxed);
}

void MasterFxChain::processIr(juce::AudioBuffer<float>& buffer, int numSamples,
                              bool enabled)
{
    const float target = enabled
                             ? juce::jlimit(
                                   0.0f, 25.0f,
                                   readParam("irMix", 10.0f)) * 0.01f
                             : 0.0f;

    irMixSmooth.setTargetValue(target);

    // Wet-path pre-delay (in samples) and low cut. Both are smoothed so
    // turning the knobs does not zipper.
    irPreDelaySmooth.setTargetValue(
        juce::jlimit(0.0f, 50.0f, readParam("irPreDelay", 15.0f))
        * (float)currentSampleRate / 1000.0f);
    irLowCutSmooth.setTargetValue(
        juce::jlimit(20.0f, 1000.0f, readParam("irLowCut", 53.0f)));

    if (!irAvailable)
    {
        irMixSmooth.skip(numSamples);
        irPreDelaySmooth.skip(numSamples);
        irLowCutSmooth.skip(numSamples);
        irStageRunning = false;
        return;
    }

    // Once the wet mix has faded to zero (stage disabled or mix at 0), skip
    // the convolution, pre-delay and low-cut entirely. Re-engaging resets the
    // wet state so no stale tail from before the bypass leaks in.
    const bool wantProcess =
        target > 1.0e-6f || irMixSmooth.getCurrentValue() > 1.0e-4f;

    if (!wantProcess)
    {
        irMixSmooth.skip(numSamples);
        irPreDelaySmooth.skip(numSamples);
        irLowCutSmooth.skip(numSamples);
        irStageRunning = false;
        return;
    }

    if (!irStageRunning)
    {
        convolution.reset();

        for (auto& line : irPreDelayLine)
            line.reset();

        irLowCutFilter[0] = juce::dsp::IIR::Filter<float>();
        irLowCutFilter[1] = juce::dsp::IIR::Filter<float>();
        irStageRunning = true;
    }

    const int numChannels = buffer.getNumChannels();
    const int wetChannels = juce::jmin(2, numChannels);

    if (wetBuffer.getNumSamples() < numSamples)
        wetBuffer.setSize(2, numSamples, false, true, false);

    for (int ch = 0; ch < wetChannels; ++ch)
        wetBuffer.copyFrom(ch, 0, buffer, ch, 0, numSamples);

    // Mono input: feed the same signal to both wet channels.
    if (wetChannels == 1)
        wetBuffer.copyFrom(1, 0, wetBuffer, 0, 0, numSamples);

    juce::dsp::AudioBlock<float> wetBlock(wetBuffer);
    auto subBlock = wetBlock.getSubBlock(0, (size_t)numSamples);
    juce::dsp::ProcessContextReplacing<float> context(subBlock);

    convolution.process(context);

    // Wet path only: pre-delay, then a 2-pole low cut. The dry side of the
    // equal-power crossfade below stays untouched. The coefficients are
    // rebuilt only when the (block-final) cutoff value actually changes.
    const float lowCut = juce::jlimit(
        20.0f, (float)currentSampleRate * 0.45f,
        irLowCutSmooth.skip(numSamples));

    if (lowCut != irLowCutCoeffsHz && irLowCutCoeffs != nullptr)
    {
        const auto coeffs =
            juce::dsp::IIR::ArrayCoefficients<float>::makeHighPass(
                currentSampleRate, lowCut, 0.7071f);

        // ArrayCoefficients returns the raw {b0, b1, b2, a0, a1, a2} set,
        // while Coefficients stores the five a0-normalised values
        // {b0, b1, b2, a1, a2} without a0. Copying all six entries directly
        // into the five-element coefficient array would shift the
        // denominator and overwrite the neighbouring heap memory.
        const float a0Inv = juce::approximatelyEqual(coeffs[3], 0.0f)
                                ? 0.0f
                                : 1.0f / coeffs[3];
        auto* raw = irLowCutCoeffs->getRawCoefficients();
        raw[0] = coeffs[0] * a0Inv;
        raw[1] = coeffs[1] * a0Inv;
        raw[2] = coeffs[2] * a0Inv;
        raw[3] = coeffs[4] * a0Inv;
        raw[4] = coeffs[5] * a0Inv;
        irLowCutCoeffsHz = lowCut;
    }

    irLowCutFilter[0].coefficients = irLowCutCoeffs;
    irLowCutFilter[1].coefficients = irLowCutCoeffs;

    const float maxPreDelay =
        (float)juce::jmax(1, irPreDelayLine[0].getMaximumDelayInSamples());
    float* wetChPtr[2] { wetBuffer.getWritePointer(0),
                         wetBuffer.getWritePointer(1) };

    for (int i = 0; i < numSamples; ++i)
    {
        const float delaySamples = juce::jlimit(
            0.0f, maxPreDelay, irPreDelaySmooth.getNextValue());

        for (int ch = 0; ch < 2; ++ch)
        {
            auto& line = irPreDelayLine[(size_t)ch];
            line.pushSample(0, wetChPtr[ch][i]);

            const float delayed = line.popSample(0, delaySamples);
            wetChPtr[ch][i] =
                irLowCutFilter[(size_t)ch].processSample(delayed);
        }
    }

    const float* wetReadPtr[2] { wetBuffer.getReadPointer(0),
                                 wetBuffer.getReadPointer(1) };
    float* outWritePtr[2] { buffer.getWritePointer(0),
                            numChannels > 1 ? buffer.getWritePointer(1)
                                            : nullptr };
    float cachedMix = -1.0f;
    float dryGain = 0.0f;
    float wetGain = 0.0f;

    for (int i = 0; i < numSamples; ++i)
    {
        const float mix = juce::jlimit(0.0f, 1.0f, irMixSmooth.getNextValue());

        // Equal-power crossfade: cos^2 + sin^2 = 1, so the total energy stays
        // roughly constant while sweeping the mix. While the smoothed mix is
        // settled the trig result is constant; reuse the exact same values.
        if (mix != cachedMix)
        {
            cachedMix = mix;
            const float theta = mix * juce::MathConstants<float>::halfPi;
            dryGain = std::cos(theta);
            wetGain = std::sin(theta);
        }

        for (int ch = 0; ch < wetChannels; ++ch)
        {
            const float drySample = outWritePtr[ch][i];
            const float wetSample = wetReadPtr[ch][i];
            const float y = drySample * dryGain + wetSample * wetGain;
            outWritePtr[ch][i] = std::isfinite(y) ? y : 0.0f;
        }
    }
}

void MasterFxChain::advanceIrSilence(juce::AudioBuffer<float>& buffer,
                                      int numSamples, bool enabled)
{
    // Settled idle path for the IR stage: replicates processIr's control
    // flow and state transitions on a bitwise-zero buffer while the
    // convolution itself (whose internal state is exactly zero after the
    // IR tail) and the per-sample pre-delay/low-cut/crossfade loops are
    // skipped.
    const float target = enabled
                             ? juce::jlimit(
                                   0.0f, 25.0f,
                                   readParam("irMix", 10.0f)) * 0.01f
                             : 0.0f;

    irMixSmooth.setTargetValue(target);
    irPreDelaySmooth.setTargetValue(
        juce::jlimit(0.0f, 50.0f, readParam("irPreDelay", 15.0f))
        * (float)currentSampleRate / 1000.0f);
    irLowCutSmooth.setTargetValue(
        juce::jlimit(20.0f, 1000.0f, readParam("irLowCut", 53.0f)));

    const auto skipIrSmoothers = [this, numSamples]
    {
        irMixSmooth.skip(numSamples);
        irPreDelaySmooth.skip(numSamples);
        irLowCutSmooth.skip(numSamples);
    };

    if (!irAvailable)
    {
        skipIrSmoothers();
        irStageRunning = false;
        return;
    }

    const bool wantProcess =
        target > 1.0e-6f || irMixSmooth.getCurrentValue() > 1.0e-4f;

    if (!wantProcess)
    {
        skipIrSmoothers();
        irStageRunning = false;
        return;
    }

    // A ramp in flight (a knob moved during the silence) or a stage
    // re-enable runs the full path: skip(n) is not sample-identical to n
    // per-sample getNextValue() calls while a ramp is running.
    if (!irStageRunning
        || irMixSmooth.isSmoothing()
        || irPreDelaySmooth.isSmoothing()
        || irLowCutSmooth.isSmoothing())
    {
        processIr(buffer, numSamples, enabled);
        return;
    }

    // Settled: with a bitwise-zero input every wet-path state is exactly
    // zero, and the settled smoothers return their target with or without
    // the skip.
    skipIrSmoothers();
}

void MasterFxChain::processCompressor(juce::AudioBuffer<float>& buffer,
                                      int numSamples)
{
    const bool enabled = readBool("compEnabled", true)
                         && readBool("masterFxEnabled", true);
    const bool autoGainActive = getCompressorAutoGain();

    compEnableSmooth.setTargetValue(enabled ? 1.0f : 0.0f);

    // Parameters are updated even while bypassed so the detector stays warm
    // and the next enable does not jump.
    const float thr =
        juce::jlimit(-30.0f, 0.0f, readParam("compThrMid", -15.9f));
    const float ratio =
        juce::jlimit(1.0f, 10.0f, readParam("compRatioMid", 5.1f));
    const float attack =
        juce::jlimit(1.0f, 100.0f, readParam("compAttackMid", 20.8f));
    const float release = juce::jlimit(
        10.0f, 1000.0f, readParam("compReleaseMid", 601.0f));

    compStereo.setParameters(thr, ratio, attack, release);

    if (enabled && !wasCompEnabled)
        compStereo.reset();

    wasCompEnabled = enabled;

    const float makeupDb =
        juce::jlimit(-12.0f, 24.0f, readParam("compMakeupMid", 1.1f));
    compMakeupMidSmooth.setTargetValue(makeupDb);

    // One-shot Auto Gain: while the assistant is active, a change of the
    // compressor controls starts a short measurement window. Input level
    // changes alone never retrigger it; the result is handed to the editor
    // once and then held in the normal Makeup parameter.
    const bool controlsChanged =
        thr != compAutoPrevThr || ratio != compAutoPrevRatio
        || attack != compAutoPrevAttack || release != compAutoPrevRelease
        || enabled != compAutoPrevEnabled;

    if (autoGainActive && enabled
        && (! compAutoGainWasActive || controlsChanged))
    {
        compAutoMeasuring = true;
        compAutoSettleRemaining =
            (int)std::lround(0.10 * currentSampleRate);
        compAutoMeasureSamples = 0;
        compAutoInPower = 0.0;
        compAutoCompPower = 0.0;
    }

    if (! autoGainActive || ! enabled)
    {
        compAutoMeasuring = false;
        compAutoSettleRemaining = 0;
        compAutoMeasureSamples = 0;
        compAutoInPower = 0.0;
        compAutoCompPower = 0.0;
    }

    compAutoGainWasActive = autoGainActive;
    compAutoPrevThr = thr;
    compAutoPrevRatio = ratio;
    compAutoPrevAttack = attack;
    compAutoPrevRelease = release;
    compAutoPrevEnabled = enabled;

    const int numChannels = buffer.getNumChannels();
    auto* left = buffer.getWritePointer(0);
    auto* right = numChannels > 1 ? buffer.getWritePointer(1) : nullptr;

    // Input level at the compressor (after IR mix), always measured so the
    // graph's live marker is meaningful even while the compressor is off.
    // A fast-attack / slow-release envelope follower replaces the raw block
    // peak: a steady sine's per-block peak depends on its phase alignment
    // with the block boundary and would otherwise make the marker jitter.
    const bool earlyBypass =
        ! enabled && compEnableSmooth.getCurrentValue() < 1.0e-4f;

    if (earlyBypass)
    {
        for (int i = 0; i < numSamples; ++i)
        {
            const float l = std::abs(left[i]);
            const float r = right != nullptr ? std::abs(right[i]) : 0.0f;
            const float x = juce::jmax(l, r);

            if (x > compressorInputMeter)
                compressorInputMeter +=
                    meterAttackCoeff * (x - compressorInputMeter);
            else
                compressorInputMeter +=
                    meterReleaseCoeff * (x - compressorInputMeter);
        }

        compressorInputPeak.store(compressorInputMeter,
                                  std::memory_order_relaxed);
        compEnableSmooth.skip(numSamples);
        compMakeupMidSmooth.skip(numSamples);
        compressorGainReductionMeter = 0.0f;
        compressorGainReductionDb.store(0.0f, std::memory_order_relaxed);
        return;
    }

    float appliedGainSum = 0.0f;

    const bool makeupMoving = compMakeupMidSmooth.isSmoothing();
    const float makeupSettled = makeupMoving
        ? 1.0f
        : juce::Decibels::decibelsToGain(
              compMakeupMidSmooth.getNextValue());

    const bool measuring = autoGainActive && compAutoMeasuring;
    int settleThisBlock = measuring ? compAutoSettleRemaining : 0;
    int measureCount = 0;
    double inPowerSum = 0.0;
    double compPowerSum = 0.0;

    for (int i = 0; i < numSamples; ++i)
    {
        const float l = left[i];
        const float r = right != nullptr ? right[i] : l;

        // Feed the input-level meter from the untouched input sample.
        {
            const float meterL = std::abs(l);
            const float meterR =
                right != nullptr ? std::abs(r) : 0.0f;
            const float x = juce::jmax(meterL, meterR);

            if (x > compressorInputMeter)
                compressorInputMeter +=
                    meterAttackCoeff * (x - compressorInputMeter);
            else
                compressorInputMeter +=
                    meterReleaseCoeff * (x - compressorInputMeter);
        }

        const float e = compEnableSmooth.getNextValue();
        const float makeup = makeupMoving
            ? juce::Decibels::decibelsToGain(
                  compMakeupMidSmooth.getNextValue())
            : makeupSettled;

        // One linked detector on L/R, one shared gain for both channels. The
        // stereo width stays constant; only the level moves.
        const float stereoDetector = juce::jmax(std::abs(l), std::abs(r));
        const float stereoGain = compStereo.processGain(stereoDetector);

        if (measuring)
        {
            if (settleThisBlock > 0)
                --settleThisBlock;
            else
            {
                const double in = (double) l * l + (double) r * r;
                const double comp =
                    (double) (l * stereoGain) * (l * stereoGain)
                    + (double) (r * stereoGain) * (r * stereoGain);
                inPowerSum += in;
                compPowerSum += comp;
                ++measureCount;
            }
        }

        const float stereoWetL = l * stereoGain * makeup;
        const float stereoWetR = r * stereoGain * makeup;
        const float stereoL = l + (stereoWetL - l) * e;
        const float stereoR = r + (stereoWetR - r) * e;

        const float appliedGain = 1.0f + (stereoGain - 1.0f) * e;
        appliedGainSum += appliedGain;

        left[i] = std::isfinite(stereoL) ? stereoL : 0.0f;

        if (right != nullptr)
            right[i] = std::isfinite(stereoR) ? stereoR : 0.0f;
    }

    compressorInputPeak.store(compressorInputMeter, std::memory_order_relaxed);

    const float avgAppliedGain =
        juce::jlimit(1.0e-5f, 1.0f,
                     numSamples > 0 ? appliedGainSum / (float) numSamples
                                    : 1.0f);
    const float grDb = -20.0f * std::log10(avgAppliedGain);
    const float grSmooth = 1.0f - std::exp(
        -(float) numSamples
        / (0.100f * juce::jmax(1.0f, (float) currentSampleRate)));
    compressorGainReductionMeter +=
        (juce::jmax(0.0f, grDb) - compressorGainReductionMeter) * grSmooth;
    compressorGainReductionDb.store(
        juce::jmax(0.0f, compressorGainReductionMeter),
        std::memory_order_relaxed);

    if (measuring)
    {
        compAutoSettleRemaining = settleThisBlock;
        compAutoMeasureSamples += measureCount;
        compAutoInPower += inPowerSum;
        compAutoCompPower += compPowerSum;

        const int minSamples =
            (int)std::lround(0.25 * currentSampleRate);
        const double energyThreshold =
            1.0e-7 * (double) juce::jmax(1, compAutoMeasureSamples);

        if (compAutoSettleRemaining <= 0
            && compAutoMeasureSamples >= minSamples
            && compAutoInPower > energyThreshold
            && compAutoCompPower > 1.0e-12)
        {
            const float targetDb = juce::jlimit(
                -12.0f, 24.0f,
                (float) (10.0 * std::log10(compAutoInPower
                                            / compAutoCompPower)));
            compAutoGainValue.store(targetDb, std::memory_order_relaxed);
            compAutoGainValueReady.store(true, std::memory_order_release);
            compAutoMeasuring = false;
        }
    }
}
void MasterFxChain::processTape(juce::AudioBuffer<float>& buffer, int numSamples,
                                bool enabled)
{
    tapeEnableSmooth.setTargetValue(enabled ? 1.0f : 0.0f);
    const bool tapeAutoGainActive = getTapeAutoGain();
    const bool wantProcess = enabled || tapeEnableSmooth.getCurrentValue() > 1.0e-4f;

    if (!wantProcess)
    {
        // Fully faded out: keep the smoother in step and drop the stale state.
        tapeEnableSmooth.skip(numSamples);
        tapeStageRunning = false;
        tapeAutoGainWasActive = tapeAutoGainActive;
        tapeAutoPrevEnabled = false;
        tapeAutoMeasuring = false;
        return;
    }

    // The delay line and the hysteresis state only advance while the stage is
    // running. Re-engaging after a bypass must not reuse stale audio or a
    // stale field history, which would otherwise jump the solver.
    if (!tapeStageRunning)
    {
        delayBuffer.clear();
        delayWriteIndex = 0;
        delayWarmupSamples = kWowFlutterDelayCapacity;
        delayActive = false;
        dcBlockState[0] = 0.0;
        dcBlockState[1] = 0.0;

        tapeLossFadeCount = 0;
        tapeLoss[0].reset();
        tapeLoss[1].reset();

        for (auto& hyst : tapeHyst)
            hyst.reset();

        tapeHysteresisBypassed = false;
        tapeStageRunning = true;
    }

    // Capture the dry signal before oversampling and hysteresis, so the
    // enable crossfade blends against the untouched input of this stage.
    // The buffer is fully overwritten by makeCopyOf right after, so the
    // setSize clear is skipped.
    const int numChannels = buffer.getNumChannels();
    tapeDryBuffer.setSize(numChannels, numSamples, false, false, true);
    tapeDryBuffer.makeCopyOf(buffer, true);

    const float driveTarget =
        juce::jlimit(0.2f, 1.0f,
                     readParam("tapeDrive", 0.2f) + tapeDriveMod);
    const float satTarget =
        juce::jlimit(0.0f, 1.0f,
                     readParam("tapeSaturation", 0.25f) + tapeSatMod);
    const float biasTarget =
        juce::jlimit(0.0f, 1.0f,
                     readParam("tapeBias", 0.0f) + tapeBiasMod);

    tapeDriveSmooth.setTargetValue(driveTarget);
    tapeSatSmooth.setTargetValue(satTarget);
    tapeBiasSmooth.setTargetValue(biasTarget);
    tapeSatWetSmooth.setTargetValue(satTarget <= 1.0e-6f ? 0.0f : 1.0f);
    tapeDcBlockSmooth.setTargetValue(satTarget <= 1.0e-6f ? 0.0f : 1.0f);

    // One-shot Tape Auto Gain: detect changes of the tape controls (raw knob
    // values, not modulation) and (re)start a short measurement window. Input
    // level changes alone never retrigger; the result is handed to the editor
    // once and then held in the normal Output parameter.
    const float rawDrive = readParam("tapeDrive", 0.2f);
    const float rawSat = readParam("tapeSaturation", 0.25f);
    const float rawBias = readParam("tapeBias", 0.0f);
    const float rawInGain = readParam("tapeInGain", 0.0f);
    const int rawSpeed = juce::jlimit(
        0, 2, juce::roundToInt(readParam("tapeSpeed", 0.0f)));
    const bool controlsChanged =
        rawDrive != tapeAutoPrevDrive || rawSat != tapeAutoPrevSat
        || rawBias != tapeAutoPrevBias || rawInGain != tapeAutoPrevInGain
        || rawSpeed != tapeAutoPrevSpeed || enabled != tapeAutoPrevEnabled;

    if (tapeAutoGainActive && enabled
        && (! tapeAutoGainWasActive || controlsChanged))
    {
        tapeAutoMeasuring = true;
        tapeAutoSettleRemaining =
            (int)std::lround(0.10 * currentSampleRate);
        tapeAutoMeasureSamples = 0;
        tapeAutoInPower = 0.0;
        tapeAutoPreOutPower = 0.0;
    }

    if (! tapeAutoGainActive || ! enabled)
    {
        tapeAutoMeasuring = false;
        tapeAutoSettleRemaining = 0;
        tapeAutoMeasureSamples = 0;
        tapeAutoInPower = 0.0;
        tapeAutoPreOutPower = 0.0;
    }

    tapeAutoGainWasActive = tapeAutoGainActive;
    tapeAutoPrevDrive = rawDrive;
    tapeAutoPrevSat = rawSat;
    tapeAutoPrevBias = rawBias;
    tapeAutoPrevInGain = rawInGain;
    tapeAutoPrevSpeed = rawSpeed;
    tapeAutoPrevEnabled = enabled;

    const float wowDepthTarget =
        juce::jlimit(0.0f, 1.0f,
                     readParam("wowDepth", 0.0f) + wowDepthMod);
    const float flutterDepthTarget =
        juce::jlimit(0.0f, 1.0f,
                     readParam("flutterDepth", 0.3f) + flutterDepthMod);

    // The depth slew follows the same non-linear curves as the LFOs (see the
    // ChowTape wow/flutter process). A small floor keeps the multiplicative
    // smoothing valid, which cannot ramp to or from exactly zero.
    const double curDepthWow = std::pow((double)wowDepthTarget, 3.0);
    const double curDepthFlutter =
        std::sqrt(std::pow((double)flutterDepthTarget, 3.0) * 81.0 / 625.0);

    wowDepthSmooth.setTargetValue(
        (float)juce::jmax(kWowDepthSlewMin, curDepthWow));
    flutterDepthSmooth.setTargetValue(
        (float)juce::jmax(kWowDepthSlewMin, curDepthFlutter));

    const bool wantDelay = wowDepthTarget > 1.0e-6f
                           || flutterDepthTarget > 1.0e-6f;

    // Hold the wet path back until the fresh delay line has been filled once.
    if (delayWarmupSamples > 0)
        wowGateSmooth.setCurrentAndTargetValue(0.0f);
    else
        wowGateSmooth.setTargetValue(wantDelay ? 1.0f : 0.0f);

    // Keep the delay path alive until the gate has faded out. The line itself
    // is written every block, so it is always fresh when it is read again.
    const bool hasDelayMemory =
        wantDelay || wowGateSmooth.getCurrentValue() > 1.0e-6f;

    if (hasDelayMemory && !delayActive)
        delayActive = true;
    else if (!hasDelayMemory)
        delayActive = false;

    // Hysteresis parameters are cooked once per block: the smoothers glide
    // between blocks and the model itself is sample accurate.
    const double drive = (double)tapeDriveSmooth.getCurrentValue();
    const double sat = (double)tapeSatSmooth.getCurrentValue();
    const double bias = (double)tapeBiasSmooth.getCurrentValue();

    tapeDriveSmooth.skip(numSamples);
    tapeSatSmooth.skip(numSamples);
    tapeBiasSmooth.skip(numSamples);

    // Bias knob: 0 = narrowest loop (clean/linear), 1 = widest hysteresis
    // loop (most tape coloration/loss).
    const double width = bias;

    for (auto& hyst : tapeHyst)
        hyst.cook(drive, sat, width);

    // Normalize the model's small-signal gain to the 0.2 Drive reference so
    // Drive changes only the saturation curve, not the output level.
    constexpr double driveGainReference = 0.01 + 6.0 * 0.2;
    const double driveGain =
        driveGainReference / juce::jmax(1.0e-6, 0.01 + 6.0 * drive);

    // Makeup gain offsets the model's level loss, which depends on drive,
    // saturation and bias.
    const double makeup =
        (1.0 + 0.6 * width) / juce::jmax(1.0e-6, tapeHyst[0].M_s)
        * driveGain;

    // Dry-path gain matching the model's small-signal gain plus makeup, so
    // the saturation bypass does not jump in level.
    const double dryGain =
        makeup * tapeHyst[0].M_s
        / (3.0 * juce::jmax(1.0e-6, tapeHyst[0].a));

    // When saturation is fully bypassed (target and smoother both at 0), the
    // 2x oversampler and RK2 hysteresis solver have no audible effect: the
    // wet/dry crossfade returns the dry path exactly. Skip that whole block
    // and just apply the level-matched dry gain; reset the model on re-entry
    // so its field history cannot go stale while bypassed.
    const bool hysteresisBypassed =
        tapeSatWetSmooth.getTargetValue() <= 1.0e-6f
        && tapeSatWetSmooth.getCurrentValue() <= 1.0e-6f;

    const double sampleRate = juce::jmax(1.0, currentSampleRate);
    const double twoPi = juce::MathConstants<double>::twoPi;
    const double pi = juce::MathConstants<double>::pi;

    static constexpr double divisionBeats[15] = {
        512.0, 256.0, 128.0, 64.0, 32.0, 16.0, 8.0, 4.0, 2.0, 1.0,
        0.5, 0.25, 0.125, 0.0625, 0.03125
    };

    double wowRate =
        (double)juce::jlimit(0.05f, 5.0f,
                             readParam("wowRate", 1.0f) + wowRateMod);

    if (readBool("wowSync", false))
    {
        const int division = juce::jlimit(
            0, 14, (int)readParam("wowDivision", 9.0f));
        wowRate = (hostBpm / 60.0) / divisionBeats[division];

        // Keep the synced LFO inside the range the free control offers, so
        // extreme divisions cannot alias.
        wowRate = juce::jlimit(0.05, 5.0, wowRate);
    }

    // Wow drift: a fresh random speed offset per block.
    const double wowDrift =
        (double)juce::jlimit(0.0f, 1.0f,
                             readParam("wowDrift", 0.0f) + wowDriftMod);

    if (wowDrift > 0.0)
        wowRate *= 1.0
                   + std::pow((double)wowRandom.nextFloat(), 1.25) * wowDrift;

    // Flutter rate is normalised 0..1 and mapped logarithmically to
    // 0.1..100 Hz, exactly like ChowTape (0.1 * pow(1000, rate)).
    double flutterFreq = 0.0;

    if (readBool("flutterSync", false))
    {
        const int division = juce::jlimit(
            0, 14, (int)readParam("flutterDivision", 10.0f));
        flutterFreq = (hostBpm / 60.0) / divisionBeats[division];
        flutterFreq = juce::jlimit(0.1, 100.0, flutterFreq);
    }
    else
    {
        const double flutterRate =
            (double)juce::jlimit(0.0f, 1.0f,
                                 readParam("flutterRate", 0.3f)
                                     + flutterRateMod);
        flutterFreq = 0.1 * std::pow(1000.0, flutterRate);
    }

    // Wow variance: Ornstein-Uhlenbeck noise added to the wow LFO.
    const double wowVariance =
        (double)juce::jlimit(0.0f, 1.0f,
                             readParam("wowVariance", 0.0f) + wowVarMod);
    const double ohAmt = std::pow(wowVariance, 1.25);
    const double ohDamping = ohAmt * 20.0 + 1.0;
    const double ohMean = ohAmt;

    const double ampWow = 1000.0 * 1000.0 / sampleRate;
    const double angleDeltaWow = twoPi * wowRate / sampleRate;

    const double amp1 = -230.0 * 1000.0 / sampleRate;
    const double amp2 = -80.0 * 1000.0 / sampleRate;
    const double amp3 = -99.0 * 1000.0 / sampleRate;
    const double dcOffsetFlutter = 350.0 * 1000.0 / sampleRate;

    const double angleDeltaFlutter1 = twoPi * flutterFreq / sampleRate;
    const double angleDeltaFlutter2 = 2.0 * angleDeltaFlutter1;
    const double angleDeltaFlutter3 = 3.0 * angleDeltaFlutter1;

    const int delayChannels = juce::jmin(2, numChannels);

    // --- Hysteresis (2x oversampled, double precision) ---
    // prepare() already sized this buffer to the maximum block, so the call
    // below only adjusts the visible length without reallocating. Both the
    // copy and the bypassed dry-fill below write the whole visible region,
    // so the setSize clear is skipped.
    tapeDoubleBuffer.setSize(numChannels, numSamples, false, false, true);

    if (hysteresisBypassed)
    {
        tapeSatWetSmooth.skip(numSamples);
        tapeHysteresisBypassed = true;

        for (int ch = 0; ch < numChannels; ++ch)
        {
            const float* dry = tapeDryBuffer.getReadPointer(ch);
            double* dst = tapeDoubleBuffer.getWritePointer(ch);

            for (int i = 0; i < numSamples; ++i)
                dst[i] = (double)dry[i] * dryGain;
        }
    }
    else
    {
        if (tapeHysteresisBypassed)
        {
            for (auto& hyst : tapeHyst)
                hyst.reset();

            tapeOversampling.reset();
            tapeHysteresisBypassed = false;
        }

        tapeDoubleBuffer.makeCopyOf(buffer, true); // float -> double

        juce::dsp::AudioBlock<double> block(tapeDoubleBuffer);
        juce::dsp::AudioBlock<double> osBlock =
            tapeOversampling.processSamplesUp(block);
        const int osNumSamples = (int)osBlock.getNumSamples();

        // Input gain before the hysteresis (ChowTape's "Input Gain"), so the
        // amount of drive can be set independently of the drive parameter.
        const double inGainDb =
            (double)juce::jlimit(-20.0f, 20.0f,
                                 readParam("tapeInGain", 0.0f)
                                     + tapeInGainMod);
        const double inGain = juce::Decibels::decibelsToGain(inGainDb);

        if (numChannels >= 2)
        {
            // Left and right run sample-synchronously through one SSE2
            // double-default pair (bit-identical per channel).
            tapeHyst[0].processPair(
                tapeHyst[1], osBlock.getChannelPointer(0),
                osBlock.getChannelPointer(1), osNumSamples, inGain, makeup);

            // Extra channels beyond stereo share the right-channel model,
            // matching the original jmin(ch, 1) mapping.
            for (int ch = 2; ch < numChannels; ++ch)
            {
                auto* x = osBlock.getChannelPointer((size_t)ch);

                for (int i = 0; i < osNumSamples; ++i)
                {
                    const double h = juce::jlimit(-8.0, 8.0, x[i] * inGain);
                    x[i] = tapeHyst[1].process(h) * makeup;
                }
            }
        }
        else
        {
            for (int ch = 0; ch < numChannels; ++ch)
            {
                auto* x = osBlock.getChannelPointer((size_t)ch);

                for (int i = 0; i < osNumSamples; ++i)
                {
                    // RK2 is only stable with a bounded field.
                    const double h = juce::jlimit(-8.0, 8.0, x[i] * inGain);
                    x[i] = tapeHyst[0].process(h) * makeup;
                }
            }
        }

        tapeOversampling.processSamplesDown(block);

        // --- Saturation crossfade ---
        // Blend the model output with the untouched stage input during the
        // short saturation bypass fade. The dry path is scaled by the model's
        // small-signal gain plus makeup, so the fade does not jump in level.
        const int mixChannels = juce::jmin(2, numChannels);
        double* wetPtr[2] { nullptr, nullptr };
        const float* dryPtr[2] { nullptr, nullptr };

        for (int ch = 0; ch < mixChannels; ++ch)
        {
            wetPtr[ch] = tapeDoubleBuffer.getWritePointer(ch);
            dryPtr[ch] = tapeDryBuffer.getReadPointer(ch);
        }

        for (int i = 0; i < numSamples; ++i)
        {
            const double wet = (double)tapeSatWetSmooth.getNextValue();

            for (int ch = 0; ch < mixChannels; ++ch)
            {
                const double dry = (double)dryPtr[ch][i] * dryGain;
                wetPtr[ch][i] = dry + (wetPtr[ch][i] - dry) * wet;
            }
        }
    }

    // --- Speed-dependent loss filter (native rate, linear) ---
    processTapeLoss(tapeDoubleBuffer, numSamples);

    // --- DC blocker + speed-compensation high-shelf (native rate) ---
    // The fixed 7 kHz +6 dB shelf compensates the IPS loss; IPS Off crossfades
    // it out so the tape stays neutral without speed colouration.
    const int toneSpeedMode = juce::jlimit(
        0, 2, juce::roundToInt(readParam("tapeSpeed", 0.0f)));
    tapeToneSmooth.setTargetValue(toneSpeedMode == 0 ? 0.0f : 1.0f);

    // The shelf parameters are constant for a given sample rate; the
    // coefficients were built in prepare() and are only assigned per block.
    tapeToneFilter[0].coefficients = tapeToneCoeffs;
    tapeToneFilter[1].coefficients = tapeToneCoeffs;

    // Output gain after the tone shelf (ChowTape's "Output Gain").
    const double outGainDb =
        (double)juce::jlimit(-15.0f, 45.0f,
                             readParam("tapeOutGain", 15.0f)
                                 + tapeOutGainMod);
    const double outGain = juce::Decibels::decibelsToGain(outGainDb);

    const bool measuring = tapeAutoGainActive && tapeAutoMeasuring;
    int settleThisBlock = measuring ? tapeAutoSettleRemaining : 0;
    int measureCount = 0;
    double inPowerSum = 0.0;
    double preOutPowerSum = 0.0;

    {
        const int toneChannels = juce::jmin(2, numChannels);
        double* tonePtr[2] { nullptr, nullptr };
        const float* inPtr[2] { nullptr, nullptr };

        for (int ch = 0; ch < toneChannels; ++ch)
        {
            tonePtr[ch] = tapeDoubleBuffer.getWritePointer(ch);
            inPtr[ch] = tapeDryBuffer.getReadPointer(ch);
        }

        for (int i = 0; i < numSamples; ++i)
        {
            const double toneAmount = (double)tapeToneSmooth.getNextValue();
            const double dcAmount = (double)tapeDcBlockSmooth.getNextValue();

            const bool countThisSample = measuring && settleThisBlock <= 0;

            if (measuring && settleThisBlock > 0)
                --settleThisBlock;

            for (int ch = 0; ch < toneChannels; ++ch)
            {
                const int procCh = juce::jmin(ch, 1);
                double y = tonePtr[ch][i];
                const double in = (double)inPtr[ch][i];

                // 35 Hz one-pole high-pass after the hysteresis stage. It is
                // only needed for the model's DC, so bypass it with the
                // saturation.
                const double dc = dcBlockState[procCh]
                                  + dcBlockCoeff * (y - dcBlockState[procCh]);
                dcBlockState[procCh] = dc;
                y -= dc * dcAmount;

                const double toned = tapeToneFilter[procCh].processSample(y);
                y += (toned - y) * toneAmount;

                if (countThisSample)
                {
                    inPowerSum += in * in;
                    preOutPowerSum += y * y;
                }

                tonePtr[ch][i] = y * outGain;
            }

            if (countThisSample)
                ++measureCount;
        }
    }

    if (measuring)
    {
        tapeAutoSettleRemaining = settleThisBlock;
        tapeAutoMeasureSamples += measureCount;
        tapeAutoInPower += inPowerSum;
        tapeAutoPreOutPower += preOutPowerSum;

        const int minSamples =
            (int)std::lround(0.25 * currentSampleRate);
        const double energyThreshold =
            1.0e-7 * (double)juce::jmax(1, tapeAutoMeasureSamples);

        if (tapeAutoSettleRemaining <= 0
            && tapeAutoMeasureSamples >= minSamples
            && tapeAutoInPower > energyThreshold
            && tapeAutoPreOutPower > 1.0e-12)
        {
            const float targetDb = juce::jlimit(
                -15.0f, 45.0f,
                (float)(10.0 * std::log10(tapeAutoInPower
                                           / tapeAutoPreOutPower)));
            tapeAutoGainValue.store(targetDb, std::memory_order_relaxed);
            tapeAutoGainValueReady.store(true, std::memory_order_release);
            tapeAutoMeasuring = false;
        }
    }

    buffer.makeCopyOf(tapeDoubleBuffer, true); // double -> float

    // --- Wow/flutter delay (native rate, float) ---
    const int delayCapacity = delayBuffer.getNumSamples();
    const float maxDelaySamples = (float)juce::jmax(1, delayCapacity - 2);

    float* tapeOutPtr[2] { nullptr, nullptr };
    float* delayWritePtr[2] { nullptr, nullptr };
    const float* delayReadPtr[2] { nullptr, nullptr };
    const int tapePtrChannels = juce::jmin(numChannels, 2);
    const int delayPtrChannels = juce::jmin(delayChannels, 2);

    for (int ch = 0; ch < tapePtrChannels; ++ch)
        tapeOutPtr[ch] = buffer.getWritePointer(ch);

    for (int ch = 0; ch < delayPtrChannels; ++ch)
    {
        delayWritePtr[ch] = delayBuffer.getWritePointer(ch);
        delayReadPtr[ch] = delayBuffer.getReadPointer(ch);
    }

    for (int i = 0; i < numSamples; ++i)
    {
        float gate = wowGateSmooth.getNextValue();

        if (delayWarmupSamples > 0)
        {
            --delayWarmupSamples;
            gate = 0.0f;
        }

        // The depth slew runs every sample, even while the delay is bypassed,
        // so the gate logic follows the fade-out correctly.
        const double dSlewWow = (double)wowDepthSmooth.getNextValue();
        const double dSlewFlutter = (double)flutterDepthSmooth.getNextValue();

        double wowNoise = 0.0;

        if (ohAmt > 0.0)
        {
            // Gaussian noise via Box-Muller, scaled like ChowTape's OHProcess.
            const double u1 = juce::jmax(1.0e-7, (double)wowRandom.nextFloat());
            const double u2 = (double)wowRandom.nextFloat();
            const double gauss =
                std::sqrt(-2.0 * std::log(u1)) * std::cos(twoPi * u2);

            ohNoiseState += std::sqrt(1.0 / sampleRate) * gauss / 2.33 * ohAmt;
            ohNoiseState += ohDamping * (ohMean - ohNoiseState) / sampleRate;

            // 10 Hz low-pass on the OU state, as in ChowTape.
            ohNoiseLp += ohNoiseLpCoeff * (ohNoiseState - ohNoiseLp);
            wowNoise = ohNoiseLp;
        }

        const double wowLFO =
            dSlewWow * ampWow * (std::cos(wowPhase) + wowNoise);
        const double wowOff = dSlewWow * ampWow;

        double flutterLFO = 0.0;

        if (dSlewFlutter != 0.0)
            flutterLFO =
                dSlewFlutter
                * (amp1 * std::cos(flutterPhase)
                   + amp2 * std::cos(flutterPhase2 + 13.0 * pi / 4.0)
                   + amp3 * std::cos(flutterPhase3 - pi / 10.0));

        const double newLength =
            (wowLFO + flutterLFO + dcOffsetFlutter + wowOff) * sampleRate
            / 1000.0;

        const float delaySamples = (float)juce::jlimit(
            1.0, (double)maxDelaySamples, newLength);

        for (int ch = 0; ch < numChannels; ++ch)
        {
            float out = ch < tapePtrChannels ? tapeOutPtr[ch][i]
                                             : buffer.getSample(ch, i);

            if (ch < delayChannels && delayCapacity > 0)
            {
                auto* delayLine = delayWritePtr[ch];
                delayLine[delayWriteIndex] = out;

                if (delayActive)
                {
                    float readPos = (float)delayWriteIndex - delaySamples;

                    if (readPos < 0.0f)
                        readPos += (float)delayCapacity;

                    if (readPos >= (float)delayCapacity)
                        readPos -= (float)delayCapacity;

                    const int read0 = (int)readPos;
                    const float frac = readPos - (float)read0;
                    int read1 = read0 + 1;

                    if (read1 >= delayCapacity)
                        read1 = 0;

                    const float* readLine = delayReadPtr[ch];
                    const float wet = readLine[read0]
                                      + frac * (readLine[read1] - readLine[read0]);

                    out += gate * (wet - out);
                }
            }

            const float sanitised = std::isfinite(out) ? out : 0.0f;

            if (ch < tapePtrChannels)
                tapeOutPtr[ch][i] = sanitised;
            else
                buffer.setSample(ch, i, sanitised);
        }

        if (delayChannels > 0 && delayCapacity > 0)
        {
            ++delayWriteIndex;
            if (delayWriteIndex >= delayCapacity)
                delayWriteIndex = 0;
        }

        wowPhase += angleDeltaWow;
        flutterPhase += angleDeltaFlutter1;
        flutterPhase2 += angleDeltaFlutter2;
        flutterPhase3 += angleDeltaFlutter3;

        while (wowPhase >= twoPi)
            wowPhase -= twoPi;

        while (flutterPhase >= twoPi)
            flutterPhase -= twoPi;

        while (flutterPhase2 >= twoPi)
            flutterPhase2 -= twoPi;

        while (flutterPhase3 >= twoPi)
            flutterPhase3 -= twoPi;
    }

    // Crossfade the tape stage in/out so toggling does not click.
    const int crossChannels = juce::jmin(numChannels, 2);
    float* crossOutPtr[2] { nullptr, nullptr };
    const float* crossDryPtr[2] { nullptr, nullptr };

    for (int ch = 0; ch < crossChannels; ++ch)
    {
        crossOutPtr[ch] = buffer.getWritePointer(ch);
        crossDryPtr[ch] = tapeDryBuffer.getReadPointer(ch);
    }

    for (int i = 0; i < numSamples; ++i)
    {
        const float e = tapeEnableSmooth.getNextValue();

        for (int ch = 0; ch < numChannels; ++ch)
        {
            if (ch < crossChannels)
            {
                const float dry = crossDryPtr[ch][i];
                const float wet = crossOutPtr[ch][i];
                crossOutPtr[ch][i] = dry + (wet - dry) * e;
            }
            else
            {
                const float dry = tapeDryBuffer.getSample(ch, i);
                const float wet = buffer.getSample(ch, i);
                buffer.setSample(ch, i, dry + (wet - dry) * e);
            }
        }
    }
}

void MasterFxChain::advanceTapeSilence(juce::AudioBuffer<float>& buffer,
                                       int numSamples, bool enabled)
{
    // Settled idle path for the tape stage: replicates the state-affecting
    // operations of processTape on a bitwise-zero block. The hysteresis,
    // its oversampler, the DC/tone/loss filters and the delay line are all
    // exactly zero after the gate threshold, so only the wow/flutter
    // timing state (phases, OU noise, drift draws, warm-up counter, delay
    // write position) keeps moving - exactly like the running path.
    tapeEnableSmooth.setTargetValue(enabled ? 1.0f : 0.0f);

    const bool wantProcess =
        enabled || tapeEnableSmooth.getCurrentValue() > 1.0e-4f;

    if (!wantProcess)
    {
        // Fully faded out: keep the smoother in step and drop the stale state.
        tapeEnableSmooth.skip(numSamples);
        tapeAutoMeasuring = false;
        tapeStageRunning = false;
        return;
    }

    // Block-level parameter targets, in processTape's order.
    const float driveTarget = juce::jlimit(
        0.2f, 1.0f,
        readParam("tapeDrive", 0.2f) + tapeDriveMod);
    const float satTarget = juce::jlimit(
        0.0f, 1.0f,
        readParam("tapeSaturation", 0.25f) + tapeSatMod);
    const float biasTarget = juce::jlimit(
        0.0f, 1.0f,
        readParam("tapeBias", 0.0f) + tapeBiasMod);

    tapeDriveSmooth.setTargetValue(driveTarget);
    tapeSatSmooth.setTargetValue(satTarget);
    tapeBiasSmooth.setTargetValue(biasTarget);
    tapeSatWetSmooth.setTargetValue(satTarget <= 1.0e-6f ? 0.0f : 1.0f);
    tapeDcBlockSmooth.setTargetValue(satTarget <= 1.0e-6f ? 0.0f : 1.0f);

    const float wowDepthTarget = juce::jlimit(
        0.0f, 1.0f,
        readParam("wowDepth", 0.0f) + wowDepthMod);
    const float flutterDepthTarget = juce::jlimit(
        0.0f, 1.0f,
        readParam("flutterDepth", 0.3f) + flutterDepthMod);

    const double curDepthWow = std::pow((double)wowDepthTarget, 3.0);
    const double curDepthFlutter =
        std::sqrt(std::pow((double)flutterDepthTarget, 3.0) * 81.0 / 625.0);

    wowDepthSmooth.setTargetValue(
        (float)juce::jmax(kWowDepthSlewMin, curDepthWow));
    flutterDepthSmooth.setTargetValue(
        (float)juce::jmax(kWowDepthSlewMin, curDepthFlutter));

    const bool wantDelay = wowDepthTarget > 1.0e-6f
                           || flutterDepthTarget > 1.0e-6f;

    if (delayWarmupSamples > 0)
        wowGateSmooth.setCurrentAndTargetValue(0.0f);
    else
        wowGateSmooth.setTargetValue(wantDelay ? 1.0f : 0.0f);

    const bool hasDelayMemory =
        wantDelay || wowGateSmooth.getCurrentValue() > 1.0e-6f;

    if (hasDelayMemory && !delayActive)
        delayActive = true;
    else if (!hasDelayMemory)
        delayActive = false;

    const int toneSpeedMode = juce::jlimit(
        0, 2, juce::roundToInt(readParam("tapeSpeed", 0.0f)));
    tapeToneSmooth.setTargetValue(toneSpeedMode == 0 ? 0.0f : 1.0f);

    // Any transition or ramp in flight (a knob moved during the silence, or
    // the stage re-enabled) runs the full path: the per-sample smoothers
    // would not be advanced sample-identically by skip(n).
    if (!tapeStageRunning
        || tapeEnableSmooth.isSmoothing()
        || tapeSatWetSmooth.isSmoothing()
        || tapeDcBlockSmooth.isSmoothing()
        || tapeToneSmooth.isSmoothing()
        || wowDepthSmooth.isSmoothing()
        || flutterDepthSmooth.isSmoothing()
        || wowGateSmooth.isSmoothing())
    {
        processTape(buffer, numSamples, enabled);
        return;
    }

    // Settled: the block-skip smoothers advance exactly like the running
    // path, and only the wow/flutter timing state keeps moving.
    tapeDriveSmooth.skip(numSamples);
    tapeSatSmooth.skip(numSamples);
    tapeBiasSmooth.skip(numSamples);

    const double sampleRate = juce::jmax(1.0, currentSampleRate);
    const double twoPi = juce::MathConstants<double>::twoPi;

    static constexpr double divisionBeats[15] = {
        512.0, 256.0, 128.0, 64.0, 32.0, 16.0, 8.0, 4.0, 2.0, 1.0,
        0.5, 0.25, 0.125, 0.0625, 0.03125
    };

    double wowRate =
        (double)juce::jlimit(0.05f, 5.0f,
                             readParam("wowRate", 1.0f) + wowRateMod);

    if (readBool("wowSync", false))
    {
        const int division = juce::jlimit(
            0, 14, (int)readParam("wowDivision", 9.0f));
        wowRate = (hostBpm / 60.0) / divisionBeats[division];
        wowRate = juce::jlimit(0.05, 5.0, wowRate);
    }

    // Wow drift: a fresh random speed offset per block, like the running
    // path, so the random sequence and the phase increments stay identical.
    const double wowDrift =
        (double)juce::jlimit(0.0f, 1.0f,
                             readParam("wowDrift", 0.0f) + wowDriftMod);

    if (wowDrift > 0.0)
        wowRate *= 1.0
                   + std::pow((double)wowRandom.nextFloat(), 1.25) * wowDrift;

    double flutterFreq = 0.0;

    if (readBool("flutterSync", false))
    {
        const int division = juce::jlimit(
            0, 14, (int)readParam("flutterDivision", 10.0f));
        flutterFreq = (hostBpm / 60.0) / divisionBeats[division];
        flutterFreq = juce::jlimit(0.1, 100.0, flutterFreq);
    }
    else
    {
        const double flutterRate =
            (double)juce::jlimit(0.0f, 1.0f,
                                 readParam("flutterRate", 0.3f)
                                     + flutterRateMod);
        flutterFreq = 0.1 * std::pow(1000.0, flutterRate);
    }

    // Wow variance: Ornstein-Uhlenbeck noise added to the wow LFO.
    const double wowVariance =
        (double)juce::jlimit(0.0f, 1.0f,
                             readParam("wowVariance", 0.0f) + wowVarMod);
    const double ohAmt = std::pow(wowVariance, 1.25);
    const double ohDamping = ohAmt * 20.0 + 1.0;
    const double ohMean = ohAmt;

    const double angleDeltaWow = twoPi * wowRate / sampleRate;
    const double angleDeltaFlutter1 = twoPi * flutterFreq / sampleRate;
    const double angleDeltaFlutter2 = 2.0 * angleDeltaFlutter1;
    const double angleDeltaFlutter3 = 3.0 * angleDeltaFlutter1;

    const int delayCapacity = delayBuffer.getNumSamples();
    const int delayChannels = juce::jmin(2, buffer.getNumChannels());
    float* delayLines[2] = { nullptr, nullptr };

    if (delayCapacity > 0 && delayChannels > 0)
        for (int ch = 0; ch < delayChannels; ++ch)
            delayLines[ch] = delayBuffer.getWritePointer(ch);

    for (int i = 0; i < numSamples; ++i)
    {
        if (delayWarmupSamples > 0)
            --delayWarmupSamples;

        if (ohAmt > 0.0)
        {
            // Same Box-Muller draw and OU update as the running path, so
            // the noise state stays on the exact trajectory.
            const double u1 = juce::jmax(1.0e-7, (double)wowRandom.nextFloat());
            const double u2 = (double)wowRandom.nextFloat();
            const double gauss =
                std::sqrt(-2.0 * std::log(u1)) * std::cos(twoPi * u2);

            ohNoiseState += std::sqrt(1.0 / sampleRate) * gauss / 2.33 * ohAmt;
            ohNoiseState += ohDamping * (ohMean - ohNoiseState) / sampleRate;
            ohNoiseLp += ohNoiseLpCoeff * (ohNoiseState - ohNoiseLp);
        }

        // Keep the delay line fresh with zeros and the write position
        // moving, like the running path on a zero block.
        if (delayCapacity > 0 && delayChannels > 0)
        {
            for (int ch = 0; ch < delayChannels; ++ch)
                delayLines[ch][delayWriteIndex] = 0.0f;

            delayWriteIndex = (delayWriteIndex + 1) % delayCapacity;
        }

        wowPhase += angleDeltaWow;
        flutterPhase += angleDeltaFlutter1;
        flutterPhase2 += angleDeltaFlutter2;
        flutterPhase3 += angleDeltaFlutter3;

        while (wowPhase >= twoPi)
            wowPhase -= twoPi;

        while (flutterPhase >= twoPi)
            flutterPhase -= twoPi;

        while (flutterPhase2 >= twoPi)
            flutterPhase2 -= twoPi;

        while (flutterPhase3 >= twoPi)
            flutterPhase3 -= twoPi;
    }
}

//==============================================================================
// Tape speed loss filter, ported from ChowTape (Jatin Chowdhury, GPLv3).
// Only the loss filter (FIR + head bump) is used here, without azimuth.

void MasterFxChain::TapeLossState::reset()
{
    for (auto& filter : fir)
        filter.reset();

    for (auto& filter : bump)
        filter.reset();
}

void MasterFxChain::prepareTapeLossCoefficients()
{
    const double sr = juce::jmax(1.0, currentSampleRate);

    for (int mode = 1; mode <= 2; ++mode)
    {
        const double speedIps = mode == 1 ? 30.0 : 15.0;
        const double speed = speedIps * kInchToMetre;
        const auto taps = makeTapeLossTaps(sr, speedIps);

        auto& cached = tapeLossCoeffs[(size_t) (mode - 1)];
        cached.fir =
            new juce::dsp::FIR::Coefficients<double>(taps.data(), taps.size());

        // Head bump: a fixed peak filter whose centre follows the tape speed,
        // exactly like ChowTape's calcHeadBumpFilter().
        const double bumpFreq = speed / (kTapeGap * 500.0);
        const double bumpGain =
            juce::jmax(1.5 * (1000.0 - std::abs(bumpFreq - 100.0)) / 1000.0,
                       1.0);

        cached.bump = juce::dsp::IIR::Coefficients<double>::makePeakFilter(
            sr, bumpFreq, 2.0, bumpGain);
    }
}

void MasterFxChain::configureTapeLoss(int stateIndex, int speedMode)
{
    const int index = juce::jlimit(0, 1, stateIndex);
    auto& state = tapeLoss[(size_t)index];

    state.bypass = speedMode == 0;

    if (!state.bypass)
    {
        const int mode = juce::jlimit(1, 2, speedMode);
        const auto& cached = tapeLossCoeffs[(size_t) (mode - 1)];

        // prepare() is the only place that builds the coefficient cache. If a
        // reset() runs before prepare(), keep the state bypassed instead of
        // allocating on the audio thread.
        if (cached.fir == nullptr || cached.bump == nullptr)
        {
            state.bypass = true;
            state.reset();
            return;
        }

        for (auto& filter : state.fir)
        {
            filter.coefficients = cached.fir;
            filter.reset();
        }

        for (auto& filter : state.bump)
        {
            filter.coefficients = cached.bump;
            filter.reset();
        }
    }

    state.reset();
}

void MasterFxChain::processTapeLoss(juce::AudioBuffer<double>& buffer,
                                    int numSamples)
{
    const int numChannels = juce::jmin(2, buffer.getNumChannels());
    numSamples = juce::jmin(numSamples, buffer.getNumSamples());

    if (numChannels <= 0 || numSamples <= 0)
        return;

    const int speedMode = juce::jlimit(
        0, 2, juce::roundToInt(readParam("tapeSpeed", 0.0f)));

    // Every mode change (including Off <-> ips) is crossfaded.
    if (speedMode != tapeSpeedMode && tapeLossFadeCount == 0)
    {
        configureTapeLoss(1 - tapeLossActive, speedMode);
        tapeLossFadeCount = tapeLossFadeLength;
        tapeSpeedMode = speedMode;
    }

    if (tapeLossFadeCount <= 0)
    {
        auto& state = tapeLoss[(size_t)tapeLossActive];

        // Speed Off: leave the buffer untouched instead of running every
        // sample through the bypass check.
        if (state.bypass)
            return;

        for (int ch = 0; ch < numChannels; ++ch)
        {
            auto* x = buffer.getWritePointer(ch);
            auto& fir = state.fir[(size_t)ch];
            auto& bump = state.bump[(size_t)ch];

            for (int i = 0; i < numSamples; ++i)
                x[i] = bump.processSample(fir.processSample(x[i]));
        }

        return;
    }

    // Crossfade: the old state keeps running on a copy of the input while the
    // new state already filters the buffer; the two blend per sample. The
    // bypass flags and channel filters are hoisted out of the sample loop.
    tapeLossFadeBuffer.makeCopyOf(buffer, true);

    const int oldIndex = tapeLossActive;
    const int newIndex = 1 - tapeLossActive;
    const int fadeSamples = juce::jmin(tapeLossFadeCount, numSamples);
    const float pStart =
        1.0f - (float)tapeLossFadeCount / (float)tapeLossFadeLength;
    const float pEnd =
        1.0f - (float)(tapeLossFadeCount - fadeSamples)
                   / (float)tapeLossFadeLength;

    auto& oldState = tapeLoss[(size_t)oldIndex];
    auto& newState = tapeLoss[(size_t)newIndex];

    for (int ch = 0; ch < numChannels; ++ch)
    {
        auto* x = buffer.getWritePointer(ch);
        auto* faded = tapeLossFadeBuffer.getWritePointer(ch);
        auto& oldFir = oldState.fir[(size_t)ch];
        auto& oldBump = oldState.bump[(size_t)ch];
        auto& newFir = newState.fir[(size_t)ch];
        auto& newBump = newState.bump[(size_t)ch];
        const bool oldBypass = oldState.bypass;
        const bool newBypass = newState.bypass;

        for (int i = 0; i < numSamples; ++i)
        {
            const double yOld =
                oldBypass ? faded[i]
                          : oldBump.processSample(oldFir.processSample(faded[i]));
            const double yNew =
                newBypass ? x[i]
                          : newBump.processSample(newFir.processSample(x[i]));

            const float p =
                i < fadeSamples
                    ? pStart + (pEnd - pStart) * (float)i / (float)fadeSamples
                    : pEnd;

            x[i] = yOld + (yNew - yOld) * (double)p;
        }
    }

    tapeLossFadeCount -= fadeSamples;

    if (tapeLossFadeCount <= 0)
    {
        tapeLossFadeCount = 0;
        tapeLossActive = newIndex;
    }
}

//==============================================================================
void MasterFxChain::Compressor::prepare(double sr)
{
    sampleRate = juce::jmax(1.0, sr);
    reset();
}

void MasterFxChain::Compressor::reset()
{
    envelope = 0.0f;
    feedbackGain = 1.0f;
    lp1 = 0.0f;
    lp2 = 0.0f;
}

void MasterFxChain::Compressor::setParameters(float newThresholdDb,
                                              float newRatio,
                                              float attackMs,
                                              float releaseMs)
{
    thresholdDb = newThresholdDb;
    ratio = juce::jmax(1.0f, newRatio);

    const float attackSeconds =
        juce::jmax(0.0001f, attackMs * 0.001f);
    const float releaseSeconds =
        juce::jmax(0.001f, releaseMs * 0.001f);

    attackCoeff = std::exp(-1.0f / (attackSeconds * (float)sampleRate));
    releaseCoeff = std::exp(-1.0f / (releaseSeconds * (float)sampleRate));

    // Fixed side-chain high-pass: the filter stays as DC / subsonic
    // protection for the detector, at a hard-wired 20 Hz.
    constexpr float kCompSideHpfHz = 20.0f;
    const float hpfHz = juce::jlimit(
        kCompSideHpfHz, (float)sampleRate * 0.45f, kCompSideHpfHz);
    hpfCoeff = 1.0f - std::exp(
                          (float)(-juce::MathConstants<double>::twoPi * hpfHz
                                  / sampleRate));
}

float MasterFxChain::Compressor::processGain(float detectorSample) noexcept
{
    // Feedback detector: always look at the signal as it will be after this
    // gain, i.e. at the previously compressed output.
    const float detectorInput = detectorSample * feedbackGain;

    // 2-pole high-pass in front of the detector.
    lp1 += hpfCoeff * (detectorInput - lp1);
    const float hp1 = detectorInput - lp1;
    lp2 += hpfCoeff * (hp1 - lp2);
    const float hp2 = hp1 - lp2;

    const float level = std::abs(hp2);

    // BYOD-style ballistics: both attack and release smooth the envelope,
    // which keeps the gain ripple low and avoids the "tinny" intermodulation
    // of the instant-attack variant.
    const float coeff = level > envelope ? attackCoeff : releaseCoeff;
    envelope = coeff * envelope + (1.0f - coeff) * level;

    if (!std::isfinite(envelope) || envelope < 0.0f)
        envelope = 0.0f;

    const float levelDb =
        juce::Decibels::gainToDecibels(envelope, -100.0f);
    const float over = levelDb - thresholdDb;

    constexpr float knee = 6.0f;
    const float slope = 1.0f - 1.0f / ratio;

    float gainReductionDb = 0.0f;

    if (over > knee * 0.5f)
    {
        gainReductionDb = -slope * over;
    }
    else if (over > -knee * 0.5f)
    {
        const float t = over + knee * 0.5f;
        gainReductionDb = -slope * t * t / (2.0f * knee);
    }

    gainReductionDb = juce::jmax(-60.0f, gainReductionDb);

    float gain = juce::Decibels::decibelsToGain(gainReductionDb);

    if (!std::isfinite(gain) || gain < 0.0f)
        gain = 1.0f;

    // Gain directly from the ballistic envelope; the same value is fed back
    // into the detector of the next sample.
    feedbackGain = gain;
    return gain;
}

float MasterFxChain::Compressor::process(float x) noexcept
{
    return x * processGain(x);
}

double MasterFxChain::tapeHysteresisProbeMaxMagnitude(double drive,
                                                       double sat,
                                                       double width,
                                                       double fieldMagnitude,
                                                       double sampleRate)
{
    TapeHysteresis model;
    model.prepare(sampleRate);
    model.cook(drive, sat, width);

    double maxMagnitude = 0.0;
    const double field = std::abs(fieldMagnitude);

    for (int cycle = 0; cycle < 128; ++cycle)
    {
        for (int half = 0; half < 64; ++half)
        {
            const double H = (half % 2 == 0) ? field : -field;
            const double M = model.process(H);

            if (! std::isfinite(M))
                return std::numeric_limits<double>::infinity();

            maxMagnitude = std::max(maxMagnitude, std::abs(M));
        }
    }

    return maxMagnitude;
}

//==============================================================================
// Hysteresis model ported from ChowTape (Jatin Chowdhury, GPLv3); see
// https://github.com/jatinchowdhury18/AnalogTapeModel
//
// The formulas follow Jatin Chowdhury's "Digitizing Hysteresis" derivation:
// the state is the magnetisation M, its derivative is integrated with an
// explicit midpoint (RK2) step and the input is the applied field H.

void MasterFxChain::TapeHysteresis::prepare(double sampleRate)
{
    T = 1.0 / juce::jmax(1.0, sampleRate);
    reset();
}

void MasterFxChain::TapeHysteresis::reset()
{
    M_n1 = 0.0;
    H_n1 = 0.0;
    H_d_n1 = 0.0;
}

void MasterFxChain::TapeHysteresis::cook(double drive, double sat, double width)
{
    M_s = 0.5 + 1.5 * (1.0 - sat);
    a = M_s / (0.01 + 6.0 * drive);
    c = std::sqrt(1.0 - width) - 0.01;
    k = 0.47875;
    nc = 1.0 - c;

    M_s_oa = M_s / a;
    M_s_oa_talpha = alpha * M_s_oa;
    M_s_oa_tc = c * M_s_oa;
    M_s_oa_tc_talpha = alpha * M_s_oa_tc;
    M_s_oaSq_tc_talpha = M_s_oa_tc_talpha / a;
    M_s_oaSq_tc_talphaSq = alpha * M_s_oaSq_tc_talpha;
}

double MasterFxChain::TapeHysteresis::hysteresisFunc(double M, double H,
                                                      double H_d) const
{
    const double Q = (H + alpha * M) / a;

    // Langevin L(Q) = coth(Q) - 1/Q and its derivative
    // L'(Q) = 1/Q^2 - coth^2(Q) + 1, with their series expansions near 0.
    // coth(Q) is evaluated once and shared between both terms (it used to
    // be recomputed inside each call, so every solver step ran two identical
    // double-precision tanh evaluations for the same Q).
    double L;
    double L_prime;

    if (std::fabs(Q) < 0.001)
    {
        L = Q / 3.0;
        L_prime = 1.0 / 3.0;
    }
    else
    {
        const double coth = 1.0 / std::tanh(Q);
        L = coth - 1.0 / Q;
        L_prime = 1.0 / (Q * Q) - coth * coth + 1.0;
    }

    const double M_diff = M_s * L - M;

    const double delta = (H_d >= 0.0) ? 1.0 : -1.0;
    const double delta_M = ((delta > 0.0) == (M_diff > 0.0)) ? 1.0 : 0.0;
    const double kap1 = nc * delta_M;

    const double f1Denom = nc * delta * k - alpha * M_diff;
    const double f1 = kap1 * M_diff / f1Denom;
    const double f2 = L_prime * M_s_oa_tc;
    const double f3 = 1.0 - L_prime * M_s_oa_tc_talpha;

    return H_d * (f1 + f2) / f3;
}

double MasterFxChain::TapeHysteresis::process(double H)
{
    const double H_d = hysteresisDeriv(H, H_n1, H_d_n1, T);

    // RK2 midpoint step.
    const double k1 = hysteresisFunc(M_n1, H_n1, H_d_n1) * T;
    const double k2 = hysteresisFunc(M_n1 + k1 * 0.5,
                                     (H + H_n1) * 0.5,
                                     (H_d + H_d_n1) * 0.5)
                      * T;

    double M = M_n1 + k2;

    // Check for instability in both directions; the explicit solver can run
    // away on extreme inputs even though the field is clipped by the caller.
    if (!std::isfinite(M) || std::abs(M) > 20.0)
        M = 0.0;

    M_n1 = M;
    H_n1 = H;
    H_d_n1 = H_d;

    return M;
}

void MasterFxChain::TapeHysteresis::processPair(TapeHysteresis& other,
                                                double* x0, double* x1,
                                                int numSamples, double inGain,
                                                double makeup)
{
#if KLANG_MASTERFX_SSE2
    // Lane 0 = *this (left), lane 1 = other (right). Every operation mirrors
    // the scalar process()/hysteresisFunc() expression order, so each lane
    // is bit-identical to an independent scalar run.
    const __m128d zero = _mm_setzero_pd();
    const __m128d one = _mm_set1_pd(1.0);
    const __m128d oneThird = _mm_set1_pd(1.0 / 3.0);
    const __m128d three = _mm_set1_pd(3.0);
    const __m128d half = _mm_set1_pd(0.5);
    const __m128d limitLow = _mm_set1_pd(-8.0);
    const __m128d limitHigh = _mm_set1_pd(8.0);
    const __m128d eps = _mm_set1_pd(0.001);
    const __m128d bound = _mm_set1_pd(20.0);
    const __m128d absMask = _mm_castsi128_pd(
        _mm_set1_epi64x(0x7fffffffffffffffLL));
    const __m128d derivB = _mm_set1_pd(0.75);
    const __m128d alphaVec = _mm_set1_pd(alpha);
    const __m128d inGainVec = _mm_set1_pd(inGain);
    const __m128d makeupVec = _mm_set1_pd(makeup);

    const __m128d Ms = _mm_set_pd(other.M_s, M_s);
    const __m128d aVec = _mm_set_pd(other.a, a);
    const __m128d ncVec = _mm_set_pd(other.nc, nc);
    const __m128d kVec = _mm_set_pd(other.k, k);
    const __m128d f2Coeff = _mm_set_pd(other.M_s_oa_tc, M_s_oa_tc);
    const __m128d f3Coeff =
        _mm_set_pd(other.M_s_oa_tc_talpha, M_s_oa_tc_talpha);
    const __m128d tVec = _mm_set_pd(other.T, T);
    const __m128d derivA = _mm_set_pd((1.0 + 0.75) / other.T,
                                      (1.0 + 0.75) / T);

    const auto hystFunc = [&](const __m128d m, const __m128d h,
                              const __m128d hd) -> __m128d
    {
        const __m128d Q =
            _mm_div_pd(_mm_add_pd(h, _mm_mul_pd(alphaVec, m)), aVec);

        // coth(Q) = 1/tanh(Q): no vector tanh on SSE2, so evaluate it per
        // lane exactly like the scalar path and load it back.
        alignas(16) double q[2];
        _mm_store_pd(q, Q);
        const __m128d coth =
            _mm_set_pd(1.0 / std::tanh(q[1]), 1.0 / std::tanh(q[0]));

        const __m128d absQ = _mm_and_pd(Q, absMask);
        const __m128d small = _mm_cmplt_pd(absQ, eps);

        const __m128d Lbig = _mm_sub_pd(coth, _mm_div_pd(one, Q));
        const __m128d Lsmall = _mm_div_pd(Q, three);
        const __m128d L = _mm_or_pd(_mm_and_pd(small, Lsmall),
                                    _mm_andnot_pd(small, Lbig));

        const __m128d invQ2 = _mm_div_pd(one, _mm_mul_pd(Q, Q));
        const __m128d LpBig = _mm_add_pd(
            _mm_sub_pd(invQ2, _mm_mul_pd(coth, coth)), one);
        const __m128d Lp = _mm_or_pd(_mm_and_pd(small, oneThird),
                                     _mm_andnot_pd(small, LpBig));

        const __m128d M_diff = _mm_sub_pd(_mm_mul_pd(Ms, L), m);

        const __m128d deltaPos = _mm_cmpge_pd(hd, zero);
        const __m128d delta = _mm_or_pd(
            _mm_and_pd(deltaPos, one),
            _mm_andnot_pd(deltaPos, _mm_set1_pd(-1.0)));
        const __m128d mPos = _mm_cmpgt_pd(M_diff, zero);
        const __m128d sameSign = _mm_cmpeq_pd(deltaPos, mPos);
        const __m128d kap1 = _mm_or_pd(_mm_and_pd(sameSign, ncVec),
                                       _mm_andnot_pd(sameSign, zero));

        const __m128d f1Denom = _mm_sub_pd(
            _mm_mul_pd(_mm_mul_pd(ncVec, delta), kVec),
            _mm_mul_pd(alphaVec, M_diff));
        const __m128d f1 = _mm_div_pd(_mm_mul_pd(kap1, M_diff), f1Denom);
        const __m128d f2 = _mm_mul_pd(Lp, f2Coeff);
        const __m128d f3 = _mm_sub_pd(one, _mm_mul_pd(Lp, f3Coeff));

        return _mm_div_pd(_mm_mul_pd(hd, _mm_add_pd(f1, f2)), f3);
    };

    __m128d MState = _mm_set_pd(other.M_n1, M_n1);
    __m128d HState = _mm_set_pd(other.H_n1, H_n1);
    __m128d HdState = _mm_set_pd(other.H_d_n1, H_d_n1);

    for (int i = 0; i < numSamples; ++i)
    {
        // Bounded field, matching juce::jlimit(-8, 8, x * inGain) including
        // its NaN pass-through.
        __m128d h = _mm_mul_pd(_mm_set_pd(x1[i], x0[i]), inGainVec);
        const __m128d below = _mm_cmplt_pd(h, limitLow);
        const __m128d above = _mm_cmpgt_pd(h, limitHigh);
        h = _mm_or_pd(_mm_and_pd(below, limitLow),
                      _mm_andnot_pd(below, h));
        h = _mm_or_pd(_mm_and_pd(above, limitHigh),
                      _mm_andnot_pd(above, h));

        const __m128d hd = _mm_sub_pd(
            _mm_mul_pd(derivA, _mm_sub_pd(h, HState)),
            _mm_mul_pd(derivB, HdState));

        // RK2 midpoint step.
        const __m128d k1 = _mm_mul_pd(hystFunc(MState, HState, HdState), tVec);
        const __m128d k2 = _mm_mul_pd(
            hystFunc(_mm_add_pd(MState, _mm_mul_pd(k1, half)),
                     _mm_mul_pd(_mm_add_pd(h, HState), half),
                     _mm_mul_pd(_mm_add_pd(hd, HdState), half)),
            tVec);

        __m128d m = _mm_add_pd(MState, k2);

        const __m128d absM = _mm_and_pd(m, absMask);
        const __m128d unstable = _mm_or_pd(_mm_cmpgt_pd(absM, bound),
                                           _mm_cmpunord_pd(m, m));
        m = _mm_or_pd(_mm_and_pd(unstable, zero),
                      _mm_andnot_pd(unstable, m));

        MState = m;
        HState = h;
        HdState = hd;

        alignas(16) double out[2];
        _mm_store_pd(out, _mm_mul_pd(m, makeupVec));
        x0[i] = out[0];
        x1[i] = out[1];
    }

    alignas(16) double state[2];
    _mm_store_pd(state, MState);
    M_n1 = state[0];
    other.M_n1 = state[1];
    _mm_store_pd(state, HState);
    H_n1 = state[0];
    other.H_n1 = state[1];
    _mm_store_pd(state, HdState);
    H_d_n1 = state[0];
    other.H_d_n1 = state[1];
#else
    for (int i = 0; i < numSamples; ++i)
    {
        const double h0 = juce::jlimit(-8.0, 8.0, x0[i] * inGain);
        x0[i] = process(h0) * makeup;
        const double h1 = juce::jlimit(-8.0, 8.0, x1[i] * inGain);
        x1[i] = other.process(h1) * makeup;
    }
#endif
}
