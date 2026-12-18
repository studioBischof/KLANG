#pragma once

#include <array>
#include <cstdint>

// The two oscillator engines KLANG can host.
enum class OscFamily
{
    Braids = 0,
    Plaits = 1
};

// One macro control of the MACRO OSC section. A null parameterId means the
// slot is hidden for that model (Braids only uses two knobs).
struct OscMacro
{
    const char* parameterId;
    const char* title;
    const char* description;
};

struct ModelInfo
{
    OscFamily family;
    const char* name;
    const char* description;
    std::array<OscMacro, 3> macros;
};

namespace modelcatalog
{

constexpr int braidsCount = 47;
constexpr int plaitsCount = 16;
constexpr int count = braidsCount + plaitsCount;
constexpr int plaitsBase = braidsCount;

// The parameter is an AudioParameterChoice over all models in this order:
// 0..46 Braids, 47..62 Plaits. Appending new models at the end keeps every
// stored index valid.
const ModelInfo& at(int index);

int clampIndex(int index) noexcept;

OscFamily familyOf(int index) noexcept;
bool isPlaits(int index) noexcept;

// Index inside the active engine (0..46 or 0..15).
int familyIndex(int index) noexcept;

// Global parameter index for a model of one engine.
int globalIndex(OscFamily family, int familyModel) noexcept;

// Number of independent internal sources for models that spread them over
// Pan Spread / Detune (Braids //x3/-_x3/\/\x3/SIx3, uuuu, WTx4; Plaits
// Chords, Swarm). 1 for every other model.
int internalSourceCount(int index) noexcept;

int firstOf(OscFamily family) noexcept;

const char* familyName(OscFamily family) noexcept;

// "Braids OSC" / "Plaits OSC" for section and menu titles.
const char* familyTitle(OscFamily family) noexcept;

} // namespace modelcatalog
