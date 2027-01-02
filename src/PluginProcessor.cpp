#include "PluginProcessor.h"

#include "AudioSafetyLimits.h"
#include "EnvVar.h"
#include "IrCatalog.h"
#include "KlangMcp.h"
#include "ParameterFormatting.h"
#include "PlaitsModelInfo.h"
#include "PluginEditor.h"

#if defined(_WIN32)
 #ifndef NOMINMAX
  #define NOMINMAX 1
 #endif
 #ifndef WIN32_LEAN_AND_MEAN
  #define WIN32_LEAN_AND_MEAN 1
 #endif
 #include <windows.h>
#endif

#if defined(KLANG_CLAP_PROTOTYPE) && KLANG_CLAP_PROTOTYPE
static std::atomic<int> gClapLogCount{ 0 };

static bool clapDebugEnabled()
{
    // Resolve the environment once; call sites check this before building any
    // log strings so the audio callback performs no String/heap work while
    // debug logging is off.
    static const bool enabled = klang::env::flag("KLANG_CLAP_DEBUG");
    return enabled;
}

static void clapDebugLog(const juce::String& line)
{
    if (!clapDebugEnabled())
        return;

    if (gClapLogCount.fetch_add(1, std::memory_order_relaxed) >= 4000)
        return;

    const auto file = juce::File::getSpecialLocation(
                          juce::File::tempDirectory)
                          .getChildFile("klang-clap-mod.log");
    file.appendText(line + "\n");
}

static bool clapDebugModChanged(uint32_t paramId, int32_t noteId, int16_t key,
                                float amount)
{
    struct Entry
    {
        uint32_t paramId = 0;
        int32_t noteId = 0;
        int16_t key = 0;
        float amount = 0.0f;
    };
    static std::array<Entry, 64> last{};
    static int count = 0;

    for (int i = 0; i < count; ++i)
    {
        auto& e = last[(size_t)i];
        if (e.paramId == paramId && e.noteId == noteId)
        {
            if (e.amount == amount && e.key == key)
                return false;
            e.amount = amount;
            e.key = key;
            return true;
        }
    }

    if (count < (int)last.size())
    {
        last[(size_t)count++] = Entry{ paramId, noteId, key, amount };
        return true;
    }

    return true;
}

// Parameter subclass that advertises CLAP polyphonic modulation support.
// The actual modulation events are intercepted by the processor's direct
// event handler so note_id survives; the wrapper only needs to see the flags.
class ClapPolyFloatParameter
    : public polyparam::PolyFloatParameter,
      public clap_juce_extensions::clap_juce_parameter_capabilities
{
public:
    using polyparam::PolyFloatParameter::PolyFloatParameter;

    bool supportsMonophonicModulation() override { return true; }
    bool supportsPolyphonicModulation() override { return true; }
};
using KlangClapFloatParam = ClapPolyFloatParameter;
#else
using KlangClapFloatParam = polyparam::PolyFloatParameter;
#endif

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <immintrin.h>
#include <thread>
#include <vector>

namespace
{
juce::File klangMulticoreGuiStateFile()
{
    return juce::File::getSpecialLocation(juce::File::userDocumentsDirectory)
        .getChildFile("KLANG")
        .getChildFile("ui")
        .getChildFile("gui-state.json");
}

template <typename Fn>
void klangInvokeIndexedTask(void* ctx, int index)
{
    (*static_cast<Fn*>(ctx))(index);
}

int klangPhysicalCoreCount()
{
#if defined(_WIN32)
    DWORD length = 0;
    GetLogicalProcessorInformationEx(RelationProcessorCore, nullptr, &length);

    if (length > 0)
    {
        std::vector<std::uint64_t> storage((length + 7) / 8);

        if (GetLogicalProcessorInformationEx(
                RelationProcessorCore,
                reinterpret_cast<PSYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX>(
                    storage.data()),
                &length))
        {
            int cores = 0;
            std::size_t offset = 0;

            while (offset + sizeof(SYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX)
                   <= length)
            {
                const auto* info =
                    reinterpret_cast<const SYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX*>(
                        reinterpret_cast<const std::uint8_t*>(storage.data())
                        + offset);

                if (info->Size == 0)
                    break;

                if (info->Relationship == RelationProcessorCore)
                    ++cores;

                offset += info->Size;
            }

            if (cores > 0)
                return cores;
        }
    }
#endif

    const unsigned hardware = std::thread::hardware_concurrency();
    return hardware > 0 ? juce::jmax(1, (int) hardware / 2) : 2;
}

constexpr const char* kModSourceIds[12] = {
    "mod1Source", "mod2Source", "mod3Source", "mod4Source", "mod5Source",
    "mod6Source", "mod7Source", "mod8Source", "mod9Source", "mod10Source",
    "mod11Source", "mod12Source" };
constexpr const char* kModDestIds[12] = {
    "mod1Dest", "mod2Dest", "mod3Dest", "mod4Dest", "mod5Dest",
    "mod6Dest", "mod7Dest", "mod8Dest", "mod9Dest", "mod10Dest",
    "mod11Dest", "mod12Dest" };
constexpr const char* kModAmountIds[12] = {
    "mod1Amount", "mod2Amount", "mod3Amount", "mod4Amount", "mod5Amount",
    "mod6Amount", "mod7Amount", "mod8Amount", "mod9Amount", "mod10Amount",
    "mod11Amount", "mod12Amount" };
constexpr const char* kModEnabledIds[12] = {
    "mod1Enabled", "mod2Enabled", "mod3Enabled", "mod4Enabled", "mod5Enabled",
    "mod6Enabled", "mod7Enabled", "mod8Enabled", "mod9Enabled", "mod10Enabled",
    "mod11Enabled", "mod12Enabled" };
constexpr const char* kMacroParamIds[3] = { "macro1", "macro2", "macro3" };

// Free-running poly LFOs spread the unison members of one note evenly around
// the shared free-running clock. Slot 0 (a single voice, or the main voice of
// a stack) follows the clock exactly; the other stack members are offset so
// they never modulate in lockstep. The offset is tied to the stack position,
// not to the absolute voice index: a repeated note usually lands on different
// voice slots, and an index-based offset would make the free LFO jump on
// every note-on instead of continuing its free run.
double freeLfoStackOffset(int slot, int stackCount, int lfoIndex)
{
    if (stackCount <= 1 || slot <= 0)
        return 0.0;

    const double phase =
        lfoIndex == 0
            ? (double) slot / (double) stackCount
            : lfoIndex == 1
                  ? (double) (stackCount - slot) / (double) stackCount
                  : (double) (slot * slot)
                        / (double) (stackCount * stackCount);
    return phase - std::floor(phase);
}

// Stable destination ids for "this slot's amount" targets.
constexpr int kModAmountDestFirst = 26;
constexpr int kModAmountDestLast = kModAmountDestFirst + 9;
// ADSR + trigger destinations for the three envelopes (Amp, Filter, Aux),
// appended after the existing list so old preset choice indices stay stable.
constexpr int kEnvDestFirst = 48;
constexpr int kEnvDestLast = kEnvDestFirst + 14;

// The OB-Xd 2-pole bandpass returns 0.5 * y1 while lowpass/highpass return
// unity. Compensate its passband level so it matches the other topologies and
// Drive does not have to be maxed out. +6 dB = 2.0.
constexpr float kBandpassMakeup = 2.0f;

// Filters with a nonlinear core alias when they are driven hard. The linear
// cascade settings and the Vintage Ladder types that already oversample
// internally are left at the host rate.
bool filterNeedsOversampling (sst::filters::FilterType type, int subtype)
{
    // Offline A/B diagnostic for KLANGRender: KLANG_NO_FILTER_OS=1 renders the
    // same patch without the 2x filter oversampling.
    static const bool oversamplingDisabled =
        klang::env::flag ("KLANG_NO_FILTER_OS");

    if (oversamplingDisabled)
        return false;

    // Offline A/B diagnostic: force the wrapper on for filters that normally
    // stay at the host rate (used to measure the halfband response itself).
    static const bool oversamplingForced =
        klang::env::flag ("KLANG_FORCE_FILTER_OS");

    if (oversamplingForced)
        return true;

    // A/B result (docs/filter-oversampling-ab.md): only K35 shows a robust
    // alias reduction. Diode, OB-Xd, Xpander, Cascade and Vintage Type 3 stay
    // at the host rate; forcing them on is still possible for diagnostics.
    (void) subtype;
    using FT = sst::filters::FilterType;
    return type == FT::fut_k35_lp || type == FT::fut_k35_hp;
}

// The OB-Xd Xpander LP taps get progressively brighter as the pole count
// drops. These trims keep the shallow modes close to LP4 at a mid cutoff
// (measured with a saw around 400-500 Hz); they are a loudness aid, not an
// exact transfer-function match. LP1 is still brighter at very low cutoffs.
constexpr float kXpanderLpMakeupDb[4] = { -4.0f, -2.6f, -1.3f, 0.0f };

float filterMakeupFor (sst::filters::FilterType type, int subtype, float drive01,
                       float cutoffHz, float resonance)
{
    if (type == sst::filters::fut_obxd_2pole_bp)
        return kBandpassMakeup;

    if (type == sst::filters::fut_obxd_xpander
        && subtype >= 0 && subtype <= 3)
        return juce::Decibels::decibelsToGain (kXpanderLpMakeupDb[subtype]);

    // K35 is noticeably hotter than the other models, especially at low
    // drive. Trim it towards OB-Xd 24 and back the trim off as high drive
    // starts compressing the model.
    const float d = juce::jlimit (0.0f, 1.0f, drive01);
    const float lowCut = juce::jlimit (0.0f, 1.0f, (1000.0f - cutoffHz) / 900.0f);
    const float res = juce::jlimit (0.0f, 1.0f, resonance);

    if (type == sst::filters::fut_obxd_2pole_hp)
    {
        // Highpasses keep the low end; trim them a little further, strongest
        // at low cutoffs.
        const float extra = -1.0f * lowCut;
        return juce::Decibels::decibelsToGain (-1.5f + extra);
    }

    if (type == sst::filters::fut_k35_lp)
        return juce::Decibels::decibelsToGain (-7.5f + 3.0f * d);

    if (type == sst::filters::fut_k35_hp)
    {
        // A highpass at a low cutoff keeps most of the low end. Pull it down
        // further towards the top of the range; high resonance is already
        // darker and needs less correction. The small drive-dependent part
        // keeps it from becoming too quiet when the model compresses.
        const float extra = -4.0f * lowCut * (1.0f - 0.3f * res)
                            - 1.0f * lowCut;
        return juce::Decibels::decibelsToGain (-6.0f + 0.5f * d + extra);
    }

    // The Cascade family is hotter than the other models in practice; the
    // non-lowpass modes additionally keep much more of the source. Trim the
    // whole family and give Notch/Peak/AP a little more.
    if (type == sst::filters::fut_cytomic_cascade_lp)
        return juce::Decibels::decibelsToGain (-2.0f);

    if (type == sst::filters::fut_cytomic_cascade_hp)
    {
        const float extra = -1.5f * lowCut;
        return juce::Decibels::decibelsToGain (-2.0f + extra);
    }

    if (type == sst::filters::fut_cytomic_cascade_bp)
        return juce::Decibels::decibelsToGain (-5.0f);

    if (type == sst::filters::fut_cytomic_cascade_n)
        return juce::Decibels::decibelsToGain (-8.0f);

    if (type == sst::filters::fut_cytomic_cascade_pk)
        return juce::Decibels::decibelsToGain (-9.0f);

    if (type == sst::filters::fut_cytomic_cascade_ap)
        return juce::Decibels::decibelsToGain (-7.5f);

    return 1.0f;
}

// Offline A/B diagnostic: a wire filter so the oversampling wrapper can be
// measured on its own (KLANG_OS_PASSTHROUGH=1).
SIMD_M128 filterPassthrough (sst::filters::QuadFilterUnitState*, SIMD_M128 in)
{
    return in;
}

// Poly voices are panned with an equal-power law, so a centred voice puts
// 0.707 into each channel. Paraphonic is mono; use the same centre gain so
// switching modes does not jump +3 dB.
// Snapshot of a FilterCoefficientMaker before MakeCoeffs, used to share one
// coefficient computation between voices that are provably in lockstep.
struct CoeffMakerSnapshot
{
    float noteNum;
    float resonance;
    bool firstRun;
    int leader;
    std::array<float, sst::filters::n_cm_coeffs> C;
    std::array<float, sst::filters::n_cm_coeffs> dC;
    std::array<float, sst::filters::n_cm_coeffs> tC;
    std::array<float, sst::filters::n_cm_coeffs> fromDirectLast;
};

void snapshotCoeffMaker(const sst::filters::FilterCoefficientMaker<>& maker,
                        float noteNum, float resonance, bool firstRun,
                        int leader, CoeffMakerSnapshot& out) noexcept
{
    out.noteNum = noteNum;
    out.resonance = resonance;
    out.firstRun = firstRun;
    out.leader = leader;

    for (int i = 0; i < sst::filters::n_cm_coeffs; ++i)
    {
        out.C[(size_t)i] = maker.C[i];
        out.dC[(size_t)i] = maker.dC[i];
        out.tC[(size_t)i] = maker.tC[i];
        out.fromDirectLast[(size_t)i] = maker.fromDirectLast[i];
    }
}

bool matchesCoeffMaker(const CoeffMakerSnapshot& snapshot,
                       const sst::filters::FilterCoefficientMaker<>& maker,
                       float noteNum, float resonance, bool firstRun) noexcept
{
    if (snapshot.noteNum != noteNum || snapshot.resonance != resonance
        || snapshot.firstRun != firstRun)
        return false;

    for (int i = 0; i < sst::filters::n_cm_coeffs; ++i)
        if (snapshot.C[(size_t)i] != maker.C[i]
            || snapshot.dC[(size_t)i] != maker.dC[i]
            || snapshot.tC[(size_t)i] != maker.tC[i]
            || snapshot.fromDirectLast[(size_t)i] != maker.fromDirectLast[i])
            return false;

    return true;
}

constexpr float kMonoPanGain = 0.70710678f;

struct ModEntry
{
    const char* name;
    int id;
    // Optional key for the alphabetical order. Lets the UI show a renamed
    // "Section/Name" label while the existing order (and therefore every
    // stored choice index) stays unchanged.
    const char* sortName = nullptr;
};

inline juce::String modSortName(const ModEntry& entry)
{
    return entry.sortName != nullptr ? juce::String(entry.sortName)
                                     : juce::String(entry.name);
}

constexpr int kModSourceCount = 27;
// Number of destination choices. The choice index is mapped to the stable
// destination id via modDestChoiceIds(); ids never move, the visible order is
// fixed and grouped by section.
// 84 = "Multi" (appended last so existing choice indices stay valid).
constexpr int kModDestCount = 129;
constexpr int kModDestStableIdMax = 129;
constexpr int kMultiDestChoiceValue = 84;
// New destinations (ids 85..118) mirror the Multi Edit targets: continuous
// parameters are applied through directParamDeltaNorm(), switches through the
// deferred matrix trigger destinations.
constexpr int kMatrixDestFirst = 85;
constexpr int kMatrixDestCount = kModDestCount - kMatrixDestFirst;
constexpr int kMaxModPlans = 12 + MacroSixAudioProcessor::kMultiSlotCount
                             * MacroSixAudioProcessor::kMultiMaxTargets;

// Names are sorted at startup; the ids stay stable so the DSP switches do not
// depend on the visible order. The legacy plain names are used as sort keys so
// the existing choice indices do not move when the labels gain a section
// prefix. New entries are appended at the end.
const std::vector<ModEntry>& sortedModSources()
{
    static const auto entries = []
    {
        std::vector<ModEntry> e{
            { "None", 0 }, { "Ctrl/AT", 1, "AT" },
            { "Env/ENV Amp", 2, "ENV A" }, { "Env/ENV Filter", 3, "ENV F" },
            { "LFO/LFO 1", 4, "LFO1" }, { "Ctrl/MODW", 5, "MODW" },
            { "Rand/RAND+-", 6, "RAND" }, { "Seq/SEQ", 7, "SEQ" },
            { "Seq/SEQ T", 8, "SEQ T" }, { "Ctrl/VEL", 9, "VEL" },
            { "LFO/LFO 2", 10, "LFO2" }, { "Env/ENV AUX", 11, "ENV AUX" },
            // Appended at the end of the choice list so existing source
            // indices never shift; the popup groups them under "LFO".
            { "LFO/LFO 1 Half", 12, "Zz/LFO1/2" },
            { "LFO/LFO 1 Quarter", 13, "Zz/LFO1/4" },
            { "LFO/LFO 2 Half", 14, "Zz/LFO2/2" },
            { "LFO/LFO 2 Quarter", 15, "Zz/LFO2/4" },
            // Unipolar version of RAND using the same per-note random value.
            { "Rand/RAND+", 16, "Zz/RAND+" },
            // Pitch-bend wheel, bipolar (-1..+1). Appended after all existing
            // sources so stored preset choice indices stay valid.
            { "Ctrl/BendW", 17, "Zzz/Bend" },
            // Constant unipolar +1. With the bipolar Amount knob it acts as a
            // manual offset for any destination (for example Plaits Level /
            // Accent, which otherwise only has a host parameter and no knob).
            // Appended last so existing source choice indices never move.
            { "Ctrl/Const", 18, "Zzzz/Const +1" },
            // LFO3 sources. Sort keys keep them at the very end of the choice
            // list so existing source indices never shift.
            { "LFO/LFO 3", 19, "Zzzzz/LFO3" },
            { "LFO/LFO 3 Half", 20, "Zzzzz/LFO3/2" },
            { "LFO/LFO 3 Quarter", 21, "Zzzzz/LFO3/4" },
            // MIDI expression pedal (CC 11) and foot controller (CC 4).
            // Appended so existing source choice indices never move; the
            // popup sorts its Ctrl folder alphabetically on display.
            { "Ctrl/Expression", 22, "Zzzzzzz/Expr" },
            { "Ctrl/Foot", 23, "Zzzzzzz/Foot" },
            // Host-automatable macro parameters. Appended last so existing
            // source choice indices never shift; grouped under "Macro".
            { "Macro/Macro 1", 24, "Zzzzzzzz/Macro 1" },
            { "Macro/Macro 2", 25, "Zzzzzzzz/Macro 2" },
            { "Macro/Macro 3", 26, "Zzzzzzzz/Macro 3" }
        };

        std::sort(e.begin(), e.end(), [](const ModEntry& a, const ModEntry& b)
        {
            const bool aNone = modSortName(a).equalsIgnoreCase("None");
            const bool bNone = modSortName(b).equalsIgnoreCase("None");

            if (aNone != bNone)
                return aNone;

            return modSortName(a).compareIgnoreCase(modSortName(b)) < 0;
        });

        return e;
    }();

    return entries;
}

const std::vector<ModEntry>& sortedModDests()
{
    // Frozen, section-grouped base order. The choice index of every existing
    // entry must stay fixed for host automation; new destinations are only
    // appended at the end (the popup groups/sorts by section for display).
    // Presets additionally store the stable id, resolved by the loader.
    static const auto entries = []
    {
        return std::vector<ModEntry>{
            { "None", 0 },
            { "Osc/Coarse", 7 },
            { "Osc/Fine", 5 },
            { "Osc/Timbre", 16 },
            { "Osc/Color", 14 },
            { "Osc/FM", 20 },
            { "Osc/Harmonics", 6 },
            { "Osc/Morph", 8 },
            { "Osc/Noise", 9 },
            { "Osc/Noise Filter", 47 },
            { "Osc/Trim", 85 },
            { "Osc/Plaits Decay", 64 },
            { "Osc/LPG Colour", 65 },
            { "Osc/Level Accent", 66 },
            { "Osc/FM Att", 67 },
            { "Osc/Timbre Att", 68 },
            { "Osc/Morph Att", 69 },
            { "Osc/Bend Range", 63 },
            { "Osc/Aux OSC", 78 },
            { "Osc/Trigger", 18 },
            { "Voices/Count", 86 },
            { "Voices/Unison", 87 },
            { "Voices/Detune", 19 },
            { "Voices/Pan Spread", 77 },
            { "Voices/Voice Phase", 119 },
            { "Voices/Steal Mode", 120 },
            { "Voices/Glide Mode", 88 },
            { "Voices/Glide Time", 17 },
            { "Voices/Latch", 89 },
            { "Voices/Kill", 90 },
            { "Filter/Cutoff", 2 },
            { "Filter/Resonance", 15 },
            { "Filter/Drive", 70 },
            { "Filter Mods/Mode", 91 },
            { "Filter Mods/EG Amount", 92 },
            { "Filter Mods/LFO1 Amount", 93 },
            { "Filter Mods/Velocity Amount", 94 },
            { "Filter Mods/Keytrack", 95 },
            { "Amp/Volume", 1 },
            { "Amp/Pan", 11 },
            { "Amp/Vel > Amp", 96 },
            { "Amp/LFO1 > Amp", 97 },
            { "Env/Amp Strength", 3 },
            { "Env/Filter Strength", 4 },
            { "Env/Aux Strength", 21 },
            { "Env/Amp Atk", 48 },
            { "Env/Amp Dec", 49 },
            { "Env/Amp Sus", 50 },
            { "Env/Amp Rel", 51 },
            { "Env/Amp Trig", 52 },
            { "Env/Filter Atk", 53 },
            { "Env/Filter Dec", 54 },
            { "Env/Filter Sus", 55 },
            { "Env/Filter Rel", 56 },
            { "Env/Filter Trig", 57 },
            { "Env/Aux Atk", 58 },
            { "Env/Aux Dec", 59 },
            { "Env/Aux Sus", 60 },
            { "Env/Aux Rel", 61 },
            { "Env/Aux Trig", 62 },
            { "LFO/LFO1Rate", 22 },
            { "LFO/LFO1Shape", 24 },
            { "LFO/LFO1Delay", 71 },
            { "LFO/LFO1Fade", 72 },
            { "LFO/LFO1FadeOut", 73 },
            { "LFO/LFO1 Sync", 99 },
            { "LFO/LFO1 Free", 100 },
            { "LFO/LFO1 Mode", 121 },
            { "LFO/LFO2Rate", 23 },
            { "LFO/LFO2Shape", 25 },
            { "LFO/LFO2Delay", 74 },
            { "LFO/LFO2Fade", 75 },
            { "LFO/LFO2FadeOut", 76 },
            { "LFO/LFO2 Sync", 101 },
            { "LFO/LFO2 Free", 102 },
            { "LFO/LFO2 Mode", 122 },
            { "LFO/LFO3Rate", 79 },
            { "LFO/LFO3Shape", 80 },
            { "LFO/LFO3Delay", 81 },
            { "LFO/LFO3Fade", 82 },
            { "LFO/LFO3FadeOut", 83 },
            { "LFO/LFO3 Sync", 103 },
            { "LFO/LFO3 Free", 104 },
            { "LFO/LFO3 Mode", 123 },
            { "Seq/Notes", 10 },
            { "Seq/Pitch", 12 },
            { "Seq/Range", 13 },
            { "Seq/Sync", 105 },
            { "Seq/Note Mode", 106 },
            { "Matrix/MOD1Am", 26 },
            { "Matrix/MOD2Am", 27 },
            { "Matrix/MOD3Am", 28 },
            { "Matrix/MOD4Am", 29 },
            { "Matrix/MOD5Am", 30 },
            { "Matrix/MOD6Am", 31 },
            { "Matrix/MOD7Am", 32 },
            { "Matrix/MOD8Am", 33 },
            { "Matrix/MOD9Am", 34 },
            { "Matrix/MOD10Am", 35 },
            { "ER/Pre Delay", 107 },
            { "ER/Low Cut", 108 },
            { "ER/Mix", 109 },
            { "ER/Enable", 124 },
            { "Comp/Threshold", 110 },
            { "Comp/Ratio", 111 },
            { "Comp/Attack", 112 },
            { "Comp/Release", 113 },
            { "Comp/Makeup", 114 },
            { "Comp/Auto Gain", 115 },
            { "Comp/Enable", 125 },
            { "Tape/Drive", 36 },
            { "Tape/Sat", 37 },
            { "Tape/Bias", 38 },
            { "Tape/In", 39 },
            { "Tape/Out", 40 },
            { "Tape/Wow Depth", 41 },
            { "Tape/Wow Rate", 42 },
            { "Tape/Wow Var", 43 },
            { "Tape/Wow Drift", 44 },
            { "Tape/Wow Sync", 127 },
            { "Tape/Flut Depth", 45 },
            { "Tape/Flut Rate", 46 },
            { "Tape/Flutter Sync", 128 },
            { "Tape/Auto Gain", 116 },
            { "Tape/Speed", 117 },
            { "Tape/Enable", 126 },
            { "Master/Output", 118 },
            { "Master/Enable", 129 },
            { "Multi", 84 }
        };
    }();

    return entries;
}

juce::StringArray modSourceNames()
{
    juce::StringArray names;

    for (const auto& entry : sortedModSources())
        names.add(entry.name);

    return names;
}

// Index of the default modulation source (MODW). "None" stays at index 0 in
// the parameter list for backward compatibility with old presets but is
// hidden from the UI; new/empty slots default to MODW.
int modSourceDefaultChoiceIndex()
{
    const int index = modSourceNames().indexOf("Ctrl/MODW");
    return index >= 0 ? index : 0;
}

juce::StringArray modDestNames()
{
    juce::StringArray names;

    for (const auto& entry : sortedModDests())
        names.add(entry.name);

    return names;
}

const std::array<int, kModSourceCount>& modSourceChoiceIds()
{
    static const auto ids = []
    {
        std::array<int, kModSourceCount> result{};

        for (int i = 0; i < kModSourceCount; ++i)
            result[(size_t)i] = sortedModSources()[(size_t)i].id;

        return result;
    }();

    return ids;
}

const std::array<int, kModDestCount>& modDestChoiceIds()
{
    static const auto ids = []
    {
        std::array<int, kModDestCount> result{};

        for (int i = 0; i < kModDestCount; ++i)
            result[(size_t)i] = sortedModDests()[(size_t)i].id;

        return result;
    }();

    return ids;
}

} // namespace

int modDestIdForChoice(int choiceIndex)
{
    if (choiceIndex < 0 || choiceIndex >= kModDestCount)
        return 0;

    return modDestChoiceIds()[(size_t) choiceIndex];
}

int modDestChoiceIndexForId(int id)
{
    if (id == 0)
        return 0;

    for (int i = 0; i < kModDestCount; ++i)
        if (modDestChoiceIds()[(size_t) i] == id)
            return i;

    return 0;
}

int modSourceIdForChoice(int choiceIndex)
{
    if (choiceIndex < 0 || choiceIndex >= kModSourceCount)
        return 0;

    return modSourceChoiceIds()[(size_t) choiceIndex];
}

int modSourceChoiceIndexForId(int id)
{
    if (id == 0)
        return 0;

    for (int i = 0; i < kModSourceCount; ++i)
        if (modSourceChoiceIds()[(size_t) i] == id)
            return i;

    return 0;
}

namespace
{
bool parseModChoiceParamId(const juce::String& id, bool& isSource)
{
    if (! id.startsWith("mod"))
        return false;

    const bool source = id.endsWith("Source");
    const bool dest = id.endsWith("Dest");

    if (! source && ! dest)
        return false;

    const auto numberPart =
        id.substring(3, id.length() - (source ? 6 : 4));

    if (numberPart.isEmpty() || ! numberPart.containsOnly("0123456789"))
        return false;

    const int slot = numberPart.getIntValue();

    if (slot < 1 || slot > 10)
        return false;

    isSource = source;
    return true;
}
} // namespace

void annotateModChoiceStableIds(juce::ValueTree& state)
{
    for (int i = 0; i < state.getNumChildren(); ++i)
    {
        auto child = state.getChild(i);

        if (! child.hasType("PARAM"))
            continue;

        const auto id = child.getProperty("id").toString();
        bool isSource = false;

        if (! parseModChoiceParamId(id, isSource))
            continue;

        const int choiceIndex =
            (int) (double) child.getProperty("value");

        if (isSource)
        {
            if (choiceIndex >= 0 && choiceIndex < kModSourceCount)
                child.setProperty(
                    "stableId", modSourceIdForChoice(choiceIndex), nullptr);
        }
        else if (choiceIndex >= 0 && choiceIndex < kModDestCount)
        {
            child.setProperty(
                "stableId", modDestIdForChoice(choiceIndex), nullptr);
        }
    }
}

namespace
{
void migrateModChoiceStableIds(juce::ValueTree& state)
{
    for (int i = 0; i < state.getNumChildren(); ++i)
    {
        auto child = state.getChild(i);

        if (! child.hasType("PARAM"))
            continue;

        const auto id = child.getProperty("id").toString();
        bool isSource = false;

        if (! parseModChoiceParamId(id, isSource))
            continue;

        const int rawValue = (int) (double) child.getProperty("value");
        int newIndex = -1;

        if (child.hasProperty("stableId"))
        {
            const int stableId = (int) child.getProperty("stableId");
            newIndex = isSource
                           ? modSourceChoiceIndexForId(stableId)
                           : modDestChoiceIndexForId(stableId);
        }
        else if (isSource && rawValue >= 0 && rawValue < kModSourceCount)
        {
            newIndex = rawValue;
        }
        else if (! isSource && rawValue >= 0 && rawValue < kModDestCount)
        {
            newIndex = rawValue;
        }

        if (newIndex >= 0)
        {
            // Destination "None" is hidden: the first slot falls back to
            // Multi; further slots stay inactive (None) until they are added
            // on demand.
            if (! isSource && id == "mod1Dest"
                && modDestIdForChoice(newIndex) == 0)
                newIndex = modDestChoiceIndexForId(kMultiDestChoiceValue);

            child.setProperty("value", newIndex, nullptr);
        }
    }
}
} // namespace

namespace
{
struct ParamDestEntry
{
    const char* paramId;
    int destId;
};

const std::vector<ParamDestEntry>& paramDestTable()
{
    static const std::vector<ParamDestEntry> table = {
        { "tuning", 7 },            // Osc/Coarse
        { "fineTuning", 5 },        // Osc/Fine
        { "timbre", 16 },           // Osc/Timbre
        { "color", 14 },            // Osc/Color
        { "oscFm", 20 },            // Osc/FM
        { "harmonics", 6 },         // Osc/Harmonics
        { "morph", 8 },             // Osc/Morph
        { "noiseLevel", 9 },        // Osc/Noise
        { "noiseTilt", 47 },        // Osc/Noise Filter
        { "detune", 19 },           // Osc/Detune
        { "oscTrigger", 18 },       // Osc/Trigger
        { "bendRange", 63 },        // Osc/Bend Range
        { "spread", 77 },           // Osc/Pan Spread
        { "auxOscLevel", 78 },      // Osc/Aux OSC
        { "plaitsDecay", 64 },      // Osc/Plaits Decay
        { "plaitsLpgColour", 65 },  // Osc/LPG Colour
        { "plaitsLevel", 66 },      // Osc/Level Accent
        { "plaitsFmAmount", 67 },   // Osc/FM Att
        { "plaitsTimbreAmount", 68 }, // Osc/Timbre Att
        { "plaitsMorphAmount", 69 },  // Osc/Morph Att
        { "cutoff", 2 },            // Filter/Cutoff
        { "resonance", 15 },        // Filter/Resonance
        { "drive", 70 },            // Filter/Drive
        { "envAmpStrength", 3 },    // Env/Amp Strength
        { "envFilterStrength", 4 }, // Env/Filter Strength
        { "envAuxStrength", 21 },   // Env/Aux Strength
        { "lfoRate", 22 },          // LFO/LFO1Rate
        { "lfo2Rate", 23 },         // LFO/LFO2Rate
        { "lfo3Rate", 79 },         // LFO/LFO3Rate
        { "lfoCurve", 24 },         // LFO/LFO1Shape
        { "lfo2Curve", 25 },        // LFO/LFO2Shape
        { "lfo3Curve", 80 },        // LFO/LFO3Shape
        { "lfoDelay", 71 },         // LFO/LFO1Delay
        { "lfoFade", 72 },          // LFO/LFO1Fade
        { "lfoFadeOut", 73 },       // LFO/LFO1FadeOut
        { "lfo2Delay", 74 },        // LFO/LFO2Delay
        { "lfo2Fade", 75 },         // LFO/LFO2Fade
        { "lfo2FadeOut", 76 },      // LFO/LFO2FadeOut
        { "lfo3Delay", 81 },        // LFO/LFO3Delay
        { "lfo3Fade", 82 },         // LFO/LFO3Fade
        { "lfo3FadeOut", 83 },      // LFO/LFO3FadeOut
        { "pan", 11 },              // Amp/Pan
        { "tapeDrive", 36 },        // Tape/Drive
        { "tapeSaturation", 37 },   // Tape/Sat
        { "tapeBias", 38 },         // Tape/Bias
        { "tapeInGain", 39 },       // Tape/In
        { "tapeOutGain", 40 },      // Tape/Out
        { "wowDepth", 41 },         // Tape/Wow Depth
        { "wowRate", 42 },          // Tape/Wow Rate
        { "wowVariance", 43 },      // Tape/Wow Var
        { "wowDrift", 44 },         // Tape/Wow Drift
        { "flutterDepth", 45 },     // Tape/Flut Depth
        { "flutterRate", 46 },      // Tape/Flut Rate
        { "ampAttack", 48 },        // Env/Amp Atk
        { "ampDecay", 49 },         // Env/Amp Dec
        { "ampSustain", 50 },       // Env/Amp Sus
        { "ampRelease", 51 },       // Env/Amp Rel
        { "filterAttack", 53 },     // Env/Filter Atk
        { "filterDecay", 54 },      // Env/Filter Dec
        { "filterSustain", 55 },    // Env/Filter Sus
        { "filterRelease", 56 },    // Env/Filter Rel
        { "auxAttack", 58 },        // Env/Aux Atk
        { "auxDecay", 59 },         // Env/Aux Dec
        { "auxSustain", 60 },       // Env/Aux Sus
        { "auxRelease", 61 },       // Env/Aux Rel
        { "seqRange", 13 },         // Seq/Range
        { "glideTime", 17 }         // Seq/Time
    };

    return table;
}
} // namespace

int modDestIdForParameterId(const juce::String& parameterId)
{
    for (const auto& entry : paramDestTable())
        if (parameterId == entry.paramId)
            return entry.destId;

    return 0;
}

bool isDirectMultiParamId(const juce::String& parameterId)
{
    static const char* const ids[] = {
        "unison", "velocityToAmp", "lfoToAmp", "ampVolume", "sumVolume",
        "filterEnvAmount", "lfoAmount", "velocityToCutoff", "keytrack",
        "oscTrim", "gain", "irPreDelay", "irLowCut", "irMix",
        "compThrMid", "compRatioMid", "compAttackMid", "compReleaseMid",
        "compMakeupMid", "voiceCount", "tapeInGain", "tapeOutGain"
    };

    for (const auto* id : ids)
        if (parameterId == id)
            return true;

    return false;
}

struct MatrixDestSpec
{
    int destId = 0;
    const char* paramId = nullptr;
    int kind = 0; // 0 cont, 1 bool, 2 kill, 3 compAutoGain, 4 tapeAutoGain,
                  // 5 glideMode, 6 choice
};

const std::vector<MatrixDestSpec>& matrixDestSpecs()
{
    static const std::vector<MatrixDestSpec> specs = {
        { 85, "oscTrim", 0 },
        { 86, "voiceCount", 0 },
        { 87, "unison", 0 },
        { 88, nullptr, 5 },
        { 89, "latch", 1 },
        { 90, nullptr, 2 },
        { 91, "filterMode", 6 },
        { 92, "filterEnvAmount", 0 },
        { 93, "lfoAmount", 0 },
        { 94, "velocityToCutoff", 0 },
        { 95, "keytrack", 0 },
        { 96, "velocityToAmp", 0 },
        { 97, "lfoToAmp", 0 },
        { 99, "lfoSync", 1 },
        { 100, "lfoFree", 1 },
        { 101, "lfo2Sync", 1 },
        { 102, "lfo2Free", 1 },
        { 103, "lfo3Sync", 1 },
        { 104, "lfo3Free", 1 },
        { 105, "seqSync", 1 },
        { 106, "seqNotesMode", 1 },
        { 107, "irPreDelay", 0 },
        { 108, "irLowCut", 0 },
        { 109, "irMix", 0 },
        { 110, "compThrMid", 0 },
        { 111, "compRatioMid", 0 },
        { 112, "compAttackMid", 0 },
        { 113, "compReleaseMid", 0 },
        { 114, "compMakeupMid", 0 },
        { 115, nullptr, 3 },
        { 116, nullptr, 4 },
        { 117, "tapeSpeed", 6 },
        { 118, "gain", 0 },
        { 119, "oscTrigger", 1 },
        { 120, "stealMode", 1 },
        { 121, "lfoMode", 1 },
        { 122, "lfo2Mode", 1 },
        { 123, "lfo3Mode", 1 },
        { 124, "irEnabled", 1 },
        { 125, "compEnabled", 1 },
        { 126, "tapeEnabled", 1 },
        { 127, "wowSync", 1 },
        { 128, "flutterSync", 1 },
        { 129, "masterFxEnabled", 1 }
    };

    return specs;
}

const MatrixDestSpec* matrixDestSpecForId(int destId)
{
    if (destId < kMatrixDestFirst || destId > kModDestStableIdMax)
        return nullptr;

    for (const auto& spec : matrixDestSpecs())
        if (spec.destId == destId)
            return &spec;

    return nullptr;
}

juce::String modParamIdForDestId(int destId)
{
    if (destId <= 0)
        return {};

    for (const auto& entry : paramDestTable())
        if (entry.destId == destId)
            return entry.paramId;

    for (const auto& spec : matrixDestSpecs())
    {
        if (spec.destId != destId)
            continue;

        if (spec.paramId != nullptr)
            return spec.paramId;

        switch (spec.kind)
        {
        case 2: return "kill";
        case 3: return "autoGainComp";
        case 4: return "autoGainTape";
        case 5: return "glideMode";
        default: break;
        }
    }

    return {};
}

const MatrixDestSpec* matrixDestSpecForParam(const juce::String& paramId)
{
    for (const auto& spec : matrixDestSpecs())
        if (spec.kind == 0 && spec.paramId != nullptr
            && paramId == spec.paramId)
            return &spec;

    return nullptr;
}

int modDestIdForName(const juce::String& name)
{
    const auto wanted = name.trim().toLowerCase();

    if (wanted.isEmpty())
        return 0;

    if (wanted == "multi")
        return kMultiDestChoiceValue;

    for (const auto& entry : sortedModDests())
    {
        const juce::String full(entry.name);
        if (full.equalsIgnoreCase(wanted))
            return entry.id;

        const int slash = full.lastIndexOfChar('/');
        const juce::String leaf =
            slash >= 0 ? full.substring(slash + 1) : full;

        if (leaf.equalsIgnoreCase(wanted))
            return entry.id;
    }

    return 0;
}

juce::String modDestShortLabel(int destId)
{
    for (const auto& entry : sortedModDests())
    {
        if (entry.id != destId)
            continue;

        juce::String full(entry.name);
        const int slash = full.lastIndexOfChar('/');
        juce::String leaf = slash >= 0 ? full.substring(slash + 1) : full;

        if (full.startsWith("Tape/"))
            leaf = "TAPE " + leaf;
        else if (full.startsWith("Matrix/") && leaf.endsWith("Am"))
            leaf = leaf.dropLastCharacters(2) + " AMOUNT";

        return leaf.toUpperCase();
    }

    return {};
}

namespace
{
float nextNoiseSample(uint32_t& state)
{
    state ^= state << 13;
    state ^= state >> 17;
    state ^= state << 5;
    return (float)(int32_t)state * (1.0f / 2147483648.0f);
}

// One-shot LFOs stop just below the cycle end and hold the end value; the
// tiny epsilon keeps the shape evaluators (which wrap phase by floor) at the
// end of the cycle instead of jumping to the start value.
constexpr double kOneShotEndPhase = 1.0 - 1.0e-6;

float lfoCurveExponent(int shape, float curve) noexcept
{
    // curve > 0 bends outward, curve < 0 bends inward, 0 is linear. Only the
    // shaped wave shapes need the exponent; computing it once per chunk avoids
    // a pow() on every LFO evaluation.
    if (shape != 1 && shape != 2 && shape != 4)
        return 1.0f;

    if (curve == 0.0f)
        return 1.0f;

    return std::pow(2.0f, -juce::jlimit(-1.0f, 1.0f, curve));
}

float lfoShapeValueWithExponent(int shape, double phase, float exponent,
                                float rounding,
                                const klang::mseg::Curve* mseg = nullptr)
{
    const auto p = (float)(phase - std::floor(phase));
    rounding = juce::jlimit(0.0f, 1.0f, rounding);

    auto shaped = [exponent](float x, bool rising)
    {
        x = juce::jlimit(0.0f, 1.0f, x);

        if (exponent == 1.0f)
            return x;

        if (rising)
            return std::pow(x, exponent);

        return 1.0f - std::pow(1.0f - x, exponent);
    };

    switch (shape)
    {
    case 0:
        return std::sin(p * juce::MathConstants<float>::twoPi);
    case 1:
        return -1.0f + 2.0f * shaped(p, true);
    case 2:
        return 1.0f - 2.0f * shaped(p, false);
    case 3:
    {
        if (rounding <= 0.0001f)
            return p < 0.5f ? 1.0f : -1.0f;

        // Smooth the edges symmetrically; at maximum the pulse becomes a
        // rounded trapezoid instead of a hard square.
        const float edge = rounding * 0.2f;

        auto smooth = [](float t)
        {
            t = juce::jlimit(0.0f, 1.0f, t);
            return t * t * (3.0f - 2.0f * t);
        };

        if (p < edge)
            return -1.0f + 2.0f * smooth((p + edge) / (2.0f * edge));

        if (p < 0.5f - edge)
            return 1.0f;

        if (p < 0.5f + edge)
            return 1.0f - 2.0f * smooth((p - (0.5f - edge)) / (2.0f * edge));

        if (p < 1.0f - edge)
            return -1.0f;

        return -1.0f + 2.0f * smooth((p - (1.0f - edge)) / (2.0f * edge));
    }
    case 4:
        return p < 0.5f ? -1.0f + 2.0f * shaped(p * 2.0f, true)
                        : 1.0f - 2.0f * shaped((p - 0.5f) * 2.0f, false);
    case 7:
        return mseg != nullptr ? klang::mseg::evaluate(*mseg, p) : 0.0f;
    default:
        return 0.0f;
    }
}

// S&H rounds the corner at each new random value over the first part of the
// cycle; zero keeps the hard step.
float sampleHoldValue(float current, float previous, double phase, float rounding)
{
    const float amount = juce::jlimit(0.0f, 1.0f, rounding);

    if (amount <= 0.0001f)
        return current;

    const float p = (float)(phase - std::floor(phase));
    const float width = amount * 0.5f;

    if (width <= 0.0f || p >= width)
        return current;

    const float t = juce::jlimit(0.0f, 1.0f, p / width);
    const float smooth = t * t * (3.0f - 2.0f * t);
    return previous + (current - previous) * smooth;
}

// Envelope time ranges use the same 13-octave logarithmic mapping as the
// parameter layout: 1/256 s .. 32 s -> 0 .. 1.
float envTimeToNorm(float seconds) noexcept
{
    return juce::jlimit(0.0f, 1.0f,
                        (std::log2(juce::jmax(1.0e-6f, seconds)) + 8.0f)
                            / 13.0f);
}

float envTimeFromNorm(float norm) noexcept
{
    return std::exp2(-8.0f + juce::jlimit(0.0f, 1.0f, norm) * 13.0f);
}
} // namespace

juce::String modSlotDisplayName(const juce::String& fullOrLeaf)
{
    const auto leaf = fullOrLeaf.contains("/")
                          ? fullOrLeaf.fromFirstOccurrenceOf("/", false, false)
                          : fullOrLeaf;

    // Mod-matrix slot display abbreviations (Film: 14 px, 49 px source /
    // 63 px destination text budget, no horizontal condensation). The full
    // names stay in the parameter choices and the opened browser lists.
    static const std::pair<const char*, const char*> abbreviations[] = {
        { "Env Filter", "Env Flt" },
        { "Filter Strength", "Flt Str" },
        { "Amp Strength", "Amp Str" },
        { "Aux Strength", "Aux Str" },
        // Plaits-specific oscillator destinations use the P_ prefix.
        { "Level Accent", "P_Level" },
        { "Plaits Decay", "P_Decay" },
        { "LPG Colour", "P_LPG" },
        { "Harmonics", "P_Harm" },
        { "Morph", "P_Morph" },
        { "FM Att", "P_FM" },
        { "Timbre Att", "P_Timbre" },
        { "Morph Att", "P_MorphA" },
        { "Aux OSC", "P_Aux" },
        // Braids-specific oscillator destinations use the B_ prefix.
        { "Coarse", "B_Coarse" },
        { "Color", "B_Color" },
        // LFO fade in/out pair.
        { "LFO1Fade", "LFO1 FIn" },
        { "LFO2Fade", "LFO2 FIn" },
        { "LFO3Fade", "LFO3 FIn" },
        { "LFO1FadeOut", "LFO1 FOut" },
        { "LFO2FadeOut", "LFO2 FOut" },
        { "LFO3FadeOut", "LFO3 FOut" },
        { "Noise Filter", "Noise Flt" },
        { "Bend Range", "Bend Rng" },
        { "Pan Spread", "Pan Sprd" },
        { "Voice Phase", "Voice Ph" },
        { "Steal Mode", "Steal" },
        { "Glide Mode", "Glide" },
        { "EG Amount", "EG Amt" },
        { "LFO1 Amount", "LFO1 Amt" },
        { "Velocity Amount", "Vel Amt" },
        { "Threshold", "Thresh" },
        { "Flutter Sync", "Flut Sync" },
        { "Wow Depth", "Wow Dep" },
        { "Filter Trig", "Flt Trig" },
        { "Resonance", "Reson" },
        { "Flut Depth", "Flut Dep" },
        { "Volume Sat", "Vol Sat" },
        // Mod-matrix source slots: keep the LFO rate copies compact.
        { "LFO 1", "LFO1" },
        { "LFO 2", "LFO2" },
        { "LFO 3", "LFO3" },
        { "Expression", "Expr" },
        { "Macro 1", "Macro1" },
        { "Macro 2", "Macro2" },
        { "Macro 3", "Macro3" },
    };

    for (const auto& entry : abbreviations)
        if (leaf.equalsIgnoreCase(entry.first))
            return juce::String(entry.second);

    if (leaf.equalsIgnoreCase("LFO 1 Half"))
        return juce::String("LFO1 ") + juce::String::charToString(0x00BD);
    if (leaf.equalsIgnoreCase("LFO 1 Quarter"))
        return juce::String("LFO1 ") + juce::String::charToString(0x00BC);
    if (leaf.equalsIgnoreCase("LFO 2 Half"))
        return juce::String("LFO2 ") + juce::String::charToString(0x00BD);
    if (leaf.equalsIgnoreCase("LFO 2 Quarter"))
        return juce::String("LFO2 ") + juce::String::charToString(0x00BC);
    if (leaf.equalsIgnoreCase("LFO 3 Half"))
        return juce::String("LFO3 ") + juce::String::charToString(0x00BD);
    if (leaf.equalsIgnoreCase("LFO 3 Quarter"))
        return juce::String("LFO3 ") + juce::String::charToString(0x00BC);

    return leaf;
}

float MacroSixAudioProcessor::advanceDividedLfo(
    DividedLfoState& state, double phaseInc, float rateScale, int numSamples,
    int shape, bool sampleHold, bool smoothRandom, float shapeExponent,
    float rounding, juce::Random& random, const klang::mseg::Curve* mseg,
    bool oneShot)
{
    float value = 0.0f;

    if (sampleHold)
        value = sampleHoldValue(state.randomValue, state.randomPrevious,
                                state.phase, rounding);
    else if (smoothRandom)
        value = state.randomValue
                + (state.randomTarget - state.randomValue) * (float)state.phase;
    else
        value = lfoShapeValueWithExponent(shape, state.phase, shapeExponent,
                                          rounding, mseg);

    state.phase += phaseInc * (double)rateScale * (double)numSamples;

    if (oneShot)
    {
        if (state.phase >= 1.0)
            state.phase = kOneShotEndPhase;
    }
    else if (state.phase >= 1.0)
    {
        state.phase -= std::floor(state.phase);

        if (sampleHold)
        {
            state.randomPrevious = state.randomValue;
            state.randomValue = random.nextFloat() * 2.0f - 1.0f;
        }
        else if (smoothRandom)
        {
            state.randomValue = state.randomTarget;
            state.randomTarget = random.nextFloat() * 2.0f - 1.0f;
        }
    }

    return value;
}

namespace
{
struct ChunkLfoStateKey
{
    double lfoPhase;
    double lfoPhaseInc;
    double lfoDiv2Phase;
    double lfoDiv4Phase;
    float lfoRateScale;
    float lfoFadeGain;
    float lfoFadeInc;
    float lfoDelayRemaining;
    float lfoOutGain;
    float lfoRoundMod;
    float lfoFadeModValue;
    float lfoFadeOutModValue;
    bool lfoFadingOut;

    double lfo2Phase;
    double lfo2PhaseInc;
    double lfo2Div2Phase;
    double lfo2Div4Phase;
    float lfo2RateScale;
    float lfo2FadeGain;
    float lfo2FadeInc;
    float lfo2DelayRemaining;
    float lfo2OutGain;
    float lfo2RoundMod;
    float lfo2FadeModValue;
    float lfo2FadeOutModValue;
    bool lfo2FadingOut;

    double lfo3Phase;
    double lfo3PhaseInc;
    double lfo3Div2Phase;
    double lfo3Div4Phase;
    float lfo3RateScale;
    float lfo3FadeGain;
    float lfo3FadeInc;
    float lfo3DelayRemaining;
    float lfo3OutGain;
    float lfo3RoundMod;
    float lfo3FadeModValue;
    float lfo3FadeOutModValue;
    bool lfo3FadingOut;

    int needMask;

    bool operator==(const ChunkLfoStateKey& o) const noexcept
    {
        return lfoPhase == o.lfoPhase && lfoPhaseInc == o.lfoPhaseInc
               && lfoDiv2Phase == o.lfoDiv2Phase
               && lfoDiv4Phase == o.lfoDiv4Phase
               && lfoRateScale == o.lfoRateScale
               && lfoFadeGain == o.lfoFadeGain && lfoFadeInc == o.lfoFadeInc
               && lfoDelayRemaining == o.lfoDelayRemaining
               && lfoOutGain == o.lfoOutGain && lfoRoundMod == o.lfoRoundMod
               && lfoFadeModValue == o.lfoFadeModValue
               && lfoFadeOutModValue == o.lfoFadeOutModValue
               && lfoFadingOut == o.lfoFadingOut && lfo2Phase == o.lfo2Phase
               && lfo2PhaseInc == o.lfo2PhaseInc
               && lfo2Div2Phase == o.lfo2Div2Phase
               && lfo2Div4Phase == o.lfo2Div4Phase
               && lfo2RateScale == o.lfo2RateScale
               && lfo2FadeGain == o.lfo2FadeGain
               && lfo2FadeInc == o.lfo2FadeInc
               && lfo2DelayRemaining == o.lfo2DelayRemaining
               && lfo2OutGain == o.lfo2OutGain
               && lfo2RoundMod == o.lfo2RoundMod
               && lfo2FadeModValue == o.lfo2FadeModValue
               && lfo2FadeOutModValue == o.lfo2FadeOutModValue
               && lfo2FadingOut == o.lfo2FadingOut && lfo3Phase == o.lfo3Phase
               && lfo3PhaseInc == o.lfo3PhaseInc
               && lfo3Div2Phase == o.lfo3Div2Phase
               && lfo3Div4Phase == o.lfo3Div4Phase
               && lfo3RateScale == o.lfo3RateScale
               && lfo3FadeGain == o.lfo3FadeGain
               && lfo3FadeInc == o.lfo3FadeInc
               && lfo3DelayRemaining == o.lfo3DelayRemaining
               && lfo3OutGain == o.lfo3OutGain
               && lfo3RoundMod == o.lfo3RoundMod
               && lfo3FadeModValue == o.lfo3FadeModValue
               && lfo3FadeOutModValue == o.lfo3FadeOutModValue
               && lfo3FadingOut == o.lfo3FadingOut && needMask == o.needMask;
    }
};
}

void MacroSixAudioProcessor::evaluateChunkLfos(
    int n, const int* activeVoices, int activeVoiceCount,
    const VoiceLfoSettings& s,
    std::array<VoiceLfoValues, kMaxVoices>& out,
    bool publishDisplay)
{
    const auto advanceUnusedDivider =
        [&](DividedLfoState& state, double phaseInc, float rateScale,
            bool sampleHold, bool smoothRandom, juce::Random& rng)
    {
        state.phase += phaseInc * (double)rateScale * (double)n;

        if (state.phase >= 1.0)
        {
            state.phase -= std::floor(state.phase);

            if (sampleHold)
            {
                state.randomPrevious = state.randomValue;
                state.randomValue = rng.nextFloat() * 2.0f - 1.0f;
            }
            else if (smoothRandom)
            {
                state.randomValue = state.randomTarget;
                state.randomTarget = rng.nextFloat() * 2.0f - 1.0f;
            }
        }
    };

    // Voices in lockstep (same note stack, typically unison) share identical
    // LFO state. When the waveform has no random state, evaluate the LFO for
    // the first voice and copy phase/fade results to the identical followers.
    std::array<ChunkLfoStateKey, kMaxVoices> leaderKeys;
    std::array<int, kMaxVoices> leaderVoices{};
    int leaderCount = 0;

    const bool canShareShape =
        !s.lfoMono && !s.lfo2Mono && !s.lfo3Mono && !s.sampleHoldLfo
        && !s.smoothRandomLfo && !s.sampleHoldLfo2 && !s.smoothRandomLfo2
        && !s.sampleHoldLfo3 && !s.smoothRandomLfo3;

    for (int ai = 0; ai < activeVoiceCount; ++ai)
    {
        const int vi = activeVoices[ai];
        auto& v = voices[(size_t)vi];
        auto& o = out[(size_t)vi];
        o.lfoNorm = s.monoLfoNorm;
        o.lfoOctaves = s.monoLfoOctaves;
        o.lfo2Norm = s.monoLfo2Norm;
        o.lfo2Octaves = s.monoLfo2Octaves;
        o.lfo3Norm = s.monoLfo3Norm;
        o.lfo3Octaves = s.monoLfo3Octaves;
        o.lfoDiv2Norm = s.monoLfoDiv2Norm;
        o.lfoDiv4Norm = s.monoLfoDiv4Norm;
        o.lfo2Div2Norm = s.monoLfo2Div2Norm;
        o.lfo2Div4Norm = s.monoLfo2Div4Norm;
        o.lfo3Div2Norm = s.monoLfo3Div2Norm;
        o.lfo3Div4Norm = s.monoLfo3Div4Norm;

        const bool scopeThisLfo1 =
            s.scopeLfoMode == 1 && !s.scopeLfoIsGlobal
            && vi == s.scopeVoiceIndex;
        const bool scopeThisLfo2 =
            s.scopeLfoMode == 2 && !s.scopeLfoIsGlobal
            && vi == s.scopeVoiceIndex;
        const bool scopeThisLfo3 =
            s.scopeLfoMode == 3 && !s.scopeLfoIsGlobal
            && vi == s.scopeVoiceIndex;
        const bool needLfo1Value =
            s.lfoAmount != 0.0f || s.lfoToAmp != 0.0f || s.modUsesLfo1
            || scopeThisLfo1;
        const bool needLfo2Value =
            s.lfo2Amount != 0.0f || s.lfo2ToAmp != 0.0f || s.modUsesLfo2
            || scopeThisLfo2;
        const bool needLfo3Value =
            s.lfo3Amount != 0.0f || s.lfo3ToAmp != 0.0f || s.modUsesLfo3
            || scopeThisLfo3;

        if (canShareShape && activeVoiceCount > 1 && v.clapModMask == 0)
        {
            ChunkLfoStateKey key;
            key.lfoPhase = v.lfoPhase;
            key.lfoPhaseInc = v.lfoPhaseInc;
            key.lfoDiv2Phase = v.lfoDiv2.phase;
            key.lfoDiv4Phase = v.lfoDiv4.phase;
            key.lfoRateScale = v.lfoRateScale;
            key.lfoFadeGain = v.lfoFadeGain;
            key.lfoFadeInc = v.lfoFadeInc;
            key.lfoDelayRemaining = v.lfoDelayRemaining;
            key.lfoOutGain = v.lfoOutGain;
            key.lfoRoundMod = v.lfoRoundMod;
            key.lfoFadeModValue = v.lfoFadeModValue;
            key.lfoFadeOutModValue = v.lfoFadeOutModValue;
            key.lfoFadingOut = v.lfoFadingOut;
            key.lfo2Phase = v.lfo2Phase;
            key.lfo2PhaseInc = v.lfo2PhaseInc;
            key.lfo2Div2Phase = v.lfo2Div2.phase;
            key.lfo2Div4Phase = v.lfo2Div4.phase;
            key.lfo2RateScale = v.lfo2RateScale;
            key.lfo2FadeGain = v.lfo2FadeGain;
            key.lfo2FadeInc = v.lfo2FadeInc;
            key.lfo2DelayRemaining = v.lfo2DelayRemaining;
            key.lfo2OutGain = v.lfo2OutGain;
            key.lfo2RoundMod = v.lfo2RoundMod;
            key.lfo2FadeModValue = v.lfo2FadeModValue;
            key.lfo2FadeOutModValue = v.lfo2FadeOutModValue;
            key.lfo2FadingOut = v.lfo2FadingOut;
            key.lfo3Phase = v.lfo3Phase;
            key.lfo3PhaseInc = v.lfo3PhaseInc;
            key.lfo3Div2Phase = v.lfo3Div2.phase;
            key.lfo3Div4Phase = v.lfo3Div4.phase;
            key.lfo3RateScale = v.lfo3RateScale;
            key.lfo3FadeGain = v.lfo3FadeGain;
            key.lfo3FadeInc = v.lfo3FadeInc;
            key.lfo3DelayRemaining = v.lfo3DelayRemaining;
            key.lfo3OutGain = v.lfo3OutGain;
            key.lfo3RoundMod = v.lfo3RoundMod;
            key.lfo3FadeModValue = v.lfo3FadeModValue;
            key.lfo3FadeOutModValue = v.lfo3FadeOutModValue;
            key.lfo3FadingOut = v.lfo3FadingOut;
            key.needMask = (needLfo1Value ? 1 : 0) | (needLfo2Value ? 2 : 0)
                           | (needLfo3Value ? 4 : 0);

            bool shared = false;

            for (int g = 0; g < leaderCount; ++g)
            {
                if (!(leaderKeys[(size_t)g] == key))
                    continue;

                const int lv = leaderVoices[(size_t)g];
                const auto& src = voices[(size_t)lv];
                v.lfoPhase = src.lfoPhase;
                v.lfoFadeGain = src.lfoFadeGain;
                v.lfoDelayRemaining = src.lfoDelayRemaining;
                v.lfoOutGain = src.lfoOutGain;
                v.lfoFadingOut = src.lfoFadingOut;
                v.lfoDiv2.phase = src.lfoDiv2.phase;
                v.lfoDiv4.phase = src.lfoDiv4.phase;
                v.lfo2Phase = src.lfo2Phase;
                v.lfo2FadeGain = src.lfo2FadeGain;
                v.lfo2DelayRemaining = src.lfo2DelayRemaining;
                v.lfo2OutGain = src.lfo2OutGain;
                v.lfo2FadingOut = src.lfo2FadingOut;
                v.lfo2Div2.phase = src.lfo2Div2.phase;
                v.lfo2Div4.phase = src.lfo2Div4.phase;
                v.lfo3Phase = src.lfo3Phase;
                v.lfo3FadeGain = src.lfo3FadeGain;
                v.lfo3DelayRemaining = src.lfo3DelayRemaining;
                v.lfo3OutGain = src.lfo3OutGain;
                v.lfo3FadingOut = src.lfo3FadingOut;
                v.lfo3Div2.phase = src.lfo3Div2.phase;
                v.lfo3Div4.phase = src.lfo3Div4.phase;
                o = out[(size_t)lv];
                shared = true;
                break;
            }

            if (shared)
                continue;

            if (leaderCount < kMaxVoices)
            {
                leaderKeys[(size_t)leaderCount] = key;
                leaderVoices[(size_t)leaderCount] = vi;
                ++leaderCount;
            }
        }

        if (!s.lfoMono)
        {
            float lfo = 0.0f;
            float voiceLfoFadeInc = v.lfoFadeInc;
            float voiceLfoOutInc = s.lfoOutInc;

            if (v.lfoFadeModValue != 0.0f
                || (v.clapModMask & Voice::clapBit(Voice::CT_LfoFade)) != 0)
            {
                const float voiceLfoFadeSec = juce::jlimit(
                    0.0f, 7.5f,
                    s.lfoFade + 7.5f * v.lfoFadeModValue
                        + 7.5f * v.clapMod[(size_t)Voice::CT_LfoFade]);
                voiceLfoFadeInc =
                    voiceLfoFadeSec > 0.0001f
                        ? 1.0f / (voiceLfoFadeSec * s.sampleRate)
                        : 1.0f;
            }

            if (v.lfoFadeOutModValue != 0.0f
                || (v.clapModMask & Voice::clapBit(Voice::CT_LfoFadeOut)) != 0)
            {
                const float voiceLfoOutSec = juce::jlimit(
                    0.0f, 7.5f,
                    s.lfoFadeOut + 7.5f * v.lfoFadeOutModValue
                        + 7.5f * v.clapMod[(size_t)Voice::CT_LfoFadeOut]);
                voiceLfoOutInc =
                    voiceLfoOutSec > 0.0001f
                        ? 1.0f / (voiceLfoOutSec * s.sampleRate)
                        : 1.0f;
            }

            const float voiceLfoCurve =
                juce::jlimit(-1.0f, 1.0f, s.lfoCurve + v.lfoRoundMod);
            const float voiceLfoRounding =
                juce::jlimit(0.0f, 1.0f, s.lfoRound + v.lfoRoundMod);
            const float voiceLfoExponent =
                v.lfoRoundMod == 0.0f
                    ? s.lfoBaseExponent
                    : lfoCurveExponent(s.lfoShape, voiceLfoCurve);

            if (!s.lfoFree && v.lfoDelayRemaining > 0.0f)
            {
                v.lfoDelayRemaining -= (float)n / s.sampleRate;

                if (v.lfoDelayRemaining < 0.0f)
                    v.lfoDelayRemaining = 0.0f;

                v.lfoPhase = 0.0;
                v.lfoFadeGain = 0.0f;
                v.lfoDiv2.phase = 0.0;
                v.lfoDiv4.phase = 0.0;
            }
            else
            {
                if (s.lfoFree)
                {
                    v.lfoDelayRemaining = 0.0f;
                    v.lfoFadeGain = 1.0f;
                    v.lfoOutGain = 1.0f;
                    v.lfoFadingOut = false;
                }

                if (needLfo1Value)
                {
                    if (s.sampleHoldLfo)
                        lfo = sampleHoldValue(v.lfoRandomValue,
                                              v.lfoRandomPrevious, v.lfoPhase,
                                              juce::jlimit(0.0f, 1.0f,
                                                           s.lfoRound
                                                               + v.lfoRoundMod));
                    else if (s.smoothRandomLfo)
                        lfo = v.lfoRandomValue
                              + (v.lfoRandomTarget - v.lfoRandomValue)
                                    * (float)v.lfoPhase;
                    else
                        lfo = lfoShapeValueWithExponent(
                            s.lfoShape, v.lfoPhase, voiceLfoExponent,
                            voiceLfoRounding, s.lfoMseg);
                }

                v.lfoPhase +=
                    v.lfoPhaseInc * (double)v.lfoRateScale * (double)n;

                if (s.lfoOneShot)
                {
                    if (v.lfoPhase >= 1.0)
                        v.lfoPhase = kOneShotEndPhase;
                }
                else if (v.lfoPhase >= 1.0)
                {
                    v.lfoPhase -= std::floor(v.lfoPhase);

                    if (s.sampleHoldLfo)
                    {
                        v.lfoRandomPrevious = v.lfoRandomValue;
                        v.lfoRandomValue = random.nextFloat() * 2.0f - 1.0f;
                    }
                    else if (s.smoothRandomLfo)
                    {
                        v.lfoRandomValue = v.lfoRandomTarget;
                        v.lfoRandomTarget = random.nextFloat() * 2.0f - 1.0f;
                    }
                }

                if (!s.lfoFree)
                {
                    v.lfoFadeGain =
                        std::min(1.0f, v.lfoFadeGain + voiceLfoFadeInc * (float)n);

                    if (v.lfoFadingOut)
                    {
                        v.lfoOutGain = std::max(
                            0.0f, v.lfoOutGain - voiceLfoOutInc * (float)n);

                        if (v.lfoOutGain <= 0.0f)
                            v.lfoFadingOut = false;
                    }
                }
            }

            if (s.modUsesLfo1Div2)
            {
                o.lfoDiv2Norm =
                    advanceDividedLfo(v.lfoDiv2, v.lfoPhaseInc * 0.5,
                                      v.lfoRateScale, n, s.lfoShape,
                                      s.sampleHoldLfo, s.smoothRandomLfo,
                                      voiceLfoExponent, voiceLfoRounding,
                                      dividedLfoRandom, s.lfoMseg, s.lfoOneShot)
                    * v.lfoFadeGain * v.lfoOutGain;
            }
            else
            {
                advanceUnusedDivider(v.lfoDiv2, v.lfoPhaseInc * 0.5,
                                     v.lfoRateScale, s.sampleHoldLfo,
                                     s.smoothRandomLfo, random);
                o.lfoDiv2Norm = 0.0f;
            }

            if (s.modUsesLfo1Div4)
            {
                o.lfoDiv4Norm =
                    advanceDividedLfo(v.lfoDiv4, v.lfoPhaseInc * 0.25,
                                      v.lfoRateScale, n, s.lfoShape,
                                      s.sampleHoldLfo, s.smoothRandomLfo,
                                      voiceLfoExponent, voiceLfoRounding,
                                      dividedLfoRandom, s.lfoMseg, s.lfoOneShot)
                    * v.lfoFadeGain * v.lfoOutGain;
            }
            else
            {
                advanceUnusedDivider(v.lfoDiv4, v.lfoPhaseInc * 0.25,
                                     v.lfoRateScale, s.sampleHoldLfo,
                                     s.smoothRandomLfo, random);
                o.lfoDiv4Norm = 0.0f;
            }

            o.lfoNorm = lfo * v.lfoFadeGain * v.lfoOutGain;
            o.lfoOctaves = o.lfoNorm * (s.lfoAmount / 100.0f) * 10.0f;
        }

        if (!s.lfo2Mono)
        {
            float lfo2 = 0.0f;
            float voiceLfo2FadeInc = v.lfo2FadeInc;
            float voiceLfo2OutInc = s.lfo2OutInc;

            if (v.lfo2FadeModValue != 0.0f
                || (v.clapModMask & Voice::clapBit(Voice::CT_Lfo2Fade)) != 0)
            {
                const float voiceLfo2FadeSec = juce::jlimit(
                    0.0f, 7.5f,
                    s.lfo2Fade + 7.5f * v.lfo2FadeModValue
                        + 7.5f * v.clapMod[(size_t)Voice::CT_Lfo2Fade]);
                voiceLfo2FadeInc =
                    voiceLfo2FadeSec > 0.0001f
                        ? 1.0f / (voiceLfo2FadeSec * s.sampleRate)
                        : 1.0f;
            }

            if (v.lfo2FadeOutModValue != 0.0f
                || (v.clapModMask & Voice::clapBit(Voice::CT_Lfo2FadeOut)) != 0)
            {
                const float voiceLfo2OutSec = juce::jlimit(
                    0.0f, 7.5f,
                    s.lfo2FadeOut + 7.5f * v.lfo2FadeOutModValue
                        + 7.5f * v.clapMod[(size_t)Voice::CT_Lfo2FadeOut]);
                voiceLfo2OutInc =
                    voiceLfo2OutSec > 0.0001f
                        ? 1.0f / (voiceLfo2OutSec * s.sampleRate)
                        : 1.0f;
            }

            const float voiceLfo2Curve =
                juce::jlimit(-1.0f, 1.0f, s.lfo2Curve + v.lfo2RoundMod);
            const float voiceLfo2Rounding =
                juce::jlimit(0.0f, 1.0f, s.lfo2Round + v.lfo2RoundMod);
            const float voiceLfo2Exponent =
                v.lfo2RoundMod == 0.0f
                    ? s.lfo2BaseExponent
                    : lfoCurveExponent(s.lfo2Shape, voiceLfo2Curve);

            if (!s.lfo2Free && v.lfo2DelayRemaining > 0.0f)
            {
                v.lfo2DelayRemaining -= (float)n / s.sampleRate;

                if (v.lfo2DelayRemaining < 0.0f)
                    v.lfo2DelayRemaining = 0.0f;

                v.lfo2Phase = 0.0;
                v.lfo2FadeGain = 0.0f;
                v.lfo2Div2.phase = 0.0;
                v.lfo2Div4.phase = 0.0;
            }
            else
            {
                if (s.lfo2Free)
                {
                    v.lfo2DelayRemaining = 0.0f;
                    v.lfo2FadeGain = 1.0f;
                    v.lfo2OutGain = 1.0f;
                    v.lfo2FadingOut = false;
                }

                if (needLfo2Value)
                {
                    if (s.sampleHoldLfo2)
                        lfo2 = sampleHoldValue(v.lfo2RandomValue,
                                               v.lfo2RandomPrevious,
                                               v.lfo2Phase,
                                               juce::jlimit(0.0f, 1.0f,
                                                            s.lfo2Round
                                                                + v.lfo2RoundMod));
                    else if (s.smoothRandomLfo2)
                        lfo2 = v.lfo2RandomValue
                               + (v.lfo2RandomTarget - v.lfo2RandomValue)
                                     * (float)v.lfo2Phase;
                    else
                        lfo2 = lfoShapeValueWithExponent(
                            s.lfo2Shape, v.lfo2Phase, voiceLfo2Exponent,
                            voiceLfo2Rounding, s.lfo2Mseg);
                }

                v.lfo2Phase +=
                    v.lfo2PhaseInc * (double)v.lfo2RateScale * (double)n;

                if (s.lfo2OneShot)
                {
                    if (v.lfo2Phase >= 1.0)
                        v.lfo2Phase = kOneShotEndPhase;
                }
                else if (v.lfo2Phase >= 1.0)
                {
                    v.lfo2Phase -= std::floor(v.lfo2Phase);

                    if (s.sampleHoldLfo2)
                    {
                        v.lfo2RandomPrevious = v.lfo2RandomValue;
                        v.lfo2RandomValue = random.nextFloat() * 2.0f - 1.0f;
                    }
                    else if (s.smoothRandomLfo2)
                    {
                        v.lfo2RandomValue = v.lfo2RandomTarget;
                        v.lfo2RandomTarget = random.nextFloat() * 2.0f - 1.0f;
                    }
                }

                if (!s.lfo2Free)
                {
                    v.lfo2FadeGain =
                        std::min(1.0f, v.lfo2FadeGain + voiceLfo2FadeInc * (float)n);

                    if (v.lfo2FadingOut)
                    {
                        v.lfo2OutGain = std::max(
                            0.0f, v.lfo2OutGain - voiceLfo2OutInc * (float)n);

                        if (v.lfo2OutGain <= 0.0f)
                            v.lfo2FadingOut = false;
                    }
                }
            }

            if (s.modUsesLfo2Div2)
            {
                o.lfo2Div2Norm =
                    advanceDividedLfo(v.lfo2Div2, v.lfo2PhaseInc * 0.5,
                                      v.lfo2RateScale, n, s.lfo2Shape,
                                      s.sampleHoldLfo2, s.smoothRandomLfo2,
                                      voiceLfo2Exponent, voiceLfo2Rounding,
                                      dividedLfoRandom, s.lfo2Mseg, s.lfo2OneShot)
                    * v.lfo2FadeGain * v.lfo2OutGain;
            }
            else
            {
                advanceUnusedDivider(v.lfo2Div2, v.lfo2PhaseInc * 0.5,
                                     v.lfo2RateScale, s.sampleHoldLfo2,
                                     s.smoothRandomLfo2, random);
                o.lfo2Div2Norm = 0.0f;
            }

            if (s.modUsesLfo2Div4)
            {
                o.lfo2Div4Norm =
                    advanceDividedLfo(v.lfo2Div4, v.lfo2PhaseInc * 0.25,
                                      v.lfo2RateScale, n, s.lfo2Shape,
                                      s.sampleHoldLfo2, s.smoothRandomLfo2,
                                      voiceLfo2Exponent, voiceLfo2Rounding,
                                      dividedLfoRandom, s.lfo2Mseg, s.lfo2OneShot)
                    * v.lfo2FadeGain * v.lfo2OutGain;
            }
            else
            {
                advanceUnusedDivider(v.lfo2Div4, v.lfo2PhaseInc * 0.25,
                                     v.lfo2RateScale, s.sampleHoldLfo2,
                                     s.smoothRandomLfo2, random);
                o.lfo2Div4Norm = 0.0f;
            }

            o.lfo2Norm = lfo2 * v.lfo2FadeGain * v.lfo2OutGain;
            o.lfo2Octaves = o.lfo2Norm * (s.lfo2Amount / 100.0f) * 10.0f;
        }

        if (!s.lfo3Mono)
        {
            float lfo3 = 0.0f;
            float voiceLfo3FadeInc = v.lfo3FadeInc;
            float voiceLfo3OutInc = s.lfo3OutInc;

            if (v.lfo3FadeModValue != 0.0f
                || (v.clapModMask & Voice::clapBit(Voice::CT_Lfo3Fade)) != 0)
            {
                const float voiceLfo3FadeSec = juce::jlimit(
                    0.0f, 7.5f,
                    s.lfo3Fade + 7.5f * v.lfo3FadeModValue
                        + 7.5f * v.clapMod[(size_t)Voice::CT_Lfo3Fade]);
                voiceLfo3FadeInc =
                    voiceLfo3FadeSec > 0.0001f
                        ? 1.0f / (voiceLfo3FadeSec * s.sampleRate)
                        : 1.0f;
            }

            if (v.lfo3FadeOutModValue != 0.0f
                || (v.clapModMask & Voice::clapBit(Voice::CT_Lfo3FadeOut)) != 0)
            {
                const float voiceLfo3OutSec = juce::jlimit(
                    0.0f, 7.5f,
                    s.lfo3FadeOut + 7.5f * v.lfo3FadeOutModValue
                        + 7.5f * v.clapMod[(size_t)Voice::CT_Lfo3FadeOut]);
                voiceLfo3OutInc =
                    voiceLfo3OutSec > 0.0001f
                        ? 1.0f / (voiceLfo3OutSec * s.sampleRate)
                        : 1.0f;
            }

            const float voiceLfo3Curve =
                juce::jlimit(-1.0f, 1.0f, s.lfo3Curve + v.lfo3RoundMod);
            const float voiceLfo3Rounding =
                juce::jlimit(0.0f, 1.0f, s.lfo3Round + v.lfo3RoundMod);
            const float voiceLfo3Exponent =
                v.lfo3RoundMod == 0.0f
                    ? s.lfo3BaseExponent
                    : lfoCurveExponent(s.lfo3Shape, voiceLfo3Curve);

            if (!s.lfo3Free && v.lfo3DelayRemaining > 0.0f)
            {
                v.lfo3DelayRemaining -= (float)n / s.sampleRate;

                if (v.lfo3DelayRemaining < 0.0f)
                    v.lfo3DelayRemaining = 0.0f;

                v.lfo3Phase = 0.0;
                v.lfo3FadeGain = 0.0f;
                v.lfo3Div2.phase = 0.0;
                v.lfo3Div4.phase = 0.0;
            }
            else
            {
                if (s.lfo3Free)
                {
                    v.lfo3DelayRemaining = 0.0f;
                    v.lfo3FadeGain = 1.0f;
                    v.lfo3OutGain = 1.0f;
                    v.lfo3FadingOut = false;
                }

                if (needLfo3Value)
                {
                    if (s.sampleHoldLfo3)
                        lfo3 = sampleHoldValue(v.lfo3RandomValue,
                                               v.lfo3RandomPrevious,
                                               v.lfo3Phase,
                                               juce::jlimit(0.0f, 1.0f,
                                                            s.lfo3Round
                                                                + v.lfo3RoundMod));
                    else if (s.smoothRandomLfo3)
                        lfo3 = v.lfo3RandomValue
                               + (v.lfo3RandomTarget - v.lfo3RandomValue)
                                     * (float)v.lfo3Phase;
                    else
                        lfo3 = lfoShapeValueWithExponent(
                            s.lfo3Shape, v.lfo3Phase, voiceLfo3Exponent,
                            voiceLfo3Rounding, s.lfo3Mseg);
                }

                v.lfo3Phase +=
                    v.lfo3PhaseInc * (double)v.lfo3RateScale * (double)n;

                if (s.lfo3OneShot)
                {
                    if (v.lfo3Phase >= 1.0)
                        v.lfo3Phase = kOneShotEndPhase;
                }
                else if (v.lfo3Phase >= 1.0)
                {
                    v.lfo3Phase -= std::floor(v.lfo3Phase);

                    if (s.sampleHoldLfo3)
                    {
                        v.lfo3RandomPrevious = v.lfo3RandomValue;
                        v.lfo3RandomValue = lfo3Rng.nextFloat() * 2.0f - 1.0f;
                    }
                    else if (s.smoothRandomLfo3)
                    {
                        v.lfo3RandomValue = v.lfo3RandomTarget;
                        v.lfo3RandomTarget = lfo3Rng.nextFloat() * 2.0f - 1.0f;
                    }
                }

                if (!s.lfo3Free)
                {
                    v.lfo3FadeGain =
                        std::min(1.0f, v.lfo3FadeGain + voiceLfo3FadeInc * (float)n);

                    if (v.lfo3FadingOut)
                    {
                        v.lfo3OutGain = std::max(
                            0.0f, v.lfo3OutGain - voiceLfo3OutInc * (float)n);

                        if (v.lfo3OutGain <= 0.0f)
                            v.lfo3FadingOut = false;
                    }
                }
            }

            if (s.modUsesLfo3Div2)
            {
                o.lfo3Div2Norm =
                    advanceDividedLfo(v.lfo3Div2, v.lfo3PhaseInc * 0.5,
                                      v.lfo3RateScale, n, s.lfo3Shape,
                                      s.sampleHoldLfo3, s.smoothRandomLfo3,
                                      voiceLfo3Exponent, voiceLfo3Rounding,
                                      lfo3DividedRng, s.lfo3Mseg, s.lfo3OneShot)
                    * v.lfo3FadeGain * v.lfo3OutGain;
            }
            else
            {
                advanceUnusedDivider(v.lfo3Div2, v.lfo3PhaseInc * 0.5,
                                     v.lfo3RateScale, s.sampleHoldLfo3,
                                     s.smoothRandomLfo3, lfo3Rng);
                o.lfo3Div2Norm = 0.0f;
            }

            if (s.modUsesLfo3Div4)
            {
                o.lfo3Div4Norm =
                    advanceDividedLfo(v.lfo3Div4, v.lfo3PhaseInc * 0.25,
                                      v.lfo3RateScale, n, s.lfo3Shape,
                                      s.sampleHoldLfo3, s.smoothRandomLfo3,
                                      voiceLfo3Exponent, voiceLfo3Rounding,
                                      lfo3DividedRng, s.lfo3Mseg, s.lfo3OneShot)
                    * v.lfo3FadeGain * v.lfo3OutGain;
            }
            else
            {
                advanceUnusedDivider(v.lfo3Div4, v.lfo3PhaseInc * 0.25,
                                     v.lfo3RateScale, s.sampleHoldLfo3,
                                     s.smoothRandomLfo3, lfo3Rng);
                o.lfo3Div4Norm = 0.0f;
            }

            o.lfo3Norm = lfo3 * v.lfo3FadeGain * v.lfo3OutGain;
            o.lfo3Octaves = o.lfo3Norm * (s.lfo3Amount / 100.0f) * 10.0f;
        }
    }

    // Preview playhead phase for the editor (poly/non-mono modes). Mono and
    // free-running clocks are published by the global LFO code instead. Only
    // the group containing the scope voice (the main driver group) publishes
    // this, so workers never read a voice another worker is updating.
    const int rep =
        (s.scopeVoiceIndex >= 0 && s.scopeVoiceIndex < kMaxVoices)
            ? s.scopeVoiceIndex
            : (activeVoiceCount > 0 ? activeVoices[0] : -1);
    if (publishDisplay && rep >= 0)
    {
        const auto& rv = voices[(size_t) rep];

        if (! s.lfoMono)
            lfoDisplayPhase[0].store(
                (float)(rv.lfoPhase - std::floor(rv.lfoPhase)),
                std::memory_order_relaxed);
        if (! s.lfo2Mono)
            lfoDisplayPhase[1].store(
                (float)(rv.lfo2Phase - std::floor(rv.lfo2Phase)),
                std::memory_order_relaxed);
        if (! s.lfo3Mono)
            lfoDisplayPhase[2].store(
                (float)(rv.lfo3Phase - std::floor(rv.lfo3Phase)),
                std::memory_order_relaxed);
    }
}


MacroSixAudioProcessor::MacroSixAudioProcessor()
    : AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, &undoManager, "PARAMETERS", createParameterLayout()),
      masterFx(apvts)
{
    cacheParameterPointers();
    for (auto& sample : scopeBuffer)
        sample.store(0.0f, std::memory_order_relaxed);
    for (auto& sample : filterSpectrumBuffer)
        sample.store(0.0f, std::memory_order_relaxed);
    for (auto& signal : inputCurveSignal)
        signal.store(0.0f, std::memory_order_relaxed);
    scopeWriteCursor = 0;
    scopeValidCursor = 0;
    scopeHistoryDirty = false;
    filterSpectrumWasActiveAudio = false;
    gainSmooth.setCurrentAndTargetValue(0.0f);
    oscTrimSmooth.setCurrentAndTargetValue(1.0f);
    for (auto& fired : multiTriggerFired)
        fired.store(false, std::memory_order_relaxed);

    for (auto& level : multiTriggerLevel)
        level.store(0.0f, std::memory_order_relaxed);

    multiTriggerLevelPrev.fill(-1.0f);
    multiTriggerGatePrev.fill(false);
    multiTriggerAppliedChoice.fill(-1);

    directMatrixValues.fill(0.0f);
    matrixDestValues.fill(0.0f);

    for (auto& level : matrixDestLevels)
        level.store(0.0f, std::memory_order_relaxed);

    matrixDestLevelPrev.fill(-1.0f);
    matrixDestAppliedGate.fill(false);
    matrixDestAppliedChoice.fill(-1);

#if defined(KLANG_CLAP_PROTOTYPE) && KLANG_CLAP_PROTOTYPE
    const auto clapHash = [](const char* id)
    {
        return (uint32_t)juce::String(id).hashCode();
    };
    clapTargetParamIds = {
        clapHash("cutoff"), clapHash("resonance"), clapHash("drive"),
        clapHash("filterAttack"), clapHash("filterDecay"),
        clapHash("filterSustain"), clapHash("filterRelease"),
        clapHash("ampAttack"), clapHash("ampDecay"),
        clapHash("ampSustain"), clapHash("ampRelease"),
        clapHash("harmonics"), clapHash("timbre"), clapHash("color"),
        clapHash("morph"), clapHash("noiseLevel"), clapHash("noiseTilt"),
        clapHash("tuning"), clapHash("fineTuning"), clapHash("detune"),
        clapHash("ampVolume"), clapHash("pan"),
        clapHash("lfoRate"), clapHash("lfoDelay"), clapHash("lfoFade"),
        clapHash("lfoFadeOut"), clapHash("lfo2Rate"), clapHash("lfo2Delay"),
        clapHash("lfo2Fade"), clapHash("lfo2FadeOut"),
        clapHash("bendRange"), clapHash("oscFm"),
        clapHash("oscTriggerGate"), clapHash("envAmpStrength"),
        clapHash("envFilterStrength"), clapHash("envAuxStrength"),
        clapHash("envAmpTrig"), clapHash("envFilterTrig"),
        clapHash("envAuxTrig"), clapHash("seqNotes"),
        clapHash("seqPitch"), clapHash("plaitsDecay"),
        clapHash("plaitsLpgColour"), clapHash("plaitsLevel"),
        clapHash("plaitsFmAmount"), clapHash("plaitsTimbreAmount"),
        clapHash("plaitsMorphAmount"), clapHash("auxAttack"),
        clapHash("auxDecay"), clapHash("auxSustain"),
        clapHash("auxRelease"), clapHash("lfoRound"),
        clapHash("lfo2Round"), clapHash("seqRange"),
        clapHash("glideTime"), clapHash("spread"),
        clapHash("auxOscLevel"),
        clapHash("lfo3Rate"), clapHash("lfo3Delay"), clapHash("lfo3Fade"),
        clapHash("lfo3FadeOut"), clapHash("lfo3Round")
    };

    for (size_t i = 0; i < clapTargetParamIds.size(); ++i)
        clapTargetLookup[i] = { clapTargetParamIds[i], (uint8_t)i };

    std::sort(clapTargetLookup.begin(), clapTargetLookup.end(),
              [](const auto& a, const auto& b)
              { return a.first < b.first; });
    clapPendingLookup.fill(-1);
#endif

    const auto initFile =
        juce::File::getSpecialLocation(juce::File::userDocumentsDirectory)
            .getChildFile("KLANG")
            .getChildFile("Presets")
            .getChildFile("Init.xml");

    if (initFile.existsAsFile())
    {
        if (auto xml = juce::XmlDocument::parse(initFile))
        {
            auto initState = juce::ValueTree::fromXml(*xml);
            // The theme belongs to the plugin state, not to presets.
            initState.removeProperty("theme", nullptr);
            loadState(initState);
            defaultPresetLoaded = true;
        }
    }

    // Written into new states and presets so old destination indices are only
    // remapped once. The section labels were added without moving any existing
    // choice index, so the value only marks the new slot count.
    apvts.state.setProperty("modMatrixOrder", 14, nullptr);
    apvts.state.setProperty("levelPercentOrder", 2, nullptr);
    apvts.state.setProperty("lfoDivisionOrder", 2, nullptr);

    mcp = std::make_unique<KlangMcp>(*this);

    if (KlangMcp::readEnabledFromGuiState())
        mcp->setEnabled(true);

    {
        // Auto scales with physical cores (hyper-threads add little for this
        // FP-heavy work), leaves one core for the audio thread/host and caps
        // at 4 workers (the serial Master FX stage limits further gains).
        const int physicalCores = klangPhysicalCoreCount();
        const int autoWorkers =
            physicalCores <= 1 ? 0
                               : juce::jlimit(2, kMulticoreMaxThreads,
                                              physicalCores - 1);
        multicoreAutoWorkers.store(autoWorkers, std::memory_order_relaxed);
    }

    reloadMulticoreConfigFromGuiState();
}

MacroSixAudioProcessor::~MacroSixAudioProcessor()
{
    // KlangMcp's destructor stops the HTTP thread without touching the saved
    // mcpEnabled preference. The multicore pool joins its workers too.
    multicorePool.stop();
    mcp.reset();
}

bool MacroSixAudioProcessor::setMcpEnabled(bool enabled)
{
    if (mcp == nullptr)
        return false;

    return mcp->setEnabled(enabled);
}

bool MacroSixAudioProcessor::isMcpRunning() const
{
    return mcp != nullptr && mcp->isEnabled();
}

juce::String MacroSixAudioProcessor::getMcpStatusText() const
{
    return mcp != nullptr ? mcp->getStatusText() : juce::String();
}

juce::String MacroSixAudioProcessor::getMcpUrl() const
{
    return mcp != nullptr ? mcp->getUrl() : juce::String();
}

MacroSixAudioProcessor::MulticoreMode
MacroSixAudioProcessor::getMulticoreMode() const noexcept
{
    const int mode = multicoreModeIndex.load(std::memory_order_relaxed);

    if (mode == (int) MulticoreMode::Auto)
        return MulticoreMode::Auto;

    if (mode == (int) MulticoreMode::Manual)
        return MulticoreMode::Manual;

    return MulticoreMode::Off;
}

int MacroSixAudioProcessor::getMulticoreThreads() const noexcept
{
    return multicoreThreadsSetting.load(std::memory_order_relaxed);
}

int MacroSixAudioProcessor::getMulticoreWorkerCount() const noexcept
{
    const auto mode = getMulticoreMode();

    if (mode == MulticoreMode::Off)
        return 0;

    if (mode == MulticoreMode::Manual)
        return juce::jlimit(kMulticoreMinThreads, kMulticoreMaxThreads,
                            getMulticoreThreads());

    // Conservative default, computed once in the constructor from the
    // physical core count: 2..4 workers, capped by kMulticoreMaxThreads.
    return multicoreAutoWorkers.load(std::memory_order_relaxed);
}

void MacroSixAudioProcessor::writeMulticoreConfigToGuiState() const
{
    const auto file = klangMulticoreGuiStateFile();
    auto* root = new juce::DynamicObject();

    if (file.existsAsFile())
    {
        const auto parsed = juce::JSON::parse(file.loadFileAsString());

        if (auto* existing = parsed.getDynamicObject())
            for (const auto& prop : existing->getProperties())
                root->setProperty(prop.name, prop.value);
    }

    const auto mode = getMulticoreMode();
    root->setProperty(
        "multicoreMode",
        mode == MulticoreMode::Manual ? "manual"
        : mode == MulticoreMode::Auto ? "on"
                                      : "off");
    root->setProperty("multicoreThreads", getMulticoreThreads());
    file.getParentDirectory().createDirectory();
    file.replaceWithText(juce::JSON::toString(juce::var(root), true));
}

void MacroSixAudioProcessor::ensureMulticorePoolForCurrentSetting()
{
    if (getMulticoreMode() == MulticoreMode::Off)
        return;

    const int workers = juce::jmin(
        kMaxVoices - 1, getMulticoreWorkerCount());

    if (workers > 0)
        multicorePool.ensureCapacity(workers);
}

void MacroSixAudioProcessor::setMulticoreConfig(MulticoreMode mode,
                                                int threads)
{
    const int clampedThreads = juce::jlimit(
        kMulticoreMinThreads, kMulticoreMaxThreads, threads);

    if (mode != MulticoreMode::Off && mode != MulticoreMode::Auto
        && mode != MulticoreMode::Manual)
        mode = MulticoreMode::Off;

    // Create the worker threads before the audio thread can observe the new
    // mode, so a live switch never hits a half-initialised pool. Switching to
    // Off just parks the pool (audio may still be inside a block right now);
    // prepareToPlay/releaseResources tear it down safely.
    if (mode != MulticoreMode::Off)
    {
        int requestedWorkers = 0;

        if (mode == MulticoreMode::Manual)
            requestedWorkers = clampedThreads;
        else
            requestedWorkers =
                multicoreAutoWorkers.load(std::memory_order_relaxed);

        if (requestedWorkers > 0)
            multicorePool.ensureCapacity(
                juce::jmin(kMaxVoices - 1, requestedWorkers));
    }

    const int modeIndex = (int) mode;
    const bool changed =
        multicoreModeIndex.load(std::memory_order_relaxed) != modeIndex
        || multicoreThreadsSetting.load(std::memory_order_relaxed)
               != clampedThreads;

    multicoreModeIndex.store(modeIndex, std::memory_order_relaxed);
    multicoreThreadsSetting.store(clampedThreads, std::memory_order_relaxed);

    if (changed)
        writeMulticoreConfigToGuiState();
}

void MacroSixAudioProcessor::setMulticoreMode(MulticoreMode mode)
{
    setMulticoreConfig(mode, getMulticoreThreads());
}

void MacroSixAudioProcessor::reloadMulticoreConfigFromGuiState()
{
    MulticoreMode mode = MulticoreMode::Off;
    int threads = kDefaultMulticoreThreads;

    if (auto file = klangMulticoreGuiStateFile(); file.existsAsFile())
    {
        const auto parsed = juce::JSON::parse(file.loadFileAsString());

        if (auto* obj = parsed.getDynamicObject())
        {
            const auto modeText =
                obj->getProperty("multicoreMode").toString().trim().toLowerCase();

            if (modeText == "auto" || modeText == "on")
                mode = MulticoreMode::Auto;
            else if (modeText == "manual" || modeText == "on")
                mode = MulticoreMode::Manual;
            else if (modeText == "off")
                mode = MulticoreMode::Off;

            const auto threadsValue = obj->getProperty("multicoreThreads");

            if (! threadsValue.isVoid())
                threads = juce::jlimit(kMulticoreMinThreads,
                                       kMulticoreMaxThreads,
                                       (int) threadsValue);
        }
    }

    multicoreModeIndex.store((int) mode, std::memory_order_relaxed);
    multicoreThreadsSetting.store(threads, std::memory_order_relaxed);
}

void MacroSixAudioProcessor::injectMcpMidiMessage(
    const juce::MidiMessage& message, int sampleOffset)
{
    const juce::ScopedLock lock(mcpMidiLock);
    mcpPendingMidi.addEvent(message, juce::jmax(0, sampleOffset));
}

void MacroSixAudioProcessor::cacheParameterPointers()
{
    cachedParam.p_ampAttack = apvts.getRawParameterValue("ampAttack");
    cachedParam.p_ampAttackCurve = apvts.getRawParameterValue("ampAttackCurve");
    cachedParam.p_ampDecay = apvts.getRawParameterValue("ampDecay");
    cachedParam.p_ampDecayCurve = apvts.getRawParameterValue("ampDecayCurve");
    cachedParam.p_ampEnvMode = apvts.getRawParameterValue("ampEnvMode");
    cachedParam.p_ampRelease = apvts.getRawParameterValue("ampRelease");
    cachedParam.p_ampReleaseCurve = apvts.getRawParameterValue("ampReleaseCurve");
    cachedParam.p_ampSustain = apvts.getRawParameterValue("ampSustain");
    cachedParam.p_auxAttack = apvts.getRawParameterValue("auxAttack");
    cachedParam.p_auxAttackCurve = apvts.getRawParameterValue("auxAttackCurve");
    cachedParam.p_auxDecay = apvts.getRawParameterValue("auxDecay");
    cachedParam.p_auxDecayCurve = apvts.getRawParameterValue("auxDecayCurve");
    cachedParam.p_auxEnvMode = apvts.getRawParameterValue("auxEnvMode");
    cachedParam.p_auxRelease = apvts.getRawParameterValue("auxRelease");
    cachedParam.p_auxReleaseCurve = apvts.getRawParameterValue("auxReleaseCurve");
    cachedParam.p_auxSustain = apvts.getRawParameterValue("auxSustain");
    cachedParam.p_bendRange = apvts.getRawParameterValue("bendRange");
    cachedParam.p_cascadeLpSubtype = apvts.getRawParameterValue("cascadeLpSubtype");
    cachedParam.p_cascadeSubtype = apvts.getRawParameterValue("cascadeSubtype");
    cachedParam.p_color = apvts.getRawParameterValue("color");
    cachedParam.p_cutoff = apvts.getRawParameterValue("cutoff");
    cachedParam.p_detune = apvts.getRawParameterValue("detune");
    cachedParam.p_diodeSubtype = apvts.getRawParameterValue("diodeSubtype");
    cachedParam.p_drive = apvts.getRawParameterValue("drive");
    for (int i = 0; i < MacroSixAudioProcessor::kMacroCount; ++i)
        cachedParam.p_macro[(size_t) i] = apvts.getRawParameterValue(kMacroParamIds[i]);
    cachedParam.p_envMode = apvts.getRawParameterValue("envMode");
    cachedParam.p_filterAttack = apvts.getRawParameterValue("filterAttack");
    cachedParam.p_filterAttackCurve = apvts.getRawParameterValue("filterAttackCurve");
    cachedParam.p_filterDecay = apvts.getRawParameterValue("filterDecay");
    cachedParam.p_filterDecayCurve = apvts.getRawParameterValue("filterDecayCurve");
    cachedParam.p_filterEnvAmount = apvts.getRawParameterValue("filterEnvAmount");
    cachedParam.p_filterMode = apvts.getRawParameterValue("filterMode");
    cachedParam.p_filterRelease = apvts.getRawParameterValue("filterRelease");
    cachedParam.p_filterReleaseCurve = apvts.getRawParameterValue("filterReleaseCurve");
    cachedParam.p_filterSubtype = apvts.getRawParameterValue("filterSubtype");
    cachedParam.p_filterSustain = apvts.getRawParameterValue("filterSustain");
    cachedParam.p_filterType = apvts.getRawParameterValue("filterType");
    cachedParam.p_fineTuning = apvts.getRawParameterValue("fineTuning");
    cachedParam.p_gain = apvts.getRawParameterValue("gain");
    cachedParam.p_glide = apvts.getRawParameterValue("glide");
    cachedParam.p_glideAlways = apvts.getRawParameterValue("glideAlways");
    cachedParam.p_glideTime = apvts.getRawParameterValue("glideTime");
    cachedParam.p_harmonics = apvts.getRawParameterValue("harmonics");
    cachedParam.p_keytrack = apvts.getRawParameterValue("keytrack");
    cachedParam.p_ladderSubtype = apvts.getRawParameterValue("ladderSubtype");
    cachedParam.p_latch = apvts.getRawParameterValue("latch");
    cachedParam.p_latchKill = apvts.getRawParameterValue("latchKill");
    cachedParam.p_lfo2Amount = apvts.getRawParameterValue("lfo2Amount");
    cachedParam.p_lfo2Curve = apvts.getRawParameterValue("lfo2Curve");
    cachedParam.p_lfo2Delay = apvts.getRawParameterValue("lfo2Delay");
    cachedParam.p_lfo2Division = apvts.getRawParameterValue("lfo2Division");
    cachedParam.p_lfo2Fade = apvts.getRawParameterValue("lfo2Fade");
    cachedParam.p_lfo2FadeOut = apvts.getRawParameterValue("lfo2FadeOut");
    cachedParam.p_lfo2Free = apvts.getRawParameterValue("lfo2Free");
    cachedParam.p_lfo2OneShot = apvts.getRawParameterValue("lfo2OneShot");
    cachedParam.p_lfo2Mode = apvts.getRawParameterValue("lfo2Mode");
    cachedParam.p_lfo2Rate = apvts.getRawParameterValue("lfo2Rate");
    cachedParam.p_lfo2Round = apvts.getRawParameterValue("lfo2Round");
    cachedParam.p_lfo2Shape = apvts.getRawParameterValue("lfo2Shape");
    cachedParam.p_lfo2Sync = apvts.getRawParameterValue("lfo2Sync");
    cachedParam.p_lfo2ToAmp = apvts.getRawParameterValue("lfo2ToAmp");
    cachedParam.p_lfo3Amount = apvts.getRawParameterValue("lfo3Amount");
    cachedParam.p_lfo3Curve = apvts.getRawParameterValue("lfo3Curve");
    cachedParam.p_lfo3Delay = apvts.getRawParameterValue("lfo3Delay");
    cachedParam.p_lfo3Division = apvts.getRawParameterValue("lfo3Division");
    cachedParam.p_lfo3Fade = apvts.getRawParameterValue("lfo3Fade");
    cachedParam.p_lfo3FadeOut = apvts.getRawParameterValue("lfo3FadeOut");
    cachedParam.p_lfo3Free = apvts.getRawParameterValue("lfo3Free");
    cachedParam.p_lfo3OneShot = apvts.getRawParameterValue("lfo3OneShot");
    cachedParam.p_lfo3Mode = apvts.getRawParameterValue("lfo3Mode");
    cachedParam.p_lfo3Rate = apvts.getRawParameterValue("lfo3Rate");
    cachedParam.p_lfo3Round = apvts.getRawParameterValue("lfo3Round");
    cachedParam.p_lfo3Shape = apvts.getRawParameterValue("lfo3Shape");
    cachedParam.p_lfo3Sync = apvts.getRawParameterValue("lfo3Sync");
    cachedParam.p_lfo3ToAmp = apvts.getRawParameterValue("lfo3ToAmp");
    cachedParam.p_lfoAmount = apvts.getRawParameterValue("lfoAmount");
    cachedParam.p_lfoCurve = apvts.getRawParameterValue("lfoCurve");
    cachedParam.p_lfoDelay = apvts.getRawParameterValue("lfoDelay");
    cachedParam.p_lfoDivision = apvts.getRawParameterValue("lfoDivision");
    cachedParam.p_lfoFade = apvts.getRawParameterValue("lfoFade");
    cachedParam.p_lfoFadeOut = apvts.getRawParameterValue("lfoFadeOut");
    cachedParam.p_lfoFree = apvts.getRawParameterValue("lfoFree");
    cachedParam.p_lfoOneShot = apvts.getRawParameterValue("lfoOneShot");
    cachedParam.p_lfoMode = apvts.getRawParameterValue("lfoMode");
    cachedParam.p_lfoRate = apvts.getRawParameterValue("lfoRate");
    cachedParam.p_lfoRound = apvts.getRawParameterValue("lfoRound");
    cachedParam.p_lfoShape = apvts.getRawParameterValue("lfoShape");
    cachedParam.p_lfoSync = apvts.getRawParameterValue("lfoSync");
    cachedParam.p_lfoToAmp = apvts.getRawParameterValue("lfoToAmp");
    cachedParam.p_morph = apvts.getRawParameterValue("morph");
    cachedParam.p_noiseLevel = apvts.getRawParameterValue("noiseLevel");
    cachedParam.p_noiseTilt = apvts.getRawParameterValue("noiseTilt");
    cachedParam.p_noiseColor = apvts.getRawParameterValue("noiseColor");
    cachedParam.p_noiseFilterMode =
        apvts.getRawParameterValue("noiseFilterMode");
    cachedParam.p_auxOscLevel = apvts.getRawParameterValue("auxOscLevel");
    cachedParam.p_oscTrim = apvts.getRawParameterValue("oscTrim");
    cachedParam.p_obxd2Subtype = apvts.getRawParameterValue("obxd2Subtype");
    cachedParam.p_obxd4Subtype = apvts.getRawParameterValue("obxd4Subtype");
    cachedParam.p_oscTrigger = apvts.getRawParameterValue("oscTrigger");
    cachedParam.p_oscFm = apvts.getRawParameterValue("oscFm");
    cachedParam.p_oscTriggerGate = apvts.getRawParameterValue("oscTriggerGate");
    cachedParam.p_envAmpStrength = apvts.getRawParameterValue("envAmpStrength");
    cachedParam.p_envFilterStrength = apvts.getRawParameterValue("envFilterStrength");
    cachedParam.p_envAuxStrength = apvts.getRawParameterValue("envAuxStrength");
    cachedParam.p_envAmpTrig = apvts.getRawParameterValue("envAmpTrig");
    cachedParam.p_envFilterTrig = apvts.getRawParameterValue("envFilterTrig");
    cachedParam.p_envAuxTrig = apvts.getRawParameterValue("envAuxTrig");
    cachedParam.p_seqNotes = apvts.getRawParameterValue("seqNotes");
    cachedParam.p_seqPitch = apvts.getRawParameterValue("seqPitch");
    cachedParam.p_plaitsDecay = apvts.getRawParameterValue("plaitsDecay");
    cachedParam.p_plaitsLpgColour = apvts.getRawParameterValue("plaitsLpgColour");
    cachedParam.p_plaitsLevel = apvts.getRawParameterValue("plaitsLevel");
    cachedParam.p_plaitsFmAmount = apvts.getRawParameterValue("plaitsFmAmount");
    cachedParam.p_plaitsTimbreAmount = apvts.getRawParameterValue("plaitsTimbreAmount");
    cachedParam.p_plaitsMorphAmount = apvts.getRawParameterValue("plaitsMorphAmount");
    cachedParam.p_resonance = apvts.getRawParameterValue("resonance");
    cachedParam.p_scopeLfo = apvts.getRawParameterValue("scopeLfo");
    cachedParam.p_scopePost = apvts.getRawParameterValue("scopePost");
    cachedParam.p_seqDivision = apvts.getRawParameterValue("seqDivision");
    cachedParam.p_seqNotesMode = apvts.getRawParameterValue("seqNotesMode");
    cachedParam.p_seqRange = apvts.getRawParameterValue("seqRange");
    cachedParam.p_seqRate = apvts.getRawParameterValue("seqRate");
    cachedParam.p_seqSync = apvts.getRawParameterValue("seqSync");
    cachedParam.p_shape = apvts.getRawParameterValue("shape");
    cachedParam.p_spread = apvts.getRawParameterValue("spread");
    cachedParam.p_stealMode = apvts.getRawParameterValue("stealMode");
    cachedParam.p_timbre = apvts.getRawParameterValue("timbre");
    cachedParam.p_tuning = apvts.getRawParameterValue("tuning");
    cachedParam.p_unison = apvts.getRawParameterValue("unison");
    cachedParam.p_velocityToAmp = apvts.getRawParameterValue("velocityToAmp");
    cachedParam.p_velocityToCutoff = apvts.getRawParameterValue("velocityToCutoff");
    cachedParam.p_ampVolume = apvts.getRawParameterValue("ampVolume");
    cachedParam.p_ampSat = apvts.getRawParameterValue("ampSat");
    cachedParam.p_pan = apvts.getRawParameterValue("pan");
    cachedParam.p_voiceCount = apvts.getRawParameterValue("voiceCount");
    cachedParam.p_xpanderSubtype = apvts.getRawParameterValue("xpanderSubtype");
    for (int i = 0; i < 5; ++i)
    {
        seqStepParams[(size_t)i] =
            apvts.getRawParameterValue("seqStep" + juce::String(i + 1));
        seqStepOnParams[(size_t)i] =
            apvts.getRawParameterValue("seqStepOn" + juce::String(i + 1));
    }
    for (int i = 0; i < kMultiSlotCount; ++i)
    {
        cachedParam.p_modSource[(size_t)i] =
            apvts.getRawParameterValue(kModSourceIds[i]);
        cachedParam.p_modDest[(size_t)i] =
            apvts.getRawParameterValue(kModDestIds[i]);
        cachedParam.p_modAmount[(size_t)i] =
            apvts.getRawParameterValue(kModAmountIds[i]);
        cachedParam.p_modEnabled[(size_t)i] =
            apvts.getRawParameterValue(kModEnabledIds[i]);
    }
    for (int s = 0; s < inputcurve::sourceCount; ++s)
    {
        cachedParam.p_inputCurveShape[(size_t)s] =
            apvts.getRawParameterValue(inputcurve::kShapeParamIds[s]);
        cachedParam.p_inputCurveAmount[(size_t)s] =
            apvts.getRawParameterValue(inputcurve::kAmountParamIds[s]);
        cachedParam.p_inputCurveStretch[(size_t)s] =
            apvts.getRawParameterValue(inputcurve::kStretchParamIds[s]);
    }

    // Immutable parameter metadata. Caching these avoids per-block
    // string-table lookups in processBlock (the ranges never change after
    // construction).
    lfoRateRange = apvts.getParameterRange("lfoRate");
    lfo2RateRange = apvts.getParameterRange("lfo2Rate");
    lfo3RateRange = apvts.getParameterRange("lfo3Rate");
    cachedCutoffParam = apvts.getParameter("cutoff");
#if defined(KLANG_CLAP_PROTOTYPE) && KLANG_CLAP_PROTOTYPE
    clapFilterAttackRange = apvts.getParameterRange("filterAttack");
    clapFilterDecayRange = apvts.getParameterRange("filterDecay");
    clapFilterReleaseRange = apvts.getParameterRange("filterRelease");
    clapAmpAttackRange = apvts.getParameterRange("ampAttack");
    clapAmpDecayRange = apvts.getParameterRange("ampDecay");
    clapAmpReleaseRange = apvts.getParameterRange("ampRelease");
    clapAuxAttackRange = apvts.getParameterRange("auxAttack");
    clapAuxDecayRange = apvts.getParameterRange("auxDecay");
    clapAuxReleaseRange = apvts.getParameterRange("auxRelease");
    clapTuningRange = apvts.getParameterRange("tuning");
#endif
}

static const juce::StringArray& klangModelNames()
{
    static const juce::StringArray names = []
    {
        juce::StringArray result;

        for (int i = 0; i < modelcatalog::count; ++i)
            result.add(modelcatalog::at(i).name);

        return result;
    }();

    return names;
}

juce::AudioProcessorValueTreeState::ParameterLayout MacroSixAudioProcessor::createParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    // Surge's envelope times are logarithmic: 2^-8 … 2^5 seconds (≈3.9 ms … 32 s).
    auto envTimeRange = []()
    {
        using Range = juce::NormalisableRange<float>;
        Range::ValueRemapFunction from0to1 = [](float, float, float p)
        { return std::exp2(-8.0f + p * 13.0f); };
        Range::ValueRemapFunction to0to1 = [](float, float, float seconds)
        { return (std::log2(juce::jmax(1.0e-6f, seconds)) + 8.0f) / 13.0f; };
        return Range(1.0f / 256.0f, 32.0f, from0to1, to0to1);
    }();

    layout.add(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{"shape", 1}, "Model", klangModelNames(), 0));

    layout.add(std::make_unique<KlangClapFloatParam>(
        juce::ParameterID{"harmonics", 1}, "Harmonics",
        juce::NormalisableRange<float>(-1.0f, 1.0f, 0.001f), 0.0f));

    layout.add(std::make_unique<KlangClapFloatParam>(
        juce::ParameterID{"timbre", 1}, "Timbre",
        juce::NormalisableRange<float>(-1.0f, 1.0f, 0.001f), -1.0f));

    layout.add(std::make_unique<KlangClapFloatParam>(
        juce::ParameterID{"color", 1}, "Color",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.0f));

    layout.add(std::make_unique<KlangClapFloatParam>(
        juce::ParameterID{"morph", 1}, "Morph",
        juce::NormalisableRange<float>(-1.0f, 1.0f, 0.001f), 0.0f));

    // Linear mapping as the middle ground between the old sqrt curve
    // (coarse at the low end) and the quadratic version (too compressed in
    // the first quarter): the first quarter of the slider covers 0..25 %
    // noise, so fine low-end trims stay practical while high amounts still
    // move quickly.
    layout.add(std::make_unique<KlangClapFloatParam>(
        juce::ParameterID{"noiseLevel", 1}, "Noise Level",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.0f));

    // The old 50 % cutoff point becomes the new 0 %: the parameter stores the
    // former open half 0.5..1.0 (mid sweep ~775 Hz to 20 kHz), and the
    // display remaps that span to 0..100 % (old 50 % = new 0 %, fully open =
    // new 100 %). Older preset values below 0.5 clamp to the new 0 %.
    layout.add(std::make_unique<KlangClapFloatParam>(
        juce::ParameterID{"noiseTilt", 1}, "Noise Filter",
        juce::NormalisableRange<float>(0.5f, 1.0f, 0.001f), 1.0f));

    layout.add(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{"noiseColor", 1}, "Noise Color",
        juce::StringArray{ "White Noise", "Pink Noise", "Brown Noise" }, 0));

    layout.add(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{"noiseFilterMode", 1}, "Noise Filter Mode",
        juce::StringArray{ "LP FILTER", "BP FILTER", "HP FILTER" }, 0));

    layout.add(std::make_unique<KlangClapFloatParam>(
        juce::ParameterID{"auxOscLevel", 1}, "Aux Oscillator",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.0f));

    layout.add(std::make_unique<KlangClapFloatParam>(
        juce::ParameterID{"oscTrim", 1}, "Osc Trim",
        juce::NormalisableRange<float>(-24.0f, 24.0f, 0.1f), 0.0f));

    layout.add(std::make_unique<KlangClapFloatParam>(
        juce::ParameterID{"tuning", 1}, "Tuning",
        juce::NormalisableRange<float>(-2.0f, 2.0f, 1.0f / 12.0f), 0.0f));

    layout.add(std::make_unique<KlangClapFloatParam>(
        juce::ParameterID{"fineTuning", 1}, "Fine Tuning",
        juce::NormalisableRange<float>(-100.0f, 100.0f, 1.0f), 0.0f));

    // Oscillator modulation destinations that also behave as host parameters.
    layout.add(std::make_unique<KlangClapFloatParam>(
        juce::ParameterID{"oscFm", 1}, "Osc FM",
        juce::NormalisableRange<float>(-100.0f, 100.0f, 0.1f), 0.0f));
    layout.add(std::make_unique<KlangClapFloatParam>(
        juce::ParameterID{"oscTriggerGate", 1}, "Osc Trigger",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.0f));
    layout.add(std::make_unique<KlangClapFloatParam>(
        juce::ParameterID{"plaitsDecay", 1}, "Plaits Decay",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.5f));
    layout.add(std::make_unique<KlangClapFloatParam>(
        juce::ParameterID{"plaitsLpgColour", 1}, "Plaits LPG Colour",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 1.0f));
    layout.add(std::make_unique<KlangClapFloatParam>(
        juce::ParameterID{"plaitsLevel", 1}, "Plaits Level / Accent",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 1.0f));
    layout.add(std::make_unique<KlangClapFloatParam>(
        juce::ParameterID{"plaitsFmAmount", 1}, "Plaits FM Att",
        juce::NormalisableRange<float>(-1.0f, 1.0f, 0.001f), 0.0f));
    layout.add(std::make_unique<KlangClapFloatParam>(
        juce::ParameterID{"plaitsTimbreAmount", 1}, "Plaits Timbre Att",
        juce::NormalisableRange<float>(-1.0f, 1.0f, 0.001f), 0.0f));
    layout.add(std::make_unique<KlangClapFloatParam>(
        juce::ParameterID{"plaitsMorphAmount", 1}, "Plaits Morph Att",
        juce::NormalisableRange<float>(-1.0f, 1.0f, 0.001f), 0.0f));

    layout.add(std::make_unique<KlangClapFloatParam>(
        juce::ParameterID{"bendRange", 1}, "Bend Range",
        juce::NormalisableRange<float>(0.0f, 12.0f, 1.0f), 2.0f));

    auto cutoffRange = juce::NormalisableRange<float>(20.0f, 20000.0f, 0.0f);
    cutoffRange.setSkewForCentre(1000.0f);
#if defined(KLANG_CLAP_PROTOTYPE) && KLANG_CLAP_PROTOTYPE
    layout.add(std::make_unique<ClapPolyFloatParameter>(
        juce::ParameterID{"cutoff", 1}, "Cutoff", cutoffRange, 70.1f));
#else
    layout.add(std::make_unique<polyparam::PolyFloatParameter>(
        juce::ParameterID{"cutoff", 1}, "Cutoff", cutoffRange, 70.1f));
#endif

    layout.add(std::make_unique<KlangClapFloatParam>(
        juce::ParameterID{"resonance", 1}, "Resonance",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.425f));

    layout.add(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{"filterSubtype", 1}, "Saturation",
        juce::StringArray{"No", "Mild", "Moderate", "Heavy", "Extreme"}, 2));

    layout.add(std::make_unique<KlangClapFloatParam>(
        juce::ParameterID{"drive", 1}, "Drive",
        juce::NormalisableRange<float>(0.0f, 100.0f, 1.0f), 0.0f));

    layout.add(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{"filterType", 1}, "Filter Type",
        juce::StringArray{"LP K35", "LP Vintage Ladder",
                          "LP OB-Xd 12 dB", "LP OB-Xd 24 dB",
                          "LP Diode Ladder", "HP K35",
                          "HP OB-Xd 12 dB", "BP OB-Xd 12 dB",
                          "N OB-Xd 12 dB", "Multi Xpander",
                          "LP Cascade 24 dB", "HP Cascade 24 dB",
                          "BP Cascade 24 dB", "N Cascade 24 dB",
                          "Peak Cascade 24 dB", "AP Cascade 24 dB"}, 0));

    layout.add(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{"filterMode", 1}, "Filter Mode",
        juce::StringArray{"Poly", "Paraphonic"}, 0));

    layout.add(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{"obxd2Subtype", 1}, "OB-Xd 12 dB Type",
        juce::StringArray{"Standard", "Pushed"}, 0));

    layout.add(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{"obxd4Subtype", 1}, "OB-Xd 24 dB Slope",
        juce::StringArray{"6 dB", "12 dB", "18 dB", "24 dB",
                          "24 dB Legacy"}, 3));

    layout.add(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{"ladderSubtype", 1}, "Compensation",
        juce::StringArray{"Type 1 Comp. (CPU+)", "Type 2 Comp.",
                          "Type 3 Comp.", "Type 1 (CPU+)", "Type 2",
                          "Type 3"}, 0));

    layout.add(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{"xpanderSubtype", 1}, "Xpander Mode",
        juce::StringArray{"LP1", "LP2", "LP3", "LP4", "HP1",
                          "HP2", "HP3", "BP2", "BP4", "N2",
                          "PH3", "HP2+LP1", "HP3+LP1", "N2+LP1",
                          "PH3+LP1"}, 3));

    layout.add(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{"cascadeLpSubtype", 1}, "Cascade LP Variant",
        juce::StringArray{"Standard", "Driven", "Compensated",
                          "Driven Compensated"}, 0));

    layout.add(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{"cascadeSubtype", 1}, "Cascade Variant",
        juce::StringArray{"Standard", "Driven"}, 0));

    layout.add(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{"diodeSubtype", 1}, "Diode Ladder Slope",
        juce::StringArray{"6 dB", "12 dB", "18 dB", "24 dB"}, 3));

    layout.add(std::make_unique<polyparam::PolyFloatParameter>(
        juce::ParameterID{"keytrack", 1}, "Keytrack",
        juce::NormalisableRange<float>(-1.0f, 1.0f, 0.001f), 1.0f));

    layout.add(std::make_unique<polyparam::PolyFloatParameter>(
        juce::ParameterID{"filterEnvAmount", 1}, "Filter EG Amount",
        juce::NormalisableRange<float>(-1.0f, 1.0f, 0.001f), 0.5f));

    layout.add(std::make_unique<polyparam::PolyFloatParameter>(
        juce::ParameterID{"velocityToCutoff", 1}, "Velocity to Cutoff",
        juce::NormalisableRange<float>(-1.0f, 1.0f, 0.001f), 0.27f));

    layout.add(std::make_unique<polyparam::PolyFloatParameter>(
        juce::ParameterID{"velocityToAmp", 1}, "Velocity to Amp",
        juce::NormalisableRange<float>(-1.0f, 1.0f, 0.001f), 1.0f));

    layout.add(std::make_unique<KlangClapFloatParam>(
        juce::ParameterID{"filterAttack", 1}, "Filter Attack",
        envTimeRange, 0.004f));

    layout.add(std::make_unique<KlangClapFloatParam>(
        juce::ParameterID{"filterDecay", 1}, "Filter Decay",
        envTimeRange, 0.428f));

    layout.add(std::make_unique<KlangClapFloatParam>(
        juce::ParameterID{"filterSustain", 1}, "Filter Sustain",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 30.7f));

    layout.add(std::make_unique<KlangClapFloatParam>(
        juce::ParameterID{"filterRelease", 1}, "Filter Release",
        envTimeRange, 0.204f));

    layout.add(std::make_unique<KlangClapFloatParam>(
        juce::ParameterID{"ampAttack", 1}, "Amp Attack",
        envTimeRange, 0.180f));

    layout.add(std::make_unique<KlangClapFloatParam>(
        juce::ParameterID{"ampDecay", 1}, "Amp Decay",
        envTimeRange, 0.076f));

    layout.add(std::make_unique<KlangClapFloatParam>(
        juce::ParameterID{"ampSustain", 1}, "Amp Sustain",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 26.8f));

    layout.add(std::make_unique<KlangClapFloatParam>(
        juce::ParameterID{"ampRelease", 1}, "Amp Release",
        envTimeRange, 0.746f));

    layout.add(std::make_unique<KlangClapFloatParam>(
        juce::ParameterID{"auxAttack", 1}, "Aux Attack",
        envTimeRange, 0.004f));

    layout.add(std::make_unique<KlangClapFloatParam>(
        juce::ParameterID{"auxDecay", 1}, "Aux Decay",
        envTimeRange, 0.428f));

    layout.add(std::make_unique<KlangClapFloatParam>(
        juce::ParameterID{"auxSustain", 1}, "Aux Sustain",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 30.7f));

    layout.add(std::make_unique<KlangClapFloatParam>(
        juce::ParameterID{"auxRelease", 1}, "Aux Release",
        envTimeRange, 0.204f));

    // Envelope source strength and gate destinations as host parameters.
    layout.add(std::make_unique<KlangClapFloatParam>(
        juce::ParameterID{"envAmpStrength", 1}, "Amp Strength",
        juce::NormalisableRange<float>(-1.0f, 1.0f, 0.001f), 0.0f));
    layout.add(std::make_unique<KlangClapFloatParam>(
        juce::ParameterID{"envFilterStrength", 1}, "Filter Strength",
        juce::NormalisableRange<float>(-1.0f, 1.0f, 0.001f), 0.0f));
    layout.add(std::make_unique<KlangClapFloatParam>(
        juce::ParameterID{"envAuxStrength", 1}, "Aux Strength",
        juce::NormalisableRange<float>(-1.0f, 1.0f, 0.001f), 0.0f));
    layout.add(std::make_unique<KlangClapFloatParam>(
        juce::ParameterID{"envAmpTrig", 1}, "Amp Env Trig",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.0f));
    layout.add(std::make_unique<KlangClapFloatParam>(
        juce::ParameterID{"envFilterTrig", 1}, "Filter Env Trig",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.0f));
    layout.add(std::make_unique<KlangClapFloatParam>(
        juce::ParameterID{"envAuxTrig", 1}, "Aux Env Trig",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.0f));

    // Sequencer modulation destinations as host parameters.
    layout.add(std::make_unique<KlangClapFloatParam>(
        juce::ParameterID{"seqNotes", 1}, "Seq Notes",
        juce::NormalisableRange<float>(-1.0f, 1.0f, 0.001f), 0.0f));
    layout.add(std::make_unique<KlangClapFloatParam>(
        juce::ParameterID{"seqPitch", 1}, "Seq Pitch",
        juce::NormalisableRange<float>(-1.0f, 1.0f, 0.001f), 0.0f));

    // Per-stage envelope curves, like Surge's EG shape switches.
    // Index 0 = linear (default), 1 = curve up, 2 = curve down.
    const juce::StringArray envCurveChoices{ "Linear", "Curve Up", "Curve Down" };
    auto addEnvCurve = [&layout, &envCurveChoices](const juce::String& id,
                                                  const juce::String& name)
    {
        layout.add(std::make_unique<juce::AudioParameterChoice>(
            juce::ParameterID{ id, 1 }, name, envCurveChoices, 0));
    };

    addEnvCurve("filterAttackCurve", "Filter Attack Curve");
    addEnvCurve("filterDecayCurve", "Filter Decay Curve");
    addEnvCurve("filterReleaseCurve", "Filter Release Curve");
    addEnvCurve("ampAttackCurve", "Amp Attack Curve");
    addEnvCurve("ampDecayCurve", "Amp Decay Curve");
    addEnvCurve("ampReleaseCurve", "Amp Release Curve");
    addEnvCurve("auxAttackCurve", "Aux Attack Curve");
    addEnvCurve("auxDecayCurve", "Aux Decay Curve");
    addEnvCurve("auxReleaseCurve", "Aux Release Curve");

    layout.add(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{"lfoShape", 1}, "LFO Shape",
        juce::StringArray{"Sine", "Saw up", "Saw down", "Pulse", "Triangle",
                          "S&H", "Random Smooth", "MSEG"}, 0));

    layout.add(std::make_unique<polyparam::PolyFloatParameter>(
        juce::ParameterID{"lfoCurve", 1}, "LFO Curve",
        juce::NormalisableRange<float>(-1.0f, 1.0f, 0.001f), 0.0f));

    layout.add(std::make_unique<KlangClapFloatParam>(
        juce::ParameterID{"lfoRound", 1}, "LFO Shape Rounding",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.0f));

    layout.add(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{"lfoMode", 1}, "LFO Mode",
        juce::StringArray{"Poly", "Mono"}, 0));

    layout.add(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID{"latch", 1}, "Latch", false));

    layout.add(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID{"latchKill", 1}, "Kill Latch", false));

    layout.add(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID{"scopePost", 1}, "Scope Post Filter", false));

    layout.add(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID{"scopeLfo", 1}, "Scope LFO", false));

    auto lfoRateRange = juce::NormalisableRange<float>(0.01f, 50.0f, 0.001f);
    lfoRateRange.setSkewForCentre(1.0f);
    layout.add(std::make_unique<KlangClapFloatParam>(
        juce::ParameterID{"lfoRate", 1}, "LFO Rate", lfoRateRange, 0.42f));

    layout.add(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{"lfoSync", 1}, "LFO Sync",
        juce::StringArray{"Free", "Sync"}, 0));

    layout.add(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID{"lfoFree", 1}, "LFO Free Running", false));

    layout.add(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID{"lfoOneShot", 1}, "LFO One Shot", false));

    layout.add(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{"lfoDivision", 1}, "LFO Rate Division",
        juce::StringArray{"128/1", "64/1", "32/1", "16/1", "8/1", "4/1",
                          "2/1", "1/1", "1/2", "1/4", "1/8", "1/16",
                          "1/32", "1/64", "1/128"}, 9));

    layout.add(std::make_unique<KlangClapFloatParam>(
        juce::ParameterID{"lfoDelay", 1}, "LFO Delay",
        juce::NormalisableRange<float>(0.0f, 7.5f, 0.01f), 0.0f));

    layout.add(std::make_unique<KlangClapFloatParam>(
        juce::ParameterID{"lfoFade", 1}, "LFO Fade In",
        juce::NormalisableRange<float>(0.0f, 7.5f, 0.01f), 0.5f));

    layout.add(std::make_unique<KlangClapFloatParam>(
        juce::ParameterID{"lfoFadeOut", 1}, "LFO Fade Out",
        juce::NormalisableRange<float>(0.0f, 7.5f, 0.01f), 0.0f));

    layout.add(std::make_unique<polyparam::PolyFloatParameter>(
        juce::ParameterID{"lfoAmount", 1}, "LFO > Cutoff",
        juce::NormalisableRange<float>(-100.0f, 100.0f, 1.0f), 0.0f));

    layout.add(std::make_unique<polyparam::PolyFloatParameter>(
        juce::ParameterID{"lfoToAmp", 1}, "LFO to Amp",
        juce::NormalisableRange<float>(-100.0f, 100.0f, 1.0f), 0.0f));

    layout.add(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{"lfo2Shape", 1}, "LFO2 Shape",
        juce::StringArray{"Sine", "Saw up", "Saw down", "Pulse", "Triangle",
                          "S&H", "Random Smooth", "MSEG"}, 0));

    layout.add(std::make_unique<polyparam::PolyFloatParameter>(
        juce::ParameterID{"lfo2Curve", 1}, "LFO2 Curve",
        juce::NormalisableRange<float>(-1.0f, 1.0f, 0.001f), 0.0f));

    layout.add(std::make_unique<KlangClapFloatParam>(
        juce::ParameterID{"lfo2Round", 1}, "LFO2 Shape Rounding",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.0f));

    layout.add(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{"lfo2Mode", 1}, "LFO2 Mode",
        juce::StringArray{"Poly", "Mono"}, 0));

    auto lfo2RateRange = juce::NormalisableRange<float>(0.01f, 50.0f, 0.001f);
    lfo2RateRange.setSkewForCentre(1.0f);
    layout.add(std::make_unique<KlangClapFloatParam>(
        juce::ParameterID{"lfo2Rate", 1}, "LFO2 Rate", lfo2RateRange, 0.42f));

    layout.add(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{"lfo2Sync", 1}, "LFO2 Sync",
        juce::StringArray{"Free", "Sync"}, 0));

    layout.add(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID{"lfo2Free", 1}, "LFO2 Free Running", false));

    layout.add(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID{"lfo2OneShot", 1}, "LFO2 One Shot", false));

    layout.add(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{"lfo2Division", 1}, "LFO2 Rate Division",
        juce::StringArray{"128/1", "64/1", "32/1", "16/1", "8/1", "4/1",
                          "2/1", "1/1", "1/2", "1/4", "1/8", "1/16",
                          "1/32", "1/64", "1/128"}, 9));

    layout.add(std::make_unique<KlangClapFloatParam>(
        juce::ParameterID{"lfo2Delay", 1}, "LFO2 Delay",
        juce::NormalisableRange<float>(0.0f, 7.5f, 0.01f), 0.0f));

    layout.add(std::make_unique<KlangClapFloatParam>(
        juce::ParameterID{"lfo2Fade", 1}, "LFO2 Fade In",
        juce::NormalisableRange<float>(0.0f, 7.5f, 0.01f), 0.5f));

    layout.add(std::make_unique<KlangClapFloatParam>(
        juce::ParameterID{"lfo2FadeOut", 1}, "LFO2 Fade Out",
        juce::NormalisableRange<float>(0.0f, 7.5f, 0.01f), 0.0f));

    layout.add(std::make_unique<polyparam::PolyFloatParameter>(
        juce::ParameterID{"lfo2Amount", 1}, "LFO2 > Cutoff",
        juce::NormalisableRange<float>(-100.0f, 100.0f, 1.0f), 0.0f));

    layout.add(std::make_unique<polyparam::PolyFloatParameter>(
        juce::ParameterID{"lfo2ToAmp", 1}, "LFO2 to Amp",
        juce::NormalisableRange<float>(-100.0f, 100.0f, 1.0f), 0.0f));

    layout.add(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{"lfo3Shape", 1}, "LFO3 Shape",
        juce::StringArray{"Sine", "Saw up", "Saw down", "Pulse", "Triangle",
                          "S&H", "Random Smooth", "MSEG"}, 0));

    layout.add(std::make_unique<polyparam::PolyFloatParameter>(
        juce::ParameterID{"lfo3Curve", 1}, "LFO3 Curve",
        juce::NormalisableRange<float>(-1.0f, 1.0f, 0.001f), 0.0f));

    layout.add(std::make_unique<KlangClapFloatParam>(
        juce::ParameterID{"lfo3Round", 1}, "LFO3 Shape Rounding",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.0f));

    layout.add(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{"lfo3Mode", 1}, "LFO3 Mode",
        juce::StringArray{"Poly", "Mono"}, 0));

    auto lfo3RateRange = juce::NormalisableRange<float>(0.01f, 50.0f, 0.001f);
    lfo3RateRange.setSkewForCentre(1.0f);
    layout.add(std::make_unique<KlangClapFloatParam>(
        juce::ParameterID{"lfo3Rate", 1}, "LFO3 Rate", lfo3RateRange, 0.42f));

    layout.add(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{"lfo3Sync", 1}, "LFO3 Sync",
        juce::StringArray{"Free", "Sync"}, 0));

    layout.add(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID{"lfo3Free", 1}, "LFO3 Free Running", false));

    layout.add(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID{"lfo3OneShot", 1}, "LFO3 One Shot", false));

    layout.add(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{"lfo3Division", 1}, "LFO3 Rate Division",
        juce::StringArray{"128/1", "64/1", "32/1", "16/1", "8/1", "4/1",
                          "2/1", "1/1", "1/2", "1/4", "1/8", "1/16",
                          "1/32", "1/64", "1/128"}, 9));

    layout.add(std::make_unique<KlangClapFloatParam>(
        juce::ParameterID{"lfo3Delay", 1}, "LFO3 Delay",
        juce::NormalisableRange<float>(0.0f, 7.5f, 0.01f), 0.0f));

    layout.add(std::make_unique<KlangClapFloatParam>(
        juce::ParameterID{"lfo3Fade", 1}, "LFO3 Fade In",
        juce::NormalisableRange<float>(0.0f, 7.5f, 0.01f), 0.5f));

    layout.add(std::make_unique<KlangClapFloatParam>(
        juce::ParameterID{"lfo3FadeOut", 1}, "LFO3 Fade Out",
        juce::NormalisableRange<float>(0.0f, 7.5f, 0.01f), 0.0f));

    layout.add(std::make_unique<polyparam::PolyFloatParameter>(
        juce::ParameterID{"lfo3Amount", 1}, "LFO3 > Cutoff",
        juce::NormalisableRange<float>(-100.0f, 100.0f, 1.0f), 0.0f));

    layout.add(std::make_unique<polyparam::PolyFloatParameter>(
        juce::ParameterID{"lfo3ToAmp", 1}, "LFO3 to Amp",
        juce::NormalisableRange<float>(-100.0f, 100.0f, 1.0f), 0.0f));

    layout.add(std::make_unique<juce::AudioParameterInt>(
        juce::ParameterID{"voiceCount", 1}, "Voices", 1, 32, 12));

    // Unison: every note claims this many voices. The effective value is
    // limited to the current voice count.
    layout.add(std::make_unique<juce::AudioParameterInt>(
        juce::ParameterID{"unison", 1}, "Unison", 1, 8, 1));

    // Total detune spread across the unison stack, in cents.
    layout.add(std::make_unique<KlangClapFloatParam>(
        juce::ParameterID{"detune", 1}, "Detune",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 0.0f));

    layout.add(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{"stealMode", 1}, "Voice Steal",
        juce::StringArray{"Carry Mod", "Restart"}, 1));

    layout.add(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{"oscTrigger", 1}, "Oscillator Phase",
        juce::StringArray{"Free", "Retrigger"}, 0));

    layout.add(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{"envMode", 1}, "Envelope Mode",
        juce::StringArray{"Analog Fast", "Digital Fast", "Analog Slow", "Digital Slow"}, 0));

    // The amp envelope has its own mode now; older states used one shared mode.
    layout.add(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{"ampEnvMode", 1}, "Amp Envelope Mode",
        juce::StringArray{"Analog Fast", "Digital Fast", "Analog Slow", "Digital Slow"}, 0));

    layout.add(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{"auxEnvMode", 1}, "Aux Envelope Mode",
        juce::StringArray{"Analog Fast", "Digital Fast", "Analog Slow", "Digital Slow"}, 0));

    // Short names, "None" first. New entries are appended so existing preset
    // indices stay valid. "ENV A" / "ENV F" match the destination list.
    const auto modSources = modSourceNames();
    const auto modDests = modDestNames();
    const int defaultModDest = modDestChoiceIndexForId(kMultiDestChoiceValue);
    const int defaultModSource = modSourceDefaultChoiceIndex();
    for (int m = 1; m <= kMultiSlotCount; ++m)
    {
        const auto prefix = juce::String("mod") + juce::String(m);

        // Existing presets keep every slot active: the new parameter defaults
        // to on and older states simply contain no value for it.
        layout.add(std::make_unique<juce::AudioParameterBool>(
            juce::ParameterID{ prefix + "Enabled", 1 },
            "Mod " + juce::String(m) + " Enabled", true));

        layout.add(std::make_unique<juce::AudioParameterChoice>(
            juce::ParameterID{ prefix + "Source", 1 },
            "Mod " + juce::String(m) + " Source", modSources,
            defaultModSource));

        layout.add(std::make_unique<juce::AudioParameterChoice>(
            juce::ParameterID{ prefix + "Dest", 1 },
            "Mod " + juce::String(m) + " Dest", modDests,
            m == 1 ? defaultModDest : 0));

        layout.add(std::make_unique<polyparam::PolyFloatParameter>(
            juce::ParameterID{ prefix + "Amount", 1 },
            "Mod " + juce::String(m) + " Amount",
            juce::NormalisableRange<float>(-100.0f, 100.0f, 1.0f), 0.0f));
    }

    // Input response curves for velocity, aftertouch, mod wheel and pitch
    // bend. Defaults (LIN, amount 0.6) are the identity curve, so older
    // presets/states keep their exact sound; amount is stored ready to use
    // when one of the shaped modes is selected.
    {
        const juce::StringArray curveShapes{ "LINEAR", "CURVE", "S-CURVE" };
        const char* const sourceTitles[inputcurve::sourceCount] = {
            "Velocity", "Aftertouch", "Mod Wheel", "Pitch Bend",
            "Expression", "Foot" };

        for (int s = 0; s < inputcurve::sourceCount; ++s)
        {
            const juce::String sourceName(sourceTitles[s]);
            layout.add(std::make_unique<juce::AudioParameterChoice>(
                juce::ParameterID{ inputcurve::kShapeParamIds[s], 1 },
                sourceName + " Curve Shape", curveShapes, 0));
            layout.add(std::make_unique<juce::AudioParameterFloat>(
                juce::ParameterID{ inputcurve::kAmountParamIds[s], 1 },
                sourceName + " Curve Amount",
                juce::NormalisableRange<float>(-1.0f, 1.0f, 0.001f),
                inputcurve::kDefaultAmount));
            layout.add(std::make_unique<juce::AudioParameterFloat>(
                juce::ParameterID{ inputcurve::kStretchParamIds[s], 1 },
                sourceName + " Curve Stretch",
                juce::NormalisableRange<float>(-1.0f, 1.0f, 0.001f), 0.0f));
        }
    }

    // Three host-automatable macro parameters, usable as Mod Matrix sources.
    // They can additionally be driven by MIDI CC from Settings -> MIDI.
    for (int m = 0; m < MacroSixAudioProcessor::kMacroCount; ++m)
        layout.add(std::make_unique<KlangClapFloatParam>(
            juce::ParameterID{ kMacroParamIds[m], 1 },
            "Macro " + juce::String(m + 1),
            juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.0f));

    layout.add(std::make_unique<polyparam::PolyFloatParameter>(
        juce::ParameterID{"gain", 1}, "Master Volume",
        juce::NormalisableRange<float>(-60.0f, 12.0f, 0.1f), -6.0f));

    // Pan Spread is also a modulation target: expose it as a CLAP-capable
    // parameter (same normalized 0..1 range as the UI control).
    layout.add(std::make_unique<KlangClapFloatParam>(
        juce::ParameterID{"spread", 1}, "Pan Spread",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f), 0.0f));

    // Amp: saturating input gain of the master effect chain. Replaces the old
    // global "pan" offset; the mod-matrix "Pan" destination still exists.
    // Amp: per-voice saturating VCA level of each voice (Amp Sat enables the
    // soft saturation above unity); Sum Volume is the neutral gain into the
    // master effect chain. The legacy global "pan" offset maps to Amp/Pan.
    layout.add(std::make_unique<polyparam::PolyFloatParameter>(
        juce::ParameterID{"ampVolume", 1}, "Amp Volume",
        juce::NormalisableRange<float>(0.0f, 2.0f, 0.001f), 1.0f));

    // Switches the per-voice soft saturation on the Amp Volume stage.
    layout.add(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID{"ampSat", 1}, "Amp Sat", true));

    // Per-voice pan offset (-1..1); available in CLAP additionally as
    // polyphonic per-voice target.
    layout.add(std::make_unique<KlangClapFloatParam>(
        juce::ParameterID{"sumVolume", 1}, "Voice Sum",
        juce::NormalisableRange<float>(0.0f, 2.0f, 0.001f), 1.0f));
    layout.add(std::make_unique<KlangClapFloatParam>(
        juce::ParameterID{"pan", 1}, "Pan",
        juce::NormalisableRange<float>(-1.0f, 1.0f, 0.001f), 0.0f));

    // Master FX switches.
    layout.add(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID{"irEnabled", 1}, "IR Enabled", true));

    layout.add(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID{"compEnabled", 1}, "Compressor Enabled", true));

    layout.add(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID{"tapeEnabled", 1}, "Tape Enabled", true));

    layout.add(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID{"masterFxEnabled", 1}, "Master FX", true));

    // Factory IR selection. Order matches IrCatalog.h / MasterFx.cpp; Studio B
    // stays the default so existing states keep their sound.
    layout.add(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{"irModel", 1}, "IR Model",
        klangir::presetNames(), klangir::defaultPresetIndex));

    // IR. The mix is capped at 25 % wet: that is the full useful range in
    // practice (above it the dry sound gets washed out), so the knob's whole
    // travel gives finer control over the amount of room. Defaults: 10 % mix,
    // 15 ms pre-delay, 53 Hz low cut.
    layout.add(std::make_unique<polyparam::PolyFloatParameter>(
        juce::ParameterID{"irMix", 1}, "IR Mix",
        juce::NormalisableRange<float>(0.0f, 25.0f, 0.5f), 10.0f));

    // IR wet-path shaping (pre-delay in ms, low cut in Hz).
    layout.add(std::make_unique<polyparam::PolyFloatParameter>(
        juce::ParameterID{"irPreDelay", 1}, "IR Pre-Delay",
        juce::NormalisableRange<float>(0.0f, 50.0f, 0.5f), 15.0f));

    auto irLowCutRange = juce::NormalisableRange<float>(20.0f, 1000.0f, 0.0f);
    irLowCutRange.setSkewForCentre(150.0f);
    layout.add(std::make_unique<polyparam::PolyFloatParameter>(
        juce::ParameterID{"irLowCut", 1}, "IR Low Cut", irLowCutRange, 53.0f));

    // Stereo compressor. The parameter IDs keep their historical "Mid"
    // suffix so existing presets continue to load; the controls themselves
    // are a normal stereo-linked compressor now (no Mid/Side mode).
    layout.add(std::make_unique<polyparam::PolyFloatParameter>(
        juce::ParameterID{"compThrMid", 1}, "Comp Threshold",
        juce::NormalisableRange<float>(-30.0f, 0.0f, 0.1f), -15.9f));

    layout.add(std::make_unique<polyparam::PolyFloatParameter>(
        juce::ParameterID{"compRatioMid", 1}, "Comp Ratio",
        juce::NormalisableRange<float>(1.0f, 10.0f, 0.1f), 5.1f));

    layout.add(std::make_unique<polyparam::PolyFloatParameter>(
        juce::ParameterID{"compAttackMid", 1}, "Comp Attack",
        juce::NormalisableRange<float>(1.0f, 100.0f, 0.1f), 20.8f));

    layout.add(std::make_unique<polyparam::PolyFloatParameter>(
        juce::ParameterID{"compReleaseMid", 1}, "Comp Release",
        juce::NormalisableRange<float>(10.0f, 1000.0f, 1.0f), 601.0f));

    layout.add(std::make_unique<polyparam::PolyFloatParameter>(
        juce::ParameterID{"compMakeupMid", 1}, "Comp Makeup",
        juce::NormalisableRange<float>(-12.0f, 24.0f, 0.1f), 1.1f));

    // (Auto Gain is a runtime-only assistant that writes this Makeup value;
    // it is not a stored parameter.)

    // Tape.
    layout.add(std::make_unique<polyparam::PolyFloatParameter>(
        juce::ParameterID{"tapeDrive", 1}, "Tape Drive",
        juce::NormalisableRange<float>(0.2f, 1.0f, 0.01f), 0.5f));

    layout.add(std::make_unique<polyparam::PolyFloatParameter>(
        juce::ParameterID{"tapeSaturation", 1}, "Tape Saturation",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f), 0.25f));

    layout.add(std::make_unique<polyparam::PolyFloatParameter>(
        juce::ParameterID{"tapeBias", 1}, "Tape Bias",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f), 0.0f));

    layout.add(std::make_unique<polyparam::PolyFloatParameter>(
        juce::ParameterID{"tapeInGain", 1}, "Tape Input Gain",
        juce::NormalisableRange<float>(-20.0f, 20.0f, 0.5f), 0.0f));

    layout.add(std::make_unique<polyparam::PolyFloatParameter>(
        juce::ParameterID{"tapeOutGain", 1}, "Tape Output Gain",
        juce::NormalisableRange<float>(-15.0f, 45.0f, 0.5f), 15.0f));

    // (Tape Auto Gain is a runtime-only assistant that writes this Output
    // value; it is not a stored parameter.)

    // Wow/flutter modulation (0 = off).
    layout.add(std::make_unique<polyparam::PolyFloatParameter>(
        juce::ParameterID{"wowDepth", 1}, "Wow Depth",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.0f));

    layout.add(std::make_unique<polyparam::PolyFloatParameter>(
        juce::ParameterID{"wowRate", 1}, "Wow Rate",
        juce::NormalisableRange<float>(0.05f, 5.0f, 0.01f), 1.0f));

    layout.add(std::make_unique<polyparam::PolyFloatParameter>(
        juce::ParameterID{"flutterDepth", 1}, "Flutter Depth",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.3f));

    layout.add(std::make_unique<polyparam::PolyFloatParameter>(
        juce::ParameterID{"flutterRate", 1}, "Flutter Rate",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f), 0.3f));

    // Wow/flutter tempo sync and wow character controls. The divisions use
    // the same slowest-to-fastest order as lfoDivision/seqDivision.
    layout.add(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID{"wowSync", 1}, "Wow Sync", false));

    layout.add(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{"wowDivision", 1}, "Wow Rate Division",
        juce::StringArray{"128/1", "64/1", "32/1", "16/1", "8/1", "4/1",
                          "2/1", "1/1", "1/2", "1/4", "1/8", "1/16",
                          "1/32", "1/64", "1/128"}, 9));

    layout.add(std::make_unique<polyparam::PolyFloatParameter>(
        juce::ParameterID{"wowVariance", 1}, "Wow Variance",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.0f));

    layout.add(std::make_unique<polyparam::PolyFloatParameter>(
        juce::ParameterID{"wowDrift", 1}, "Wow Drift",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.0f));

    layout.add(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID{"flutterSync", 1}, "Flutter Sync", false));

    layout.add(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{"flutterDivision", 1}, "Flutter Rate Division",
        juce::StringArray{"128/1", "64/1", "32/1", "16/1", "8/1", "4/1",
                          "2/1", "1/1", "1/2", "1/4", "1/8", "1/16",
                          "1/32", "1/64", "1/128"}, 10));

    // Tape speed of the loss filter (index 0 = bypassed).
    layout.add(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{"tapeSpeed", 1}, "Tape Speed",
        juce::StringArray{"Off", "30 IPS", "15 IPS"}, 0));

    // Portamento.
    layout.add(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID{"glide", 1}, "Glide", false));

    layout.add(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID{"glideAlways", 1}, "Glide Always", false));

    layout.add(std::make_unique<KlangClapFloatParam>(
        juce::ParameterID{"glideTime", 1}, "Glide Time",
        juce::NormalisableRange<float>(0.0f, 2.0f, 0.001f), 0.1f));

    // Buchla-style 5-step sequencer (shown behind AMP ENV).
    layout.add(std::make_unique<polyparam::PolyFloatParameter>(
        juce::ParameterID{"seqRate", 1}, "Sequencer Rate",
        juce::NormalisableRange<float>(0.1f, 50.0f, 0.01f, 0.4f), 2.0f));

    layout.add(std::make_unique<KlangClapFloatParam>(
        juce::ParameterID{"seqRange", 1}, "Sequencer Range",
        juce::NormalisableRange<float>(1.0f, 5.0f, 1.0f), 5.0f));

    layout.add(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID{"seqSync", 1}, "Sequencer Sync", false));

    // Direct note-mode switch (the NOTES button next to Rate): plays the
    // sequencer steps as transposed notes without a matrix routing. The last
    // MIDI note sets the root pitch, like SEQ T routed to Seq/Notes.
    layout.add(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID{"seqNotesMode", 1}, "Sequencer Note Mode", false));

    layout.add(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{"seqDivision", 1}, "Sequencer Division",
        juce::StringArray{"128/1", "64/1", "32/1", "16/1", "8/1", "4/1",
                          "2/1", "1/1", "1/2", "1/4", "1/8", "1/16",
                          "1/32", "1/64", "1/128"}, 9));

    for (int i = 1; i <= 5; ++i)
    {
        layout.add(std::make_unique<polyparam::PolyFloatParameter>(
            juce::ParameterID{"seqStep" + juce::String(i), 1},
            "Sequencer Step " + juce::String(i),
            juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 50.0f));

        layout.add(std::make_unique<juce::AudioParameterBool>(
            juce::ParameterID{"seqStepOn" + juce::String(i), 1},
            "Sequencer Step " + juce::String(i) + " On", true));
    }


    return layout;
}

void MacroSixAudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    currentSampleRate = sampleRate;

    if (getMulticoreMode() != MulticoreMode::Off)
        ensureMulticorePoolForCurrentSetting();
    else
        multicorePool.stop();

    // Offline A/B diagnostics: an optional fixed seed makes note/random
    // sources reproducible across runs. The default (no env variable) keeps
    // JUCE's normal random seeding unchanged.
    if (const auto testSeed = klang::env::read("KLANG_RANDOM_SEED"))
    {
        const auto seed = (juce::int64)std::strtoll(testSeed->c_str(), nullptr, 10);
        random.setSeed(seed);
        dividedLfoRandom.setSeed(seed + 1);
        lfo3Rng.setSeed(seed + 2);
        lfo3DividedRng.setSeed(seed + 3);
    }

    {
        // Logarithmic cutoff sweep from 30 Hz (very dark) to 20 kHz (open).
        // Two cascaded one-poles give a 12 dB/oct lowpass (legacy LP path).
        // The TPT SVF tables use the same cutoff for the BP/HP modes.
        constexpr float minHz = 30.0f;
        constexpr float maxHz = 20000.0f;
        constexpr float svfK = 1.41421356237f;

        for (int i = 0; i <= kNoiseFilterTableSize; ++i)
        {
            const float u = (float)i / (float)kNoiseFilterTableSize;
            const float hz = minHz * std::pow(maxHz / minHz, u);
            const float coeff = 1.0f - std::exp(
                -2.0f * juce::MathConstants<float>::pi * hz
                / (float)currentSampleRate);
            noiseFilterCoeffTable[(size_t)i] = juce::jlimit(0.0f, 1.0f, coeff);

            const float svfHz = juce::jmin(
                hz, 0.45f * (float) currentSampleRate);
            const float g = std::tan(
                juce::MathConstants<float>::pi * svfHz
                / (float) currentSampleRate);
            const float a1 = 1.0f / (1.0f + g * (g + svfK));
            const float a2 = g * a1;
            noiseFilterSvfa1Table[(size_t)i] = a1;
            noiseFilterSvfa2Table[(size_t)i] = a2;
            noiseFilterSvfa3Table[(size_t)i] = g * a2;
        }

        // Open position: coefficient 1.0 makes both one-pole stages a plain
        // passthrough, so the default is exactly the original white noise.
        noiseFilterCoeffTable.back() = 1.0f;
    }
    testSignalPhase = 0.0;
    gainSmooth.reset(sampleRate, 0.02);
    driveGainSmooth.reset(sampleRate, 0.02);
    driveGainSmooth.setCurrentAndTargetValue(1.0f);
    oscTrimSmooth.reset(sampleRate, 0.02);
    oscTrimSmooth.setCurrentAndTargetValue(1.0f);
    pitchBend = 0.0f;
    pitchBendSmooth.reset(sampleRate, 0.01);
    pitchBendSmooth.setCurrentAndTargetValue(0.0f);
    expressionPedal = 0.0f;
    footPedal = 0.0f;
    expressionSmooth.reset(sampleRate, 0.008);
    expressionSmooth.setCurrentAndTargetValue(0.0f);
    footSmooth.reset(sampleRate, 0.008);
    footSmooth.setCurrentAndTargetValue(0.0f);
    for (auto& signal : inputCurveSignal)
        signal.store(0.0f, std::memory_order_relaxed);
    presetFadeSmooth.reset(sampleRate, 0.01);
    presetFadeSmooth.setCurrentAndTargetValue(1.0f);
    filterSwitchSmooth.reset(sampleRate, 0.004);
    filterSwitchSmooth.setCurrentAndTargetValue(1.0f);
    activeFilterType = -1;
    activeFilterSubtype = -1;
    filterSwitchPending = false;
    filterOversamplingActive = false;
    lastFilterOversampling = false;
    presetFadeOutActive = false;
    presetFadeOutAgeSamples = 0;
    resetScopeHistory();
    scopeRecordedSource.store(-1, std::memory_order_relaxed);

    // A free-running LFO must survive host prepare calls (transport start,
    // sample-rate change, re-activation). Only reset it when it follows notes.
    const bool freeLfo = cachedParam.p_lfoFree->load() > 0.5f
                         && cachedParam.p_lfoOneShot->load() <= 0.5f;
    const bool freeLfo2 = cachedParam.p_lfo2Free->load() > 0.5f
                          && cachedParam.p_lfo2OneShot->load() <= 0.5f;
    const bool freeLfo3 = cachedParam.p_lfo3Free->load() > 0.5f
                          && cachedParam.p_lfo3OneShot->load() <= 0.5f;
    lastLfoFreeState = freeLfo;
    lastLfo2FreeState = freeLfo2;
    lastLfo3FreeState = freeLfo3;

    if (!freeLfo)
    {
        globalLfoPhase = 0.0;
        globalLfoRandom = random.nextFloat() * 2.0f - 1.0f;
        globalLfoRandomPrevious = globalLfoRandom;
        globalLfoRandomTarget = random.nextFloat() * 2.0f - 1.0f;
        globalLfoFadeGain = 0.0f;
        globalLfoDelayRemaining = 0.0f;
        globalLfoOutGain = 1.0f;
        globalLfoFadingOut = false;
        globalLfoDiv2 = DividedLfoState{};
        globalLfoDiv4 = DividedLfoState{};
        globalLfoDiv2.randomValue = dividedLfoRandom.nextFloat() * 2.0f - 1.0f;
        globalLfoDiv2.randomPrevious = globalLfoDiv2.randomValue;
        globalLfoDiv2.randomTarget = dividedLfoRandom.nextFloat() * 2.0f - 1.0f;
        globalLfoDiv4.randomValue = dividedLfoRandom.nextFloat() * 2.0f - 1.0f;
        globalLfoDiv4.randomPrevious = globalLfoDiv4.randomValue;
        globalLfoDiv4.randomTarget = dividedLfoRandom.nextFloat() * 2.0f - 1.0f;
    }

    if (!freeLfo2)
    {
        globalLfo2Phase = 0.0;
        globalLfo2Random = random.nextFloat() * 2.0f - 1.0f;
        globalLfo2RandomPrevious = globalLfo2Random;
        globalLfo2RandomTarget = random.nextFloat() * 2.0f - 1.0f;
        globalLfo2FadeGain = 0.0f;
        globalLfo2DelayRemaining = 0.0f;
        globalLfo2OutGain = 1.0f;
        globalLfo2FadingOut = false;
        globalLfo2Div2 = DividedLfoState{};
        globalLfo2Div4 = DividedLfoState{};
        globalLfo2Div2.randomValue = dividedLfoRandom.nextFloat() * 2.0f - 1.0f;
        globalLfo2Div2.randomPrevious = globalLfo2Div2.randomValue;
        globalLfo2Div2.randomTarget = dividedLfoRandom.nextFloat() * 2.0f - 1.0f;
        globalLfo2Div4.randomValue = dividedLfoRandom.nextFloat() * 2.0f - 1.0f;
        globalLfo2Div4.randomPrevious = globalLfo2Div4.randomValue;
        globalLfo2Div4.randomTarget = dividedLfoRandom.nextFloat() * 2.0f - 1.0f;
    }

    if (!freeLfo3)
    {
        globalLfo3Phase = 0.0;
        globalLfo3Random = lfo3Rng.nextFloat() * 2.0f - 1.0f;
        globalLfo3RandomPrevious = globalLfo3Random;
        globalLfo3RandomTarget = lfo3Rng.nextFloat() * 2.0f - 1.0f;
        globalLfo3FadeGain = 0.0f;
        globalLfo3DelayRemaining = 0.0f;
        globalLfo3OutGain = 1.0f;
        globalLfo3FadingOut = false;
        globalLfo3Div2 = DividedLfoState{};
        globalLfo3Div4 = DividedLfoState{};
        globalLfo3Div2.randomValue = lfo3DividedRng.nextFloat() * 2.0f - 1.0f;
        globalLfo3Div2.randomPrevious = globalLfo3Div2.randomValue;
        globalLfo3Div2.randomTarget = lfo3DividedRng.nextFloat() * 2.0f - 1.0f;
        globalLfo3Div4.randomValue = lfo3DividedRng.nextFloat() * 2.0f - 1.0f;
        globalLfo3Div4.randomPrevious = globalLfo3Div4.randomValue;
        globalLfo3Div4.randomTarget = lfo3DividedRng.nextFloat() * 2.0f - 1.0f;
    }
    modWheel = 0.0f;
    aftertouch = 0.0f;
    expressionPedal = 0.0f;
    footPedal = 0.0f;
    sustainPedal = false;
    keyHeld.fill(false);
    noteSustained.fill(false);
    latchHeld.fill(false);
    latchedNotes.fill(false);
    latchWasEnabled = false;
#if defined(KLANG_CLAP_PROTOTYPE) && KLANG_CLAP_PROTOTYPE
    clapInputEventCount = 0;
    clapEndedCount = 0;
    clapPendingMods.fill(ClapPendingMod{});
    clapPendingLookup.fill(-1);
    clapPendingModNext = 0;
    clapGlobalMods.fill(0.0f);
    clearClapKeyNotes();
#endif
    lastKillParameter = false;
    latchKillRequested.store(false, std::memory_order_relaxed);
    outputPeak.store(0.0f, std::memory_order_relaxed);
    envelopeDisplay.clear();
    for (auto& sample : filterSpectrumBuffer)
        sample.store(0.0f, std::memory_order_relaxed);
    filterSpectrumWritePos.store(0, std::memory_order_release);
    filterSpectrumWriteCursor = 0;
    filterSpectrumBlockPeak = 0.0f;
    filterSpectrumPeak.store(0.0f, std::memory_order_relaxed);
    resetSafetyCounters();
    {
        // 2nd-order Butterworth high-pass at 20 Hz (RBJ), 0 latency.
        const double hpHz = klangsafety::hpfHz;
        constexpr double q = 0.7071067811865476;
        const double w0 = 2.0 * juce::MathConstants<double>::pi * hpHz
                          / juce::jmax(1.0, sampleRate);
        const double cosW = std::cos(w0);
        const double alpha = std::sin(w0) / (2.0 * q);
        const double a0 = 1.0 + alpha;

        outputHpfB0 = (1.0 + cosW) * 0.5 / a0;
        outputHpfB1 = -(1.0 + cosW) / a0;
        outputHpfB2 = (1.0 + cosW) * 0.5 / a0;
        outputHpfA1 = -2.0 * cosW / a0;
        outputHpfA2 = (1.0 - alpha) / a0;

        // Post-ceiling ultrasonic low-pass: 2nd-order Butterworth at 12 kHz.
        const double postLpHz = klangsafety::postLpHz;
        const double wp = 2.0 * juce::MathConstants<double>::pi * postLpHz
                          / juce::jmax(1.0, sampleRate);
        const double cosP = std::cos(wp);
        const double alphaP = std::sin(wp) / (2.0 * q);
        const double a0P = 1.0 + alphaP;

        outputPostLpB0 = (1.0 - cosP) * 0.5 / a0P;
        outputPostLpB1 = (1.0 - cosP) / a0P;
        outputPostLpB2 = (1.0 - cosP) * 0.5 / a0P;
        outputPostLpA1 = -2.0 * cosP / a0P;
        outputPostLpA2 = (1.0 - alphaP) / a0P;

        outputLpB0 = (1.0 - cosW) * 0.5 / a0;
        outputLpB1 = (1.0 - cosW) / a0;
        outputLpB2 = (1.0 - cosW) * 0.5 / a0;

        for (auto& state : outputPostLp)
            state = OutputSafetyHpfState{};

        for (auto& state : outputSafetyHpf)
            state = OutputSafetyHpfState{};

        for (auto& state : outputSafetyHpf2)
            state = OutputSafetyHpfState{};

        for (auto& state : outputSafetyHpf3)
            state = OutputSafetyHpfState{};

        for (auto& state : outputSafetyHpf4)
            state = OutputSafetyHpfState{};

        for (auto& state : outputSafetyLp)
            state = OutputSafetyHpfState{};

        outputPostLpGate = 0.0;

        for (int ch = 0; ch < 2; ++ch)
        {
            outputHpfDcEstimate[ch] = 0.0;
            outputHpfGate[ch] = 0.0;
        }
    }
    globalLfoRateScale = 1.0f;
    globalLfoRoundMod = 0.0f;
    globalLfoDelayMod = 0.0f;
    globalLfoFadeMod = 0.0f;
    globalLfoFadeOutMod = 0.0f;
    lastGlobalLfoDelayMod = 0.0f;
    globalLfo2RateScale = 1.0f;
    globalLfo2RoundMod = 0.0f;
    globalLfo2DelayMod = 0.0f;
    globalLfo2FadeMod = 0.0f;
    globalLfo2FadeOutMod = 0.0f;
    lastGlobalLfo2DelayMod = 0.0f;
    globalLfo3RateScale = 1.0f;
    globalLfo3RoundMod = 0.0f;
    globalLfo3DelayMod = 0.0f;
    globalLfo3FadeMod = 0.0f;
    globalLfo3FadeOutMod = 0.0f;
    lastGlobalLfo3DelayMod = 0.0f;

    seqPhase = 0.0f;
    seqIndex = 0;
    seqValue = 0.5f;
    seqRootNote.store(60, std::memory_order_relaxed);
    seqNote = -1;
    seqNoteActive = false;
    seqNoteModeActive = false;
    seqMidiRootOnly = false;
    seqPendingNoteValid = false;
    seqPendingNote = 60;
    lastTransportPlaying = false;

    for (auto& v : voices)
    {
        v.active = false;
        v.note = -1;
        v.velocity = 0.0f;
        v.unisonPos = 0.0f;
        v.pendingUnisonPos = 0.0f;
        v.unisonGain = 1.0f;
        v.pendingUnisonGain = 1.0f;
        v.shape = -1;
        v.braids.reset();
        v.plaits.reset();
        v.family = OscFamily::Braids;
        v.pendingFamily = OscFamily::Braids;
        v.familySwitchPending = false;
        v.familyFadingOut = false;
        v.familyGain = 1.0f;
        v.familyGainDelta = 0.0f;
        v.harmonicsValue = 0.5f;
        v.timbreValue = 0.5f;
        v.morphValue = 0.5f;
        v.colorValue = 0.0f;
        v.plaitsNote = 60.0f;
        v.plaitsPitchOffset = 0.0f;
        v.plaitsGate = false;
        v.plaitsRetriggerBlocks = 0;
        v.writeIndex = 0;
        v.readIndex = 0;
        v.frac = 0.0;
        v.ratio = BraidsEngine::kSampleRate / currentSampleRate;
        v.lfoPhase = 0.0;
        v.lfoPhaseInc = 0.0;
        v.lfoFadeGain = 0.0f;
        v.lfoDelayRemaining = 0.0f;
        v.lfoOutGain = 1.0f;
        v.lfoFadingOut = false;
        v.lfoFadeInc = 0.0f;
        v.lfo2Phase = 0.0;
        v.lfo2PhaseInc = 0.0;
        v.lfo2FadeGain = 0.0f;
        v.lfo2DelayRemaining = 0.0f;
        v.lfo2OutGain = 1.0f;
        v.lfo2FadingOut = false;
        v.lfo2FadeInc = 0.0f;
        v.lfo3Phase = 0.0;
        v.lfo3PhaseInc = 0.0;
        v.lfo3FadeGain = 0.0f;
        v.lfo3DelayRemaining = 0.0f;
        v.lfo3OutGain = 1.0f;
        v.lfo3FadingOut = false;
        v.lfo3FadeInc = 0.0f;
        v.lfoDiv2.phase = 0.0;
        v.lfoDiv4.phase = 0.0;
        v.lfo2Div2.phase = 0.0;
        v.lfo2Div4.phase = 0.0;
        v.lfo3Div2.phase = 0.0;
        v.lfo3Div4.phase = 0.0;
        v.lfoFreeOffset = 0.0;
        v.lfo2FreeOffset = 0.0;
        v.lfo3FreeOffset = 0.0;
        v.pendingLfoFreeOffset = 0.0;
        v.pendingLfo2FreeOffset = 0.0;
        v.pendingLfo3FreeOffset = 0.0;

        v.velocitySmooth.reset(sampleRate, 0.005);
        v.velocitySmooth.setCurrentAndTargetValue(0.0f);
        v.filterNoteSmooth.reset(sampleRate, 0.003);
        v.filterNoteSmooth.setCurrentAndTargetValue(0.0f);
        v.lfoAmpSmooth.reset(sampleRate, 0.005);
        v.lfoAmpSmooth.setCurrentAndTargetValue(0.0f);
        v.lfo2AmpSmooth.reset(sampleRate, 0.005);
        v.lfo2AmpSmooth.setCurrentAndTargetValue(0.0f);
        v.lfo3AmpSmooth.reset(sampleRate, 0.005);
        v.lfo3AmpSmooth.setCurrentAndTargetValue(0.0f);
        v.clapDriveSmooth.reset(sampleRate, 0.01);
        v.clapDriveSmooth.setCurrentAndTargetValue(1.0f);
        v.ampGainState = 1.0f;
        v.ampGainStateValid = false;
        v.ampSatDcState[0] = 0.0;
        v.ampSatDcState[1] = 0.0;
        v.ampSatCachedGain = -1.0f;
        v.ampSatCachedSat = -1.0f;
        v.clapNoteId = -1;
        v.clapPort = 0;
        v.clapChannel = 0;
        v.clapKey = -1;
        v.clapMod.fill(0.0f);
        v.clapModMask = 0;
        v.pendingClapNoteId = -1;
        v.pendingClapPort = 0;
        v.pendingClapChannel = 0;
        v.pendingClapKey = -1;
        v.pendingClapMod.fill(0.0f);
        v.pendingClapModMask = 0;
        v.lastClapFilterEnv.fill(-1.0f);
        v.lastClapAmpEnv.fill(-1.0f);
        v.lastClapAuxEnv.fill(-1.0f);
        v.clapDriveGain = 1.0f;
        v.clapFilterMakeup = 1.0f;
        v.filterSmoothInitialized = false;

        v.env.setSampleRate(sampleRate);
        v.env.setParameters({ 0.180f, 0.076f, 0.268f, 0.746f });
        v.env.reset();

        v.filterEnv.setSampleRate(sampleRate);
        v.filterEnv.setParameters({ 0.004f, 0.428f, 0.307f, 0.204f });
        v.filterEnv.reset();

        v.auxEnv.setSampleRate(sampleRate);
        v.auxEnv.setParameters({ 0.004f, 0.428f, 0.307f, 0.204f });
        v.auxEnv.reset();

        v.appliedAmpEnvParams.reset();
        v.appliedFilterEnvParams.reset();
        v.appliedAuxEnvParams.reset();
        v.envTrigActive = { true, true, true };
        v.envTrigLockout = { 2, 2, 2 };

        v.coeffMaker.setSampleRateAndBlockSize((float)sampleRate, samplesPerBlock);
        v.filterOversampler.prepare();
        v.filterOversamplerR.prepare();
        resetFilter(v);
    }

    masterFx.prepare(sampleRate, samplesPerBlock);
    ampSatSmooth.reset(sampleRate, 0.02);
    ampSatSmooth.setCurrentAndTargetValue(
        (cachedParam.p_ampSat != nullptr
         && cachedParam.p_ampSat->load() > 0.5f)
            ? 1.0f
            : 0.0f);
    ampGainSlewPerSample = 2.0f / juce::jmax(
        1.0f, 0.0015f * (float) juce::jmax(1.0, sampleRate));
    ampSatDcBlockCoeff = 1.0 - std::exp(
        -juce::MathConstants<double>::twoPi * 25.0
        / juce::jmax(1.0, sampleRate));
    paraFilterOversampler.prepare();
    paraFilterOversamplerR.prepare();
    resetParaphonicFilter();
}

void MacroSixAudioProcessor::releaseResources()
{
    multicorePool.stop();
    masterFx.reset();
}

bool MacroSixAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    if (layouts.getMainInputChannelSet() != juce::AudioChannelSet::disabled())
        return false;

    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void MacroSixAudioProcessor::resetFilter(Voice& v)
{
    for (int i = 0; i < 4; ++i)
    {
        std::fill(v.delayBufferData[i], v.delayBufferData[i] + kFilterDelayLength, 0.0f);
        v.filterState.DB[i] = v.delayBufferData[i];
        v.filterState.active[i] = (int)0xFFFFFFFF;
        v.filterState.WP[i] = 0;
    }

    std::fill(v.filterState.R, &v.filterState.R[sst::filters::n_filter_registers],
              _mm_setzero_ps());
    std::fill(v.filterState.C, &v.filterState.C[sst::filters::n_cm_coeffs],
              _mm_setzero_ps());
    std::fill(v.filterState.dC, &v.filterState.dC[sst::filters::n_cm_coeffs],
              _mm_setzero_ps());

    v.filterState.sampleRate = (float)currentSampleRate;
    v.filterState.sampleRateInv = 1.0f / (float)currentSampleRate;

    for (int i = 0; i < 4; ++i)
    {
        std::fill(v.delayBufferDataR[i],
                  v.delayBufferDataR[i] + kFilterDelayLength, 0.0f);
        v.filterStateR.DB[i] = v.delayBufferDataR[i];
        v.filterStateR.active[i] = (int)0xFFFFFFFF;
        v.filterStateR.WP[i] = 0;
    }

    std::fill(v.filterStateR.R,
              &v.filterStateR.R[sst::filters::n_filter_registers],
              _mm_setzero_ps());
    std::fill(v.filterStateR.C,
              &v.filterStateR.C[sst::filters::n_cm_coeffs],
              _mm_setzero_ps());
    std::fill(v.filterStateR.dC,
              &v.filterStateR.dC[sst::filters::n_cm_coeffs],
              _mm_setzero_ps());

    v.filterStateR.sampleRate = (float)currentSampleRate;
    v.filterStateR.sampleRateInv = 1.0f / (float)currentSampleRate;

    v.filterOversampler.reset();
    v.filterOversamplerR.reset();
    v.coeffMaker.Reset();
    v.coeffMakerFirstRun = true;
    v.coeffTargetValid = false;
    v.stereoFilterActive = false;
}

void MacroSixAudioProcessor::syncRightFilterFromLeft(Voice& v)
{
    for (int i = 0; i < 4; ++i)
    {
        std::memcpy(v.delayBufferDataR[i], v.delayBufferData[i],
                    sizeof(float) * (size_t) kFilterDelayLength);
        v.filterStateR.DB[i] = v.delayBufferDataR[i];
        v.filterStateR.active[i] = v.filterState.active[i];
        v.filterStateR.WP[i] = v.filterState.WP[i];
    }

    for (int j = 0; j < sst::filters::n_filter_registers; ++j)
        v.filterStateR.R[j] = v.filterState.R[j];

    for (int c = 0; c < sst::filters::n_cm_coeffs; ++c)
    {
        v.filterStateR.C[c] = v.filterState.C[c];
        v.filterStateR.dC[c] = v.filterState.dC[c];
    }

    v.filterStateR.sampleRate = v.filterState.sampleRate;
    v.filterStateR.sampleRateInv = v.filterState.sampleRateInv;
    v.filterOversamplerR = v.filterOversampler;
}

void MacroSixAudioProcessor::resetParaphonicFilter()
{
    for (int i = 0; i < 4; ++i)
    {
        std::fill(paraDelayBufferData[i],
                  paraDelayBufferData[i] + kFilterDelayLength, 0.0f);
        paraFilterState.DB[i] = paraDelayBufferData[i];
        paraFilterState.active[i] = (int)0xFFFFFFFF;
        paraFilterState.WP[i] = 0;

        std::fill(paraDelayBufferDataR[i],
                  paraDelayBufferDataR[i] + kFilterDelayLength, 0.0f);
        paraFilterStateR.DB[i] = paraDelayBufferDataR[i];
        paraFilterStateR.active[i] = (int)0xFFFFFFFF;
        paraFilterStateR.WP[i] = 0;
    }

    std::fill(paraFilterState.R,
              &paraFilterState.R[sst::filters::n_filter_registers],
              _mm_setzero_ps());
    std::fill(paraFilterState.C,
              &paraFilterState.C[sst::filters::n_cm_coeffs],
              _mm_setzero_ps());
    std::fill(paraFilterState.dC,
              &paraFilterState.dC[sst::filters::n_cm_coeffs],
              _mm_setzero_ps());

    std::fill(paraFilterStateR.R,
              &paraFilterStateR.R[sst::filters::n_filter_registers],
              _mm_setzero_ps());
    std::fill(paraFilterStateR.C,
              &paraFilterStateR.C[sst::filters::n_cm_coeffs],
              _mm_setzero_ps());
    std::fill(paraFilterStateR.dC,
              &paraFilterStateR.dC[sst::filters::n_cm_coeffs],
              _mm_setzero_ps());

    paraFilterState.sampleRate = (float)currentSampleRate;
    paraFilterState.sampleRateInv = 1.0f / (float)currentSampleRate;
    paraFilterStateR.sampleRate = (float)currentSampleRate;
    paraFilterStateR.sampleRateInv = 1.0f / (float)currentSampleRate;
    paraFilterOversampler.reset();
    paraFilterOversamplerR.reset();
    paraFilterReady = false;
}

void MacroSixAudioProcessor::startNote(
    int midiNote, float velocity, [[maybe_unused]] int32_t clapNoteId,
    [[maybe_unused]] int16_t clapChannel, [[maybe_unused]] int16_t clapPort)
{
    noteOnCount.fetch_add(1, std::memory_order_relaxed);

    // Velocity input curve: remember the raw MIDI velocity for the live graph
    // marker and hand the shaped value to the voices (amp, filter cutoff,
    // mod-matrix VEL source, model destinations all see the same value).
    inputCurveSignal[(size_t) inputcurve::kVelocity].store(
        velocity, std::memory_order_relaxed);
    {
        const auto* shapeParam =
            cachedParam.p_inputCurveShape[(size_t) inputcurve::kVelocity];
        const auto* amountParam =
            cachedParam.p_inputCurveAmount[(size_t) inputcurve::kVelocity];
        const int shape =
            shapeParam != nullptr
                ? juce::jlimit(0, inputcurve::kShapeCount - 1,
                               juce::roundToInt(shapeParam->load()))
                : 0;
        const float amount = amountParam != nullptr ? amountParam->load() : 0.0f;
        const auto* stretchParam =
            cachedParam.p_inputCurveStretch[(size_t) inputcurve::kVelocity];
        const float stretch =
            stretchParam != nullptr ? stretchParam->load() : 0.0f;
        velocity = inputcurve::apply(velocity, shape, amount, stretch);
    }

#if defined(KLANG_CLAP_PROTOTYPE) && KLANG_CLAP_PROTOTYPE
    std::array<float, Voice::kClapTargetCount> initialClapMods = clapGlobalMods;
    if (clapNoteId >= 0)
    {
        std::array<float, Voice::kClapTargetCount> pendingMods{};
        if (lookupPendingClapMod(clapNoteId, pendingMods))
            initialClapMods = pendingMods;
    }

    const auto applyClapInitialToVoice =
        [this](Voice& v,
               const std::array<float, Voice::kClapTargetCount>& mods)
    {
        v.setClapMods(mods);
        v.clapDriveSmooth.setCurrentAndTargetValue(
            driveGainSmooth.getCurrentValue());

        if (mods[(size_t)Voice::CT_LfoDelay] != 0.0f
            && (cachedParam.p_lfoFree->load() <= 0.5f || cachedParam.p_lfoOneShot->load() > 0.5f))
            v.lfoDelayRemaining = juce::jlimit(
                0.0f, 7.5f,
                cachedParam.p_lfoDelay->load()
                    + 7.5f * mods[(size_t)Voice::CT_LfoDelay]);

        if (mods[(size_t)Voice::CT_Lfo2Delay] != 0.0f
            && (cachedParam.p_lfo2Free->load() <= 0.5f || cachedParam.p_lfo2OneShot->load() > 0.5f))
            v.lfo2DelayRemaining = juce::jlimit(
                0.0f, 7.5f,
                cachedParam.p_lfo2Delay->load()
                    + 7.5f * mods[(size_t)Voice::CT_Lfo2Delay]);

        if (mods[(size_t)Voice::CT_Lfo3Delay] != 0.0f
            && (cachedParam.p_lfo3Free->load() <= 0.5f || cachedParam.p_lfo3OneShot->load() > 0.5f))
            v.lfo3DelayRemaining = juce::jlimit(
                0.0f, 7.5f,
                cachedParam.p_lfo3Delay->load()
                    + 7.5f * mods[(size_t)Voice::CT_Lfo3Delay]);
    };
#endif

    // Remember whether another note is still held before this note touches a
    // voice; a stolen voice counts as legato too (mono glide). Release tails
    // do not count as legato: otherwise Portamento behaves like Always for
    // any normal release time.
    legatoGlideAvailable = false;

    for (auto& v : voices)
        if (v.active && v.env.isGateHeld() && v.env.isActive())
        {
            legatoGlideAvailable = true;
            break;
        }

    const float voiceCountValue = modulatedParamActual(
        "voiceCount", cachedParam.p_voiceCount->load());
    const int voiceCount =
        juce::jlimit(1, kMaxVoices, (int) std::lround(voiceCountValue));
    const float unisonValue = modulatedParamActual(
        "unison", cachedParam.p_unison->load());
    const int unisonCount = juce::jlimit(
        1, voiceCount, (int) std::lround(unisonValue));
    const bool retriggerSteal =
        (int)cachedParam.p_stealMode->load() == 1;
    const bool freeRun =
        (int)cachedParam.p_oscTrigger->load() == 0;

    if (nextVoice >= voiceCount)
        nextVoice = 0;

    std::array<bool, kMaxVoices> taken{};
    std::array<int, kMaxVoices> selected{};
    int selectedCount = 0;

    auto takeVoice = [&](int voiceIndex)
    {
        taken[(size_t)voiceIndex] = true;
        selected[(size_t)selectedCount++] = voiceIndex;
    };

    // Reuse voices that already belong to this note instead of allocating a
    // second stack. Otherwise a repeated note-on leaves the old voices hanging.
    for (int i = 0; i < voiceCount && selectedCount < unisonCount; ++i)
        if (!taken[(size_t)i]
            && ((!voices[i].stealing && voices[i].active && voices[i].note == midiNote)
                || (voices[i].stealing && voices[i].pendingNote == midiNote)))
            takeVoice(i);

    // Then fill the stack from free voices in round-robin order.
    for (int i = 0; i < voiceCount && selectedCount < unisonCount; ++i)
    {
        const int candidate = (nextVoice + i) % voiceCount;

        if (!taken[(size_t)candidate]
            && (!voices[candidate].active || !voices[candidate].env.isActive()))
            takeVoice(candidate);
    }

    // No free voices: steal complete note groups, highest note first, so
    // unison stacks stay together.
    while (selectedCount < unisonCount)
    {
        int highestNote = -1;

        for (int i = 0; i < voiceCount; ++i)
            if (!taken[(size_t)i] && voices[i].active
                && voices[i].note > highestNote)
                highestNote = voices[i].note;

        if (highestNote < 0)
        {
            for (int i = 0; i < voiceCount && selectedCount < unisonCount; ++i)
            {
                const int candidate = (nextVoice + i) % voiceCount;

                if (!taken[(size_t)candidate])
                    takeVoice(candidate);
            }

            break;
        }

        for (int i = 0; i < voiceCount && selectedCount < unisonCount; ++i)
            if (!taken[(size_t)i] && voices[i].active
                && voices[i].note == highestNote)
                takeVoice(i);
    }

    if (selectedCount == 0)
        return;

    nextVoice = (selected[(size_t)(selectedCount - 1)] + 1) % voiceCount;

    const float stackGain = 1.0f / std::sqrt((float)selectedCount);
    const int newStackId = nextStackId++;
    if (nextStackId <= 0)
        nextStackId = 1;

    if ((int)cachedParam.p_lfoMode->load() == 1
        && (cachedParam.p_lfoFree->load() <= 0.5f || cachedParam.p_lfoOneShot->load() > 0.5f))
    {
        // Mono LFO: restart delay and fade with every new note. Waiting for
        // all voices to fall silent would keep the shaper from working during
        // normal playing, because release tails overlap.
        globalLfoPhase = 0.0;
        globalLfoFadeGain = 0.0f;
        globalLfoDelayRemaining =
            cachedParam.p_lfoDelay->load();
        globalLfoOutGain = 1.0f;
        globalLfoFadingOut = false;
        globalLfoDiv2 = DividedLfoState{};
        globalLfoDiv4 = DividedLfoState{};
        globalLfoRandom = random.nextFloat() * 2.0f - 1.0f;
        globalLfoRandomPrevious = globalLfoRandom;
        globalLfoRandomTarget = random.nextFloat() * 2.0f - 1.0f;
        globalLfoDiv2.randomValue = dividedLfoRandom.nextFloat() * 2.0f - 1.0f;
        globalLfoDiv2.randomPrevious = globalLfoDiv2.randomValue;
        globalLfoDiv2.randomTarget = dividedLfoRandom.nextFloat() * 2.0f - 1.0f;
        globalLfoDiv4.randomValue = dividedLfoRandom.nextFloat() * 2.0f - 1.0f;
        globalLfoDiv4.randomPrevious = globalLfoDiv4.randomValue;
        globalLfoDiv4.randomTarget = dividedLfoRandom.nextFloat() * 2.0f - 1.0f;
        lastGlobalLfoDelayMod = 0.0f;
    }

    if ((int)cachedParam.p_lfo2Mode->load() == 1
        && (cachedParam.p_lfo2Free->load() <= 0.5f || cachedParam.p_lfo2OneShot->load() > 0.5f))
    {
        globalLfo2Phase = 0.0;
        globalLfo2FadeGain = 0.0f;
        globalLfo2DelayRemaining =
            cachedParam.p_lfo2Delay->load();
        globalLfo2OutGain = 1.0f;
        globalLfo2FadingOut = false;
        globalLfo2Div2 = DividedLfoState{};
        globalLfo2Div4 = DividedLfoState{};
        globalLfo2Random = random.nextFloat() * 2.0f - 1.0f;
        globalLfo2RandomPrevious = globalLfo2Random;
        globalLfo2RandomTarget = random.nextFloat() * 2.0f - 1.0f;
        globalLfo2Div2.randomValue = dividedLfoRandom.nextFloat() * 2.0f - 1.0f;
        globalLfo2Div2.randomPrevious = globalLfo2Div2.randomValue;
        globalLfo2Div2.randomTarget = dividedLfoRandom.nextFloat() * 2.0f - 1.0f;
        globalLfo2Div4.randomValue = dividedLfoRandom.nextFloat() * 2.0f - 1.0f;
        globalLfo2Div4.randomPrevious = globalLfo2Div4.randomValue;
        globalLfo2Div4.randomTarget = dividedLfoRandom.nextFloat() * 2.0f - 1.0f;
        lastGlobalLfo2DelayMod = 0.0f;
    }

    if ((int)cachedParam.p_lfo3Mode->load() == 1
        && (cachedParam.p_lfo3Free->load() <= 0.5f || cachedParam.p_lfo3OneShot->load() > 0.5f))
    {
        globalLfo3Phase = 0.0;
        globalLfo3FadeGain = 0.0f;
        globalLfo3DelayRemaining =
            cachedParam.p_lfo3Delay->load();
        globalLfo3OutGain = 1.0f;
        globalLfo3FadingOut = false;
        globalLfo3Div2 = DividedLfoState{};
        globalLfo3Div4 = DividedLfoState{};
        globalLfo3Random = lfo3Rng.nextFloat() * 2.0f - 1.0f;
        globalLfo3RandomPrevious = globalLfo3Random;
        globalLfo3RandomTarget = lfo3Rng.nextFloat() * 2.0f - 1.0f;
        globalLfo3Div2.randomValue = lfo3DividedRng.nextFloat() * 2.0f - 1.0f;
        globalLfo3Div2.randomPrevious = globalLfo3Div2.randomValue;
        globalLfo3Div2.randomTarget = lfo3DividedRng.nextFloat() * 2.0f - 1.0f;
        globalLfo3Div4.randomValue = lfo3DividedRng.nextFloat() * 2.0f - 1.0f;
        globalLfo3Div4.randomPrevious = globalLfo3Div4.randomValue;
        globalLfo3Div4.randomTarget = lfo3DividedRng.nextFloat() * 2.0f - 1.0f;
        lastGlobalLfo3DelayMod = 0.0f;
    }

    scopeVoice.store(selected[0]);
    scopeFrequency.store(440.0f * std::pow(2.0f, (float) (midiNote - 69) / 12.0f));

    const int glideFromNote = lastGlideNote;

    for (int slot = 0; slot < selectedCount; ++slot)
    {
        auto& v = voices[(size_t)selected[(size_t)slot]];

        // Spread the stack symmetrically from -1 to +1. A single voice sits
        // exactly in the centre, so no detune or pan offset is applied.
        const float unisonPos =
            selectedCount > 1
                ? ((float)slot / (float)(selectedCount - 1)) * 2.0f - 1.0f
                : 0.0f;
        const double lfoFreeOffset =
            freeLfoStackOffset(slot, selectedCount, 0);
        const double lfo2FreeOffset =
            freeLfoStackOffset(slot, selectedCount, 1);
        const double lfo3FreeOffset =
            freeLfoStackOffset(slot, selectedCount, 2);

        if (v.active && v.env.isActive())
        {
            // "Retrigger" fades the old note out briefly and starts the pending
            // note from zero, so the new attack is always audible.
            if (retriggerSteal)
            {
                if (!v.stealing)
                {
                    v.stealing = true;
                    v.stealFadeGain = 1.0f;
                    v.stealFadeDelta = 1.0f / (0.010f * (float)currentSampleRate);
                }

                v.pendingNote = midiNote;
                v.pendingVelocity = velocity;
                v.pendingUnisonPos = unisonPos;
                v.pendingUnisonGain = stackGain;
                v.pendingLfoFreeOffset = lfoFreeOffset;
                v.pendingLfo2FreeOffset = lfo2FreeOffset;
                v.pendingLfo3FreeOffset = lfo3FreeOffset;
                v.pendingStackId = newStackId;
#if defined(KLANG_CLAP_PROTOTYPE) && KLANG_CLAP_PROTOTYPE
                v.pendingClapNoteId = clapNoteId;
                v.pendingClapPort = clapPort;
                v.pendingClapChannel = clapChannel;
                v.pendingClapKey = (int16_t)midiNote;
                v.pendingClapMod = initialClapMods;
                v.pendingClapModMask = 0;
                for (int ti = 0; ti < Voice::kClapTargetCount; ++ti)
                    if (initialClapMods[(size_t)ti] != 0.0f)
                        v.pendingClapModMask |= Voice::clapBit(ti);
#endif
                continue;
            }

            // "Current" takes over the stolen voice at its current envelope level.
            v.stealing = false;
            v.stealFadeGain = 1.0f;
            v.pendingNote = -1;
            v.stackId = newStackId;
            v.pendingStackId = 0;
            v.unisonPos = unisonPos;
            v.unisonGain = stackGain;
            v.note = midiNote;
            v.velocity = velocity;
#if defined(KLANG_CLAP_PROTOTYPE) && KLANG_CLAP_PROTOTYPE
            if (v.clapNoteId >= 0 && v.clapNoteId != clapNoteId)
                queueClapNoteEnd(v, 0);

            v.clapNoteId = clapNoteId;
            v.clapPort = clapPort;
            v.clapChannel = clapChannel;
            v.clapKey = (int16_t)midiNote;
            applyClapInitialToVoice(v, initialClapMods);
#endif
            startGlide(v, midiNote, glideFromNote);
            v.velocitySmooth.setTargetValue(velocity);
            const bool freeLfo = cachedParam.p_lfoFree->load() > 0.5f
                         && cachedParam.p_lfoOneShot->load() <= 0.5f;
            const bool freeLfo2 = cachedParam.p_lfo2Free->load() > 0.5f
                          && cachedParam.p_lfo2OneShot->load() <= 0.5f;
            const bool freeLfo3 = cachedParam.p_lfo3Free->load() > 0.5f
                          && cachedParam.p_lfo3OneShot->load() <= 0.5f;
            v.lfoFreeOffset = lfoFreeOffset;
            v.lfo2FreeOffset = lfo2FreeOffset;
            v.lfo3FreeOffset = lfo3FreeOffset;

            if (freeLfo)
            {
                const double phase =
                    globalLfoPhase + lfoFreeOffset;
                v.lfoPhase = phase - std::floor(phase);
                v.lfoFadeGain = 1.0f;
                v.lfoDelayRemaining = 0.0f;
                v.lfoOutGain = 1.0f;
                v.lfoFadingOut = false;
                v.lfoDiv2.phase = v.lfoPhase;
                v.lfoDiv4.phase = v.lfoPhase;
            }
            else
            {
                v.lfoOutGain = 1.0f;
                v.lfoFadingOut = false;
                v.lfoDelayRemaining =
                    cachedParam.p_lfoDelay->load();

                // One-shot LFOs restart with every note even when a voice is
                // taken over at its current envelope level; looping LFOs keep
                // their phase as before.
                if (cachedParam.p_lfoOneShot->load() > 0.5f)
                {
                    v.lfoPhase = 0.0;
                    v.lfoFadeGain = 0.0f;
                    v.lfoDiv2.phase = 0.0;
                    v.lfoDiv4.phase = 0.0;
                }
            }

            if (freeLfo2)
            {
                const double phase =
                    globalLfo2Phase + lfo2FreeOffset;
                v.lfo2Phase = phase - std::floor(phase);
                v.lfo2FadeGain = 1.0f;
                v.lfo2DelayRemaining = 0.0f;
                v.lfo2OutGain = 1.0f;
                v.lfo2FadingOut = false;
                v.lfo2Div2.phase = v.lfo2Phase;
                v.lfo2Div4.phase = v.lfo2Phase;
            }
            else
            {
                v.lfo2OutGain = 1.0f;
                v.lfo2FadingOut = false;
                v.lfo2DelayRemaining =
                    cachedParam.p_lfo2Delay->load();

                if (cachedParam.p_lfo2OneShot->load() > 0.5f)
                {
                    v.lfo2Phase = 0.0;
                    v.lfo2FadeGain = 0.0f;
                    v.lfo2Div2.phase = 0.0;
                    v.lfo2Div4.phase = 0.0;
                }
            }

            if (freeLfo3)
            {
                const double phase =
                    globalLfo3Phase + lfo3FreeOffset;
                v.lfo3Phase = phase - std::floor(phase);
                v.lfo3FadeGain = 1.0f;
                v.lfo3DelayRemaining = 0.0f;
                v.lfo3OutGain = 1.0f;
                v.lfo3FadingOut = false;
                v.lfo3Div2.phase = v.lfo3Phase;
                v.lfo3Div4.phase = v.lfo3Phase;
            }
            else
            {
                v.lfo3OutGain = 1.0f;
                v.lfo3FadingOut = false;
                v.lfo3DelayRemaining =
                    cachedParam.p_lfo3Delay->load();

                if (cachedParam.p_lfo3OneShot->load() > 0.5f)
                {
                    v.lfo3Phase = 0.0;
                    v.lfo3FadeGain = 0.0f;
                    v.lfo3Div2.phase = 0.0;
                    v.lfo3Div4.phase = 0.0;
                }
            }
            v.triggerModActive = true;
            v.triggerModLockout = 2;
            v.envTrigActive = { true, true, true };
            v.envTrigLockout = { 2, 2, 2 };
            v.lfoRandomValue = random.nextFloat() * 2.0f - 1.0f;
            v.lfoRandomPrevious = v.lfoRandomValue;
            v.lfoRandomTarget = random.nextFloat() * 2.0f - 1.0f;
            v.lfo2RandomValue = random.nextFloat() * 2.0f - 1.0f;
            v.lfo2RandomPrevious = v.lfo2RandomValue;
            v.lfo2RandomTarget = random.nextFloat() * 2.0f - 1.0f;
            v.lfo3RandomValue = lfo3Rng.nextFloat() * 2.0f - 1.0f;
            v.lfo3RandomPrevious = v.lfo3RandomValue;
            v.lfo3RandomTarget = lfo3Rng.nextFloat() * 2.0f - 1.0f;
            auto seedDivided = [this](DividedLfoState& state)
            {
                state.randomValue = dividedLfoRandom.nextFloat() * 2.0f - 1.0f;
                state.randomPrevious = state.randomValue;
                state.randomTarget = dividedLfoRandom.nextFloat() * 2.0f - 1.0f;
            };
            auto seedDividedLfo3 = [this](DividedLfoState& state)
            {
                state.randomValue = lfo3DividedRng.nextFloat() * 2.0f - 1.0f;
                state.randomPrevious = state.randomValue;
                state.randomTarget = lfo3DividedRng.nextFloat() * 2.0f - 1.0f;
            };
            seedDivided(v.lfoDiv2);
            seedDivided(v.lfoDiv4);
            seedDivided(v.lfo2Div2);
            seedDivided(v.lfo2Div4);
            seedDividedLfo3(v.lfo3Div2);
            seedDividedLfo3(v.lfo3Div4);
            v.random1Value = random.nextFloat() * 2.0f - 1.0f;
            v.noiseRng = (uint32_t)random.nextInt() | 1u;
            v.pink0 = v.pink1 = v.pink2 = 0.0f;
            v.noiseBrown = v.noiseBrownDc = 0.0f;
            v.noiseSvfIc1 = v.noiseSvfIc2 = 0.0f;
            v.noiseSign = 0;
            v.plaitsModTriggerPending = false;
            v.lfoDelayModValue = 0.0f;
            v.lfoFadeModValue = 0.0f;
            v.lfoFadeOutModValue = 0.0f;
            v.lfo2DelayModValue = 0.0f;
            v.lfo2FadeModValue = 0.0f;
            v.lfo2FadeOutModValue = 0.0f;
            v.lfo3DelayModValue = 0.0f;
            v.lfo3FadeModValue = 0.0f;
            v.lfo3FadeOutModValue = 0.0f;
            v.lastLfoDelayMod = 0.0f;
            v.lastLfo2DelayMod = 0.0f;
            v.lastLfo3DelayMod = 0.0f;
            v.clapDriveSmooth.setCurrentAndTargetValue(
                driveGainSmooth.getCurrentValue());

            v.harmonicsValue = juce::jlimit(
                0.0f, 1.0f,
                (cachedParam.p_harmonics->load() + 1.0f) * 0.5f);
            v.timbreValue = juce::jlimit(
                0.0f, 1.0f,
                (cachedParam.p_timbre->load() + 1.0f) * 0.5f);
            v.morphValue = juce::jlimit(
                0.0f, 1.0f,
                (cachedParam.p_morph->load() + 1.0f) * 0.5f);
            v.colorValue = juce::jlimit(
                0.0f, 1.0f, cachedParam.p_color->load());
            v.plaitsDecayValue = juce::jlimit(0.0f, 1.0f,
                cachedParam.p_plaitsDecay->load());
            v.plaitsLpgColourValue = juce::jlimit(0.0f, 1.0f,
                cachedParam.p_plaitsLpgColour->load());
            v.plaitsLevelValue = juce::jlimit(0.0f, 1.0f,
                cachedParam.p_plaitsLevel->load());
            v.plaitsFmAmountValue = juce::jlimit(-1.0f, 1.0f,
                cachedParam.p_plaitsFmAmount->load());
            v.plaitsTimbreAmountValue = juce::jlimit(-1.0f, 1.0f,
                cachedParam.p_plaitsTimbreAmount->load());
            v.plaitsMorphAmountValue = juce::jlimit(-1.0f, 1.0f,
                cachedParam.p_plaitsMorphAmount->load());
            v.plaitsAuxOscLevelValue = juce::jlimit(0.0f, 1.0f,
                cachedParam.p_auxOscLevel != nullptr
                    ? cachedParam.p_auxOscLevel->load() : 0.0f);
            v.plaitsFmSignalValue = 0.0f;
            v.plaitsNote = (float)midiNote;
            v.plaitsPitchOffset = 0.0f;
            v.plaitsGate = true;
            v.internalDetuneCents =
                juce::jlimit(0.0f, 100.0f, cachedParam.p_detune->load());
            v.internalPanSpread =
                juce::jlimit(0.0f, 1.0f, cachedParam.p_spread->load());
            v.panCenter = juce::jlimit(-1.0f, 1.0f, v.unisonPos * 0.5f);

            configureVoiceEngine(v, freeRun ? OscTrigger::Gate : OscTrigger::Fresh);

            v.env.noteOnFromCurrent();
            v.filterEnv.noteOnFromCurrent();
            v.auxEnv.noteOnFromCurrent();
            continue;
        }

#if defined(KLANG_CLAP_PROTOTYPE) && KLANG_CLAP_PROTOTYPE
        if (v.clapNoteId >= 0 && v.clapNoteId != clapNoteId)
            queueClapNoteEnd(v, 0);
#endif

        v.stackId = newStackId;
        v.pendingStackId = 0;
        startVoiceNow(v, midiNote, velocity, false, 0, unisonPos, glideFromNote,
                      stackGain, lfoFreeOffset, lfo2FreeOffset, lfo3FreeOffset);

#if defined(KLANG_CLAP_PROTOTYPE) && KLANG_CLAP_PROTOTYPE
        v.clapNoteId = clapNoteId;
        v.clapPort = clapPort;
        v.clapChannel = clapChannel;
        v.clapKey = (int16_t)midiNote;
        applyClapInitialToVoice(v, initialClapMods);
#endif
    }
}

void MacroSixAudioProcessor::startGlide(Voice& v, int midiNote, int fromNote)
{
    const bool glideOn = cachedParam.p_glide->load() > 0.5f;
    const bool always = cachedParam.p_glideAlways->load() > 0.5f;
    const float timeSec =
        cachedParam.p_glideTime->load() * glideTimeScale;

    const int glideStart = fromNote >= 0 ? fromNote : lastGlideNote;

    if (glideOn && timeSec > 0.0005f && (always || legatoGlideAvailable))
    {
        v.glideNote = (float)glideStart;
        v.glideTarget = (float)midiNote;
        v.glideStep = (v.glideTarget - v.glideNote)
                      / (timeSec * (float)juce::jmax(1.0, currentSampleRate));
    }
    else
    {
        v.glideNote = (float)midiNote;
        v.glideTarget = (float)midiNote;
        v.glideStep = 0.0f;
    }

    lastGlideNote = midiNote;
}

void MacroSixAudioProcessor::startVoiceNow(Voice& v, int midiNote, float velocity, bool fadeIn,
                                           int fillSamples, float unisonPos,
                                           int glideFromNote, float unisonGain,
                                           double lfoFreeOffset,
                                           double lfo2FreeOffset,
                                           double lfo3FreeOffset,
                                           float driveGainCurrent)
{
    v.active = true;
    v.note = midiNote;
    v.velocity = velocity;
    v.unisonPos = unisonPos;
    v.unisonGain = unisonGain;
    startGlide(v, midiNote, glideFromNote);

    v.stealing = false;
    v.stealFadeGain = 1.0f;
    v.pendingNote = -1;
    v.noteFadeGain = fadeIn ? 0.0f : 1.0f;
    v.noteFadeDelta = 1.0f / (0.003f * (float)currentSampleRate);

    v.writeIndex = 0;
    v.readIndex = 0;
    v.frac = 0.0;

    const bool freeLfo = cachedParam.p_lfoFree->load() > 0.5f
                         && cachedParam.p_lfoOneShot->load() <= 0.5f;
    const bool freeLfo2 = cachedParam.p_lfo2Free->load() > 0.5f
                          && cachedParam.p_lfo2OneShot->load() <= 0.5f;
    const bool freeLfo3 = cachedParam.p_lfo3Free->load() > 0.5f
                          && cachedParam.p_lfo3OneShot->load() <= 0.5f;
    v.lfoFreeOffset = lfoFreeOffset;
    v.lfo2FreeOffset = lfo2FreeOffset;
    v.lfo3FreeOffset = lfo3FreeOffset;

    if (freeLfo)
    {
        const double phase = globalLfoPhase + lfoFreeOffset;
        v.lfoPhase = phase - std::floor(phase);
        v.lfoFadeGain = 1.0f;
        v.lfoDelayRemaining = 0.0f;
        v.lfoOutGain = 1.0f;
        v.lfoFadingOut = false;
        v.lfoDiv2.phase = v.lfoPhase;
        v.lfoDiv4.phase = v.lfoPhase;
    }
    else
    {
        v.lfoPhase = 0.0;
        v.lfoFadeGain = 0.0f;
        v.lfoDelayRemaining = cachedParam.p_lfoDelay->load();
        v.lfoOutGain = 1.0f;
        v.lfoFadingOut = false;
        v.lfoDiv2.phase = 0.0;
        v.lfoDiv4.phase = 0.0;
    }

    if (freeLfo2)
    {
        const double phase = globalLfo2Phase + lfo2FreeOffset;
        v.lfo2Phase = phase - std::floor(phase);
        v.lfo2FadeGain = 1.0f;
        v.lfo2DelayRemaining = 0.0f;
        v.lfo2OutGain = 1.0f;
        v.lfo2FadingOut = false;
        v.lfo2Div2.phase = v.lfo2Phase;
        v.lfo2Div4.phase = v.lfo2Phase;
    }
    else
    {
        v.lfo2Phase = 0.0;
        v.lfo2FadeGain = 0.0f;
        v.lfo2DelayRemaining = cachedParam.p_lfo2Delay->load();
        v.lfo2OutGain = 1.0f;
        v.lfo2FadingOut = false;
        v.lfo2Div2.phase = 0.0;
        v.lfo2Div4.phase = 0.0;
    }

    if (freeLfo3)
    {
        const double phase = globalLfo3Phase + lfo3FreeOffset;
        v.lfo3Phase = phase - std::floor(phase);
        v.lfo3FadeGain = 1.0f;
        v.lfo3DelayRemaining = 0.0f;
        v.lfo3OutGain = 1.0f;
        v.lfo3FadingOut = false;
        v.lfo3Div2.phase = v.lfo3Phase;
        v.lfo3Div4.phase = v.lfo3Phase;
    }
    else
    {
        v.lfo3Phase = 0.0;
        v.lfo3FadeGain = 0.0f;
        v.lfo3DelayRemaining = cachedParam.p_lfo3Delay->load();
        v.lfo3OutGain = 1.0f;
        v.lfo3FadingOut = false;
        v.lfo3Div2.phase = 0.0;
        v.lfo3Div4.phase = 0.0;
    }
    v.triggerModActive = true;
    v.triggerModLockout = 2;
    v.envTrigActive = { true, true, true };
    v.envTrigLockout = { 2, 2, 2 };
    v.lfoRandomValue = random.nextFloat() * 2.0f - 1.0f;
    v.lfoRandomPrevious = v.lfoRandomValue;
    v.lfoRandomTarget = random.nextFloat() * 2.0f - 1.0f;
    auto seedDivided = [this](DividedLfoState& state)
    {
        state.randomValue = dividedLfoRandom.nextFloat() * 2.0f - 1.0f;
        state.randomPrevious = state.randomValue;
        state.randomTarget = dividedLfoRandom.nextFloat() * 2.0f - 1.0f;
    };
    auto seedDividedLfo3 = [this](DividedLfoState& state)
    {
        state.randomValue = lfo3DividedRng.nextFloat() * 2.0f - 1.0f;
        state.randomPrevious = state.randomValue;
        state.randomTarget = lfo3DividedRng.nextFloat() * 2.0f - 1.0f;
    };
    seedDivided(v.lfoDiv2);
    seedDivided(v.lfoDiv4);
    seedDivided(v.lfo2Div2);
    seedDivided(v.lfo2Div4);
    seedDividedLfo3(v.lfo3Div2);
    seedDividedLfo3(v.lfo3Div4);
    v.random1Value = random.nextFloat() * 2.0f - 1.0f;
    v.noiseRng = (uint32_t)random.nextInt() | 1u;
    v.pink0 = v.pink1 = v.pink2 = 0.0f;
    v.noiseBrown = v.noiseBrownDc = 0.0f;
    v.noiseSvfIc1 = v.noiseSvfIc2 = 0.0f;
        v.noiseSign = 0;
    v.plaitsModTriggerPending = false;
    v.lfoDelayModValue = 0.0f;
    v.lfoFadeModValue = 0.0f;
    v.lfoFadeOutModValue = 0.0f;
    v.lfo2DelayModValue = 0.0f;
    v.lfo2FadeModValue = 0.0f;
    v.lfo2FadeOutModValue = 0.0f;
    v.lfo3DelayModValue = 0.0f;
    v.lfo3FadeModValue = 0.0f;
    v.lfo3FadeOutModValue = 0.0f;
    v.lastLfoDelayMod = 0.0f;
    v.lastLfo2DelayMod = 0.0f;
    v.lastLfo3DelayMod = 0.0f;
    v.clapDriveSmooth.setCurrentAndTargetValue(
        driveGainCurrent >= 0.0f ? driveGainCurrent
                                 : driveGainSmooth.getCurrentValue());
    v.velocitySmooth.setCurrentAndTargetValue(velocity);
    v.lfoAmpSmooth.setCurrentAndTargetValue(0.0f);
    v.lfo2AmpSmooth.setCurrentAndTargetValue(0.0f);
    v.lfo3AmpSmooth.setCurrentAndTargetValue(0.0f);
    v.ampGainState = 1.0f;
    v.ampGainStateValid = false;
    v.ampSatDcState[0] = 0.0;
    v.ampSatDcState[1] = 0.0;
    v.ampSatCachedGain = -1.0f;
    v.ampSatCachedSat = -1.0f;
    v.lfo2RandomValue = random.nextFloat() * 2.0f - 1.0f;
    v.lfo2RandomPrevious = v.lfo2RandomValue;
    v.lfo2RandomTarget = random.nextFloat() * 2.0f - 1.0f;
    v.lfo3RandomValue = lfo3Rng.nextFloat() * 2.0f - 1.0f;
    v.lfo3RandomPrevious = v.lfo3RandomValue;
    v.lfo3RandomTarget = lfo3Rng.nextFloat() * 2.0f - 1.0f;
    v.filterSmoothInitialized = false;
    resetFilter(v);
    v.filterNeedsCoeffs = true;

    v.harmonicsValue = juce::jlimit(
        0.0f, 1.0f,
        (cachedParam.p_harmonics->load() + 1.0f) * 0.5f);
    v.timbreValue = juce::jlimit(
        0.0f, 1.0f,
        (cachedParam.p_timbre->load() + 1.0f) * 0.5f);
    v.morphValue = juce::jlimit(
        0.0f, 1.0f,
        (cachedParam.p_morph->load() + 1.0f) * 0.5f);
    v.colorValue = juce::jlimit(
        0.0f, 1.0f, cachedParam.p_color->load());
    v.plaitsDecayValue = juce::jlimit(0.0f, 1.0f,
        cachedParam.p_plaitsDecay->load());
    v.plaitsLpgColourValue = juce::jlimit(0.0f, 1.0f,
        cachedParam.p_plaitsLpgColour->load());
    v.plaitsLevelValue = juce::jlimit(0.0f, 1.0f,
        cachedParam.p_plaitsLevel->load());
    v.plaitsFmAmountValue = juce::jlimit(-1.0f, 1.0f,
        cachedParam.p_plaitsFmAmount->load());
    v.plaitsTimbreAmountValue = juce::jlimit(-1.0f, 1.0f,
        cachedParam.p_plaitsTimbreAmount->load());
    v.plaitsMorphAmountValue = juce::jlimit(-1.0f, 1.0f,
        cachedParam.p_plaitsMorphAmount->load());
    v.plaitsAuxOscLevelValue = juce::jlimit(0.0f, 1.0f,
        cachedParam.p_auxOscLevel != nullptr
            ? cachedParam.p_auxOscLevel->load() : 0.0f);
    v.plaitsFmSignalValue = 0.0f;
    v.plaitsNote = (float)midiNote;
    v.plaitsPitchOffset = 0.0f;
    v.plaitsGate = true;
    v.internalDetuneCents =
        juce::jlimit(0.0f, 100.0f, cachedParam.p_detune->load());
    v.internalPanSpread =
        juce::jlimit(0.0f, 1.0f, cachedParam.p_spread->load());
    v.panCenter = juce::jlimit(-1.0f, 1.0f, v.unisonPos * 0.5f);

    const bool freeRun = (int)cachedParam.p_oscTrigger->load() == 0;
    configureVoiceEngine(v, freeRun ? OscTrigger::Gate : OscTrigger::Fresh);

    v.env.reset();
    v.filterEnv.reset();
    v.auxEnv.reset();
    v.env.noteOn();
    v.filterEnv.noteOn();
    v.auxEnv.noteOn();

    if (fillSamples > 0)
    {
        auto& engine = engineFor(v);
        const int needed = juce::jmin(
            kRingSize - engine.blockSize() - 2,
            (int)std::ceil((double)fillSamples
                           * (engine.sampleRate() / currentSampleRate)) + 2);

        while (availableSamples(v) < needed)
            renderEngineBlock(v);
    }
}

void MacroSixAudioProcessor::maybeTriggerGlobalLfoFadeOut()
{
    bool anyNoteHeld = false;

    for (int n = 0; n < 128; ++n)
        if (keyHeld[(size_t)n] || noteSustained[(size_t)n]
            || latchedNotes[(size_t)n])
        {
            anyNoteHeld = true;
            break;
        }

    if (anyNoteHeld)
        return;

    if ((int)cachedParam.p_lfoMode->load() == 1
        && (cachedParam.p_lfoFree->load() <= 0.5f || cachedParam.p_lfoOneShot->load() > 0.5f))
        globalLfoFadingOut = true;

    if ((int)cachedParam.p_lfo2Mode->load() == 1
        && (cachedParam.p_lfo2Free->load() <= 0.5f || cachedParam.p_lfo2OneShot->load() > 0.5f))
        globalLfo2FadingOut = true;

    if ((int)cachedParam.p_lfo3Mode->load() == 1
        && (cachedParam.p_lfo3Free->load() <= 0.5f || cachedParam.p_lfo3OneShot->load() > 0.5f))
        globalLfo3FadingOut = true;
}

void MacroSixAudioProcessor::stopNote(int midiNote)
{
    if (midiNote >= 0 && midiNote < 128)
        keyHeld[(size_t)midiNote] = false;

    if (sustainPedal)
    {
        if (midiNote >= 0 && midiNote < 128)
            noteSustained[(size_t)midiNote] = true;

        return;
    }

    maybeTriggerGlobalLfoFadeOut();
    releaseVoicesForNote(midiNote);
}

void MacroSixAudioProcessor::releaseVoicesForNote(int midiNote, int32_t clapNoteId)
{
    for (auto& v : voices)
    {
#if defined(KLANG_CLAP_PROTOTYPE) && KLANG_CLAP_PROTOTYPE
        if (clapNoteId >= 0)
        {
            if (v.stealing && v.pendingClapNoteId == clapNoteId)
                v.pendingNote = -1;

            if (v.clapNoteId != clapNoteId)
                continue;
        }
        else
#endif
        {
            if (v.stealing && v.pendingNote == midiNote)
                v.pendingNote = -1;
        }

        if (v.active && (clapNoteId >= 0 || v.note == midiNote))
        {
            v.env.noteOff();
            v.filterEnv.noteOff();
            v.auxEnv.noteOff();

            if ((cachedParam.p_lfoFree->load() <= 0.5f || cachedParam.p_lfoOneShot->load() > 0.5f))
                v.lfoFadingOut = true;

            if ((cachedParam.p_lfo2Free->load() <= 0.5f || cachedParam.p_lfo2OneShot->load() > 0.5f))
                v.lfo2FadingOut = true;

            if ((cachedParam.p_lfo3Free->load() <= 0.5f || cachedParam.p_lfo3OneShot->load() > 0.5f))
                v.lfo3FadingOut = true;
        }
    }

    maybeTriggerGlobalLfoFadeOut();
}

void MacroSixAudioProcessor::releaseSustainedNotes()
{
    for (int note = 0; note < 128; ++note)
    {
        if (noteSustained[(size_t)note] && !keyHeld[(size_t)note])
        {
            releaseVoicesForNote(note);
            noteSustained[(size_t)note] = false;
        }
    }

    maybeTriggerGlobalLfoFadeOut();
}

int MacroSixAudioProcessor::availableSamples(const Voice& v) const
{
    return (v.writeIndex - v.readIndex + kRingSize) % kRingSize;
}

OscillatorEngine& MacroSixAudioProcessor::engineFor(Voice& v)
{
    return v.family == OscFamily::Braids ? static_cast<OscillatorEngine&>(v.braids)
                                         : static_cast<OscillatorEngine&>(v.plaits);
}

OscParameters MacroSixAudioProcessor::parametersFor(const Voice& v)
{
    OscParameters parameters;
    parameters.pitchSemis = v.plaitsNote;
    parameters.timbre = v.timbreValue;
    parameters.color = v.colorValue;
    parameters.harmonics = v.harmonicsValue;
    parameters.morph = v.morphValue;
    parameters.gate = v.plaitsGate;
    parameters.fmSignal = v.plaitsFmSignalValue;
    parameters.decay = v.plaitsDecayValue;
    parameters.lpgColour = v.plaitsLpgColourValue;
    parameters.level = v.plaitsLevelValue;
    parameters.fmAmount = v.plaitsFmAmountValue;
    parameters.timbreAmount = v.plaitsTimbreAmountValue;
    parameters.morphAmount = v.plaitsMorphAmountValue;
    parameters.internalDetuneCents = v.internalDetuneCents;
    parameters.internalPanSpread = v.internalPanSpread;
    parameters.panCenter = v.panCenter;
    parameters.auxOscLevel = v.plaitsAuxOscLevelValue;
    return parameters;
}

void MacroSixAudioProcessor::configureVoiceEngine(Voice& v, OscTrigger triggerMode)
{
    const int currentShape = modelcatalog::clampIndex(
        (int)cachedParam.p_shape->load());

    const OscFamily target = modelcatalog::familyOf(currentShape);
    const bool familyChanged = target != v.family;

    v.shape = currentShape;
    v.family = target;
    v.pendingFamily = target;
    v.familySwitchPending = false;
    v.familyFadingOut = false;
    v.familyGain = 1.0f;

    auto& engine = engineFor(v);

    if (familyChanged)
        engine.reset();

    engine.setModel(modelcatalog::familyIndex(currentShape));
    engine.setParameters(parametersFor(v));
    engine.trigger(triggerMode);
    v.ratio = engine.sampleRate() / currentSampleRate;
}

void MacroSixAudioProcessor::switchVoiceFamily(Voice& v, int fillSamples)
{
    v.family = v.pendingFamily;

    auto& engine = engineFor(v);
    engine.reset();
    engine.setModel(modelcatalog::familyIndex(v.shape));
    engine.setParameters(parametersFor(v));
    engine.trigger(OscTrigger::Fresh);
    v.ratio = engine.sampleRate() / currentSampleRate;

    v.writeIndex = 0;
    v.readIndex = 0;
    v.frac = 0.0;

    const int needed = juce::jmin(
        kRingSize - engine.blockSize() - 2,
        (int)std::ceil((double)fillSamples
                       * (engine.sampleRate() / currentSampleRate)) + 2);

    while (availableSamples(v) < needed)
        renderEngineBlock(v);
}

void MacroSixAudioProcessor::renderEngineBlock(Voice& v)
{
    auto& engine = engineFor(v);

    if (v.plaitsModTriggerPending)
    {
        engine.trigger(OscTrigger::Mod);
        v.plaitsModTriggerPending = false;
    }

    const int blockSamples = engine.blockSize();
    std::array<float, 32> blockLeft;
    std::array<float, 32> blockRight;
    engine.renderBlockStereo(blockLeft.data(), blockRight.data());

    const int write = v.writeIndex;
    auto writeRing = [&](float* ring, const float* src)
    {
        if (write + blockSamples <= kRingSize)
        {
            std::memcpy(ring + write, src,
                        sizeof(float) * (size_t)blockSamples);
        }
        else
        {
            const int first = kRingSize - write;
            std::memcpy(ring + write, src,
                        sizeof(float) * (size_t)first);
            std::memcpy(ring, src + first,
                        sizeof(float) * (size_t)(blockSamples - first));
        }
    };

    writeRing(v.ring.get(), blockLeft.data());
    writeRing(v.ringRight.get(), blockRight.data());
    v.writeIndex = (write + blockSamples) & (kRingSize - 1);
}
float MacroSixAudioProcessor::readResampled(Voice& v)
{
    // Fast paths for exact integer engine-to-host ratios. At 48 kHz the
    // Braids engine runs at exactly 96 kHz (ratio 2), so frac stays 0 and
    // every second ring sample is emitted. Skipping the neighbour load,
    // interpolation and wrap loop saves a noticeable amount of per-sample
    // work for polyphonic Braids patches.
    if (v.ratio == 2.0)
    {
        const float out = v.ring[v.readIndex];
        v.readIndex += 2;

        if (v.readIndex >= kRingSize)
            v.readIndex -= kRingSize;

        return out;
    }

    if (v.ratio == 1.0)
    {
        const float out = v.ring[v.readIndex];

        if (++v.readIndex >= kRingSize)
            v.readIndex = 0;

        return out;
    }

    const float a = v.ring[v.readIndex];
    const float b = v.ring[(v.readIndex + 1) % kRingSize];
    const float out = a + (b - a) * (float)v.frac;

    v.frac += v.ratio;
    while (v.frac >= 1.0)
    {
        v.frac -= 1.0;
        v.readIndex = (v.readIndex + 1) % kRingSize;
    }

    return out;
}

void MacroSixAudioProcessor::readResampledStereo(Voice& v, float& left,
                                                 float& right)
{
    if (v.ratio == 2.0)
    {
        left = v.ring[v.readIndex];
        right = v.ringRight[v.readIndex];
        v.readIndex += 2;

        if (v.readIndex >= kRingSize)
            v.readIndex -= kRingSize;

        return;
    }

    if (v.ratio == 1.0)
    {
        left = v.ring[v.readIndex];
        right = v.ringRight[v.readIndex];

        if (++v.readIndex >= kRingSize)
            v.readIndex = 0;

        return;
    }

    const int nextIndex = (v.readIndex + 1) % kRingSize;
    const float aL = v.ring[v.readIndex];
    const float bL = v.ring[nextIndex];
    const float aR = v.ringRight[v.readIndex];
    const float bR = v.ringRight[nextIndex];
    const float frac = (float)v.frac;
    left = aL + (bL - aL) * frac;
    right = aR + (bR - aR) * frac;

    v.frac += v.ratio;
    while (v.frac >= 1.0)
    {
        v.frac -= 1.0;
        v.readIndex = (v.readIndex + 1) % kRingSize;
    }
}

void MacroSixAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer,
                                          juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;

    const int numSamples = buffer.getNumSamples();
    const int numChannels = buffer.getNumChannels();

    for (int ch = 0; ch < numChannels; ++ch)
        buffer.clear(ch, 0, numSamples);

    if (numSamples <= 0 || numChannels == 0)
        return;

    // Merge MIDI injected through the MCP tools (note_on/note_off/all_notes_off).
    {
        const juce::ScopedTryLock lock(mcpMidiLock);

        if (lock.isLocked() && ! mcpPendingMidi.isEmpty())
        {
            for (const auto metadata : mcpPendingMidi)
                midi.addEvent(metadata.getMessage(),
                              juce::jlimit(0, numSamples - 1,
                                           metadata.samplePosition));

            mcpPendingMidi.clear();
        }
    }

    const bool filterSpectrumActive =
        filterSpectrumConsumerActive.load(std::memory_order_relaxed);

    if (filterSpectrumActive != filterSpectrumWasActiveAudio)
    {
        filterSpectrumWasActiveAudio = filterSpectrumActive;
        filterSpectrumPeak.store(0.0f, std::memory_order_relaxed);
    }

    constexpr int maxVoices = kMaxVoices;
    const float spreadBase = juce::jlimit(
        0.0f, 1.0f, cachedParam.p_spread->load());
    const float gainDb =
        modulatedParamActual("gain", cachedParam.p_gain->load());
    const float gain = juce::Decibels::decibelsToGain(gainDb);

    const int shape = modelcatalog::clampIndex(
        (int)cachedParam.p_shape->load());
    const float harmonics =
        (cachedParam.p_harmonics->load() + 1.0f) * 0.5f;
    const float timbre =
        (cachedParam.p_timbre->load() + 1.0f) * 0.5f;
    const float color =
        juce::jlimit(0.0f, 1.0f, cachedParam.p_color->load());
    const float morph =
        (cachedParam.p_morph->load() + 1.0f) * 0.5f;

    const float ampVolumeBase = juce::jlimit(
        0.0f, 2.0f,
        cachedParam.p_ampVolume != nullptr
            ? cachedParam.p_ampVolume->load()
            : 1.0f);
    // Multi / direct parameter modulation of Amp Volume applies to the
    // per-voice amp base (the mod-matrix Amp/Volume destination is added per
    // voice below).
    const float ampVolumeBaseActual = juce::jlimit(
        0.0f, 2.0f, modulatedParamActual("ampVolume", ampVolumeBase));
    const float panBase = juce::jlimit(-1.0f, 1.0f,
        cachedParam.p_pan != nullptr ? cachedParam.p_pan->load() : 0.0f);
    const float oscFmBase = juce::jlimit(-100.0f, 100.0f,
        cachedParam.p_oscFm != nullptr ? cachedParam.p_oscFm->load() : 0.0f) / 100.0f;
    const float oscTriggerBase = juce::jlimit(0.0f, 1.0f,
        cachedParam.p_oscTriggerGate != nullptr ? cachedParam.p_oscTriggerGate->load() : 0.0f);
    const float envAmpStrengthBase = juce::jlimit(-1.0f, 1.0f,
        cachedParam.p_envAmpStrength != nullptr ? cachedParam.p_envAmpStrength->load() : 0.0f);
    const float envFilterStrengthBase = juce::jlimit(-1.0f, 1.0f,
        cachedParam.p_envFilterStrength != nullptr ? cachedParam.p_envFilterStrength->load() : 0.0f);
    const float envAuxStrengthBase = juce::jlimit(-1.0f, 1.0f,
        cachedParam.p_envAuxStrength != nullptr ? cachedParam.p_envAuxStrength->load() : 0.0f);
    const float envAmpTrigBase = juce::jlimit(0.0f, 1.0f,
        cachedParam.p_envAmpTrig != nullptr ? cachedParam.p_envAmpTrig->load() : 0.0f);
    const float envFilterTrigBase = juce::jlimit(0.0f, 1.0f,
        cachedParam.p_envFilterTrig != nullptr ? cachedParam.p_envFilterTrig->load() : 0.0f);
    const float envAuxTrigBase = juce::jlimit(0.0f, 1.0f,
        cachedParam.p_envAuxTrig != nullptr ? cachedParam.p_envAuxTrig->load() : 0.0f);
    const float seqNotesBase = juce::jlimit(-1.0f, 1.0f,
        cachedParam.p_seqNotes != nullptr ? cachedParam.p_seqNotes->load() : 0.0f);
    const float seqPitchBase = juce::jlimit(-1.0f, 1.0f,
        cachedParam.p_seqPitch != nullptr ? cachedParam.p_seqPitch->load() : 0.0f);
    const float plaitsDecayBase = juce::jlimit(0.0f, 1.0f,
        cachedParam.p_plaitsDecay != nullptr ? cachedParam.p_plaitsDecay->load() : 0.5f);
    const float plaitsLpgColourBase = juce::jlimit(0.0f, 1.0f,
        cachedParam.p_plaitsLpgColour != nullptr ? cachedParam.p_plaitsLpgColour->load() : 1.0f);
    const float plaitsLevelBase = juce::jlimit(0.0f, 1.0f,
        cachedParam.p_plaitsLevel != nullptr ? cachedParam.p_plaitsLevel->load() : 1.0f);
    const float plaitsFmAmountBase = juce::jlimit(-1.0f, 1.0f,
        cachedParam.p_plaitsFmAmount != nullptr ? cachedParam.p_plaitsFmAmount->load() : 0.0f);
    const float plaitsTimbreAmountBase = juce::jlimit(-1.0f, 1.0f,
        cachedParam.p_plaitsTimbreAmount != nullptr ? cachedParam.p_plaitsTimbreAmount->load() : 0.0f);
    const float plaitsMorphAmountBase = juce::jlimit(-1.0f, 1.0f,
        cachedParam.p_plaitsMorphAmount != nullptr ? cachedParam.p_plaitsMorphAmount->load() : 0.0f);

    const float cutoffHz = cachedParam.p_cutoff->load();
#if defined(KLANG_CLAP_PROTOTYPE) && KLANG_CLAP_PROTOTYPE
    auto* clapCutoffParam = cachedCutoffParam;
    const float clapCutoffBaseNorm =
        clapCutoffParam != nullptr ? clapCutoffParam->convertTo0to1(cutoffHz) : 0.0f;
#endif
    const float resonance = cachedParam.p_resonance->load();
    const float drive =
        juce::jlimit(0.0f, 100.0f, cachedParam.p_drive->load())
        / 100.0f;
    const float driveGain = juce::Decibels::decibelsToGain(drive * 18.0f);
    const float noiseLevel =
        juce::jlimit(0.0f, 1.0f, cachedParam.p_noiseLevel->load());
    const float noiseFilter =
        juce::jlimit(0.0f, 1.0f, cachedParam.p_noiseTilt->load());
    const int noiseColor =
        juce::jlimit(0, 2, (int) cachedParam.p_noiseColor->load());
    const int noiseFilterMode =
        juce::jlimit(0, 2, (int) cachedParam.p_noiseFilterMode->load());

    // Per-sample noise generator for the selected colour and filter shape.
    // White + LP runs the legacy two-pole path bit-exactly (the default and
    // all existing presets stay unchanged). Pink uses the economy Kellet
    // filter, brown a leaky integrator with DC blocker; BP/HP use a TPT SVF
    // with the same cutoff table as the lowpass.
    const auto processNoiseSample = [noiseColor, noiseFilterMode](
        Voice& v, float coeff, float a1, float a2, float a3) noexcept -> float
    {
        constexpr float pinkGain = 0.3338f;
        constexpr float brownGain = 10.3f;
        constexpr float svfK = 1.41421356237f;

        const float white = nextNoiseSample(v.noiseRng);
        float colored = white;

        if (noiseColor == 1)
        {
            v.pink0 = 0.99765f * v.pink0 + white * 0.0990460f;
            v.pink1 = 0.96300f * v.pink1 + white * 0.2965164f;
            v.pink2 = 0.57000f * v.pink2 + white * 1.0526913f;
            colored = (v.pink0 + v.pink1 + v.pink2 + white * 0.1848f)
                      * pinkGain;
        }
        else if (noiseColor == 2)
        {
            v.noiseBrown = (v.noiseBrown + 0.02f * white) / 1.02f;
            v.noiseBrownDc += 0.001f * (v.noiseBrown - v.noiseBrownDc);
            colored = (v.noiseBrown - v.noiseBrownDc) * brownGain;
        }

        // Legacy two-pole lowpass; also kept warm in BP/HP so switching
        // back to LP does not step from a stale state.
        float lpOut = colored;

        if (coeff < 0.9999f)
        {
            v.noiseLp += coeff * (colored - v.noiseLp);
            v.noiseLp2 += coeff * (v.noiseLp - v.noiseLp2);
            lpOut = v.noiseLp2;
        }
        else
        {
            v.noiseLp = colored;
            v.noiseLp2 = colored;
        }

        if (noiseFilterMode == 0)
            return lpOut;

        const float v3 = colored - v.noiseSvfIc2;
        const float v1 = a1 * v.noiseSvfIc1 + a2 * v3;
        const float v2 = v.noiseSvfIc2 + a2 * v.noiseSvfIc1 + a3 * v3;
        v.noiseSvfIc1 = 2.0f * v1 - v.noiseSvfIc1;
        v.noiseSvfIc2 = 2.0f * v2 - v.noiseSvfIc2;

        if (noiseFilterMode == 1)
            return v1 * svfK;

        return colored - svfK * v1 - v2;
    };

    const float auxOscLevelBase =
        juce::jlimit(0.0f, 1.0f,
            cachedParam.p_auxOscLevel != nullptr
                ? cachedParam.p_auxOscLevel->load() : 0.0f);
    const float oscTrimBase =
        cachedParam.p_oscTrim != nullptr ? cachedParam.p_oscTrim->load()
                                         : 0.0f;
    const float oscTrimDb = juce::jlimit(
        -12.0f, 12.0f, modulatedParamActual("oscTrim", oscTrimBase));
    const float oscTrimGain = juce::Decibels::decibelsToGain(oscTrimDb);
    const int filterType =
        juce::jlimit(0, 15, (int)cachedParam.p_filterType->load());

    sst::filters::FilterType currentFilterType = sst::filters::fut_k35_lp;
    int filterSubtype = 0;

    switch (filterType)
    {
    case 1:
    {
        currentFilterType = sst::filters::fut_vintageladder;
        static constexpr int ladderOrder[6] = { 1, 3, 5, 0, 2, 4 };
        const int uiIndex = juce::jlimit(
            0, 5, (int)cachedParam.p_ladderSubtype->load());
        filterSubtype = ladderOrder[uiIndex];
        break;
    }
    case 2:
        currentFilterType = sst::filters::fut_obxd_2pole_lp;
        filterSubtype = juce::jlimit(
            0, 1, (int)cachedParam.p_obxd2Subtype->load());
        break;
    case 3:
        currentFilterType = sst::filters::fut_obxd_4pole;
        filterSubtype = juce::jlimit(
            0, 4, (int)cachedParam.p_obxd4Subtype->load());
        break;
    case 4:
        currentFilterType = sst::filters::fut_diode;
        filterSubtype = juce::jlimit(
            0, 3, (int)cachedParam.p_diodeSubtype->load());
        break;
    case 5:
        currentFilterType = sst::filters::fut_k35_hp;
        filterSubtype = juce::jlimit(
            0, 4, (int)cachedParam.p_filterSubtype->load());
        break;
    case 6:
        currentFilterType = sst::filters::fut_obxd_2pole_hp;
        filterSubtype = juce::jlimit(
            0, 1, (int)cachedParam.p_obxd2Subtype->load());
        break;
    case 7:
        currentFilterType = sst::filters::fut_obxd_2pole_bp;
        filterSubtype = juce::jlimit(
            0, 1, (int)cachedParam.p_obxd2Subtype->load());
        break;
    case 8:
        currentFilterType = sst::filters::fut_obxd_2pole_n;
        filterSubtype = juce::jlimit(
            0, 1, (int)cachedParam.p_obxd2Subtype->load());
        break;
    case 9:
        currentFilterType = sst::filters::fut_obxd_xpander;
        filterSubtype = juce::jlimit(
            0, 14, (int)cachedParam.p_xpanderSubtype->load());
        break;
    case 10:
        currentFilterType = sst::filters::fut_cytomic_cascade_lp;
        filterSubtype = juce::jlimit(
            0, 3, (int)cachedParam.p_cascadeLpSubtype->load());
        break;
    case 11:
        currentFilterType = sst::filters::fut_cytomic_cascade_hp;
        filterSubtype = juce::jlimit(
            0, 1, (int)cachedParam.p_cascadeSubtype->load());
        break;
    case 12:
        currentFilterType = sst::filters::fut_cytomic_cascade_bp;
        filterSubtype = juce::jlimit(
            0, 1, (int)cachedParam.p_cascadeSubtype->load());
        break;
    case 13:
        currentFilterType = sst::filters::fut_cytomic_cascade_n;
        filterSubtype = juce::jlimit(
            0, 1, (int)cachedParam.p_cascadeSubtype->load());
        break;
    case 14:
        currentFilterType = sst::filters::fut_cytomic_cascade_pk;
        filterSubtype = juce::jlimit(
            0, 1, (int)cachedParam.p_cascadeSubtype->load());
        break;
    case 15:
        currentFilterType = sst::filters::fut_cytomic_cascade_ap;
        filterSubtype = juce::jlimit(
            0, 1, (int)cachedParam.p_cascadeSubtype->load());
        break;
    default:
        currentFilterType = sst::filters::fut_k35_lp;
        filterSubtype = juce::jlimit(
            0, 4, (int)cachedParam.p_filterSubtype->load());
        break;
    }

    const auto filterSubType = (sst::filters::FilterSubType)filterSubtype;

    // HP/BP OB-Xd: map the whole knob to a lower, compressed frequency range
    // so the useful part of the control spreads across the full travel.
    float effectiveCutoffHz = cutoffHz;

    if (filterType == 6 || filterType == 7)
    {
        if (cachedCutoffParam != nullptr)
        {
            const float norm = cachedCutoffParam->convertTo0to1(cutoffHz);
            // 20 Hz … 2 kHz, centre ≈ 500 Hz so negative envelope amounts
            // still have useful low-frequency headroom.
            effectiveCutoffHz = 20.0f + 1980.0f * std::pow(norm, 2.044f);
        }
    }

    const float keytrack = modulatedParamActual(
        "keytrack", cachedParam.p_keytrack->load());
    const float filterEnvAmount = modulatedParamActual(
        "filterEnvAmount", cachedParam.p_filterEnvAmount->load());
    const float velocityToCutoff = modulatedParamActual(
        "velocityToCutoff", cachedParam.p_velocityToCutoff->load());
    const float velocityToAmp = modulatedParamActual(
        "velocityToAmp", cachedParam.p_velocityToAmp->load());
    const float detuneCents =
        juce::jlimit(0.0f, 100.0f, cachedParam.p_detune->load());

    const int voiceCount = juce::jlimit(
        1, kMaxVoices,
        (int) std::lround(modulatedParamActual(
            "voiceCount", cachedParam.p_voiceCount->load())));

    if (voiceCount != lastVoiceCount)
    {
        if (voiceCount < lastVoiceCount)
        {
            // Let voices above the new limit release naturally.
            for (int i = voiceCount; i < kMaxVoices; ++i)
            {
                auto& v = voices[i];
                v.pendingNote = -1;

                if (v.active)
                {
                    v.env.noteOff();
                    v.filterEnv.noteOff();
                    v.auxEnv.noteOff();
                }
            }
        }

        if (nextVoice >= voiceCount)
            nextVoice = 0;

        lastVoiceCount = voiceCount;
    }

    if (lastFilterType != filterType)
    {
        for (auto& v : voices)
        {
            resetFilter(v);
            v.filterSmoothInitialized = false;
        }

        lastFilterType = filterType;
        resetParaphonicFilter();
    }

    const bool paraphonic =
        (int)cachedParam.p_filterMode->load() == 1;

    if ((lastFilterMode == 1) != paraphonic)
    {
        resetParaphonicFilter();
        lastFilterMode = paraphonic ? 1 : 0;
    }

    const float fA = cachedParam.p_filterAttack->load();
    const float fD = cachedParam.p_filterDecay->load();
    const float fS = cachedParam.p_filterSustain->load() / 100.0f;
    const float fR = cachedParam.p_filterRelease->load();

    const float aA = cachedParam.p_ampAttack->load();
    const float aD = cachedParam.p_ampDecay->load();
    const float aS = cachedParam.p_ampSustain->load() / 100.0f;
    const float aR = cachedParam.p_ampRelease->load();

    const float xA = cachedParam.p_auxAttack->load();
    const float xD = cachedParam.p_auxDecay->load();
    const float xS = cachedParam.p_auxSustain->load() / 100.0f;
    const float xR = cachedParam.p_auxRelease->load();

#if defined(KLANG_CLAP_PROTOTYPE) && KLANG_CLAP_PROTOTYPE
    // Immutable ranges cached in cacheParameterPointers(); the per-block
    // lookups would otherwise run ten string-table searches (and the CLAP
    // wrapper can call processBlock in 64-sample sub-blocks).
    const auto& clapFilterAttackRange = this->clapFilterAttackRange;
    const auto& clapFilterDecayRange = this->clapFilterDecayRange;
    const auto& clapFilterReleaseRange = this->clapFilterReleaseRange;
    const auto& clapAmpAttackRange = this->clapAmpAttackRange;
    const auto& clapAmpDecayRange = this->clapAmpDecayRange;
    const auto& clapAmpReleaseRange = this->clapAmpReleaseRange;
    const auto& clapAuxAttackRange = this->clapAuxAttackRange;
    const auto& clapAuxDecayRange = this->clapAuxDecayRange;
    const auto& clapAuxReleaseRange = this->clapAuxReleaseRange;
    const auto& clapTuningRange = this->clapTuningRange;
    const float clapTuningWidth = clapTuningRange.end - clapTuningRange.start;
#endif

    // Map the visible choice (Linear / Curve Up / Curve Down) to Surge's
    // internal shape values (1 / 0 / 2).
    const auto curveShape = [](int choice) noexcept
    {
        return choice == 1 ? 0 : (choice == 2 ? 2 : 1);
    };
    const int filterAttackCurve = curveShape(
        (int)cachedParam.p_filterAttackCurve->load());
    const int filterDecayCurve = curveShape(
        (int)cachedParam.p_filterDecayCurve->load());
    const int filterReleaseCurve = curveShape(
        (int)cachedParam.p_filterReleaseCurve->load());
    const int ampAttackCurve = curveShape(
        (int)cachedParam.p_ampAttackCurve->load());
    const int ampDecayCurve = curveShape(
        (int)cachedParam.p_ampDecayCurve->load());
    const int ampReleaseCurve = curveShape(
        (int)cachedParam.p_ampReleaseCurve->load());
    const int auxAttackCurve = curveShape(
        (int)cachedParam.p_auxAttackCurve->load());
    const int auxDecayCurve = curveShape(
        (int)cachedParam.p_auxDecayCurve->load());
    const int auxReleaseCurve = curveShape(
        (int)cachedParam.p_auxReleaseCurve->load());

    const int lfoShape =
        juce::jlimit(0, 7, (int)cachedParam.p_lfoShape->load());
    const float lfoCurve =
        juce::jlimit(-1.0f, 1.0f, cachedParam.p_lfoCurve->load());
    const float lfoRound =
        juce::jlimit(0.0f, 1.0f, cachedParam.p_lfoRound->load());
    const bool sampleHoldLfo = lfoShape == 5;
    const bool smoothRandomLfo = lfoShape == 6;
    const float lfoRate = cachedParam.p_lfoRate->load();
    const float lfoFade = cachedParam.p_lfoFade->load();
    const float lfoFadeOut = cachedParam.p_lfoFadeOut->load();
    const float lfoAmount = modulatedParamActual(
        "lfoAmount", cachedParam.p_lfoAmount->load());
    const float lfoToAmp = modulatedParamActual(
        "lfoToAmp", cachedParam.p_lfoToAmp->load());
    const bool lfoFree = cachedParam.p_lfoFree->load() > 0.5f
                         && cachedParam.p_lfoOneShot->load() <= 0.5f;
    const bool lfoOneShot = cachedParam.p_lfoOneShot->load() > 0.5f;
    // Free only changes how the phase runs; Mono/Poly stays independent, so
    // Free in Poly mode keeps the per-voice LFOs.
    const bool lfoMono =
        (int)cachedParam.p_lfoMode->load() == 1;
    if (lfoFree != lastLfoFreeState)
    {
        // Toggle Free on or off while notes are held: shift every voice
        // immediately so the poly LFOs are spread right away (and restored
        // cleanly when Free is switched off again).
        const double direction = lfoFree ? 1.0 : -1.0;

        for (int vi = 0; vi < kMaxVoices; ++vi)
        {
            auto& voice = voices[(size_t) vi];
            const double offset = direction * voice.lfoFreeOffset;
            voice.lfoPhase += offset;
            voice.lfoPhase -= std::floor(voice.lfoPhase);
            voice.lfoDiv2.phase += offset;
            voice.lfoDiv2.phase -= std::floor(voice.lfoDiv2.phase);
            voice.lfoDiv4.phase += offset;
            voice.lfoDiv4.phase -= std::floor(voice.lfoDiv4.phase);

            if (lfoFree)
            {
                // Free ignores Delay and fades; release any running fade-in/out
                // immediately for voices that are already held.
                voice.lfoFadeGain = 1.0f;
                voice.lfoOutGain = 1.0f;
                voice.lfoFadingOut = false;
                voice.lfoDelayRemaining = 0.0f;
            }
        }

        lastLfoFreeState = lfoFree;
    }
    const int lfo2Shape =
        juce::jlimit(0, 7, (int)cachedParam.p_lfo2Shape->load());
    const float lfo2Curve =
        juce::jlimit(-1.0f, 1.0f, cachedParam.p_lfo2Curve->load());
    const float lfo2Round =
        juce::jlimit(0.0f, 1.0f, cachedParam.p_lfo2Round->load());
    const bool sampleHoldLfo2 = lfo2Shape == 5;
    const bool smoothRandomLfo2 = lfo2Shape == 6;
    const float lfo2Rate = cachedParam.p_lfo2Rate->load();
    const float lfo2Fade = cachedParam.p_lfo2Fade->load();
    const float lfo2FadeOut = cachedParam.p_lfo2FadeOut->load();
    const float lfo2Amount = cachedParam.p_lfo2Amount->load();
    const float lfo2ToAmp = cachedParam.p_lfo2ToAmp->load();

    const int lfo3Shape =
        juce::jlimit(0, 7, (int)cachedParam.p_lfo3Shape->load());
    const float lfo3Curve =
        juce::jlimit(-1.0f, 1.0f, cachedParam.p_lfo3Curve->load());
    const float lfo3Round =
        juce::jlimit(0.0f, 1.0f, cachedParam.p_lfo3Round->load());
    const bool sampleHoldLfo3 = lfo3Shape == 5;
    const bool smoothRandomLfo3 = lfo3Shape == 6;

    // Lock-free MSEG snapshots for this block (one copy per LFO, reused by the
    // per-voice chunk evaluator and the global LFO code below).
    klang::mseg::Curve msegCurve1, msegCurve2, msegCurve3;
    msegStores[0].snapshot(msegCurve1);
    msegStores[1].snapshot(msegCurve2);
    msegStores[2].snapshot(msegCurve3);
    const float lfo3Rate = cachedParam.p_lfo3Rate->load();
    const float lfo3Fade = cachedParam.p_lfo3Fade->load();
    const float lfo3FadeOut = cachedParam.p_lfo3FadeOut->load();
    const float lfo3Amount = cachedParam.p_lfo3Amount->load();
    const float lfo3ToAmp = cachedParam.p_lfo3ToAmp->load();

    // Amount 100 % moves a destination by its full normalised range, so the
    // LFO rate needs the parameter range to map the modulation correctly.
    // The ranges are immutable and cached in cacheParameterPointers().
    // The modulation base is normalised from the effective (possibly synced)
    // rate below, so 0 % keeps the current rate for synced LFOs as well.
    const bool lfo2Free = cachedParam.p_lfo2Free->load() > 0.5f
                          && cachedParam.p_lfo2OneShot->load() <= 0.5f;
    const bool lfo2OneShot = cachedParam.p_lfo2OneShot->load() > 0.5f;
    const bool lfo2Mono =
        (int)cachedParam.p_lfo2Mode->load() == 1;
    const bool lfo3Free = cachedParam.p_lfo3Free->load() > 0.5f
                          && cachedParam.p_lfo3OneShot->load() <= 0.5f;
    const bool lfo3OneShot = cachedParam.p_lfo3OneShot->load() > 0.5f;
    const bool lfo3Mono =
        (int)cachedParam.p_lfo3Mode->load() == 1;
    if (lfo2Free != lastLfo2FreeState)
    {
        const double direction = lfo2Free ? 1.0 : -1.0;

        for (int vi = 0; vi < kMaxVoices; ++vi)
        {
            auto& voice = voices[(size_t) vi];
            const double offset = direction * voice.lfo2FreeOffset;
            voice.lfo2Phase += offset;
            voice.lfo2Phase -= std::floor(voice.lfo2Phase);
            voice.lfo2Div2.phase += offset;
            voice.lfo2Div2.phase -= std::floor(voice.lfo2Div2.phase);
            voice.lfo2Div4.phase += offset;
            voice.lfo2Div4.phase -= std::floor(voice.lfo2Div4.phase);

            if (lfo2Free)
            {
                voice.lfo2FadeGain = 1.0f;
                voice.lfo2OutGain = 1.0f;
                voice.lfo2FadingOut = false;
                voice.lfo2DelayRemaining = 0.0f;
            }
        }

        lastLfo2FreeState = lfo2Free;
    }
    if (lfo3Free != lastLfo3FreeState)
    {
        const double direction = lfo3Free ? 1.0 : -1.0;

        for (int vi = 0; vi < kMaxVoices; ++vi)
        {
            auto& voice = voices[(size_t) vi];
            const double offset = direction * voice.lfo3FreeOffset;
            voice.lfo3Phase += offset;
            voice.lfo3Phase -= std::floor(voice.lfo3Phase);
            voice.lfo3Div2.phase += offset;
            voice.lfo3Div2.phase -= std::floor(voice.lfo3Div2.phase);
            voice.lfo3Div4.phase += offset;
            voice.lfo3Div4.phase -= std::floor(voice.lfo3Div4.phase);

            if (lfo3Free)
            {
                voice.lfo3FadeGain = 1.0f;
                voice.lfo3OutGain = 1.0f;
                voice.lfo3FadingOut = false;
                voice.lfo3DelayRemaining = 0.0f;
            }
        }

        lastLfo3FreeState = lfo3Free;
    }

    // Free-running means "always audible": cancel a fade-out or delay that was
    // started while the LFO still followed notes (e.g. the user releases a
    // note and then enables Free). Without this the LFO would stay muted at
    // output gain 0 and look frozen.
    if (lfoFree)
    {
        globalLfoFadingOut = false;
        globalLfoFadeGain = 1.0f;
        globalLfoOutGain = 1.0f;
        globalLfoDelayRemaining = 0.0f;
    }

    if (lfo2Free)
    {
        globalLfo2FadingOut = false;
        globalLfo2FadeGain = 1.0f;
        globalLfo2OutGain = 1.0f;
        globalLfo2DelayRemaining = 0.0f;
    }

    if (lfo3Free)
    {
        globalLfo3FadingOut = false;
        globalLfo3FadeGain = 1.0f;
        globalLfo3OutGain = 1.0f;
        globalLfo3DelayRemaining = 0.0f;
    }
    const int envMode =
        (int)cachedParam.p_envMode->load();
    const int ampEnvMode =
        (int)cachedParam.p_ampEnvMode->load();
    const int auxEnvMode =
        (int)cachedParam.p_auxEnvMode->load();
    const bool digitalEnv = (envMode & 1) != 0;
    const bool slowEnv = envMode >= 2;
    const bool ampDigitalEnv = (ampEnvMode & 1) != 0;
    const bool ampSlowEnv = ampEnvMode >= 2;
    const bool auxDigitalEnv = (auxEnvMode & 1) != 0;
    const bool auxSlowEnv = auxEnvMode >= 2;
    const bool scopePost = (bool)cachedParam.p_scopePost->load();
    const bool scopeLfoOn =
        cachedParam.p_scopeLfo->load() > 0.5f;
    const int scopeLfoMode = scopeLfoOn ? scopeLfoIndex.load() : 0;

    // A different scope source starts with an empty history, so the display
    // never shows samples that were recorded for the previous mode/LFO.
    if (scopeLfoMode != scopeRecordedSource.load(std::memory_order_relaxed))
    {
        scopeRecordedSource.store(scopeLfoMode, std::memory_order_relaxed);
        resetScopeHistory();
    }
    const float tuningOctaves =
        cachedParam.p_tuning->load();
    const float fineTuningCents =
        cachedParam.p_fineTuning->load();
    const float bendRangeSemitones = juce::jlimit(
        0.0f, 12.0f, cachedParam.p_bendRange->load());

    // Compact per-block plan for the enabled matrix slots. Destination,
    // amount and source are constant across all voices/chunks of this block,
    // so the per-voice loop works on compact entries instead of chasing the
    // physical slot index through four arrays on every iteration.
    struct ModSlotPlan
    {
        int source = 0;
        int dest = 0;
        int physical = 0;
        int sourceIndex = 0;
        float amount = 0.0f;
        bool seqNoteDest = false;
    };

    std::array<int, kMultiSlotCount> modSource{};
    std::array<int, kMultiSlotCount> modDest{};
    std::array<float, kMultiSlotCount> modAmount{};
    std::array<bool, kMultiSlotCount> modEnabled{};

    for (int m = 0; m < kMultiSlotCount; ++m)
    {
        modSource[(size_t)m] =
            (int)cachedParam.p_modSource[(size_t)m]->load();
        modDest[(size_t)m] =
            (int)cachedParam.p_modDest[(size_t)m]->load();
        modAmount[(size_t)m] =
            cachedParam.p_modAmount[(size_t)m]->load() / 100.0f;
        modEnabled[(size_t)m] =
            cachedParam.p_modEnabled[(size_t)m]->load() > 0.5f;
    }

    // Input response curves for this block (LIN = exact identity).
    std::array<int, inputcurve::sourceCount> inputCurveShapes{};
    std::array<float, inputcurve::sourceCount> inputCurveAmounts{};
    std::array<float, inputcurve::sourceCount> inputCurveStretches{};

    for (int s = 0; s < inputcurve::sourceCount; ++s)
    {
        const auto* shapeParam = cachedParam.p_inputCurveShape[(size_t)s];
        const auto* amountParam = cachedParam.p_inputCurveAmount[(size_t)s];
        const auto* stretchParam = cachedParam.p_inputCurveStretch[(size_t)s];
        inputCurveShapes[(size_t)s] =
            shapeParam != nullptr
                ? juce::jlimit(0, inputcurve::kShapeCount - 1,
                               juce::roundToInt(shapeParam->load()))
                : 0;
        inputCurveAmounts[(size_t)s] =
            amountParam != nullptr ? amountParam->load() : 0.0f;
        inputCurveStretches[(size_t)s] =
            stretchParam != nullptr ? stretchParam->load() : 0.0f;
    }

    // Map the alphabetical choice index to the stable internal id.
    for (int m = 0; m < kMultiSlotCount; ++m)
    {
        const int sourceChoice = juce::jlimit(
            0, kModSourceCount - 1, modSource[(size_t)m]);
        const int destChoice = juce::jlimit(
            0, kModDestCount - 1, modDest[(size_t)m]);

        modSource[(size_t)m] = modSourceChoiceIds()[(size_t)sourceChoice];
        modDest[(size_t)m] = modDestChoiceIds()[(size_t)destChoice];
    }

    // SEQ T plays notes when it is routed to Notes or Pitch; its amount sets
    // the pitch range (100 % = ±24 semitones). The sequencer NOTES button
    // enables the same note mode directly at full depth without a matrix slot.
    // On all other destinations SEQ T is a normal modulation source; with
    // None it does nothing.
    constexpr int kNotesDest = 10;
    constexpr int kPitchDest = 12;
    const bool seqDirectNoteMode =
        cachedParam.p_seqNotesMode != nullptr
        && cachedParam.p_seqNotesMode->load() > 0.5f;
    bool seqNoteMode = seqDirectNoteMode;
    float seqNoteDepth = seqDirectNoteMode ? 1.0f : 0.0f;

    for (int m = 0; m < kMultiSlotCount; ++m)
        if (modEnabled[(size_t)m] && modSource[(size_t)m] == 8
            && (modDest[(size_t)m] == kNotesDest
                || modDest[(size_t)m] == kPitchDest))
        {
            seqNoteMode = true;
            seqNoteDepth = juce::jmax(seqNoteDepth, std::abs(modAmount[(size_t)m]));
        }

    seqNoteMode = seqNoteMode && seqNoteDepth > 0.0001f;

    for (auto& live : multiLiveSource)
        live.store(0.0f, std::memory_order_relaxed);

    directMatrixValues.fill(0.0f);
    matrixDestValues.fill(0.0f);
    multiAudioBlockCounter.fetch_add(1, std::memory_order_relaxed);

    // Refresh the audio-thread view of the Multi target lists. Writers hold
    // multiLock only for a small struct copy; if the try-lock fails this block
    // reuses the previous snapshot.
    {
        const juce::SpinLock::ScopedTryLockType multiTryLock(multiLock);

        if (multiTryLock.isLocked())
        {
            multiAudioCache = multiSlots;
            multiTriggerAudio = multiTriggerPlans;
            multiTriggerAudioCount = multiTriggerPlanCount;
        }
    }

    // Compact list of enabled slots so disabled slots cost nothing in the
    // per-voice mod-matrix loops. Multi slots expand into one plan entry per
    // target (same source, own depth).
    std::array<ModSlotPlan, kMaxModPlans> modSlots{};
    int modEnabledCount = 0;
    bool modUsesAmountTargets = false;

    for (int m = 0; m < kMultiSlotCount; ++m)
    {
        if (!modEnabled[(size_t)m] || modSource[(size_t)m] == 0
            || modDest[(size_t)m] == 0)
            continue;

        if (modDest[(size_t)m] == kMultiDestChoiceValue)
        {
            const auto& multi = multiAudioCache[(size_t)m];
            bool addedPlan = false;

            for (int t = 0; t < multi.count
                            && modEnabledCount < kMaxModPlans; ++t)
            {
                const auto& target = multi.targets[(size_t)t];

                if (target.dest <= 0 || target.dest == kMultiDestChoiceValue)
                    continue;

                auto& slot = modSlots[(size_t)modEnabledCount++];
                slot.source = modSource[(size_t)m];
                slot.dest = target.dest;
                slot.physical = m;
                slot.amount = juce::jlimit(-1.0f, 1.0f, target.amount / 100.0f);
                slot.seqNoteDest =
                    slot.source == 8
                    && (slot.dest == kNotesDest || slot.dest == kPitchDest);
                addedPlan = true;

                if (slot.dest >= kModAmountDestFirst
                    && slot.dest <= kModAmountDestLast)
                    modUsesAmountTargets = true;
            }

            // Trigger-only Multi rows still need their source evaluated so
            // the button/toggle threshold logic and live view get a value.
            if (! addedPlan && multi.count > 0
                && modEnabledCount < kMaxModPlans)
            {
                auto& slot = modSlots[(size_t)modEnabledCount++];
                slot.source = modSource[(size_t)m];
                slot.dest = 0;
                slot.physical = m;
                slot.amount = 0.0f;
                slot.seqNoteDest = false;
            }

            continue;
        }

        auto& slot = modSlots[(size_t)modEnabledCount++];
        slot.source = modSource[(size_t)m];
        slot.dest = modDest[(size_t)m];
        slot.physical = m;
        slot.amount = modAmount[(size_t)m];
        slot.seqNoteDest =
            slot.source == 8
            && (slot.dest == kNotesDest || slot.dest == kPitchDest);

        if (slot.dest >= kModAmountDestFirst
            && slot.dest <= kModAmountDestLast)
            modUsesAmountTargets = true;
    }

    // One entry per distinct source used by the enabled slots, so the
    // per-voice loop evaluates each source exactly once even when ten slots
    // share one LFO or envelope.
    std::array<int, kMaxModPlans> modUniqueSources{};
    int modUniqueSourceCount = 0;

    for (int si = 0; si < modEnabledCount; ++si)
    {
        auto& slot = modSlots[(size_t)si];
        int found = -1;

        for (int ui = 0; ui < modUniqueSourceCount; ++ui)
            if (modUniqueSources[(size_t)ui] == slot.source)
            {
                found = ui;
                break;
            }

        if (found < 0)
        {
            found = modUniqueSourceCount;
            modUniqueSources[(size_t)modUniqueSourceCount++] = slot.source;
        }

        slot.sourceIndex = found;
    }

    // Which LFO products are actually consumed by enabled mod-matrix slots.
    // Unused sources still advance their state, but skip waveform evaluation.
    bool modUsesLfo1 = false;
    bool modUsesLfo1Div2 = false;
    bool modUsesLfo1Div4 = false;
    bool modUsesLfo2 = false;
    bool modUsesLfo2Div2 = false;
    bool modUsesLfo2Div4 = false;
    bool modUsesLfo3 = false;
    bool modUsesLfo3Div2 = false;
    bool modUsesLfo3Div4 = false;

    for (int si = 0; si < modEnabledCount; ++si)
    {
        switch (modSlots[(size_t)si].source)
        {
        case 4:  modUsesLfo1 = true; break;
        case 10: modUsesLfo2 = true; break;
        case 12: modUsesLfo1Div2 = true; break;
        case 13: modUsesLfo1Div4 = true; break;
        case 14: modUsesLfo2Div2 = true; break;
        case 15: modUsesLfo2Div4 = true; break;
        case 19: modUsesLfo3 = true; break;
        case 20: modUsesLfo3Div2 = true; break;
        case 21: modUsesLfo3Div4 = true; break;
        default: break;
        }
    }

    bool anyInternalEnvMod = false;
    bool anyInternalEnvTrigMod = false;

    for (int si = 0; si < modEnabledCount; ++si)
    {
        const int dest = modSlots[(size_t)si].dest;

        if (dest >= kEnvDestFirst && dest <= kEnvDestLast)
        {
            anyInternalEnvMod = true;

            if ((dest - kEnvDestFirst) % 5 == 4)
                anyInternalEnvTrigMod = true;
        }
    }

    const bool restoreInternalEnvParams =
        lastInternalEnvModActive && !anyInternalEnvMod;
    lastInternalEnvModActive = anyInternalEnvMod;

    const bool seqSync = cachedParam.p_seqSync->load() > 0.5f;
    bool hostPlaying = true;
    double hostBpm = 120.0;

    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            hostPlaying = pos->getIsPlaying();

            if (auto bpm = pos->getBpm())
                hostBpm = juce::jlimit(20.0, 300.0, *bpm);
        }

    float sequencerRate = cachedParam.p_seqRate->load();

    if (seqSync)
    {
        static constexpr double divisionBeats[15] = {
            512.0, 256.0, 128.0, 64.0, 32.0, 16.0, 8.0, 4.0, 2.0, 1.0,
            0.5, 0.25, 0.125, 0.0625, 0.03125
        };
        const int division = juce::jlimit(
            0, 14, (int)cachedParam.p_seqDivision->load());
        sequencerRate =
            (float)((hostBpm / 60.0) / divisionBeats[division]);
    }

    const bool transportStarted = seqSync && hostPlaying && !lastTransportPlaying;
    lastTransportPlaying = hostPlaying;
    const bool sequencerRunning = !seqSync || hostPlaying;

    // While SEQ T plays notes (routed to Seq/Notes or Seq/Pitch) and the
    // sequencer is running, piano/MIDI note input is captured as the new root
    // pitch of the sequence: it must not also trigger oscillator voices.
    // In sync mode this is active while the transport plays; unsynced the
    // sequencer runs continuously.
    seqMidiRootOnly = seqNoteMode && sequencerRunning;

    if (transportStarted)
    {
        seqPhase = 0.0f;
        seqIndex = 0;
        seqNoteModeActive = false;
        seqPendingNoteValid = false;
        seqValue = seqStepParams[0]->load() / 100.0f;

        if (seqNoteActive && seqNote >= 0)
            releaseVoicesForNote(seqNote);

        seqNoteActive = false;
        seqNote = -1;
    }

    if (!sequencerRunning)
    {
        seqPendingNoteValid = false;
        seqNoteModeActive = false;

        if (seqNoteActive && seqNote >= 0)
            releaseVoicesForNote(seqNote);

        seqNoteActive = false;
        seqNote = -1;
    }

    const bool lfoSynced =
        (int)cachedParam.p_lfoSync->load() == 1 && !lfoFree;
    double effectiveLfoRate = (double)lfoRate;

    if (lfoSynced)
    {
        static constexpr double divisionBeats[15] = {
            512.0, 256.0, 128.0, 64.0, 32.0, 16.0, 8.0, 4.0, 2.0, 1.0,
            0.5, 0.25, 0.125, 0.0625, 0.03125
        };
        const int division =
            juce::jlimit(0, 14,
                         (int)cachedParam.p_lfoDivision->load());
        double bpm = 120.0;

        if (auto* ph = getPlayHead())
            if (auto pos = ph->getPosition())
                if (auto b = pos->getBpm())
                    bpm = juce::jlimit(20.0, 300.0, *b);

        effectiveLfoRate = (bpm / 60.0) / divisionBeats[division];
    }

    const double lfoPhaseInc = effectiveLfoRate / currentSampleRate;
    const float lfoFadeInc = lfoFade > 0.0001f
                                 ? 1.0f / (lfoFade * (float)currentSampleRate)
                                 : 1.0f;
    const float lfoOutInc = lfoFadeOut > 0.0001f
                                ? 1.0f / (lfoFadeOut * (float)currentSampleRate)
                                : 1.0f;

    const bool lfo2Synced =
        (int)cachedParam.p_lfo2Sync->load() == 1 && !lfo2Free;
    double effectiveLfo2Rate = (double)lfo2Rate;

    if (lfo2Synced)
    {
        static constexpr double divisionBeats[15] = {
            512.0, 256.0, 128.0, 64.0, 32.0, 16.0, 8.0, 4.0, 2.0, 1.0,
            0.5, 0.25, 0.125, 0.0625, 0.03125
        };
        const int division =
            juce::jlimit(0, 14,
                         (int)cachedParam.p_lfo2Division->load());
        effectiveLfo2Rate =
            (hostBpm / 60.0) / divisionBeats[division];
    }

    const double lfo2PhaseInc = effectiveLfo2Rate / currentSampleRate;
    const float lfo2FadeInc = lfo2Fade > 0.0001f
                                  ? 1.0f / (lfo2Fade * (float)currentSampleRate)
                                  : 1.0f;
    const float lfo2OutInc = lfo2FadeOut > 0.0001f
                                 ? 1.0f / (lfo2FadeOut * (float)currentSampleRate)
                                 : 1.0f;

    const bool lfo3Synced =
        (int)cachedParam.p_lfo3Sync->load() == 1 && !lfo3Free;
    double effectiveLfo3Rate = (double)lfo3Rate;

    if (lfo3Synced)
    {
        static constexpr double divisionBeats[15] = {
            512.0, 256.0, 128.0, 64.0, 32.0, 16.0, 8.0, 4.0, 2.0, 1.0,
            0.5, 0.25, 0.125, 0.0625, 0.03125
        };
        const int division =
            juce::jlimit(0, 14,
                         (int)cachedParam.p_lfo3Division->load());
        effectiveLfo3Rate =
            (hostBpm / 60.0) / divisionBeats[division];
    }

    const double lfo3PhaseInc = effectiveLfo3Rate / currentSampleRate;
    const float lfo3FadeInc = lfo3Fade > 0.0001f
                                  ? 1.0f / (lfo3Fade * (float)currentSampleRate)
                                  : 1.0f;
    const float lfo3OutInc = lfo3FadeOut > 0.0001f
                                 ? 1.0f / (lfo3FadeOut * (float)currentSampleRate)
                                 : 1.0f;

    gainSmooth.setTargetValue(gain);
    driveGainSmooth.setTargetValue(driveGain);
    oscTrimSmooth.setTargetValue(oscTrimGain);
    pitchBendSmooth.setTargetValue(pitchBend);

    const bool ampParamsChanged = aA != lastAmpAttack || aD != lastAmpDecay
                                  || aS != lastAmpSustain || aR != lastAmpRelease;
    const bool filterParamsChanged = fA != lastFilterAttack || fD != lastFilterDecay
                                     || fS != lastFilterSustain || fR != lastFilterRelease;
    const bool auxParamsChanged = xA != lastAuxAttack || xD != lastAuxDecay
                                  || xS != lastAuxSustain || xR != lastAuxRelease;

    for (auto& v : voices)
    {
        v.ratio = (v.family == OscFamily::Braids ? BraidsEngine::kSampleRate
                                                 : PlaitsEngine::kSampleRate)
                  / currentSampleRate;
        v.env.setDigital(ampDigitalEnv);
        v.env.setSlow(ampSlowEnv);
        v.env.setShapes(ampAttackCurve, ampDecayCurve, ampReleaseCurve);
        v.filterEnv.setDigital(digitalEnv);
        v.filterEnv.setSlow(slowEnv);
        v.filterEnv.setShapes(filterAttackCurve, filterDecayCurve, filterReleaseCurve);
        v.auxEnv.setDigital(auxDigitalEnv);
        v.auxEnv.setSlow(auxSlowEnv);
        v.auxEnv.setShapes(auxAttackCurve, auxDecayCurve, auxReleaseCurve);

        // juce::ADSR::setParameters() recalculates the release rate from the
        // sustain level. Calling it every block would therefore stretch a
        // release that started during the attack, so only apply it on change.
        if (ampParamsChanged)
            v.env.setParameters({ aA, aD, aS, aR });

        if (filterParamsChanged)
            v.filterEnv.setParameters({ fA, fD, fS, fR });

        if (auxParamsChanged)
            v.auxEnv.setParameters({ xA, xD, xS, xR });

        v.lfoPhaseInc = lfoPhaseInc;
        v.lfoFadeInc = lfoFadeInc;
        v.lfo2PhaseInc = lfo2PhaseInc;
        v.lfo2FadeInc = lfo2FadeInc;
        v.lfo3PhaseInc = lfo3PhaseInc;
        v.lfo3FadeInc = lfo3FadeInc;

        if (shape != v.shape)
        {
            v.shape = shape;
            const OscFamily target = modelcatalog::familyOf(shape);

            if (target != v.family)
            {
                if (!v.familyFadingOut || !v.familySwitchPending)
                {
                    // Start (or reverse a running fade-in into) a fade-out
                    // towards the requested family. Keep the current gain so a
                    // shape change during a fade does not jump to full level.
                    v.pendingFamily = target;
                    v.familySwitchPending = true;
                    v.familyFadingOut = true;
                    v.familyGain = juce::jlimit(0.0f, 1.0f, v.familyGain);
                    v.familyGainDelta =
                        1.0f / (0.005f * (float)currentSampleRate);
                }
                else
                {
                    // Already fading out towards the same other family; keep
                    // the fade running and only remember the latest target.
                    v.pendingFamily = target;
                }
            }
            else
            {
                if (v.familySwitchPending)
                {
                    // A shape change back to the current family cancels the
                    // pending switch and fades back in on the current engine.
                    v.pendingFamily = v.family;
                    v.familyFadingOut = false;
                }

                engineFor(v).setModel(modelcatalog::familyIndex(shape));
            }
        }

    }

    if (ampParamsChanged)
    {
        lastAmpAttack = aA;
        lastAmpDecay = aD;
        lastAmpSustain = aS;
        lastAmpRelease = aR;

        for (auto& v : voices)
            v.appliedAmpEnvParams.reset();
    }

    if (filterParamsChanged)
    {
        lastFilterAttack = fA;
        lastFilterDecay = fD;
        lastFilterSustain = fS;
        lastFilterRelease = fR;

        for (auto& v : voices)
            v.appliedFilterEnvParams.reset();
    }

    if (auxParamsChanged)
    {
        lastAuxAttack = xA;
        lastAuxDecay = xD;
        lastAuxSustain = xS;
        lastAuxRelease = xR;

        for (auto& v : voices)
            v.appliedAuxEnvParams.reset();
    }

    const bool latchEnabled =
        cachedParam.p_latch->load() > 0.5f;
    const bool killParameter =
        cachedParam.p_latchKill->load() > 0.5f;

    if (killParameter && !lastKillParameter)
        latchKillRequested.store(true, std::memory_order_relaxed);

    lastKillParameter = killParameter;

    if (latchKillRequested.exchange(false, std::memory_order_relaxed))
    {
        for (int n = 0; n < 128; ++n)
        {
            if (latchedNotes[(size_t)n])
            {
                releaseVoicesForNote(n);
                keyHeld[(size_t)n] = false;
                latchedNotes[(size_t)n] = false;
            }
        }

        latchHeld.fill(false);
        maybeTriggerGlobalLfoFadeOut();
    }

    if (latchEnabled && !latchWasEnabled)
    {
        for (int n = 0; n < 128; ++n)
        {
            if (keyHeld[(size_t)n])
            {
                latchHeld[(size_t)n] = true;
                latchedNotes[(size_t)n] = true;
            }
        }
    }
    else if (!latchEnabled && latchWasEnabled)
    {
        for (int n = 0; n < 128; ++n)
        {
            if (latchedNotes[(size_t)n])
            {
                releaseVoicesForNote(n);
                keyHeld[(size_t)n] = false;
                latchedNotes[(size_t)n] = false;
            }
        }

        latchHeld.fill(false);
        maybeTriggerGlobalLfoFadeOut();
    }

    latchWasEnabled = latchEnabled;

#if defined(KLANG_CLAP_PROTOTYPE) && KLANG_CLAP_PROTOTYPE
    processClapInputEvents();
#endif

    for (const auto metadata : midi)
    {
        const auto msg = metadata.getMessage();

        if (msg.isNoteOn())
        {
            const int note = msg.getNoteNumber();

            if (seqMidiRootOnly)
            {
                if (note >= 0 && note < 128)
                    seqRootNote.store(note, std::memory_order_relaxed);

                continue;
            }

            if (latchEnabled && note >= 0 && note < 128)
            {
                bool anyHeld = false;

                for (bool held : latchHeld)
                    if (held)
                    {
                        anyHeld = true;
                        break;
                    }

                // A new chord only replaces the stored one after every
                // previous key has been released.
                if (!anyHeld)
                {
                    for (int n = 0; n < 128; ++n)
                    {
                        if (latchedNotes[(size_t)n])
                        {
                            releaseVoicesForNote(n);
                            keyHeld[(size_t)n] = false;
                            latchedNotes[(size_t)n] = false;
                        }
                    }

                    maybeTriggerGlobalLfoFadeOut();
                }

                latchHeld[(size_t)note] = true;
                latchedNotes[(size_t)note] = true;
            }

            if (note >= 0 && note < 128)
            {
                keyHeld[(size_t)note] = true;
                noteSustained[(size_t)note] = false;
                seqRootNote.store(note, std::memory_order_relaxed);
            }

            startNote(note, msg.getFloatVelocity());
        }
        else if (msg.isNoteOff())
        {
            const int note = msg.getNoteNumber();

            if (seqMidiRootOnly)
            {
                // Root-only keys never started a voice; just release a note
                // that was still sounding from before the sequencer mode began.
                if (note >= 0 && note < 128
                    && keyHeld[(size_t)note])
                {
                    keyHeld[(size_t)note] = false;
                    stopNote(note);
                }

                continue;
            }

            if (latchEnabled && note >= 0 && note < 128)
                latchHeld[(size_t)note] = false;
            else
                stopNote(note);
        }
        else if (msg.isAllNotesOff() || msg.isAllSoundOff())
        {
            keyHeld.fill(false);
            noteSustained.fill(false);
            latchHeld.fill(false);
            latchedNotes.fill(false);

            for (auto& v : voices)
            {
                v.pendingNote = -1;
                v.env.noteOff();
                v.filterEnv.noteOff();
                v.auxEnv.noteOff();
            }

            maybeTriggerGlobalLfoFadeOut();
        }
        else if (msg.isController())
        {
            const int controller = msg.getControllerNumber();
            const int messageChannel = msg.getChannel();
            const float controllerValue =
                (float) msg.getControllerValue() / 127.0f;

            for (int m = 0; m < kMacroCount; ++m)
            {
                const int assignedCC =
                    macroMidiCC[(size_t) m].load(std::memory_order_relaxed);

                if (assignedCC < 0 || controller != assignedCC)
                    continue;

                const int assignedChannel =
                    macroMidiChannel[(size_t) m].load(std::memory_order_relaxed);

                if (assignedChannel != 0 && assignedChannel != messageChannel)
                    continue;

                if (auto* param = dynamic_cast<juce::RangedAudioParameter*>(
                        apvts.getParameter(kMacroParamIds[m])))
                    param->setValueNotifyingHost(
                        param->convertTo0to1(controllerValue));
            }

            if (msg.getControllerNumber() == 1)
            {
                modWheel = (float) msg.getControllerValue() / 127.0f;
                inputCurveSignal[(size_t) inputcurve::kModWheel].store(
                    modWheel, std::memory_order_relaxed);
            }
            else if (msg.getControllerNumber() == 11)
            {
                expressionPedal = (float) msg.getControllerValue() / 127.0f;
                inputCurveSignal[(size_t) inputcurve::kExpression].store(
                    expressionPedal, std::memory_order_relaxed);
                expressionSmooth.setTargetValue(expressionPedal);
            }
            else if (msg.getControllerNumber() == 4)
            {
                footPedal = (float) msg.getControllerValue() / 127.0f;
                inputCurveSignal[(size_t) inputcurve::kFoot].store(
                    footPedal, std::memory_order_relaxed);
                footSmooth.setTargetValue(footPedal);
            }
            else if (msg.getControllerNumber() == 64)
            {
                const bool down = msg.getControllerValue() >= 64;

                if (sustainPedal && !down)
                    releaseSustainedNotes();

                sustainPedal = down;
            }
        }
        else if (msg.isPitchWheel())
        {
            pitchBend = juce::jlimit(
                -1.0f, 1.0f,
                (float)(msg.getPitchWheelValue() - 8192) / 8192.0f);
            inputCurveSignal[(size_t) inputcurve::kPitchBend].store(
                pitchBend, std::memory_order_relaxed);
        }
        else if (msg.isChannelPressure())
        {
            aftertouch = (float) msg.getChannelPressureValue() / 127.0f;
            inputCurveSignal[(size_t) inputcurve::kAftertouch].store(
                aftertouch, std::memory_order_relaxed);
        }
        else if (msg.isAftertouch())
        {
            aftertouch = (float) msg.getAfterTouchValue() / 127.0f;
            inputCurveSignal[(size_t) inputcurve::kAftertouch].store(
                aftertouch, std::memory_order_relaxed);
        }
    }

    // Filter type / compensation switches change the topology and can click.
    // Fade the output out, apply the new type, reset the states and fade back
    // in; the actual coefficient update then happens with the new type below.
    const int targetFilterType = (int)currentFilterType;
    const int targetFilterSubtype = filterSubType;

    if (activeFilterType < 0)
    {
        activeFilterType = targetFilterType;
        activeFilterSubtype = targetFilterSubtype;
    }
    else if (targetFilterType != activeFilterType
             || targetFilterSubtype != activeFilterSubtype)
    {
        if (!filterSwitchPending)
        {
            bool anyVoiceActive = false;

            for (auto& v : voices)
                if (v.active)
                {
                    anyVoiceActive = true;
                    break;
                }

            if (!anyVoiceActive)
            {
                activeFilterType = targetFilterType;
                activeFilterSubtype = targetFilterSubtype;
                filterSwitchSmooth.setCurrentAndTargetValue(1.0f);
            }
            else
            {
                filterSwitchPending = true;
                filterSwitchSmooth.setTargetValue(0.0f);
            }
        }
    }

    if (filterSwitchPending && filterSwitchSmooth.getCurrentValue() <= 1.0e-4f)
    {
        activeFilterType = targetFilterType;
        activeFilterSubtype = targetFilterSubtype;

        for (auto& v : voices)
            if (v.active)
                resetFilter(v);

        resetParaphonicFilter();
        filterSwitchPending = false;
        filterSwitchSmooth.setTargetValue(1.0f);
    }

    const auto activeType = (sst::filters::FilterType)activeFilterType;
    const auto activeSubType = (sst::filters::FilterSubType)activeFilterSubtype;
    auto* filterPtr = sst::filters::GetQFPtrFilterUnit(activeType, activeSubType);

    static const bool passthroughForTest =
        klang::env::flag ("KLANG_OS_PASSTHROUGH");

    if (passthroughForTest)
        filterPtr = &filterPassthrough;

    const bool filterOversampleNow =
        filterPtr != nullptr && filterNeedsOversampling(activeType, activeFilterSubtype);

    if (filterOversampleNow != lastFilterOversampling)
    {
        for (auto& v : voices)
        {
            v.filterOversampler.reset();
            v.filterOversamplerR.reset();
        }

        paraFilterOversampler.reset();
        paraFilterOversamplerR.reset();
        lastFilterOversampling = filterOversampleNow;
    }

    filterOversamplingActive = filterOversampleNow;

    const auto seqNoteForValue = [&](float value)
    {
        const float offset = (value - 0.5f) * 48.0f * seqNoteDepth;
        return juce::jlimit(
            0, 127,
            seqRootNote.load(std::memory_order_relaxed)
                + (int) std::lround(offset));
    };

    if (seqNoteMode && sequencerRunning && !seqNoteModeActive)
    {
        seqPendingNote = seqNoteForValue(seqValue);
        seqPendingNoteValid = true;
    }

    if (!seqNoteMode && seqNoteModeActive)
    {
        seqPendingNoteValid = false;

        if (seqNoteActive)
        {
            if (seqNote >= 0)
                releaseVoicesForNote(seqNote);

            seqNoteActive = false;
            seqNote = -1;
        }
    }

    seqNoteModeActive = seqNoteMode && sequencerRunning;

    // Start the pending step before the voices are filled for this block, so
    // the new note has samples available from its first block on.
    if (seqPendingNoteValid && seqNoteMode && sequencerRunning)
    {
        seqPendingNoteValid = false;

        if (seqNoteActive && seqNote >= 0)
            releaseVoicesForNote(seqNote);

        startNote(seqPendingNote, 0.8f);
        seqNote = seqPendingNote;
        seqNoteActive = true;
    }

    float* left = buffer.getWritePointer(0);
    float* right = numChannels > 1 ? buffer.getWritePointer(1) : nullptr;
    float blockPeak = 0.0f;

    // Filter coefficients are updated in small chunks, not once per host block.
    // This keeps fast filter envelopes (4 ms attack) from stepping.
    constexpr int filterChunk = kFilterChunkSize;

    // Tape modulation is block-level. Start from zero so a block without an
    // active voice does not inherit the previous block's offsets.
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

    // The scope's selected voice is only changed from note-on handling above,
    // so it is constant for the whole chunk loop.
    const int scopeVoiceIndex = scopeVoice.load(std::memory_order_relaxed);

    // One smoothed SAT on/off value per sample for the per-voice saturators.
    ampSatSmooth.setTargetValue(
        (cachedParam.p_ampSat != nullptr
         && cachedParam.p_ampSat->load() > 0.5f)
            ? 1.0f
            : 0.0f);

    const float filterMakeup =
        filterMakeupFor (activeType, activeFilterSubtype, drive,
                         effectiveCutoffHz, resonance);
    const float baseCutoffNoteNum =
        12.0f * std::log2(effectiveCutoffHz / 440.0f);

    static const bool envSharingDisabled =
        klang::env::flag("KLANG_NO_ENV_SHARING");
    static const bool coeffSharingDisabled =
        klang::env::flag("KLANG_NO_COEFF_SHARING");
    static const bool coeffTargetCacheDisabled =
        klang::env::flag("KLANG_NO_COEFF_TARGET_CACHE");
    static const bool filterPackDisabled =
        klang::env::flag("KLANG_NO_FILTER_PACK");

    // Offline diagnostic: steady sine replacing oscillator/noise (see below).
    static const double testSineHz = klang::env::number("KLANG_FILTER_TEST_HZ");
    const bool testSine = testSineHz > 0.0;

    // Recompute one envelope's modded ADSR only when its effective values
    // change. The envelope object keeps its release calculation intact when
    // no modulation is applied.
    const auto applyEnvelopeParams =
        [](SurgeVoiceEnvelope& envelope, float baseAttack, float baseDecay,
           float baseSustain, float baseRelease, float attackMod,
           float decayMod, float sustainMod, float releaseMod, auto& applied)
    {
        // Fast path: without envelope modulation, avoid the log2/exp2 range
        // conversions that otherwise run for every envelope of every voice
        // on every 16-sample chunk.
        if (attackMod == 0.0f && decayMod == 0.0f && sustainMod == 0.0f
            && releaseMod == 0.0f)
        {
            if (applied.attack == baseAttack && applied.decay == baseDecay
                && applied.sustain == baseSustain
                && applied.release == baseRelease)
                return;

            envelope.setParameters({ baseAttack, baseDecay, baseSustain,
                                     baseRelease });
            applied.attack = baseAttack;
            applied.decay = baseDecay;
            applied.sustain = baseSustain;
            applied.release = baseRelease;
            return;
        }

        const float attack =
            envTimeFromNorm(envTimeToNorm(baseAttack) + attackMod);
        const float decay =
            envTimeFromNorm(envTimeToNorm(baseDecay) + decayMod);
        const float sustain =
            juce::jlimit(0.0f, 1.0f, baseSustain + sustainMod);
        const float release =
            envTimeFromNorm(envTimeToNorm(baseRelease) + releaseMod);

        if (attack != applied.attack || decay != applied.decay
            || sustain != applied.sustain || release != applied.release)
        {
            envelope.setParameters({ attack, decay, sustain, release });
            applied.attack = attack;
            applied.decay = decay;
            applied.sustain = sustain;
            applied.release = release;
        }
    };

    // Per-chunk scratch storage: allocated once per processBlock call and
    // reused for every 16-sample chunk instead of being zero-initialized on
    // the stack 32 times per block. Entries are rewritten for active voices
    // before being read; the explicit reset fills stay at the start of each
    // chunk where needed.
    std::array<float, kMaxVoices> voiceNoiseLevel;
    std::array<float, kMaxVoices> voiceNoiseFilterCoeff;
    std::array<float, kMaxVoices> voiceNoiseSvfa1;
    std::array<float, kMaxVoices> voiceNoiseSvfa2;
    std::array<float, kMaxVoices> voiceNoiseSvfa3;
    std::array<float, kMaxVoices> voicePanLeft;
    std::array<float, kMaxVoices> voicePanRight;
    std::array<float, kMaxVoices> voicePanUnisonPos;
    std::array<float, kMaxVoices> voicePanSpread;

    struct MakeupCacheEntry
    {
        int filterKey = -1;
        float drive = -1.0f;
        float cutoffHz = -1.0f;
        float resonance = -1.0f;
        float value = 1.0f;
    };

    struct FilterPack
    {
        int members[4];
        // 0 = filterState (mono/left channel), 1 = filterStateR (right channel).
        int channels[4];
        int memberCount; // number of active lanes (1..4)
        bool valid;
        sst::filters::QuadFilterUnitState state;
    };
    std::array<float, kMaxVoices> voiceEnv;
    std::array<float, kMaxVoices> voiceScopePre;
    std::array<float, kMaxVoices> voiceFilterInput;
    std::array<float, kMaxVoices> voiceFilterInputR;
    std::array<float, kMaxVoices> voiceFilteredSample;
    std::array<float, kMaxVoices> voiceFilteredSampleR;
    std::array<float, kMaxVoices> voiceDriveG;
    std::array<bool, kMaxVoices> voiceInternalStereo;
    std::array<VoiceLfoValues, kMaxVoices> chunkLfoValues;

    // Per-group outputs for one 16-sample chunk (group index -> samples).
    // Workers write their own row, the audio thread sums groups in order.
    std::array<std::array<float, filterChunk>, kMaxVoices> groupOutL;
    std::array<std::array<float, filterChunk>, kMaxVoices> groupOutR;
    std::array<float, filterChunk> chunkDriveG;
    std::array<float, filterChunk> chunkOscTrimG;
    std::array<float, filterChunk> chunkAmpSat;
    std::array<float, filterChunk> chunkTestSignal;

    const bool scopeLfoIsGlobal =
        scopeLfoMode == 1 ? lfoMono
        : scopeLfoMode == 2 ? lfo2Mono
        : scopeLfoMode == 3 ? lfo3Mono
        : false;

    // Base curve exponents and rate ranges are constant per block; compute
    // them once instead of running pow()/range math per voice and chunk.
    const float lfoBaseExponent = lfoCurveExponent(lfoShape, lfoCurve);
    const float lfo2BaseExponent = lfoCurveExponent(lfo2Shape, lfo2Curve);
    const float lfo3BaseExponent = lfoCurveExponent(lfo3Shape, lfo3Curve);
    const float lfoRateNorm = juce::jlimit(
        0.0f, 1.0f,
        lfoRateRange.convertTo0to1((float)effectiveLfoRate));
    const float lfo2RateNorm = juce::jlimit(
        0.0f, 1.0f,
        lfo2RateRange.convertTo0to1((float)effectiveLfo2Rate));
    const float lfo3RateNorm = juce::jlimit(
        0.0f, 1.0f,
        lfo3RateRange.convertTo0to1((float)effectiveLfo3Rate));
    const float maxLfoScale =
        50.0f / juce::jmax(0.01f, (float)effectiveLfoRate);
    const float minLfoScale =
        0.01f / juce::jmax(0.01f, (float)effectiveLfoRate);
    const float maxLfo2Scale =
        50.0f / juce::jmax(0.01f, (float)effectiveLfo2Rate);
    const float minLfo2Scale =
        0.01f / juce::jmax(0.01f, (float)effectiveLfo2Rate);
    const float maxLfo3Scale =
        50.0f / juce::jmax(0.01f, (float)effectiveLfo3Rate);
    const float minLfo3Scale =
        0.01f / juce::jmax(0.01f, (float)effectiveLfo3Rate);

    const auto freeLfoSample =
        [](int shape, double phase, float exponent, float rounding,
           bool sampleHold, bool smoothRandom,
           float randomValue, float randomPrevious, float randomTarget,
           const klang::mseg::Curve* mseg)
    {
        if (sampleHold)
            return sampleHoldValue(randomValue, randomPrevious, phase,
                                   rounding);

        if (smoothRandom)
        {
            const float p = (float)(phase - std::floor(phase));
            return randomValue + (randomTarget - randomValue) * p;
        }

        return lfoShapeValueWithExponent(shape, phase, exponent, rounding,
                                         mseg);
    };

    VoiceLfoSettings lfoSettings;
    lfoSettings.lfoShape = lfoShape;
    lfoSettings.lfoCurve = lfoCurve;
    lfoSettings.lfoRound = lfoRound;
    lfoSettings.lfoAmount = lfoAmount;
    lfoSettings.lfoToAmp = lfoToAmp;
    lfoSettings.sampleHoldLfo = sampleHoldLfo;
    lfoSettings.smoothRandomLfo = smoothRandomLfo;
    lfoSettings.lfoMono = lfoMono;
    lfoSettings.lfoFree = lfoFree;
    lfoSettings.lfoFade = lfoFade;
    lfoSettings.lfoFadeOut = lfoFadeOut;
    lfoSettings.lfoOutInc = lfoOutInc;
    lfoSettings.lfoBaseExponent = lfoBaseExponent;
    lfoSettings.lfo2Shape = lfo2Shape;
    lfoSettings.lfo2Curve = lfo2Curve;
    lfoSettings.lfo2Round = lfo2Round;
    lfoSettings.lfo2Amount = lfo2Amount;
    lfoSettings.lfo2ToAmp = lfo2ToAmp;
    lfoSettings.sampleHoldLfo2 = sampleHoldLfo2;
    lfoSettings.smoothRandomLfo2 = smoothRandomLfo2;
    lfoSettings.lfo2Mono = lfo2Mono;
    lfoSettings.lfo2Free = lfo2Free;
    lfoSettings.lfo2Fade = lfo2Fade;
    lfoSettings.lfo2FadeOut = lfo2FadeOut;
    lfoSettings.lfo2OutInc = lfo2OutInc;
    lfoSettings.lfo2BaseExponent = lfo2BaseExponent;
    lfoSettings.lfo3Shape = lfo3Shape;
    lfoSettings.lfo3Curve = lfo3Curve;
    lfoSettings.lfo3Round = lfo3Round;
    lfoSettings.lfo3Amount = lfo3Amount;
    lfoSettings.lfo3ToAmp = lfo3ToAmp;
    lfoSettings.sampleHoldLfo3 = sampleHoldLfo3;
    lfoSettings.smoothRandomLfo3 = smoothRandomLfo3;
    lfoSettings.lfo3Mono = lfo3Mono;
    lfoSettings.lfo3Free = lfo3Free;
    lfoSettings.lfo3Fade = lfo3Fade;
    lfoSettings.lfo3FadeOut = lfo3FadeOut;
    lfoSettings.lfo3OutInc = lfo3OutInc;
    lfoSettings.lfo3BaseExponent = lfo3BaseExponent;
    lfoSettings.lfoMseg = &msegCurve1;
    lfoSettings.lfo2Mseg = &msegCurve2;
    lfoSettings.lfo3Mseg = &msegCurve3;
    lfoSettings.lfoOneShot = lfoOneShot;
    lfoSettings.lfo2OneShot = lfo2OneShot;
    lfoSettings.lfo3OneShot = lfo3OneShot;
    lfoSettings.sampleRate = (float)currentSampleRate;
    lfoSettings.modUsesLfo1 = modUsesLfo1;
    lfoSettings.modUsesLfo1Div2 = modUsesLfo1Div2;
    lfoSettings.modUsesLfo1Div4 = modUsesLfo1Div4;
    lfoSettings.modUsesLfo2 = modUsesLfo2;
    lfoSettings.modUsesLfo2Div2 = modUsesLfo2Div2;
    lfoSettings.modUsesLfo2Div4 = modUsesLfo2Div4;
    lfoSettings.modUsesLfo3 = modUsesLfo3;
    lfoSettings.modUsesLfo3Div2 = modUsesLfo3Div2;
    lfoSettings.modUsesLfo3Div4 = modUsesLfo3Div4;
    lfoSettings.scopeLfoMode = scopeLfoMode;
    lfoSettings.scopeLfoIsGlobal = scopeLfoIsGlobal;
    lfoSettings.scopeVoiceIndex = scopeVoiceIndex;

    // Multicore eligibility and note-stack grouping for this block. Stacks are
    // disjoint voice sets; they are stable for the whole block because note
    // events and stealing are handled before the render loop (blocks with
    // active stealing fall back to the single-thread path).
    constexpr int kMulticoreMinBlockSamples = 96;
    int blockActiveVoices[kMaxVoices];
    int blockActiveCount = 0;

    for (int vi = 0; vi < maxVoices; ++vi)
        if (voices[(size_t) vi].active)
            blockActiveVoices[blockActiveCount++] = vi;

    const int requestedWorkers = getMulticoreWorkerCount();
    bool blockUsesMulticore =
        requestedWorkers > 0 && numSamples >= kMulticoreMinBlockSamples
        && ! paraphonic;

    if (blockUsesMulticore
        && ((! lfoMono && (sampleHoldLfo || smoothRandomLfo))
            || (! lfo2Mono && (sampleHoldLfo2 || smoothRandomLfo2))
            || (! lfo3Mono && (sampleHoldLfo3 || smoothRandomLfo3))))
        blockUsesMulticore = false; // shared LFO RNGs stay single-threaded

    if (blockUsesMulticore)
        for (int ai = 0; ai < blockActiveCount; ++ai)
        {
            const auto& v = voices[(size_t) blockActiveVoices[ai]];

            if (v.stealing || v.pendingNote >= 0)
            {
                blockUsesMulticore = false; // steal/retrigger affects mid-chunk
                break;
            }
        }

    int stackGroupVoices[kMaxVoices][kMaxVoices];
    int stackGroupVoiceCount[kMaxVoices];
    int stackGroupIds[kMaxVoices];
    int stackGroupCount = 0;

    if (blockUsesMulticore)
    {
        for (int ai = 0; ai < blockActiveCount; ++ai)
        {
            const int vi = blockActiveVoices[ai];
            const int sid = voices[(size_t) vi].stackId > 0
                                ? voices[(size_t) vi].stackId
                                : -(vi + 1);
            int group = -1;

            for (int g = 0; g < stackGroupCount; ++g)
                if (stackGroupIds[(size_t) g] == sid)
                {
                    group = g;
                    break;
                }

            if (group < 0)
            {
                group = stackGroupCount++;
                stackGroupIds[(size_t) group] = sid;
                stackGroupVoiceCount[(size_t) group] = 0;
            }

            stackGroupVoices[(size_t) group]
                            [(size_t) stackGroupVoiceCount[(size_t) group]++]
                = vi;
        }

        if (stackGroupCount < 2)
            blockUsesMulticore = false;
    }

    if (! blockUsesMulticore)
    {
        stackGroupCount = 1;
        stackGroupVoiceCount[0] = blockActiveCount;

        for (int ai = 0; ai < blockActiveCount; ++ai)
            stackGroupVoices[0][ai] = blockActiveVoices[ai];
    }

    int driverGroupIndex = 0;

    if (blockUsesMulticore)
    {
        int driverVoice = -1;

        if (scopeVoiceIndex >= 0 && scopeVoiceIndex < maxVoices
            && voices[(size_t) scopeVoiceIndex].active)
            driverVoice = scopeVoiceIndex;
        else if (blockActiveCount > 0)
            driverVoice = blockActiveVoices[blockActiveCount - 1];

        for (int g = 0; g < stackGroupCount; ++g)
            for (int gi = 0; gi < stackGroupVoiceCount[(size_t) g]; ++gi)
                if (stackGroupVoices[(size_t) g][(size_t) gi] == driverVoice)
                    driverGroupIndex = g;
    }

    bool poolSessionActive = false;

    if (blockUsesMulticore)
    {
        const int limit =
            juce::jmin(requestedWorkers, stackGroupCount - 1);

        if (limit > 0 && multicorePool.beginBlock(limit))
            poolSessionActive = true;
        else
        {
            blockUsesMulticore = false;
            stackGroupCount = 1;
            stackGroupVoiceCount[0] = blockActiveCount;

            for (int ai = 0; ai < blockActiveCount; ++ai)
                stackGroupVoices[0][ai] = blockActiveVoices[ai];

            driverGroupIndex = 0;
        }
    }

    for (int offset = 0; offset < numSamples; offset += filterChunk)
    {
        const int n = juce::jmin(filterChunk, numSamples - offset);
        const float pitchBendNorm = pitchBendSmooth.getNextValue();
        pitchBendSmooth.skip(n - 1);
        const float expressionNorm = expressionSmooth.getNextValue();
        expressionSmooth.skip(n - 1);
        const float footNorm = footSmooth.getNextValue();
        footSmooth.skip(n - 1);
        scopeLfoSampleRate.store(currentSampleRate / (double)juce::jmax(1, n));

        // Buchla-style step sequencer (shown behind AMP ENV).
        {
            const float rate = juce::jlimit(
                0.05f, 40.0f, sequencerRate);
            int steps = juce::jlimit(
                1, 5,
                (int)std::lround(cachedParam.p_seqRange->load()
                                 + seqRangeOffset * 4.0f));

            // The range follows the switched-on lights: the loop ends after the
            // last enabled step.
            int highestOn = 0;

            for (int i = 0; i < steps; ++i)
                if (seqStepOnParams[(size_t)i]->load() > 0.5f)
                    highestOn = i + 1;

            if (highestOn > 0)
                steps = highestOn;

            if (sequencerRunning)
                seqPhase += rate * (float)n / (float)juce::jmax(1.0, currentSampleRate);

            bool stepAdvanced = false;

            if (sequencerRunning && seqPhase >= 1.0f)
            {
                seqPhase -= std::floor(seqPhase);
                stepAdvanced = true;

                // Advance to the next step that is switched on.
                for (int tries = 1; tries <= 5; ++tries)
                {
                    const int candidate = (seqIndex + tries) % steps;
                    const bool enabled =
                        seqStepOnParams[(size_t)candidate]->load() > 0.5f;

                    if (enabled)
                    {
                        seqIndex = candidate;
                        break;
                    }
                }
            }

            if (seqIndex >= steps)
                seqIndex = 0;

            seqValue = seqStepParams[(size_t)seqIndex]->load() / 100.0f;

            if (seqNoteMode && stepAdvanced)
            {
                seqPendingNote = seqNoteForValue(seqValue);
                seqPendingNoteValid = true;
            }
        }

        int paraMaster = -1;

        if (paraphonic)
        {
            const int lastVoice = scopeVoiceIndex;

            if (lastVoice >= 0 && lastVoice < maxVoices && voices[lastVoice].active)
            {
                paraMaster = lastVoice;
            }
            else
            {
                for (int i = 0; i < maxVoices; ++i)
                    if (voices[i].active
                        && (paraMaster < 0 || voices[i].note > voices[paraMaster].note))
                        paraMaster = i;
            }
        }

        // Active voice list for this chunk, built once to avoid repeated
        // cache-unfriendly scans across the large Voice objects.
        int chunkActive[kMaxVoices];
        int chunkActiveCount = 0;

        for (int vi = 0; vi < maxVoices; ++vi)
            if (voices[vi].active)
                chunkActive[chunkActiveCount++] = vi;

        // Without an active voice there is no carrier for any LFO modulation;
        // return the global/mono mod states to neutral so a free-running LFO
        // continues with its base parameters instead of a stale value.
        if (chunkActiveCount == 0)
        {
            globalLfoRateScale = 1.0f;
            globalLfoRoundMod = 0.0f;
            globalLfoDelayMod = 0.0f;
            globalLfoFadeMod = 0.0f;
            globalLfoFadeOutMod = 0.0f;
            lastGlobalLfoDelayMod = 0.0f;
            globalLfo2RateScale = 1.0f;
            globalLfo2RoundMod = 0.0f;
            globalLfo2DelayMod = 0.0f;
            globalLfo2FadeMod = 0.0f;
            globalLfo2FadeOutMod = 0.0f;
            lastGlobalLfo2DelayMod = 0.0f;
            globalLfo3RateScale = 1.0f;
            globalLfo3RoundMod = 0.0f;
            globalLfo3DelayMod = 0.0f;
            globalLfo3FadeMod = 0.0f;
            globalLfo3FadeOutMod = 0.0f;
            lastGlobalLfo3DelayMod = 0.0f;
        }

        const bool scopeVoiceActive =
            scopeVoiceIndex >= 0 && scopeVoiceIndex < maxVoices
            && voices[(size_t)scopeVoiceIndex].active;

        const float lfo1ScopeScale =
            lfoMono ? globalLfoRateScale
                    : (scopeVoiceActive
                           ? voices[(size_t)scopeVoiceIndex].lfoRateScale
                           : 1.0f);
        const float lfo2ScopeScale =
            lfo2Mono ? globalLfo2RateScale
                     : (scopeVoiceActive
                            ? voices[(size_t)scopeVoiceIndex].lfo2RateScale
                            : 1.0f);
        const float lfo3ScopeScale =
            lfo3Mono ? globalLfo3RateScale
                     : (scopeVoiceActive
                            ? voices[(size_t)scopeVoiceIndex].lfo3RateScale
                            : 1.0f);
        scopeLfo1Rate.store(
            juce::jmax(0.01f, (float)(effectiveLfoRate * (double)lfo1ScopeScale)),
            std::memory_order_relaxed);
        scopeLfo2Rate.store(
            juce::jmax(0.01f, (float)(effectiveLfo2Rate * (double)lfo2ScopeScale)),
            std::memory_order_relaxed);
        scopeLfo3Rate.store(
            juce::jmax(0.01f, (float)(effectiveLfo3Rate * (double)lfo3ScopeScale)),
            std::memory_order_relaxed);

        float monoLfoNorm = 0.0f;
        float monoLfoOctaves = 0.0f;
        float monoLfoDiv2Norm = 0.0f;
        float monoLfoDiv4Norm = 0.0f;

        if (lfoMono)
        {
            float lfo = 0.0f;
            const float globalLfoCurve = juce::jlimit(
                -1.0f, 1.0f, lfoCurve + globalLfoRoundMod);
            const float globalLfoRounding = juce::jlimit(
                0.0f, 1.0f, lfoRound + globalLfoRoundMod);
            const float globalLfoExponent =
                globalLfoRoundMod == 0.0f
                    ? lfoBaseExponent
                    : lfoCurveExponent(lfoShape, globalLfoCurve);
            const float globalLfoFadeSec = juce::jlimit(
                0.0f, 7.5f, lfoFade + 7.5f * globalLfoFadeMod);
            const float globalLfoFadeInc =
                globalLfoFadeSec > 0.0001f
                    ? 1.0f / (globalLfoFadeSec * (float)currentSampleRate)
                    : 1.0f;
            const float globalLfoOutSec = juce::jlimit(
                0.0f, 7.5f, lfoFadeOut + 7.5f * globalLfoFadeOutMod);
            const float globalLfoOutInc =
                globalLfoOutSec > 0.0001f
                    ? 1.0f / (globalLfoOutSec * (float)currentSampleRate)
                    : 1.0f;
            if (!lfoFree && globalLfoDelayRemaining > 0.0f)
            {
                globalLfoDelayRemaining -=
                    (float)n / (float)currentSampleRate;

                if (globalLfoDelayRemaining < 0.0f)
                    globalLfoDelayRemaining = 0.0f;

                globalLfoPhase = 0.0;
                globalLfoFadeGain = 0.0f;
                globalLfoDiv2.phase = 0.0;
                globalLfoDiv4.phase = 0.0;
            }
            else
            {
                if (lfoFree)
                {
                    globalLfoDelayRemaining = 0.0f;
                    globalLfoFadeGain = 1.0f;
                    globalLfoOutGain = 1.0f;
                    globalLfoFadingOut = false;
                }

                if (sampleHoldLfo)
                    lfo = sampleHoldValue(globalLfoRandom,
                                          globalLfoRandomPrevious,
                                          globalLfoPhase,
                                          juce::jlimit(0.0f, 1.0f,
                                                       lfoRound + globalLfoRoundMod));
                else if (smoothRandomLfo)
                    lfo = globalLfoRandom
                          + (globalLfoRandomTarget - globalLfoRandom)
                                * (float)globalLfoPhase;
                else
                    lfo = lfoShapeValueWithExponent(
                        lfoShape, globalLfoPhase, globalLfoExponent,
                        globalLfoRounding, &msegCurve1);

                globalLfoPhase += lfoPhaseInc * (double)globalLfoRateScale * (double)n;
                lfoDisplayPhase[0].store(
                    (float)(globalLfoPhase - std::floor(globalLfoPhase)),
                    std::memory_order_relaxed);

                if (lfoOneShot)
                {
                    if (globalLfoPhase >= 1.0)
                        globalLfoPhase = kOneShotEndPhase;
                }
                else if (globalLfoPhase >= 1.0)
                {
                    globalLfoPhase -= std::floor(globalLfoPhase);

                    if (sampleHoldLfo)
                    {
                        globalLfoRandomPrevious = globalLfoRandom;
                        globalLfoRandom = random.nextFloat() * 2.0f - 1.0f;
                    }
                    else if (smoothRandomLfo)
                    {
                        globalLfoRandom = globalLfoRandomTarget;
                        globalLfoRandomTarget = random.nextFloat() * 2.0f - 1.0f;
                    }
                }

                if (!lfoFree)
                {
                    globalLfoFadeGain =
                        std::min(1.0f, globalLfoFadeGain + globalLfoFadeInc * (float)n);

                    if (globalLfoFadingOut)
                    {
                        globalLfoOutGain =
                            std::max(0.0f, globalLfoOutGain - globalLfoOutInc * (float)n);

                        if (globalLfoOutGain <= 0.0f)
                            globalLfoFadingOut = false;
                    }
                }
            }

            monoLfoDiv2Norm =
                advanceDividedLfo(globalLfoDiv2, lfoPhaseInc * 0.5,
                                  globalLfoRateScale, n, lfoShape,
                                  sampleHoldLfo, smoothRandomLfo,
                                  globalLfoExponent, globalLfoRounding,
                                  dividedLfoRandom, &msegCurve1, lfoOneShot)
                * globalLfoFadeGain * globalLfoOutGain;
            monoLfoDiv4Norm =
                advanceDividedLfo(globalLfoDiv4, lfoPhaseInc * 0.25,
                                  globalLfoRateScale, n, lfoShape,
                                  sampleHoldLfo, smoothRandomLfo,
                                  globalLfoExponent, globalLfoRounding,
                                  dividedLfoRandom, &msegCurve1, lfoOneShot)
                * globalLfoFadeGain * globalLfoOutGain;

            monoLfoNorm = lfo * globalLfoFadeGain * globalLfoOutGain;
            monoLfoOctaves = monoLfoNorm * (lfoAmount / 100.0f) * 10.0f;
        }
        else if (lfoFree)
        {
            // Free poly LFOs share this continuously running clock as their
            // time base; each voice adds its own phase offset on note-on.
            const bool scopeFreePoly =
                scopeLfoMode == 1 && !scopeLfoIsGlobal && !scopeVoiceActive;
            float freeScopeSample = 0.0f;

            if (scopeFreePoly)
                freeScopeSample = freeLfoSample(
                    lfoShape, globalLfoPhase, lfoBaseExponent, lfoRound,
                    sampleHoldLfo, smoothRandomLfo, globalLfoRandom,
                    globalLfoRandomPrevious, globalLfoRandomTarget,
                    &msegCurve1);

            globalLfoPhase += lfoPhaseInc * (double) n;
            lfoDisplayPhase[0].store(
                (float)(globalLfoPhase - std::floor(globalLfoPhase)),
                std::memory_order_relaxed);

            if (lfoOneShot)
            {
                if (globalLfoPhase >= 1.0)
                    globalLfoPhase = kOneShotEndPhase;
            }
            else if (globalLfoPhase >= 1.0)
            {
                globalLfoPhase -= std::floor(globalLfoPhase);

                if (sampleHoldLfo)
                {
                    globalLfoRandomPrevious = globalLfoRandom;
                    globalLfoRandom = random.nextFloat() * 2.0f - 1.0f;
                }
                else if (smoothRandomLfo)
                {
                    globalLfoRandom = globalLfoRandomTarget;
                    globalLfoRandomTarget = random.nextFloat() * 2.0f - 1.0f;
                }
            }

            if (scopeFreePoly)
                pushScopeSample(freeScopeSample);
        }

        float monoLfo2Norm = 0.0f;
        float monoLfo2Octaves = 0.0f;
        float monoLfo2Div2Norm = 0.0f;
        float monoLfo2Div4Norm = 0.0f;

        if (lfo2Mono)
        {
            float lfo2 = 0.0f;
            const float globalLfo2Curve = juce::jlimit(
                -1.0f, 1.0f, lfo2Curve + globalLfo2RoundMod);
            const float globalLfo2Rounding = juce::jlimit(
                0.0f, 1.0f, lfo2Round + globalLfo2RoundMod);
            const float globalLfo2Exponent =
                globalLfo2RoundMod == 0.0f
                    ? lfo2BaseExponent
                    : lfoCurveExponent(lfo2Shape, globalLfo2Curve);
            const float globalLfo2FadeSec = juce::jlimit(
                0.0f, 7.5f, lfo2Fade + 7.5f * globalLfo2FadeMod);
            const float globalLfo2FadeInc =
                globalLfo2FadeSec > 0.0001f
                    ? 1.0f / (globalLfo2FadeSec * (float)currentSampleRate)
                    : 1.0f;
            const float globalLfo2OutSec = juce::jlimit(
                0.0f, 7.5f, lfo2FadeOut + 7.5f * globalLfo2FadeOutMod);
            const float globalLfo2OutInc =
                globalLfo2OutSec > 0.0001f
                    ? 1.0f / (globalLfo2OutSec * (float)currentSampleRate)
                    : 1.0f;
            if (!lfo2Free && globalLfo2DelayRemaining > 0.0f)
            {
                globalLfo2DelayRemaining -=
                    (float)n / (float)currentSampleRate;

                if (globalLfo2DelayRemaining < 0.0f)
                    globalLfo2DelayRemaining = 0.0f;

                globalLfo2Phase = 0.0;
                globalLfo2FadeGain = 0.0f;
                globalLfo2Div2.phase = 0.0;
                globalLfo2Div4.phase = 0.0;
            }
            else
            {
                if (lfo2Free)
                {
                    globalLfo2DelayRemaining = 0.0f;
                    globalLfo2FadeGain = 1.0f;
                    globalLfo2OutGain = 1.0f;
                    globalLfo2FadingOut = false;
                }

                if (sampleHoldLfo2)
                    lfo2 = sampleHoldValue(globalLfo2Random,
                                           globalLfo2RandomPrevious,
                                           globalLfo2Phase,
                                           juce::jlimit(0.0f, 1.0f,
                                                        lfo2Round + globalLfo2RoundMod));
                else if (smoothRandomLfo2)
                    lfo2 = globalLfo2Random
                           + (globalLfo2RandomTarget - globalLfo2Random)
                                 * (float)globalLfo2Phase;
                else
                    lfo2 = lfoShapeValueWithExponent(
                        lfo2Shape, globalLfo2Phase, globalLfo2Exponent,
                        globalLfo2Rounding, &msegCurve2);

                globalLfo2Phase += lfo2PhaseInc * (double)globalLfo2RateScale * (double)n;
                lfoDisplayPhase[1].store(
                    (float)(globalLfo2Phase - std::floor(globalLfo2Phase)),
                    std::memory_order_relaxed);

                if (lfo2OneShot)
                {
                    if (globalLfo2Phase >= 1.0)
                        globalLfo2Phase = kOneShotEndPhase;
                }
                else if (globalLfo2Phase >= 1.0)
                {
                    globalLfo2Phase -= std::floor(globalLfo2Phase);

                    if (sampleHoldLfo2)
                    {
                        globalLfo2RandomPrevious = globalLfo2Random;
                        globalLfo2Random = random.nextFloat() * 2.0f - 1.0f;
                    }
                    else if (smoothRandomLfo2)
                    {
                        globalLfo2Random = globalLfo2RandomTarget;
                        globalLfo2RandomTarget = random.nextFloat() * 2.0f - 1.0f;
                    }
                }

                if (!lfo2Free)
                {
                    globalLfo2FadeGain =
                        std::min(1.0f, globalLfo2FadeGain + globalLfo2FadeInc * (float)n);

                    if (globalLfo2FadingOut)
                    {
                        globalLfo2OutGain =
                            std::max(0.0f, globalLfo2OutGain - globalLfo2OutInc * (float)n);

                        if (globalLfo2OutGain <= 0.0f)
                            globalLfo2FadingOut = false;
                    }
                }
            }

            monoLfo2Div2Norm =
                advanceDividedLfo(globalLfo2Div2, lfo2PhaseInc * 0.5,
                                  globalLfo2RateScale, n, lfo2Shape,
                                  sampleHoldLfo2, smoothRandomLfo2,
                                  globalLfo2Exponent, globalLfo2Rounding,
                                  dividedLfoRandom, &msegCurve2, lfo2OneShot)
                * globalLfo2FadeGain * globalLfo2OutGain;
            monoLfo2Div4Norm =
                advanceDividedLfo(globalLfo2Div4, lfo2PhaseInc * 0.25,
                                  globalLfo2RateScale, n, lfo2Shape,
                                  sampleHoldLfo2, smoothRandomLfo2,
                                  globalLfo2Exponent, globalLfo2Rounding,
                                  dividedLfoRandom, &msegCurve2, lfo2OneShot)
                * globalLfo2FadeGain * globalLfo2OutGain;

            monoLfo2Norm = lfo2 * globalLfo2FadeGain * globalLfo2OutGain;
            monoLfo2Octaves = monoLfo2Norm * (lfo2Amount / 100.0f) * 10.0f;
        }
        else if (lfo2Free)
        {
            const bool scopeFreePoly =
                scopeLfoMode == 2 && !scopeLfoIsGlobal && !scopeVoiceActive;
            float freeScopeSample = 0.0f;

            if (scopeFreePoly)
                freeScopeSample = freeLfoSample(
                    lfo2Shape, globalLfo2Phase, lfo2BaseExponent, lfo2Round,
                    sampleHoldLfo2, smoothRandomLfo2, globalLfo2Random,
                    globalLfo2RandomPrevious, globalLfo2RandomTarget,
                    &msegCurve2);

            globalLfo2Phase += lfo2PhaseInc * (double) n;
            lfoDisplayPhase[1].store(
                (float)(globalLfo2Phase - std::floor(globalLfo2Phase)),
                std::memory_order_relaxed);

            if (lfo2OneShot)
            {
                if (globalLfo2Phase >= 1.0)
                    globalLfo2Phase = kOneShotEndPhase;
            }
            else if (globalLfo2Phase >= 1.0)
            {
                globalLfo2Phase -= std::floor(globalLfo2Phase);

                if (sampleHoldLfo2)
                {
                    globalLfo2RandomPrevious = globalLfo2Random;
                    globalLfo2Random = random.nextFloat() * 2.0f - 1.0f;
                }
                else if (smoothRandomLfo2)
                {
                    globalLfo2Random = globalLfo2RandomTarget;
                    globalLfo2RandomTarget = random.nextFloat() * 2.0f - 1.0f;
                }
            }

            if (scopeFreePoly)
                pushScopeSample(freeScopeSample);
        }

        float monoLfo3Norm = 0.0f;
        float monoLfo3Octaves = 0.0f;
        float monoLfo3Div2Norm = 0.0f;
        float monoLfo3Div4Norm = 0.0f;

        if (lfo3Mono)
        {
            float lfo3 = 0.0f;
            const float globalLfo3Curve = juce::jlimit(
                -1.0f, 1.0f, lfo3Curve + globalLfo3RoundMod);
            const float globalLfo3Rounding = juce::jlimit(
                0.0f, 1.0f, lfo3Round + globalLfo3RoundMod);
            const float globalLfo3Exponent =
                globalLfo3RoundMod == 0.0f
                    ? lfo3BaseExponent
                    : lfoCurveExponent(lfo3Shape, globalLfo3Curve);
            const float globalLfo3FadeSec = juce::jlimit(
                0.0f, 7.5f, lfo3Fade + 7.5f * globalLfo3FadeMod);
            const float globalLfo3FadeInc =
                globalLfo3FadeSec > 0.0001f
                    ? 1.0f / (globalLfo3FadeSec * (float)currentSampleRate)
                    : 1.0f;
            const float globalLfo3OutSec = juce::jlimit(
                0.0f, 7.5f, lfo3FadeOut + 7.5f * globalLfo3FadeOutMod);
            const float globalLfo3OutInc =
                globalLfo3OutSec > 0.0001f
                    ? 1.0f / (globalLfo3OutSec * (float)currentSampleRate)
                    : 1.0f;
            if (!lfo3Free && globalLfo3DelayRemaining > 0.0f)
            {
                globalLfo3DelayRemaining -=
                    (float)n / (float)currentSampleRate;

                if (globalLfo3DelayRemaining < 0.0f)
                    globalLfo3DelayRemaining = 0.0f;

                globalLfo3Phase = 0.0;
                globalLfo3FadeGain = 0.0f;
                globalLfo3Div2.phase = 0.0;
                globalLfo3Div4.phase = 0.0;
            }
            else
            {
                if (lfo3Free)
                {
                    globalLfo3DelayRemaining = 0.0f;
                    globalLfo3FadeGain = 1.0f;
                    globalLfo3OutGain = 1.0f;
                    globalLfo3FadingOut = false;
                }

                if (sampleHoldLfo3)
                    lfo3 = sampleHoldValue(globalLfo3Random,
                                           globalLfo3RandomPrevious,
                                           globalLfo3Phase,
                                           juce::jlimit(0.0f, 1.0f,
                                                        lfo3Round + globalLfo3RoundMod));
                else if (smoothRandomLfo3)
                    lfo3 = globalLfo3Random
                           + (globalLfo3RandomTarget - globalLfo3Random)
                                 * (float)globalLfo3Phase;
                else
                    lfo3 = lfoShapeValueWithExponent(
                        lfo3Shape, globalLfo3Phase, globalLfo3Exponent,
                        globalLfo3Rounding, &msegCurve3);

                globalLfo3Phase += lfo3PhaseInc * (double)globalLfo3RateScale * (double)n;
                lfoDisplayPhase[2].store(
                    (float)(globalLfo3Phase - std::floor(globalLfo3Phase)),
                    std::memory_order_relaxed);

                if (lfo3OneShot)
                {
                    if (globalLfo3Phase >= 1.0)
                        globalLfo3Phase = kOneShotEndPhase;
                }
                else if (globalLfo3Phase >= 1.0)
                {
                    globalLfo3Phase -= std::floor(globalLfo3Phase);

                    if (sampleHoldLfo3)
                    {
                        globalLfo3RandomPrevious = globalLfo3Random;
                        globalLfo3Random = lfo3Rng.nextFloat() * 2.0f - 1.0f;
                    }
                    else if (smoothRandomLfo3)
                    {
                        globalLfo3Random = globalLfo3RandomTarget;
                        globalLfo3RandomTarget = lfo3Rng.nextFloat() * 2.0f - 1.0f;
                    }
                }

                if (!lfo3Free)
                {
                    globalLfo3FadeGain =
                        std::min(1.0f, globalLfo3FadeGain + globalLfo3FadeInc * (float)n);

                    if (globalLfo3FadingOut)
                    {
                        globalLfo3OutGain =
                            std::max(0.0f, globalLfo3OutGain - globalLfo3OutInc * (float)n);

                        if (globalLfo3OutGain <= 0.0f)
                            globalLfo3FadingOut = false;
                    }
                }
            }

            monoLfo3Div2Norm =
                advanceDividedLfo(globalLfo3Div2, lfo3PhaseInc * 0.5,
                                  globalLfo3RateScale, n, lfo3Shape,
                                  sampleHoldLfo3, smoothRandomLfo3,
                                  globalLfo3Exponent, globalLfo3Rounding,
                                  lfo3DividedRng, &msegCurve3, lfo3OneShot)
                * globalLfo3FadeGain * globalLfo3OutGain;
            monoLfo3Div4Norm =
                advanceDividedLfo(globalLfo3Div4, lfo3PhaseInc * 0.25,
                                  globalLfo3RateScale, n, lfo3Shape,
                                  sampleHoldLfo3, smoothRandomLfo3,
                                  globalLfo3Exponent, globalLfo3Rounding,
                                  lfo3DividedRng, &msegCurve3, lfo3OneShot)
                * globalLfo3FadeGain * globalLfo3OutGain;

            monoLfo3Norm = lfo3 * globalLfo3FadeGain * globalLfo3OutGain;
            monoLfo3Octaves = monoLfo3Norm * (lfo3Amount / 100.0f) * 10.0f;
        }
        else if (lfo3Free)
        {
            const bool scopeFreePoly =
                scopeLfoMode == 3 && !scopeLfoIsGlobal && !scopeVoiceActive;
            float freeScopeSample = 0.0f;

            if (scopeFreePoly)
                freeScopeSample = freeLfoSample(
                    lfo3Shape, globalLfo3Phase, lfo3BaseExponent, lfo3Round,
                    sampleHoldLfo3, smoothRandomLfo3, globalLfo3Random,
                    globalLfo3RandomPrevious, globalLfo3RandomTarget,
                    &msegCurve3);

            globalLfo3Phase += lfo3PhaseInc * (double) n;
            lfoDisplayPhase[2].store(
                (float)(globalLfo3Phase - std::floor(globalLfo3Phase)),
                std::memory_order_relaxed);

            if (lfo3OneShot)
            {
                if (globalLfo3Phase >= 1.0)
                    globalLfo3Phase = kOneShotEndPhase;
            }
            else if (globalLfo3Phase >= 1.0)
            {
                globalLfo3Phase -= std::floor(globalLfo3Phase);

                if (sampleHoldLfo3)
                {
                    globalLfo3RandomPrevious = globalLfo3Random;
                    globalLfo3Random = lfo3Rng.nextFloat() * 2.0f - 1.0f;
                }
                else if (smoothRandomLfo3)
                {
                    globalLfo3Random = globalLfo3RandomTarget;
                    globalLfo3RandomTarget = lfo3Rng.nextFloat() * 2.0f - 1.0f;
                }
            }

            if (scopeFreePoly)
                pushScopeSample(freeScopeSample);
        }

        // A mono/global LFO keeps going without notes, so its scope trace must
        // be recorded without an active voice as well. Otherwise it looks
        // frozen and only moves while a key is held.
        if (scopeLfoMode > 0 && scopeLfoIsGlobal)
        {
            if (scopeLfoMode == 1)
                pushScopeSample(monoLfoNorm);
            else if (scopeLfoMode == 2)
                pushScopeSample(monoLfo2Norm);
            else if (scopeLfoMode == 3)
                pushScopeSample(monoLfo3Norm);
        }

        // Evaluate the per-voice LFOs (with lockstep sharing) once per chunk.
        lfoSettings.monoLfoNorm = monoLfoNorm;
        lfoSettings.monoLfoOctaves = monoLfoOctaves;
        lfoSettings.monoLfoDiv2Norm = monoLfoDiv2Norm;
        lfoSettings.monoLfoDiv4Norm = monoLfoDiv4Norm;
        lfoSettings.monoLfo2Norm = monoLfo2Norm;
        lfoSettings.monoLfo2Octaves = monoLfo2Octaves;
        lfoSettings.monoLfo2Div2Norm = monoLfo2Div2Norm;
        lfoSettings.monoLfo2Div4Norm = monoLfo2Div4Norm;
        lfoSettings.monoLfo3Norm = monoLfo3Norm;
        lfoSettings.monoLfo3Octaves = monoLfo3Octaves;
        lfoSettings.monoLfo3Div2Norm = monoLfo3Div2Norm;
        lfoSettings.monoLfo3Div4Norm = monoLfo3Div4Norm;

        const int chunkLastActiveVoice =
            chunkActiveCount > 0 ? chunkActive[chunkActiveCount - 1] : -1;
        const bool multiLiveUsesScopeVoice =
            scopeVoiceIndex >= 0 && scopeVoiceIndex < maxVoices
            && voices[scopeVoiceIndex].active;
        const int multiPublishVoice =
            multiLiveUsesScopeVoice ? scopeVoiceIndex : chunkLastActiveVoice;
        const float driveGainCurrentAtChunkStart =
            driveGainSmooth.getCurrentValue();

        for (int i = 0; i < n; ++i)
        {
            chunkAmpSat[(size_t) i] = ampSatSmooth.getNextValue();
            chunkDriveG[(size_t) i] = driveGainSmooth.getNextValue();
            chunkOscTrimG[(size_t) i] = oscTrimSmooth.getNextValue();

            if (testSine)
            {
                chunkTestSignal[(size_t) i] =
                    0.9f * (float) std::sin(testSignalPhase);
                testSignalPhase += 2.0 * M_PI * testSineHz / currentSampleRate;

                if (testSignalPhase >= 2.0 * M_PI)
                    testSignalPhase -= 2.0 * M_PI;
            }
            else
            {
                chunkTestSignal[(size_t) i] = 0.0f;
            }
        }

        voiceInternalStereo.fill(false);

        bool presetFadeOut =
            presetFadeRequested.load(std::memory_order_relaxed);

        if (presetFadeOut)
        {
            const int fadeAgeLimit =
                (int) (currentSampleRate * 0.25) + 1;

            if (presetFadeOutAgeSamples < fadeAgeLimit)
                presetFadeOutAgeSamples = juce::jmin(
                    fadeAgeLimit, presetFadeOutAgeSamples + n);

            // Safety net: if the editor disappears mid-change, never stay
            // muted. The age saturates at the limit so a stale request can
            // never overflow the sample counter.
            if (presetFadeOutAgeSamples >= fadeAgeLimit)
                presetFadeOut = false;
        }
        else
        {
            presetFadeOutAgeSamples = 0;
        }

        if (presetFadeOut != presetFadeOutActive)
        {
            presetFadeOutActive = presetFadeOut;
            presetFadeSmooth.setTargetValue(presetFadeOut ? 0.0f : 1.0f);
        }

        auto renderGroup = [&](int groupIndex)
        {
            int chunkActive[kMaxVoices];
            int chunkActiveCount = 0;
            {
                const int groupVoiceCount =
                    stackGroupVoiceCount[(size_t) groupIndex];

                for (int gi = 0; gi < groupVoiceCount; ++gi)
                {
                    const int vi = stackGroupVoices[(size_t) groupIndex]
                                                   [(size_t) gi];

                    if (voices[(size_t) vi].active)
                        chunkActive[chunkActiveCount++] = vi;
                }
            }

            std::array<CoeffMakerSnapshot, kMaxVoices> coeffGroups;
            std::array<int, kMaxVoices> coeffGroupOfVoice;
            std::array<int, kMaxVoices> filterEnvLeader;
            std::array<int, kMaxVoices> auxEnvLeader;
            std::array<float, kMaxVoices> chunkFilterEnvValue;
            std::array<MakeupCacheEntry, 4> makeupCache;
            std::array<FilterPack, kMaxVoices> filterPacks;
            std::array<int, kMaxVoices> voicePackIndex;
            std::array<int, kMaxVoices> ampEnvGroup;
            std::array<bool, kMaxVoices> ampEnvPrecomputed;
            std::array<std::array<float, filterChunk>, kMaxVoices> ampEnvValues;
            std::array<std::array<bool, filterChunk>, kMaxVoices> ampEnvActive;

            // Evaluate the per-voice LFOs (with lockstep sharing) once per chunk.
            evaluateChunkLfos(n, chunkActive, chunkActiveCount, lfoSettings,
                              chunkLfoValues, groupIndex == driverGroupIndex);


#if defined(KLANG_CLAP_PROTOTYPE) && KLANG_CLAP_PROTOTYPE
        const auto clapEffectiveEnvTime =
            [](float base, const juce::NormalisableRange<float>& range,
               float delta)
        {
            if (delta == 0.0f)
                return base;
            const float norm = juce::jlimit(
                0.0f, 1.0f, range.convertTo0to1(base) + delta);
            return range.convertFrom0to1(norm);
        };
        constexpr uint64_t kClapFilterEnvMask =
            Voice::clapBit(Voice::CT_FilterAttack)
            | Voice::clapBit(Voice::CT_FilterDecay)
            | Voice::clapBit(Voice::CT_FilterSustain)
            | Voice::clapBit(Voice::CT_FilterRelease);
        constexpr uint64_t kClapAmpEnvMask =
            Voice::clapBit(Voice::CT_AmpAttack)
            | Voice::clapBit(Voice::CT_AmpDecay)
            | Voice::clapBit(Voice::CT_AmpSustain)
            | Voice::clapBit(Voice::CT_AmpRelease);
        constexpr uint64_t kClapAuxEnvMask =
            Voice::clapBit(Voice::CT_AuxAttack)
            | Voice::clapBit(Voice::CT_AuxDecay)
            | Voice::clapBit(Voice::CT_AuxSustain)
            | Voice::clapBit(Voice::CT_AuxRelease);
        const std::array<float, 4> clapBaseFilterEnv{ fA, fD, fS, fR };
        const std::array<float, 4> clapBaseAmpEnv{ aA, aD, aS, aR };
        const std::array<float, 4> clapBaseAuxEnv{ xA, xD, xS, xR };

        for (int ai = 0; ai < chunkActiveCount; ++ai)
        {
            const int vi = chunkActive[ai];
            auto& v = voices[(size_t)vi];
            const uint64_t clapMask = v.clapModMask;
            const bool clapEnvActive =
                (clapMask & (kClapFilterEnvMask | kClapAmpEnvMask
                             | kClapAuxEnvMask)) != 0;

            if (!clapEnvActive && !v.clapEnvModActive)
                continue;

            if ((clapMask & kClapFilterEnvMask) != 0
                || v.lastClapFilterEnv != clapBaseFilterEnv)
            {
                const float vfA = clapEffectiveEnvTime(
                    fA, clapFilterAttackRange,
                    v.clapMod[(size_t)Voice::CT_FilterAttack]);
                const float vfD = clapEffectiveEnvTime(
                    fD, clapFilterDecayRange,
                    v.clapMod[(size_t)Voice::CT_FilterDecay]);
                const float vfS = juce::jlimit(
                    0.0f, 1.0f,
                    fS + v.clapMod[(size_t)Voice::CT_FilterSustain]);
                const float vfR = clapEffectiveEnvTime(
                    fR, clapFilterReleaseRange,
                    v.clapMod[(size_t)Voice::CT_FilterRelease]);

                const std::array<float, 4> nextFilterEnv{ vfA, vfD, vfS, vfR };
                if (nextFilterEnv != v.lastClapFilterEnv)
                {
                    v.filterEnv.setParameters({ vfA, vfD, vfS, vfR });
                    v.lastClapFilterEnv = nextFilterEnv;
                }
            }

            if ((clapMask & kClapAmpEnvMask) != 0
                || v.lastClapAmpEnv != clapBaseAmpEnv)
            {
                const float vaA = clapEffectiveEnvTime(
                    aA, clapAmpAttackRange,
                    v.clapMod[(size_t)Voice::CT_AmpAttack]);
                const float vaD = clapEffectiveEnvTime(
                    aD, clapAmpDecayRange,
                    v.clapMod[(size_t)Voice::CT_AmpDecay]);
                const float vaS = juce::jlimit(
                    0.0f, 1.0f,
                    aS + v.clapMod[(size_t)Voice::CT_AmpSustain]);
                const float vaR = clapEffectiveEnvTime(
                    aR, clapAmpReleaseRange,
                    v.clapMod[(size_t)Voice::CT_AmpRelease]);

                const std::array<float, 4> nextAmpEnv{ vaA, vaD, vaS, vaR };
                if (nextAmpEnv != v.lastClapAmpEnv)
                {
                    v.env.setParameters({ vaA, vaD, vaS, vaR });
                    v.lastClapAmpEnv = nextAmpEnv;
                }
            }

            if ((clapMask & kClapAuxEnvMask) != 0
                || v.lastClapAuxEnv != clapBaseAuxEnv)
            {
                const float vxA = clapEffectiveEnvTime(
                    xA, clapAuxAttackRange,
                    v.clapMod[(size_t)Voice::CT_AuxAttack]);
                const float vxD = clapEffectiveEnvTime(
                    xD, clapAuxDecayRange,
                    v.clapMod[(size_t)Voice::CT_AuxDecay]);
                const float vxS = juce::jlimit(
                    0.0f, 1.0f,
                    xS + v.clapMod[(size_t)Voice::CT_AuxSustain]);
                const float vxR = clapEffectiveEnvTime(
                    xR, clapAuxReleaseRange,
                    v.clapMod[(size_t)Voice::CT_AuxRelease]);
                const std::array<float, 4> nextAuxEnv{ vxA, vxD, vxS, vxR };
                if (nextAuxEnv != v.lastClapAuxEnv)
                {
                    v.auxEnv.setParameters({ vxA, vxD, vxS, vxR });
                    v.lastClapAuxEnv = nextAuxEnv;
                }
            }

            v.clapEnvModActive = clapEnvActive;
        }
#endif

        // Unison voices share identical filter parameters and smoothing state,
        // so MakeCoeffs only needs to run once per unique state per chunk.
        int coeffGroupCount = 0;
        coeffGroupOfVoice.fill(-1);

        // Share the per-chunk filter/aux envelope advance between voices that
        // start the chunk with an identical envelope state (unison lockstep).
        filterEnvLeader.fill(-1);
        auxEnvLeader.fill(-1);

        if (envSharingDisabled)
        {
            for (int ai = 0; ai < chunkActiveCount; ++ai)
            {
                const int vi = chunkActive[ai];
                auto& v = voices[(size_t)vi];

                const float value = v.filterEnv.getNextSample();

                for (int s = 1; s < n; ++s)
                    v.filterEnv.getNextSample();

                chunkFilterEnvValue[(size_t)vi] = value;

                for (int s = 0; s < n; ++s)
                    v.auxEnv.getNextSample();
            }
        }
        else
        {
            std::array<int, kMaxVoices> filterLeaders{};
            std::array<int, kMaxVoices> auxLeaders{};
            int filterLeaderCount = 0;
            int auxLeaderCount = 0;

            for (int ai = 0; ai < chunkActiveCount; ++ai)
            {
                const int vi = chunkActive[ai];

                int found = -1;

                for (int g = 0; g < filterLeaderCount; ++g)
                {
                    const int leader = filterLeaders[(size_t)g];

                    if (voices[(size_t)vi].filterEnv.sameState(
                            voices[(size_t)leader].filterEnv))
                    {
                        found = leader;
                        break;
                    }
                }

                if (found < 0)
                {
                    filterLeaders[(size_t)filterLeaderCount++] = vi;
                    found = vi;
                }

                filterEnvLeader[(size_t)vi] = found;

                found = -1;

                for (int g = 0; g < auxLeaderCount; ++g)
                {
                    const int leader = auxLeaders[(size_t)g];

                    if (voices[(size_t)vi].auxEnv.sameState(
                            voices[(size_t)leader].auxEnv))
                    {
                        found = leader;
                        break;
                    }
                }

                if (found < 0)
                {
                    auxLeaders[(size_t)auxLeaderCount++] = vi;
                    found = vi;
                }

                auxEnvLeader[(size_t)vi] = found;
            }

            for (int ai = 0; ai < chunkActiveCount; ++ai)
            {
                const int vi = chunkActive[ai];
                auto& v = voices[(size_t)vi];
                const int fl = filterEnvLeader[(size_t)vi];

                if (fl == vi)
                {
                    const float value = v.filterEnv.getNextSample();

                    for (int s = 1; s < n; ++s)
                        v.filterEnv.getNextSample();

                    chunkFilterEnvValue[(size_t)vi] = value;
                }
                else
                {
                    v.filterEnv.copyStateFrom(voices[(size_t)fl].filterEnv);
                    chunkFilterEnvValue[(size_t)vi] =
                        chunkFilterEnvValue[(size_t)fl];
                }

                const int xl = auxEnvLeader[(size_t)vi];

                if (xl == vi)
                {
                    for (int s = 0; s < n; ++s)
                        v.auxEnv.getNextSample();
                }
                else
                {
                    v.auxEnv.copyStateFrom(voices[(size_t)xl].auxEnv);
                }
            }
        }

        int makeupCacheCount = 0;

        for (int ai = 0; ai < chunkActiveCount; ++ai)
        {
            const int vi = chunkActive[ai];
            auto& v = voices[vi];

            const float filterEnvValue = chunkFilterEnvValue[(size_t)vi];

            const VoiceLfoValues& chunkLfo = chunkLfoValues[(size_t)vi];
            const float lfoNorm = chunkLfo.lfoNorm;
            const float lfoOctaves = chunkLfo.lfoOctaves;
            const float lfo2Norm = chunkLfo.lfo2Norm;
            const float lfo2Octaves = chunkLfo.lfo2Octaves;
            const float lfo3Norm = chunkLfo.lfo3Norm;
            const float lfo3Octaves = chunkLfo.lfo3Octaves;
            const float lfoDiv2Norm = chunkLfo.lfoDiv2Norm;
            const float lfoDiv4Norm = chunkLfo.lfoDiv4Norm;
            const float lfo2Div2Norm = chunkLfo.lfo2Div2Norm;
            const float lfo2Div4Norm = chunkLfo.lfo2Div4Norm;
            const float lfo3Div2Norm = chunkLfo.lfo3Div2Norm;
            const float lfo3Div4Norm = chunkLfo.lfo3Div4Norm;

            if (scopeLfoMode > 0 && !scopeLfoIsGlobal
                && vi == scopeVoiceIndex)
            {
                if (scopeLfoMode == 1)
                    pushScopeSample(lfoNorm);
                else if (scopeLfoMode == 2)
                    pushScopeSample(lfo2Norm);
                else if (scopeLfoMode == 3)
                    pushScopeSample(lfo3Norm);
            }

            v.lfoAmpSmooth.setTargetValue(lfoNorm * (lfoToAmp / 100.0f));
            v.lfo2AmpSmooth.setTargetValue(lfo2Norm * (lfo2ToAmp / 100.0f));
            v.lfo3AmpSmooth.setTargetValue(lfo3Norm * (lfo3ToAmp / 100.0f));

            float harmonicsMod = 0.0f;
            float timbreMod = 0.0f;
            float morphMod = 0.0f;
            float cutoffMod = 0.0f;
            float resonanceMod = 0.0f;
            float panMod = 0.0f;
            float pitchMod = seqPitchBase;
            float ampMod = 0.0f;
            float triggerMod = oscTriggerBase;
            float noiseMod = 0.0f;
            float noiseFilterMod = 0.0f;
            float fineMod = 0.0f;
            float lfoRateMod = 0.0f;
            float lfo2RateMod = 0.0f;
            float lfo3RateMod = 0.0f;
            float lfoRoundMod = 0.0f;
            float lfo2RoundMod = 0.0f;
            float lfo3RoundMod = 0.0f;
            float envAStrengthMod = envAmpStrengthBase;
            float envFStrengthMod = envFilterStrengthBase;
            float envXStrengthMod = envAuxStrengthBase;
            float glideTimeMod = 0.0f;
            float seqRangeMod = 0.0f;
            float notesMod = seqNotesBase;
            float detuneMod = 0.0f;
            float spreadMod = 0.0f;
            float coarseMod = 0.0f;
            float colorMod = 0.0f;
            float fmMod = oscFmBase;
            float bendRangeMod = 0.0f;
            float driveMod = 0.0f;
            float lfoDelayMod = 0.0f;
            float lfoFadeMod = 0.0f;
            float lfoFadeOutMod = 0.0f;
            float lfo2DelayMod = 0.0f;
            float lfo2FadeMod = 0.0f;
            float lfo2FadeOutMod = 0.0f;
            float lfo3DelayMod = 0.0f;
            float lfo3FadeMod = 0.0f;
            float lfo3FadeOutMod = 0.0f;
            float plaitsDecayMod = 0.0f;
            float plaitsLpgColourMod = 0.0f;
            float plaitsLevelMod = 0.0f;
            float plaitsFmAmountMod = 0.0f;
            float plaitsTimbreAmountMod = 0.0f;
            float plaitsMorphAmountMod = 0.0f;
            float auxOscLevelMod = 0.0f;
            std::array<float, 3> envAttackMod{};
            std::array<float, 3> envDecayMod{};
            std::array<float, 3> envSustainMod{};
            std::array<float, 3> envReleaseMod{};
            std::array<float, 3> envTrigMod{ envAmpTrigBase, envFilterTrigBase,
                                             envAuxTrigBase };

            // Tape destinations are block-level; accumulate per voice and
            // hand the value of the most recent voice to the master chain.
            float tapeDriveModValue = 0.0f;
            float tapeSatModValue = 0.0f;
            float tapeBiasModValue = 0.0f;
            float tapeInGainModValue = 0.0f;
            float tapeOutGainModValue = 0.0f;
            float wowDepthModValue = 0.0f;
            float wowRateModValue = 0.0f;
            float wowVarModValue = 0.0f;
            float wowDriftModValue = 0.0f;
            float flutterDepthModValue = 0.0f;
            float flutterRateModValue = 0.0f;

            if (modEnabledCount > 0)
            {
            std::array<float, kMaxModPlans> sourceValues;
            std::array<float, kMaxModPlans> uniqueSourceValues;

            for (int ui = 0; ui < modUniqueSourceCount; ++ui)
            {
                float sourceValue = 0.0f;

                switch (modUniqueSources[(size_t)ui])
                {
                case 1:     // AT
                    sourceValue = inputcurve::apply(
                        aftertouch, inputCurveShapes[(size_t) inputcurve::kAftertouch],
                        inputCurveAmounts[(size_t) inputcurve::kAftertouch],
                        inputCurveStretches[(size_t) inputcurve::kAftertouch]);
                    break;
                case 2:     // ENV Amp
                    sourceValue = v.env.currentLevel() * v.envAStrength;
                    break;
                case 3:     // ENV Filter
                    sourceValue = filterEnvValue * v.envFStrength;
                    break;
                case 4:     // LFO
                    sourceValue = lfoNorm * v.lfoStrength;
                    break;
                case 5:     // MODW
                    sourceValue = inputcurve::apply(
                        modWheel, inputCurveShapes[(size_t) inputcurve::kModWheel],
                        inputCurveAmounts[(size_t) inputcurve::kModWheel],
                        inputCurveStretches[(size_t) inputcurve::kModWheel]);
                    break;
                case 6:     // RAND+- (bipolar -1..+1)
                    sourceValue = v.random1Value;
                    break;
                case 16:    // RAND+ (same value mapped to 0..+1)
                    sourceValue = v.random1Value * 0.5f + 0.5f;
                    break;
                case 7:     // SEQ
                case 8:     // SEQ T
                    sourceValue = seqValue;
                    break;
                case 9:     // VEL
                    sourceValue = v.velocity;
                    break;
                case 10:    // LFO2
                    sourceValue = lfo2Norm * v.lfo2Strength;
                    break;
                case 11:    // ENV AUX
                    sourceValue = v.auxEnv.currentLevel() * v.envXStrength;
                    break;
                case 12:    // LFO1/2
                    sourceValue = lfoDiv2Norm * v.lfoStrength;
                    break;
                case 13:    // LFO1/4
                    sourceValue = lfoDiv4Norm * v.lfoStrength;
                    break;
                case 14:    // LFO2/2
                    sourceValue = lfo2Div2Norm * v.lfo2Strength;
                    break;
                case 15:    // LFO2/4
                    sourceValue = lfo2Div4Norm * v.lfo2Strength;
                    break;
                case 17:    // Pitch bend (-1..+1, smoothed, shaped)
                    sourceValue = inputcurve::apply(
                        pitchBendNorm, inputCurveShapes[(size_t) inputcurve::kPitchBend],
                        inputCurveAmounts[(size_t) inputcurve::kPitchBend],
                        inputCurveStretches[(size_t) inputcurve::kPitchBend]);
                    break;
                case 18:    // Constant +1 (manual offset via Amount)
                    sourceValue = 1.0f;
                    break;
                case 24:
                case 25:
                case 26:
                {
                    const auto* macroValue =
                        cachedParam.p_macro[(size_t) (modUniqueSources[(size_t) ui] - 24)];
                    sourceValue = macroValue != nullptr ? macroValue->load() : 0.0f;
                    break;
                }
                case 19:    // LFO3
                    sourceValue = lfo3Norm * v.lfo3Strength;
                    break;
                case 20:    // LFO3/2
                    sourceValue = lfo3Div2Norm * v.lfo3Strength;
                    break;
                case 21:    // LFO3/4
                    sourceValue = lfo3Div4Norm * v.lfo3Strength;
                    break;
                case 22:    // MIDI expression pedal (CC 11)
                    sourceValue = inputcurve::apply(
                        expressionNorm,
                        inputCurveShapes[(size_t) inputcurve::kExpression],
                        inputCurveAmounts[(size_t) inputcurve::kExpression],
                        inputCurveStretches[(size_t) inputcurve::kExpression]);
                    break;
                case 23:    // MIDI foot controller (CC 4)
                    sourceValue = inputcurve::apply(
                        footNorm,
                        inputCurveShapes[(size_t) inputcurve::kFoot],
                        inputCurveAmounts[(size_t) inputcurve::kFoot],
                        inputCurveStretches[(size_t) inputcurve::kFoot]);
                    break;
                default:
                    break;
                }

                uniqueSourceValues[(size_t)ui] = sourceValue;
            }

            for (int mi = 0; mi < modEnabledCount; ++mi)
                sourceValues[(size_t)mi] =
                    uniqueSourceValues[(size_t)modSlots[(size_t)mi].sourceIndex];

            // Publish the live source value per matrix slot for the editor's
            // live modulation view (SHOW on Multi rows and the Amount-slider
            // hover/drag preview on normal rows).
            for (int m = 0; m < kMultiSlotCount; ++m)
            {
                float live = 0.0f;

                if (modEnabled[(size_t) m] && modSource[(size_t) m] != 0)
                {
                    for (int ui = 0; ui < modUniqueSourceCount; ++ui)
                        if (modUniqueSources[(size_t) ui]
                            == modSource[(size_t) m])
                        {
                            live = juce::jlimit(
                                -1.0f, 1.0f,
                                uniqueSourceValues[(size_t) ui]);
                            break;
                        }
                }

                if (vi == multiPublishVoice)
                    multiLiveSource[(size_t) m].store(
                        live, std::memory_order_relaxed);
            }

            std::array<float, 10> amountMod;

            if (modUsesAmountTargets)
            {
                amountMod.fill(0.0f);

                for (int ki = 0; ki < modEnabledCount; ++ki)
                {
                    const auto& slot = modSlots[(size_t)ki];

                    if (slot.dest >= kModAmountDestFirst
                        && slot.dest <= kModAmountDestLast)
                        amountMod[(size_t)(slot.dest - kModAmountDestFirst)] +=
                            sourceValues[(size_t)ki] * slot.amount;
                }
            }

            for (int mi = 0; mi < modEnabledCount; ++mi)
            {
                const auto& slot = modSlots[(size_t)mi];

                if (slot.seqNoteDest)
                    continue;

                const float rawAmount =
                    slot.amount
                    + (modUsesAmountTargets
                           ? amountMod[(size_t)slot.physical]
                           : 0.0f);
                const float effectiveAmount =
                    juce::jlimit(-1.0f, 1.0f, rawAmount);
                const float value = sourceValues[(size_t)mi] * effectiveAmount;
                const int dest = slot.dest;

                if (dest >= kMatrixDestFirst && dest <= kModDestStableIdMax)
                {
                    const int di = dest - kMatrixDestFirst;

                    if (di >= 0 && di < kMatrixDestSlots
                        && vi == scopeVoiceIndex)
                    {
                        const auto* spec = matrixDestSpecForId(dest);

                        if (spec != nullptr)
                        {
                            if (spec->kind == 0)
                                directMatrixValues[(size_t) di] += value;
                            else
                                matrixDestValues[(size_t) di] += value;
                        }
                    }

                    continue;
                }

                if (dest >= kEnvDestFirst && dest <= kEnvDestLast)
                {
                    const int envIndex = (dest - kEnvDestFirst) / 5;
                    const int envParam = (dest - kEnvDestFirst) % 5;

                    switch (envParam)
                    {
                    case 0:
                        envAttackMod[(size_t)envIndex] += value;
                        break;
                    case 1:
                        envDecayMod[(size_t)envIndex] += value;
                        break;
                    case 2:
                        envSustainMod[(size_t)envIndex] += value;
                        break;
                    case 3:
                        envReleaseMod[(size_t)envIndex] += value;
                        break;
                    case 4:
                        envTrigMod[(size_t)envIndex] += value;
                        break;
                    default:
                        break;
                    }

                    continue;
                }

                switch (dest)
                {
                case 1:    // Amp
                    ampMod += value;
                    break;
                case 2:    // Cutoff
                    cutoffMod += value;
                    break;
                case 3:    // ENV Amp
                    envAStrengthMod += value;
                    break;
                case 4:    // ENV Filter
                    envFStrengthMod += value;
                    break;
                case 5:    // Fine
                    fineMod += value;
                    break;
                case 6:    // Harmonics
                    harmonicsMod += value;
                    break;
                case 8:    // Morph
                    morphMod += value;
                    break;
                case 9:    // Noise
                    noiseMod += value;
                    break;
                case 47:   // Noise Filter
                    noiseFilterMod += value;
                    break;
                case 10:    // Notes
                    notesMod += value;
                    break;
                case 11:    // Pan
                    panMod += value;
                    break;
                case 12:    // Pitch
                    pitchMod += value;
                    break;
                case 13:    // Range
                    seqRangeMod += value;
                    break;
                case 15:    // Resonance
                    resonanceMod += value;
                    break;
                case 16:    // Timbre
                    timbreMod += value;
                    break;
                case 17:    // Time
                    glideTimeMod += value;
                    break;
                case 18:    // Trigger
                    triggerMod += value;
                    break;
                case 19:    // Detune
                    detuneMod += value * 100.0f;
                    break;
                case 7:     // Braids Coarse (quantised)
                    coarseMod += value;
                    break;
                case 14:    // Braids Color
                    colorMod += value;
                    break;
                case 20:    // Braids FM (continuous pitch)
                    fmMod += value;
                    break;
                case 21:    // ENV AUX
                    envXStrengthMod += value;
                    break;
                case 22:    // LFO1Ramp
                    lfoRateMod += value;
                    break;
                case 23:    // LFO2Ramp
                    lfo2RateMod += value;
                    break;
                case 24:    // LFO1Shape
                    lfoRoundMod += value;
                    break;
                case 25:    // LFO2Shape
                    lfo2RoundMod += value;
                    break;
                case 36:    // Tape Drive
                    tapeDriveModValue += value;
                    break;
                case 37:    // Tape Sat
                    tapeSatModValue += value;
                    break;
                case 38:    // Tape Bias
                    tapeBiasModValue += value;
                    break;
                case 39:    // Tape In
                    tapeInGainModValue += value;
                    break;
                case 40:    // Tape Out
                    tapeOutGainModValue += value;
                    break;
                case 41:    // Wow Depth
                    wowDepthModValue += value;
                    break;
                case 42:    // Wow Rate
                    wowRateModValue += value;
                    break;
                case 43:    // Wow Var
                    wowVarModValue += value;
                    break;
                case 44:    // Wow Drift
                    wowDriftModValue += value;
                    break;
                case 45:    // Flut Depth
                    flutterDepthModValue += value;
                    break;
                case 46:    // Flut Rate
                    flutterRateModValue += value;
                    break;
                case 63:    // Bend Range (full normalised range = 0..12 st)
                    bendRangeMod += value;
                    break;
                case 64:    // Plaits Decay
                    plaitsDecayMod += value;
                    break;
                case 65:    // Plaits LPG Colour
                    plaitsLpgColourMod += value;
                    break;
                case 66:    // Plaits Level / Accent
                    plaitsLevelMod += value;
                    break;
                case 67:    // Plaits FM Attenuverter
                    plaitsFmAmountMod += value;
                    break;
                case 68:    // Plaits Timbre Attenuverter
                    plaitsTimbreAmountMod += value;
                    break;
                case 69:    // Plaits Morph Attenuverter
                    plaitsMorphAmountMod += value;
                    break;
                case 70:    // Filter Drive
                    driveMod += value;
                    break;
                case 71:    // LFO1 Delay
                    lfoDelayMod += value;
                    break;
                case 72:    // LFO1 Fade In
                    lfoFadeMod += value;
                    break;
                case 73:    // LFO1 Fade Out
                    lfoFadeOutMod += value;
                    break;
                case 74:    // LFO2 Delay
                    lfo2DelayMod += value;
                    break;
                case 75:    // LFO2 Fade In
                    lfo2FadeMod += value;
                    break;
                case 76:    // LFO2 Fade Out
                    lfo2FadeOutMod += value;
                    break;
                case 77:    // Pan Spread (0..1 normalized)
                    spreadMod += value;
                    break;
                case 78:    // Plaits AUX OSC mix (0..1 normalized)
                    auxOscLevelMod += value;
                    break;
                case 79:    // LFO3Ramp
                    lfo3RateMod += value;
                    break;
                case 80:    // LFO3Shape
                    lfo3RoundMod += value;
                    break;
                case 81:    // LFO3 Delay
                    lfo3DelayMod += value;
                    break;
                case 82:    // LFO3 Fade In
                    lfo3FadeMod += value;
                    break;
                case 83:    // LFO3 Fade Out
                    lfo3FadeOutMod += value;
                    break;
                default:
                    break;
                }
            }
            }

            // Host parameters for the Amp/Pan matrix destinations apply to
            // VST3 globally and to CLAP as the base of the per-voice delta.
            // Amp Volume is now a per-voice control: no separate voice VCA base.
            panMod += panBase;

#if defined(KLANG_CLAP_PROTOTYPE) && KLANG_CLAP_PROTOTYPE
            // External CLAP polyphonic modulation is injected into the same
            // accumulators as the internal modulation matrix. Amounts are
            // normalized parameter deltas converted to each target's units.
            // Skip the whole block while no CLAP target is active on this voice.
            if (v.clapModMask != 0)
            {
                const uint64_t cm = v.clapModMask;

                if (cm & Voice::clapBit(Voice::CT_VoiceAmp))
                    ampMod += 2.0f * v.clapMod[(size_t)Voice::CT_VoiceAmp];
                if (cm & Voice::clapBit(Voice::CT_Pan))
                    panMod += 2.0f * v.clapMod[(size_t)Voice::CT_Pan];
                if (cm & Voice::clapBit(Voice::CT_Resonance))
                    resonanceMod += v.clapMod[(size_t)Voice::CT_Resonance];
                if (cm & Voice::clapBit(Voice::CT_Harmonics))
                    harmonicsMod += v.clapMod[(size_t)Voice::CT_Harmonics];
                if (cm & Voice::clapBit(Voice::CT_Timbre))
                    timbreMod += v.clapMod[(size_t)Voice::CT_Timbre];
                if (cm & Voice::clapBit(Voice::CT_Morph))
                    morphMod += v.clapMod[(size_t)Voice::CT_Morph];
                if (cm & Voice::clapBit(Voice::CT_Color))
                    colorMod += v.clapMod[(size_t)Voice::CT_Color];
                if (cm & Voice::clapBit(Voice::CT_NoiseLevel))
                    noiseMod += v.clapMod[(size_t)Voice::CT_NoiseLevel];
                if (cm & Voice::clapBit(Voice::CT_NoiseFilter))
                    noiseFilterMod += v.clapMod[(size_t)Voice::CT_NoiseFilter];
                if (cm & Voice::clapBit(Voice::CT_Detune))
                    detuneMod +=
                        100.0f * v.clapMod[(size_t)Voice::CT_Detune];
                if (cm & Voice::clapBit(Voice::CT_FineTuning))
                    fineMod += v.clapMod[(size_t)Voice::CT_FineTuning];
                if (cm & Voice::clapBit(Voice::CT_LfoRate))
                    lfoRateMod += v.clapMod[(size_t)Voice::CT_LfoRate];
                if (cm & Voice::clapBit(Voice::CT_Lfo2Rate))
                    lfo2RateMod += v.clapMod[(size_t)Voice::CT_Lfo2Rate];
                if (cm & Voice::clapBit(Voice::CT_Lfo3Rate))
                    lfo3RateMod += v.clapMod[(size_t)Voice::CT_Lfo3Rate];
                if (cm & Voice::clapBit(Voice::CT_BendRange))
                    bendRangeMod += v.clapMod[(size_t)Voice::CT_BendRange];
                if (cm & Voice::clapBit(Voice::CT_OscFm))
                    fmMod += 2.0f * v.clapMod[(size_t)Voice::CT_OscFm];
                if (cm & Voice::clapBit(Voice::CT_OscTrigger))
                    triggerMod += v.clapMod[(size_t)Voice::CT_OscTrigger];
                if (cm & Voice::clapBit(Voice::CT_EnvAmpStrength))
                    envAStrengthMod +=
                        2.0f * v.clapMod[(size_t)Voice::CT_EnvAmpStrength];
                if (cm & Voice::clapBit(Voice::CT_EnvFilterStrength))
                    envFStrengthMod +=
                        2.0f * v.clapMod[(size_t)Voice::CT_EnvFilterStrength];
                if (cm & Voice::clapBit(Voice::CT_EnvAuxStrength))
                    envXStrengthMod +=
                        2.0f * v.clapMod[(size_t)Voice::CT_EnvAuxStrength];
                if (cm & Voice::clapBit(Voice::CT_EnvAmpTrig))
                    envTrigMod[0] += v.clapMod[(size_t)Voice::CT_EnvAmpTrig];
                if (cm & Voice::clapBit(Voice::CT_EnvFilterTrig))
                    envTrigMod[1] +=
                        v.clapMod[(size_t)Voice::CT_EnvFilterTrig];
                if (cm & Voice::clapBit(Voice::CT_EnvAuxTrig))
                    envTrigMod[2] += v.clapMod[(size_t)Voice::CT_EnvAuxTrig];
                if (cm & Voice::clapBit(Voice::CT_SeqNotes))
                    notesMod += 2.0f * v.clapMod[(size_t)Voice::CT_SeqNotes];
                if (cm & Voice::clapBit(Voice::CT_SeqPitch))
                    pitchMod += 2.0f * v.clapMod[(size_t)Voice::CT_SeqPitch];
                if (cm & Voice::clapBit(Voice::CT_PlaitsDecay))
                    plaitsDecayMod +=
                        v.clapMod[(size_t)Voice::CT_PlaitsDecay];
                if (cm & Voice::clapBit(Voice::CT_PlaitsLpgColour))
                    plaitsLpgColourMod +=
                        v.clapMod[(size_t)Voice::CT_PlaitsLpgColour];
                if (cm & Voice::clapBit(Voice::CT_PlaitsLevel))
                    plaitsLevelMod +=
                        v.clapMod[(size_t)Voice::CT_PlaitsLevel];
                if (cm & Voice::clapBit(Voice::CT_PlaitsFmAmount))
                    plaitsFmAmountMod +=
                        2.0f * v.clapMod[(size_t)Voice::CT_PlaitsFmAmount];
                if (cm & Voice::clapBit(Voice::CT_PlaitsTimbreAmount))
                    plaitsTimbreAmountMod +=
                        2.0f * v.clapMod[(size_t)Voice::CT_PlaitsTimbreAmount];
                if (cm & Voice::clapBit(Voice::CT_PlaitsMorphAmount))
                    plaitsMorphAmountMod +=
                        2.0f * v.clapMod[(size_t)Voice::CT_PlaitsMorphAmount];
                if (cm & Voice::clapBit(Voice::CT_AuxOscLevel))
                    auxOscLevelMod += v.clapMod[(size_t)Voice::CT_AuxOscLevel];
                if (cm & Voice::clapBit(Voice::CT_LfoRound))
                    lfoRoundMod += v.clapMod[(size_t)Voice::CT_LfoRound];
                if (cm & Voice::clapBit(Voice::CT_Lfo2Round))
                    lfo2RoundMod += v.clapMod[(size_t)Voice::CT_Lfo2Round];
                if (cm & Voice::clapBit(Voice::CT_Lfo3Round))
                    lfo3RoundMod += v.clapMod[(size_t)Voice::CT_Lfo3Round];
                if (cm & Voice::clapBit(Voice::CT_SeqRange))
                    seqRangeMod += v.clapMod[(size_t)Voice::CT_SeqRange];
                if (cm & Voice::clapBit(Voice::CT_GlideTime))
                    glideTimeMod +=
                        2.0f * v.clapMod[(size_t)Voice::CT_GlideTime];
                if (cm & Voice::clapBit(Voice::CT_Drive))
                    driveMod += v.clapMod[(size_t)Voice::CT_Drive];
                if (cm & Voice::clapBit(Voice::CT_Spread))
                    spreadMod += v.clapMod[(size_t)Voice::CT_Spread];
            }
#endif

            v.lfoRoundMod = lfoRoundMod;
            v.lfo2RoundMod = lfo2RoundMod;
            v.lfo3RoundMod = lfo3RoundMod;
            v.lfoDelayModValue = lfoDelayMod;
            v.lfoFadeModValue = lfoFadeMod;
            v.lfoFadeOutModValue = lfoFadeOutMod;
            v.lfo2DelayModValue = lfo2DelayMod;
            v.lfo2FadeModValue = lfo2FadeMod;
            v.lfo2FadeOutModValue = lfo2FadeOutMod;
            v.lfo3DelayModValue = lfo3DelayMod;
            v.lfo3FadeModValue = lfo3FadeMod;
            v.lfo3FadeOutModValue = lfo3FadeOutMod;

            const float lfoDelayModDelta =
                7.5f * (lfoDelayMod - v.lastLfoDelayMod);
            if (lfoDelayModDelta != 0.0f)
            {
                if (!lfoFree)
                    v.lfoDelayRemaining = juce::jlimit(
                        0.0f, 7.5f, v.lfoDelayRemaining + lfoDelayModDelta);
                v.lastLfoDelayMod = lfoDelayMod;
            }
            if (lfoFree)
                v.lfoDelayRemaining = 0.0f;
            const float lfo2DelayModDelta =
                7.5f * (lfo2DelayMod - v.lastLfo2DelayMod);
            if (lfo2DelayModDelta != 0.0f)
            {
                if (!lfo2Free)
                    v.lfo2DelayRemaining = juce::jlimit(
                        0.0f, 7.5f, v.lfo2DelayRemaining + lfo2DelayModDelta);
                v.lastLfo2DelayMod = lfo2DelayMod;
            }
            if (lfo2Free)
                v.lfo2DelayRemaining = 0.0f;
            const float lfo3DelayModDelta =
                7.5f * (lfo3DelayMod - v.lastLfo3DelayMod);
            if (lfo3DelayModDelta != 0.0f)
            {
                if (!lfo3Free)
                    v.lfo3DelayRemaining = juce::jlimit(
                        0.0f, 7.5f, v.lfo3DelayRemaining + lfo3DelayModDelta);
                v.lastLfo3DelayMod = lfo3DelayMod;
            }
            if (lfo3Free)
                v.lfo3DelayRemaining = 0.0f;

            // Apply internal matrix Drive and CLAP drive modulation only when
            // a per-voice drive offset is active; otherwise the shared global
            // drive gain path stays in use.
            const bool perVoiceDrive = driveMod != 0.0f;
            if (perVoiceDrive && !v.perVoiceDriveActive)
                v.clapDriveSmooth.setCurrentAndTargetValue(
                    driveGainCurrentAtChunkStart);
            v.perVoiceDriveActive = perVoiceDrive;
            if (perVoiceDrive)
            {
                const float effectiveDrive01 =
                    juce::jlimit(0.0f, 1.0f, drive + driveMod);
                v.clapDriveGain =
                    juce::Decibels::decibelsToGain(effectiveDrive01 * 18.0f);
                v.clapDriveSmooth.setTargetValue(v.clapDriveGain);
            }

            if (lfoMono && vi == scopeVoiceIndex)
            {
                globalLfoRoundMod = lfoRoundMod;
                float effectiveDelayMod = lfoDelayMod;
                float effectiveFadeMod = lfoFadeMod;
                float effectiveFadeOutMod = lfoFadeOutMod;
#if defined(KLANG_CLAP_PROTOTYPE) && KLANG_CLAP_PROTOTYPE
                if (v.clapModMask & Voice::clapBit(Voice::CT_LfoDelay))
                    effectiveDelayMod += v.clapMod[(size_t)Voice::CT_LfoDelay];
                if (v.clapModMask & Voice::clapBit(Voice::CT_LfoFade))
                    effectiveFadeMod += v.clapMod[(size_t)Voice::CT_LfoFade];
                if (v.clapModMask & Voice::clapBit(Voice::CT_LfoFadeOut))
                    effectiveFadeOutMod +=
                        v.clapMod[(size_t)Voice::CT_LfoFadeOut];
#endif
                globalLfoDelayMod = effectiveDelayMod;
                globalLfoFadeMod = effectiveFadeMod;
                globalLfoFadeOutMod = effectiveFadeOutMod;
                const float delayDelta =
                    7.5f * (effectiveDelayMod - lastGlobalLfoDelayMod);
                if (delayDelta != 0.0f)
                {
                    if (!lfoFree)
                        globalLfoDelayRemaining = juce::jlimit(
                            0.0f, 7.5f, globalLfoDelayRemaining + delayDelta);
                    lastGlobalLfoDelayMod = effectiveDelayMod;
                }
                if (lfoFree)
                    globalLfoDelayRemaining = 0.0f;
            }

            if (lfo2Mono && vi == scopeVoiceIndex)
            {
                globalLfo2RoundMod = lfo2RoundMod;
                float effectiveDelayMod = lfo2DelayMod;
                float effectiveFadeMod = lfo2FadeMod;
                float effectiveFadeOutMod = lfo2FadeOutMod;
#if defined(KLANG_CLAP_PROTOTYPE) && KLANG_CLAP_PROTOTYPE
                if (v.clapModMask & Voice::clapBit(Voice::CT_Lfo2Delay))
                    effectiveDelayMod += v.clapMod[(size_t)Voice::CT_Lfo2Delay];
                if (v.clapModMask & Voice::clapBit(Voice::CT_Lfo2Fade))
                    effectiveFadeMod += v.clapMod[(size_t)Voice::CT_Lfo2Fade];
                if (v.clapModMask & Voice::clapBit(Voice::CT_Lfo2FadeOut))
                    effectiveFadeOutMod +=
                        v.clapMod[(size_t)Voice::CT_Lfo2FadeOut];
#endif
                globalLfo2DelayMod = effectiveDelayMod;
                globalLfo2FadeMod = effectiveFadeMod;
                globalLfo2FadeOutMod = effectiveFadeOutMod;
                const float delayDelta =
                    7.5f * (effectiveDelayMod - lastGlobalLfo2DelayMod);
                if (delayDelta != 0.0f)
                {
                    if (!lfo2Free)
                        globalLfo2DelayRemaining = juce::jlimit(
                            0.0f, 7.5f, globalLfo2DelayRemaining + delayDelta);
                    lastGlobalLfo2DelayMod = effectiveDelayMod;
                }
                if (lfo2Free)
                    globalLfo2DelayRemaining = 0.0f;
            }

            if (lfo3Mono && vi == scopeVoiceIndex)
            {
                globalLfo3RoundMod = lfo3RoundMod;
                float effectiveDelayMod = lfo3DelayMod;
                float effectiveFadeMod = lfo3FadeMod;
                float effectiveFadeOutMod = lfo3FadeOutMod;
#if defined(KLANG_CLAP_PROTOTYPE) && KLANG_CLAP_PROTOTYPE
                if (v.clapModMask & Voice::clapBit(Voice::CT_Lfo3Delay))
                    effectiveDelayMod += v.clapMod[(size_t)Voice::CT_Lfo3Delay];
                if (v.clapModMask & Voice::clapBit(Voice::CT_Lfo3Fade))
                    effectiveFadeMod += v.clapMod[(size_t)Voice::CT_Lfo3Fade];
                if (v.clapModMask & Voice::clapBit(Voice::CT_Lfo3FadeOut))
                    effectiveFadeOutMod +=
                        v.clapMod[(size_t)Voice::CT_Lfo3FadeOut];
#endif
                globalLfo3DelayMod = effectiveDelayMod;
                globalLfo3FadeMod = effectiveFadeMod;
                globalLfo3FadeOutMod = effectiveFadeOutMod;
                const float delayDelta =
                    7.5f * (effectiveDelayMod - lastGlobalLfo3DelayMod);
                if (delayDelta != 0.0f)
                {
                    if (!lfo3Free)
                        globalLfo3DelayRemaining = juce::jlimit(
                            0.0f, 7.5f, globalLfo3DelayRemaining + delayDelta);
                    lastGlobalLfo3DelayMod = effectiveDelayMod;
                }
                if (lfo3Free)
                    globalLfo3DelayRemaining = 0.0f;
            }

            // Depth of the sources for the next sample.
            v.envAStrength = juce::jlimit(0.0f, 2.0f, 1.0f + envAStrengthMod);
            v.envFStrength = juce::jlimit(0.0f, 2.0f, 1.0f + envFStrengthMod);
            v.envXStrength = juce::jlimit(0.0f, 2.0f, 1.0f + envXStrengthMod);

            if (anyInternalEnvMod || restoreInternalEnvParams)
            {
                applyEnvelopeParams(v.env, aA, aD, aS, aR,
                                    envAttackMod[0], envDecayMod[0],
                                    envSustainMod[0], envReleaseMod[0],
                                    v.appliedAmpEnvParams);
                applyEnvelopeParams(v.filterEnv, fA, fD, fS, fR,
                                    envAttackMod[1], envDecayMod[1],
                                    envSustainMod[1], envReleaseMod[1],
                                    v.appliedFilterEnvParams);
                applyEnvelopeParams(v.auxEnv, xA, xD, xS, xR,
                                    envAttackMod[2], envDecayMod[2],
                                    envSustainMod[2], envReleaseMod[2],
                                    v.appliedAuxEnvParams);
            }

            const bool runEnvTriggers =
                anyInternalEnvTrigMod
#if defined(KLANG_CLAP_PROTOTYPE) && KLANG_CLAP_PROTOTYPE
                || (v.clapModMask
                    & (Voice::clapBit(Voice::CT_EnvAmpTrig)
                       | Voice::clapBit(Voice::CT_EnvFilterTrig)
                       | Voice::clapBit(Voice::CT_EnvAuxTrig))) != 0
#endif
                ;

            if (!runEnvTriggers)
                v.envTrigActive = { false, false, false };

            if (runEnvTriggers)
            for (int envIndex = 0; envIndex < 3; ++envIndex)
            {
                const bool gate = envTrigMod[(size_t)envIndex] > 0.5f;

                if (v.envTrigLockout[(size_t)envIndex] > 0)
                    --v.envTrigLockout[(size_t)envIndex];

                if (gate && !v.envTrigActive[(size_t)envIndex]
                    && v.envTrigLockout[(size_t)envIndex] == 0)
                {
                    if (envIndex == 0)
                    {
                        // Do not restart the amp envelope on a released note:
                        // noteOnFromCurrent() would set the gate again and
                        // leave the voice hanging without a future note-off.
                        const bool noteHeld =
                            v.note >= 0 && v.note < 128
                            && (keyHeld[(size_t)v.note]
                                || noteSustained[(size_t)v.note]
                                || latchedNotes[(size_t)v.note]);

                        if (noteHeld)
                            v.env.noteOnFromCurrent();
                    }
                    else if (envIndex == 1)
                    {
                        v.filterEnv.noteOnFromCurrent();
                    }
                    else
                    {
                        v.auxEnv.noteOnFromCurrent();
                    }

                    v.envTrigLockout[(size_t)envIndex] = 2;
                }

                v.envTrigActive[(size_t)envIndex] = gate;
            }

            // Rate follows the effective (possibly synced) rate: +100 %
            // reaches 50 Hz, -100 % 0.01 Hz, 0 % stays at the current rate.
            if (lfoRateMod == 0.0f)
            {
                v.lfoRateScale = 1.0f;
            }
            else
            {
                const float lfoTargetNorm = juce::jlimit(
                    0.0f, 1.0f, lfoRateNorm + lfoRateMod);
                v.lfoRateScale = juce::jlimit(
                    minLfoScale, maxLfoScale,
                    lfoRateRange.convertFrom0to1(lfoTargetNorm)
                        / juce::jmax(0.01f, (float)effectiveLfoRate));
            }

            if (lfo2RateMod == 0.0f)
            {
                v.lfo2RateScale = 1.0f;
            }
            else
            {
                const float lfo2TargetNorm = juce::jlimit(
                    0.0f, 1.0f, lfo2RateNorm + lfo2RateMod);
                v.lfo2RateScale = juce::jlimit(
                    minLfo2Scale, maxLfo2Scale,
                    lfo2RateRange.convertFrom0to1(lfo2TargetNorm)
                        / juce::jmax(0.01f, (float)effectiveLfo2Rate));
            }

            if (lfo3RateMod == 0.0f)
            {
                v.lfo3RateScale = 1.0f;
            }
            else
            {
                const float lfo3TargetNorm = juce::jlimit(
                    0.0f, 1.0f, lfo3RateNorm + lfo3RateMod);
                v.lfo3RateScale = juce::jlimit(
                    minLfo3Scale, maxLfo3Scale,
                    lfo3RateRange.convertFrom0to1(lfo3TargetNorm)
                        / juce::jmax(0.01f, (float)effectiveLfo3Rate));
            }

            // For the mono/global LFO only the most recently triggered voice
            // controls the rate. Otherwise a still-releasing older voice would
            // keep overwriting the new note's modulation.
            if (lfoMono && vi == scopeVoiceIndex)
                globalLfoRateScale = v.lfoRateScale;

            if (lfo2Mono && vi == scopeVoiceIndex)
                globalLfo2RateScale = v.lfo2RateScale;

            if (lfo3Mono && vi == scopeVoiceIndex)
                globalLfo3RateScale = v.lfo3RateScale;

            // The tape stage runs on the master bus, so only the most recent
            // voice contributes its tape modulation (same rule as the mono LFO
            // rates above).
            if (vi == scopeVoiceIndex)
            {
                tapeDriveMod = tapeDriveModValue;
                tapeSatMod = tapeSatModValue;
                tapeBiasMod = tapeBiasModValue;
                tapeInGainMod = tapeInGainModValue;
                tapeOutGainMod = tapeOutGainModValue;
                wowDepthMod = wowDepthModValue;
                wowRateMod = wowRateModValue;
                wowVarMod = wowVarModValue;
                wowDriftMod = wowDriftModValue;
                flutterDepthMod = flutterDepthModValue;
                flutterRateMod = flutterRateModValue;
            }

            v.glideTimeScale = juce::jlimit(0.0f, 2.0f, 1.0f + glideTimeMod);

            if (vi == chunkLastActiveVoice)
            {
                glideTimeScale = v.glideTimeScale;
                seqRangeOffset = seqRangeMod;
            }

            const bool triggerGate = triggerMod > 0.5f;
            if (v.triggerModLockout > 0)
                --v.triggerModLockout;

            if (triggerGate && !v.triggerModActive && v.triggerModLockout == 0)
            {
                v.plaitsModTriggerPending = true;
                v.triggerModLockout = 2;
            }

            v.triggerModActive = triggerGate;

            v.noiseModValue = noiseMod;
            v.noiseFilterModValue = noiseFilterMod;

            voiceNoiseLevel[(size_t)vi] = juce::jlimit(
                0.0f, 1.0f, noiseLevel + v.noiseModValue);

            if (voiceNoiseLevel[(size_t)vi] > 0.0001f)
            {
                const float cutoffNorm = juce::jlimit(
                    0.0f, 1.0f, noiseFilter + v.noiseFilterModValue);
                const int tableIndex = juce::jlimit(
                    0, kNoiseFilterTableSize,
                    juce::roundToInt(cutoffNorm * (float)kNoiseFilterTableSize));
                voiceNoiseFilterCoeff[(size_t)vi] =
                    noiseFilterCoeffTable[(size_t)tableIndex];
                voiceNoiseSvfa1[(size_t)vi] =
                    noiseFilterSvfa1Table[(size_t)tableIndex];
                voiceNoiseSvfa2[(size_t)vi] =
                    noiseFilterSvfa2Table[(size_t)tableIndex];
                voiceNoiseSvfa3[(size_t)vi] =
                    noiseFilterSvfa3Table[(size_t)tableIndex];
            }

            v.harmonicsValue = juce::jlimit(0.0f, 1.0f, harmonics + harmonicsMod);
            v.timbreValue = juce::jlimit(0.0f, 1.0f, timbre + timbreMod);
            v.morphValue = juce::jlimit(0.0f, 1.0f, morph + morphMod);
            v.colorValue = juce::jlimit(
                0.0f, 1.0f,
                color + (v.family == OscFamily::Braids ? colorMod : 0.0f));

            if (v.family == OscFamily::Plaits)
            {
                v.plaitsDecayValue = juce::jlimit(
                    0.0f, 1.0f, plaitsDecayBase + plaitsDecayMod);
                v.plaitsLpgColourValue = juce::jlimit(
                    0.0f, 1.0f, plaitsLpgColourBase + plaitsLpgColourMod);
                v.plaitsLevelValue = juce::jlimit(
                    0.0f, 1.0f, plaitsLevelBase + plaitsLevelMod);
                v.plaitsFmAmountValue = juce::jlimit(
                    -1.0f, 1.0f, plaitsFmAmountBase + plaitsFmAmountMod);
                v.plaitsTimbreAmountValue = juce::jlimit(
                    -1.0f, 1.0f, plaitsTimbreAmountBase + plaitsTimbreAmountMod);
                v.plaitsMorphAmountValue = juce::jlimit(
                    -1.0f, 1.0f, plaitsMorphAmountBase + plaitsMorphAmountMod);
                v.plaitsAuxOscLevelValue = juce::jlimit(
                    0.0f, 1.0f, auxOscLevelBase + auxOscLevelMod);
                v.plaitsFmSignalValue = juce::jlimit(-1.0f, 1.0f, fmMod);
            }

            if (v.glideNote != v.glideTarget)
            {
                v.glideNote += v.glideStep * (float)n;

                if ((v.glideStep > 0.0f && v.glideNote >= v.glideTarget)
                    || (v.glideStep < 0.0f && v.glideNote <= v.glideTarget))
                    v.glideNote = v.glideTarget;
            }

            float voiceTuningOctaves = tuningOctaves;
#if defined(KLANG_CLAP_PROTOTYPE) && KLANG_CLAP_PROTOTYPE
            if (v.clapMod[(size_t)Voice::CT_Tuning] != 0.0f)
                voiceTuningOctaves = juce::jlimit(
                    clapTuningRange.start, clapTuningRange.end,
                    tuningOctaves
                        + clapTuningWidth
                              * v.clapMod[(size_t)Voice::CT_Tuning]);
#endif
            // Bend Range is a per-voice mod target; 100 % amount spans the
            // full 0..12 semitone parameter range.
            const float voiceBendRange = juce::jlimit(
                0.0f, 12.0f, bendRangeSemitones + bendRangeMod * 12.0f);
            const float pitchBendSemitones =
                inputcurve::apply(
                    pitchBendNorm, inputCurveShapes[(size_t) inputcurve::kPitchBend],
                    inputCurveAmounts[(size_t) inputcurve::kPitchBend],
                    inputCurveStretches[(size_t) inputcurve::kPitchBend])
                * voiceBendRange;

            const float voiceDetuneCents =
                juce::jlimit(0.0f, 100.0f, detuneCents + detuneMod);
            const float voiceSpread =
                juce::jlimit(0.0f, 1.0f, spreadBase + spreadMod);

            v.plaitsPitchOffset = pitchMod * 24.0f;
            v.plaitsNote = juce::jlimit(
                -24.0f, 151.99f,
                v.glideNote + v.plaitsPitchOffset + voiceTuningOctaves * 12.0f
                + pitchBendSemitones
                + v.unisonPos * voiceDetuneCents * 0.005f
                + fineTuningCents * 0.01f + fineMod * 2.0f
                + std::round(notesMod * 24.0f)
                + (v.family == OscFamily::Braids
                       ? std::round(coarseMod * 48.0f) + fmMod * 60.0f
                       : 0.0f));

            v.panMod = panMod;
            v.ampGain = juce::jlimit(0.0f, 2.0f, ampVolumeBaseActual + ampMod);

            float pan = v.unisonPos * 0.5f;
            if (voiceCount > 1)
            {
                const int panIndex = juce::jlimit(0, voiceCount - 1, vi);
                pan += voiceSpread
                       * ((float)panIndex / (float)(voiceCount - 1) * 2.0f
                          - 1.0f);
            }

            pan = juce::jlimit(-1.0f, 1.0f, pan + v.panMod);
            voicePanLeft[(size_t)vi] = std::sqrt(0.5f * (1.0f - pan));
            voicePanRight[(size_t)vi] = std::sqrt(0.5f * (1.0f + pan));
            voicePanUnisonPos[(size_t)vi] = v.unisonPos;
            voicePanSpread[(size_t)vi] = voiceSpread;

            v.internalDetuneCents = voiceDetuneCents;
            v.internalPanSpread = voiceSpread;
            v.panCenter = paraphonic ? 0.0f : pan;

            auto& engine = engineFor(v);
            engine.setParameters(parametersFor(v));
            const bool stereoActive =
                engine.hasInternalStereoSources()
                && (engine.hasNativeStereoOutput()
                    || v.internalPanSpread > 1.0e-6f);

            if (stereoActive && !v.stereoFilterActive)
                syncRightFilterFromLeft(v);

            v.stereoFilterActive = stereoActive;
            voiceInternalStereo[(size_t)vi] = stereoActive;

            if (filterPtr == nullptr)
                continue;

            const float filterRate = filterOversamplingActive
                ? 2.0f * (float)currentSampleRate
                : (float)currentSampleRate;
            const int filterBlockSize = filterOversamplingActive ? 2 * n : n;

            v.coeffMaker.setSampleRateAndBlockSize(filterRate, filterBlockSize);
            v.filterState.sampleRate = filterRate;
            v.filterState.sampleRateInv = 1.0f / filterRate;
            v.filterStateR.sampleRate = filterRate;
            v.filterStateR.sampleRateInv = 1.0f / filterRate;

            const float resonanceValue =
                juce::jlimit(0.0f, 1.0f, resonance + resonanceMod);

            float voiceEffectiveCutoffHz = effectiveCutoffHz;
            bool perVoiceCutoff = false;
#if defined(KLANG_CLAP_PROTOTYPE) && KLANG_CLAP_PROTOTYPE
            if (clapCutoffParam != nullptr
                && v.clapMod[(size_t)Voice::CT_Cutoff] != 0.0f)
            {
                perVoiceCutoff = true;
                const float modNorm = juce::jlimit(
                    0.0f, 1.0f,
                    clapCutoffBaseNorm
                        + v.clapMod[(size_t)Voice::CT_Cutoff]);

                if (filterType == 6 || filterType == 7)
                    voiceEffectiveCutoffHz =
                        20.0f + 1980.0f * std::pow(modNorm, 2.044f);
                else
                    voiceEffectiveCutoffHz =
                        clapCutoffParam->convertFrom0to1(modNorm);
            }

#endif

            const bool perVoiceMakeup =
                perVoiceCutoff || v.perVoiceDriveActive;
            v.perVoiceMakeupActive = perVoiceMakeup;
            if (perVoiceMakeup)
            {
                const float filterDrive01 =
                    juce::jlimit(0.0f, 1.0f, drive + driveMod);
                const int filterKey =
                    activeFilterType * 16 + activeFilterSubtype;

                if (filterKey != v.makeupFilterKey
                    || filterDrive01 != v.makeupDrive
                    || voiceEffectiveCutoffHz != v.makeupCutoffHz
                    || resonanceValue != v.makeupResonance)
                {
                    float makeupValue = 0.0f;
                    bool cacheHit = false;

                    for (int c = 0; c < makeupCacheCount; ++c)
                    {
                        const auto& entry = makeupCache[(size_t)c];

                        if (entry.filterKey == filterKey
                            && entry.drive == filterDrive01
                            && entry.cutoffHz == voiceEffectiveCutoffHz
                            && entry.resonance == resonanceValue)
                        {
                            makeupValue = entry.value;
                            cacheHit = true;
                            break;
                        }
                    }

                    if (!cacheHit)
                    {
                        makeupValue = filterMakeupFor(
                            activeType, activeFilterSubtype, filterDrive01,
                            voiceEffectiveCutoffHz, resonanceValue);

                        if (makeupCacheCount
                            < (int)makeupCache.size())
                            makeupCache[(size_t)makeupCacheCount++] = {
                                filterKey, filterDrive01,
                                voiceEffectiveCutoffHz, resonanceValue,
                                makeupValue
                            };
                    }

                    v.clapFilterMakeup = makeupValue;
                    v.makeupFilterKey = filterKey;
                    v.makeupDrive = filterDrive01;
                    v.makeupCutoffHz = voiceEffectiveCutoffHz;
                    v.makeupResonance = resonanceValue;
                }
            }

            float cutoffNoteNum = baseCutoffNoteNum;
#if defined(KLANG_CLAP_PROTOTYPE) && KLANG_CLAP_PROTOTYPE
            if (perVoiceCutoff)
                cutoffNoteNum =
                    12.0f * std::log2(voiceEffectiveCutoffHz / 440.0f);
#endif
            float targetNoteNum = cutoffNoteNum
                                  + keytrack * (v.glideNote - 60.0f)
                                  + velocityToCutoff * v.velocity * 120.0f
                                  + filterEnvAmount * filterEnvValue * 120.0f
                                  + lfoOctaves * 12.0f
                                  + lfo2Octaves * 12.0f
                                  + lfo3Octaves * 12.0f
                                  + cutoffMod * 120.0f;

            targetNoteNum = juce::jlimit(-60.0f, 70.0f, targetNoteNum);

            if (!v.filterSmoothInitialized)
            {
                v.filterNoteSmooth.setCurrentAndTargetValue(targetNoteNum);
                v.filterSmoothInitialized = true;
            }
            else
            {
                v.filterNoteSmooth.setTargetValue(targetNoteNum);
            }

            const float noteNum = v.filterNoteSmooth.getNextValue();
            v.filterNoteSmooth.skip(n - 1);

            bool sharedCoeffs = false;

            if (!coeffSharingDisabled)
            {
                for (int g = 0; g < coeffGroupCount; ++g)
                {
                    auto& group = coeffGroups[(size_t)g];

                    if (matchesCoeffMaker(group, v.coeffMaker, noteNum,
                                          resonanceValue,
                                          v.coeffMakerFirstRun))
                    {
                        // The leader already ran MakeCoeffs this chunk; copy
                        // its post-state so this voice advances exactly as it
                        // would have done on its own.
                        v.coeffMaker = voices[(size_t)group.leader].coeffMaker;
                        v.coeffMakerFirstRun = false;
                        v.coeffTargetValid = true;
                        v.coeffTargetNoteNum = noteNum;
                        v.coeffTargetResonance = resonanceValue;
                        v.coeffTargetType = (int)activeType;
                        v.coeffTargetSubType = (int)activeSubType;
                        v.coeffTargetSampleRate = filterRate;
                        coeffGroupOfVoice[(size_t)vi] = g;
                        sharedCoeffs = true;
                        break;
                    }
                }
            }

            if (!sharedCoeffs)
            {
                coeffGroupOfVoice[(size_t)vi] = coeffGroupCount;
                auto& group = coeffGroups[(size_t)coeffGroupCount++];
                snapshotCoeffMaker(v.coeffMaker, noteNum, resonanceValue,
                                   v.coeffMakerFirstRun, vi, group);

                const bool sameTarget =
                    !coeffTargetCacheDisabled
                    && v.coeffTargetValid && !v.coeffMakerFirstRun
                    && v.coeffTargetNoteNum == noteNum
                    && v.coeffTargetResonance == resonanceValue
                    && v.coeffTargetType == (int)activeType
                    && v.coeffTargetSubType == (int)activeSubType
                    && v.coeffTargetSampleRate == filterRate;

                if (sameTarget)
                {
                    // MakeCoeffs would compute the same target coefficients
                    // again. Reuse them and run the exact FromDirect smoothing
                    // update (tC/dC) that MakeCoeffs would have performed.
                    float cachedTarget[sst::filters::n_cm_coeffs];
                    std::memcpy(cachedTarget, v.coeffMaker.fromDirectLast,
                                sizeof(cachedTarget));
                    v.coeffMaker.FromDirect(cachedTarget);
                }
                else
                {
                    v.coeffMaker.MakeCoeffs(noteNum, resonanceValue, activeType,
                                            activeSubType, nullptr, false);
                    v.coeffMakerFirstRun = false;
                    v.coeffTargetValid = true;
                    v.coeffTargetNoteNum = noteNum;
                    v.coeffTargetResonance = resonanceValue;
                    v.coeffTargetType = (int)activeType;
                    v.coeffTargetSubType = (int)activeSubType;
                    v.coeffTargetSampleRate = filterRate;
                }
            }

            v.coeffMaker.updateState(v.filterState);
            v.coeffMaker.updateState(v.filterStateR);
            v.filterNeedsCoeffs = false;
        }

        // Pack up to four lockstep voices into the four sst filter lanes when
        // they share identical coefficients. Otherwise the scalar path stays.
        int filterPackCount = 0;
        voicePackIndex.fill(-1);

        const auto filterLaneState = [&](int vi, int channel)
            -> sst::filters::QuadFilterUnitState&
        {
            return channel == 0 ? voices[(size_t)vi].filterState
                                : voices[(size_t)vi].filterStateR;
        };

        const auto filterLaneOversampler = [&](int vi, int channel)
            -> FilterOversampler&
        {
            return channel == 0 ? voices[(size_t)vi].filterOversampler
                                : voices[(size_t)vi].filterOversamplerR;
        };

        if (filterPtr != nullptr && !filterPackDisabled)
        {
            const auto lane0 = [](const __m128 v) noexcept
            { return _mm_cvtss_f32(v); };

            const auto sameFilterCoeffs = [&](const Voice& a,
                                              const Voice& b) noexcept
            {
                if (a.filterState.sampleRate != b.filterState.sampleRate
                    || a.filterState.sampleRateInv
                           != b.filterState.sampleRateInv)
                    return false;

                for (int c = 0; c < sst::filters::n_cm_coeffs; ++c)
                    if (lane0(a.filterState.C[c]) != lane0(b.filterState.C[c])
                        || lane0(a.filterState.dC[c])
                               != lane0(b.filterState.dC[c]))
                        return false;

                return true;
            };

            for (int ai = 0; ai < chunkActiveCount; ++ai)
            {
                const int vi = chunkActive[ai];
                const auto& base = voices[vi];

                if (base.filterNeedsCoeffs
                    || voiceInternalStereo[(size_t)vi]
                    || voicePackIndex[(size_t)vi] >= 0)
                    continue;

                const int coeffGroup = coeffGroupOfVoice[(size_t)vi];

                if (coeffGroup < 0)
                    continue;

                int members[4] = { vi, -1, -1, -1 };
                int count = 1;

                for (int aj = ai + 1; aj < chunkActiveCount && count < 4;
                     ++aj)
                {
                    const int vj = chunkActive[aj];

                    if (coeffGroupOfVoice[(size_t)vj] != coeffGroup)
                        continue;

                    const auto& candidate = voices[vj];

                    if (candidate.filterNeedsCoeffs
                        || voiceInternalStereo[(size_t)vj]
                        || voicePackIndex[(size_t)vj] >= 0)
                        continue;

                    if (!sameFilterCoeffs(base, candidate))
                        continue;

                    members[count++] = vj;
                }

                if (count < 2)
                    continue;

                auto& pack = filterPacks[(size_t)filterPackCount];
                pack.memberCount = count;
                pack.valid = true;
                auto& state = pack.state;

                for (int m = 0; m < 4; ++m)
                {
                    pack.members[m] = m < count ? members[m] : -1;
                    pack.channels[m] = 0;
                }

                for (int m = 0; m < count; ++m)
                    voicePackIndex[(size_t)members[m]] = filterPackCount;

                for (int j = 0; j < sst::filters::n_filter_registers; ++j)
                {
                    float laneVals[4] = { 0.0f, 0.0f, 0.0f, 0.0f };

                    for (int m = 0; m < count; ++m)
                        laneVals[m] = lane0(
                            voices[(size_t)members[m]].filterState.R[j]);

                    state.R[j] = _mm_set_ps(laneVals[3], laneVals[2],
                                           laneVals[1], laneVals[0]);
                }

                for (int c = 0; c < sst::filters::n_cm_coeffs; ++c)
                {
                    state.C[c] = _mm_set1_ps(lane0(base.filterState.C[c]));
                    state.dC[c] = _mm_set1_ps(lane0(base.filterState.dC[c]));
                }

                for (int l = 0; l < 4; ++l)
                {
                    if (l < count)
                    {
                        auto& mv = voices[(size_t)members[l]];
                        state.DB[l] = mv.filterState.DB[0];
                        state.active[l] = mv.filterState.active[0];
                        state.WP[l] = mv.filterState.WP[0];
                    }
                    else
                    {
                        state.DB[l] = nullptr;
                        state.active[l] = 0;
                        state.WP[l] = 0;
                    }
                }

                state.sampleRate = base.filterState.sampleRate;
                state.sampleRateInv = base.filterState.sampleRateInv;
                ++filterPackCount;
            }

            // Stereo voices carry separate left/right filter states. Pack the
            // two channels of up to two lockstep voices into the four lanes
            // instead of running one scalar four-lane filter call per channel.
            for (int ai = 0; ai < chunkActiveCount; ++ai)
            {
                const int vi = chunkActive[ai];
                const auto& base = voices[vi];

                if (! voiceInternalStereo[(size_t)vi]
                    || base.filterNeedsCoeffs
                    || voicePackIndex[(size_t)vi] >= 0)
                    continue;

                const int coeffGroup = coeffGroupOfVoice[(size_t)vi];

                if (coeffGroup < 0)
                    continue;

                int laneMembers[4] = { -1, -1, -1, -1 };
                int laneChannels[4] = { 0, 0, 0, 0 };
                int laneCount = 0;

                auto addStereoVoice = [&](int vj)
                {
                    laneMembers[laneCount] = vj;
                    laneChannels[laneCount] = 0;
                    ++laneCount;
                    laneMembers[laneCount] = vj;
                    laneChannels[laneCount] = 1;
                    ++laneCount;
                };

                addStereoVoice(vi);

                for (int aj = ai + 1; aj < chunkActiveCount && laneCount < 4;
                     ++aj)
                {
                    const int vj = chunkActive[aj];

                    if (! voiceInternalStereo[(size_t)vj]
                        || coeffGroupOfVoice[(size_t)vj] != coeffGroup
                        || voicePackIndex[(size_t)vj] >= 0)
                        continue;

                    const auto& candidate = voices[vj];

                    if (candidate.filterNeedsCoeffs
                        || ! sameFilterCoeffs(base, candidate))
                        continue;

                    addStereoVoice(vj);
                }

                auto& pack = filterPacks[(size_t)filterPackCount];
                pack.memberCount = laneCount;
                pack.valid = true;
                auto& state = pack.state;

                for (int m = 0; m < 4; ++m)
                {
                    pack.members[m] = m < laneCount ? laneMembers[m] : -1;
                    pack.channels[m] = m < laneCount ? laneChannels[m] : 0;
                }

                for (int m = 0; m < laneCount; m += 2)
                    voicePackIndex[(size_t)laneMembers[m]] = filterPackCount;

                for (int j = 0; j < sst::filters::n_filter_registers; ++j)
                {
                    float laneVals[4] = { 0.0f, 0.0f, 0.0f, 0.0f };

                    for (int m = 0; m < laneCount; ++m)
                        laneVals[m] = lane0(filterLaneState(
                            laneMembers[m], laneChannels[m]).R[j]);

                    state.R[j] = _mm_set_ps(laneVals[3], laneVals[2],
                                           laneVals[1], laneVals[0]);
                }

                for (int c = 0; c < sst::filters::n_cm_coeffs; ++c)
                {
                    state.C[c] = _mm_set1_ps(lane0(base.filterState.C[c]));
                    state.dC[c] = _mm_set1_ps(lane0(base.filterState.dC[c]));
                }

                for (int l = 0; l < 4; ++l)
                {
                    if (l < laneCount)
                    {
                        auto& laneState =
                            filterLaneState(laneMembers[l], laneChannels[l]);
                        state.DB[l] = laneState.DB[0];
                        state.active[l] = laneState.active[0];
                        state.WP[l] = laneState.WP[0];
                    }
                    else
                    {
                        state.DB[l] = nullptr;
                        state.active[l] = 0;
                        state.WP[l] = 0;
                    }
                }

                state.sampleRate = base.filterState.sampleRate;
                state.sampleRateInv = base.filterState.sampleRateInv;
                ++filterPackCount;
            }
        }

        const auto scatterFilterPack = [&](FilterPack& pack)
        {
            if (! pack.valid)
                return;

            alignas(16) float laneVals[4];

            for (int j = 0; j < sst::filters::n_filter_registers; ++j)
            {
                _mm_store_ps(laneVals, pack.state.R[j]);

                for (int m = 0; m < pack.memberCount; ++m)
                {
                    const int vi = pack.members[m];
                    auto& mv = voices[(size_t)vi];

                    if (mv.filterNeedsCoeffs)
                        continue;

                    auto& laneState = filterLaneState(vi, pack.channels[m]);
                    laneState.R[j] = _mm_move_ss(
                        laneState.R[j], _mm_set_ss(laneVals[m]));
                }
            }

            for (int c = 0; c < sst::filters::n_cm_coeffs; ++c)
            {
                for (int m = 0; m < pack.memberCount; ++m)
                {
                    const int vi = pack.members[m];
                    auto& mv = voices[(size_t)vi];

                    if (mv.filterNeedsCoeffs)
                        continue;

                    auto& laneState = filterLaneState(vi, pack.channels[m]);
                    laneState.C[c] = pack.state.C[c];
                    laneState.dC[c] = pack.state.dC[c];
                }
            }

            pack.valid = false;
        };

        // Pre-advance the amp envelopes of lockstep unison voices once per
        // group and replay the sample values in the per-sample phase. Voices
        // that steal mid-chunk fall back to live processing from the next
        // sample on.
        ampEnvGroup.fill(-1);
        ampEnvPrecomputed.fill(false);

        if (!envSharingDisabled)
        {
            std::array<int, kMaxVoices> groupLeader;
            std::array<int, kMaxVoices> groupSize;
            int groupCount = 0;

            for (int ai = 0; ai < chunkActiveCount; ++ai)
            {
                const int vi = chunkActive[ai];
                auto& v = voices[(size_t)vi];

                if (v.stealing)
                    continue;

                int group = -1;

                for (int g = 0; g < groupCount; ++g)
                {
                    if (v.env.sameState(
                            voices[(size_t)groupLeader[(size_t)g]].env))
                    {
                        group = g;
                        break;
                    }
                }

                if (group < 0)
                {
                    group = groupCount++;
                    groupLeader[(size_t)group] = vi;
                    groupSize[(size_t)group] = 0;
                }

                ampEnvGroup[(size_t)vi] = group;
                ++groupSize[(size_t)group];
            }

            for (int g = 0; g < groupCount; ++g)
            {
                if (groupSize[(size_t)g] < 2)
                    continue;

                const int leader = groupLeader[(size_t)g];
                auto& leaderEnv = voices[(size_t)leader].env;

                for (int s = 0; s < n; ++s)
                {
                    ampEnvValues[(size_t)g][(size_t)s] =
                        leaderEnv.getNextSample();
                    ampEnvActive[(size_t)g][(size_t)s] = leaderEnv.isActive();
                }

                for (int ai = 0; ai < chunkActiveCount; ++ai)
                {
                    const int vi = chunkActive[ai];

                    if (ampEnvGroup[(size_t)vi] != g || vi == leader)
                        continue;

                    voices[(size_t)vi].env.copyStateFrom(leaderEnv);
                    ampEnvPrecomputed[(size_t)vi] = true;
                }

                ampEnvPrecomputed[(size_t)leader] = true;
            }
        }

        const auto voiceMakeupFor = [&](int vi) -> float
        {
            const auto& mv = voices[(size_t)vi];
            return mv.perVoiceMakeupActive ? mv.clapFilterMakeup
                                           : filterMakeup;
        };

        if (paraphonic)
        {
            if (filterPtr != nullptr && paraMaster >= 0
                && !voices[paraMaster].filterNeedsCoeffs)
            {
                for (int c = 0; c < sst::filters::n_cm_coeffs; ++c)
                {
                    paraFilterState.C[c] = voices[paraMaster].filterState.C[c];
                    paraFilterState.dC[c] = voices[paraMaster].filterState.dC[c];
                    paraFilterStateR.C[c] = voices[paraMaster].filterState.C[c];
                    paraFilterStateR.dC[c] = voices[paraMaster].filterState.dC[c];
                }

                paraFilterState.sampleRate = filterOversamplingActive
                    ? 2.0f * (float)currentSampleRate
                    : (float)currentSampleRate;
                paraFilterState.sampleRateInv = 1.0f / paraFilterState.sampleRate;
                paraFilterStateR.sampleRate = paraFilterState.sampleRate;
                paraFilterStateR.sampleRateInv = paraFilterState.sampleRateInv;

                paraFilterReady = true;
            }
            else
            {
                paraFilterReady = false;
            }
        }

        bool paraphonicStereoActive = false;

        if (paraphonic)
        {
            for (int ai = 0; ai < chunkActiveCount; ++ai)
            {
                const int vi = chunkActive[ai];

                if (voiceInternalStereo[(size_t)vi])
                {
                    paraphonicStereoActive = true;
                    break;
                }
            }
        }

        // Stereo filter path for internal multi-voice models: the engine
        // already applied the internal pan (and the outer synth-voice pan),
        // so the two channels run through separate filter states.
        const auto filterStereoVoice =
            [&](Voice& v, float inLeft, float inRight, float drive,
                float& outLeft, float& outRight)
        {
            if (filterPtr == nullptr)
            {
                outLeft = inLeft;
                outRight = inRight;
                return;
            }

            if (v.filterNeedsCoeffs)
            {
                outLeft = 0.0f;
                outRight = 0.0f;
                return;
            }

            const auto runState =
                [&](sst::filters::QuadFilterUnitState& state, float x) -> float
            {
                const __m128 y = filterPtr(&state,
                                           _mm_set1_ps(x * drive));
                alignas(16) float filtered[4];
                _mm_store_ps(filtered, y);
                return filtered[0];
            };

            if (filterOversamplingActive)
            {
                float evenL = 0.0f, oddL = 0.0f;
                float evenR = 0.0f, oddR = 0.0f;
                v.filterOversampler.up(inLeft, evenL, oddL);
                v.filterOversamplerR.up(inRight, evenR, oddR);
                outLeft = v.filterOversampler.down(
                    runState(v.filterState, evenL),
                    runState(v.filterState, oddL));
                outRight = v.filterOversamplerR.down(
                    runState(v.filterStateR, evenR),
                    runState(v.filterStateR, oddR));
            }
            else
            {
                outLeft = runState(v.filterState, inLeft);
                outRight = runState(v.filterStateR, inRight);
            }
        };

        // Per-voice Amp saturation (the Amp Sat button / ampSat switch makes
        // Amp Volume saturate above unity). The same asymmetric tanh stage
        // used before on the master sum, now with per-voice DC blocker state.
        float ampSatSampleValue = 1.0f;

        const auto applyVoiceAmpSaturation =
            [&](Voice& v, float& s, float& sr, bool stereo, float ampGain)
        {
            const float satBase = juce::jlimit(0.0f, 1.0f, ampGain - 1.0f);
            const float sat =
                satBase * juce::jlimit(0.0f, 1.0f, ampSatSampleValue);
            const int channelCount = stereo ? 2 : 1;

            if (sat <= 1.0e-6f)
            {
                // Linear: the DC blocker only tracks the saturation offset and
                // decays smoothly to zero; with no saturation ever applied the
                // output is bit-identical to the input sample.
                for (int ch = 0; ch < channelCount; ++ch)
                {
                    float& sample = ch == 0 ? s : sr;
                    v.ampSatDcState[ch] *=
                        (1.0 - ampSatDcBlockCoeff);
                    sample = (float) ((double) sample
                                      - v.ampSatDcState[ch]);
                }

                return;
            }

            const float drive = 1.0f + 2.0f * sat;
            const float bias = 0.35f * sat;

            if (ampGain != v.ampSatCachedGain || sat != v.ampSatCachedSat)
            {
                v.ampSatCachedGain = ampGain;
                v.ampSatCachedSat = sat;
                v.ampSatCachedBiasOffset = std::tanh(bias);
                v.ampSatCachedTanhGainDrive = std::tanh(ampGain * drive);
            }

            for (int ch = 0; ch < channelCount; ++ch)
            {
                float& sample = ch == 0 ? s : sr;
                const float u = sample;

                if (!std::isfinite(u))
                {
                    sample = 0.0f;
                    continue;
                }

                const float soft =
                    (std::tanh(u * drive + bias) - v.ampSatCachedBiasOffset)
                    / v.ampSatCachedTanhGainDrive;
                // Only the saturation contribution is DC-blocked. This keeps
                // the linear signal untouched, is continuous when the amp
                // modulation crosses unity (sat -> 0), and removes only the
                // offset created by the asymmetric saturation curve.
                const float satPart = sat * (soft - u);
                const double dc = v.ampSatDcState[ch]
                                  + ampSatDcBlockCoeff
                                        * ((double) satPart
                                           - v.ampSatDcState[ch]);
                v.ampSatDcState[ch] = dc;
                const float y =
                    (float) ((double) u + (double) satPart - dc);
                sample = std::isfinite(y) ? y : 0.0f;
            }
        };

        // Per-voice post-processing shared by the fused single-voice loop and
        // the packed three-phase loop.
        const auto processVoicePost =
            [&](int vi, float sample, float sampleRight, bool stereo,
                float scopeSample, float env, int offset, int i,
                float& l, float& r, float& paraInput, float& paraInputRight)
        {
            auto& v = voices[vi];

            // Short per-sample slew of the voice Amp Volume target: hard LFO
            // steps (Pulse / Saw reset) and mod jumps become 1.5-ms ramps
            // instead of clicks. First sample takes the target directly.
            if (!v.ampGainStateValid)
            {
                v.ampGainState = v.ampGain;
                v.ampGainStateValid = true;
            }
            else if (ampGainSlewPerSample > 0.0f)
            {
                const float diff = v.ampGain - v.ampGainState;

                if (diff > ampGainSlewPerSample)
                    v.ampGainState += ampGainSlewPerSample;
                else if (diff < -ampGainSlewPerSample)
                    v.ampGainState -= ampGainSlewPerSample;
                else
                    v.ampGainState = v.ampGain;
            }
            else
            {
                v.ampGainState = v.ampGain;
            }

            // NaN/Inf guard: a runaway recursive filter can poison its own
            // state, so reset the voice filter and mute this sample.
            if (!std::isfinite(sample)
                || (stereo && !std::isfinite(sampleRight)))
            {
                safetyNonFiniteCount.fetch_add(1, std::memory_order_relaxed);

                if (filterPtr != nullptr)
                {
                    resetFilter(v);
                    v.filterNeedsCoeffs = true;
                    safetyFilterResetCount.fetch_add(1,
                                                    std::memory_order_relaxed);
                }

                sample = 0.0f;
                sampleRight = 0.0f;
            }

            if (v.stealing)
            {
                sample *= v.stealFadeGain;

                if (stereo)
                    sampleRight *= v.stealFadeGain;

                if (v.stealFadeGain <= v.stealFadeDelta)
                {
                    sample = 0.0f;
                    sampleRight = 0.0f;

                    if (v.pendingNote >= 0)
                    {
#if defined(KLANG_CLAP_PROTOTYPE) && KLANG_CLAP_PROTOTYPE
                        if (v.clapNoteId >= 0
                            && v.clapNoteId != v.pendingClapNoteId)
                            queueClapNoteEnd(v, 0);

                        v.clapNoteId = v.pendingClapNoteId;
                        v.clapPort = v.pendingClapPort;
                        v.clapChannel = v.pendingClapChannel;
                        v.clapKey = v.pendingClapKey;
                        v.setClapMods(v.pendingClapMod);
                        v.pendingClapMod.fill(0.0f);
                        v.pendingClapModMask = 0;
                        v.clapDriveSmooth.setCurrentAndTargetValue(
                            chunkDriveG[(size_t) i]);
                        if (v.clapMod[(size_t)Voice::CT_LfoDelay] != 0.0f)
                            v.lfoDelayRemaining = juce::jlimit(
                                0.0f, 7.5f,
                                cachedParam.p_lfoDelay->load()
                                    + 7.5f
                                          * v.clapMod[(size_t)Voice::CT_LfoDelay]);
                        if (v.clapMod[(size_t)Voice::CT_Lfo2Delay] != 0.0f)
                            v.lfo2DelayRemaining = juce::jlimit(
                                0.0f, 7.5f,
                                cachedParam.p_lfo2Delay->load()
                                    + 7.5f
                                          * v.clapMod[(size_t)Voice::CT_Lfo2Delay]);
                        if (v.clapMod[(size_t)Voice::CT_Lfo3Delay] != 0.0f)
                            v.lfo3DelayRemaining = juce::jlimit(
                                0.0f, 7.5f,
                                cachedParam.p_lfo3Delay->load()
                                    + 7.5f
                                          * v.clapMod[(size_t)Voice::CT_Lfo3Delay]);
                        v.pendingClapNoteId = -1;
#endif
                        startVoiceNow(v, v.pendingNote, v.pendingVelocity, true,
                                      numSamples - (offset + i),
                                      v.pendingUnisonPos, -1,
                                      v.pendingUnisonGain,
                                      v.pendingLfoFreeOffset,
                                      v.pendingLfo2FreeOffset,
                                      v.pendingLfo3FreeOffset,
                                      chunkDriveG[(size_t)i]);
                        if (v.pendingStackId != 0)
                        {
                            v.stackId = v.pendingStackId;
                            v.pendingStackId = 0;
                        }
                        ampEnvPrecomputed[(size_t)vi] = false;
                    }
                    else
                    {
                        v.stealing = false;
                        v.active = false;
                        v.note = -1;
                        v.env.reset();
                        v.filterEnv.reset();
                        v.auxEnv.reset();
                        ampEnvPrecomputed[(size_t)vi] = false;
                    }
                }
                else
                {
                    v.stealFadeGain -= v.stealFadeDelta;
                }
            }

            if (v.noteFadeGain < 1.0f && !v.filterNeedsCoeffs)
            {
                sample *= v.noteFadeGain;

                if (stereo)
                    sampleRight *= v.noteFadeGain;

                v.noteFadeGain =
                    juce::jmin(1.0f, v.noteFadeGain + v.noteFadeDelta);
            }

            // Braids <-> Plaits switch: fade the old engine out, swap the
            // model and ring at silence, then fade the new engine in.
            if (v.familySwitchPending)
            {
                sample *= v.familyGain;

                if (stereo)
                    sampleRight *= v.familyGain;

                if (v.familyFadingOut)
                {
                    v.familyGain -= v.familyGainDelta;

                    if (v.familyGain <= 0.0f)
                    {
                        v.familyGain = 0.0f;
                        v.familyFadingOut = false;
                        switchVoiceFamily(v, numSamples - (offset + i));
                    }
                }
                else
                {
                    v.familyGain =
                        juce::jmin(1.0f, v.familyGain + v.familyGainDelta);

                    if (v.familyGain >= 1.0f)
                        v.familySwitchPending = false;
                }
            }

            sample *= v.unisonGain;

            if (stereo)
                sampleRight *= v.unisonGain;

            if (paraphonic)
            {
                const float velocity = v.velocitySmooth.getNextValue();
                const float velocityGain =
                    1.0f - velocityToAmp * (1.0f - velocity);
                const float lfoAmp = v.lfoAmpSmooth.getNextValue()
                                     + v.lfo2AmpSmooth.getNextValue()
                                     + v.lfo3AmpSmooth.getNextValue();
                const float amp = juce::jlimit(
                    0.0f, 2.0f, v.ampGainState + lfoAmp);
                const float gain = env * velocityGain * amp;
                sample *= gain;

                if (stereo)
                    sampleRight *= gain;

                applyVoiceAmpSaturation(v, sample, sampleRight, stereo, amp);

                if (stereo)
                {
                    paraInput += sample;
                    paraInputRight += sampleRight;
                }
                else if (paraphonicStereoActive)
                {
                    const float mono = sample * kMonoPanGain;
                    paraInput += mono;
                    paraInputRight += mono;
                }
                else
                {
                    paraInput += sample;
                }

                return;
            }

            if (scopeLfoMode == 0)
            {
                const float scopeValue = stereo
                                             ? kMonoPanGain * (sample + sampleRight)
                                             : sample;

                if (scopePost)
                    scopeSample = scopeValue;

                if (vi == scopeVoiceIndex)
                    pushScopeSample(scopeSample);
            }

            const float velocity = v.velocitySmooth.getNextValue();
            const float velocityGain =
                1.0f - velocityToAmp * (1.0f - velocity);
            const float lfoAmp = v.lfoAmpSmooth.getNextValue()
                                 + v.lfo2AmpSmooth.getNextValue()
                                 + v.lfo3AmpSmooth.getNextValue();
            const float amp = juce::jlimit(
                0.0f, 2.0f, v.ampGainState + lfoAmp);
            const float envGain = env * velocityGain * amp;
            sample *= envGain;

            if (stereo)
                sampleRight *= envGain;

            applyVoiceAmpSaturation(v, sample, sampleRight, stereo, amp);

            if (stereo)
            {
                // Engine panning (including the outer synth-voice pan) is
                // already applied to both channels.
                l += sample;
                r += sampleRight;
                return;
            }

            // A stolen voice can restart mid-chunk with a new unison
            // position; refresh its cached pan gains in that case.
            if (v.unisonPos != voicePanUnisonPos[(size_t)vi])
            {
                float pan = v.unisonPos * 0.5f;
                if (voiceCount > 1)
                {
                    const int panIndex = juce::jlimit(0, voiceCount - 1, vi);
                    pan += voicePanSpread[(size_t)vi]
                           * ((float)panIndex / (float)(voiceCount - 1) * 2.0f
                              - 1.0f);
                }

                pan = juce::jlimit(-1.0f, 1.0f, pan + v.panMod);
                voicePanLeft[(size_t)vi] = std::sqrt(0.5f * (1.0f - pan));
                voicePanRight[(size_t)vi] = std::sqrt(0.5f * (1.0f + pan));
                voicePanUnisonPos[(size_t)vi] = v.unisonPos;
            }

            l += sample * voicePanLeft[(size_t)vi];
            r += sample * voicePanRight[(size_t)vi];
        };

        // Render engine samples after this chunk's modulation has been applied.
        // One-shot Plaits engines (Snare, Bass Drum, Hi-Hat) latch accent and
        // decay on their trigger edge, so they must see the modulated values of
        // this chunk rather than the base host parameters from note-on.
        for (int ai = 0; ai < chunkActiveCount; ++ai)
        {
            const int vi = chunkActive[ai];
            auto& v = voices[(size_t)vi];
            if (!v.active)
                continue;

            auto& engine = engineFor(v);
            const int needed = juce::jmin(
                kRingSize - engine.blockSize() - 2,
                (int)std::ceil((double)n
                               * (engine.sampleRate() / currentSampleRate)) + 2);

            while (availableSamples(v) < needed)
                renderEngineBlock(v);
        }

        for (int i = 0; i < n; ++i)
        {
            ampSatSampleValue = chunkAmpSat[(size_t) i];
            const float testSignal =
                testSine ? chunkTestSignal[(size_t) i] : 0.0f;

            float l = 0.0f;
            float r = 0.0f;
            float paraInput = 0.0f;
            float paraInputRight = 0.0f;

            const float driveG = chunkDriveG[(size_t) i];
            const float oscTrimG = chunkOscTrimG[(size_t) i];

            if (filterPackCount == 0)
            {
                // No SIMD pack exists for this chunk: process each voice in
                // one fused pass, exactly like the scalar path. Only this
                // group's active voices (a worker must not touch another
                // stack's state).
                for (int ai = 0; ai < chunkActiveCount; ++ai)
                {
                    const int vi = chunkActive[ai];
                    auto& v = voices[(size_t) vi];
                    if (!v.active)
                        continue;

                    float env;

                    if (ampEnvPrecomputed[(size_t)vi])
                    {
                        const int group = ampEnvGroup[(size_t)vi];
                        env = ampEnvValues[(size_t)group][(size_t)i];

                        if (!v.stealing
                            && !ampEnvActive[(size_t)group][(size_t)i])
                        {
                            v.active = false;
                            v.note = -1;
                            continue;
                        }
                    }
                    else
                    {
                        env = v.env.getNextSample();

                        if (!v.stealing && !v.env.isActive())
                        {
                            v.active = false;
                            v.note = -1;
                            continue;
                        }
                    }

                    const bool stereo = voiceInternalStereo[(size_t)vi];
                    float sample = 0.0f;
                    float sampleRight = 0.0f;

                    if (stereo)
                        readResampledStereo(v, sample, sampleRight);
                    else
                    {
                        sample = readResampled(v);
                        sampleRight = sample;
                    }

                    const float effectiveLevel = voiceNoiseLevel[(size_t)vi];

                    if (effectiveLevel > 0.0001f)
                    {
                        const float noiseOut = processNoiseSample(
                            v, voiceNoiseFilterCoeff[(size_t)vi],
                            voiceNoiseSvfa1[(size_t)vi],
                            voiceNoiseSvfa2[(size_t)vi],
                            voiceNoiseSvfa3[(size_t)vi]);
                        const float noise = noiseOut * effectiveLevel * 0.70711f;

                        if (stereo)
                        {
                            const float panLeft = paraphonic
                                                      ? kMonoPanGain
                                                      : voicePanLeft[(size_t)vi];
                            const float panRight = paraphonic
                                                       ? kMonoPanGain
                                                       : voicePanRight[(size_t)vi];
                            sample += noise * panLeft;
                            sampleRight += noise * panRight;
                        }
                        else
                        {
                            sample += noise;
                            sampleRight = sample;
                        }
                    }

                    // Oscillator trim: after oscillator/NOISE/AUX are mixed,
                    // before the filter (both mono and stereo voices).
                    sample *= oscTrimG;
                    sampleRight *= oscTrimG;

                    float scopeSample = stereo
                                            ? kMonoPanGain * (sample + sampleRight)
                                            : sample;

                    if (testSine)
                    {
                        if (stereo)
                        {
                            const float panLeft = paraphonic
                                                      ? kMonoPanGain
                                                      : voicePanLeft[(size_t)vi];
                            const float panRight = paraphonic
                                                       ? kMonoPanGain
                                                       : voicePanRight[(size_t)vi];
                            sample = testSignal * panLeft;
                            sampleRight = testSignal * panRight;
                        }
                        else
                        {
                            sample = testSignal;
                            sampleRight = sample;
                        }
                    }

                    if (filterPtr != nullptr)
                    {
                        const float voiceDriveGain =
                            v.perVoiceDriveActive
                                ? v.clapDriveSmooth.getNextValue()
                                : driveG;

                        if (stereo)
                        {
                            float filteredLeft = 0.0f;
                            float filteredRight = 0.0f;
                            filterStereoVoice(v, sample, sampleRight,
                                              voiceDriveGain,
                                              filteredLeft, filteredRight);

                            if (!std::isfinite(filteredLeft)
                                || !std::isfinite(filteredRight))
                            {
                                safetyNonFiniteCount.fetch_add(
                                    1, std::memory_order_relaxed);
                                resetFilter(v);
                                v.filterNeedsCoeffs = true;
                                safetyFilterResetCount.fetch_add(
                                    1, std::memory_order_relaxed);
                                filteredLeft = 0.0f;
                                filteredRight = 0.0f;
                            }

                            const float makeup = voiceMakeupFor(vi);
                            sample = filteredLeft * makeup;
                            sampleRight = filteredRight * makeup;
                        }
                        else if (!v.filterNeedsCoeffs)
                        {
                            const auto runFilter =
                                [&filterPtr, &v, voiceDriveGain] (float x) -> float
                            {
                                const __m128 y = filterPtr(
                                    &v.filterState, _mm_set1_ps(x * voiceDriveGain));
                                alignas(16) float filtered[4];
                                _mm_store_ps(filtered, y);
                                return filtered[0];
                            };

                            float filtered = 0.0f;

                            if (filterOversamplingActive)
                            {
                                float even = 0.0f, odd = 0.0f;
                                v.filterOversampler.up(sample, even, odd);
                                filtered = v.filterOversampler.down(
                                    runFilter(even), runFilter(odd));
                            }
                            else
                            {
                                filtered = runFilter(sample);
                            }

                            sample = filtered * voiceMakeupFor(vi);
                            sampleRight = sample;
                        }
                        else
                        {
                            sample = 0.0f;
                            sampleRight = 0.0f;
                        }
                    }

                    processVoicePost(vi, sample, sampleRight, stereo,
                                     scopeSample, env, offset, i,
                                     l, r, paraInput, paraInputRight);
                }
            }
            else
            {
            // Build the active voice list from the chunk snapshot (voices that
            // finished their envelope are skipped; no new voice starts inside
            // a chunk), so the per-sample scan only visits chunkActive.
            int activeVoices[kMaxVoices];
            int activeVoiceCount = 0;

            for (int ai = 0; ai < chunkActiveCount; ++ai)
            {
                const int vi = chunkActive[ai];

                if (voices[vi].active)
                    activeVoices[activeVoiceCount++] = vi;
            }

            // Phase 1: envelopes, voice resampling and noise.
            uint32_t voiceReadyMask = 0u;

            for (int ai = 0; ai < activeVoiceCount; ++ai)
            {
                const int vi = activeVoices[ai];
                auto& v = voices[vi];

                float env;

                if (ampEnvPrecomputed[(size_t)vi])
                {
                    const int group = ampEnvGroup[(size_t)vi];
                    env = ampEnvValues[(size_t)group][(size_t)i];

                    if (!v.stealing
                        && !ampEnvActive[(size_t)group][(size_t)i])
                    {
                        v.active = false;
                        v.note = -1;
                        continue;
                    }
                }
                else
                {
                    env = v.env.getNextSample();

                    if (!v.stealing && !v.env.isActive())
                    {
                        v.active = false;
                        v.note = -1;
                        continue;
                    }
                }

                const bool stereo = voiceInternalStereo[(size_t)vi];
                float sample = 0.0f;
                float sampleRight = 0.0f;

                if (stereo)
                    readResampledStereo(v, sample, sampleRight);
                else
                {
                    sample = readResampled(v);
                    sampleRight = sample;
                }

                const float effectiveLevel = voiceNoiseLevel[(size_t)vi];

                if (effectiveLevel > 0.0001f)
                {
                    const float noiseOut = processNoiseSample(
                        v, voiceNoiseFilterCoeff[(size_t)vi],
                        voiceNoiseSvfa1[(size_t)vi],
                        voiceNoiseSvfa2[(size_t)vi],
                        voiceNoiseSvfa3[(size_t)vi]);

                    // The noise is part of the voice signal, so it passes
                    // through the filter and amp ADSRs like the oscillator.
                    const float noise = noiseOut * effectiveLevel * 0.70711f;

                    if (stereo)
                    {
                        const float panLeft = paraphonic
                                                  ? kMonoPanGain
                                                  : voicePanLeft[(size_t)vi];
                        const float panRight = paraphonic
                                                   ? kMonoPanGain
                                                   : voicePanRight[(size_t)vi];
                        sample += noise * panLeft;
                        sampleRight += noise * panRight;
                    }
                    else
                    {
                        sample += noise;
                        sampleRight = sample;
                    }
                }

                // Oscillator trim: after oscillator/NOISE/AUX are mixed,
                // before the filter (both mono and stereo voices).
                sample *= oscTrimG;
                sampleRight *= oscTrimG;

                voiceEnv[(size_t)vi] = env;
                voiceScopePre[(size_t)vi] = stereo
                    ? kMonoPanGain * (sample + sampleRight)
                    : sample;
                voiceDriveG[(size_t)vi] =
                    v.perVoiceDriveActive
                        ? v.clapDriveSmooth.getNextValue()
                        : driveG;

                if (testSine)
                {
                    if (stereo)
                    {
                        const float panLeft = paraphonic
                                                  ? kMonoPanGain
                                                  : voicePanLeft[(size_t)vi];
                        const float panRight = paraphonic
                                                   ? kMonoPanGain
                                                   : voicePanRight[(size_t)vi];
                        sample = testSignal * panLeft;
                        sampleRight = testSignal * panRight;
                    }
                    else
                    {
                        sample = testSignal;
                        sampleRight = sample;
                    }
                }

                voiceFilterInput[(size_t)vi] = sample;
                voiceFilterInputR[(size_t)vi] = sampleRight;
                voiceFilteredSample[(size_t)vi] = sample;
                voiceFilteredSampleR[(size_t)vi] = sampleRight;
                voiceReadyMask |= (1u << (unsigned)vi);
            }

            // Phase 2: filter. Lockstep groups of up to four voices share one
            // SSE call per filter step; everything else uses the scalar path.
            uint32_t filteredByPackMask = 0u;

            if (filterPtr != nullptr)
            {
                for (int p = 0; p < filterPackCount; ++p)
                {
                    auto& pack = filterPacks[(size_t)p];

                    if (!pack.valid)
                        continue;

                    bool canProcess = true;

                    for (int m = 0; m < pack.memberCount; ++m)
                    {
                        const int vi = pack.members[m];

                        if (!(voiceReadyMask & (1u << (unsigned)vi))
                            || voices[vi].filterNeedsCoeffs)
                        {
                            canProcess = false;
                            break;
                        }
                    }

                    if (!canProcess)
                    {
                        scatterFilterPack(pack);
                        continue;
                    }

                    alignas(16) float lanes[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
                    alignas(16) float outA[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
                    alignas(16) float outB[4] = { 0.0f, 0.0f, 0.0f, 0.0f };

                    if (filterOversamplingActive)
                    {
                        alignas(16) float evenLanes[4] = {
                            0.0f, 0.0f, 0.0f, 0.0f
                        };

                        for (int m = 0; m < pack.memberCount; ++m)
                        {
                            const int vi = pack.members[m];
                            const int channel = pack.channels[m];
                            float even = 0.0f, odd = 0.0f;
                            const float voiceDrive =
                                voiceDriveG[(size_t)vi];
                            const float input =
                                channel == 0 ? voiceFilterInput[(size_t)vi]
                                             : voiceFilterInputR[(size_t)vi];
                            filterLaneOversampler(vi, channel).up(
                                input, even, odd);
                            lanes[m] = odd * voiceDrive;
                            evenLanes[m] = even * voiceDrive;
                        }

                        // Same argument evaluation order as the scalar
                        // down(runFilter(even), runFilter(odd)) call.
                        const __m128 yOdd = filterPtr(
                            &pack.state, _mm_set_ps(lanes[3], lanes[2],
                                                   lanes[1], lanes[0]));
                        _mm_store_ps(outB, yOdd);
                        const __m128 yEven = filterPtr(
                            &pack.state, _mm_set_ps(evenLanes[3], evenLanes[2],
                                                   evenLanes[1], evenLanes[0]));
                        _mm_store_ps(outA, yEven);

                        for (int m = 0; m < pack.memberCount; ++m)
                        {
                            const int vi = pack.members[m];
                            const int channel = pack.channels[m];
                            auto& mv = voices[vi];
                            const float filtered =
                                filterLaneOversampler(vi, channel).down(
                                    outA[m], outB[m]);
                            float out = filtered * voiceMakeupFor(vi);

                            if (!std::isfinite(out))
                            {
                                safetyNonFiniteCount.fetch_add(
                                    1, std::memory_order_relaxed);
                                resetFilter(mv);
                                mv.filterNeedsCoeffs = true;
                                safetyFilterResetCount.fetch_add(
                                    1, std::memory_order_relaxed);
                                out = 0.0f;
                            }

                            if (channel == 0)
                                voiceFilteredSample[(size_t)vi] = out;
                            else
                                voiceFilteredSampleR[(size_t)vi] = out;
                            filteredByPackMask |= (1u << (unsigned)vi);
                        }
                    }
                    else
                    {
                        for (int m = 0; m < pack.memberCount; ++m)
                        {
                            const int vi = pack.members[m];
                            lanes[m] = (pack.channels[m] == 0
                                            ? voiceFilterInput[(size_t)vi]
                                            : voiceFilterInputR[(size_t)vi])
                                       * voiceDriveG[(size_t)vi];
                        }

                        const __m128 y = filterPtr(
                            &pack.state, _mm_set_ps(lanes[3], lanes[2],
                                                   lanes[1], lanes[0]));
                        _mm_store_ps(outA, y);

                        for (int m = 0; m < pack.memberCount; ++m)
                        {
                            const int vi = pack.members[m];
                            const int channel = pack.channels[m];
                            auto& mv = voices[vi];
                            float out = outA[m] * voiceMakeupFor(vi);

                            if (!std::isfinite(out))
                            {
                                safetyNonFiniteCount.fetch_add(
                                    1, std::memory_order_relaxed);
                                resetFilter(mv);
                                mv.filterNeedsCoeffs = true;
                                safetyFilterResetCount.fetch_add(
                                    1, std::memory_order_relaxed);
                                out = 0.0f;
                            }

                            if (channel == 0)
                                voiceFilteredSample[(size_t)vi] = out;
                            else
                                voiceFilteredSampleR[(size_t)vi] = out;
                            filteredByPackMask |= (1u << (unsigned)vi);
                        }
                    }
                }

                for (int ai = 0; ai < activeVoiceCount; ++ai)
                {
                    const int vi = activeVoices[ai];

                    if (!(voiceReadyMask & (1u << (unsigned)vi))
                        || (filteredByPackMask & (1u << (unsigned)vi)))
                        continue;

                    auto& v = voices[vi];
                    float sample = voiceFilterInput[(size_t)vi];
                    float sampleRight = voiceFilterInputR[(size_t)vi];

                    if (voiceInternalStereo[(size_t)vi])
                    {
                        float filteredLeft = 0.0f;
                        float filteredRight = 0.0f;
                        filterStereoVoice(v, sample, sampleRight,
                                          voiceDriveG[(size_t)vi],
                                          filteredLeft, filteredRight);

                        if (!std::isfinite(filteredLeft)
                            || !std::isfinite(filteredRight))
                        {
                            safetyNonFiniteCount.fetch_add(
                                1, std::memory_order_relaxed);
                            resetFilter(v);
                            v.filterNeedsCoeffs = true;
                            safetyFilterResetCount.fetch_add(
                                1, std::memory_order_relaxed);
                            filteredLeft = 0.0f;
                            filteredRight = 0.0f;
                        }

                        const float makeup = voiceMakeupFor(vi);
                        sample = filteredLeft * makeup;
                        sampleRight = filteredRight * makeup;
                    }
                    else if (!v.filterNeedsCoeffs)
                    {
                        const float voiceDrive = voiceDriveG[(size_t)vi];
                        const auto runFilter =
                            [&filterPtr, &v, voiceDrive] (float x) -> float
                        {
                            const __m128 y =
                                filterPtr(&v.filterState, _mm_set1_ps(x * voiceDrive));
                            alignas(16) float filtered[4];
                            _mm_store_ps(filtered, y);
                            return filtered[0];
                        };

                        float filtered = 0.0f;

                        if (filterOversamplingActive)
                        {
                            float even = 0.0f, odd = 0.0f;
                            v.filterOversampler.up(sample, even, odd);
                            filtered = v.filterOversampler.down(
                                runFilter(even), runFilter(odd));
                        }
                        else
                        {
                            filtered = runFilter(sample);
                        }

                        sample = filtered * voiceMakeupFor(vi);
                        sampleRight = sample;
                    }
                    else
                    {
                        sample = 0.0f;
                        sampleRight = 0.0f;
                    }

                    voiceFilteredSample[(size_t)vi] = sample;
                    voiceFilteredSampleR[(size_t)vi] = sampleRight;
                }
            }

            // Phase 3: post-processing in the original voice order.
            for (int ai = 0; ai < activeVoiceCount; ++ai)
            {
                const int vi = activeVoices[ai];

                if (!(voiceReadyMask & (1u << (unsigned)vi)))
                    continue;

                const bool stereo = voiceInternalStereo[(size_t)vi];
                processVoicePost(vi, voiceFilteredSample[(size_t)vi],
                                 voiceFilteredSampleR[(size_t)vi], stereo,
                                 voiceScopePre[(size_t)vi],
                                 voiceEnv[(size_t)vi], offset, i, l, r,
                                 paraInput, paraInputRight);
            }
            }

            if (paraphonic)
            {
                if (paraphonicStereoActive)
                {
                    float filteredLeft = paraInput;
                    float filteredRight = paraInputRight;

                    if (filterPtr != nullptr)
                    {
                        if (paraFilterReady)
                        {
                            const auto runParaFilterState =
                                [&filterPtr, driveG](
                                    sst::filters::QuadFilterUnitState& state,
                                    float x) -> float
                            {
                                const __m128 y =
                                    filterPtr(&state, _mm_set1_ps(x * driveG));
                                alignas(16) float filteredValues[4];
                                _mm_store_ps(filteredValues, y);
                                return filteredValues[0];
                            };

                            if (filterOversamplingActive)
                            {
                                float evenL = 0.0f, oddL = 0.0f;
                                float evenR = 0.0f, oddR = 0.0f;
                                paraFilterOversampler.up(paraInput, evenL, oddL);
                                paraFilterOversamplerR.up(paraInputRight,
                                                          evenR, oddR);
                                filteredLeft = paraFilterOversampler.down(
                                    runParaFilterState(paraFilterState, evenL),
                                    runParaFilterState(paraFilterState, oddL));
                                filteredRight = paraFilterOversamplerR.down(
                                    runParaFilterState(paraFilterStateR, evenR),
                                    runParaFilterState(paraFilterStateR, oddR));
                            }
                            else
                            {
                                filteredLeft = runParaFilterState(
                                    paraFilterState, paraInput);
                                filteredRight = runParaFilterState(
                                    paraFilterStateR, paraInputRight);
                            }

                            filteredLeft *= filterMakeup;
                            filteredRight *= filterMakeup;
                        }
                        else
                        {
                            filteredLeft = 0.0f;
                            filteredRight = 0.0f;
                        }
                    }

                    if (!std::isfinite(filteredLeft)
                        || !std::isfinite(filteredRight))
                    {
                        safetyNonFiniteCount.fetch_add(
                            1, std::memory_order_relaxed);
                        resetParaphonicFilter();
                        safetyFilterResetCount.fetch_add(
                            1, std::memory_order_relaxed);
                        filteredLeft = 0.0f;
                        filteredRight = 0.0f;
                    }

                    if (scopeLfoMode == 0 && scopeVoiceIndex >= 0)
                    {
                        pushScopeSample(scopePost ? filteredLeft : paraInput);
                    }

                    l = filteredLeft;
                    r = filteredRight;
                }
                else
                {
                    float filtered = paraInput;

                    if (filterPtr != nullptr)
                    {
                        if (paraFilterReady)
                        {
                            const auto runParaFilter = [this, &filterPtr, driveG] (float x) -> float
                            {
                                const __m128 y =
                                    filterPtr(&paraFilterState, _mm_set1_ps(x * driveG));
                                alignas(16) float filteredValues[4];
                                _mm_store_ps(filteredValues, y);
                                return filteredValues[0];
                            };

                            if (filterOversamplingActive)
                            {
                                float even = 0.0f, odd = 0.0f;
                                paraFilterOversampler.up(paraInput, even, odd);
                                filtered = paraFilterOversampler.down(
                                    runParaFilter(even), runParaFilter(odd));
                            }
                            else
                            {
                                filtered = runParaFilter(paraInput);
                            }

                            filtered *= filterMakeup;
                        }
                        else
                        {
                            filtered = 0.0f;
                        }
                    }

                    // NaN/Inf guard: reset the shared filter if it runs away.
                    if (!std::isfinite(filtered))
                    {
                        safetyNonFiniteCount.fetch_add(
                            1, std::memory_order_relaxed);
                        resetParaphonicFilter();
                        safetyFilterResetCount.fetch_add(
                            1, std::memory_order_relaxed);
                        filtered = 0.0f;
                    }

                    if (scopeLfoMode == 0 && scopeVoiceIndex >= 0)
                    {
                        pushScopeSample(scopePost ? filtered : paraInput);
                    }

                    // Paraphonic is mono, but uses the same equal-power centre
                    // gain as a centred poly voice.
                    l = filtered * kMonoPanGain;
                    r = filtered * kMonoPanGain;
                }
            }

            groupOutL[(size_t) groupIndex][(size_t) i] = l;
            groupOutR[(size_t) groupIndex][(size_t) i] = r;
        }

        for (int p = 0; p < filterPackCount; ++p)
            scatterFilterPack(filterPacks[(size_t)p]);

        // Keep the coefficient maker in sync with the filter's smoothed
        // coefficients. Without this, the next MakeCoeffs call starts from a
        // stale value and the cutoff jumps.
        if (filterPtr != nullptr)
        {
            for (int ai = 0; ai < chunkActiveCount; ++ai)
            {
                const int vi = chunkActive[ai];
                auto& v = voices[vi];
                if (v.active)
                    v.coeffMaker.updateCoefficients(v.filterState);
            }
        }
        };

        if (! poolSessionActive)
        {
            renderGroup(0);
        }
        else
        {
            klang::MulticorePool::Job job;
            job.run = &klangInvokeIndexedTask<decltype(renderGroup)>;
            job.ctx = &renderGroup;
            job.taskCount = stackGroupCount;
            multicorePool.runChunkTasks(job, driverGroupIndex);
        }

        for (int i = 0; i < n; ++i)
        {
            float l = 0.0f;
            float r = 0.0f;

            if (stackGroupCount == 1)
            {
                l = groupOutL[0][(size_t) i];
                r = groupOutR[0][(size_t) i];
            }
            else
            {
                for (int g = 0; g < stackGroupCount; ++g)
                {
                    l += groupOutL[(size_t) g][(size_t) i];
                    r += groupOutR[(size_t) g][(size_t) i];
                }
            }

            const float fade = presetFadeSmooth.getNextValue();
            const float switchFade = filterSwitchSmooth.getNextValue();
            float outL = l * fade * switchFade;
            float outR = r * fade * switchFade;

            // Last line of defence: never hand NaN/Inf to the host.
            if (! std::isfinite(outL))
            {
                safetyNonFiniteCount.fetch_add(1, std::memory_order_relaxed);
                outL = 0.0f;
            }

            if (! std::isfinite(outR))
            {
                safetyNonFiniteCount.fetch_add(1, std::memory_order_relaxed);
                outR = 0.0f;
            }

            left[offset + i] = outL;

            if (right != nullptr)
                right[offset + i] = outR;

            // Live spectrum tap: voice-filtered mix before the master FX chain.
            if (filterSpectrumActive)
                pushFilterSpectrumSample((outL + outR) * 0.5f);
        }
    }

    if (poolSessionActive)
        multicorePool.endBlock();

    // The complete voice mix is now in the buffer.

    // Run the master FX chain and apply the master volume afterwards, so the
    // meter sees the final output.
    masterFx.setHostTempo(hostBpm);
    masterFx.setTapeModulation(tapeDriveMod, tapeSatMod, tapeBiasMod,
                               tapeInGainMod, tapeOutGainMod,
                               wowDepthMod, wowRateMod, wowVarMod, wowDriftMod,
                               flutterDepthMod, flutterRateMod);

    // Direct Multi parameter targets inside the Master FX chain. Amp Volume is
    // a per-voice control now and is handled in the voice pass above.
    for (const auto* id : { "sumVolume", "irPreDelay", "irLowCut", "irMix",
                            "compThrMid", "compRatioMid", "compAttackMid",
                            "compReleaseMid", "compMakeupMid", "tapeInGain",
                            "tapeOutGain" })
    {
        if (auto* p = apvts.getParameter(id))
        {
            const float baseActual = p->convertFrom0to1(p->getValue());
            masterFx.setParameterModulation(
                id, modulatedParamActual(id, baseActual) - baseActual);
        }
    }

    masterFx.process(buffer, numSamples);
    gainSmooth.applyGain(buffer, numSamples);

    // Post-master FX DC/subsonic guard (20 Hz high-pass, gated by a 20 Hz
    // low-pass detector). It only engages when actual DC/subsonic amplitude
    // is large, so it cannot alter normal material or level-invariant checks;
    // otherwise the output is bit-identical.
    {
        const int hpChannels = juce::jmin(numChannels,
                                          (int) outputSafetyHpf.size());

        for (int ch = 0; ch < hpChannels; ++ch)
        {
            auto* samples = buffer.getWritePointer(ch);
            auto& hpf = outputSafetyHpf[(size_t) ch];
            auto& hpf2 = outputSafetyHpf2[(size_t) ch];
            auto& hpf3 = outputSafetyHpf3[(size_t) ch];
            auto& hpf4 = outputSafetyHpf4[(size_t) ch];
            auto& lp = outputSafetyLp[(size_t) ch];
            double& dcEstimate = outputHpfDcEstimate[ch];
            double& gate = outputHpfGate[ch];

            for (int i = 0; i < numSamples; ++i)
            {
                const double x = (double) samples[i];
                const double hp1 = outputHpfB0 * x + outputHpfB1 * hpf.x1
                                   + outputHpfB2 * hpf.x2
                                   - outputHpfA1 * hpf.y1 - outputHpfA2 * hpf.y2;
                hpf.x2 = hpf.x1;
                hpf.x1 = x;
                hpf.y2 = hpf.y1;
                hpf.y1 = hp1;

                // Cascaded identical 20 Hz stages: 48 dB/oct subsonic
                // roll-off while the guard is engaged (gate 0 bypasses all).
                const double hp2 =
                    outputHpfB0 * hp1 + outputHpfB1 * hpf2.x1
                    + outputHpfB2 * hpf2.x2
                    - outputHpfA1 * hpf2.y1 - outputHpfA2 * hpf2.y2;
                hpf2.x2 = hpf2.x1;
                hpf2.x1 = hp1;
                hpf2.y2 = hpf2.y1;
                hpf2.y1 = hp2;

                const double hp3out =
                    outputHpfB0 * hp2 + outputHpfB1 * hpf3.x1
                    + outputHpfB2 * hpf3.x2
                    - outputHpfA1 * hpf3.y1 - outputHpfA2 * hpf3.y2;
                hpf3.x2 = hpf3.x1;
                hpf3.x1 = hp2;
                hpf3.y2 = hpf3.y1;
                hpf3.y1 = hp3out;

                const double hp =
                    outputHpfB0 * hp3out + outputHpfB1 * hpf4.x1
                    + outputHpfB2 * hpf4.x2
                    - outputHpfA1 * hpf4.y1 - outputHpfA2 * hpf4.y2;
                hpf4.x2 = hpf4.x1;
                hpf4.x1 = hp3out;
                hpf4.y2 = hpf4.y1;
                hpf4.y1 = hp;

                const double lpOut =
                    outputLpB0 * x + outputLpB1 * lp.x1 + outputLpB2 * lp.x2
                    - outputHpfA1 * lp.y1 - outputHpfA2 * lp.y2;
                lp.x2 = lp.x1;
                lp.x1 = x;
                lp.y2 = lp.y1;
                lp.y1 = lpOut;

                dcEstimate += 0.01 * (std::abs(lpOut) - dcEstimate);
                const double target =
                    dcEstimate > klangsafety::dcGuardThreshold
                        ? 1.0
                        : (dcEstimate < klangsafety::dcGuardRelease ? 0.0
                                                                    : gate);
                gate += 0.005 * (target - gate);

                if (gate < 1.0e-4 && target == 0.0)
                    gate = 0.0;

                const double y = x + (hp - x) * gate;
                samples[i] = std::isfinite(y) ? (float) y : 0.0f;
            }
        }
    }

    // Memoryless soft ceiling near 0 dBFS (0 latency), stereo-linked so the
    // L/R ratio (pan image) is preserved: below the knee the signal is
    // bit-identical, above it both channels get the same tanh gain and can
    // never pass the ceiling. While the ceiling is actively limiting, a
    // gated 12 kHz low-pass tames the ultrasonic harmonics of hard clipping;
    // otherwise it is bypassed bit-identically.
    {
        const float kneeStart = (float) klangsafety::kneeStart;
        const float ceiling = (float) klangsafety::ceilingLinear;
        const float span = ceiling - kneeStart;

        for (int i = 0; i < numSamples; ++i)
        {
            float peak = 0.0f;

            for (int ch = 0; ch < numChannels; ++ch)
            {
                auto* samples = buffer.getWritePointer(ch);

                if (!std::isfinite(samples[i]))
                {
                    safetyNonFiniteCount.fetch_add(
                        1, std::memory_order_relaxed);
                    samples[i] = 0.0f;
                }

                peak = juce::jmax(peak, std::abs(samples[i]));
            }

            const bool limiting = peak > kneeStart;
            float limiterGain = 1.0f;

            if (limiting)
            {
                safetyClampCount.fetch_add(1, std::memory_order_relaxed);
                const float shaped =
                    kneeStart + span * std::tanh((peak - kneeStart) / span);
                limiterGain = shaped / peak;
            }

            // Gate for the post-ceiling low-pass: engage while limiting,
            // release otherwise (snaps to 0 for bit-identical passthrough).
            const double lpTarget = limiting ? 1.0 : 0.0;
            outputPostLpGate += 0.01 * (lpTarget - outputPostLpGate);

            if (outputPostLpGate < 1.0e-4 && ! limiting)
                outputPostLpGate = 0.0;

            for (int ch = 0; ch < numChannels; ++ch)
            {
                float* samples = buffer.getWritePointer(ch);
                double x = (double) samples[i] * (double) limiterGain;

                auto& lp = outputPostLp[(size_t) juce::jlimit(0, 1, ch)];
                const double lpOut =
                    outputPostLpB0 * x + outputPostLpB1 * lp.x1
                    + outputPostLpB2 * lp.x2
                    - outputPostLpA1 * lp.y1 - outputPostLpA2 * lp.y2;
                lp.x2 = lp.x1;
                lp.x1 = x;
                lp.y2 = lp.y1;
                lp.y1 = lpOut;

                double y = x + (lpOut - x) * outputPostLpGate;

                // Final bound: the low-pass step response may slightly
                // overshoot the ceiling; clamp the residue.
                y = juce::jlimit(-(double) ceiling, (double) ceiling, y);
                samples[i] = (float) y;
                blockPeak = juce::jmax(blockPeak, std::abs(samples[i]));
            }
        }
    }

    for (int m = 0; m < kMultiSlotCount; ++m)
        multiLivePrev[(size_t) m] =
            multiLiveSource[(size_t) m].load(std::memory_order_relaxed);

    // Evaluate Multi button/toggle triggers once per block from the live
    // source values published above. Running this outside the per-voice loop
    // also releases the gate when no voice is rendering (live value 0).
    for (int ti = 0; ti < multiTriggerAudioCount; ++ti)
    {
        const auto& plan = multiTriggerAudio[(size_t) ti];
        const float src = multiLiveSource[(size_t) plan.slot].load(
            std::memory_order_relaxed);
        const bool gate = src >= plan.threshold;
        const float level = juce::jlimit(0.0f, 1.0f, src);
        bool notify = false;

        if (gate != multiTriggerGatePrev[(size_t) ti])
        {
            multiTriggerGatePrev[(size_t) ti] = gate;
            multiTriggerFired[(size_t) ti].store(gate,
                                                 std::memory_order_relaxed);
            notify = true;
        }

        if (std::abs(level - multiTriggerLevelPrev[(size_t) ti]) > 0.001f)
        {
            multiTriggerLevelPrev[(size_t) ti] = level;
            multiTriggerLevel[(size_t) ti].store(level,
                                                 std::memory_order_relaxed);

            // Multi-state (Choice) targets follow the live level scale, so
            // intermediate states need updates even while the gate stays off.
            if (plan.choiceParam)
                notify = true;
        }

        if (notify)
            triggerAsyncUpdate();
    }

    // Publish normal mod-matrix switch destinations once per block and wake
    // the message thread when a level changes.
    {
        bool matrixTriggersChanged = false;

        for (int di = 0; di < kMatrixDestSlots; ++di)
        {
            const auto* spec =
                matrixDestSpecForId(kMatrixDestFirst + di);

            if (spec == nullptr || spec->kind == 0)
                continue;

            const float level =
                juce::jlimit(0.0f, 1.0f, matrixDestValues[(size_t) di]);
            matrixDestLevels[(size_t) di].store(
                level, std::memory_order_relaxed);

            if (std::abs(level - matrixDestLevelPrev[(size_t) di])
                > 0.001f)
            {
                matrixDestLevelPrev[(size_t) di] = level;
                matrixTriggersChanged = true;
            }
        }

        if (matrixTriggersChanged)
            triggerAsyncUpdate();
    }

    if (filterSpectrumActive)
        commitFilterSpectrumWrite();

    publishScopeHistory();
    publishEnvelopeDisplayState();

    const float previousPeak = outputPeak.load(std::memory_order_relaxed);

    if (blockPeak > previousPeak)
        outputPeak.store(blockPeak, std::memory_order_relaxed);

#if defined(KLANG_CLAP_PROTOTYPE) && KLANG_CLAP_PROTOTYPE
    // Report CLAP NOTE_END once a voice has fully finished (including its
    // release tail), so Bitwig can recycle per-note modulation voices.
    for (auto& v : voices)
    {
        if (v.clapNoteId >= 0 && !v.active)
        {
            queueClapNoteEnd(v, (uint32_t)juce::jmax(0, numSamples - 1));
            v.clapNoteId = -1;
            v.clapKey = -1;
            v.clapMod.fill(0.0f);
            v.clapModMask = 0;
            v.pendingClapMod.fill(0.0f);
            v.pendingClapModMask = 0;
        }
    }
#endif
}

void MacroSixAudioProcessor::publishEnvelopeDisplayState() noexcept
{
    const auto publish = [this](int envIndex, const SurgeVoiceEnvelope& env,
                                int voice, bool voiceActive)
    {
        int stage = 0;
        float progress = 0.0f;
        float level = 0.0f;

        if (voiceActive && env.getDisplayPosition(stage, progress, level))
            envelopeDisplay.publish(envIndex, voice,
                                    (float) stage + progress);
        else
            envelopeDisplay.publish(envIndex, voice, -1.0f);
    };

    for (int vi = 0; vi < kMaxVoices; ++vi)
    {
        const auto& v = voices[(size_t) vi];
        const bool active = v.active;
        publish(klangenv::kAmpEnvelope, v.env, vi, active);
        publish(klangenv::kFilterEnvelope, v.filterEnv, vi, active);
        publish(klangenv::kAuxEnvelope, v.auxEnv, vi, active);
    }
}

#if defined(KLANG_CLAP_PROTOTYPE) && KLANG_CLAP_PROTOTYPE
bool MacroSixAudioProcessor::supportsDirectEvent(uint16_t spaceId,
                                                 uint16_t type)
{
    if (spaceId != CLAP_CORE_EVENT_SPACE_ID)
        return false;

    return type == CLAP_EVENT_NOTE_ON || type == CLAP_EVENT_NOTE_OFF
           || type == CLAP_EVENT_NOTE_CHOKE || type == CLAP_EVENT_PARAM_MOD;
}

void MacroSixAudioProcessor::handleDirectEvent(const clap_event_header_t* event,
                                               int sampleOffset)
{
    if (event == nullptr || event->space_id != CLAP_CORE_EVENT_SPACE_ID)
        return;

    if (clapInputEventCount >= kClapMaxInputEvents)
        return;

    ClapInputEvent e;
    e.time = juce::jmax(0, (int)event->time - sampleOffset);

    switch (event->type)
    {
    case CLAP_EVENT_NOTE_ON:
    case CLAP_EVENT_NOTE_OFF:
    case CLAP_EVENT_NOTE_CHOKE:
    {
        const auto* note = reinterpret_cast<const clap_event_note*>(event);
        e.kind = event->type == CLAP_EVENT_NOTE_ON
                     ? ClapInputEvent::Kind::NoteOn
                     : (event->type == CLAP_EVENT_NOTE_OFF
                            ? ClapInputEvent::Kind::NoteOff
                            : ClapInputEvent::Kind::NoteChoke);
        e.noteId = note->note_id;
        e.port = note->port_index;
        e.channel = note->channel;
        e.key = note->key;
        e.velocity = (float)note->velocity;
        clapInputEvents[(size_t)clapInputEventCount++] = e;
        break;
    }
    case CLAP_EVENT_PARAM_MOD:
    {
        const auto* mod = reinterpret_cast<const clap_event_param_mod*>(event);
        e.kind = ClapInputEvent::Kind::ParamMod;
        e.paramId = mod->param_id;
        e.noteId = mod->note_id;
        e.port = mod->port_index;
        e.channel = mod->channel;
        e.key = mod->key;
        e.amount = mod->amount;
        clapInputEvents[(size_t)clapInputEventCount++] = e;
        break;
    }
    default:
        break;
    }
}

void MacroSixAudioProcessor::processClapInputEvents()
{
    const int count = clapInputEventCount;
    clapInputEventCount = 0;

    for (int i = 0; i < count; ++i)
    {
        const auto e = clapInputEvents[(size_t)i];

        if (e.kind == ClapInputEvent::Kind::NoteOn)
        {
            if (e.key < 0 || e.key >= 128)
                continue;

            if (seqMidiRootOnly)
            {
                seqRootNote.store(e.key, std::memory_order_relaxed);
                continue;
            }

            keyHeld[(size_t)e.key] = true;
            noteSustained[(size_t)e.key] = false;
            seqRootNote.store(e.key, std::memory_order_relaxed);

            // Latch handling mirrors the MIDI path in processBlock: a new
            // chord replaces the latched one only after every previously
            // latched key was released, and the note stays latched (and
            // sounding) after its key is released.
            if (cachedParam.p_latch->load() > 0.5f)
            {
                bool anyHeld = false;

                for (bool held : latchHeld)
                    if (held)
                    {
                        anyHeld = true;
                        break;
                    }

                if (! anyHeld)
                {
                    for (int n = 0; n < 128; ++n)
                    {
                        if (latchedNotes[(size_t)n])
                        {
                            releaseVoicesForNote(n);
                            keyHeld[(size_t)n] = false;
                            latchedNotes[(size_t)n] = false;
                        }
                    }

                    maybeTriggerGlobalLfoFadeOut();
                }

                latchHeld[(size_t)e.key] = true;
                latchedNotes[(size_t)e.key] = true;
            }

            pushClapKeyNote(e.key, e.noteId);

            if (clapDebugEnabled())
                clapDebugLog("NOTE_ON key=" + juce::String(e.key)
                             + " vel=" + juce::String(e.velocity, 3)
                             + " noteId=" + juce::String(e.noteId)
                             + " ch=" + juce::String(e.channel)
                             + " port=" + juce::String(e.port));

            startNote(e.key, e.velocity, e.noteId, e.channel, e.port);
        }
        else if (e.kind == ClapInputEvent::Kind::NoteOff
                 || e.kind == ClapInputEvent::Kind::NoteChoke)
        {
            if (e.key < 0 || e.key >= 128)
                continue;

            if (seqMidiRootOnly && clapKeyNoteCount[(size_t)e.key] == 0)
                continue;

            int32_t releaseId = e.noteId;
            if (releaseId >= 0)
            {
                popClapKeyNote(e.key, true, releaseId);
            }
            else
            {
                releaseId = popClapKeyNote(e.key);
            }

            keyHeld[(size_t)e.key] = clapKeyNoteCount[(size_t)e.key] > 0;

            if (clapDebugEnabled())
                clapDebugLog(
                    (e.kind == ClapInputEvent::Kind::NoteOff ? "NOTE_OFF key="
                                                             : "NOTE_CHOKE key=")
                    + juce::String(e.key)
                    + " noteId=" + juce::String(e.noteId)
                    + " resolved=" + juce::String(releaseId)
                    + " ch=" + juce::String(e.channel));

            // Mirror the MIDI path's note-off rules: latched notes keep
            // sounding after the key is released, and with the sustain
            // pedal down the release is deferred until the pedal lifts.
            // A choke always releases immediately. Without this, latched
            // presets (Feierabend: latch on) die at key release in CLAP
            // while the same preset drones and pulses in VST3.
            const bool isChoke = e.kind == ClapInputEvent::Kind::NoteChoke;

            if (! isChoke && cachedParam.p_latch->load() > 0.5f)
            {
                latchHeld[(size_t)e.key] = false;
            }
            else if (! isChoke && sustainPedal)
            {
                noteSustained[(size_t)e.key] = true;
            }
            else if (releaseId >= 0)
            {
                releaseVoicesForNote(e.key, releaseId);
            }
            else
            {
                stopNote(e.key);
            }
        }
        else if (e.kind == ClapInputEvent::Kind::ParamMod)
        {
            applyClapParamMod(e);
        }
    }
}

void MacroSixAudioProcessor::applyClapParamMod(const ClapInputEvent& e)
{
    const auto it = std::lower_bound(
        clapTargetLookup.begin(), clapTargetLookup.end(), e.paramId,
        [](const auto& entry, uint32_t id) { return entry.first < id; });

    if (it == clapTargetLookup.end() || it->first != e.paramId)
        return;

    const int target = (int)it->second;

    static constexpr const char* kTargetNames[Voice::kClapTargetCount] = {
        "cutoff", "resonance", "drive",
        "filterAttack", "filterDecay", "filterSustain", "filterRelease",
        "ampAttack", "ampDecay", "ampSustain", "ampRelease",
        "harmonics", "timbre", "color", "morph", "noiseLevel", "noiseTilt",
        "tuning", "fineTuning", "detune", "ampVolume", "pan",
        "lfoRate", "lfoDelay", "lfoFade", "lfoFadeOut",
        "lfo2Rate", "lfo2Delay", "lfo2Fade", "lfo2FadeOut",
        "bendRange", "oscFm", "oscTriggerGate", "envAmpStrength",
        "envFilterStrength", "envAuxStrength", "envAmpTrig",
        "envFilterTrig", "envAuxTrig", "seqNotes", "seqPitch",
        "plaitsDecay", "plaitsLpgColour", "plaitsLevel",
        "plaitsFmAmount", "plaitsTimbreAmount", "plaitsMorphAmount",
        "auxAttack", "auxDecay", "auxSustain", "auxRelease",
        "lfoRound", "lfo2Round", "seqRange", "glideTime", "spread",
        "auxOscLevel",
        "lfo3Rate", "lfo3Delay", "lfo3Fade", "lfo3FadeOut", "lfo3Round"
    };

    const float amount = (float)e.amount;
    int matchedVoices = 0;

    if (e.noteId >= 0)
    {
        updatePendingClapMod(e.noteId, target, amount);

        for (auto& v : voices)
        {
            const bool matchesActive = v.clapNoteId == e.noteId;
            const bool matchesPending = v.stealing
                                        && v.pendingClapNoteId == e.noteId;

            if (matchesActive)
            {
                ++matchedVoices;
                v.setClapMod(target, amount);
            }

            if (matchesPending)
                v.setPendingClapMod(target, amount);
        }

        if (clapDebugEnabled()
            && clapDebugModChanged(e.paramId, e.noteId, e.key, amount))
            clapDebugLog("PARAM_MOD "
                         + juce::String(kTargetNames[target])
                         + " noteId=" + juce::String(e.noteId)
                         + " key=" + juce::String(e.key)
                         + " ch=" + juce::String(e.channel)
                         + " amount=" + juce::String(amount, 5)
                         + " matched=" + juce::String(matchedVoices));
        return;
    }

    // Monophonic / wildcard modulation: applies to matching voices and to
    // voices started later. Bitwig already folds monophonic modulation into
    // polyphonic amounts, so note-addressed events simply overwrite this.
    clapGlobalMods[(size_t)target] = amount;

    for (auto& v : voices)
    {
        const bool keyMatch =
            e.key < 0 || (v.clapKey == e.key
                          && (e.channel < 0 || v.clapChannel == e.channel));
        const bool pendingKeyMatch =
            e.key < 0
            || (v.pendingClapKey == e.key
                && (e.channel < 0 || v.pendingClapChannel == e.channel));

        if (keyMatch)
        {
            v.setClapMod(target, amount);
            ++matchedVoices;
        }

        if (v.stealing && pendingKeyMatch)
            v.setPendingClapMod(target, amount);
    }

    if (clapDebugEnabled()
        && clapDebugModChanged(e.paramId, e.noteId, e.key, amount))
        clapDebugLog("PARAM_MOD "
                     + juce::String(kTargetNames[target])
                     + " noteId=" + juce::String(e.noteId)
                     + " key=" + juce::String(e.key)
                     + " ch=" + juce::String(e.channel)
                     + " amount=" + juce::String(amount, 5)
                     + " matched=" + juce::String(matchedVoices));
}

static inline uint32_t clapPendingHash(int32_t noteId) noexcept
{
    uint32_t x = (uint32_t)noteId;
    x ^= x >> 16;
    x *= 0x7feb352dU;
    x ^= x >> 15;
    return x & 127u;
}

int MacroSixAudioProcessor::findPendingClapSlot(int32_t noteId)
{
    if (noteId < 0)
        return -1;

    const uint32_t h = clapPendingHash(noteId);
    const int cached = (int)clapPendingLookup[h];

    if (cached >= 0 && cached < kClapPendingModSlots
        && clapPendingMods[(size_t)cached].noteId == noteId)
        return cached;

    for (int i = 0; i < kClapPendingModSlots; ++i)
    {
        if (clapPendingMods[(size_t)i].noteId == noteId)
        {
            clapPendingLookup[h] = (int16_t)i;
            return i;
        }
    }

    return -1;
}

int MacroSixAudioProcessor::createPendingClapSlot(int32_t noteId)
{
    const int idx = clapPendingModNext;
    auto& evicted = clapPendingMods[(size_t)idx];

    if (evicted.noteId >= 0)
    {
        const uint32_t eh = clapPendingHash(evicted.noteId);
        if ((int)clapPendingLookup[eh] == idx)
            clapPendingLookup[eh] = -1;
    }

    clapPendingModNext = (clapPendingModNext + 1) % kClapPendingModSlots;
    evicted = ClapPendingMod{};
    evicted.noteId = noteId;
    clapPendingLookup[clapPendingHash(noteId)] = (int16_t)idx;
    return idx;
}

bool MacroSixAudioProcessor::lookupPendingClapMod(
    int32_t noteId,
    std::array<float, Voice::kClapTargetCount>& mods)
{
    const int idx = findPendingClapSlot(noteId);

    if (idx < 0)
        return false;

    mods = clapPendingMods[(size_t)idx].mods;
    return true;
}

void MacroSixAudioProcessor::storePendingClapMod(
    int32_t noteId,
    const std::array<float, Voice::kClapTargetCount>& mods)
{
    if (noteId < 0)
        return;

    uint64_t modsMask = 0;

    for (int i = 0; i < Voice::kClapTargetCount; ++i)
        if (mods[(size_t)i] != 0.0f)
            modsMask |= Voice::clapBit(i);

    int idx = findPendingClapSlot(noteId);

    if (idx < 0)
        idx = createPendingClapSlot(noteId);

    auto& slot = clapPendingMods[(size_t)idx];
    slot.mods = mods;
    slot.modsMask = modsMask;
}

void MacroSixAudioProcessor::updatePendingClapMod(int32_t noteId, int target,
                                                  float amount)
{
    if (noteId < 0)
        return;

    int idx = findPendingClapSlot(noteId);

    if (idx < 0)
    {
        idx = createPendingClapSlot(noteId);
        auto& created = clapPendingMods[(size_t)idx];
        created.mods = clapGlobalMods;
        created.modsMask = 0;

        for (int i = 0; i < Voice::kClapTargetCount; ++i)
            if (clapGlobalMods[(size_t)i] != 0.0f)
                created.modsMask |= Voice::clapBit(i);
    }

    clapPendingMods[(size_t)idx].setMod(target, amount);
}

void MacroSixAudioProcessor::pushClapKeyNote(int key, int32_t noteId)
{
    if (key < 0 || key >= 128)
        return;

    auto& count = clapKeyNoteCount[(size_t)key];
    auto& head = clapKeyNoteHead[(size_t)key];
    auto& ids = clapKeyNoteIds[(size_t)key];

    if (count >= kClapKeyQueueLength)
    {
        head = (head + 1) % kClapKeyQueueLength;
        --count;
    }

    ids[(size_t)((head + count) % kClapKeyQueueLength)] = noteId;
    ++count;
}

int32_t MacroSixAudioProcessor::popClapKeyNote(int key, bool removeNoteId,
                                               int32_t noteIdToRemove)
{
    if (key < 0 || key >= 128)
        return -1;

    auto& count = clapKeyNoteCount[(size_t)key];
    auto& head = clapKeyNoteHead[(size_t)key];
    auto& ids = clapKeyNoteIds[(size_t)key];

    if (count <= 0)
        return -1;

    if (removeNoteId)
    {
        for (int i = 0; i < count; ++i)
        {
            const int idx = (head + i) % kClapKeyQueueLength;
            if (ids[(size_t)idx] == noteIdToRemove)
            {
                for (int j = i; j + 1 < count; ++j)
                {
                    const int dst = (head + j) % kClapKeyQueueLength;
                    const int src = (head + j + 1) % kClapKeyQueueLength;
                    ids[(size_t)dst] = ids[(size_t)src];
                }
                --count;
                return noteIdToRemove;
            }
        }
        return noteIdToRemove;
    }

    const int32_t result = ids[(size_t)head];
    head = (head + 1) % kClapKeyQueueLength;
    --count;
    return result;
}

void MacroSixAudioProcessor::clearClapKeyNotes()
{
    clapKeyNoteCount.fill(0);
    clapKeyNoteHead.fill(0);
}

void MacroSixAudioProcessor::queueClapNoteEnd(const Voice& v, uint32_t time)
{
    if (v.clapNoteId < 0)
        return;

    const int key = v.clapKey >= 0 ? (int)v.clapKey : v.note;
    if (key >= 0 && key < 128)
        popClapKeyNote(key, true, v.clapNoteId);

    for (int i = 0; i < clapEndedCount; ++i)
        if (clapEndedNotes[(size_t)i].noteId == v.clapNoteId)
            return;

    if (clapEndedCount >= kClapMaxEndedNotes)
        return;

    ClapEndedNote ended;
    ended.noteId = v.clapNoteId;
    ended.port = v.clapPort;
    ended.channel = v.clapChannel;
    ended.key = v.clapKey >= 0 ? v.clapKey : (int16_t)v.note;
    ended.time = time;
    clapEndedNotes[(size_t)clapEndedCount++] = ended;
}

void MacroSixAudioProcessor::addOutboundEventsToQueue(
    const clap_output_events* outEvents, const juce::MidiBuffer&,
    int sampleOffset)
{
    if (outEvents == nullptr)
        return;

    for (int i = 0; i < clapEndedCount; ++i)
    {
        const auto& ended = clapEndedNotes[(size_t)i];
        clap_event_note evt{};
        evt.header.size = sizeof(clap_event_note);
        evt.header.type = (uint16_t)CLAP_EVENT_NOTE_END;
        evt.header.time = (uint32_t)juce::jmax(0, (int)ended.time + sampleOffset);
        evt.header.space_id = CLAP_CORE_EVENT_SPACE_ID;
        evt.header.flags = 0;
        evt.port_index = ended.port;
        evt.channel = ended.channel;
        evt.key = ended.key;
        evt.note_id = ended.noteId;
        evt.velocity = 0.0;
        outEvents->try_push(outEvents,
                            reinterpret_cast<const clap_event_header*>(&evt));
    }

    clapEndedCount = 0;
}

bool MacroSixAudioProcessor::voiceInfoGet(clap_voice_info* info)
{
    if (info == nullptr)
        return false;

    const int voiceCount =
        cachedParam.p_voiceCount != nullptr
            ? juce::jlimit(1, kMaxVoices, (int)cachedParam.p_voiceCount->load())
            : 12;
    info->voice_count = (uint32_t)voiceCount;
    info->voice_capacity = (uint32_t)kMaxVoices;
    info->flags = CLAP_VOICE_INFO_SUPPORTS_OVERLAPPING_NOTES;
    return true;
}
#endif

int MacroSixAudioProcessor::readFilterSpectrumSamples(float* dest,
                                                      int maxSamples) const
{
    if (dest == nullptr || maxSamples <= 0)
        return 0;

    const int count = juce::jmin(maxSamples, kFilterSpectrumRingSize);
    const int write = filterSpectrumWritePos.load(std::memory_order_acquire);
    int start = write - count;

    if (start < 0)
        start += kFilterSpectrumRingSize;

    const int firstRun = juce::jmin(count, kFilterSpectrumRingSize - start);

    for (int i = 0; i < firstRun; ++i)
        dest[i] = filterSpectrumBuffer[(size_t) start + (size_t) i].load(
            std::memory_order_relaxed);

    for (int i = firstRun; i < count; ++i)
        dest[i] = filterSpectrumBuffer[(size_t) (i - firstRun)].load(
            std::memory_order_relaxed);

    return count;
}

int MacroSixAudioProcessor::readScopeSamples(float* dest, int maxSamples) const
{
    if (dest == nullptr || maxSamples <= 0)
        return 0;

    const int write = scopeWritePos.load(std::memory_order_acquire);
    const int valid = juce::jlimit(0, kScopeBufferSize,
                                   scopeValidSamples.load(std::memory_order_acquire));
    const int count = juce::jmin(maxSamples, valid);

    if (count <= 0)
        return 0;

    // Copy the ring in at most two contiguous runs instead of computing a
    // modulo per sample. The samples are sanitised in pushScopeSample(), so no
    // per-value isfinite branch is needed here.
    int start = write - count;

    if (start < 0)
        start += kScopeBufferSize;

    const int firstRun = juce::jmin(count, kScopeBufferSize - start);

    for (int i = 0; i < firstRun; ++i)
        dest[i] = scopeBuffer[(size_t) start + (size_t) i].load(std::memory_order_relaxed);

    for (int i = firstRun; i < count; ++i)
        dest[i] = scopeBuffer[(size_t)(i - firstRun)].load(std::memory_order_relaxed);

    return count;
}

juce::AudioProcessorEditor* MacroSixAudioProcessor::createEditor()
{
    return new MacroSixEditor(*this);
}

void MacroSixAudioProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    apvts.state.setProperty("modMatrixOrder", 14, nullptr);
    apvts.state.setProperty("levelPercentOrder", 2, nullptr);
    apvts.state.setProperty("ladderOrder", 2, nullptr);
    apvts.state.setProperty("lfoShapeOrder", 2, nullptr);
    apvts.state.setProperty("lfoDivisionOrder", 2, nullptr);
    apvts.state.setProperty("envModeOrder", 3, nullptr);
    apvts.state.setProperty("oscTriggerOrder", 2, nullptr);
    apvts.state.setProperty("filterTypeOrder", 2, nullptr);
    apvts.state.setProperty("harmonicsOrder", 2, nullptr);
    apvts.state.setProperty("timbreOrder", 2, nullptr);
    apvts.state.setProperty("bipolarDefaultsFixed", 2, nullptr);
    apvts.state.setProperty("irMixOrder", 2, nullptr);
    apvts.state.setProperty("tapeDriveGainComp", 1, nullptr);
    apvts.state.setProperty("inputCurveOrder", 2, nullptr);
    apvts.state.setProperty("modSourceVersion", 2, nullptr);

    // Keep the stable model id next to the numeric shape value in host states
    // as well: after a model switch following a preset load, a stale modelId
    // from that preset would otherwise resolve to the old model on restore.
    for (int i = 0; i < apvts.state.getNumChildren(); ++i)
    {
        auto child = apvts.state.getChild(i);

        if (child.hasType("PARAM")
            && child.getProperty("id").toString() == "shape")
        {
            const int modelIndex = modelcatalog::clampIndex(
                (int) (double) child.getProperty("value"));

            if (const char* stableId = modelcatalog::at(modelIndex).stableId;
                stableId != nullptr)
                child.setProperty("modelId", juce::String(stableId), nullptr);

            break;
        }
    }

    annotateModChoiceStableIds(apvts.state);

    if (auto xml = apvts.state.createXml())
        copyXmlToBinary(*xml, destData);
}

juce::ValueTree MacroSixAudioProcessor::prepareState(const juce::ValueTree& state)
{
    if (!state.isValid() || !state.hasType(apvts.state.getType()))
        return {};

    // Presets and host states from older versions may not contain parameters
    // that were added later. Fill those in with their defaults so loading an old
    // preset resets the new controls instead of keeping the previous values.
    auto merged = state.createCopy();

    // Resolve stable mod source/destination ids to current choice indices;
    // legacy numeric destination indices are mapped through the old order.
    migrateModChoiceStableIds(merged);

    // Source "None" is no longer offered in the matrix: old states with
    // source choice 0 (None) default to MODW. Indices of all other sources
    // stay unchanged because None remains at slot 0 internally.
    if ((int) state.getProperty("modSourceVersion", 0) < 2)
    {
        const int defaultSource = modSourceDefaultChoiceIndex();

        for (int i = 0; i < merged.getNumChildren(); ++i)
        {
            auto child = merged.getChild(i);

            if (! child.hasType("PARAM"))
                continue;

            const auto id = child.getProperty("id").toString();

            if (! id.startsWith("mod") || ! id.endsWith("Source"))
                continue;

            const auto number = id.substring(3, id.length() - 6);

            if (! number.containsOnly("0123456789"))
                continue;

            const int oldIndex =
                juce::roundToInt((double) child.getProperty("value", 0.0));

            if (oldIndex <= 0)
                child.setProperty("value", (double) defaultSource, nullptr);
        }

        merged.setProperty("modSourceVersion", 2, nullptr);
    }

    // Presets saved by newer versions carry a stable model id on the shape
    // PARAM. Resolve it to the current master index; the numeric value remains
    // the fallback for older presets and host states without modelId.
    for (int i = 0; i < merged.getNumChildren(); ++i)
    {
        auto child = merged.getChild(i);

        if (! child.hasType("PARAM")
            || child.getProperty("id").toString() != "shape")
            continue;

        const auto modelId = child.getProperty("modelId").toString();

        if (modelId.isNotEmpty())
        {
            const int resolved =
                modelcatalog::indexOfStableId(modelId.toRawUTF8());

            if (resolved >= 0)
                child.setProperty("value", resolved, nullptr);
        }

        break;
    }

    // The oscTrim default is model-dependent: an old preset/state without
    // oscTrim gets the calibrated trim of the loaded model, so its sound
    // stays at the calibrated level without storing a value.
    int shapeIndex = 0;

    for (int i = 0; i < merged.getNumChildren(); ++i)
    {
        auto child = merged.getChild(i);

        if (child.hasType("PARAM")
            && child.getProperty("id").toString() == "shape")
        {
            shapeIndex = modelcatalog::clampIndex(
                (int) (double) child.getProperty("value"));
            break;
        }
    }

    // Input curve migration: early development states used four shapes
    // (LIN/EXP/LOG/S) before LOG and EXP were merged into the signed CURVE
    // mode. Older released presets have no curve parameters at all and are
    // left to the default filling below.
    if ((int) state.getProperty("inputCurveOrder", 0) < 2)
    {
        auto findParam = [&merged](const char* id) -> juce::ValueTree
        {
            for (int i = 0; i < merged.getNumChildren(); ++i)
            {
                auto child = merged.getChild(i);
                if (child.hasType("PARAM")
                    && child.getProperty("id").toString() == id)
                    return child;
            }
            return {};
        };

        for (int s = 0; s < inputcurve::sourceCount; ++s)
        {
            auto shapeChild = findParam(inputcurve::kShapeParamIds[s]);
            if (! shapeChild.isValid())
                continue;

            const int oldShape =
                juce::roundToInt((double) shapeChild.getProperty("value"));
            if (oldShape == 2) // old LOG -> CURVE with negative amount
            {
                shapeChild.setProperty("value", 1.0, nullptr);
                if (auto amountChild =
                        findParam(inputcurve::kAmountParamIds[s]);
                    amountChild.isValid())
                    amountChild.setProperty(
                        "value",
                        -std::abs((double) amountChild.getProperty("value")),
                        nullptr);
            }
            else if (oldShape == 3) // old S -> S at index 2
            {
                shapeChild.setProperty("value", 2.0, nullptr);
            }
        }
    }

    // Older presets may carry an IR Mix above the current 25 % ceiling (the
    // parameter used to range to 50 %) or a Tape Drive below the new 0.2
    // floor. Clamp those stored values so the state matches the new ranges.
    for (int i = 0; i < merged.getNumChildren(); ++i)
    {
        auto child = merged.getChild(i);

        if (! child.hasType("PARAM"))
            continue;

        const auto id = child.getProperty("id").toString();
        const double value = (double) child.getProperty("value");

        if (id == "irMix" && value > 25.0)
            child.setProperty("value", 25.0, nullptr);
        else if (id == "tapeDrive" && value < 0.2)
            child.setProperty("value", 0.2, nullptr);
    }

    for (auto* param : getParameters())
    {
        auto* withId = dynamic_cast<juce::AudioProcessorParameterWithID*>(param);
        auto* ranged = dynamic_cast<juce::RangedAudioParameter*>(param);

        if (withId != nullptr && ranged != nullptr)
        {
            if (!merged.getChildWithProperty("id", withId->paramID).isValid())
            {
                juce::ValueTree child("PARAM");
                child.setProperty("id", withId->paramID, nullptr);

                float defaultValue =
                    ranged->convertFrom0to1(ranged->getDefaultValue());

                if (withId->paramID == "oscTrim")
                    defaultValue = modelcatalog::modelTrimDb(shapeIndex);

                child.setProperty("value", defaultValue, nullptr);
                merged.appendChild(child, nullptr);
            }
        }
    }

    // Tape Drive gain normalization (Drive now changes saturation only).
    // Old states compensated Drive through the model's small-signal gain;
    // shift their stored Output Gain once so the old sound stays
    // level-matched. New states carry the marker and skip this.
    if ((int) state.getProperty("tapeDriveGainComp", 0) == 0)
    {
        juce::ValueTree driveChild;
        juce::ValueTree outChild;

        for (int i = 0; i < merged.getNumChildren(); ++i)
        {
            auto child = merged.getChild(i);

            if (! child.hasType("PARAM"))
                continue;

            const auto id = child.getProperty("id").toString();

            if (id == "tapeDrive")
                driveChild = child;
            else if (id == "tapeOutGain")
                outChild = child;
        }

        const double drive = juce::jlimit(
            0.2, 1.0, (double) driveChild.getProperty("value", 0.5));
        const double kOld = 0.01 + 6.0 * drive;
        const double kRef = 0.01 + 6.0 * 0.2;

        if (outChild.isValid() && kOld > 0.0)
        {
            const double outGain =
                (double) outChild.getProperty("value", 15.0);
            const double deltaDb = 20.0 * std::log10(kOld / kRef);
            outChild.setProperty(
                "value", juce::jlimit(-15.0, 45.0, outGain + deltaDb),
                nullptr);
        }
    }

    merged.setProperty("tapeDriveGainComp", 1, nullptr);
    return merged;
}

klang::mseg::Curve MacroSixAudioProcessor::snapshotMseg(int lfoIndex) const
{
    klang::mseg::Curve c = klang::mseg::defaultCurve();

    if (lfoIndex >= 0 && lfoIndex < 3)
        msegStores[(size_t) lfoIndex].snapshot(c);

    return c;
}

void MacroSixAudioProcessor::setMsegCurve(int lfoIndex,
                                          const klang::mseg::Curve& curve)
{
    if (lfoIndex < 0 || lfoIndex >= 3)
        return;

    klang::mseg::Curve c = curve;
    klang::mseg::sanitize(c);
    msegStores[(size_t) lfoIndex].set(c);
    apvts.state.setProperty("mseg" + juce::String(lfoIndex + 1),
                            klang::mseg::encode(c), nullptr);
    msegRevision.fetch_add(1, std::memory_order_relaxed);
}

void MacroSixAudioProcessor::setMsegCurveLive(int lfoIndex,
                                              const klang::mseg::Curve& curve)
{
    if (lfoIndex < 0 || lfoIndex >= 3)
        return;

    klang::mseg::Curve c = curve;
    klang::mseg::sanitize(c);
    msegStores[(size_t) lfoIndex].set(c);
    msegRevision.fetch_add(1, std::memory_order_relaxed);
}

klang::mseg::Curve MacroSixAudioProcessor::getMsegCurve(int lfoIndex) const
{
    if (lfoIndex < 0 || lfoIndex >= 3)
        return klang::mseg::defaultCurve();

    return snapshotMseg(lfoIndex);
}

juce::String MacroSixAudioProcessor::getMsegPresetName(int lfoIndex) const
{
    if (lfoIndex < 0 || lfoIndex >= 3)
        return klang::mseg::kInitName;

    const auto name = msegPresetNames[(size_t) lfoIndex].trim();
    return name.isEmpty() ? juce::String(klang::mseg::kInitName) : name;
}

void MacroSixAudioProcessor::setMsegPreset(int lfoIndex,
                                           const klang::mseg::Curve& curve,
                                           const juce::String& presetName)
{
    if (lfoIndex < 0 || lfoIndex >= 3)
        return;

    klang::mseg::Curve c = curve;
    klang::mseg::sanitize(c);
    msegStores[(size_t) lfoIndex].set(c);

    const auto suffix = juce::String(lfoIndex + 1);
    apvts.state.setProperty("mseg" + suffix, klang::mseg::encode(c), nullptr);

    const auto cleanName = presetName.trim().isEmpty()
                               ? juce::String(klang::mseg::kInitName)
                               : presetName.trim();
    msegPresetNames[(size_t) lfoIndex] = cleanName;
    apvts.state.setProperty("msegName" + suffix, cleanName, nullptr);
    msegRevision.fetch_add(1, std::memory_order_relaxed);
}

void MacroSixAudioProcessor::syncMsegFromState()
{
    for (int i = 0; i < 3; ++i)
    {
        const auto suffix = juce::String(i + 1);
        klang::mseg::Curve c = klang::mseg::defaultCurve();
        const auto text =
            apvts.state.getProperty("mseg" + suffix, "").toString();

        if (text.isNotEmpty())
            klang::mseg::decode(text, c); // unusable text keeps the default

        klang::mseg::sanitize(c);
        msegStores[(size_t) i].set(c);

        auto name =
            apvts.state.getProperty("msegName" + suffix, "").toString().trim();

        if (name.isEmpty())
            name = klang::mseg::kInitName;

        msegPresetNames[(size_t) i] = name;
    }

    msegRevision.fetch_add(1, std::memory_order_relaxed);
}

float MacroSixAudioProcessor::getLfoDisplayPhase(int lfoIndex) const noexcept
{
    if (lfoIndex < 0 || lfoIndex >= 3)
        return 0.0f;

    float p =
        lfoDisplayPhase[(size_t) lfoIndex].load(std::memory_order_relaxed);

    if (! std::isfinite(p))
        p = 0.0f;

    p -= std::floor(p);
    return p;
}

void MacroSixAudioProcessor::loadState(const juce::ValueTree& state)
{
    auto merged = prepareState(state);

    if (!merged.isValid())
        return;

    apvts.replaceState(merged);
    syncMacroMidiAssignmentsFromState();
    syncMultiFromState();
    syncMsegFromState();
    stateLoadGeneration.fetch_add(1, std::memory_order_relaxed);
}

void MacroSixAudioProcessor::getMultiSlot(int slot, MultiSlot& out) const
{
    out = {};

    if (slot < 0 || slot >= kMultiSlotCount)
        return;

    const juce::SpinLock::ScopedLockType lock(multiLock);
    out = multiSlots[(size_t) slot];
}

bool MacroSixAudioProcessor::addOrUpdateMultiTarget(int slot, int destId,
                                                    float amount)
{
    if (slot < 0 || slot >= kMultiSlotCount)
        return false;

    if (destId <= 0 || destId >= kMultiDestChoiceValue
        || modDestChoiceIndexForId(destId) <= 0)
        return false;

    amount = juce::jlimit(-100.0f, 100.0f, amount);

    {
        const juce::SpinLock::ScopedLockType lock(multiLock);
        auto& ms = multiSlots[(size_t) slot];
        bool changed = false;

        for (int i = 0; i < ms.count; ++i)
        {
            if (ms.targets[(size_t) i].dest == destId)
            {
                ms.targets[(size_t) i].amount = amount;
                changed = true;
                break;
            }
        }

        if (! changed)
        {
            if (ms.count >= kMultiMaxTargets)
                return false;

            ms.targets[(size_t) ms.count].dest = destId;
            ms.targets[(size_t) ms.count].amount = amount;
            ++ms.count;
        }
    }

    writeMultiToState();
    multiRevision.fetch_add(1, std::memory_order_relaxed);
    return true;
}

bool MacroSixAudioProcessor::removeMultiTarget(int slot, int destId)
{
    if (slot < 0 || slot >= kMultiSlotCount)
        return false;

    {
        const juce::SpinLock::ScopedLockType lock(multiLock);
        auto& ms = multiSlots[(size_t) slot];

        for (int i = 0; i < ms.count; ++i)
        {
            if (ms.targets[(size_t) i].paramId.isNotEmpty()
                || ms.targets[(size_t) i].dest != destId)
                continue;

            for (int j = i; j + 1 < ms.count; ++j)
                ms.targets[(size_t) j] = ms.targets[(size_t) (j + 1)];

            --ms.count;
            ms.targets[(size_t) ms.count] = {};
            break;
        }
    }

    writeMultiToState();
    multiRevision.fetch_add(1, std::memory_order_relaxed);
    return true;
}

bool MacroSixAudioProcessor::removeMultiTargetAt(int slot, int index)
{
    if (slot < 0 || slot >= kMultiSlotCount)
        return false;

    bool removed = false;

    {
        const juce::SpinLock::ScopedLockType lock(multiLock);
        auto& ms = multiSlots[(size_t) slot];

        if (index >= 0 && index < ms.count)
        {
            for (int j = index; j + 1 < ms.count; ++j)
                ms.targets[(size_t) j] = ms.targets[(size_t) (j + 1)];

            --ms.count;
            ms.targets[(size_t) ms.count] = {};
            removed = true;
        }
    }

    if (removed)
    {
        writeMultiToState();
        multiRevision.fetch_add(1, std::memory_order_relaxed);
    }

    return removed;
}

bool MacroSixAudioProcessor::addOrUpdateMultiTrigger(int slot,
                                                     const juce::String& paramId,
                                                     float thresholdPercent)
{
    if (slot < 0 || slot >= kMultiSlotCount || paramId.isEmpty())
        return false;

    const bool specialAction =
        paramId == "kill" || paramId == "autoGainComp"
        || paramId == "autoGainTape" || paramId == "glideMode";

    if (! specialAction)
    {
        auto* param = apvts.getParameter(paramId);

        if (param == nullptr)
            return false;

        if (dynamic_cast<juce::AudioParameterBool*>(param) == nullptr
            && dynamic_cast<juce::AudioParameterChoice*>(param) == nullptr)
            return false;
    }

    const float threshold = juce::jlimit(0.0f, 100.0f, thresholdPercent);

    {
        const juce::SpinLock::ScopedLockType lock(multiLock);
        auto& ms = multiSlots[(size_t) slot];
        bool changed = false;

        for (int i = 0; i < ms.count; ++i)
        {
            if (ms.targets[(size_t) i].paramId == paramId
                && ms.targets[(size_t) i].isTrigger)
            {
                ms.targets[(size_t) i].dest = 0;
                ms.targets[(size_t) i].amount = threshold;
                changed = true;
                break;
            }
        }

        if (! changed)
        {
            if (ms.count >= kMultiMaxTargets)
                return false;

            auto& t = ms.targets[(size_t) ms.count];
            t = {};
            t.dest = 0;
            t.amount = threshold;
            t.paramId = paramId;
            t.isTrigger = true;
            ++ms.count;
        }
    }

    writeMultiToState();
    multiRevision.fetch_add(1, std::memory_order_relaxed);
    return true;
}

bool MacroSixAudioProcessor::addOrUpdateMultiParam(int slot,
                                                   const juce::String& paramId,
                                                   float amount)
{
    if (slot < 0 || slot >= kMultiSlotCount || paramId.isEmpty())
        return false;

    if (! isDirectMultiParamId(paramId) || apvts.getParameter(paramId) == nullptr)
        return false;

    const float value = juce::jlimit(-100.0f, 100.0f, amount);

    {
        const juce::SpinLock::ScopedLockType lock(multiLock);
        auto& ms = multiSlots[(size_t) slot];
        bool changed = false;

        for (int i = 0; i < ms.count; ++i)
        {
            if (ms.targets[(size_t) i].paramId == paramId
                && ! ms.targets[(size_t) i].isTrigger)
            {
                ms.targets[(size_t) i].dest = 0;
                ms.targets[(size_t) i].amount = value;
                changed = true;
                break;
            }
        }

        if (! changed)
        {
            if (ms.count >= kMultiMaxTargets)
                return false;

            auto& t = ms.targets[(size_t) ms.count];
            t = {};
            t.dest = 0;
            t.amount = value;
            t.paramId = paramId;
            t.isTrigger = false;
            ++ms.count;
        }
    }

    writeMultiToState();
    multiRevision.fetch_add(1, std::memory_order_relaxed);
    return true;
}

bool MacroSixAudioProcessor::removeMultiTrigger(int slot,
                                                const juce::String& paramId)
{
    if (slot < 0 || slot >= kMultiSlotCount)
        return false;

    {
        const juce::SpinLock::ScopedLockType lock(multiLock);
        auto& ms = multiSlots[(size_t) slot];

        for (int i = 0; i < ms.count; ++i)
        {
            if (ms.targets[(size_t) i].paramId != paramId)
                continue;

            for (int j = i; j + 1 < ms.count; ++j)
                ms.targets[(size_t) j] = ms.targets[(size_t) (j + 1)];

            --ms.count;
            ms.targets[(size_t) ms.count] = {};
            break;
        }
    }

    writeMultiToState();
    multiRevision.fetch_add(1, std::memory_order_relaxed);
    return true;
}

void MacroSixAudioProcessor::clearMultiSlot(int slot)
{
    if (slot < 0 || slot >= kMultiSlotCount)
        return;

    {
        const juce::SpinLock::ScopedLockType lock(multiLock);
        multiSlots[(size_t) slot] = {};
    }

    writeMultiToState();
    multiRevision.fetch_add(1, std::memory_order_relaxed);
}

void MacroSixAudioProcessor::setMultiSlot(int slot, const MultiSlot& data)
{
    if (slot < 0 || slot >= kMultiSlotCount)
        return;

    MultiSlot copy;
    copy.count = juce::jlimit(0, kMultiMaxTargets, data.count);

    for (int i = 0; i < copy.count; ++i)
        copy.targets[(size_t) i] = data.targets[(size_t) i];

    {
        const juce::SpinLock::ScopedLockType lock(multiLock);
        multiSlots[(size_t) slot] = copy;
    }

    writeMultiToState();
    multiRevision.fetch_add(1, std::memory_order_relaxed);
}

void MacroSixAudioProcessor::writeMultiToState()
{
    std::array<MultiSlot, kMultiSlotCount> copy;

    {
        const juce::SpinLock::ScopedLockType lock(multiLock);
        copy = multiSlots;
    }

    auto state = apvts.state;

    for (int i = state.getNumChildren() - 1; i >= 0; --i)
        if (state.getChild(i).hasType("MODMULTI"))
            state.removeChild(i, nullptr);

    juce::ValueTree root("MODMULTI");

    for (int s = 0; s < kMultiSlotCount; ++s)
    {
        const auto& ms = copy[(size_t) s];

        if (ms.count <= 0)
            continue;

        juce::ValueTree slotTree("SLOT");
        slotTree.setProperty("index", s, nullptr);

        for (int t = 0; t < juce::jmin(ms.count, kMultiMaxTargets); ++t)
        {
            const auto& entry = ms.targets[(size_t) t];
            juce::ValueTree target("TARGET");

            if (entry.paramId.isNotEmpty())
            {
                target.setProperty("param", entry.paramId, nullptr);
                target.setProperty("amount", entry.amount, nullptr);
                target.setProperty("trigger", entry.isTrigger ? 1 : 0, nullptr);
            }
            else
            {
                target.setProperty("dest", entry.dest, nullptr);
                target.setProperty("amount", entry.amount, nullptr);
            }

            slotTree.appendChild(target, nullptr);
        }

        root.appendChild(slotTree, nullptr);
    }

    if (root.getNumChildren() > 0)
        state.appendChild(root, nullptr);

    rebuildMultiTriggers();
}

void MacroSixAudioProcessor::syncMultiFromState()
{
    std::array<MultiSlot, kMultiSlotCount> loaded{};
    const auto root = apvts.state.getChildWithName("MODMULTI");

    if (root.isValid())
    {
        for (int i = 0; i < root.getNumChildren(); ++i)
        {
            const auto slotTree = root.getChild(i);

            if (! slotTree.hasType("SLOT"))
                continue;

            const int s = (int) slotTree.getProperty("index", -1);

            if (s < 0 || s >= kMultiSlotCount)
                continue;

            auto& dst = loaded[(size_t) s];
            dst.count = 0;

            for (int t = 0; t < slotTree.getNumChildren()
                            && dst.count < kMultiMaxTargets; ++t)
            {
                const auto target = slotTree.getChild(t);

                if (! target.hasType("TARGET"))
                    continue;

                const juce::String paramId =
                    target.getProperty("param", {}).toString();

                if (paramId.isNotEmpty())
                {
                    const bool isTrigger =
                        (bool) target.getProperty("trigger", true);

                    if (isTrigger)
                    {
                        const bool specialAction =
                            paramId == "kill" || paramId == "autoGainComp"
                            || paramId == "autoGainTape"
                            || paramId == "glideMode";

                        if (! specialAction)
                        {
                            auto* param = apvts.getParameter(paramId);

                            if (param == nullptr
                                || (dynamic_cast<juce::AudioParameterBool*>(param)
                                        == nullptr
                                    && dynamic_cast<
                                           juce::AudioParameterChoice*>(param)
                                           == nullptr))
                                continue;
                        }
                    }
                    else
                    {
                        if (! isDirectMultiParamId(paramId)
                            || apvts.getParameter(paramId) == nullptr)
                            continue;
                    }

                    bool duplicate = false;

                    for (int k = 0; k < dst.count; ++k)
                        if (dst.targets[(size_t) k].paramId == paramId
                            && dst.targets[(size_t) k].isTrigger == isTrigger)
                            duplicate = true;

                    if (duplicate)
                        continue;

                    auto& entry = dst.targets[(size_t) dst.count];
                    entry = {};
                    entry.paramId = paramId;
                    entry.isTrigger = isTrigger;
                    entry.amount = isTrigger
                                       ? juce::jlimit(
                                             0.0f, 100.0f,
                                             (float) (double) target
                                                 .getProperty("amount", 0.0))
                                       : juce::jlimit(
                                             -100.0f, 100.0f,
                                             (float) (double) target
                                                 .getProperty("amount", 0.0));
                    ++dst.count;
                    continue;
                }

                const int dest = (int) target.getProperty("dest", 0);

                if (dest <= 0 || dest >= kMultiDestChoiceValue
                    || modDestChoiceIndexForId(dest) <= 0)
                    continue;

                bool duplicate = false;

                for (int k = 0; k < dst.count; ++k)
                    if (dst.targets[(size_t) k].paramId.isEmpty()
                        && dst.targets[(size_t) k].dest == dest)
                        duplicate = true;

                if (duplicate)
                    continue;

                dst.targets[(size_t) dst.count].dest = dest;
                dst.targets[(size_t) dst.count].amount = juce::jlimit(
                    -100.0f, 100.0f,
                    (float) (double) target.getProperty("amount", 0.0));
                ++dst.count;
            }
        }
    }

    {
        const juce::SpinLock::ScopedLockType lock(multiLock);
        multiSlots = loaded;
    }

    multiRevision.fetch_add(1, std::memory_order_relaxed);
}

void MacroSixAudioProcessor::rebuildMultiTriggers()
{
    std::array<MultiSlot, kMultiSlotCount> copy;

    {
        const juce::SpinLock::ScopedLockType lock(multiLock);
        copy = multiSlots;
    }

    std::array<MultiTriggerPlan, kMultiMaxTriggers> plans{};
    int count = 0;

    for (int s = 0; s < kMultiSlotCount; ++s)
    {
        const auto& ms = copy[(size_t) s];

        for (int t = 0; t < ms.count && count < kMultiMaxTriggers; ++t)
        {
            const auto& target = ms.targets[(size_t) t];

            if (target.paramId.isEmpty() || ! target.isTrigger)
                continue;

            plans[(size_t) count] = {};
            plans[(size_t) count].slot = s;
            plans[(size_t) count].threshold =
                juce::jlimit(0.0f, 1.0f, target.amount / 100.0f);

            if (target.paramId == "kill")
                plans[(size_t) count].action = 1;
            else if (target.paramId == "autoGainComp")
                plans[(size_t) count].action = 2;
            else if (target.paramId == "autoGainTape")
                plans[(size_t) count].action = 3;
            else if (target.paramId == "glideMode")
            {
                // 3-state glide (Off / Portamento / Always), scaled by level.
                plans[(size_t) count].action = 4;
                plans[(size_t) count].choiceParam = true;
            }
            else
            {
                auto* param = apvts.getParameter(target.paramId);

                if (param == nullptr)
                    continue;

                if (dynamic_cast<juce::AudioParameterBool*>(param) == nullptr
                    && dynamic_cast<juce::AudioParameterChoice*>(param)
                           == nullptr)
                    continue;

                plans[(size_t) count].param = param;
                plans[(size_t) count].choiceParam =
                    dynamic_cast<juce::AudioParameterChoice*>(param) != nullptr;
            }

            ++count;
        }
    }

    {
        const juce::SpinLock::ScopedLockType lock(multiLock);
        multiTriggerPlans = plans;
        multiTriggerPlanCount = count;
    }

    multiTriggerAppliedGate.fill(false);
    multiTriggerAppliedChoice.fill(-1);
    multiTriggerLevelPrev.fill(-1.0f);

    for (int i = count; i < kMultiMaxTriggers; ++i)
    {
        multiTriggerFired[(size_t) i].store(false,
                                             std::memory_order_relaxed);
        multiTriggerLevel[(size_t) i].store(0.0f,
                                            std::memory_order_relaxed);
    }
}

void MacroSixAudioProcessor::handleAsyncUpdate()
{
    std::array<MultiTriggerPlan, kMultiMaxTriggers> plans;
    int count = 0;

    {
        const juce::SpinLock::ScopedLockType lock(multiLock);
        plans = multiTriggerPlans;
        count = multiTriggerPlanCount;
    }

    // The depth/threshold value defines the level at which the top state is
    // reached; the states below scale evenly across the remaining range.
    auto scaledChoiceIndex = [this](int triggerIndex,
                                    const MultiTriggerPlan& plan,
                                    int numChoices) -> int
    {
        const float level = multiTriggerLevel[(size_t) triggerIndex].load(
            std::memory_order_relaxed);
        const float threshold = plan.threshold;

        if (threshold <= 0.0001f)
            return juce::jmax(0, numChoices - 1);

        if (numChoices <= 1)
            return 0;

        return juce::jlimit(
            0, numChoices - 1,
            (int) std::floor(level * (float) (numChoices - 1) / threshold
                             + 0.00001f));
    };

    auto setGlideModeIndex = [this](int mode)
    {
        const bool glideOn = mode >= 1;
        const bool alwaysOn = mode >= 2;

        if (auto* glide =
                dynamic_cast<juce::AudioParameterBool*>(
                    apvts.getParameter("glide")))
            if ((glide->get() > 0.5f) != glideOn)
                glide->setValueNotifyingHost(glideOn ? 1.0f : 0.0f);

        if (auto* always =
                dynamic_cast<juce::AudioParameterBool*>(
                    apvts.getParameter("glideAlways")))
            if ((always->get() > 0.5f) != alwaysOn)
                always->setValueNotifyingHost(alwaysOn ? 1.0f : 0.0f);
    };

    for (int i = 0; i < count; ++i)
    {
        const bool desired =
            multiTriggerFired[(size_t) i].load(std::memory_order_relaxed);
        const bool gateChanged =
            desired != multiTriggerAppliedGate[(size_t) i];

        if (plans[(size_t) i].action == 1)
        {
            if (gateChanged && desired)
                killLatchedNotes();

            multiTriggerAppliedGate[(size_t) i] = desired;
            continue;
        }
        else if (plans[(size_t) i].action == 2)
        {
            if (gateChanged && desired)
                setCompressorAutoGain(true);

            multiTriggerAppliedGate[(size_t) i] = desired;
            continue;
        }
        else if (plans[(size_t) i].action == 3)
        {
            if (gateChanged && desired)
                setTapeAutoGain(true);

            multiTriggerAppliedGate[(size_t) i] = desired;
            continue;
        }
        else if (plans[(size_t) i].action == 4)
        {
            // 3-state glide (0 = Off, 1 = Portamento, 2 = Always), top state at
            // the trigger threshold, lower states scaled evenly below it.
            const int targetIndex =
                scaledChoiceIndex(i, plans[(size_t) i], 3);

            if (targetIndex != multiTriggerAppliedChoice[(size_t) i])
            {
                multiTriggerAppliedChoice[(size_t) i] = targetIndex;
                setGlideModeIndex(targetIndex);
            }

            multiTriggerAppliedGate[(size_t) i] = desired;
            continue;
        }

        auto* param = plans[(size_t) i].param;

        if (param == nullptr)
            continue;

        if (auto* boolParam = dynamic_cast<juce::AudioParameterBool*>(param))
        {
            // Gate behaviour: on above the threshold, off below it again.
            if (gateChanged)
                boolParam->setValueNotifyingHost(desired ? 1.0f : 0.0f);
        }
        else if (auto* choiceParam =
                     dynamic_cast<juce::AudioParameterChoice*>(param))
        {
            const int numChoices = choiceParam->choices.size();

            if (numChoices > 0)
            {
                const int targetIndex =
                    scaledChoiceIndex(i, plans[(size_t) i], numChoices);

                if (targetIndex != multiTriggerAppliedChoice[(size_t) i])
                {
                    multiTriggerAppliedChoice[(size_t) i] = targetIndex;

                    if (choiceParam->getIndex() != targetIndex)
                        choiceParam->setValueNotifyingHost(
                            choiceParam->convertTo0to1((float) targetIndex));
                }
            }
        }

        multiTriggerAppliedGate[(size_t) i] = desired;
    }

    // Normal mod-matrix rows routed to Multi Edit switch targets.
    for (int di = 0; di < kMatrixDestSlots; ++di)
    {
        const auto* spec = matrixDestSpecForId(kMatrixDestFirst + di);

        if (spec == nullptr || spec->kind == 0)
            continue;

        const float level =
            matrixDestLevels[(size_t) di].load(std::memory_order_relaxed);

        if (spec->kind == 2 || spec->kind == 3 || spec->kind == 4)
        {
            const bool gate = level >= 0.5f;

            if (gate && ! matrixDestAppliedGate[(size_t) di])
            {
                if (spec->kind == 2)
                    killLatchedNotes();
                else if (spec->kind == 3)
                    setCompressorAutoGain(true);
                else
                    setTapeAutoGain(true);
            }

            matrixDestAppliedGate[(size_t) di] = gate;
            continue;
        }

        if (spec->kind == 5)
        {
            const int mode = juce::jlimit(
                0, 2, (int) std::floor(level * 3.0f + 0.00001f));

            if (mode != matrixDestAppliedChoice[(size_t) di])
            {
                matrixDestAppliedChoice[(size_t) di] = mode;
                setGlideModeIndex(mode);
            }
            continue;
        }

        if (spec->kind == 1)
        {
            auto* parameter = apvts.getParameter(spec->paramId);

            if (auto* boolParam =
                    dynamic_cast<juce::AudioParameterBool*>(parameter))
            {
                const bool desired = level >= 0.5f;

                if (desired != matrixDestAppliedGate[(size_t) di])
                {
                    matrixDestAppliedGate[(size_t) di] = desired;
                    boolParam->setValueNotifyingHost(
                        desired ? 1.0f : 0.0f);
                }
            }
            else if (auto* choiceParam =
                         dynamic_cast<juce::AudioParameterChoice*>(parameter))
            {
                if (choiceParam->choices.isEmpty())
                    continue;

                const int numChoices = choiceParam->choices.size();
                const int targetIndex = juce::jlimit(
                    0, numChoices - 1,
                    (int) std::floor(level * (float) numChoices
                                     + 0.00001f));

                if (targetIndex != matrixDestAppliedChoice[(size_t) di])
                {
                    matrixDestAppliedChoice[(size_t) di] = targetIndex;

                    if (choiceParam->getIndex() != targetIndex)
                        choiceParam->setValueNotifyingHost(
                            choiceParam->convertTo0to1((float) targetIndex));
                }
            }
            continue;
        }

        if (spec->kind == 6)
        {
            auto* choiceParam = dynamic_cast<juce::AudioParameterChoice*>(
                apvts.getParameter(spec->paramId));

            if (choiceParam == nullptr || choiceParam->choices.isEmpty())
                continue;

            const int numChoices = choiceParam->choices.size();
            const int targetIndex = juce::jlimit(
                0, numChoices - 1,
                (int) std::floor(level * (float) numChoices + 0.00001f));

            if (targetIndex != matrixDestAppliedChoice[(size_t) di])
            {
                matrixDestAppliedChoice[(size_t) di] = targetIndex;

                if (choiceParam->getIndex() != targetIndex)
                    choiceParam->setValueNotifyingHost(
                        choiceParam->convertTo0to1((float) targetIndex));
            }
        }
    }
}

float MacroSixAudioProcessor::multiParamDeltaNorm(
    const juce::String& paramId) const
{
    float sum = 0.0f;

    for (int s = 0; s < kMultiSlotCount; ++s)
    {
        const auto& ms = multiAudioCache[(size_t) s];
        const float live = multiLivePrev[(size_t) s];

        if (std::abs(live) < 0.00005f)
            continue;

        for (int t = 0; t < ms.count; ++t)
        {
            const auto& target = ms.targets[(size_t) t];

            if (! target.isTrigger && target.dest == 0
                && target.paramId == paramId)
                sum += live * target.amount / 100.0f;
        }
    }

    return sum;
}

float MacroSixAudioProcessor::directParamDeltaNorm(
    const juce::String& paramId) const
{
    float sum = 0.0f;

    if (const auto* spec = matrixDestSpecForParam(paramId))
    {
        const int di = spec->destId - kMatrixDestFirst;

        if (di >= 0 && di < kMatrixDestSlots)
            sum += directMatrixValues[(size_t) di];
    }

    sum += multiParamDeltaNorm(paramId);
    return juce::jlimit(-1.0f, 1.0f, sum);
}

float MacroSixAudioProcessor::modulatedParamActualWithDelta(
    const juce::String& paramId, float baseActual, float delta) const
{
    if (std::abs(delta) < 1.0e-5f)
        return baseActual;

    auto* p = apvts.getParameter(paramId);

    if (p == nullptr)
        return baseActual;

    const float normBase = p->getValue();
    const float normTarget = juce::jlimit(0.0f, 1.0f, normBase + delta);
    return baseActual
           + (p->convertFrom0to1(normTarget) - p->convertFrom0to1(normBase));
}

float MacroSixAudioProcessor::modulatedParamActual(
    const juce::String& paramId, float baseActual) const
{
    return modulatedParamActualWithDelta(paramId, baseActual,
                                         directParamDeltaNorm(paramId));
}

void MacroSixAudioProcessor::setMacroMidiAssignment(int macroIndex,
                                                     int channel, int cc)
{
    if (macroIndex < 0 || macroIndex >= kMacroCount)
        return;

    channel = juce::jlimit(0, 16, channel);
    cc = cc < 0 ? -1 : juce::jlimit(0, 127, cc);

    const auto suffix = juce::String(macroIndex + 1);
    apvts.state.setProperty("midiMacro" + suffix + "Channel", channel, nullptr);
    apvts.state.setProperty("midiMacro" + suffix + "CC", cc, nullptr);
    macroMidiChannel[(size_t) macroIndex].store(channel,
                                                std::memory_order_relaxed);
    macroMidiCC[(size_t) macroIndex].store(cc, std::memory_order_relaxed);
}

void MacroSixAudioProcessor::syncMacroMidiAssignmentsFromState()
{
    for (int m = 0; m < kMacroCount; ++m)
    {
        const auto suffix = juce::String(m + 1);
        const int channel = juce::jlimit(
            0, 16,
            (int) apvts.state.getProperty("midiMacro" + suffix + "Channel", 0));
        const int rawCC = (int) apvts.state.getProperty(
            "midiMacro" + suffix + "CC", 16 + m);
        const int cc = rawCC < 0 ? -1 : juce::jlimit(0, 127, rawCC);
        macroMidiChannel[(size_t) m].store(channel, std::memory_order_relaxed);
        macroMidiCC[(size_t) m].store(cc, std::memory_order_relaxed);
    }
}

namespace
{
bool isGlobalUiStateProperty(const juce::Identifier& name)
{
    const auto& text = name.toString();

    if (text == "theme" || text == "numbersMode" || text == "monitorOn"
        || text == "settingsOpen" || text == "masterFxOpen"
        || text.startsWith("saveDialog") || text.startsWith("midiMacro"))
        return true;

    static const char* const bases[] = {
        "monitorCurve", "monitorScan", "monitorGlow", "monitorOn",
        "highlightColor", "highlightFollowTextStyle",
        "textBrightness", "textSaturation", "textTint",
        "backdropColor", "backdropBrightness", "backdropSaturation",
        "backdropTint"
    };

    for (auto* base : bases)
    {
        const juce::String stem(base);

        if (text == stem)
            return true;

        for (int i = 0; i < 5; ++i)
            if (text == stem + juce::String(i))
                return true;
    }

    return false;
}

class PresetStateUndoAction final : public juce::UndoableAction
{
public:
    PresetStateUndoAction(MacroSixAudioProcessor& processorIn,
                          juce::ValueTree before,
                          juce::ValueTree after)
        : processor(processorIn),
          beforeState(std::move(before)),
          afterState(std::move(after))
    {
    }

    bool perform() override
    {
        processor.applyStatePreservingUndoHistory(afterState);
        return true;
    }

    bool undo() override
    {
        processor.applyStatePreservingUndoHistory(beforeState);
        return true;
    }

    int getSizeInUnits() override
    {
        return 1 + juce::jmax(0, beforeState.getNumChildren()
                                    + afterState.getNumChildren());
    }

private:
    MacroSixAudioProcessor& processor;
    juce::ValueTree beforeState;
    juce::ValueTree afterState;
};
} // namespace

void MacroSixAudioProcessor::applyStatePreservingUndoHistory(
    const juce::ValueTree& state)
{
    if (!state.isValid() || !state.hasType(apvts.state.getType()))
        return;

    auto target = state.createCopy();
    auto& current = apvts.state;

    // Global editor style and overlay-open flags are not part of the preset
    // sound: keep the currently active values, exactly like a normal preset
    // load does. Target-only global UI keys (for example monitor settings or
    // save-dialog state from an older snapshot) must not leak into the
    // current state either.
    for (int i = target.getNumProperties() - 1; i >= 0; --i)
    {
        const auto name = target.getPropertyName(i);

        if (isGlobalUiStateProperty(name) && !current.hasProperty(name))
            target.removeProperty(name, nullptr);
    }

    for (int i = 0; i < current.getNumProperties(); ++i)
    {
        const auto name = current.getPropertyName(i);

        if (isGlobalUiStateProperty(name))
            target.setProperty(name, current.getProperty(name), nullptr);
    }

    // Remove root properties that are absent in the target state.
    juce::Array<juce::Identifier> removeNames;

    for (int i = 0; i < current.getNumProperties(); ++i)
    {
        const auto name = current.getPropertyName(i);

        if (!target.hasProperty(name))
            removeNames.add(name);
    }

    for (const auto& name : removeNames)
        current.removeProperty(name, nullptr);

    for (int i = 0; i < target.getNumProperties(); ++i)
    {
        const auto name = target.getPropertyName(i);
        current.setProperty(name, target.getProperty(name), nullptr);
    }

    // Update the existing PARAM child trees in place. Existing parameter undo
    // actions hold references to these nodes; replacing the whole tree would
    // leave them disconnected from apvts.state.
    auto findTargetParam = [&target](const juce::String& id)
    {
        for (int i = 0; i < target.getNumChildren(); ++i)
        {
            auto child = target.getChild(i);

            if (child.hasType("PARAM")
                && child.getProperty("id").toString() == id)
                return child;
        }

        return juce::ValueTree();
    };

    for (int i = current.getNumChildren() - 1; i >= 0; --i)
    {
        auto child = current.getChild(i);

        if (!child.hasType("PARAM"))
            continue;

        const auto targetChild =
            findTargetParam(child.getProperty("id").toString());

        if (!targetChild.isValid())
        {
            current.removeChild(i, nullptr);
            continue;
        }

        if (targetChild.hasProperty("value"))
            child.setProperty("value", targetChild.getProperty("value"), nullptr);
    }

    for (int i = 0; i < target.getNumChildren(); ++i)
    {
        auto targetChild = target.getChild(i);

        if (!targetChild.hasType("PARAM"))
            continue;

        const auto id = targetChild.getProperty("id").toString();
        bool found = false;

        for (int j = 0; j < current.getNumChildren(); ++j)
        {
            auto child = current.getChild(j);

            if (child.hasType("PARAM")
                && child.getProperty("id").toString() == id)
            {
                found = true;
                break;
            }
        }

        if (!found)
            current.appendChild(targetChild.createCopy(), nullptr);
    }

    // Keep the Multi target list in sync with the restored snapshot.
    for (int i = current.getNumChildren() - 1; i >= 0; --i)
        if (current.getChild(i).hasType("MODMULTI"))
            current.removeChild(i, nullptr);

    if (const auto targetMulti = target.getChildWithName("MODMULTI");
        targetMulti.isValid())
        current.appendChild(targetMulti.createCopy(), nullptr);

    syncMacroMidiAssignmentsFromState();
    syncMultiFromState();
    syncMsegFromState();
    stateLoadGeneration.fetch_add(1, std::memory_order_relaxed);
}

void MacroSixAudioProcessor::loadPresetState(const juce::ValueTree& state,
                                             const juce::String& presetName,
                                             const juce::String& actionName)
{
    auto prepared = prepareState(state);

    if (!prepared.isValid())
        return;

    prepared.setProperty("preset", presetName, nullptr);

    auto beforeState = apvts.copyState();
    undoManager.beginNewTransaction(actionName);

    if (!undoManager.perform(
            new PresetStateUndoAction(*this, beforeState, prepared)))
        applyStatePreservingUndoHistory(prepared);

    clearDefaultPresetLoaded();
}

void MacroSixAudioProcessor::setStateInformation(const void* stateData,
                                                 int sizeInBytes)
{
    if (auto xml = getXmlFromBinary(stateData, sizeInBytes))
    {
        hostStateRestored = true;
        defaultPresetLoaded = false;
        hostStateGeneration.fetch_add(1, std::memory_order_relaxed);
        loadState(juce::ValueTree::fromXml(*xml));
    }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new MacroSixAudioProcessor();
}
