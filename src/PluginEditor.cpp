#include "PluginEditor.h"

#include "PluginLookAndFeel.h"

#include "BinaryData.h"
#include "KlangTutorialsData.h"

#include "ScopeComponent.h"
#include "FilmLayout.h"
#include "ui/TextWrap.h"
#include "ui/UiColumnPlan.h"

#include "core/ModelCatalog.h"
#include "PresetTags.h"
#include "PresetFileUtils.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <limits>
#include <typeinfo>

using namespace polytheme;
using ScopeComponent = polyui::ScopeComponentT<MacroSixAudioProcessor>;

namespace
{
using klang::parsePresetXmlFile;
using klang::sanitizePresetFileName;
using klang::validatePresetNameInput;

// Visibility through the whole parent chain (unlike isShowing(), which also
// requires a native peer; headless checks have no peer).
bool isEffectivelyVisible(const juce::Component* component)
{
    for (const auto* c = component; c != nullptr; c = c->getParentComponent())
        if (! c->isVisible())
            return false;

    return component != nullptr;
}

// Film theme label fonts are swapped at runtime without losing the original
// font of every widget. The backup map lives in the editor (one per instance)
// and tracks which widgets already received their Film font.
void applyFilmFonts(juce::Component& component,
                    std::map<juce::Component*, juce::Font>& backups)
{
    if (auto* label = dynamic_cast<juce::Label*>(&component))
    {
        const auto found = backups.find(label);

        if (found == backups.end())
        {
            const auto original = label->getFont();
            backups.emplace(label, original);
            const bool numeral =
                (bool) label->getProperties().getWithDefault(
                    "filmNumeral", false);
            const bool centreNumeral =
                (bool) label->getProperties().getWithDefault(
                    "filmCentreNumeral", false);
            const bool caption =
                (bool) label->getProperties().getWithDefault(
                    "polyCaption", false);
            const float boxHeight = (float) label->getHeight();
            float targetHeight = original.getHeight();

            // Film minimum text size is 14 px (values 15.5 px Chakra).
            // Only grow when the label box has room; this avoids clipping
            // fader/title labels that still use the compact V05 rows.
            // Labels that have never been laid out (height 0, e.g. the
            // film-only TRIM knob created hidden) will receive their
            // film bounds in the following resized(), so grow them too.
            if (boxHeight >= klangtheme::film::typography::minTextScale
                || boxHeight <= 0.5f)
            {
                const float limit = juce::jmax(
                    boxHeight, klangtheme::film::typography::minTextScale);
                targetHeight = juce::jmax(
                    targetHeight,
                    juce::jmin(
                        numeral
                            ? klangtheme::film::typography::valueScale
                            : klangtheme::film::typography::minTextScale,
                        limit));
            }

            if (centreNumeral)
            {
                // Prototype centre readout: 16 px, or 12.5 px for
                // three-character values (e.g. "-12").
                const float centreSize =
                    label->getText().length() >= 3
                        ? klangtheme::film::typography::valueCentreCompactScale
                        : klangtheme::film::typography::valueCentreScale;
                label->setFont(
                    klangfont::filmNumeralFont(centreSize, false));
            }
            else if (numeral)
                label->setFont(klangfont::filmNumeralFont(targetHeight,
                                                          false));
            else if (caption)
                label->setFont(klangfont::filmLabelMediumFont(targetHeight,
                                                              0.02f));
            else
                label->setFont(klangfont::filmLabelFont(
                    targetHeight, original.isBold(), 0.02f));
        }
    }
    else if (auto* editor = dynamic_cast<juce::TextEditor*>(&component))
    {
        const auto found = backups.find(editor);

        if (found == backups.end())
        {
            const auto original = editor->getFont();
            backups.emplace(editor, original);
            editor->applyFontToAllText(klangfont::filmLabelFont(
                original.getHeight(), original.isBold()));
        }
    }

    for (auto* child : component.getChildren())
        if (child != nullptr)
            applyFilmFonts(*child, backups);
}

// Save / Save As dialog state is stored as global UI properties in the
// processor state and must never be written into preset files.
void clearSaveDialogProperties(juce::ValueTree& state)
{
    juce::Array<juce::Identifier> names;

    for (int i = 0; i < state.getNumProperties(); ++i)
    {
        const auto name = state.getPropertyName(i);

        if (name.toString().startsWith("saveDialog"))
            names.add(name);
    }

    for (const auto& name : names)
        state.removeProperty(name, nullptr);
}

// --- Layout dump helpers ---------------------------------------------------
juce::Rectangle<int> layoutFrameOf(const juce::var& value)
{
    if (auto* obj = value.getDynamicObject())
        if (auto* frame = obj->getProperty("frame").getDynamicObject())
            return { (int) frame->getProperty("x"),
                     (int) frame->getProperty("y"),
                     (int) frame->getProperty("w"),
                     (int) frame->getProperty("h") };

    return {};
}

// Case-insensitive menu ordering with numeric runs compared as numbers, so
// MOD2Am sorts before MOD10Am and the dropdown order is alphabetical.
int compareMenuNames(const juce::String& a, const juce::String& b)
{
    int i = 0;
    int j = 0;

    while (i < a.length() && j < b.length())
    {
        const auto ca = a[i];
        const auto cb = b[j];

        if (juce::CharacterFunctions::isDigit(ca)
            && juce::CharacterFunctions::isDigit(cb))
        {
            int ia = i;
            int jb = j;

            while (ia < a.length()
                   && juce::CharacterFunctions::isDigit(a[ia]))
                ++ia;

            while (jb < b.length()
                   && juce::CharacterFunctions::isDigit(b[jb]))
                ++jb;

            const auto na = a.substring(i, ia).getLargeIntValue();
            const auto nb = b.substring(j, jb).getLargeIntValue();

            if (na != nb)
                return na < nb ? -1 : 1;

            i = ia;
            j = jb;
        }
        else
        {
            const auto la = juce::CharacterFunctions::toLowerCase(ca);
            const auto lb = juce::CharacterFunctions::toLowerCase(cb);

            if (la != lb)
                return la < lb ? -1 : 1;

            ++i;
            ++j;
        }
    }

    if (i < a.length())
        return 1;

    if (j < b.length())
        return -1;

    return 0;
}

juce::String componentTypeName(const juce::Component& component)
{
    juce::String name(typeid(component).name());

    if (name.startsWith("class "))
        name = name.substring(6);
    else if (name.startsWith("struct "))
        name = name.substring(7);

    // MSVC fallback: ".?AVMacroSixToggle@polyui@@".
    if (name.startsWith(".?AV"))
    {
        name = name.substring(4);
        name = name.upToFirstOccurrenceOf("@", false, false);
    }

    return name;
}

polyui::BrowserFolderNode buildModelTree(OscFamily family)
{
    polyui::BrowserFolderNode tree;

    juce::String previousGroup;

    // The thematic group headings replace the old source-project headings.
    // The catalog master order stays append-only; only this display order is
    // thematic, so the selected model id (master index) still matches.
    for (int id : modelcatalog::displayOrder(family))
    {
        const auto& info = modelcatalog::at(id);

        polyui::BrowserEntry entry;
        entry.name = info.name != nullptr ? info.name : "";
        entry.description = info.description != nullptr ? info.description : "";
        entry.id = id;

        const juce::String group (info.group != nullptr ? info.group : "");

        if (group.isNotEmpty() && group != previousGroup)
        {
            entry.dividerBefore = true;
            entry.sectionTitle = group.toUpperCase();
        }

        previousGroup = group;
        tree.entries.push_back(std::move(entry));
    }

    return tree;
}

polyui::BrowserFolderNode buildModMenuTree(const juce::AudioParameterChoice& param,
                                           const juce::String& parameterId,
                                           OscFamily family)
{
    const auto items = param.getAllValueStrings();
    const bool isDest = parameterId.endsWith("Dest");
    const auto oscTitle = juce::String(modelcatalog::familyTitle(family));

    const auto leafOf = [](const juce::String& full)
    {
        return full.contains("/")
                   ? full.fromFirstOccurrenceOf("/", false, false)
                   : full;
    };

    const auto hiddenDest = [isDest, family](const juce::String& full)
    {
        if (full == "None")
            return true; // source/destination None are no longer offered

        if (! isDest)
            return false;

        if (! full.startsWith("Osc/"))
            return false;

        const auto leaf = full.fromFirstOccurrenceOf("/", false, false);

        if (family == OscFamily::Braids)
            return leaf == "Harmonics" || leaf == "Morph"
                   || leaf == "Plaits Decay" || leaf == "LPG Colour"
                   || leaf == "Level Accent" || leaf == "FM Att"
                   || leaf == "Timbre Att" || leaf == "Morph Att";

        return leaf == "Coarse" || leaf == "Color";
    };

    polyui::BrowserFolderNode tree;

    for (int j = 0; j < items.size(); ++j)
    {
        const auto& full = items[j];

        if (hiddenDest(full))
            continue;

        polyui::BrowserEntry entry;
        const auto leaf = leafOf(full);
        const auto displayName = modSlotDisplayName(leaf);
        entry.name = displayName;
        entry.fullName =
            displayName.equalsIgnoreCase(leaf) ? juce::String() : leaf;
        entry.id = j;

        if (full.contains("/"))
        {
            auto section = full.upToFirstOccurrenceOf("/", false, false);

            if (isDest && section == "Osc")
                section = oscTitle;

            auto& folder = tree.getOrCreateFolder(section, section);
            entry.folder = folder.key;
            folder.entries.push_back(std::move(entry));
        }
        else
        {
            entry.folder = {};
            tree.entries.push_back(std::move(entry));
        }
    }

    // Choice indices stay fixed for presets, so both the source and the
    // destination popup sort their visible entries and folders alphabetically
    // instead of showing appended entries last.
    const auto byEntryName = [](const polyui::BrowserEntry& a,
                                const polyui::BrowserEntry& b)
    {
        return compareMenuNames(a.name, b.name) < 0;
    };

    std::sort(tree.entries.begin(), tree.entries.end(), byEntryName);

    for (auto& folder : tree.folders)
        std::sort(folder.entries.begin(), folder.entries.end(), byEntryName);

    std::sort(tree.folders.begin(), tree.folders.end(),
              [](const polyui::BrowserFolderNode& a,
                 const polyui::BrowserFolderNode& b)
              {
                  return compareMenuNames(a.name, b.name) < 0;
              });

    return tree;
}

// Keeps presets free of per-theme GUI styling.
void removePerThemeStyleProperties(juce::ValueTree& state)
{
    // Cover all selectable slots, including the optional video theme and the
    // legacy fourth (video) slot from before Inverse was added.
    for (int i = 0; i < 5; ++i)
    {
        const auto suffix = juce::String(i);
        state.removeProperty("highlightColor" + suffix, nullptr);
        state.removeProperty("highlightFollowTextStyle" + suffix, nullptr);
        state.removeProperty("textBrightness" + suffix, nullptr);
        state.removeProperty("textTint" + suffix, nullptr);
        state.removeProperty("textSaturation" + suffix, nullptr);
        state.removeProperty("backdropColor" + suffix, nullptr);
        state.removeProperty("backdropBrightness" + suffix, nullptr);
        state.removeProperty("backdropTint" + suffix, nullptr);
        state.removeProperty("backdropSaturation" + suffix, nullptr);
        state.removeProperty("monitorOn" + suffix, nullptr);
        state.removeProperty("monitorCurve" + suffix, nullptr);
        state.removeProperty("monitorScan" + suffix, nullptr);
        state.removeProperty("monitorGlow" + suffix, nullptr);
    }

    // Keys from before the settings were split per theme.
    state.removeProperty("highlightColor", nullptr);
    state.removeProperty("highlightFollowTextStyle", nullptr);
    state.removeProperty("textBrightness", nullptr);
    state.removeProperty("textTint", nullptr);
    state.removeProperty("backdropColor", nullptr);
    state.removeProperty("backdropBrightness", nullptr);
    state.removeProperty("backdropTint", nullptr);
    state.removeProperty("monitorOn", nullptr);
    state.removeProperty("monitorCurve", nullptr);
    state.removeProperty("monitorScan", nullptr);
    state.removeProperty("monitorGlow", nullptr);
    state.removeProperty("theme", nullptr);
}

// Resolves the stored per-theme background colour. New files store the colour
// as an RGB hex string; older files only carry the brightness/saturation/tint
// keys, which are converted once with the previous HSB formula.
juce::Colour resolveBackdropColour(const juce::ValueTree& state, int themeIndex)
{
    const auto suffix = juce::String(themeIndex);
    const auto defaults = polytheme::themeStyleDefaults(themeIndex);
    const auto fallback = polytheme::themeDefaultBackdropColour(themeIndex);

    const auto get = [&state, &suffix](const char* name)
    {
        return state.getProperty(juce::String(name) + suffix);
    };

    const auto stored = get("backdropColor");

    if (! stored.isVoid())
        return polytheme::colourFromHexString(stored.toString(), fallback);

    const auto legacyPercent = get("backdropBrightness");
    const auto legacyTint = get("backdropTint");
    const auto legacySaturation = get("backdropSaturation");

    if (legacyPercent.isVoid() && legacyTint.isVoid()
        && legacySaturation.isVoid())
        return fallback;

    double percent = defaults.backdropBrightness;
    double tint = defaults.backdropTint;
    double saturation = defaults.backdropSaturation;

    if (! legacyPercent.isVoid())
        percent = (double) legacyPercent;
    if (! legacyTint.isVoid())
        tint = (double) legacyTint;
    if (! legacySaturation.isVoid())
        saturation = (double) legacySaturation;

    auto colour = polytheme::paletteFor(themeIndex).background;

    if (tint >= 0.0)
        colour = juce::Colour::fromHSV(
            juce::jlimit(0.0f, 1.0f, (float) tint / 360.0f),
            juce::jlimit(0.0f, 1.0f, (float) saturation / 100.0f),
            colour.getBrightness(), colour.getAlpha());

    const float targetValue = juce::jlimit(
        0.0f, 1.0f,
        (juce::jlimit(-100.0f, 100.0f, (float) percent) + 100.0f) / 200.0f);

    return polytheme::setBackdropValue(colour, targetValue);
}

// Tutorial presets are read-only reference content: they carry a tutorial
// reference in their XML root and must never be overwritten by Save/Save As.
bool isTutorialPresetFile(const juce::File& file)
{
    if (! file.existsAsFile())
        return false;

    auto xml = parsePresetXmlFile(file);
    return xml != nullptr
           && xml->getStringAttribute("tutorial").trim().isNotEmpty();
}

// Presets/Tutorial (including nested folders) is reserved for the factory
// tutorial series: new presets must not be saved there and its contents must
// not be deleted.
bool isTutorialFolderKey(const juce::String& folderKey)
{
    auto key = folderKey.replaceCharacter('\\', '/');
    while (key.startsWithChar('/'))
        key = key.substring(1);
    while (key.endsWithChar('/'))
        key = key.dropLastCharacters(1);

    return key.equalsIgnoreCase("Tutorial")
           || key.startsWithIgnoreCase("Tutorial/");
}

// Sequencer step presets. Slope is the same 0..100 step range the five faders
// use; note mode maps 50 = root and ±2.0833 per semitone around it (100 % =
// ±24 semitones), so e.g. 58.3 = +4 semitones (major third) and 75.0 = +12.
// Every pattern sets all five faders plus the loop length; entries are
// matched against the live step parameters to show the current selection.
struct SeqPatternPreset
{
    const char* name;
    int length;
    std::array<float, 5> steps;
};

const std::vector<SeqPatternPreset>& seqPatternPresets()
{
    static const std::vector<SeqPatternPreset> presets{
        { "3 Up", 3, { 50.0f, 58.3f, 64.6f, 50.0f, 50.0f } },
        { "3 Down", 3, { 64.6f, 58.3f, 50.0f, 50.0f, 50.0f } },
        { "3 Up Min", 3, { 50.0f, 56.2f, 64.6f, 50.0f, 50.0f } },
        { "3 Down Min", 3, { 64.6f, 56.2f, 50.0f, 50.0f, 50.0f } },
        { "4 Up", 4, { 50.0f, 58.3f, 64.6f, 75.0f, 50.0f } },
        { "4 Down", 4, { 75.0f, 64.6f, 58.3f, 50.0f, 50.0f } },
        { "4 Up Min", 4, { 50.0f, 56.2f, 64.6f, 75.0f, 50.0f } },
        { "4 Down Min", 4, { 75.0f, 64.6f, 56.2f, 50.0f, 50.0f } },
        { "4 Up-Down", 4, { 50.0f, 58.3f, 64.6f, 58.3f, 50.0f } },
        { "5 Up", 5, { 50.0f, 58.3f, 64.6f, 75.0f, 83.3f } },
        { "5 Down", 5, { 83.3f, 75.0f, 64.6f, 58.3f, 50.0f } },
        { "5 Up-Down", 5, { 50.0f, 58.3f, 64.6f, 75.0f, 64.6f } }
    };

    return presets;
}

// Left edge of the control's visible text in anchor-local coordinates, used
// to align hover explanation tips under the text of dropdowns. Returns -1
// when the anchor has no text-specific geometry (buttons, knobs, ...).
int explanationAnchorTextLeft(juce::Component* anchor)
{
    if (anchor == nullptr)
        return -1;

    juce::Component* combo = anchor;
    int extraX = 0;

    if (auto* choice = dynamic_cast<MacroSixChoice*>(anchor))
    {
        combo = &choice->comboBox();
        extraX = combo->getX();
    }
    else if (auto* filter = dynamic_cast<FilterSubtypeChoice*>(anchor))
    {
        combo = &filter->comboBox();
        extraX = combo->getX();
    }

    float textX = 0.0f;
    float textEnd = 0.0f;

    if (auto* model = dynamic_cast<ModelComboBox*>(combo))
    {
        if (model->filmTitleControl())
        {
            model->filmTextRange(textX, textEnd);
            return extraX + juce::roundToInt(textX);
        }

        if (model->filmValueDropdown())
        {
            model->filmValueTextRange(textX, textEnd);
            return extraX + juce::roundToInt(textX);
        }

        return -1;
    }

    if (auto* preset = dynamic_cast<PresetComboBox*>(combo))
    {
        if (preset->filmPresetTitle())
            return extraX
                   + klangtheme::film::listLayout::presetTextInset;

        if (preset->filmValueDropdown())
        {
            preset->filmValueTextRange(textX, textEnd);
            return extraX + juce::roundToInt(textX);
        }
    }

    return -1;
}

// --- Filter type tooltips -------------------------------------------------
// Compact one-liner shown on hover over the closed filter dropdown and for
// every entry of the open filter list: "Name · Art — character; art note."
// The Art part always reflects the currently selected subtype of that family.
const char* filterArtParameterId(int filterType)
{
    switch (filterType)
    {
    case 0:
    case 5:
        return "filterSubtype";
    case 1:
        return "ladderSubtype";
    case 2:
    case 6:
    case 7:
    case 8:
        return "obxd2Subtype";
    case 3:
        return "obxd4Subtype";
    case 4:
        return "diodeSubtype";
    case 9:
        return "xpanderSubtype";
    case 10:
        return "cascadeLpSubtype";
    case 11:
    case 12:
    case 13:
    case 14:
    case 15:
        return "cascadeSubtype";
    default:
        return "filterSubtype";
    }
}

const char* filterTypeCharacter(int filterType)
{
    switch (filterType)
    {
    case 0:
        return "Buzzy, nasal 12-dB Korg-35 lowpass whose resonance sings instead of whistling";
    case 1:
        return "Creamy, thick 24-dB transistor ladder with a classic analogue low end";
    case 2:
        return "Bright, open 12-dB state-variable lowpass with clear mids and a whistling resonance";
    case 3:
        return "Darker, more compact 24-dB OB-Xd lowpass with a vocal resonance";
    case 4:
        return "Dark, asymmetric diode ladder whose odd harmonics grow with level";
    case 5:
        return "Throaty, thin and aggressive 12-dB Korg highpass with a pronounced resonant peak";
    case 6:
        return "Open, rounder 12-dB OB-Xd highpass that thins without biting";
    case 7:
        return "Narrow, focused 12-dB bandpass with a vocal core, level-compensated so the band never vanishes";
    case 8:
        return "Hollow, phasey 12-dB notch that cuts a narrow band around cutoff while leaving the rest intact";
    case 9:
        return "Oberheim Xpander multimode filter with 15 characters";
    case 10:
        return "Modern, hi-fi 24-dB lowpass that stays stable at any resonance";
    case 11:
        return "Steep, clean, precise 24-dB highpass for carving space in a mix";
    case 12:
        return "Focused, steep 24-dB bandpass with the stable Cascade resonance";
    case 13:
        return "Deep, steep 24-dB notch with stable level and phase behaviour";
    case 14:
        return "24-dB peak filter that boosts a band around cutoff without removing the rest of the signal";
    case 15:
        return "24-dB allpass with an essentially flat magnitude response that turns phase rather than tone";
    default:
        return "";
    }
}

juce::String filterArtNote(int filterType, int artIndex)
{
    switch (filterType)
    {
    case 0:
    case 5:
        switch (artIndex)
        {
        case 0: return "No keeps it clean and unsaturated.";
        case 1: return "Mild adds a light warmth and edge.";
        case 2:
            return filterType == 0
                       ? "Moderate stays warm and round, while Heavy/Extreme drive it into distortion."
                       : "Moderate stays gritty and firm, Extreme tips into fuzz.";
        case 3:
            return filterType == 0
                       ? "Heavy drives the filter hard into overdrive."
                       : "Heavy makes it sharper and more saturated.";
        case 4:
            return filterType == 0
                       ? "Extreme turns the filter into full fuzzy distortion."
                       : "Extreme tips into fuzz-like distortion.";
        default:
            return {};
        }
    case 1:
        switch (artIndex)
        {
        case 0: return "Type 1 Comp. keeps the bass solid at high resonance.";
        case 1: return "Type 2 Comp. keeps the bass solid at high resonance with looser tuning.";
        case 2: return "Type 3 Comp. is the lightest model and keeps the bass solid with vintage grit.";
        case 3: return "Type 1 is the cleanest, most stable ladder model without bass compensation.";
        case 4: return "Type 2 loosens the high-resonance tuning without bass compensation.";
        case 5: return "Type 3 is the lightest model, with the most vintage grit and looser high-resonance tuning.";
        default: return {};
        }
    case 2:
    case 6:
    case 7:
    case 8:
        switch (artIndex)
        {
        case 0:
            if (filterType == 2)
                return "Standard stays balanced, Pushed adds bite and earlier resonance.";
            if (filterType == 6)
                return "Standard is gentle, Pushed adds resonance and drive.";
            if (filterType == 7)
                return "Standard stays balanced, Pushed sharpens the resonance.";
            return "Standard keeps the notch narrow, Pushed makes it more pronounced.";
        case 1:
            if (filterType == 2)
                return "Pushed adds bite and earlier resonance.";
            if (filterType == 6)
                return "Pushed adds resonance and drive.";
            if (filterType == 7)
                return "Pushed sharpens the resonance.";
            return "Pushed makes the notch more pronounced.";
        default:
            return {};
        }
    case 3:
        switch (artIndex)
        {
        case 0: return "the 6 dB slope keeps the 4-pole resonance open with a very gentle rolloff.";
        case 1: return "the 12 dB slope keeps the 4-pole resonance open with a moderate rolloff.";
        case 2: return "the 18 dB slope keeps the 4-pole resonance open with a steeper rolloff.";
        case 3: return "the 24 dB slope rolls off steeply, while 24 dB Legacy is softer and less defined.";
        case 4: return "24 dB Legacy offers a softer, less defined vintage top end.";
        default: return {};
        }
    case 4:
        switch (artIndex)
        {
        case 0: return "the 6 dB slope gives subtle grit and stays open.";
        case 1: return "the 12 dB slope adds bite while staying open.";
        case 2: return "the 18 dB slope pushes further into resonant grit.";
        case 3: return "the 24 dB slope delivers the full resonant scream.";
        default: return {};
        }
    case 9:
        switch (artIndex)
        {
        case 0: return "LP1 is a gentle 1-pole lowpass with built-in level trim.";
        case 1: return "LP2 is a soft 2-pole lowpass with built-in level trim.";
        case 2: return "LP3 is a 3-pole lowpass with built-in level trim.";
        case 3: return "LP4 is the full 4-pole lowpass, while PH3 and N2+LP1 conjure vowel and comb colours.";
        case 4: return "HP1 is a gentle 1-pole highpass with built-in level trim.";
        case 5: return "HP2 is a 2-pole highpass with built-in level trim.";
        case 6: return "HP3 is a steep 3-pole highpass with built-in level trim.";
        case 7: return "BP2 is a focused 2-pole bandpass.";
        case 8: return "BP4 is a steep 4-pole bandpass.";
        case 9: return "N2 is a hollow 2-pole notch.";
        case 10: return "PH3 is a phaser-like allpass for vowel and comb colours.";
        case 11: return "HP2+LP1 is a parallel highpass/lowpass hybrid shape.";
        case 12: return "HP3+LP1 is a steep hybrid with a vocal, asymmetric colour.";
        case 13: return "N2+LP1 combines a hollow notch with a gentle lowpass for vowel and comb colours.";
        case 14: return "PH3+LP1 layers phase movement with a gentle lowpass for rich vowel colours.";
        default: return {};
        }
    case 10:
        switch (artIndex)
        {
        case 0: return "Standard is linear and clean, Compensated holds the bass, Driven saturates.";
        case 1: return "Driven adds tanh saturation in the resonance loop and can self-oscillate.";
        case 2: return "Compensated holds the passband level as resonance increases so the sound does not thin out.";
        case 3: return "Driven Compensated combines resonance-loop saturation with steady passband level.";
        default: return {};
        }
    case 11:
        switch (artIndex)
        {
        case 0: return "Driven adds a sharper, more aggressive edge.";
        case 1: return "Driven adds resonance-loop saturation and a sharper, more aggressive edge.";
        default: return {};
        }
    case 12:
        switch (artIndex)
        {
        case 0:
        case 1:
            return "Driven adds harmonic saturation in the resonance path.";
        default:
            return {};
        }
    case 13:
        switch (artIndex)
        {
        case 0:
        case 1:
            return "Driven colours the notch with nonlinearity.";
        default:
            return {};
        }
    case 14:
        switch (artIndex)
        {
        case 0: return "Standard is clean, Driven adds grit.";
        case 1: return "Driven adds grit.";
        default: return {};
        }
    case 15:
        switch (artIndex)
        {
        case 0:
        case 1:
            return "Driven adds nonlinearity, audible against the dry signal.";
        default:
            return {};
        }
    default:
        return {};
    }
}

juce::String defaultIrModelTooltip(int modelIndex)
{
    switch (juce::jlimit(0, 4, modelIndex))
    {
    case 0:
        return "Short, tight and bright small tiled room reflections.";
    case 1:
        return "Woody, warm and compact room character.";
    case 2:
        return "Open, balanced medium room with a natural tail.";
    case 3:
        return "Dry, neutral and tight close-room response.";
    case 4:
        return "Shorter, darker and softer intimate room.";
    default:
        return {};
    }
}

// One-sentence defaults for the main-screen buttons/toggles. Tooltips.json
// overrides each entry under the same key.
juce::String defaultButtonTooltip(const juce::String& key)
{
    if (key == "detune")
        return "Spreads the unison stack in pitch (cents) for a thicker, slowly beating sound.";
    if (key == "spread")
        return "Spreads the unison stack across the stereo field, from centered to fully wide.";
    if (key == "ampVolume")
        return "Sets each voice's amp level; above unity with SAT on, the voice saturates.";
    if (key == "ampSat")
        return "Turns the soft saturation on the voice amp above unity.";
    if (key == "sumVolume")
        return "Sets the level of the voice sum into the effect chain.";
    if (key == "gain")
        return "Sets the final output level after all processing.";
    if (key == "irPreDelay")
        return "Separates the direct sound from the room reflections so the room feels larger and transients stay clear.";
    if (key == "irLowCut")
        return "Keeps bass out of the room reflections.";
    if (key == "irMix")
        return "Sets the balance between the dry signal and room reflections.";
    if (key == "compThrMid")
        return "Sets the level at which compression starts.";
    if (key == "compRatioMid")
        return "Sets how strongly signals above the threshold are compressed.";
    if (key == "compAttackMid")
        return "Sets how quickly compression reacts to transients.";
    if (key == "compReleaseMid")
        return "Sets how quickly compression recovers after a peak.";
    if (key == "compMakeupMid")
        return "Restores the level lost to compression.";
    if (key == "tapeInGain")
        return "Sets the level going into the tape stage.";
    if (key == "tapeSaturation")
        return "Sets how strongly the tape medium compresses and softens the signal.";
    if (key == "tapeDrive")
        return "Pushes the signal harder into the hysteresis curve without changing level.";
    if (key == "tapeBias")
        return "Sets the width of the hysteresis loop for more coloration.";
    if (key == "tapeOutGain")
        return "Compensates the level lost in the hysteresis model.";
    if (key == "wowDepth")
        return "Sets how strongly the slow pitch movement bends the signal.";
    if (key == "wowRate")
        return "Sets the speed of the slow pitch movement in Hz.";
    if (key == "wowDivision")
        return "Sets the speed of the slow pitch movement as a musical division.";
    if (key == "wowVariance")
        return "Adds irregular randomness to the slow pitch movement.";
    if (key == "wowDrift")
        return "Adds a slow, wandering component to the pitch movement.";
    if (key == "flutterDepth")
        return "Sets how strongly the fast pitch movement modulates the signal.";
    if (key == "flutterRate")
        return "Sets the speed of the fast pitch movement in Hz.";
    if (key == "flutterDivision")
        return "Sets the speed of the fast pitch movement as a musical division.";
    if (key == "oscTrigger")
        return "Oscillators run freely between notes in Free mode and restart their phase on every note-on in Retrigger mode.";
    if (key == "stealMode")
        return "A stolen voice continues from its running envelopes and LFO phases in Carry Mod mode or restarts them with a fresh attack in Restart mode.";
    if (key == "glideOff")
        return "Glide is off, so every note starts directly at its own pitch.";
    if (key == "glide")
        return "Pitch slides between overlapping notes over the Glide Time.";
    if (key == "glideAlways")
        return "Pitch glides to every new note, even when notes do not overlap.";
    if (key == "latch")
        return "Played notes keep sounding after key release until Latch is off or Kill is used.";
    if (key == "kill")
        return "All latched notes are released immediately while Latch stays armed.";
    if (key == "filterMode")
        return "Poly gives every voice its own filter; Paraphonic routes all voices through one shared filter.";
    if (key == "seqSync")
        return "The sequencer follows host tempo and transport using musical divisions.";
    if (key == "seqNotesMode")
        return "The sequencer plays the step values as transposed notes, with MIDI keys setting the root pitch.";
    if (key == "seqSteps")
        return "Each light marks a step that plays or is skipped in the sequence.";
    if (key == "lfoMode" || key == "lfo2Mode" || key == "lfo3Mode")
        return "Mono uses one shared LFO for all voices; Poly gives every voice its own LFO.";
    if (key == "lfoSync" || key == "lfo2Sync" || key == "lfo3Sync")
        return "The LFO rate follows host tempo as a musical division.";
    if (key == "lfoFree" || key == "lfo2Free" || key == "lfo3Free")
        return "The LFO runs continuously and ignores note restarts, Delay and Fades.";
    if (key == "lfoOneShot" || key == "lfo2OneShot" || key == "lfo3OneShot")
        return "Plays one cycle per note and holds the end value until the next note.";
    return {};
}

// One-sentence descriptions for the four envelope mode choices shared by the
// Filter, Aux and Amp envelopes. Tooltips.json can override each entry via
// "<param>.<index>" (for example "envMode.0", "ampEnvMode.2").
juce::String defaultEnvModeTooltip(int modeIndex)
{
    switch (juce::jlimit(0, 3, modeIndex))
    {
    case 0:
        return "Rounded, exponential-style stages in the normal fast time range - classic, snappy envelope feel.";
    case 1:
        return "Even, linear-style stage motion in the normal fast time range - predictable and precise.";
    case 2:
        return "Rounded, exponential-style stages with the knobs stretched to very long times - ideal for pads and ambient swells.";
    case 3:
        return "Even, linear-style stage motion with the knobs stretched to very long times - slow and precise.";
    default:
        return {};
    }
}

// One-sentence character descriptions for the noise colour choices. The
// title words (colour and source kind) are not repeated in the text.
// Tooltips.json can override each entry via "noiseColor.<index>".
juce::String defaultNoiseColorTooltip(int index)
{
    switch (juce::jlimit(0, 2, index))
    {
    case 0:
        return "Bright and even, carrying equal energy across the whole frequency range.";
    case 1:
        return "Balanced and natural, gently leaning toward the low end like wind or rainfall.";
    case 2:
        return "Deep and dark, with nearly all its energy gathered in the lowest frequencies.";
    default:
        return {};
    }
}

// Tooltip tail for the noise filter shapes: the title already names the
// shape, so only the closing clause (what happens beyond the cutoff) is
// stated. Tooltips.json can override each entry via "noiseFilterMode.<index>".
juce::String defaultNoiseFilterModeTooltip(int index)
{
    switch (juce::jlimit(0, 2, index))
    {
    case 0:
        return "Rolls off the highs above it at 12 dB per octave.";
    case 1:
        return "Falling away at 12 dB per octave on both sides.";
    case 2:
        return "Removes the lows below it at 12 dB per octave.";
    default:
        return {};
    }
}

// One-sentence defaults for every mod-matrix source/destination entry, keyed
// by the full choice string from the parameter (for example "LFO/LFO 1" or
// "Osc/Coarse"). Tooltips.json overrides each entry under
// "modSource.<name>" / "modDest.<name>".
juce::String defaultModEntryTooltip(const juce::String& fullName)
{
    static const std::vector<std::pair<const char*, const char*>> entries = {
        // Sources.
        { "None", "Slot inactive; no modulation is applied." },
        { "Ctrl/AT", "Channel pressure adds expression to the destination." },
        { "Ctrl/MODW", "Wheel position (CC 1) drives the modulation amount." },
        { "Ctrl/VEL", "Key strike strength controls the modulation amount per voice." },
        { "Ctrl/BendW", "Pitch-wheel position, bipolar around center." },
        { "Ctrl/Const", "Fixed positive value for manual offsets with the Amount knob." },
        { "Macro/Macro 1", "Host-automatable value for the matrix, from 0 to 1." },
        { "Macro/Macro 2", "Host-automatable value for the matrix, from 0 to 1." },
        { "Macro/Macro 3", "Host-automatable value for the matrix, from 0 to 1." },
        { "Env/ENV Amp", "Contour level, scaled by its Strength control." },
        { "Env/ENV Filter", "Contour level, scaled by its Strength control." },
        { "Env/ENV AUX", "Contour level, scaled by its Strength control." },
        { "LFO/LFO 1", "Shapes modulation with its own waveform, speed and fades." },
        { "LFO/LFO 1 Half", "Runs at the slower rate with the same waveform and fades." },
        { "LFO/LFO 1 Quarter", "Runs at the slowest rate with the same waveform and fades." },
        { "LFO/LFO 2", "Shapes modulation with its own waveform, speed and fades." },
        { "LFO/LFO 2 Half", "Runs at the slower rate with the same waveform and fades." },
        { "LFO/LFO 2 Quarter", "Runs at the slowest rate with the same waveform and fades." },
        { "LFO/LFO 3", "Shapes modulation with its own waveform, speed and fades." },
        { "LFO/LFO 3 Half", "Runs at the slower rate with the same waveform and fades." },
        { "LFO/LFO 3 Quarter", "Runs at the slowest rate with the same waveform and fades." },
        { "Rand/RAND+-", "Bipolar value drawn once per note between -1 and +1." },
        { "Rand/RAND+", "Unipolar value drawn once per note, from 0 to +1." },
        { "Seq/SEQ", "Current step value as a continuous modulation source." },
        { "Seq/SEQ T", "Turns step advances into transposed notes when routed to Notes or Pitch." },

        // Destinations.
        { "Osc/Coarse", "Adds a quantised semitone offset to the active Braids model." },
        { "Osc/Fine", "Adds a continuous offset in semitones." },
        { "Osc/Timbre", "Moves the tone-shaping macro control in normalized range." },
        { "Osc/Color", "Moves the second tone-shaping axis of Braids models." },
        { "Osc/FM", "Provides a continuous pitch offset to the oscillator." },
        { "Osc/Harmonics", "Moves the partial-count axis of the active Plaits engine." },
        { "Osc/Morph", "Blends through the shape axis of the active Plaits engine." },
        { "Osc/Noise", "Adds or removes noise in the oscillator mix." },
        { "Osc/Noise Filter", "Sets the cutoff of the noise filter." },
        { "Voices/Detune", "Changes how far apart the stacked unison voices are tuned." },
        { "Voices/Pan Spread", "Fans the unison stack and internal sources across the stereo field." },
        { "Osc/Aux OSC", "Blends between the main model output and its independent secondary signal path." },
        { "Osc/Trigger", "Fires a fresh restart when the accumulated value crosses the threshold." },
        { "Osc/Bend Range", "Changes how many semitones the wheel travels." },
        { "Osc/Plaits Decay", "Changes the internal envelope and engine release time." },
        { "Osc/LPG Colour", "Controls how bright or dark the internal low-pass gate response is." },
        { "Osc/Level Accent", "Changes how strongly the exciter and internal LPG are driven." },
        { "Osc/FM Att", "Scales the frequency-modulation input amount, bipolar." },
        { "Osc/Timbre Att", "Scales the tone-shaping modulation input amount, bipolar." },
        { "Osc/Morph Att", "Scales the shape-axis modulation input amount, bipolar." },
        { "Filter/Cutoff", "Moves the roll-off boundary across the logarithmic frequency range." },
        { "Filter/Resonance", "Changes the feedback/emphasis around the roll-off boundary." },
        { "Filter/Drive", "Adjusts the input gain into the signal path and the resulting saturation." },
        { "Env/Amp Strength", "Scales how strongly the contour drives its destination." },
        { "Env/Filter Strength", "Scales how strongly the contour drives its destination." },
        { "Env/Aux Strength", "Scales how strongly the contour drives its destination." },
        { "Env/Amp Atk", "Changes how quickly the contour rises." },
        { "Env/Amp Dec", "Changes how quickly the contour falls from peak to hold level." },
        { "Env/Amp Sus", "Raises or lowers the held contour level." },
        { "Env/Amp Rel", "Changes how long the contour takes to fade after note-off." },
        { "Env/Amp Trig", "A rising edge across 0.5 restarts the contour." },
        { "Env/Filter Atk", "Changes how quickly the contour rises." },
        { "Env/Filter Dec", "Changes how quickly the contour falls toward hold level." },
        { "Env/Filter Sus", "Raises or lowers the held contour level." },
        { "Env/Filter Rel", "Changes how long the contour takes to fade after note-off." },
        { "Env/Filter Trig", "A rising edge across 0.5 restarts the contour." },
        { "Env/Aux Atk", "Changes how quickly the contour rises." },
        { "Env/Aux Dec", "Changes how quickly the contour falls toward hold level." },
        { "Env/Aux Sus", "Raises or lowers the held contour level." },
        { "Env/Aux Rel", "Changes how long the contour takes to fade after note-off." },
        { "Env/Aux Trig", "A rising edge across 0.5 restarts the contour." },
        { "LFO/LFO1Rate", "Moves the speed across its normalized range." },
        { "LFO/LFO2Rate", "Moves the speed across its normalized range." },
        { "LFO/LFO3Rate", "Moves the speed across its normalized range." },
        { "LFO/LFO1Shape", "Adjusts rounding and edge softness of the selected waveform." },
        { "LFO/LFO2Shape", "Adjusts rounding and edge softness of the selected waveform." },
        { "LFO/LFO3Shape", "Adjusts rounding and edge softness of the selected waveform." },
        { "LFO/LFO1Delay", "Sets the wait time after note-on before it starts for a voice." },
        { "LFO/LFO1Fade", "Ramps up gradually from zero after the wait time." },
        { "LFO/LFO1FadeOut", "Ramps down to zero when the voice is released." },
        { "LFO/LFO2Delay", "Sets the wait time after note-on before it starts for a voice." },
        { "LFO/LFO2Fade", "Ramps up gradually from zero after the wait time." },
        { "LFO/LFO2FadeOut", "Ramps down to zero when the voice is released." },
        { "LFO/LFO3Delay", "Sets the wait time after note-on before it starts for a voice." },
        { "LFO/LFO3Fade", "Ramps up gradually from zero after the wait time." },
        { "LFO/LFO3FadeOut", "Ramps down to zero when the voice is released." },
        { "Seq/Notes", "Adds a quantised semitone offset to the sequence's effective pitch output." },
        { "Seq/Pitch", "Adds a continuous offset to the note generation path." },
        { "Seq/Range", "Changes the effective number of active steps." },
        { "Voices/Glide Time", "Scales the speed of portamento and step advances." },
        { "Amp/Volume", "Changes the gain of the voice path." },
        { "Amp/Pan", "Moves the voice left or right in the stereo field." },
        { "Matrix/MOD1Am", "Changes the effective depth of slot 1, allowing slots to modulate each other." },
        { "Matrix/MOD2Am", "Changes the effective depth of slot 2, allowing slots to modulate each other." },
        { "Matrix/MOD3Am", "Changes the effective depth of slot 3, allowing slots to modulate each other." },
        { "Matrix/MOD4Am", "Changes the effective depth of slot 4, allowing slots to modulate each other." },
        { "Matrix/MOD5Am", "Changes the effective depth of slot 5, allowing slots to modulate each other." },
        { "Matrix/MOD6Am", "Changes the effective depth of slot 6, allowing slots to modulate each other." },
        { "Matrix/MOD7Am", "Changes the effective depth of slot 7, allowing slots to modulate each other." },
        { "Matrix/MOD8Am", "Changes the effective depth of slot 8, allowing slots to modulate each other." },
        { "Matrix/MOD9Am", "Changes the effective depth of slot 9, allowing slots to modulate each other." },
        { "Matrix/MOD10Am", "Changes the effective depth of slot 10, allowing slots to modulate each other." },
        { "Tape/Drive", "Changes the input gain into the saturation stage." },
        { "Tape/Sat", "Changes the compression and overdrive character of the stage." },
        { "Tape/Bias", "Changes the width of the hysteresis loop." },
        { "Tape/In", "Drives the stage harder or softer before processing." },
        { "Tape/Out", "Changes the level after the stage." },
        { "Tape/Wow Depth", "Changes how strongly the slow pitch modulation bends the signal." },
        { "Tape/Wow Rate", "Changes the speed of the slow pitch LFO." },
        { "Tape/Wow Var", "Changes how irregular the slow pitch movement becomes." },
        { "Tape/Wow Drift", "Changes the slow wandering component of the pitch movement." },
        { "Tape/Flut Depth", "Changes how strongly the fast pitch modulation bends the signal." },
        { "Tape/Flut Rate", "Changes the speed of the fast pitch LFO." },
        { "Multi", "Fans this slot's source out to up to 16 targets set directly on the controls." },
        { "Osc/Trim", "Offsets the oscillator level before the filter, in decibels." },
        { "Voices/Count", "Sets how many notes can sound at once." },
        { "Voices/Unison", "Stacks extra voices per note for a wider sound." },
        { "Voices/Glide Mode", "Steps through off, portamento and always glide." },
        { "Voices/Latch", "Keeps notes sounding after key release when the source crosses halfway." },
        { "Voices/Kill", "Releases all held and latched notes when the source crosses halfway." },
        { "Filter Mods/Mode", "Switches between polyphonic and shared paraphonic filtering." },
        { "Filter Mods/EG Amount", "Scales how far the filter envelope moves the cutoff." },
        { "Filter Mods/LFO1 Amount", "Scales how far LFO 1 moves the cutoff." },
        { "Filter Mods/Velocity Amount", "Scales how much playing strength moves the cutoff." },
        { "Filter Mods/Keytrack", "Scales how much the played note moves the cutoff." },
        { "Amp/Vel > Amp", "Scales how much playing strength affects loudness." },
        { "Amp/LFO1 > Amp", "Scales how far LFO 1 moves the amplitude." },
        { "LFO/LFO1 Sync", "Locks LFO 1 to the host tempo when the source crosses halfway." },
        { "LFO/LFO1 Free", "Lets LFO 1 keep running independently of notes." },
        { "LFO/LFO2 Sync", "Locks LFO 2 to the host tempo when the source crosses halfway." },
        { "LFO/LFO2 Free", "Lets LFO 2 keep running independently of notes." },
        { "LFO/LFO3 Sync", "Locks LFO 3 to the host tempo when the source crosses halfway." },
        { "LFO/LFO3 Free", "Lets LFO 3 keep running independently of notes." },
        { "Seq/Sync", "Locks the sequencer to the host tempo when the source crosses halfway." },
        { "Seq/Note Mode", "Turns sequencer steps into transposed note triggers." },
        { "ER/Pre Delay", "Changes the wait time before early reflections start." },
        { "ER/Low Cut", "Raises or lowers the low-frequency cut of the early reflections." },
        { "ER/Mix", "Blends early reflections into the signal." },
        { "Comp/Threshold", "Raises or lowers the level where compression starts." },
        { "Comp/Ratio", "Changes how strongly peaks are reduced above the threshold." },
        { "Comp/Attack", "Changes how quickly compression reacts." },
        { "Comp/Release", "Changes how quickly compression recovers." },
        { "Comp/Makeup", "Adds or removes gain after compression." },
        { "Comp/Auto Gain", "Starts the automatic makeup measurement when the source crosses halfway." },
        { "Tape/Auto Gain", "Starts the automatic output measurement when the source crosses halfway." },
        { "Tape/Speed", "Steps through off, 30 IPS and 15 IPS tape colouration." },
        { "Master/Output", "Changes the final output level in decibels." },
        { "Voices/Voice Phase", "Switches between free-running and note-triggered oscillator phase." },
        { "Voices/Steal Mode", "Selects whether a stolen voice restarts its envelope and phase." },
        { "LFO/LFO1 Mode", "Selects monophonic or per-voice operation." },
        { "LFO/LFO2 Mode", "Selects monophonic or per-voice operation." },
        { "LFO/LFO3 Mode", "Selects monophonic or per-voice operation." },
        { "ER/Enable", "Switches the early reflections stage in or out." },
        { "Comp/Enable", "Switches the master compressor stage in or out." },
        { "Tape/Enable", "Switches the tape stage in or out." },
        { "Tape/Wow Sync", "Locks the wow rate to host tempo divisions." },
        { "Tape/Flutter Sync", "Locks the flutter rate to host tempo divisions." },
        { "Master/Enable", "Bypasses or enables the whole master FX chain." }
    };

    for (const auto& entry : entries)
        if (fullName == entry.first)
            return juce::String(entry.second);

    return {};
}

// Short default descriptions for the six LP Vintage Ladder variants shown
// when the Type dropdown is opened (and when hovering the closed dropdown).
// Tooltips.json can override each entry via "ladderSubtype.<index>".
juce::String defaultLadderSubtypeTooltip(int subtypeIndex)
{
    switch (juce::jlimit(0, 5, subtypeIndex))
    {
    case 0:
        return "Precise, stable and clean; the most CPU-hungry model, with bass compensation.";
    case 1:
        return "Classic, slightly livelier Huovilainen middle ground, with bass compensation.";
    case 2:
        return "Lightest, rawest and most vintage-flavoured model, with bass compensation.";
    case 3:
        return "Precise, stable and clean; the most CPU-hungry model, without bass compensation.";
    case 4:
        return "Classic, slightly livelier Huovilainen middle ground, without bass compensation.";
    case 5:
        return "Lightest, rawest and most vintage-flavoured model, without bass compensation.";
    default:
        return {};
    }
}
}


namespace
{
const juce::Colour multiAmberColour { 0xFFFFD23F };
const juce::Colour multiDarkColour  { 0xFF141517 };
const juce::Colour multiInkColour   { 0xFFF5F2ED };
const juce::Colour multiMutedColour { 0xFFA9ADB5 };

void collectMacroSixKnobs(juce::Component& root,
                          std::vector<MacroSixKnob*>& out)
{
    for (auto* child : root.getChildren())
    {
        if (child == nullptr)
            continue;

        if (auto* knob = dynamic_cast<MacroSixKnob*>(child))
            out.push_back(knob);

        collectMacroSixKnobs(*child, out);
    }
}

void collectLfoCurveSliders(juce::Component& root,
                            std::vector<LfoCurveSlider*>& out)
{
    for (auto* child : root.getChildren())
    {
        if (child == nullptr)
            continue;

        if (auto* curve = dynamic_cast<LfoCurveSlider*>(child))
            out.push_back(curve);

        collectLfoCurveSliders(*child, out);
    }
}

juce::Point<float> rotaryPoint(juce::Point<float> centre, float radius,
                               float angle)
{
    return { centre.x + radius * std::sin(angle),
             centre.y - radius * std::cos(angle) };
}

// Small neutral action button used inside the mod matrix Multi row
// (EDIT / SHOW). No accent colour, white hairline outline, white text.
class MatrixActionButton : public juce::Button
{
public:
    explicit MatrixActionButton(const juce::String& textIn)
        : juce::Button(textIn)
    {
    }

    void setPulse(float newPulse)
    {
        newPulse = juce::jlimit(0.0f, 1.0f, newPulse);

        if (std::abs(newPulse - pulse) > 0.02f)
        {
            pulse = newPulse;
            repaint();
        }
    }

    void paintButton(juce::Graphics& g, bool over, bool down) override
    {
        const auto b = getLocalBounds().toFloat();
        const bool active = getToggleState();
        const float glow = active ? pulse : 0.0f;

        // No dark fill: like the Poly toggle, only a white hairline box on the
        // panel surface (subtle white wash on hover/press/active/pulse).
        if (down || over)
        {
            g.setColour(multiInkColour.withAlpha(down ? 0.16f : 0.07f));
            g.fillRect(b);
        }
        else if (active)
        {
            g.setColour(multiInkColour.withAlpha(0.05f + 0.14f * glow));
            g.fillRect(b);
        }

        g.setColour(multiInkColour.withAlpha(
            ! isEnabled()
                ? 0.3f
                : (active ? 0.55f + 0.4f * glow : (over ? 0.9f : 0.6f))));
        g.drawRect(b, active ? 1.5f : 1.0f);

        g.setColour(multiInkColour.withAlpha(isEnabled() ? 1.0f : 0.4f));
        g.setFont(klangfont::filmLabelMediumFont(
            klangtheme::film::typography::labelScale, 0.02f));
        g.drawText(getButtonText(), b, juce::Justification::centred, false);
    }

private:
    float pulse = 0.0f;
};

// Small helper timer so the live Multi view can run at 60 Hz without waking
// the rest of the editor timer more often.
class LambdaTimer : public juce::Timer
{
public:
    std::function<void()> onTick;

    void timerCallback() override
    {
        if (onTick)
            onTick();
    }
};
} // namespace

// Full-editor overlay used while Multi Edit is active. It only intercepts
// mouse events over modulatable knobs/sliders, draws the amber target marks
// and turns mouse drags into modulation depths.
class MultiEditSurface : public juce::Component
{
public:
    explicit MultiEditSurface(MacroSixEditor& editorIn)
        : editor(editorIn)
    {
        setInterceptsMouseClicks(true, false);
        setOpaque(false);
    }

    struct Target
    {
        MacroSixKnob* knob = nullptr;
        juce::Component* comp = nullptr;
        juce::Slider* slider = nullptr;
        juce::String paramId;
        int destId = 0;
    };

    struct TriggerTarget
    {
        juce::Component* comp = nullptr;
        juce::String paramId;
    };

    static void collectTriggerComponents(
        juce::Component& root,
        const juce::AudioProcessorValueTreeState& apvts,
        std::vector<TriggerTarget>& out)
    {
        for (auto* child : root.getChildren())
        {
            if (child == nullptr)
                continue;

            if (dynamic_cast<MacroSixKnob*>(child) != nullptr)
                continue;

            const bool candidate =
                dynamic_cast<MacroSixToggle*>(child) != nullptr
                || dynamic_cast<juce::Button*>(child) != nullptr;

            if (candidate)
            {
                const auto key =
                    child->getProperties()["tooltipKey"].toString();

                if (key == "kill" || key == "autoGainComp"
                    || key == "autoGainTape")
                {
                    out.push_back({ child, key });
                }
                else if (key == "glideOff" || key == "glide"
                         || key == "glideAlways")
                {
                    // The three glide segments (Off / Portamento / Always)
                    // form one 3-state trigger target.
                    out.push_back({ child, "glideMode" });
                }
                else if (key.isNotEmpty())
                {
                    auto* param = apvts.getParameter(key);

                    if (param != nullptr
                        && (dynamic_cast<juce::AudioParameterBool*>(param)
                                != nullptr
                            || dynamic_cast<juce::AudioParameterChoice*>(param)
                                   != nullptr))
                        out.push_back({ child, key });
                }
            }

            collectTriggerComponents(*child, apvts, out);
        }
    }

    std::vector<TriggerTarget> collectTriggerTargets() const
    {
        std::vector<TriggerTarget> out;
        juce::Component* root = &editor.content;

        if (editor.masterFxOverlay != nullptr
            && editor.masterFxOverlay->isVisible())
            root = editor.masterFxOverlay.get();

        collectTriggerComponents(*root, editor.processor.apvts, out);

        out.erase(std::remove_if(out.begin(), out.end(),
                                 [](const TriggerTarget& t)
                                 {
                                     return t.comp == nullptr
                                            || ! t.comp->isShowing()
                                            || ! t.comp->isEnabled();
                                 }),
                  out.end());
        return out;
    }

    bool findTriggerTarget(juce::Point<int> p, TriggerTarget& out) const
    {
        for (const auto& t : collectTriggerTargets())
        {
            const auto rect = getLocalArea(t.comp, t.comp->getLocalBounds());

            if (rect.expanded(2).contains(p))
            {
                out = t;
                return true;
            }
        }

        return false;
    }

    std::vector<Target> collectTargets() const
    {
        std::vector<Target> out;

        juce::Component* root = &editor.content;
        const bool fxOverlayVisible =
            editor.masterFxOverlay != nullptr
            && editor.masterFxOverlay->isVisible();

        if (fxOverlayVisible)
            root = editor.masterFxOverlay.get();

        std::vector<MacroSixKnob*> knobs;
        collectMacroSixKnobs(*root, knobs);

        for (auto* knob : knobs)
        {
            if (knob == nullptr || ! knob->isShowing() || ! knob->isEnabled())
                continue;

            const auto paramId = knob->getParameterId();
            const int dest = modDestIdForParameterId(paramId);

            if (dest == MacroSixAudioProcessor::kMultiDestId)
                continue;

            const bool direct =
                dest <= 0 && isDirectMultiParamId(paramId);

            if (dest <= 0 && ! direct)
                continue;

            juce::Slider* slider = nullptr;

            for (auto* child : knob->getChildren())
                if (auto* s = dynamic_cast<juce::Slider*>(child))
                {
                    slider = s;
                    break;
                }

            if (slider == nullptr || ! slider->isVisible())
                continue;

            out.push_back(
                { knob, knob, slider, paramId, direct ? 0 : dest });
        }

        // LFO shape/curve strips (LfoCurveSlider) are targets for
        // LFO/LFO1Shape, LFO2Shape and LFO3Shape.
        std::vector<LfoCurveSlider*> curves;
        collectLfoCurveSliders(*root, curves);

        for (auto* curve : curves)
        {
            if (curve == nullptr || ! curve->isShowing()
                || ! curve->isEnabled())
                continue;

            const auto paramId =
                curve->getProperties()["tooltipKey"].toString();
            const int dest = modDestIdForParameterId(paramId);

            if (dest > 0 && dest != MacroSixAudioProcessor::kMultiDestId)
                out.push_back({ nullptr, curve, curve, paramId, dest });
        }

        // The Amount sliders of the normal matrix rows are targets too
        // (Matrix/MOD1Am .. Matrix/MOD10Am).
        if (! fxOverlayVisible)
        {
            for (int i = 0; i < 10; ++i)
            {
                auto& amountSlider = editor.modAmountSlider[(size_t) i];

                if (! amountSlider.isShowing() || ! amountSlider.isEnabled())
                    continue;

                out.push_back(
                    { nullptr, &amountSlider, &amountSlider,
                      "mod" + juce::String(i + 1) + "Amount", 26 + i });
            }
        }

        return out;
    }

    bool findTarget(juce::Point<int> p, Target& out) const
    {
        for (const auto& t : collectTargets())
        {
            if (t.comp == nullptr)
                continue;

            const auto rect = getLocalArea(t.comp, t.comp->getLocalBounds());

            if (rect.expanded(3).contains(p))
            {
                out = t;
                return true;
            }
        }

        return false;
    }

    bool hitTest(int x, int y) override
    {
        if (editor.multiEditSlot < 0)
            return false;

        Target t;
        TriggerTarget trigger;
        return findTarget({ x, y }, t)
               || findTriggerTarget({ x, y }, trigger);
    }

    void mouseDown(const juce::MouseEvent& e) override
    {
        if (editor.multiEditSlot < 0)
            return;

        Target t;

        if (! findTarget(e.getPosition(), t))
        {
            TriggerTarget trigger;

            if (findTriggerTarget(e.getPosition(), trigger))
            {
                draggingTrigger = true;
                triggerSlot = editor.multiEditSlot;
                triggerComp = trigger.comp;
                triggerParamId = trigger.paramId;
                editor.processor.addOrUpdateMultiTrigger(
                    triggerSlot, triggerParamId,
                    triggerThresholdAt(e.getPosition()) * 100.0f);
                editor.refreshMultiEditUI();
            }

            return;
        }

        active = t;
        dragDest = t.destId;
        dragActive = true;
        dragStart = e.getPosition();
        dragHorizontal = ! t.slider->isRotary();
        dragReference = 100.0f;

        if (dragHorizontal)
        {
            const auto r = getLocalArea(t.slider, t.slider->getLocalBounds());
            dragReference = juce::jmax(1.0f, (float) r.getWidth());
        }

        dragMoved = false;
        dragLastPos = e.position;
        adjustingBase = false;
        baseParam = nullptr;

        float startAmount = 0.0f;
        MacroSixAudioProcessor::MultiSlot data;
        editor.processor.getMultiSlot(editor.multiEditSlot, data);

        for (int i = 0; i < data.count; ++i)
        {
            const auto& target = data.targets[(size_t) i];
            const bool match =
                (t.destId == 0 && ! t.paramId.isEmpty())
                    ? (target.paramId == t.paramId && ! target.isTrigger)
                    : (target.paramId.isEmpty()
                       && target.dest == t.destId);

            if (match)
            {
                startAmount = target.amount;
                break;
            }
        }

        dragStartAmount = startAmount;
        dragCurrentAmount = startAmount;
        dragAbsolute = false;

        // Alt+drag steers the original control, Shift while dragging switches
        // to fine steps (for both depth and base value) on the fly.
        const bool altDown = e.mods.isAltDown();

        if (altDown)
        {
            if (auto* param = editor.processor.apvts.getParameter(t.paramId))
            {
                adjustingBase = true;
                baseParam = param;
                baseStartNorm = param->getValue();
                param->beginChangeGesture();
            }
        }
        else if (dragHorizontal && ! e.mods.isShiftDown())
        {
            // Sliders grab the modulation marker directly: the amber target
            // thumb sits under the pointer and follows it while dragging.
            dragAbsolute = true;
            dragMoved = true;
            applySliderDepthFromPoint(e.getPosition());
        }
    }

    juce::Rectangle<float> trackBoundsFor(const Target& t) const
    {
        if (t.slider == nullptr)
            return {};

        const auto layout =
            t.slider->getLookAndFeel().getSliderLayout(*t.slider);

        return getLocalArea(t.slider,
                            t.slider->isRotary()
                                ? t.slider->getLocalBounds()
                                : layout.sliderBounds)
            .toFloat();
    }

    struct HorizontalRooms
    {
        float left = 0.0f;
        float right = 0.0f;
    };

    // Horizontal space a modulation marker may travel beyond the visible
    // slider track: from the track end up to the typical section gap inside
    // the enclosing section/panel edge, capped at the track length itself.
    HorizontalRooms horizontalMarkerRooms(const Target& t,
                                          const juce::Rectangle<float>& track,
                                          float sc) const
    {
        HorizontalRooms rooms;

        if (track.getWidth() <= 1.0f)
            return rooms;

        const float markerHalf = 2.0f * sc; // half of the 4 px marker tile
        const float gap = (klangtheme::filmBase
                               ? (float) klangtheme::film::space::md
                               : (float) designtokens::sectionGap)
                          * sc;
        auto section = editor.sectionBoundsForControl(t.comp);

        if (section.isEmpty())
            section = getLocalBounds();

        const float leftEdge = (float) section.getX() + gap + markerHalf;
        const float rightEdge =
            (float) section.getRight() - gap - markerHalf;
        const float maxRoom = track.getWidth();

        rooms.left = juce::jlimit(0.0f, maxRoom, track.getX() - leftEdge);
        rooms.right =
            juce::jlimit(0.0f, maxRoom, rightEdge - track.getRight());
        return rooms;
    }

    void applySliderDepthFromPoint(juce::Point<int> p)
    {
        if (active.slider == nullptr)
            return;

        auto& slider = *active.slider;
        // JUCE's slider layout insets horizontal sliders by the thumb radius;
        // use the actual track bounds so the mark tracks the visible groove.
        const auto track = trackBoundsFor(active);

        if (track.getWidth() <= 1.0f)
            return;

        auto* param = editor.processor.apvts.getParameter(active.paramId);
        const float baseProp = (float) juce::jlimit(
            0.0, 1.0,
            slider.valueToProportionOfLength(slider.getValue()));
        const double baseNorm =
            param != nullptr ? (double) param->getValue()
                             : (double) baseProp;
        const float sc = juce::jmax(0.01f, editor.contentScale());
        const auto rooms = horizontalMarkerRooms(active, track, sc);

        // Map the pointer onto the same extended axis the mark is drawn on:
        // inside the track it follows the parameter normalised range, beyond
        // the ends the overflow fills the section margin.
        double targetNorm = 0.0;

        if ((float) p.x < track.getX())
        {
            const float room = rooms.left > 0.5f
                                   ? rooms.left
                                   : juce::jmax(1.0f, 10.0f * sc);
            const float over = juce::jlimit(
                0.0f, 1.0f, (track.getX() - (float) p.x) / room);
            targetNorm = -(double) over;
        }
        else if ((float) p.x > track.getRight())
        {
            const float room = rooms.right > 0.5f
                                   ? rooms.right
                                   : juce::jmax(1.0f, 10.0f * sc);
            const float over = juce::jlimit(
                0.0f, 1.0f, ((float) p.x - track.getRight()) / room);
            targetNorm = 1.0 + (double) over;
        }
        else
        {
            const float prop =
                ((float) p.x - track.getX()) / track.getWidth();
            const double value = slider.proportionOfLengthToValue(
                (double) juce::jlimit(0.0f, 1.0f, prop));
            targetNorm = param != nullptr
                             ? (double) param->convertTo0to1((float) value)
                             : (double) prop;
        }

        const float amount = juce::jlimit(
            -100.0f, 100.0f,
            (float) ((targetNorm - baseNorm) * 100.0));
        dragCurrentAmount = amount;
        setActiveAmount(amount);
    }

    void setActiveAmount(float amount)
    {
        if (active.slider == nullptr)
            return;

        if (active.destId == 0 && ! active.paramId.isEmpty())
            editor.processor.addOrUpdateMultiParam(
                editor.multiEditSlot, active.paramId, amount);
        else
            editor.processor.addOrUpdateMultiTarget(
                editor.multiEditSlot, active.destId, amount);

        editor.refreshMultiEditUI();
    }

    float triggerThresholdAt(juce::Point<int> p) const
    {
        if (triggerComp == nullptr)
            return 0.5f;

        const auto rect =
            getLocalArea(triggerComp.getComponent(),
                         triggerComp->getLocalBounds()).toFloat();

        if (rect.getHeight() <= 1.0f)
            return 0.5f;

        const float t =
            1.0f - (float) (p.y - rect.getY()) / rect.getHeight();
        return juce::jlimit(0.0f, 1.0f, t);
    }

    void mouseDrag(const juce::MouseEvent& e) override
    {
        if (draggingTrigger && triggerComp != nullptr)
        {
            editor.processor.addOrUpdateMultiTrigger(
                triggerSlot, triggerParamId,
                triggerThresholdAt(e.getPosition()) * 100.0f);
            editor.refreshMultiEditUI();
            return;
        }

        if (! dragActive || active.slider == nullptr)
            return;

        // Shift can be pressed or released at any point during the drag:
        // movement while Shift is down is fine (0.25x), otherwise coarse.
        const float fineScale = e.mods.isShiftDown() ? 0.25f : 1.0f;
        const float stepX =
            (float) e.position.x - dragLastPos.x;
        const float stepY =
            dragLastPos.y - (float) e.position.y;

        if (adjustingBase)
        {
            dragLastPos = e.position;

            if (baseParam != nullptr)
            {
                const float normDelta =
                    (dragHorizontal ? stepX / dragReference
                                    : stepY / 200.0f)
                    * fineScale;
                baseParam->setValueNotifyingHost(juce::jlimit(
                    0.0f, 1.0f,
                    (float) (baseParam->getValue() + normDelta)));
            }
            return;
        }

        if (dragAbsolute)
        {
            if (! e.mods.isShiftDown())
            {
                // Coarse: the amber thumb follows the pointer directly.
                dragLastPos = e.position;
                applySliderDepthFromPoint(e.getPosition());
                return;
            }

            // Shift pressed mid-drag: continue from the current depth in
            // relative fine steps instead of jumping back to the pointer.
            dragAbsolute = false;
            dragMoved = true;
            dragLastPos = e.position;
            return;
        }

        const float fromStartX =
            (float) (e.getPosition().x - dragStart.x);
        const float fromStartY =
            (float) (dragStart.y - e.getPosition().y);
        const float travelled = dragHorizontal ? fromStartX : fromStartY;

        if (! dragMoved
            && std::abs(travelled) < (dragHorizontal ? 1.5f : 2.0f))
            return;

        dragMoved = true;
        dragLastPos = e.position;
        const float pixels = dragHorizontal ? stepX : stepY;
        const float amountDelta =
            (dragHorizontal ? pixels / dragReference * 100.0f : pixels)
            * fineScale;
        dragCurrentAmount = juce::jlimit(
            -100.0f, 100.0f, dragCurrentAmount + amountDelta);
        setActiveAmount(dragCurrentAmount);
    }

    void mouseUp(const juce::MouseEvent&) override
    {
        if (draggingTrigger)
        {
            draggingTrigger = false;
            triggerComp = nullptr;
            triggerParamId = {};
            triggerSlot = -1;
            return;
        }

        if (adjustingBase && baseParam != nullptr)
            baseParam->endChangeGesture();
        else if (dragActive && active.slider != nullptr && ! dragMoved)
        {
            MacroSixAudioProcessor::MultiSlot data;
            editor.processor.getMultiSlot(editor.multiEditSlot, data);
            bool assigned = false;

            for (int i = 0; i < data.count; ++i)
            {
                const auto& target = data.targets[(size_t) i];
                const bool match =
                    (active.destId == 0 && ! active.paramId.isEmpty())
                        ? (target.paramId == active.paramId
                           && ! target.isTrigger)
                        : (target.paramId.isEmpty()
                           && target.dest == active.destId);

                if (match)
                    assigned = true;
            }

            if (! assigned)
                setActiveAmount(25.0f);
        }

        dragActive = false;
        dragMoved = false;
        dragAbsolute = false;
        adjustingBase = false;
        baseParam = nullptr;
        active = {};
        dragDest = -1;
    }

    void mouseDoubleClick(const juce::MouseEvent& e) override
    {
        if (editor.multiEditSlot < 0)
            return;

        Target t;

        if (findTarget(e.getPosition(), t))
        {
            MacroSixAudioProcessor::MultiSlot data;
            editor.processor.getMultiSlot(editor.multiEditSlot, data);

            for (int i = 0; i < data.count; ++i)
            {
                const auto& target = data.targets[(size_t) i];
                const bool match =
                    (t.destId == 0 && ! t.paramId.isEmpty())
                        ? (target.paramId == t.paramId
                           && ! target.isTrigger)
                        : (target.paramId.isEmpty()
                           && target.dest == t.destId);

                if (match)
                {
                    editor.processor.removeMultiTargetAt(editor.multiEditSlot,
                                                         i);
                    editor.refreshMultiEditUI();
                    return;
                }
            }

            return;
        }

        TriggerTarget trigger;

        if (findTriggerTarget(e.getPosition(), trigger))
        {
            editor.processor.removeMultiTrigger(editor.multiEditSlot,
                                                trigger.paramId);
            editor.refreshMultiEditUI();
        }
    }

    void mouseWheelMove(const juce::MouseEvent& e,
                        const juce::MouseWheelDetails& wheel) override
    {
        Target t;

        if (editor.multiEditSlot < 0 || ! findTarget(e.getPosition(), t))
            return;

        if (auto* param = editor.processor.apvts.getParameter(t.paramId))
            param->setValueNotifyingHost(juce::jlimit(
                0.0f, 1.0f,
                param->getValue() + wheel.deltaY * 0.05f));
    }

    struct LiveEntry
    {
        int destId = 0;
        float delta = 0.0f;
        juce::String paramId;
        float level = 0.0f;
        bool isTrigger = false;
    };

    bool hasContinuousTargetFor(int destId, const juce::String& paramId) const
    {
        for (const auto& c : collectTargets())
        {
            if (! paramId.isEmpty() && c.paramId == paramId
                && c.comp != nullptr)
                return true;

            if (paramId.isEmpty() && c.destId == destId)
                return true;
        }

        return false;
    }

    bool hasTriggerTargetFor(const juce::String& paramId) const
    {
        if (paramId.isEmpty())
            return false;

        for (const auto& t : collectTriggerTargets())
            if (t.paramId == paramId && t.comp != nullptr)
                return true;

        return false;
    }

    std::vector<LiveEntry> collectLiveTargets() const
    {
        std::vector<LiveEntry> out;

        for (int m = 0; m < MacroSixAudioProcessor::kMultiSlotCount; ++m)
        {
            if (! editor.multiShowState[(size_t) m]
                && editor.multiEditSlot != m)
                continue;

            if (! editor.slotIsMultiDestination(m))
                continue;

            const auto prefix = juce::String("mod") + juce::String(m + 1);
            const auto* enabled =
                editor.processor.apvts.getRawParameterValue(prefix + "Enabled");
            const auto* source =
                editor.processor.apvts.getRawParameterValue(prefix + "Source");

            if (enabled == nullptr || enabled->load() <= 0.5f)
                continue;
            if (source == nullptr || (int) source->load() == 0)
                continue;

            const float live = editor.multiLiveValueForDisplay(m);

            if (std::abs(live) < 0.0005f)
                continue;

            MacroSixAudioProcessor::MultiSlot data;
            editor.processor.getMultiSlot(m, data);

            for (int t = 0; t < data.count; ++t)
            {
                const auto& target = data.targets[(size_t) t];

                if (target.paramId.isNotEmpty() && target.isTrigger)
                {
                    const float level = juce::jlimit(0.0f, 1.0f, live);
                    bool merged = false;

                    for (auto& e : out)
                        if (e.isTrigger && e.paramId == target.paramId)
                        {
                            e.level = juce::jmax(e.level, level);
                            merged = true;
                            break;
                        }

                    if (! merged)
                        out.push_back(
                            { 0, 0.0f, target.paramId, level, true });
                    continue;
                }

                const float delta = live * target.amount / 100.0f;

                if (std::abs(delta) < 0.00005f)
                    continue;

                bool merged = false;
                const bool isParam = target.paramId.isNotEmpty();

                for (auto& e : out)
                    if (! e.isTrigger
                        && (isParam ? e.paramId == target.paramId
                                    : (e.paramId.isEmpty()
                                       && e.destId == target.dest)))
                    {
                        e.delta += delta;
                        merged = true;
                        break;
                    }

                if (! merged)
                    out.push_back({ isParam ? 0 : target.dest, delta,
                                    isParam ? target.paramId : juce::String(),
                                    0.0f, false });
            }
        }

        // Amount-slider hover/drag preview on a normal row: show the live
        // modulation of its single destination in white like Multi SHOW.
        const int previewSlot = editor.modAmountPreviewSlot;

        if (previewSlot >= 0 && previewSlot < 10
            && ! editor.slotIsMultiDestination(previewSlot))
        {
            const auto prefix =
                juce::String("mod") + juce::String(previewSlot + 1);
            const auto* enabled =
                editor.processor.apvts.getRawParameterValue(prefix + "Enabled");
            const auto* source =
                editor.processor.apvts.getRawParameterValue(prefix + "Source");
            const auto* dest =
                editor.processor.apvts.getRawParameterValue(prefix + "Dest");
            const auto* amount =
                editor.processor.apvts.getRawParameterValue(prefix + "Amount");

            if (enabled != nullptr && enabled->load() > 0.5f
                && source != nullptr && (int) source->load() != 0
                && dest != nullptr && amount != nullptr)
            {
                const int destId =
                    modDestIdForChoice((int) dest->load());

                if (destId > 0
                    && destId != MacroSixAudioProcessor::kMultiDestId)
                {
                    const auto paramId = modParamIdForDestId(destId);
                    const float live =
                        editor.multiLiveValueForDisplay(previewSlot);
                    const float value = live * (amount->load() / 100.0f);

                    if (std::abs(value) >= 0.0005f)
                    {
                        if (hasContinuousTargetFor(destId, paramId))
                        {
                            out.push_back({ destId, value, paramId, 0.0f,
                                            false });
                        }
                        else if (hasTriggerTargetFor(paramId))
                        {
                            out.push_back({ 0, 0.0f, paramId,
                                            juce::jlimit(0.0f, 1.0f, value),
                                            true });
                        }
                    }
                }
            }
        }

        return out;
    }

    void repaintLiveArea()
    {
        const float sc = juce::jmax(0.01f, editor.contentScale());
        const auto targets = collectTargets();
        const auto triggers = collectTriggerTargets();
        juce::Rectangle<int> area;

        auto repaintRectFor = [&](const Target& c)
        {
            auto r = getLocalArea(c.comp, c.comp->getLocalBounds());
            const int pad = (int) std::ceil(26.0f * sc);
            int extraLeft = pad;
            int extraRight = pad;

            if (c.slider != nullptr && ! c.slider->isRotary())
            {
                const auto rooms =
                    horizontalMarkerRooms(c, trackBoundsFor(c), sc);
                extraLeft += (int) std::ceil(rooms.left) + 2;
                extraRight += (int) std::ceil(rooms.right) + 2;
            }

            return juce::Rectangle<int>(
                r.getX() - extraLeft, r.getY() - pad,
                r.getWidth() + extraLeft + extraRight,
                r.getHeight() + 2 * pad);
        };

        auto addDest = [&](int dest)
        {
            for (const auto& c : targets)
                if (c.destId == dest && c.comp != nullptr)
                {
                    const auto r = repaintRectFor(c);
                    area = area.isEmpty() ? r : area.getUnion(r);
                }
        };

        auto addTrigger = [&](const juce::String& paramId)
        {
            for (const auto& t : triggers)
                if (t.paramId == paramId)
                {
                    const auto r =
                        getLocalArea(t.comp, t.comp->getLocalBounds())
                            .expanded((int) std::ceil(8.0f * sc));
                    area = area.isEmpty() ? r : area.getUnion(r);
                }
        };

        auto addParam = [&](const juce::String& paramId)
        {
            for (const auto& c : targets)
                if (c.paramId == paramId && c.comp != nullptr)
                {
                    const auto r = repaintRectFor(c);
                    area = area.isEmpty() ? r : area.getUnion(r);
                }
        };

        auto addTarget = [&](const MacroSixAudioProcessor::MultiTarget& t)
        {
            if (t.paramId.isNotEmpty() && t.isTrigger)
                addTrigger(t.paramId);
            else if (t.paramId.isNotEmpty() && t.dest == 0)
                addParam(t.paramId);
            else
                addDest(t.dest);
        };

        for (const auto& live : collectLiveTargets())
        {
            if (live.isTrigger)
                addTrigger(live.paramId);
            else if (! live.paramId.isEmpty())
                addParam(live.paramId);
            else
                addDest(live.destId);
        }

        if (editor.multiEditSlot >= 0)
        {
            MacroSixAudioProcessor::MultiSlot data;
            editor.processor.getMultiSlot(editor.multiEditSlot, data);

            for (int i = 0; i < data.count; ++i)
                addTarget(data.targets[(size_t) i]);
        }
        else
        {
            for (int m = 0; m < MacroSixAudioProcessor::kMultiSlotCount; ++m)
            {
                if (! editor.multiShowState[(size_t) m]
                    || ! editor.slotIsMultiDestination(m))
                    continue;

                MacroSixAudioProcessor::MultiSlot data;
                editor.processor.getMultiSlot(m, data);

                for (int i = 0; i < data.count; ++i)
                    addTarget(data.targets[(size_t) i]);
            }
        }

        // Amount-slider hover/drag preview target on a normal row.
        const int previewSlot = editor.modAmountPreviewSlot;

        if (previewSlot >= 0 && previewSlot < 10
            && ! editor.slotIsMultiDestination(previewSlot))
        {
            const auto prefix =
                juce::String("mod") + juce::String(previewSlot + 1);
            const auto* dest =
                editor.processor.apvts.getRawParameterValue(prefix + "Dest");

            if (dest != nullptr)
            {
                const int destId = modDestIdForChoice((int) dest->load());

                if (destId > 0
                    && destId != MacroSixAudioProcessor::kMultiDestId)
                {
                    addDest(destId);
                    const auto paramId = modParamIdForDestId(destId);

                    if (paramId.isNotEmpty())
                    {
                        addParam(paramId);
                        addTrigger(paramId);
                    }
                }
            }
        }

        if (! area.isEmpty())
            repaint(area);
        else
            repaint();
    }

    void paint(juce::Graphics& g) override
    {
        const float sc = juce::jmax(0.01f, editor.contentScale());
        const auto targets = collectTargets();
        const auto triggerTargets = collectTriggerTargets();

        // Frame the VST window edge in amber while Multi Edit is active: fill
        // the outermost pixel bands directly from 0 so the frame is flush with
        // the window border (no drawn-rect inset).
        if (editor.multiEditSlot >= 0)
        {
            const float thickness = juce::jmax(2.5f, 2.5f * sc);
            const float w = (float) getWidth();
            const float h = (float) getHeight();
            g.setColour(multiAmberColour);
            g.fillRect(0.0f, 0.0f, w, thickness);
            g.fillRect(0.0f, h - thickness, w, thickness);
            g.fillRect(0.0f, 0.0f, thickness, h);
            g.fillRect(w - thickness, 0.0f, thickness, h);
        }

        auto findControl = [&targets](int dest, const juce::String& paramId,
                                      bool isTrigger) -> const Target*
        {
            if (! isTrigger && paramId.isNotEmpty())
            {
                for (const auto& c : targets)
                    if (c.destId == 0 && c.paramId == paramId)
                        return &c;

                // Direct parameter targets whose id is also a mapped
                // destination (e.g. tapeInGain): collectTargets lists them
                // under their destination id, so match by parameter id too.
                for (const auto& c : targets)
                    if (c.paramId == paramId && c.comp != nullptr)
                        return &c;

                return nullptr;
            }

            for (const auto& c : targets)
                if (c.destId == dest)
                    return &c;

            return nullptr;
        };

        auto triggerArea = [&triggerTargets, this](
                               const juce::String& paramId)
            -> juce::Rectangle<int>
        {
            juce::Rectangle<int> r;

            for (const auto& t : triggerTargets)
                if (t.paramId == paramId && t.comp != nullptr)
                {
                    const auto rr =
                        getLocalArea(t.comp, t.comp->getLocalBounds());
                    r = r.isEmpty() ? rr : r.getUnion(rr);
                }

            return r;
        };

        // Edit marks of the active Multi row: range, pointer, bottom bar, chip
        // (continuous controls) and threshold bar (buttons/toggles).
        if (editor.multiEditSlot >= 0)
        {
            MacroSixAudioProcessor::MultiSlot data;
            editor.processor.getMultiSlot(editor.multiEditSlot, data);

            for (int i = 0; i < data.count; ++i)
            {
                const auto& t = data.targets[(size_t) i];

                if (t.paramId.isNotEmpty() && t.isTrigger)
                {
                    drawTriggerThreshold(
                        g, triggerArea(t.paramId),
                        juce::jlimit(0.0f, 1.0f, t.amount / 100.0f), sc);
                    continue;
                }

                if (const auto* found =
                        findControl(t.dest, t.paramId, t.isTrigger))
                {
                    const bool isParamTarget =
                        t.dest == 0 && t.paramId.isNotEmpty();
                    const bool dragging =
                        dragActive
                        && (isParamTarget
                                ? (active.destId == 0
                                   && active.paramId == t.paramId)
                                : dragDest == t.dest);
                    const auto text =
                        (t.amount > 0.0f ? "+" : (t.amount < 0.0f ? "-" : ""))
                        + juce::String(juce::roundToInt(std::abs(t.amount)));
                    drawMark(g, *found, t.amount / 100.0f, true, text,
                             dragging, sc);
                }
            }
        }

        // Live modulation marks (shown rows, the row being edited, plus the
        // Amount-slider hover/drag preview row), without numeric chips outside
        // the editor.
        for (const auto& live : collectLiveTargets())
        {
            if (live.isTrigger)
            {
                drawTriggerLive(g, triggerArea(live.paramId), live.level, sc);
                continue;
            }

            if (std::abs(live.delta) < 0.0005f)
                continue;

            if (const auto* found =
                    findControl(live.destId, live.paramId, false))
                drawMark(g, *found, live.delta, false, {}, false, sc);
        }
    }

private:
    void drawTriggerThreshold(juce::Graphics& g, juce::Rectangle<int> rect,
                              float threshold01, float sc)
    {
        const auto r = rect.toFloat();

        if (r.isEmpty())
            return;

        const auto inner = r.reduced(2.0f * sc, 2.0f * sc);
        const float fillH =
            inner.getHeight() * juce::jlimit(0.0f, 1.0f, threshold01);
        g.setColour(multiAmberColour.withAlpha(0.38f));
        g.fillRect(inner.getX(), inner.getBottom() - fillH, inner.getWidth(),
                   fillH);
        g.setColour(multiAmberColour);
        g.fillRect(inner.getX(), inner.getBottom() - fillH - 1.0f * sc,
                   inner.getWidth(), 2.0f * sc);
    }

    void drawTriggerLive(juce::Graphics& g, juce::Rectangle<int> rect,
                         float level01, float sc)
    {
        if (level01 <= 0.005f)
            return;

        const auto r = rect.toFloat();

        if (r.isEmpty())
            return;

        const auto inner = r.reduced(2.0f * sc, 2.0f * sc);
        const float y = inner.getBottom()
                        - inner.getHeight() * juce::jlimit(0.0f, 1.0f, level01);
        // Live trigger animation also uses the standard white.
        g.setColour(multiInkColour.withAlpha(0.22f));
        g.fillRect(inner.getX(), y, inner.getWidth(), inner.getBottom() - y);
        g.setColour(multiInkColour);
        g.fillRect(inner.getX(), y - 1.0f * sc, inner.getWidth(), 2.0f * sc);
    }

    // Annular band with the radial extent of the knob marker (rInner..rOuter),
    // fading from transparent at `from` to `bandColour` at `to`.
    void drawFadingBand(juce::Graphics& g, float cx, float cy,
                        float rInner, float rOuter, float from, float to,
                        juce::Colour bandColour)
    {
        if (std::abs(to - from) < 0.001f || rOuter <= rInner)
            return;

        const int steps = 120;
        const float overlap = 0.0015f * (to >= from ? 1.0f : -1.0f);

        for (int i = 0; i < steps; ++i)
        {
            const float t0 = (float) i / steps;
            const float t1 = (float) (i + 1) / steps;
            const float a0 = from + (to - from) * t0;
            const float a1 = from + (to - from) * t1 + overlap;
            const auto outer0 = rotaryPoint({ cx, cy }, rOuter, a0);
            const auto outer1 = rotaryPoint({ cx, cy }, rOuter, a1);
            const auto inner1 = rotaryPoint({ cx, cy }, rInner, a1);
            const auto inner0 = rotaryPoint({ cx, cy }, rInner, a0);
            juce::Path slice;
            slice.startNewSubPath(outer0);
            slice.lineTo(outer1);
            slice.lineTo(inner1);
            slice.lineTo(inner0);
            slice.closeSubPath();
            const float alpha =
                std::pow(juce::jlimit(0.0f, 1.0f, 0.5f * (t0 + t1)), 0.9f);
            g.setColour(bandColour.withAlpha(alpha));
            g.fillPath(slice);
        }
    }

    void drawChip(juce::Graphics& g, float cx, float topY,
                  const juce::String& text, bool dragging, float sc,
                  const juce::Rectangle<float>* keepInside = nullptr)
    {
        // Edit-mode values always use the same look whether dragged or at
        // rest: yellow fill with dark ink on top for high contrast.
        juce::ignoreUnused(dragging);
        const float h = 15.0f * sc;
        const float fs = 9.8f * sc;
        const auto font = klangfont::filmNumeralFont(fs, true);
        const float tw = juce::GlyphArrangement::getStringWidth(font, text);
        const float w = juce::jmax(32.0f * sc, tw + 13.0f * sc);
        const float maxX = juce::jmax(1.0f, (float) getWidth() - w - 1.0f);
        const float maxY = juce::jmax(1.0f, (float) getHeight() - h - 1.0f);
        float rx = cx - w * 0.5f;

        if (keepInside != nullptr && keepInside->getWidth() >= w)
            rx = juce::jlimit(keepInside->getX(),
                              keepInside->getRight() - w, rx);

        juce::Rectangle<float> r(juce::jlimit(1.0f, maxX, rx),
                                 juce::jlimit(1.0f, maxY, topY), w, h);
        g.setColour(multiAmberColour);
        g.fillRect(r);
        g.setColour(multiDarkColour);
        g.setFont(font);
        g.drawText(text, r, juce::Justification::centred, false);
    }

    void drawMark(juce::Graphics& g, const Target& t, float deltaNorm,
                  bool editChrome, const juce::String& chipText,
                  bool dragging, float sc)
    {
        juce::RangedAudioParameter* param =
            editor.processor.apvts.getParameter(t.paramId);
        // Horizontal sliders use JUCE's thumb-inset slider bounds (the visible
        // track), rotaries keep their full component bounds.
        const auto sliderLayout =
            t.slider->getLookAndFeel().getSliderLayout(*t.slider);
        const auto track =
            getLocalArea(t.slider,
                         t.slider->isRotary()
                             ? t.slider->getLocalBounds()
                             : sliderLayout.sliderBounds)
                .toFloat();

        if (track.isEmpty())
            return;

        // Anchor at the slider's actual thumb position and map the target
        // through the parameter range so skew/bipolar controls line up.
        const double baseNormParam =
            param != nullptr
                ? (double) param->getValue()
                : (double) juce::jlimit(
                      0.0, 1.0,
                      t.slider->valueToProportionOfLength(
                          t.slider->getValue()));
        const double rawTargetNorm = baseNormParam + (double) deltaNorm;
        const double targetNormParam =
            juce::jlimit(0.0, 1.0, rawTargetNorm);
        const double targetValue =
            param != nullptr
                ? (double) param->convertFrom0to1((float) targetNormParam)
                : t.slider->getValue();
        const float baseProp = (float) juce::jlimit(
            0.0, 1.0,
            t.slider->valueToProportionOfLength(t.slider->getValue()));
        const float targetPropClamped =
            param != nullptr
                ? (float) juce::jlimit(
                      0.0, 1.0,
                      t.slider->valueToProportionOfLength(targetValue))
                : (float) juce::jlimit(0.0f, 1.0f,
                                       baseProp + deltaNorm);
        // Part of the modulation that reaches past the parameter limits
        // (negative below 0 or positive above 1); drawn in the section margin
        // next to horizontal sliders so saturating modulation stays visible.
        const float overflowNorm =
            rawTargetNorm < 0.0
                ? (float) -rawTargetNorm
                : (rawTargetNorm > 1.0
                       ? (float) (rawTargetNorm - 1.0)
                       : 0.0f);

        const float amount = deltaNorm * 100.0f;
        // Edit chrome keeps the amber accent; live-only SHOW marks animate
        // in the standard UI white so the motion reads without the strong
        // edit-mode colour contrast.
        const auto markColour =
            editChrome ? multiAmberColour : multiInkColour;

        if (t.slider->isRotary())
        {
            // Mirror the Film rotary geometry from KlangLookAndFeel so the
            // amber pointer sits exactly where the knob's own pointer is.
            const auto props = t.slider->getProperties();
            const bool centreReadout =
                (bool) props["klangCentreReadout"]
                || (bool) props["polyCentreValue"];
            const bool volumeRing = (bool) props["klangVolumeRing"];
            const bool compactRotary = (bool) props["klangCompactRotary"];
            const bool hasSatRing = props.contains("polySatStart");
            const float padding =
                volumeRing
                    ? 8.0f
                    : (compactRotary
                           ? klangtheme::knob::outerRingMax
                                 + klangtheme::knob::headerMixBarGap
                           : (klangtheme::knob::outerRingMax + 1.0f
                              + (hasSatRing
                                     ? klangtheme::knob::outerRingGap + 1.0f
                                     : 0.0f)));
            const float available =
                juce::jmin(track.getWidth(), track.getHeight())
                - 2.0f * padding * sc;
            float standardDiameter = (float) props["klangStandardRotaryDiameter"];

            if (props.contains("klangFilmStandardRotaryDiameter"))
                standardDiameter =
                    (float) props["klangFilmStandardRotaryDiameter"];

            float diameter = juce::jmax(1.0f, available);

            if (standardDiameter > 0.0f)
                diameter = juce::jmin(diameter, standardDiameter * sc);

            const float R = juce::jmax(0.0f, diameter * 0.5f - 0.5f * sc);
            const float markerInner =
                centreReadout ? R * 0.72f - 3.0f * sc : R * 0.48f - 1.0f * sc;
            const float markerOuter = R * 0.84f - 1.0f * sc;
            const float markerW = (compactRotary ? 2.3f : 2.4f) * sc;

            const auto rp = t.slider->getRotaryParameters();
            const float baseAngle = rp.startAngleRadians
                                    + baseProp * (rp.endAngleRadians
                                                  - rp.startAngleRadians);
            float targetAngle = rp.startAngleRadians
                                + targetPropClamped
                                      * (rp.endAngleRadians
                                         - rp.startAngleRadians);

            // Rotary knobs have a bottom opening between the sweep ends.
            // Modulation beyond the limits continues the marker (and its
            // fading band) into that gap, almost to the bottom centre.
            if (overflowNorm > 0.0f)
            {
                const float sweep =
                    rp.endAngleRadians - rp.startAngleRadians;
                const float gapHalf = juce::jmax(
                    0.0f, juce::MathConstants<float>::pi - sweep * 0.5f);
                const float bottomStop =
                    6.0f * juce::MathConstants<float>::pi / 180.0f;
                const float extraMax = juce::jmax(0.0f, gapHalf - bottomStop);
                const float extra = extraMax * overflowNorm;

                targetAngle = rawTargetNorm < 0.0
                                  ? rp.startAngleRadians - extra
                                  : rp.endAngleRadians + extra;
            }

            const auto centre = track.getCentre();

            // Span: band as thick as the full (capsule) pointer marker,
            // fading from the original pointer to the target.
            if (std::abs(amount) > 0.05f)
                drawFadingBand(g, centre.x, centre.y,
                               markerInner - markerW * 0.5f,
                               markerOuter + markerW * 0.5f,
                               baseAngle, targetAngle, markColour);

            // Second pointer: same radial span, width and rounded capsule as
            // the knob's own pointer.
            const auto dir = juce::Point<float>(
                std::sin(targetAngle), -std::cos(targetAngle));
            const auto from = centre + dir * markerInner;
            const auto to = centre + dir * markerOuter;
            juce::Path marker;
            marker.startNewSubPath(from);
            marker.lineTo(to);
            g.setColour(markColour);
            g.strokePath(marker,
                         juce::PathStrokeType(markerW,
                                              juce::PathStrokeType::curved,
                                              juce::PathStrokeType::rounded));

            if (editChrome)
            {
                const float barW = 23.5f * sc; // same length as the slider bar
                g.fillRect(centre.x - barW * 0.5f, centre.y + R * 0.80f,
                           barW, 3.4f * sc);

                drawChip(g, centre.x, track.getY() - 18.0f * sc, chipText,
                         dragging, sc);
            }
        }
        else
        {
            // Film horizontal slider: full-width track, 4 px wide thumb,
            // thumb height = min(16, slider height). The amber target mark
            // uses the same size and position as the thumb; the gradient
            // spans that full marker width from the original thumb.
            const float thumbW = 4.0f * sc;
            const float thumbH = juce::jmin(16.0f * sc, track.getHeight());
            const float y = track.getCentreY();
            const float baseX = track.getX() + baseProp * track.getWidth();
            // Follow the parameter range inside the track; modulation that
            // reaches into negative/positive beyond the limits continues into
            // the section margin (up to the typical section gap to the edge),
            // clamped to a maximum of one track length.
            float targetX =
                track.getX() + targetPropClamped * track.getWidth();

            if (overflowNorm > 0.0f)
            {
                const auto rooms = horizontalMarkerRooms(t, track, sc);

                if (rawTargetNorm < 0.0)
                    targetX -= rooms.left * overflowNorm;
                else
                    targetX += rooms.right * overflowNorm;
            }

            if (std::abs(amount) > 0.05f && std::abs(targetX - baseX) > 0.5f)
            {
                // Smooth fade along the track, as tall as the thumb.
                juce::ColourGradient grad(
                    markColour.withAlpha(0.0f), baseX, y,
                    markColour, targetX, y, false);
                g.setGradientFill(grad);
                g.fillRect(juce::Rectangle<float>(
                    juce::jmin(baseX, targetX), y - thumbH * 0.5f,
                    std::abs(targetX - baseX), thumbH));
            }

            g.setColour(markColour);
            g.fillRect(juce::Rectangle<float>(thumbW, thumbH)
                           .withCentre({ targetX, y }));

            if (editChrome)
            {
                const float barW = 23.5f * sc; // same length as the knob bar
                g.fillRect(track.getCentreX() - barW * 0.5f, y + 10.0f * sc,
                           barW, 3.4f * sc);
                const bool insideTrack =
                    targetX >= track.getX() && targetX <= track.getRight();
                const auto sectionLocal =
                    editor.sectionBoundsForControl(t.comp).toFloat();
                const auto* chipKeep =
                    insideTrack
                        ? &track
                        : (sectionLocal.getWidth() > 1.0f ? &sectionLocal
                                                          : nullptr);
                drawChip(g, targetX, track.getBottom() + 3.0f * sc, chipText,
                         dragging, sc, chipKeep);
            }
        }
    }

    MacroSixEditor& editor;
    Target active;
    int dragDest = -1;
    float dragStartAmount = 0.0f;
    float dragCurrentAmount = 0.0f;
    bool dragActive = false;
    bool dragMoved = false;
    bool dragHorizontal = false;
    bool dragAbsolute = false;
    float dragReference = 100.0f;
    bool adjustingBase = false;
    bool draggingTrigger = false;
    int triggerSlot = -1;
    juce::Component::SafePointer<juce::Component> triggerComp;
    juce::String triggerParamId;
    juce::Point<int> dragStart;
    juce::Point<float> dragLastPos;
    juce::RangedAudioParameter* baseParam = nullptr;
    double baseStartNorm = 0.0;
};

// Bottom Multi Edit bar, anchored to the dark window gutter. Only the DONE
// button leaves the mode.
class MultiEditBar : public juce::Component
{
public:
    explicit MultiEditBar(MacroSixEditor& editorIn)
        : editor(editorIn)
    {
        setInterceptsMouseClicks(true, true);
    }

    struct ChipLayout
    {
        juce::Rectangle<float> chip;
        juce::Rectangle<float> closeZone;
        juce::String label;
        int targetIndex = -1;
    };

    struct BarLayout
    {
        std::vector<ChipLayout> chips;
        bool showHint = true;
        float hintWidth = 0.0f;
        bool showPager = false;
        juce::Rectangle<float> pagerPrev;
        juce::Rectangle<float> pagerNext;
        juce::Rectangle<float> pagerLabel;
        juce::String pageText;
        int page = 0;
        int pageCount = 1;
    };

    BarLayout computeBarLayout() const
    {
        BarLayout layout;

        if (editor.multiEditSlot < 0)
            return layout;

        const auto chakra = klangfont::filmNumeralFont(12.0f, true);
        const auto source = editor.multiSourceName(editor.multiEditSlot);
        const auto title = juce::String("MULTI EDIT FOR ") + source;
        const float titleWidth =
            juce::GlyphArrangement::getStringWidth(chakra, title);

        MacroSixAudioProcessor::MultiSlot data;
        editor.processor.getMultiSlot(editor.multiEditSlot, data);
        const int count = data.count;
        layout.pageCount = juce::jmax(1, (count + 7) / 8);
        layout.page = juce::jlimit(0, layout.pageCount - 1, chipPage);
        layout.showPager = layout.pageCount > 1;
        layout.pageText = juce::String(layout.page + 1) + "/"
                          + juce::String(layout.pageCount);

        float x = 24.0f + titleWidth + 22.0f;

        if (layout.showPager)
        {
            layout.pagerPrev = { x, 4.0f, 14.0f, 17.0f };
            layout.pagerLabel = { x + 14.0f, 4.0f, 30.0f, 17.0f };
            layout.pagerNext = { x + 44.0f, 4.0f, 14.0f, 17.0f };
            x += 44.0f + 14.0f + 10.0f;
        }

        const auto chipFont = klangfont::filmNumeralFont(10.4f, false);
        const float closeW = 15.0f;
        const float gap = 6.0f;

        struct Entry
        {
            juce::String label;
            float width = 0.0f;
            int index = 0;
        };

        std::vector<Entry> entries;

        for (int i = 0; i < count; ++i)
        {
            const auto label = chipLabelFor(data.targets[(size_t) i]);
            const float w = juce::jmax(
                44.0f,
                juce::GlyphArrangement::getStringWidth(chipFont, label)
                    + 13.0f + closeW);
            entries.push_back({ label, w, i });
        }

        const auto hintFont = klangfont::filmLabelMediumFont(10.4f);
        const juce::String hintText =
            "DRAG = DEPTH  |  ALT = BASE VALUE  |  SHIFT = FINE  |  DOUBLE-CLICK = RESET";
        layout.hintWidth =
            juce::GlyphArrangement::getStringWidth(hintFont, hintText);

        const float hardEnd = doneRect().getX() - 12.0f;
        const float hintStart = hardEnd - layout.hintWidth;

        const int start = layout.page * 8;
        const int end = juce::jmin(count, start + 8);
        float totalWidth = 0.0f;

        for (int i = start; i < end; ++i)
            totalWidth += entries[(size_t) i].width
                          + (i + 1 < end ? gap : 0.0f);

        layout.showHint =
            totalWidth <= juce::jmax(0.0f, hintStart - 12.0f - x);

        for (int i = start; i < end; ++i)
        {
            const float w = entries[(size_t) i].width;
            const juce::Rectangle<float> chip(x, 4.0f, w, 17.0f);
            layout.chips.push_back(
                { chip,
                  { chip.getRight() - closeW, chip.getY(), closeW,
                    chip.getHeight() },
                  entries[(size_t) i].label, i });
            x += w + gap;
        }

        return layout;
    }

    void paint(juce::Graphics& g) override
    {
        if (editor.multiEditSlot < 0)
            return;

        const float sc = juce::jmax(0.01f, editor.contentScale());
        g.saveState();
        g.addTransform(juce::AffineTransform::scale(sc));

        const auto chakra = klangfont::filmNumeralFont(12.0f, true);
        g.setFont(chakra);
        g.setColour(multiAmberColour);
        const auto source = editor.multiSourceName(editor.multiEditSlot);
        const auto title = juce::String("MULTI EDIT FOR ") + source;
        const float titleWidth =
            juce::GlyphArrangement::getStringWidth(chakra, title);
        g.drawText(title,
                   juce::Rectangle<float>(24.0f, 3.0f, titleWidth + 20.0f,
                                          19.0f),
                   juce::Justification::centredLeft, false);

        float x = 24.0f + titleWidth + 22.0f;

        // Auto page switch: 9th target opens page 2, dropping back to 8
        // returns to page 1.
        {
            MacroSixAudioProcessor::MultiSlot pageData;
            editor.processor.getMultiSlot(editor.multiEditSlot, pageData);

            if (pageData.count != lastTargetCount)
            {
                if (lastTargetCount <= 8 && pageData.count > 8)
                    chipPage = 1;
                else if (pageData.count <= 8)
                    chipPage = 0;

                lastTargetCount = pageData.count;
            }

            const int pageCount = juce::jmax(1, (pageData.count + 7) / 8);
            chipPage = juce::jlimit(0, pageCount - 1, chipPage);
        }

        const auto chipFont = klangfont::filmNumeralFont(10.4f, false);
        g.setFont(chipFont);
        const auto layout = computeBarLayout();

        if (layout.showPager)
        {
            g.setColour(multiAmberColour);
            g.setFont(chipFont);
            auto c = layout.pagerPrev.getCentre();
            juce::Path prev;
            prev.startNewSubPath(c.x + 2.5f, c.y - 4.0f);
            prev.lineTo(c.x - 2.5f, c.y);
            prev.lineTo(c.x + 2.5f, c.y + 4.0f);
            prev.closeSubPath();
            g.fillPath(prev);
            c = layout.pagerNext.getCentre();
            juce::Path next;
            next.startNewSubPath(c.x - 2.5f, c.y - 4.0f);
            next.lineTo(c.x + 2.5f, c.y);
            next.lineTo(c.x - 2.5f, c.y + 4.0f);
            next.closeSubPath();
            g.fillPath(next);
            g.drawText(layout.pageText, layout.pagerLabel,
                       juce::Justification::centred, false);
        }

        for (const auto& chip : layout.chips)
        {
            const bool hovered = hoveredChip == chip.targetIndex;
            g.setColour(juce::Colour(0xFF101113));
            g.fillRect(chip.chip);
            g.setColour(multiAmberColour);
            g.drawRect(chip.chip, hovered ? 1.5f : 1.0f);
            g.setColour(multiAmberColour);
            g.drawText(chip.label,
                       chip.chip.withTrimmedRight(chip.closeZone.getWidth()),
                       juce::Justification::centred, false);

            if (hovered)
            {
                const auto z = chip.closeZone;
                const auto c = z.getCentre();
                const float r = 3.4f;
                g.setColour(multiAmberColour);
                g.drawLine(c.x - r, c.y - r, c.x + r, c.y + r, 1.6f);
                g.drawLine(c.x - r, c.y + r, c.x + r, c.y - r, 1.6f);
            }
        }

        if (layout.showHint)
        {
            g.setFont(klangfont::filmLabelMediumFont(10.4f));
            g.setColour(multiMutedColour);
            g.drawText("DRAG = DEPTH  |  ALT = BASE VALUE  |  SHIFT = FINE  |  DOUBLE-CLICK = RESET",
                       juce::Rectangle<float>(
                           doneRect().getX() - 12.0f - layout.hintWidth, 3.0f,
                           layout.hintWidth, 19.0f),
                       juce::Justification::centredRight, false);
        }

        const auto done = doneRect();
        g.setColour(multiAmberColour);
        g.fillRect(done);
        g.setColour(multiDarkColour);
        g.setFont(klangfont::filmNumeralFont(11.4f, true));
        g.drawText("DONE", done, juce::Justification::centred, false);

        g.restoreState();
    }

    void mouseMove(const juce::MouseEvent& e) override
    {
        updateHover(e);
    }

    void mouseExit(const juce::MouseEvent&) override
    {
        setMouseCursor(juce::MouseCursor::NormalCursor);

        if (hoveredChip != -1)
        {
            hoveredChip = -1;
            repaint();
        }
    }

    void mouseDown(const juce::MouseEvent& e) override
    {
        if (editor.multiEditSlot < 0)
            return;

        const float sc = juce::jmax(0.01f, editor.contentScale());
        const juce::Point<float> p((float) e.x / sc, (float) e.y / sc);

        if (doneRect().contains(p))
        {
            editor.stopMultiEdit();
            return;
        }

        const auto layout = computeBarLayout();
        const bool rightClick = e.mods.isPopupMenu();

        for (const auto& chip : layout.chips)
        {
            const bool hit = rightClick ? chip.chip.contains(p)
                                        : chip.closeZone.contains(p);

            if (! hit)
                continue;

            editor.processor.removeMultiTargetAt(editor.multiEditSlot,
                                                 chip.targetIndex);
            hoveredChip = -1;
            editor.refreshMultiEditUI();
            return;
        }

        if (layout.showPager && layout.pagerPrev.contains(p))
        {
            chipPage = juce::jmax(0, layout.page - 1);
            hoveredChip = -1;
            repaint();
        }
        else if (layout.showPager && layout.pagerNext.contains(p))
        {
            chipPage = juce::jmin(layout.pageCount - 1, layout.page + 1);
            hoveredChip = -1;
            repaint();
        }
    }

    void mouseWheelMove(const juce::MouseEvent& e,
                        const juce::MouseWheelDetails& wheel) override
    {
        const auto layout = computeBarLayout();

        if (! layout.showPager)
            return;

        const float sc = juce::jmax(0.01f, editor.contentScale());
        const juce::Point<float> p((float) e.x / sc, (float) e.y / sc);

        if (p.x < 24.0f)
            return;

        if (wheel.deltaY > 0.0f)
            chipPage = juce::jmin(layout.pageCount - 1, layout.page + 1);
        else if (wheel.deltaY < 0.0f)
            chipPage = juce::jmax(0, layout.page - 1);

        hoveredChip = -1;
        repaint();
    }

    void updateHover(const juce::MouseEvent& e)
    {
        if (editor.multiEditSlot < 0)
            return;

        const float sc = juce::jmax(0.01f, editor.contentScale());
        const juce::Point<float> p((float) e.x / sc, (float) e.y / sc);
        int hover = -1;
        const auto layout = computeBarLayout();

        const bool pointer =
            doneRect().contains(p)
            || (layout.showPager
                && (layout.pagerPrev.contains(p)
                    || layout.pagerNext.contains(p)));
        setMouseCursor(pointer ? juce::MouseCursor::PointingHandCursor
                               : juce::MouseCursor::NormalCursor);

        for (const auto& chip : layout.chips)
            if (chip.chip.contains(p))
            {
                hover = chip.targetIndex;
                break;
            }

        if (hover != hoveredChip)
        {
            hoveredChip = hover;
            repaint();
        }
    }

private:
    static juce::Rectangle<float> doneRect()
    {
        // Right edge flush with the AMP panel / content right edge. The
        // visible gutter runs from the panel bottom (bar y = 1) to the top of
        // the 2.5 px amber frame (bar y = 22.5): 21.5 px. A 17 px button leaves
        // equal 2.25 px space above and below (top offset 3.25).
        return { 1298.0f, 3.25f, 66.0f, 17.0f };
    }

    juce::String chipLabelFor(
        const MacroSixAudioProcessor::MultiTarget& t) const
    {
        if (t.paramId.isNotEmpty())
        {
            juce::String name = t.paramId.toUpperCase();

            if (t.paramId == "kill")
                name = "KILL";
            else if (t.paramId == "autoGainComp")
                name = "COMP AUTO GAIN";
            else if (t.paramId == "autoGainTape")
                name = "TAPE AUTO GAIN";
            else if (t.paramId == "glideMode")
                name = "GLIDE";
            else if (auto* param =
                         editor.processor.apvts.getParameter(t.paramId))
            {
                const auto full = param->getName(28).toUpperCase();

                if (full.isNotEmpty())
                    name = full;
            }

            if (t.isTrigger)
                return name + " "
                       + juce::String(juce::roundToInt(t.amount)) + "%";

            return name + " "
                   + (t.amount > 0.0f ? "+" : (t.amount < 0.0f ? "-" : ""))
                   + juce::String(juce::roundToInt(std::abs(t.amount)));
        }

        const auto amountText =
            (t.amount > 0.0f ? "+" : (t.amount < 0.0f ? "-" : ""))
            + juce::String(juce::roundToInt(std::abs(t.amount)));
        return modDestShortLabel(t.dest) + " " + amountText;
    }

    MacroSixEditor& editor;
    int hoveredChip = -1;
    int chipPage = 0;
    int lastTargetCount = 0;
};

MacroSixEditor::MacroSixEditor(MacroSixAudioProcessor& p)
    : AudioProcessorEditor(&p), processor(p), fullscreenButton(*this)
{
    filmAnimationTimer.onTick = [this] { filmAnimationTick(); };
    setOpaque(true);
    ModelComboBox::globalHookOwner = this;
    ModelComboBox::globalPopupHook = [this](ModelComboBox& box)
    {
        showChoiceMenu(box);
    };
    // All buttons (header, LFO, voice hold) use the square look.
    setLookAndFeel(&editorLookAndFeel());
    setResizable(true, true);
    // Allow a compact window; the whole 1220 x 696 layout scales uniformly.
    setResizeLimits(900, 485, 3840, 2400);

    // Only proportional scaling makes sense: without this the host could make
    // the window wider or taller than the fixed content, leaving dead bands.
    if (auto* constrainer = getConstrainer())
        constrainer->setFixedAspectRatio((double)designtokens::editorWidth
                                         / (double)designtokens::editorHeight);
    setSize(designtokens::editorWidth, designtokens::editorHeight);

    // GUI style is global to the user, not part of the DAW project: load the
    // last global values before anything reads the value mode. KLANG is
    // Film-only; legacy theme palettes are not loaded.
    loadGuiState();
    loadControlTooltips();
    currentPresetDescription =
        processor.apvts.state.getProperty("description", "").toString().trim();
    currentPresetTags = klangtags::parse(
        processor.apvts.state.getProperty("tags", "").toString());

    numbersMode = juce::jlimit(
        0, 1, (int)processor.apvts.state.getProperty("numbersMode", 1));
    animationMode = juce::jlimit(
        0, 2, (int)processor.apvts.state.getProperty("animationMode", 2));
    tooltipsEnabled =
        (bool)processor.apvts.state.getProperty("tooltipsEnabled", true);

    addAndMakeVisible(content);
    content.setBounds(0, 0, designtokens::editorWidth, designtokens::editorHeight);

    content.onPaintOverChildren = [this](juce::Graphics& g)
    {
        // Film panels carry their final hero/side fill directly in the section
        // frames; no extra emphasis tint is layered on top. Only the 1-px
        // hairline under the 64 px title bar is drawn here.
        constexpr int lineY = klangtheme::film::layout::headerHeight;
        constexpr int margin = klangtheme::film::layout::edgeMargin;
        g.setColour(klangtheme::film::colour::sideHairline);
        g.fillRect((float) margin, (float) lineY,
                   (float) juce::jmax(0, content.getWidth() - 2 * margin),
                   1.0f);
    };

    hoverExplanationTips =
        std::make_unique<polyui::HoverExplanationTipController>(content);

    // Section frames sit behind the controls and define the TOS-style grid.


    titleLabel.setText("KLANG", juce::dontSendNotification);
    titleLabel.setFont(juce::Font(klangfont::options(designtokens::typography::display,
                                                    juce::Font::bold)));
    titleLabel.setColour(juce::Label::textColourId, accent);
    titleLabel.setJustificationType(juce::Justification::centredLeft);
    titleLabel.setInterceptsMouseClicks(false, false);
    // Film-only: the wordmark is not a theme switch.
    titleLabel.setShowTitleWaves(true);
    content.addAndMakeVisible(titleLabel);

    subtitleLabel.setText("MI INSPIRED POLYPHONIC SYNTHESIZER",
                          juce::dontSendNotification);
    subtitleLabel.setFont(klangfont::filmLabelMediumFont(
        klangtheme::film::typography::headerSubtitleScale, 0.12f));
    subtitleLabel.setColour(juce::Label::textColourId, dimText);
    subtitleLabel.setJustificationType(juce::Justification::centredLeft);
    subtitleLabel.setInterceptsMouseClicks(false, false);
    content.addAndMakeVisible(subtitleLabel);

    auto addChoice = [&](int column, const juce::String& id, const juce::String& name)
    {
        auto c = std::make_unique<MacroSixChoice>(processor.apvts, id, name);
        registerTooltipKey(*c, id);
        content.addAndMakeVisible(*c);
        columns[(size_t)column].push_back(c.get());
        controls.push_back(std::move(c));
    };

    addChoice(0, "shape", "Model");
    modelChoice = dynamic_cast<MacroSixChoice*>(columns[0][0]);

    if (modelChoice != nullptr)
    {
        modelChoice->setOnShowPopup([this] { showFilmModelList(); });
        modelChoice->setModelDescriptions(true);
        modelChoice->setModelPopupWidth(0.0f);
        modelChoice->setLabelVisible(false);
        modelChoice->setModelItemFactory(
            [](int index, float scale)
            {
                if (index < 0 || index >= modelcatalog::count)
                    return std::unique_ptr<juce::PopupMenu::CustomComponent>();

                return std::unique_ptr<juce::PopupMenu::CustomComponent>(
                    std::make_unique<ModelMenuItem<ModelInfo>>(
                        modelcatalog::at(index), scale, 90.0f));
            });
    }

    auto setupModelNav = [this](juce::TextButton& button, const juce::String& tip)
    {
        button.setTooltip(tip);
        button.setColour(juce::TextButton::buttonColourId, control);
        button.setColour(juce::TextButton::buttonOnColourId, roles::editorSelection());
        button.setColour(juce::TextButton::textColourOffId, accent);
        button.setColour(juce::TextButton::textColourOnId, text);
        button.setColour(juce::ComboBox::outlineColourId, outline);
        button.setLookAndFeel(&editorLookAndFeel());
        content.addAndMakeVisible(button);
    };

    setupModelNav(prevModelButton, "Previous model");
    setupModelNav(nextModelButton, "Next model");

    auto stepModel = [this](int delta)
    {
        if (auto* choice = dynamic_cast<juce::AudioParameterChoice*>(
                processor.apvts.getParameter("shape")))
        {
            const int current = juce::jlimit(0, modelcatalog::count - 1,
                                             choice->getIndex());
            const auto family = modelcatalog::familyOf(current);
            const auto& order = modelcatalog::displayOrder(family);
            const int count = (int) order.size();

            if (count <= 0)
                return;

            const auto it = std::find(order.begin(), order.end(), current);
            int position = it == order.end() ? 0 : (int) (it - order.begin());
            position = (position + delta % count + count) % count;

            choice->setValueNotifyingHost(choice->convertTo0to1(
                (float) order[(size_t) position]));
            reconcileOscTrimTracking();
        }
    };

    auto selectModelEdge = [this](bool last)
    {
        if (auto* choice = dynamic_cast<juce::AudioParameterChoice*>(
                processor.apvts.getParameter("shape")))
        {
            const int current = juce::jlimit(0, modelcatalog::count - 1,
                                             choice->getIndex());
            const auto family = modelcatalog::familyOf(current);
            const auto& order = modelcatalog::displayOrder(family);

            if (! order.empty())
            {
                choice->setValueNotifyingHost(choice->convertTo0to1(
                    (float) order[last ? order.size() - 1 : 0]));
                reconcileOscTrimTracking();
            }
        }
    };

    if (modelChoice != nullptr)
    {
        modelChoice->setKeyStepCallback(stepModel);
        modelChoice->setKeyEdgeCallback(selectModelEdge);
    }

    prevModelButton.onClick = [stepModel] { stepModel(-1); };
    nextModelButton.onClick = [stepModel] { stepModel(1); };


    // Harmonics/timbre/morph show their title and description above the
    // slider. The knob's own caption is hidden; instead the title above it
    // shows the value while dragging (when values are enabled).
    for (int i = 1; i < (int)columns[0].size(); ++i)
        if (auto* knob = dynamic_cast<MacroSixKnob*>(columns[0][(size_t)i]))
        {
            if (i == 3)
            {
                knob->setLabelVisible(false);
                knob->onDragText = [this](const juce::String& valueText)
                {
                    updateFilmSliderLabel(harmonicsTitle, "HARMONICS",
                                          valueText);
                };
            }
            else if (i == 4)
            {
                knob->setLabelVisible(false);
                knob->onDragText = [this](const juce::String& valueText)
                {
                    updateFilmSliderLabel(timbreTitle, "TIMBRE", valueText);
                };
            }
            else if (i == 5)
            {
                knob->setLabelVisible(false);
                knob->onDragText = [this](const juce::String& valueText)
                {
                    updateFilmSliderLabel(morphTitle, "MORPH", valueText);
                };
            }
        }


    auto subtypeChoice = std::make_unique<FilterSubtypeChoice>(processor.apvts);
    filterSubtypeControl = subtypeChoice.get();
    registerTooltipKey(*filterSubtypeControl, "filterSubtype");
    registerDynamicExplanationAnchor(
        filterSubtypeControl,
        [this]
        {
            const auto* filterValue =
                processor.apvts.getRawParameterValue("filterType");
            const int filterType = filterValue != nullptr
                                       ? juce::jlimit(0, 15,
                                                      (int) filterValue->load())
                                       : 0;

            const auto* subtypeValue = processor.apvts.getRawParameterValue(
                filterArtParameterId(filterType));
            const int subtype = subtypeValue != nullptr
                                    ? juce::jlimit(0, 15,
                                                   (int) subtypeValue->load())
                                    : 0;
            return filterArtTooltipText(filterType, subtype);
        },
        [this]
        {
            const int width = explanationSectionWidthFor(filterSubtypeControl);
            return width > 0 ? width : designtokens::columnWidth;
        },
        "filterSubtype");
    content.addAndMakeVisible(*subtypeChoice);
    controls.push_back(std::move(subtypeChoice));

    filterResponseGraph =
        std::make_unique<FilterResponseGraph>(processor);
    filterResponseGraph->setAnimationEnabled(
        (bool) processor.apvts.state.getProperty("filterAnim", false));
    filterResponseGraph->onAnimationToggled = [this](bool enabled)
    {
        processor.apvts.state.setProperty("filterAnim", enabled, nullptr);
        saveGuiState();
    };
    content.addAndMakeVisible(*filterResponseGraph);

    // Filter and envelopes are described by JSON (defaults when missing).
    filterSection = std::make_unique<UiSectionBuilder>(processor.apvts, content);
    filterSection->registerComponent("filterSubtype", filterSubtypeControl);
    filterSection->registerCustomLayout(
        "filterGraph",
        [this](juce::Rectangle<int> bounds, const UiNodeSpec&)
        {
            if (filterResponseGraph != nullptr)
                filterResponseGraph->setBounds(bounds);
        });
    filterSection->build(uiSectionFile("filter.json"), "filter", defaultFilterSection());

    if (auto* choice = dynamic_cast<MacroSixChoice*>(
            filterSection->getControlForParameter("filterType")))
    {
        filterTypeChoice = choice;
        choice->setOnShowPopup([this] { showFilterMenu(); });
        choice->setStepCallback([this] (int delta) { stepFilterType(delta); });
        choice->setKeyEdgeCallback([this] (bool last)
        {
            selectFilterTypeEdge(last);
        });
        registerDynamicExplanationAnchor(
            filterTypeChoice,
            [this]
            {
                const auto* value =
                    processor.apvts.getRawParameterValue("filterType");
                const int filterType = value != nullptr
                                           ? juce::jlimit(0, 15, (int) value->load())
                                           : 0;
                return filterTypeTooltipText(filterType);
            },
            [this]
            {
                const int width = explanationSectionWidthFor(filterTypeChoice);
                return width > 0 ? width : designtokens::columnWidth;
            },
            "filterType");
    }

    auto setupEnvSection = [this](std::unique_ptr<UiSectionBuilder>& builder,
                                  std::unique_ptr<EnvelopeGraph>& graph,
                                  int displayIndex,
                                  const juce::String& fileName,
                                  const juce::String& sectionId,
                                  const juce::String& prefix,
                                  const juce::String& modeParam,
                                  const UiSectionSpec& fallback)
    {
        graph = std::make_unique<EnvelopeGraph>(
            processor.apvts, processor.getEnvelopeDisplayState(), displayIndex,
            prefix, modeParam);
        const char* animKey =
            displayIndex == klangenv::kFilterEnvelope ? "filterEnvAnim"
            : displayIndex == klangenv::kAuxEnvelope ? "auxEnvAnim"
                                                     : "ampEnvAnim";
        graph->setAnimationEnabled(
            (bool) processor.apvts.state.getProperty(animKey, false));
        graph->onAnimationToggled = [this, animKey](bool enabled)
        {
            processor.apvts.state.setProperty(animKey, enabled, nullptr);
            saveGuiState();
        };
        content.addAndMakeVisible(*graph);
        builder = std::make_unique<UiSectionBuilder>(processor.apvts, content);
        builder->registerCustomLayout(
            "envelopeGraph",
            [raw = graph.get()](juce::Rectangle<int> bounds, const UiNodeSpec&)
            {
                if (raw != nullptr)
                    raw->setBounds(bounds);
            });
        builder->build(uiSectionFile(fileName), sectionId, fallback);
    };

    setupEnvSection(filterEnvSection, filterEnvGraph,
                    klangenv::kFilterEnvelope, "filterEnv.json", "filterEnv",
                    "filter", "envMode", defaultFilterEnvSection());
    setupEnvSection(auxEnvSection, auxEnvGraph, klangenv::kAuxEnvelope,
                    "auxEnv.json", "auxEnv", "aux", "auxEnvMode",
                    defaultAuxEnvSection());
    setupEnvSection(ampEnvSection, ampEnvGraph, klangenv::kAmpEnvelope,
                    "ampEnv.json", "ampEnv", "amp", "ampEnvMode",
                    defaultAmpEnvSection(304));

    // AMP ENV / SEQ: the title switches the panel, the sequencer hides behind it.
    ampEnvTitleSwitch.setTitles("AMP ENVELOPE", "SEQUENCER");
    ampEnvTitleSwitch.setFilmDropdownMode(true);
    ampEnvTitleSwitch.onSelect = [this](int index) { setSeqPanelMode(index, true); };
    content.addAndMakeVisible(ampEnvTitleSwitch);

    if (auto* sourceChoice = dynamic_cast<juce::AudioParameterChoice*>(
            processor.apvts.getParameter("mod1Source")))
        seqNoteSourceChoice = sourceChoice->choices.indexOf("Seq/SEQ T");

    if (auto* destChoice = dynamic_cast<juce::AudioParameterChoice*>(
            processor.apvts.getParameter("mod1Dest")))
    {
        seqNoteDestNotesChoice = destChoice->choices.indexOf("Seq/Notes");
        seqNoteDestPitchChoice = destChoice->choices.indexOf("Seq/Pitch");
    }

    for (int i = 0; i < 5; ++i)
    {
        seqFaders[(size_t)i] = std::make_unique<MacroSixKnob>(
            processor.apvts, "seqStep" + juce::String(i + 1), "",
            MacroSixKnobStyle::Vertical);
        registerTooltipKey(*seqFaders[(size_t)i],
                           "seqStep" + juce::String(i + 1));
        seqFaders[(size_t)i]->setLabelVisible(false);
        seqFaders[(size_t)i]->setValueTextProvider(
            [this](double value, const juce::String& defaultText)
            {
                return formatSeqStepValue((float) value, defaultText);
            });
        seqFaders[(size_t)i]->onDragText = [this](const juce::String& valueText)
        {
            // While a step is adjusted the running light becomes a value
            // readout under the five faders.
            if (seqLight != nullptr)
                seqLight->setShowValues(valueText.isNotEmpty());
        };
        content.addAndMakeVisible(*seqFaders[(size_t)i]);
    }

    seqStrip = std::make_unique<SeqFaderStrip>();
    seqStrip->onPaintValue = [this](int step, float value)
    {
        if (auto* param = processor.apvts.getParameter(
                "seqStep" + juce::String(step + 1)))
            param->setValueNotifyingHost(value);

        if (seqLight != nullptr)
            seqLight->repaint();
    };
    seqStrip->onEditingChanged = [this](bool editing)
    {
        if (seqLight != nullptr)
        {
            const bool show =
                editing
                && (numbersMode == 1
                    || juce::ModifierKeys::getCurrentModifiers().isShiftDown());
            seqLight->setShowValues(show);
        }
    };
    content.addAndMakeVisible(*seqStrip);

    seqLight = std::make_unique<SeqStepLight>(
        [this] { return processor.getSeqStep(); });
    seqLight->valueTextForStep = [this](int step)
    {
        if (step >= 0 && step < (int) seqFaders.size()
            && seqFaders[(size_t) step] != nullptr)
            return seqFaders[(size_t) step]->getValueText();

        return juce::String();
    };
    seqLight->isStepEnabled = [this](int step)
    {
        if (auto* param = processor.apvts.getRawParameterValue(
                "seqStepOn" + juce::String(step + 1)))
            return param->load() > 0.5f;

        return true;
    };
    seqLight->onStepClicked = [this](int step)
    {
        if (auto* param = processor.apvts.getParameter(
                "seqStepOn" + juce::String(step + 1)))
            param->setValueNotifyingHost(param->getValue() > 0.5f ? 0.0f : 1.0f);

        if (seqLight != nullptr)
            seqLight->repaint();
    };
    content.addAndMakeVisible(*seqLight);

    seqRangeKnob = std::make_unique<MacroSixKnob>(
        processor.apvts, "seqRange", "Range", MacroSixKnobStyle::Rotary);
    seqRateKnob = std::make_unique<MacroSixKnob>(
        processor.apvts, "seqRate", "Rate", MacroSixKnobStyle::Rotary);
    seqDivisionKnob = std::make_unique<MacroSixKnob>(
        processor.apvts, "seqDivision", "Rate", MacroSixKnobStyle::Rotary);
    registerTooltipKey(*seqRangeKnob, "seqRange");
    registerTooltipKey(*seqRateKnob, "seqRate");
    registerTooltipKey(*seqDivisionKnob, "seqDivision");
    seqDivisionKnob->setValueLabels(juce::StringArray{
        "128/1", "64/1", "32/1", "16/1", "8/1", "4/1", "2/1", "1/1",
        "1/2", "1/4", "1/8", "1/16", "1/32", "1/64", "1/128"});
    seqDivisionKnob->setVisible(false);
    content.addAndMakeVisible(*seqRangeKnob);
    content.addAndMakeVisible(*seqRateKnob);
    content.addAndMakeVisible(*seqDivisionKnob);

    seqSyncButton.setTooltip("Start and stop the sequencer with the host transport");
    registerTooltipKey(seqSyncButton, "seqSync");
    registerTooltipKey(*seqStrip, "seqSteps");
    registerTooltipKey(*seqLight, "seqSteps");
    seqSyncButton.setClickingTogglesState(true);
    content.addAndMakeVisible(seqSyncButton);
    seqSyncAttachment =
        std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
            processor.apvts, "seqSync", seqSyncButton);

    seqNotesButton.setTooltip(
        "Play the sequencer steps as notes; MIDI keys set the root pitch");
    registerTooltipKey(seqNotesButton, "seqNotesMode");
    seqNotesButton.setClickingTogglesState(true);
    content.addAndMakeVisible(seqNotesButton);
    seqNotesAttachment =
        std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
            processor.apvts, "seqNotesMode", seqNotesButton);

    // Right side of the SEQUENCER title: arpeggio step presets. The control is
    // a macro over the five step faders and Range; it has no host parameter of
    // its own, the matching pattern (or CUSTOM) is derived from the live step
    // values.
    seqPatternCombo.setLookAndFeel(&editorLookAndFeel());
    seqPatternCombo.getProperties().set("filmTitleValue", true);
    seqPatternCombo.addItem("Custom", 1);
    for (int i = 0; i < (int) seqPatternPresets().size(); ++i)
        seqPatternCombo.addItem(juce::String(seqPatternPresets()[(size_t) i].name),
                                i + 2);
    seqPatternCombo.setSelectedId(1, juce::dontSendNotification);
    seqPatternCombo.setTitle("Sequencer pattern");
    seqPatternCombo.setDescription("Arpeggio step preset");
    registerTooltipKey(seqPatternCombo, "seqPattern");
    seqPatternCombo.onShowPopup = [this] { showSeqPatternMenu(); };
    seqPatternCombo.onStepByKey = [this](int delta) { stepSeqPattern(delta); };
    seqPatternCombo.onSelectEdgeByKey = [this](bool last)
    {
        const int count = (int) seqPatternPresets().size();
        if (count > 0)
            applySeqPattern(last ? count - 1 : 0);
    };
    seqPatternCombo.onChange = [this]
    {
        const int id = seqPatternCombo.getSelectedId();
        if (id >= 2)
            applySeqPattern(id - 2);
    };
    content.addAndMakeVisible(seqPatternCombo);

    setSeqPanelMode(
        (int)processor.apvts.state.getProperty("seqPanel", 0), false);
    revealSequencerIfNoteModeActive();
    syncSeqPatternSelection();


    ampSection = std::make_unique<UiSectionBuilder>(processor.apvts, content);
    ampSection->registerNodeLayout(
        "ampRow",
        [](juce::Rectangle<int> r, const UiNodeSpec&,
           const std::vector<juce::Component*>& comps)
        {
            // comps follow node.parameters:
            // velocityToAmp, lfoToAmp, ampVolume.
            if (comps.size() >= 3)
            {
                // Film prototype: 36 px small knobs stacked left,
                // 48 px Volume on the right, evenly distributed over the
                // section height (measured from the prototype canvas).
                comps[0]->setBounds(r.getX() + 12, r.getY() - 13, 80, 70);
                comps[1]->setBounds(r.getX() + 12, r.getY() + 57, 80, 70);
                // The wider volume cell leaves room for the thicker,
                // farther-out Film saturation ring around the knob.
                comps[2]->setBounds(r.getX() + 129, r.getY() + 17, 80, 84);
            }
        });
    ampSection->build(uiSectionFile("amp.json"), "amp", defaultAmpSection(130));

    // The two modulation depths sit stacked beside the Volume knob and use
    // the 28 px button-height diameter; Volume keeps the standard 44 px body.
    if (auto* velocityKnob = dynamic_cast<MacroSixKnob*>(
            ampSection->getControlForParameter("velocityToAmp")))
    {
        velocityKnob->setStandardRotaryDiameter(28.0f);
        velocityKnob->setFilmStandardRotaryDiameter(36.0f);
    }
    if (auto* lfoAmpKnob = dynamic_cast<MacroSixKnob*>(
            ampSection->getControlForParameter("lfoToAmp")))
    {
        lfoAmpKnob->setStandardRotaryDiameter(28.0f);
        lfoAmpKnob->setFilmStandardRotaryDiameter(36.0f);
    }

    // The main-page amp volume knob carries the subtle grey highlight.
    if (auto* ampKnob = dynamic_cast<MacroSixKnob*>(
            ampSection->getControlForParameter("ampVolume")))
    {
        ampKnob->setHighlighted(true);
        ampKnob->setFilmStandardRotaryDiameter(48.0f);
        ampVolumeKnob = ampKnob;
    }

    // SAT switch directly above the Volume knob: toggles saturation on the
    // per-voice amp (ring on the knob). Default on.
    ampSatButton.setClickingTogglesState(true);
    ampSatButton.setTitle("Amp saturation");
    ampSatButton.setDescription(
        "Turns the soft saturation on the voice amp above unity.");
    ampSatButton.getProperties().set("tooltipKey", "ampSat");
    content.addAndMakeVisible(ampSatButton);

    if (auto* ampSatParam = dynamic_cast<juce::AudioParameterBool*>(
            processor.apvts.getParameter("ampSat")))
    {
        ampSatButton.setToggleState(ampSatParam->get(),
                                    juce::dontSendNotification);
        ampSatButton.onClick = [this]
        {
            if (auto* param = processor.apvts.getParameter("ampSat"))
                param->setValueNotifyingHost(
                    ampSatButton.getToggleState() ? 1.0f : 0.0f);
        };
        ampSatAttachment = std::make_unique<juce::ParameterAttachment>(
            *ampSatParam,
            [this](float newValue)
            {
                const bool on = newValue > 0.5f;
                ampSatButton.setToggleState(on, juce::dontSendNotification);

                if (auto* knob = dynamic_cast<MacroSixKnob*>(
                        ampSection != nullptr
                            ? ampSection->getControlForParameter("ampVolume")
                            : nullptr))
                    knob->setSaturationRing(on);
            },
            nullptr);
        ampSatAttachment->sendInitialUpdate();
    }

    lfoSection = std::make_unique<UiSectionBuilder>(processor.apvts, content);
    lfoSection->registerComponent("lfoFreeButton", &lfoFreeButton);
    lfoSection->registerComponent("lfoModeButton", &lfoModeButton);
    lfoSection->registerComponent("lfoSyncButton", &lfoSyncButton);
    lfoSection->registerComponent("lfoOneShotButton", &lfoOneShotButton);
    lfoSection->build(uiSectionFile("lfo.json"), "lfo", defaultLfoSection(260, 12));

    lfo2Section = std::make_unique<UiSectionBuilder>(processor.apvts, content);
    lfo2Section->registerComponent("lfo2FreeButton", &lfo2FreeButton);
    lfo2Section->registerComponent("lfo2ModeButton", &lfo2ModeButton);
    lfo2Section->registerComponent("lfo2SyncButton", &lfo2SyncButton);
    lfo2Section->registerComponent("lfo2OneShotButton", &lfo2OneShotButton);
    lfo2Section->build(uiSectionFile("lfo2.json"), "lfo2", defaultLfo2Section(260, 12));

    lfo3Section = std::make_unique<UiSectionBuilder>(processor.apvts, content);
    lfo3Section->registerComponent("lfo3FreeButton", &lfo3FreeButton);
    lfo3Section->registerComponent("lfo3ModeButton", &lfo3ModeButton);
    lfo3Section->registerComponent("lfo3SyncButton", &lfo3SyncButton);
    lfo3Section->registerComponent("lfo3OneShotButton", &lfo3OneShotButton);
    lfo3Section->build(uiSectionFile("lfo3.json"), "lfo3", defaultLfo3Section(260, 12));

    // LFO shape dropdowns get the same < / > step buttons as the oscillator
    // model row so shapes can be cycled without opening the menu.
    auto setupLfoShapeSteps = [this](UiSectionBuilder* section,
                                     const juce::String& paramId)
    {
        auto* choice = dynamic_cast<MacroSixChoice*>(
            section != nullptr ? section->getControlForParameter(paramId)
                               : nullptr);

        if (choice == nullptr)
            return;

        choice->setStepCallback([choice](int delta)
        {
            // Step in the alphabetically sorted dropdown order, not in the
            // raw parameter index order.
            choice->stepDisplayedItem(delta);
        });
    };
    setupLfoShapeSteps(lfoSection.get(), "lfoShape");
    setupLfoShapeSteps(lfo2Section.get(), "lfo2Shape");
    setupLfoShapeSteps(lfo3Section.get(), "lfo3Shape");
    // Env-mode dropdowns get the same prev/next step buttons.
    setupLfoShapeSteps(filterEnvSection.get(), "envMode");
    setupLfoShapeSteps(auxEnvSection.get(), "auxEnvMode");
    setupLfoShapeSteps(ampEnvSection.get(), "ampEnvMode");

    // ---- MACRO OSC: family-parameterised body ----
    macroOscSection = std::make_unique<UiSectionBuilder>(processor.apvts, content);
    macroOscSection->resolveText = [this](const juce::String& source)
    {
        return modelTextFor(source);
    };
    macroOscSection->registerCustomLayout("macroOscBody",
                                          [this](juce::Rectangle<int> r, const UiNodeSpec&)
                                          { layoutMacroOscBody(r); });

    UiSectionSpec macroSpec;
    macroSpec.id = "macroOsc";
    macroSpec.title = ""; // the title switch occupies the title line
    macroSpec.height = 436;
    macroSpec.contentTop = designtokens::contentTop;
    {
        UiNodeSpec n;
        n.type = "custom";
        n.componentId = "macroOscBody";
        n.height = 436 - designtokens::contentTop;
        macroSpec.children.push_back(n);
    }

    macroOscSection->build(uiSectionFile("macroOsc.json"), "macroOsc", macroSpec);

    macroOscTitleSwitch.setTitles("BRAIDS OSC", "PLAITS OSC");
    macroOscTitleSwitch.setFilmDropdownMode(true);
    macroOscTitleSwitch.setActiveIndex(0);
    macroOscTitleSwitch.onSelect = [this](int index)
    {
        selectFamily(index == 0 ? OscFamily::Braids : OscFamily::Plaits);
    };
    content.addAndMakeVisible(macroOscTitleSwitch);

    modelDescriptionLabel.setJustificationType(juce::Justification::topLeft);
    modelDescriptionLabel.setFont(juce::Font(klangfont::options(designtokens::typography::description)));
    // Two lines are always reserved, but the text may use both when needed.
    // No horizontal squeezing; it wraps at word boundaries instead.
    modelDescriptionLabel.setMinimumHorizontalScale(1.0f);
    modelDescriptionLabel.setBorderSize(juce::BorderSize<int>(0));
    modelDescriptionLabel.setColour(juce::Label::textColourId, dimText);
    modelDescriptionLabel.setInterceptsMouseClicks(false, false);
    content.addAndMakeVisible(modelDescriptionLabel);

    {
        static const char* ids[4] = { "harmonics", "timbre", "color", "morph" };

        for (int i = 0; i < 4; ++i)
        {
            macroKnobs[(size_t) i] = std::make_unique<MacroSixKnob>(
                processor.apvts, ids[i], "", MacroSixKnobStyle::Horizontal);
            registerTooltipKey(*macroKnobs[(size_t) i], ids[i]);
            macroKnobs[(size_t) i]->setLabelVisible(false);
            macroKnobs[(size_t) i]->setFullWidthTrack(true);
            content.addAndMakeVisible(*macroKnobs[(size_t) i]);
        }
    }

    for (int slot = 0; slot < 3; ++slot)
    {
        auto& title = macroSlotTitle[(size_t) slot];
        title.setFont(juce::Font(klangfont::options(designtokens::typography::heading, juce::Font::bold)));
        title.setColour(juce::Label::textColourId, accent);
        title.setJustificationType(juce::Justification::centredLeft);
        title.setInterceptsMouseClicks(false, false);
        content.addAndMakeVisible(title);

        auto& description = macroSlotDescription[(size_t) slot];
        description.setFont(juce::Font(klangfont::options(designtokens::typography::description)));
        description.setColour(juce::Label::textColourId, dimText);
        description.setJustificationType(juce::Justification::centredLeft);
        description.setInterceptsMouseClicks(false, false);
        content.addAndMakeVisible(description);
    }

    noiseKnob = std::make_unique<MacroSixKnob>(
        processor.apvts, "noiseLevel", "",
        MacroSixKnobStyle::Horizontal);
    noiseKnob->setLabelVisible(false);
    noiseKnob->setFullWidthTrack(true);
    noiseKnob->onDragText = [this](const juce::String& valueText)
    {
        // The choice dropdown occupies this title slot; the label only
        // overlays it while the level slider is being dragged. The value
        // sits behind the dropdown text when it fits, otherwise it replaces
        // the dropdown text at the same position.
        juce::String title;

        if (auto* choice = dynamic_cast<juce::AudioParameterChoice*>(
                processor.apvts.getParameter("noiseColor")))
            title = choice->getCurrentChoiceName().toUpperCase();

        filmNoiseLevelLabel.setVisible(valueText.isNotEmpty());
        updateFilmSliderLabel(filmNoiseLevelLabel, title, valueText);
        filmNoiseLevelLabel.setVisible(valueText.isNotEmpty());
        // Like the macro titles: inline behind the dropdown text when it
        // fits in its half, otherwise the centred value replaces the
        // dropdown. The dropdown itself stays hidden while dragging so its
        // text cannot show through doubled under the overlay.
        if (noiseColorChoice != nullptr)
            noiseColorChoice->setVisible(valueText.isEmpty());
        filmNoiseLevelLabel.toFront(false);
    };
    content.addAndMakeVisible(*noiseKnob);

    auxOscKnob = std::make_unique<MacroSixKnob>(
        processor.apvts, "auxOscLevel", "",
        MacroSixKnobStyle::Horizontal);
    auxOscKnob->setLabelVisible(false);
    auxOscKnob->setFullWidthTrack(true);
    auxOscKnob->onDragText = [this](const juce::String& valueText)
    {
        // Film Plaits aux row: at rest the label names what this model's aux
        // slider does; while dragging the value follows the shared
        // horizontal-slider value rule (inline next to the label, else
        // centred over the slider).
        const char* auxText =
            modelcatalog::auxOscDescription(currentModelIndex());
        updateFilmSliderLabel(
            noiseOscDescription,
            auxText != nullptr
                ? juce::String(auxText).toUpperCase()
                : juce::String("AUX OSCILLATOR"),
            valueText);
    };
    auxOscKnob->setVisible(false);
    content.addAndMakeVisible(*auxOscKnob);

    oscTrimSlider = std::make_unique<MacroSixKnob>(
        processor.apvts, "oscTrim", "", MacroSixKnobStyle::Horizontal);
    oscTrimSlider->setLabelVisible(false);
    oscTrimSlider->setFullWidthTrack(true);
    oscTrimSlider->onDragText = [this](const juce::String& valueText)
    {
        const int model = currentModelIndex();
        const bool auxAvailable = modelcatalog::hasAuxOscillator(model);

        if (auxAvailable)
        {
            noiseTitleSwitch.setPrimaryTextOverride({});
            noiseTitleSwitch.setSecondaryTextOverride({});
            noiseTitleSwitch.setTertiaryTextOverride(valueText);
        }
        else
        {
            noiseTitleSwitch.setPrimaryTextOverride({});
            noiseTitleSwitch.setSecondaryTextOverride(valueText);
            noiseTitleSwitch.setTertiaryTextOverride({});
        }
    };
    oscTrimSlider->onUserValueChange = [this](double, double newValue)
    {
        if (applyingModelTrim)
            return;

        // A local slider gesture is remembered for the current model until
        // the user switches away and comes back (or a preset/state load
        // replaces it).
        const int model = currentModelIndex();
        modelTrimMemory[(size_t) model] = (float) newValue;
        oscTrimTrackedModel = model;
        oscTrimTrackedValue = (float) newValue;
    };
    registerTooltipKey(*oscTrimSlider, "oscTrim");
    oscTrimSlider->setVisible(false);
    content.addAndMakeVisible(*oscTrimSlider);

    noiseTitleSwitch.setTitles("AUX OSC", "NOISE", "TRIM");
    noiseTitleSwitch.setActiveIndex(0);
    noiseTitleSwitch.onSelect = [this](int index)
    {
        const int model = currentModelIndex();
        const bool auxAvailable = modelcatalog::hasAuxOscillator(model);
        NoiseSliderView view = NoiseSliderView::Noise;

        if (auxAvailable)
            view = index == 0 ? NoiseSliderView::AuxOsc
                   : index == 1 ? NoiseSliderView::Noise
                                : NoiseSliderView::Trim;
        else
            view = index == 0 ? NoiseSliderView::Noise
                              : NoiseSliderView::Trim;

        setNoiseSliderView(view, true);
    };
    content.addAndMakeVisible(noiseTitleSwitch);

    noiseOscDescription.setFont(juce::Font(
        klangfont::options(designtokens::typography::small)));
    noiseOscDescription.setColour(juce::Label::textColourId, dimText);
    noiseOscDescription.setJustificationType(juce::Justification::centredLeft);
    noiseOscDescription.setInterceptsMouseClicks(false, false);
    content.addAndMakeVisible(noiseOscDescription);

    noiseTiltKnob = std::make_unique<MacroSixKnob>(
        processor.apvts, "noiseTilt", "", MacroSixKnobStyle::Rotary);
    noiseTiltKnob->setLabelVisible(false);
    // Value readout appears centred underneath the knob while adjusting, like
    // the other rotary controls (no title override needed).
    noiseTiltKnob->setValueBelow(true);
    content.addAndMakeVisible(*noiseTiltKnob);

    // Film OSC: TRIM as the fourth tuning-row rotary (same parameter and
    // per-model memory tracking as the V05 horizontal trim slider).
    filmTrimKnob = std::make_unique<MacroSixKnob>(
        processor.apvts, "oscTrim", "Trim", MacroSixKnobStyle::Rotary);
    registerTooltipKey(*filmTrimKnob, "oscTrim");
    filmTrimKnob->setCentreValueVisible(false);
    filmTrimKnob->onUserValueChange = [this](double, double newValue)
    {
        if (applyingModelTrim)
            return;

        const int model = currentModelIndex();
        modelTrimMemory[(size_t) model] = (float) newValue;
        oscTrimTrackedModel = model;
        oscTrimTrackedValue = (float) newValue;
    };
    filmTrimKnob->setVisible(false);
    content.addAndMakeVisible(*filmTrimKnob);

    // Film OSC: NOISE FILTER as a horizontal slider (half width) next to
    // NOISE LEVEL; the V05 rotary stays for the other themes.
    noiseTiltSlider = std::make_unique<MacroSixKnob>(
        processor.apvts, "noiseTilt", "", MacroSixKnobStyle::Horizontal);
    registerTooltipKey(*noiseTiltSlider, "noiseTilt");
    noiseTiltSlider->setLabelVisible(false);
    noiseTiltSlider->setFullWidthTrack(true);
    noiseTiltSlider->onDragText = [this](const juce::String& valueText)
    {
        // Like the level: value behind the dropdown text (here the filter
        // shape) when it fits, otherwise replacing it. The filter value is
        // shown as a frequency (the stored 0.5..1.0 range is the upper half
        // of the 30 Hz..20 kHz logarithmic table).
        juce::String title;

        if (auto* choice = dynamic_cast<juce::AudioParameterChoice*>(
                processor.apvts.getParameter("noiseFilterMode")))
            title = choice->getCurrentChoiceName().toUpperCase();

        juce::String hzText;

        if (valueText.isNotEmpty())
        {
            const float stored = juce::jlimit(
                0.5f, 1.0f,
                processor.apvts.getRawParameterValue("noiseTilt")->load());
            const float hz = 30.0f * std::pow(20000.0f / 30.0f, stored);
            hzText = polyparam::formatFrequency(hz);
        }

        filmNoiseFilterLabel.setVisible(valueText.isNotEmpty());
        updateFilmSliderLabel(filmNoiseFilterLabel, title, hzText);
        filmNoiseFilterLabel.setVisible(valueText.isNotEmpty());
        if (noiseFilterModeChoice != nullptr)
            noiseFilterModeChoice->setVisible(valueText.isEmpty());
        filmNoiseFilterLabel.toFront(false);
    };
    noiseTiltSlider->setVisible(false);
    content.addAndMakeVisible(*noiseTiltSlider);

    // The noise colour and filter-shape choices sit in the title row above
    // the sliders (in place of the NOISE LEVEL / NOISE FILTER captions), in
    // the same semi-bold title style with an underline. With three entries
    // each they cycle on click instead of opening a list.
    noiseColorChoice = std::make_unique<MacroSixChoice>(
        processor.apvts, "noiseColor", "Noise Color");
    registerTooltipKey(*noiseColorChoice, "noiseColor");
    noiseColorChoice->setLabelVisible(false);
    noiseColorChoice->setCompact(true);
    noiseColorChoice->setVisible(false);
    content.addAndMakeVisible(*noiseColorChoice);

    noiseFilterModeChoice = std::make_unique<MacroSixChoice>(
        processor.apvts, "noiseFilterMode", "Noise Filter Mode");
    registerTooltipKey(*noiseFilterModeChoice, "noiseFilterMode");
    noiseFilterModeChoice->setLabelVisible(false);
    noiseFilterModeChoice->setCompact(true);
    noiseFilterModeChoice->setVisible(false);
    content.addAndMakeVisible(*noiseFilterModeChoice);

    for (auto* noiseLabel : { &filmNoiseLevelLabel, &filmNoiseFilterLabel })
    {
        noiseLabel->setFont(juce::Font(klangfont::options(
            designtokens::typography::heading, juce::Font::bold)));
        noiseLabel->setColour(juce::Label::textColourId, accent);
        noiseLabel->setJustificationType(juce::Justification::centredLeft);
        noiseLabel->setInterceptsMouseClicks(false, false);
        noiseLabel->setVisible(false);
        content.addAndMakeVisible(*noiseLabel);
    }
    filmNoiseLevelLabel.setText("WHITE NOISE", juce::dontSendNotification);
    filmNoiseFilterLabel.setText("LP FILTER", juce::dontSendNotification);

    filmDivider.setInterceptsMouseClicks(false, false);
    filmDivider.setVisible(false);
    content.addAndMakeVisible(filmDivider);

    filmModelList = std::make_unique<FilmModelListOverlay>();
    filmModelList->onSelect = [this](int globalIndex)
    {
        if (auto* choice = dynamic_cast<juce::AudioParameterChoice*>(
                processor.apvts.getParameter("shape")))
        {
            choice->setValueNotifyingHost(
                choice->convertTo0to1((float) globalIndex));
            reconcileOscTrimTracking();
        }
    };
    filmModelList->onHaloChanged = [this](juce::Rectangle<int> designRect,
                                          juce::Rectangle<int> designRect2,
                                          bool open)
    {
        setFilmHaloTarget(designRect, designRect2, open);
    };
    content.addAndMakeVisible(*filmModelList);
    filmModelList->setVisible(false);
    content.addMouseListener(&filmHoverListener, true);

    // Caption for the noise filter rotary, in the same green caption style as
    // the macro slot titles. Drawn as its own label so the knob keeps its
    // 28 px footprint and the label can sit above it.
    noiseTiltCaption.setText("FILTER", juce::dontSendNotification);
    noiseTiltCaption.setFont(juce::Font(klangfont::options(designtokens::typography::heading, juce::Font::bold)));
    noiseTiltCaption.setColour(juce::Label::textColourId, accent);
    noiseTiltCaption.setJustificationType(juce::Justification::centredRight);
    noiseTiltCaption.setInterceptsMouseClicks(false, false);
    content.addAndMakeVisible(noiseTiltCaption);

    noiseTiltValue.setFont(juce::Font(klangfont::options(designtokens::typography::small)));
    noiseTiltValue.setColour(juce::Label::textColourId, text);
    noiseTiltValue.setJustificationType(juce::Justification::centred);
    noiseTiltValue.setInterceptsMouseClicks(false, false);
    noiseTiltValue.setVisible(false);
    content.addAndMakeVisible(noiseTiltValue);

    macroTuningLabel.setText("TUNING", juce::dontSendNotification);
    macroTuningLabel.setFont(juce::Font(klangfont::options(designtokens::typography::heading, juce::Font::bold)));
    macroTuningLabel.setColour(juce::Label::textColourId, accent);
    macroTuningLabel.setJustificationType(juce::Justification::centredLeft);
    macroTuningLabel.setInterceptsMouseClicks(false, false);
    content.addAndMakeVisible(macroTuningLabel);

    tuningKnob = std::make_unique<MacroSixKnob>(
        processor.apvts, "tuning", "Coarse", MacroSixKnobStyle::Rotary);
    registerTooltipKey(*tuningKnob, "tuning");
    content.addAndMakeVisible(*tuningKnob);

    fineTuningKnob = std::make_unique<MacroSixKnob>(
        processor.apvts, "fineTuning", "Fine", MacroSixKnobStyle::Rotary);
    registerTooltipKey(*fineTuningKnob, "fineTuning");
    content.addAndMakeVisible(*fineTuningKnob);

    bendRangeKnob = std::make_unique<MacroSixKnob>(
        processor.apvts, "bendRange", "Bend Range", MacroSixKnobStyle::Rotary);
    registerTooltipKey(*bendRangeKnob, "bendRange");
    content.addAndMakeVisible(*bendRangeKnob);

    modMatrixSection = std::make_unique<UiSectionBuilder>(processor.apvts, content);
    modMatrixSection->registerCustomLayout("modMatrix",
                                           [this](juce::Rectangle<int> r,
                                                  const UiNodeSpec& node)
                                           { layoutModMatrixSection(r, node); });
    modMatrixSection->build(uiSectionFile("modMatrix.json"), "modMatrix",
                            defaultModMatrixSection());

    scopeSection = std::make_unique<UiSectionBuilder>(processor.apvts, content);
    scopeSection->registerCustomLayout("scope",
                                       [this](juce::Rectangle<int>,
                                              const UiNodeSpec&)
                                       {
                                           if (scopeSection == nullptr)
                                               return;

                                           // Film SCOPE: header row at panel
                                           // padding (title left, PRE|POST|LFO
                                           // segment right), display well edge
                                           // to edge below it.
                                           const auto frame =
                                               scopeSection->getFrameBounds();
                                           const int displayY = frame.getY() + 46;

                                           if (scope != nullptr)
                                               scope->setBounds(
                                                   frame.getX() + 16,
                                                   displayY,
                                                   frame.getWidth() - 32,
                                                   juce::jmax(
                                                       10,
                                                       frame.getHeight()
                                                           - 46 - 16));

                                           scopeTitleLabel.setBounds(
                                               frame.getX() + 16,
                                               frame.getY() + 16, 80, 20);
                                           scopeTitleLabel.setFont(
                                               klangfont::filmLabelFont(
                                                   klangtheme::film::typography::panelTitleScale,
                                                   true,
                                                   klangtheme::film::typography::trackingTitle));
                                           scopeTitleLabel.setColour(
                                               juce::Label::textColourId,
                                               klangtheme::film::colour::textPrimary);
                                           scopeTitleLabel.setVisible(true);

                                           const int segW = 132;
                                           const int segH = 22;
                                           const int segX =
                                               frame.getRight() - 16 - segW;
                                           const int segY = frame.getY() + 15;
                                           const int cellW = segW / 3;

                                           scopePreButton.setBounds(
                                               segX, segY, cellW, segH);
                                           scopePostButton.setBounds(
                                               segX + cellW, segY, cellW, segH);
                                           scopeLfoButton.setBounds(
                                               segX + 2 * cellW, segY,
                                               segW - 2 * cellW, segH);
                                           scopePreButton.setVisible(true);
                                           scopePostButton.setVisible(true);
                                           scopeLfoButton.setVisible(true);
                                           syncScopePathButtons();
                                       });
    scopeSection->build(uiSectionFile("scope.json"), "scope", defaultScopeSection(162));
    scopeSection->setTitleLineRightInset(100);

    filterModsSection = std::make_unique<UiSectionBuilder>(processor.apvts, content);
    filterModsSection->build(uiSectionFile("filterMods.json"), "filterMods",
                             defaultFilterModsSection(314));

    const int initialFilterType =
        juce::jlimit(0, 15, (int)processor.apvts.getRawParameterValue("filterType")->load());
    filterSubtypeControl->setFilterType(initialFilterType);
    lastFilterType = initialFilterType;

    // Envelopes are built from ui/filterEnv.json and ui/ampEnv.json.


    // The voices section is built from ui/voices.json (falling back to the
    // built-in default), so text and spacing can change without recompiling.
    // Glide: two buttons and a time knob live inside the VOICES section.
    glideTimeKnob = std::make_unique<MacroSixKnob>(
        processor.apvts, "glideTime", "Time", MacroSixKnobStyle::Rotary);
    registerTooltipKey(*glideTimeKnob, "glideTime");
    glideButton.setTooltip("Enable glide");
    registerTooltipKey(glideButton, "glide");
    glideButton.setClickingTogglesState(true);
    glideAlwaysButton.setTooltip("Glide on every note, not only when notes overlap");
    registerTooltipKey(glideAlwaysButton, "glideAlways");
    glideAlwaysButton.setClickingTogglesState(true);
    content.addAndMakeVisible(glideButton);
    content.addAndMakeVisible(glideAlwaysButton);
    content.addAndMakeVisible(*glideTimeKnob);
    glideAttachment =
        std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
            processor.apvts, "glide", glideButton);
    glideAlwaysAttachment =
        std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
            processor.apvts, "glideAlways", glideAlwaysButton);

    voicesSection = std::make_unique<UiSectionBuilder>(processor.apvts, content);
    voicesSection->registerComponent("glideButton", &glideButton);
    voicesSection->registerComponent("glideAlwaysButton", &glideAlwaysButton);
    voicesSection->registerComponent("glideTimeKnob", glideTimeKnob.get());
    voicesSection->registerComponent("latchButton", &latchButton);
    voicesSection->registerComponent("killButton", &killButton);
    voicesSection->registerCustomLayout(
        "glideRow", [this](juce::Rectangle<int> r, const UiNodeSpec&)
        { layoutGlideRow(r); });
    voicesSection->build(voicesSectionFile(), "voices", defaultVoicesSection());

    // Multi-source models stack internal sources inside every synth voice, so
    // their effective unison count is unison x internal. Show that effective
    // value in the Unison readout instead of the raw synth-voice count.
    if (auto* unison = dynamic_cast<MacroSixKnob*>(
            voicesSection->getControlForParameter("unison")))
    {
        unison->setValueTextProvider(
            [this](double rawValue, const juce::String& fallback)
            {
                const int rawUnison =
                    juce::jlimit(1, 8, (int) std::lround(rawValue));
                const int currentModel = modelcatalog::clampIndex(
                    (int) processor.apvts.getRawParameterValue("shape")->load());
                const int sources =
                    modelcatalog::internalSourceCount(currentModel);

                if (sources <= 1)
                    return fallback;

                const int voiceLimit = juce::jlimit(
                    1, 32,
                    (int) processor.apvts.getRawParameterValue("voiceCount")
                        ->load());
                return juce::String(juce::jmin(rawUnison, voiceLimit) * sources);
            });
        unison->setCentreValueWhenNonZero(
            modelcatalog::internalSourceCount(modelcatalog::clampIndex(
                (int) processor.apvts.getRawParameterValue("shape")->load()))
            <= 1);
    }

    // Film VOICES layout: row captions, a three-way OFF/GLIDE/ALWAYS switch,
    // a horizontal glide-time slider and two hairline dividers. Hidden in
    // the other themes so the builder rows stay untouched there.
    {
        auto setupFilmLabel = [this](juce::Label& label,
                                     const juce::String& text)
        {
            label.setText(text, juce::dontSendNotification);
            label.setFont(klangfont::filmLabelMediumFont(
                klangtheme::film::typography::labelScale,
                klangtheme::film::typography::trackingLabel));
            label.setColour(juce::Label::textColourId,
                            klangtheme::film::colour::textLabel);
            label.setJustificationType(juce::Justification::centredLeft);
            label.setBorderSize(juce::BorderSize<int>(0));
            label.setInterceptsMouseClicks(false, false);
            label.setVisible(false);
            content.addAndMakeVisible(label);
        };

        setupFilmLabel(filmVoicePhaseLabel, "VOICE PHASE");
        setupFilmLabel(filmStealModeLabel, "VOICE STEAL");
        setupFilmLabel(filmGlideLabel, "GLIDE");
        setupFilmLabel(filmGlideTimeLabel, "GLIDE TIME");
        setupFilmLabel(filmHoldLabel, "HOLD");

        auto setupFilmGlideButton = [this](MacroSixPushButton& button,
                                           int segmentIndex)
        {
            button.setClickingTogglesState(false);
            button.setV05SegmentGroup(segmentIndex, 3, false);
            button.setVisible(false);
            content.addAndMakeVisible(button);
        };

        setupFilmGlideButton(filmGlideOffButton, 0);
        setupFilmGlideButton(filmGlideButton, 1);
        setupFilmGlideButton(filmGlideAlwaysButton, 2);

        filmGlideOffButton.setTooltip("Disable glide");
        registerTooltipKey(filmGlideOffButton, "glideOff");
        filmGlideButton.setTooltip("Enable glide");
        registerTooltipKey(filmGlideButton, "glide");
        filmGlideAlwaysButton.setTooltip(
            "Glide on every note, not only when notes overlap");
        registerTooltipKey(filmGlideAlwaysButton, "glideAlways");

        filmGlideOffButton.onClick = [this] { setFilmGlideMode(0); };
        filmGlideButton.onClick = [this] { setFilmGlideMode(1); };
        filmGlideAlwaysButton.onClick = [this] { setFilmGlideMode(2); };

        filmGlideTimeSlider = std::make_unique<MacroSixKnob>(
            processor.apvts, "glideTime", "", MacroSixKnobStyle::Horizontal);
        registerTooltipKey(*filmGlideTimeSlider, "glideTime");
        filmGlideTimeSlider->setLabelVisible(false);
        filmGlideTimeSlider->setFullWidthTrack(true);
        filmGlideTimeSlider->setVisible(false);
        filmGlideTimeSlider->onDragText = [this](
                                              const juce::String& valueText)
        {
            updateFilmSliderLabel(filmGlideTimeLabel, "GLIDE TIME",
                                  valueText);
        };
        content.addAndMakeVisible(*filmGlideTimeSlider);

        for (auto* divider : { &filmVoicesDivider1, &filmVoicesDivider2 })
        {
            divider->setVisible(false);
            content.addAndMakeVisible(*divider);
        }

        auto bindFilmGlide = [this](const char* parameterId, bool& state)
        {
            auto* parameter = processor.apvts.getParameter(parameterId);

            if (parameter == nullptr)
                return std::unique_ptr<juce::ParameterAttachment>();

            auto attachment = std::make_unique<juce::ParameterAttachment>(
                *parameter,
                [this, &state](float value)
                {
                    state = value > 0.5f;
                    syncFilmGlideButtons();
                },
                nullptr);
            attachment->sendInitialUpdate();
            return attachment;
        };

        filmGlideAttachment = bindFilmGlide("glide", filmGlideOn);
        filmGlideAlwaysAttachment =
            bindFilmGlide("glideAlways", filmGlideAlwaysOn);
        syncFilmGlideButtons();
    }

    // LFO controls come from ui/lfo.json.
    {
        auto stylePushButton = [this](juce::Button& button)
        {
            content.addAndMakeVisible(button);
        };

        registerTooltipKey(lfoFreeButton, "lfoFree");
        registerTooltipKey(lfoModeButton, "lfoMode");
        registerTooltipKey(lfoSyncButton, "lfoSync");
        registerTooltipKey(lfoOneShotButton, "lfoOneShot");
        registerTooltipKey(lfo2FreeButton, "lfo2Free");
        registerTooltipKey(lfo2ModeButton, "lfo2Mode");
        registerTooltipKey(lfo2SyncButton, "lfo2Sync");
        registerTooltipKey(lfo2OneShotButton, "lfo2OneShot");
        registerTooltipKey(lfo3FreeButton, "lfo3Free");
        registerTooltipKey(lfo3ModeButton, "lfo3Mode");
        registerTooltipKey(lfo3SyncButton, "lfo3Sync");
        registerTooltipKey(lfo3OneShotButton, "lfo3OneShot");
        stylePushButton(lfoFreeButton);
        stylePushButton(lfoModeButton);
        stylePushButton(lfoSyncButton);
        stylePushButton(lfoOneShotButton);
        // V05: keep clear margins around "Mono LFO" in the three equal boxes.
        lfoFreeButton.setV05MaxFontHeight(
            designtokens::typography::buttonMaxLfoRow);
        lfoModeButton.setV05MaxFontHeight(
            designtokens::typography::buttonMaxLfoRow);
        lfoSyncButton.setV05MaxFontHeight(
            designtokens::typography::buttonMaxLfoRow);
        lfoOneShotButton.setV05MaxFontHeight(
            designtokens::typography::buttonMaxLfoRow);
        lfoFreeButton.setClickingTogglesState(true);
        lfoModeButton.setClickingTogglesState(true);
        lfoSyncButton.setClickingTogglesState(true);
        lfoOneShotButton.setClickingTogglesState(true);
        lfoFreeAttachment =
            std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
                processor.apvts, "lfoFree", lfoFreeButton);
        lfoModeAttachment =
            std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
                processor.apvts, "lfoMode", lfoModeButton);
        lfoSyncAttachment =
            std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
                processor.apvts, "lfoSync", lfoSyncButton);
        lfoOneShotAttachment =
            std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
                processor.apvts, "lfoOneShot", lfoOneShotButton);

        stylePushButton(lfo2FreeButton);
        stylePushButton(lfo2ModeButton);
        stylePushButton(lfo2SyncButton);
        stylePushButton(lfo2OneShotButton);
        lfo2FreeButton.setV05MaxFontHeight(
            designtokens::typography::buttonMaxLfoRow);
        lfo2ModeButton.setV05MaxFontHeight(
            designtokens::typography::buttonMaxLfoRow);
        lfo2SyncButton.setV05MaxFontHeight(
            designtokens::typography::buttonMaxLfoRow);
        lfo2OneShotButton.setV05MaxFontHeight(
            designtokens::typography::buttonMaxLfoRow);
        lfo2FreeButton.setClickingTogglesState(true);
        lfo2ModeButton.setClickingTogglesState(true);
        lfo2SyncButton.setClickingTogglesState(true);
        lfo2OneShotButton.setClickingTogglesState(true);
        lfo2FreeAttachment =
            std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
                processor.apvts, "lfo2Free", lfo2FreeButton);
        lfo2ModeAttachment =
            std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
                processor.apvts, "lfo2Mode", lfo2ModeButton);
        lfo2SyncAttachment =
            std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
                processor.apvts, "lfo2Sync", lfo2SyncButton);
        lfo2OneShotAttachment =
            std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
                processor.apvts, "lfo2OneShot", lfo2OneShotButton);

        stylePushButton(lfo3FreeButton);
        stylePushButton(lfo3ModeButton);
        stylePushButton(lfo3SyncButton);
        stylePushButton(lfo3OneShotButton);
        lfo3FreeButton.setV05MaxFontHeight(
            designtokens::typography::buttonMaxLfoRow);
        lfo3ModeButton.setV05MaxFontHeight(
            designtokens::typography::buttonMaxLfoRow);
        lfo3SyncButton.setV05MaxFontHeight(
            designtokens::typography::buttonMaxLfoRow);
        lfo3OneShotButton.setV05MaxFontHeight(
            designtokens::typography::buttonMaxLfoRow);
        lfo3FreeButton.setClickingTogglesState(true);
        lfo3ModeButton.setClickingTogglesState(true);
        lfo3SyncButton.setClickingTogglesState(true);
        lfo3OneShotButton.setClickingTogglesState(true);
        lfo3FreeAttachment =
            std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
                processor.apvts, "lfo3Free", lfo3FreeButton);
        lfo3ModeAttachment =
            std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
                processor.apvts, "lfo3Mode", lfo3ModeButton);
        lfo3SyncAttachment =
            std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
                processor.apvts, "lfo3Sync", lfo3SyncButton);
        lfo3OneShotAttachment =
            std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
                processor.apvts, "lfo3OneShot", lfo3OneShotButton);

        columns[4].push_back(&lfoModeButton);
    }
    // (rate, delay, fade in/out are created by the LFO section builder)

    {
        auto divisionKnob = std::make_unique<MacroSixKnob>(
            processor.apvts, "lfoDivision", "LFO Rate",
            MacroSixKnobStyle::Rotary);
        divisionKnob->setValueLabels(juce::StringArray{
            "128/1", "64/1", "32/1", "16/1", "8/1", "4/1", "2/1", "1/1",
            "1/2", "1/4", "1/8", "1/16", "1/32", "1/64", "1/128"});
        divisionKnob->setVisible(false);
        content.addAndMakeVisible(*divisionKnob);
        lfoDivisionKnob = std::move(divisionKnob);
    }

    {
        auto divisionKnob = std::make_unique<MacroSixKnob>(
            processor.apvts, "lfo2Division", "LFO2 Rate",
            MacroSixKnobStyle::Rotary);
        divisionKnob->setValueLabels(juce::StringArray{
            "128/1", "64/1", "32/1", "16/1", "8/1", "4/1", "2/1", "1/1",
            "1/2", "1/4", "1/8", "1/16", "1/32", "1/64", "1/128"});
        divisionKnob->setVisible(false);
        content.addAndMakeVisible(*divisionKnob);
        lfo2DivisionKnob = std::move(divisionKnob);
    }

    {
        auto divisionKnob = std::make_unique<MacroSixKnob>(
            processor.apvts, "lfo3Division", "LFO3 Rate",
            MacroSixKnobStyle::Rotary);
        divisionKnob->setValueLabels(juce::StringArray{
            "128/1", "64/1", "32/1", "16/1", "8/1", "4/1", "2/1", "1/1",
            "1/2", "1/4", "1/8", "1/16", "1/32", "1/64", "1/128"});
        divisionKnob->setVisible(false);
        content.addAndMakeVisible(*divisionKnob);
        lfo3DivisionKnob = std::move(divisionKnob);
    }

    lfoTitleSwitch.setTitles("LFO1", "LFO2", "LFO3");
    lfoTitleSwitch.setFilmDropdownMode(true);
    lfoTitleSwitch.onSelect = [this](int index) { setLfoPanelMode(index, true); };
    content.addAndMakeVisible(lfoTitleSwitch);

    filterEnvTitleSwitch.setTitles("FILTER ENVELOPE", "AUX ENVELOPE");
    filterEnvTitleSwitch.setFilmDropdownMode(true);
    filterEnvTitleSwitch.onSelect = [this](int index) { setEnvPanelMode(index, true); };
    content.addAndMakeVisible(filterEnvTitleSwitch);

    auto masterControl =
        std::make_unique<MacroSixKnob>(processor.apvts, "gain", "Master");
    registerTooltipKey(*masterControl, "gain");
    masterControl->setLabelVisible(false);
    // The dB value appears centred underneath, like the other controls.
    masterControl->setValueBelow(true);
    masterControl->getProperties().set("filmHeaderValue", true);
    masterControl->onDragText = [this](const juce::String& valueText)
    {
        masterTitle.setText(valueText.isEmpty() ? juce::String("MASTER")
                                                : valueText,
                            juce::dontSendNotification);
    };
    content.addAndMakeVisible(*masterControl);
    masterVolume = masterControl.get();
    masterVolume->setFilmOnDark(true);
    controls.push_back(std::move(masterControl));

    presetBox.setColour(juce::ComboBox::backgroundColourId, control);
    presetBox.setColour(juce::ComboBox::textColourId, text);
    presetBox.setColour(juce::ComboBox::outlineColourId, outline);
    presetBox.setColour(juce::ComboBox::arrowColourId, accent);
    presetBox.getProperties().set("filmHeader", true);
    presetBox.getProperties().set("filmPreset", true);
    presetBox.setTitle("Preset");
    presetBox.setDescription("Preset selection");
    presetBox.setLookAndFeel(&editorLookAndFeel());
    presetBox.setTextWhenNothingSelected("Presets");
    // Curtailed header title (21-character cap for the shorter preset box):
    // the hover tooltip shows the complete preset name as a bold uppercase
    // title above the description.
    const auto presetTitleCurtailed = [this]
    {
        const auto fullName = presetBox.getText();
        const auto presetFont = klangfont::filmLabelFont(
            klangtheme::film::typography::presetScale, true, 0.02f);
        const float textBudget = juce::jmax(
            8.0f,
            (float) presetBox.getWidth()
                - (float) klangtheme::film::listLayout::presetTextInset - 4.0f);

        return fullName.isNotEmpty()
               && (fullName.length()
                       > klangtheme::film::listLayout::presetTitleMaxChars
                   || juce::GlyphArrangement::getStringWidth(
                          presetFont, fullName.toUpperCase()) > textBudget);
    };

    registerDynamicExplanationAnchor(
        &presetBox,
        [this]
        {
            return currentPresetDescription.isNotEmpty()
                       ? currentPresetDescription
                       : juce::String();
        },
        [this]
        {
            return presetSaveAsButton.getRight() - presetBox.getX();
        },
        "preset",
        [this, presetTitleCurtailed]
        {
            return presetTitleCurtailed() ? presetBox.getText()
                                          : juce::String();
        });
    presetBox.onShowPopup = [this] { showPresetMenu(); };
    presetBox.onChange = [this]
    {
        const auto file = selectedPresetFile();

        if (file.existsAsFile())
            loadPreset(file);
    };
    content.addAndMakeVisible(presetBox);

    auto setupPresetButton = [this](juce::TextButton& button, const juce::String& tip)
    {
        button.setTooltip(tip);
        button.setColour(juce::TextButton::buttonColourId, control);
        button.setColour(juce::TextButton::buttonOnColourId, roles::editorSelection());
        button.setColour(juce::TextButton::textColourOffId, accent);
        button.setColour(juce::TextButton::textColourOnId, text);
        content.addAndMakeVisible(button);
    };

    // Film title bar: frameless text/arrow controls (see KlangLookAndFeel).
    for (auto* button : { &presetSaveButton, &presetSaveAsButton, &undoButton,
                          &redoButton })
        button->getProperties().set("filmHeaderButton", true);

    undoButton.getProperties().set("filmArrow", -1);
    redoButton.getProperties().set("filmArrow", 1);
    prevPresetButton.getProperties().set("filmArrow", -1);
    nextPresetButton.getProperties().set("filmArrow", 1);

    setupPresetButton(presetSaveButton, "Save preset");
    presetSaveButton.getProperties().set("filmSaveButton", true);
    registerTooltipKey(presetSaveButton, "save");
    setupPresetButton(presetSaveAsButton, "Save preset under a new name");
    presetSaveAsButton.getProperties().set("filmSaveButton", true);
    registerTooltipKey(presetSaveAsButton, "saveAs");
    setupPresetButton(undoButton, "Undo");
    registerTooltipKey(undoButton, "undo");
    setupPresetButton(redoButton, "Redo");
    registerTooltipKey(redoButton, "redo");
    // Film: UNDO/REDO captions appear only while hovering (prototype).
    undoButton.addMouseListener(this, false);
    redoButton.addMouseListener(this, false);
    setupPresetButton(prevPresetButton, "Previous preset");
    registerTooltipKey(prevPresetButton, "prevPreset");
    setupPresetButton(nextPresetButton, "Next preset");
    registerTooltipKey(nextPresetButton, "nextPreset");
    // Film: the preset field shows no own hover triangles; Prev/Next are the
    // two framed arrow buttons to its left.
    presetBox.getProperties().set("filmPresetNoArrows", true);

    latchButton.setTooltip("Latch held notes");
    registerTooltipKey(latchButton, "latch");
    content.addAndMakeVisible(latchButton);
    latchButton.setClickingTogglesState(true);
    latchButton.setInverseActive(true);
    latchButton.setFilmActivePulse(true);
    // V05 themes draw the red recording dot; legacy themes ignore this flag.
    latchButton.setRedDotWhenActive(true);

    killButton.setTooltip("Clear latched notes");
    registerTooltipKey(killButton, "kill");
    content.addAndMakeVisible(killButton);
    latchAttachment =
        std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
            processor.apvts, "latch", latchButton);
    killButton.onClick = [this]
    {
        processor.killLatchedNotes();
        killButton.flashFor();
    };

    setupPresetButton(settingsButton, "GUI options");
    registerTooltipKey(settingsButton, "settings");
    settingsButton.onClick = [this]
    {
        if (settingsOverlay != nullptr)
        {
            processor.apvts.state.setProperty("settingsOpen", true, nullptr);
            settingsOverlay->setState(currentTheme, numbersMode, animationMode,
                                  tooltipsEnabled);
            settingsOverlay->setBounds(overlayAreaBounds());
            settingsOverlay->setVisible(true);
            settingsOverlay->toFront(true);
            bringTutorialOverlayToFront();
        }
    };

    // Master FX chain section, in the header space next to the preset group.
    // Order follows the mockup: [bar] ER (mix) > Comp > Tape ...
    auto setupFxButton = [this](juce::Button& button, const juce::String& tip)
    {
        button.setTooltip(tip);
        content.addAndMakeVisible(button);
    };

    setupFxButton(masterFxSwitch, "Enable or bypass the whole master FX chain");
    registerTooltipKey(masterFxSwitch, "masterFxSwitch");
    setupFxButton(erButton, "Toggle the early reflections");
    registerTooltipKey(erButton, "erEnabled");
    setupFxButton(compButton, "Toggle the master compressor");
    registerTooltipKey(compButton, "compEnabled");
    setupFxButton(tapeButton, "Toggle the tape stage");
    registerTooltipKey(tapeButton, "tapeEnabled");
    setupFxButton(fxTitleButton, "Open the master FX overlay");
    registerTooltipKey(fxTitleButton, "fxTitle");

    masterFxSwitch.setCompactBar(true);
    masterFxSwitch.setTitle("Master FX chain");
    masterFxSwitch.setDescription("Enable or bypass the whole master FX chain");

    erButton.setClickingTogglesState(true);
    compButton.setClickingTogglesState(true);
    tapeButton.setClickingTogglesState(true);

    // Frameless stage switches: the frame belongs to the whole group, not to
    // each switch. They stay bare words without any hover feedback and use
    // the calm label weight: "on" is marked by the underline only, the same
    // weight as the Save / Save As buttons next to them.
    erButton.setDrawsBox(false);
    compButton.setDrawsBox(false);
    tapeButton.setDrawsBox(false);
    fxTitleButton.setDrawsBox(false);
    fxTitleButton.setBoldText(true);
    fxTitleButton.setPaintingIsUnclipped(true);

    // Text-only title that opens the master FX overlay: pointing-hand hover.
    polyui::interaction::declare(fxTitleButton,
                                 polyui::interaction::Cursor::Hand,
                                 polyui::interaction::Hover::None);

    erButton.setCalmText(true);
    compButton.setCalmText(true);
    tapeButton.setCalmText(true);

    // Film title-bar FX chain: frameless FX: label and flat stage buttons.
    erButton.getProperties().set("filmStage", true);
    compButton.getProperties().set("filmStage", true);
    tapeButton.getProperties().set("filmStage", true);
    fxTitleButton.getProperties().set("filmFxTitle", true);
    masterFxFrame.setFilmTransparent(true);

    // Chain-direction chevrons between mix/comp and comp/tape.
    content.addAndMakeVisible(fxChainArrow1);
    content.addAndMakeVisible(fxChainArrow2);

    // Frame around the whole group, plus the wash that greys the controls
    // while the chain is bypassed.
    content.addAndMakeVisible(masterFxFrame);
    masterFxFrame.toBack();
    content.addAndMakeVisible(masterFxDim);
    masterFxDim.setVisible(false);

    masterFxAttachment =
        std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
            processor.apvts, "masterFxEnabled", masterFxSwitch);
    erAttachment =
        std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
            processor.apvts, "irEnabled", erButton);
    compAttachment =
        std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
            processor.apvts, "compEnabled", compButton);
    tapeAttachment =
        std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
            processor.apvts, "tapeEnabled", tapeButton);

    updateMasterFxDim();

    // Compact mix knob right next to the ER switch. It drives the same irMix
    // parameter as the overlay control; the attachments keep both in sync.
    erMixKnob = std::make_unique<MacroSixKnob>(
        processor.apvts, "irMix", "Mix", MacroSixKnobStyle::Rotary);
    registerTooltipKey(*erMixKnob, "irMix");
    erMixKnob->setLabelVisible(false);
    erMixKnob->setValueBelow(true);
    content.addAndMakeVisible(*erMixKnob);
    erMixKnob->onDragText = [this](const juce::String& valueText)
    {
        erMixValueLabel.setText(valueText, juce::dontSendNotification);
        erMixValueLabel.setVisible(valueText.isNotEmpty());
    };

    auto openMasterFx = [this]
    {
        if (masterFxOverlay != nullptr)
        {
            closeBrowserPopups();
            processor.apvts.state.setProperty("masterFxOpen", true, nullptr);
            masterFxOverlay->setBounds(overlayAreaBounds());
            masterFxOverlay->setVisible(true);
            masterFxOverlay->toFront(true);
            bringTutorialOverlayToFront();
            // Keep the Multi live/edit overlay above the Master FX overlay
            // right away (without waiting for the next 60 Hz tick).
            tickMultiLive();
        }
    };

    fxTitleButton.onClick = openMasterFx;
    fxChainArrow1.onClick = openMasterFx;
    fxChainArrow2.onClick = openMasterFx;

    auto setupHistoryCaption = [this](juce::Label& label, const juce::String& caption)
    {
        label.setText(caption, juce::dontSendNotification);
        label.setFont(juce::Font(klangfont::options(designtokens::typography::micro)));
        label.setColour(juce::Label::textColourId, dimText);
        label.setJustificationType(juce::Justification::centred);
        label.setBorderSize(juce::BorderSize<int>(0));
        label.setInterceptsMouseClicks(false, false);
        content.addAndMakeVisible(label);
    };

    setupHistoryCaption(undoLabel, "UNDO");
    setupHistoryCaption(redoLabel, "REDO");

    // Film header: the ER mix readout sits centred directly below the knob
    // while adjusting (separate top-level label so it is not clipped by the
    // narrow compact-knob bounds).
    erMixValueLabel.setText({}, juce::dontSendNotification);
    erMixValueLabel.setJustificationType(juce::Justification::centred);
    erMixValueLabel.setBorderSize(juce::BorderSize<int>(0));
    erMixValueLabel.setColour(juce::Label::textColourId, accent);
    erMixValueLabel.setFont(
        juce::Font(klangfont::options(designtokens::typography::value)));
    erMixValueLabel.getProperties().set("filmNumeral", true);
    erMixValueLabel.setInterceptsMouseClicks(false, false);
    erMixValueLabel.setBounds(0, 0, 72, 18);
    erMixValueLabel.setVisible(false);
    content.addAndMakeVisible(erMixValueLabel);


    auto stepPreset = [this](int delta)
    {
        if (presetFiles.empty())
            return;

        // Step in the order the preset browser displays: its folders first
        // (including nested folders), then the root presets.
        const auto order = polyui::entryIdsInDisplayOrder(
            polyui::buildPresetTree(presetFiles, presetDirectory()), true);

        if (order.empty())
            return;

        const int count = (int) order.size();
        const int current = presetBox.getSelectedId() - 1;
        const auto it = std::find(order.begin(), order.end(), current);
        int position = it == order.end()
                           ? (delta > 0 ? -1 : 0)
                           : (int) (it - order.begin());

        // Skip unreadable presets instead of leaving the current preset
        // selected forever.
        for (int attempt = 0; attempt < count; ++attempt)
        {
            position = ((position + delta) % count + count) % count;
            const int id = order[(size_t) position];

            if (juce::isPositiveAndBelow(id, (int) presetFiles.size())
                && loadPreset(presetFiles[(size_t) id]))
                return;
        }
    };

    presetBox.onStepByKey = stepPreset;
    presetBox.onFilmStep = [stepPreset](int delta) { stepPreset(delta); };
    prevPresetButton.onClick = [stepPreset] { stepPreset(-1); };
    nextPresetButton.onClick = [stepPreset] { stepPreset(1); };

    undoButton.onClick = [this] { requestHistoryStep(false); };
    redoButton.onClick = [this] { requestHistoryStep(true); };

    updateHistoryButtons();

    presetSaveButton.onClick = [this]
    {
        const auto file = selectedPresetFile();
        showSavePresetDialog(! file.existsAsFile());
    };

    presetSaveAsButton.onClick = [this] { showSavePresetDialog(true); };

    installFactoryPresets();
    installFactoryTutorials();
    refreshPresetList();

    // Source and destination choices carry "Section/Name" labels. The combo
    // shows only the leaf name; the custom popup groups the entries as
    // alphabetically sorted submenus. The choice index (and therefore every
    // stored preset value) stays untouched by the display order.
    auto setupModCombo = [this](PresetComboBox& combo,
                                const juce::String& parameterId,
                                std::unique_ptr<juce::ParameterAttachment>& attachment)
    {
        combo.setColour(juce::ComboBox::backgroundColourId, control);
        combo.setColour(juce::ComboBox::textColourId, text);
        combo.setColour(juce::ComboBox::outlineColourId, outline);
        combo.setColour(juce::ComboBox::arrowColourId, accent);
        combo.setLookAndFeel(&editorLookAndFeel());
        combo.setTitle(
            (parameterId.endsWith("Dest") ? "Modulation destination "
                                          : "Modulation source ")
            + parameterId.retainCharacters("0123456789"));
        combo.setDescription("Modulation matrix dropdown");

        if (auto* param = dynamic_cast<juce::AudioParameterChoice*>(
                processor.apvts.getParameter(parameterId)))
        {
            const auto fullNames = param->getAllValueStrings();

            for (int j = 0; j < fullNames.size(); ++j)
            {
                const auto& full = fullNames[j];
                combo.addItem(modSlotDisplayName(full), j + 1);
            }

            combo.setSelectedId(param->getIndex() + 1,
                                juce::dontSendNotification);

            combo.onChange = [&combo, param]
            {
                const int idx = combo.getSelectedId() - 1;

                if (idx >= 0 && idx < param->getAllValueStrings().size())
                    param->setValueNotifyingHost(
                        param->convertTo0to1((float)idx));
            };

            combo.onShowPopup = [this, &combo, parameterId]
            {
                showModMenu(combo, parameterId);
            };

            // Follow the sorted tree order of the mod browser while stepping
            // the closed combo with the keyboard.
            combo.onStepByKey = [this, &combo, parameterId](int delta)
            {
                auto* currentParam = dynamic_cast<juce::AudioParameterChoice*>(
                    processor.apvts.getParameter(parameterId));

                if (currentParam == nullptr || currentParam->choices.isEmpty())
                    return;

                const int shape = juce::jlimit(
                    0, modelcatalog::count - 1,
                    (int) processor.apvts.getRawParameterValue("shape")->load());
                const auto order = polyui::entryIdsInDisplayOrder(
                    buildModMenuTree(*currentParam, parameterId,
                                     modelcatalog::familyOf(shape)),
                    true);

                if (order.empty())
                    return;

                const int next = polyui::stepIdInDisplayOrder(
                    order, currentParam->getIndex(), delta);
                combo.setSelectedId(next + 1, juce::sendNotificationSync);
            };

            attachment = std::make_unique<juce::ParameterAttachment>(
                *param,
                [&combo](float newValue)
                {
                    combo.setSelectedId(juce::roundToInt(newValue) + 1,
                                        juce::dontSendNotification);
                },
                nullptr);
        }

        registerDynamicExplanationAnchor(
            &combo,
            [this, parameterId]
            {
                const auto* choice =
                    dynamic_cast<juce::AudioParameterChoice*>(
                        processor.apvts.getParameter(parameterId));
                const int index =
                    choice != nullptr ? choice->getIndex() : 0;
                return modMatrixEntryTooltipText(parameterId, index);
            },
            [this, comboPtr = &combo]
            {
                const int width = explanationSectionWidthFor(comboPtr);
                return width > 0 ? width : designtokens::columnWidth;
            });

        setComboTextFont(combo, 10.0f);
        content.addAndMakeVisible(combo);
    };

    for (int i = 0; i < kModSlotCount; ++i)
    {
        const auto prefix = juce::String("mod") + juce::String(i + 1);

        setupModCombo(modSourceBox[(size_t)i], prefix + "Source",
                      modSourceAttachment[(size_t)i]);
        setupModCombo(modDestBox[(size_t)i], prefix + "Dest",
                      modDestAttachment[(size_t)i]);

        auto& amt = modAmountSlider[(size_t)i];
        amt.setTitle("Modulation slot " + juce::String(i + 1) + " amount");
        amt.setDescription("Modulation amount");
        amt.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        amt.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
        amt.setRotaryParameters(juce::MathConstants<float>::pi * 1.2f,
                                juce::MathConstants<float>::pi * 2.8f,
                                true);
        amt.setLookAndFeel(&editorLookAndFeel());
        amt.setColour(juce::Slider::backgroundColourId, outline);
        amt.setColour(juce::Slider::trackColourId, roles::trackFill());
        amt.setColour(juce::Slider::thumbColourId, accent);
        amt.setColour(juce::Slider::textBoxTextColourId, text);
        amt.setColour(juce::Slider::textBoxOutlineColourId,
                      juce::Colours::transparentBlack);
        amt.setColour(juce::Slider::textBoxBackgroundColourId,
                      juce::Colours::transparentBlack);
        amt.setRange(-100.0, 100.0, 1.0);
        amt.setDisplayDecimals(0);
        amt.setShowZeroCentre(true);
        amt.setDoubleClickReturnValue(true, 0.0);
        content.addAndMakeVisible(amt);

        auto& valueLabel = modAmountValue[(size_t)i];
        valueLabel.setJustificationType(juce::Justification::centred);
        valueLabel.setColour(juce::Label::textColourId, text);
        valueLabel.setFont(juce::Font(klangfont::options(designtokens::typography::valueCompact)));
        valueLabel.setBorderSize(juce::BorderSize<int>(0));
        valueLabel.setInterceptsMouseClicks(false, false);
        valueLabel.getProperties().set("filmNumeral", true);
        content.addAndMakeVisible(valueLabel);

        modAmountAttachment[(size_t)i] =
            std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
                processor.apvts, prefix + "Amount", amt);

        auto* sliderPtr = &amt;
        auto* labelPtr = &valueLabel;
        amt.onValueChange = [this, sliderPtr, labelPtr]
        {
            labelPtr->setText(sliderPtr->getTextFromValue(sliderPtr->getValue()),
                              juce::dontSendNotification);

            if (sliderPtr->isMouseButtonDown()
                && (numbersMode == 1
                    || juce::ModifierKeys::getCurrentModifiers().isShiftDown()))
                labelPtr->setVisible(true);
        };
        amt.onDragStart = [this, sliderPtr, labelPtr, i]
        {
            setModAmountDragSlot(i, true);

            // Values hidden (numbersMode 0): only Shift + drag reveals the
            // amount readout; right-button drag does via onRightMouse.
            if (numbersMode != 1
                && !juce::ModifierKeys::getCurrentModifiers().isShiftDown())
                return;

            labelPtr->setText(sliderPtr->getTextFromValue(sliderPtr->getValue()),
                              juce::dontSendNotification);
            labelPtr->setVisible(true);
        };
        amt.onDragEnd = [this, labelPtr, i]
        {
            labelPtr->setVisible(false);
            setModAmountDragSlot(i, false);
        };
        amt.onHoverChange = [this, i](bool over)
        {
            setModAmountHoverSlot(i, over);
        };
        amt.onRightMouse = [sliderPtr, labelPtr](bool down)
        {
            if (down)
            {
                labelPtr->setText(
                    sliderPtr->getTextFromValue(sliderPtr->getValue()),
                    juce::dontSendNotification);
                labelPtr->setVisible(true);
            }
            else
            {
                labelPtr->setVisible(false);
            }
        };
        valueLabel.setText(amt.getTextFromValue(amt.getValue()),
                           juce::dontSendNotification);
        valueLabel.setVisible(false);

        auto& slotSwitch = modSlotSwitch[(size_t)i];
        slotSwitch.setTitle("Modulation slot " + juce::String(i + 1));
        slotSwitch.setDescription("Enable or disable modulation slot "
                                  + juce::String(i + 1));
        slotSwitch.onRightClick = [this, i](juce::Point<int> screenPos)
        {
            showModSlotContextMenu(i, screenPos);
        };
        slotSwitch.onLongPressStart = [this, i] { return beginModSlotDrag(i); };
        slotSwitch.onLongPressDrag = [this](juce::Point<int> screenPos)
        {
            updateModSlotDrag(screenPos);
        };
        slotSwitch.onLongPressEnd = [this] { endModSlotDrag(); };
        content.addAndMakeVisible(slotSwitch);

        if (auto* enabledParam = dynamic_cast<juce::AudioParameterBool*>(
                processor.apvts.getParameter(prefix + "Enabled")))
        {
            slotSwitch.setToggleState(enabledParam->get(),
                                      juce::dontSendNotification);

            slotSwitch.onClick = [this, i, &slotSwitch, enabledParam]
            {
                enabledParam->setValueNotifyingHost(
                    slotSwitch.getToggleState() ? 1.0f : 0.0f);
                updateModSlotVisuals(i);
            };

            modSlotSwitchAttachment[(size_t)i] =
                std::make_unique<juce::ParameterAttachment>(
                    *enabledParam,
                    [this, i, &slotSwitch](float newValue)
                    {
                        slotSwitch.setToggleState(newValue > 0.5f,
                                                  juce::dontSendNotification);
                        updateModSlotVisuals(i);
                    },
                    nullptr);
        }

        updateModSlotVisuals(i);
    }

    for (int i = 0; i < kModSlotCount; ++i)
    {
        auto editBtn = std::make_unique<MatrixActionButton>("EDIT");
        editBtn->setTitle("Edit Multi targets");
        editBtn->setDescription("Edit the targets of this Multi modulation row");
        editBtn->onClick = [this, i]
        {
            if (multiEditSlot == i)
                stopMultiEdit();
            else
                startMultiEdit(i);
        };
        content.addAndMakeVisible(*editBtn);
        editBtn->setVisible(false);
        modMultiEditButton[(size_t) i] = std::move(editBtn);

        auto showBtn = std::make_unique<MatrixActionButton>("SHOW");
        showBtn->setClickingTogglesState(true);
        showBtn->setTitle("Show live Multi modulation");
        showBtn->setDescription(
            "Show the live modulation of this Multi row on the controls");
        showBtn->onClick = [this, i]
        {
            // Only one active Multi show at a time.
            const bool newState = ! multiShowState[(size_t) i];

            for (int s = 0; s < kModSlotCount; ++s)
            {
                multiShowState[(size_t) s] = false;

                if (modMultiShowButton[(size_t) s] != nullptr)
                    modMultiShowButton[(size_t) s]->setToggleState(
                        false, juce::dontSendNotification);
            }

            if (newState)
            {
                multiShowState[(size_t) i] = true;
                modMultiShowButton[(size_t) i]->setToggleState(
                    true, juce::dontSendNotification);
            }

            updateMultiRowButtons();

            if (multiEditSurface != nullptr)
                multiEditSurface->repaint();

            tickMultiLive();
        };
        content.addAndMakeVisible(*showBtn);
        showBtn->setVisible(false);
        modMultiShowButton[(size_t) i] = std::move(showBtn);
    }

    auto ensureSlotDestination = [this](int slotIndex)
    {
        if (slotIndex < 0 || slotIndex >= kModSlotCount)
            return;

        const auto prefix =
            juce::String("mod") + juce::String(slotIndex + 1);
        const auto* raw =
            processor.apvts.getRawParameterValue(prefix + "Dest");

        if (raw == nullptr
            || modDestIdForChoice((int) raw->load()) != 0)
            return;

        if (auto* param = processor.apvts.getParameter(prefix + "Dest"))
            param->setValueNotifyingHost(param->convertTo0to1((float)
                modDestChoiceIndexForId(
                    MacroSixAudioProcessor::kMultiDestId)));
    };

    modAddButton.setTitle("Add modulation slot");
    modAddButton.setDescription("Add another modulation matrix row");
    modAddButton.onClick = [this, ensureSlotDestination]
    {
        if (modVisibleSlots >= kModSlotCount)
            return;

        const int addedSlot = modVisibleSlots;
        ++modVisibleSlots;
        ensureSlotDestination(addedSlot);
        processor.apvts.state.setProperty("modSlotCount", modVisibleSlots, nullptr);
        resized();
    };
    content.addAndMakeVisible(modAddButton);
    modAddButton.setVisible(false);

    auto selectModPage = [this, ensureSlotDestination](int index)
    {
        modPage = index;

        // Opening the next page reveals its first slot right away.
        const int needed = modPage * kModPageSize + 1;

        if (needed > modVisibleSlots && needed <= kModSlotCount)
        {
            const int firstNew = modVisibleSlots;
            modVisibleSlots = needed;

            for (int s = firstNew; s < modVisibleSlots; ++s)
                ensureSlotDestination(s);

            processor.apvts.state.setProperty("modSlotCount",
                                              modVisibleSlots, nullptr);
        }

        resized();
    };

    modPageSwitch.setTitle("MOD MATRIX page");
    modPageSwitch.setPageCount(2);
    modPageSwitch.onSelect = selectModPage;
    content.addAndMakeVisible(modPageSwitch);
    modPageSwitch.setVisible(false);

    // Film: the title dropdown lists MOD MATRIX (MOD MATRIX 1 / MOD MATRIX 2
    // once the first page is full) followed by the INPUT CURVES page.
    modMatrixTitleSwitch.setTitles("MOD MATRIX", "INPUT CURVES");
    modMatrixTitleSwitch.setFilmDropdownMode(true);
    modMatrixTitleSwitch.onSelect = [this, selectModPage](int index)
    {
        if (index >= modPageCount)
        {
            modShowInputCurves = true;
            resized();
            return;
        }

        modShowInputCurves = false;
        selectModPage(index);
    };
    content.addAndMakeVisible(modMatrixTitleSwitch);
    modMatrixTitleSwitch.setVisible(true);

    // ---- INPUT CURVES page ------------------------------------------------
    inputCurveGraph = std::make_unique<InputCurveGraph>(processor);
    content.addAndMakeVisible(*inputCurveGraph);
    inputCurveGraph->setVisible(false);

    inputCurveReadout.setVisible(false);
    content.addAndMakeVisible(inputCurveReadout);

    inputCurveSourceBox.setLookAndFeel(&editorLookAndFeel());
    inputCurveSourceBox.setTitle("Input curve source");
    inputCurveSourceBox.setDescription(
        "Selects the controller whose response curve is edited");
    inputCurveSourceBox.getProperties().set("filmValueUpperCase", true);
    // Reserve the standard value-dropdown arrow room on the left so both
    // flanking hover triangles sit inside the component bounds (text stays
    // flush with the section content edge).
    inputCurveSourceBox.getProperties().set(
        "filmTextLeftInset", klangtheme::film::listLayout::valueArrowRoom);

    // Dropdown order is alphabetical by label; item ids stay source+1 so the
    // selection maps straight to the internal source index.
    for (int s : inputcurve::kSourceDisplayOrder)
        inputCurveSourceBox.addItem(inputcurve::kSourceNames[s], s + 1);

    inputCurveSourceBox.setSelectedId(inputcurve::kVelocity + 1,
                                      juce::dontSendNotification);
    inputCurveSourceBox.onChange = [this]
    {
        modCurveSource =
            juce::jlimit(0, inputcurve::sourceCount - 1,
                         inputCurveSourceBox.getSelectedId() - 1);
        syncInputCurveControls();
    };
    inputCurveSourceBox.onShowPopup = [this] { showInputCurveSourceMenu(); };
    content.addAndMakeVisible(inputCurveSourceBox);
    inputCurveSourceBox.setVisible(false);

    auto setupCurveShapeCell = [this](MacroSixPushButton& button, int index)
    {
        button.setClickingTogglesState(true);
        button.setV05SegmentGroup(index, inputcurve::kShapeCount, false);
        button.setTitle(juce::String("Input curve shape ")
                        + inputcurve::kShapeNames[index]);
        button.setDescription("Selects the response curve shape");
        content.addAndMakeVisible(button);
        button.setVisible(false);
        button.onClick = [this, index] { setInputCurveShape(index); };
    };

    setupCurveShapeCell(curveLinButton, 0);
    setupCurveShapeCell(curveCurveButton, 1);
    setupCurveShapeCell(curveSButton, 2);

    // Shape/amount/stretch parameter callbacks keep graph, segment, readout
    // and source selection in sync with preset loads, automation and edits.
    for (int s = 0; s < inputcurve::sourceCount; ++s)
    {
        for (int k = 0; k < 3; ++k)
        {
            const auto id = k == 0 ? inputcurve::kShapeParamIds[s]
                                   : (k == 1 ? inputcurve::kAmountParamIds[s]
                                             : inputcurve::kStretchParamIds[s]);

            if (auto* param = processor.apvts.getParameter(id))
                inputCurveAttachments[(size_t)(3 * s + k)] =
                    std::make_unique<juce::ParameterAttachment>(
                        *param,
                        [this](float) { syncInputCurveControls(); },
                        nullptr);
        }
    }

    auto setupMiniHeader = [this](juce::Label& label, const juce::String& labelText)
    {
        label.setText(labelText, juce::dontSendNotification);
        label.setFont(juce::Font(klangfont::options(designtokens::typography::heading, juce::Font::bold)));
        label.setColour(juce::Label::textColourId, accent);
        label.setJustificationType(juce::Justification::centredLeft);
        content.addAndMakeVisible(label);
    };

    setupMiniHeader(modSourceHeader, "SOURCE");
    setupMiniHeader(modDestHeader, "DEST");
    setupMiniHeader(modAmountHeader, "AMOUNT");
    modAmountHeader.setJustificationType(juce::Justification::centredRight);
    content.addAndMakeVisible(modSeparator);

    auto setupEgLabel = [this](juce::Label& label, const juce::String& labelText)
    {
        label.setText(labelText, juce::dontSendNotification);
        label.setFont(juce::Font(klangfont::options(designtokens::typography::heading, juce::Font::bold)));
        label.setColour(juce::Label::textColourId, accent);
        label.setJustificationType(juce::Justification::centredLeft);
        content.addAndMakeVisible(label);
    };

    setupEgLabel(tuningLabel, "TUNING");
    setupEgLabel(masterTitle, "MASTER");
    setupEgLabel(harmonicsTitle, "HARMONICS");
    setupEgLabel(timbreTitle, "TIMBRE");
    setupEgLabel(morphTitle, "MORPH");

    // Steal mode / voice phase captions are part of the JSON-driven section.

    // The large column headers are gone; the first column uses a compact
    // heading in the same style as TUNING.
    for (auto& label : sectionLabels)
        label.setVisible(false);

    auto scopeComponent = std::make_unique<ScopeComponent>(processor);
    scopeComponent->setFramed(true);
    scope = std::move(scopeComponent);
    content.addAndMakeVisible(*scope);

    // Film SCOPE header segment (PRE | POST | LFO), prototype proportions;
    // hidden in the other themes where the scope draws its own switch.
    scopeTitleLabel.setText("SCOPE", juce::dontSendNotification);
    scopeTitleLabel.setFont(juce::Font(klangfont::options(
        designtokens::typography::heading, juce::Font::bold)));
    scopeTitleLabel.setColour(juce::Label::textColourId, accent);
    scopeTitleLabel.setJustificationType(juce::Justification::centredLeft);
    scopeTitleLabel.setInterceptsMouseClicks(false, false);
    scopeTitleLabel.setVisible(false);
    content.addAndMakeVisible(scopeTitleLabel);

    {
        auto setupScopePath = [this](MacroSixPushButton& button, int index)
        {
            button.setClickingTogglesState(true);
            button.setV05SegmentGroup(index, 3, false);
            button.setVisible(false);
            content.addAndMakeVisible(button);
            button.onClick = [this, index]
            {
                polyui::setScopeMode(processor, index);
                syncScopePathButtons();
                if (scope != nullptr)
                    scope->repaint();
            };
        };

        setupScopePath(scopePreButton, 0);
        setupScopePath(scopePostButton, 1);
        setupScopePath(scopeLfoButton, 2);
    }

    auto meter = std::make_unique<polyui::PolyLevelMeter>(
        [this] { return processor.consumeOutputPeak(); });
    levelMeter = std::move(meter);
    content.addAndMakeVisible(*levelMeter);

    loadNoiseSliderViewFromState();
    updateModelText();
    initOscTrimTracking();

    const bool lfoOneShot =
        processor.apvts.getRawParameterValue("lfoOneShot")->load() > 0.5f;
    const bool lfoFree =
        processor.apvts.getRawParameterValue("lfoFree")->load() > 0.5f
        && ! lfoOneShot;
    lastLfoSync =
        (int)processor.apvts.getRawParameterValue("lfoSync")->load() == 1
        && !lfoFree;

    if (auto* rate = lfoSection != nullptr
                         ? lfoSection->getControlForParameter("lfoRate")
                         : nullptr)
        rate->setVisible(!lastLfoSync);

    if (lfoDivisionKnob != nullptr)
        lfoDivisionKnob->setVisible(lastLfoSync);

    lfoSyncButton.setEnabled(!lfoFree);
    lfoFreeButton.setEnabled(!lfoOneShot);
    lfoFreeButton.setAlpha(lfoOneShot ? 0.42f : 1.0f);

    const bool lfo2OneShot =
        processor.apvts.getRawParameterValue("lfo2OneShot")->load() > 0.5f;
    const bool lfo2Free =
        processor.apvts.getRawParameterValue("lfo2Free")->load() > 0.5f
        && ! lfo2OneShot;
    lastLfo2Sync =
        (int)processor.apvts.getRawParameterValue("lfo2Sync")->load() == 1
        && !lfo2Free;
    lfo2SyncButton.setEnabled(!lfo2Free);
    lfo2FreeButton.setEnabled(!lfo2OneShot);
    lfo2FreeButton.setAlpha(lfo2OneShot ? 0.42f : 1.0f);

    if (auto* rate = lfo2Section != nullptr
                         ? lfo2Section->getControlForParameter("lfo2Rate")
                         : nullptr)
        rate->setVisible(!lastLfo2Sync);

    if (lfo2DivisionKnob != nullptr)
        lfo2DivisionKnob->setVisible(lastLfo2Sync);

    const bool lfo3OneShot =
        processor.apvts.getRawParameterValue("lfo3OneShot")->load() > 0.5f;
    const bool lfo3Free =
        processor.apvts.getRawParameterValue("lfo3Free")->load() > 0.5f
        && ! lfo3OneShot;
    lastLfo3Sync =
        (int)processor.apvts.getRawParameterValue("lfo3Sync")->load() == 1
        && !lfo3Free;
    lfo3SyncButton.setEnabled(!lfo3Free);
    lfo3FreeButton.setEnabled(!lfo3OneShot);
    lfo3FreeButton.setAlpha(lfo3OneShot ? 0.42f : 1.0f);

    if (auto* rate = lfo3Section != nullptr
                         ? lfo3Section->getControlForParameter("lfo3Rate")
                         : nullptr)
        rate->setVisible(!lastLfo3Sync);

    if (lfo3DivisionKnob != nullptr)
        lfo3DivisionKnob->setVisible(lastLfo3Sync);

    setLfoPanelMode(
        (int)processor.apvts.state.getProperty("lfoPanel", 0), false);
    setEnvPanelMode(
        (int)processor.apvts.state.getProperty("envPanel", 0), false);

    applyNumbersMode();

    settingsOverlay = std::make_unique<GuiSettingsOverlay>(
        loadGuiSettingsTexts(uiSectionFile("settings.json")));
    settingsOverlay->onThemeSelected = [this](int index) { setTheme(index, true); };
    settingsOverlay->onTextStyleChanged =
        [this](float brightnessPercent, float saturationPercent,
               float tintHue)
        {
            const auto themeSuffix = juce::String(currentTheme);
            processor.apvts.state.setProperty(
                "textBrightness" + themeSuffix, brightnessPercent, nullptr);
            processor.apvts.state.setProperty(
                "textSaturation" + themeSuffix, saturationPercent, nullptr);
            processor.apvts.state.setProperty("textTint" + themeSuffix,
                                              tintHue, nullptr);
            setTheme(currentTheme, false);
            guiStateDirty = true;
        };
    settingsOverlay->onHighlightColorChanged =
        [this](int red, int green, int blue)
        {
            const auto themeSuffix = juce::String(currentTheme);
            const juce::Colour colour((juce::uint8) red, (juce::uint8) green,
                                      (juce::uint8) blue);
            processor.apvts.state.setProperty(
                "highlightColor" + themeSuffix,
                polytheme::colourToHexString(colour), nullptr);
            setTheme(currentTheme, false);
            guiStateDirty = true;
        };
    settingsOverlay->onHighlightFollowTextStyleChanged =
        [this](bool follow)
        {
            const auto themeSuffix = juce::String(currentTheme);
            processor.apvts.state.setProperty(
                "highlightFollowTextStyle" + themeSuffix, follow, nullptr);
            setTheme(currentTheme, false);
            guiStateDirty = true;
        };
    settingsOverlay->onBackdropColorChanged =
        [this](juce::Colour colour)
        {
            const auto themeSuffix = juce::String(currentTheme);
            processor.apvts.state.setProperty(
                "backdropColor" + themeSuffix,
                polytheme::colourToHexString(colour), nullptr);
            processor.apvts.state.removeProperty(
                "backdropBrightness" + themeSuffix, nullptr);
            processor.apvts.state.removeProperty(
                "backdropSaturation" + themeSuffix, nullptr);
            processor.apvts.state.removeProperty(
                "backdropTint" + themeSuffix, nullptr);
            setTheme(currentTheme, false);
            guiStateDirty = true;
        };
    settingsOverlay->onNumbersModeSelected =
        [this](int mode) { setNumbersMode(mode, true); };
    settingsOverlay->onAnimationModeSelected = [this](int mode)
    {
        animationMode = juce::jlimit(0, 2, mode);
        processor.apvts.state.setProperty("animationMode", animationMode,
                                          nullptr);
        applyGraphAnimationSettings();
        saveGuiState();
    };
    settingsOverlay->onTooltipsEnabledChanged = [this](bool enabled)
    {
        setTooltipsEnabled(enabled, true);
    };
    settingsOverlay->onMacroMidiAssignmentChanged =
        [this](int macro, int channel, int cc)
        {
            processor.setMacroMidiAssignment(macro, channel, cc);
            saveGuiState();
        };
    settingsOverlay->onClose = [this]
    {
        processor.apvts.state.setProperty("settingsOpen", false, nullptr);
        settingsOverlay->setVisible(false);
    };
    settingsOverlay->onRescan = [this]
    {
        // Rescan everything in the user folder: presets, tooltip texts,
        // tutorial text/images and UI/theme style from Documents/KLANG,
        // without rebuilding the plugin.
        loadControlTooltips();
        loadOpenSourceCredits();
        loadGuiState();
        setTheme(polytheme::themeFilm, false);
        const int guiNumbers = (int) processor.apvts.state.getProperty(
            "numbersMode", numbersMode);

        if (guiNumbers != numbersMode)
            setNumbersMode(guiNumbers, false);

        applyMonitorSettings(false);

        if (settingsOverlay != nullptr)
        {
            settingsOverlay->setState(currentTheme, numbersMode, animationMode,
                                  tooltipsEnabled);
            settingsOverlay->repaint();
        }

        syncMulticoreSettingsUi();
        content.repaint();
        refreshPresetList();

        if (tutorialImageViewer != nullptr)
            tutorialImageViewer->setVisible(false);

        const auto file = selectedPresetFile();

        if (file.existsAsFile() && presetFileChangedSinceLoad(file))
        {
            loadPreset(file);
        }
        else if (tutorialOverlay != nullptr && tutorialOverlay->isVisible())
        {
            tutorialOverlay->reloadCurrentTutorial();
        }
    };
    settingsOverlay->onOpenFolder = [this]
    {
        // Open the KLANG user folder root (Presets, Tutorials, Themes, ui).
        auto dir = presetDirectory().getParentDirectory();
        dir.createDirectory();
        dir.startAsProcess();
    };
    settingsOverlay->onMcpEnabledSelected = [this](bool enabled)
    {
        processor.setMcpEnabled(enabled);

        if (settingsOverlay != nullptr)
            settingsOverlay->setMcpState(processor.isMcpRunning(),
                                         processor.getMcpStatusText(),
                                         processor.getMcpUrl());
    };
    settingsOverlay->onMulticoreChanged = [this](int mode, int threads)
    {
        auto processorMode = MacroSixAudioProcessor::MulticoreMode::Off;

        if (mode == 1)
            processorMode = MacroSixAudioProcessor::MulticoreMode::Auto;
        else if (mode == 2)
            processorMode = MacroSixAudioProcessor::MulticoreMode::Manual;

        processor.setMulticoreConfig(processorMode, threads);
        syncMulticoreSettingsUi();
    };
    addChildComponent(*settingsOverlay);
    settingsOverlay->setVisible(false);
    settingsOverlay->setState(currentTheme, numbersMode, animationMode,
                                  tooltipsEnabled);
    settingsOverlay->setMcpState(processor.isMcpRunning(),
                                 processor.getMcpStatusText(),
                                 processor.getMcpUrl());
    syncMulticoreSettingsUi();
    syncMidiSettingsUi();
    updateSettingsRenderStatus();
    applyGraphAnimationSettings();

    auto versionText = juce::String(POLY_VERSION_STRING);

    if (versionText.endsWith(".0"))
        versionText = versionText.dropLastCharacters(2);

    settingsOverlay->setAboutInfo(juce::String("KLANG v") + versionText,
                                  "https://studiobischof.github.io/KLANG/");
    settingsOverlay->setUpdateUrl("https://studiobischof.github.io/KLANG/");
    {
        juce::Component::SafePointer<MacroSixEditor> safeThis(this);
        updateChecker.check(
            "studioBischof/KLANG", versionText,
            [safeThis](const juce::String& latestTag)
            {
                if (safeThis != nullptr && safeThis->settingsOverlay != nullptr)
                    safeThis->settingsOverlay->setUpdateAvailable(latestTag);
            });
    }
    loadOpenSourceCredits();

    masterFxOverlay = std::make_unique<MasterFxOverlay>(
        processor.apvts,
        [this] { return processor.peekOutputPeak(); },
        [this] { return processor.getCompressorAutoGain() ? 1 : 0; },
        [this](int on) { processor.setCompressorAutoGain(on != 0); },
        [this] { return processor.getTapeAutoGain() ? 1 : 0; },
        [this](int on) { processor.setTapeAutoGain(on != 0); },
        [this] { return processor.peekVoiceSumPeak(); },
        [this] { return processor.peekCompressorInputPeak(); },
        [this] { return processor.peekCompressorGainReductionDb(); });
    masterFxOverlay->onClose = [this]
    {
        processor.apvts.state.setProperty("masterFxOpen", false, nullptr);
        processor.setCompressorAutoGain(false);
        processor.setTapeAutoGain(false);

        if (irBrowser != nullptr && irBrowser->isVisible())
            irBrowser->close();

        if (masterFxOverlay != nullptr)
            masterFxOverlay->setVisible(false);

        // Restore the Multi live view / edit marks in the normal view
        // immediately after the overlay closes.
        tickMultiLive();

        if (multiEditSurface != nullptr)
            multiEditSurface->repaint();
    };
    masterFxOverlay->setTooltipTextProvider(
        [this](const juce::String& key)
        {
            const auto fromFile = controlTooltipText(key);

            if (fromFile.isNotEmpty())
                return fromFile;

            return defaultButtonTooltip(key);
        });
    masterFxOverlay->onShowIrMenu = [this] { showIrMenu(); };
    masterFxOverlay->onHistoryStep = [this](bool redo)
    {
        requestHistoryStep(redo);
    };
    masterFxOverlay->canHistoryStep = [this](bool redo)
    {
        auto* um = processor.apvts.undoManager;
        return um != nullptr && (redo ? um->canRedo() : um->canUndo());
    };
    masterFxOverlay->refreshHistoryButtons(true);
    addChildComponent(*masterFxOverlay);
    masterFxOverlay->setVisible(false);

    // MSEG LFO shape: panel preview (read-only) and the editor overlay.
    msegPreview = std::make_unique<MsegPreview>(processor);
    msegPreview->onOpen = [this](int lfoIndex) { openMsegEditor(lfoIndex); };
    content.addAndMakeVisible(*msegPreview);
    msegPreview->setVisible(false);

    msegEditorOverlay = std::make_unique<MsegEditorOverlay>(processor);
    msegEditorOverlay->menuLookAndFeel = [this]
    { return presetContextMenuLookAndFeel(); };
    msegEditorOverlay->onClose = [this]
    {
        grabKeyboardFocus();
        repaint();
    };
    addChildComponent(*msegEditorOverlay);
    msegEditorOverlay->setVisible(false);
    updateMsegPanelVisibility();

    multiEditSurface = std::make_unique<MultiEditSurface>(*this);
    addAndMakeVisible(*multiEditSurface);

    multiEditBar = std::make_unique<MultiEditBar>(*this);
    addChildComponent(*multiEditBar);
    multiEditBar->setVisible(false);

    {
        auto timer = std::make_unique<LambdaTimer>();
        timer->onTick = [this] { tickMultiLive(); };
        multiLiveTimer = std::move(timer);
    }

    tutorialOverlay = std::make_unique<TutorialOverlay>();
    tutorialOverlay->onClose = [this]
    {
        if (tutorialDocked)
            setTutorialDocked(false);

        if (tutorialOverlay != nullptr)
            tutorialOverlay->setVisible(false);

        if (tutorialImageViewer != nullptr)
            tutorialImageViewer->setVisible(false);
    };
    tutorialOverlay->onDockToggle = [this] { toggleTutorialDocked(); };
    addChildComponent(*tutorialOverlay);
    tutorialOverlay->setVisible(false);

    tutorialImageViewer = std::make_unique<TutorialImageViewer>();
    tutorialImageViewer->onClose = [this]
    {
        if (tutorialImageViewer != nullptr)
            tutorialImageViewer->setVisible(false);
    };
    addChildComponent(*tutorialImageViewer);
    tutorialImageViewer->setVisible(false);

    tutorialOverlay->onImageClicked =
        [this](std::shared_ptr<TutorialImage> image,
               const juce::String& description)
    {
        if (tutorialImageViewer != nullptr)
        {
            tutorialImageViewer->setBounds(overlayAreaBounds());
            tutorialImageViewer->showImage(std::move(image), description);
        }
    };

    // Double click on empty title-bar space toggles the fullscreen size. The
    // Size button is gone; this is the only entry point.
    content.onTitleBarDoubleClick = [this]
    {
        fullscreenButton.toggleFullscreen();
    };

    startTimer(150);
    syncModMatrixSlots();

    // Register hover explanations for every control that carries a tooltip
    // key (parameter controls from the JSON sections and the direct editor
    // controls). Texts come from Documents/KLANG/Tooltips.json.
    registerControlTooltipAnchors();
    applyTooltipSetting();

    resized();
    // The host can restore a project state (with an older theme value) while
    // the editor is being built. Remember the generation before reading the
    // global GUI state and re-apply it here so the user's gui-state.json wins
    // over the host state; a later restore is handled by syncPresetSelection().
    for (int attempt = 0; attempt < 2; ++attempt)
    {
        lastHostStateGeneration = processor.getHostStateGeneration();
        loadGuiState();
        // KLANG is Film-only: legacy theme values are migrated on load.
        setTheme(polytheme::themeFilm, false);
        applyMonitorSettings(false);

        if (processor.getHostStateGeneration() == lastHostStateGeneration)
            break;
    }
    saveGuiState();

    if ((bool) processor.apvts.state.getProperty("masterFxOpen", false))
    {
        masterFxOverlay->setBounds(overlayAreaBounds());
        masterFxOverlay->setVisible(true);
        masterFxOverlay->toFront(true);

    }

    if ((bool) processor.apvts.state.getProperty("settingsOpen", false))
    {
        settingsOverlay->setBounds(overlayAreaBounds());
        settingsOverlay->setVisible(true);
        settingsOverlay->toFront(true);

    }

    const auto storedPreset =
        processor.apvts.state.getProperty("preset", "").toString();

    if (storedPreset.isNotEmpty())
    {
        selectPresetByName(storedPreset);
    }
    else if (processor.shouldSelectDefaultPreset())
    {
        const auto initFile = presetDirectory().getChildFile("Init.xml");

        if (selectPresetByName(initFile.getFileName()))
            processor.apvts.state.setProperty(
                "preset", initFile.getFileName(), nullptr);
    }

    lastPresetProperty =
        processor.apvts.state.getProperty("preset", "").toString();
    rememberLoadedPresetFile(selectedPresetFile());
    syncTutorialOverlayFromState();
    restoreSaveDialogFromState();

    // Hover arrow keys: content takes keyboard focus while an arrow-operable
    // control is hovered and routes Up/Down/Left/Right to it.
    content.onKeyPressed = [this](const juce::KeyPress& key)
    {
        if (key.getKeyCode() == juce::KeyPress::tabKey)
            return handleTabKey(key.getModifiers().isShiftDown());

        if (dispatchTabFocusKey(key))
            return true;

        return dispatchHoverArrowKey(key);
    };
    addMouseListener(&focusMouseListener, true);
    juce::Desktop::getInstance().addGlobalMouseListener(&hoverArrowMouseListener);
}

MacroSixEditor::~MacroSixEditor()
{
    filmAnimationTimer.stopTimer();
    stopTimer();
    juce::Desktop::getInstance().removeGlobalMouseListener(&hoverArrowMouseListener);
    content.onKeyPressed = nullptr;
    hoverArrowTarget = nullptr;
    hoverArrowRememberedFocus = nullptr;

    try
    {
        processor.setCompressorAutoGain(false);
        processor.setTapeAutoGain(false);

        if (ModelComboBox::globalHookOwner == this)
        {
            ModelComboBox::globalPopupHook = nullptr;
            ModelComboBox::globalHookOwner = nullptr;
        }

        // Detach the GL context first: everything it paints must still be alive.
#if KLANG_CRT_GPU
        monitorGLEffect.reset();
#endif
        // Detach the CPU effect (CRT or Film) before its member is destroyed.
        setComponentEffect(nullptr);

        if (activeSaveDialogMode != 0 && presetDialog != nullptr)
            persistSaveDialogState();

        // Flush a style change that happened right before the editor closed.
        if (guiStateDirty)
            saveGuiState();
    }
    catch (...)
    {
        // A destructor must not propagate exceptions into the host.
        juce::Logger::writeToLog("MacroSixEditor destructor: exception ignored");
    }
}

juce::var MacroSixEditor::dumpLayout() const
{
    std::vector<juce::var> all;

    auto add = [&all](const std::unique_ptr<UiSectionBuilder>& section)
    {
        if (section != nullptr)
            all.push_back(section->dumpLayout());
    };

    add(macroOscSection);
    add(scopeSection);
    add(filterSection);
    add(filterModsSection);
    add(filterEnvSection);
    add(auxEnvSection);
    add(ampEnvSection);
    add(lfoSection);
    add(lfo2Section);
    add(lfo3Section);
    add(modMatrixSection);
    add(voicesSection);
    add(ampSection);

    std::sort(all.begin(), all.end(), [](const juce::var& a, const juce::var& b)
    {
        const auto ra = layoutFrameOf(a);
        const auto rb = layoutFrameOf(b);
        return ra.getX() != rb.getX() ? ra.getX() < rb.getX()
                                      : ra.getY() < rb.getY();
    });

    std::vector<juce::var> visible;

    for (const auto& entry : all)
    {
        auto* obj = entry.getDynamicObject();

        if (obj != nullptr && (bool) obj->getProperty("visible")
            && ! layoutFrameOf(entry).isEmpty())
            visible.push_back(entry);
    }

    juce::Array<juce::var> columns;

    for (size_t i = 0; i < visible.size();)
    {
        const auto firstFrame = layoutFrameOf(visible[i]);
        const int x = firstFrame.getX();

        juce::Array<juce::var> ids, heights, gaps;
        int top = firstFrame.getY();
        int bottom = firstFrame.getBottom();
        int width = firstFrame.getWidth();
        int previousBottom = 0;
        bool first = true;

        while (i < visible.size() && layoutFrameOf(visible[i]).getX() == x)
        {
            const auto& entry = visible[i];
            const auto frame = layoutFrameOf(entry);
            auto* obj = entry.getDynamicObject();

            ids.add(obj->getProperty("id"));
            heights.add(frame.getHeight());

            if (! first)
                gaps.add(frame.getY() - previousBottom);

            previousBottom = frame.getBottom();
            bottom = juce::jmax(bottom, frame.getBottom());
            width = juce::jmax(width, frame.getWidth());
            first = false;
            ++i;
        }

        auto* column = new juce::DynamicObject();
        column->setProperty("x", x);
        column->setProperty("width", width);
        column->setProperty("top", top);
        column->setProperty("bottom", bottom);
        column->setProperty("sections", ids);
        column->setProperty("heights", heights);
        column->setProperty("gaps", gaps);
        columns.add(juce::var(column));
    }

    auto* root = new juce::DynamicObject();
    juce::Array<juce::var> editor;
    editor.add(getWidth());
    editor.add(getHeight());
    root->setProperty("editor", editor);
    root->setProperty("theme", polytheme::activeTheme);
    root->setProperty("schemaVersion", polyui::uiSchemaVersion);

    juce::Array<juce::var> sections;
    for (const auto& entry : visible)
        sections.add(entry);

    root->setProperty("sections", sections);
    root->setProperty("columns", columns);
    return juce::var(root);
}

juce::var MacroSixEditor::dumpInteraction() const
{
    juce::Array<juce::var> components;

    std::function<void(const juce::Component&)> walk =
        [&](const juce::Component& component)
    {
        auto* obj = new juce::DynamicObject();
        obj->setProperty("type", componentTypeName(component));
        obj->setProperty("name", component.getName());
        obj->setProperty("visible", component.isVisible());
        obj->setProperty("enabled", component.isEnabled());
        obj->setProperty("standard",
                         polyui::interaction::isStandardInteractive(component));
        obj->setProperty("kind",
                         polyui::interaction::standardKindName(component));
        obj->setProperty("declared",
                         polyui::interaction::isDeclared(component));
        obj->setProperty("cursor",
                         polyui::interaction::actualCursorName(component));
        obj->setProperty("hover",
                         polyui::interaction::hoverName(component));

        if (component.isVisible())
        {
            if (auto handler =
                    const_cast<juce::Component&>(component)
                        .createAccessibilityHandler())
            {
                obj->setProperty("a11yTitle", handler->getTitle());
                obj->setProperty("a11yDescription",
                                 handler->getDescription());
                obj->setProperty("a11yRole", (int) handler->getRole());
                obj->setProperty("a11yHasValue",
                                 handler->getValueInterface() != nullptr);
                obj->setProperty(
                    "a11yPress",
                    handler->getActions().contains(
                        juce::AccessibilityActionType::press));
            }
        }

        const auto bounds = component.getBounds();
        juce::Array<juce::var> rect;
        rect.add(bounds.getX());
        rect.add(bounds.getY());
        rect.add(bounds.getWidth());
        rect.add(bounds.getHeight());
        obj->setProperty("bounds", rect);

        components.add(juce::var(obj));

        for (int i = 0; i < component.getNumChildComponents(); ++i)
            if (auto* child = component.getChildComponent(i))
                walk(*child);
    };

    walk(*this);

    auto* root = new juce::DynamicObject();
    root->setProperty("components", components);
    return juce::var(root);
}

void MacroSixEditor::setFilmPostProcessForSnapshot(bool enabled)
{
    if (enabled)
    {
        applyMonitorSettings(false);
        return;
    }

    filmCpuOverlayEnabled = false;
    filmEffect.setEnabled(false);
    setComponentEffect(nullptr);
    repaint();
}

void MacroSixEditor::setThemeForSnapshot(int index)
{
    juce::ignoreUnused(index);
    // Snapshots document the full Film reference (glow + grain even though
    // they render through the CPU path).
    filmSnapshotMode = true;
    setTheme(polytheme::themeFilm, false);

    // Snapshots must be deterministic: pin the film intro at full opacity
    // instead of depending on how much real time the 150 ms fade has run.
    filmIntroProgress = 1.0f;
    filmIntroActive = false;
    filmIntroPlayed = true; // pin: visibility/timer must not re-zero it
    filmIntroElapsedMs = 0.0;
    filmIntroLastMs = 0.0;
    stopFilmAnimationClock();
    filmEffect.setIntroProgress(1.0f);
#if KLANG_CRT_GPU
    if (monitorGLEffect != nullptr)
        monitorGLEffect->setFilmIntro(1.0f);
#endif
    startTimer(150);
}

void MacroSixEditor::showModelListForSnapshot()
{
    showFilmModelList();
    filmHaloAmount = filmHaloTarget;
    applyFilmHaloNow();
}

void MacroSixEditor::showPresetListForSnapshot()
{
    showPresetMenu();
    filmHaloAmount = filmHaloTarget;
    applyFilmHaloNow();
}

void MacroSixEditor::refreshLevelMeterForSnapshot()
{
    if (auto* meter = dynamic_cast<polyui::PolyLevelMeter*>(levelMeter.get()))
        meter->refreshFromPeak();
}

void MacroSixEditor::refreshGraphDisplaysForSnapshot()
{
    if (filterResponseGraph != nullptr)
        filterResponseGraph->refreshSpectrum();

    for (auto* graph : { filterEnvGraph.get(), auxEnvGraph.get(),
                         ampEnvGraph.get() })
        if (graph != nullptr)
            graph->refreshFromParameters();
}

void MacroSixEditor::applyGraphAnimationSettings()
{
    animationMode = juce::jlimit(
        0, 2, (int)processor.apvts.state.getProperty("animationMode", 2));

    const auto applyGraph = [this](const char* key,
                                   auto* graph) -> void
    {
        if (graph == nullptr)
            return;

        const bool iconState =
            (bool) processor.apvts.state.getProperty(key, false);
        graph->setIconMode(animationMode == 2);
        graph->setAnimationEnabled(
            animationMode == 1 || (animationMode == 2 && iconState));
    };

    applyGraph("filterAnim", filterResponseGraph.get());
    applyGraph("filterEnvAnim", filterEnvGraph.get());
    applyGraph("auxEnvAnim", auxEnvGraph.get());
    applyGraph("ampEnvAnim", ampEnvGraph.get());

    if (settingsOverlay != nullptr)
        settingsOverlay->setState(currentTheme, numbersMode, animationMode,
                                  tooltipsEnabled);
}

void MacroSixEditor::setTheme(int index, bool saveToState)
{
    juce::ignoreUnused(index);
    currentTheme = polytheme::themeFilm;

    // First setTheme() enters Film (and switches the canvas to 1388 x 748);
    // all later calls are re-applies of the fixed Film palette.
    const bool wasFilmLook = filmThemeApplied;

    applyEditorPalette(currentTheme);
    filmThemeApplied = true;
    applyFilmFonts(*this, filmFontBackups);
    subtitleLabel.setText("MI INSPIRED POLYPHONIC SYNTHESIZER",
                          juce::dontSendNotification);

    // Prototype header typography at native size (22 px wordmark,
    // 14 px Medium subtitle/history captions).
    titleLabel.setFont(klangfont::filmLabelFont(
        klangtheme::film::typography::headerTitleScale, true, 0.01f));
    subtitleLabel.setFont(klangfont::filmLabelMediumFont(
        klangtheme::film::typography::headerSubtitleScale, 0.12f));
    undoLabel.setFont(klangfont::filmLabelMediumFont(
        klangtheme::film::typography::headerControlScale, 0.03f));
    redoLabel.setFont(klangfont::filmLabelMediumFont(
        klangtheme::film::typography::headerControlScale, 0.03f));
    // Film: the preset previous/next arrows are the two framed buttons left
    // of the field; the title itself has no Undo/Redo captions.
    undoLabel.setVisible(false);
    redoLabel.setVisible(false);

    refreshEditorLookAndFeel(*this);

    if (! wasFilmLook)
        resized();

    if (auto* constrainer = getConstrainer();
        constrainer != nullptr && ! tutorialDocked)
        constrainer->setFixedAspectRatio(
            (double) klangtheme::film::layout::editorWidth
                / (double) klangtheme::film::layout::editorHeight);

    // Film uses the 1388 x 748 prototype canvas: resize the editor window
    // when entering it (only from the exact design size, so a manually
    // enlarged window is left alone). setSize re-enters resized() with the
    // new design size.
    if (! wasFilmLook
        && (getWidth() != klangtheme::film::layout::editorWidth
            || getHeight() != klangtheme::film::layout::editorHeight))
        setSize(klangtheme::film::layout::editorWidth,
                klangtheme::film::layout::editorHeight);

    if (saveToState)
        processor.apvts.state.setProperty("theme", currentTheme, nullptr);

    // Entering Film: reset the intro BEFORE applyTheme() so no
    // applyMonitorSettings path can push the stale progress 1.0 into the
    // film effect (first-frame flash). The fade-in is one-shot per plug-in
    // instance; reopening the editor window starts at full opacity.
    bool startIntroOnEnter = false;

    if (! wasFilmLook)
    {
        if (processor.claimFilmIntroOnce())
        {
            startIntroOnEnter = true;
            filmIntroPlayed = false;
            filmIntroActive = false;
            filmIntroElapsedMs = 0.0;
            filmIntroLastMs = 0.0;
            filmIntroProgress = 0.0f;

            if (filmEffect.isEnabled())
                filmEffect.setIntroProgress(0.0f);
#if KLANG_CRT_GPU
            if (monitorGLEffect != nullptr)
                monitorGLEffect->setFilmIntro(0.0f);
#endif
        }
        else
        {
            filmIntroPlayed = true;
            filmIntroActive = false;
            filmIntroElapsedMs = 0.0;
            filmIntroLastMs = 0.0;
            filmIntroProgress = 1.0f;

            if (filmEffect.isEnabled())
                filmEffect.setIntroProgress(1.0f);
#if KLANG_CRT_GPU
            if (monitorGLEffect != nullptr)
                monitorGLEffect->setFilmIntro(1.0f);
#endif
        }
    }

    applyTheme();

    if (startIntroOnEnter)
    {
        // Start now if already showing; otherwise the paint/visibility
        // trigger starts it (see paint()).
        if (isShowing() && isVisible())
            startFilmIntro();
        else
            startFilmAnimationClock();
    }

    if (saveToState)
        saveGuiState();
}

void MacroSixEditor::applyTheme()
{
    styleComponentForTheme(content);

    // Per-theme CRT settings: pick up this theme's monitor look before the
    // overlay fills its sliders from the cached values.
    applyMonitorSettings(false);

    if (settingsOverlay != nullptr)
    {
        styleComponentForTheme(*settingsOverlay);
        settingsOverlay->setState(currentTheme, numbersMode, animationMode,
                                  tooltipsEnabled);
        // Theme switches can change the compact/segmented button layout.
        settingsOverlay->resized();
        settingsOverlay->repaint();
    }

    if (masterFxOverlay != nullptr)
    {
        styleComponentForTheme(*masterFxOverlay);
        masterFxOverlay->refreshHistoryButtons(true);
        masterFxOverlay->repaint();
    }

    if (tutorialOverlay != nullptr)
    {
        styleComponentForTheme(*tutorialOverlay);
        tutorialOverlay->applyTheme();
        tutorialOverlay->repaint();
    }

    if (tutorialImageViewer != nullptr)
    {
        tutorialImageViewer->applyTheme();
        tutorialImageViewer->repaint();
    }

    // The dialog is a sibling of the content, so it needs its colours updated
    // explicitly when the theme changes.
    if (presetDialog != nullptr)
    {
        presetDialog->applyTheme();
        presetDialog->repaint();
    }

    // The browser paints from the polytheme globals, so a repaint applies a
    // theme switch without rebuilding the list.
    if (presetBrowser != nullptr)
        presetBrowser->applyTheme();

    if (filterBrowser != nullptr)
        filterBrowser->applyTheme();

    if (modelBrowser != nullptr)
        modelBrowser->applyTheme();

    if (choiceBrowser != nullptr)
        choiceBrowser->applyTheme();

    if (seqPatternBrowser != nullptr)
        seqPatternBrowser->applyTheme();

    if (modBrowser != nullptr)
        modBrowser->applyTheme();

    if (irBrowser != nullptr)
        irBrowser->applyTheme();

    if (inputCurveSourceBrowser != nullptr)
        inputCurveSourceBrowser->applyTheme();

    if (filterResponseGraph != nullptr)
    {
        filterResponseGraph->resized();
        filterResponseGraph->repaint();
    }

    for (auto* graph : { filterEnvGraph.get(), auxEnvGraph.get(),
                         ampEnvGraph.get() })
        if (graph != nullptr)
        {
            graph->resized();
            graph->repaint();
        }

    // Role-specific label colours.
    titleLabel.setColour(juce::Label::textColourId, accent);
    subtitleLabel.setColour(juce::Label::textColourId, dimText);
    const auto historyCaptionColour = roles::accentStrong();
    undoLabel.setColour(juce::Label::textColourId, historyCaptionColour);
    redoLabel.setColour(juce::Label::textColourId, historyCaptionColour);
    erMixValueLabel.setColour(juce::Label::textColourId,
                              klangtheme::film::whitePrimary());

    for (auto& label : sectionLabels)
        label.setColour(juce::Label::textColourId, accent);

    tuningLabel.setColour(juce::Label::textColourId, accent);
    masterTitle.setColour(juce::Label::textColourId, accent);
    harmonicsTitle.setColour(juce::Label::textColourId, accent);
    timbreTitle.setColour(juce::Label::textColourId, accent);
    morphTitle.setColour(juce::Label::textColourId, accent);

    for (auto& label : macroSlotTitle)
        label.setColour(juce::Label::textColourId, accent);

    macroTuningLabel.setColour(juce::Label::textColourId, accent);
    noiseTiltCaption.setColour(juce::Label::textColourId, accent);

    modSourceHeader.setColour(juce::Label::textColourId, accent);
    modDestHeader.setColour(juce::Label::textColourId, accent);
    modAmountHeader.setColour(juce::Label::textColourId, accent);

    presetBox.setColour(juce::ComboBox::textColourId, text);
    presetBox.setTextWhenNothingSelected(presetFiles.empty() ? "No presets" : "Presets");
    presetBox.setSelectedId(presetBox.getSelectedId(),
                            juce::dontSendNotification);

    auto& lf = squareLookAndFeel();
    lf.setColour(juce::ComboBox::textColourId, text);
    lf.setColour(juce::ComboBox::backgroundColourId, control);
    lf.setColour(juce::ComboBox::outlineColourId, outline);
    lf.setColour(juce::ComboBox::arrowColourId, accent);
    // Native context menus keep the plain palette fill, unaffected by the
    // fill brightness styling, so they stay readable on every theme.
    lf.setColour(juce::PopupMenu::backgroundColourId, roles::menuFill());
    lf.setColour(juce::PopupMenu::textColourId, text);
    lf.setColour(juce::PopupMenu::highlightedBackgroundColourId,
                 roles::accentSubtle());
    lf.setColour(juce::PopupMenu::highlightedTextColourId, text);
    lf.setColour(juce::PopupMenu::headerTextColourId, dimText);

    if (scope != nullptr)
        scope->repaint();

    if (levelMeter != nullptr)
        levelMeter->repaint();

    updateHistoryButtons();

    applyFilmFonts(*this, filmFontBackups);

    content.repaint();
    repaint();
}

bool MacroSixEditor::isFilmCpuFallbackActive() const
{
    if (filmSnapshotMode)
        return false;

#if KLANG_CRT_GPU
    return filmCpuFallbackForced || ! monitorGpu;
#else
    return true;
#endif
}

void MacroSixEditor::updateSettingsRenderStatus()
{
    if (settingsOverlay != nullptr)
        settingsOverlay->setFilmRendererStatus(isFilmCpuFallbackActive(),
                                               filmCpuFallbackForced);
}

void MacroSixEditor::applyMonitorSettings(bool saveState)
{
    juce::ignoreUnused(saveState);

    // Film post-process (white glow + static grain). CPU fallback (GPU
    // unavailable, compiled off or forced in gui-state.json): deliberately
    // simpler look - static background grain only, no bloom/glow, no
    // dropdown halo. Snapshots keep the full CPU reference so documentation
    // still shows the GPU design.
    const float grain = klangtheme::film::grain::opacity;
    const float whiteGlow = klangtheme::film::glow::defaultWhiteFactor;
    const bool cpuFallback = isFilmCpuFallbackActive() && ! filmSnapshotMode;

    if (cpuFallback)
    {
#if KLANG_CRT_GPU
        monitorGLEffect.reset();
#endif
        filmGpuSwitched = false;
        filmEffect.setEnabled(false);
        filmCpuOverlayEnabled = true;
        ensureFilmCpuGrainOverlay();
        setComponentEffect(nullptr);
        updateSettingsRenderStatus();
        repaint();
        return;
    }

    filmCpuOverlayEnabled = false;

#if KLANG_CRT_GPU
    if (monitorGpu && isShowing())
    {
        ensureGpuMonitorEffect();

        if (monitorGLEffect != nullptr)
        {
            monitorGLEffect->setBackgroundColour(klangtheme::film::colour::bg);
            monitorGLEffect->setFilmParameters(true, grain, whiteGlow);
            monitorGLEffect->setFilmIntro(filmIntroProgress);
            monitorGLEffect->setFilmHalo(filmHaloRectDesign,
                                         filmHaloRectDesign2,
                                         filmHaloAmount);
            monitorGLEffect->setEnabled(true);

            if (monitorGLEffect->isContextReady()
                && monitorGLEffect->hasPresentedFrame())
            {
                filmEffect.setEnabled(false);
                filmGpuSwitched = true;
                setComponentEffect(nullptr);
                updateSettingsRenderStatus();
                repaint();
                return;
            }

            // GL still warming up (context ready != first frame presented):
            // keep the CPU film effect (below) running so the intro fade is
            // visible from the first shown frame; hand over only once a
            // frame was presented.
        }
    }
    else
    {
        monitorGLEffect.reset();
        filmGpuSwitched = false;
    }
#endif
    filmGpuSwitched = false;
    filmEffect.setGrainOpacity(grain);
    filmEffect.setWhiteGlow(whiteGlow);
    filmEffect.setIntroProgress(filmIntroProgress);
    filmEffect.setEnabled(true);
    setComponentEffect(&filmEffect);
    updateSettingsRenderStatus();
    repaint();
}

#if KLANG_CRT_GPU
void MacroSixEditor::ensureGpuMonitorEffect()
{
    if (filmCpuFallbackForced || ! monitorGpu || ! isShowing())
        return;

    if (monitorGLEffect != nullptr)
    {
        // Hand over from the CPU film effect once the GL context is ready
        // AND has presented a frame (the CPU pass keeps showing the intro
        // fade during warmup; context-ready alone precedes the first
        // presented frame by the whole shader-compile/swap phase).
        if (! filmGpuSwitched
            && monitorGLEffect->isContextReady()
            && monitorGLEffect->hasPresentedFrame())
        {
            monitorGLEffect->setFilmIntro(filmIntroProgress);
            monitorGLEffect->setFilmHalo(filmHaloRectDesign,
                                         filmHaloRectDesign2, filmHaloAmount);
            filmEffect.setEnabled(false);
            filmGpuSwitched = true;
            setComponentEffect(nullptr);
            repaint();
        }

        return;
    }

    // A fresh context can only come up once the window is on screen; the
    // timer fallback starts counting from here.
    monitorGLEffect = std::make_unique<polyui::MonitorEffectGL>(*this);

    {
        const float designScale = juce::jmax(0.01f, contentScale());
        monitorGLEffect->setFilmDesignSize(
            (float) getWidth() / designScale,
            (float) getHeight() / designScale);
    }

    monitorGLEffect->setBackgroundColour(klangtheme::film::colour::bg);
    monitorGLEffect->setFilmParameters(
        true, klangtheme::film::grain::opacity,
        klangtheme::film::glow::defaultWhiteFactor);
    monitorGLEffect->setFilmIntro(filmIntroProgress);
    monitorGLEffect->setFilmHalo(filmHaloRectDesign, filmHaloRectDesign2,
                                 filmHaloAmount);
    monitorGLEffect->setEnabled(true);

    // NOTE: the CPU film effect stays attached while the GL context warms up
    // (see the existing-object branch above); handing over immediately would
    // lose the intro fade entirely.

    gpuStartedAt = juce::Time::getMillisecondCounterHiRes();
}
#endif

void MacroSixEditor::applyTooltipSetting()
{
    if (hoverExplanationTips != nullptr)
        hoverExplanationTips->setEnabled(tooltipsEnabled);

    if (masterFxOverlay != nullptr)
        masterFxOverlay->setExplanationTipsEnabled(tooltipsEnabled);

    for (auto* browser :
         { presetBrowser.get(), filterBrowser.get(), modelBrowser.get(),
           choiceBrowser.get(), seqPatternBrowser.get(), modBrowser.get(),
           irBrowser.get(), inputCurveSourceBrowser.get() })
        if (browser != nullptr)
            browser->setExplanationTipsEnabled(tooltipsEnabled);
}

void MacroSixEditor::syncMidiSettingsUi()
{
    if (settingsOverlay == nullptr)
        return;

    const std::array<int, 3> channels{
        processor.getMacroMidiChannel(0), processor.getMacroMidiChannel(1),
        processor.getMacroMidiChannel(2) };
    const std::array<int, 3> ccs{ processor.getMacroMidiCC(0),
                                  processor.getMacroMidiCC(1),
                                  processor.getMacroMidiCC(2) };
    settingsOverlay->setMacroMidiAssignments(channels, ccs);
}

void MacroSixEditor::setTooltipsEnabled(bool enabled, bool saveToState)
{
    tooltipsEnabled = enabled;

    if (saveToState)
        processor.apvts.state.setProperty("tooltipsEnabled", tooltipsEnabled,
                                          nullptr);

    applyTooltipSetting();

    if (settingsOverlay != nullptr)
        settingsOverlay->setState(currentTheme, numbersMode, animationMode,
                                  tooltipsEnabled);

    if (saveToState)
        saveGuiState();
}

void MacroSixEditor::setNumbersMode(int mode, bool saveToState)
{
    numbersMode = juce::jlimit(0, 1, mode);

    if (saveToState)
        processor.apvts.state.setProperty("numbersMode", numbersMode, nullptr);

    applyNumbersMode();

    if (settingsOverlay != nullptr)
        settingsOverlay->setState(currentTheme, numbersMode, animationMode,
                                  tooltipsEnabled);

    if (saveToState)
        saveGuiState();
}

juce::File MacroSixEditor::controlTooltipsFile() const
{
    auto dir = juce::File::getSpecialLocation(juce::File::userDocumentsDirectory)
                   .getChildFile("KLANG");
    dir.createDirectory();
    return dir.getChildFile("Tooltips.json");
}

void MacroSixEditor::installControlTooltipsTemplate()
{
    const auto file = controlTooltipsFile();
    const bool fileExists = file.existsAsFile();
    juce::var parsed;

    if (fileExists)
    {
        parsed = juce::JSON::parse(file.loadFileAsString());

        // Never overwrite an unreadable user file; loadControlTooltips()
        // falls back to the built-in texts in that case.
        if (parsed.getDynamicObject() == nullptr)
            return;
    }
    else
    {
        parsed = juce::var(new juce::DynamicObject());
    }

    auto* object = parsed.getDynamicObject();
    bool changed = ! fileExists;

    const auto setIfMissing = [&](const juce::String& key,
                                  const juce::String& value)
    {
        if (! object->hasProperty(key))
        {
            object->setProperty(key, value);
            changed = true;
        }
    };

    setIfMissing(
        "_readme",
        "KLANG control tooltips. Add text to any control/parameter ID below. "
        "Keys starting with _ are ignored. Press Rescan Folder in Settings to "
        "reload this file without rebuilding the plugin.");
    setIfMissing(
        "_filterTooltipKeys",
        "Filter dropdown tooltips: filterType.<0-15> is the character "
        "sentence; filterType.<type>.art.<index> is the note for the selected "
        "art (index follows the art parameter choice order); "
        "ladderSubtype.<0-5> describes the LP Vintage Ladder types. Leave a "
        "value empty to use the built-in default.");
    setIfMissing(
        "_modTooltipKeys",
        "Mod-matrix entry tooltips use the full choice name after the prefix: "
        "modSource.<name> (for example modSource.Ctrl/AT) and "
        "modDest.<name> (for example modDest.Osc/Coarse). Leave a value empty "
        "to use the built-in default.");

    for (auto* parameter : processor.getParameters())
        if (auto* withId =
                dynamic_cast<juce::AudioProcessorParameterWithID*>(parameter))
            if (withId->paramID.isNotEmpty())
                setIfMissing(withId->paramID, juce::String());

    static const char* manualKeys[] = {
        "preset", "save", "saveAs", "undo", "redo", "prevPreset",
        "nextPreset", "settings", "latch", "kill", "masterFxSwitch",
        "erEnabled", "compEnabled", "tapeEnabled", "fxTitle", "glide",
        "glideAlways", "seqSync", "seqSteps", "modAdd", "theme",
        "filterSubtype", "lfoFree", "lfoMode", "lfoSync", "lfo2Free",
        "lfo2Mode", "lfo2Sync", "lfo3Free", "lfo3Mode", "lfo3Sync",
        "seqRange", "seqRate", "seqDivision", "seqPattern"
    };

    for (auto* key : manualKeys)
        setIfMissing(key, juce::String());

    const auto setDefaultIfEmpty = [&](const char* key)
    {
        const juce::String value = defaultButtonTooltip(key);

        if (value.isEmpty())
            return;

        if (! object->hasProperty(key)
            || object->getProperty(key).toString().trim().isEmpty())
        {
            object->setProperty(key, value);
            changed = true;
        }
    };

    for (auto* key :
         { "detune", "spread", "ampVolume", "ampSat", "sumVolume", "gain",
           "irPreDelay", "irLowCut",
           "irMix", "compThrMid", "compRatioMid", "compAttackMid",
           "compReleaseMid", "compMakeupMid", "tapeInGain", "tapeSaturation",
           "tapeDrive", "tapeBias", "tapeOutGain", "wowDepth", "wowRate",
           "wowDivision", "wowVariance", "wowDrift", "flutterDepth",
           "flutterRate", "flutterDivision", "oscTrigger", "stealMode",
           "glideOff", "glide", "glideAlways", "latch", "kill", "filterMode",
           "seqSync", "seqNotesMode", "seqSteps", "lfoMode", "lfo2Mode",
           "lfo3Mode", "lfoSync", "lfo2Sync", "lfo3Sync", "lfoFree",
           "lfo2Free", "lfo3Free" })
        setDefaultIfEmpty(key);

    // Filter-type and art tooltips are plain entries in the same file.
    for (int type = 0; type < 16; ++type)
    {
        const juce::String baseKey = "filterType." + juce::String(type);
        setIfMissing(baseKey, juce::String(filterTypeCharacter(type)));

        if (type == 1)
        {
            // LP Vintage Ladder uses ladderSubtype.<0-5> below. Drop the
            // earlier auto-generated per-art keys if they are still untouched
            // defaults, so the file has only one editable source per entry.
            for (int art = 0; art < 6; ++art)
            {
                const auto oldKey =
                    baseKey + ".art." + juce::String(art);

                if (object->hasProperty(oldKey)
                    && object->getProperty(oldKey).toString()
                           == juce::String(filterArtNote(1, art)))
                {
                    object->removeProperty(oldKey);
                    changed = true;
                }
            }

            continue;
        }

        int artCount = 0;

        if (const auto* artChoice = dynamic_cast<juce::AudioParameterChoice*>(
                processor.apvts.getParameter(filterArtParameterId(type))))
            artCount = artChoice->choices.size();

        for (int art = 0; art < artCount; ++art)
        {
            const auto note = filterArtNote(type, art);

            if (note.isNotEmpty())
                setIfMissing(baseKey + ".art." + juce::String(art), note);
        }
    }

    for (int subtype = 0; subtype < 6; ++subtype)
    {
        const auto text = defaultLadderSubtypeTooltip(subtype);

        if (text.isNotEmpty())
            setIfMissing("ladderSubtype." + juce::String(subtype), text);
    }

    for (auto* paramId : { "envMode", "auxEnvMode", "ampEnvMode" })
        for (int mode = 0; mode < 4; ++mode)
            setIfMissing(juce::String(paramId) + "." + juce::String(mode),
                         defaultEnvModeTooltip(mode));

    for (int model = 0; model < 5; ++model)
        setIfMissing("irModel." + juce::String(model),
                     defaultIrModelTooltip(model));

    for (int choice = 0; choice < 3; ++choice)
    {
        setIfMissing("noiseColor." + juce::String(choice),
                     defaultNoiseColorTooltip(choice));
        setIfMissing("noiseFilterMode." + juce::String(choice),
                     defaultNoiseFilterModeTooltip(choice));
    }

    for (auto* paramId : { "mod1Source", "mod1Dest" })
    {
        const auto prefix = juce::String(paramId).endsWith("Dest")
                                ? juce::String("modDest.")
                                : juce::String("modSource.");

        if (const auto* choice = dynamic_cast<juce::AudioParameterChoice*>(
                processor.apvts.getParameter(paramId)))
        {
            const auto names = choice->getAllValueStrings();

            for (const auto& full : names)
            {
                const auto value = defaultModEntryTooltip(full);

                if (value.isNotEmpty())
                    setIfMissing(prefix + full, value);
            }
        }
    }

    if (changed)
        file.replaceWithText(juce::JSON::toString(parsed, false));
}

void MacroSixEditor::loadControlTooltips()
{
    installControlTooltipsTemplate();
    controlTooltips.clear();

    const auto file = controlTooltipsFile();
    const auto parsed = juce::JSON::parse(file.loadFileAsString());

    if (auto* object = parsed.getDynamicObject())
        for (const auto& property : object->getProperties())
        {
            const auto key = property.name.toString().trim();

            if (key.isEmpty() || key.startsWithChar('_'))
                continue;

            const auto value = property.value.toString().trim();

            if (value.isNotEmpty())
                controlTooltips[key] = value;
        }
}

juce::String MacroSixEditor::controlTooltipText(const juce::String& key) const
{
    const auto found = controlTooltips.find(key);
    return found != controlTooltips.end() ? found->second : juce::String();
}

juce::String MacroSixEditor::ladderSubtypeTooltipText(int subtypeIndex) const
{
    const int index = juce::jlimit(0, 5, subtypeIndex);
    const auto fromFile =
        controlTooltipText("ladderSubtype." + juce::String(index));

    if (fromFile.isNotEmpty())
        return fromFile;

    return defaultLadderSubtypeTooltip(index);
}

juce::String MacroSixEditor::envModeTooltipText(
    const juce::String& paramId, int modeIndex) const
{
    const int index = juce::jlimit(0, 3, modeIndex);
    const auto fromFile =
        controlTooltipText(paramId + "." + juce::String(index));

    if (fromFile.isNotEmpty())
        return fromFile;

    return defaultEnvModeTooltip(index);
}

juce::String MacroSixEditor::noiseChoiceTooltipText(
    const juce::String& paramId, int choiceIndex) const
{
    const int index = juce::jlimit(0, 2, choiceIndex);
    const auto fromFile =
        controlTooltipText(paramId + "." + juce::String(index));

    if (fromFile.isNotEmpty())
        return fromFile;

    return paramId == "noiseFilterMode"
               ? defaultNoiseFilterModeTooltip(index)
               : defaultNoiseColorTooltip(index);
}

juce::String MacroSixEditor::irModelTooltipText(int modelIndex) const
{
    const int index = juce::jlimit(0, 4, modelIndex);
    const auto fromFile = controlTooltipText("irModel." + juce::String(index));

    if (fromFile.isNotEmpty())
        return fromFile;

    return defaultIrModelTooltip(index);
}

juce::String MacroSixEditor::modMatrixEntryTooltipText(
    const juce::String& parameterId, int choiceIndex) const
{
    const auto* choice = dynamic_cast<juce::AudioParameterChoice*>(
        processor.apvts.getParameter(parameterId));

    if (choice == nullptr)
        return {};

    const auto names = choice->getAllValueStrings();

    if (! juce::isPositiveAndBelow(choiceIndex, names.size()))
        return {};

    const auto full = names[choiceIndex];
    const auto prefix = parameterId.endsWith("Dest")
                            ? juce::String("modDest.")
                            : juce::String("modSource.");
    juce::String text = controlTooltipText(prefix + full);

    if (text.isEmpty())
        text = defaultModEntryTooltip(full);

    if (text.isNotEmpty() && full.startsWith("Macro/Macro "))
    {
        const int macroIndex = full.getTrailingIntValue() - 1;

        if (juce::isPositiveAndBelow(macroIndex,
                                     MacroSixAudioProcessor::kMacroCount))
        {
            if (text.endsWithChar('.'))
                text = text.dropLastCharacters(1);

            const int cc = processor.getMacroMidiCC(macroIndex);

            if (cc < 0)
            {
                text += "; no MIDI CC assigned.";
            }
            else
            {
                const int channel =
                    processor.getMacroMidiChannel(macroIndex);
                text += "; MIDI CC " + juce::String(cc)
                        + (channel <= 0
                               ? juce::String(", all channels.")
                               : juce::String(", channel ")
                                     + juce::String(channel) + ".");
            }
        }
    }

    return text;
}

juce::String MacroSixEditor::filterArtTooltipText(int filterType,
                                                   int artIndex) const
{
    filterType = juce::jlimit(0, 15, filterType);

    if (filterType == 1)
        return ladderSubtypeTooltipText(artIndex);

    const auto* artChoice = dynamic_cast<juce::AudioParameterChoice*>(
        processor.apvts.getParameter(filterArtParameterId(filterType)));
    const int maxIndex =
        artChoice != nullptr && ! artChoice->choices.isEmpty()
            ? artChoice->choices.size() - 1
            : 0;
    artIndex = juce::jlimit(0, maxIndex, artIndex);

    const auto fromFile = controlTooltipText(
        "filterType." + juce::String(filterType) + ".art."
        + juce::String(artIndex));

    if (fromFile.isNotEmpty())
        return fromFile;

    return filterArtNote(filterType, artIndex);
}

juce::String MacroSixEditor::filterTypeTooltipText(int filterType) const
{
    filterType = juce::jlimit(0, 15, filterType);

    const auto* typeChoice = dynamic_cast<juce::AudioParameterChoice*>(
        processor.apvts.getParameter("filterType"));

    if (typeChoice == nullptr
        || ! juce::isPositiveAndBelow(filterType, typeChoice->choices.size()))
        return {};

    const auto* artChoice = dynamic_cast<juce::AudioParameterChoice*>(
        processor.apvts.getParameter(filterArtParameterId(filterType)));

    int artIndex = 0;
    juce::String artValue;

    if (artChoice != nullptr && ! artChoice->choices.isEmpty())
    {
        artIndex = juce::jlimit(0, artChoice->choices.size() - 1,
                                artChoice->getIndex());
        artValue = artChoice->choices[artIndex];
    }

    juce::String artLabel;

    if (artValue.isNotEmpty())
    {
        if (filterType == 0 || filterType == 5)
            artValue = "Saturation " + artValue;

        artLabel = artValue;
    }

    const juce::String characterKey =
        "filterType." + juce::String(filterType);
    juce::String character = controlTooltipText(characterKey);

    if (character.isEmpty())
        character = filterTypeCharacter(filterType);

    juce::String text = character;

    if (! text.endsWithChar('.'))
        text += ".";

    if (artLabel.isEmpty())
        return text;

    const juce::String emDash = juce::String::charToString(0x2014);
    return artLabel + " " + emDash + " " + text;
}

// The Settings credits live in Documents/KLANG/Credits.json so they can be
// edited without rebuilding (Rescan Folder reloads them). The texts below
// are the embedded fallback used when the file is missing or unreadable.
juce::File MacroSixEditor::openSourceCreditsFile() const
{
    auto dir = juce::File::getSpecialLocation(juce::File::userDocumentsDirectory)
                   .getChildFile("KLANG");
    dir.createDirectory();
    return dir.getChildFile("Credits.json");
}

void MacroSixEditor::installOpenSourceCreditsTemplate(
    const juce::String& heading, const juce::StringArray& left,
    const juce::StringArray& right)
{
    const auto file = openSourceCreditsFile();

    if (file.existsAsFile())
        return;

    auto* object = new juce::DynamicObject();
    object->setProperty(
        "_readme",
        "KLANG Settings credits (two columns, up to 6 lines each). Edit "
        "\"heading\", \"left\" and \"right\", then press Rescan Folder in "
        "Settings to reload this file without rebuilding the plugin.");
    object->setProperty("heading", heading);

    juce::var leftArray;
    for (auto& line : left)
        leftArray.append(line);
    object->setProperty("left", leftArray);

    juce::var rightArray;
    for (auto& line : right)
        rightArray.append(line);
    object->setProperty("right", rightArray);

    file.replaceWithText(juce::JSON::toString(juce::var(object), true));
}

void MacroSixEditor::loadOpenSourceCredits()
{
    if (settingsOverlay == nullptr)
        return;

    static const juce::String defaultHeading = "THANKS TO THE OPEN SOURCES FROM";
    static const juce::StringArray defaultLeft{
        "JUCE 8 - AGPLv3 / commercial",
        "MI Braids & Plaits & stmlib - MIT",
        "SST filters & basic-blocks - GPLv3",
        "ChowTape / Jatin Chowdhury - GPLv3",
        "Plaits Palette / Rubato Audio - MIT",
        "P. R. Cook & G. P. Scavone (STK) - MIT" };
    static const juce::StringArray defaultRight{
        "Additional models, all MIT:",
        "Bees-in-the-Trees - Tim Churches,",
        "Renaissance - Tom Burns,",
        "Plaits Palette - Dylan Bolink & Open303,",
        "Combust, Dirk Hoppmann" };

    installOpenSourceCreditsTemplate(defaultHeading, defaultLeft, defaultRight);

    juce::String heading = defaultHeading;
    juce::StringArray left = defaultLeft;
    juce::StringArray right = defaultRight;

    const auto parsed =
        juce::JSON::parse(openSourceCreditsFile().loadFileAsString());

    if (parsed.getDynamicObject() != nullptr)
    {
        const auto fileHeading = parsed["heading"].toString().trim();

        if (fileHeading.isNotEmpty())
            heading = fileHeading;

        const auto readLines = [](const juce::var& value)
        {
            juce::StringArray result;

            if (auto* array = value.getArray())
                for (auto& entry : *array)
                    result.add(entry.toString().trim());

            return result;
        };

        const auto fileLeft = readLines(parsed["left"]);
        const auto fileRight = readLines(parsed["right"]);

        if (fileLeft.size() > 0)
            left = fileLeft;

        if (fileRight.size() > 0)
            right = fileRight;
    }

    settingsOverlay->setOpenSourceCredits(heading, left, right);
}

void MacroSixEditor::registerTooltipKey(juce::Component& component,
                                        const juce::String& key)
{
    if (key.isNotEmpty())
        component.getProperties().set("tooltipKey", key);
}

// Shows the text for a control from Documents/KLANG/Tooltips.json (or the
// optional fallback text) as a themed hover explanation. Native JUCE combo
// tooltips are cleared so the text never appears twice.
void MacroSixEditor::registerExplanationAnchor(juce::Component* anchor,
                                               const juce::String& text,
                                               std::function<int()> maxWidthProvider,
                                               const juce::String& tooltipKey)
{
    if (anchor == nullptr || hoverExplanationTips == nullptr)
        return;

    if (text.isEmpty() && tooltipKey.isEmpty())
        return;

    if (explanationAnchorComponents.count(anchor) != 0)
        return;

    explanationAnchorComponents.insert(anchor);
    hoverExplanationTips->addAnchor(
        anchor,
        [this, text, tooltipKey]
        {
            if (tooltipKey.isNotEmpty())
            {
                const auto fromFile = controlTooltipText(tooltipKey);

                if (fromFile.isNotEmpty())
                    return fromFile;

                const auto builtIn = defaultButtonTooltip(tooltipKey);

                if (builtIn.isNotEmpty())
                    return builtIn;
            }

            return text;
        },
        std::move(maxWidthProvider), {},
        [anchor] { return explanationAnchorTextLeft(anchor); });

    juce::ComboBox* combo = dynamic_cast<juce::ComboBox*>(anchor);

    if (combo == nullptr)
        if (auto* choice = dynamic_cast<MacroSixChoice*>(anchor))
            combo = dynamic_cast<juce::ComboBox*>(&choice->comboBox());

    if (combo != nullptr)
        combo->setTooltip(juce::String());

    if (auto* client = dynamic_cast<juce::SettableTooltipClient*>(anchor))
        client->setTooltip(juce::String());
}

void MacroSixEditor::registerDynamicExplanationAnchor(
    juce::Component* anchor, std::function<juce::String()> textProvider,
    std::function<int()> maxWidthProvider, const juce::String& tooltipKey,
    std::function<juce::String()> titleProvider)
{
    if (anchor == nullptr || hoverExplanationTips == nullptr
        || explanationAnchorComponents.count(anchor) != 0)
        return;

    explanationAnchorComponents.insert(anchor);
    hoverExplanationTips->addAnchor(
        anchor,
        [this, textProvider, tooltipKey]
        {
            if (tooltipKey.isNotEmpty())
            {
                const auto fromFile = controlTooltipText(tooltipKey);

                if (fromFile.isNotEmpty())
                    return fromFile;

                const auto builtIn = defaultButtonTooltip(tooltipKey);

                if (builtIn.isNotEmpty())
                    return builtIn;
            }

            return textProvider != nullptr ? textProvider() : juce::String();
        },
        std::move(maxWidthProvider), std::move(titleProvider),
        [anchor] { return explanationAnchorTextLeft(anchor); });

    juce::ComboBox* combo = dynamic_cast<juce::ComboBox*>(anchor);

    if (combo == nullptr)
        if (auto* choice = dynamic_cast<MacroSixChoice*>(anchor))
            combo = dynamic_cast<juce::ComboBox*>(&choice->comboBox());

    if (combo != nullptr)
        combo->setTooltip(juce::String());

    if (auto* client = dynamic_cast<juce::SettableTooltipClient*>(anchor))
        client->setTooltip(juce::String());
}

void MacroSixEditor::registerControlTooltipAnchors()
{
    if (hoverExplanationTips == nullptr)
        return;

    std::function<void(juce::Component&)> walk = [&](juce::Component& component)
    {
        const auto key =
            component.getProperties()["tooltipKey"].toString().trim();

        if (key.isNotEmpty())
        {
            juce::String fallback;

            if (auto* combo = dynamic_cast<juce::ComboBox*>(&component))
                fallback = combo->getTooltip();

            auto* anchor = &component;
            const auto maxWidthProvider = [this, anchor]
            {
                const int width = explanationSectionWidthFor(anchor);
                return width > 0 ? width : designtokens::columnWidth;
            };

            if (key == "envMode" || key == "auxEnvMode"
                || key == "ampEnvMode")
            {
                registerDynamicExplanationAnchor(
                    anchor,
                    [this, key]
                    {
                        const auto* value =
                            processor.apvts.getRawParameterValue(key);
                        const int mode = value != nullptr
                                             ? juce::jlimit(
                                                   0, 3, (int) value->load())
                                             : 0;
                        return envModeTooltipText(key, mode);
                    },
                    maxWidthProvider, key);
            }
            else if (key == "noiseColor" || key == "noiseFilterMode")
            {
                // Hovering the closed dropdown describes the currently
                // selected entry (one sentence, without repeating its title).
                registerDynamicExplanationAnchor(
                    anchor,
                    [this, key]
                    {
                        const auto* value =
                            processor.apvts.getRawParameterValue(key);
                        const int choiceIndex = value != nullptr
                                                    ? juce::jlimit(
                                                          0, 2,
                                                          (int) value->load())
                                                    : 0;
                        return noiseChoiceTooltipText(key, choiceIndex);
                    },
                    maxWidthProvider, key);
            }
            else
            {
                registerExplanationAnchor(anchor, fallback, maxWidthProvider,
                                          key);
            }
        }

        for (auto* child : component.getChildren())
            if (child != nullptr)
                walk(*child);
    };

    walk(content);
}

// Width of the section column containing the component (0 when it sits in
// none of the JSON sections, e.g. the header preset group). Used as the
// explanation-tip width cap: the tip shrink-wraps its text but never grows
// wider than the section it belongs to.
int MacroSixEditor::explanationSectionWidthFor(juce::Component* component)
{
    if (component == nullptr)
        return 0;

    const auto centre = content.getLocalArea(component,
                                             component->getLocalBounds())
                            .getCentre();
    int widest = 0;

    for (auto* section : { voicesSection.get(), filterSection.get(),
                           filterEnvSection.get(), auxEnvSection.get(),
                           ampEnvSection.get(), ampSection.get(),
                           lfoSection.get(), lfo2Section.get(),
                           lfo3Section.get(),
                           macroOscSection.get(), modMatrixSection.get(),
                           scopeSection.get(), filterModsSection.get() })
    {
        if (section == nullptr)
            continue;

        const auto frame = section->getFrameBounds();

        if (frame.getWidth() > 0 && frame.contains(centre))
            widest = juce::jmax(widest, frame.getWidth());
    }

    return widest;
}

void MacroSixEditor::applyNumbersMode()
{
    const bool showValues = numbersMode == 1;

    for (auto& control : controls)
        if (auto* knob = dynamic_cast<MacroSixKnob*>(control.get()))
            knob->setValuesEnabled(showValues);

    for (auto* section : { voicesSection.get(), filterSection.get(),
                           filterEnvSection.get(), auxEnvSection.get(),
                           ampEnvSection.get(), ampSection.get(),
                           lfoSection.get(), lfo2Section.get(), lfo3Section.get(),
                           filterModsSection.get(),
                           macroOscSection.get() })
        if (section != nullptr)
            for (auto& control : section->getControls())
                if (auto* knob = dynamic_cast<MacroSixKnob*>(control.get()))
                    knob->setValuesEnabled(showValues);

    // Oscillator macros, Noise and its filter are created directly on the
    // content (not through a UiSectionBuilder), so cover them explicitly.
    for (auto& knob : macroKnobs)
        if (knob != nullptr)
            knob->setValuesEnabled(showValues);

    if (noiseKnob != nullptr)
        noiseKnob->setValuesEnabled(showValues);

    if (auxOscKnob != nullptr)
        auxOscKnob->setValuesEnabled(showValues);

    if (noiseTiltKnob != nullptr)
        noiseTiltKnob->setValuesEnabled(showValues);

    if (noiseTiltSlider != nullptr)
        noiseTiltSlider->setValuesEnabled(showValues);

    if (oscTrimSlider != nullptr)
        oscTrimSlider->setValuesEnabled(showValues);

    if (filmTrimKnob != nullptr)
        filmTrimKnob->setValuesEnabled(showValues);

    if (masterVolume != nullptr)
        masterVolume->setValuesEnabled(showValues);

    if (tuningKnob != nullptr)
        tuningKnob->setValuesEnabled(showValues);

    if (fineTuningKnob != nullptr)
        fineTuningKnob->setValuesEnabled(showValues);

    if (bendRangeKnob != nullptr)
        bendRangeKnob->setValuesEnabled(showValues);

    for (auto& fader : seqFaders)
        if (fader != nullptr)
            fader->setValuesEnabled(showValues);

    if (lfoDivisionKnob != nullptr)
        lfoDivisionKnob->setValuesEnabled(showValues);

    if (lfo2DivisionKnob != nullptr)
        lfo2DivisionKnob->setValuesEnabled(showValues);

    if (lfo3DivisionKnob != nullptr)
        lfo3DivisionKnob->setValuesEnabled(showValues);

    if (seqRangeKnob != nullptr)
        seqRangeKnob->setValuesEnabled(showValues);

    if (seqRateKnob != nullptr)
        seqRateKnob->setValuesEnabled(showValues);

    if (seqDivisionKnob != nullptr)
        seqDivisionKnob->setValuesEnabled(showValues);

    if (glideTimeKnob != nullptr)
        glideTimeKnob->setValuesEnabled(showValues);

    if (filmGlideTimeSlider != nullptr)
        filmGlideTimeSlider->setValuesEnabled(showValues);

    if (erMixKnob != nullptr)
        erMixKnob->setValuesEnabled(showValues);

    if (masterFxOverlay != nullptr)
        masterFxOverlay->setValuesEnabled(showValues);

    for (auto& label : modAmountValue)
        label.setVisible(false);
}

void MacroSixEditor::installFactoryPresets()
{
    const auto dir = presetDirectory();

    // Never overwrite an existing bank: only fill an empty folder.
    if (! dir.findChildFiles(juce::File::findFiles, true, "*.xml").isEmpty())
        return;

    const char* zipData = BinaryData::KlangPresets_zip;
    const int size = BinaryData::KlangPresets_zipSize;

    if (zipData == nullptr || size <= 0)
        return;

    // The factory bank is one zip, so subfolders (and duplicate file names
    // in different folders) survive the install.
    juce::MemoryInputStream stream(zipData, (size_t) size, false);
    juce::ZipFile zip(stream);

    for (int i = 0; i < zip.getNumEntries(); ++i)
    {
        const auto* entry = zip.getEntry(i);

        if (entry == nullptr || entry->filename.endsWithChar('/'))
            continue;

        auto relative = juce::String(entry->filename).replaceCharacter('\\', '/');

        while (relative.startsWith("./"))
            relative = relative.substring(2);

        if (relative.startsWith("presets/"))
            relative = relative.substring(8);

        if (relative.isEmpty() || relative.startsWith("/")
            || relative.contains(".."))
            continue;

        auto target = dir.getChildFile(relative);
        target.getParentDirectory().createDirectory();

        if (auto input = std::unique_ptr<juce::InputStream>(
                zip.createStreamForEntry(*entry)))
        {
            juce::FileOutputStream output(target);

            if (output.openedOk())
                output.writeFromInputStream(*input, -1);
        }
    }
}

juce::File MacroSixEditor::presetDirectory() const
{
    auto dir = juce::File::getSpecialLocation(juce::File::userDocumentsDirectory)
                   .getChildFile("KLANG")
                   .getChildFile("Presets");

    dir.createDirectory();
    return dir;
}

void MacroSixEditor::installFactoryTutorials()
{
    auto dir = juce::File::getSpecialLocation(juce::File::userDocumentsDirectory)
                   .getChildFile("KLANG")
                   .getChildFile("Tutorials");
    dir.createDirectory();

    for (int i = 0; i < KlangTutorials::namedResourceListSize; ++i)
    {
        const auto* resourceName = KlangTutorials::namedResourceList[i];
        const auto* originalName = KlangTutorials::originalFilenames[i];

        if (resourceName == nullptr || originalName == nullptr)
            continue;

        const auto fileName =
            juce::File(juce::String::fromUTF8(originalName)).getFileName();

        if (fileName.isEmpty())
            continue;

        // Never overwrite an existing live tutorial / image: edits under
        // Documents/KLANG/Tutorials are picked up without rebuilding.
        const auto target = dir.getChildFile(fileName);

        if (target.existsAsFile())
            continue;

        int size = 0;
        const auto* resourceData =
            KlangTutorials::getNamedResource(resourceName, size);

        if (resourceData == nullptr || size <= 0)
            continue;

        juce::FileOutputStream output(target);

        if (output.openedOk())
            output.write(resourceData, (size_t) size);
    }
}

juce::File MacroSixEditor::presetFolderFor(const juce::String& folderKey) const
{
    auto dir = presetDirectory();

    if (folderKey.isEmpty())
        return dir;

    auto parts = juce::StringArray::fromTokens(folderKey, "/", "");

    for (const auto& part : parts)
    {
        if (part.isEmpty() || part == "." || part == ".."
            || part.containsChar('\\') || part.containsChar(':'))
            return presetDirectory();

        dir = dir.getChildFile(part);
    }

    return dir;
}

juce::String MacroSixEditor::presetFolderKey(const juce::File& folder) const
{
    const auto root = presetDirectory();

    if (folder == root || ! folder.isAChildOf(root))
        return {};

    auto relative = folder.getRelativePathFrom(root).replaceCharacter('\\', '/');

    if (relative == "." || relative == "/")
        relative = {};

    return relative;
}

juce::String MacroSixEditor::presetFolderKeyFor(const juce::File& file) const
{
    return presetFolderKey(file.getParentDirectory());
}

bool MacroSixEditor::isTutorialPresetFolder(const juce::File& folder) const
{
    return isTutorialFolderKey(presetFolderKey(folder));
}

bool MacroSixEditor::isTutorialPresetLocation(const juce::File& file) const
{
    return isTutorialPresetFile(file)
           || isTutorialFolderKey(presetFolderKeyFor(file));
}

std::vector<PresetFolderOption> MacroSixEditor::collectPresetFolderOptions() const
{
    std::vector<PresetFolderOption> options;
    options.push_back({ {}, "Presets" });
    collectPresetFolders(presetDirectory(), {}, "Presets", options);
    return options;
}

void MacroSixEditor::collectPresetFolders(const juce::File& folder,
                                          const juce::String& key,
                                          const juce::String& label,
                                          std::vector<PresetFolderOption>& out) const
{
    auto subFolders = folder.findChildFiles(juce::File::findDirectories, false);

    std::sort(subFolders.begin(), subFolders.end(),
              [](const juce::File& a, const juce::File& b)
              {
                  return a.getFileName().compareIgnoreCase(b.getFileName()) < 0;
              });

    for (const auto& sub : subFolders)
    {
        const auto name = sub.getFileName();
        const auto childKey = key.isEmpty() ? name : key + "/" + name;

        // Tutorial is a read-only factory reference folder; never offer it
        // (or its children) as a Save As destination.
        if (isTutorialFolderKey(childKey))
            continue;

        const auto childLabel = label + " / " + name;

        out.push_back({ childKey, childLabel });
        collectPresetFolders(sub, childKey, childLabel, out);
    }
}

juce::File MacroSixEditor::selectedPresetFile() const
{
    const int index = presetBox.getSelectedId() - 1;

    if (juce::isPositiveAndBelow(index, (int)presetFiles.size()))
        return presetFiles[(size_t)index];

    return {};
}

juce::String MacroSixEditor::presetKey(const juce::File& file) const
{
    const auto root = presetDirectory();

    if (file.isAChildOf(root))
        return file.getRelativePathFrom(root).replaceCharacter('\\', '/');

    return file.getFileName();
}

void MacroSixEditor::collectPresetFiles(const juce::File& folder)
{
    // Folders first, then files - both alphabetical. The order here is also
    // the order of the popup menu and of the prev/next buttons.
    auto subFolders = folder.findChildFiles(juce::File::findDirectories, false);
    auto files = folder.findChildFiles(juce::File::findFiles, false, "*.xml");

    auto byName = [](const juce::File& a, const juce::File& b)
    {
        return a.getFileNameWithoutExtension().compareIgnoreCase(b.getFileNameWithoutExtension()) < 0;
    };

    std::sort(subFolders.begin(), subFolders.end(), byName);
    std::sort(files.begin(), files.end(), byName);

    for (const auto& sub : subFolders)
        collectPresetFiles(sub);

    for (const auto& file : files)
        presetFiles.push_back(file);
}

void MacroSixEditor::showPresetMenu()
{
    // PresetComboBox schedules showPopup() asynchronously from mouseDown and
    // also calls onShowPopup() from mouseUp. Whichever arrives second must not
    // rebuild an already open browser, otherwise the popup visibly resets.
    if (presetBrowser != nullptr && presetBrowser->isVisible())
        return;

    closeBrowserPopups();

    if (presetBrowser == nullptr)
    {
        presetBrowser = std::make_unique<BrowserPopup>();
        presetBrowser->setExplanationTipsEnabled(tooltipsEnabled);
        presetBrowser->onFilmHaloChanged =
            [this](juce::Rectangle<int> r1, juce::Rectangle<int> r2, bool open)
            { onFilmHaloChanged(r1, r2, open); };
        presetBrowser->dimBehind = true;
        presetBrowser->setFilmTwoLineRows(true);
        presetBrowser->leftHeaderTitle = "PRESETS";
        presetBrowser->emptyEntryText = "No presets";
        presetBrowser->emptyFolderText = "Empty folder";
        presetBrowser->openFirstFolderIfUnselected = false;
        presetBrowser->foldersBeforeRootEntries = true;
        presetBrowser->tagFilterEnabled = true;
        presetBrowser->onEntryChosen = [this](int id)
        {
            if (! juce::isPositiveAndBelow(id, (int) presetFiles.size()))
                return;

            const auto file = presetFiles[(size_t) id];

            // Keep the combo's 1-based id in sync with the flat list so the
            // prev/next buttons and the closed combo show the same preset.
            presetBox.setSelectedId(id + 1, juce::dontSendNotification);

            if (file.existsAsFile())
                loadPreset(file);
        };
        presetBrowser->onEntryContextMenu = [this](int id, juce::Point<int> position)
        {
            showPresetContextMenu(id, position);
        };
        presetBrowser->onFolderContextMenu = [this](const juce::String& folderKey,
                                                    juce::Point<int> position)
        {
            showPresetFolderContextMenu(folderKey, position);
        };
        presetBrowser->onEntryExplanation =
            [this](const BrowserEntry& entry)
        {
            if (juce::isPositiveAndBelow(entry.id,
                                         (int) presetDescriptions.size()))
                return presetDescriptions[(size_t) entry.id];

            return juce::String();
        };
        // The base combo never entered its own popup; still clear its flag in
        // case a future JUCE version sets it in showPopup().
        presetBrowser->onClosed = [this] { presetBox.hidePopup(); };
        addChildComponent(*presetBrowser);
    }

    presetBrowser->setBounds(overlayAreaBounds());
    // Rebuild the tree on every open so presets saved while the editor is
    // running appear without a rescan.
    presetBrowser->explanationSectionWidth =
        explanationSectionWidthFor(&presetBox);

    if (presetBrowser->explanationSectionWidth <= 0)
        presetBrowser->explanationSectionWidth =
            presetSaveAsButton.getRight() - presetBox.getX();

    presetBrowser->open(buildPresetTree(presetFiles, presetDirectory(),
                                        &presetTags),
                        presetBox.getSelectedId() - 1,
                        getLocalArea(&presetBox, presetBox.getLocalBounds()),
                        filmTextLeftX(presetBox,
                                      klangtheme::film::listLayout::presetTextInset));
}

juce::LookAndFeel* MacroSixEditor::presetContextMenuLookAndFeel()
{
    if (filmPresetMenuLookAndFeel == nullptr)
    {
        auto lf = std::make_unique<klangtheme::KlangLookAndFeel>();
        lf->setPopupMenuTextHeight(18.0f);
        filmPresetMenuLookAndFeel = std::move(lf);
    }

    // Keep menu colours in sync with the active Film palette.
    if (auto* klang = dynamic_cast<klangtheme::KlangLookAndFeel*>(
            filmPresetMenuLookAndFeel.get()))
        klang->refreshColourScheme();

    return filmPresetMenuLookAndFeel.get();
}

void MacroSixEditor::showPresetContextMenu(int presetId,
                                           juce::Point<int> screenPosition)
{
    if (! juce::isPositiveAndBelow(presetId, (int) presetFiles.size()))
        return;

    const auto file = presetFiles[(size_t) presetId];

    if (! file.existsAsFile())
        return;

    constexpr int moveItemBase = 1000;
    const bool tutorial = isTutorialPresetLocation(file);

    juce::PopupMenu menu;
    menu.setLookAndFeel(presetContextMenuLookAndFeel());
    menu.addItem(1, "Rename");

    std::vector<PresetFolderOption> moveFolders;

    if (! tutorial)
    {
        moveFolders = collectPresetFolderOptions();
        const auto currentFolder = presetFolderKeyFor(file);

        if (! moveFolders.empty())
        {
            juce::PopupMenu folderMenu;

            for (int i = 0; i < (int) moveFolders.size(); ++i)
            {
                const auto& option = moveFolders[(size_t) i];
                const bool isCurrent =
                    option.key.equalsIgnoreCase(currentFolder);
                const auto label = option.key.isEmpty()
                                       ? juce::String("Presets (root)")
                                       : option.label;
                folderMenu.addItem(moveItemBase + i, label, ! isCurrent,
                                   isCurrent);
            }

            menu.addSubMenu("Move to Folder...", folderMenu);
        }
    }

    menu.addItem(2, "Show File in OS");
    menu.addItem(3, "Delete Preset", ! tutorial);

    if (presetBrowser != nullptr)
        presetBrowser->setContextMenuActive(true);

    juce::Component::SafePointer<MacroSixEditor> safeThis(this);

    menu.showMenuAsync(
        juce::PopupMenu::Options()
            .withTargetScreenArea(
                juce::Rectangle<int>(screenPosition.x, screenPosition.y, 1, 1))
            .withMinimumWidth(170),
        [safeThis, file, moveFolders, moveItemBase](int result)
        {
            if (safeThis == nullptr)
                return;

            if (safeThis->presetBrowser != nullptr)
            {
                safeThis->presetBrowser->setContextMenuActive(false);

                if (result != 0)
                    safeThis->presetBrowser->close();
            }

            if (result == 1)
                safeThis->showRenamePresetDialog(file);
            else if (result == 2)
                safeThis->revealPresetFile(file);
            else if (result == 3)
                safeThis->showDeletePresetDialog(file);
            else if (result >= moveItemBase)
            {
                const int index = result - moveItemBase;

                if (juce::isPositiveAndBelow(index, (int) moveFolders.size()))
                    safeThis->movePresetToFolder(
                        file, moveFolders[(size_t) index].key);
            }
        });
}

void MacroSixEditor::showPresetFolderContextMenu(const juce::String& folderKey,
                                                 juce::Point<int> screenPosition)
{
    const auto folder = presetFolderFor(folderKey);

    if (presetFolderKey(folder).isEmpty() || ! folder.isDirectory())
        return;

    juce::PopupMenu menu;
    menu.setLookAndFeel(presetContextMenuLookAndFeel());
    menu.addItem(1, "Rename", ! isTutorialFolderKey(folderKey));
    menu.addItem(2, "Show in Explorer");
    menu.addItem(3, "Delete Folder", ! isTutorialFolderKey(folderKey));

    if (presetBrowser != nullptr)
        presetBrowser->setContextMenuActive(true);

    juce::Component::SafePointer<MacroSixEditor> safeThis(this);

    menu.showMenuAsync(
        juce::PopupMenu::Options()
            .withTargetScreenArea(
                juce::Rectangle<int>(screenPosition.x, screenPosition.y, 1, 1))
            .withMinimumWidth(170),
        [safeThis, folder](int result)
        {
            if (safeThis == nullptr)
                return;

            if (safeThis->presetBrowser != nullptr)
            {
                safeThis->presetBrowser->setContextMenuActive(false);

                if (result != 0)
                    safeThis->presetBrowser->close();
            }

            if (result == 1)
                safeThis->showRenamePresetFolderDialog(folder);
            else if (result == 2)
                safeThis->revealPresetFolder(folder);
            else if (result == 3)
                safeThis->showDeletePresetFolderDialog(folder);
        });
}

void MacroSixEditor::showFilterMenu()
{
    if (filterTypeChoice == nullptr)
        return;

    // The combo opens the overlay through mouseUp; ignore the second event
    // while the browser is already visible.
    if (filterBrowser != nullptr && filterBrowser->isVisible())
        return;

    closeBrowserPopups();

    auto* choice = dynamic_cast<juce::AudioParameterChoice*>(
        processor.apvts.getParameter("filterType"));

    if (choice == nullptr)
        return;

    if (filterBrowser == nullptr)
    {
        filterBrowser = std::make_unique<BrowserPopup>();
        filterBrowser->setExplanationTipsEnabled(tooltipsEnabled);
        filterBrowser->onFilmHaloChanged =
            [this](juce::Rectangle<int> r1, juce::Rectangle<int> r2, bool open)
            { onFilmHaloChanged(r1, r2, open); };
        filterBrowser->dimBehind = true;
        filterBrowser->setFilmTwoLineRows(true);
        filterBrowser->leftHeaderTitle = "FILTERS";
        filterBrowser->emptyEntryText = "No filters";
        filterBrowser->emptyFolderText = "Empty folder";
        filterBrowser->noFolderText = "Select a folder";
        filterBrowser->openFirstFolderIfUnselected = false;
        filterBrowser->foldersBeforeRootEntries = true;
        filterBrowser->onEntryChosen = [this](int id)
        {
            if (auto* parameter = processor.apvts.getParameter("filterType"))
                parameter->setValueNotifyingHost(
                    parameter->convertTo0to1((float) id));
        };
        filterBrowser->onEntryExplanation =
            [this](const BrowserEntry& entry)
        {
            return filterTypeTooltipText(juce::jlimit(0, 15, entry.id));
        };
        addChildComponent(*filterBrowser);
    }

    filterBrowser->setBounds(overlayAreaBounds());
    // The filter title anchor is only 20 px high; scale the menu with the
    // editor content (like the preset menu) instead of by anchor height.
    filterBrowser->setUiScaleOverride(contentScale());

    const int selected =
        juce::jlimit(0, choice->choices.size() - 1,
                     (int) processor.apvts.getRawParameterValue("filterType")->load());

    auto& combo = filterTypeChoice->comboBox();
    // Reference width for the menu includes the two step buttons belonging
    // to the dropdown row in this section. In Film the step buttons are
    // hidden (hover triangles instead) and their stale bounds would only
    // push the menu down — anchor on the combo alone there.
    // In Film the step buttons are hidden (hover triangles instead), so the
    // menu anchors on the combo alone.
    auto anchor = getLocalArea(&combo, combo.getLocalBounds());

    filterBrowser->explanationSectionWidth =
        explanationSectionWidthFor(&combo);
    filterBrowser->open(polyui::buildFilterTree(choice->choices), selected,
                        anchor,
                        filmTextLeftX(combo,
                                      klangtheme::film::listLayout::titleTextInset));
    filterBrowser->toFront(true);
}

void MacroSixEditor::showModelMenu()
{
    if (modelChoice == nullptr)
        return;

    if (modelBrowser != nullptr && modelBrowser->isVisible())
        return;

    closeBrowserPopups();

    if (modelBrowser == nullptr)
    {
        modelBrowser = std::make_unique<BrowserPopup>();
        modelBrowser->setExplanationTipsEnabled(tooltipsEnabled);
        modelBrowser->onFilmHaloChanged =
            [this](juce::Rectangle<int> r1, juce::Rectangle<int> r2, bool open)
            { onFilmHaloChanged(r1, r2, open); };
        modelBrowser->leftHeaderTitle = "MODELS";
        modelBrowser->emptyEntryText = "No models";
        modelBrowser->emptyFolderText = "Empty folder";
        // Name and description use the shared dropdown fonts (popupRow);
        // rows are taller because they carry those two lines.
        modelBrowser->setRowHeightOverride(
            designtokens::presetPopup::twoLineRowH);
        modelBrowser->setMinimumPanelWidth(420);
        modelBrowser->onEntryChosen = [this](int id)
        {
            if (auto* parameter = processor.apvts.getParameter("shape"))
            {
                parameter->setValueNotifyingHost(
                    parameter->convertTo0to1((float) id));
                reconcileOscTrimTracking();
            }
        };
        addChildComponent(*modelBrowser);
    }

    modelBrowser->setBounds(overlayAreaBounds());

    const int selected = modelcatalog::clampIndex(
        (int) processor.apvts.getRawParameterValue("shape")->load());
    const auto family = modelcatalog::familyOf(selected);

    modelBrowser->leftHeaderTitle =
        juce::String(modelcatalog::familyName(family)).toUpperCase() + " MODELS";

    auto& combo = modelChoice->comboBox();
    // Reference width for the model menu includes the two model step buttons
    // belonging to the dropdown row in the OSC section.
    auto anchor = getLocalArea(&combo, combo.getLocalBounds());
    anchor = anchor.getUnion(getLocalArea(
        &prevModelButton, prevModelButton.getLocalBounds()));
    anchor = anchor.getUnion(getLocalArea(
        &nextModelButton, nextModelButton.getLocalBounds()));
    modelBrowser->explanationSectionWidth =
        explanationSectionWidthFor(&combo);
    modelBrowser->open(buildModelTree(family), selected, anchor);
    modelBrowser->toFront(true);
}

void MacroSixEditor::showChoiceMenu(ModelComboBox& box)
{
    if (box.parameterId.isEmpty())
        return;

    auto* choice = dynamic_cast<juce::AudioParameterChoice*>(
        processor.apvts.getParameter(box.parameterId));

    if (choice == nullptr || choice->choices.isEmpty())
        return;

    if (modBrowser != nullptr && modBrowser->isVisible())
        modBrowser->close();

    if (irBrowser != nullptr && irBrowser->isVisible())
        irBrowser->close();

    if (filterBrowser != nullptr && filterBrowser->isVisible())
        filterBrowser->close();

    if (presetBrowser != nullptr && presetBrowser->isVisible())
        presetBrowser->close();

    if (modelBrowser != nullptr && modelBrowser->isVisible())
        modelBrowser->close();

    if (seqPatternBrowser != nullptr && seqPatternBrowser->isVisible())
        seqPatternBrowser->close();

    choiceParamId = box.parameterId;

    if (choiceBrowser == nullptr)
    {
        choiceBrowser = std::make_unique<BrowserPopup>();
        choiceBrowser->setExplanationTipsEnabled(tooltipsEnabled);
        choiceBrowser->onFilmHaloChanged =
            [this](juce::Rectangle<int> r1, juce::Rectangle<int> r2, bool open)
            { onFilmHaloChanged(r1, r2, open); };
        choiceBrowser->emptyEntryText = "No options";
        choiceBrowser->emptyFolderText = "Empty folder";
        choiceBrowser->openFirstFolderIfUnselected = false;
        choiceBrowser->onEntryChosen = [this](int id)
        {
            if (auto* parameter = processor.apvts.getParameter(choiceParamId))
                parameter->setValueNotifyingHost(
                    parameter->convertTo0to1((float) id));
        };
        choiceBrowser->onEntryExplanation =
            [this](const BrowserEntry& entry)
        {
            if (choiceParamId == "envMode"
                || choiceParamId == "auxEnvMode"
                || choiceParamId == "ampEnvMode")
                return envModeTooltipText(choiceParamId, entry.id);

            if (choiceParamId == "noiseColor"
                || choiceParamId == "noiseFilterMode")
                return noiseChoiceTooltipText(choiceParamId, entry.id);

            const auto* filterValue =
                processor.apvts.getRawParameterValue("filterType");
            const int filterType = filterValue != nullptr
                                       ? juce::jlimit(0, 15,
                                                      (int) filterValue->load())
                                       : 0;

            if (choiceParamId == filterArtParameterId(filterType))
                return filterArtTooltipText(filterType, entry.id);

            return juce::String();
        };
        addChildComponent(*choiceBrowser);
    }

    const int selected = juce::jlimit(
        0, choice->choices.size() - 1,
        (int) processor.apvts.getRawParameterValue(box.parameterId)->load());

    // Filter section and the envelope sections: the lower value dropdowns
    // (filter subtype/Slope/Compensation, Env Mode for filter/aux/amp
    // envelope) open at the same panel width as the filter title dropdown
    // above (section content width, 228 px at the reference canvas) and show
    // their entries in uppercase in the Film theme.
    const auto& choiceId = box.parameterId;
    const bool sectionValueMenu =
        choiceId == "envMode" || choiceId == "auxEnvMode"
        || choiceId == "ampEnvMode" || choiceId == "filterSubtype"
        || choiceId == "ladderSubtype" || choiceId == "obxd2Subtype"
        || choiceId == "obxd4Subtype" || choiceId == "diodeSubtype"
        || choiceId == "xpanderSubtype" || choiceId == "cascadeLpSubtype"
        || choiceId == "cascadeSubtype";

    polyui::BrowserFolderNode tree;

    // Use the combo's item order (including sorted choices) so the popup
    // shows exactly the order the closed combo steps through.
    for (int i = 0; i < box.getNumItems(); ++i)
    {
        const int id = box.getItemId(i) - 1;

        if (id < 0 || id >= choice->choices.size())
            continue;

        polyui::BrowserEntry entry;
        entry.name = box.getItemText(i);

        if (sectionValueMenu)
            entry.name = entry.name.toUpperCase();

        entry.id = id;
        tree.entries.push_back(std::move(entry));
    }

    choiceBrowser->leftHeaderTitle = choice->getName(64).toUpperCase();
    choiceBrowser->setBounds(overlayAreaBounds());
    // Film uses the general dropdown-width rule in BrowserPopup (at least
    // half a section, otherwise its longest label); no fixed panel override.
    choiceBrowser->setMinimumPanelWidth(0);

    choiceBrowser->explanationSectionWidth =
        explanationSectionWidthFor(&box);
    const int textInset = (int) box.getProperties().getWithDefault(
        "filmTextLeftInset", 0);
    int popupTextInset = textInset;

    // Right-aligned value rows (Filter/Envelope label-left layout) open at
    // their actual text start, exactly like left-aligned value dropdowns.
    if (box.filmValueDropdown())
    {
        float valueTextX = 0.0f;
        float valueTextEnd = 0.0f;
        box.filmValueTextRange(valueTextX, valueTextEnd);
        popupTextInset = juce::roundToInt(valueTextX);
    }

    // Film title values (LFO wave) open their list at the right-aligned
    // title text's left ink edge, like the other title dropdowns.
    if (box.filmTitleValue())
    {
        float titleX = 0.0f;
        float titleEnd = 0.0f;
        box.filmTextRange(titleX, titleEnd);
        popupTextInset = juce::roundToInt(titleX);
    }

    choiceBrowser->open(
        tree, selected, getLocalArea(&box, box.getLocalBounds()),
        filmTextLeftX(box, popupTextInset));
    choiceBrowser->toFront(true);
}

void MacroSixEditor::showSeqPatternMenu()
{
    if (seqPatternBrowser != nullptr && seqPatternBrowser->isVisible())
        return;

    closeBrowserPopups();

    if (seqPatternBrowser == nullptr)
    {
        seqPatternBrowser = std::make_unique<BrowserPopup>();
        seqPatternBrowser->setExplanationTipsEnabled(tooltipsEnabled);
        seqPatternBrowser->onFilmHaloChanged =
            [this](juce::Rectangle<int> r1, juce::Rectangle<int> r2, bool open)
            { onFilmHaloChanged(r1, r2, open); };
        seqPatternBrowser->leftHeaderTitle = "ARP PATTERNS";
        seqPatternBrowser->emptyEntryText = "No patterns";
        seqPatternBrowser->emptyFolderText = "Empty folder";
        seqPatternBrowser->openFirstFolderIfUnselected = false;
        seqPatternBrowser->onEntryChosen = [this](int id)
        {
            if (id >= 2)
                applySeqPattern(id - 2);
        };
        addChildComponent(*seqPatternBrowser);
    }

    polyui::BrowserFolderNode tree;
    const auto& presets = seqPatternPresets();

    for (int i = 0; i < (int) presets.size(); ++i)
    {
        polyui::BrowserEntry entry;
        entry.name = juce::String(presets[(size_t) i].name).toUpperCase();
        entry.id = i + 2;
        tree.entries.push_back(std::move(entry));
    }

    const int selectedId =
        seqPatternCombo.getSelectedId() >= 2 ? seqPatternCombo.getSelectedId()
                                             : -1;
    seqPatternBrowser->setBounds(overlayAreaBounds());
    seqPatternBrowser->setMinimumPanelWidth(0);
    seqPatternBrowser->explanationSectionWidth =
        explanationSectionWidthFor(&seqPatternCombo);

    float titleX = 0.0f;
    float titleEnd = 0.0f;
    seqPatternCombo.filmTextRange(titleX, titleEnd);
    seqPatternBrowser->open(
        tree, selectedId,
        getLocalArea(&seqPatternCombo, seqPatternCombo.getLocalBounds()),
        filmTextLeftX(seqPatternCombo, juce::roundToInt(titleX)));
    seqPatternBrowser->toFront(true);
}

void MacroSixEditor::applySeqPattern(int index)
{
    const auto& presets = seqPatternPresets();

    if (index < 0 || index >= (int) presets.size())
        return;

    const auto& preset = presets[(size_t) index];
    auto setParam = [this](const juce::String& id, float value)
    {
        if (auto* param = processor.apvts.getParameter(id))
            param->setValueNotifyingHost(param->convertTo0to1(value));
    };

    for (int i = 0; i < 5; ++i)
    {
        setParam("seqStep" + juce::String(i + 1), preset.steps[(size_t) i]);
        setParam("seqStepOn" + juce::String(i + 1), 1.0f);
    }

    setParam("seqRange", (float) preset.length);
    seqPatternCombo.setSelectedId(index + 2, juce::dontSendNotification);
    seqPatternCombo.repaint();
}

void MacroSixEditor::stepSeqPattern(int delta)
{
    const int count = (int) seqPatternPresets().size();

    if (count <= 0 || delta == 0)
        return;

    const int id = seqPatternCombo.getSelectedId();
    const int current = id >= 2 ? id - 2 : -1;
    int next;

    if (current < 0 || current >= count)
        next = delta > 0 ? 0 : count - 1;
    else
        next = ((current + delta) % count + count) % count;

    applySeqPattern(next);
}

void MacroSixEditor::syncSeqPatternSelection()
{
    std::array<float, 5> values{};
    bool allOn = true;

    for (int i = 0; i < 5; ++i)
    {
        if (auto* param = processor.apvts.getRawParameterValue(
                "seqStep" + juce::String(i + 1)))
            values[(size_t) i] = param->load();
        else
            allOn = false;

        if (auto* on = processor.apvts.getRawParameterValue(
                "seqStepOn" + juce::String(i + 1)))
        {
            if (on->load() <= 0.5f)
                allOn = false;
        }
        else
            allOn = false;
    }

    int range = 5;

    if (auto* rangeParam =
            processor.apvts.getRawParameterValue("seqRange"))
        range = juce::roundToInt(rangeParam->load());

    int matched = -1;

    if (allOn)
    {
        const auto& presets = seqPatternPresets();

        for (int p = 0; p < (int) presets.size(); ++p)
        {
            const auto& preset = presets[(size_t) p];

            if (preset.length != range)
                continue;

            bool same = true;

            for (int i = 0; i < 5; ++i)
                if (std::abs(values[(size_t) i]
                             - preset.steps[(size_t) i]) > 0.055f)
                {
                    same = false;
                    break;
                }

            if (same)
            {
                matched = p;
                break;
            }
        }
    }

    const int wantedId = matched >= 0 ? matched + 2 : 1;

    if (seqPatternCombo.getSelectedId() != wantedId)
    {
        seqPatternCombo.setSelectedId(wantedId, juce::dontSendNotification);
        seqPatternCombo.repaint();
    }
}

void MacroSixEditor::revealSequencerIfNoteModeActive()
{
    if (seqPanelMode != 1 && seqNoteDisplayDepth() > 0.0001f)
        setSeqPanelMode(1, false);
}

float MacroSixEditor::seqNoteDisplayDepth() const
{
    float depth = 0.0f;

    if (auto* mode = processor.apvts.getRawParameterValue("seqNotesMode"))
        if (mode->load() > 0.5f)
            depth = 1.0f;

    if (seqNoteSourceChoice < 0)
        return depth;

    for (int m = 1; m <= kModSlotCount; ++m)
    {
        const auto prefix = "mod" + juce::String(m);
        auto* enabled =
            processor.apvts.getRawParameterValue(prefix + "Enabled");
        auto* source =
            processor.apvts.getRawParameterValue(prefix + "Source");
        auto* dest = processor.apvts.getRawParameterValue(prefix + "Dest");
        auto* amount =
            processor.apvts.getRawParameterValue(prefix + "Amount");

        if (enabled == nullptr || source == nullptr || dest == nullptr
            || amount == nullptr)
            continue;

        if (enabled->load() <= 0.5f)
            continue;

        if ((int) source->load() != seqNoteSourceChoice)
            continue;

        const int destIndex = (int) dest->load();

        if (destIndex != seqNoteDestNotesChoice
            && destIndex != seqNoteDestPitchChoice)
            continue;

        depth = juce::jmax(depth, std::abs(amount->load() / 100.0f));
    }

    return depth;
}

juce::String MacroSixEditor::formatSeqStepValue(
    float stepValue, const juce::String& fallback) const
{
    const float depth = seqNoteDisplayDepth();

    if (depth <= 0.0001f)
        return fallback;

    // Same mapping as the audio thread's seqNoteForValue():
    // 50 = root, full depth spans ±24 semitones.
    const float normalised = stepValue / 100.0f;
    const float offset = (normalised - 0.5f) * 48.0f * depth;
    const int note = juce::jlimit(
        0, 127,
        processor.getSeqRootNote() + (int) std::lround(offset));
    const auto name = juce::MidiMessage::getMidiNoteName(note, true, true, 4);
    return name.isNotEmpty() ? name : fallback;
}

void MacroSixEditor::closeBrowserPopups()
{
    for (auto* browser : { presetBrowser.get(), filterBrowser.get(),
                            modelBrowser.get(), choiceBrowser.get(),
                            seqPatternBrowser.get(), modBrowser.get(),
                            irBrowser.get(), inputCurveSourceBrowser.get() })
        if (browser != nullptr && browser->isVisible())
            browser->close();

    bringTutorialOverlayToFront();
}

void MacroSixEditor::showModMenu(PresetComboBox& box,
                                 const juce::String& parameterId)
{
    if (modBrowser != nullptr && modBrowser->isVisible())
        return;

    auto* param = dynamic_cast<juce::AudioParameterChoice*>(
        processor.apvts.getParameter(parameterId));

    if (param == nullptr)
        return;

    closeBrowserPopups();

    const int selectedIndex = param->getIndex();
    const auto family = modelcatalog::familyOf(
        (int) processor.apvts.getRawParameterValue("shape")->load());
    auto tree = buildModMenuTree(*param, parameterId, family);

    // Film mod-matrix source/destination lists show every entry (and their
    // folder headings) only with the letters uppercased; keys and ordering
    // stay untouched.
    std::function<void(polyui::BrowserFolderNode&)> upperTree =
        [&upperTree](polyui::BrowserFolderNode& node)
    {
        node.name = node.name.toUpperCase();

        for (auto& entry : node.entries)
        {
            entry.name = entry.name.toUpperCase();

            if (entry.fullName.isNotEmpty())
                entry.fullName = entry.fullName.toUpperCase();
        }

        for (auto& folder : node.folders)
            upperTree(folder);
    };
    upperTree(tree);

    if (modBrowser == nullptr)
    {
        modBrowser = std::make_unique<BrowserPopup>();
        modBrowser->setExplanationTipsEnabled(tooltipsEnabled);
        modBrowser->onFilmHaloChanged =
            [this](juce::Rectangle<int> r1, juce::Rectangle<int> r2, bool open)
            { onFilmHaloChanged(r1, r2, open); };
        modBrowser->emptyEntryText = "No options";
        modBrowser->emptyFolderText = "Empty folder";
        modBrowser->noFolderText = "Select a group";
        modBrowser->openFirstFolderIfUnselected = false;
        modBrowser->foldersBeforeRootEntries = true;
        modBrowser->onEntryChosen = [this](int id)
        {
            if (modBrowserCombo != nullptr)
            {
                modBrowserCombo->setSelectedId(id + 1,
                                               juce::sendNotificationSync);
                modBrowserCombo->hidePopup();
            }
        };
        modBrowser->onEntryExplanation =
            [this](const BrowserEntry& entry)
        {
            const auto text =
                modMatrixEntryTooltipText(modBrowserParamId, entry.id);

            return text.isNotEmpty() ? text : entry.fullName;
        };
        addChildComponent(*modBrowser);
    }

    modBrowserParamId = parameterId;
    modBrowserCombo = &box;
    modBrowser->setBounds(overlayAreaBounds());
    modBrowser->explanationSectionWidth =
        explanationSectionWidthFor(&box);
    const int textInset = (int) box.getProperties().getWithDefault(
        "filmTextLeftInset", 0);
    modBrowser->open(
        std::move(tree), selectedIndex,
        getLocalArea(&box, box.getLocalBounds()),
        filmTextLeftX(box, textInset));
    modBrowser->toFront(true);
}

void MacroSixEditor::showIrMenu()
{
    if (irBrowser != nullptr && irBrowser->isVisible())
        return;

    if (masterFxOverlay == nullptr)
        return;

    closeBrowserPopups();

    if (irBrowser == nullptr)
    {
        irBrowser = std::make_unique<BrowserPopup>();
        irBrowser->setExplanationTipsEnabled(tooltipsEnabled);
        irBrowser->onFilmHaloChanged =
            [this](juce::Rectangle<int> r1, juce::Rectangle<int> r2, bool open)
            { onFilmHaloChanged(r1, r2, open); };
        irBrowser->emptyEntryText = "No IRs";
        irBrowser->emptyFolderText = "Empty folder";
        irBrowser->noFolderText = "Select a folder";
        irBrowser->openFirstFolderIfUnselected = false;
        irBrowser->onEntryChosen = [this](int id)
        {
            if (masterFxOverlay != nullptr)
                masterFxOverlay->selectIrIndex(id);
        };
        irBrowser->onEntryExplanation =
            [this](const BrowserEntry& entry)
        {
            return irModelTooltipText(entry.id);
        };
        addChildComponent(*irBrowser);
    }

    polyui::BrowserFolderNode tree;

    for (int i = 0; i < masterFxOverlay->irItemCount(); ++i)
    {
        polyui::BrowserEntry entry;
        entry.name = masterFxOverlay->irItemText(i);
        entry.id = i;
        tree.entries.push_back(std::move(entry));
    }

    irBrowser->setBounds(overlayAreaBounds());
    irBrowser->open(std::move(tree), masterFxOverlay->selectedIrIndex(),
                    masterFxOverlay->irComboAreaIn(*this));
    irBrowser->toFront(true);
}

void MacroSixEditor::stepFilterType(int delta)
{
    auto* choice = dynamic_cast<juce::AudioParameterChoice*>(
        processor.apvts.getParameter("filterType"));

    if (choice == nullptr || choice->choices.isEmpty())
        return;

    // Step in the order the two-column filter browser displays: folders
    // first (with their entries), then the single root entries (folders and
    // entries sorted alphabetically by buildFilterTree). Raw parameter
    // indices interleave the families and make the buttons jump out of a
    // folder mid-list.
    const auto order = polyui::entryIdsInDisplayOrder(
        polyui::buildFilterTree(choice->choices), true);

    if (order.empty())
        return;

    const int current = juce::jlimit(
        0, choice->choices.size() - 1,
        (int) processor.apvts.getRawParameterValue("filterType")->load());
    const int index =
        polyui::stepIdInDisplayOrder(order, current, delta);

    choice->setValueNotifyingHost(
        choice->convertTo0to1((float) index));

    if (filterBrowser != nullptr && filterBrowser->isVisible())
        filterBrowser->close();
}

void MacroSixEditor::selectFilterTypeEdge(bool last)
{
    auto* choice = dynamic_cast<juce::AudioParameterChoice*>(
        processor.apvts.getParameter("filterType"));

    if (choice == nullptr || choice->choices.isEmpty())
        return;

    const auto order = polyui::entryIdsInDisplayOrder(
        polyui::buildFilterTree(choice->choices), true);

    if (order.empty())
        return;

    const int index = last ? order.back() : order.front();
    choice->setValueNotifyingHost(choice->convertTo0to1((float) index));

    if (filterBrowser != nullptr && filterBrowser->isVisible())
        filterBrowser->close();
}

juce::String MacroSixEditor::selectedPresetName() const
{
    return selectedPresetFile().getFileName();
}

void MacroSixEditor::syncPresetSelection()
{
    const auto storedPreset =
        processor.apvts.state.getProperty("preset", "").toString();

    const auto hostGeneration = processor.getHostStateGeneration();
    const bool hostJustRestored = hostGeneration != lastHostStateGeneration;

    if (hostJustRestored)
    {
        lastHostStateGeneration = hostGeneration;

        // The host has restored the DAW project state; global GUI style wins.
        loadGuiState();

        const int guiTheme = (int) processor.apvts.state.getProperty(
            "theme", currentTheme);
        const int guiNumbers = (int) processor.apvts.state.getProperty(
            "numbersMode", numbersMode);

        // Re-apply even when the theme index is unchanged: the project state
        // may have overwritten the per-theme style values.
        setTheme(guiTheme, false);

        if (guiNumbers != numbersMode)
            setNumbersMode(guiNumbers, false);

    }

    if (hostJustRestored || storedPreset != lastPresetProperty)
    {
        lastPresetProperty = storedPreset;

        if (storedPreset.isEmpty())
            presetBox.setSelectedId(0, juce::dontSendNotification);
        else
            selectPresetByName(storedPreset);

        if (storedPreset.isEmpty())
            updatePresetSaveButtonState();

        currentPresetDescription =
            processor.apvts.state.getProperty("description", "").toString().trim();
        currentPresetTags = klangtags::parse(
            processor.apvts.state.getProperty("tags", "").toString());
        rememberLoadedPresetFile(selectedPresetFile());
        revealSequencerIfNoteModeActive();
        syncTutorialOverlayFromState();
    }
}

void MacroSixEditor::syncTutorialOverlayFromState()
{
    if (tutorialOverlay == nullptr)
        return;

    if (tutorialImageViewer != nullptr)
        tutorialImageViewer->setVisible(false);

    const auto tutorialId =
        processor.apvts.state.getProperty("tutorial", "").toString().trim();

    if (tutorialId.isNotEmpty())
    {
        showTutorialOverlay(tutorialId);
        return;
    }

    if (tutorialDocked)
        setTutorialDocked(false);

    if (tutorialOverlay->isVisible())
        tutorialOverlay->setVisible(false);
}

void MacroSixEditor::showTutorialOverlay(const juce::String& tutorialId)
{
    if (tutorialOverlay == nullptr || tutorialId.isEmpty())
        return;

    if (tutorialImageViewer != nullptr)
        tutorialImageViewer->setVisible(false);

    // Reopening a tutorial preset always starts fresh: floating right-docked,
    // full-height, expanded and scrolled to the top. The window never
    // carries its old drag/resize/minimized/docked state over to the next
    // preset load.
    if (tutorialDocked)
        setTutorialDocked(false);

    if (! tutorialOverlay->loadTutorial(tutorialId))
    {
        tutorialOverlay->setVisible(false);
        return;
    }

    tutorialOverlay->setAttachedToEditor(false);
    tutorialOverlay->dockToRight(getLocalBounds());
    tutorialOverlay->setVisible(true);
    tutorialOverlay->toFront(true);
}

bool MacroSixEditor::isLegacyFilmExactSize() const
{
    const int h = getHeight();
    const int w = getWidth();

    if (h != 724 && h != 792)
        return false;

    const int aspectW = juce::roundToInt(
        (float) h * (float) klangtheme::film::layout::editorWidth
        / (float) klangtheme::film::layout::editorHeight);

    return w == klangtheme::film::layout::editorWidth || w == aspectW;
}

float MacroSixEditor::contentScale() const
{
    constexpr int dw = klangtheme::film::layout::editorWidth;
    constexpr int dh = klangtheme::film::layout::editorHeight;
    return juce::jmin((float) getWidth() / (float) dw,
                      (float) getHeight() / (float) dh);
}

int MacroSixEditor::filmTextLeftX(juce::Component& component,
                                  int localTextX) const
{
    return getLocalArea(&component,
                        juce::Rectangle<int>(localTextX, 0, 1,
                                             juce::jmax(1, component.getHeight())))
        .getX();
}

juce::Rectangle<int> MacroSixEditor::overlayAreaBounds() const
{
    if (! tutorialDocked)
        return getLocalBounds();

    const float scale = contentScale();
    constexpr int dw = klangtheme::film::layout::editorWidth;
    constexpr int dh = klangtheme::film::layout::editorHeight;
    const int width = juce::jmin(
        getWidth(),
        juce::roundToInt((float) dw * scale));
    const int height = juce::jmin(
        getHeight(),
        juce::roundToInt((float) dh * scale));

    return { 0, 0, juce::jmax(1, width), juce::jmax(1, height) };
}

void MacroSixEditor::updateTutorialDockBounds()
{
    if (tutorialOverlay == nullptr || ! tutorialDocked)
        return;

    const float scale = contentScale();
    constexpr int dw = klangtheme::film::layout::editorWidth;
    const int synthWidth = juce::jlimit(
        0, getWidth(),
        juce::roundToInt((float) dw * scale));
    tutorialOverlay->setBounds(
        synthWidth, 0, juce::jmax(1, getWidth() - synthWidth), getHeight());
}

void MacroSixEditor::toggleTutorialDocked()
{
    setTutorialDocked(! tutorialDocked);
}

void MacroSixEditor::setTutorialDocked(bool shouldDock)
{
    if (tutorialOverlay == nullptr || tutorialDocked == shouldDock)
        return;

    if (shouldDock)
    {
        tutorialPreDockWidth = getWidth();
        tutorialPreDockHeight = getHeight();
        tutorialDocked = true;
        tutorialOverlay->setAttachedToEditor(true);

        if (auto* constrainer = getConstrainer())
            constrainer->setFixedAspectRatio(
                (double) (klangtheme::film::layout::editorWidth
                          + tutorialDockBaseWidth)
                    / (double) klangtheme::film::layout::editorHeight);

        const float scale = contentScale();
        const int extra = juce::jmax(
            280, juce::roundToInt((float) tutorialDockBaseWidth * scale));
        int targetWidth = getWidth() + extra;
        int targetHeight = getHeight();

        // Keep the widened editor inside the display's usable area: if the
        // new docked width would extend past the right/bottom edge, scale the
        // whole editor down proportionally so both the synth content and the
        // tutorial section stay visible. Do not rely on isOnDesktop(): hosted
        // plugin editors can live inside a DAW-owned window while still
        // reporting valid screen bounds.
        const auto currentScreen = getScreenBounds();

        if (currentScreen.getWidth() > 0 && currentScreen.getHeight() > 0)
        {
            auto& displays = juce::Desktop::getInstance().getDisplays();
            auto* display =
                displays.getDisplayForPoint(currentScreen.getCentre().toFloat());

            if (display == nullptr)
                display = displays.getDisplayForRect(currentScreen);

            if (display == nullptr)
                display = displays.getPrimaryDisplay();

            if (display != nullptr)
            {
                // Leave room for host window frames/shadows around the editor.
                const auto area = display->userBounds.reduced(16.0f);
                const int availableWidth = (int) area.getRight()
                    - juce::jmax(currentScreen.getX(), (int) area.getX());
                const int availableHeight = (int) area.getBottom()
                    - juce::jmax(currentScreen.getY(), (int) area.getY());

                if (availableWidth > 0 && availableHeight > 0)
                {
                    const float fit = juce::jmin(
                        1.0f,
                        (float) availableWidth / (float) targetWidth,
                        (float) availableHeight / (float) targetHeight);

                    if (fit < 0.999f)
                    {
                        targetWidth = juce::jmax(
                            1, (int) std::floor((float) targetWidth * fit));
                        targetHeight = juce::jmax(
                            1, (int) std::floor((float) targetHeight * fit));
                    }
                }
            }
        }

        setSize(targetWidth, targetHeight);
        updateTutorialDockBounds();
        tutorialOverlay->toFront(true);
        return;
    }

    tutorialDocked = false;
    tutorialOverlay->setAttachedToEditor(false);

    if (auto* constrainer = getConstrainer())
        constrainer->setFixedAspectRatio(
            (double) klangtheme::film::layout::editorWidth
                / (double) klangtheme::film::layout::editorHeight);

    if (tutorialPreDockWidth > 0 && tutorialPreDockHeight > 0)
    {
        setSize(tutorialPreDockWidth, tutorialPreDockHeight);
    }
    else
    {
        const float scale = contentScale();
        const int newWidth = juce::jmax(
            900, juce::roundToInt((float) designtokens::editorWidth * scale));
        setSize(newWidth, getHeight());
    }

    tutorialPreDockWidth = 0;
    tutorialPreDockHeight = 0;

    if (tutorialOverlay->isVisible())
        tutorialOverlay->dockToRight(getLocalBounds());
}

void MacroSixEditor::bringTutorialOverlayToFront()
{
    if (tutorialOverlay != nullptr && tutorialOverlay->isVisible())
        tutorialOverlay->toFront(false);
}

void MacroSixEditor::rememberLoadedPresetFile(const juce::File& file)
{
    if (! file.existsAsFile())
    {
        lastLoadedPresetPath.clear();
        lastLoadedPresetMtime = 0;
        lastLoadedPresetSize = -1;
        return;
    }

    lastLoadedPresetPath = file.getFullPathName();
    lastLoadedPresetMtime = file.getLastModificationTime().toMilliseconds();
    lastLoadedPresetSize = file.getSize();
}

bool MacroSixEditor::presetFileChangedSinceLoad(const juce::File& file) const
{
    if (! file.existsAsFile())
        return false;

    return file.getFullPathName() != lastLoadedPresetPath
           || file.getLastModificationTime().toMilliseconds()
                  != lastLoadedPresetMtime
           || file.getSize() != lastLoadedPresetSize;
}

void MacroSixEditor::savePresetToFile(const juce::File& file)
{
    writePreset(file);
}

void MacroSixEditor::loadPresetFromFile(const juce::File& file)
{
    auto xml = parsePresetXmlFile(file);

    if (xml == nullptr)
        return;

    auto state = juce::ValueTree::fromXml(*xml);
    state.removeProperty("theme", nullptr);
    removePerThemeStyleProperties(state);
    applyPresetLoad(file, state, currentTheme);
}

bool MacroSixEditor::selectPresetByName(const juce::String& fileName)
{
    // Prefer the relative path (folder/name.xml); fall back to the bare file
    // name so state saved by older versions still selects the preset.
    for (size_t i = 0; i < presetFiles.size(); ++i)
        if (presetKey(presetFiles[i]).equalsIgnoreCase(fileName))
        {
            presetBox.setSelectedId((int)i + 1, juce::dontSendNotification);
            updatePresetSaveButtonState();
            return true;
        }

    for (size_t i = 0; i < presetFiles.size(); ++i)
        if (presetFiles[i].getFileName().equalsIgnoreCase(fileName))
        {
            presetBox.setSelectedId((int)i + 1, juce::dontSendNotification);
            updatePresetSaveButtonState();
            return true;
        }

    presetBox.setSelectedId(0, juce::dontSendNotification);
    updatePresetSaveButtonState();
    return false;
}

void MacroSixEditor::refreshPresetList()
{
    const auto previous = selectedPresetFile();
    presetFiles.clear();
    presetDescriptions.clear();
    presetTags.clear();

    collectPresetFiles(presetDirectory());

    // Init is the bank's home base: pin it to the very top of the list (and
    // therefore of the prev/next order), even if subfolders or A-Z sorting
    // would place it elsewhere.
    {
        const auto root = presetDirectory();

        for (auto it = presetFiles.begin(); it != presetFiles.end(); ++it)
        {
            if (it->getParentDirectory() == root
                && it->getFileNameWithoutExtension().equalsIgnoreCase("Init"))
            {
                const auto initPath = it->getFullPathName();
                presetFiles.erase(it);
                presetFiles.insert(presetFiles.begin(), juce::File(initPath));
                break;
            }
        }
    }

    presetDescriptions.reserve(presetFiles.size());
    presetTags.reserve(presetFiles.size());

    for (const auto& preset : presetFiles)
    {
        presetDescriptions.push_back(readPresetDescription(preset));
        presetTags.push_back(readPresetTags(preset));
    }

    presetBox.clear(juce::dontSendNotification);

    for (size_t i = 0; i < presetFiles.size(); ++i)
    {
        const auto& file = presetFiles[i];
        // The popup already groups by folder, so the closed combo only shows
        // the preset title.
        presetBox.addItem(file.getFileNameWithoutExtension(), (int)i + 1);
    }

    presetBox.setTextWhenNothingSelected(presetFiles.empty() ? "No presets" : "Presets");

    int id = 0;

    if (previous != juce::File())
        for (size_t i = 0; i < presetFiles.size(); ++i)
            if (presetFiles[i] == previous)
            {
                id = (int)i + 1;
                break;
            }

    if (id == 0)
    {
        const auto stored = processor.apvts.state.getProperty("preset", "").toString();

        if (stored.isNotEmpty())
        {
            for (size_t i = 0; i < presetFiles.size(); ++i)
                if (presetKey(presetFiles[i]).equalsIgnoreCase(stored))
                {
                    id = (int)i + 1;
                    break;
                }

            if (id == 0)
                for (size_t i = 0; i < presetFiles.size(); ++i)
                    if (presetFiles[i].getFileName().equalsIgnoreCase(stored))
                    {
                        id = (int)i + 1;
                        break;
                    }
        }
    }

    presetBox.setSelectedId(id, juce::dontSendNotification);

    const bool canStep = presetFiles.size() > 1;
    prevPresetButton.setEnabled(canStep);
    nextPresetButton.setEnabled(canStep);
    updatePresetSaveButtonState();
}

void MacroSixEditor::updatePresetSaveButtonState()
{
    // Tutorial presets are read-only: ordinary Save is disabled while one is
    // selected. Save As stays available and writes a normal preset without
    // the tutorial link.
    const bool tutorial = isTutorialPresetFile(selectedPresetFile());
    presetSaveButton.setEnabled(! tutorial);
    presetSaveButton.setAlpha(tutorial ? 0.4f : 1.0f);
}

void MacroSixEditor::applyPresetLoad(const juce::File& file,
                                     const juce::ValueTree& state, int theme)
{
    const bool settingsOpen =
        (bool) processor.apvts.state.getProperty("settingsOpen", false);
    const bool masterFxOpen =
        (bool) processor.apvts.state.getProperty("masterFxOpen", false);
    const auto presetName = presetKey(file);

    // A user preset switch is one undoable transaction: the snapshot keeps the
    // previous sound and preset metadata so Undo can return to it, and earlier
    // parameter history stays alive because the state is updated in place.
    processor.loadPresetState(
        state, presetName,
        "Load Preset " + file.getFileNameWithoutExtension());

    // The processor filled a missing oscTrim with the model's calibrated
    // default and kept a stored oscTrim. Accept the resulting value as the
    // session memory for the loaded model so the next timer tick does not
    // treat the preset switch as an ordinary model switch.
    reconcileOscTrimTracking();

    currentPresetDescription =
        processor.apvts.state.getProperty("description", "").toString().trim();
    currentPresetTags = klangtags::parse(
        processor.apvts.state.getProperty("tags", "").toString());
    syncModMatrixSlots();
    processor.apvts.state.setProperty("settingsOpen", settingsOpen, nullptr);
    processor.apvts.state.setProperty("masterFxOpen", masterFxOpen, nullptr);

    // Restore the global GUI style (theme, value mode, per-theme colours)
    // after the preset switch.
    loadGuiState();

    const int guiTheme =
        (int) processor.apvts.state.getProperty("theme", theme);
    const int guiNumbers = (int) processor.apvts.state.getProperty(
        "numbersMode", numbersMode);

    processor.apvts.state.setProperty("theme", guiTheme, nullptr);
    processor.apvts.state.setProperty("numbersMode", guiNumbers, nullptr);
    loadNoiseSliderViewFromState();
    applyNoiseOscControls();
    processor.clearDefaultPresetLoaded();

    selectPresetByName(presetName);
    lastPresetProperty = presetName;
    rememberLoadedPresetFile(file);

    setTheme(guiTheme, false);
    setNumbersMode(guiNumbers, false);
    applyMonitorSettings(false);

    // Presets that actively play sequencer notes open on the SEQUENCER panel
    // so the visible controls explain where the sound comes from.
    revealSequencerIfNoteModeActive();

    syncTutorialOverlayFromState();
    updateHistoryButtons();
}

bool MacroSixEditor::keyPressed(const juce::KeyPress& key)
{
    const auto mods = key.getModifiers();

    if (key.getKeyCode() == juce::KeyPress::tabKey)
        return handleTabKey(mods.isShiftDown());

    if (dispatchTabFocusKey(key))
        return true;

    if (dispatchHoverArrowKey(key))
        return true;

    if (mods.isCommandDown() && ! mods.isAltDown())
    {
        const int code = key.getKeyCode();

        if (code == 'Z' || code == 'z')
        {
            requestHistoryStep(mods.isShiftDown());
            return true;
        }
    }

    return juce::AudioProcessorEditor::keyPressed(key);
}

void MacroSixEditor::requestHistoryStep(bool redo)
{
    auto* um = processor.apvts.undoManager;

    if (um == nullptr)
        return;

    if (redo ? ! um->canRedo() : ! um->canUndo())
        return;

    const auto description =
        redo ? um->getRedoDescription() : um->getUndoDescription();
    const bool isPresetStep = description.startsWithIgnoreCase("Load Preset");

    if (! isPresetStep)
    {
        const bool ok = redo ? um->redo() : um->undo();

        if (ok)
            syncAfterHistoryChange();

        updateHistoryButtons();
        return;
    }

    if (historyStepPending)
        return;

    // Preset switches use the same short fade as loading a preset so undoing
    // to a previous preset does not click.
    historyStepPending = true;
    const int generation = ++presetLoadGeneration;
    const auto stateGeneration = processor.getStateLoadGeneration();
    processor.beginPresetFadeOut();

    juce::Component::SafePointer<MacroSixEditor> safeThis(this);
    juce::Timer::callAfterDelay(
        40, [safeThis, redo, generation, stateGeneration]
        {
            if (safeThis == nullptr)
                return;

            if (generation != safeThis->presetLoadGeneration)
            {
                // A newer preset load (or history step) owns the fade now. The
                // pending flag must still be released, otherwise every later
                // preset undo/redo would be blocked by the stale request.
                safeThis->historyStepPending = false;
                return;
            }

            // Host state restore cleared/replaced the undo history since the
            // request; do not undo into the freshly restored state.
            if (stateGeneration != safeThis->processor.getStateLoadGeneration())
            {
                safeThis->historyStepPending = false;
                safeThis->updateHistoryButtons();
                safeThis->processor.endPresetFadeOut();
                return;
            }

            if (auto* um = safeThis->processor.apvts.undoManager)
            {
                // A parameter edit can land on the undo stack during the 40 ms
                // fade delay; only undo/redo when the step is still a preset
                // load step.
                const auto description = redo ? um->getRedoDescription()
                                              : um->getUndoDescription();

                if (description.startsWithIgnoreCase("Load Preset"))
                {
                    const bool ok = redo ? um->redo() : um->undo();

                    if (ok)
                    {
                        safeThis->syncAfterHistoryChange();
                        safeThis->revealSequencerIfNoteModeActive();
                    }
                }

                safeThis->updateHistoryButtons();
            }

            safeThis->historyStepPending = false;
            safeThis->processor.endPresetFadeOut();
        });
}

void MacroSixEditor::syncAfterHistoryChange()
{
    if (auto* overlay = tutorialImageViewer.get())
        overlay->setVisible(false);

    currentPresetDescription =
        processor.apvts.state.getProperty("description", "").toString().trim();
    currentPresetTags = klangtags::parse(
        processor.apvts.state.getProperty("tags", "").toString());
    syncModMatrixSlots();
    reconcileOscTrimTracking();

    const int savedTheme =
        (int) processor.apvts.state.getProperty("theme", currentTheme);
    if (savedTheme != currentTheme)
        setTheme(savedTheme, false);

    const int savedNumbers =
        (int) processor.apvts.state.getProperty("numbersMode", numbersMode);
    if (savedNumbers != numbersMode)
        setNumbersMode(savedNumbers, false);

    loadNoiseSliderViewFromState();
    applyNoiseOscControls();

    syncPresetSelection();
    updatePresetSaveButtonState();

    // Follow the restored tutorial link; only reset the tutorial window when
    // the tutorial actually changes (parameter undo must not reset it).
    if (tutorialOverlay != nullptr)
    {
        const auto tutorialId =
            processor.apvts.state.getProperty("tutorial", "").toString().trim();

        if (tutorialId.isNotEmpty())
        {
            if (! tutorialOverlay->isVisible()
                || tutorialOverlay->currentTutorialId() != tutorialId)
                syncTutorialOverlayFromState();
        }
        else if (tutorialOverlay->isVisible())
        {
            syncTutorialOverlayFromState();
        }
    }

    updateHistoryButtons();
}

bool MacroSixEditor::loadPreset(const juce::File& file)
{
    auto xml = parsePresetXmlFile(file);

    if (xml == nullptr)
        return false;

    auto state = juce::ValueTree::fromXml(*xml);

    if (! state.isValid())
        return false;

    // The theme belongs to the plugin state, not to presets. Presets saved by
    // older versions may still contain it, so drop it before loading and keep
    // the current theme.
    const int theme = (int)processor.apvts.state.getProperty("theme", currentTheme);
    state.removeProperty("theme", nullptr);
    removePerThemeStyleProperties(state);
    state.removeProperty("numbersMode", nullptr);
    state.removeProperty("animationMode", nullptr);
    state.removeProperty("tooltipsEnabled", nullptr);

    for (int m = 1; m <= 3; ++m)
    {
        const auto suffix = juce::String(m);
        state.removeProperty("midiMacro" + suffix + "Channel", nullptr);
        state.removeProperty("midiMacro" + suffix + "CC", nullptr);
    }

    state.removeProperty("filterAnim", nullptr);
    state.removeProperty("envAnim", nullptr);
    state.removeProperty("filterEnvAnim", nullptr);
    state.removeProperty("auxEnvAnim", nullptr);
    state.removeProperty("ampEnvAnim", nullptr);
    state.removeProperty("seqPanel", nullptr);
    state.removeProperty("settingsOpen", nullptr);
    state.removeProperty("masterFxOpen", nullptr);
    // The active NOISE / AUX OSC / TRIM slider view is a local editing view;
    // keep it out of presets so loading a preset never changes the panel
    // layout.
    state.removeProperty("auxOscSliderMode", nullptr);
    state.removeProperty("noiseSliderView", nullptr);
    clearSaveDialogProperties(state);

    // Briefly fade out, swap the state while silent, then fade back in so a
    // preset change does not click.
    const int generation = ++presetLoadGeneration;
    const auto stateGeneration = processor.getStateLoadGeneration();
    processor.beginPresetFadeOut();

    juce::Component::SafePointer<MacroSixEditor> safeThis(this);
    juce::Timer::callAfterDelay(
        40, [safeThis, file, state, theme, generation, stateGeneration]
        {
            if (safeThis == nullptr || generation != safeThis->presetLoadGeneration)
                return;

            // A host state restore/startup Init load in the meantime owns the
            // processor state; do not overwrite it with the stale preset.
            if (stateGeneration != safeThis->processor.getStateLoadGeneration())
            {
                safeThis->processor.endPresetFadeOut();
                return;
            }

            safeThis->applyPresetLoad(file, state, theme);
            safeThis->processor.endPresetFadeOut();
        });

    return true;
}

juce::String MacroSixEditor::readPresetDescription(
    const juce::File& file) const
{
    if (! file.existsAsFile())
        return {};

    auto xml = parsePresetXmlFile(file);

    if (xml == nullptr)
        return {};

    return xml->getStringAttribute("description").trim();
}

juce::StringArray MacroSixEditor::readPresetTags(
    const juce::File& file) const
{
    if (! file.existsAsFile())
        return {};

    auto xml = parsePresetXmlFile(file);

    if (xml == nullptr)
        return {};

    return klangtags::parse(xml->getStringAttribute("tags"));
}

std::vector<juce::String> MacroSixEditor::allKnownPresetTags() const
{
    std::vector<juce::String> result;

    for (const auto& tags : presetTags)
        for (const auto& tag : tags)
        {
            const auto normalized = klangtags::normalizeTag(tag);

            if (normalized.isEmpty())
                continue;

            const bool exists = std::any_of(
                result.begin(), result.end(),
                [&normalized](const juce::String& existing)
                {
                    return existing.equalsIgnoreCase(normalized);
                });

            if (! exists)
                result.push_back(normalized);
        }

    std::sort(result.begin(), result.end(),
              [](const juce::String& a, const juce::String& b)
              {
                  return a.compareIgnoreCase(b) < 0;
              });

    return result;
}

void MacroSixEditor::writePreset(const juce::File& file)
{
    writePreset(file, currentPresetDescription, false, currentPresetTags);
}

void MacroSixEditor::writePreset(const juce::File& file,
                                 const juce::String& description,
                                 bool detachTutorial,
                                 const juce::StringArray& tags)
{
    // Safety net: tutorial preset files and the reserved Tutorial folder must
    // stay untouched. Save is disabled for them and Save As rejects tutorial
    // targets in its dialog; this guard also protects any other code path that
    // tries to write over one or place a preset in that folder.
    if (isTutorialPresetLocation(file))
    {
        juce::AlertWindow::showMessageBoxAsync(
            juce::MessageBoxIconType::WarningIcon, "Preset",
            isTutorialPresetFile(file)
                ? "Tutorial presets are read-only.\n"
                  "Use Save As to store your changes in a new preset."
                : "Presets cannot be saved in the Tutorial folder.",
            "OK", this);
        return;
    }

    auto state = processor.apvts.copyState();
    const auto cleanDescription = description.trim();
    const auto cleanTags = klangtags::parse(klangtags::serialize(tags));
    const auto serializedTags = klangtags::serialize(cleanTags);

    if (cleanDescription.isNotEmpty())
        state.setProperty("description", cleanDescription, nullptr);
    else
        state.removeProperty("description", nullptr);

    if (serializedTags.isNotEmpty())
        state.setProperty("tags", serializedTags, nullptr);
    else
        state.removeProperty("tags", nullptr);

    // Save As from a tutorial preset creates a normal preset: the new file
    // must not keep the tutorial reference, otherwise it would reopen the
    // tutorial on every load.
    if (detachTutorial)
        state.removeProperty("tutorial", nullptr);

    state.setProperty("ladderOrder", 2, nullptr);
    state.setProperty("lfoShapeOrder", 2, nullptr);
    state.setProperty("envModeOrder", 3, nullptr);
    state.setProperty("oscTriggerOrder", 2, nullptr);
    state.setProperty("filterTypeOrder", 2, nullptr);
    state.setProperty("harmonicsOrder", 2, nullptr);
    state.setProperty("timbreOrder", 2, nullptr);
    state.setProperty("bipolarDefaultsFixed", 2, nullptr);
    state.setProperty("irMixOrder", 2, nullptr);
    state.setProperty("tapeDriveGainComp", 1, nullptr);
    state.setProperty("inputCurveOrder", 2, nullptr);
    state.setProperty("preset", presetKey(file), nullptr);
    // Presets must not carry the theme; it is part of the plugin/DAW state.
    state.removeProperty("theme", nullptr);
    removePerThemeStyleProperties(state);
    state.removeProperty("numbersMode", nullptr);
    state.removeProperty("animationMode", nullptr);
    state.removeProperty("tooltipsEnabled", nullptr);

    for (int m = 1; m <= 3; ++m)
    {
        const auto suffix = juce::String(m);
        state.removeProperty("midiMacro" + suffix + "Channel", nullptr);
        state.removeProperty("midiMacro" + suffix + "CC", nullptr);
    }

    state.removeProperty("filterAnim", nullptr);
    state.removeProperty("envAnim", nullptr);
    state.removeProperty("filterEnvAnim", nullptr);
    state.removeProperty("auxEnvAnim", nullptr);
    state.removeProperty("ampEnvAnim", nullptr);
    state.removeProperty("seqPanel", nullptr);
    state.removeProperty("settingsOpen", nullptr);
    state.removeProperty("masterFxOpen", nullptr);
    // The active NOISE / AUX OSC / TRIM slider view is a local editing view;
    // keep it out of presets so loading a preset never changes the panel
    // layout.
    state.removeProperty("auxOscSliderMode", nullptr);
    state.removeProperty("noiseSliderView", nullptr);
    clearSaveDialogProperties(state);

    // Store the stable model id next to the numeric shape value. The numeric
    // master index stays for backward compatibility; newer loaders resolve the
    // id first so presets survive any future menu/order change.
    for (int i = 0; i < state.getNumChildren(); ++i)
    {
        auto child = state.getChild(i);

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

    annotateModChoiceStableIds(state);

    auto xml = state.createXml();

    if (xml == nullptr)
        return;

    file.getParentDirectory().createDirectory();

    if (!xml->writeTo(file))
    {
        juce::AlertWindow::showMessageBoxAsync(
            juce::MessageBoxIconType::WarningIcon, "Preset",
            "Could not write\n" + file.getFullPathName(), "OK", this);
        return;
    }

    processor.clearDefaultPresetLoaded();

    const auto presetName = presetKey(file);
    processor.apvts.state.setProperty("preset", presetName, nullptr);

    if (cleanDescription.isNotEmpty())
        processor.apvts.state.setProperty("description", cleanDescription,
                                          nullptr);
    else
        processor.apvts.state.removeProperty("description", nullptr);

    if (serializedTags.isNotEmpty())
        processor.apvts.state.setProperty("tags", serializedTags, nullptr);
    else
        processor.apvts.state.removeProperty("tags", nullptr);

    if (detachTutorial)
    {
        processor.apvts.state.removeProperty("tutorial", nullptr);
        syncTutorialOverlayFromState();
    }

    currentPresetDescription = cleanDescription;
    currentPresetTags = cleanTags;
    lastPresetProperty = presetName;
    rememberLoadedPresetFile(file);

    refreshPresetList();

    for (size_t i = 0; i < presetFiles.size(); ++i)
        if (presetFiles[i] == file)
        {
            presetBox.setSelectedId((int)i + 1, juce::dontSendNotification);
            break;
        }

    updatePresetSaveButtonState();
}

void MacroSixEditor::showSavePresetDialog(bool saveAs, bool restoringFromState)
{
    juce::File selected = selectedPresetFile();

    if (restoringFromState)
    {
        const auto targetKey =
            processor.apvts.state.getProperty("saveDialogTarget", "").toString();

        for (const auto& file : presetFiles)
            if (presetKey(file).equalsIgnoreCase(targetKey))
            {
                selected = file;
                break;
            }
    }

    const bool hasSelected = selected.existsAsFile();
    const bool selectedTutorial = isTutorialPresetFile(selected);

    // Tutorial presets cannot be saved onto themselves. Ordinary Save is
    // unreachable for them (the Save button is disabled); keep this guard for
    // any direct call. Save As remains available and saves a normal copy.
    if (! saveAs && selectedTutorial)
        return;

    const bool saveAsMode = saveAs || ! hasSelected;
    activeSaveDialogMode = saveAsMode ? 2 : 1;
    activeSaveDialogTargetKey = presetKey(selected);
    const auto initial = saveAsMode
                             ? (hasSelected
                                    ? selected.getFileNameWithoutExtension()
                                          + " Copy"
                                    : juce::String("Preset"))
                             : juce::String();
    const auto folders = collectPresetFolderOptions();
    auto initialFolder = hasSelected ? presetFolderKeyFor(selected)
                                     : juce::String();
    bool folderFound = false;

    for (const auto& option : folders)
        if (option.key.equalsIgnoreCase(initialFolder))
        {
            initialFolder = option.key;
            folderFound = true;
            break;
        }

    if (! folderFound)
        initialFolder.clear();

    // A Save As copy of a tutorial starts in the bank root instead of the
    // Tutorial folder, so freestanding copies do not mix with the series.
    if (hasSelected && selectedTutorial)
        initialFolder.clear();

    const auto initialDescription =
        hasSelected ? readPresetDescription(selected)
                    : currentPresetDescription;
    const auto initialTags = hasSelected ? readPresetTags(selected)
                                         : currentPresetTags;
    const auto knownTags = allKnownPresetTags();

    if (presetDialog == nullptr)
    {
        presetDialog = std::make_unique<PresetNameDialog>();
        addChildComponent(*presetDialog);
    }

    presetDialog->validateName =
        [this](const juce::String& value, const juce::String& folderKey)
    {
        if (isTutorialFolderKey(folderKey))
            return juce::String("Presets cannot be saved in the Tutorial folder.");

        auto basic = validatePresetNameInput(value);

        if (basic.isNotEmpty())
            return basic;

        const auto name = sanitizePresetFileName(value);
        const auto target =
            presetFolderFor(folderKey).getChildFile(name + ".xml");

        if (isTutorialPresetLocation(target))
            return juce::String("Tutorial presets cannot be overwritten.");

        return juce::String();
    };
    presetDialog->validateFolderName =
        [](const juce::String& folderKey)
    {
        if (isTutorialFolderKey(folderKey))
            return juce::String("The Tutorial folder is reserved for tutorial presets.");

        return juce::String();
    };

    presetDialog->setBounds(overlayAreaBounds());

    if (saveAsMode)
    {
        presetDialog->configure("Save Preset as:", {}, initial, "Save",
                                &folders, initialFolder, true,
                                initialDescription, {}, true, initialTags,
                                &knownTags);
    }
    else
    {
        auto display = presetKey(selected);

        if (display.endsWithIgnoreCase(".xml"))
            display = display.dropLastCharacters(4);

        presetDialog->configure("Save Preset:", {}, {}, "Save",
                                nullptr, {}, true, initialDescription, display,
                                true, initialTags, &knownTags);
    }

    presetDialog->onCancel = [this]
    {
        if (presetDialog != nullptr)
            presetDialog->setVisible(false);

        clearSaveDialogState();
    };
    presetDialog->onAccept = [this, saveAsMode, selected](
                                 const juce::String& raw,
                                 const juce::String& folderKey,
                                 const juce::String& description,
                                 const juce::StringArray& tags)
    {
        if (presetDialog != nullptr)
            presetDialog->setVisible(false);

        clearSaveDialogState();

        if (! saveAsMode)
        {
            if (selected.existsAsFile())
                writePreset(selected, description, false, tags);

            return;
        }

        if (isTutorialFolderKey(folderKey))
            return;

        const auto name = sanitizePresetFileName(raw);

        if (name.isEmpty())
            return;

        const auto file =
            presetFolderFor(folderKey).getChildFile(name + ".xml");
        writePreset(file, description, true, tags);
    };

    presetDialog->setVisible(true);
    presetDialog->toFront(true);

    if (restoringFromState)
    {
        const auto& props = processor.apvts.state;
        PresetNameDialog::State state;
        state.nameText = props.getProperty("saveDialogName", "").toString();
        state.descriptionText =
            props.getProperty("saveDialogDescription", "").toString();
        state.folderKey =
            props.getProperty("saveDialogFolder", "").toString();
        state.messageText =
            props.getProperty("saveDialogMessage", "").toString();
        state.newFolderText =
            props.getProperty("saveDialogNewFolder", "").toString();
        state.creatingFolder =
            (bool) props.getProperty("saveDialogCreatingFolder", false);
        state.focusTarget = (int) props.getProperty("saveDialogFocus", 0);
        state.nameCaret = (int) props.getProperty("saveDialogNameCaret", 0);
        state.descriptionCaret =
            (int) props.getProperty("saveDialogDescriptionCaret", 0);
        state.newFolderCaret =
            (int) props.getProperty("saveDialogNewFolderCaret", 0);
        state.tags = initialTags;

        if (props.hasProperty("saveDialogTags"))
            state.tags = klangtags::parse(
                props.getProperty("saveDialogTags", "").toString());

        state.tagsInput =
            props.getProperty("saveDialogTagsInput", "").toString();
        state.tagsCaret = (int) props.getProperty("saveDialogTagsCaret", 0);
        presetDialog->restoreState(state);
        persistSaveDialogState();
    }
    else
    {
        presetDialog->focusFirstControl();
        persistSaveDialogState();
    }
}

void MacroSixEditor::persistSaveDialogState()
{
    if (activeSaveDialogMode == 0 || presetDialog == nullptr)
        return;

    auto& state = processor.apvts.state;
    const auto dialogState = presetDialog->getState();

    const auto setString = [&state](const char* key, const juce::String& value)
    {
        if (state.getProperty(key).toString() != value
            || ! state.hasProperty(key))
            state.setProperty(key, value, nullptr);
    };
    const auto setInt = [&state](const char* key, int value)
    {
        if ((int) state.getProperty(key, -999999) != value)
            state.setProperty(key, value, nullptr);
    };
    const auto setBool = [&state](const char* key, bool value)
    {
        if ((bool) state.getProperty(key, false) != value
            || ! state.hasProperty(key))
            state.setProperty(key, value, nullptr);
    };

    setInt("saveDialogMode", activeSaveDialogMode);
    setString("saveDialogTarget", activeSaveDialogTargetKey);
    setString("saveDialogName", dialogState.nameText);
    setString("saveDialogDescription", dialogState.descriptionText);
    setString("saveDialogFolder", dialogState.folderKey);
    setString("saveDialogMessage", dialogState.messageText);
    setString("saveDialogNewFolder", dialogState.newFolderText);
    setString("saveDialogTags", klangtags::serialize(dialogState.tags));
    setString("saveDialogTagsInput", dialogState.tagsInput);
    setBool("saveDialogCreatingFolder", dialogState.creatingFolder);
    setInt("saveDialogFocus", dialogState.focusTarget);
    setInt("saveDialogNameCaret", dialogState.nameCaret);
    setInt("saveDialogDescriptionCaret", dialogState.descriptionCaret);
    setInt("saveDialogNewFolderCaret", dialogState.newFolderCaret);
    setInt("saveDialogTagsCaret", dialogState.tagsCaret);
}

void MacroSixEditor::clearSaveDialogState()
{
    activeSaveDialogMode = 0;
    activeSaveDialogTargetKey.clear();
    clearSaveDialogProperties(processor.apvts.state);
}

void MacroSixEditor::restoreSaveDialogFromState()
{
    const int mode =
        (int) processor.apvts.state.getProperty("saveDialogMode", 0);

    if (mode < 1 || mode > 2)
        return;

    showSavePresetDialog(mode == 2, true);
}

void MacroSixEditor::showRenamePresetDialog(const juce::File& file)
{
    if (! file.existsAsFile())
        return;

    const auto initial = file.getFileNameWithoutExtension();

    showPresetDialog("Rename Preset:", {}, initial, "Rename",
                     [this, file](const juce::String& raw)
                     {
                         const auto name = sanitizePresetFileName(raw);

                         if (name.isEmpty())
                             return;

                         const auto target =
                             file.getParentDirectory().getChildFile(name + ".xml");

                         if (target.getFullPathName().equalsIgnoreCase(
                                 file.getFullPathName()))
                             return;

                         if (target.existsAsFile())
                         {
                             showPresetDialog(
                                 "Overwrite \"" + target.getFileNameWithoutExtension()
                                     + "\"?",
                                 {}, {}, "Overwrite",
                                 [this, file, target](const juce::String&)
                                 {
                                     renamePresetFile(file, target);
                                 });
                         }
                         else
                         {
                             renamePresetFile(file, target);
                         }
                     });
}

void MacroSixEditor::renamePresetFile(const juce::File& file,
                                      const juce::File& target)
{
    if (! file.existsAsFile()
        || target.getFullPathName().equalsIgnoreCase(file.getFullPathName()))
        return;

    const auto selected = selectedPresetFile();
    const bool wasSelected = selected.getFullPathName().equalsIgnoreCase(
        file.getFullPathName());
    const auto storedPreset =
        processor.apvts.state.getProperty("preset", "").toString();
    const bool statePointsToFile = storedPreset.equalsIgnoreCase(presetKey(file));

    const bool moved = target.existsAsFile() ? file.replaceFileIn(target)
                                             : file.moveFileTo(target);

    if (! moved)
    {
        juce::AlertWindow::showMessageBoxAsync(
            juce::MessageBoxIconType::WarningIcon, "Preset",
            "Could not rename\n" + file.getFullPathName(), "OK", this);
        return;
    }

    const auto newKey = presetKey(target);
    const bool affectsCurrent = wasSelected || statePointsToFile;

    if (affectsCurrent)
    {
        processor.apvts.state.setProperty("preset", newKey, nullptr);
        lastPresetProperty = newKey;
    }

    refreshPresetList();

    if (affectsCurrent)
        selectPresetByName(newKey);
}

void MacroSixEditor::movePresetToFolder(const juce::File& file,
                                        const juce::String& folderKey)
{
    if (! file.existsAsFile() || isTutorialPresetLocation(file))
        return;

    if (isTutorialFolderKey(folderKey))
        return;

    const auto destination = presetFolderFor(folderKey);

    if (folderKey.equalsIgnoreCase(presetFolderKeyFor(file)))
        return;

    const auto target = destination.getChildFile(file.getFileName());

    if (target.getFullPathName().equalsIgnoreCase(file.getFullPathName()))
        return;

    if (target.existsAsFile())
    {
        showPresetDialog(
            "Overwrite \"" + target.getFileNameWithoutExtension() + "\"?",
            {}, {}, "Overwrite",
            [this, file, target](const juce::String&)
            {
                movePresetFile(file, target);
            });
        return;
    }

    movePresetFile(file, target);
}

void MacroSixEditor::movePresetFile(const juce::File& file,
                                    const juce::File& target)
{
    if (! file.existsAsFile()
        || target.getFullPathName().equalsIgnoreCase(file.getFullPathName()))
        return;

    const auto selected = selectedPresetFile();
    const bool wasSelected = selected.getFullPathName().equalsIgnoreCase(
        file.getFullPathName());
    const auto storedPreset =
        processor.apvts.state.getProperty("preset", "").toString();
    const bool statePointsToFile = storedPreset.equalsIgnoreCase(presetKey(file));

    target.getParentDirectory().createDirectory();

    const bool moved = target.existsAsFile() ? file.replaceFileIn(target)
                                             : file.moveFileTo(target);

    if (! moved)
    {
        juce::AlertWindow::showMessageBoxAsync(
            juce::MessageBoxIconType::WarningIcon, "Preset",
            "Could not move\n" + file.getFullPathName(), "OK", this);
        return;
    }

    const auto newKey = presetKey(target);
    const bool affectsCurrent = wasSelected || statePointsToFile;

    if (affectsCurrent)
    {
        processor.apvts.state.setProperty("preset", newKey, nullptr);
        lastPresetProperty = newKey;
    }

    refreshPresetList();

    if (affectsCurrent)
        selectPresetByName(newKey);
}

void MacroSixEditor::showDeletePresetDialog(const juce::File& file)
{
    if (! file.existsAsFile() || isTutorialPresetLocation(file))
        return;

    auto display = presetKey(file);

    if (display.endsWithIgnoreCase(".xml"))
        display = display.dropLastCharacters(4);

    display = display.replace("/", " / ");

    showPresetDialog("Really delete \"" + display + "\"?",
                     {}, {}, "Confirm",
                     [this, file](const juce::String&)
                     {
                         deletePresetFile(file);
                     });
}

void MacroSixEditor::deletePresetFile(const juce::File& file)
{
    if (! file.existsAsFile() || isTutorialPresetLocation(file))
        return;

    const auto selected = selectedPresetFile();
    const bool wasSelected = selected.getFullPathName().equalsIgnoreCase(
        file.getFullPathName());
    const auto storedPreset =
        processor.apvts.state.getProperty("preset", "").toString();
    const bool statePointsToFile = storedPreset.equalsIgnoreCase(presetKey(file));

    if (! file.moveToTrash())
    {
        juce::AlertWindow::showMessageBoxAsync(
            juce::MessageBoxIconType::WarningIcon, "Preset",
            "Could not move preset to the trash\n" + file.getFullPathName(),
            "OK", this);
        return;
    }

    if (wasSelected || statePointsToFile)
    {
        processor.apvts.state.setProperty("preset", "", nullptr);
        lastPresetProperty = {};
    }

    refreshPresetList();
}

void MacroSixEditor::showRenamePresetFolderDialog(const juce::File& folder)
{
    if (! folder.isDirectory() || isTutorialPresetFolder(folder))
        return;

    const auto initial = folder.getFileName();

    showPresetDialog("Rename Folder:", {}, initial, "Rename",
                     [this, folder](const juce::String& raw)
                     {
                         const auto name = sanitizePresetFileName(raw);

                         if (name.isEmpty())
                             return;

                         const auto target =
                             folder.getParentDirectory().getChildFile(name);

                         if (target.getFullPathName().equalsIgnoreCase(
                                 folder.getFullPathName()))
                             return;

                         if (target.exists())
                         {
                             juce::AlertWindow::showMessageBoxAsync(
                                 juce::MessageBoxIconType::WarningIcon, "Preset",
                                 "A folder with this name already exists.",
                                 "OK", this);
                             return;
                         }

                         renamePresetFolder(folder, target);
                     });
}

void MacroSixEditor::renamePresetFolder(const juce::File& folder,
                                        const juce::File& target)
{
    if (! folder.isDirectory() || target.exists()
        || target.getFullPathName().equalsIgnoreCase(folder.getFullPathName())
        || isTutorialPresetFolder(folder))
        return;

    const auto root = presetDirectory();
    const auto oldKey = presetFolderKey(folder);

    if (oldKey.isEmpty())
        return;

    const auto parentKey = presetFolderKey(folder.getParentDirectory());
    const auto newKey = parentKey.isEmpty()
                            ? target.getFileName()
                            : parentKey + "/" + target.getFileName();
    const auto oldPrefix = oldKey + "/";
    const auto storedPreset =
        processor.apvts.state.getProperty("preset", "").toString();
    juce::String updatedStored;

    if (storedPreset.startsWithIgnoreCase(oldPrefix))
        updatedStored = newKey + storedPreset.substring(oldKey.length());

    const auto selected = selectedPresetFile();
    juce::String updatedSelected;

    if (selected.getFullPathName().isNotEmpty() && selected.isAChildOf(folder))
    {
        auto relative = selected.getRelativePathFrom(root).replaceCharacter('\\', '/');

        if (relative.startsWithIgnoreCase(oldPrefix))
            updatedSelected = newKey + relative.substring(oldKey.length());
    }

    if (! folder.moveFileTo(target))
    {
        juce::AlertWindow::showMessageBoxAsync(
            juce::MessageBoxIconType::WarningIcon, "Preset",
            "Could not rename\n" + folder.getFullPathName(), "OK", this);
        return;
    }

    const auto affectedKey =
        updatedSelected.isNotEmpty() ? updatedSelected : updatedStored;

    if (affectedKey.isNotEmpty())
    {
        processor.apvts.state.setProperty("preset", affectedKey, nullptr);
        lastPresetProperty = affectedKey;
    }

    refreshPresetList();

    if (affectedKey.isNotEmpty())
        selectPresetByName(affectedKey);
}

void MacroSixEditor::showDeletePresetFolderDialog(const juce::File& folder)
{
    if (! folder.isDirectory() || isTutorialPresetFolder(folder))
        return;

    showPresetDialog("Really delete folder \"" + folder.getFileName() + "\"?",
                     {}, {}, "Confirm",
                     [this, folder](const juce::String&)
                     {
                         deletePresetFolder(folder);
                     });
}

void MacroSixEditor::deletePresetFolder(const juce::File& folder)
{
    if (! folder.isDirectory() || isTutorialPresetFolder(folder))
        return;

    const auto folderKey = presetFolderKey(folder);

    // Never delete the preset bank root itself.
    if (folderKey.isEmpty())
        return;

    const auto selected = selectedPresetFile();
    const bool selectedInside =
        selected.getFullPathName().isNotEmpty() && selected.isAChildOf(folder);
    const auto storedPreset =
        processor.apvts.state.getProperty("preset", "").toString();
    const bool stateInside =
        storedPreset.startsWithIgnoreCase(folderKey + "/");

    if (! folder.moveToTrash())
    {
        juce::AlertWindow::showMessageBoxAsync(
            juce::MessageBoxIconType::WarningIcon, "Preset",
            "Could not move folder to the trash\n" + folder.getFullPathName(),
            "OK", this);
        return;
    }

    if (selectedInside || stateInside)
    {
        processor.apvts.state.setProperty("preset", "", nullptr);
        lastPresetProperty = {};
    }

    refreshPresetList();
}

void MacroSixEditor::revealPresetFolder(const juce::File& folder)
{
    const auto target = folder.isDirectory() ? folder : folder.getParentDirectory();

    if (target.isDirectory())
        target.startAsProcess();
    else
        presetDirectory().startAsProcess();
}

void MacroSixEditor::revealPresetFile(const juce::File& file)
{
    if (file.existsAsFile())
    {
        file.revealToUser();
        return;
    }

    const auto parent = file.getParentDirectory();

    if (parent.isDirectory())
        parent.startAsProcess();
    else
        presetDirectory().startAsProcess();
}

void MacroSixEditor::showPresetDialog(const juce::String& title,
                                      const juce::String& message,
                                      const juce::String& initialName,
                                      const juce::String& acceptText,
                                      std::function<void(const juce::String&)> onAccept)
{
    clearSaveDialogState();

    if (presetDialog == nullptr)
    {
        presetDialog = std::make_unique<PresetNameDialog>();
        addChildComponent(*presetDialog);
    }

    presetDialog->validateName =
        [](const juce::String& value, const juce::String&)
    {
        return validatePresetNameInput(value);
    };
    presetDialog->validateFolderName = nullptr;

    // Give the dialog its final size first: configure() lays the name field out,
    // and at zero width the text editor scrolls the name out of view.
    presetDialog->setBounds(overlayAreaBounds());
    presetDialog->configure(title, message, initialName, acceptText);
    presetDialog->onCancel = [this]
    {
        if (presetDialog != nullptr)
            presetDialog->setVisible(false);
    };
    presetDialog->onAccept = [this, onAccept](const juce::String& value,
                                               const juce::String&,
                                               const juce::String&,
                                               const juce::StringArray&)
    {
        if (presetDialog != nullptr)
            presetDialog->setVisible(false);

        if (onAccept != nullptr)
            onAccept(value);
    };

    presetDialog->setVisible(true);
    presetDialog->toFront(true);

    presetDialog->focusFirstControl();
}

void MacroSixEditor::updateMasterFxDim()
{
    lastMasterFxOn =
        processor.apvts.getRawParameterValue("masterFxEnabled")->load() > 0.5f;

    // The frame stays up; only the controls inside the group are greyed.
    masterFxDim.setVisible(!lastMasterFxOn);
    masterFxDim.repaint();
}

void MacroSixEditor::mouseEnter(const juce::MouseEvent& e)
{
    undoButton.getProperties().set("filmHovered",
                                   e.eventComponent == &undoButton);
    redoButton.getProperties().set("filmHovered",
                                   e.eventComponent == &redoButton);
    if (e.eventComponent == static_cast<juce::Component*>(&undoButton))
    {
        undoLabel.setVisible(true);
        undoButton.repaint();
    }
    else if (e.eventComponent == static_cast<juce::Component*>(&redoButton))
    {
        redoLabel.setVisible(true);
        redoButton.repaint();
    }
}

void MacroSixEditor::mouseExit(const juce::MouseEvent& e)
{
    undoButton.getProperties().set("filmHovered",
                                   e.eventComponent == &undoButton);
    redoButton.getProperties().set("filmHovered",
                                   e.eventComponent == &redoButton);
    if (e.eventComponent == static_cast<juce::Component*>(&undoButton))
    {
        undoLabel.setVisible(false);
        undoButton.repaint();
    }
    else if (e.eventComponent == static_cast<juce::Component*>(&redoButton))
    {
        redoLabel.setVisible(false);
        redoButton.repaint();
    }
}

void MacroSixEditor::reconcileFilmWindowSize()
{
    // Fallback intro trigger: visibilityChanged() can fire before the host
    // hierarchy is showing (isShowing() still false), which used to lose
    // the opening fade entirely. The regular 150 ms timer picks it up on
    // the first tick after the window actually shows.
    if (! filmIntroPlayed && ! filmIntroActive
        && isShowing() && isVisible())
    {
        // Stale exact heights from earlier builds -> current exact size.
        // (Freely resized/embedded panels keep their size.)
        // NOTE: no intro start here — starting at isShowing() (peer
        // creation, long before the first presented frame) burned the
        // whole fade during GL warm-up. The fade starts at the first
        // painted/shown frame (paint() trigger / visibilityChanged).
        if (isLegacyFilmExactSize())
            setSize(klangtheme::film::layout::editorWidth,
                    klangtheme::film::layout::editorHeight);
    }

    // Stale exact-size correction for ~2 s after each show: the host may
    // apply its stored pre-trim window size after the visibility event.
    // (Freely resized/embedded panels keep their size; the dynamic
    // design height fills them with equal margins instead.)
    if (isShowing() && isVisible()
        && filmShownAtMs > 0.0)
    {
        const double nowMs = juce::Time::getMillisecondCounterHiRes();

        if (nowMs - filmShownAtMs < 2000.0
            && isLegacyFilmExactSize())
            setSize(klangtheme::film::layout::editorWidth,
                    klangtheme::film::layout::editorHeight);
    }
}

void MacroSixEditor::startFilmAnimationClock()
{
    if (! filmAnimationTimer.isTimerRunning())
        filmAnimationTimer.startTimerHz(60);
}

void MacroSixEditor::stopFilmAnimationClock()
{
    filmAnimationTimer.stopTimer();
}

void MacroSixEditor::filmAnimationTick()
{
    // Lightweight 60 Hz tick for the short intro/halo fades only. The regular
    // 150 ms editor timer keeps running the full housekeeping in parallel.
    reconcileFilmWindowSize();
    updateFilmIntro();
    updateFilmHaloFade();

#if KLANG_CRT_GPU
    // Keep the CPU->GPU handover on the next presented GL frame during the
    // intro instead of waiting for the next 150 ms housekeeping tick.
    ensureGpuMonitorEffect();
#endif

    const bool haloAnimating =
        ! juce::approximatelyEqual(filmHaloAmount, filmHaloTarget);

    if (! filmIntroActive && ! haloAnimating)
        stopFilmAnimationClock();
}

float MacroSixEditor::multiLiveValueForDisplay(int slot) const
{
    const double nowMs = juce::Time::getMillisecondCounterHiRes();
    const auto blocks = processor.getMultiAudioBlockCounter();

    if (blocks != multiAudioBlocksSeen)
    {
        multiAudioBlocksSeen = blocks;
        multiAudioLastBlockMs = nowMs;
    }

    // Audio suspended / plugin idle: do not show a stale value from an
    // earlier source or preset as a live modulation marker.
    if (nowMs - multiAudioLastBlockMs > 250.0)
        return 0.0f;

    return processor.getMultiLiveSource(slot);
}

void MacroSixEditor::setModAmountHoverSlot(int slot, bool over)
{
    if (over)
    {
        modAmountHoverSlot = slot;
    }
    else if (modAmountHoverSlot == slot)
    {
        modAmountHoverSlot = -1;
    }

    updateModAmountPreview();
}

void MacroSixEditor::setModAmountDragSlot(int slot, bool active)
{
    if (active)
    {
        modAmountDragSlot = slot;
    }
    else if (modAmountDragSlot == slot)
    {
        modAmountDragSlot = -1;
    }

    updateModAmountPreview();
}

void MacroSixEditor::updateModAmountPreview()
{
    int next = modAmountDragSlot >= 0 ? modAmountDragSlot : modAmountHoverSlot;

    if (next >= 0
        && (next >= kModSlotCount || multiEditSlot >= 0
            || ! modAmountSlider[(size_t) next].isShowing()
            || ! modAmountSlider[(size_t) next].isEnabled()
            || slotIsMultiDestination(next)))
        next = -1;

    if (next == modAmountPreviewSlot)
        return;

    modAmountPreviewSlot = next;

    if (multiEditSurface != nullptr)
        multiEditSurface->repaint();

    tickMultiLive();
}

void MacroSixEditor::tickMultiLive()
{
    if (multiEditSurface == nullptr)
        return;

    {
        const auto blocks = processor.getMultiAudioBlockCounter();

        if (blocks != multiAudioBlocksSeen)
        {
            multiAudioBlocksSeen = blocks;
            multiAudioLastBlockMs = juce::Time::getMillisecondCounterHiRes();
        }
    }

    // Pulse EDIT/SHOW buttons of the active edit row / shown row.
    {
        const double ms = juce::Time::getMillisecondCounterHiRes();
        const float phase = 0.5f + 0.5f * (float) std::sin(
            ms * 0.001 * juce::MathConstants<double>::twoPi * 1.1);

        for (int i = 0; i < kModSlotCount; ++i)
        {
            if (auto* editBtn = dynamic_cast<MatrixActionButton*>(
                    modMultiEditButton[(size_t) i].get()))
                editBtn->setPulse(multiEditSlot == i ? phase : 0.0f);

            if (auto* showBtn = dynamic_cast<MatrixActionButton*>(
                    modMultiShowButton[(size_t) i].get()))
                showBtn->setPulse(
                    (multiShowState[(size_t) i] && multiEditSlot != i)
                        ? phase
                        : 0.0f);
        }
    }

    const bool fxVisible = masterFxOverlay != nullptr
                           && masterFxOverlay->isVisible();
    bool needsRepaint = false;

    if (fxVisible != multiLastFxOverlayVisible)
    {
        multiLastFxOverlayVisible = fxVisible;
        needsRepaint = true;

        if (fxVisible)
            multiEditSurface->toFront(false);
        else
            multiEditSurface->repaint();
    }

    bool liveChanged = false;
    bool anyShown = false;
    bool revisionChanged = processor.getMultiRevision() != multiLiveRevision;

    for (int m = 0; m < kModSlotCount; ++m)
    {
        float value = 0.0f;
        const bool preview = modAmountPreviewSlot == m;
        const bool shown =
            preview
            || (slotIsMultiDestination(m)
                && (multiShowState[(size_t) m] || multiEditSlot == m));

        if (shown)
        {
            anyShown = true;
            value = multiLiveValueForDisplay(m);
        }

        if (std::abs(value - multiLiveLast[(size_t) m]) > 0.0004f)
        {
            multiLiveLast[(size_t) m] = value;
            liveChanged = true;
        }
    }

    // Keep the Multi surface above the Master FX overlay while a live view or
    // Multi Edit is active, even if the overlay was raised again (for example
    // by a click on its panel header).
    if (fxVisible && anyShown && masterFxOverlay != nullptr)
    {
        const int surfaceIdx = getIndexOfChildComponent(multiEditSurface.get());
        const int overlayIdx =
            getIndexOfChildComponent(masterFxOverlay.get());

        if (surfaceIdx >= 0 && overlayIdx >= 0 && surfaceIdx < overlayIdx)
            multiEditSurface->toFront(false);
    }

    // 60 Hz animation timer only while a Multi Show, Multi Edit or an Amount
    // slider preview is active; otherwise it stays stopped.
    if (multiLiveTimer != nullptr)
    {
        if (anyShown)
        {
            if (! multiLiveTimer->isTimerRunning())
                multiLiveTimer->startTimerHz(60);
        }
        else if (multiLiveTimer->isTimerRunning())
        {
            multiLiveTimer->stopTimer();
        }
    }

    if (revisionChanged)
    {
        multiLiveRevision = processor.getMultiRevision();
        needsRepaint = true;
    }

    if (multiEditSlot >= 0)
    {
        if (processor.getMultiRevision() != multiEditRevision || needsRepaint)
            refreshMultiEditUI();
        else
            bringMultiEditToFront();

        if (liveChanged)
            multiEditSurface->repaintLiveArea();
    }
    else if (revisionChanged)
    {
        multiEditSurface->repaint();
    }
    else if (liveChanged || needsRepaint)
    {
        if (liveChanged && ! anyShown)
            multiEditSurface->repaint();
        else
            multiEditSurface->repaintLiveArea();
    }
}

void MacroSixEditor::timerCallback()
{
    reconcileFilmWindowSize();

    // Safety net: if an animation became active without starting its clock
    // (or a future code path forgot to), take over on the next 150 ms tick.
    if (! filmAnimationTimer.isTimerRunning()
        && (filmIntroActive
            || ! juce::approximatelyEqual(filmHaloAmount, filmHaloTarget)))
        startFilmAnimationClock();

    syncScopePathButtons();
    syncSeqPatternSelection();

    // Apply the one-shot Auto Gain results to the normal Makeup/Output
    // parameters on the message thread. The audio thread only publishes the
    // measured value once per control change.
    {
        float autoGainDb = 0.0f;

        if (processor.consumeCompressorAutoGainValue(autoGainDb))
        {
            if (auto* param = processor.apvts.getParameter("compMakeupMid"))
                param->setValueNotifyingHost(param->convertTo0to1(
                    juce::jlimit(-12.0f, 24.0f, autoGainDb)));
        }

        if (processor.consumeTapeAutoGainValue(autoGainDb))
        {
            if (auto* param = processor.apvts.getParameter("tapeOutGain"))
                param->setValueNotifyingHost(param->convertTo0to1(
                    juce::jlimit(-15.0f, 45.0f, autoGainDb)));
        }
    }

#if KLANG_CRT_GPU
    // GPU is the default. Only start the fallback countdown once the window is
    // actually on screen, otherwise the context has no chance to come up.
    ensureGpuMonitorEffect();

    if (monitorGpu && monitorGLEffect != nullptr)
    {
        const double now = juce::Time::getMillisecondCounterHiRes();

        if (! isShowing())
            gpuStartedAt = 0.0;
        else if (gpuStartedAt <= 0.0)
            gpuStartedAt = now;
        else if ((! monitorGLEffect->isContextReady()
                  || ! monitorGLEffect->hasPresentedFrame())
                 && now - gpuStartedAt > 2000.0)
        {
            if (monitorGLEffect->hasEverPresentedFrame())
            {
                // The GL context worked before and was lost (driver reset,
                // host reparenting). Keep the CPU film look active and retry
                // the GPU context instead of giving up permanently.
                filmGpuSwitched = false;
                monitorGLEffect->reconnect();
                gpuStartedAt = now;
                filmIntroLastMs = now;
                applyMonitorSettings(false);
            }
            else
            {
                monitorGpu = false;
                gpuStartedAt = 0.0;
                // Continue the intro from the progress the CPU pre-run already
                // reached (no reset back to 0, no jump to full opacity): the
                // warm-up path caps the elapsed time at 85 % for this hand-over.
                filmIntroLastMs = now;
                applyMonitorSettings(false);
            }
        }
    }
#endif

    syncModMatrixSlots();
    tickMultiLive();
    updateMsegPanelVisibility();

    if (msegPreview != nullptr && msegPreview->isVisible())
        msegPreview->refresh();

    if (noiseTiltKnob != nullptr)
    {
        // The noise filter stays adjustable even while the base NOISE slider
        // is at zero: a matrix/CLAP modulation of Noise Level can still bring
        // noise in, and the cutoff then shapes it.
        noiseTiltKnob->setEnabled(true);
        noiseTiltKnob->setAlpha(1.0f);
    }

    const bool masterFxOn =
        processor.apvts.getRawParameterValue("masterFxEnabled")->load() > 0.5f;

    if (masterFxOn != lastMasterFxOn)
        updateMasterFxDim();

    const bool lfoOneShot =
        processor.apvts.getRawParameterValue("lfoOneShot")->load() > 0.5f;
    const bool lfoFree =
        processor.apvts.getRawParameterValue("lfoFree")->load() > 0.5f
        && ! lfoOneShot;
    const bool synced =
        (int)processor.apvts.getRawParameterValue("lfoSync")->load() == 1
        && !lfoFree;

    lfoSyncButton.setEnabled(!lfoFree);
    lfoFreeButton.setEnabled(!lfoOneShot);
    lfoFreeButton.setAlpha(lfoOneShot ? 0.42f : 1.0f);

    const bool lfo2OneShot =
        processor.apvts.getRawParameterValue("lfo2OneShot")->load() > 0.5f;
    const bool lfo2Free =
        processor.apvts.getRawParameterValue("lfo2Free")->load() > 0.5f
        && ! lfo2OneShot;
    const bool lfo2Synced =
        (int)processor.apvts.getRawParameterValue("lfo2Sync")->load() == 1
        && !lfo2Free;
    lfo2SyncButton.setEnabled(!lfo2Free);
    lfo2FreeButton.setEnabled(!lfo2OneShot);
    lfo2FreeButton.setAlpha(lfo2OneShot ? 0.42f : 1.0f);

    if (lfo2Synced != lastLfo2Sync)
    {
        lastLfo2Sync = lfo2Synced;

        if (auto* rate = lfo2Section != nullptr
                             ? lfo2Section->getControlForParameter("lfo2Rate")
                             : nullptr)
            rate->setVisible(lfoPanelMode == 1 && !lfo2Synced);

        if (lfo2DivisionKnob != nullptr)
            lfo2DivisionKnob->setVisible(lfoPanelMode == 1 && lfo2Synced);
    }

    const bool lfo3OneShot =
        processor.apvts.getRawParameterValue("lfo3OneShot")->load() > 0.5f;
    const bool lfo3Free =
        processor.apvts.getRawParameterValue("lfo3Free")->load() > 0.5f
        && ! lfo3OneShot;
    const bool lfo3Synced =
        (int)processor.apvts.getRawParameterValue("lfo3Sync")->load() == 1
        && !lfo3Free;
    lfo3SyncButton.setEnabled(!lfo3Free);
    lfo3FreeButton.setEnabled(!lfo3OneShot);
    lfo3FreeButton.setAlpha(lfo3OneShot ? 0.42f : 1.0f);

    if (lfo3Synced != lastLfo3Sync)
    {
        lastLfo3Sync = lfo3Synced;

        if (auto* rate = lfo3Section != nullptr
                             ? lfo3Section->getControlForParameter("lfo3Rate")
                             : nullptr)
            rate->setVisible(lfoPanelMode == 2 && !lfo3Synced);

        if (lfo3DivisionKnob != nullptr)
            lfo3DivisionKnob->setVisible(lfoPanelMode == 2 && lfo3Synced);
    }

    if (synced != lastLfoSync)
    {
        lastLfoSync = synced;

        if (auto* rate = lfoSection != nullptr
                             ? lfoSection->getControlForParameter("lfoRate")
                             : nullptr)
            rate->setVisible(lfoPanelMode == 0 && !synced);

        if (lfoDivisionKnob != nullptr)
            lfoDivisionKnob->setVisible(lfoPanelMode == 0 && synced);
    }

    const bool seqSynced =
        processor.apvts.getRawParameterValue("seqSync")->load() > 0.5f;
    const bool seqPanelVisible = seqPanelMode == 1;

    if (seqRateKnob != nullptr)
        seqRateKnob->setVisible(seqPanelVisible && !seqSynced);

    if (seqDivisionKnob != nullptr)
        seqDivisionKnob->setVisible(seqPanelVisible && seqSynced);

    // Re-apply the global GUI style after a host state restore, so a project
    // saved with an old theme does not flash or stick as a legacy palette.
    syncPresetSelection();

    const int model = modelcatalog::clampIndex(
        (int)processor.apvts.getRawParameterValue("shape")->load());

    if (model != lastModel)
        updateModelText();

    reconcileOscTrimTracking();

    const int filterType =
        juce::jlimit(0, 15, (int)processor.apvts.getRawParameterValue("filterType")->load());

    if (filterType != lastFilterType && filterSubtypeControl != nullptr)
    {
        filterSubtypeControl->setFilterType(filterType);
        lastFilterType = filterType;
    }

    // Grey out Unison when the voice count cannot supply the whole stack.
    if (voicesSection != nullptr)
        if (auto* unison = dynamic_cast<MacroSixKnob*>(
                voicesSection->getControlForParameter("unison")))
        {
            const int voices = (int)processor.apvts
                                   .getRawParameterValue("voiceCount")->load();
            const int unisonCount = (int)processor.apvts
                                        .getRawParameterValue("unison")->load();
            unison->setCentreValueDimmed(unisonCount > voices);

            // The caption always stays the plain control name; the unison
            // amount is shown by the knob itself (and while adjusting).
            if (lastUnisonCaption != "UNISON")
            {
                lastUnisonCaption = "UNISON";
                unison->setTitleText("UNISON");
            }

            // Multi-source models stack internal sources inside every synth
            // voice, so their effective unison count is unison x internal.
            const int internalSourceCount =
                modelcatalog::internalSourceCount(model);
            unison->setCentreValueWhenNonZero(internalSourceCount <= 1);
        }

    if (activeSaveDialogMode != 0 && presetDialog != nullptr
        && presetDialog->isVisible())
        persistSaveDialogState();

    updateHistoryButtons();

    // Style changes mark the state dirty and are written at most every timer
    // tick instead of once per slider step.
    if (guiStateDirty)
    {
        guiStateDirty = false;
        saveGuiState();
    }
}

void MacroSixEditor::updateHistoryButtons()
{
    auto* um = processor.apvts.undoManager;
    const bool canUndo = um != nullptr && um->canUndo();
    const bool canRedo = um != nullptr && um->canRedo();

    undoButton.setEnabled(canUndo);
    redoButton.setEnabled(canRedo);
    undoButton.setColour(juce::TextButton::textColourOffId,
                         canUndo ? accent : dimText);
    redoButton.setColour(juce::TextButton::textColourOffId,
                         canRedo ? accent : dimText);
}

int MacroSixEditor::currentModelIndex() const
{
    if (const auto* shape = processor.apvts.getRawParameterValue("shape"))
        return modelcatalog::clampIndex((int) shape->load());

    return 0;
}

void MacroSixEditor::initOscTrimTracking()
{
    for (int i = 0; i < modelcatalog::count; ++i)
        modelTrimMemory[(size_t) i] = modelcatalog::modelTrimDb(i);

    const int model = currentModelIndex();
    const auto* trim = processor.apvts.getRawParameterValue("oscTrim");
    const float value = trim != nullptr
                            ? trim->load()
                            : modelcatalog::modelTrimDb(model);

    modelTrimMemory[(size_t) model] = value;
    oscTrimTrackedModel = model;
    oscTrimTrackedValue = value;
    lastOscTrimStateGeneration = processor.getStateLoadGeneration();
}

void MacroSixEditor::setOscTrimParameter(float trimDb)
{
    if (applyingModelTrim)
        return;

    auto* parameter = processor.apvts.getParameter("oscTrim");

    if (parameter == nullptr)
        return;

    const float target = juce::jlimit(-12.0f, 12.0f, trimDb);
    const auto* current = processor.apvts.getRawParameterValue("oscTrim");

    if (current != nullptr && std::abs(current->load() - target) < 1.0e-4f)
        return;

    juce::ScopedValueSetter<bool> guard(applyingModelTrim, true);
    parameter->setValueNotifyingHost(parameter->convertTo0to1(target));
}

void MacroSixEditor::reconcileOscTrimTracking()
{
    const auto* trim = processor.apvts.getRawParameterValue("oscTrim");

    if (trim == nullptr)
        return;

    const int model = currentModelIndex();
    const float value = trim->load();
    const juce::uint32 generation = processor.getStateLoadGeneration();

    // A preset load, host state restore or preset undo/redo replaced the
    // state: the stored oscTrim wins and becomes this model's session memory.
    if (generation != lastOscTrimStateGeneration)
    {
        lastOscTrimStateGeneration = generation;
        modelTrimMemory[(size_t) model] = value;
        oscTrimTrackedModel = model;
        oscTrimTrackedValue = value;
        return;
    }

    if (model != oscTrimTrackedModel)
    {
        if (std::abs(value - oscTrimTrackedValue) < 1.0e-4f)
        {
            // Pure model switch (dropdown, step buttons, family switch or
            // host parameter change): restore the remembered value.
            const float target = modelTrimMemory[(size_t) model];
            setOscTrimParameter(target);
            oscTrimTrackedValue = target;
        }
        else
        {
            // Model and trim changed together outside a tracked state load:
            // keep the trim that arrived with the model.
            modelTrimMemory[(size_t) model] = value;
            oscTrimTrackedValue = value;
        }

        oscTrimTrackedModel = model;
        return;
    }

    if (std::abs(value - oscTrimTrackedValue) >= 1.0e-4f)
    {
        // Local knob change (already recorded via onUserValueChange) or a
        // host/automation parameter change: remember it for this model.
        modelTrimMemory[(size_t) model] = value;
        oscTrimTrackedValue = value;
    }
}

void MacroSixEditor::updateModelText()
{
    const int model = modelcatalog::clampIndex(
        (int)processor.apvts.getRawParameterValue("shape")->load());
    const auto& info = modelcatalog::at(model);

    macroFamily = (int)info.family;
    macroOscTitleSwitch.setActiveIndex(
        info.family == OscFamily::Plaits ? 1 : 0);

    if (modelChoice != nullptr)
    {
        // Closed Film model title: short Braids codes get the "Model "
        // prefix; the open list always shows the bare model names.
        auto& modelCombo = modelChoice->comboBox();
        const bool withPrefix = info.family == OscFamily::Braids;

        if ((bool) modelCombo.getProperties().getWithDefault(
                "filmModelPrefix", false) != withPrefix)
        {
            modelCombo.getProperties().set("filmModelPrefix", withPrefix);
            modelCombo.repaint();
        }
    }

    // Film theme: the closed OSC description hides the origin suffix
    // ("... . - MI"); the full text (with origin) still shows in the model
    // dropdown list.
    juce::String descriptionText(info.description);
    descriptionText = descriptionText.trimEnd();
    const int dash = descriptionText.lastIndexOf(" - ");

    if (dash > 0)
    {
        const auto suffix = descriptionText.substring(dash + 3);

        if (! suffix.contains(".") && suffix.length() <= 16
            && descriptionText[dash - 1] == '.')
            descriptionText = descriptionText.substring(0, dash).trimEnd();
    }

    if (descriptionText.endsWith("."))
        descriptionText = descriptionText.dropLastCharacters(1);

    // Film: keep at least two words on a wrapped second line (no orphan
    // such as "sync" alone below the description).
    const auto filmDescFont = klangfont::filmLabelFont(
        klangtheme::film::typography::descriptionScale, false,
        klangtheme::film::typography::trackingValue);
    modelDescriptionLabel.setFont(filmDescFont);
    const float descWidth =
        modelDescriptionLabel.getWidth() > 0
            ? (float) modelDescriptionLabel.getWidth()
            : (float) klangtheme::film::layout::panelContentWidth;
    descriptionText =
        polyui::preventWidowLine(descriptionText, filmDescFont, descWidth);

    modelDescriptionLabel.setText(descriptionText,
                                  juce::dontSendNotification);
    if (info.family == OscFamily::Braids)
        macroKnobIndex = { 1, 2, -1 };
    else
        macroKnobIndex = { 0, 1, 3 };

    for (auto& knob : macroKnobs)
        if (knob != nullptr)
            knob->setVisible(false);

    for (int slot = 0; slot < 3; ++slot)
    {
        const auto& macro = info.macros[(size_t)slot];
        const bool present = macro.parameterId != nullptr;

        macroSlotTitleText[(size_t)slot] =
            present && macro.title != nullptr ? juce::String(macro.title) : juce::String();

        macroSlotTitle[(size_t)slot].setText(macroSlotTitleText[(size_t)slot],
                                             juce::dontSendNotification);
        macroSlotDescription[(size_t)slot].setText(
            present && macro.description != nullptr ? macro.description : "",
            juce::dontSendNotification);

        auto* knob = macroKnobForSlot(slot);

        if (knob != nullptr)
        {
            knob->setVisible(true);

            auto* title = &macroSlotTitle[(size_t)slot];
            knob->onDragText = [this, slot, title](
                                   const juce::String& valueText)
            {
                // Film macro rows label with the macro description (e.g.
                // "NOTCH WIDTH").
                const juce::String rest =
                    macroSlotDescription[(size_t) slot]
                        .getText()
                        .toUpperCase();

                updateFilmSliderLabel(*title, rest, valueText);
            };
        }
    }

    if (modelChoice != nullptr && macroFamily >= 0)
    {
        modelChoice->setModelFilter([this](int index)
        {
            return (int)modelcatalog::familyOf(index) == macroFamily;
        });
    }

    processor.apvts.state.setProperty(
        info.family == OscFamily::Braids ? "uiLastBraidsModel" : "uiLastPlaitsModel",
        model, nullptr);

    if (macroOscSection != nullptr)
        macroOscSection->refreshTexts();

    applyNoiseOscControls();

    lastModel = model;
    resized();
}

MacroSixEditor::NoiseSliderView
MacroSixEditor::effectiveNoiseSliderViewFor(int model) const
{
    if (noiseSliderView == NoiseSliderView::AuxOsc
        && ! modelcatalog::hasAuxOscillator(model))
        return NoiseSliderView::Noise;

    return noiseSliderView;
}

void MacroSixEditor::loadNoiseSliderViewFromState()
{
    auto& state = processor.apvts.state;

    if (state.hasProperty("noiseSliderView"))
    {
        const int value =
            juce::jlimit(0, 2, (int) state.getProperty("noiseSliderView", 0));
        noiseSliderView = value == 0 ? NoiseSliderView::AuxOsc
                          : value == 1 ? NoiseSliderView::Noise
                                       : NoiseSliderView::Trim;
    }
    else if (state.hasProperty("auxOscSliderMode"))
    {
        noiseSliderView = (bool) state.getProperty("auxOscSliderMode", true)
                              ? NoiseSliderView::AuxOsc
                              : NoiseSliderView::Noise;
    }
    else
    {
        noiseSliderView = NoiseSliderView::AuxOsc;
    }
}

void MacroSixEditor::setNoiseSliderView(NoiseSliderView view, bool store)
{
    noiseSliderView = view;

    if (store)
    {
        auto& state = processor.apvts.state;
        state.setProperty("noiseSliderView", (int) view, nullptr);
        state.removeProperty("auxOscSliderMode", nullptr);
    }

    applyNoiseOscControls();
}

void MacroSixEditor::applyNoiseOscControls()
{
    const int model = modelcatalog::clampIndex(
        (int) processor.apvts.getRawParameterValue("shape")->load());
    const bool auxAvailable = modelcatalog::hasAuxOscillator(model);
    const NoiseSliderView view = effectiveNoiseSliderViewFor(model);
    const bool auxMode = view == NoiseSliderView::AuxOsc;
    const bool trimMode = view == NoiseSliderView::Trim;
    const bool noiseMode = view == NoiseSliderView::Noise;

    if (auxAvailable)
    {
        noiseTitleSwitch.setTitles("AUX OSC", "NOISE", "TRIM");
        noiseTitleSwitch.setSingleTitleMode(false);
        noiseTitleSwitch.setActiveIndex(view == NoiseSliderView::AuxOsc ? 0
                                          : view == NoiseSliderView::Noise ? 1
                                                                           : 2);
    }
    else
    {
        // Without AUX OSC the title row is NOISE at the left edge and
        // TRIM at the right edge.
        noiseTitleSwitch.setTitles("NOISE", "TRIM");
        noiseTitleSwitch.setSingleTitleMode(false);
        noiseTitleSwitch.setActiveIndex(view == NoiseSliderView::Trim ? 1 : 0);
    }

    noiseTitleSwitch.setVisible(true);
    noiseTitleSwitch.setPrimaryTextOverride({});
    noiseTitleSwitch.setSecondaryTextOverride({});
    noiseTitleSwitch.setTertiaryTextOverride({});

    if (noiseKnob != nullptr)
        noiseKnob->setVisible(noiseMode);

    if (auxOscKnob != nullptr)
        auxOscKnob->setVisible(auxMode);

    if (oscTrimSlider != nullptr)
        oscTrimSlider->setVisible(trimMode);

    const bool showNoiseFilter = noiseMode;

    if (noiseTiltKnob != nullptr)
        noiseTiltKnob->setVisible(showNoiseFilter);

    // No caption above the filter rotary: the right-hand title (NOISE or
    // TRIM) occupies that corner instead.
    noiseTiltCaption.setVisible(false);

    if (! showNoiseFilter)
        noiseTiltValue.setVisible(false);

    const char* auxText = modelcatalog::auxOscDescription(model);

    if (trimMode)
        noiseOscDescription.setText(
            "Model level before filter",
            juce::dontSendNotification);
    else
        noiseOscDescription.setText(
            auxMode ? (auxText != nullptr ? juce::String(auxText)
                                          : juce::String())
                    : juce::String("Adds noise at the selected color and filter."),
            juce::dontSendNotification);
    noiseOscDescription.setVisible(true);
    resized();
}

void MacroSixEditor::selectFamily(OscFamily family)
{
    auto* param = processor.apvts.getParameter("shape");

    if (param == nullptr)
        return;

    const int current = modelcatalog::clampIndex(
        (int)processor.apvts.getRawParameterValue("shape")->load());

    if (modelcatalog::familyOf(current) == family)
    {
        updateModelText();
        return;
    }

    const char* key = family == OscFamily::Braids ? "uiLastBraidsModel"
                                                  : "uiLastPlaitsModel";
    int target = (int)processor.apvts.state.getProperty(
        key, modelcatalog::firstOf(family));

    if (modelcatalog::familyOf(target) != family)
        target = modelcatalog::firstOf(family);

    // Family macro convention: Plaits starts from the hardware noon
    // position (timbre centre = value 0), Braids from its left stop (-1).
    // Only on an explicit family switch – preset/host loads keep their
    // stored timbre untouched.
    if (auto* timbre = processor.apvts.getParameter("timbre"))
    {
        const float timbreValue =
            family == OscFamily::Plaits ? 0.0f : -1.0f;
        timbre->setValueNotifyingHost(timbre->convertTo0to1(timbreValue));
    }

    param->setValueNotifyingHost(param->convertTo0to1((float)target));
    reconcileOscTrimTracking();
    updateModelText();
}

MacroSixKnob* MacroSixEditor::macroKnobForSlot(int slot) const
{
    if (slot < 0 || slot > 2)
        return nullptr;

    const int index = macroKnobIndex[(size_t)slot];

    if (index < 0 || index > 3)
        return nullptr;

    return macroKnobs[(size_t)index].get();
}

juce::String MacroSixEditor::modelTextFor(const juce::String& source) const
{
    const int model = modelcatalog::clampIndex(
        (int)processor.apvts.getRawParameterValue("shape")->load());
    const auto& info = modelcatalog::at(model);

    if (source == "model.description")
        return info.description;

    if (source.startsWith("model."))
    {
        const auto parameter = source.fromFirstOccurrenceOf(".", false, false);

        for (const auto& macro : info.macros)
            if (macro.parameterId != nullptr && parameter == macro.parameterId)
                return macro.description;
    }

    return {};
}

void MacroSixEditor::paint(juce::Graphics& g)
{
    // Start the Film intro on the first actually painted frame, not on
    // visibilityChanged(): the host window-opening animation can present
    // the first frame well after the visibility event, by which time a
    // 150 ms wall-clock/me tick fade would already be over (black flicker
    // only). Snapshots pin filmIntroPlayed, and offscreen painting is not
    // showing, so this never fires headlessly.
    if (! filmIntroPlayed && ! filmIntroActive
        && isShowing() && isVisible())
        startFilmIntro();

    g.fillAll(background);
}

void MacroSixEditor::ensureFilmCpuGrainOverlay()
{
    if (filmCpuGrainOverlay.isValid())
        return;

    const int size = klangtheme::film::grain::tileSize;
    const float grain = klangtheme::film::grain::opacity;
    filmCpuGrainOverlay = juce::Image(juce::Image::ARGB, size, size, true);
    juce::Random random((juce::int64) klangtheme::film::grain::seed);
    juce::Image::BitmapData data(filmCpuGrainOverlay,
                                 juce::Image::BitmapData::writeOnly);

    for (int y = 0; y < size; ++y)
    {
        for (int x = 0; x < size; ++x)
        {
            const float sum = random.nextFloat() + random.nextFloat()
                              + random.nextFloat();
            const float n = ((sum / 3.0f) - 0.5f) * 2.0f;
            const int alpha = juce::jlimit(
                0, 255,
                juce::roundToInt(std::abs(n) * grain * 255.0f));
            const juce::uint8 v = n >= 0.0f ? 255 : 0;
            data.setPixelColour(
                x, y,
                juce::Colour::fromRGB(v, v, v).withAlpha((juce::uint8) alpha));
        }
    }
}

void MacroSixEditor::paintOverChildren(juce::Graphics& g)
{
    // CPU fallback: the film grain is a cached tiled ARGB layer instead of a
    // full-frame ImageEffectFilter. It keeps the background texture without
    // forcing a full-canvas readback on every scope/graph repaint.
    if (filmCpuOverlayEnabled)
    {
        ensureFilmCpuGrainOverlay();

        if (filmCpuGrainOverlay.isValid())
        {
            g.setTiledImageFill(filmCpuGrainOverlay, 0, 0, 1.0f);
            g.fillRect(getLocalBounds());
        }
    }

    if (tabFocusVisible)
    {
        auto* target = tabFocusTarget.getComponent();

        if (target != nullptr && isEffectivelyVisible(target)
            && target->isEnabled())
        {
            auto r = getLocalArea(target, target->getLocalBounds());

            if (target == &presetBox)
            {
                // The preset field starts under the prev/next buttons so its
                // text inset lands 7 px after them; trim the focus outline
                // left edge to a clean gap after the next-preset button
                // instead of crossing it.
                const auto nextRight = getLocalArea(
                    &nextPresetButton, nextPresetButton.getLocalBounds())
                                           .getRight();
                r.setLeft(juce::jmax(r.getX(), nextRight + 3));
            }

            if ((bool) target->getProperties().getWithDefault(
                    "filmFocusRingText", false))
                if (auto* combo = dynamic_cast<PresetComboBox*>(target))
                {
                    float textX = 0.0f;
                    float textEnd = 0.0f;
                    combo->filmValueTextRange(textX, textEnd);

                    if (textEnd > textX)
                    {
                        const auto local = juce::Rectangle<int>(
                            juce::roundToInt(textX) - 6, 0,
                            juce::roundToInt(textEnd - textX) + 12,
                            target->getHeight());
                        r = getLocalArea(target, local);
                    }
                }

            if (! r.isEmpty())
            {
                g.setColour(juce::Colours::white.withAlpha(
                    klangtheme::film::state::focusVisible));
                g.drawRect(r.expanded(2), 2);
            }
        }
    }

    if (filmCpuOverlayEnabled && filmIntroProgress < 0.999f)
    {
        g.setColour(klangtheme::film::colour::bg.withAlpha(
            juce::jlimit(0.0f, 1.0f, 1.0f - filmIntroProgress)));
        g.fillRect(getLocalBounds());
    }
}

juce::Component* MacroSixEditor::getTabFocusRootForTest() const
{
    return tabFocusRoot();
}

juce::Component* MacroSixEditor::tabFocusRoot() const
{
    if (presetDialog != nullptr && presetDialog->isVisible())
        return presetDialog.get();

    if (settingsOverlay != nullptr && settingsOverlay->isVisible())
        return settingsOverlay.get();

    if (masterFxOverlay != nullptr && masterFxOverlay->isVisible())
        return masterFxOverlay.get();

    if (tutorialOverlay != nullptr && tutorialOverlay->isVisible())
        return tutorialOverlay.get();

    return const_cast<MacroSixContent*>(&content);
}

bool MacroSixEditor::openSettingsOverlayForTest()
{
    if (settingsButton.onClick != nullptr)
        settingsButton.onClick();

    return settingsOverlay != nullptr && settingsOverlay->isVisible();
}

bool MacroSixEditor::openMasterFxOverlayForTest()
{
    if (fxTitleButton.onClick != nullptr)
        fxTitleButton.onClick();

    return masterFxOverlay != nullptr && masterFxOverlay->isVisible();
}

bool MacroSixEditor::openMsegEditorForTest(int lfoIndex)
{
    lfoIndex = juce::jlimit(0, 2, lfoIndex);

    if (auto* param = processor.apvts.getParameter(lfoIndex == 0 ? "lfoShape"
                                      : lfoIndex == 1 ? "lfo2Shape"
                                                      : "lfo3Shape"))
        param->setValueNotifyingHost(param->convertTo0to1(7.0f));

    setLfoPanelMode(lfoIndex, false);
    updateMsegPanelVisibility();
    resized();
    openMsegEditor(lfoIndex);
    return msegEditorOverlay != nullptr && msegEditorOverlay->isVisible();
}

void MacroSixEditor::showMsegPanelForSnapshot(int lfoIndex)
{
    lfoIndex = juce::jlimit(0, 2, lfoIndex);

    if (auto* param = processor.apvts.getParameter(lfoIndex == 0 ? "lfoShape"
                                      : lfoIndex == 1 ? "lfo2Shape"
                                                      : "lfo3Shape"))
        param->setValueNotifyingHost(param->convertTo0to1(7.0f));

    setLfoPanelMode(lfoIndex, false);
    updateMsegPanelVisibility();

    if (msegPreview != nullptr)
        msegPreview->refresh();

    resized();
}

void MacroSixEditor::closeOverlaysForTest()
{
    if (settingsOverlay != nullptr)
        settingsOverlay->setVisible(false);
    if (masterFxOverlay != nullptr)
        masterFxOverlay->setVisible(false);
    if (tutorialOverlay != nullptr)
        tutorialOverlay->setVisible(false);
    if (tutorialImageViewer != nullptr)
        tutorialImageViewer->setVisible(false);
    if (filmModelList != nullptr)
        filmModelList->hideList();
    if (presetDialog != nullptr)
        presetDialog->setVisible(false);
    if (msegEditorOverlay != nullptr && msegEditorOverlay->isEditorOpen())
        msegEditorOverlay->closeEditor();

    closeBrowserPopups();
    clearTabFocusHighlight();
}

void MacroSixEditor::collectTabTargets(juce::Component& root,
                                       std::vector<juce::Component*>& out)
{
    const auto isFocusable = [](juce::Component& c)
    {
        if (dynamic_cast<MacroSixKnob*>(&c) != nullptr
            || dynamic_cast<MacroSixChoice*>(&c) != nullptr
            || dynamic_cast<MacroSixToggle*>(&c) != nullptr
            || dynamic_cast<EnvelopeShapeButton*>(&c) != nullptr
            || dynamic_cast<MacroSixLinkLabel*>(&c) != nullptr
            || dynamic_cast<DashedAddButton*>(&c) != nullptr
            || dynamic_cast<FxChainArrow*>(&c) != nullptr
            || dynamic_cast<PresetFolderBox*>(&c) != nullptr
            || dynamic_cast<FilterSubtypeChoice*>(&c) != nullptr
            || dynamic_cast<SectionTitleSwitch*>(&c) != nullptr
            || dynamic_cast<SectionPageSwitch*>(&c) != nullptr
            || dynamic_cast<ModSlotSwitch*>(&c) != nullptr)
            return true;

        if (auto* graph = dynamic_cast<FilterResponseGraph*>(&c))
            return graph->canAcceptTabFocus();

        if (auto* graph = dynamic_cast<EnvelopeGraph*>(&c))
            return graph->canAcceptTabFocus();

        if (auto* graph = dynamic_cast<InputCurveGraph*>(&c))
            return graph->canAcceptTabFocus();

        if (dynamic_cast<juce::Button*>(&c) != nullptr
            || dynamic_cast<juce::ComboBox*>(&c) != nullptr
            || dynamic_cast<juce::Slider*>(&c) != nullptr
            || dynamic_cast<juce::TextEditor*>(&c) != nullptr)
            return true;

        return false;
    };

    for (auto* child : root.getChildren())
    {
        if (child == nullptr || ! child->isVisible() || ! child->isEnabled())
            continue;

        if (isFocusable(*child))
        {
            out.push_back(child);
            continue;
        }

        collectTabTargets(*child, out);
    }
}

bool MacroSixEditor::handleTabKey(bool reverse)
{
    // The MSEG overlay keeps its own focus ring and traps Tab internally.
    if (msegEditorOverlay != nullptr && msegEditorOverlay->isVisible())
        return true;

    // Open dropdown/model lists own the keyboard (arrow navigation + Esc) and
    // the tutorial image viewer closes on Enter/Esc. Keep Tab trapped there
    // instead of moving the hidden editor focus ring behind the modal layer.
    const auto modalOpen = [](const juce::Component* component)
    {
        return component != nullptr && component->isVisible();
    };

    if (modalOpen(presetBrowser.get()) || modalOpen(filterBrowser.get())
        || modalOpen(modelBrowser.get()) || modalOpen(choiceBrowser.get())
        || modalOpen(seqPatternBrowser.get())
        || modalOpen(modBrowser.get()) || modalOpen(irBrowser.get())
        || modalOpen(inputCurveSourceBrowser.get())
        || modalOpen(filmModelList.get())
        || modalOpen(tutorialImageViewer.get()))
        return true;

    auto* root = tabFocusRoot();

    if (root == nullptr)
        return false;

    std::vector<juce::Component*> targets;
    collectTabTargets(*root, targets);

    if (targets.empty())
    {
        clearTabFocusHighlight();
        return true;
    }

    const bool rootIsContent = (root == &content);
    std::sort(targets.begin(), targets.end(),
              [root, rootIsContent](juce::Component* a, juce::Component* b)
              {
                  const auto ra = root->getLocalArea(a, a->getLocalBounds());
                  const auto rb = root->getLocalArea(b, b->getLocalBounds());
                  const auto keyFor = [rootIsContent](juce::Component* component,
                                                      const juce::Rectangle<int>& r)
                  {
                      if (! rootIsContent)
                      {
                          const int order = (int) component->getProperties()
                                                .getWithDefault("tabOrder", -1);

                          if (order >= 0)
                              return std::array<int, 4>{ 0, order, r.getY(),
                                                         r.getX() };

                          return std::array<int, 4>{ 1, 0, r.getY(), r.getX() };
                      }

                      const bool header = r.getY() < 70;
                      if (header)
                          return std::array<int, 4>{ 0, 0, 0, r.getX() };

                      const int column = juce::jlimit(0, 4, (r.getX() - 24) / 270);
                      return std::array<int, 4>{ 1, column, r.getY(), r.getX() };
                  };
                  return keyFor(a, ra) < keyFor(b, rb);
              });

    auto* current = tabFocusTarget.getComponent();
    auto it = std::find(targets.begin(), targets.end(), current);
    int index = 0;

    if (it == targets.end())
        index = reverse ? (int) targets.size() - 1 : 0;
    else
    {
        index = (int) (it - targets.begin())
                + (reverse ? -1 : 1);

        if (index < 0)
            index = (int) targets.size() - 1;
        else if (index >= (int) targets.size())
            index = 0;
    }

    tabFocusTarget = targets[(size_t) index];
    tabFocusVisible = true;

    // Overlay/dialog roots: real text editors need real keyboard focus for
    // typing; all other controls keep the content-level key router alive.
    if (dynamic_cast<juce::TextEditor*>(tabFocusTarget.getComponent()) != nullptr)
    {
        if (auto* editor =
                dynamic_cast<juce::TextEditor*>(tabFocusTarget.getComponent()))
            editor->grabKeyboardFocus();
    }
    else if (auto* peer = getPeer(); peer != nullptr && peer->isFocused())
        content.grabKeyboardFocus();

    repaint();
    return true;
}

bool MacroSixEditor::dispatchTabFocusKey(const juce::KeyPress& key)
{
    if (! tabFocusVisible)
        return false;

    auto* target = tabFocusTarget.getComponent();

    if (target == nullptr || ! isEffectivelyVisible(target)
        || ! target->isEnabled())
        return false;

    int delta = 0;

    if (polyui::arrowKeyDelta(key, delta))
    {
        if (auto* graph = dynamic_cast<EnvelopeGraph*>(target))
            return graph->keyboardTabArrow(delta);

        if (auto* graph = dynamic_cast<InputCurveGraph*>(target))
            return graph->keyboardTabArrow(delta);

        return polyui::dispatchArrowKeyToControl(target, key, delta);
    }

    if (key.getKeyCode() == juce::KeyPress::returnKey
        || key.getKeyCode() == juce::KeyPress::spaceKey)
    {
        if (dynamic_cast<juce::TextEditor*>(target) != nullptr)
            return false;

        if (auto* graph = dynamic_cast<EnvelopeGraph*>(target))
            return graph->keyboardActivate();

        if (auto* graph = dynamic_cast<FilterResponseGraph*>(target))
            return graph->keyboardActivate();

        if (auto* graph = dynamic_cast<InputCurveGraph*>(target))
            return graph->keyboardActivate();

        if (auto* arrow = dynamic_cast<FxChainArrow*>(target))
            return arrow->activateWithKey(key);

        if (auto* folder = dynamic_cast<PresetFolderBox*>(target))
            return folder->keyPressed(key);

        if (polyui::activateControlWithKey(target, key))
            return true;
    }

    if (key.getKeyCode() == juce::KeyPress::escapeKey)
    {
        clearTabFocusHighlight();
        return true;
    }

    return false;
}

void MacroSixEditor::clearTabFocusHighlight()
{
    if (! tabFocusVisible && tabFocusTarget == nullptr)
        return;

    tabFocusVisible = false;
    tabFocusTarget = nullptr;
    repaint();
}

void MacroSixEditor::updateFilmHoverOwner(const juce::MouseEvent& e)
{
    if (modelChoice == nullptr)
    {
        filmHoverOwner = FilmHoverOwner::none;
        macroOscTitleSwitch.setHitTestSuppressed(false);
        return;
    }

    const auto pos = e.getEventRelativeTo(&content).getPosition();

    // Sticky zones in content (design) coordinates: each switch owns the
    // span from behind its back-arrow to behind its forward-arrow.
    const auto famBounds = macroOscTitleSwitch.getBounds();
    const auto famWidths = macroOscTitleSwitch.titleInkWidths();
    constexpr float titleInset =
        (float) klangtheme::film::listLayout::titleTextInset;
    const float famTextEnd =
        (float) famBounds.getX() + titleInset
        + famWidths[(size_t) juce::jlimit(
              0, (int) famWidths.size() - 1,
              macroOscTitleSwitch.getActiveIndex())];
    const float famLeft = (float) famBounds.getX();
    const float famRight = famTextEnd + titleInset;

    const auto field = modelChoice->getBounds();
    const auto titleFont = klangfont::filmLabelFont(
        klangtheme::film::typography::panelTitleScale, true,
        klangtheme::film::typography::trackingTitle);
    const auto& currentInfo = modelcatalog::at(currentModelIndex());
    const float modelTextW = juce::GlyphArrangement::getStringWidth(
        titleFont,
        klangtheme::film::modelField::title(
            juce::String(currentInfo.name),
            currentInfo.family == OscFamily::Braids)
            .toUpperCase());
    const float modelTextEnd =
        (float) field.getRight() - titleInset;
    const float modelTextX = modelTextEnd - modelTextW;
    const float modelLeft = modelTextX - titleInset;
    const float modelRight = modelTextEnd + titleInset;

    const bool inRow = pos.y >= famBounds.getY() - 4
                       && pos.y <= famBounds.getBottom() + 4;
    const bool inFamily = inRow && pos.x >= famLeft && pos.x <= famRight;
    const bool inModel = inRow && pos.x >= modelLeft && pos.x <= modelRight;

    auto owner = filmHoverOwner;

    if (! inRow)
    {
        owner = FilmHoverOwner::none;
    }
    else if (owner == FilmHoverOwner::model && inModel)
    {
        // Keep the model hover until the pointer is behind its
        // back-arrow (left) or forward-arrow (right) boundary.
    }
    else if (owner == FilmHoverOwner::family && inFamily)
    {
        // Keep the family hover until beyond its arrow boundaries.
    }
    else if (inModel && inFamily)
    {
        // Fresh entry into the overlap: on the family text itself the
        // family switch wins, in the gap/back-arrow zone the model does.
        owner = pos.x <= famTextEnd ? FilmHoverOwner::family
                                    : FilmHoverOwner::model;
    }
    else if (inModel)
    {
        owner = FilmHoverOwner::model;
    }
    else if (inFamily)
    {
        owner = FilmHoverOwner::family;
    }
    else
    {
        owner = FilmHoverOwner::none;
    }

    filmHoverOwner = owner;

    // While the model owns the hover, the family switch (which sits above
    // the combo in z-order and overlaps the model back-arrow) must yield
    // hit-testing so enter/move/down reach the combo instead of flipping
    // to the family forward-arrow.
    macroOscTitleSwitch.setHitTestSuppressed(owner == FilmHoverOwner::model);
}

bool MacroSixEditor::isHoverArrowAllowedRoot(const juce::Component* component) const
{
    if (component == nullptr)
        return false;

    if (component == &content)
        return true;

    if (settingsOverlay != nullptr && component == settingsOverlay.get())
        return settingsOverlay->isVisible();

    if (masterFxOverlay != nullptr && component == masterFxOverlay.get())
        return masterFxOverlay->isVisible();

    return false;
}

bool MacroSixEditor::isHoverArrowBlocked() const
{
    if (! isShowing() || ! isVisible())
        return true;

    if (juce::Component::getCurrentlyModalComponent() != nullptr)
        return true;

    if (presetDialog != nullptr && presetDialog->isVisible())
        return true;

    if (filmModelList != nullptr && filmModelList->isVisible())
        return true;

    if (tutorialImageViewer != nullptr && tutorialImageViewer->isVisible())
        return true;

    // The MSEG editor overlay owns its own hover/focus keyboard routing.
    if (msegEditorOverlay != nullptr && msegEditorOverlay->isVisible())
        return true;

    for (auto* browser : { presetBrowser.get(), filterBrowser.get(),
                           modelBrowser.get(), choiceBrowser.get(),
                           seqPatternBrowser.get(), modBrowser.get(),
                           irBrowser.get(), inputCurveSourceBrowser.get() })
    {
        if (browser != nullptr && browser->isVisible())
            return true;
    }

    // Text entry (preset dialog fields, colour hex field, ...) keeps the
    // arrow keys for caret movement.
    if (auto* focused = juce::Component::getCurrentlyFocusedComponent())
    {
        for (auto* c = focused; c != nullptr; c = c->getParentComponent())
            if (dynamic_cast<juce::TextEditor*>(c) != nullptr)
                return true;
    }

    return false;
}

juce::Component* MacroSixEditor::hoverArrowComponentUnderMouse() const
{
    auto& desktop = juce::Desktop::getInstance();
    auto* sourceComponent =
        desktop.getMainMouseSource().getComponentUnderMouse();

    if (sourceComponent == nullptr)
        return nullptr;

    // getComponentUnderMouse() follows the real hover (and becomes null when
    // the pointer leaves our peer), while findComponentAt(screenPos) sees
    // components that appeared under a stationary pointer (e.g. an overlay).
    bool insideThisEditor = false;

    for (auto* c = sourceComponent; c != nullptr; c = c->getParentComponent())
    {
        if (c == this)
        {
            insideThisEditor = true;
            break;
        }
    }

    if (! insideThisEditor)
        return nullptr;

    const auto pos = desktop.getMainMouseSource().getScreenPosition();
    const juce::Point<int> screenPos(juce::roundToInt(pos.x),
                                     juce::roundToInt(pos.y));
    return desktop.findComponentAt(screenPos);
}

bool MacroSixEditor::isHoverArrowFocusRestorable(juce::Component* component) const
{
    if (component == nullptr || component == &content || component == this)
        return false;

    if (! component->isShowing() || ! component->isEnabled())
        return false;

    if (! isParentOf(component))
        return false;

    for (auto* c = component; c != nullptr; c = c->getParentComponent())
        if (dynamic_cast<juce::TextEditor*>(c) != nullptr)
            return false;

    const bool masterFxOpen = masterFxOverlay != nullptr
                              && masterFxOverlay->isVisible();
    const bool settingsOpen = settingsOverlay != nullptr
                              && settingsOverlay->isVisible();

    if (masterFxOpen || settingsOpen)
    {
        bool insideOpenOverlay = false;

        for (auto* c = component; c != nullptr;
             c = c->getParentComponent())
        {
            if ((masterFxOpen && c == masterFxOverlay.get())
                || (settingsOpen && c == settingsOverlay.get()))
            {
                insideOpenOverlay = true;
                break;
            }
        }

        if (! insideOpenOverlay)
            return false;
    }

    return true;
}

void MacroSixEditor::ensureHoverArrowContentFocus()
{
    auto* focused = juce::Component::getCurrentlyFocusedComponent();

    if (focused == &content)
        return;

    // A previously clicked/focused child (e.g. a closed dropdown) keeps its
    // own keyboard focus until the pointer hovers another control: remember
    // it, then hand focus to the content router so the hovered control wins
    // the arrow keys. Text editors never reach here (isHoverArrowBlocked).
    if (focused != nullptr && focused != this && isParentOf(focused))
        hoverArrowRememberedFocus = focused;

    // Only borrow focus when this editor's window already owns it: hovering a
    // background editor must not steal keyboard focus from the host.
    if (auto* peer = getPeer(); peer != nullptr && peer->isFocused())
        content.grabKeyboardFocus();
}

void MacroSixEditor::updateHoverArrowTarget(juce::Component* componentUnderMouse)
{
    if (isHoverArrowBlocked())
    {
        hoverArrowTarget = nullptr;
        hoverArrowRememberedFocus = nullptr;
        return;
    }

    auto* newTarget = polyui::resolveArrowOperableComponent(
        componentUnderMouse,
        [this](juce::Component* c) { return isHoverArrowAllowedRoot(c); });

    auto* currentTarget = hoverArrowTarget.getComponent();

    if (newTarget == currentTarget && newTarget != nullptr)
    {
        ensureHoverArrowContentFocus();
        return;
    }

    if (newTarget == nullptr && currentTarget == nullptr
        && hoverArrowRememberedFocus == nullptr)
        return;

    if (newTarget != nullptr)
    {
        if (currentTarget == nullptr)
        {
            if (auto* focused = juce::Component::getCurrentlyFocusedComponent();
                focused != nullptr && focused != &content && focused != this
                && isParentOf(focused))
            {
                hoverArrowRememberedFocus = focused;
            }
        }

        hoverArrowTarget = newTarget;
        ensureHoverArrowContentFocus();
        return;
    }

    // Leaving all arrow targets: give the borrowed focus back.
    hoverArrowTarget = nullptr;

    if (juce::Component::getCurrentlyFocusedComponent() == &content)
    {
        if (auto* remembered = hoverArrowRememberedFocus.getComponent())
            if (isHoverArrowFocusRestorable(remembered))
                remembered->grabKeyboardFocus();
    }

    hoverArrowRememberedFocus = nullptr;
}

void MacroSixEditor::scheduleHoverArrowRefresh()
{
    if (hoverArrowRefreshPending)
        return;

    hoverArrowRefreshPending = true;

    juce::Component::SafePointer<MacroSixEditor> safeThis(this);
    juce::MessageManager::callAsync(
        [safeThis]
        {
            if (safeThis != nullptr)
                safeThis->applyHoverArrowRefresh();
        });
}

void MacroSixEditor::applyHoverArrowRefresh()
{
    hoverArrowRefreshPending = false;
    updateHoverArrowTarget(hoverArrowComponentUnderMouse());
}

bool MacroSixEditor::dispatchHoverArrowKey(const juce::KeyPress& key)
{
    int delta = 0;

    if (! polyui::arrowKeyDelta(key, delta))
        return false;

    if (isHoverArrowBlocked())
        return false;

    // Resolve fresh from the pointer position so a stale cached target (for
    // example after an overlay opened under a stationary pointer) never
    // receives keys.
    auto* target = polyui::resolveArrowOperableComponent(
        hoverArrowComponentUnderMouse(),
        [this](juce::Component* c) { return isHoverArrowAllowedRoot(c); });

    if (target == nullptr)
        return false;

    return polyui::dispatchArrowKeyToControl(target, key, delta);
}

void MacroSixEditor::visibilityChanged()
{
    if (isVisible())
    {
        filmShownAtMs = juce::Time::getMillisecondCounterHiRes();

        if (! filmIntroPlayed && ! filmIntroActive)
        {
            // Pending intro: the first shown frame must already read as
            // the canvas background (progress 0), not full opacity, and
            // the timer polls at frame rate until the fallback trigger
            // can start the fade once isShowing() is true.
            filmIntroProgress = 0.0f;
            if (filmEffect.isEnabled())
                filmEffect.setIntroProgress(0.0f);
#if KLANG_CRT_GPU
            if (monitorGLEffect != nullptr)
                monitorGLEffect->setFilmIntro(0.0f);
#endif
            // The host may have restored a stale exact pre-trim window
            // size on reopen; adopt the current exact size (the timer
            // re-checks for ~2 s in case the host applies its size after
            // this event). Freely resized panels keep their size and are
            // filled by the dynamic design height.
            if (isLegacyFilmExactSize())
                setSize(klangtheme::film::layout::editorWidth,
                        klangtheme::film::layout::editorHeight);

            startFilmAnimationClock();
        }

        // Bring the GL context up as early as possible (message thread)
        // so shader compilation overlaps the host window opening. A context
        // lost while hidden gets reattached here before the GPU hand-over.
#if KLANG_CRT_GPU
        if (monitorGLEffect != nullptr && monitorGLEffect->hasLostContext()
            && ! filmCpuFallbackForced && monitorGpu)
        {
            filmGpuSwitched = false;
            gpuStartedAt = 0.0;
            monitorGLEffect->reconnect();
            applyMonitorSettings(false);
        }
        ensureGpuMonitorEffect();
#endif
        startFilmIntro();
    }
    else if (! isVisible())
    {
        // Keep the intro latch for this editor's lifetime: resetting
        // played/active here restarted the fade on every hide/show
        // cycle (dark dip mid-animation). A mid-fade hide simply
        // continues (timer keeps running) and shows completed.
        filmShownAtMs = 0.0;
        filmHoverOwner = FilmHoverOwner::none;
        macroOscTitleSwitch.setHitTestSuppressed(false);

        if (! filmIntroPlayed)
        {
            // Intro not started yet: preset the dark start colour so
            // pre-show frames cannot flash at full opacity.
            filmIntroProgress = 0.0f;
            if (filmEffect.isEnabled())
                filmEffect.setIntroProgress(0.0f);
#if KLANG_CRT_GPU
            if (monitorGLEffect != nullptr)
                monitorGLEffect->setFilmIntro(0.0f);
#endif
        }
        else
        {
            filmIntroProgress = 1.0f;
        }
    }
}

void MacroSixEditor::startFilmIntro()
{
    if (! isShowing() || ! isVisible())
        return;

    // One intro per show cycle: visibilityChanged() fires again when the
    // host actually shows the window after peer creation — restarting
    // there caused a bright flash (first frames at full opacity) followed
    // by a dark dip and a second fade.
    if (filmIntroPlayed)
        return;

    filmIntroProgress = 0.0f;
    filmIntroElapsedMs = 0.0;
    filmIntroLastMs = juce::Time::getMillisecondCounterHiRes();
    filmIntroActive = true;
    filmIntroPlayed = true;

    if (filmEffect.isEnabled())
        filmEffect.setIntroProgress(0.0f);

#if KLANG_CRT_GPU
    if (monitorGLEffect != nullptr)
        monitorGLEffect->setFilmIntro(0.0f);
#endif

    startFilmAnimationClock();
    repaint();
}

void MacroSixEditor::updateFilmIntro()
{
    if (! filmIntroActive)
        return;

    const double now = juce::Time::getMillisecondCounterHiRes();

    const double duration =
        (double) juce::jmax(1, klangtheme::film::intro::durationMs);
    const double preRunCap = duration * 0.85;
    const double dt = juce::jlimit(0.0, 50.0, now - filmIntroLastMs);
    filmIntroLastMs = now;

#if KLANG_CRT_GPU
    if (monitorGLEffect != nullptr)
    {
        const bool usable = monitorGLEffect->hasPresentedFrame()
                            && monitorGLEffect->isContextReady()
                            && monitorGLEffect->getPresentedFrameCount() > 0;

        if (! usable)
        {
            // Warm-up: let the fade pre-run on the CPU path (visible
            // through the still-transparent GL window via peer repaints),
            // capped at 85 % so the GL hand-over continues it smoothly
            // instead of landing on a frozen black screen.
            filmIntroElapsedMs = juce::jmin(preRunCap,
                                            filmIntroElapsedMs + dt);

            const float cappedT = juce::jlimit(
                0.0f, 0.85f, (float) (filmIntroElapsedMs / duration));
            filmIntroProgress = 1.0f - std::pow(1.0f - cappedT, 3.0f);

            if (filmEffect.isEnabled())
                filmEffect.setIntroProgress(filmIntroProgress);

            monitorGLEffect->setFilmIntro(filmIntroProgress);

            if (isShowing())
            {
                repaint();

                if (auto* peer = getPeer())
                    peer->repaint(getLocalBounds());
            }

            return;
        }
    }
#endif

    // After the GL surface presents its first frame (and on the CPU path)
    // advance by capped wall-clock deltas rather than by presented-frame
    // count: the 150 ms fade then stays independent of the display refresh
    // rate (frame counting ran 2.4x too fast at 144 Hz and ~2x too slow at
    // 30 Hz), while a stalled message loop still cannot skip the fade.
    filmIntroElapsedMs = juce::jmin(duration, filmIntroElapsedMs + dt);
    const float t = juce::jlimit(
        0.0f, 1.0f, (float) (filmIntroElapsedMs / duration));

    // Ease-out cubic: quick visible entry, gentle settle into full opacity.
    const float eased = 1.0f - std::pow(1.0f - t, 3.0f);
    filmIntroProgress = eased;

    if (filmEffect.isEnabled())
        filmEffect.setIntroProgress(eased);

#if KLANG_CRT_GPU
    if (monitorGLEffect != nullptr)
        monitorGLEffect->setFilmIntro(eased);
#endif

    if (t >= 1.0f)
    {
        filmIntroProgress = 1.0f;
        filmIntroActive = false;
        filmIntroElapsedMs = 0.0;
        filmIntroLastMs = 0.0;

        // Stop the fast fade clock while a dropdown-halo fade is still
        // running; otherwise it is done here.
        if (juce::approximatelyEqual(filmHaloAmount, filmHaloTarget))
            stopFilmAnimationClock();
    }

    // With the GL surface switched on each presented frame reads the atomic
    // progress; an editor repaint would only force redundant full FBO
    // redraws. The CPU paths (full FilmEffect or tiled grain overlay) still
    // need it for the intro fade.
    if ((filmEffect.isEnabled() || filmCpuOverlayEnabled)
        && ! filmGpuSwitched && isShowing())
        repaint();
}

void MacroSixEditor::setFilmHaloTarget(juce::Rectangle<int> designRect,
                                       juce::Rectangle<int> designRect2,
                                       bool open)
{
    if (! designRect.isEmpty())
        filmHaloRectDesign = designRect;

    filmHaloRectDesign2 = designRect2;
    filmHaloTarget = open ? 0.54f : 0.0f;
    filmHaloLastMs = juce::Time::getMillisecondCounterHiRes();

    if (juce::approximatelyEqual(filmHaloAmount, filmHaloTarget))
    {
        applyFilmHaloNow();
        if (! filmIntroActive)
            stopFilmAnimationClock();
        return;
    }

    startFilmAnimationClock();
}

void MacroSixEditor::onFilmHaloChanged(juce::Rectangle<int> windowRect,
                                       juce::Rectangle<int> windowRect2,
                                       bool open)
{
    const float scale = juce::jmax(0.01f, contentScale());
    const auto toDesign = [scale](juce::Rectangle<int> r)
    {
        return juce::Rectangle<int>(
            juce::roundToInt((float) r.getX() / scale),
            juce::roundToInt((float) r.getY() / scale),
            juce::roundToInt((float) r.getWidth() / scale),
            juce::roundToInt((float) r.getHeight() / scale));
    };
    setFilmHaloTarget(toDesign(windowRect), toDesign(windowRect2), open);
}

void MacroSixEditor::applyFilmHaloNow()
{
    const bool cpuFallback = isFilmCpuFallbackActive() && ! filmSnapshotMode;
    filmEffect.setDropdownHalo(filmHaloRectDesign, filmHaloRectDesign2,
                               cpuFallback ? 0.0f : filmHaloAmount);

#if KLANG_CRT_GPU
    if (monitorGLEffect != nullptr)
        monitorGLEffect->setFilmHalo(filmHaloRectDesign,
                                     filmHaloRectDesign2, filmHaloAmount);
#endif
}

void MacroSixEditor::updateFilmHaloFade()
{
    if (juce::approximatelyEqual(filmHaloAmount, filmHaloTarget))
        return;

    const double now = juce::Time::getMillisecondCounterHiRes();
    const float dt = juce::jlimit(
        0.0f, 0.05f, (float) ((now - filmHaloLastMs) / 1000.0));
    filmHaloLastMs = now;

    const float step = dt / 0.14f; // 140 ms fade (prototype)
    filmHaloAmount = filmHaloTarget > filmHaloAmount
                         ? juce::jmin(filmHaloTarget, filmHaloAmount + step)
                         : juce::jmax(filmHaloTarget, filmHaloAmount - step);
    applyFilmHaloNow();

    if (juce::approximatelyEqual(filmHaloAmount, filmHaloTarget)
        && ! filmIntroActive)
        stopFilmAnimationClock();
}

juce::File MacroSixEditor::uiSectionFile(const juce::String& fileName) const
{
    return juce::File::getSpecialLocation(juce::File::userDocumentsDirectory)
        .getChildFile("KLANG")
        .getChildFile("ui")
        .getChildFile(fileName);
}

juce::File MacroSixEditor::voicesSectionFile() const
{
    return uiSectionFile("voices.json");
}

juce::File MacroSixEditor::guiStateFile() const
{
    // KLANG is Film-only: one canonical GUI state file. The old Film test
    // VST file (gui-state-film.json) is read once as a migration source when
    // gui-state.json does not exist yet.
    return uiSectionFile("gui-state.json");
}

void MacroSixEditor::syncMulticoreSettingsUi()
{
    if (settingsOverlay == nullptr)
        return;

    const auto mode = processor.getMulticoreMode();
    const int modeIndex =
        mode == MacroSixAudioProcessor::MulticoreMode::Auto
            ? 1
            : (mode == MacroSixAudioProcessor::MulticoreMode::Manual ? 2 : 0);
    settingsOverlay->setMulticoreState(modeIndex,
                                       processor.getMulticoreThreads(),
                                       processor.getMulticoreWorkerCount());
}

void MacroSixEditor::loadGuiState()
{
    auto& state = processor.apvts.state;

    // Multicore is a global plugin preference like the MCP switch: reload it
    // from gui-state.json so a manual edit + Rescan takes effect without a
    // rebuild (the processor also loads it on construction).
    processor.reloadMulticoreConfigFromGuiState();

    // Strip every legacy theme/style/monitor key from host/project state and
    // pin the only supported theme. Old gui-state files are migrated v10:
    // only theme-neutral options (Value Labels, Animations, graph toggles)
    // survive; theme/style/monitor keys are ignored.
    removePerThemeStyleProperties(state);
    state.setProperty("theme", polytheme::themeFilm, nullptr);

    auto file = guiStateFile();

    if (! file.existsAsFile())
    {
        const auto legacyFilmFile = uiSectionFile("gui-state-film.json");

        if (legacyFilmFile.existsAsFile())
            file = legacyFilmFile;
    }

    if (! file.existsAsFile())
        return;

    const auto parsed = juce::JSON::parse(file);
    auto* obj = parsed.getDynamicObject();

    if (obj == nullptr)
        return;

    filmCpuFallbackForced = (bool) obj->getProperty("filmCpuFallback");

    auto apply = [this, obj](const juce::String& key)
    {
        const auto value = obj->getProperty(key);

        if (! value.isVoid())
            processor.apvts.state.setProperty(key, value, nullptr);
    };

    apply("numbersMode");
    apply("animationMode");
    apply("tooltipsEnabled");

    const int guiStateVersion =
        (int) obj->getProperty("version");

    for (int m = 1; m <= 3; ++m)
    {
        const auto suffix = juce::String(m);

        if (guiStateVersion < 11)
        {
            // v11: macros default to CC 16 / 17 / 18 on all channels.
            processor.apvts.state.setProperty(
                "midiMacro" + suffix + "Channel", 0, nullptr);
            processor.apvts.state.setProperty(
                "midiMacro" + suffix + "CC", 16 + m - 1, nullptr);
        }
        else
        {
            apply("midiMacro" + suffix + "Channel");
            apply("midiMacro" + suffix + "CC");
        }
    }

    processor.syncMacroMidiAssignmentsFromState();
    syncMidiSettingsUi();
    apply("filterAnim");
    apply("filterEnvAnim");
    apply("auxEnvAnim");
    apply("ampEnvAnim");
    tooltipsEnabled =
        (bool) state.getProperty("tooltipsEnabled", tooltipsEnabled);

    applyGraphAnimationSettings();
    applyTooltipSetting();
}

void MacroSixEditor::saveGuiState()
{
    auto& state = processor.apvts.state;
    removePerThemeStyleProperties(state);
    state.setProperty("theme", polytheme::themeFilm, nullptr);

    auto* root = new juce::DynamicObject();
    root->setProperty("version", 11);
    root->setProperty("filmCpuFallback", filmCpuFallbackForced);
    root->setProperty("numbersMode", numbersMode);
    root->setProperty("animationMode", animationMode);
    root->setProperty("tooltipsEnabled", tooltipsEnabled);

    for (int m = 1; m <= 3; ++m)
    {
        const auto suffix = juce::String(m);
        root->setProperty("midiMacro" + suffix + "Channel",
                          processor.getMacroMidiChannel(m - 1));
        root->setProperty("midiMacro" + suffix + "CC",
                          processor.getMacroMidiCC(m - 1));
    }
    root->setProperty("filterAnim",
                      (bool) state.getProperty("filterAnim", false));
    root->setProperty("filterEnvAnim",
                      (bool) state.getProperty("filterEnvAnim", false));
    root->setProperty("auxEnvAnim",
                      (bool) state.getProperty("auxEnvAnim", false));
    root->setProperty("ampEnvAnim",
                      (bool) state.getProperty("ampEnvAnim", false));

    // mcpEnabled is owned by the processor/MCP server; preserve it when the
    // editor rewrites the shared gui-state.json. Multicore keys are normalised
    // here from the processor so legacy manual 8/16 values are clamped to the
    // supported 2/4 range on the next save.
    const auto multicoreMode = processor.getMulticoreMode();
    root->setProperty(
        "multicoreMode",
        multicoreMode == MacroSixAudioProcessor::MulticoreMode::Manual
            ? "manual"
            : (multicoreMode == MacroSixAudioProcessor::MulticoreMode::Auto
                   ? "on"
                   : "off"));
    root->setProperty("multicoreThreads", processor.getMulticoreThreads());
    {
        auto existing = guiStateFile();

        if (existing.existsAsFile())
        {
            const auto parsed = juce::JSON::parse(existing.loadFileAsString());

            if (auto* obj = parsed.getDynamicObject())
                if (obj->hasProperty("mcpEnabled"))
                    root->setProperty("mcpEnabled",
                                      obj->getProperty("mcpEnabled"));
        }
    }

    auto file = guiStateFile();
    file.getParentDirectory().createDirectory();
    file.replaceWithText(juce::JSON::toString(juce::var(root), true));
}

// Film LFO sections: spaced single-title dropdown (LFO 1 / LFO 2 / LFO 3),
// three short mode labels and the prototype captions/42 px knobs.
void MacroSixEditor::applyLfoFilmPresentation()
{
    const juce::String titleA = "LFO 1";
    const juce::String titleB = "LFO 2";
    const juce::String titleC = "LFO 3";
    const auto currentTitles = lfoTitleSwitch.currentTitleTexts();

    if (currentTitles.size() != 3 || currentTitles[0] != titleA
        || currentTitles[1] != titleB || currentTitles[2] != titleC)
        lfoTitleSwitch.setTitles(titleA, titleB, titleC);

    auto setButtonText = [](MacroSixPushButton& button, const char* text)
    {
        if (button.getButtonText() != text)
            button.setButtonText(text);
    };

    setButtonText(lfoModeButton, "MONO");
    setButtonText(lfoSyncButton, "SYNC");
    setButtonText(lfoFreeButton, "FREE");
    setButtonText(lfoOneShotButton, "1SHOT");
    setButtonText(lfo2ModeButton, "MONO");
    setButtonText(lfo2SyncButton, "SYNC");
    setButtonText(lfo2FreeButton, "FREE");
    setButtonText(lfo2OneShotButton, "1SHOT");
    setButtonText(lfo3ModeButton, "MONO");
    setButtonText(lfo3SyncButton, "SYNC");
    setButtonText(lfo3FreeButton, "FREE");
    setButtonText(lfo3OneShotButton, "1SHOT");

    // Film keeps the SYNC box undimmed while FREE is active (prototype);
    // disabled state still blocks clicking. While 1SHOT is active, FREE is
    // greyed out (one-shot is note-triggered and overrides Free).
    auto syncAlpha = [this](const char* freeParam, const char* oneShotParam,
                            MacroSixPushButton& syncButton,
                            MacroSixPushButton& freeButton)
    {
        const bool oneShot =
            processor.apvts.getRawParameterValue(oneShotParam)->load() > 0.5f;
        const bool free =
            processor.apvts.getRawParameterValue(freeParam)->load() > 0.5f
            && ! oneShot;
        syncButton.setEnabled(! free);
        syncButton.setAlpha(1.0f);
        freeButton.setEnabled(! oneShot);
        freeButton.setAlpha(oneShot ? 0.42f : 1.0f);
    };

    syncAlpha("lfoFree", "lfoOneShot", lfoSyncButton, lfoFreeButton);
    syncAlpha("lfo2Free", "lfo2OneShot", lfo2SyncButton, lfo2FreeButton);
    syncAlpha("lfo3Free", "lfo3OneShot", lfo3SyncButton, lfo3FreeButton);

    auto configureKnob = [](MacroSixKnob* knob, const char* caption)
    {
        if (knob == nullptr)
            return;

        knob->setFilmStandardRotaryDiameter(42.0f);
        knob->setTitleText(caption);
    };

    auto knobFor = [](UiSectionBuilder* section,
                      const char* parameterId) -> MacroSixKnob*
    {
        if (section == nullptr)
            return nullptr;

        return dynamic_cast<MacroSixKnob*>(
            section->getControlForParameter(parameterId));
    };

    configureKnob(knobFor(lfoSection.get(), "lfoRate"), "RATE");
    configureKnob(knobFor(lfoSection.get(), "lfoDelay"), "DELAY");
    configureKnob(knobFor(lfoSection.get(), "lfoFade"), "IN");
    configureKnob(knobFor(lfoSection.get(), "lfoFadeOut"), "OUT");
    configureKnob(lfoDivisionKnob.get(), "RATE");

    configureKnob(knobFor(lfo2Section.get(), "lfo2Rate"), "RATE");
    configureKnob(knobFor(lfo2Section.get(), "lfo2Delay"), "DELAY");
    configureKnob(knobFor(lfo2Section.get(), "lfo2Fade"), "IN");
    configureKnob(knobFor(lfo2Section.get(), "lfo2FadeOut"), "OUT");
    configureKnob(lfo2DivisionKnob.get(), "RATE");

    configureKnob(knobFor(lfo3Section.get(), "lfo3Rate"), "RATE");
    configureKnob(knobFor(lfo3Section.get(), "lfo3Delay"), "DELAY");
    configureKnob(knobFor(lfo3Section.get(), "lfo3Fade"), "IN");
    configureKnob(knobFor(lfo3Section.get(), "lfo3FadeOut"), "OUT");
    configureKnob(lfo3DivisionKnob.get(), "RATE");
}

void MacroSixEditor::setLfoPanelMode(int mode, bool store)
{
    lfoPanelMode = juce::jlimit(0, 2, mode);
    lfoTitleSwitch.setActiveIndex(lfoPanelMode);

    const bool first = lfoPanelMode == 0;
    const bool second = lfoPanelMode == 1;
    const bool third = lfoPanelMode == 2;

    if (lfoSection != nullptr)
        lfoSection->setVisible(first);

    if (lfo2Section != nullptr)
        lfo2Section->setVisible(second);

    if (lfo3Section != nullptr)
        lfo3Section->setVisible(third);

    lfoFreeButton.setVisible(first);
    lfoModeButton.setVisible(first);
    lfoSyncButton.setVisible(first);
    lfoOneShotButton.setVisible(first);
    lfo2FreeButton.setVisible(second);
    lfo2ModeButton.setVisible(second);
    lfo2SyncButton.setVisible(second);
    lfo2OneShotButton.setVisible(second);
    lfo3FreeButton.setVisible(third);
    lfo3ModeButton.setVisible(third);
    lfo3SyncButton.setVisible(third);
    lfo3OneShotButton.setVisible(third);

    if (auto* rate = lfoSection != nullptr
                         ? lfoSection->getControlForParameter("lfoRate")
                         : nullptr)
        rate->setVisible(first && !lastLfoSync);

    if (lfoDivisionKnob != nullptr)
        lfoDivisionKnob->setVisible(first && lastLfoSync);

    if (auto* rate = lfo2Section != nullptr
                         ? lfo2Section->getControlForParameter("lfo2Rate")
                         : nullptr)
        rate->setVisible(second && !lastLfo2Sync);

    if (lfo2DivisionKnob != nullptr)
        lfo2DivisionKnob->setVisible(second && lastLfo2Sync);

    if (auto* rate = lfo3Section != nullptr
                         ? lfo3Section->getControlForParameter("lfo3Rate")
                         : nullptr)
        rate->setVisible(third && !lastLfo3Sync);

    if (lfo3DivisionKnob != nullptr)
        lfo3DivisionKnob->setVisible(third && lastLfo3Sync);

    processor.setScopeLfoIndex(lfoPanelMode + 1);

    if (scope != nullptr)
        scope->repaint();

    if (store)
        processor.apvts.state.setProperty("lfoPanel", lfoPanelMode, nullptr);

    updateMsegPanelVisibility();
}

void MacroSixEditor::updateMsegPanelVisibility()
{
    auto shapeOf = [this](const char* id) -> int
    {
        if (auto* p = processor.apvts.getRawParameterValue(id))
            return (int) p->load();

        return 0;
    };

    const int shapes[3] = { shapeOf("lfoShape"), shapeOf("lfo2Shape"),
                            shapeOf("lfo3Shape") };
    UiSectionBuilder* sections[3] = { lfoSection.get(), lfo2Section.get(),
                                      lfo3Section.get() };
    const char* curveParams[3] = { "lfoCurve", "lfo2Curve", "lfo3Curve" };
    const int active = juce::jlimit(0, 2, lfoPanelMode);

    for (int i = 0; i < 3; ++i)
    {
        if (sections[i] == nullptr)
            continue;

        if (auto* strip = sections[i]->getControlForParameter(curveParams[i]))
        {
            if (auto* curve = dynamic_cast<LfoCurveSlider*>(strip))
                curve->refreshShapeMode();

            // Only the active panel may show its strip: inactive LFO sections
            // are hidden by setLfoPanelMode, and re-showing their strips here
            // would paint their (disabled) wells over the active LFO's strip.
            strip->setVisible(i == active && shapes[i] != 7);
        }
    }

    if (msegPreview != nullptr)
    {
        if (msegPreviewLfo != active)
        {
            msegPreviewLfo = active;
            msegPreview->setLfoIndex(active);
        }

        msegPreview->setVisible(shapes[active] == 7);
    }
}

void MacroSixEditor::openMsegEditor(int lfoIndex)
{
    if (msegEditorOverlay == nullptr)
        return;

    lfoIndex = juce::jlimit(0, 2, lfoIndex);
    clearTabFocusHighlight();

    if (lfoPanelMode != lfoIndex)
        setLfoPanelMode(lfoIndex, true);

    msegEditorOverlay->setBounds(overlayAreaBounds());
    msegEditorOverlay->open(lfoIndex);
    msegEditorOverlay->toFront(true);
}

void MacroSixEditor::closeMsegEditor()
{
    if (msegEditorOverlay != nullptr)
        msegEditorOverlay->closeEditor();
}

void MacroSixEditor::setEnvPanelMode(int mode, bool store)
{
    envPanelMode = juce::jlimit(0, 1, mode);
    filterEnvTitleSwitch.setActiveIndex(envPanelMode);

    if (filterEnvSection != nullptr)
        filterEnvSection->setVisible(envPanelMode == 0);

    if (auxEnvSection != nullptr)
        auxEnvSection->setVisible(envPanelMode == 1);

    if (filterEnvGraph != nullptr)
        filterEnvGraph->setVisible(envPanelMode == 0);

    if (auxEnvGraph != nullptr)
        auxEnvGraph->setVisible(envPanelMode == 1);

    if (store)
        processor.apvts.state.setProperty("envPanel", envPanelMode, nullptr);
}

void MacroSixEditor::setSeqPanelMode(int mode, bool store)
{
    seqPanelMode = juce::jlimit(0, 1, mode);
    ampEnvTitleSwitch.setActiveIndex(seqPanelMode);

    const bool seqOn = seqPanelMode == 1;

    if (ampEnvSection != nullptr)
        for (auto& control : ampEnvSection->getControls())
            control->setVisible(!seqOn);

    if (ampEnvGraph != nullptr)
        ampEnvGraph->setVisible(!seqOn);

    for (auto& fader : seqFaders)
        if (fader != nullptr)
            fader->setVisible(seqOn);

    if (seqLight != nullptr)
    {
        seqLight->setVisible(seqOn);

        if (! seqOn)
            seqLight->setShowValues(false);
    }

    if (seqStrip != nullptr)
        seqStrip->setVisible(seqOn);

    if (seqRangeKnob != nullptr)
        seqRangeKnob->setVisible(seqOn);

    const bool seqSynced =
        processor.apvts.getRawParameterValue("seqSync")->load() > 0.5f;

    if (seqRateKnob != nullptr)
        seqRateKnob->setVisible(seqOn && !seqSynced);

    if (seqDivisionKnob != nullptr)
        seqDivisionKnob->setVisible(seqOn && seqSynced);

    seqSyncButton.setVisible(seqOn);
    seqNotesButton.setVisible(seqOn);
    seqPatternCombo.setVisible(seqOn);

    if (! seqOn && seqPatternBrowser != nullptr && seqPatternBrowser->isVisible())
        seqPatternBrowser->close();

    if (store)
        processor.apvts.state.setProperty("seqPanel", seqPanelMode, nullptr);
}

void MacroSixEditor::layoutGlideRow(juce::Rectangle<int> frame)
{
    constexpr int buttonWidth = 66;
    constexpr int gap = 6;
    const int buttonHeight = 26;
    const int rowCentreY = frame.getY() + (frame.getHeight() - 28) / 2;
    const int buttonY = rowCentreY + (28 - buttonHeight) / 2;

    glideButton.setBounds(frame.getX(), buttonY, buttonWidth, buttonHeight);
    glideAlwaysButton.setBounds(frame.getX() + buttonWidth + gap, buttonY,
                                buttonWidth, buttonHeight);

    if (glideTimeKnob != nullptr)
    {
        // Circle up to dropdown height (28 px) and wide enough so four-digit
        // millisecond values ("2000 ms") are not clipped in the caption below.
        glideTimeKnob->setBounds(frame.getX() + 144, rowCentreY - 5, 56, 46);
    }
}

void MacroSixEditor::syncFilmGlideButtons()
{
    filmGlideOffButton.setToggleState(!filmGlideOn,
                                      juce::dontSendNotification);
    filmGlideButton.setToggleState(filmGlideOn && !filmGlideAlwaysOn,
                                   juce::dontSendNotification);
    filmGlideAlwaysButton.setToggleState(filmGlideOn && filmGlideAlwaysOn,
                                         juce::dontSendNotification);
    filmGlideOffButton.repaint();
    filmGlideButton.repaint();
    filmGlideAlwaysButton.repaint();
}

void MacroSixEditor::setFilmGlideMode(int mode)
{
    const auto setParameter = [this](const char* id, bool value)
    {
        if (auto* parameter = processor.apvts.getParameter(id))
            parameter->setValueNotifyingHost(value ? 1.0f : 0.0f);
    };

    switch (mode)
    {
    case 0:
        filmGlideOn = false;
        filmGlideAlwaysOn = false;
        setParameter("glide", false);
        setParameter("glideAlways", false);
        break;
    case 1:
        filmGlideOn = true;
        filmGlideAlwaysOn = false;
        setParameter("glide", true);
        setParameter("glideAlways", false);
        break;
    case 2:
    default:
        filmGlideOn = true;
        filmGlideAlwaysOn = true;
        setParameter("glide", true);
        setParameter("glideAlways", true);
        break;
    }

    syncFilmGlideButtons();
}

bool MacroSixEditor::updateFilmSliderLabel(juce::Label& label,
                                           const juce::String& title,
                                           const juce::String& valueText,
                                           bool centredFallback)
{
    const bool active = (bool) label.getProperties().getWithDefault(
        "filmSliderValueActive", false);

    if (valueText.isEmpty())
    {
        if (active)
        {
            label.setJustificationType(juce::Justification::centredLeft);
            label.setBounds(
                (int) label.getProperties().getWithDefault(
                    "filmSliderBaseX", label.getX()),
                (int) label.getProperties().getWithDefault(
                    "filmSliderBaseY", label.getY()),
                (int) label.getProperties().getWithDefault(
                    "filmSliderBaseW", label.getWidth()),
                (int) label.getProperties().getWithDefault(
                    "filmSliderBaseH", label.getHeight()));
            label.getProperties().set("filmSliderValueActive", false);
        }

        label.setText(title, juce::dontSendNotification);
        return true;
    }

    if (! active)
    {
        label.getProperties().set("filmSliderValueActive", true);
        label.getProperties().set("filmSliderBaseX", label.getX());
        label.getProperties().set("filmSliderBaseY", label.getY());
        label.getProperties().set("filmSliderBaseW", label.getWidth());
        label.getProperties().set("filmSliderBaseH", label.getHeight());
    }

    const int baseX = (int) label.getProperties()
                          .getWithDefault("filmSliderBaseX", label.getX());
    const int baseY = (int) label.getProperties()
                          .getWithDefault("filmSliderBaseY", label.getY());
    const int baseW = (int) label.getProperties()
                          .getWithDefault("filmSliderBaseW", label.getWidth());
    const int baseH = (int) label.getProperties()
                          .getWithDefault("filmSliderBaseH", label.getHeight());
    const auto border = label.getBorderSize();
    const float availableW =
        (float) baseW - (float) (border.getLeft() + border.getRight());
    const juce::String inlineText = title + "  " + valueText;
    const float inlineW = (float) juce::GlyphArrangement::getStringWidth(
        label.getFont(), inlineText);

    if (inlineW <= availableW)
    {
        // Preferred: value right next to the label in the same line.
        label.setJustificationType(juce::Justification::centredLeft);
        label.setBounds(baseX, baseY, baseW, baseH);
        label.setText(inlineText, juce::dontSendNotification);
        return true;
    }

    if (centredFallback)
    {
        // Fallback (macro sliders): hide the label text and centre the value
        // over the slider.
        label.setJustificationType(juce::Justification::centred);
        label.setBounds(baseX + border.getLeft(), baseY, baseW, baseH);
        label.setText(valueText, juce::dontSendNotification);
    }
    else
    {
        // Fallback: the value replaces the title text at the same
        // left-aligned position instead of centring over it.
        label.setJustificationType(juce::Justification::centredLeft);
        label.setBounds(baseX, baseY, baseW, baseH);
        label.setText(valueText, juce::dontSendNotification);
    }

    return false;
}

void MacroSixEditor::layoutFilmVoices()
{
    if (voicesSection == nullptr)
        return;

    const auto frame = voicesSection->getFrameBounds();
    if (frame.isEmpty())
        return;

    const int pad = klangtheme::film::layout::panelPadding;
    const int x = frame.getX() + pad;
    const int w = frame.getWidth() - 2 * pad;
    const int fy = frame.getY();

    for (auto& control : voicesSection->getControls())
        if (auto* label = dynamic_cast<juce::Label*>(control.get()))
            label->setVisible(false);

    glideButton.setVisible(false);
    glideAlwaysButton.setVisible(false);
    if (glideTimeKnob != nullptr)
        glideTimeKnob->setVisible(false);

    filmVoicePhaseLabel.setVisible(true);
    filmStealModeLabel.setVisible(true);
    filmGlideLabel.setVisible(true);
    filmGlideTimeLabel.setVisible(true);
    filmHoldLabel.setVisible(true);
    filmGlideOffButton.setVisible(true);
    filmGlideButton.setVisible(true);
    filmGlideAlwaysButton.setVisible(true);
    filmVoicesDivider1.setVisible(true);
    filmVoicesDivider2.setVisible(true);
    if (filmGlideTimeSlider != nullptr)
        filmGlideTimeSlider->setVisible(true);

    auto getKnob = [this](const char* id) -> MacroSixKnob*
    {
        return dynamic_cast<MacroSixKnob*>(
            voicesSection->getControlForParameter(id));
    };

    MacroSixKnob* knobs[4] = { getKnob("voiceCount"), getKnob("unison"),
                               getKnob("detune"), getKnob("spread") };

    // Film VOICES: the knob circles align with the top edge of the graph
    // sections (FILTER / envelopes use contentTopGraph). The knob component
    // is taller than its circle because the caption sits below the slider;
    // subtract that inset so the circle, not the component box, hits the
    // graph edge.
    constexpr int knobRowHeight = 86;
    const float knobDiameter = (float) klangtheme::film::layout::knobStandardDiameter;
    constexpr int knobLabelHeight = designtokens::knobLabelHeight;
    const int knobVisualTopInset =
        (knobRowHeight - knobLabelHeight) / 2
        - klangtheme::film::layout::knobStandardDiameter / 2; // 15 px
    const int knobRowTop = fy + klangtheme::film::layout::contentTopGraph - knobVisualTopInset;

    juce::Component* knobComponents[4] = { knobs[0], knobs[1], knobs[2],
                                           knobs[3] };

    for (int k = 0; k < 4; ++k)
    {
        auto* knob = knobs[k];
        if (knob == nullptr)
            continue;

        knob->setVisible(true);
        knob->setRotaryAlign(MacroSixKnob::RotaryAlign::Centre);
        knob->setCaptionJustification(juce::Justification::centred);
        knob->setTwoLineCaption(k == 3);
        if (k == 3)
            knob->setTitleText("PAN\nSPREAD");
        knob->setFilmStandardRotaryDiameter(knobDiameter);
    }

    filmPlaceKnobs({ x, knobRowTop, w, knobRowHeight }, knobComponents, 4, 14);

    // Lower rows: the knob row moved up by 15 px; the gained height is spread
    // across the gaps between the rows so the HOLD row keeps its original
    // bottom-anchored position and bottom padding stays unchanged.
    const int phaseTop = knobRowTop + knobRowHeight + 36; // 157
    juce::Rectangle<int> body(x, phaseTop, w,
                              frame.getBottom() - phaseTop);
    auto phaseRow = filmRow(body, klangtheme::film::layout::buttonHeight, 0, 33);
    auto stealRow = filmRow(body, klangtheme::film::layout::buttonHeight, 0, 0);
    polyui::filmDivider(filmVoicesDivider1, body, klangtheme::film::space::md, klangtheme::film::space::md);
    auto glideRow = filmRow(body, klangtheme::film::layout::buttonHeight, 0, 31);
    auto glideTimeLabelRow = filmRow(body, 18, 0, 0);
    auto glideSliderRow = filmRow(body, 23, 0, 15);
    polyui::filmDivider(filmVoicesDivider2, body, 0, 15);
    auto holdRow = filmRow(body, klangtheme::film::layout::buttonHeight);

    if (auto* phase = dynamic_cast<MacroSixToggle*>(
            voicesSection->getControlForParameter("oscTrigger")))
    {
        phase->setVisible(true);
        // Film: 125 px gives the shortened RETRIG cell more breathing room;
        // both RETRIG cells share the same fixed right-cell width and right
        // edge.
        phase->getProperties().set("filmEqualSecondCell", true);
        phase->setBounds(frame.getX() + 119, phaseRow.getY(), 125,
                         klangtheme::film::layout::buttonHeight);
    }

    if (auto* steal = dynamic_cast<MacroSixToggle*>(
            voicesSection->getControlForParameter("stealMode")))
    {
        steal->setVisible(true);
        steal->getProperties().set("filmEqualSecondCell", true);
        steal->setBounds(frame.getX() + 107, stealRow.getY(), 137,
                         klangtheme::film::layout::buttonHeight);
    }

    filmVoicePhaseLabel.setBounds(x, phaseRow.getY(), 112, klangtheme::film::layout::buttonHeight);
    filmStealModeLabel.setBounds(x, stealRow.getY(), 98, klangtheme::film::layout::buttonHeight);
    filmGlideLabel.setBounds(x, glideRow.getY(), 52, klangtheme::film::layout::buttonHeight);
    filmGlideTimeLabel.setBounds(x, glideTimeLabelRow.getY(), w, 18);
    filmHoldLabel.setBounds(x, holdRow.getY(), 80, klangtheme::film::layout::buttonHeight);

    // OFF | PORTAMENTO | ALWAYS: OFF/ALWAYS keep breathing room left and
    // right; PORTAMENTO takes the remaining cell width and fits its text
    // slightly tighter if needed. The group starts right after GLIDE and
    // ends on the content edge.
    {
        // OFF | PORTAMENTO | ALWAYS: start right after the measured GLIDE
        // label with a small gap (extending the row toward the label) so
        // PORTAMENTO gains horizontal breathing room. OFF/ALWAYS keep their
        // 16 px text padding; PORTAMENTO takes the remaining cell width.
        const float glideLabelW = juce::GlyphArrangement::getStringWidth(
            filmGlideLabel.getFont(), filmGlideLabel.getText().toUpperCase());
        const int segX =
            x + juce::jmax(1, juce::roundToInt(glideLabelW)) + 11;
        const int segW = frame.getX() + frame.getWidth() - pad - segX;
        const auto glideFont = klangfont::filmLabelFont(
            klangtheme::film::typography::minTextScale, true,
            klangtheme::film::typography::trackingValue);
        const float tw0 = juce::GlyphArrangement::getStringWidth(
            glideFont, filmGlideOffButton.getButtonText());
        const float tw1 = juce::GlyphArrangement::getStringWidth(
            glideFont, filmGlideButton.getButtonText());
        const float tw2 = juce::GlyphArrangement::getStringWidth(
            glideFont, filmGlideAlwaysButton.getButtonText());
        constexpr float outerPad = 16.0f; // left + right breathing room
        const int w0 = juce::roundToInt(tw0 + outerPad);
        const int w2 = juce::roundToInt(tw2 + outerPad);
        const int w1 = juce::jmax(1, segW - w0 - w2);

        filmGlideOffButton.setBounds(segX, glideRow.getY(), w0,
                                     klangtheme::film::layout::buttonHeight);
        filmGlideButton.setBounds(segX + w0, glideRow.getY(), w1,
                                  klangtheme::film::layout::buttonHeight);
        filmGlideAlwaysButton.setBounds(segX + w0 + w1, glideRow.getY(), w2,
                                        klangtheme::film::layout::buttonHeight);
    }
    syncFilmGlideButtons();

    if (filmGlideTimeSlider != nullptr)
        filmGlideTimeSlider->setBounds(x, glideSliderRow.getY(), w, 23);

    latchButton.setBounds(frame.getX() + 101, holdRow.getY(), 82,
                          klangtheme::film::layout::buttonHeight);
    killButton.setBounds(frame.getX() + 188, holdRow.getY(), 56,
                         klangtheme::film::layout::buttonHeight);
}

void MacroSixEditor::showFilmModelList()
{
    if (filmModelList == nullptr || modelChoice == nullptr)
        return;

    const int model = currentModelIndex();
    const auto family = modelcatalog::familyOf(model);
    const auto& order = modelcatalog::displayOrder(family);

    std::vector<FilmModelListOverlay::Entry> entries;
    entries.reserve(order.size());

    for (int globalIndex : order)
    {
        const auto& info = modelcatalog::at(globalIndex);
        entries.push_back({ info.name,
                            info.description != nullptr ? juce::String(info.description)
                                                      : juce::String(),
                            info.group != nullptr ? juce::String(info.group)
                                                  : juce::String(),
                            globalIndex });
    }

    // Field rect in content coordinates (the combo fills its MacroSixChoice
    // in the film layout) and the current title text start (right-aligned,
    // ending 16 px from the field's right edge – see drawComboBox).
    auto& combo = modelChoice->comboBox();
    const auto field = combo.getBounds().translated(
        modelChoice->getPosition().x, modelChoice->getPosition().y);
    const auto titleFont = klangfont::filmLabelFont(
        klangtheme::film::typography::panelTitleScale, true,
        klangtheme::film::typography::trackingTitle);
    const juce::String title =
        klangtheme::film::modelField::title(
            juce::String(modelcatalog::at(model).name),
            family == OscFamily::Braids)
            .toUpperCase();
    juce::GlyphArrangement titleGlyphs;
    titleGlyphs.addLineOfText(titleFont, title, 0.0f, 0.0f);
    const auto titleInk = titleGlyphs.getBoundingBox(
        0, titleGlyphs.getNumGlyphs(), true);
    const float textX =
        (float) field.getRight()
        - (float) klangtheme::film::listLayout::titleTextInset
        - titleInk.getWidth();

    filmModelList->setBounds(content.getLocalBounds());
    filmModelList->showList(field, textX, std::move(entries), model);
}

void MacroSixEditor::syncScopePathButtons()
{
    const int mode = polyui::scopeModeFor(processor);
    scopePreButton.setToggleState(mode == 0, juce::dontSendNotification);
    scopePostButton.setToggleState(mode == 1, juce::dontSendNotification);
    scopeLfoButton.setToggleState(mode == 2, juce::dontSendNotification);
}

void MacroSixEditor::layoutMacroOscBody(juce::Rectangle<int> frame)
{
    const int x = frame.getX();
    const int w = frame.getWidth();
    const int top = frame.getY();
    // The custom node fills the section below the title band; its bottom is
    // the frame bottom, so the tuning row stays anchored to the frame edge.
    const int bottom = frame.getY() + frame.getHeight();

    int y = top;

    {
        // --- Film OSC body (prototype layout at native 1388 x 748) ---
        // Panel padding 16 px on all sides; header row (family dropdown
        // left, model dropdown right) at section top + 14, description
        // 6 px below it, macro rows, noise pair, hairline divider and the
        // TUNING row anchored to the bottom padding.
        const int sectionTop =
            macroOscSection != nullptr
                ? macroOscSection->getFrameBounds().getY()
                : top - designtokens::contentTop;
        const int headerY = sectionTop + 16;

        if (modelChoice != nullptr)
            modelChoice->setBounds(x + w - 148, headerY, 160, 20);

        prevModelButton.setVisible(false);
        nextModelButton.setVisible(false);
        noiseTitleSwitch.setVisible(false);
        noiseOscDescription.setVisible(false);
        oscTrimSlider->setVisible(false);
        noiseTiltKnob->setVisible(false);
        noiseTiltCaption.setVisible(false);
        noiseTiltValue.setVisible(false);

        // Description without the origin suffix ("- MI" etc. lives only in
        // the model dropdown list).
        {
            auto text = modelDescriptionLabel.getText().trimEnd();
            const int dash = text.lastIndexOf(" - ");

            if (dash > 0)
            {
                const auto suffix = text.substring(dash + 3);

                if (! suffix.contains(".") && suffix.length() <= 16
                    && text[dash - 1] == '.')
                    text = text.substring(0, dash).trimEnd();
            }

            if (text.endsWith("."))
                text = text.dropLastCharacters(1);

            const auto filmDescFont = klangfont::filmLabelFont(
                klangtheme::film::typography::descriptionScale, false,
                klangtheme::film::typography::trackingValue);
            modelDescriptionLabel.setFont(filmDescFont);
            modelDescriptionLabel.setText(
                polyui::preventWidowLine(text, filmDescFont, (float) w),
                juce::dontSendNotification);
        }
        modelDescriptionLabel.setColour(
            juce::Label::textColourId,
            klangtheme::film::colour::textLabel);
        // NOTE: no x-5 offset here – this label has an explicit zero border,
        // so its glyphs already start at the content edge (unlike the
        // section row labels below).
        modelDescriptionLabel.setBounds(x, headerY + 26, w, 34);

        const bool plaits = macroFamily == (int) OscFamily::Plaits;
        const int model = currentModelIndex();
        const bool auxRow = plaits
                            && modelcatalog::hasAuxOscillator(model);
        const int macroSlotCount = plaits ? 3 : 2;
        const int rowCount = macroSlotCount + (auxRow ? 1 : 0);

        // Bottom-up anchors (prototype zone order). The body node's JSON
        // height (404) still reflects the taller V05 section, so anchor to
        // the actual section frame bottom instead.
        constexpr int pad = 16;
        constexpr int knobRowH = 71;
        constexpr int tuningHeaderH = 17;
        const int sectionBottom =
            macroOscSection != nullptr
                ? macroOscSection->getFrameBounds().getBottom()
                : bottom;
        const int tuningRowY = sectionBottom - pad - knobRowH;
        const int tuningHeaderY = tuningRowY - 8 - tuningHeaderH;
        const int dividerY = tuningHeaderY - 6 - 1;
        // Title row (noise colour / filter shape choices) plus slider row.
        constexpr int noiseTitleRowH = 24;
        constexpr int noiseSliderRowH = 23;
        const int noiseRowH = noiseTitleRowH + noiseSliderRowH;
        const int noiseRowY = dividerY - 8 - noiseRowH;
        const int rowsBottom = noiseRowY - 8;
        const int rowsTop = headerY + 26 + 34 + 10;

        const int rowGap = plaits ? 6 : 8;
        const int zoneH = juce::jmax(0, rowsBottom - rowsTop);
        const int rowH = rowCount > 0
                             ? juce::jlimit(
                                   30, 40,
                                   (zoneH - (rowCount - 1) * rowGap) / rowCount)
                             : 40;

        const auto rowFont = klangfont::filmLabelMediumFont(
            klangtheme::film::typography::labelScale,
            klangtheme::film::typography::trackingLabel);

        int rowY = rowsTop;

        for (int slot = 0; slot < macroSlotCount; ++slot)
        {
            auto* knob = macroKnobForSlot(slot);
            auto& title = macroSlotTitle[(size_t) slot];

            macroSlotDescription[(size_t) slot].setVisible(false);

            if (knob == nullptr)
                continue;

            title.setText(macroSlotDescription[(size_t) slot]
                              .getText()
                              .toUpperCase()
                              .trim(),
                          juce::dontSendNotification);
            title.setFont(rowFont);
            title.setColour(juce::Label::textColourId,
                            klangtheme::film::colour::textLabel);
            title.setBounds(x - 5, rowY, w, 17);
            title.setVisible(true);

            knob->setVisible(true);
            // Prototype: the track is inset by the thumb radius (JUCE
            // slider layout); full-width tracks are a V05-only look.
            knob->setFullWidthTrack(false);
            knob->setBounds(x, rowY + 17, w, juce::jmax(8, rowH - 17));
            rowY += rowH + rowGap;
        }

        if (auxRow && auxOscKnob != nullptr)
        {
            // The row title names what this model's aux slider actually
            // does (catalog aux description), not a generic label.
            const char* auxText = modelcatalog::auxOscDescription(model);
            noiseOscDescription.setText(
                auxText != nullptr
                    ? juce::String(auxText).toUpperCase()
                    : juce::String("AUX OSCILLATOR"),
                juce::dontSendNotification);
            noiseOscDescription.setFont(
                klangfont::filmLabelMediumFont(
                    klangtheme::film::typography::labelScale,
                    klangtheme::film::typography::trackingValue));
            noiseOscDescription.setColour(
                juce::Label::textColourId,
                klangtheme::film::colour::textLabel);
            noiseOscDescription.setJustificationType(
                juce::Justification::centredLeft);
            noiseOscDescription.setBounds(x - 5, rowY, w, 17);
            noiseOscDescription.setVisible(true);

            auxOscKnob->setVisible(true);
            auxOscKnob->setFullWidthTrack(false);
            auxOscKnob->setBounds(x, rowY + 17, w, juce::jmax(8, rowH - 17));
            rowY += rowH + rowGap;
        }
        else if (auxOscKnob != nullptr)
        {
            auxOscKnob->setVisible(false);
        }

        // Noise pair: the title row holds the noise colour (left) and
        // filter-shape (right) choices in place of the former captions;
        // the two half-width sliders sit directly below them. The caption
        // labels only overlay the choices while a slider is dragged.
        const int noiseHalfW = (w - 8) / 2;

        // Both fields carry the 12 px left arrow room inside their bounds
        // (standard filmLeftBleed default in MacroSixChoice): the text stays flush with
        // the former captions at x - 5 while the left hover triangle gets
        // room inside the field instead of being clipped at its edge. The
        // extra width keeps the text area (minus both arrow rooms) at
        // least the half width, so "BROWN NOISE" is not squeezed.
        if (noiseColorChoice != nullptr)
        {
            noiseColorChoice->setVisible(true);
            noiseColorChoice->setBounds(x - 5 - 12, noiseRowY,
                                        noiseHalfW + 24, noiseTitleRowH);
        }

        if (noiseFilterModeChoice != nullptr)
        {
            noiseFilterModeChoice->setVisible(true);
            noiseFilterModeChoice->setBounds(x + noiseHalfW + 8 - 5 - 12,
                                             noiseRowY, noiseHalfW + 24,
                                             noiseTitleRowH);
        }

        if (noiseKnob != nullptr)
        {
            noiseKnob->setVisible(true);
            noiseKnob->setFullWidthTrack(false);
            noiseKnob->setBounds(x, noiseRowY + noiseTitleRowH, noiseHalfW,
                                 noiseSliderRowH);
        }

        if (noiseTiltSlider != nullptr)
        {
            noiseTiltSlider->setVisible(true);
            noiseTiltSlider->setFullWidthTrack(false);
            noiseTiltSlider->setBounds(x + noiseHalfW + 8,
                                       noiseRowY + noiseTitleRowH, noiseHalfW,
                                       noiseSliderRowH);
        }

        // The drag overlays use the dropdowns' own font (semi-bold, value
        // tracking) so the title part aligns exactly over the dropdown text
        // and the value can sit right behind it.
        const auto noiseLabelFont = klangfont::filmLabelFont(
            klangtheme::film::typography::minTextScale, true,
            klangtheme::film::typography::trackingValue);

        for (auto* noiseLabel : { &filmNoiseLevelLabel,
                                  &filmNoiseFilterLabel })
        {
            noiseLabel->setFont(noiseLabelFont);
            noiseLabel->setColour(juce::Label::textColourId,
                                  klangtheme::film::colour::textLabel);
            noiseLabel->setVisible(
                (bool) noiseLabel->getProperties().getWithDefault(
                    "filmSliderValueActive", false));
        }

        // Drag overlays start flush with the dropdown text (x - 5) and stay
        // inside their half, like the macro titles: value inline behind the
        // dropdown text when it fits in the half, otherwise the centred
        // value replaces the dropdown. The dropdown stays hidden for the
        // whole drag (drag handler, and a resize during the drag keeps it
        // hidden here) so its text cannot double with the overlay. The
        // overlay sits 2 px lower than the field top so the bottom edge of
        // its glyphs lands on the dropdown text baseline (the label's
        // centred text otherwise sits slightly above it).
        filmNoiseLevelLabel.setBounds(x - 5, noiseRowY + 2, noiseHalfW,
                                      noiseTitleRowH);
        filmNoiseFilterLabel.setBounds(x + noiseHalfW + 8 - 5, noiseRowY + 2,
                                       noiseHalfW, noiseTitleRowH);

        if (noiseColorChoice != nullptr && filmNoiseLevelLabel.isVisible())
            noiseColorChoice->setVisible(false);

        if (noiseFilterModeChoice != nullptr && filmNoiseFilterLabel.isVisible())
            noiseFilterModeChoice->setVisible(false);

        filmDivider.setBounds(x, dividerY, w, 1);
        filmDivider.setVisible(true);

        macroTuningLabel.setText("TUNING", juce::dontSendNotification);
        macroTuningLabel.setFont(rowFont);
        macroTuningLabel.setColour(juce::Label::textColourId,
                                   klangtheme::film::colour::textLabel);
        macroTuningLabel.setBounds(x - 5, tuningHeaderY, w, tuningHeaderH);
        macroTuningLabel.setVisible(true);

        // Tuning row: COARSE / FINE / BEND, centre values only while away
        // from their neutral 0; TRIM has no centre readout.
        const int colW = w / 4;

        if (tuningKnob != nullptr)
        {
            tuningKnob->setCentreValueWhenNonZero(true);
            tuningKnob->setVisible(true);
            tuningKnob->setBounds(x, tuningRowY, colW, knobRowH);
        }

        if (fineTuningKnob != nullptr)
        {
            fineTuningKnob->setCentreValueWhenNonZero(true);
            fineTuningKnob->setVisible(true);
            fineTuningKnob->setBounds(x + colW, tuningRowY, colW, knobRowH);
        }

        if (bendRangeKnob != nullptr)
        {
            bendRangeKnob->setCentreValueWhenNonZero(true);
            bendRangeKnob->setTitleText("BEND");
            bendRangeKnob->setVisible(true);
            bendRangeKnob->setBounds(x + 2 * colW, tuningRowY, colW, knobRowH);
        }

        if (filmTrimKnob != nullptr)
        {
            filmTrimKnob->setVisible(true);
            filmTrimKnob->setBounds(x + 3 * colW, tuningRowY, colW, knobRowH);
        }

        return;
    }
}

bool MacroSixEditor::slotIsMultiDestination(int slot) const
{
    if (slot < 0 || slot >= kModSlotCount)
        return false;

    const auto prefix = juce::String("mod") + juce::String(slot + 1);

    if (const auto* raw =
            processor.apvts.getRawParameterValue(prefix + "Dest"))
        return modDestIdForChoice((int) raw->load())
               == MacroSixAudioProcessor::kMultiDestId;

    return false;
}

juce::String MacroSixEditor::multiSourceName(int slot) const
{
    const auto prefix = juce::String("mod") + juce::String(slot + 1);

    if (auto* param = dynamic_cast<juce::AudioParameterChoice*>(
            processor.apvts.getParameter(prefix + "Source")))
    {
        const auto names = param->getAllValueStrings();
        const int index = param->getIndex();

        if (index >= 0 && index < names.size())
        {
            const auto full = names[index];
            return full.contains("/")
                       ? full.fromFirstOccurrenceOf("/", false, false)
                       : full;
        }
    }

    return "NONE";
}

void MacroSixEditor::startMultiEdit(int slot)
{
    if (slot < 0 || slot >= kModSlotCount || ! slotIsMultiDestination(slot))
        return;

    multiEditSlot = slot;
    updateModAmountPreview();
    // Entering edit on this row clears its Show state; the Show button is
    // disabled while that row is being edited.
    multiShowState[(size_t) slot] = false;
    updateMultiEditBounds();
    updateMultiRowButtons();

    if (multiEditSurface != nullptr)
        multiEditSurface->repaint();

    if (multiEditBar != nullptr)
    {
        multiEditBar->setVisible(true);
        multiEditBar->repaint();
    }

    bringMultiEditToFront();
    tickMultiLive();
}

void MacroSixEditor::updateMultiRowButtons()
{
    for (int i = 0; i < kModSlotCount; ++i)
    {
        const bool editing = multiEditSlot == i;
        const bool showActive =
            multiShowState[(size_t) i] && ! editing;

        if (modMultiEditButton[(size_t) i] != nullptr)
            modMultiEditButton[(size_t) i]->setToggleState(
                editing, juce::dontSendNotification);

        if (modMultiShowButton[(size_t) i] != nullptr)
        {
            modMultiShowButton[(size_t) i]->setToggleState(
                showActive, juce::dontSendNotification);
            modMultiShowButton[(size_t) i]->setEnabled(! editing);
        }
    }
}

void MacroSixEditor::stopMultiEdit()
{
    if (multiEditSlot < 0)
        return;

    multiEditSlot = -1;
    updateModAmountPreview();

    if (multiEditBar != nullptr)
        multiEditBar->setVisible(false);

    updateMultiRowButtons();

    if (multiEditSurface != nullptr)
        multiEditSurface->repaint();

    tickMultiLive();
}

void MacroSixEditor::bringMultiEditToFront()
{
    if (multiEditSlot < 0)
        return;

    if (multiEditSurface != nullptr && multiEditSurface->isVisible())
        multiEditSurface->toFront(false);

    if (multiEditBar != nullptr && multiEditBar->isVisible())
        multiEditBar->toFront(false);
}

void MacroSixEditor::refreshMultiEditUI()
{
    if (multiEditSlot < 0)
        return;

    if (! slotIsMultiDestination(multiEditSlot))
    {
        stopMultiEdit();
        return;
    }

    multiEditRevision = processor.getMultiRevision();

    if (multiEditSurface != nullptr)
        multiEditSurface->repaint();

    if (multiEditBar != nullptr)
        multiEditBar->repaint();

    bringMultiEditToFront();
}

void MacroSixEditor::updateMultiEditBounds()
{
    if (multiEditSurface != nullptr)
        multiEditSurface->setBounds(getLocalBounds());

    if (multiEditBar != nullptr)
        multiEditBar->setBounds(getLocalArea(
            &content, juce::Rectangle<int>(0, 723, 1388, 25)));
}

juce::Rectangle<int> MacroSixEditor::sectionBoundsForControl(
    const juce::Component* control) const
{
    if (control == nullptr)
        return {};

    if (content.isParentOf(control))
    {
        const auto centre = content.getLocalPoint(
            control, control->getLocalBounds().getCentre());
        const std::unique_ptr<UiSectionBuilder>* sections[] = {
            &voicesSection, &filterSection, &filterEnvSection, &auxEnvSection,
            &ampEnvSection, &ampSection, &lfoSection, &lfo2Section,
            &lfo3Section, &macroOscSection, &modMatrixSection, &scopeSection,
            &filterModsSection };

        for (auto* section : sections)
        {
            if (section == nullptr || *section == nullptr
                || ! (*section)->isVisible())
                continue;

            const auto frame = (*section)->getFrameBounds();

            if (! frame.isEmpty() && frame.contains(centre))
                return getLocalArea(&content, frame);
        }

        return getLocalArea(&content, content.getLocalBounds());
    }

    if (masterFxOverlay != nullptr
        && masterFxOverlay->isVisible()
        && masterFxOverlay->isParentOf(control))
        return getLocalArea(masterFxOverlay.get(),
                            masterFxOverlay->getLocalBounds());

    return getLocalBounds();
}

void MacroSixEditor::layoutModMatrixSection(juce::Rectangle<int> frame,
                                            const UiNodeSpec& node)
{
    const int x = frame.getX();
    const int y = frame.getY();
    const bool curvesPage = modShowInputCurves;

    auto headerText = [&node](int index, const juce::String& fallback)
    {
        return index < node.labels.size() ? node.labels[index] : fallback;
    };

    modSourceHeader.setText(headerText(0, "SOURCE"), juce::dontSendNotification);
    modDestHeader.setText(headerText(1, "DEST"), juce::dontSendNotification);
    modAmountHeader.setText(headerText(2, "AMOUNT"), juce::dontSendNotification);
    modSourceHeader.setVisible(! curvesPage);
    modDestHeader.setVisible(! curvesPage);
    modAmountHeader.setVisible(! curvesPage);
    modSeparator.setVisible(! curvesPage);

    const int contentW = frame.getWidth();
    const int arrowRoom = klangtheme::film::listLayout::valueArrowRoom;
    const int destX = x + 82; // DEST starts here: source/dest text budgets equal (48 px each)

    // Film follows the prototype: 4 x 16 bar switch, flat value dropdowns
    // (text on the column edge, combo bounds widened left for the flanking
    // back arrow) and a full-width bipolar amount slider in the same 82 px
    // right-hand column that holds EDIT (36 px) + SHOW (42 px) on Multi
    // rows. The narrower buttons (SHOW text is ~34 px at 14 px Medium)
    // free 10 px of the old 92 px column for the destination dropdown.
    const int editBtnW = 36;
    const int showBtnW = 42;
    const int btnGap = 4;
    const int amountW = editBtnW + btnGap + showBtnW;
    const int amountX = x + contentW - amountW;
    const int sourceX = x + klangtheme::film::layout::panelPadding;
    const int headerY = y + klangtheme::film::layout::panelPadding
                        + klangtheme::film::layout::sectionHeaderHeight
                        + klangtheme::film::layout::blockGap; // 46
    const int rowOffset = 25;
    // 6 slots per page: first row at y+71, pitch 34 (28 px control height
    // + 6 px gap), last row ends at y+269 of the 282 px section.
    const int rowGap = 34;

    // The default Label border shifts text right by 5 px; move the header
    // boxes left by that amount so headers align with the column text.
    constexpr int labelInset = 5;
    modSourceHeader.setBounds(sourceX - labelInset, headerY, 60, 14);
    modDestHeader.setBounds(destX - labelInset, headerY, 60, 14);
    modAmountHeader.setJustificationType(
        juce::Justification::centredLeft);
    modAmountHeader.setBounds(amountX - labelInset, headerY, 70, 14);

    const int totalPages =
        (kModSlotCount + kModPageSize - 1) / kModPageSize;
    int pageCount = (modVisibleSlots + kModPageSize - 1) / kModPageSize;

    // A full page already makes the next page available, even before its
    // first slot exists, so the index appears as soon as page 1 is full.
    if (modVisibleSlots < kModSlotCount
        && modVisibleSlots % kModPageSize == 0)
        ++pageCount;

    pageCount = juce::jlimit(1, totalPages, pageCount);
    modPage = juce::jlimit(0, pageCount - 1, modPage);
    const int firstSlot = modPage * kModPageSize;
    const int pageSlots = juce::jlimit(0, kModPageSize,
                                       modVisibleSlots - firstSlot);

    for (int i = 0; i < kModSlotCount; ++i)
    {
        const bool onPage = ! curvesPage && i >= firstSlot
                            && i < firstSlot + pageSlots;

        auto& src = modSourceBox[(size_t) i];
        auto& dst = modDestBox[(size_t) i];
        auto& amt = modAmountSlider[(size_t) i];
        auto& value = modAmountValue[(size_t) i];
        auto& slotSwitch = modSlotSwitch[(size_t) i];
        auto* editButton = modMultiEditButton[(size_t) i].get();
        auto* showButton = modMultiShowButton[(size_t) i].get();
        const bool multiRow =
            onPage && ! curvesPage && slotIsMultiDestination(i);

        src.setVisible(onPage);
        dst.setVisible(onPage);
        amt.setVisible(onPage && ! multiRow);
        value.setVisible(false);
        slotSwitch.setVisible(onPage);
        if (editButton != nullptr)
            editButton->setVisible(multiRow);
        if (showButton != nullptr)
            showButton->setVisible(multiRow);

        if (! onPage)
            continue;

        const int row = i - firstSlot;
        const int rowY = headerY + rowOffset + row * rowGap;

        // The source dropdown's left arrow sits beyond the slot's on/off
        // bar (extra room to the left), while its text stays on the
        // source column edge.
        const int sourceArrowShift = klangtheme::film::space::md;
        slotSwitch.setBounds(x, rowY + 6, klangtheme::film::space::xxs,
                             klangtheme::film::space::md);

        src.getProperties().set("filmTextLeftInset",
                                arrowRoom + sourceArrowShift);
        src.getProperties().set("filmLeftArrowShift", sourceArrowShift);
        dst.getProperties().set("filmTextLeftInset", arrowRoom);
        dst.getProperties().remove("filmLeftArrowShift");
        // Film mod-matrix source/destination names read uppercase.
        src.getProperties().set("filmValueUpperCase", true);
        dst.getProperties().set("filmValueUpperCase", true);
        // Short slot names are sized to fit at full width; never
        // horizontally condense the already-small 14 px lettering.
        src.getProperties().set("filmValueNoCondense", true);
        dst.getProperties().set("filmValueNoCondense", true);
        // Ellipsised slot names end in a small (0.62x squeezed) three-dot
        // suffix instead of the full-width shaped-text ellipsis.
        src.getProperties().set("filmValueSmallEllipsis", true);
        dst.getProperties().set("filmValueSmallEllipsis", true);
        const int srcLeft = sourceX - arrowRoom - sourceArrowShift;
        const int dstLeft = destX - arrowRoom;
        // Shared arrow corridor: the source combo extends 6 px into the
        // destination combo's left arrow room. Only one dropdown shows its
        // flanking arrows at a time, so the middle gap does not need
        // reserving room for two arrows. With destX at +82 the source and
        // destination text budgets come out equal (48 px each): source
        // combo 88 px wide (28 left inset + 12 right room), destination
        // combo 72 px (12 + 12), leaving an 18 px corridor between texts.
        const int corridorShare = 6;
        src.setBounds(srcLeft, rowY, dstLeft - srcLeft + corridorShare, klangtheme::film::layout::controlHeight);
        // Multi rows and normal rows share the right-hand action column: the
        // destination ends 4 px before it (where EDIT/SHOW start on Multi
        // rows) and the Amount slider spans its full width on normal rows.
        const int dstRight = amountX - btnGap;
        dst.setBounds(dstLeft, rowY, dstRight - dstLeft,
                      klangtheme::film::layout::controlHeight);

        if (amt.getSliderStyle() != juce::Slider::LinearHorizontal)
        {
            amt.setSliderStyle(juce::Slider::LinearHorizontal);
            amt.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
        }

        amt.getProperties().set("polyFullTrack", true);
        amt.setBounds(amountX, rowY, amountW, klangtheme::film::layout::controlHeight);
        if (multiRow && editButton != nullptr && showButton != nullptr)
        {
            const int btnX = amountX;
            const int btnH = klangtheme::film::layout::buttonHeight;
            const int btnY = rowY + (klangtheme::film::layout::controlHeight
                                     - btnH) / 2;
            editButton->setBounds(btnX, btnY, editBtnW, btnH);
            showButton->setBounds(btnX + editBtnW + btnGap, btnY, showBtnW, btnH);
        }
        // Value readout centred under the horizontal slider (hidden until
        // the slider is adjusted, see onDragStart/onValueChange).
        value.setFont(klangfont::filmNumeralFont(
            klangtheme::film::typography::valueScale, false));
        value.setBounds(amountX + amountW / 2 - 24,
                        rowY + klangtheme::film::layout::controlHeight, 48, klangtheme::film::space::md);

        updateModSlotVisuals(i);
    }

    // Only the last page can offer another row, and only while it has space.
    const bool canAdd = ! curvesPage && modVisibleSlots < kModSlotCount
                        && pageSlots < kModPageSize;
    modAddButton.setVisible(canAdd);

    if (canAdd)
    {
        const int addCentreY =
            headerY + rowOffset + 14 + pageSlots * rowGap;
        modAddButton.setBounds(x, addCentreY - klangtheme::film::space::md, contentW, klangtheme::film::space::xxl);
    }

    // Film: the title is always the page dropdown now: MOD MATRIX (becomes
    // MOD MATRIX 1 / MOD MATRIX 2 once a second page exists), followed by
    // INPUT CURVES. The static section title stays hidden behind it.
    const bool showPages = pageCount > 1;
    modPageSwitch.setVisible(false);
    modMatrixTitleSwitch.setVisible(true);
    modPageCount = pageCount;

    if (modMatrixTitleSwitch.isVisible())
    {
        std::vector<juce::String> wanted;
        wanted.push_back(showPages ? "MOD MATRIX 1" : "MOD MATRIX");
        if (showPages)
            wanted.push_back("MOD MATRIX 2");
        wanted.push_back("INPUT CURVES");

        if (modMatrixTitleSwitch.currentTitleTexts() != wanted)
        {
            if (showPages)
                modMatrixTitleSwitch.setTitles(wanted[0], wanted[1], wanted[2]);
            else
                modMatrixTitleSwitch.setTitles(wanted[0], wanted[1]);
        }

        modMatrixTitleSwitch.setActiveIndex(curvesPage ? pageCount : modPage);
    }

    if (modMatrixSection != nullptr)
    {
        modMatrixSection->setFilmHideTitle(true);
        modMatrixSection->setTitleLineRightInset(0);

        const auto panel = modMatrixSection->getFrameBounds();
        modMatrixTitleSwitch.setBounds(
            panel.getX(), panel.getY() + klangtheme::film::space::md,
            panel.getWidth() - klangtheme::film::layout::panelPadding,
            klangtheme::film::layout::sectionHeaderHeight);
    }

    layoutInputCurveControls(frame);
}

void MacroSixEditor::showInputCurvesForSnapshot(int source)
{
    modCurveSource =
        juce::jlimit(0, inputcurve::sourceCount - 1, source);
    modShowInputCurves = true;
    resized();
    syncInputCurveControls();
}

void MacroSixEditor::layoutInputCurveControls(juce::Rectangle<int> frame)
{
    const bool show = modShowInputCurves;
    const int x = frame.getX();
    const int y = frame.getY();
    const int width = frame.getWidth();

    inputCurveSourceBox.setVisible(show);
    const int arrowRoom = klangtheme::film::listLayout::valueArrowRoom;
    inputCurveSourceBox.setBounds(x - arrowRoom, y + 44, width + arrowRoom, 20);

    if (inputCurveGraph != nullptr)
    {
        inputCurveGraph->setVisible(show);
        inputCurveGraph->setBounds(x, y + 70, width, 118);
        inputCurveGraph->setSourceIndex(modCurveSource);
    }

    inputCurveReadout.setVisible(show);
    inputCurveReadout.setBounds(x, y + 232, width, 20);

    std::array<MacroSixPushButton*, inputcurve::kShapeCount> cells{
        &curveLinButton, &curveCurveButton, &curveSButton
    };

    for (int i = 0; i < inputcurve::kShapeCount; ++i)
    {
        const int left = x + juce::roundToInt(
                                 (float) width * (float) i
                                 / (float) inputcurve::kShapeCount);
        const int right = x
                          + juce::roundToInt(
                                (float) width * (float)(i + 1)
                                / (float) inputcurve::kShapeCount);
        cells[(size_t) i]->setVisible(show);
        cells[(size_t) i]->setBounds(left, y + 198, right - left, 26);
    }

    if (show)
        syncInputCurveControls();
}

void MacroSixEditor::syncInputCurveControls()
{
    const int source = juce::jlimit(0, inputcurve::sourceCount - 1, modCurveSource);

    int shape = 0;
    float amount = inputcurve::kDefaultAmount;
    float stretch = 0.0f;

    if (const auto* ptr =
            processor.apvts.getRawParameterValue(inputcurve::kShapeParamIds[source]))
        shape = juce::jlimit(0, inputcurve::kShapeCount - 1,
                             juce::roundToInt(ptr->load()));
    if (const auto* ptr =
            processor.apvts.getRawParameterValue(inputcurve::kAmountParamIds[source]))
        amount = ptr->load();
    if (const auto* ptr =
            processor.apvts.getRawParameterValue(inputcurve::kStretchParamIds[source]))
        stretch = ptr->load();

    inputCurveSourceBox.setSelectedId(source + 1, juce::dontSendNotification);

    if (inputCurveGraph != nullptr)
    {
        inputCurveGraph->setSourceIndex(source);
        inputCurveGraph->repaint();
    }

    inputCurveReadout.setCurve(shape, amount, stretch);

    curveLinButton.setToggleState(shape == 0, juce::dontSendNotification);
    curveCurveButton.setToggleState(shape == 1, juce::dontSendNotification);
    curveSButton.setToggleState(shape == 2, juce::dontSendNotification);
}

void MacroSixEditor::setInputCurveShape(int shape)
{
    shape = juce::jlimit(0, inputcurve::kShapeCount - 1, shape);
    const int source = juce::jlimit(0, inputcurve::sourceCount - 1, modCurveSource);

    auto* shapeParam = dynamic_cast<juce::AudioParameterChoice*>(
        processor.apvts.getParameter(inputcurve::kShapeParamIds[source]));
    auto* amountParam = dynamic_cast<juce::RangedAudioParameter*>(
        processor.apvts.getParameter(inputcurve::kAmountParamIds[source]));

    float amount = 0.0f;
    if (const auto* ptr =
            processor.apvts.getRawParameterValue(inputcurve::kAmountParamIds[source]))
        amount = ptr->load();

    if (amountParam != nullptr)
    {
        if (shape == 2)
        {
            // S-curve keeps its signed strength (negative flips it) when
            // switching from CURVE; use the default when it is still neutral.
            const float wanted =
                std::abs(amount) < 0.05f ? inputcurve::kDefaultAmount : amount;
            if (std::abs(amount - wanted) > 0.0005f)
                amountParam->setValueNotifyingHost(
                    amountParam->convertTo0to1(wanted));
        }
        else if (shape == 1 && std::abs(amount) < 0.05f)
        {
            amountParam->setValueNotifyingHost(
                amountParam->convertTo0to1(inputcurve::kDefaultAmount));
        }
    }

    if (shapeParam != nullptr && shapeParam->getIndex() != shape)
        shapeParam->setValueNotifyingHost(
            shapeParam->convertTo0to1((float) shape));

    syncInputCurveControls();
}

void MacroSixEditor::showInputCurveSourceMenu()
{
    if (inputCurveSourceBrowser != nullptr
        && inputCurveSourceBrowser->isVisible())
        return;

    closeBrowserPopups();

    if (inputCurveSourceBrowser == nullptr)
    {
        inputCurveSourceBrowser = std::make_unique<BrowserPopup>();
        inputCurveSourceBrowser->setExplanationTipsEnabled(tooltipsEnabled);
        inputCurveSourceBrowser->onFilmHaloChanged =
            [this](juce::Rectangle<int> r1, juce::Rectangle<int> r2, bool open)
            { onFilmHaloChanged(r1, r2, open); };
        inputCurveSourceBrowser->emptyEntryText = "No options";
        inputCurveSourceBrowser->emptyFolderText = "Empty folder";
        inputCurveSourceBrowser->openFirstFolderIfUnselected = false;
        inputCurveSourceBrowser->onEntryChosen = [this](int id)
        {
            modCurveSource =
                juce::jlimit(0, inputcurve::sourceCount - 1, id);
            inputCurveSourceBox.setSelectedId(modCurveSource + 1,
                                              juce::dontSendNotification);
            syncInputCurveControls();
        };
        addChildComponent(*inputCurveSourceBrowser);
    }

    polyui::BrowserFolderNode tree;

    for (int s : inputcurve::kSourceDisplayOrder)
    {
        polyui::BrowserEntry entry;
        entry.name = juce::String(inputcurve::kSourceNames[s]).toUpperCase();
        entry.id = s;
        tree.entries.push_back(std::move(entry));
    }

    inputCurveSourceBrowser->leftHeaderTitle = "INPUT CURVE";
    inputCurveSourceBrowser->setBounds(overlayAreaBounds());
    inputCurveSourceBrowser->setMinimumPanelWidth(0);
    inputCurveSourceBrowser->explanationSectionWidth =
        explanationSectionWidthFor(&inputCurveSourceBox);
    const int textInset = (int) inputCurveSourceBox.getProperties().getWithDefault(
        "filmTextLeftInset", 0);
    inputCurveSourceBrowser->open(
        std::move(tree), modCurveSource,
        getLocalArea(&inputCurveSourceBox, inputCurveSourceBox.getLocalBounds()),
        filmTextLeftX(inputCurveSourceBox, textInset));
    inputCurveSourceBrowser->toFront(true);
}

void MacroSixEditor::updateModSlotVisuals(int index)
{
    if (index < 0 || index >= kModSlotCount)
        return;

    const bool on = modSlotSwitch[(size_t) index].getToggleState();
    const auto prefix = juce::String("mod") + juce::String(index + 1);
    const auto* destRaw =
        processor.apvts.getRawParameterValue(prefix + "Dest");
    const bool destNone =
        destRaw == nullptr
        || modDestIdForChoice((int) destRaw->load()) == 0;
    const bool amountOff = ! on || destNone;
    const float dim = 0.35f;
    const float slotAlpha = on ? 1.0f : dim;
    const float amountAlpha = amountOff ? dim : 1.0f;

    modSourceBox[(size_t) index].setAlpha(slotAlpha);
    modDestBox[(size_t) index].setAlpha(slotAlpha);
    modAmountSlider[(size_t) index].setAlpha(amountAlpha);
    modAmountValue[(size_t) index].setAlpha(amountAlpha);

    modSourceBox[(size_t) index].setEnabled(on);
    modDestBox[(size_t) index].setEnabled(on);
    modAmountSlider[(size_t) index].setEnabled(! amountOff);

    if (index == modAmountPreviewSlot)
        updateModAmountPreview();
}

void MacroSixEditor::syncModMatrixSlots()
{
    const bool hasSlotCount =
        processor.apvts.state.hasProperty("modSlotCount");
    int count = juce::jlimit(
        1, kModSlotCount,
        (int) processor.apvts.state.getProperty("modSlotCount", 1));

    // Presets saved before the counter existed still expose every row that is
    // already in use. States with an explicit counter only show added slots.
    for (int i = 0; ! hasSlotCount && i < kModSlotCount; ++i)
    {
        const auto prefix = juce::String("mod") + juce::String(i + 1);
        const auto* source =
            processor.apvts.getRawParameterValue(prefix + "Source");
        const auto* dest =
            processor.apvts.getRawParameterValue(prefix + "Dest");
        const auto* amount =
            processor.apvts.getRawParameterValue(prefix + "Amount");

        if (source == nullptr || dest == nullptr || amount == nullptr)
            continue;

        // Source defaults to MODW now, so only an actual destination or
        // amount marks a row as in use.
        if ((int) dest->load() > 0 || std::abs(amount->load()) > 0.0001f)
            count = juce::jmax(count, i + 1);
    }

    if (count != modVisibleSlots)
    {
        modVisibleSlots = count;
        resized();
    }

    bool multiRowsChanged = false;

    for (int i = 0; i < kModSlotCount; ++i)
    {
        const bool now = slotIsMultiDestination(i);

        if (now != modMultiRowState[(size_t) i])
        {
            modMultiRowState[(size_t) i] = now;
            multiRowsChanged = true;
        }
    }

    for (int i = 0; i < kModSlotCount; ++i)
        updateModSlotVisuals(i);

    if (multiRowsChanged)
        resized();

    if (multiEditSlot >= 0 && ! slotIsMultiDestination(multiEditSlot))
        stopMultiEdit();
}

MacroSixEditor::ModSlotSnapshot MacroSixEditor::readModSlot(int slot) const
{
    ModSlotSnapshot snapshot;

    if (slot < 0 || slot >= kModSlotCount)
        return snapshot;

    const auto prefix = juce::String("mod") + juce::String(slot + 1);

    if (const auto* source = dynamic_cast<const juce::AudioParameterChoice*>(
            processor.apvts.getParameter(prefix + "Source")))
        snapshot.sourceIndex = source->getIndex();

    if (const auto* dest = dynamic_cast<const juce::AudioParameterChoice*>(
            processor.apvts.getParameter(prefix + "Dest")))
        snapshot.destIndex = dest->getIndex();

    if (const auto* amount = processor.apvts.getParameter(prefix + "Amount"))
        snapshot.amountNorm = amount->getValue();

    if (const auto* enabled = dynamic_cast<const juce::AudioParameterBool*>(
            processor.apvts.getParameter(prefix + "Enabled")))
        snapshot.enabled = enabled->get();

    processor.getMultiSlot(slot, snapshot.multi);
    return snapshot;
}

MacroSixEditor::ModSlotSnapshot MacroSixEditor::defaultModSlot() const
{
    ModSlotSnapshot snapshot;
    const auto prefix = juce::String("mod1");

    if (const auto* source = dynamic_cast<const juce::AudioParameterChoice*>(
            processor.apvts.getParameter(prefix + "Source")))
    {
        const auto names = source->getAllValueStrings();
        const int modw = names.indexOf("Ctrl/MODW");
        snapshot.sourceIndex =
            modw >= 0 ? modw
                      : juce::jlimit(0, juce::jmax(0, names.size() - 1),
                                     source->getIndex());
    }

    // Fresh rows open as Multi rows, like the Add row / new page rows.
    snapshot.destIndex =
        modDestChoiceIndexForId(MacroSixAudioProcessor::kMultiDestId);

    if (const auto* amount = processor.apvts.getParameter(prefix + "Amount"))
        snapshot.amountNorm =
            amount->getNormalisableRange().convertTo0to1(0.0f);

    // Enabled parameters default to on (existing presets omit the value).
    snapshot.enabled = true;
    return snapshot;
}

void MacroSixEditor::writeModSlot(int slot, const ModSlotSnapshot& snapshot)
{
    if (slot < 0 || slot >= kModSlotCount)
        return;

    const auto prefix = juce::String("mod") + juce::String(slot + 1);

    if (auto* source = dynamic_cast<juce::AudioParameterChoice*>(
            processor.apvts.getParameter(prefix + "Source")))
        source->setValueNotifyingHost(source->convertTo0to1(
            (float) juce::jlimit(0, juce::jmax(0, source->choices.size() - 1),
                                 snapshot.sourceIndex)));

    if (auto* dest = dynamic_cast<juce::AudioParameterChoice*>(
            processor.apvts.getParameter(prefix + "Dest")))
        dest->setValueNotifyingHost(dest->convertTo0to1(
            (float) juce::jlimit(0, juce::jmax(0, dest->choices.size() - 1),
                                 snapshot.destIndex)));

    if (auto* amount = processor.apvts.getParameter(prefix + "Amount"))
        amount->setValueNotifyingHost(
            juce::jlimit(0.0f, 1.0f, snapshot.amountNorm));

    if (auto* enabled = dynamic_cast<juce::AudioParameterBool*>(
            processor.apvts.getParameter(prefix + "Enabled")))
        enabled->setValueNotifyingHost(snapshot.enabled ? 1.0f : 0.0f);

    processor.setMultiSlot(slot, snapshot.multi);
    refreshModSlotControls(slot);
}

void MacroSixEditor::refreshModSlotControls(int slot)
{
    if (slot < 0 || slot >= kModSlotCount)
        return;

    const auto prefix = juce::String("mod") + juce::String(slot + 1);

    if (const auto* source = dynamic_cast<const juce::AudioParameterChoice*>(
            processor.apvts.getParameter(prefix + "Source")))
        modSourceBox[(size_t) slot].setSelectedId(source->getIndex() + 1,
                                                   juce::dontSendNotification);

    if (const auto* dest = dynamic_cast<const juce::AudioParameterChoice*>(
            processor.apvts.getParameter(prefix + "Dest")))
        modDestBox[(size_t) slot].setSelectedId(dest->getIndex() + 1,
                                                 juce::dontSendNotification);

    if (const auto* amount = processor.apvts.getParameter(prefix + "Amount"))
    {
        auto& slider = modAmountSlider[(size_t) slot];
        slider.setValue(amount->convertFrom0to1(amount->getValue()),
                        juce::dontSendNotification);
        modAmountValue[(size_t) slot].setText(
            slider.getTextFromValue(slider.getValue()),
            juce::dontSendNotification);
    }

    if (const auto* enabled = dynamic_cast<const juce::AudioParameterBool*>(
            processor.apvts.getParameter(prefix + "Enabled")))
        modSlotSwitch[(size_t) slot].setToggleState(
            enabled->get(), juce::dontSendNotification);

    updateModSlotVisuals(slot);
}

void MacroSixEditor::copyModSlot(int slot)
{
    if (slot < 0 || slot >= kModSlotCount)
        return;

    modSlotClipboard = readModSlot(slot);
    modSlotClipboardValid = true;
}

void MacroSixEditor::pasteModSlot(int slot)
{
    if (! modSlotClipboardValid || slot < 0 || slot >= kModSlotCount
        || slot >= modVisibleSlots)
        return;

    writeModSlot(slot, modSlotClipboard);

    if (! slotIsMultiDestination(slot))
    {
        multiShowState[(size_t) slot] = false;

        if (modMultiShowButton[(size_t) slot] != nullptr)
            modMultiShowButton[(size_t) slot]->setToggleState(
                false, juce::dontSendNotification);
    }

    syncModMatrixSlots();
    updateMultiRowButtons();

    if (multiEditSlot >= 0)
        refreshMultiEditUI();

    resized();
    repaint();
}

void MacroSixEditor::removeModRow(int slot)
{
    if (slot < 0 || slot >= kModSlotCount || slot >= modVisibleSlots)
        return;

    const int count = modVisibleSlots;

    if (multiEditSlot == slot)
        stopMultiEdit();
    else if (multiEditSlot > slot)
        --multiEditSlot;

    if (count <= 1)
    {
        writeModSlot(0, defaultModSlot());
        multiShowState[0] = false;
        modVisibleSlots = 1;
        processor.apvts.state.setProperty("modSlotCount", 1, nullptr);
    }
    else
    {
        std::array<ModSlotSnapshot, kModSlotCount> snaps;

        for (int i = slot + 1; i < count; ++i)
            snaps[(size_t) i] = readModSlot(i);

        for (int i = slot; i + 1 < count; ++i)
            writeModSlot(i, snaps[(size_t)(i + 1)]);

        writeModSlot(count - 1, defaultModSlot());

        for (int i = slot; i + 1 < count; ++i)
            multiShowState[(size_t) i] = multiShowState[(size_t)(i + 1)];

        multiShowState[(size_t)(count - 1)] = false;

        modVisibleSlots = count - 1;
        processor.apvts.state.setProperty("modSlotCount", modVisibleSlots,
                                          nullptr);
    }

    syncModMatrixSlots();
    updateMultiRowButtons();

    if (multiEditSlot >= 0)
        refreshMultiEditUI();

    resized();
    repaint();
}

void MacroSixEditor::moveModRow(int fromSlot, int toSlot)
{
    if (fromSlot < 0 || toSlot < 0 || fromSlot >= kModSlotCount
        || toSlot >= kModSlotCount || fromSlot == toSlot)
        return;

    if (fromSlot >= modVisibleSlots || toSlot >= modVisibleSlots)
        return;

    std::array<ModSlotSnapshot, kModSlotCount> snaps;
    const int lo = juce::jmin(fromSlot, toSlot);
    const int hi = juce::jmax(fromSlot, toSlot);

    for (int i = lo; i <= hi; ++i)
        snaps[(size_t) i] = readModSlot(i);

    if (fromSlot < toSlot)
    {
        for (int i = fromSlot; i < toSlot; ++i)
            writeModSlot(i, snaps[(size_t)(i + 1)]);

        writeModSlot(toSlot, snaps[(size_t) fromSlot]);
    }
    else
    {
        for (int i = fromSlot; i > toSlot; --i)
            writeModSlot(i, snaps[(size_t)(i - 1)]);

        writeModSlot(toSlot, snaps[(size_t) fromSlot]);
    }

    remapModRowStateForMove(fromSlot, toSlot);
    syncModMatrixSlots();
    updateMultiRowButtons();

    if (multiEditSlot >= 0)
        refreshMultiEditUI();

    resized();
    repaint();
}

void MacroSixEditor::remapModRowStateForMove(int fromSlot, int toSlot)
{
    if (fromSlot < 0 || toSlot < 0 || fromSlot >= kModSlotCount
        || toSlot >= kModSlotCount || fromSlot == toSlot)
        return;

    const bool movedShow = multiShowState[(size_t) fromSlot];
    const int editing = multiEditSlot;

    if (fromSlot < toSlot)
    {
        for (int i = fromSlot; i < toSlot; ++i)
            multiShowState[(size_t) i] = multiShowState[(size_t)(i + 1)];

        multiShowState[(size_t) toSlot] = movedShow;

        if (editing == fromSlot)
            multiEditSlot = toSlot;
        else if (editing > fromSlot && editing <= toSlot)
            multiEditSlot = editing - 1;
    }
    else
    {
        for (int i = fromSlot; i > toSlot; --i)
            multiShowState[(size_t) i] = multiShowState[(size_t)(i - 1)];

        multiShowState[(size_t) toSlot] = movedShow;

        if (editing == fromSlot)
            multiEditSlot = toSlot;
        else if (editing >= toSlot && editing < fromSlot)
            multiEditSlot = editing + 1;
    }
}

void MacroSixEditor::showModSlotContextMenu(int slot,
                                            juce::Point<int> screenPosition)
{
    if (slot < 0 || slot >= modVisibleSlots || modShowInputCurves)
        return;

    juce::PopupMenu menu;
    menu.setLookAndFeel(presetContextMenuLookAndFeel());
    menu.addItem(1, "Copy");
    menu.addItem(2, "Paste", modSlotClipboardValid);
    menu.addSeparator();
    menu.addItem(3, "Remove");

    juce::Component::SafePointer<MacroSixEditor> safeThis(this);

    menu.showMenuAsync(
        juce::PopupMenu::Options()
            .withTargetScreenArea(
                juce::Rectangle<int>(screenPosition.x, screenPosition.y, 1, 1))
            .withMinimumWidth(120),
        [safeThis, slot](int result)
        {
            if (safeThis == nullptr)
                return;

            if (result == 1)
                safeThis->copyModSlot(slot);
            else if (result == 2)
                safeThis->pasteModSlot(slot);
            else if (result == 3)
                safeThis->removeModRow(slot);
        });
}

bool MacroSixEditor::beginModSlotDrag(int slot)
{
    if (modShowInputCurves || slot < 0 || slot >= kModSlotCount
        || slot >= modVisibleSlots)
        return false;

    const int firstSlot = modPage * kModPageSize;

    if (slot < firstSlot || slot >= firstSlot + kModPageSize)
        return false;

    modSlotDragIndex = slot;
    return true;
}

void MacroSixEditor::updateModSlotDrag(juce::Point<int> screenPosition)
{
    if (modShowInputCurves || modSlotDragIndex < 0
        || modSlotDragIndex >= modVisibleSlots)
        return;

    const int firstSlot = modPage * kModPageSize;
    const int pageSlots =
        juce::jlimit(0, kModPageSize, modVisibleSlots - firstSlot);

    if (pageSlots <= 0)
        return;

    int target = firstSlot;
    int bestDistance = std::numeric_limits<int>::max();

    for (int r = 0; r < pageSlots; ++r)
    {
        const int slot = firstSlot + r;
        const auto bounds = modSourceBox[(size_t) slot].getScreenBounds();
        const int distance = std::abs(screenPosition.y - bounds.getCentreY());

        if (distance < bestDistance)
        {
            bestDistance = distance;
            target = slot;
        }
    }

    if (target != modSlotDragIndex)
    {
        const int from = modSlotDragIndex;
        modSlotDragIndex = target;
        moveModRow(from, target);
    }
}

void MacroSixEditor::endModSlotDrag()
{
    modSlotDragIndex = -1;
    repaint();
}

void MacroSixEditor::resized()
{
    // Film uses the 1388 x 748 prototype canvas. The content transform scales
    // the design to the window, so a host-fixed window still shows correct
    // proportions.
    applyLfoFilmPresentation();
    constexpr int designW = klangtheme::film::layout::editorWidth;
    constexpr int designH = klangtheme::film::layout::editorHeight;
    content.setBounds(0, 0, designW, designH);

    // Anchor the fixed-size layout at the top left instead of centring it, so
    // shrinking the window never opens a dead band above or below the content.
    // Any spare room stays to the right/bottom.
    const float scale =
        juce::jmin((float)getWidth() / (float)designW,
                   (float)getHeight() / (float)designH);

    content.setTransform(juce::AffineTransform::scale(scale));
    updateMultiEditBounds();

    const auto overlayBounds = overlayAreaBounds();

    if (settingsOverlay != nullptr)
        settingsOverlay->setBounds(overlayBounds);

    if (masterFxOverlay != nullptr)
        masterFxOverlay->setBounds(overlayBounds);

    if (msegEditorOverlay != nullptr)
        msegEditorOverlay->setBounds(overlayBounds);

#if KLANG_CRT_GPU
    if (monitorGLEffect != nullptr)
    {
        const float designScale = juce::jmax(0.01f, scale);
        monitorGLEffect->setFilmDesignSize(
            (float) getWidth() / designScale,
            (float) getHeight() / designScale);
    }
#endif

    if (tutorialOverlay != nullptr)
    {
        if (tutorialDocked)
            updateTutorialDockBounds();
        else
            tutorialOverlay->parentBoundsChanged(getLocalBounds());
    }

    if (tutorialImageViewer != nullptr)
        tutorialImageViewer->setBounds(overlayBounds);

    if (presetDialog != nullptr)
        presetDialog->setBounds(overlayBounds);

    if (presetBrowser != nullptr)
    {
        // Geometry is anchored to the combo and the overlay is full-size, so
        // close instead of rescaling a stale panel.
        if (presetBrowser->isVisible())
            presetBrowser->close();

        presetBrowser->setBounds(overlayBounds);
    }

    if (filterBrowser != nullptr)
    {
        if (filterBrowser->isVisible())
            filterBrowser->close();

        filterBrowser->setBounds(overlayBounds);
    }

    if (modelBrowser != nullptr)
    {
        if (modelBrowser->isVisible())
            modelBrowser->close();

        modelBrowser->setBounds(overlayBounds);
    }

    if (choiceBrowser != nullptr)
    {
        if (choiceBrowser->isVisible())
            choiceBrowser->close();

        choiceBrowser->setBounds(overlayBounds);
    }

    if (seqPatternBrowser != nullptr)
    {
        if (seqPatternBrowser->isVisible())
            seqPatternBrowser->close();

        seqPatternBrowser->setBounds(overlayBounds);
    }

    if (modBrowser != nullptr)
    {
        if (modBrowser->isVisible())
            modBrowser->close();

        modBrowser->setBounds(overlayBounds);
    }

    if (irBrowser != nullptr)
    {
        if (irBrowser->isVisible())
            irBrowser->close();

        irBrowser->setBounds(overlayBounds);
    }

    if (inputCurveSourceBrowser != nullptr)
    {
        if (inputCurveSourceBrowser->isVisible())
            inputCurveSourceBrowser->close();

        inputCurveSourceBrowser->setBounds(overlayBounds);
    }

    if (modelChoice != nullptr)
        modelChoice->setPopupScale(scale);

    if (noiseColorChoice != nullptr)
        noiseColorChoice->setPopupScale(scale);

    if (noiseFilterModeChoice != nullptr)
        noiseFilterModeChoice->setPopupScale(scale);

    const float filmScale = klangtheme::film::layout::titlebarScale;
    const auto filmPx = [filmScale](float value)
    {
        return juce::roundToInt(value * filmScale);
    };

    // Film uses the prototype raster at native size (1388 x 748 canvas,
    // margin 24, columns 260, gap 10, panel top 76).
    const int edgeMargin = klangtheme::film::layout::edgeMargin;
    const int colWidth = klangtheme::film::layout::columnWidth;
    const int colGap = klangtheme::film::layout::columnGap;
    const auto columnX = [edgeMargin, colWidth, colGap](int n)
    {
        return edgeMargin + n * (colWidth + colGap);
    };

    // Header controls share one row: prototype y = 18..46 on the 64 px bar,
    // scaled to 16..41 (25 px) on the 56 px film bar.
    const int headerRowY = filmPx(18);
    const int headerRowH = filmPx(28);

    const int titleWidth = juce::jmax(
        1, juce::roundToInt(juce::GlyphArrangement::getStringWidth(
               titleLabel.getFont(), titleLabel.getText())) + 4);
    // Leave room for the three sine waves right after the logo glyphs
    // (test build: replaces the theme-coloured full stop).
    const float titleFontHeight = titleLabel.getFont().getHeight();
    const int titleWaveHeight = juce::roundToInt(
        titleFontHeight * klangtheme::geometry::headerTitleWaveHeightScale);
    const int titleWaveWidth = juce::roundToInt(
        (float) titleWaveHeight * klangtheme::geometry::headerTitleWaveAspect);
    const int titleWaveGap = juce::roundToInt(
        titleFontHeight * klangtheme::geometry::headerTitleWaveGapScale);
    const int titleWidthWithWaves = titleWidth + titleWaveGap
                                    + titleWaveWidth + 4;
    const int subtitleWidth = juce::jmax(
        1, juce::roundToInt(juce::GlyphArrangement::getStringWidth(
               subtitleLabel.getFont(), subtitleLabel.getText())) + 4);
    // juce::Label insets its text by ~4 px; offset the film bounds so the
    // KLANG glyphs start flush with the section edge below (1 px bearing,
    // like the prototype).
    const int brandX = edgeMargin - 5;
    const int subtitleX = edgeMargin - 5;
    titleLabel.setBounds(brandX, 9, titleWidthWithWaves, 31);
    subtitleLabel.setBounds(subtitleX, filmPx(37), subtitleWidth, filmPx(18));
    const int brandRight = juce::jmax(brandX + titleWidthWithWaves,
                                      subtitleX + subtitleWidth);

    // No caption: the slider sits at the same height as the header buttons.
    masterTitle.setVisible(false);

    // Header geometry shared with the columns below: the master FX chain ends
    // with the LFO column, and the master volume starts with the VOICES column.
    const int lfoColumnX = columnX(3);
    const int voicesColumnX = columnX(4);
    const int sectionWidth = colWidth;

    // The two arrow slots are the audible-visible Preset Previous/Next
    // buttons (framed), left-aligned with column 2; Undo/Redo itself lives
    // on Ctrl+Z / Ctrl+Shift+Z (keyboard only).
    const int historyButtonWidth = filmPx(28);
    const int historyButtonGap = filmPx(2);
    const int historyX = columnX(1);
    undoButton.setVisible(false);
    redoButton.setVisible(false);
    undoButton.setBounds(historyX, headerRowY, historyButtonWidth, headerRowH);
    redoButton.setBounds(historyX + historyButtonWidth + historyButtonGap,
                         headerRowY, historyButtonWidth, headerRowH);

    // No UNDO/REDO captions in Film: these are preset prev/next now.
    undoLabel.setVisible(false);
    redoLabel.setVisible(false);

    const int presetNavWidth = filmPx(28);
    const int presetSaveWidth = filmPx(58);
    const int presetSaveAsWidth = filmPx(76);
    const int presetGap = filmPx(6);
    const int presetNavGap = filmPx(2);

    // Film: two framed Preset Previous/Next buttons start flush with column 2
    // and the preset title starts left-aligned with a 16 px gap to their
    // right; SAVE starts flush with the left edge of column 3. The preset box
    // is 208 px wide, giving a 186 px text budget: longer titles are curtailed
    // with "..." and end at the column-2 right edge.
    int presetGroupX = 316;
    int filmPresetWidth = 200;
    int filmSaveX = 0;

    {
        const int presetNavX = columnX(1);
        prevPresetButton.setBounds(presetNavX, headerRowY, presetNavWidth,
                                   headerRowH);
        nextPresetButton.setBounds(presetNavX + presetNavWidth + presetNavGap,
                                   headerRowY, presetNavWidth, headerRowH);
        // Preset title starts left-aligned 16 px right of the buttons:
        // the box itself starts a bit left because its text inset is 18 px;
        // the buttons stay above it in z-order.
        const int presetVisualGap = filmPx(16);
        presetGroupX = presetNavX + 2 * presetNavWidth + presetNavGap
                       + presetVisualGap
                       - klangtheme::film::listLayout::presetTextInset;

        // Preset box ends a 6 px gap before the (text-aligned) SAVE label;
        // the wider button gap shortens the box and the text budget.
        const int presetSaveTextOffset = [&]()
        {
            const auto saveFont = klangfont::filmLabelFont(
                klangtheme::film::typography::panelTitleScale, true, 0.05f);
            const float saveTextW = juce::GlyphArrangement::getStringWidth(
                saveFont, "SAVE");
            // drawButtonText centres inside bounds.reduced(2, 0).
            return 2 + juce::roundToInt(
                           ((float) presetSaveWidth - 4.0f - saveTextW) * 0.5f);
        }();

        filmPresetWidth = juce::jmax(
            1, (columnX(2) - presetGap) - presetGroupX);
        // Test: the glyph "S" of SAVE starts flush with the left edge of
        // column 3; the button box itself moves left by its inner centring
        // padding (the preset box underneath ends 6 px before column 3).
        filmSaveX = columnX(2) - presetSaveTextOffset - 1;
    }

    const int presetWidth = filmPresetWidth;

    const int presetBoxX = presetGroupX;
    presetBox.setBounds(presetBoxX, headerRowY, presetWidth, headerRowH);
    prevPresetButton.setVisible(true);
    nextPresetButton.setVisible(true);

    const int presetSaveX = filmSaveX;
    presetSaveButton.setBounds(presetSaveX, headerRowY, presetSaveWidth,
                               headerRowH);
    presetSaveAsButton.setBounds(presetSaveX + presetSaveWidth + presetGap,
                                 headerRowY, presetSaveAsWidth,
                                 headerRowH);

    // A horizontal MacroSixKnob draws its track 13 px inside its bounds (2 px
    // component padding + 11 px thumb radius). Offset the control so the
    // visible track starts exactly at the right anchor.
    constexpr int sliderTrackInset = designtokens::sliderTrackInset;
    const int settingsSize = filmPx(28);
    const int settingsX = designW - edgeMargin - settingsSize;
    settingsButton.setBounds(settingsX, headerRowY, settingsSize,
                             headerRowH);

    const int masterTrackStart = voicesColumnX;
    {
        const int meterWidth = filmPx(14);
        const int meterX = settingsX - filmPx(16) - meterWidth;
        // Track starts flush with the fifth column (VOICES); only the
        // remaining width up to the meter stays for the header slider.
        const int masterVisibleW =
            juce::jmax(1, meterX - filmPx(12) - masterTrackStart);
        const int masterSliderWidth = masterVisibleW + 2 * sliderTrackInset;

        if (masterVolume != nullptr)
            masterVolume->setBounds(masterTrackStart - sliderTrackInset,
                                    headerRowY - 2, masterSliderWidth, 46);

        if (levelMeter != nullptr)
            levelMeter->setBounds(meterX, headerRowY, meterWidth, headerRowH);

        // Original 284 px module (8 px internal gaps). Its ER stage button is
        // flush with the left edge of column 4 (AMP ENVELOPE column), so the
        // chain block before it (bar + FX:) sits to the left of the grid line.
        const int switchW = filmPx(6);
        const int gap = filmPx(8);
        const int fxTitleW = filmPx(28);
        const int erW = filmPx(42);
        const int knobW = filmPx(24);
        const int arrowW = filmPx(12);
        const int compW = filmPx(56);
        const int tapeW = filmPx(48);
        const int fxWidth = switchW + gap + fxTitleW + gap + erW + gap
                            + knobW + gap + arrowW + gap + compW + gap
                            + arrowW + gap + tapeW;
        const int erLeftInModule = switchW + gap + fxTitleW + gap;
        const int fxLeft = columnX(3) - erLeftInModule;

        int x = fxLeft;
        masterFxSwitch.setBounds(x, headerRowY, switchW, headerRowH);
        x += switchW + gap;
        // FX: hover wash / hit area runs from the bar button on the left to
        // the right edge of column 3 (flush with that column's right grid
        // line), leaving the column gap before ER. Text and underline keep
        // their left alignment.
        // Keep the label at its natural width even though the hover box now
        // ends at the right edge of column 3 (unclipped paint, extra text
        // room carried by property).
        fxTitleButton.getProperties().set("filmFxTitleInset", gap);
        fxTitleButton.getProperties().set("filmFxTitleTextExtra", colGap);
        const int fxHoverLeft = x - gap;
        const int fxHoverRight = columnX(2) + colWidth;
        fxTitleButton.setBounds(
            fxHoverLeft, headerRowY,
            juce::jmax(1, fxHoverRight - fxHoverLeft), headerRowH);
        x += fxTitleW + gap;
        erButton.setBounds(x, headerRowY, erW, headerRowH);
        x += erW + gap;

        if (erMixKnob != nullptr)
        {
            erMixKnob->setCompactRotary(true);
            erMixKnob->setBounds(x, headerRowY, knobW, headerRowH);

            // Film: value readout centred directly below the ER mix knob
            // (18 px tall so the 15.5 px numeral is never clipped).
            const int erValueW = 72;
            erMixValueLabel.setBounds(
                x + knobW / 2 - erValueW / 2, 46, erValueW, 18);
        }
        x += knobW + gap;

        fxChainArrow1.setBounds(x, headerRowY, arrowW, headerRowH);
        x += arrowW + gap;
        compButton.setBounds(x, headerRowY, compW, headerRowH);
        x += compW + gap;
        fxChainArrow2.setBounds(x, headerRowY, arrowW, headerRowH);
        x += arrowW + gap;
        tapeButton.setBounds(x, headerRowY, tapeW, headerRowH);

        masterFxFrame.setBounds(fxLeft, headerRowY, fxWidth, headerRowH);
        masterFxDim.setBounds(fxLeft, headerRowY, fxWidth, headerRowH);
        masterFxDim.toFront(false);
    }

    // ---- Five-column plan: the only place that assigns section y and height ----
    const int colTop = klangtheme::film::layout::panelTop;
    const int colBottom = klangtheme::film::layout::columnBottom;

    // Film content starts below the 16..36 header rect: graph sections
    // at y=50 (14 px gap), other sections at y=44 (8 px gap).
    auto filmContentTopFor = [this](polyui::UiSectionBuilder* section)
    {
        if (section == filterSection.get()
            || section == filterEnvSection.get()
            || section == ampEnvSection.get())
            return klangtheme::film::layout::contentTopGraph;

        return klangtheme::film::layout::contentTopDefault;
    };

    auto contentSlot = [this, filmContentTopFor](polyui::UiSectionBuilder* section, int flex = 0)
    {
        polyui::ColumnSection slot;
        slot.section = section;
        slot.kind = polyui::ColumnSection::Kind::Content;
        slot.contentTop = filmContentTopFor(section);
        slot.contentBottom = designtokens::contentBottom;
        slot.flex = flex;
        return slot;
    };

    auto canvasSlot = [](polyui::UiSectionBuilder* section, int minHeight,
                         int flex = 0, int contentTop = 0)
    {
        polyui::ColumnSection slot;
        slot.section = section;
        slot.kind = polyui::ColumnSection::Kind::Canvas;
        slot.contentTop = contentTop;
        slot.contentBottom = 0;
        slot.minHeight = minHeight;
        slot.flex = flex;
        return slot;
    };

    auto fixedSlot = [this, filmContentTopFor](polyui::UiSectionBuilder* section, int height)
    {
        polyui::ColumnSection slot;
        slot.section = section;
        slot.kind = polyui::ColumnSection::Kind::Fixed;
        slot.contentTop = filmContentTopFor(section);
        slot.contentBottom = 0;
        slot.fixedHeight = height;
        return slot;
    };

    // Film title dropdowns: bounds start 16 px left of the content edge so
    // the hover triangle fits into the section padding (prototype: prev
    // button cell at panel x = 0, text at x = 16).
    auto filmDropdownBounds = [](juce::Rectangle<int> frame)
    {
        return polyui::filmHeaderRow(
            frame, klangtheme::film::layout::panelPadding, 0);
    };

    polyui::ColumnPlan column1 { columnX(0), colTop, colBottom, colGap, {
        // fixed target height per design-system §5.3 (Macro-Body exception, §5.4).
        fixedSlot(macroOscSection.get(), 448),
        canvasSlot(scopeSection.get(), 100, 1, 0) } };
    column1.width = colWidth;
    polyui::layoutColumn(column1);

    // Film: the top row sections share one height (350) and the bottom
    // row sections share the rest, so FILTER MODS matches LFO / MOD
    // MATRIX and FILTER matches the envelope sections at any height.
    polyui::ColumnPlan column2 { columnX(1), colTop, colBottom, colGap, {
        fixedSlot(filterSection.get(), 350),
        contentSlot(filterModsSection.get(), 1) } };
    column2.width = colWidth;
    polyui::layoutColumn(column2);

    polyui::ColumnPlan column3 { columnX(2), colTop, colBottom, colGap, {
        fixedSlot(filterEnvSection.get(), 350),
        contentSlot(lfoSection.get(), 1) } };
    column3.width = colWidth;
    polyui::layoutColumn(column3);

    polyui::ColumnPlan column4 { lfoColumnX, colTop, colBottom, colGap, {
        fixedSlot(ampEnvSection.get(), 350),
        // effective contentTop is 32 - the custom mod-matrix layout offsets its
        // headers by +32 from the slot top (see layoutModMatrixSection).
        canvasSlot(modMatrixSection.get(), 260, 1) } };
    column4.width = colWidth;
    polyui::layoutColumn(column4);

    polyui::ColumnPlan column5 { voicesColumnX, colTop, colBottom, colGap, {
        // Film: VOICES spans the same height as the OSC section (448).
        fixedSlot(voicesSection.get(), 448),
        contentSlot(ampSection.get(), 1) } };
    column5.width = colWidth;
    polyui::layoutColumn(column5);
    layoutFilmVoices();

    // SAT switch centred directly above the AMP Volume knob.
    if (ampVolumeKnob != nullptr)
    {
        const auto knobCentre = ampVolumeKnob->getRotaryCentreInParent();
        const int btnW = 44;
        const int btnH = 18;
        const int btnX = knobCentre.x - btnW / 2;
        // Top edge stays at/below the left stacked knob's top (no higher).
        const int btnY = ampVolumeKnob->getBounds().getY() - btnH;
        ampSatButton.setBounds(btnX, btnY, btnW, btnH);
    }

    // The alternate envelope/LFO views share the primary slot.
    if (auxEnvSection != nullptr && filterEnvSection != nullptr)
        auxEnvSection->layout(filterEnvSection->getFrameBounds(),
                              filmContentTopFor(filterEnvSection.get()));

    if (lfo2Section != nullptr && lfoSection != nullptr)
        lfo2Section->layout(lfoSection->getFrameBounds(),
                            filmContentTopFor(lfoSection.get()));

    if (lfo3Section != nullptr && lfoSection != nullptr)
        lfo3Section->layout(lfoSection->getFrameBounds(),
                            filmContentTopFor(lfoSection.get()));

    if (macroOscSection != nullptr)
    {
        auto macroBounds =
            filmDropdownBounds(macroOscSection->getFrameBounds());

        // Film OSC header sits at the prototype panel padding (16 px).
        macroBounds.setY(macroOscSection->getFrameBounds().getY() + 16);

        // Shrink to text + arrow zones: the full-width bounds would
        // swallow clicks meant for the model dropdown on the right
        // (the switch sits above the combo in z-order).
        float widest = 0.0f;
        for (float titleW : macroOscTitleSwitch.titleInkWidths())
            widest = juce::jmax(widest, titleW);

        macroBounds.setWidth(juce::roundToInt(
            (float) klangtheme::film::listLayout::titleTextInset + widest
            + 24.0f));

        macroOscTitleSwitch.setBounds(macroBounds);
    }

    if (filterEnvSection != nullptr)
        filterEnvTitleSwitch.setBounds(
            filmDropdownBounds(filterEnvSection->getFrameBounds()));

    if (lfoSection != nullptr)
    {
        const auto lfoRect = lfoSection->getFrameBounds();

        // Film LFO title dropdown: left title in the 20 px header. Shrink
        // the click bounds to text + hover arrow zones so the wave title
        // value on the right stays clickable.
        auto titleBounds = filmDropdownBounds(lfoRect);
        titleBounds.setY(lfoRect.getY() + 16);
        float widest = 0.0f;

        for (float titleW : lfoTitleSwitch.titleInkWidths())
            widest = juce::jmax(widest, titleW);

        titleBounds.setWidth(juce::roundToInt(
            (float) klangtheme::film::listLayout::titleTextInset + widest
            + 24.0f));
        lfoTitleSwitch.setBounds(titleBounds);

        // MSEG preview well uses the gap below the title row: starts at the
        // standard content top (y = 44) and runs down to the mode row (108),
        // so the curve gets the full 64 px height instead of 48.
        if (msegPreview != nullptr)
            msegPreview->setBounds(lfoRect.getX() + 16, lfoRect.getY() + 44,
                                   lfoRect.getWidth() - 32, 64);
    }

    if (ampEnvSection != nullptr)
    {
        const auto ampEnvRect = ampEnvSection->getFrameBounds();

        // Shrink the title switch to its text + hover arrow zones so the
        // sequencer pattern dropdown can share the header on the right.
        auto ampEnvTitleBounds = filmDropdownBounds(ampEnvRect);
        float ampEnvTitleWidest = 0.0f;

        for (float titleW : ampEnvTitleSwitch.titleInkWidths())
            ampEnvTitleWidest = juce::jmax(ampEnvTitleWidest, titleW);

        ampEnvTitleBounds.setWidth(juce::roundToInt(
            (float) klangtheme::film::listLayout::titleTextInset
            + ampEnvTitleWidest + 24.0f));
        ampEnvTitleSwitch.setBounds(ampEnvTitleBounds);

        seqPatternCombo.setBounds(
            ampEnvRect.getRight() - 116,
            ampEnvRect.getY() + klangtheme::film::space::md,
            116, klangtheme::film::layout::sectionHeaderHeight);

        const int innerX = ampEnvRect.getX() + designtokens::sectionInsetX;
        const int innerW = ampEnvRect.getWidth() - 2 * designtokens::sectionInsetX;
        // Film: leave more air between the SEQUENCER title band and the top
        // of the step faders, make the faders longer and spread the step
        // lights + Sync/knob row into the free lower panel space.
        const int faderTop = ampEnvRect.getY() + klangtheme::film::space::xxl + klangtheme::film::space::xs; // 40
        constexpr int faderHeight = 190;
        constexpr int faderCount = 5;
        constexpr int stepKnobWidth = 68;
        constexpr int stepKnobHeight = 64;
        const int cellWidth = innerW / faderCount;

        for (int i = 0; i < faderCount; ++i)
            if (seqFaders[(size_t)i] != nullptr)
                seqFaders[(size_t)i]->setBounds(innerX + i * cellWidth, faderTop,
                                                cellWidth, faderHeight);

        const int lightY = faderTop + faderHeight + klangtheme::film::space::xxs;

        if (seqLight != nullptr)
            seqLight->setBounds(innerX, lightY, innerW, klangtheme::film::space::sm);

        const int seqSyncH = klangtheme::film::layout::buttonHeight;
        const int seqKnobY = lightY + 30;
        // The rotary knob circle is centred 25 px below its component top
        // (13 px = half the 26 px Sync button height).
        seqSyncButton.setBounds(
            innerX + 5,
            seqKnobY + klangtheme::film::space::sm,
            44, seqSyncH);

        if (seqRangeKnob != nullptr)
            seqRangeKnob->setBounds(innerX + 53, seqKnobY,
                                    stepKnobWidth, stepKnobHeight);

        if (seqRateKnob != nullptr)
            seqRateKnob->setBounds(innerX + 113, seqKnobY,
                                   stepKnobWidth, stepKnobHeight);

        if (seqDivisionKnob != nullptr)
            seqDivisionKnob->setBounds(innerX + 113, seqKnobY,
                                       stepKnobWidth, stepKnobHeight);

        // Notes button right of the Rate/Division knob, same row as Sync.
        seqNotesButton.setBounds(innerX + 184,
                                 seqKnobY + klangtheme::film::space::sm,
                                 52, seqSyncH);

        if (seqStrip != nullptr)
            seqStrip->setBounds(innerX, faderTop, innerW, faderHeight);
    }

    if (lfoSection != nullptr)
        if (auto* rate = lfoSection->getControlForParameter("lfoRate"))
            if (lfoDivisionKnob != nullptr)
                lfoDivisionKnob->setBounds(rate->getBounds());

    if (lfo2Section != nullptr)
        if (auto* rate = lfo2Section->getControlForParameter("lfo2Rate"))
            if (lfo2DivisionKnob != nullptr)
                lfo2DivisionKnob->setBounds(rate->getBounds());

    if (lfo3Section != nullptr)
        if (auto* rate = lfo3Section->getControlForParameter("lfo3Rate"))
            if (lfo3DivisionKnob != nullptr)
                lfo3DivisionKnob->setBounds(rate->getBounds());

    updateFilmHeroRoles();
}

void MacroSixEditor::updateFilmHeroRoles()
{
    const auto frameOf = [](const std::unique_ptr<UiSectionBuilder>& section)
    {
        return section != nullptr ? section->getFrameBounds()
                                  : juce::Rectangle<int>();
    };

    const std::array<juce::Rectangle<int>, 6> heroFrames{
        frameOf(macroOscSection), frameOf(filterSection),
        frameOf(filterEnvSection), frameOf(auxEnvSection),
        frameOf(ampEnvSection), frameOf(voicesSection) };

    for (auto* child : content.getChildren())
    {
        if (child == nullptr)
            continue;

        const auto centre = child->getBounds().getCentre();
        bool hero = false;

        for (const auto& frame : heroFrames)
        {
            if (! frame.isEmpty() && frame.contains(centre))
            {
                hero = true;
                break;
            }
        }

        child->getProperties().set("filmHero", hero);
    }
}



