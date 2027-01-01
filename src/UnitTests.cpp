#include "UnitTests.h"

#include "MasterFx.h"
#include "ParameterFormatting.h"
#include "PluginProcessor.h"
#include "PresetFileUtils.h"
#include "core/ModelCatalog.h"

#include "KlangTheme.h"
#include "UiFont.h"

#include <cmath>
#include <iostream>
#include <memory>
#include <set>
#include <string>

namespace
{
struct TestRun
{
    int pass = 0;
    int fail = 0;

    void check(bool ok, const std::string& what)
    {
        if (ok)
        {
            ++pass;
        }
        else
        {
            ++fail;
            std::cout << "  FAIL unit: " << what << "\n";
        }
    }

    void eq(const std::string& actual, const char* expected,
            const std::string& what)
    {
        const bool ok = actual == std::string(expected);
        if (! ok)
            std::cout << "  FAIL unit: " << what << " got='" << actual
                      << "' expected='" << expected << "'\n";
        check(ok, what);
    }

    void near(double actual, double expected, double tol,
              const std::string& what)
    {
        const bool ok = std::abs(actual - expected) <= tol;
        if (! ok)
            std::cout << "  FAIL unit: " << what << " got=" << actual
                      << " expected=" << expected << "\n";
        check(ok, what);
    }
};

void testModelCatalog(TestRun& t)
{
    using namespace modelcatalog;

    t.check(count == 108, "catalog count is 108");
    t.check(braidsCount == 49, "braidsCount is 49");
    t.check(plaitsCount == 59, "plaitsCount is 59");
    t.check(plaitsBase == braidsCount, "plaitsBase == braidsCount");

    t.check(clampIndex(-5) == 0, "clampIndex(-5) == 0");
    t.check(clampIndex(count + 10) == count - 1,
            "clampIndex(count+10) == count-1");
    t.check(clampIndex(5) == 5, "clampIndex(5) == 5");

    t.check(firstOf(OscFamily::Braids) == 0, "firstOf(Braids) == 0");
    t.check(firstOf(OscFamily::Plaits) == plaitsBase,
            "firstOf(Plaits) == plaitsBase");

    t.check(familyName(OscFamily::Braids) != nullptr
                && std::string(familyName(OscFamily::Braids)).size() > 0,
            "familyName(Braids) non-empty");
    t.check(familyTitle(OscFamily::Plaits) != nullptr
                && std::string(familyTitle(OscFamily::Plaits)).size() > 0,
            "familyTitle(Plaits) non-empty");

    std::set<std::string> ids;

    for (int i = 0; i < count; ++i)
    {
        const auto& info = at(i);
        const bool idOk = info.stableId != nullptr
                          && std::string(info.stableId).size() > 0;
        t.check(idOk, "stableId non-empty for model " + std::to_string(i));

        if (idOk)
        {
            const std::string id(info.stableId);
            t.check(ids.insert(id).second,
                    "stableId unique: " + id);
            t.check(indexOfStableId(info.stableId) == i,
                    "indexOfStableId roundtrip for " + id);
        }

        const bool braids = i < plaitsBase;
        t.check(familyOf(i) == (braids ? OscFamily::Braids : OscFamily::Plaits),
                "familyOf at " + std::to_string(i));
        t.check(isPlaits(i) == ! braids, "isPlaits at " + std::to_string(i));
        t.check(globalIndex(familyOf(i), familyIndex(i)) == i,
                "familyIndex/globalIndex roundtrip at " + std::to_string(i));
        t.check(std::isfinite((double) modelTrimDb(i)),
                "modelTrimDb finite at " + std::to_string(i));
        t.check(internalSourceCount(i) >= 1,
                "internalSourceCount >= 1 at " + std::to_string(i));
        t.check(info.name != nullptr && std::string(info.name).size() > 0,
                "model name non-empty at " + std::to_string(i));
    }

    t.check(indexOfStableId("") == -1, "unknown empty stableId -> -1");
    t.check(indexOfStableId("nope/does-not-exist") == -1,
            "unknown stableId -> -1");

    for (auto family : { OscFamily::Braids, OscFamily::Plaits })
    {
        const auto& order = displayOrder(family);
        const int expected = family == OscFamily::Braids ? braidsCount
                                                         : plaitsCount;
        t.check((int) order.size() == expected,
                "displayOrder size for family");
        std::set<int> seen;

        for (int idx : order)
        {
            t.check(seen.insert(idx).second,
                    "displayOrder has no duplicates");
            t.check(familyOf(idx) == family,
                    "displayOrder entry belongs to family");
        }
    }
}

void testParameterFormatting(TestRun& t)
{
    using namespace polyparam;

    const juce::NormalisableRange<float> unit(0.0f, 1.0f, 0.001f);
    const juce::NormalisableRange<float> bipolar(-1.0f, 1.0f, 0.001f);
    const juce::NormalisableRange<float> noiseTilt(0.5f, 1.0f, 0.001f);
    const juce::NormalisableRange<float> cutoff(20.0f, 20000.0f, 0.0f);
    const juce::NormalisableRange<float> driveRange(0.0f, 100.0f, 1.0f);
    const juce::NormalisableRange<float> tapeOutRange(-15.0f, 45.0f, 0.5f);
    const juce::NormalisableRange<float> envRange(1.0f / 256.0f, 32.0f, 0.0f);
    const juce::NormalisableRange<float> amountRange(-100.0f, 100.0f, 1.0f);
    const juce::NormalisableRange<float> oscFmRange(-100.0f, 100.0f, 0.1f);
    const juce::NormalisableRange<float> irMixRange(0.0f, 25.0f, 0.5f);
    const juce::NormalisableRange<float> sustainRange(0.0f, 100.0f, 0.1f);
    const juce::NormalisableRange<float> lfoDelayRange(0.0f, 7.5f, 0.01f);
    const juce::NormalisableRange<float> glideRange(0.0f, 2.0f, 0.001f);
    const juce::NormalisableRange<float> oscTrimRange(-24.0f, 24.0f, 0.1f);
    const juce::NormalisableRange<float> gainRange(-60.0f, 12.0f, 0.1f);
    const juce::NormalisableRange<float> ampVolumeRange(0.0f, 2.0f, 0.001f);
    const juce::NormalisableRange<float> tapeInRange(-20.0f, 20.0f, 0.5f);
    const juce::NormalisableRange<float> compThrRange(-30.0f, 0.0f, 0.1f);
    const juce::NormalisableRange<float> compMakeupRange(-12.0f, 24.0f, 0.1f);
    const juce::NormalisableRange<float> compRatioRange(1.0f, 10.0f, 0.1f);
    const juce::NormalisableRange<float> compAttackRange(1.0f, 100.0f, 0.1f);
    const juce::NormalisableRange<float> compReleaseRange(10.0f, 1000.0f, 1.0f);
    const juce::NormalisableRange<float> irPreDelayRange(0.0f, 50.0f, 0.5f);
    const juce::NormalisableRange<float> lfoRateRange(0.01f, 50.0f, 0.001f);
    const juce::NormalisableRange<float> wowRateRange(0.05f, 5.0f, 0.01f);
    const juce::NormalisableRange<float> tapeNRange(0.0f, 1.0f, 0.01f);
    const juce::NormalisableRange<float> detuneRange(0.0f, 100.0f, 0.1f);
    const juce::NormalisableRange<float> tuningRange(-2.0f, 2.0f, 1.0f / 12.0f);
    const juce::NormalisableRange<float> fineTuneRange(-100.0f, 100.0f, 1.0f);
    const juce::NormalisableRange<float> bendRangeRange(0.0f, 12.0f, 1.0f);
    const juce::NormalisableRange<float> spreadRange(0.0f, 1.0f, 0.01f);

    auto fmt = [](const char* id, float value,
                  const juce::NormalisableRange<float>& range)
    {
        return formatValue(juce::String(id), value, range).toStdString();
    };

    // Normalised unitless values: no percent signs or percent scaling.
    t.eq(fmt("noiseTilt", 1.0f, noiseTilt), "1.000", "noiseTilt open");
    t.eq(fmt("noiseTilt", 0.5f, noiseTilt), "0.000", "noiseTilt closed");
    t.eq(fmt("auxOscLevel", 0.5f, unit), "0.500", "auxOscLevel normalised");
    t.eq(fmt("resonance", 0.5f, unit), "0.500", "resonance normalised");
    t.eq(fmt("spread", 0.25f, spreadRange), "0.25", "spread resolution 0.01");
    t.eq(fmt("filterSustain", 30.7f, sustainRange), "0.307",
         "sustain 0..100 -> 0..1");
    t.eq(fmt("seqStep1", 50.0f, sustainRange), "0.500",
         "seqStep 0..100 -> 0..1");
    t.eq(fmt("filterEnvAmount", 0.5f, bipolar), "+0.500",
         "filterEnvAmount bipolar normalised");
    t.eq(fmt("keytrack", 0.5f, bipolar), "+0.500",
         "keytrack bipolar normalised");
    t.eq(fmt("velocityToCutoff", 27.0f, amountRange), "+0.27",
         "velocityToCutoff 0..100 range -> 2 decimals");
    t.eq(fmt("oscFm", 25.0f, oscFmRange), "+0.250",
         "oscFm resolution 0.1/100 -> 3 decimals");
    t.eq(fmt("mod1Amount", 50.0f, amountRange), "+0.50",
         "mod amount range -> 2 decimals");
    t.eq(fmt("pan", -0.5f, bipolar), "-0.500", "pan bipolar normalised");
    t.eq(fmt("irMix", 10.0f, irMixRange), "0.40",
         "irMix 0..25 -> 0..1, step 0.02");

    // Physical units.
    t.eq(fmt("tuning", 1.0f, tuningRange), "+12 st", "tuning octave -> semitones");
    t.eq(fmt("fineTuning", -12.0f, fineTuneRange), "-12 ct", "fineTuning cents");
    t.eq(fmt("bendRange", 12.0f, bendRangeRange), "12 st", "bendRange semitones");
    t.eq(fmt("detune", 28.0f, detuneRange), "28.0 ct", "detune cents");
    t.eq(fmt("cutoff", 12000.0f, cutoff), "12.00 kHz", "cutoff kHz");
    t.eq(fmt("cutoff", 70.1f, cutoff), "70 Hz", "cutoff Hz");
    t.eq(fmt("irLowCut", 999.0f, cutoff), "999 Hz", "irLowCut Hz");
    t.eq(fmt("irLowCut", 1000.0f, cutoff), "1.00 kHz", "irLowCut kHz");
    t.eq(fmt("drive", 50.0f, driveRange), "+9.00 dB", "drive -> dB, 2 decimals");
    t.eq(fmt("gain", -6.0f, gainRange), "-6.0 dB", "gain dB");
    t.eq(fmt("ampVolume", 0.0f, ampVolumeRange), "-60.00 dB", "ampVolume floor");
    t.eq(fmt("ampVolume", 1.0f, ampVolumeRange), "0.00 dB", "ampVolume 0 dB");
    t.eq(fmt("ampVolume", 2.0f, ampVolumeRange), "+6.02 dB", "ampVolume positive");
    t.eq(fmt("tapeOutGain", 15.0f, tapeOutRange), "0.0 dB", "tapeOutGain null");
    t.eq(fmt("tapeOutGain", 45.0f, tapeOutRange), "+30.0 dB", "tapeOutGain +30");
    t.eq(fmt("tapeOutGain", 0.0f, tapeOutRange), "-15.0 dB", "tapeOutGain -15");
    t.eq(fmt("tapeInGain", 20.0f, tapeInRange), "+20.0 dB", "tapeInGain dB");
    t.eq(fmt("compThrMid", -15.9f, compThrRange), "-15.9 dB", "comp threshold dB");
    t.eq(fmt("compMakeupMid", 1.1f, compMakeupRange), "+1.1 dB", "comp makeup dB");
    t.eq(fmt("compRatioMid", 5.1f, compRatioRange), "5.1:1", "comp ratio");
    t.eq(fmt("lfoRate", 1.5f, lfoRateRange), "1.500 Hz", "lfoRate Hz");
    t.eq(fmt("wowRate", 1.0f, wowRateRange), "1.00 Hz", "wowRate Hz");
    t.eq(fmt("flutterRate", 0.5f, tapeNRange), "3.16 Hz", "flutterRate log mapping");
    t.eq(fmt("lfoDelay", 0.5f, lfoDelayRange), "500 ms", "lfoDelay ms");
    t.eq(fmt("lfoDelay", 1.5f, lfoDelayRange), "1.50 s", "lfoDelay seconds");
    t.eq(fmt("glideTime", 1.25f, glideRange), "1.250 s",
         "glideTime seconds resolution 1 ms");
    t.eq(fmt("compAttackMid", 20.8f, compAttackRange), "20.8 ms", "comp attack ms");
    t.eq(fmt("compReleaseMid", 601.0f, compReleaseRange), "601 ms", "comp release ms");
    t.eq(fmt("irPreDelay", 15.0f, irPreDelayRange), "15.0 ms", "irPreDelay ms");
    t.eq(fmt("tapeBias", 0.25f, tapeNRange), "0.25", "tapeBias decimals");
    t.eq(fmt("noise", 0.125f, unit), "0.125", "noise fallback decimals");
    t.eq(fmt("oscTrim", 0.0f, oscTrimRange), "0.0 dB", "oscTrim neutral");
    t.eq(fmt("oscTrim", 4.2f, oscTrimRange), "+4.2 dB", "oscTrim positive");
    t.eq(fmt("oscTrim", -3.3f, oscTrimRange), "-3.3 dB", "oscTrim negative");
    t.eq(fmt("ampAttack", 0.004f, envRange), "4.00 ms", "ampAttack ms");
    t.eq(fmt("filterDecay", 0.428f, envRange), "428 ms", "filterDecay ms");
    t.eq(fmt("auxRelease", 2.36f, envRange), "2.36 s", "auxRelease seconds");
    t.eq(formatValueCompact("tuning", 1.0f, tuningRange).toStdString(), "+12",
         "compact tuning drops unit");
    t.eq(formatValueCompact("fineTuning", -12.0f, fineTuneRange).toStdString(),
         "-12", "compact fine tuning drops unit");

    t.check(isEnvelopeId("filterAttack"), "isEnvelopeId filterAttack");
    t.check(isEnvelopeId("auxRelease"), "isEnvelopeId auxRelease");
    t.check(! isEnvelopeId("lfoRate"), "isEnvelopeId rejects lfoRate");

    // Parse mirrors format, accepts display units and clamps to the range.
    t.near(parseValue("ampAttack", "500 ms", envRange), 0.5, 1.0e-6,
           "parseValue ampAttack ms");
    t.near(parseValue("filterRelease", "2.00 s", envRange), 2.0, 1.0e-6,
           "parseValue filterRelease seconds");
    t.near(parseValue("tuning", "+12 st", tuningRange), 1.0, 1.0e-6,
           "parseValue tuning semitones");
    t.near(parseValue("auxOscLevel", "0.5", unit), 0.5, 1.0e-6,
           "parseValue auxOscLevel");
    t.near(parseValue("resonance", "0.5", unit), 0.5, 1.0e-6,
           "parseValue resonance");
    t.near(parseValue("drive", "+9.00 dB", driveRange), 50.0, 1.0e-4,
           "parseValue drive from dB");
    t.near(parseValue("ampVolume", "0 dB", ampVolumeRange), 1.0, 1.0e-6,
           "parseValue ampVolume 0 dB");
    t.near(parseValue("tapeOutGain", "0 dB", tapeOutRange), 15.0, 1.0e-6,
           "parseValue tapeOutGain relative 0 dB");
    t.near(parseValue("lfoDelay", "500 ms", lfoDelayRange), 0.5, 1.0e-6,
           "parseValue lfoDelay ms");
    t.near(parseValue("lfoDelay", "1.50 s", lfoDelayRange), 1.5, 1.0e-6,
           "parseValue lfoDelay seconds");
    t.near(parseValue("cutoff", "12.00 kHz", cutoff), 12000.0, 1.0e-4,
           "parseValue cutoff kHz");
    t.near(parseValue("noiseTilt", "1.0", noiseTilt), 1.0, 1.0e-6,
           "parseValue noiseTilt open");
    t.near(parseValue("noiseTilt", "0", noiseTilt), 0.5, 1.0e-6,
           "parseValue noiseTilt closed");
    t.near(parseValue("flutterRate", "3.1623 Hz", tapeNRange), 0.5, 1.0e-4,
           "parseValue flutterRate inverse");
    t.near(parseValue("mod1Amount", "+0.50", amountRange), 50.0, 1.0e-4,
           "parseValue mod amount");

    // Host text and shared formatter are the same source of truth for every
    // float parameter, and parsing the display text round-trips within the
    // parameter's finest display step.
    auto processor = std::make_unique<MacroSixAudioProcessor>();

    for (auto* parameter : processor->getParameters())
    {
        auto* floatParam =
            dynamic_cast<polyparam::PolyFloatParameter*>(parameter);

        if (floatParam == nullptr)
            continue;

        const auto& range = floatParam->getNormalisableRange();
        const float normalised = 0.37f;
        const float raw = range.convertFrom0to1(normalised);
        const auto id = floatParam->getParameterID();
        const auto hostText = floatParam->getText(normalised, 0);
        const auto sharedText = formatValue(id, raw, range);
        t.check(hostText == sharedText,
                "host == formatter for " + id.toStdString());

        const float parsed = parseValue(id, sharedText, range);
        const float tolerance =
            juce::jmax(range.interval, (range.end - range.start) * 0.002f);
        t.check(std::abs(parsed - raw) <= tolerance,
                "parse roundtrip " + id.toStdString() + " got="
                    + std::to_string(parsed) + " expected="
                    + std::to_string(raw));
    }
}

juce::ValueTree makeParam(const char* id, double value)
{
    juce::ValueTree child("PARAM");
    child.setProperty("id", id, nullptr);
    child.setProperty("value", value, nullptr);
    return child;
}

juce::ValueTree findParamChild(const juce::ValueTree& state, const char* id)
{
    for (int i = 0; i < state.getNumChildren(); ++i)
    {
        auto child = state.getChild(i);

        if (child.hasType("PARAM")
            && child.getProperty("id").toString() == id)
            return child;
    }

    return {};
}

double paramValueOf(const juce::ValueTree& state, const char* id)
{
    const auto child = findParamChild(state, id);
    return child.isValid() ? (double) child.getProperty("value", 0.0) : 0.0;
}

void setParamValue(juce::ValueTree& state, const char* id, double value)
{
    auto child = findParamChild(state, id);

    if (child.isValid())
        child.setProperty("value", value, nullptr);
}

void testPresetFileUtils(TestRun& t)
{
    auto sanitize = [](const char* raw)
    {
        return klang::sanitizePresetFileName(
                   juce::String::fromUTF8(raw)).toStdString();
    };
    auto validate = [](const char* raw)
    {
        return klang::validatePresetNameInput(
                   juce::String::fromUTF8(raw)).toStdString();
    };

    // --- sanitizePresetFileName: whitelist, trimming, 96-char limit -------
    t.eq(sanitize("My Preset 01"), "My Preset 01",
         "sanitize keeps letters, digits and spaces");
    t.eq(sanitize("A_B-C+1&2"), "A_B-C+1&2",
         "sanitize keeps _, -, + and &");
    t.eq(sanitize("Bad/Name\\:*?\"<>|"), "BadName",
         "sanitize strips path separators and illegal characters");
    t.eq(sanitize("  Spaced  Name  "), "Spaced  Name",
         "sanitize trims outer spaces");
    t.eq(sanitize("Trailing..."), "Trailing",
         "sanitize strips trailing dots");
    t.eq(sanitize("Trailing . . "), "Trailing",
         "sanitize strips trailing dots and spaces");
    t.eq(sanitize("///"), "",
         "sanitize of only-invalid characters is empty");
    t.check(sanitize(std::string(120, 'a').c_str()) == std::string(96, 'a'),
            "sanitize truncates to 96 characters");
    t.check(sanitize((std::string(95, 'a') + "  ").c_str())
                == std::string(95, 'a'),
            "sanitize trims after truncation");

    // --- validatePresetNameInput: messages boundaries ----------------------
    t.eq(validate(""), "Name cannot be empty.",
         "validate rejects empty name");
    t.eq(validate("   "), "Name cannot be empty.",
         "validate rejects whitespace-only name");
    t.eq(validate("Bad/Name"),
         "Only letters, numbers, spaces, _ - + and & are allowed.",
         "validate rejects slash");
    t.eq(validate("Bad.Name"),
         "Only letters, numbers, spaces, _ - + and & are allowed.",
         "validate rejects dot");
    t.eq(validate("Valid_Name-1+2 & 3"), "",
         "validate accepts whitelist characters");
    t.eq(validate(" My Preset "), "",
         "validate accepts outer spaces");
    t.check(validate(std::string(96, 'n').c_str()).empty(),
            "validate accepts 96 characters");
    t.eq(validate(std::string(97, 'n').c_str()),
         "Name is too long (maximum 96 characters).",
         "validate rejects 97 characters");
    t.check(validate((std::string(96, 'n') + "   ").c_str()).empty(),
            "validate trims before the length check");

    // --- parsePresetXmlFile: legacy bare '&' repair ------------------------
    auto writeTemp = [](const char* text)
    {
        auto file = juce::File::createTempFile(".xml");
        file.replaceWithText(juce::String::fromUTF8(text));
        return file;
    };

    {
        const auto file = writeTemp(
            "<PARAMETERS preset=\"High&amp;Saw\" description=\"A &amp; B\"/>");
        const auto xml = klang::parsePresetXmlFile(file);
        t.check(xml != nullptr, "parsePresetXmlFile parses valid XML");
        if (xml != nullptr)
        {
            t.eq(xml->getStringAttribute("preset").toStdString(), "High&Saw",
                 "valid XML entity decoded in preset");
            t.eq(xml->getStringAttribute("description").toStdString(), "A & B",
                 "valid XML entity decoded in description");
        }
        file.deleteFile();
    }

    {
        const auto file = writeTemp(
            "<PARAMETERS preset=\"High&Saw\" description=\"A & B\"/>");
        const auto xml = klang::parsePresetXmlFile(file);
        t.check(xml != nullptr,
                "parsePresetXmlFile repairs bare ampersands");
        if (xml != nullptr)
        {
            t.eq(xml->getStringAttribute("preset").toStdString(), "High&Saw",
                 "bare ampersand repaired in preset attribute");
            t.eq(xml->getStringAttribute("description").toStdString(), "A & B",
                 "bare ampersand repaired in description attribute");
        }
        file.deleteFile();
    }

    {
        const auto file = writeTemp(
            "<PARAMETERS preset=\"A &amp; B & C &#65; &#x42; &lt;tag&gt; "
            "&quot;q&quot; &apos;a&apos;\"/>");
        const auto xml = klang::parsePresetXmlFile(file);
        t.check(xml != nullptr,
                "parsePresetXmlFile keeps valid entities next to bare &");
        if (xml != nullptr)
            t.eq(xml->getStringAttribute("preset").toStdString(),
                 "A & B & C A B <tag> \"q\" 'a'",
                 "mixed entities and bare ampersands decode correctly");
        file.deleteFile();
    }

    {
        const auto file = writeTemp("not a preset xml & no tags at all");
        t.check(klang::parsePresetXmlFile(file) == nullptr,
                "parsePresetXmlFile still rejects non-XML content");
        file.deleteFile();
    }

    {
        auto missing = juce::File::createTempFile(".xml");
        missing.deleteFile();
        t.check(klang::parsePresetXmlFile(missing) == nullptr,
                "parsePresetXmlFile returns null for missing file");
    }
}

void testPresetMigrations(TestRun& t)
{
    auto processor = std::make_unique<MacroSixAudioProcessor>();

    // --- missing parameters are filled with defaults -----------------------
    {
        juce::ValueTree legacy("PARAMETERS");
        legacy.appendChild(makeParam("shape", 0.0), nullptr);

        const auto merged = processor->prepareState(legacy);
        t.check(merged.isValid(),
                "prepareState accepts a legacy PARAMETERS tree");
        t.check(! findParamChild(legacy, "cutoff").isValid(),
                "prepareState does not mutate the input state");
        t.check(findParamChild(merged, "cutoff").isValid(),
                "prepareState fills missing cutoff");
        t.check(findParamChild(merged, "oscTrim").isValid(),
                "prepareState fills missing oscTrim");
        t.near(paramValueOf(merged, "oscTrim"),
               (double) modelcatalog::modelTrimDb(0), 1.0e-6,
               "oscTrim default is the model trim");

        bool allPresent = true;

        for (auto* parameter : processor->getParameters())
        {
            if (auto* withId =
                    dynamic_cast<juce::AudioProcessorParameterWithID*>(
                        parameter))
            {
                if (! findParamChild(merged, withId->paramID.toRawUTF8())
                         .isValid())
                    allPresent = false;
            }
        }

        t.check(allPresent,
                "prepareState contains every processor parameter");
    }

    // --- stored oscTrim is kept, model id resolves -------------------------
    {
        juce::ValueTree state("PARAMETERS");
        state.appendChild(makeParam("shape", 2.0), nullptr);
        state.appendChild(makeParam("oscTrim", 1.25), nullptr);

        const auto merged = processor->prepareState(state);
        t.near(paramValueOf(merged, "oscTrim"), 1.25, 1.0e-6,
               "prepareState keeps a stored oscTrim");

        const int targetModel = 10;
        const char* stableId = modelcatalog::at(targetModel).stableId;

        if (stableId != nullptr)
        {
            auto shape = findParamChild(state, "shape");
            shape.setProperty("modelId", juce::String(stableId), nullptr);

            const auto resolved = processor->prepareState(state);
            t.check((int) paramValueOf(resolved, "shape") == targetModel,
                    "modelId resolves to the current master index");

            shape.setProperty("modelId", "no/such-model", nullptr);
            shape.setProperty("value", 3.0, nullptr);

            const auto fallback = processor->prepareState(state);
            t.check((int) paramValueOf(fallback, "shape") == 3,
                    "unknown modelId keeps the numeric fallback");
        }
        else
        {
            t.check(false, "modelcatalog::at(10) has a stableId");
        }
    }

    // --- range clamps for old presets --------------------------------------
    {
        juce::ValueTree state("PARAMETERS");
        state.setProperty("tapeDriveGainComp", 1, nullptr);
        state.appendChild(makeParam("irMix", 40.0), nullptr);
        state.appendChild(makeParam("tapeDrive", 0.05), nullptr);

        const auto merged = processor->prepareState(state);
        t.near(paramValueOf(merged, "irMix"), 25.0, 1.0e-9,
               "irMix above 25 is clamped to 25");
        t.near(paramValueOf(merged, "tapeDrive"), 0.2, 1.0e-9,
               "tapeDrive below 0.2 is clamped to 0.2");
    }

    // --- tape drive gain normalization is applied once ---------------------
    {
        juce::ValueTree old("PARAMETERS");
        old.appendChild(makeParam("tapeDrive", 0.5), nullptr);
        old.appendChild(makeParam("tapeOutGain", 15.0), nullptr);

        const double delta =
            20.0 * std::log10((0.01 + 6.0 * 0.5) / (0.01 + 6.0 * 0.2));

        const auto migrated = processor->prepareState(old);
        t.near(paramValueOf(migrated, "tapeOutGain"), 15.0 + delta, 1.0e-6,
               "unmarked state shifts tapeOutGain once");
        t.check((int) migrated.getProperty("tapeDriveGainComp", 0) == 1,
                "tape gain migration writes the marker");

        const auto again = processor->prepareState(migrated);
        t.near(paramValueOf(again, "tapeOutGain"), 15.0 + delta, 1.0e-6,
               "tape gain migration is idempotent");

        juce::ValueTree marked("PARAMETERS");
        marked.setProperty("tapeDriveGainComp", 1, nullptr);
        marked.appendChild(makeParam("tapeDrive", 0.5), nullptr);
        marked.appendChild(makeParam("tapeOutGain", 15.0), nullptr);

        const auto untouched = processor->prepareState(marked);
        t.near(paramValueOf(untouched, "tapeOutGain"), 15.0, 1.0e-9,
               "marked state skips the tape gain shift");
    }

    // --- order markers are written on save and stay stable -----------------
    {
        juce::ValueTree state("PARAMETERS");
        state.appendChild(makeParam("cutoff", 1000.0), nullptr);
        processor->loadState(state);

        juce::MemoryBlock block;
        processor->getStateInformation(block);
        t.check(block.getSize() > 0, "getStateInformation writes state data");
        t.check((int) processor->apvts.state.getProperty("modMatrixOrder", 0)
                    == 14,
                "save stamps modMatrixOrder=14");
        t.check((int) processor->apvts.state.getProperty("levelPercentOrder", 0)
                    == 2,
                "save stamps levelPercentOrder=2");
        t.check((int) processor->apvts.state.getProperty("envModeOrder", 0) == 3,
                "save stamps envModeOrder=3");
        t.check((int) processor->apvts.state.getProperty("tapeDriveGainComp", 0)
                    == 1,
                "save stamps tapeDriveGainComp=1");

        juce::MemoryBlock block2;
        processor->getStateInformation(block2);
        t.check((int) processor->apvts.state.getProperty("modMatrixOrder", 0)
                    == 14
                    && (int) processor->apvts.state.getProperty(
                           "levelPercentOrder", 0) == 2,
                "saving twice keeps the order markers unchanged");
    }
}

void testGlobalUiStatePreservation(TestRun& t)
{
    auto processor = std::make_unique<MacroSixAudioProcessor>();
    auto& state = processor->apvts.state;

    // Start from a known current UI state independent of the user's Init.xml.
    for (const char* key : { "theme", "monitorOn0", "monitorCurve0",
                             "settingsOpen", "saveDialogMode" })
        state.removeProperty(key, nullptr);

    state.setProperty("theme", 2, nullptr);
    state.setProperty("monitorOn0", true, nullptr);
    state.setProperty("settingsOpen", true, nullptr);

    auto target = processor->apvts.copyState();
    target.setProperty("theme", 0, nullptr);
    target.setProperty("monitorOn0", false, nullptr);
    target.setProperty("settingsOpen", false, nullptr);
    target.setProperty("monitorCurve0", 77.0, nullptr);
    target.setProperty("saveDialogMode", 2, nullptr);
    target.setProperty("description", "Global UI test", nullptr);
    setParamValue(target, "cutoff", 900.0);

    const auto generation = processor->getStateLoadGeneration();
    processor->applyStatePreservingUndoHistory(target);

    t.check((int) state.getProperty("theme", -1) == 2,
            "state restore keeps the current theme");
    t.check((bool) state.getProperty("monitorOn0", false),
            "state restore keeps the current monitor setting");
    t.check((bool) state.getProperty("settingsOpen", false),
            "state restore keeps the current settings overlay state");
    t.check(! state.hasProperty("monitorCurve0"),
            "state restore drops target-only monitor keys");
    t.check(! state.hasProperty("saveDialogMode"),
            "state restore drops target-only save dialog keys");
    t.eq(state.getProperty("description", "").toString().toStdString(),
         "Global UI test", "state restore applies the description");
    t.near(paramValueOf(state, "cutoff"), 900.0, 1.0e-3,
           "state restore applies parameter values");
    t.check(processor->getStateLoadGeneration() > generation,
            "state restore bumps the state load generation");
}

void testPresetUndoRoundtrip(TestRun& t)
{
    auto processor = std::make_unique<MacroSixAudioProcessor>();
    processor->undoManager.clearUndoHistory();

    auto rawCutoff = [&processor]()
    {
        const auto* value = processor->apvts.getRawParameterValue("cutoff");
        return value != nullptr ? value->load() : -1.0f;
    };

    auto base = processor->apvts.copyState();
    base.setProperty("tapeDriveGainComp", 1, nullptr);
    base.setProperty("preset", "Base/Preset", nullptr);
    base.setProperty("description", "Base description", nullptr);
    base.setProperty("theme", 3, nullptr);
    setParamValue(base, "cutoff", 500.0);
    processor->loadState(base);

    t.check(! processor->undoManager.canUndo(),
            "loadState clears the undo history");
    t.near(paramValueOf(processor->apvts.state, "cutoff"), 500.0, 1.0e-2,
           "loadState applies the cutoff state value");
    t.near((double) rawCutoff(), 500.0, 0.05,
           "loadState updates the cutoff parameter");

    auto preset = processor->apvts.copyState();
    preset.setProperty("description", "Preset description", nullptr);
    preset.setProperty("theme", 0, nullptr);
    preset.setProperty("tutorial", "Tutorial/Demo", nullptr);
    setParamValue(preset, "cutoff", 1200.0);
    const auto generationBefore = processor->getStateLoadGeneration();

    processor->loadPresetState(preset, "User/TestPreset", "Load Preset Test");

    t.check(processor->undoManager.canUndo(),
            "loadPresetState pushes one undo step");
    t.check(! processor->undoManager.canRedo(),
            "loadPresetState clears redo");
    t.eq(processor->undoManager.getUndoDescription().toStdString(),
         "Load Preset Test", "preset undo step carries the action name");
    t.eq(processor->apvts.state.getProperty("preset", "").toString().toStdString(),
         "User/TestPreset", "preset load stores the preset key");
    t.eq(processor->apvts.state.getProperty("description", "")
             .toString().toStdString(),
         "Preset description", "preset load stores the description");
    t.eq(processor->apvts.state.getProperty("tutorial", "")
             .toString().toStdString(),
         "Tutorial/Demo", "preset load stores the tutorial link");
    t.near(paramValueOf(processor->apvts.state, "cutoff"), 1200.0, 1.0e-2,
           "preset load applies the cutoff state value");
    t.near((double) rawCutoff(), 1200.0, 0.05,
           "preset load updates the cutoff parameter");
    t.check((int) processor->apvts.state.getProperty("theme", -1) == 3,
            "preset switch keeps the current global theme");
    t.check(processor->getStateLoadGeneration() > generationBefore,
            "preset load bumps the state load generation");

    t.check(processor->undoManager.undo(), "undo of the preset load succeeds");
    t.eq(processor->apvts.state.getProperty("preset", "").toString().toStdString(),
         "Base/Preset", "undo restores the previous preset key");
    t.eq(processor->apvts.state.getProperty("description", "")
             .toString().toStdString(),
         "Base description", "undo restores the previous description");
    t.check(! processor->apvts.state.hasProperty("tutorial"),
            "undo removes a tutorial link absent in the base state");
    t.near((double) rawCutoff(), 500.0, 0.05,
           "undo restores the previous cutoff parameter");
    t.check((int) processor->apvts.state.getProperty("theme", -1) == 3,
            "undo keeps the current global theme");

    t.check(processor->undoManager.redo(), "redo of the preset load succeeds");
    t.eq(processor->apvts.state.getProperty("preset", "").toString().toStdString(),
         "User/TestPreset", "redo restores the preset key");
    t.eq(processor->apvts.state.getProperty("description", "")
             .toString().toStdString(),
         "Preset description", "redo restores the description");
    t.eq(processor->apvts.state.getProperty("tutorial", "")
             .toString().toStdString(),
         "Tutorial/Demo", "redo restores the tutorial link");
    t.near((double) rawCutoff(), 1200.0, 0.05,
           "redo restores the cutoff parameter");

    // Host-state roundtrip of the post-redo snapshot.
    juce::MemoryBlock snapshot;
    processor->getStateInformation(snapshot);
    processor->loadPresetState(preset, "User/Other", "Load Preset Other");
    t.check(processor->undoManager.canUndo(),
            "second preset load creates undo history");
    processor->setStateInformation(snapshot.getData(), (int) snapshot.getSize());
    t.eq(processor->apvts.state.getProperty("preset", "").toString().toStdString(),
         "User/TestPreset", "host state roundtrip keeps the preset key");
    t.eq(processor->apvts.state.getProperty("description", "")
             .toString().toStdString(),
         "Preset description", "host state roundtrip keeps the description");
    t.near((double) rawCutoff(), 1200.0, 0.05,
           "host state roundtrip keeps the cutoff parameter");
    t.check(! processor->undoManager.canUndo(),
            "host state restore clears the undo history");
}

void testEnvelopeDisplayPositions(TestRun& t)
{
    klangenv::EnvelopeDisplayState snapshot;
    float reads[klangenv::kMaxDisplayVoices] {};
    t.check(snapshot.read(klangenv::kAmpEnvelope, reads,
                          klangenv::kMaxDisplayVoices)
                == 0,
            "envelope display starts idle");

    snapshot.publish(klangenv::kAmpEnvelope, 3, 1.25f);
    const int count = snapshot.read(klangenv::kAmpEnvelope, reads,
                                    klangenv::kMaxDisplayVoices);
    t.check(count == 1 && std::abs(reads[0] - 1.25f) < 1.0e-6f,
            "envelope display publishes playhead");
    snapshot.clear();
    t.check(snapshot.read(klangenv::kAmpEnvelope, reads,
                          klangenv::kMaxDisplayVoices)
                == 0,
            "envelope display clears");

    SurgeVoiceEnvelope env;
    env.setSampleRate(48000.0);
    env.setDigital(true);
    env.setShapes(1, 1, 1);
    env.setParameters({ 0.05f, 0.05f, 0.5f, 0.05f });
    env.reset();
    env.noteOn();

    int stage = -1;
    float progress = 0.0f;
    float level = 0.0f;
    bool sawAttack = false;
    bool sawDecay = false;
    bool sawSustain = false;
    bool rangeOk = true;

    for (int i = 0; i < 12000; ++i)
    {
        env.getNextSample();

        if (env.getDisplayPosition(stage, progress, level))
        {
            sawAttack |= stage == 0;
            sawDecay |= stage == 1;
            sawSustain |= stage == 2;
            rangeOk = rangeOk && stage >= 0 && stage <= 3
                      && progress >= 0.0f && progress < 1.0f
                      && level >= 0.0f && level <= 1.0f;
        }
    }

    t.check(rangeOk, "envelope display position in range");
    t.check(sawAttack && sawDecay && sawSustain,
            "envelope display visits attack/decay/sustain");
    t.check(stage == 2, "held envelope ends in sustain");

    env.noteOff();
    bool sawRelease = false;

    for (int i = 0; i < 12000; ++i)
    {
        env.getNextSample();

        if (env.getDisplayPosition(stage, progress, level))
            sawRelease |= stage == 3;
    }

    t.check(sawRelease, "envelope display visits release");
    t.check(! env.getDisplayPosition(stage, progress, level),
            "released envelope ends idle");

    // Processor integration: a played note publishes a live playhead for the
    // amp and filter envelopes.
    auto processor = std::make_unique<MacroSixAudioProcessor>();
    processor->prepareToPlay(48000.0, 256);
    processor->setFilterSpectrumConsumerActive(true);

    juce::AudioBuffer<float> buffer(2, 256);
    juce::MidiBuffer midi;
    midi.addEvent(juce::MidiMessage::noteOn(1, 60, (juce::uint8) 100), 0);
    processor->processBlock(buffer, midi);

    float ampPoints[klangenv::kMaxDisplayVoices] {};
    float filterPoints[klangenv::kMaxDisplayVoices] {};
    const int ampCount = processor->getEnvelopeDisplayState().read(
        klangenv::kAmpEnvelope, ampPoints, klangenv::kMaxDisplayVoices);
    const int filterCount = processor->getEnvelopeDisplayState().read(
        klangenv::kFilterEnvelope, filterPoints,
        klangenv::kMaxDisplayVoices);

    t.check(ampCount >= 1 && ampPoints[0] >= 0.0f && ampPoints[0] < 2.0f,
            "processor publishes live amp envelope playhead");
    t.check(filterCount >= 1 && filterPoints[0] >= 0.0f
                && filterPoints[0] < 4.0f,
            "processor publishes live filter envelope playhead");

    float spectrum[2048] {};
    const int spectrumCount =
        processor->readFilterSpectrumSamples(spectrum, 2048);
    float spectrumPeak = 0.0f;

    for (int i = 0; i < spectrumCount; ++i)
        spectrumPeak = juce::jmax(spectrumPeak, std::abs(spectrum[i]));

    t.check(spectrumCount == 2048 && spectrumPeak > 1.0e-4f,
            "processor publishes filtered spectrum samples");
}

void testTapeHysteresisInvariant(TestRun& t)
{
    for (double drive : { 0.2, 1.0 })
        for (double sat : { 0.0, 1.0 })
            for (double width : { 0.0, 1.0 })
                for (double field : { 0.0, 8.0, 64.0, 1.0e6 })
                    for (double rate : { 96000.0, 384000.0 })
                    {
                        const double maxM =
                            MasterFxChain::tapeHysteresisProbeMaxMagnitude(
                                drive, sat, width, field, rate);
                        t.check(std::isfinite(maxM) && maxM <= 20.0,
                                "tape hysteresis |M| <= 20 (drive="
                                    + std::to_string(drive) + " sat="
                                    + std::to_string(sat) + " width="
                                    + std::to_string(width) + " field="
                                    + std::to_string(field) + " rate="
                                    + std::to_string(rate) + ")");
                    }
}
} // namespace

void testModMatrixSlotLabels(TestRun& t)
{
    const bool wasActive = klangfont::filmFontActive();
    klangfont::filmFontActive() = true;

    auto processor = std::make_unique<MacroSixAudioProcessor>();
    const auto font = klangfont::filmLabelFont(
        klangtheme::film::typography::minTextScale, false,
        klangtheme::film::typography::trackingValue);

    // Film mod-matrix slots show 14 px uppercase value labels at their full
    // width (no horizontal condensation): equal 48 px source / destination
    // budgets (see layoutModMatrixSection). The longest destination names
    // exceed the budget and are ellipsised in the slot (full name in the
    // tooltip card); those known overflows are listed explicitly so a NEW
    // overflow still fails. Every source name fits at 48 px.
    auto checkGroup = [&](const char* paramId, float budget,
                          const juce::StringArray& knownOverflow)
    {
        auto* choice = dynamic_cast<juce::AudioParameterChoice*>(
            processor->apvts.getParameter(paramId));
        t.check(choice != nullptr, std::string(paramId) + " choice exists");

        if (choice == nullptr)
            return;

        for (const auto& full : choice->getAllValueStrings())
        {
            const auto display = modSlotDisplayName(full).toUpperCase();
            const float width = (float) juce::GlyphArrangement::getStringWidth(
                font, display);
            const bool fits = display.isNotEmpty() && width <= budget;
            const bool known = knownOverflow.contains(display);

            if (! fits && ! known)
                std::cout << "  FAIL unit: " << paramId << " slot label ["
                          << display << "] is " << width << " px (budget "
                          << budget << ")\n";

            t.check(fits || known, std::string(paramId)
                                      + " slot label fits/known overflow: "
                                      + display.toStdString());
        }
    };

    // The width budgets only apply to the embedded IBM Plex Film fonts; a
    // build without the embedded font data (e.g. legacy/CI default build)
    // falls back to a wider system font and would report false positives.
    if (klangfont::filmRegularTypeface() != nullptr)
    {
        const juce::StringArray sourceOverflow {};
        const juce::StringArray destOverflow {
            "WOW DRIFT", "NOTE MODE", "LFO1 > AMP", "GLIDE TIME",
            "LFO1SHAPE", "LFO2SHAPE", "LFO3SHAPE",
            "LFO1 MODE", "LFO2 MODE", "LFO3 MODE",
            "FILTER DEC", "LFO1DELAY", "LFO2DELAY", "LFO3DELAY",
            "FILTER SUS", "AUTO GAIN", "FILTER ATK", "WOW SYNC",
            "FILTER REL", "P_MORPHA",
            "LFO1 FOUT", "LFO2 FOUT", "LFO3 FOUT",
            "LFO1 SYNC", "LFO2 SYNC", "LFO3 SYNC", "WOW RATE",
            "PRE DELAY", "FLUT SYNC",
            "LFO1 FREE", "LFO2 FREE", "LFO3 FREE", "FLUT RATE",
            "BEND RNG", "KEYTRACK", "VEL > AMP", "B_COARSE", "MOD10AM",
            "NOISE FLT", "LFO1RATE", "LFO2RATE", "LFO3RATE", "PAN SPRD",
            "P_TIMBRE", "LFO1 AMT", "AMP TRIG", "WOW DEP", "WOW VAR",
            "P_MORPH", "AUX TRIG", "VOICE PH", "FLUT DEP",
            "LFO1 FIN", "LFO2 FIN", "LFO3 FIN"
        };
        checkGroup("mod1Source", 48.0f, sourceOverflow);
        checkGroup("mod1Dest", 48.0f, destOverflow);
    }

    t.eq(modSlotDisplayName("Osc/Plaits Decay").toStdString(), "P_Decay",
         "Plaits Decay slot abbreviation");
    t.eq(modSlotDisplayName("Env Filter").toStdString(), "Env Flt",
         "Env Filter slot abbreviation");
    t.eq(modSlotDisplayName("Osc/Level Accent").toStdString(), "P_Level",
         "Plaits Level Accent slot abbreviation");
    t.eq(modSlotDisplayName("Osc/Morph Att").toStdString(), "P_MorphA",
         "Plaits Morph Att slot abbreviation");
    t.eq(modSlotDisplayName("Osc/Coarse").toStdString(), "B_Coarse",
         "Braids Coarse slot abbreviation");
    t.eq(modSlotDisplayName("Osc/Color").toStdString(), "B_Color",
         "Braids Color slot abbreviation");
    t.eq(modSlotDisplayName("LFO/LFO1Fade").toStdString(), "LFO1 FIn",
         "LFO1 fade-in slot abbreviation");
    t.eq(modSlotDisplayName("LFO/LFO1FadeOut").toStdString(), "LFO1 FOut",
         "LFO1 fade-out slot abbreviation");

    klangfont::filmFontActive() = wasActive;
}

void testInputCurves(TestRun& t)
{
    auto processor = std::make_unique<MacroSixAudioProcessor>();

    for (int s = 0; s < inputcurve::sourceCount; ++s)
    {
        auto* shape = dynamic_cast<juce::AudioParameterChoice*>(
            processor->apvts.getParameter(inputcurve::kShapeParamIds[s]));
        auto* amount = dynamic_cast<juce::RangedAudioParameter*>(
            processor->apvts.getParameter(inputcurve::kAmountParamIds[s]));
        auto* stretch = dynamic_cast<juce::RangedAudioParameter*>(
            processor->apvts.getParameter(inputcurve::kStretchParamIds[s]));

        t.check(shape != nullptr && shape->choices.size() == 3
                    && shape->getIndex() == 0,
                std::string(inputcurve::kShapeParamIds[s])
                    + " default LIN");
        t.check(amount != nullptr
                    && std::abs(amount->convertFrom0to1(amount->getValue())
                                - 0.6f) < 0.001f,
                std::string(inputcurve::kAmountParamIds[s])
                    + " default amount 0.6");
        t.check(stretch != nullptr
                    && std::abs(stretch->convertFrom0to1(stretch->getValue()))
                           < 0.001f,
                std::string(inputcurve::kStretchParamIds[s])
                    + " default stretch 0");
    }

    // Horizontal stretch/compress warp: identity at 0, endpoints stay fixed,
    // k > 1 shifts the curve to the right.
    t.check(inputcurve::warpInput(0.37f, 0.0f) == 0.37f,
            "stretch 0 is identity");
    t.check(inputcurve::warpInput(0.0f, 1.0f) == 0.0f
                && inputcurve::warpInput(1.0f, 1.0f) == 1.0f,
            "stretch keeps endpoints");
    t.check(inputcurve::warpInput(0.25f, 1.0f)
                == 0.25f / (0.25f + 3.0f * 0.75f),
            "positive stretch shifts right");
    t.check(inputcurve::warpInput(0.25f, -1.0f) > 0.25f,
            "negative stretch shifts left");
    t.check(std::abs(inputcurve::inverseWarpInput(
                         inputcurve::warpInput(0.37f, 0.6f), 0.6f)
                     - 0.37f)
                < 0.0001f,
            "warp inverse round-trip");
    t.check(inputcurve::shapeValue(0.25f, 1, 0.6f, 1.0f)
                < inputcurve::shapeValue(0.25f, 1, 0.6f, 0.0f),
            "horizontal stretch changes CURVE shape");
    t.check(inputcurve::shapeValue(0.25f, 2, 0.6f, 1.0f)
                != inputcurve::shapeValue(0.25f, 2, 0.6f, 0.0f),
            "horizontal stretch changes S shape");
    t.check(inputcurve::shapeValue(0.25f, 0, 0.6f, 1.0f) == 0.25f,
            "LIN ignores stretch");

    // LIN is the exact identity, including bipolar pitch bend values.
    t.check(inputcurve::apply(0.37f, 0, 0.6f) == 0.37f,
            "LIN identity positive");
    t.check(inputcurve::apply(-0.37f, 0, 0.6f) == -0.37f,
            "LIN identity negative");
    t.check(inputcurve::apply(0.37f, 1, 0.0f) == 0.37f,
            "zero amount identity");

    const float expMid = inputcurve::shapeValue(0.5f, 1, 0.6f);
    const float logMid = inputcurve::shapeValue(0.5f, 1, -0.6f);
    t.check(expMid < 0.5f && expMid > 0.0f,
            "CURVE positive (exponential) below diagonal");
    t.check(logMid > 0.5f && logMid < 1.0f,
            "CURVE negative (logarithmic) above diagonal");
    t.check(std::abs(inputcurve::shapeValue(0.5f, 1, 0.0f) - 0.5f)
                < 0.0001f,
            "CURVE amount 0 is linear");
    t.check(inputcurve::apply(-0.5f, 1, 0.6f) == -expMid,
            "bipolar curve is symmetric");
    t.check(inputcurve::shapeValue(0.5f, 1, -0.001f) > 0.5f
                && inputcurve::shapeValue(0.5f, 1, 0.001f) < 0.5f,
            "CURVE transitions continuously through linear");

    const float sQuarter = inputcurve::shapeValue(0.25f, 2, 1.0f);
    t.check(sQuarter > 0.0f && sQuarter < 0.05f,
            "S-curve reaches strong sigmoid at full amount");
    t.check(std::abs(inputcurve::shapeValue(0.5f, 2, 0.6f) - 0.5f) < 0.0001f,
            "S-curve stays centred on the diagonal");
    t.check(inputcurve::shapeValue(0.25f, 1, 1.0f)
                == std::pow(0.25f, inputcurve::kExponentBase),
            "CURVE full amount uses the extended exponent");
    t.check(inputcurve::shapeValue(0.25f, 1, -1.0f)
                == std::pow(0.25f, 1.0f / inputcurve::kExponentBase),
            "CURVE negative full amount uses the inverse exponent");

    // Older presets without the new parameters get linear defaults.
    auto oldState = processor->apvts.copyState();

    for (int i = oldState.getNumChildren() - 1; i >= 0; --i)
    {
        const auto child = oldState.getChild(i);
        if (child.hasType("PARAM"))
        {
            const auto id = child.getProperty("id").toString();
            for (int s = 0; s < inputcurve::sourceCount; ++s)
                if (id == inputcurve::kShapeParamIds[s]
                    || id == inputcurve::kAmountParamIds[s]
                    || id == inputcurve::kStretchParamIds[s])
                    oldState.removeChild(i, nullptr);
        }
    }

    auto prepared = processor->prepareState(oldState);
    bool defaultsOk = true;

    for (int s = 0; s < inputcurve::sourceCount; ++s)
    {
        defaultsOk =
            defaultsOk
            && prepared.getChildWithProperty("id",
                                             inputcurve::kShapeParamIds[s])
                   .isValid()
            && prepared.getChildWithProperty("id",
                                             inputcurve::kAmountParamIds[s])
                   .isValid()
            && prepared.getChildWithProperty("id",
                                             inputcurve::kStretchParamIds[s])
                   .isValid();
    }

    t.check(defaultsOk, "old presets gain input curve defaults");

    // Early development states with the old four-shape list (LIN/EXP/LOG/S)
    // migrate LOG to CURVE with a negative amount and S to index 2.
    auto legacy = processor->apvts.copyState();
    legacy.removeProperty("inputCurveOrder", nullptr);

    auto setParamValue = [&legacy](const char* id, double value)
    {
        for (int i = 0; i < legacy.getNumChildren(); ++i)
        {
            auto child = legacy.getChild(i);
            if (child.hasType("PARAM")
                && child.getProperty("id").toString() == id)
                child.setProperty("value", value, nullptr);
        }
    };

    setParamValue(inputcurve::kShapeParamIds[0], 2.0);
    setParamValue(inputcurve::kAmountParamIds[0], 0.6);
    setParamValue(inputcurve::kShapeParamIds[1], 3.0);

    auto migrated = processor->prepareState(legacy);
    const int migratedLogShape = juce::roundToInt(
        (double) migrated.getChildWithProperty(
                       "id", inputcurve::kShapeParamIds[0])
            .getProperty("value"));
    const double migratedLogAmount =
        (double) migrated.getChildWithProperty(
                       "id", inputcurve::kAmountParamIds[0])
            .getProperty("value");
    const int migratedSShape = juce::roundToInt(
        (double) migrated.getChildWithProperty(
                       "id", inputcurve::kShapeParamIds[1])
            .getProperty("value"));

    t.check(migratedLogShape == 1
                && std::abs(migratedLogAmount + 0.6) < 0.001,
            "legacy LOG state migrates to CURVE with negative amount");
    t.check(migratedSShape == 2, "legacy S state migrates to index 2");
}

int runKlangUnitTests()
{
    TestRun t;
    testModelCatalog(t);
    testParameterFormatting(t);
    testPresetFileUtils(t);
    testPresetMigrations(t);
    testGlobalUiStatePreservation(t);
    testPresetUndoRoundtrip(t);
    testEnvelopeDisplayPositions(t);
    testTapeHysteresisInvariant(t);
    testModMatrixSlotLabels(t);
    testInputCurves(t);

    std::cout << "unit-tests: pass=" << t.pass << " fail=" << t.fail << "\n";

    if (t.fail == 0)
        std::cout << "unit-tests OK\n";

    return t.fail == 0 ? 0 : 1;
}
