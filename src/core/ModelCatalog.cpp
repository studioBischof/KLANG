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
            return 1;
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
