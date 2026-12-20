#include "UnitTests.h"

#include "ParameterFormatting.h"
#include "core/ModelCatalog.h"

#include <cmath>
#include <iostream>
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

    auto fmt = [](const char* id, float value,
                  const juce::NormalisableRange<float>& range)
    {
        return formatValue(juce::String(id), value, range).toStdString();
    };

    t.eq(fmt("noiseTilt", 1.0f, noiseTilt), "100", "noiseTilt open");
    t.eq(fmt("noiseTilt", 0.5f, noiseTilt), "0", "noiseTilt closed");
    t.eq(fmt("auxOscLevel", 0.5f, unit), "50.00%", "auxOscLevel 50");
    t.eq(fmt("tuning", 1.0f, bipolar), "12 st", "tuning octave -> semitones");
    t.eq(fmt("fineTuning", -12.0f, bipolar), "-12 ct", "fineTuning cents");
    t.eq(fmt("bendRange", 12.0f, unit), "12 st", "bendRange semitones");
    t.eq(fmt("cutoff", 12000.0f, cutoff), "12000 Hz", "cutoff Hz");
    t.eq(fmt("resonance", 0.5f, unit), "50.0", "resonance percent");
    t.eq(fmt("spread", 0.25f, unit), "25", "spread percent");
    t.eq(fmt("filterEnvAmount", 0.5f, bipolar), "50",
         "filterEnvAmount percent");
    t.eq(fmt("keytrack", 0.5f, bipolar), "50", "keytrack percent");
    t.eq(fmt("drive", 50.0f, unit), "9.0 dB", "drive -> dB");
    t.eq(fmt("gain", -6.0f, unit), "-6.0 dB", "gain dB");
    t.eq(fmt("ampVolume", 0.0f, unit), "-60.0 dB", "ampVolume floor");
    t.eq(fmt("ampVolume", 1.0f, unit), "0.0 dB", "ampVolume 0 dB");
    t.eq(fmt("tapeOutGain", 15.0f, unit), "0.0 dB", "tapeOutGain null");
    t.eq(fmt("tapeOutGain", 45.0f, unit), "30.0 dB", "tapeOutGain +30");
    t.eq(fmt("tapeOutGain", 0.0f, unit), "-15.0 dB", "tapeOutGain -15");
    t.eq(fmt("tapeInGain", 20.0f, unit), "20.0 dB", "tapeInGain dB");
    t.eq(fmt("lfoRate", 1.5f, unit), "1.50 Hz", "lfoRate Hz");
    t.eq(fmt("lfoDelay", 0.5f, unit), "500 ms", "lfoDelay ms");
    t.eq(fmt("flutterRate", 0.5f, unit), "3.16 Hz", "flutterRate log mapping");
    t.eq(fmt("tapeBias", 0.25f, unit), "0.25", "tapeBias decimals");
    t.eq(fmt("noise", 0.125f, unit), "0.125", "noise fine decimals");
    t.eq(fmt("oscTrim", 0.0f, unit), "0 dB", "oscTrim neutral");
    t.eq(fmt("oscTrim", 4.2f, unit), "+4.2 dB", "oscTrim positive");
    t.eq(fmt("oscTrim", -3.3f, unit), "-3.3 dB", "oscTrim negative");

    t.check(isEnvelopeId("filterAttack"), "isEnvelopeId filterAttack");
    t.check(isEnvelopeId("auxRelease"), "isEnvelopeId auxRelease");
    t.check(! isEnvelopeId("lfoRate"), "isEnvelopeId rejects lfoRate");

    t.near(parseValue("tuning", "12", bipolar), 1.0, 1.0e-6,
           "parseValue tuning semitones");
    t.near(parseValue("auxOscLevel", "50", unit), 0.5, 1.0e-6,
           "parseValue auxOscLevel");
    t.near(parseValue("resonance", "50", unit), 0.5, 1.0e-6,
           "parseValue resonance");
    t.near(parseValue("drive", "9", driveRange), 50.0, 1.0e-4,
           "parseValue drive from dB");
    t.near(parseValue("ampVolume", "0", unit), 1.0, 1.0e-6,
           "parseValue ampVolume 0 dB");
    t.near(parseValue("tapeOutGain", "0", tapeOutRange), 15.0, 1.0e-6,
           "parseValue tapeOutGain relative 0 dB");
    t.near(parseValue("lfoDelay", "500", unit), 0.5, 1.0e-6,
           "parseValue lfoDelay ms");
    t.near(parseValue("noiseTilt", "100", noiseTilt), 1.0, 1.0e-6,
           "parseValue noiseTilt open");
    t.near(parseValue("noiseTilt", "0", noiseTilt), 0.5, 1.0e-6,
           "parseValue noiseTilt closed");
    t.near(parseValue("flutterRate", "3.1623", unit), 0.5, 1.0e-4,
           "parseValue flutterRate inverse");
}
} // namespace

int runKlangUnitTests()
{
    TestRun t;
    testModelCatalog(t);
    testParameterFormatting(t);

    std::cout << "unit-tests: pass=" << t.pass << " fail=" << t.fail << "\n";

    if (t.fail == 0)
        std::cout << "unit-tests OK\n";

    return t.fail == 0 ? 0 : 1;
}
