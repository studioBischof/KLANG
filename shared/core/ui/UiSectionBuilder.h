#pragma once

#include "PolyWidgets.h"
#include "UiLayout.h"
#include "FilmLayout.h"

#include "../DesignTokens.h"
#include "../UiFont.h"

#include <functional>
#include <map>
#include <memory>
#include <vector>

namespace polyui
{

// Builds one UI section (frame + children) from a UiSectionSpec.
// The widgets come from the kit in PolyWidgets.h; the spec only describes
// composition, spacing and texts. Both plug-ins use the same builder.
class UiSectionBuilder
{
public:
    UiSectionBuilder(juce::AudioProcessorValueTreeState& state,
                     juce::Component& parentComponent)
        : apvts(state), parent(parentComponent)
    {
    }

    // Resolves dynamic texts such as "model.timbre".
    std::function<juce::String(const juce::String& source)> resolveText;

    // Existing member widgets can take part in the layout ("component" nodes).
    void registerComponent(const juce::String& id, juce::Component* component)
    {
        registry[id] = component;
    }

    // Bespoke content (mod matrix, model row, scope) keeps its layout in the
    // editor; the JSON still provides frame, title and height.
    void registerCustomLayout(const juce::String& id,
                              std::function<void(juce::Rectangle<int>,
                                                 const UiNodeSpec&)> layoutFn)
    {
        customLayouts[id] = std::move(layoutFn);
    }

    // Optional bespoke layout for a builder-created node (e.g. the AMP knob
    // row with two stacked small knobs and the large volume knob). The
    // callback receives the node bounds and the created controls in
    // node.parameters order.
    using NodeLayoutFn = std::function<void(juce::Rectangle<int>,
                                            const UiNodeSpec&,
                                            const std::vector<juce::Component*>&)>;

    void registerNodeLayout(const juce::String& id, NodeLayoutFn layoutFn)
    {
        nodeLayouts[id] = std::move(layoutFn);
    }

    juce::Component* getComponent(const juce::String& id) const
    {
        const auto found = registry.find(id);
        return found != registry.end() ? found->second : nullptr;
    }

    juce::Component* getControlForParameter(const juce::String& parameterId) const
    {
        const auto found = controlsByParameter.find(parameterId);
        return found != controlsByParameter.end() ? found->second : nullptr;
    }

    bool build(const juce::File& jsonFile, const juce::String& sectionId,
               const UiSectionSpec& fallbackSpec)
    {
        clear();

        UiSectionSpec parsed;
        juce::String error;
        const bool ok = parseUiSectionFile(jsonFile, sectionId, parsed, error);

        // Older schema versions are migrated by rewriting the file. A newer
        // file (e.g. after a downgrade of the plug-in) is also rejected: the
        // running binary cannot know the newer fields.
        const int fileVersion = uiFileVersion(jsonFile);
        const bool staleVersion = fileVersion != uiSchemaVersion;

        // A section that references a custom layout which no longer exists is
        // stale (older file layout) - use the built-in spec instead.
        bool stale = staleVersion;

        if (ok)
            for (const auto& node : parsed.children)
                if (node.type == "custom"
                    && customLayouts.find(node.componentId) == customLayouts.end())
                    stale = true;

        // Keep existing user filter.json files in sync with the new filter
        // layout (response graph + the three rotary controls). Older files
        // only contain the horizontal sliders and no filterGraph node, or a
        // shorter graph that no longer matches the FILTER section height.
        if (ok && ! stale && sectionId == "filter")
        {
            bool hasFilterGraph = false;
            bool graphHasHeight = false;

            for (const auto& node : parsed.children)
                if (node.type == "custom" && node.componentId == "filterGraph")
                {
                    hasFilterGraph = true;
                    graphHasHeight = node.height >= 128;
                }

            if (! hasFilterGraph || ! graphHasHeight)
                stale = true;
        }

        // Glide and Voice Hold now live inside the VOICES section as titled
        // rows; older voices.json files without them are migrated.
        if (ok && ! stale && sectionId == "voices")
        {
            bool hasGlideRow = false;
            bool hasHoldRow = false;

            for (const auto& node : parsed.children)
            {
                if (node.type == "custom" && node.componentId == "glideRow")
                    hasGlideRow = true;

                if (node.type == "componentRow")
                    for (const auto& p : node.parameters)
                        if (p == "latchButton" || p == "killButton")
                            hasHoldRow = true;
            }

            if (! hasGlideRow || ! hasHoldRow)
                stale = true;
        }

        // LFO sections now use one compact 4-knob row in the 260 px slot
        // below Filter Envelope; older 2x2 files are migrated. The mode row
        // also carries the 1 SHOT button beside MONO/SYNC/FREE.
        if (ok && ! stale
            && (sectionId == "lfo" || sectionId == "lfo2" || sectionId == "lfo3"))
        {
            bool hasFourKnobRow = false;
            bool hasOneShotButton = false;

            for (const auto& node : parsed.children)
            {
                if (node.type == "knobRow" && node.parameters.size() == 4)
                    hasFourKnobRow = true;

                if (node.type == "componentRow")
                    for (const auto& p : node.parameters)
                        if (p == "lfoOneShotButton" || p == "lfo2OneShotButton"
                            || p == "lfo3OneShotButton")
                            hasOneShotButton = true;
            }

            if (! hasFourKnobRow || ! hasOneShotButton)
                stale = true;
        }

        // AMP now uses its bespoke row: two small stacked knobs plus the
        // full-size volume knob. Older amp.json files still hold one flat row
        // of three equal knobs and are migrated.
        if (ok && ! stale && sectionId == "amp")
        {
            bool hasAmpRow = false;

            for (const auto& node : parsed.children)
                if (node.type == "knobRow" && node.componentId == "ampRow"
                    && node.height >= 116)
                    hasAmpRow = true;

            if (! hasAmpRow)
                stale = true;
        }

        // Envelope sections use the same 128 px graph height as FILTER and
        // generous 27 px row gaps for the taller top row.
        if (ok && ! stale
            && (sectionId == "filterEnv" || sectionId == "auxEnv"
                || sectionId == "ampEnv"))
        {
            bool hasEnvelopeGraph = false;
            bool graphHasHeight = false;

            for (const auto& node : parsed.children)
                if (node.type == "custom"
                    && node.componentId == "envelopeGraph")
                {
                    hasEnvelopeGraph = true;
                    graphHasHeight = node.height >= 128;
                }

            if (! hasEnvelopeGraph || ! graphHasHeight)
                stale = true;
        }

        const bool useParsed = ok && ! stale;
        spec = useParsed ? parsed : fallbackSpec;
        parsedFromFile = useParsed;

        if (! useParsed && (! jsonFile.existsAsFile() || stale))
        {
            jsonFile.getParentDirectory().createDirectory();
            jsonFile.replaceWithText(uiSpecToJson(fallbackSpec));
        }

        frameComponent = std::make_unique<MacroSixSectionFrame>(spec.title);
        // Primary sections match the overlay emphasis group: OSC, FILTER,
        // both envelopes (incl. aux alternate) and VOICES.
        frameComponent->setPrimarySection(
            spec.id == "macroOsc" || spec.id == "filter"
            || spec.id == "filterEnv" || spec.id == "auxEnv"
            || spec.id == "ampEnv" || spec.id == "voices");
        // Film hero sections are OSC, FILTER, both envelopes and VOICES;
        // SCOPE, FILTER MODS, LFO, MOD MATRIX and AMP stay on anthracite.
        const bool filmHero =
            spec.id == "macroOsc" || spec.id == "filter"
            || spec.id == "filterEnv" || spec.id == "auxEnv"
            || spec.id == "ampEnv" || spec.id == "voices";
        frameComponent->setFilmHeroSection(filmHero);
        // Film FILTER: the filter-type dropdown takes the header row.
        // Film SCOPE: the editor draws title + PRE/POST/LFO segment itself.
        frameComponent->setFilmHideTitle(spec.id == "filter"
                                         || spec.id == "scope");
        parent.addAndMakeVisible(*frameComponent);

        std::function<void(juce::Component*, bool)> markFilmHero =
            [&markFilmHero](juce::Component* component, bool hero)
        {
            if (component == nullptr)
                return;

            component->getProperties().set("filmHero", hero);

            for (auto* child : component->getChildren())
                markFilmHero(child, hero);
        };

        for (const auto& node : spec.children)
        {
            std::vector<juce::Component*> made;
            buildNode(node, made);

            for (auto* component : made)
                markFilmHero(component, filmHero);

            nodeComponents.push_back(made);
        }

        frameComponent->toBack();
        return ok;
    }

    void layout(const juce::Rectangle<int>& frameBounds, int contentTop)
    {
        if (frameComponent == nullptr)
            return;

        lastContentTop = contentTop;
        frameComponent->setBounds(frameBounds);

        // Film panels use the prototype padding scaled to this canvas
        // (16 px on 1388 -> 14 px on 1220) on all sides.
        const int inset = klangtheme::filmBase
                              ? klangtheme::ui::layout::edgeMargin - 8
                              : designtokens::sectionInsetX;
        const int x = frameBounds.getX() + inset;
        const int width = frameBounds.getWidth() - inset * 2;
        int y = frameBounds.getY() + contentTop;
        nodeBounds.assign(spec.children.size(), {});
        bool consumedFilmVoicesRow = false;

        // Film LFO sections: title dropdown and wave title value share the
        // 20 px header (placed by the editor/builder), the curve strip sits
        // below it, then the three mode boxes and four 42 px knobs. The
        // prototype geometry ignores the V05 JSON row heights.
        const bool filmLfoSection =
            klangtheme::filmBase
            && (spec.id == "lfo" || spec.id == "lfo2"
                || spec.id == "lfo3");

        // Film design rule for stacked knob rows: the free height between
        // the block above (e.g. the mode toggle) and the panel bottom is
        // split evenly into the gaps above the first row, between the rows
        // and below the last row. Distances are measured on the visible knob
        // geometry (circle top to caption bottom), with 24 px (space::xl) as
        // the minimum gap. VOICES is excluded: its two knob rows merge into
        // one 4-knob row.
        std::vector<int> filmStackTopByIndex;

        if (klangtheme::filmBase && spec.id != "voices" && spec.id != "amp"
            && spec.children.size() >= 2)
        {
            size_t firstKnob = spec.children.size();

            for (size_t idx = 0; idx < spec.children.size(); ++idx)
                if (spec.children[idx].type == "knobRow")
                {
                    firstKnob = idx;
                    break;
                }

            bool trailing = firstKnob < spec.children.size();

            for (size_t idx = firstKnob;
                 idx < spec.children.size() && trailing; ++idx)
                if (spec.children[idx].type != "knobRow")
                    trailing = false;

            const size_t knobCount =
                trailing ? spec.children.size() - firstKnob : 0;

            if (trailing && knobCount >= 2)
            {
                int yBefore = frameBounds.getY() + contentTop;

                for (size_t idx = 0; idx < firstKnob; ++idx)
                {
                    const auto& node = spec.children[idx];
                    const int h =
                        (node.type == "toggle" || node.type == "componentRow")
                            ? klangtheme::ui::layout::buttonHeight
                            : node.height;
                    yBefore += node.spaceBefore + h;
                }

                constexpr int knobDiameter = 42;
                constexpr int captionGap = 6;
                constexpr int captionHeight = 14;
                constexpr int visualHeight =
                    knobDiameter + captionGap + captionHeight; // 62
                std::vector<int> topInsets;
                int totalVisual = 0;

                for (size_t idx = firstKnob;
                     idx < spec.children.size(); ++idx)
                {
                    const int h = spec.children[idx].height;
                    const int topInset = juce::jmax(
                        0, (h - captionHeight - knobDiameter) / 2);
                    topInsets.push_back(topInset);
                    totalVisual += visualHeight;
                }

                const int gaps = (int) knobCount + 1;
                const int freeSpace =
                    frameBounds.getBottom() - yBefore - totalVisual;
                const int baseGap = freeSpace / gaps;
                const int extra = freeSpace % gaps;
                const int gapFloor =
                    juce::jmax(klangtheme::ui::space::xl, baseGap);

                filmStackTopByIndex.assign(spec.children.size(), -1);
                int visualCursor = yBefore;

                for (size_t k = 0; k < knobCount; ++k)
                {
                    const int gap =
                        gapFloor
                        + (baseGap >= klangtheme::ui::space::xl
                                   && (int) k < extra
                               ? 1
                               : 0);
                    visualCursor += gap;
                    filmStackTopByIndex[firstKnob + k] =
                        visualCursor - topInsets[k];
                    visualCursor += visualHeight;
                }
            }
        }

        if (filmLfoSection)
        {
            const int frameTop = frameBounds.getY();
            const int buttonH = klangtheme::ui::layout::buttonHeight;

            // Prototype rhythm: 20 px header at 16, curve strip 32 px at 60,
            // mode boxes (26) at 117, four 42 px knobs in the standard 72 px
            // film knob row at 154 (caption sits right below the ring).
            const int headerTop = frameTop + klangtheme::ui::space::md;
            const int curveTop =
                headerTop + klangtheme::ui::layout::sectionHeaderHeight + klangtheme::ui::space::xl; // 60
            const int curveHeight = klangtheme::ui::space::xxl;                  // 32
            const int modeTop = curveTop + curveHeight + klangtheme::ui::space::xl + 1; // 117
            const int knobTop = modeTop + buttonH + klangtheme::ui::space::sm - 1; // 154
            const int knobRowHeight = 72;
            const int shapeW = 160;
            const int shapeRightOverhang = klangtheme::ui::space::sm; // 12

            for (size_t i = 0; i < spec.children.size(); ++i)
            {
                const auto& node = spec.children[i];
                const bool shapeChoice =
                    node.type == "choice"
                    && (node.parameter == "lfoShape"
                        || node.parameter == "lfo2Shape"
                        || node.parameter == "lfo3Shape");
                juce::Rectangle<int> bounds;

                if (shapeChoice)
                    bounds = { x + width - shapeW + shapeRightOverhang,
                               headerTop, shapeW,
                               klangtheme::ui::layout::sectionHeaderHeight };
                else if (node.type == "curveSwitch")
                    bounds = { x, curveTop, width, curveHeight };
                else if (node.type == "componentRow")
                    bounds = { x, modeTop, width, buttonH };
                else if (node.type == "knobRow")
                    bounds = { x, knobTop, width, knobRowHeight };
                else
                    bounds = { x, headerTop, width, 0 };

                if (i < nodeBounds.size())
                    nodeBounds[i] = bounds;

                if (i >= nodeComponents.size())
                    continue;

                auto& comps = nodeComponents[i];

                if (node.type == "componentRow" && ! comps.empty())
                {
                    std::vector<juce::Component*> cells(comps.begin(),
                                                        comps.end());
                    filmPlaceSegmented(bounds, cells.data(), (int) cells.size(),
                                       klangtheme::ui::space::xs);
                }
                else if (node.type == "knobRow" && ! comps.empty())
                {
                    for (auto* component : comps)
                        if (auto* knob =
                                dynamic_cast<MacroSixKnob*>(component))
                        {
                            knob->setRotaryAlign(
                                MacroSixKnob::RotaryAlign::Centre);
                            knob->setCaptionJustification(
                                juce::Justification::centred);
                        }

                    std::vector<juce::Component*> knobs(comps.begin(),
                                                        comps.end());
                    filmPlaceKnobs(bounds, knobs.data(), (int) knobs.size());
                }
                else
                {
                    for (auto* component : comps)
                        component->setBounds(bounds);
                }
            }

            return;
        }

        for (size_t i = 0; i < spec.children.size(); ++i)
        {
            const auto& node = spec.children[i];

            // Film FILTER: the filter-type choice becomes the section title
            // dropdown in the 20 px header (prototype layout); its body row
            // collapses so the curve keeps its top edge.
            if (klangtheme::filmBase && spec.id == "filter"
                && node.type == "choice" && node.parameter == "filterType")
            {
                const juce::Rectangle<int> header =
                    filmHeaderRow(frameBounds,
                                  klangtheme::ui::layout::panelPadding, 0);

                if (i < nodeBounds.size())
                    nodeBounds[i] = header;

                if (i < nodeComponents.size()
                    && ! nodeComponents[i].empty())
                    nodeComponents[i][0]->setBounds(header);

                continue;
            }

            // Film VOICES: the second knob row is consumed by the merge above.
            if (consumedFilmVoicesRow)
            {
                consumedFilmVoicesRow = false;

                if (i < nodeBounds.size())
                    nodeBounds[i] = { x, y, width, 0 };

                continue;
            }

            if (klangtheme::filmBase && spec.id == "voices"
                && node.type == "knobRow"
                && node.parameters.contains("voiceCount")
                && i + 1 < spec.children.size()
                && spec.children[i + 1].type == "knobRow"
                && spec.children[i + 1].parameters.contains("unison"))
            {
                // Prototype VOICES: one row of four knobs
                // (VOICES / UNISON / DETUNE / PAN SPREAD).
                const auto findKnob =
                    [this](size_t nodeIndex, const juce::String& pid)
                {
                    if (nodeIndex >= nodeComponents.size())
                        return (MacroSixKnob*) nullptr;

                    for (auto* component : nodeComponents[nodeIndex])
                    {
                        auto* knob = dynamic_cast<MacroSixKnob*>(component);

                        if (knob != nullptr
                            && knob->getParameterId() == pid)
                            return knob;
                    }

                    return (MacroSixKnob*) nullptr;
                };

                MacroSixKnob* ordered[4] = {
                    findKnob(i, "voiceCount"),
                    findKnob(i + 1, "unison"),
                    findKnob(i + 1, "detune"),
                    findKnob(i, "spread") };

                constexpr int mergedHeight = 80;
                constexpr int panSpreadExtraWidth = 14;

                if (i < nodeBounds.size())
                    nodeBounds[i] = { x, y, width, mergedHeight };

                for (int k = 0; k < 4; ++k)
                {
                    auto* knob = ordered[k];

                    if (knob == nullptr)
                        continue;

                    knob->setRotaryAlign(MacroSixKnob::RotaryAlign::Centre);
                    knob->setCaptionJustification(juce::Justification::centred);
                    knob->setTwoLineCaption(k == 3);

                    if (k == 3)
                        knob->setTitleText("PAN\nSPREAD");
                }

                // PAN SPREAD's two-line caption is wider than its column
                // on the narrower VST panels; widen that cell (centred on
                // the knob) into the section padding so "SPREAD" fits.
                juce::Component* knobComponents[4] = { ordered[0], ordered[1],
                                                       ordered[2], ordered[3] };
                filmPlaceKnobs({ x, y, width, mergedHeight }, knobComponents,
                               4, panSpreadExtraWidth);

                y += mergedHeight;
                consumedFilmVoicesRow = true;
                continue;
            }

            int gapBefore = node.spaceBefore;

            if (i < filmStackTopByIndex.size()
                && filmStackTopByIndex[i] >= 0)
                gapBefore = juce::jmax(0, filmStackTopByIndex[i] - y);

            // Film graph sections (FILTER + envelopes): prototype rhythm -
            // graph 140 px, 10 px to the knob row (72 px), 14 px to the
            // choice/subtype row below.
            const bool filmGraphSection =
                klangtheme::filmBase
                && (spec.id == "filter" || spec.id == "filterEnv"
                    || spec.id == "auxEnv" || spec.id == "ampEnv");

            if (filmGraphSection)
            {
                if (node.type == "knobRow")
                    gapBefore = klangtheme::ui::layout::blockGap;
                else if (node.type == "choice" || node.type == "component")
                    gapBefore = klangtheme::ui::layout::buttonHeight
                                + klangtheme::ui::space::xs; // 34
            }

            // V05 Dark theme: the envelope fader row gains a little height and
            // the Env Mode choice below it moves up to keep the frame balanced.
            if (editorUsesNewTheme() && i > 0
                && spec.children[i - 1].type == "vSliderRow"
                && node.type == "choice")
                gapBefore = juce::jmin(gapBefore,
                                       designtokens::vSliderChoiceGapV05);

            y += gapBefore;

            const bool v05FaderRow =
                editorUsesNewTheme() && node.type == "vSliderRow";
            const auto nodeLayoutIt =
                node.componentId.isNotEmpty()
                    ? nodeLayouts.find(node.componentId)
                    : nodeLayouts.end();
            const bool hasNodeLayout =
                nodeLayoutIt != nodeLayouts.end()
                && nodeLayoutIt->second != nullptr;
            bool ringRow = false;

            if (editorUsesNewTheme() && node.type == "knobRow"
                && ! hasNodeLayout)
                for (const auto& parameter : node.parameters)
                    if (parameter == "ampVolume")
                        ringRow = true;

            const int nodeTop =
                y - (v05FaderRow ? designtokens::vSliderRowTopTrimV05 : 0);
            int nodeHeight =
                node.height
                + (v05FaderRow
                       ? designtokens::vSliderRowExtraV05
                             + designtokens::vSliderRowTopTrimV05
                       : (ringRow ? designtokens::knobRingRowExtraV05 : 0));

            if (filmGraphSection)
            {
                if (node.type == "custom")
                    nodeHeight = klangtheme::ui::layout::graphHeight;
                else if (node.type == "knobRow")
                    nodeHeight = 72;
                else if (node.type == "choice"
                         || node.type == "component")
                    nodeHeight =
                        klangtheme::ui::layout::controlHeight; // Film: label left, value right
            }

            // Film: toggle/segmented rows use the standard 26 px button
            // height (prototype rule for all buttons).
            if (klangtheme::filmBase
                && (node.type == "toggle" || node.type == "componentRow"))
                nodeHeight = klangtheme::ui::layout::buttonHeight;

            if (i < nodeBounds.size())
                nodeBounds[i] = { x, nodeTop, width, nodeHeight };

            if (hasNodeLayout)
            {
                static const std::vector<juce::Component*> noComponents;
                const auto& comps =
                    i < nodeComponents.size() ? nodeComponents[i] : noComponents;
                nodeLayoutIt->second({ x, nodeTop, width, nodeHeight },
                                     node, comps);
                y = nodeTop + nodeHeight;
                continue;
            }

            if (node.type == "custom")
            {
                const auto found = customLayouts.find(node.componentId);

                if (found != customLayouts.end() && found->second != nullptr)
                    found->second({ x, nodeTop, width, nodeHeight }, node);

                y = nodeTop + nodeHeight;
                continue;
            }

            if (i >= nodeComponents.size())
                continue;

            auto& comps = nodeComponents[i];
            const bool gridded = node.type == "knobRow" || node.type == "vSliderRow"
                                 || node.type == "knobGrid" || node.type == "componentRow";

            // Knob rows: equal columns, so the row is symmetric around the
            // section centre. Each circle sits in the middle of its column and
            // the caption is centred underneath it; a column only grows as far
            // as its caption needs.
            if (node.type == "knobRow" && comps.size() > 1)
            {
                // Three knobs get 66 px each in the 200 px content area.
                const int innerGap = comps.size() == 3
                                         ? designtokens::knobRowGap3
                                         : designtokens::knobRowGap2;
                const int count = (int) comps.size();
                const int itemWidth = (width - innerGap * (count - 1)) / count;

                for (int knobIndex = 0; knobIndex < count; ++knobIndex)
                {
                    auto* knob = dynamic_cast<MacroSixKnob*>(comps[(size_t) knobIndex]);
                    const int centre = x + knobIndex * (itemWidth + innerGap) + itemWidth / 2;
                    int compWidth = itemWidth;

                    if (knob != nullptr)
                    {
                        knob->setRotaryAlign(MacroSixKnob::RotaryAlign::Centre);
                        knob->setCaptionJustification(juce::Justification::centred);

                        // Restore the single-line caption outside the film
                        // merged Voices row.
                        if (knob->getParameterId() == "spread")
                        {
                            knob->setTwoLineCaption(false);
                            knob->setTitleText("PAN SPREAD");
                        }

                        compWidth = juce::jmax(itemWidth,
                                               knob->getCaptionPreferredWidth() + 2);
                    }

                    // A caption that would leave the content area moves inward.
                    compWidth = juce::jmin(compWidth, width);
                    const int left = juce::jlimit(x, x + width - compWidth,
                                                  centre - compWidth / 2);

                    comps[(size_t) knobIndex]->setBounds(left, nodeTop, compWidth, nodeHeight);
                }

                y = nodeTop + nodeHeight;
                continue;
            }

            // Envelope fader rows with curve switches interleaved between the
            // four faders (A | curve | D | curve | S | curve | R).
            if (node.type == "vSliderRow" && node.curveParameters.size() == 3
                && comps.size() == node.parameters.size() + 3)
            {
                constexpr int curveWidth = designtokens::curveSwitchWidth;
                constexpr int curveHeight = designtokens::curveSwitchHeight;
                const int sliderCount = juce::jmax(1, (int)node.parameters.size());
                const int sliderWidth = (width - curveWidth * 3) / sliderCount;
                const int curveTop =
                    nodeTop
                    + (nodeHeight - designtokens::curveVerticalTrim - curveHeight) / 2;
                int posX = x;
                int sliderIndex = 0;

                for (size_t c = 0; c < comps.size(); ++c)
                {
                    auto* component = comps[c];

                    if (dynamic_cast<EnvelopeShapeButton*>(component) != nullptr)
                    {
                        component->setBounds(posX, curveTop, curveWidth, curveHeight);
                        posX += curveWidth;
                    }
                    else
                    {
                        const bool lastSlider = sliderIndex == sliderCount - 1;
                        const int thisWidth = lastSlider ? (x + width - posX)
                                                         : sliderWidth;
                        component->setBounds(posX, nodeTop, thisWidth, nodeHeight);
                        posX += thisWidth;
                        ++sliderIndex;
                    }
                }

                y = nodeTop + nodeHeight;
                continue;
            }

            if (gridded && comps.size() > 1)
            {
                constexpr int innerGap = designtokens::gridInnerGap;
                const int count = (int) comps.size();
                const int columns = node.type == "knobGrid"
                                        ? designtokens::knobGridColumns
                                        : count;
                const int rows = (count + columns - 1) / columns;
                const int rowHeight = rows > 0 ? nodeHeight / rows : nodeHeight;
                const int itemWidth = (width - innerGap * (columns - 1)) / columns;

                for (int c = 0; c < count; ++c)
                {
                    const int col = c % columns;
                    const int row = c / columns;
                    comps[(size_t) c]->setBounds(x + col * (itemWidth + innerGap),
                                                 nodeTop + row * rowHeight, itemWidth,
                                                 rowHeight);
                }
            }
            else
            {
                // Film panel value dropdowns need room left of their text for
                // the flanking hover arrow (the section content starts at the
                // frame padding). Widen the control left by the shared arrow
                // room; its text/caption stay on the section content edge.
                juce::Rectangle<int> compBounds(x, nodeTop, width, nodeHeight);
                int bleed = 0;

                if (klangtheme::filmBase
                    && (node.type == "choice" || node.type == "component"))
                    bleed = klangtheme::ui::listLayout::valueArrowRoom;

                if (bleed > 0)
                {
                    // Right-aligned Film values keep their text flush with
                    // the content edge; reserve the same arrow room on the
                    // right for the flanking hover triangle so it stays
                    // hit-testable inside the widened control.
                    bool rightAlign = false;

                    for (auto* component : comps)
                        if (component != nullptr
                            && (bool) component->getProperties().getWithDefault(
                                "filmValueRightAlign", false))
                            rightAlign = true;

                    compBounds.setX(x - bleed);
                    compBounds.setWidth(
                        width + bleed
                        + (rightAlign
                               ? klangtheme::ui::listLayout::valueArrowRoom
                               : 0));
                }

                for (auto* component : comps)
                {
                    if (bleed > 0)
                        component->getProperties().set("filmLeftBleed", bleed);

                    component->setBounds(compBounds);
                }
            }

            y = nodeTop + nodeHeight;
        }
    }

    void layout(const juce::Rectangle<int>& frameBounds)
    {
        layout(frameBounds, spec.contentTop);
    }

    void clear()
    {
        for (auto& component : controls)
            parent.removeChildComponent(component.get());

        controls.clear();
        nodeComponents.clear();
        nodeBounds.clear();
        controlsByParameter.clear();
        frameComponent.reset();
    }

    // Re-resolves every text node that reads from a dynamic source, e.g. the
    // model descriptions of the macro oscillator.
    void refreshTexts()
    {
        if (resolveText == nullptr)
            return;

        for (auto& entry : dynamicTexts)
            entry.setter(resolveText(entry.source));
    }

    void setTitleLineRightInset(int inset)
    {
        if (frameComponent != nullptr)
            frameComponent->setTitleLineRightInset(inset);
    }

    // Film: hides the painted section title when an editor-owned title
    // dropdown/switch takes over the header row (ignored by other themes).
    void setFilmHideTitle(bool shouldHide)
    {
        if (frameComponent != nullptr)
            frameComponent->setFilmHideTitle(shouldHide);
    }

    void setVisible(bool shouldBeVisible)
    {
        if (frameComponent != nullptr)
            frameComponent->setVisible(shouldBeVisible);

        for (auto& control : controls)
            control->setVisible(shouldBeVisible);
    }

    const UiSectionSpec& getSpec() const noexcept { return spec; }

    // Sum of the child rows, without the section bands.
    int nodeStackHeight() const noexcept
    {
        int height = 0;
        for (const auto& node : spec.children)
            height += node.spaceBefore + node.height;
        return height;
    }

    int naturalHeight(int contentTop, int contentBottom) const noexcept
    {
        int height = contentTop + nodeStackHeight() + contentBottom;

        if (klangtheme::filmBase)
        {
            // Film FILTER: the filter-type row (8 + 28) moves into the header.
            // Film VOICES: two knob rows (128) become one merged row (80).
            if (spec.id == "filter")
                height -= 36;
            else if (spec.id == "voices")
                height -= 48;
        }

        return height;
    }

    juce::Rectangle<int> getFrameBounds() const noexcept
    {
        return frameComponent != nullptr ? frameComponent->getBounds()
                                         : juce::Rectangle<int>();
    }

    bool isVisible() const noexcept
    {
        return frameComponent != nullptr && frameComponent->isVisible();
    }

    // Geometry report used by --dump-layout / --verify-layout. Reported values
    // are the actual bounds after layout(), not the spec.
    juce::var dumpLayout() const
    {
        auto* obj = new juce::DynamicObject();
        obj->setProperty("id", spec.id);
        obj->setProperty("title", spec.title);

        const auto frame = getFrameBounds();
        const bool visible = isVisible();
        obj->setProperty("visible", visible);
        obj->setProperty("frame", rectToVar(frame));
        obj->setProperty("contentTop", lastContentTop);
        obj->setProperty("contentRect",
                         rectToVar({ frame.getX(),
                                     frame.getY() + lastContentTop,
                                     frame.getWidth(),
                                     frame.getHeight() - lastContentTop }));

        juce::Array<juce::var> nodes;
        for (size_t i = 0; i < spec.children.size(); ++i)
        {
            const auto& node = spec.children[i];
            auto* entry = new juce::DynamicObject();
            entry->setProperty("index", (int) i);
            entry->setProperty("type", node.type);
            const bool v05FaderRow =
                editorUsesNewTheme() && node.type == "vSliderRow";
            entry->setProperty(
                "height",
                node.height
                    + (v05FaderRow
                           ? designtokens::vSliderRowExtraV05
                                 + designtokens::vSliderRowTopTrimV05
                           : 0));
            entry->setProperty("spaceBefore", node.spaceBefore);
            if (i < nodeBounds.size())
                entry->setProperty("bounds", rectToVar(nodeBounds[i]));
            nodes.add(juce::var(entry));
        }
        obj->setProperty("nodes", nodes);
        return juce::var(obj);
    }

    const std::vector<std::unique_ptr<juce::Component>>& getControls() const noexcept
    {
        return controls;
    }
    bool loadedFromFile() const noexcept { return parsedFromFile; }

private:
    static juce::var rectToVar(juce::Rectangle<int> r)
    {
        auto* obj = new juce::DynamicObject();
        obj->setProperty("x", r.getX());
        obj->setProperty("y", r.getY());
        obj->setProperty("w", r.getWidth());
        obj->setProperty("h", r.getHeight());
        return juce::var(obj);
    }
    void buildNode(const UiNodeSpec& node, std::vector<juce::Component*>& made)
    {
        const auto text = resolveNodeText(node);

        auto add = [&](std::unique_ptr<juce::Component> component,
                       const juce::String& parameterId)
        {
            auto* raw = component.get();

            if (parameterId.isNotEmpty())
                raw->getProperties().set("tooltipKey", parameterId);

            parent.addAndMakeVisible(*raw);

            if (parameterId.isNotEmpty())
                controlsByParameter[parameterId] = raw;

            made.push_back(raw);
            controls.push_back(std::move(component));
        };

        if (node.type == "knobRow")
        {
            for (int i = 0; i < node.parameters.size(); ++i)
            {
                if (apvts.getParameter(node.parameters[i]) == nullptr)
                    continue;

                const auto label = i < node.labels.size() ? node.labels[i] : juce::String();
                const auto& paramId = node.parameters[i];

                auto knob = std::make_unique<MacroSixKnob>(apvts, paramId, label,
                                                           MacroSixKnobStyle::Rotary);
                knob->setTextBoxWidth(42);

                // Envelope stage knobs swap their label for the current value
                // while adjusting, independent of the global numbers mode.
                const bool isEnvelopeStage =
                    (paramId.startsWith("filter") || paramId.startsWith("amp")
                     || paramId.startsWith("aux"))
                    && (paramId.endsWith("Attack") || paramId.endsWith("Decay")
                        || paramId.endsWith("Sustain")
                        || paramId.endsWith("Release"));

                if (isEnvelopeStage)
                    knob->setForceDragValue(true);

                add(std::move(knob), paramId);
            }

            return;
        }

        if (node.type == "vSliderRow")
        {
            const bool hasCurves = node.curveParameters.size() == 3;

            for (int i = 0; i < node.parameters.size(); ++i)
            {
                if (apvts.getParameter(node.parameters[i]) == nullptr)
                    continue;

                const auto label = i < node.labels.size() ? node.labels[i] : juce::String();

                auto knob = std::make_unique<MacroSixKnob>(apvts, node.parameters[i], label,
                                                           MacroSixKnobStyle::Vertical);
                add(std::move(knob), node.parameters[i]);

                // The envelope curve switches sit between the faders: after
                // Attack (rising) and after Decay / Sustain (falling).
                if (hasCurves && i < 3)
                {
                    if (apvts.getParameter(node.curveParameters[i]) == nullptr)
                        continue;

                    auto curve = std::make_unique<EnvelopeShapeButton>(
                        apvts, node.curveParameters[i], i == 0);
                    add(std::move(curve), node.curveParameters[i]);
                }
            }

            return;
        }

        if (node.type == "knobGrid")
        {
            for (int i = 0; i < node.parameters.size(); ++i)
            {
                if (apvts.getParameter(node.parameters[i]) == nullptr)
                    continue;

                const auto label = i < node.labels.size() ? node.labels[i] : juce::String();

                auto knob = std::make_unique<MacroSixKnob>(apvts, node.parameters[i], label,
                                                           MacroSixKnobStyle::Rotary);
                knob->setTextBoxWidth(42);
                add(std::move(knob), node.parameters[i]);
            }

            return;
        }

        if (node.type == "curveSwitch")
        {
            if (apvts.getParameter(node.parameter) == nullptr)
                return;

            auto curve = std::make_unique<LfoCurveSlider>(apvts, node.parameter);
            add(std::move(curve), node.parameter);
            return;
        }

        if (node.type == "slider")
        {
            if (apvts.getParameter(node.parameter) == nullptr)
                return;

            auto knob = std::make_unique<MacroSixKnob>(apvts, node.parameter, text,
                                                       MacroSixKnobStyle::Horizontal);

            if (! node.showTitle)
                knob->setLabelVisible(false);

            knob->setFullWidthTrack(true);

            add(std::move(knob), node.parameter);
            return;
        }

        if (node.type == "knob")
        {
            if (apvts.getParameter(node.parameter) == nullptr)
                return;

            auto knob = std::make_unique<MacroSixKnob>(apvts, node.parameter, text,
                                                       MacroSixKnobStyle::Rotary);
            knob->setTextBoxWidth(42);
            add(std::move(knob), node.parameter);
            return;
        }

        if (node.type == "toggle")
        {
            if (apvts.getParameter(node.parameter) == nullptr)
                return;

            auto toggle = std::make_unique<MacroSixToggle>(apvts, node.parameter, text);
            toggle->setLabelVisible(false);

            // Film Filter Mods Poly|Paraphonic: split the two cells exactly
            // at the centreline so the toggle does not lean toward the longer
            // Paraphonic label.
            if (node.parameter == "filterMode")
                toggle->getProperties().set("filmSplitEven", true);

            add(std::move(toggle), node.parameter);
            return;
        }

        if (node.type == "choice")
        {
            if (apvts.getParameter(node.parameter) == nullptr)
                return;

            auto choice = std::make_unique<MacroSixChoice>(apvts, node.parameter, text);
            choice->setLabelVisible(node.showTitle);

            // Dropdown choices are listed alphabetically by default while the
            // parameter indices stay untouched. A menu can opt out with
            // "sort": false to keep its parameter order.
            if (node.sortItems)
                choice->setSortedItems(true);

            add(std::move(choice), node.parameter);
            return;
        }

        if (node.type == "title" || node.type == "caption")
        {
            auto label = std::make_unique<juce::Label>();
            label->setText(text, juce::dontSendNotification);
            styleCaptionLabel(*label);
            label->setJustificationType(juce::Justification::centredLeft);
            label->setInterceptsMouseClicks(false, false);

            if (node.componentId.isNotEmpty())
                registry[node.componentId] = label.get();

            if (node.textFrom.isNotEmpty())
            {
                auto* raw = label.get();
                dynamicTexts.push_back({ [raw](const juce::String& value)
                                         {
                                             raw->setText(value,
                                                          juce::dontSendNotification);
                                         },
                                         node.textFrom });
            }

            add(std::move(label), {});
            return;
        }

        if (node.type == "description")
        {
            auto editor = std::make_unique<juce::TextEditor>();
            editor->setMultiLine(true);
            editor->setReadOnly(true);
            editor->setCaretVisible(false);
            editor->setScrollbarsShown(false);
            editor->setPopupMenuEnabled(false);
            editor->setColour(juce::TextEditor::backgroundColourId,
                              juce::Colours::transparentBlack);
            editor->setColour(juce::TextEditor::textColourId, dimText);
            editor->setColour(juce::TextEditor::outlineColourId,
                              juce::Colours::transparentBlack);
            editor->setColour(juce::TextEditor::focusedOutlineColourId,
                              juce::Colours::transparentBlack);
            editor->setFont(juce::Font(klangfont::options(designtokens::typography::body)));
            editor->setJustification(juce::Justification::topLeft);
            editor->setInterceptsMouseClicks(false, false);
            editor->setText(text, false);

            if (node.componentId.isNotEmpty())
                registry[node.componentId] = editor.get();

            if (node.textFrom.isNotEmpty())
            {
                auto* raw = editor.get();
                dynamicTexts.push_back({ [raw](const juce::String& value)
                                         {
                                             raw->setText(value, false);
                                         },
                                         node.textFrom });
            }

            add(std::move(editor), {});
            return;
        }

        if (node.type == "component" || node.type == "componentRow")
        {
            const auto& ids = node.type == "component" ? juce::StringArray{ node.componentId }
                                                       : node.parameters;

            for (const auto& id : ids)
            {
                const auto found = registry.find(id);

                if (found != registry.end() && found->second != nullptr)
                    made.push_back(found->second);
            }

            return;
        }
    }

    juce::String resolveNodeText(const UiNodeSpec& node) const
    {
        if (node.textFrom.isNotEmpty() && resolveText != nullptr)
        {
            const auto resolved = resolveText(node.textFrom);

            if (resolved.isNotEmpty())
                return resolved;
        }

        return node.text;
    }

    static juce::String uiSpecToJson(const UiSectionSpec& s)
    {
        auto* root = new juce::DynamicObject();
        juce::Array<juce::var> sections;
        sections.add(uiSectionToVar(s));
        root->setProperty("version", uiSchemaVersion);
        root->setProperty("sections", sections);
        return juce::JSON::toString(juce::var(root), true);
    }

    juce::AudioProcessorValueTreeState& apvts;
    juce::Component& parent;
    UiSectionSpec spec;
    std::unique_ptr<MacroSixSectionFrame> frameComponent;
    std::vector<std::unique_ptr<juce::Component>> controls;
    std::vector<std::vector<juce::Component*>> nodeComponents;
    std::vector<juce::Rectangle<int>> nodeBounds;
    int lastContentTop = designtokens::contentTop;
    std::map<juce::String, juce::Component*> registry;

    struct DynamicText
    {
        std::function<void(const juce::String&)> setter;
        juce::String source;
    };

    std::vector<DynamicText> dynamicTexts;
    std::map<juce::String, std::function<void(juce::Rectangle<int>,
                                              const UiNodeSpec&)>> customLayouts;
    std::map<juce::String, NodeLayoutFn> nodeLayouts;
    std::map<juce::String, juce::Component*> controlsByParameter;
    bool parsedFromFile = false;
};

} // namespace polyui
