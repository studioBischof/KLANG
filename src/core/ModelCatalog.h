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
constexpr int plaitsCount = 59;
constexpr int count = braidsCount + plaitsCount;
constexpr int plaitsBase = braidsCount;

// The parameter is an AudioParameterChoice over all models in this order:
// 0..46 Braids, 47..105 Plaits (16 original + 8 v1.2 + 34 Palette +
// appended String (stereo)). Appending new models at the end keeps every
// stored index valid.
const ModelInfo& at(int index);

int clampIndex(int index) noexcept;

OscFamily familyOf(int index) noexcept;
bool isPlaits(int index) noexcept;

// Index inside the active engine (0..46 or 0..58).
int familyIndex(int index) noexcept;

// Global parameter index for a model of one engine.
int globalIndex(OscFamily family, int familyModel) noexcept;

// True for Plaits models whose engine carries a fixed stereo image (String
// Machine and the stereo-capable Plaits Palette engines). Those models render
// stereo automatically, without requiring Pan Spread > 0.
bool isNativeStereoModel(int index) noexcept;

// True for Plaits models whose AUX output carries an independent sound (for
// example the synced oscillator pair of Classic VA or the sub oscillator of
// 2-Op FM) that can be mixed into the main output as AUX OSC. Native stereo
// models and engines whose AUX duplicates OUT (6-Op FM) return false.
bool hasAuxOscillator(int index) noexcept;

// Short model-specific description of what AUX OSC adds for this model, or
// nullptr when the model has no independent AUX oscillator output.
const char* auxOscDescription(int index) noexcept;

// Number of independent internal sources for models that spread them over
// Pan Spread / Detune (Braids //x3/-_x3/\/\x3/SIx3, uuuu, WTx4; Plaits
// Chords, Swarm) or carry a native stereo pair (Plaits String Machine and
// native-stereo Palette models). 1 for every other model.
int internalSourceCount(int index) noexcept;

int firstOf(OscFamily family) noexcept;

const char* familyName(OscFamily family) noexcept;

// "Braids OSC" / "Plaits OSC" for section and menu titles.
const char* familyTitle(OscFamily family) noexcept;

} // namespace modelcatalog
