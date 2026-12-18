#include "core/ModelCatalog.h"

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
                { { { "timbre", "TIMBRE", source.timbre },
                    { "color", "COLOR", source.color },
                    { nullptr, nullptr, nullptr } } }
            };
        }

        const auto& plaits = plaitsModelInfo();

        for (int i = 0; i < plaitsCount; ++i)
        {
            const auto& source = plaits[(size_t) i];

            result[(size_t) (plaitsBase + i)] = ModelInfo {
                OscFamily::Plaits, source.name, source.description,
                { { { "harmonics", "HARMONICS", source.harmonics },
                    { "timbre", "TIMBRE", source.timbre },
                    { "morph", "MORPH", source.morph } } }
            };
        }

        return result;
    }();

    return entries;
}

} // namespace

const ModelInfo& at(int index)
{
    return catalog()[(size_t) clampIndex(index)];
}

int clampIndex(int index) noexcept
{
    return index < 0 ? 0 : (index >= count ? count - 1 : index);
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
    case 33: case 34: case 35: case 36: case 37: case 46: case 47: case 48:
    case 49: case 50: case 51: case 52: case 53: case 54: case 55: case 56:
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
        "Adds the same expression at half tick rate.",   // 39 Bytebeat
        "Adds the chord root voice.",                    // 40 Diatonic Chord
        "Adds the root voice.",                          // 41 Scale Stack
        "Adds the root voice.",                          // 42 Wavetable Diatonic Chord
        "Adds the root voice.",                          // 43 Wavetable Scale Stack
        "Adds the bare collision train.",                // 44 Shakers
        "Adds the valve flow.",                          // 45 Brass
        nullptr, // 46 Helix (stereo)
        nullptr, // 47 Skins (stereo)
        nullptr, // 48 Circuit Zaps (stereo)
        nullptr, // 49 Metalwork (stereo)
        nullptr, // 50 Analog Clap (stereo)
        nullptr, // 51 Analog Percussion (stereo)
        nullptr, // 52 Freshets Formant (stereo)
        nullptr, // 53 BubbleTime (stereo)
        nullptr, // 54 ZxPhase48k (stereo)
        nullptr, // 55 ZxPulse48k (stereo)
        nullptr, // 56 Acid (stereo)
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
