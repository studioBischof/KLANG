#pragma once

#include <array>
#include <cstdint>
#include <vector>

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
    // Stable model identifier stored in presets ("braids/csaw",
    // "plaits/string-stereo", ...). Never changes when menu ordering changes.
    const char* stableId;
    // Thematic model-menu section heading (uppercased in the menu).
    const char* group;
    // Position within the family's thematic display order (lower first).
    int displayOrder;
    std::array<OscMacro, 3> macros;
};

namespace modelcatalog
{

constexpr int braidsCount = 49;
constexpr int plaitsCount = 59;
constexpr int count = braidsCount + plaitsCount;
constexpr int plaitsBase = braidsCount;

// The parameter is an AudioParameterChoice over all models in this
// append-only master order: 0..48 Braids (47 original + SAM1/SAM2 appended
// from Tom Burns' Braids Renaissance), 49..107 Plaits (16 original + 8 v1.2 +
// 34 Palette + appended String (stereo) variant at index 58). The catalog
// array order is the index order: the Voice engine registration, the
// per-model tables in PlaitsEngine and ModelCatalog, and the manual follow
// it. The thematic menu order is display-only (ModelInfo::group and
// displayOrder; see displayOrder() below) and never renumbers presets.
const ModelInfo& at(int index);

int clampIndex(int index) noexcept;

// Resolves a stable model identifier ("plaits/string-stereo", ...) to its
// master index, or -1 when the identifier is unknown.
int indexOfStableId(const char* stableId) noexcept;

// Global master indices of one family in thematic display order (menu and
// model step buttons).
const std::vector<int>& displayOrder(OscFamily family);

OscFamily familyOf(int index) noexcept;
bool isPlaits(int index) noexcept;

// Index inside the active engine (0..46 or 0..58).
int familyIndex(int index) noexcept;

// Global parameter index for a model of one engine.
int globalIndex(OscFamily family, int familyModel) noexcept;

// Per-model level calibration in dB, indexed by the global master index
// 0..107 (49 Braids + 59 Plaits). This is the calibrated default of the
// oscTrim control for the model (the engine itself runs without per-model
// gain trims); positive values lift quiet models, negative values attenuate
// overly loud ones.
float modelTrimDb(int index) noexcept;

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
