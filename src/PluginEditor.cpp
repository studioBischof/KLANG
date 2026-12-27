#include "PluginEditor.h"

#include "PluginLookAndFeel.h"

#include "BinaryData.h"
#include "KlangTutorialsData.h"
#include "KlangThemesData.h"

#include "ui/ScopeComponent.h"
#include "ui/TextWrap.h"
#include "ui/UiColumnPlan.h"

#include "core/ModelCatalog.h"
#include "PresetFileUtils.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <typeinfo>

using namespace polytheme;
using ScopeComponent = polyui::ScopeComponentT<MacroSixAudioProcessor>;

namespace
{
using klang::parsePresetXmlFile;
using klang::sanitizePresetFileName;
using klang::validatePresetNameInput;

juce::String themeSlotName(int index)
{
    if (KLANG_FILM_THEME && index == polytheme::themeFilm)
        return "Film";

    switch (polytheme::clampTheme(index))
    {
    case polytheme::themeDark:     return "Dark";
    case polytheme::themePaper:    return "Cream";
    case polytheme::themeMidDark:  return "Mid-Dark";
    case polytheme::themeVideo:    return "Video";
    default:                       return "Dark";
    }
}

// Film theme label fonts are swapped at runtime without losing the original
// V05/legacy font of every widget. The backup map lives in the editor (one per
// instance) and is cleared with the editor; entries are restored when leaving
// the Film theme.
void applyFilmFonts(juce::Component& component, bool film,
                    std::map<juce::Component*, juce::Font>& backups)
{
    if (auto* label = dynamic_cast<juce::Label*>(&component))
    {
        const auto found = backups.find(label);

        if (film)
        {
            if (found == backups.end())
            {
                const auto original = label->getFont();
                backups.emplace(label, original);
                label->getProperties().set("filmFontApplied", true);
                label->getProperties().set("filmFontHeight",
                                           original.getHeight());
                label->getProperties().set("filmFontBold",
                                           original.isBold());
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
        else if (found != backups.end())
        {
            label->setFont(found->second);
            backups.erase(found);
        }
        else if ((bool) label->getProperties().getWithDefault(
                     "filmFontApplied", false))
        {
            const float height =
                (float) label->getProperties().getWithDefault(
                    "filmFontHeight", 12.0);
            const bool bold =
                (bool) label->getProperties().getWithDefault(
                    "filmFontBold", false);
            label->setFont(juce::Font(juce::FontOptions(
                height, bold ? juce::Font::bold : juce::Font::plain)));
        }

        if (! film)
        {
            label->getProperties().remove("filmFontApplied");
            label->getProperties().remove("filmFontHeight");
            label->getProperties().remove("filmFontBold");
        }
    }
    else if (auto* editor = dynamic_cast<juce::TextEditor*>(&component))
    {
        const auto found = backups.find(editor);

        if (film)
        {
            if (found == backups.end())
            {
                const auto original = editor->getFont();
                backups.emplace(editor, original);
                editor->applyFontToAllText(klangfont::filmLabelFont(
                    original.getHeight(), original.isBold()));
            }
        }
        else if (found != backups.end())
        {
            editor->applyFontToAllText(found->second);
            backups.erase(found);
        }
    }

    for (auto* child : component.getChildren())
        if (child != nullptr)
            applyFilmFonts(*child, film, backups);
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
        if (! isDest || ! full.startsWith("Osc/"))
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
}

// Resolves the per-theme background colour. New files store the colour as an
// RGB hex string; older files only carry the brightness/saturation/tint keys,
// which are converted once with the previous HSB formula.
juce::Colour resolveBackdropColour(const juce::ValueTree& state, int themeIndex,
                                   bool usePaletteOverride = true)
{
    const auto suffix = juce::String(themeIndex);
    const auto defaults = polytheme::themeStyleDefaults(themeIndex);
    const auto compiledFallback = polytheme::themeDefaultBackdropColour(themeIndex);
    auto fallback = compiledFallback;
    bool hasPaletteOverride = false;

    if (usePaletteOverride && themeIndex >= 0
        && themeIndex < (int) klangtheme::paletteOverrides().size())
    {
        const auto& map = klangtheme::paletteOverrides()[(size_t) themeIndex];
        const auto it = map.find("bg");

        if (it != map.end())
        {
            fallback = it->second;
            hasPaletteOverride = true;
        }
    }

    const auto get = [&state, &suffix](const char* name)
    {
        return state.getProperty(juce::String(name) + suffix);
    };

    const auto stored = get("backdropColor");

    if (! stored.isVoid())
    {
        const auto storedColour =
            polytheme::colourFromHexString(stored.toString(), compiledFallback);

        // A palette-file background wins over the unchanged factory default;
        // a background the user moved with the BACKGROUND controls stays.
        if (hasPaletteOverride && storedColour == compiledFallback)
            return fallback;

        return storedColour;
    }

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

    auto colour = hasPaletteOverride
                      ? fallback
                      : polytheme::paletteFor(themeIndex).background;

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
}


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
    // last global values before anything reads the theme or value mode.
    loadGuiState();
    loadThemePaletteOverrides();
    loadControlTooltips();
    currentPresetDescription =
        processor.apvts.state.getProperty("description", "").toString().trim();

    numbersMode = juce::jlimit(
        0, 1, (int)processor.apvts.state.getProperty("numbersMode", 1));
    animationMode = juce::jlimit(
        0, 2, (int)processor.apvts.state.getProperty("animationMode", 2));

#if KLANG_VIDEO_THEME
    // Added before the content so it stays at the back of the z-order.
    videoBackdrop = std::make_unique<VideoBackdrop>();
    addChildComponent(*videoBackdrop);
    videoBackdrop->setVisible(false);
#endif

    addAndMakeVisible(content);
    content.setBounds(0, 0, designtokens::editorWidth, designtokens::editorHeight);

    content.onPaintOverChildren = [this](juce::Graphics& g)
    {
        if (! editorUsesNewTheme())
            return;

        // Film panels carry their final hero/side fill directly in the section
        // frames; no extra emphasis tint is layered on top. Only the 1-px
        // hairline under the 64 px title bar is drawn here.
        if (editorUsesFilmTheme())
        {
            // Prototype hairline under the 64 px title bar, spanning the
            // content width (margin 24 on the 1388 canvas).
            constexpr int lineY = klangtheme::film::layout::headerHeight;
            constexpr int margin = klangtheme::film::layout::edgeMargin;
            g.setColour(klangtheme::film::colour::sideHairline);
            g.fillRect((float) margin, (float) lineY,
                       (float) juce::jmax(0, content.getWidth() - 2 * margin),
                       1.0f);
            return;
        }

        const auto tintSection = [&g](UiSectionBuilder* section,
                                      juce::Colour colour, float alpha)
        {
            if (section == nullptr)
                return;

            const auto frame = section->getFrameBounds();

            if (frame.getWidth() <= 0 || frame.getHeight() <= 0)
                return;

            g.setColour(colour.withAlpha(alpha));
            g.fillRoundedRectangle(frame.toFloat(),
                                   klangtheme::geometry::radiusPanel);
        };

        if (currentTheme == polytheme::themePaper)
        {
            // Cream: dim the secondary sections; their buttons stay slightly
            // lighter than the dimmed panel.
            for (UiSectionBuilder* section :
                 { scopeSection.get(), filterModsSection.get(), lfoSection.get(),
                   modMatrixSection.get(), ampSection.get() })
                tintSection(section, klangtheme::sectionHighlight::creamDim,
                            klangtheme::sectionHighlight::creamDimAlpha);
        }
        else if (currentTheme == polytheme::themeMidDark)
        {
            for (UiSectionBuilder* section :
                 { macroOscSection.get(), filterSection.get(),
                   filterEnvSection.get(), ampEnvSection.get(),
                   voicesSection.get() })
                tintSection(section, klangtheme::sectionHighlight::midDarkTint,
                            klangtheme::sectionHighlight::midDarkAlpha);
        }
        else if (currentTheme == polytheme::themeDark)
        {
            for (UiSectionBuilder* section :
                 { macroOscSection.get(), filterSection.get(),
                   filterEnvSection.get(), ampEnvSection.get(),
                   voicesSection.get() })
                tintSection(section, klangtheme::sectionHighlight::darkTint,
                            klangtheme::sectionHighlight::darkAlpha);
        }
    };

    hoverExplanationTips =
        std::make_unique<polyui::HoverExplanationTipController>(content);

    // Section frames sit behind the controls and define the TOS-style grid.


    titleLabel.setText("KLANG", juce::dontSendNotification);
    titleLabel.setFont(juce::Font(klangfont::options(designtokens::typography::display,
                                                    juce::Font::bold)));
    titleLabel.setColour(juce::Label::textColourId, accent);
    titleLabel.setJustificationType(juce::Justification::centredLeft);
    titleLabel.setInterceptsMouseClicks(true, false);
    polyui::interaction::declare(titleLabel, polyui::interaction::Cursor::Hand,
                                 polyui::interaction::Hover::None);
    titleLabel.setTooltip("Click to change theme");
    registerTooltipKey(titleLabel, "theme");
    // Test build: the sine-wave mark replaces the red full stop.
    titleLabel.setShowTitleWaves(true);
    titleLabel.onClick = [this] { toggleTheme(); };
    content.addAndMakeVisible(titleLabel);

    subtitleLabel.setText("MI inspired polyphonic Synthesizer",
                          juce::dontSendNotification);
    subtitleLabel.setFont(juce::Font(klangfont::options(10.5f)));
    subtitleLabel.setColour(juce::Label::textColourId, dimText);
    subtitleLabel.setJustificationType(juce::Justification::centredLeft);
    subtitleLabel.setInterceptsMouseClicks(true, false);
    polyui::interaction::declare(subtitleLabel, polyui::interaction::Cursor::Hand,
                                 polyui::interaction::Hover::None);
    subtitleLabel.setTooltip("Click to change theme");
    registerTooltipKey(subtitleLabel, "theme");
    subtitleLabel.onClick = [this] { toggleTheme(); };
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
        modelChoice->setOnShowPopup([this]
        {
            if (editorUsesFilmTheme())
                showFilmModelList();
            else
                showModelMenu();
        });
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
                    if (editorUsesFilmTheme())
                    {
                        updateFilmSliderLabel(harmonicsTitle, "HARMONICS",
                                              valueText);
                        return;
                    }

                    harmonicsTitle.setText(
                        valueText.isEmpty() ? juce::String("HARMONICS") : valueText,
                        juce::dontSendNotification);
                };
            }
            else if (i == 4)
            {
                knob->setLabelVisible(false);
                knob->onDragText = [this](const juce::String& valueText)
                {
                    if (editorUsesFilmTheme())
                    {
                        updateFilmSliderLabel(timbreTitle, "TIMBRE", valueText);
                        return;
                    }

                    timbreTitle.setText(
                        valueText.isEmpty() ? juce::String("TIMBRE") : valueText,
                        juce::dontSendNotification);
                };
            }
            else if (i == 5)
            {
                knob->setLabelVisible(false);
                knob->onDragText = [this](const juce::String& valueText)
                {
                    if (editorUsesFilmTheme())
                    {
                        updateFilmSliderLabel(morphTitle, "MORPH", valueText);
                        return;
                    }

                    morphTitle.setText(
                        valueText.isEmpty() ? juce::String("MORPH") : valueText,
                        juce::dontSendNotification);
                };
            }
        }


    auto subtypeChoice = std::make_unique<FilterSubtypeChoice>(processor.apvts);
    filterSubtypeControl = subtypeChoice.get();
    registerTooltipKey(*filterSubtypeControl, "filterSubtype");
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

    for (int i = 0; i < 5; ++i)
    {
        seqFaders[(size_t)i] = std::make_unique<MacroSixKnob>(
            processor.apvts, "seqStep" + juce::String(i + 1), "",
            MacroSixKnobStyle::Vertical);
        registerTooltipKey(*seqFaders[(size_t)i],
                           "seqStep" + juce::String(i + 1));
        seqFaders[(size_t)i]->setLabelVisible(false);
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

    setSeqPanelMode(
        (int)processor.apvts.state.getProperty("seqPanel", 0), false);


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
                if (klangtheme::filmBase)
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
                else
                {
                    comps[0]->setBounds(r.getX(), r.getY() + 6, 80, 48);
                    comps[1]->setBounds(r.getX(), r.getY() + 62, 80, 48);
                    comps[2]->setBounds(r.getX() + 112, r.getY() + 24, 66, 72);
                }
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

    // The main-page amp volume carries the same subtle grey highlight as the
    // corresponding knob in the master FX overlay.
    if (auto* ampKnob = dynamic_cast<MacroSixKnob*>(
            ampSection->getControlForParameter("ampVolume")))
    {
        ampKnob->setHighlighted(true);
        ampKnob->setFilmStandardRotaryDiameter(48.0f);
    }

    lfoSection = std::make_unique<UiSectionBuilder>(processor.apvts, content);
    lfoSection->registerComponent("lfoFreeButton", &lfoFreeButton);
    lfoSection->registerComponent("lfoModeButton", &lfoModeButton);
    lfoSection->registerComponent("lfoSyncButton", &lfoSyncButton);
    lfoSection->build(uiSectionFile("lfo.json"), "lfo", defaultLfoSection(260, 12));

    lfo2Section = std::make_unique<UiSectionBuilder>(processor.apvts, content);
    lfo2Section->registerComponent("lfo2FreeButton", &lfo2FreeButton);
    lfo2Section->registerComponent("lfo2ModeButton", &lfo2ModeButton);
    lfo2Section->registerComponent("lfo2SyncButton", &lfo2SyncButton);
    lfo2Section->build(uiSectionFile("lfo2.json"), "lfo2", defaultLfo2Section(260, 12));

    lfo3Section = std::make_unique<UiSectionBuilder>(processor.apvts, content);
    lfo3Section->registerComponent("lfo3FreeButton", &lfo3FreeButton);
    lfo3Section->registerComponent("lfo3ModeButton", &lfo3ModeButton);
    lfo3Section->registerComponent("lfo3SyncButton", &lfo3SyncButton);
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
        if (editorUsesFilmTheme())
        {
            updateFilmSliderLabel(filmNoiseLevelLabel, "NOISE LEVEL",
                                  valueText);
            return;
        }

        const int model = currentModelIndex();
        const bool auxAvailable = modelcatalog::hasAuxOscillator(model);

        if (auxAvailable)
        {
            noiseTitleSwitch.setPrimaryTextOverride({});
            noiseTitleSwitch.setSecondaryTextOverride(valueText);
            noiseTitleSwitch.setTertiaryTextOverride({});
        }
        else
        {
            noiseTitleSwitch.setPrimaryTextOverride(valueText);
            noiseTitleSwitch.setSecondaryTextOverride({});
            noiseTitleSwitch.setTertiaryTextOverride({});
        }
    };
    content.addAndMakeVisible(*noiseKnob);

    auxOscKnob = std::make_unique<MacroSixKnob>(
        processor.apvts, "auxOscLevel", "",
        MacroSixKnobStyle::Horizontal);
    auxOscKnob->setLabelVisible(false);
    auxOscKnob->setFullWidthTrack(true);
    auxOscKnob->onDragText = [this](const juce::String& valueText)
    {
        if (editorUsesFilmTheme())
        {
            // Film Plaits aux row: at rest the label names what this model's
            // aux slider does; while dragging the value follows the shared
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
            return;
        }

        noiseTitleSwitch.setPrimaryTextOverride(valueText);
        noiseTitleSwitch.setSecondaryTextOverride({});
        noiseTitleSwitch.setTertiaryTextOverride({});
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
        updateFilmSliderLabel(filmNoiseFilterLabel, "NOISE LP", valueText);
    };
    noiseTiltSlider->setVisible(false);
    content.addAndMakeVisible(*noiseTiltSlider);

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
    filmNoiseLevelLabel.setText("NOISE LEVEL", juce::dontSendNotification);
    filmNoiseFilterLabel.setText("NOISE LP", juce::dontSendNotification);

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
                                       [this](juce::Rectangle<int> r,
                                              const UiNodeSpec&)
                                       {
                                           if (editorUsesFilmTheme()
                                               && scopeSection != nullptr)
                                           {
                                               // Film SCOPE (prototype):
                                               // header row at panel padding
                                               // (title left, PRE|POST|LFO
                                               // segment right), display well
                                               // edge to edge below it.
                                               const auto frame =
                                                   scopeSection->getFrameBounds();
                                               const int displayY =
                                                   frame.getY() + 46;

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
                                               const int segY =
                                                   frame.getY() + 15;
                                               const int cellW = segW / 3;

                                               scopePreButton.setBounds(
                                                   segX, segY, cellW, segH);
                                               scopePostButton.setBounds(
                                                   segX + cellW, segY, cellW,
                                                   segH);
                                               scopeLfoButton.setBounds(
                                                   segX + 2 * cellW, segY,
                                                   segW - 2 * cellW, segH);
                                               scopePreButton.setVisible(true);
                                               scopePostButton.setVisible(true);
                                               scopeLfoButton.setVisible(true);
                                               syncScopePathButtons();
                                               return;
                                           }

                                           scopeTitleLabel.setVisible(false);
                                           scopePreButton.setVisible(false);
                                           scopePostButton.setVisible(false);
                                           scopeLfoButton.setVisible(false);

                                           if (scope != nullptr)
                                               scope->setBounds(r.getX(), r.getY(), r.getWidth(), r.getHeight());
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
        setupFilmLabel(filmStealModeLabel, "STEAL MODE");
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
        registerTooltipKey(lfo2FreeButton, "lfo2Free");
        registerTooltipKey(lfo2ModeButton, "lfo2Mode");
        registerTooltipKey(lfo2SyncButton, "lfo2Sync");
        registerTooltipKey(lfo3FreeButton, "lfo3Free");
        registerTooltipKey(lfo3ModeButton, "lfo3Mode");
        registerTooltipKey(lfo3SyncButton, "lfo3Sync");
        stylePushButton(lfoFreeButton);
        stylePushButton(lfoModeButton);
        stylePushButton(lfoSyncButton);
        // V05: keep clear margins around "Mono LFO" in the three equal boxes.
        lfoFreeButton.setV05MaxFontHeight(
            designtokens::typography::buttonMaxLfoRow);
        lfoModeButton.setV05MaxFontHeight(
            designtokens::typography::buttonMaxLfoRow);
        lfoSyncButton.setV05MaxFontHeight(
            designtokens::typography::buttonMaxLfoRow);
        lfoFreeButton.setClickingTogglesState(true);
        lfoModeButton.setClickingTogglesState(true);
        lfoSyncButton.setClickingTogglesState(true);
        lfoFreeAttachment =
            std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
                processor.apvts, "lfoFree", lfoFreeButton);
        lfoModeAttachment =
            std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
                processor.apvts, "lfoMode", lfoModeButton);
        lfoSyncAttachment =
            std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
                processor.apvts, "lfoSync", lfoSyncButton);

        stylePushButton(lfo2FreeButton);
        stylePushButton(lfo2ModeButton);
        stylePushButton(lfo2SyncButton);
        lfo2FreeButton.setV05MaxFontHeight(
            designtokens::typography::buttonMaxLfoRow);
        lfo2ModeButton.setV05MaxFontHeight(
            designtokens::typography::buttonMaxLfoRow);
        lfo2SyncButton.setV05MaxFontHeight(
            designtokens::typography::buttonMaxLfoRow);
        lfo2FreeButton.setClickingTogglesState(true);
        lfo2ModeButton.setClickingTogglesState(true);
        lfo2SyncButton.setClickingTogglesState(true);
        lfo2FreeAttachment =
            std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
                processor.apvts, "lfo2Free", lfo2FreeButton);
        lfo2ModeAttachment =
            std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
                processor.apvts, "lfo2Mode", lfo2ModeButton);
        lfo2SyncAttachment =
            std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
                processor.apvts, "lfo2Sync", lfo2SyncButton);

        stylePushButton(lfo3FreeButton);
        stylePushButton(lfo3ModeButton);
        stylePushButton(lfo3SyncButton);
        lfo3FreeButton.setV05MaxFontHeight(
            designtokens::typography::buttonMaxLfoRow);
        lfo3ModeButton.setV05MaxFontHeight(
            designtokens::typography::buttonMaxLfoRow);
        lfo3SyncButton.setV05MaxFontHeight(
            designtokens::typography::buttonMaxLfoRow);
        lfo3FreeButton.setClickingTogglesState(true);
        lfo3ModeButton.setClickingTogglesState(true);
        lfo3SyncButton.setClickingTogglesState(true);
        lfo3FreeAttachment =
            std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
                processor.apvts, "lfo3Free", lfo3FreeButton);
        lfo3ModeAttachment =
            std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
                processor.apvts, "lfo3Mode", lfo3ModeButton);
        lfo3SyncAttachment =
            std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
                processor.apvts, "lfo3Sync", lfo3SyncButton);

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
            settingsOverlay->setState(currentTheme, numbersMode, animationMode);
            settingsOverlay->setMonitorState(monitorOn, monitorCurve,
                                             monitorScan, monitorGlow);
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
        if (! editorUsesFilmTheme())
            return;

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
    installFactoryThemes();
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

        // Mod-matrix controls intentionally carry no hover explanation tips.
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
        amt.onDragStart = [this, sliderPtr, labelPtr]
        {
            // Values hidden (numbersMode 0): only Shift + drag reveals the
            // amount readout; right-button drag does via onRightMouse.
            if (numbersMode != 1
                && !juce::ModifierKeys::getCurrentModifiers().isShiftDown())
                return;

            labelPtr->setText(sliderPtr->getTextFromValue(sliderPtr->getValue()),
                              juce::dontSendNotification);
            labelPtr->setVisible(true);
        };
        amt.onDragEnd = [labelPtr] { labelPtr->setVisible(false); };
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

    modAddButton.onClick = [this]
    {
        if (modVisibleSlots >= kModSlotCount)
            return;

        ++modVisibleSlots;
        processor.apvts.state.setProperty("modSlotCount", modVisibleSlots, nullptr);
        resized();
    };
    content.addAndMakeVisible(modAddButton);
    modAddButton.setVisible(false);

    auto selectModPage = [this](int index)
    {
        modPage = index;

        // Opening the next page reveals its first slot right away.
        const int needed = modPage * kModPageSize + 1;

        if (needed > modVisibleSlots && needed <= kModSlotCount)
        {
            modVisibleSlots = needed;
            processor.apvts.state.setProperty("modSlotCount",
                                              modVisibleSlots, nullptr);
        }

        resized();
    };

    modPageSwitch.setPageCount(2);
    modPageSwitch.onSelect = selectModPage;
    content.addAndMakeVisible(modPageSwitch);
    modPageSwitch.setVisible(false);

    modMatrixTitleSwitch.setTitles("MOD MATRIX 1", "MOD MATRIX 2");
    modMatrixTitleSwitch.setFilmDropdownMode(true);
    modMatrixTitleSwitch.onSelect = selectModPage;
    content.addAndMakeVisible(modMatrixTitleSwitch);
    modMatrixTitleSwitch.setVisible(false);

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

    const bool lfoFree =
        processor.apvts.getRawParameterValue("lfoFree")->load() > 0.5f;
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
    lfoSyncButton.setAlpha(lfoFree && ! editorUsesFilmTheme() ? 0.4f : 1.0f);

    const bool lfo2Free =
        processor.apvts.getRawParameterValue("lfo2Free")->load() > 0.5f;
    lastLfo2Sync =
        (int)processor.apvts.getRawParameterValue("lfo2Sync")->load() == 1
        && !lfo2Free;
    lfo2SyncButton.setEnabled(!lfo2Free);
    lfo2SyncButton.setAlpha(lfo2Free && ! editorUsesFilmTheme() ? 0.4f : 1.0f);

    if (auto* rate = lfo2Section != nullptr
                         ? lfo2Section->getControlForParameter("lfo2Rate")
                         : nullptr)
        rate->setVisible(!lastLfo2Sync);

    if (lfo2DivisionKnob != nullptr)
        lfo2DivisionKnob->setVisible(lastLfo2Sync);

    const bool lfo3Free =
        processor.apvts.getRawParameterValue("lfo3Free")->load() > 0.5f;
    lastLfo3Sync =
        (int)processor.apvts.getRawParameterValue("lfo3Sync")->load() == 1
        && !lfo3Free;
    lfo3SyncButton.setEnabled(!lfo3Free);
    lfo3SyncButton.setAlpha(lfo3Free && ! editorUsesFilmTheme() ? 0.4f : 1.0f);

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
    settingsOverlay->onLoadTheme = [this] { showLoadThemeDialog(); };
    settingsOverlay->onSaveTheme = [this] { showSaveThemeDialog(); };
    settingsOverlay->onResetStyle = [this] { resetThemeStyle(); };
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
    settingsOverlay->onMonitorChanged =
        [this](bool on, float curve, float scan, float glow)
        {
            const auto suffix = juce::String(currentTheme);
            processor.apvts.state.setProperty("monitorOn" + suffix, on,
                                              nullptr);
            processor.apvts.state.setProperty("monitorCurve" + suffix, curve,
                                              nullptr);
            processor.apvts.state.setProperty("monitorScan" + suffix, scan,
                                              nullptr);
            processor.apvts.state.setProperty("monitorGlow" + suffix, glow,
                                              nullptr);

            applyMonitorSettings(false);
            guiStateDirty = true;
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
        loadThemePaletteOverrides();
        const int guiTheme =
            (int) processor.apvts.state.getProperty("theme", currentTheme);
        setTheme(guiTheme, false);
        const int guiNumbers = (int) processor.apvts.state.getProperty(
            "numbersMode", numbersMode);

        if (guiNumbers != numbersMode)
            setNumbersMode(guiNumbers, false);

        applyMonitorSettings(false);

        if (settingsOverlay != nullptr)
        {
            settingsOverlay->setState(currentTheme, numbersMode, animationMode);
            settingsOverlay->setMonitorState(monitorOn, monitorCurve,
                                             monitorScan, monitorGlow);
            settingsOverlay->repaint();
        }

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
    addChildComponent(*settingsOverlay);
    settingsOverlay->setVisible(false);
    settingsOverlay->setState(currentTheme, numbersMode, animationMode);
    settingsOverlay->setMonitorState(monitorOn, monitorCurve,
                                     monitorScan, monitorGlow);
    applyGraphAnimationSettings();

    auto versionText = juce::String(POLY_VERSION_STRING);

    if (versionText.endsWith(".0"))
        versionText = versionText.dropLastCharacters(2);

    settingsOverlay->setAboutInfo(juce::String("v") + versionText,
                                  "https://github.com/studioBischof/KLANG");
    loadOpenSourceCredits();

    masterFxOverlay = std::make_unique<MasterFxOverlay>(
        processor.apvts,
        [this] { return processor.peekOutputPeak(); },
        [this] { return processor.getCompressorAutoGain() ? 1 : 0; },
        [this](int on) { processor.setCompressorAutoGain(on != 0); },
        [this] { return processor.getTapeAutoGain() ? 1 : 0; },
        [this](int on) { processor.setTapeAutoGain(on != 0); });
    masterFxOverlay->onClose = [this]
    {
        processor.apvts.state.setProperty("masterFxOpen", false, nullptr);
        processor.setCompressorAutoGain(false);
        processor.setTapeAutoGain(false);

        if (irBrowser != nullptr && irBrowser->isVisible())
            irBrowser->close();

        if (masterFxOverlay != nullptr)
            masterFxOverlay->setVisible(false);
    };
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

    resized();
    // The host can restore a project state (with an older theme value) while
    // the editor is being built. Remember the generation before reading the
    // global GUI state and re-apply it here so the user's gui-state.json wins
    // over the host state; a later restore is handled by syncPresetSelection().
    for (int attempt = 0; attempt < 2; ++attempt)
    {
        lastHostStateGeneration = processor.getHostStateGeneration();
        loadGuiState();
        // Test VST: Film is the first theme and starts selected on a fresh
        // install. Saved gui-state files keep their choice.
#if KLANG_FILM_TEST
        constexpr int defaultTheme = polytheme::themeFilm;
#else
        constexpr int defaultTheme = polytheme::themeMidDark;
#endif
        setTheme((int)processor.apvts.state.getProperty("theme", defaultTheme),
                 false);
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
    content.addMouseListener(&focusMouseListener, true);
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

void MacroSixEditor::toggleTheme()
{
    setTheme(polytheme::nextThemeSlot(currentTheme), true);
}

void MacroSixEditor::setThemeForSnapshot(int index)
{
    setTheme(polytheme::clampTheme(index), false);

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
        settingsOverlay->setState(currentTheme, numbersMode, animationMode);
}

void MacroSixEditor::setTheme(int index, bool saveToState)
{
    const int previousTheme = currentTheme;
    currentTheme = polytheme::clampTheme(index);

    // Each theme carries its own text/line/fill, background and CRT styling.
    // A theme that has never been adjusted starts with its factory defaults.
    const auto defaults = polytheme::themeStyleDefaults(currentTheme);

    const auto themeKey = [this](const char* name)
    {
        return juce::String(name) + juce::String(currentTheme);
    };

    const auto highlightDefault =
        polytheme::themeDefaultHighlightColour(currentTheme);
    const auto highlightHex = processor.apvts.state
                                  .getProperty(themeKey("highlightColor"),
                                               polytheme::colourToHexString(
                                                   highlightDefault))
                                  .toString();
    polytheme::highlightColor = polytheme::colourFromHexString(
        highlightHex, highlightDefault);
    polytheme::highlightFollowTextStyle =
        (bool) processor.apvts.state.getProperty(
            themeKey("highlightFollowTextStyle"),
            defaults.highlightFollowTextStyle);

    const double textPercent = (double) processor.apvts.state.getProperty(
        themeKey("textBrightness"), defaults.textBrightness);
    const double textTint = (double) processor.apvts.state.getProperty(
        themeKey("textTint"), defaults.textTint);
    const double textSat = (double) processor.apvts.state.getProperty(
        themeKey("textSaturation"), defaults.textSaturation);

    polytheme::textBrightness =
        juce::jlimit(0.4f, 1.6f, (float) textPercent / 100.0f);
    polytheme::textTintHue =
        textTint < 0.0 ? -1.0f
                       : juce::jlimit(0.0f, 360.0f, (float) textTint);
    polytheme::textSaturation =
        juce::jlimit(0.0f, 1.0f, (float) textSat / 100.0f);

    const auto backdropColour =
        resolveBackdropColour(processor.apvts.state, currentTheme);
    polytheme::backdropColor = backdropColour.withAlpha(1.0f);
    polytheme::backdropBrightness = backdropColour.getBrightness();
    polytheme::backdropSaturation = backdropColour.getSaturation();
    polytheme::backdropTintHue =
        backdropColour.getSaturation() > 0.0001f
            ? backdropColour.getHue() * 360.0f
            : -1.0f;

    const bool wasNewThemeLook = editorUsesNewTheme();
    // Previous theme of THIS editor (not the process-global film flag,
    // which a previously closed Film editor may have left set).
    const bool wasFilmLook =
        previousTheme == klangtheme::filmBaseSlot;

    applyEditorPalette(currentTheme);
    const bool isNewThemeLook = editorUsesNewTheme();
    const bool isFilmLook = editorUsesFilmTheme();
    applyFilmFonts(*this, isFilmLook, filmFontBackups);
    subtitleLabel.setText(
        isFilmLook ? "MI INSPIRED POLYPHONIC SYNTHESIZER"
                   : "MI inspired polyphonic Synthesizer",
        juce::dontSendNotification);

    if (isFilmLook)
    {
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
        // Film: the preset previous/next arrows are the two framed buttons
        // left of the field; the title itself has no Undo/Redo captions.
        undoLabel.setVisible(false);
        redoLabel.setVisible(false);
    }
    else
    {
        undoLabel.setVisible(true);
        redoLabel.setVisible(true);
        erMixValueLabel.setVisible(false);
    }

    // The V05 look applies only to the Dark theme; Terminal, Inverse and Atari
    // use the previous LookAndFeel (Dark <-> old themes can switch at runtime).
    refreshEditorLookAndFeel(*this);

    // The V05 envelope/sequencer geometry uses the extra vertical room; relayout
    // only when the look family actually changes (not on style slider drags).
    if (wasNewThemeLook != isNewThemeLook || wasFilmLook != isFilmLook)
        resized();

    // The bounds constrainer must match the active design raster before
    // any setSize below: Film keeps its fixed 1388:748 proportion
    // (uniform scaling), other themes 1220:696. (With the stale V05
    // ratio, JUCE reshapes a 1388x748 host size to a centred 1311x748
    // editor -> black bars left/right at first open in Bitwig.)
    if (auto* constrainer = getConstrainer();
        constrainer != nullptr && ! tutorialDocked)
        constrainer->setFixedAspectRatio(
            isFilmLook
                ? (double) klangtheme::film::layout::editorWidth
                      / (double) klangtheme::film::layout::editorHeight
                : (double) designtokens::editorWidth
                      / (double) designtokens::editorHeight);

    // Film uses the 1388 x 748 prototype canvas: resize the editor window
    // when entering/leaving the theme (only from the exact design size, so
    // a manually enlarged window is left alone). setSize re-enters
    // resized() with the new design size.
    if (isFilmLook && ! wasFilmLook
        && (getWidth() != klangtheme::film::layout::editorWidth
            || getHeight() != klangtheme::film::layout::editorHeight))
        setSize(klangtheme::film::layout::editorWidth,
                klangtheme::film::layout::editorHeight);
    else if (! isFilmLook && wasFilmLook
             && ((getWidth() == klangtheme::film::layout::editorWidth
                  && getHeight() == klangtheme::film::layout::editorHeight)
                 || isLegacyFilmExactSize()))
        setSize(designtokens::editorWidth, designtokens::editorHeight);

    if (saveToState)
        processor.apvts.state.setProperty("theme", currentTheme, nullptr);

    // Entering Film: reset the intro BEFORE applyTheme() so no
    // applyMonitorSettings path can push the stale progress 1.0 into
    // either film effect (first-frame flash on theme switch). The fade-in is
    // one-shot per plug-in instance; reopening the editor window or switching
    // themes later starts at full opacity.
    bool startIntroOnEnter = false;

    if (isFilmLook && ! wasFilmLook)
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
    else if (! isFilmLook && wasFilmLook)
    {
        filmIntroActive = false;
        filmIntroPlayed = false;
        filmIntroProgress = 1.0f;
        filmHaloTarget = 0.0f;
        filmHaloAmount = 0.0f;
        applyFilmHaloNow();
        stopFilmAnimationClock();
        startTimer(150);
    }

    if (saveToState)
        saveGuiState();
}

void MacroSixEditor::applyTheme()
{
    styleComponentForTheme(content);

#if KLANG_VIDEO_THEME
    if (videoBackdrop != nullptr)
    {
        const bool video = polytheme::videoBackground;
        const bool wasVisible = videoBackdrop->isVisible();

        videoBackdrop->setVisible(video);

        // Only start/stop on an actual theme change, so adjusting colours does
        // not restart the clip from the first frame.
        if (video && ! wasVisible)
            videoBackdrop->startPlayback();
        else if (! video && wasVisible)
            videoBackdrop->stopPlayback();

        // A theme switch can re-add children; keep the clip at the back.
        if (video)
            videoBackdrop->toBack();
    }
#endif

    // Per-theme CRT settings: pick up this theme's monitor look before the
    // overlay fills its sliders from the cached values.
    applyMonitorSettings(false);

    if (settingsOverlay != nullptr)
    {
        styleComponentForTheme(*settingsOverlay);
        settingsOverlay->setState(currentTheme, numbersMode, animationMode);
        settingsOverlay->setHighlightColor(polytheme::highlightColor);
        settingsOverlay->setHighlightFollowTextStyle(
            polytheme::highlightFollowTextStyle);
        settingsOverlay->setTextStyle(polytheme::textBrightness * 100.0f,
                                      polytheme::textSaturation * 100.0f,
                                      polytheme::textTintHue);
        settingsOverlay->setBackdropColor(
            polytheme::backdropColor,
            polytheme::themeDefaultBackdropColour(currentTheme));
        settingsOverlay->setMonitorState(monitorOn, monitorCurve, monitorScan,
                                         monitorGlow);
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

    if (modBrowser != nullptr)
        modBrowser->applyTheme();

    if (irBrowser != nullptr)
        irBrowser->applyTheme();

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
    const auto historyCaptionColour =
        atariLook ? dimText : roles::accentStrong();
    undoLabel.setColour(juce::Label::textColourId, historyCaptionColour);
    redoLabel.setColour(juce::Label::textColourId, historyCaptionColour);
    erMixValueLabel.setColour(
        juce::Label::textColourId,
        editorUsesFilmTheme() ? klangtheme::film::whitePrimary()
                              : historyCaptionColour);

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

    applyFilmFonts(*this, editorUsesFilmTheme(), filmFontBackups);

    content.repaint();
    repaint();
}

void MacroSixEditor::applyMonitorSettings(bool saveState)
{
    // Per-theme, like the colour controls: each theme keeps its own CRT look.
    const auto suffix = juce::String(currentTheme);
    const auto defaults = polytheme::themeStyleDefaults(currentTheme);

    // Per-theme, like the colour controls: each theme keeps its own CRT look,
    // including the ON/OFF switch. GPU is always the primary path (CPU is the
    // automatic fallback).
    monitorOn = (bool) processor.apvts.state.getProperty("monitorOn" + suffix,
                                                         defaults.monitorOn);
    monitorCurve = juce::jlimit(
        0.0f, 15.0f,
        (float) (double) processor.apvts.state.getProperty(
            "monitorCurve" + suffix, defaults.monitorCurve));
    monitorScan = (float) (double) processor.apvts.state.getProperty(
        "monitorScan" + suffix, defaults.monitorScan);
    monitorGlow = juce::jlimit(
        0.0f, 50.0f,
        (float) (double) processor.apvts.state.getProperty(
            "monitorGlow" + suffix, defaults.monitorGlow));

    // Film theme: use the film post-process (white glow + static grain) and
    // keep the CRT monitor path off for the selected Film slot.
    const bool film = editorUsesFilmTheme();

    if (film)
    {
        const float grain = klangtheme::film::grain::opacity;
        const float whiteGlow = klangtheme::film::glow::defaultWhiteFactor;

#if KLANG_CRT_GPU
        if (monitorGpu && isShowing())
        {
            ensureGpuMonitorEffect();

            if (monitorGLEffect != nullptr)
            {
                monitorGLEffect->setBackgroundColour(
                    klangtheme::film::colour::bg);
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
                    repaint();
                    return;
                }

                // GL still warming up (context ready != first frame
                // presented): keep the CPU film effect (below) running
                // so the intro fade is visible from the first shown
                // frame; hand over only once a frame was presented.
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
        repaint();
        return;
    }

    filmEffect.setEnabled(false);

#if KLANG_CRT_GPU
    if (monitorGLEffect != nullptr)
        monitorGLEffect->setFilmParameters(false, 0.0f, 0.0f);
#endif

    // Exactly one path may be active: the GPU post-process, the CPU image
    // effect, or nothing at all.
#if KLANG_CRT_GPU
    if (! monitorOn)
    {
        monitorGLEffect.reset();
        setComponentEffect(nullptr);
    }
    else if (monitorGpu)
    {
        // Primary path: one full-screen shader pass over the whole window
        // (page plus every overlay).
        ensureGpuMonitorEffect();

        if (monitorGLEffect != nullptr)
        {
            monitorGLEffect->setBackgroundColour(
                polytheme::background.interpolatedWith(polytheme::outline, 0.30f));
            monitorGLEffect->setAmounts(monitorCurve / 100.0f,
                                        monitorScan / 100.0f,
                                        monitorGlow / 100.0f);
            monitorGLEffect->setEnabled(true);
        }

        setComponentEffect(nullptr);
    }
    else
#endif
    {
        // CPU fallback (and the only path when KLANG_CRT_GPU is off). The
        // effect sits on the editor, so the overlays are warped too.
#if KLANG_CRT_GPU
        monitorGLEffect.reset();
#endif
        const auto bezelColour =
            polytheme::background.interpolatedWith(polytheme::outline, 0.30f);

        monitorEffect.setBackgroundColour(polytheme::background);
        monitorEffect.setBezelColour(bezelColour);
        monitorEffect.setAmounts(monitorCurve / 100.0f, monitorScan / 100.0f,
                                 monitorGlow / 100.0f);
        monitorEffect.setEnabled(monitorOn);
        setComponentEffect(monitorOn ? &monitorEffect : nullptr);
    }

    repaint();

    if (settingsOverlay != nullptr)
        settingsOverlay->setMonitorState(monitorOn, monitorCurve,
                                         monitorScan, monitorGlow);

    if (saveState)
        guiStateDirty = true;
}

#if KLANG_CRT_GPU
void MacroSixEditor::ensureGpuMonitorEffect()
{
    if ((! monitorOn && ! editorUsesFilmTheme()) || ! monitorGpu
        || ! isShowing())
        return;

    if (monitorGLEffect != nullptr)
    {
        // Hand over from the CPU film effect once the GL context is ready
        // AND has presented a frame (the CPU pass keeps showing the intro
        // fade during warmup; context-ready alone precedes the first
        // presented frame by the whole shader-compile/swap phase).
        if (editorUsesFilmTheme() && ! filmGpuSwitched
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

    if (editorUsesFilmTheme())
    {
        monitorGLEffect->setBackgroundColour(klangtheme::film::colour::bg);
        monitorGLEffect->setFilmParameters(
            true, klangtheme::film::grain::opacity,
            klangtheme::film::glow::defaultWhiteFactor);
        monitorGLEffect->setFilmIntro(filmIntroProgress);
        monitorGLEffect->setFilmHalo(filmHaloRectDesign,
                                     filmHaloRectDesign2, filmHaloAmount);
        monitorGLEffect->setEnabled(true);

        // NOTE: the CPU film effect stays attached while the GL context
        // warms up (see the existing-object branch above); handing over
        // immediately would lose the intro fade entirely.

        gpuStartedAt = juce::Time::getMillisecondCounterHiRes();
        return;
    }

    monitorGLEffect->setBackgroundColour(
        polytheme::background.interpolatedWith(polytheme::outline, 0.30f));
    monitorGLEffect->setAmounts(monitorCurve / 100.0f, monitorScan / 100.0f,
                               monitorGlow / 100.0f);
    monitorGLEffect->setEnabled(true);
    gpuStartedAt = juce::Time::getMillisecondCounterHiRes();
}
#endif

void MacroSixEditor::setNumbersMode(int mode, bool saveToState)
{
    numbersMode = juce::jlimit(0, 1, mode);

    if (saveToState)
        processor.apvts.state.setProperty("numbersMode", numbersMode, nullptr);

    applyNumbersMode();

    if (settingsOverlay != nullptr)
        settingsOverlay->setState(currentTheme, numbersMode, animationMode);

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

    if (file.existsAsFile())
        return;

    auto* object = new juce::DynamicObject();
    object->setProperty(
        "_readme",
        "KLANG control tooltips. Add text to any control/parameter ID below. "
        "Keys starting with _ are ignored. Press Rescan Folder in Settings to "
        "reload this file without rebuilding the plugin.");

    for (auto* parameter : processor.getParameters())
        if (auto* withId =
                dynamic_cast<juce::AudioProcessorParameterWithID*>(parameter))
            if (withId->paramID.isNotEmpty())
                object->setProperty(withId->paramID, juce::String());

    static const char* manualKeys[] = {
        "preset", "save", "saveAs", "undo", "redo", "prevPreset",
        "nextPreset", "settings", "latch", "kill", "masterFxSwitch",
        "erEnabled", "compEnabled", "tapeEnabled", "fxTitle", "glide",
        "glideAlways", "seqSync", "seqSteps", "modAdd", "theme",
        "filterSubtype", "lfoFree", "lfoMode", "lfoSync", "lfo2Free",
        "lfo2Mode", "lfo2Sync", "lfo3Free", "lfo3Mode", "lfo3Sync",
        "seqRange", "seqRate", "seqDivision"
    };

    for (auto* key : manualKeys)
        if (! object->hasProperty(key))
            object->setProperty(key, juce::String());

    file.replaceWithText(juce::JSON::toString(juce::var(object), false));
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

    static const juce::String defaultHeading = "THANKS TO THE OPEN SOURCE FROM";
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
            }

            return text;
        },
        std::move(maxWidthProvider));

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
            }

            return textProvider != nullptr ? textProvider() : juce::String();
        },
        std::move(maxWidthProvider), std::move(titleProvider));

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
            registerExplanationAnchor(
                anchor, fallback,
                [this, anchor]
                {
                    const int width = explanationSectionWidthFor(anchor);
                    return width > 0 ? width : designtokens::columnWidth;
                },
                key);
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

void MacroSixEditor::installFactoryThemes()
{
    const auto dir = themeDirectory();

    // Never overwrite an existing theme folder: only fill an empty folder.
    if (! dir.findChildFiles(juce::File::findFiles, true, "*.xml").isEmpty())
        return;

    const char* zipData = KlangThemes::KlangThemes_zip;
    const int size = KlangThemes::KlangThemes_zipSize;

    if (zipData == nullptr || size <= 0)
        return;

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

juce::File MacroSixEditor::themeDirectory() const
{
    auto dir = juce::File::getSpecialLocation(juce::File::userDocumentsDirectory)
                   .getChildFile("KLANG")
                   .getChildFile("Themes");

    dir.createDirectory();
    return dir;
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

    presetBrowser->open(buildPresetTree(presetFiles, presetDirectory()),
                        presetBox.getSelectedId() - 1,
                        getLocalArea(&presetBox, presetBox.getLocalBounds()),
                        editorUsesFilmTheme()
                            ? filmTextLeftX(presetBox,
                                            klangtheme::film::listLayout::presetTextInset)
                            : -1);
}

juce::LookAndFeel* MacroSixEditor::presetContextMenuLookAndFeel()
{
    if (! editorUsesFilmTheme())
        return &editorLookAndFeel();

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
    auto anchor = getLocalArea(&combo, combo.getLocalBounds());

    if (! editorUsesFilmTheme())
    {
        anchor = anchor.getUnion(getLocalArea(
            &filterTypeChoice->previousStepButton(),
            filterTypeChoice->previousStepButton().getLocalBounds()));
        anchor = anchor.getUnion(getLocalArea(
            &filterTypeChoice->nextStepButton(),
            filterTypeChoice->nextStepButton().getLocalBounds()));
    }
    filterBrowser->explanationSectionWidth =
        explanationSectionWidthFor(&combo);
    filterBrowser->open(polyui::buildFilterTree(choice->choices), selected,
                        anchor,
                        editorUsesFilmTheme()
                            ? filmTextLeftX(combo,
                                            klangtheme::film::listLayout::titleTextInset)
                            : -1);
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

    choiceParamId = box.parameterId;

    if (choiceBrowser == nullptr)
    {
        choiceBrowser = std::make_unique<BrowserPopup>();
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

        if (editorUsesFilmTheme() && sectionValueMenu)
            entry.name = entry.name.toUpperCase();

        entry.id = id;
        tree.entries.push_back(std::move(entry));
    }

    choiceBrowser->leftHeaderTitle = choice->getName(64).toUpperCase();
    choiceBrowser->setBounds(overlayAreaBounds());
    // Film uses the general dropdown-width rule in BrowserPopup (at least
    // half a section, otherwise its longest label); no fixed panel override.
    choiceBrowser->setMinimumPanelWidth(
        editorUsesFilmTheme() ? 0 : 0);

    choiceBrowser->explanationSectionWidth =
        explanationSectionWidthFor(&box);
    const int textInset = (int) box.getProperties().getWithDefault(
        "filmTextLeftInset", 0);
    int popupTextInset = textInset;

    // Right-aligned value rows (Filter/Envelope label-left layout) open at
    // their actual text start, exactly like left-aligned value dropdowns.
    if (editorUsesFilmTheme() && box.filmValueDropdown())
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
        editorUsesFilmTheme() ? filmTextLeftX(box, popupTextInset) : -1);
    choiceBrowser->toFront(true);
}

void MacroSixEditor::closeBrowserPopups()
{
    for (auto* browser : { presetBrowser.get(), filterBrowser.get(),
                            modelBrowser.get(), choiceBrowser.get(),
                            modBrowser.get(), irBrowser.get() })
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

    if (editorUsesFilmTheme())
    {
        // Film mod-matrix source/destination lists show every entry (and
        // their folder headings) only with the letters uppercased; keys and
        // ordering stay untouched.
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
    }

    if (modBrowser == nullptr)
    {
        modBrowser = std::make_unique<BrowserPopup>();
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
            [](const BrowserEntry& entry)
        {
            return entry.fullName;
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
        editorUsesFilmTheme() ? filmTextLeftX(box, textInset) : -1);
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
        rememberLoadedPresetFile(selectedPresetFile());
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
    const int dw = editorUsesFilmTheme()
                       ? klangtheme::film::layout::editorWidth
                       : designtokens::editorWidth;
    const int dh = editorUsesFilmTheme()
                       ? klangtheme::film::layout::editorHeight
                       : designtokens::editorHeight;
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
    const int dw = editorUsesFilmTheme()
                       ? klangtheme::film::layout::editorWidth
                       : designtokens::editorWidth;
    const int dh = editorUsesFilmTheme()
                       ? klangtheme::film::layout::editorHeight
                       : designtokens::editorHeight;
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
    const int dw = editorUsesFilmTheme()
                       ? klangtheme::film::layout::editorWidth
                       : designtokens::editorWidth;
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
                editorUsesFilmTheme()
                    ? (double) (klangtheme::film::layout::editorWidth
                                + tutorialDockBaseWidth)
                          / (double) klangtheme::film::layout::editorHeight
                    : (double) (designtokens::editorWidth + tutorialDockBaseWidth)
                          / (double) designtokens::editorHeight);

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
            editorUsesFilmTheme()
                ? (double) klangtheme::film::layout::editorWidth
                      / (double) klangtheme::film::layout::editorHeight
                : (double) designtokens::editorWidth
                      / (double) designtokens::editorHeight);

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

    for (const auto& preset : presetFiles)
        presetDescriptions.push_back(readPresetDescription(preset));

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

    if (settingsOverlay != nullptr)
        settingsOverlay->setMonitorState(monitorOn, monitorCurve, monitorScan,
                                         monitorGlow);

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
                        safeThis->syncAfterHistoryChange();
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

void MacroSixEditor::writePreset(const juce::File& file)
{
    writePreset(file, currentPresetDescription);
}

void MacroSixEditor::writePreset(const juce::File& file,
                                 const juce::String& description,
                                 bool detachTutorial)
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

    if (cleanDescription.isNotEmpty())
        state.setProperty("description", cleanDescription, nullptr);
    else
        state.removeProperty("description", nullptr);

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
    state.setProperty("preset", presetKey(file), nullptr);
    // Presets must not carry the theme; it is part of the plugin/DAW state.
    state.removeProperty("theme", nullptr);
    removePerThemeStyleProperties(state);
    state.removeProperty("numbersMode", nullptr);
    state.removeProperty("animationMode", nullptr);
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

    if (detachTutorial)
    {
        processor.apvts.state.removeProperty("tutorial", nullptr);
        syncTutorialOverlayFromState();
    }

    currentPresetDescription = cleanDescription;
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
                                initialDescription);
    }
    else
    {
        auto display = presetKey(selected);

        if (display.endsWithIgnoreCase(".xml"))
            display = display.dropLastCharacters(4);

        presetDialog->configure("Save Preset:", {}, {}, "Save",
                                nullptr, {}, true, initialDescription, display);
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
                                 const juce::String& description)
    {
        if (presetDialog != nullptr)
            presetDialog->setVisible(false);

        clearSaveDialogState();

        if (! saveAsMode)
        {
            if (selected.existsAsFile())
                writePreset(selected, description);

            return;
        }

        if (isTutorialFolderKey(folderKey))
            return;

        const auto name = sanitizePresetFileName(raw);

        if (name.isEmpty())
            return;

        const auto file =
            presetFolderFor(folderKey).getChildFile(name + ".xml");
        writePreset(file, description, true);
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
    setBool("saveDialogCreatingFolder", dialogState.creatingFolder);
    setInt("saveDialogFocus", dialogState.focusTarget);
    setInt("saveDialogNameCaret", dialogState.nameCaret);
    setInt("saveDialogDescriptionCaret", dialogState.descriptionCaret);
    setInt("saveDialogNewFolderCaret", dialogState.newFolderCaret);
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
                                               const juce::String&)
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
    if (! editorUsesFilmTheme())
        return;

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
    if (! editorUsesFilmTheme())
        return;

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
    if (editorUsesFilmTheme() && ! filmIntroPlayed && ! filmIntroActive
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
    if (editorUsesFilmTheme() && isShowing() && isVisible()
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

    if ((monitorOn || editorUsesFilmTheme()) && monitorGpu
        && monitorGLEffect != nullptr)
    {
        const double now = juce::Time::getMillisecondCounterHiRes();

        if (! isShowing())
            gpuStartedAt = 0.0;
        else if (gpuStartedAt <= 0.0)
            gpuStartedAt = now;
        else if ((! monitorGLEffect->isContextReady()
                  || (editorUsesFilmTheme()
                      && ! monitorGLEffect->hasPresentedFrame()))
                 && now - gpuStartedAt > 2000.0)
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
#endif

    syncModMatrixSlots();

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

    const bool lfoFree =
        processor.apvts.getRawParameterValue("lfoFree")->load() > 0.5f;
    const bool synced =
        (int)processor.apvts.getRawParameterValue("lfoSync")->load() == 1
        && !lfoFree;

    lfoSyncButton.setEnabled(!lfoFree);
    lfoSyncButton.setAlpha(lfoFree && ! editorUsesFilmTheme() ? 0.4f : 1.0f);

    const bool lfo2Free =
        processor.apvts.getRawParameterValue("lfo2Free")->load() > 0.5f;
    const bool lfo2Synced =
        (int)processor.apvts.getRawParameterValue("lfo2Sync")->load() == 1
        && !lfo2Free;
    lfo2SyncButton.setEnabled(!lfo2Free);
    lfo2SyncButton.setAlpha(lfo2Free && ! editorUsesFilmTheme() ? 0.4f : 1.0f);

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

    const bool lfo3Free =
        processor.apvts.getRawParameterValue("lfo3Free")->load() > 0.5f;
    const bool lfo3Synced =
        (int)processor.apvts.getRawParameterValue("lfo3Sync")->load() == 1
        && !lfo3Free;
    lfo3SyncButton.setEnabled(!lfo3Free);
    lfo3SyncButton.setAlpha(lfo3Free && ! editorUsesFilmTheme() ? 0.4f : 1.0f);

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

    // Re-apply the global GUI style after a host state restore before reading
    // the theme from the state, so a project saved in another theme does not
    // flash or stick as Dark.
    syncPresetSelection();

    const int savedTheme =
        (int)processor.apvts.state.getProperty("theme",
                                               polytheme::themeMidDark);

    if (savedTheme != currentTheme)
        setTheme(savedTheme, false);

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
        // Closed Film model title: short Braids codes get the "Model: "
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

    if (editorUsesFilmTheme())
    {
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
    }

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
            const auto fallback = macroSlotTitleText[(size_t)slot];
            knob->onDragText = [this, slot, title, fallback](
                                   const juce::String& valueText)
            {
                // Film macro rows label with the macro description (e.g.
                // "NOTCH WIDTH"); V05 shows the macro title ("TIMBRE").
                const juce::String rest =
                    editorUsesFilmTheme()
                        ? macroSlotDescription[(size_t) slot]
                              .getText()
                              .toUpperCase()
                        : fallback;

                if (editorUsesFilmTheme())
                    updateFilmSliderLabel(*title, rest, valueText);
                else
                    title->setText(valueText.isEmpty() ? rest : valueText,
                                   juce::dontSendNotification);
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
                    : juce::String("Adds filtered white noise to the signal."),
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
    if (editorUsesFilmTheme() && ! filmIntroPlayed && ! filmIntroActive
        && isShowing() && isVisible())
        startFilmIntro();

#if KLANG_VIDEO_THEME
    // The video backdrop covers the window in that theme; black underneath
    // avoids a flash while the first frame is decoded.
    g.fillAll(videoBackdrop != nullptr && videoBackdrop->isVisible()
                  ? juce::Colours::black
                  : background);
#else
    g.fillAll(background);
#endif
}

void MacroSixEditor::paintOverChildren(juce::Graphics& g)
{
    if (! tabFocusVisible)
        return;

    auto* target = tabFocusTarget.getComponent();

    if (target == nullptr || ! target->isVisible() || ! target->isEnabled())
        return;

    auto r = getLocalArea(target, target->getLocalBounds());

    if (target == &presetBox)
    {
        // The preset field starts under the prev/next buttons so its text
        // inset lands 7 px after them; trim the focus outline left edge to a
        // clean gap after the next-preset button instead of crossing it.
        const auto nextRight = getLocalArea(
            &nextPresetButton, nextPresetButton.getLocalBounds()).getRight();
        r.setLeft(juce::jmax(r.getX(), nextRight + 3));
    }

    if (r.isEmpty())
        return;

    g.setColour(juce::Colours::white.withAlpha(0.82f));
    g.drawRect(r.expanded(2), 2);
}

juce::Component* MacroSixEditor::tabFocusRoot() const
{
    if (settingsOverlay != nullptr && settingsOverlay->isVisible())
        return settingsOverlay.get();

    if (masterFxOverlay != nullptr && masterFxOverlay->isVisible())
        return masterFxOverlay.get();

    if (tutorialOverlay != nullptr && tutorialOverlay->isVisible())
        return tutorialOverlay.get();

    return const_cast<MacroSixContent*>(&content);
}

void MacroSixEditor::collectTabTargets(juce::Component& root,
                                       std::vector<juce::Component*>& out)
{
    const auto isFocusable = [](juce::Component& c)
    {
        if (dynamic_cast<MacroSixKnob*>(&c) != nullptr
            || dynamic_cast<MacroSixChoice*>(&c) != nullptr
            || dynamic_cast<MacroSixToggle*>(&c) != nullptr
            || dynamic_cast<FilterSubtypeChoice*>(&c) != nullptr
            || dynamic_cast<SectionTitleSwitch*>(&c) != nullptr
            || dynamic_cast<SectionPageSwitch*>(&c) != nullptr
            || dynamic_cast<ModSlotSwitch*>(&c) != nullptr)
            return true;

        if (dynamic_cast<juce::Button*>(&c) != nullptr
            || dynamic_cast<juce::ComboBox*>(&c) != nullptr
            || dynamic_cast<juce::Slider*>(&c) != nullptr)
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
                  const auto keyFor = [rootIsContent](const juce::Rectangle<int>& r)
                  {
                      if (! rootIsContent)
                          return std::array<int, 4>{ 0, 0, r.getY(), r.getX() };

                      const bool header = r.getY() < 70;
                      if (header)
                          return std::array<int, 4>{ 0, 0, 0, r.getX() };

                      const int column = juce::jlimit(0, 4, (r.getX() - 24) / 270);
                      return std::array<int, 4>{ 1, column, r.getY(), r.getX() };
                  };
                  return keyFor(ra) < keyFor(rb);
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

    if (auto* peer = getPeer(); peer != nullptr && peer->isFocused())
        content.grabKeyboardFocus();

    repaint();
    return true;
}

bool MacroSixEditor::dispatchTabFocusKey(const juce::KeyPress& key)
{
    if (! tabFocusVisible)
        return false;

    auto* target = tabFocusTarget.getComponent();

    if (target == nullptr || ! target->isVisible() || ! target->isEnabled())
        return false;

    int delta = 0;

    if (polyui::arrowKeyDelta(key, delta))
        return polyui::dispatchArrowKeyToControl(target, key, delta);

    if (key.getKeyCode() == juce::KeyPress::returnKey
        || key.getKeyCode() == juce::KeyPress::spaceKey)
    {
        if (auto* button = dynamic_cast<juce::Button*>(target))
        {
            button->triggerClick();
            return true;
        }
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
    if (! editorUsesFilmTheme() || modelChoice == nullptr)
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

    for (auto* browser : { presetBrowser.get(), filterBrowser.get(),
                           modelBrowser.get(), choiceBrowser.get(),
                           modBrowser.get(), irBrowser.get() })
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

    // A focused descendant of content (e.g. a clicked dropdown) keeps its own
    // focus-based arrow handling; content still receives bubbling key events.
    if (focused != nullptr && content.isParentOf(focused))
        return;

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
    if (isVisible() && editorUsesFilmTheme())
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
        // so shader compilation overlaps the host window opening.
#if KLANG_CRT_GPU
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

        if (editorUsesFilmTheme() && ! filmIntroPlayed)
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

#if KLANG_VIDEO_THEME
    if (videoBackdrop == nullptr)
        return;

    if (isVisible() && polytheme::videoBackground)
        videoBackdrop->startPlayback();
    else
        videoBackdrop->stopPlayback();
#endif
}

void MacroSixEditor::startFilmIntro()
{
    if (! editorUsesFilmTheme() || ! isShowing() || ! isVisible())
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
    // redraws. The CPU path still needs it.
    if (filmEffect.isEnabled() && ! filmGpuSwitched && isShowing())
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
    if (! editorUsesFilmTheme())
        return;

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
    filmEffect.setDropdownHalo(filmHaloRectDesign, filmHaloRectDesign2,
                               filmHaloAmount);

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
    // The KLANG-Film test VST keeps its own GUI state file so theme/number/
    // animation choices never touch the regular KLANG VST's gui-state.json.
#if KLANG_FILM_TEST
    return uiSectionFile("gui-state-film.json");
#else
    return uiSectionFile("gui-state.json");
#endif
}

void MacroSixEditor::loadGuiState()
{
    auto file = guiStateFile();

    if (! file.existsAsFile())
        return;

    const auto parsed = juce::JSON::parse(file);
    auto* obj = parsed.getDynamicObject();

    if (obj == nullptr)
        return;

    const auto versionValue = obj->getProperty("version");
    const int version = versionValue.isVoid() ? 1 : (int) versionValue;

    auto apply = [this, obj](const juce::String& key)
    {
        const auto value = obj->getProperty(key);

        if (! value.isVoid())
            processor.apvts.state.setProperty(key, value, nullptr);
    };

    if (version < 4)
    {
        // Version 4 introduced the Paper theme as slot 1; Terminal, Atari and
        // Inverse were removed by later schemas, leaving only the optional
        // Video theme (old slot 4 -> new slot 2). Remap the active theme and
        // every per-theme value.
        static const char* styleNames[] = {
            "highlightColor", "highlightFollowTextStyle", "textBrightness",
            "textSaturation", "textTint", "backdropColor",
            "backdropBrightness", "backdropSaturation", "backdropTint"
        };
        static const char* monitorNames[] = {
            "monitorCurve", "monitorScan", "monitorGlow"
        };
        static const char* allNames[] = {
            "highlightColor", "highlightFollowTextStyle", "textBrightness",
            "textSaturation", "textTint", "backdropColor",
            "backdropBrightness", "backdropSaturation", "backdropTint",
            "monitorCurve", "monitorScan", "monitorGlow"
        };

        auto& state = processor.apvts.state;

        for (int slot = 0; slot < 5; ++slot)
            for (const char* name : allNames)
                state.removeProperty(juce::String(name) + juce::String(slot),
                                     nullptr);

        // Old slot -> new slot. Old 1 (Terminal), old 2 (Atari) and old 3
        // (Inverse) are dropped; Video only survives when compiled in.
        const int videoSlot =
            polytheme::themeCount() > polytheme::themeVideo ? polytheme::themeVideo
                                                            : -1;
        const int slotMap[5] = { 0, -1, -1, -1, videoSlot };
        const bool dropLegacyDarkStyle = version < 3;

        for (int oldSlot = 0; oldSlot < 5; ++oldSlot)
        {
            const int newSlot = slotMap[oldSlot];

            if (newSlot < 0)
                continue;

            const auto oldSuffix = juce::String(oldSlot);
            const auto newSuffix = juce::String(newSlot);

            if (! (dropLegacyDarkStyle && newSlot == 0))
            {
                for (const char* name : styleNames)
                {
                    const auto value =
                        obj->getProperty(juce::String(name) + oldSuffix);

                    if (! value.isVoid())
                        state.setProperty(juce::String(name) + newSuffix,
                                          value, nullptr);
                }
            }

            for (const char* name : monitorNames)
            {
                const auto value =
                    obj->getProperty(juce::String(name) + oldSuffix);

                if (! value.isVoid())
                    state.setProperty(juce::String(name) + newSuffix, value,
                                      nullptr);
            }
        }

        const auto oldThemeValue = obj->getProperty("theme");

        if (! oldThemeValue.isVoid())
        {
            const int oldTheme = (int) oldThemeValue;
            int newTheme = 0;

            if (oldTheme == 4
                && polytheme::themeCount() > polytheme::themeVideo)
                newTheme = polytheme::themeVideo;

            state.setProperty("theme", newTheme, nullptr);
        }

        apply("numbersMode");

        // The old global CRT monitor flag belonged to the classic Terminal
        // theme, which no longer exists; the remaining themes start with their
        // own defaults.

        // Move the legacy per-slot default XML files: only old Video (slot 4)
        // survives as the optional new slot 2; old Terminal/Atari/Inverse
        // defaults (1.xml, 2.xml, 3.xml) are dropped. Paper starts fresh.
        auto defaultsDir = uiSectionFile("theme-defaults");

        if (defaultsDir.isDirectory())
        {
            for (const char* obsolete : { "1.xml", "2.xml", "3.xml" })
            {
                const auto obsoleteFile = defaultsDir.getChildFile(obsolete);

                if (obsoleteFile.existsAsFile())
                    obsoleteFile.deleteFile();
            }

            const auto oldFour = defaultsDir.getChildFile("4.xml");

            if (oldFour.existsAsFile())
                oldFour.moveFileTo(defaultsDir.getChildFile("3.xml"));
        }

        return;
    }

    apply("theme");
    apply("numbersMode");
    apply("animationMode");
    apply("filterAnim");
    apply("filterEnvAnim");
    apply("auxEnvAnim");
    apply("ampEnvAnim");

    for (int i = 0; i < polytheme::themeCount(); ++i)
    {
        const auto suffix = juce::String(i);

        apply("monitorOn" + suffix);
        apply("highlightColor" + suffix);
        apply("highlightFollowTextStyle" + suffix);
        apply("textBrightness" + suffix);
        apply("textSaturation" + suffix);
        apply("textTint" + suffix);
        apply("backdropColor" + suffix);
        apply("backdropBrightness" + suffix);
        apply("backdropSaturation" + suffix);
        apply("backdropTint" + suffix);
        apply("monitorCurve" + suffix);
        apply("monitorScan" + suffix);
        apply("monitorGlow" + suffix);
    }

    if (version < 6)
    {
        // Schema 6 changes the Paper ink from near-black (#211F1C) to the
        // warm grey #6D6962. Saved styles still carrying the old factory
        // highlight follow the new default.
        const auto key = "highlightColor" + juce::String(polytheme::themePaper);
        const auto stored = processor.apvts.state.getProperty(key);

        if (stored.isVoid()
            || stored.toString().equalsIgnoreCase("211f1c"))
            processor.apvts.state.setProperty(key, "6d6962", nullptr);
    }

    if (version < 7)
    {
        // Schema 7 removes the Atari theme: old slot 3 is dropped and the
        // optional Video slot moves from 4 to 3. An active Atari choice falls
        // back to Dark; an active Video choice follows the new slot (or Dark
        // when the video theme is not compiled in).
        static const char* names[] = {
            "highlightColor", "highlightFollowTextStyle", "textBrightness",
            "textSaturation", "textTint", "backdropColor",
            "backdropBrightness", "backdropSaturation", "backdropTint",
            "monitorOn", "monitorCurve", "monitorScan", "monitorGlow"
        };
        auto& state = processor.apvts.state;

        for (const char* name : names)
        {
            const auto base = juce::String(name);
            state.removeProperty(base + "3", nullptr);
            state.removeProperty(base + "4", nullptr);

            const auto oldVideo = obj->getProperty(base + "4");

            if (! oldVideo.isVoid())
                state.setProperty(base + "3", oldVideo, nullptr);
        }

        const int oldTheme = (int) state.getProperty("theme", 0);

        if (oldTheme == 3)
            state.setProperty("theme", 0, nullptr);
        else if (oldTheme == 4)
            state.setProperty(
                "theme",
                polytheme::themeCount() > polytheme::themeVideo
                    ? polytheme::themeVideo : 0,
                nullptr);

        auto defaultsDir = uiSectionFile("theme-defaults");

        if (defaultsDir.isDirectory())
        {
            const auto oldAtari = defaultsDir.getChildFile("3.xml");

            if (oldAtari.existsAsFile())
                oldAtari.deleteFile();

            const auto oldVideo = defaultsDir.getChildFile("4.xml");

            if (oldVideo.existsAsFile())
            {
                const auto dest = defaultsDir.getChildFile("3.xml");

                if (dest.existsAsFile())
                    dest.deleteFile();

                oldVideo.moveFileTo(dest);
            }
        }
    }

    if (version < 8)
    {
        // Schema 8 removes the Terminal theme: old slot 2 is dropped and the
        // optional Video slot moves from 3 to 2. An active Terminal choice
        // falls back to Dark; an active Video choice follows the new slot (or
        // Dark when the video theme is not compiled in).
        static const char* names[] = {
            "highlightColor", "highlightFollowTextStyle", "textBrightness",
            "textSaturation", "textTint", "backdropColor",
            "backdropBrightness", "backdropSaturation", "backdropTint",
            "monitorOn", "monitorCurve", "monitorScan", "monitorGlow"
        };
        auto& state = processor.apvts.state;

        for (const char* name : names)
        {
            const auto base = juce::String(name);
            state.removeProperty(base + "2", nullptr);
            state.removeProperty(base + "3", nullptr);

            const auto oldVideo = obj->getProperty(base + "3");

            if (! oldVideo.isVoid())
                state.setProperty(base + "2", oldVideo, nullptr);
        }

        const int oldTheme = (int) state.getProperty("theme", 0);

        if (oldTheme == 2)
            state.setProperty("theme", 0, nullptr);
        else if (oldTheme == 3)
            state.setProperty(
                "theme",
                polytheme::themeCount() > polytheme::themeVideo
                    ? polytheme::themeVideo : 0,
                nullptr);

        auto defaultsDir = uiSectionFile("theme-defaults");

        if (defaultsDir.isDirectory())
        {
            const auto oldTerminal = defaultsDir.getChildFile("2.xml");

            if (oldTerminal.existsAsFile())
                oldTerminal.deleteFile();

            const auto oldVideo = defaultsDir.getChildFile("3.xml");

            if (oldVideo.existsAsFile())
            {
                const auto dest = defaultsDir.getChildFile("2.xml");

                if (dest.existsAsFile())
                    dest.deleteFile();

                oldVideo.moveFileTo(dest);
            }
        }
    }

    if (version < 9)
    {
        // Schema 9 adds the Mid-Dark theme as slot 2 (between Dark 0 and
        // Cream 1) and moves the optional Video theme from old slot 2 to slot
        // 3. Cream keeps its slot and stays untouched; Mid-Dark starts with
        // its factory defaults.
        static const char* names[] = {
            "highlightColor", "highlightFollowTextStyle", "textBrightness",
            "textSaturation", "textTint", "backdropColor",
            "backdropBrightness", "backdropSaturation", "backdropTint",
            "monitorOn", "monitorCurve", "monitorScan", "monitorGlow"
        };
        auto& state = processor.apvts.state;
        const bool hasVideo =
            polytheme::themeCount() > polytheme::themeVideo;

        for (const char* name : names)
        {
            const auto base = juce::String(name);
            const auto oldVideo = state.getProperty(base + "2");

            state.removeProperty(base + "3", nullptr);

            if (hasVideo && ! oldVideo.isVoid())
                state.setProperty(base + "3", oldVideo, nullptr);

            state.removeProperty(base + "2", nullptr);
        }

        const int oldTheme = (int) state.getProperty("theme", 0);
        int newTheme = oldTheme;

        if (oldTheme == 2)
            newTheme = hasVideo ? polytheme::themeVideo : polytheme::themeDark;
        else if (oldTheme == 3 && ! hasVideo)
            newTheme = polytheme::themeDark;

        state.setProperty("theme", newTheme, nullptr);

        auto defaultsDir = uiSectionFile("theme-defaults");

        if (defaultsDir.isDirectory())
        {
            const auto oldVideo = defaultsDir.getChildFile("2.xml");

            if (oldVideo.existsAsFile())
            {
                if (hasVideo)
                {
                    const auto dest = defaultsDir.getChildFile("3.xml");

                    if (dest.existsAsFile())
                        dest.deleteFile();

                    oldVideo.moveFileTo(dest);
                }
                else
                {
                    oldVideo.deleteFile();
                }
            }
            else if (! hasVideo)
            {
                const auto obsolete = defaultsDir.getChildFile("3.xml");

                if (obsolete.existsAsFile())
                    obsolete.deleteFile();
            }
        }
    }

    applyGraphAnimationSettings();
}

void MacroSixEditor::saveGuiState()
{
    auto* root = new juce::DynamicObject();
    root->setProperty("version", 9);
    root->setProperty("theme", currentTheme);
    root->setProperty("numbersMode", numbersMode);
    root->setProperty("animationMode", animationMode);
    root->setProperty("filterAnim",
                      (bool) processor.apvts.state.getProperty("filterAnim",
                                                              false));
    root->setProperty("filterEnvAnim",
                      (bool) processor.apvts.state.getProperty("filterEnvAnim",
                                                              false));
    root->setProperty("auxEnvAnim",
                      (bool) processor.apvts.state.getProperty("auxEnvAnim",
                                                              false));
    root->setProperty("ampEnvAnim",
                      (bool) processor.apvts.state.getProperty("ampEnvAnim",
                                                              false));

    auto read = [this](const juce::String& key, double fallback)
    {
        return (double) processor.apvts.state.getProperty(key, fallback);
    };
    auto readString = [this](const juce::String& key,
                             const juce::String& fallback)
    {
        const auto value = processor.apvts.state.getProperty(key);
        return value.isVoid() ? fallback : value.toString();
    };

    for (int i = 0; i < polytheme::themeCount(); ++i)
    {
        const auto suffix = juce::String(i);
        const auto defaults = polytheme::themeStyleDefaults(i);

        root->setProperty(
            "highlightColor" + suffix,
            readString("highlightColor" + suffix,
                       polytheme::colourToHexString(
                           polytheme::themeDefaultHighlightColour(i))));
        root->setProperty(
            "highlightFollowTextStyle" + suffix,
            (bool) processor.apvts.state.getProperty(
                "highlightFollowTextStyle" + suffix,
                defaults.highlightFollowTextStyle));
        root->setProperty("textBrightness" + suffix,
                          read("textBrightness" + suffix,
                               defaults.textBrightness));
        root->setProperty("textSaturation" + suffix,
                          read("textSaturation" + suffix,
                               defaults.textSaturation));
        root->setProperty("textTint" + suffix,
                          read("textTint" + suffix, defaults.textTint));
        root->setProperty(
            "backdropColor" + suffix,
            polytheme::colourToHexString(
                resolveBackdropColour(processor.apvts.state, i, false)));

        root->setProperty("monitorOn" + suffix,
                          (bool) processor.apvts.state.getProperty(
                              "monitorOn" + suffix, defaults.monitorOn));
        root->setProperty("monitorCurve" + suffix,
                          read("monitorCurve" + suffix,
                               defaults.monitorCurve));
        root->setProperty("monitorScan" + suffix,
                          read("monitorScan" + suffix,
                               defaults.monitorScan));
        root->setProperty("monitorGlow" + suffix,
                          juce::jlimit(0.0, 50.0,
                                       read("monitorGlow" + suffix,
                                            defaults.monitorGlow)));
    }

    auto file = guiStateFile();
    file.getParentDirectory().createDirectory();
    file.replaceWithText(juce::JSON::toString(juce::var(root), true));
}

void MacroSixEditor::loadThemePaletteOverrides()
{
    auto& overrides = klangtheme::paletteOverrides();

    for (auto& entry : overrides)
        entry.clear();

    const auto file = uiSectionFile("theme-palettes.json");

    const auto colourHex = [](juce::Colour colour)
    {
        auto hex = polytheme::colourToHexString(colour);

        if (colour.getAlpha() < 255)
            hex = juce::String::toHexString((int) colour.getAlpha())
                      .paddedLeft('0', 2)
                  + hex;

        return hex.toLowerCase();
    };

    if (! file.existsAsFile())
    {
        // First start: write a complete, editable palette template with the
        // current factory values. Colour tweaks only need a Rescan afterwards.
        auto* root = new juce::DynamicObject();
        root->setProperty("version", 1);
        root->setProperty(
            "note",
            "Per-theme V05 colour slots (hex RRGGBB or AARRGGBB). "
            "Edit, then Settings > USER FOLDER > Rescan Folder.");

        auto writeTheme =
            [&colourHex](
                juce::DynamicObject& obj,
                std::initializer_list<std::pair<const char*, juce::Colour>> colours)
        {
            for (const auto& [key, colour] : colours)
                obj.setProperty(key, colourHex(colour));
        };

        auto* themes = new juce::DynamicObject();

        auto* dark = new juce::DynamicObject();
        writeTheme(
            *dark,
            { { "bg", klangtheme::base::bg::saturnBlack },
              { "topbar", klangtheme::base::surface::topbar },
              { "panel", klangtheme::base::surface::panel },
              { "controlWell", klangtheme::base::surface::controlWell },
              { "controlCap", klangtheme::base::surface::controlCap },
              { "overlay", klangtheme::base::surface::overlay },
              { "hairline", klangtheme::base::border::hairline },
              { "capEdge", klangtheme::base::border::capEdge },
              { "bevelTop", klangtheme::base::border::bevelTop },
              { "wellInner", klangtheme::base::border::wellInner },
              { "dashed", klangtheme::base::border::dashed },
              { "textPrimary", klangtheme::base::text::primaryWhite },
              { "textLabel", klangtheme::base::text::labelGray },
              { "textMuted", klangtheme::base::text::mutedGray },
              { "knobPointerDim", klangtheme::base::text::mutedGray },
              { "tickScale", klangtheme::base::tick::scale },
              { "accentRed", klangtheme::base::accent::red },
              { "accentRedMuted", klangtheme::base::accent::redMuted },
              { "indicatorInk", klangtheme::base::indicator::ink },
              { "scopeBg", klangtheme::base::scope::bg },
              { "scopeGrid", klangtheme::base::scope::gridZero },
              { "scopeTrace", klangtheme::base::scope::trace },
              { "contactShadow", klangtheme::base::fader::contactShadow },
              { "segBed", klangtheme::base::segmented::bed },
              { "segInactiveFill", klangtheme::base::segmented::inactiveFill },
              { "segInactiveBorder", klangtheme::base::segmented::inactiveBorder },
              { "segInactiveText", klangtheme::base::segmented::inactiveText },
              { "segActiveFill", klangtheme::base::segmented::activeFill },
              { "segActiveBorder", klangtheme::base::segmented::activeBorder },
              { "segActiveText", klangtheme::base::segmented::activeText },
              { "rowHighlight", klangtheme::base::list::rowHighlight } });
        themes->setProperty("dark", juce::var(dark));

        auto* cream = new juce::DynamicObject();
        writeTheme(
            *cream,
            { { "bg", klangtheme::paper::bg },
              { "topbar", klangtheme::paper::topbar },
              { "panel", klangtheme::paper::panel },
              { "controlWell", klangtheme::paper::controlWell },
              { "controlCap", klangtheme::paper::controlCap },
              { "overlay", klangtheme::paper::overlay },
              { "hairline", klangtheme::paper::hairline },
              { "capEdge", klangtheme::paper::capEdge },
              { "bevelTop", klangtheme::paper::bevelTop },
              { "wellInner", klangtheme::paper::wellInner },
              { "dashed", klangtheme::paper::dashed },
              { "textPrimary", klangtheme::paper::primaryWhite },
              { "textLabel", klangtheme::paper::labelGray },
              { "textMuted", klangtheme::paper::mutedGray },
              { "knobPointerDim", klangtheme::paper::knobPointerDim },
              { "tickScale", klangtheme::paper::tickScale },
              { "accentRed", klangtheme::paper::accentRed },
              { "accentRedMuted", klangtheme::paper::accentRedMuted },
              { "indicatorInk", klangtheme::paper::indicatorInk },
              { "scopeBg", klangtheme::paper::scopeBg },
              { "scopeGrid", klangtheme::paper::scopeGrid },
              { "scopeTrace", klangtheme::paper::scopeTrace },
              { "contactShadow", klangtheme::paper::contactShadow },
              { "segBed", klangtheme::paper::segBed },
              { "segInactiveFill", klangtheme::paper::segInactiveFill },
              { "segInactiveBorder", klangtheme::paper::segInactiveBorder },
              { "segInactiveText", klangtheme::paper::segInactiveText },
              { "segActiveFill", klangtheme::paper::segActiveFill },
              { "segActiveBorder", klangtheme::paper::segActiveBorder },
              { "segActiveText", klangtheme::paper::segActiveText },
              { "rowHighlight", klangtheme::paper::list::rowHighlight } });
        themes->setProperty("cream", juce::var(cream));

        auto* midDark = new juce::DynamicObject();
        writeTheme(
            *midDark,
            { { "bg", klangtheme::midDark::bg },
              { "topbar", klangtheme::midDark::topbar },
              { "panel", klangtheme::midDark::panel },
              { "controlWell", klangtheme::midDark::controlWell },
              { "controlCap", klangtheme::midDark::controlCap },
              { "overlay", klangtheme::midDark::overlay },
              { "hairline", klangtheme::midDark::hairline },
              { "capEdge", klangtheme::midDark::capEdge },
              { "bevelTop", klangtheme::midDark::bevelTop },
              { "wellInner", klangtheme::midDark::wellInner },
              { "dashed", klangtheme::midDark::dashed },
              { "textPrimary", klangtheme::midDark::primaryWhite },
              { "textLabel", klangtheme::midDark::labelGray },
              { "textMuted", klangtheme::midDark::mutedGray },
              { "knobPointerDim", klangtheme::midDark::knobPointerDim },
              { "tickScale", klangtheme::midDark::tickScale },
              { "accentRed", klangtheme::midDark::accentRed },
              { "accentRedMuted", klangtheme::midDark::accentRedMuted },
              { "indicatorInk", klangtheme::midDark::indicatorInk },
              { "scopeBg", klangtheme::midDark::scopeBg },
              { "scopeGrid", klangtheme::midDark::scopeGrid },
              { "scopeTrace", klangtheme::midDark::scopeTrace },
              { "contactShadow", klangtheme::midDark::contactShadow },
              { "segBed", klangtheme::midDark::segBed },
              { "segInactiveFill", klangtheme::midDark::segInactiveFill },
              { "segInactiveBorder", klangtheme::midDark::segInactiveBorder },
              { "segInactiveText", klangtheme::midDark::segInactiveText },
              { "segActiveFill", klangtheme::midDark::segActiveFill },
              { "segActiveBorder", klangtheme::midDark::segActiveBorder },
              { "segActiveText", klangtheme::midDark::segActiveText },
              { "rowHighlight", klangtheme::midDark::list::rowHighlight } });
        themes->setProperty("midDark", juce::var(midDark));

        root->setProperty("themes", juce::var(themes));
        file.getParentDirectory().createDirectory();
        file.replaceWithText(juce::JSON::toString(juce::var(root), false));
        return;
    }

    const auto parsed = juce::JSON::parse(file);
    auto* root = parsed.getDynamicObject();

    if (root == nullptr)
        return;

    auto* themes = root->getProperty("themes").getDynamicObject();

    if (themes == nullptr)
        return;

    const auto parseColour = [](const juce::String& raw,
                                juce::Colour& result) -> bool
    {
        auto text = raw.trim().removeCharacters("#").trim();

        if (text.length() != 6 && text.length() != 8)
            return false;

        for (int i = 0; i < text.length(); ++i)
        {
            const auto c = text[i];

            if (! ((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f')
                   || (c >= 'A' && c <= 'F')))
                return false;
        }

        const auto value = (juce::uint32) text.getHexValue32();
        result = text.length() == 6 ? juce::Colour(0xff000000u | value)
                                    : juce::Colour(value);
        return true;
    };

    const auto loadTheme = [&](const char* name, int slot)
    {
        auto* obj = themes->getProperty(name).getDynamicObject();

        if (obj == nullptr)
            return;

        for (const auto& entry : obj->getProperties())
        {
            juce::Colour colour;

            if (parseColour(entry.value.toString(), colour))
                overrides[(size_t) slot][entry.name.toString().toStdString()] = colour;
        }
    };

    loadTheme("dark", 0);
    loadTheme("cream", 1);
    loadTheme("midDark", 2);
}

void MacroSixEditor::showLoadThemeDialog()
{
    const int themeIndex = currentTheme;
    themeFileChooser = std::make_unique<juce::FileChooser>(
        "Load Theme", themeDirectory(), "*.xml", true, false, this);
    juce::Component::SafePointer<MacroSixEditor> safeThis(this);
    themeFileChooser->launchAsync(
        juce::FileBrowserComponent::openMode
            | juce::FileBrowserComponent::canSelectFiles,
        [safeThis, themeIndex](const juce::FileChooser& chooser)
        {
            if (safeThis == nullptr)
                return;

            const auto file = chooser.getResult();

            if (file == juce::File())
                return;

            safeThis->loadThemeFromFile(themeIndex, file);
        });
}

void MacroSixEditor::showSaveThemeDialog()
{
    const int themeIndex = currentTheme;
    const auto suggested =
        themeDirectory().getChildFile(themeSlotName(themeIndex) + ".xml");
    themeFileChooser = std::make_unique<juce::FileChooser>(
        "Save Theme", suggested, "*.xml", true, false, this);
    juce::Component::SafePointer<MacroSixEditor> safeThis(this);
    themeFileChooser->launchAsync(
        juce::FileBrowserComponent::saveMode
            | juce::FileBrowserComponent::canSelectFiles
            | juce::FileBrowserComponent::warnAboutOverwriting,
        [safeThis, themeIndex](const juce::FileChooser& chooser)
        {
            if (safeThis == nullptr)
                return;

            auto file = chooser.getResult();

            if (file == juce::File())
                return;

            if (file.getFileExtension().isEmpty())
                file = file.withFileExtension(".xml");

            safeThis->saveThemeToFile(themeIndex, file);
        });
}

juce::File MacroSixEditor::themeDefaultFile(int themeIndex) const
{
    return uiSectionFile("theme-defaults")
        .getChildFile(juce::String(polytheme::clampTheme(themeIndex)) + ".xml");
}

std::unique_ptr<juce::XmlElement> MacroSixEditor::createThemeXml(int themeIndex)
{
    const int index = polytheme::clampTheme(themeIndex);
    const auto suffix = juce::String(index);
    const auto defaults = polytheme::themeStyleDefaults(index);
    auto& state = processor.apvts.state;

    const auto readDouble = [&state, &suffix](const char* name, double fallback)
    {
        return (double) state.getProperty(juce::String(name) + suffix, fallback);
    };
    const auto readString = [&state, &suffix](const char* name,
                                              const juce::String& fallback)
    {
        const auto value = state.getProperty(juce::String(name) + suffix);
        return value.isVoid() ? fallback : value.toString();
    };

    auto xml = std::make_unique<juce::XmlElement>("KLANGTheme");
    // Version 2 marks a theme written for the V05 Dark slot; older slot 0
    // defaults carry the previous dark palette styling.
    xml->setAttribute("version", themeUsesNewLook(index) ? 2 : 1);
    xml->setAttribute("slot", themeSlotName(index));
    xml->setAttribute(
        "highlightColor",
        readString("highlightColor",
                   polytheme::colourToHexString(
                       polytheme::themeDefaultHighlightColour(index))));
    xml->setAttribute(
        "highlightFollowTextStyle",
        (bool) state.getProperty(juce::String("highlightFollowTextStyle") + suffix,
                                 defaults.highlightFollowTextStyle)
            ? 1
            : 0);
    xml->setAttribute("textBrightness",
                      readDouble("textBrightness", defaults.textBrightness));
    xml->setAttribute("textSaturation",
                      readDouble("textSaturation", defaults.textSaturation));
    xml->setAttribute("textTint", readDouble("textTint", defaults.textTint));
    xml->setAttribute(
        "backdropColor",
        polytheme::colourToHexString(resolveBackdropColour(state, index, false)));
    xml->setAttribute("monitorOn",
                      (bool) state.getProperty(
                          juce::String("monitorOn") + suffix,
                          defaults.monitorOn)
                          ? 1
                          : 0);
    xml->setAttribute("monitorCurve",
                      readDouble("monitorCurve", defaults.monitorCurve));
    xml->setAttribute("monitorScan",
                      readDouble("monitorScan", defaults.monitorScan));
    xml->setAttribute("monitorGlow",
                      juce::jlimit(0.0, 50.0,
                                   readDouble("monitorGlow",
                                              defaults.monitorGlow)));
    return xml;
}

void MacroSixEditor::saveThemeToFile(int themeIndex, const juce::File& file)
{
    const int index = polytheme::clampTheme(themeIndex);
    auto xml = createThemeXml(index);
    file.getParentDirectory().createDirectory();

    if (xml == nullptr || ! xml->writeTo(file))
        juce::AlertWindow::showMessageBoxAsync(
            juce::MessageBoxIconType::WarningIcon, "Save Theme",
            "Could not write\n" + file.getFullPathName(), "OK", this);
}

void MacroSixEditor::applyThemeXml(int themeIndex, const juce::XmlElement& xml)
{
    const int index = polytheme::clampTheme(themeIndex);
    const auto suffix = juce::String(index);
    const auto defaults = polytheme::themeStyleDefaults(index);
    auto& state = processor.apvts.state;

    const auto readDouble = [&xml](const char* name, double fallback)
    {
        return xml.hasAttribute(name) ? xml.getDoubleAttribute(name, fallback)
                                      : fallback;
    };
    const auto setDouble = [&state, &suffix](const char* name, double value)
    {
        state.setProperty(juce::String(name) + suffix, value, nullptr);
    };

    const auto highlightText = xml.getStringAttribute(
        "highlightColor",
        polytheme::colourToHexString(
            polytheme::themeDefaultHighlightColour(index)));
    const auto highlight = polytheme::colourFromHexString(
        highlightText, polytheme::themeDefaultHighlightColour(index));
    state.setProperty("highlightColor" + suffix,
                      polytheme::colourToHexString(highlight), nullptr);
    state.setProperty(
        "highlightFollowTextStyle" + suffix,
        xml.hasAttribute("highlightFollowTextStyle")
            ? xml.getBoolAttribute("highlightFollowTextStyle",
                                   defaults.highlightFollowTextStyle)
            : defaults.highlightFollowTextStyle,
        nullptr);

    setDouble("textBrightness",
              juce::jlimit(40.0, 160.0,
                           readDouble("textBrightness", defaults.textBrightness)));
    setDouble("textSaturation",
              juce::jlimit(0.0, 100.0,
                           readDouble("textSaturation", defaults.textSaturation)));
    const double tint = readDouble("textTint", defaults.textTint);
    setDouble("textTint", tint < 0.0 ? -1.0 : juce::jlimit(0.0, 360.0, tint));

    const auto backdropText = xml.getStringAttribute(
        "backdropColor",
        polytheme::colourToHexString(
            polytheme::themeDefaultBackdropColour(index)));
    const auto backdrop = polytheme::colourFromHexString(
        backdropText, polytheme::themeDefaultBackdropColour(index));
    state.setProperty("backdropColor" + suffix,
                      polytheme::colourToHexString(backdrop), nullptr);
    state.removeProperty("backdropBrightness" + suffix, nullptr);
    state.removeProperty("backdropSaturation" + suffix, nullptr);
    state.removeProperty("backdropTint" + suffix, nullptr);

    state.setProperty(
        "monitorOn" + suffix,
        xml.hasAttribute("monitorOn")
            ? xml.getBoolAttribute("monitorOn", defaults.monitorOn)
            : defaults.monitorOn,
        nullptr);
    setDouble("monitorCurve",
              juce::jlimit(0.0, 15.0,
                           readDouble("monitorCurve", defaults.monitorCurve)));
    setDouble("monitorScan",
              juce::jlimit(0.0, 100.0,
                           readDouble("monitorScan", defaults.monitorScan)));
    setDouble("monitorGlow",
              juce::jlimit(0.0, 50.0,
                           readDouble("monitorGlow", defaults.monitorGlow)));

    setTheme(currentTheme, false);
    saveGuiState();
}

void MacroSixEditor::loadThemeFromFile(int themeIndex, const juce::File& file)
{
    const int index = polytheme::clampTheme(themeIndex);
    auto xml = juce::XmlDocument::parse(file);

    if (xml == nullptr || ! xml->hasTagName("KLANGTheme"))
    {
        juce::AlertWindow::showMessageBoxAsync(
            juce::MessageBoxIconType::WarningIcon, "Load Theme",
            "Not a valid KLANG theme file:\n" + file.getFullPathName(), "OK",
            this);
        return;
    }

    applyThemeXml(index, *xml);

    // A loaded theme becomes the slot's reset default. Store the resolved
    // values in the user UI folder so Reset Theme can restore them later.
    auto defaultFile = themeDefaultFile(index);
    defaultFile.getParentDirectory().createDirectory();

    if (auto normalized = createThemeXml(index))
        normalized->writeTo(defaultFile);
}

void MacroSixEditor::resetThemeStyle()
{
    const int index = currentTheme;
    const auto defaultFile = themeDefaultFile(index);

    if (defaultFile.existsAsFile())
    {
        if (auto xml = juce::XmlDocument::parse(defaultFile))
        {
            if (xml->hasTagName("KLANGTheme"))
            {
                const int fileVersion = xml->getIntAttribute("version", 1);
                const bool legacyDarkDefault =
                    themeUsesNewLook(index) && fileVersion < 2;

                if (! legacyDarkDefault)
                {
                    applyThemeXml(index, *xml);
                    return;
                }
            }
        }
    }

    // No loaded default for this slot: drop the per-theme overrides so
    // setTheme() falls back to the built-in factory defaults.
    const auto suffix = juce::String(index);

    for (const char* name : { "highlightColor", "highlightFollowTextStyle",
                              "textBrightness", "textSaturation", "textTint",
                              "backdropColor", "backdropBrightness",
                              "backdropSaturation", "backdropTint",
                              "monitorOn", "monitorCurve", "monitorScan",
                              "monitorGlow" })
        processor.apvts.state.removeProperty(juce::String(name) + suffix,
                                             nullptr);

    setTheme(currentTheme, false);
    saveGuiState();
}

// Film LFO sections: spaced single-title dropdown (LFO 1 / LFO 2 / LFO 3),
// three short mode labels and the prototype captions/42 px knobs. Other
// themes keep their three-tab titles and existing captions.
void MacroSixEditor::applyLfoFilmPresentation()
{
    const bool film = editorUsesFilmTheme();

    const juce::String titleA = film ? "LFO 1" : "LFO1";
    const juce::String titleB = film ? "LFO 2" : "LFO2";
    const juce::String titleC = film ? "LFO 3" : "LFO3";
    const auto currentTitles = lfoTitleSwitch.currentTitleTexts();

    if (currentTitles.size() != 3 || currentTitles[0] != titleA
        || currentTitles[1] != titleB || currentTitles[2] != titleC)
        lfoTitleSwitch.setTitles(titleA, titleB, titleC);

    auto setButtonTextForTheme = [film](MacroSixPushButton& button,
                                        const char* filmText,
                                        const char* otherText)
    {
        const juce::String text(film ? filmText : otherText);

        if (button.getButtonText() != text)
            button.setButtonText(text);
    };

    setButtonTextForTheme(lfoModeButton, "MONO", "Mono LFO");
    setButtonTextForTheme(lfoSyncButton, "SYNC", "Synced");
    setButtonTextForTheme(lfoFreeButton, "FREE", "Free");
    setButtonTextForTheme(lfo2ModeButton, "MONO", "Mono LFO");
    setButtonTextForTheme(lfo2SyncButton, "SYNC", "Synced");
    setButtonTextForTheme(lfo2FreeButton, "FREE", "Free");
    setButtonTextForTheme(lfo3ModeButton, "MONO", "Mono LFO");
    setButtonTextForTheme(lfo3SyncButton, "SYNC", "Synced");
    setButtonTextForTheme(lfo3FreeButton, "FREE", "Free");

    // Film keeps the SYNC box undimmed while FREE is active (prototype);
    // disabled state still blocks clicking. Other themes keep the 40 % dim.
    auto syncAlphaForTheme = [this, film](const char* freeParam,
                                          MacroSixPushButton& syncButton)
    {
        const bool free =
            processor.apvts.getRawParameterValue(freeParam)->load() > 0.5f;
        syncButton.setEnabled(! free);
        syncButton.setAlpha(free && ! film ? 0.4f : 1.0f);
    };

    syncAlphaForTheme("lfoFree", lfoSyncButton);
    syncAlphaForTheme("lfo2Free", lfo2SyncButton);
    syncAlphaForTheme("lfo3Free", lfo3SyncButton);

    auto configureKnob = [film](MacroSixKnob* knob,
                                const char* filmCaption,
                                const char* otherCaption)
    {
        if (knob == nullptr)
            return;

        knob->setFilmStandardRotaryDiameter(42.0f);
        knob->setTitleText(film ? filmCaption : otherCaption);
    };

    auto knobFor = [](UiSectionBuilder* section,
                      const char* parameterId) -> MacroSixKnob*
    {
        if (section == nullptr)
            return nullptr;

        return dynamic_cast<MacroSixKnob*>(
            section->getControlForParameter(parameterId));
    };

    configureKnob(knobFor(lfoSection.get(), "lfoRate"), "RATE", "RATE");
    configureKnob(knobFor(lfoSection.get(), "lfoDelay"), "DELAY", "DELAY");
    configureKnob(knobFor(lfoSection.get(), "lfoFade"), "IN", "FADE IN");
    configureKnob(knobFor(lfoSection.get(), "lfoFadeOut"), "OUT", "FADE OUT");
    configureKnob(lfoDivisionKnob.get(), "RATE", "LFO RATE");

    configureKnob(knobFor(lfo2Section.get(), "lfo2Rate"), "RATE", "RATE");
    configureKnob(knobFor(lfo2Section.get(), "lfo2Delay"), "DELAY", "DELAY");
    configureKnob(knobFor(lfo2Section.get(), "lfo2Fade"), "IN", "FADE IN");
    configureKnob(knobFor(lfo2Section.get(), "lfo2FadeOut"), "OUT",
                  "FADE OUT");
    configureKnob(lfo2DivisionKnob.get(), "RATE", "LFO2 RATE");

    configureKnob(knobFor(lfo3Section.get(), "lfo3Rate"), "RATE", "RATE");
    configureKnob(knobFor(lfo3Section.get(), "lfo3Delay"), "DELAY", "DELAY");
    configureKnob(knobFor(lfo3Section.get(), "lfo3Fade"), "IN", "FADE IN");
    configureKnob(knobFor(lfo3Section.get(), "lfo3FadeOut"), "OUT",
                  "FADE OUT");
    configureKnob(lfo3DivisionKnob.get(), "RATE", "LFO3 RATE");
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
    lfo2FreeButton.setVisible(second);
    lfo2ModeButton.setVisible(second);
    lfo2SyncButton.setVisible(second);
    lfo3FreeButton.setVisible(third);
    lfo3ModeButton.setVisible(third);
    lfo3SyncButton.setVisible(third);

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

    if (store)
        processor.apvts.state.setProperty("seqPanel", seqPanelMode, nullptr);
}

void MacroSixEditor::layoutGlideRow(juce::Rectangle<int> frame)
{
    constexpr int buttonWidth = 66;
    constexpr int gap = 6;
    const int buttonHeight = editorUsesFilmTheme() ? 26 : 28;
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
    if (! editorUsesFilmTheme())
        return;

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

void MacroSixEditor::updateFilmSliderLabel(juce::Label& label,
                                           const juce::String& title,
                                           const juce::String& valueText)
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
        return;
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
    }
    else
    {
        // Fallback: hide the label text and centre the value over the slider.
        label.setJustificationType(juce::Justification::centred);
        label.setBounds(baseX + border.getLeft(), baseY, baseW, baseH);
        label.setText(valueText, juce::dontSendNotification);
    }
}

void MacroSixEditor::layoutFilmVoices()
{
    if (voicesSection == nullptr)
        return;

    const bool film = editorUsesFilmTheme();

    if (! film)
    {
        for (auto& control : voicesSection->getControls())
            if (auto* label = dynamic_cast<juce::Label*>(control.get()))
                label->setVisible(true);

        glideButton.setVisible(true);
        glideAlwaysButton.setVisible(true);
        if (glideTimeKnob != nullptr)
            glideTimeKnob->setVisible(true);

        filmVoicePhaseLabel.setVisible(false);
        filmStealModeLabel.setVisible(false);
        filmGlideLabel.setVisible(false);
        filmGlideTimeLabel.setVisible(false);
        filmHoldLabel.setVisible(false);
        filmGlideOffButton.setVisible(false);
        filmGlideButton.setVisible(false);
        filmGlideAlwaysButton.setVisible(false);
        filmVoicesDivider1.setVisible(false);
        filmVoicesDivider2.setVisible(false);
        if (filmGlideTimeSlider != nullptr)
            filmGlideTimeSlider->setVisible(false);
        return;
    }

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
    const int itemWidth = w / 4;
    const int knobRowTop = fy + 50;
    constexpr int knobRowHeight = 86;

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
        knob->setFilmStandardRotaryDiameter(42.0f);

        const int compWidth = k == 3 ? itemWidth + 14 : itemWidth;
        const int centreX = x + k * itemWidth + itemWidth / 2;
        knob->setBounds(centreX - compWidth / 2, knobRowTop, compWidth,
                        knobRowHeight);
    }

    if (auto* phase = dynamic_cast<MacroSixToggle*>(
            voicesSection->getControlForParameter("oscTrigger")))
    {
        phase->setVisible(true);
        // Film: 125 px gives the shortened RETRIG cell more breathing room;
        // both RETRIG cells share the same fixed right-cell width and right
        // edge.
        phase->getProperties().set("filmEqualSecondCell", true);
        phase->setBounds(frame.getX() + 119, fy + 172, 125, 26);
    }

    if (auto* steal = dynamic_cast<MacroSixToggle*>(
            voicesSection->getControlForParameter("stealMode")))
    {
        steal->setVisible(true);
        steal->getProperties().set("filmEqualSecondCell", true);
        steal->setBounds(frame.getX() + 107, fy + 227, 137, 26);
    }

    filmVoicePhaseLabel.setBounds(x, fy + 172, 112, 26);
    filmStealModeLabel.setBounds(x, fy + 227, 98, 26);
    filmGlideLabel.setBounds(x, fy + 282, 52, 26);
    filmGlideTimeLabel.setBounds(x, fy + 335, w, 18);
    filmHoldLabel.setBounds(x, fy + 404, 80, 26);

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

        filmGlideOffButton.setBounds(segX, fy + 282, w0, 26);
        filmGlideButton.setBounds(segX + w0, fy + 282, w1, 26);
        filmGlideAlwaysButton.setBounds(segX + w0 + w1, fy + 282, w2, 26);
    }
    syncFilmGlideButtons();

    if (filmGlideTimeSlider != nullptr)
        filmGlideTimeSlider->setBounds(x, fy + 353, w, 23);

    latchButton.setBounds(frame.getX() + 101, fy + 404, 82, 26);
    killButton.setBounds(frame.getX() + 188, fy + 404, 56, 26);

    filmVoicesDivider1.setBounds(x, fy + 268, w, 1);
    filmVoicesDivider2.setBounds(x, fy + 389, w, 1);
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

    if (editorUsesFilmTheme())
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
        const int noiseRowY = dividerY - 8 - 40;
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

        // Noise pair: two half-width horizontal sliders.
        if (noiseKnob != nullptr)
        {
            noiseKnob->setVisible(true);
            noiseKnob->setFullWidthTrack(false);
            const int halfW = (w - 8) / 2;
            noiseKnob->setBounds(x, noiseRowY + 17, halfW, 23);
        }

        if (noiseTiltSlider != nullptr)
        {
            noiseTiltSlider->setVisible(true);
            noiseTiltSlider->setFullWidthTrack(false);
            const int halfW = (w - 8) / 2;
            noiseTiltSlider->setBounds(x + halfW + 8, noiseRowY + 17, halfW,
                                       23);
        }

        for (auto* noiseLabel : { &filmNoiseLevelLabel,
                                  &filmNoiseFilterLabel })
        {
            noiseLabel->setFont(rowFont);
            noiseLabel->setColour(juce::Label::textColourId,
                                  klangtheme::film::colour::textLabel);
            noiseLabel->setVisible(true);
        }

        // Centred value display must sit exactly over its slider (no -5
        // left-alignment inset); left-aligned titles keep the inset.
        const int levelInset =
            filmNoiseLevelLabel.getJustificationType()
                    == juce::Justification::centred
                ? 0
                : 5;
        const int filterInset =
            filmNoiseFilterLabel.getJustificationType()
                    == juce::Justification::centred
                ? 0
                : 5;
        filmNoiseLevelLabel.setBounds(x - levelInset, noiseRowY,
                                      (w - 8) / 2, 17);
        filmNoiseFilterLabel.setBounds(x + (w - 8) / 2 + 8 - filterInset,
                                       noiseRowY, (w - 8) / 2, 17);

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
    else
    {
        // Restore the V05 noise-group visibilities/texts (the film branch
        // hides the title switch and repurposes its description label).
        // (Inline instead of applyNoiseOscControls(), which ends in
        // resized() and would recurse from here.)
        {
            const int model = currentModelIndex();
            const bool auxAvailable =
                modelcatalog::hasAuxOscillator(model);
            const NoiseSliderView view =
                effectiveNoiseSliderViewFor(model);
            const bool auxMode = view == NoiseSliderView::AuxOsc;
            const bool trimMode = view == NoiseSliderView::Trim;
            const bool noiseMode = view == NoiseSliderView::Noise;

            noiseTitleSwitch.setVisible(true);

            if (noiseKnob != nullptr)
                noiseKnob->setVisible(noiseMode);

            if (auxOscKnob != nullptr)
                auxOscKnob->setVisible(auxMode);

            if (oscTrimSlider != nullptr)
                oscTrimSlider->setVisible(trimMode);

            if (noiseTiltKnob != nullptr)
                noiseTiltKnob->setVisible(noiseMode);

            const char* auxText = modelcatalog::auxOscDescription(model);

            if (trimMode)
                noiseOscDescription.setText(
                    "Model level before filter",
                    juce::dontSendNotification);
            else
                noiseOscDescription.setText(
                    auxMode ? (auxText != nullptr ? juce::String(auxText)
                                                  : juce::String())
                            : juce::String("Adds filtered white noise to the signal."),
                    juce::dontSendNotification);
            noiseOscDescription.setVisible(true);
        }

        // Restore film-only controls and texts for the other themes.
        if (filmTrimKnob != nullptr)
            filmTrimKnob->setVisible(false);

        if (noiseTiltSlider != nullptr)
        {
            noiseTiltSlider->setVisible(false);
            noiseTiltSlider->setFullWidthTrack(true);
        }

        for (auto& knob : macroKnobs)
            if (knob != nullptr)
                knob->setFullWidthTrack(true);

        if (noiseKnob != nullptr)
            noiseKnob->setFullWidthTrack(true);

        if (auxOscKnob != nullptr)
            auxOscKnob->setFullWidthTrack(true);

        filmNoiseLevelLabel.setVisible(false);
        filmNoiseFilterLabel.setVisible(false);
        filmDivider.setVisible(false);

        if (bendRangeKnob != nullptr)
        {
            bendRangeKnob->setTitleText("BEND RANGE");
            bendRangeKnob->setCentreValueWhenNonZero(true);
        }

        if (tuningKnob != nullptr)
            tuningKnob->setCentreValueWhenNonZero(true);

        if (fineTuningKnob != nullptr)
            fineTuningKnob->setCentreValueWhenNonZero(true);

        modelDescriptionLabel.setText(
            modelcatalog::at(currentModelIndex()).description,
            juce::dontSendNotification);

        for (int slot = 0; slot < 3; ++slot)
            macroSlotTitle[(size_t) slot].setText(
                macroSlotTitleText[(size_t) slot],
                juce::dontSendNotification);

        // Same visual step-button spacing as the title-bar preset navigation:
        // dropdown-to-< layout gap 5 px (one pixel tighter than the title-bar
        // bounds gap to compensate border rasterisation), 2 px between < and >.
        if (modelChoice != nullptr)
            modelChoice->setBounds(x, y, w - 59, 28);

        prevModelButton.setVisible(true);
        nextModelButton.setVisible(true);
        prevModelButton.setBounds(x + w - 54, y, 26, 28);
        nextModelButton.setBounds(x + w - 26, y, 26, 28);
        y += 32;
    }

    const bool v05 = editorUsesNewTheme();

    // Fixed slot: two lines of height are always reserved, so a model change
    // cannot move the controls below. The text wraps to the second line only
    // when it does not fit on one.
    modelDescriptionLabel.setBounds(x, y, w, designtokens::descriptionHeight);

    if (v05)
    {
        // V05: the description is top-aligned inside its two-line slot; start
        // the first group directly at the slot edge so the free gap under the
        // text is halved. The reclaimed height is redistributed below.
        y += designtokens::descriptionHeight;
    }
    else
    {
        y += designtokens::descriptionAdvance - 2;
        y += 10;
    }

    const bool threeKnobs = macroFamily == (int)OscFamily::Plaits;
    const int visibleSlots = threeKnobs ? 3 : 2;
    // Family-tuned group heights so both families land on similar gap sizes
    // (Braids has one macro group fewer in the same zone). Inside a group the
    // title / description / slider grammar stays the same for both families.
    const int sliderHeight = threeKnobs ? 26 : 40;
    const int titleAdvance = v05 ? 13 : (threeKnobs ? 13 : 15);
    const int descriptionAdvance = threeKnobs ? 16 : 18;

    // TUNING stays anchored to the bottom; the macro groups and the NOISE /
    // AUX OSC / TRIM group share the zone above it.
    const int tuningHeight = 80;
    const int tuningTop = bottom - 12 - tuningHeight;

    const int groupHeight = titleAdvance + descriptionAdvance + sliderHeight;

    int gapBase = 0;
    int gapRemainder = 0;
    int gapCount = 0;

    if (v05)
    {
        // V05: the gap after the model description is fixed to the slot edge
        // (no extra leading gap); all remaining height is shared equally by
        // the gaps between the groups and the trailing gap before TUNING.
        // Remainder pixels go to the trailing gap first, then top-down.
        const int blockCount = visibleSlots + 1;
        gapCount = blockCount;
        const int zone = juce::jmax(0, tuningTop - y);
        const int slack = zone - blockCount * groupHeight;
        gapBase = gapCount > 0 ? slack / gapCount : 0;
        gapRemainder = gapCount > 0 ? slack - gapBase * gapCount : 0;
    }
    else
    {
        const int groupCount = visibleSlots + 1;
        const int zone = juce::jmax(0, tuningTop - y);
        gapBase = groupCount > 0
                      ? (zone - groupCount * groupHeight) / groupCount
                      : 0;
        gapRemainder = groupCount > 0
                           ? (zone - groupCount * groupHeight)
                                 - gapBase * groupCount
                           : 0;
    }

    if (gapBase < 0)
    {
        gapBase = 0;
        gapRemainder = 0;
    }

    auto gapAfter = [&](int shareIndex)
    {
        const int extra = shareIndex < gapRemainder ? 1 : 0;
        return gapBase + extra;
    };

    auto v05Gap = [&](int gapIndex)
    {
        if (gapRemainder <= 0 || gapCount <= 0)
            return gapBase;

        const int rank = gapIndex == gapCount - 1 ? 0 : gapIndex + 1;
        return gapBase + (rank < gapRemainder ? 1 : 0);
    };

    int gapIndex = 0;

    for (int slot = 0; slot < 3; ++slot)
    {
        const bool visible = slot < 2 || threeKnobs;

        macroSlotTitle[(size_t)slot].setVisible(visible);
        macroSlotDescription[(size_t)slot].setVisible(visible);

        auto* knob = macroKnobForSlot(slot);

        if (knob != nullptr)
            knob->setVisible(visible);

        if (! visible)
            continue;

        macroSlotTitle[(size_t)slot].setBounds(x, y, w, 13);
        y += titleAdvance;
        macroSlotDescription[(size_t)slot].setBounds(x, y, w, 16);
        y += descriptionAdvance;

        if (knob != nullptr)
            knob->setBounds(x, y, w, sliderHeight);

        if (v05)
            y += sliderHeight + v05Gap(gapIndex++);
        else
            y += sliderHeight + gapAfter(slot);
    }

    // NOISE / AUX OSC / TRIM is the next group with the same title /
    // description / slider grammar. The FILTER rotary is centred on the slider
    // row in NOISE mode and hidden in AUX OSC and TRIM modes, where the slider
    // spans the full width.
    const int noiseTop = y;
    const int model = modelcatalog::clampIndex(
        (int) processor.apvts.getRawParameterValue("shape")->load());
    const NoiseSliderView noiseView = effectiveNoiseSliderViewFor(model);
    const bool auxMode = noiseView == NoiseSliderView::AuxOsc;
    const bool trimMode = noiseView == NoiseSliderView::Trim;
    constexpr int filterKnobWidth = 28;
    constexpr int filterKnobGap = 4;
    const int noiseSliderWidth = w - filterKnobWidth - filterKnobGap;
    const int descriptionTop = noiseTop + titleAdvance;
    const int noiseSliderY = descriptionTop + descriptionAdvance;

    noiseKnob->setBounds(x, noiseSliderY, noiseSliderWidth, sliderHeight);

    if (auxOscKnob != nullptr)
        auxOscKnob->setBounds(x, noiseSliderY, w, sliderHeight);

    if (oscTrimSlider != nullptr)
        oscTrimSlider->setBounds(x, noiseSliderY, w, sliderHeight);

    // The switch spans the full row width in every view so the outer
    // titles sit at the edges: TRIM left / NOISE right without AUX OSC,
    // AUX OSC left / TRIM right with it. The FILTER rotary keeps its
    // reserved space at the right of the (shortened) noise slider; its
    // caption above the knob is dropped so the right-hand title is free.
    // The custom title row has no Label border; inset it by the same amount as
    // the Label-based titles and descriptions above so AUX OSC starts on the
    // same left edge. The right edge stays on the content edge.
    const int noiseTitleInset = designtokens::labelTextInsetLeft;
    const int titleWidth = w - noiseTitleInset;
    noiseTitleSwitch.setBounds(x + noiseTitleInset, noiseTop, titleWidth, 13);

    noiseOscDescription.setBounds(
        x, descriptionTop, (auxMode || trimMode) ? w : noiseSliderWidth, 16);

    if (noiseTiltKnob != nullptr)
        noiseTiltKnob->setBounds(
            x + w - filterKnobWidth,
            noiseSliderY + (sliderHeight - 28) / 2,
            filterKnobWidth, 44);

    // Right-aligned over the filter knob, sharing the title row of the NOISE
    // / AUX OSC group.
    noiseTiltCaption.setBounds(x + w - 48, noiseTop, 48, 13);

    noiseTiltValue.setBounds(x + w - 48, noiseTop, 48, 13);

    macroTuningLabel.setBounds(x, tuningTop, w, 13);

    const int tuningY = tuningTop + 16;
    const int knobGap = designtokens::knobRowGap3;
    const int third = (w - knobGap * 2) / 3;
    tuningKnob->setBounds(x, tuningY, third, 64);
    fineTuningKnob->setBounds(x + third + knobGap, tuningY, third, 64);
    bendRangeKnob->setBounds(x + 2 * (third + knobGap), tuningY, third, 64);
}

void MacroSixEditor::layoutModMatrixSection(juce::Rectangle<int> frame,
                                            const UiNodeSpec& node)
{
    const int x = frame.getX();
    const int y = frame.getY();

    auto headerText = [&node](int index, const juce::String& fallback)
    {
        return index < node.labels.size() ? node.labels[index] : fallback;
    };

    modSourceHeader.setText(headerText(0, "SOURCE"), juce::dontSendNotification);
    modDestHeader.setText(headerText(1, "DEST"), juce::dontSendNotification);
    modAmountHeader.setText(headerText(2, "AMOUNT"), juce::dontSendNotification);

    const bool film = klangtheme::filmBase;
    const int contentW = frame.getWidth();
    const int arrowRoom =
        film ? klangtheme::film::listLayout::valueArrowRoom : 0;

    // V05 keeps its 200 px rotary grid. Film follows the prototype: 4 x 16
    // bar switch, flat value dropdowns (text on the column edge, combo bounds
    // widened left for the flanking back arrow) and a 64 px horizontal,
    // bipolar amount slider flush with the content edge.
    const int switchW = 6;
    int amountW = 28;
    int amountX = x + contentW - amountW;
    int sourceX = x + switchW + 4;
    int destX = sourceX;
    int dropdownW = 0;
    int headerY = y + 32;
    int rowOffset = 18;
    int rowGap = 42;

    if (film)
    {
        amountW = 64;
        amountX = x + contentW - amountW;
        sourceX = x + 16;
        destX = x + 89;
        headerY = y + 46;
        rowOffset = 25;
        rowGap = 40;
    }
    else
    {
        constexpr int gapSourceDest = 6;
        constexpr int gapDestAmount = 8;
        dropdownW = (amountX - sourceX - gapSourceDest - gapDestAmount) / 2;
        destX = sourceX + dropdownW + gapSourceDest;
    }

    if (film)
    {
        // The default Label border shifts text right by 5 px; move the header
        // boxes left by that amount so headers align with the column text.
        constexpr int labelInset = 5;
        modSourceHeader.setBounds(sourceX - labelInset, headerY, 60, 14);
        modDestHeader.setBounds(destX - labelInset, headerY, 60, 14);
        modAmountHeader.setJustificationType(
            juce::Justification::centredLeft);
        modAmountHeader.setBounds(amountX - labelInset, headerY, 70, 14);
    }
    else
    {
        modSourceHeader.setBounds(sourceX, headerY, dropdownW, 14);
        modDestHeader.setBounds(destX, headerY, dropdownW, 14);
        // Right aligned at the content edge, above the amount knob.
        modAmountHeader.setJustificationType(
            juce::Justification::centredRight);
        modAmountHeader.setBounds(x + contentW - 62, headerY, 62, 14);
    }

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
        const bool onPage = i >= firstSlot && i < firstSlot + pageSlots;

        auto& src = modSourceBox[(size_t) i];
        auto& dst = modDestBox[(size_t) i];
        auto& amt = modAmountSlider[(size_t) i];
        auto& value = modAmountValue[(size_t) i];
        auto& slotSwitch = modSlotSwitch[(size_t) i];

        src.setVisible(onPage);
        dst.setVisible(onPage);
        amt.setVisible(onPage);
        value.setVisible(false);
        slotSwitch.setVisible(onPage);

        if (! onPage)
            continue;

        const int row = i - firstSlot;
        const int rowY = headerY + rowOffset + row * rowGap;

        if (film)
        {
            // The source dropdown's left arrow sits beyond the slot's on/off
            // bar (extra room to the left), while its text stays on the
            // source column edge.
            constexpr int sourceArrowShift = 16;
            slotSwitch.setBounds(x, rowY + 6, 4, 16);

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
            const int srcLeft = sourceX - arrowRoom - sourceArrowShift;
            const int dstLeft = destX - arrowRoom;
            src.setBounds(srcLeft, rowY, dstLeft - srcLeft, 28);
            dst.setBounds(dstLeft, rowY, amountX - dstLeft, 28);

            if (amt.getSliderStyle() != juce::Slider::LinearHorizontal)
            {
                amt.setSliderStyle(juce::Slider::LinearHorizontal);
                amt.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
            }

            amt.getProperties().set("polyFullTrack", true);
            amt.setBounds(amountX, rowY, amountW, 28);
            // Value readout centred under the horizontal slider (hidden until
            // the slider is adjusted, see onDragStart/onValueChange).
            value.setFont(klangfont::filmNumeralFont(
                klangtheme::film::typography::valueScale, false));
            value.setBounds(amountX + amountW / 2 - 24, rowY + 28, 48, 16);
        }
        else
        {
            slotSwitch.setBounds(x, rowY, switchW, 28);
            src.setBounds(sourceX, rowY, dropdownW, 28);
            dst.setBounds(destX, rowY, dropdownW, 28);

            if (amt.getSliderStyle()
                != juce::Slider::RotaryHorizontalVerticalDrag)
            {
                amt.setSliderStyle(
                    juce::Slider::RotaryHorizontalVerticalDrag);
                amt.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
                amt.setRotaryParameters(
                    juce::MathConstants<float>::pi * 1.2f,
                    juce::MathConstants<float>::pi * 2.8f, true);
            }

            amt.setBounds(amountX, rowY, amountW, 28);
            // Centre the value readout under the knob circle (component
            // centre), not under the right edge of its 28 px cell.
            value.setBounds(amountX + amountW / 2 - 20, rowY + 30, 40, 12);
        }

        updateModSlotVisuals(i);
    }

    // Only the last page can offer another row, and only while it has space.
    const bool canAdd = modVisibleSlots < kModSlotCount
                        && pageSlots < kModPageSize;
    modAddButton.setVisible(canAdd);

    if (canAdd)
    {
        if (film)
        {
            const int addCentreY =
                headerY + rowOffset + 14 + pageSlots * rowGap;
            modAddButton.setBounds(x, addCentreY - 16, contentW, 32);
        }
        else
        {
            modAddButton.setBounds(x, headerY + 18 + pageSlots * 42,
                                   frame.getWidth(), 34);
        }
    }

    // The page index only appears once a second page actually exists.
    const bool showPages = pageCount > 1;

    if (film)
    {
        // Film: the section title becomes the page dropdown once a second
        // page exists; the static title stays for a single page.
        modPageSwitch.setVisible(false);
        modMatrixTitleSwitch.setVisible(showPages);

        if (modMatrixSection != nullptr)
        {
            modMatrixSection->setFilmHideTitle(showPages);
            modMatrixSection->setTitleLineRightInset(0);

            if (showPages)
            {
                const auto panel = modMatrixSection->getFrameBounds();
                modMatrixTitleSwitch.setBounds(panel.getX(),
                                               panel.getY() + 16,
                                               panel.getWidth() - 16, 20);
                modMatrixTitleSwitch.setActiveIndex(modPage);
            }
        }

        return;
    }

    modMatrixTitleSwitch.setVisible(false);

    if (modMatrixSection != nullptr)
        modMatrixSection->setFilmHideTitle(false);

    modPageSwitch.setVisible(showPages);

    if (showPages)
    {
        // The whole title row is clickable, not just the page numbers.
        modPageSwitch.setBounds(frame.getX() - 12,
                                y + 5,
                                frame.getWidth() + 24, 14);
        modPageSwitch.setActivePage(modPage);

        // Stop the title rule with the same 8 px gap as after "MOD MATRIX".
        modMatrixSection->setTitleLineRightInset(
            juce::roundToInt(modPageSwitch.getContentWidth()) + 8);
    }
    else
    {
        modMatrixSection->setTitleLineRightInset(0);
    }
}

void MacroSixEditor::updateModSlotVisuals(int index)
{
    if (index < 0 || index >= kModSlotCount)
        return;

    const bool on = modSlotSwitch[(size_t)index].getToggleState();
    // Film: an inactive slot only hollows its bar switch; dropdown values and
    // the amount slider keep full ink (prototype mod-matrix mockup).
    const float alpha = (on || klangtheme::filmBase) ? 1.0f : 0.32f;

    modSourceBox[(size_t)index].setAlpha(alpha);
    modDestBox[(size_t)index].setAlpha(alpha);
    modAmountSlider[(size_t)index].setAlpha(alpha);
    modAmountValue[(size_t)index].setAlpha(alpha);

    modSourceBox[(size_t)index].setEnabled(on);
    modDestBox[(size_t)index].setEnabled(on);
    modAmountSlider[(size_t)index].setEnabled(on);
}

void MacroSixEditor::syncModMatrixSlots()
{
    int count = juce::jlimit(1, kModSlotCount,
                             (int) processor.apvts.state.getProperty("modSlotCount", 1));

    // Presets saved before the counter existed still expose every row that is
    // already in use.
    for (int i = 0; i < kModSlotCount; ++i)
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

        if ((int) source->load() > 0 || (int) dest->load() > 0
            || std::abs(amount->load()) > 0.0001f)
            count = juce::jmax(count, i + 1);
    }

    if (count != modVisibleSlots)
    {
        modVisibleSlots = count;
        resized();
    }
}

void MacroSixEditor::resized()
{
    // Film uses the 1388 x 748 prototype canvas; the other themes keep the
    // 1220 x 696 V05 canvas. The content transform scales either design to
    // the window, so a host-fixed window still shows correct proportions.
    const bool filmDesign = editorUsesFilmTheme();
    applyLfoFilmPresentation();
    const int designW = filmDesign ? klangtheme::film::layout::editorWidth
                                   : designtokens::editorWidth;
    const int designH = filmDesign ? klangtheme::film::layout::editorHeight
                                   : designtokens::editorHeight;
    content.setBounds(0, 0, designW, designH);

    // Anchor the fixed-size layout at the top left instead of centring it, so
    // shrinking the window never opens a dead band above or below the content.
    // Any spare room stays to the right/bottom.
    const float scale =
        juce::jmin((float)getWidth() / (float)designW,
                   (float)getHeight() / (float)designH);

    content.setTransform(juce::AffineTransform::scale(scale));

    if (filmModelList != nullptr && ! filmDesign)
        filmModelList->hideList();

    const auto overlayBounds = overlayAreaBounds();

#if KLANG_VIDEO_THEME
    if (videoBackdrop != nullptr)
        videoBackdrop->setBounds(getLocalBounds());
#endif

    if (settingsOverlay != nullptr)
        settingsOverlay->setBounds(overlayBounds);

    if (masterFxOverlay != nullptr)
        masterFxOverlay->setBounds(overlayBounds);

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

    if (modelChoice != nullptr)
        modelChoice->setPopupScale(scale);

    const bool filmHeader = editorUsesFilmTheme();
    const float filmScale = klangtheme::film::layout::titlebarScale;
    const auto filmPx = [filmScale](float value)
    {
        return juce::roundToInt(value * filmScale);
    };

    // Film uses the prototype raster at native size (1388 x 748 canvas,
    // margin 24, columns 260, gap 10, panel top 76). V05 keeps its grid.
    const int edgeMargin =
        filmHeader ? klangtheme::film::layout::edgeMargin
                   : designtokens::edgeMargin;
    const int colWidth =
        filmHeader ? klangtheme::film::layout::columnWidth
                   : designtokens::columnWidth;
    const int colGap =
        filmHeader ? klangtheme::film::layout::columnGap
                   : designtokens::columnGap;
    const auto columnX = [edgeMargin, colWidth, colGap](int n)
    {
        return edgeMargin + n * (colWidth + colGap);
    };

    // Header controls share one row: prototype y = 18..46 on the 64 px bar,
    // scaled to 16..41 (25 px) on the 56 px film bar.
    const int headerRowY = filmHeader ? filmPx(18) : 18;
    const int headerRowH = filmHeader ? filmPx(28) : 28;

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
    const int brandX = filmHeader ? (edgeMargin - 5) : 18;
    const int subtitleX = filmHeader ? (edgeMargin - 5) : 20;
    titleLabel.setBounds(brandX, filmHeader ? 9 : 11, titleWidthWithWaves,
                         filmHeader ? 31 : 30);
    subtitleLabel.setBounds(subtitleX, filmHeader ? filmPx(37) : 40,
                            subtitleWidth, filmHeader ? filmPx(18) : 14);
    const int brandRight = juce::jmax(brandX + titleWidthWithWaves,
                                      subtitleX + subtitleWidth);

    // No caption: the slider sits at the same height as the header buttons.
    masterTitle.setVisible(false);

    // Header geometry shared with the columns below: the master FX chain ends
    // with the LFO column, and the master volume starts with the VOICES column.
    const int lfoColumnX = columnX(3);
    const int voicesColumnX = columnX(4);
    const int sectionWidth = colWidth;

    // Undo/redo form their own block in V05. In Film the same two arrow
    // slots are the audible-visible Preset Previous/Next buttons (framed),
    // left-aligned with column 2; Undo/Redo itself lives on Ctrl+Z /
    // Ctrl+Shift+Z (keyboard only).
    const int historyButtonWidth = filmHeader ? filmPx(28) : 28;
    const int historyButtonGap = filmHeader ? filmPx(2) : 2;
    const int historyX =
        filmHeader ? columnX(1) : 244;
    undoButton.setVisible(! filmHeader);
    redoButton.setVisible(! filmHeader);
    undoButton.setBounds(historyX, headerRowY, historyButtonWidth, headerRowH);
    redoButton.setBounds(historyX + historyButtonWidth + historyButtonGap,
                         headerRowY, historyButtonWidth, headerRowH);
    const int historyCaptionY = filmHeader ? filmPx(47) : 46;
    const int historyCaptionH = filmHeader ? 16 : 12;

    if (filmHeader)
    {
        // No UNDO/REDO captions in Film: these are preset prev/next now.
        undoLabel.setVisible(false);
        redoLabel.setVisible(false);
    }
    else
    {
        undoLabel.setVisible(true);
        redoLabel.setVisible(true);
        undoLabel.setBounds(undoButton.getX(), historyCaptionY,
                            historyButtonWidth, historyCaptionH);
        redoLabel.setBounds(redoButton.getX(), historyCaptionY,
                            historyButtonWidth, historyCaptionH);
    }

    const int presetNavWidth = filmHeader ? filmPx(28) : 28;
    const int presetSaveWidth = filmHeader ? filmPx(58) : 56;
    const int presetSaveAsWidth = filmHeader ? filmPx(76) : 74;
    const int presetGap = filmHeader ? filmPx(6) : 6;
    const int presetNavGap = filmHeader ? filmPx(2) : 2;

    // V05: left-anchored so the group ends on the right edge of the FILTER
    // ENVELOPE section.
    // Film: two framed Preset Previous/Next buttons start flush with column 2
    // and the preset title closes directly to their right; SAVE starts flush
    // with the left edge of column 3. The resulting preset box is 217 px
    // wide: 21 characters fit (195 px text budget, arrow reserve is gone),
    // from the 22nd character the title is curtailed with "...".
    int presetGroupX = 316;
    int filmPresetWidth = 200;
    int filmSaveX = 0;

    if (filmHeader)
    {
        const int presetNavX = columnX(1);
        prevPresetButton.setBounds(presetNavX, headerRowY, presetNavWidth,
                                   headerRowH);
        nextPresetButton.setBounds(presetNavX + presetNavWidth + presetNavGap,
                                   headerRowY, presetNavWidth, headerRowH);
        // Preset title starts visually close to the buttons (7 px glyph gap):
        // the box itself starts a bit left because its text inset is 18 px;
        // the buttons stay above it in z-order.
        const int presetVisualGap = filmPx(7);
        presetGroupX = presetNavX + 2 * presetNavWidth + presetNavGap
                       + presetVisualGap
                       - klangtheme::film::listLayout::presetTextInset;

        // Preset box ends a 6 px gap before the (text-aligned) SAVE label;
        // the box spans the full column 3 approach and keeps its 217 px
        // width so the 21-character preset budget is unchanged.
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
    else
    {
        filmSaveX = presetGroupX + filmPresetWidth + filmPx(6);
    }

    const int presetWidth = filmPresetWidth;

    const int presetBoxX = presetGroupX;
    presetBox.setBounds(presetBoxX, headerRowY, presetWidth,
                        filmHeader ? headerRowH : 28);
    prevPresetButton.setVisible(true);
    nextPresetButton.setVisible(true);

    if (! filmHeader)
    {
        const int presetNavX = presetBoxX + presetWidth + presetGap;
        prevPresetButton.setBounds(presetNavX, headerRowY, presetNavWidth,
                                   headerRowH);
        nextPresetButton.setBounds(presetNavX + presetNavWidth + presetNavGap,
                                   headerRowY, presetNavWidth, headerRowH);
    }

    const int presetSaveX = filmHeader
                                ? filmSaveX
                                : (presetBoxX + presetWidth + presetGap
                                   + presetNavWidth + presetNavGap
                                   + presetNavWidth + presetGap);
    presetSaveButton.setBounds(presetSaveX, headerRowY, presetSaveWidth,
                               filmHeader ? headerRowH : 28);
    presetSaveAsButton.setBounds(presetSaveX + presetSaveWidth + presetGap,
                                 headerRowY, presetSaveAsWidth,
                                 filmHeader ? headerRowH : 28);

    // A horizontal MacroSixKnob draws its track 13 px inside its bounds (2 px
    // component padding + 11 px thumb radius). Offset the control so the
    // visible track starts exactly at the right anchor.
    constexpr int sliderTrackInset = designtokens::sliderTrackInset;
    constexpr int settingsXv05 = 1174;
    const int settingsSize = filmHeader ? filmPx(28) : 28;
    const int settingsX =
        filmHeader ? (designW - edgeMargin - settingsSize)
                   : settingsXv05;
    settingsButton.setBounds(settingsX, headerRowY, settingsSize,
                             filmHeader ? headerRowH : 28);

    int masterTrackStart = voicesColumnX;
    if (filmHeader)
    {
        const int meterWidth = filmPx(14);
        const int meterX = settingsX - filmPx(16) - meterWidth;
        // Track starts flush with the fifth column (VOICES); only the
        // remaining width up to the meter stays for the header slider.
        masterTrackStart = voicesColumnX;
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
    else
    {
        constexpr int masterSliderWidth = 196;

        if (masterVolume != nullptr)
            masterVolume->setBounds(voicesColumnX - sliderTrackInset, 17,
                                    masterSliderWidth, 46);

        // [bar] FX: ER (knob) > Comp > Tape - the master FX chain section,
        // matching the LFO section's width. "FX:" and the chevrons open the
        // overlay.
        int fxLeft = lfoColumnX;
        int fxWidth = sectionWidth;
        constexpr int fxY = 18;
        constexpr int fxHeight = 28;
        constexpr int frameInsetX = 5;
        const int fxRight = fxLeft + fxWidth - frameInsetX;
        constexpr int fxTitleWidth = 26;
        constexpr int tapeWidth = 38;
        constexpr int compWidth = 42;
        constexpr int erWidth = 22;
        constexpr int arrowWidth = 11;
        const bool v05Header = editorUsesNewTheme();
        const int mixWidth =
            v05Header ? designtokens::erMixKnobWidthV05 : 24;
        const int mixHeight =
            v05Header ? designtokens::erMixKnobHeightV05 : 40;
        constexpr int modSwitchInsetX = 8;
        constexpr int masterWidth = 6;

        const int switchX = fxLeft + modSwitchInsetX;
        masterFxSwitch.setBounds(switchX, fxY, masterWidth, fxHeight);

        const int chainX = switchX + masterWidth;
        const int itemWidth = fxTitleWidth + erWidth + mixWidth + arrowWidth
                              + compWidth + arrowWidth + tapeWidth;
        constexpr int gapCount = 7;
        const int freeSpace = fxRight - chainX - itemWidth;
        const int gapBase = juce::jmax(0, freeSpace / gapCount);
        const int gapExtra = juce::jmax(0, freeSpace) % gapCount;
        int gapIndex = 0;

        int x = chainX;
        auto nextGap = [&] { return gapBase + (gapIndex++ < gapExtra ? 1 : 0); };
        auto placeFx = [&](juce::Component& comp, int width)
        {
            x += nextGap();
            comp.setBounds(x, fxY, width, fxHeight);
            x += width;
        };

        placeFx(fxTitleButton, fxTitleWidth);
        placeFx(erButton, erWidth);

        x += nextGap();
        if (erMixKnob != nullptr)
        {
            erMixKnob->setCompactRotary(v05Header);
            erMixKnob->setBounds(x, v05Header ? fxY : fxY + 2, mixWidth,
                                 mixHeight);
        }
        x += mixWidth;

        placeFx(fxChainArrow1, arrowWidth);
        placeFx(compButton, compWidth);
        placeFx(fxChainArrow2, arrowWidth);
        placeFx(tapeButton, tapeWidth);

        masterFxFrame.setBounds(fxLeft, fxY, fxWidth, fxHeight);
        masterFxDim.setBounds(fxLeft, fxY, fxWidth, fxHeight);
        masterFxDim.toFront(false);

        const int trackRight = voicesColumnX - sliderTrackInset
                               + masterSliderWidth - sliderTrackInset;
        constexpr int meterWidth = 14;
        const int meterGap = (settingsX - trackRight - meterWidth) / 2;

        if (levelMeter != nullptr)
            levelMeter->setBounds(trackRight + meterGap, 18, meterWidth, 28);
    }

    // ---- Five-column plan: the only place that assigns section y and height ----
    const int colTop =
        filmHeader ? klangtheme::film::layout::panelTop
                   : designtokens::headerHeight;
    const int colBottom =
        filmHeader ? klangtheme::film::layout::columnBottom
                   : designtokens::columnBottom;

    // Film content starts below the 16..36 header rect: graph sections
    // at y=50 (14 px gap), other sections at y=44 (8 px gap).
    auto filmContentTopFor = [this](polyui::UiSectionBuilder* section)
    {
        if (section == filterSection.get()
            || section == filterEnvSection.get()
            || section == ampEnvSection.get())
            return 50;

        return 44;
    };

    auto contentSlot = [this, filmContentTopFor, filmHeader](polyui::UiSectionBuilder* section, int flex = 0)
    {
        polyui::ColumnSection slot;
        slot.section = section;
        slot.kind = polyui::ColumnSection::Kind::Content;
        slot.contentTop = filmHeader ? filmContentTopFor(section)
                                     : designtokens::contentTop;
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

    auto fixedSlot = [this, filmContentTopFor, filmHeader](polyui::UiSectionBuilder* section, int height)
    {
        polyui::ColumnSection slot;
        slot.section = section;
        slot.kind = polyui::ColumnSection::Kind::Fixed;
        slot.contentTop = filmHeader ? filmContentTopFor(section)
                                     : designtokens::contentTop;
        slot.contentBottom = 0;
        slot.fixedHeight = height;
        return slot;
    };

    auto titleSwitchBounds = [](juce::Rectangle<int> frame)
    {
        if (editorUsesNewTheme() && klangtheme::filmBase)
            return juce::Rectangle<int>(
                frame.getX() + 16,
                frame.getY() + 16,
                frame.getWidth() - 32, 20);

        return juce::Rectangle<int>(
            frame.getX() + designtokens::titleInsetX,
            frame.getY() + designtokens::titleSwitchInsetY,
            frame.getWidth() - 2 * designtokens::titleInsetX, 14);
    };

    // Film title dropdowns: bounds start 16 px left of the content edge so
    // the hover triangle fits into the section padding (prototype: prev
    // button cell at panel x = 0, text at x = 16).
    auto filmDropdownBounds = [this, &titleSwitchBounds](juce::Rectangle<int> frame)
    {
        if (editorUsesFilmTheme())
            return juce::Rectangle<int>(
                frame.getX(),
                frame.getY() + 16,
                frame.getWidth() - 32 + 16, 20);

        return titleSwitchBounds(frame);
    };

    polyui::ColumnPlan column1 { columnX(0), colTop, colBottom, colGap, {
        // fixed target height per design-system §5.3 (Macro-Body exception, §5.4).
        fixedSlot(macroOscSection.get(), filmHeader ? 448 : 436),
        canvasSlot(scopeSection.get(), 100, 1, 0) } };
    column1.width = colWidth;
    polyui::layoutColumn(column1);

    // Film: the top row sections share one height (350) and the bottom
    // row sections share the rest, so FILTER MODS matches LFO / MOD
    // MATRIX and FILTER matches the envelope sections at any height.
    polyui::ColumnPlan column2 { columnX(1), colTop, colBottom, colGap, {
        filmHeader ? fixedSlot(filterSection.get(), 350)
                   : contentSlot(filterSection.get()),
        contentSlot(filterModsSection.get(), 1) } };
    column2.width = colWidth;
    polyui::layoutColumn(column2);

    polyui::ColumnPlan column3 { columnX(2), colTop, colBottom, colGap, {
        filmHeader ? fixedSlot(filterEnvSection.get(), 350)
                   : contentSlot(filterEnvSection.get(), 1),
        filmHeader ? contentSlot(lfoSection.get(), 1)
                   : contentSlot(lfoSection.get()) } };
    column3.width = colWidth;
    polyui::layoutColumn(column3);

    polyui::ColumnPlan column4 { lfoColumnX, colTop, colBottom, colGap, {
        filmHeader ? fixedSlot(ampEnvSection.get(), 350)
                   : contentSlot(ampEnvSection.get(), 1),
        // effective contentTop is 32 - the custom mod-matrix layout offsets its
        // headers by +32 from the slot top (see layoutModMatrixSection).
        canvasSlot(modMatrixSection.get(), 260, filmHeader ? 1 : 0) } };
    column4.width = colWidth;
    polyui::layoutColumn(column4);

    polyui::ColumnPlan column5 { voicesColumnX, colTop, colBottom, colGap, {
        // Film: VOICES spans the same height as the OSC section (448).
        filmHeader ? fixedSlot(voicesSection.get(), 448)
                   : contentSlot(voicesSection.get()),
        contentSlot(ampSection.get(), 1) } };
    column5.width = colWidth;
    polyui::layoutColumn(column5);
    layoutFilmVoices();

    // The alternate envelope/LFO views share the primary slot.
    if (auxEnvSection != nullptr && filterEnvSection != nullptr)
        auxEnvSection->layout(filterEnvSection->getFrameBounds(),
                              filmHeader ? filmContentTopFor(filterEnvSection.get())
                                         : designtokens::contentTop);

    if (lfo2Section != nullptr && lfoSection != nullptr)
        lfo2Section->layout(lfoSection->getFrameBounds(),
                            filmHeader ? filmContentTopFor(lfoSection.get())
                                       : designtokens::contentTop);

    if (lfo3Section != nullptr && lfoSection != nullptr)
        lfo3Section->layout(lfoSection->getFrameBounds(),
                            filmHeader ? filmContentTopFor(lfoSection.get())
                                       : designtokens::contentTop);

    if (macroOscSection != nullptr)
    {
        auto macroBounds =
            filmDropdownBounds(macroOscSection->getFrameBounds());

        // Film OSC header sits at the prototype panel padding (16 px).
        if (filmHeader)
        {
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
        }

        macroOscTitleSwitch.setBounds(macroBounds);
    }

    if (filterEnvSection != nullptr)
        filterEnvTitleSwitch.setBounds(
            filmDropdownBounds(filterEnvSection->getFrameBounds()));

    if (lfoSection != nullptr)
    {
        const auto lfoRect = lfoSection->getFrameBounds();

        if (filmHeader)
        {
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
        }
        else
        {
            lfoTitleSwitch.setBounds(titleSwitchBounds(lfoRect));
        }
    }

    if (ampEnvSection != nullptr)
    {
        const auto ampEnvRect = ampEnvSection->getFrameBounds();
        ampEnvTitleSwitch.setBounds(filmDropdownBounds(ampEnvRect));

        const int innerX = ampEnvRect.getX() + designtokens::sectionInsetX;
        const int innerW = ampEnvRect.getWidth() - 2 * designtokens::sectionInsetX;
        // Film: leave more air between the SEQUENCER title band and the top
        // of the step faders, make the faders longer and spread the step
        // lights + Sync/knob row into the free lower panel space.
        const bool filmSeq = editorUsesFilmTheme();
        const int faderTop = ampEnvRect.getY() + (filmSeq ? 40 : 26);
        const int faderHeight =
            filmSeq ? 190
                    : (editorUsesNewTheme() ? designtokens::seqFaderHeightV05
                                            : 146);
        const int cellWidth = innerW / 5;

        for (int i = 0; i < 5; ++i)
            if (seqFaders[(size_t)i] != nullptr)
                seqFaders[(size_t)i]->setBounds(innerX + i * cellWidth, faderTop,
                                                cellWidth, faderHeight);

        const int lightY = faderTop + faderHeight + 4;

        if (seqLight != nullptr)
            seqLight->setBounds(innerX, lightY, innerW, 12);

        const int seqSyncH = editorUsesFilmTheme() ? 26 : 28;
        const int seqKnobY = lightY + (filmSeq ? 30 : 28);
        // The rotary knob circle is centred 25 px below its component top
        // (13 px = half the 26 px Sync button height).
        seqSyncButton.setBounds(
            innerX + 5,
            filmSeq ? seqKnobY + 12
                    : lightY + 46 + (28 - seqSyncH) / 2,
            44, seqSyncH);

        if (seqRangeKnob != nullptr)
            seqRangeKnob->setBounds(innerX + 53, seqKnobY, 68, 64);

        if (seqRateKnob != nullptr)
            seqRateKnob->setBounds(innerX + 127, seqKnobY, 68, 64);

        if (seqDivisionKnob != nullptr)
            seqDivisionKnob->setBounds(innerX + 127, seqKnobY, 68, 64);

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



