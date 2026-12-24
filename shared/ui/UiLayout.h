#pragma once

#include <juce_core/juce_core.h>

#include "../DesignTokens.h"

#include <vector>

// Small declarative UI schema. It describes which widgets a section contains
// and how they are stacked vertically; the widgets themselves (the "kit") stay
// in C++.
namespace polyui
{

// Bumped whenever the section schema changes in a breaking way.
inline constexpr int uiSchemaVersion = 54;

// Vocabulary
//   section -> "title"    : the heading inside the section frame
//   heading -> "title"    : a caption above a control (accent, 11 px bold)
//   label                : the small caption under a rotary control ("labels")
//   description          : longer, dim explanatory text (13 px, wrapped)
struct UiNodeSpec
{
    juce::String type;              // "knobRow", "knob", "title", "description", "toggle", "choice"
    juce::String parameter;         // single parameter id
    juce::StringArray parameters;   // parameter ids for knobRow
    juce::StringArray curveParameters; // shape toggles for vSliderRow (A, D, R)
    juce::StringArray labels;       // captions under the controls
    juce::String text;              // static text
    juce::String textFrom;          // dynamic text source, e.g. "model.timbre"
    juce::String componentId;       // registry id for "component" nodes
    bool showTitle = false;         // slider/choice: show the control's own title
    bool sortItems = true;          // choice: alphabetical by default; false keeps parameter order
    int height = designtokens::rowChoice;
    int spaceBefore = 0;            // pixels above this node
};

struct UiSectionSpec
{
    juce::String id;
    juce::String title;
    int height = 264;   // legacy: frame height comes from the column plan
    int contentTop = designtokens::contentTop;   // frame top to the first child (was spaceAfterSectionTitle)
    std::vector<UiNodeSpec> children;
};

// Built-in default: used when no JSON file exists or parsing fails.
inline UiSectionSpec defaultVoicesSection()
{
    UiSectionSpec s;
    s.id = "voices";
    s.title = "VOICES";
    s.height = 286;
    s.contentTop = designtokens::contentTop;

    auto add = [&s](UiNodeSpec n) { s.children.push_back(std::move(n)); };

    {
        UiNodeSpec n;
        n.type = "knobRow";
        n.parameters = { "voiceCount", "spread" };
        n.labels = { "Voices", "Pan Spread" };
        n.height = designtokens::rowKnobs;
        n.spaceBefore = 0;
        add(n);
    }
    {
        UiNodeSpec n;
        n.type = "knobRow";
        n.parameters = { "unison", "detune" };
        n.labels = { "Unison", "Detune" };
        n.height = designtokens::rowKnobs;
        n.spaceBefore = 0;
        add(n);
    }
    {
        UiNodeSpec n;
        n.type = "title";
        n.text = "VOICE PHASE";
        n.height = designtokens::rowTitle;
        n.spaceBefore = 18;
        add(n);
    }
    {
        UiNodeSpec n;
        n.type = "toggle";
        n.parameter = "oscTrigger";
        n.height = designtokens::rowToggle;
        n.spaceBefore = 0;
        add(n);
    }
    {
        UiNodeSpec n;
        n.type = "title";
        n.text = "STEAL MODE FILTER+AMP";
        n.height = designtokens::rowTitle;
        n.spaceBefore = 6;
        add(n);
    }
    {
        UiNodeSpec n;
        n.type = "toggle";
        n.parameter = "stealMode";
        n.height = designtokens::rowToggle;
        n.spaceBefore = 0;
        add(n);
    }
    return s;
}



inline UiSectionSpec defaultFilterSection()
{
    UiSectionSpec s;
    s.id = "filter";
    s.title = "FILTER";
    s.height = 284;
    s.contentTop = designtokens::contentTop;

    auto add = [&s](UiNodeSpec n) { s.children.push_back(std::move(n)); };

    // Filter response display, then the filter type row with its step
    // buttons, three rotary controls and the character/subtype dropdown.
    { UiNodeSpec n; n.type = "custom"; n.componentId = "filterGraph";
      n.height = 80; n.spaceBefore = 0; add(n); }
    { UiNodeSpec n; n.type = "choice"; n.parameter = "filterType";
      n.height = designtokens::rowChoice; n.spaceBefore = 8; add(n); }
    { UiNodeSpec n; n.type = "knobRow";
      n.parameters = { "cutoff", "resonance", "drive" };
      n.labels = { "Cutoff", "Resonance", "Drive" };
      n.height = designtokens::rowKnobs; n.spaceBefore = 8; add(n); }
    { UiNodeSpec n; n.type = "component"; n.componentId = "filterSubtype";
      n.height = 46; n.spaceBefore = 10; add(n); }

    return s;
}

inline UiSectionSpec defaultFilterEnvSection()
{
    UiSectionSpec s;
    s.id = "filterEnv";
    // The title row is drawn by the FILTER ENVELOPE / AUX ENVELOPE switch.
    s.title = "";
    s.height = 304;
    s.contentTop = designtokens::contentTop;

    {
        UiNodeSpec n;
        n.type = "vSliderRow";
        n.parameters = { "filterAttack", "filterDecay", "filterSustain", "filterRelease" };
        n.curveParameters = { "filterAttackCurve", "filterDecayCurve",
                              "filterReleaseCurve" };
        n.labels = { "A", "D", "S", "R" };
        n.height = 199;
        n.spaceBefore = 0;
        s.children.push_back(n);
    }
    {
        UiNodeSpec n;
        n.type = "choice";
        n.parameter = "envMode";
        n.text = "Env Mode";
        n.showTitle = true;
        n.height = designtokens::rowChoiceTitled;
        n.spaceBefore = 8;
        s.children.push_back(n);
    }

    return s;
}

inline UiSectionSpec defaultAuxEnvSection()
{
    UiSectionSpec s;
    s.id = "auxEnv";
    s.title = "";
    s.height = 304;
    s.contentTop = designtokens::contentTop;

    {
        UiNodeSpec n;
        n.type = "vSliderRow";
        n.parameters = { "auxAttack", "auxDecay", "auxSustain", "auxRelease" };
        n.curveParameters = { "auxAttackCurve", "auxDecayCurve",
                              "auxReleaseCurve" };
        n.labels = { "A", "D", "S", "R" };
        n.height = 199;
        n.spaceBefore = 0;
        s.children.push_back(n);
    }
    {
        UiNodeSpec n;
        n.type = "choice";
        n.parameter = "auxEnvMode";
        n.text = "Env Mode";
        n.showTitle = true;
        n.height = designtokens::rowChoiceTitled;
        n.spaceBefore = 8;
        s.children.push_back(n);
    }

    return s;
}

inline UiSectionSpec defaultAmpEnvSection(int height = 0)
{
    UiSectionSpec s;
    s.id = "ampEnv";
    // The title row is drawn by the AMP ENV / SEQ switch in the editor.
    s.title = "";
    s.height = height > 0 ? height : 304;
    s.contentTop = designtokens::contentTop;

    {
        UiNodeSpec n;
        n.type = "vSliderRow";
        n.parameters = { "ampAttack", "ampDecay", "ampSustain", "ampRelease" };
        n.curveParameters = { "ampAttackCurve", "ampDecayCurve", "ampReleaseCurve" };
        n.labels = { "A", "D", "S", "R" };
        n.height = 199;
        n.spaceBefore = 0;
        s.children.push_back(n);
    }
    {
        UiNodeSpec n;
        n.type = "choice";
        n.parameter = "ampEnvMode";
        n.text = "Env Mode";
        n.showTitle = true;
        n.height = designtokens::rowChoiceTitled;
        n.spaceBefore = 8;
        s.children.push_back(n);
    }

    return s;
}



inline UiSectionSpec defaultGlideSection()
{
    UiSectionSpec s;
    s.id = "glide";
    s.title = "GLIDE";
    s.height = 80;
    s.contentTop = designtokens::contentTop;

    // Two buttons and the time knob; the editor lays them out.
    UiNodeSpec n;
    n.type = "custom";
    n.componentId = "glideRow";
    n.height = 40;
    n.spaceBefore = 0;
    s.children.push_back(n);
    return s;
}

inline UiSectionSpec defaultVoiceHoldSection()
{
    UiSectionSpec s;
    s.id = "voiceHold";
    s.title = "VOICE HOLD";
    s.height = 70;
    s.contentTop = designtokens::contentTop;

    UiNodeSpec n;
    n.type = "componentRow";
    n.parameters = { "latchButton", "killButton" };
    n.height = 28;
    n.spaceBefore = 0;
    s.children.push_back(n);
    return s;
}

inline UiSectionSpec defaultAmpSection(int height = 130)
{
    UiSectionSpec s;
    s.id = "amp";
    s.title = "AMP";
    s.height = height > 0 ? height : 130;
    s.contentTop = designtokens::contentTop;

    // All three fit in one row (3 × 66 px).
    UiNodeSpec n;
    n.type = "knobRow";
    n.parameters = { "velocityToAmp", "lfoToAmp", "ampVolume" };
    n.labels = { "Vel > Amp", "LFO1 > Amp", "Volume" };
    n.height = designtokens::rowKnobs;
    n.spaceBefore = 0;
    s.children.push_back(n);

    return s;
}

// height and curveGap differ per plug-in: polyPlaits is 20 px taller, and that
// room goes into the gap below the shape dropdown.
inline UiSectionSpec defaultLfoSection(int height = 328, int curveGap = 4)
{
    UiSectionSpec s;
    s.id = "lfo";
    s.title = "";
    s.height = height;
    s.contentTop = designtokens::contentTop;

    auto add = [&s](UiNodeSpec n) { s.children.push_back(std::move(n)); };

    { UiNodeSpec n; n.type = "choice"; n.parameter = "lfoShape"; n.text = "Shape";
      n.showTitle = true; n.height = designtokens::rowChoiceTitled; n.spaceBefore = 0; add(n); }
    { UiNodeSpec n; n.type = "curveSwitch"; n.parameter = "lfoCurve";
      n.height = 28; n.spaceBefore = curveGap; add(n); }
    { UiNodeSpec n; n.type = "componentRow";
      n.parameters = { "lfoModeButton", "lfoSyncButton", "lfoFreeButton" };
      n.height = 28; n.spaceBefore = 10; add(n); }
    { UiNodeSpec n; n.type = "knobRow"; n.parameters = { "lfoRate", "lfoDelay" };
      n.labels = { "LFO1 Rate", "LFO1 Delay" }; n.height = designtokens::rowKnobs; n.spaceBefore = 14; add(n); }
    { UiNodeSpec n; n.type = "knobRow"; n.parameters = { "lfoFade", "lfoFadeOut" };
      n.labels = { "LFO1 Fade In", "LFO1 Fade Out" }; n.height = designtokens::rowKnobs; n.spaceBefore = 10; add(n); }

    return s;
}

inline UiSectionSpec defaultLfo2Section(int height = 328, int curveGap = 4)
{
    UiSectionSpec s;
    s.id = "lfo2";
    s.title = "";
    s.height = height;
    s.contentTop = designtokens::contentTop;

    auto add = [&s](UiNodeSpec n) { s.children.push_back(std::move(n)); };

    { UiNodeSpec n; n.type = "choice"; n.parameter = "lfo2Shape"; n.text = "Shape";
      n.showTitle = true; n.height = designtokens::rowChoiceTitled; n.spaceBefore = 0; add(n); }
    { UiNodeSpec n; n.type = "curveSwitch"; n.parameter = "lfo2Curve";
      n.height = 28; n.spaceBefore = curveGap; add(n); }
    { UiNodeSpec n; n.type = "componentRow";
      n.parameters = { "lfo2ModeButton", "lfo2SyncButton", "lfo2FreeButton" };
      n.height = 28; n.spaceBefore = 10; add(n); }
    { UiNodeSpec n; n.type = "knobRow"; n.parameters = { "lfo2Rate", "lfo2Delay" };
      n.labels = { "LFO2 Rate", "LFO2 Delay" }; n.height = designtokens::rowKnobs; n.spaceBefore = 14; add(n); }
    { UiNodeSpec n; n.type = "knobRow"; n.parameters = { "lfo2Fade", "lfo2FadeOut" };
      n.labels = { "LFO2 Fade In", "LFO2 Fade Out" }; n.height = designtokens::rowKnobs; n.spaceBefore = 10; add(n); }

    return s;
}

inline UiSectionSpec defaultLfo3Section(int height = 328, int curveGap = 4)
{
    UiSectionSpec s;
    s.id = "lfo3";
    s.title = "";
    s.height = height;
    s.contentTop = designtokens::contentTop;

    auto add = [&s](UiNodeSpec n) { s.children.push_back(std::move(n)); };

    { UiNodeSpec n; n.type = "choice"; n.parameter = "lfo3Shape"; n.text = "Shape";
      n.showTitle = true; n.height = designtokens::rowChoiceTitled; n.spaceBefore = 0; add(n); }
    { UiNodeSpec n; n.type = "curveSwitch"; n.parameter = "lfo3Curve";
      n.height = 28; n.spaceBefore = curveGap; add(n); }
    { UiNodeSpec n; n.type = "componentRow";
      n.parameters = { "lfo3ModeButton", "lfo3SyncButton", "lfo3FreeButton" };
      n.height = 28; n.spaceBefore = 10; add(n); }
    { UiNodeSpec n; n.type = "knobRow"; n.parameters = { "lfo3Rate", "lfo3Delay" };
      n.labels = { "LFO3 Rate", "LFO3 Delay" }; n.height = designtokens::rowKnobs; n.spaceBefore = 14; add(n); }
    { UiNodeSpec n; n.type = "knobRow"; n.parameters = { "lfo3Fade", "lfo3FadeOut" };
      n.labels = { "LFO3 Fade In", "LFO3 Fade Out" }; n.height = designtokens::rowKnobs; n.spaceBefore = 10; add(n); }

    return s;
}

inline UiSectionSpec defaultModMatrixSection(int height = 282)
{
    UiSectionSpec s;
    s.id = "modMatrix";
    s.title = "MOD MATRIX";
    s.height = height > 0 ? height : 282;
    s.contentTop = 0;

    UiNodeSpec n;
    n.type = "custom";
    n.componentId = "modMatrix";
    n.height = 282;
    n.labels = { "SOURCE", "DEST", "AMOUNT" };
    s.children.push_back(n);
    return s;
}

inline UiSectionSpec defaultScopeSection(int height = 226)
{
    UiSectionSpec s;
    s.id = "scope";
    s.title = "SCOPE";
    s.height = height;
    s.contentTop = 0;

    UiNodeSpec n;
    n.type = "custom";
    n.componentId = "scope";
    n.height = height;
    s.children.push_back(n);
    return s;
}



inline UiSectionSpec defaultFilterModsSection(int height = 0)
{
    UiSectionSpec s;
    s.id = "filterMods";
    s.title = "FILTER MODS";
    s.height = height > 0 ? height : 302;
    s.contentTop = designtokens::contentTop;

    {
        // Poly / Paraphonic lives here now, right below the section title.
        UiNodeSpec n;
        n.type = "toggle";
        n.parameter = "filterMode";
        n.height = designtokens::rowToggle;
        n.spaceBefore = 0;
        s.children.push_back(n);
    }
    {
        UiNodeSpec n;
        n.type = "knobRow";
        n.parameters = { "filterEnvAmount", "lfoAmount" };
        n.labels = { "EG Amount", "LFO1 Amount" };
        n.height = designtokens::rowKnobs;
        n.spaceBefore = 24;
        s.children.push_back(n);
    }
    {
        UiNodeSpec n;
        n.type = "knobRow";
        n.parameters = { "velocityToCutoff", "keytrack" };
        n.labels = { "Velocity Amount", "Keytrack" };
        n.height = designtokens::rowKnobs;
        n.spaceBefore = 12;
        s.children.push_back(n);
    }

    return s;
}

// Braids: timbre + colour. Plaits: harmonics + timbre + morph.
inline UiSectionSpec defaultMacroOscSection(int height = 376, bool threeParameters = false)
{
    UiSectionSpec s;
    s.id = "macroOsc";
    s.title = "MACRO OSC";
    s.height = threeParameters ? 420 : height;
    s.contentTop = designtokens::contentTop;

    auto add = [&s](UiNodeSpec n) { s.children.push_back(std::move(n)); };

    { UiNodeSpec n; n.type = "custom"; n.componentId = "modelRow"; n.height = 28; n.spaceBefore = 0; add(n); }
    { UiNodeSpec n; n.type = "description"; n.textFrom = "model.description";
      n.height = 34; n.spaceBefore = 4; add(n); }

    auto parameterGroup = [&](const juce::String& title, const juce::String& titleId,
                              const juce::String& textSource,
                              const juce::String& parameter, int sliderHeight)
    {
        { UiNodeSpec n; n.type = "title"; n.text = title; n.componentId = titleId;
          n.height = 12; n.spaceBefore = 8; add(n); }
        { UiNodeSpec n; n.type = "description"; n.textFrom = textSource;
          n.height = 16; n.spaceBefore = 2; add(n); }
        { UiNodeSpec n; n.type = "slider"; n.parameter = parameter; n.text = title;
          n.height = sliderHeight; n.spaceBefore = 4; n.showTitle = false; add(n); }
    };

    if (threeParameters)
    {
        parameterGroup("HARMONICS", "harmonicsTitle", "model.harmonics", "harmonics", 24);
        parameterGroup("TIMBRE", "timbreTitle", "model.timbre", "timbre", 24);
        parameterGroup("MORPH", "morphTitle", "model.morph", "morph", 24);
    }
    else
    {
        parameterGroup("TIMBRE", "timbreTitle", "model.timbre", "timbre", 28);
        parameterGroup("COLOR", "colorTitle", "model.color", "color", 28);
    }

    { UiNodeSpec n; n.type = "slider"; n.parameter = "noise"; n.text = "Noise";
      n.showTitle = true; n.height = threeParameters ? 38 : 42;
      n.spaceBefore = 8; add(n); }

    { UiNodeSpec n; n.type = "title"; n.text = "TUNING"; n.height = 12; n.spaceBefore = 6; add(n); }
    { UiNodeSpec n; n.type = "knobRow"; n.parameters = { "tuning", "fineTuning" };
      n.labels = { "Coarse", "Fine" }; n.height = designtokens::rowKnobs; n.spaceBefore = 2; add(n); }

    return s;
}

inline juce::var uiSectionToVar(const UiSectionSpec& s)
{
    auto* obj = new juce::DynamicObject();
    obj->setProperty("id", s.id);
    obj->setProperty("title", s.title);
    obj->setProperty("contentTop", s.contentTop);

    juce::Array<juce::var> kids;

    for (const auto& n : s.children)
    {
        auto* node = new juce::DynamicObject();
        node->setProperty("type", n.type);
        node->setProperty("height", n.height);
        node->setProperty("spaceBefore", n.spaceBefore);

        if (n.parameter.isNotEmpty())
            node->setProperty("parameter", n.parameter);
        if (n.text.isNotEmpty())
            node->setProperty("text", n.text);
        if (n.textFrom.isNotEmpty())
            node->setProperty("textFrom", n.textFrom);
        if (n.componentId.isNotEmpty())
            node->setProperty("componentId", n.componentId);
        if (n.showTitle)
            node->setProperty("showTitle", true);
        if (! n.sortItems)
            node->setProperty("sort", false);

        if (! n.parameters.isEmpty())
        {
            juce::Array<juce::var> a;
            for (const auto& p : n.parameters)
                a.add(p);
            node->setProperty("parameters", a);
        }

        if (! n.curveParameters.isEmpty())
        {
            juce::Array<juce::var> a;
            for (const auto& p : n.curveParameters)
                a.add(p);
            node->setProperty("curveParameters", a);
        }

        if (! n.labels.isEmpty())
        {
            juce::Array<juce::var> a;
            for (const auto& l : n.labels)
                a.add(l);
            node->setProperty("labels", a);
        }

        kids.add(juce::var(node));
    }

    obj->setProperty("children", kids);
    return juce::var(obj);
}

inline juce::String defaultVoicesJson()
{
    auto* root = new juce::DynamicObject();
    juce::Array<juce::var> sections;
    sections.add(uiSectionToVar(defaultVoicesSection()));
    root->setProperty("version", uiSchemaVersion);
    root->setProperty("sections", sections);
    return juce::JSON::toString(juce::var(root), true);
}

inline bool parseUiNode(const juce::var& value, UiNodeSpec& out, juce::String& error)
{
    auto* obj = value.getDynamicObject();

    if (obj == nullptr)
    {
        error = "child is not an object";
        return false;
    }

    out.type = obj->getProperty("type").toString();
    out.text = obj->getProperty("text").toString();
    out.textFrom = obj->getProperty("textFrom").toString();
    out.componentId = obj->getProperty("componentId").toString();
    out.showTitle = (bool) obj->getProperty("showTitle");
    // Choices are alphabetical unless a menu explicitly opts out with
    // "sort": false.
    out.sortItems = obj->hasProperty("sort") ? (bool) obj->getProperty("sort")
                                             : true;
    out.height = obj->hasProperty("height") ? (int) obj->getProperty("height") : 28;

    // Readable names; the shorter legacy keys still work.
    out.parameter = obj->getProperty("parameter").toString();

    if (out.parameter.isEmpty())
        out.parameter = obj->getProperty("param").toString();

    out.spaceBefore = obj->hasProperty("spaceBefore")
                          ? (int) obj->getProperty("spaceBefore")
                          : (obj->hasProperty("gap") ? (int) obj->getProperty("gap") : 0);

    if (auto* arr = obj->getProperty("parameters").getArray())
        for (const auto& p : *arr)
            out.parameters.add(p.toString());
    else if (auto* paramsArr = obj->getProperty("params").getArray())
        for (const auto& p : *paramsArr)
            out.parameters.add(p.toString());

    if (auto* arr = obj->getProperty("curveParameters").getArray())
        for (const auto& p : *arr)
            out.curveParameters.add(p.toString());

    if (auto* arr = obj->getProperty("labels").getArray())
        for (const auto& l : *arr)
            out.labels.add(l.toString());

    if (out.type.isEmpty())
    {
        error = "child without type";
        return false;
    }

    return true;
}

inline bool parseUiSection(const juce::var& value, UiSectionSpec& out, juce::String& error)
{
    auto* obj = value.getDynamicObject();

    if (obj == nullptr)
    {
        error = "section is not an object";
        return false;
    }

    out.id = obj->getProperty("id").toString();
    out.title = obj->getProperty("title").toString();
    out.height = obj->hasProperty("height") ? (int) obj->getProperty("height") : 264;
    out.contentTop =
        obj->hasProperty("contentTop")
            ? (int) obj->getProperty("contentTop")
            : (obj->hasProperty("spaceAfterSectionTitle")
                   ? (int) obj->getProperty("spaceAfterSectionTitle")
                   : (obj->hasProperty("topOffset")
                          ? (int) obj->getProperty("topOffset")
                          : 32));
    out.children.clear();

    if (out.id.isEmpty())
    {
        error = "section id missing";
        return false;
    }

    auto* kids = obj->getProperty("children").getArray();

    if (kids == nullptr)
    {
        error = "section children missing";
        return false;
    }

    for (const auto& kid : *kids)
    {
        UiNodeSpec n;

        if (! parseUiNode(kid, n, error))
            return false;

        out.children.push_back(std::move(n));
    }

    return true;
}

inline int uiFileVersion(const juce::File& file)
{
    const auto parsed = juce::JSON::parse(file);

    if (auto* obj = parsed.getDynamicObject())
        return (int) obj->getProperty("version");

    return 0;
}

// Accepts either a single section object or { "version": 1, "sections": [ ... ] }
inline bool parseUiSectionFile(const juce::File& file, const juce::String& sectionId,
                               UiSectionSpec& out, juce::String& error)
{
    if (! file.existsAsFile())
    {
        error = "file not found";
        return false;
    }

    const auto parsed = juce::JSON::parse(file);

    if (parsed.isVoid())
    {
        error = "invalid JSON";
        return false;
    }

    juce::var sectionValue = parsed;

    if (auto* obj = parsed.getDynamicObject())
        if (auto* sections = obj->getProperty("sections").getArray())
        {
            if (sections->isEmpty())
            {
                error = "sections array is empty";
                return false;
            }

            sectionValue = juce::var();

            for (const auto& candidate : *sections)
            {
                if (auto* c = candidate.getDynamicObject())
                {
                    const auto candidateId = c->getProperty("id").toString();

                    if (sectionId.isEmpty() || candidateId == sectionId)
                    {
                        sectionValue = candidate;
                        break;
                    }
                }
            }

            if (sectionValue.isVoid())
            {
                error = "section '" + sectionId + "' not found";
                return false;
            }
        }

    return parseUiSection(sectionValue, out, error);
}

} // namespace polyui





