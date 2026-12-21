#include "core/ModelCatalog.h"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <iterator>

#include "engines/braids/ModelInfo.h"
#include "engines/plaits/ModelInfo.h"

namespace modelcatalog
{
namespace
{

const std::array<ModelInfo, count>& catalog()
{
    static const auto entries = []
    {
        std::array<ModelInfo, count> result {};

        const auto& braids = braidsModelInfo();

        for (int i = 0; i < braidsCount; ++i)
        {
            const auto& source = braids[(size_t) i];

            result[(size_t) i] = ModelInfo {
                OscFamily::Braids, source.name, source.description,
                source.stableId, source.group, source.displayOrder,
                { { { "timbre", "TIMBRE", source.timbre },
                    { "color", "COLOR", source.color },
                    { nullptr, nullptr, nullptr } } }
            };
        }

        const auto& plaits = plaitsModelInfo();

        for (int i = 0; i < plaitsCount; ++i)
        {
            const auto& source = plaits[(size_t) i];

            result[(size_t) plaitsBase + (size_t) i] = ModelInfo {
                OscFamily::Plaits, source.name, source.description,
                source.stableId, source.group, source.displayOrder,
                { { { "harmonics", "HARMONICS", source.harmonics },
                    { "timbre", "TIMBRE", source.timbre },
                    { "morph", "MORPH", source.morph } } }
            };
        }

        return result;
    }();

    return entries;
}

// Returns the thematic group order for a family (as defined in
// NEXT-SESSION.md / the menu layout). Unknown groups sort last.
int groupRank(OscFamily family, const char* group) noexcept
{
    static constexpr const char* braidsGroups[] = {
        "ANALOG & SYNC",
        "MULTI-OSC & SUPER",
        "FILTER & COMB",
        "FORMANT & SPEECH",
        "ADDITIVE & FM",
        "PHYSICAL & WIND",
        "DRUMS",
        "WAVETABLE",
        "NOISE & GLITCH"
    };

    static constexpr const char* plaitsGroups[] = {
        "ANALOG & CLASSIC",
        "FM & PHASE",
        "ADDITIVE & BANKS",
        "WAVETABLE",
        "CHORDS & STACKS",
        "SPEECH & FORMANT",
        "PHYSICAL & WIND",
        "DRUMS & PERCUSSION",
        "NOISE & GRAINS",
        "EXPERIMENTAL & BITWISE"
    };

    if (group == nullptr)
        return 1000;

    if (family == OscFamily::Plaits)
    {
        for (size_t i = 0; i < std::size(plaitsGroups); ++i)
            if (std::strcmp(group, plaitsGroups[i]) == 0)
                return (int) i;

        return 1000;
    }

    for (size_t i = 0; i < std::size(braidsGroups); ++i)
        if (std::strcmp(group, braidsGroups[i]) == 0)
            return (int) i;

    return 1000;
}

// Display-only collation inside a thematic group: symbol-leading names first
// (e.g. /, \, -), then digit-leading names, then letters A-Z. Comparisons
// within a category are case-insensitive ASCII string compares.
int nameCategory(const char* name) noexcept
{
    if (name == nullptr || name[0] == '\0')
        return 0;

    const unsigned char first = (unsigned char) name[0];

    if (std::isalpha(first) != 0)
        return 2;

    if (std::isdigit(first) != 0)
        return 1;

    return 0;
}

int compareModelNames(const char* a, const char* b) noexcept
{
    const int categoryA = nameCategory(a);
    const int categoryB = nameCategory(b);

    if (categoryA != categoryB)
        return categoryA < categoryB ? -1 : 1;

    const char* pa = a != nullptr ? a : "";
    const char* pb = b != nullptr ? b : "";

    // Spaces do not take part in the comparison: "Wavetable" must sort
    // before "Wave Terrain" (letter by letter), not after it (where the
    // space character would win in a raw ASCII comparison).
    for (;;)
    {
        while (*pa == ' ')
            ++pa;

        while (*pb == ' ')
            ++pb;

        if (*pa == '\0' || *pb == '\0')
            break;

        const int ca = std::tolower((unsigned char) *pa);
        const int cb = std::tolower((unsigned char) *pb);

        if (ca != cb)
            return ca < cb ? -1 : 1;

        ++pa;
        ++pb;
    }

    for (;;)
    {
        while (*pa == ' ')
            ++pa;

        while (*pb == ' ')
            ++pb;

        if (*pa != '\0' || *pb != '\0')
            break;

        return 0;
    }

    return *pa == '\0' ? -1 : 1;
}

int compareForDisplay(OscFamily family, int a, int b) noexcept
{
    const auto& infoA = catalog()[(size_t) a];
    const auto& infoB = catalog()[(size_t) b];
    const int rankA = groupRank(family, infoA.group);
    const int rankB = groupRank(family, infoB.group);

    if (rankA != rankB)
        return rankA < rankB ? -1 : 1;

    const int nameOrder = compareModelNames(infoA.name, infoB.name);

    if (nameOrder != 0)
        return nameOrder;

    if (infoA.displayOrder != infoB.displayOrder)
        return infoA.displayOrder < infoB.displayOrder ? -1 : 1;

    return a < b ? -1 : (a > b ? 1 : 0);
}

// Per-model level calibration, in the master index order (0..48 Braids,
// 49..107 Plaits). Previously these values lived in the engines'
// kModelGainDb tables and were always applied on top of the user's oscTrim
// offset; they are now the calibrated default values of the oscTrim control.
constexpr std::array<float, count> kModelTrimDb = {
    // Braids 0..48: CSAW, /\\-_, //-_, FOLD, uuuu, SUB-, SUB/, SYN-, SYN/,
    // //x3, -_x3, /\\x3, SIx3, RING, ////, //uu, TOY*, ZLPF, ZPKF, ZBPF,
    // ZHPF, VOSM, VOWL, VFOF, HARM, FM, FBFM, WTFM, PLUK, BOWD, BLOW, FLUT,
    // BELL, DRUM, KICK, CYMB, SNAR, WTBL, WMAP, WLIN, WTx4, NOIS, TWNQ,
    // CLKN, CLOU, PRTC, QPSK, SAM1, SAM2.
    // Calibrated against the Init preset's chord response (master FX chain
    // bypassed) together with the raw oscillator level grid:
    // - Init chord test: 3-note sustained chord / 4-chord progression RMS and
    //   peak measured with oscTrim applied before the filter; every model is
    //   capped at <= -18 dBFS chord RMS and <= -6 dBFS peak.
    // - Raw grid level safety: tools/osc_level_check.cpp (pitch 60,
    //   0.25/0.5/0.75 macro grid) caps median RMS at <= -14 dBFS and peak at
    //   <= -4 dBFS. This keeps percussive and Init-macro-quiet models from
    //   being falsely boosted because the Init settings suppress them.
    // Positive values lift quiet models; negative values attenuate hot
    // models. Values are in dB; the oscTrim control spans -24 .. +24 dB.
    // CSAW .. //x3
    -10.4f, -13.0f, -11.2f, -13.6f, -14.4f, -14.8f, -13.1f, -14.1f, -8.9f, -11.0f,
    // -_x3 .. ZBPF
    -15.6f, -11.2f, -13.0f, -4.1f, -7.9f, -11.3f, -11.2f, -19.4f, -17.0f, -13.9f,
    // ZHPF .. BOWD
    -10.7f, -20.9f, -10.2f, -2.5f, -14.2f, -14.7f, -14.7f, -14.7f, -4.0f, -3.2f,
    // BLOW .. WTx4
    -2.9f, -8.9f, -3.0f, -2.7f, -4.0f, -2.8f, -4.0f, -8.6f, -14.6f, -10.2f,
    // NOIS .. SAM2
    -4.8f, -2.4f, -5.7f, -9.5f, -5.6f, -3.7f, -14.6f, -11.2f, -6.0f,

    // Plaits 49..107: Classic VA, Waveshaping, 2-Op FM, Formant, Harmonic,
    // Wavetable, Chords, Speech, Swarm, Noise, Particle, String, Modal,
    // Bass Drum, Snare, Hi-Hat, VA + VCF, Phase Distortion, 6-Op FM A/B/C,
    // Wave Terrain, String Machine, Chiptune, Palette engines (Rubato Labs,
    // community), appended String (stereo).
    // Same combined Init-chord + raw-grid calibration as Braids above.
    // Classic VA / Waveshaping / 2-Op FM
    -5.0f, -9.3f, -10.2f,
    // Formant / Harmonic / Wavetable / Chords / Speech
    -4.0f, -8.4f, -6.1f, -10.3f, -4.2f,
    // Swarm / Noise / Particle
    -4.8f, -4.0f, -4.6f,
    // String / Modal / Bass Drum / Snare / Hi-Hat
    -6.3f, -5.0f, -7.2f, -4.0f, -7.0f,
    // Plaits v1.2: VA + VCF / Phase Distortion / 6-Op FM A,B,C /
    // Wave Terrain / String Machine / Chiptune
    -5.1f, -11.8f, -13.6f, -2.9f, -4.4f, -14.4f, -4.5f, -10.7f,
    // Plaits Palette engines (Rubato Labs, community):
    // Natural Speech, Glisson, GENDY, Scanned, Pulsar, Loopback, Lockstep,
    // Tapfield, Phase Weave, Sideband Bank, Undertow, Reed Pipe,
    // Phase Flock, Rulefield, Spectral Spiral, Shakers, Brass, Helix,
    // Skins, Circuit Zaps, Metalwork, Bytebeat, Diatonic Chord,
    // Scale Stack, Wavetable Diatonic Chord, Wavetable Scale Stack,
    // Analog Clap, Analog Percussion, Freshets Formant, Acid,
    // BubbleTime, ZxPhase48k, ZxPulse48k, Supersaw Chords, String (stereo).
    -3.8f, -8.6f, -8.5f, -6.0f, -2.5f, -7.4f, -5.2f, -6.4f, -5.3f, -8.1f,
    -7.6f, -5.0f, -4.3f, -7.3f, -9.0f, -3.3f, -2.7f, -4.3f, -6.0f, -5.6f,
    -6.0f, -3.9f, -2.9f, -2.1f, -4.0f, -4.0f, -6.0f, -5.5f, -4.0f, -4.9f,
    -4.7f, -6.0f, -6.0f, -3.2f, -2.6f
};

} // namespace

const ModelInfo& at(int index)
{
    return catalog()[(size_t) clampIndex(index)];
}

int clampIndex(int index) noexcept
{
    return index < 0 ? 0 : (index >= count ? count - 1 : index);
}

int indexOfStableId(const char* stableId) noexcept
{
    if (stableId == nullptr)
        return -1;

    for (int i = 0; i < count; ++i)
        if (const char* id = catalog()[(size_t) i].stableId;
            id != nullptr && std::strcmp(id, stableId) == 0)
            return i;

    return -1;
}

const std::vector<int>& displayOrder(OscFamily family)
{
    static const std::vector<int> braidsOrder = []
    {
        std::vector<int> result;
        result.reserve(braidsCount);

        for (int i = 0; i < braidsCount; ++i)
            result.push_back(i);

        std::stable_sort(result.begin(), result.end(), [](int a, int b)
        {
            return compareForDisplay(OscFamily::Braids, a, b) < 0;
        });
        return result;
    }();

    static const std::vector<int> plaitsOrder = []
    {
        std::vector<int> result;
        result.reserve(plaitsCount);

        for (int i = 0; i < plaitsCount; ++i)
            result.push_back(plaitsBase + i);

        std::stable_sort(result.begin(), result.end(), [](int a, int b)
        {
            return compareForDisplay(OscFamily::Plaits, a, b) < 0;
        });
        return result;
    }();

    return family == OscFamily::Plaits ? plaitsOrder : braidsOrder;
}

OscFamily familyOf(int index) noexcept
{
    return clampIndex(index) >= plaitsBase ? OscFamily::Plaits : OscFamily::Braids;
}

bool isPlaits(int index) noexcept
{
    return familyOf(index) == OscFamily::Plaits;
}

int familyIndex(int index) noexcept
{
    const int clamped = clampIndex(index);

    return clamped >= plaitsBase ? clamped - plaitsBase : clamped;
}

int globalIndex(OscFamily family, int familyModel) noexcept
{
    const auto clamp = [](int value, int maxValue)
    {
        return value < 0 ? 0 : (value > maxValue ? maxValue : value);
    };

    if (family == OscFamily::Plaits)
        return plaitsBase + clamp(familyModel, plaitsCount - 1);

    return clamp(familyModel, braidsCount - 1);
}

float modelTrimDb(int index) noexcept
{
    return kModelTrimDb[(size_t) clampIndex(index)];
}

int firstOf(OscFamily family) noexcept
{
    return family == OscFamily::Plaits ? plaitsBase : 0;
}

bool isNativeStereoModel(int index) noexcept
{
    const int clamped = clampIndex(index);

    if (clamped < plaitsBase)
        return false;

    switch (clamped - plaitsBase)
    {
    // Official Plaits v1.2: String Machine (voices 1&3 vs 2&4).
    case 22:
    // Plaits Palette engines whose stereo mode renders a real L/R pair:
    // Natural Speech, Glisson, GENDY, Scanned, Loopback, Lockstep, Tapfield,
    // Phase Weave, Sideband Bank, Undertow, Reed Pipe, Phase Flock, Rulefield,
    // Helix, Skins, Circuit Zaps, Metalwork, Analog Clap, Analog Percussion,
    // Freshets Formant, BubbleTime, ZxPhase48k, ZxPulse48k, Acid,
    // Supersaw Chords.
    case 24: case 25: case 26: case 27: case 29: case 30: case 31: case 32:
    case 33: case 34: case 35: case 36: case 37: case 41: case 42: case 43:
    case 44: case 50: case 51: case 52: case 53: case 54: case 55: case 56:
    case 57:
    // Appended stereo variant of the original String model (reuses the stock
    // String engine with the fixed L/C/R string pan).
    case 58:
        return true;
    default:
        return false;
    }
}

const char* auxOscDescription(int index) noexcept
{
    const int clamped = clampIndex(index);

    if (clamped < plaitsBase)
        return nullptr;

    static constexpr const char* kDescriptions[plaitsCount] = {
        // Original 16 models.
        "Adds the hard-synced oscillator pair.",       // 0 Classic VA
        "Adds the alternate waveshaping response.",   // 1 Waveshaping
        "Adds the sub oscillator.",                    // 2 2-Op FM
        "Adds the filtered-noise variant.",            // 3 Formant
        "Adds the complementary organ drawbars.",      // 4 Harmonic
        "Adds the 5-bit wavetable version.",           // 5 Wavetable
        "Adds the chord root voice.",                  // 6 Chords
        "Adds the raw speech excitation.",             // 7 Speech
        "Adds the sine swarm layer.",                  // 8 Swarm
        "Adds the two separated band-pass voices.",    // 9 Noise
        "Adds the raw particle impulses.",             // 10 Particle
        "Adds the raw string exciter.",                // 11 String
        "Adds the raw modal exciter.",                 // 12 Modal
        "Adds the synthetic bass drum.",               // 13 Bass Drum
        "Adds the synthetic snare.",                   // 14 Snare
        "Adds the synthetic hi-hat.",                  // 15 Hi-Hat
        // Plaits v1.2.
        "Adds the soft-clipped high-pass output.",     // 16 VA + VCF
        "Adds the free-running phase-modulation voice.", // 17 Phase Distortion
        nullptr,                                        // 18 6-Op FM Bank A
        nullptr,                                        // 19 6-Op FM Bank B
        nullptr,                                        // 20 6-Op FM Bank C
        "Adds the alternate Sine(y+z) projection.",    // 21 Wave Terrain
        nullptr,                                        // 22 String Machine (stereo)
        "Adds the NES triangle bass.",                 // 23 Chiptune
        // Plaits Palette.
        nullptr, // 24 Natural Speech (stereo)
        nullptr, // 25 Glisson (stereo)
        nullptr, // 26 GENDY (stereo)
        nullptr, // 27 Scanned (stereo)
        "Adds the complementary phase-offset pulse train.", // 28 Pulsar
        nullptr, // 29 Loopback (stereo)
        nullptr, // 30 Lockstep (stereo)
        nullptr, // 31 Tapfield (stereo)
        nullptr, // 32 Phase Weave (stereo)
        nullptr, // 33 Sideband Bank (stereo)
        nullptr, // 34 Undertow (stereo)
        nullptr, // 35 Reed Pipe (stereo)
        nullptr, // 36 Phase Flock (stereo)
        nullptr, // 37 Rulefield (stereo)
        "Adds the quadrature counter-shift projection.", // 38 Spectral Spiral
        "Adds the bare collision train.",                // 39 Shakers
        "Adds the valve flow.",                          // 40 Brass
        nullptr, // 41 Helix (stereo)
        nullptr, // 42 Skins (stereo)
        nullptr, // 43 Circuit Zaps (stereo)
        nullptr, // 44 Metalwork (stereo)
        "Adds the same expression at half tick rate.",   // 45 Bytebeat
        "Adds the chord root voice.",                    // 46 Diatonic Chord
        "Adds the root voice.",                          // 47 Scale Stack
        "Adds the root voice.",                          // 48 Wavetable Diatonic Chord
        "Adds the root voice.",                          // 49 Wavetable Scale Stack
        nullptr, // 50 Analog Clap (stereo)
        nullptr, // 51 Analog Percussion (stereo)
        nullptr, // 52 Freshets Formant (stereo)
        nullptr, // 53 Acid (stereo)
        nullptr, // 54 BubbleTime (stereo)
        nullptr, // 55 ZxPhase48k (stereo)
        nullptr, // 56 ZxPulse48k (stereo)
        nullptr, // 57 Supersaw Chords (stereo)
        nullptr  // 58 String (stereo; reuses the original String engine)
    };

    return kDescriptions[clamped - plaitsBase];
}

bool hasAuxOscillator(int index) noexcept
{
    return auxOscDescription(index) != nullptr;
}

int internalSourceCount(int index) noexcept
{
    const int clamped = clampIndex(index);

    if (clamped >= plaitsBase)
    {
        switch (clamped - plaitsBase)
        {
        case 6:  // Chords: four chord notes
            return 4;
        case 8:  // Swarm: eight independent saw voices
            return 8;
        default:
            return isNativeStereoModel(clamped) ? 2 : 1;
        }
    }

    switch (clamped)
    {
    case 4:   // uuuu: two detuned buzz oscillators
        return 2;
    case 9:   // //x3
    case 10:  // -_x3
    case 11:  // /\x3
    case 12:  // SIx3
        return 3;
    case 40:  // WTx4: four paraphonic wavetable voices
        return 4;
    default:
        return 1;
    }
}

const char* familyName(OscFamily family) noexcept
{
    return family == OscFamily::Plaits ? "Plaits" : "Braids";
}

const char* familyTitle(OscFamily family) noexcept
{
    return family == OscFamily::Plaits ? "PLAITS OSC" : "BRAIDS OSC";
}

} // namespace modelcatalog
