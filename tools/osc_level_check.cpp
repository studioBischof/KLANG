// Offline level comparison for the Braids and Plaits oscillator models.
//
// Renders every model at a fixed pitch and across a grid of macro-knob
// positions and prints RMS / peak levels in dBFS. Used to keep the base
// loudness of the Plaits models in line with the Braids models.
//
// Usage: OscLevelCheck [secondsToRender] [pitchSemis] [stereo] [modelIdx...]
//
// Passing "stereo" as the third argument runs only the native-stereo Plaits
// measurement (renderBlockStereo) and skips the Braids / mono sections,
// optionally restricted to the listed Plaits family model indices.

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "engines/braids/BraidsEngine.h"
#include "engines/braids/ModelInfo.h"
#include "engines/plaits/ModelInfo.h"
#include "engines/plaits/PlaitsEngine.h"

namespace
{

struct Level
{
    double rmsDb = -120.0;
    double peakDb = -120.0;
};

Level measure(OscillatorEngine& engine, int model, float pitchSemis,
              float a, float b, float c, double seconds, bool gateHigh,
              bool percussive)
{
    engine.reset();
    engine.setModel(model);

    OscParameters p;
    p.pitchSemis = pitchSemis;
    p.harmonics = a;
    p.timbre = b;
    p.morph = c;
    p.color = c;
    p.gate = gateHigh;
    p.level = 1.0f;
    p.decay = 0.5f;
    p.lpgColour = 1.0f;
    engine.setParameters(p);
    engine.trigger(OscTrigger::Fresh);

    const double sr = engine.sampleRate();
    const int block = engine.blockSize();
    const long long totalSamples =
        (long long) std::llround(seconds * sr);
    const long long startSample = (long long) std::llround(0.05 * sr);
    const long long retriggerPeriod = (long long) std::llround(0.25 * sr);
    long long nextRetrigger = retriggerPeriod;

    double sumSq = 0.0;
    double peak = 0.0;
    long long counted = 0;
    float out[64];
    long long produced = 0;

    while (produced < totalSamples)
    {
        if (percussive && produced >= nextRetrigger)
        {
            engine.trigger(OscTrigger::Gate);
            nextRetrigger += retriggerPeriod;
        }
        engine.setParameters(p);
        engine.renderBlock(out);
        for (int i = 0; i < block; ++i)
        {
            const long long index = produced + i;
            if (index >= startSample && index < totalSamples)
            {
                const double v = (double) out[i];
                sumSq += v * v;
                peak = std::max(peak, std::fabs(v));
                ++counted;
            }
        }
        produced += block;
    }

    Level l;
    const double rms = counted > 0 ? std::sqrt(sumSq / (double) counted) : 0.0;
    l.rmsDb = rms > 1.0e-9 ? 20.0 * std::log10(rms) : -120.0;
    l.peakDb = peak > 1.0e-9 ? 20.0 * std::log10(peak) : -120.0;
    return l;
}

// Stereo counterpart of measure(): renders through renderBlockStereo() so the
// native-stereo Plaits models follow the real equal-power pan path. RMS is
// combined as sqrt((sum(L^2) + sum(R^2)) / (2N)), an equal-power measure that
// is directly comparable to the mono RMS of the other models. Peak is the
// larger of the two channels.
Level measureStereo(OscillatorEngine& engine, int model, float pitchSemis,
                    float a, float b, float c, double seconds, bool gateHigh,
                    bool percussive)
{
    engine.reset();
    engine.setModel(model);

    OscParameters p;
    p.pitchSemis = pitchSemis;
    p.harmonics = a;
    p.timbre = b;
    p.morph = c;
    p.color = c;
    p.gate = gateHigh;
    p.level = 1.0f;
    p.decay = 0.5f;
    p.lpgColour = 1.0f;
    p.panCenter = 0.0f;
    engine.setParameters(p);
    engine.trigger(OscTrigger::Fresh);

    const double sr = engine.sampleRate();
    const int block = engine.blockSize();
    const long long totalSamples =
        (long long) std::llround(seconds * sr);
    const long long startSample = (long long) std::llround(0.05 * sr);
    const long long retriggerPeriod = (long long) std::llround(0.25 * sr);
    long long nextRetrigger = retriggerPeriod;

    double sumSq = 0.0;
    double peak = 0.0;
    long long counted = 0;
    float outLeft[64];
    float outRight[64];
    long long produced = 0;

    while (produced < totalSamples)
    {
        if (percussive && produced >= nextRetrigger)
        {
            engine.trigger(OscTrigger::Gate);
            nextRetrigger += retriggerPeriod;
        }
        engine.setParameters(p);
        engine.renderBlockStereo(outLeft, outRight);
        for (int i = 0; i < block; ++i)
        {
            const long long index = produced + i;
            if (index >= startSample && index < totalSamples)
            {
                const double l = (double) outLeft[i];
                const double r = (double) outRight[i];
                sumSq += l * l + r * r;
                peak = std::max(peak, std::max(std::fabs(l), std::fabs(r)));
                counted += 2;
            }
        }
        produced += block;
    }

    Level l;
    const double rms = counted > 0 ? std::sqrt(sumSq / (double) counted) : 0.0;
    l.rmsDb = rms > 1.0e-9 ? 20.0 * std::log10(rms) : -120.0;
    l.peakDb = peak > 1.0e-9 ? 20.0 * std::log10(peak) : -120.0;
    return l;
}

bool isBraidsTriggeredModel(int model)
{
    // Mirrors BraidsEngine::trigger (src/engines/braids/BraidsEngine.h).
    // The physical/percussive shapes PLUK..SNAR and the one-shot SAM speech
    // models get a Strike() on every Gate; measuring them off a single
    // decaying hit would underestimate their played level, so the same
    // periodic retrigger as for the Plaits triggered models is applied.
    static constexpr int kTriggered[] = {
        28, 29, 30, 31, 32, 33, 34, 35, 36, 47, 48
    };
    for (int index : kTriggered)
    {
        if (index == model)
            return true;
    }
    return false;
}

bool isPlaitsTriggeredModel(int model)
{
    // Mirrors PlaitsEngine::kTriggeredModel (src/engines/plaits/PlaitsEngine.h).
    // Models whose one-shot or per-note articulation is driven by a trigger
    // need periodic retriggers to measure their played level instead of a
    // single decaying hit at the start of a long measurement window.
    static constexpr int kTriggered[] = {
        11, 12, 13, 14, 15, 18, 19, 20, 23, 24,
        35, 39, 40, 42, 43, 44, 50, 51, 53, 58
    };
    for (int index : kTriggered)
    {
        if (index == model)
            return true;
    }
    return false;
}

std::string fixed(double v, int decimals = 2)
{
    char buf[64];
    std::snprintf(buf, sizeof(buf), "%.*f", decimals, v);
    return buf;
}

} // namespace

int main(int argc, char** argv)
{
    const double seconds = argc > 1 ? std::atof(argv[1]) : 1.5;
    const float pitch = argc > 2 ? (float) std::atof(argv[2]) : 60.0f;
    const bool stereoOnly = argc > 3 && std::string(argv[3]) == "stereo";
    std::vector<int> stereoFilter;
    for (int i = 4; i < argc; ++i)
        stereoFilter.push_back(std::atoi(argv[i]));

    const auto& braidsInfo = braidsModelInfo();
    const auto& plaitsInfo = plaitsModelInfo();

    BraidsEngine braids;
    PlaitsEngine plaits;

    const float grid[] = { 0.25f, 0.5f, 0.75f };

    std::printf("Pitch %.1f semitones, %.2f s per render\n", pitch, seconds);
    if (! stereoOnly)
    {
    std::printf("\n=== Braids (%d models) ===\n", modelcatalog::braidsCount);
    std::printf("%-4s %-6s %8s %8s %8s %8s\n",
                "Idx", "Name", "RMS@0.5", "Peak", "RMSmin", "RMSmax");

    std::vector<double> braidsCenterRms;
    std::vector<double> braidsAllRms;

    for (int m = 0; m < modelcatalog::braidsCount; ++m)
    {
        const bool percussive = isBraidsTriggeredModel(m);
        const Level center = measure(braids, m, pitch, 0.5f, 0.5f, 0.5f,
                                     seconds, true, percussive);
        double rmsMin = center.rmsDb;
        double rmsMax = center.rmsDb;

        for (float a : grid)
            for (float b : grid)
                for (float c : grid)
                {
                    const Level l =
                        measure(braids, m, pitch, a, b, c, seconds, true,
                                percussive);
                    rmsMin = std::min(rmsMin, l.rmsDb);
                    rmsMax = std::max(rmsMax, l.rmsDb);
                    braidsAllRms.push_back(l.rmsDb);
                }

        braidsCenterRms.push_back(center.rmsDb);
        std::printf("%-4d %-6s %8s %8s %8s %8s\n", m, braidsInfo[(size_t) m].name,
                    fixed(center.rmsDb).c_str(), fixed(center.peakDb).c_str(),
                    fixed(rmsMin).c_str(), fixed(rmsMax).c_str());
    }

    std::printf("\n=== Plaits (%d models) ===\n", modelcatalog::plaitsCount);
    std::printf("%-4s %-11s %8s %8s %8s %8s\n",
                "Idx", "Name", "RMS@0.5", "Peak", "RMSmin", "RMSmax");

    std::vector<double> plaitsCenterRms;
    std::vector<double> plaitsAllRms;

    for (int m = 0; m < modelcatalog::plaitsCount; ++m)
    {
        const bool percussive = isPlaitsTriggeredModel(m);
        const Level center = measure(plaits, m, pitch, 0.5f, 0.5f, 0.5f,
                                     seconds, true, percussive);
        double rmsMin = center.rmsDb;
        double rmsMax = center.rmsDb;

        for (float a : grid)
            for (float b : grid)
                for (float c : grid)
                {
                    const Level l =
                        measure(plaits, m, pitch, a, b, c, seconds, true,
                                percussive);
                    rmsMin = std::min(rmsMin, l.rmsDb);
                    rmsMax = std::max(rmsMax, l.rmsDb);
                    plaitsAllRms.push_back(l.rmsDb);
                }

        plaitsCenterRms.push_back(center.rmsDb);
        std::printf("%-4d %-11s %8s %8s %8s %8s\n", m,
                    plaitsInfo[(size_t) m].name,
                    fixed(center.rmsDb).c_str(), fixed(center.peakDb).c_str(),
                    fixed(rmsMin).c_str(), fixed(rmsMax).c_str());
    }

    const auto median = [](std::vector<double> v)
    {
        std::sort(v.begin(), v.end());
        if (v.empty())
            return -120.0;
        return v[v.size() / 2];
    };

    // Per-model overview over the whole knob grid: median RMS and the highest
    // peak across all settings. Used to derive safe per-model output trims.
    std::printf("\n=== Per-model grid overview ===\n");
    std::printf("%-6s %-11s %10s %10s\n", "Family", "Name", "RMSmed", "PeakMax");

    for (int m = 0; m < modelcatalog::braidsCount; ++m)
    {
        const bool percussive = isBraidsTriggeredModel(m);
        std::vector<double> rms;
        double peak = -120.0;
        for (float a : grid)
            for (float b : grid)
                for (float c : grid)
                {
                    const Level l =
                        measure(braids, m, pitch, a, b, c, seconds, true,
                                percussive);
                    rms.push_back(l.rmsDb);
                    peak = std::max(peak, l.peakDb);
                }
        std::printf("B      %-11s %10s %10s\n", braidsInfo[(size_t) m].name,
                    fixed(median(rms)).c_str(), fixed(peak).c_str());
    }

    for (int m = 0; m < modelcatalog::plaitsCount; ++m)
    {
        const bool percussive = isPlaitsTriggeredModel(m);
        std::vector<double> rms;
        double peak = -120.0;
        for (float a : grid)
            for (float b : grid)
                for (float c : grid)
                {
                    const Level l = measure(plaits, m, pitch, a, b, c, seconds,
                                            true, percussive);
                    rms.push_back(l.rmsDb);
                    peak = std::max(peak, l.peakDb);
                }
        std::printf("P      %-11s %10s %10s\n", plaitsInfo[(size_t) m].name,
                    fixed(median(rms)).c_str(), fixed(peak).c_str());
    }

    std::printf("\n=== Summary (RMS dBFS, center knob position) ===\n");
    std::printf("Braids median: %s  mean: %s  min: %s  max: %s\n",
                fixed(median(braidsCenterRms)).c_str(),
                fixed([&] {
                    double s = 0;
                    for (double v : braidsCenterRms)
                        s += v;
                    return s / (double) braidsCenterRms.size();
                }()).c_str(),
                fixed(*std::min_element(braidsCenterRms.begin(),
                                        braidsCenterRms.end())).c_str(),
                fixed(*std::max_element(braidsCenterRms.begin(),
                                        braidsCenterRms.end())).c_str());
    std::printf("Plaits median: %s  mean: %s  min: %s  max: %s\n",
                fixed(median(plaitsCenterRms)).c_str(),
                fixed([&] {
                    double s = 0;
                    for (double v : plaitsCenterRms)
                        s += v;
                    return s / (double) plaitsCenterRms.size();
                }()).c_str(),
                fixed(*std::min_element(plaitsCenterRms.begin(),
                                        plaitsCenterRms.end())).c_str(),
                fixed(*std::max_element(plaitsCenterRms.begin(),
                                        plaitsCenterRms.end())).c_str());
    std::printf("Braids all-settings median: %s  Plaits: %s\n",
                fixed(median(braidsAllRms)).c_str(),
                fixed(median(plaitsAllRms)).c_str());
    std::printf("Braids all-settings mean:   %s  Plaits: %s\n",
                fixed([&] {
                    double s = 0;
                    for (double v : braidsAllRms)
                        s += v;
                    return s / (double) braidsAllRms.size();
                }()).c_str(),
                fixed([&] {
                    double s = 0;
                    for (double v : plaitsAllRms)
                        s += v;
                    return s / (double) plaitsAllRms.size();
                }()).c_str());
    }

    // Native-stereo Plaits models measured through the real stereo path
    // (renderBlockStereo). RMS_comb is an equal-power combined RMS over both
    // channels; PeakMax is the highest single-channel peak over the grid.
    std::printf("\n=== Plaits native stereo (renderBlockStereo) ===\n");
    std::printf("%-4s %-16s %10s %9s %9s %9s %9s\n", "Idx", "Name",
                "RMSc@0.5", "PeakMax", "RMScMin", "RMScMax", "Peak@0.5");
    std::vector<double> stereoCenterRms;
    for (int m = 0; m < modelcatalog::plaitsCount; ++m)
    {
        if (! modelcatalog::isNativeStereoModel(
                modelcatalog::globalIndex(OscFamily::Plaits, m)))
            continue;
        if (! stereoFilter.empty()
            && std::find(stereoFilter.begin(), stereoFilter.end(), m)
                   == stereoFilter.end())
            continue;
        const bool percussive = isPlaitsTriggeredModel(m);
        const Level center = measureStereo(plaits, m, pitch, 0.5f, 0.5f, 0.5f,
                                           seconds, true, percussive);
        double rmsMin = center.rmsDb;
        double rmsMax = center.rmsDb;
        double peakMax = center.peakDb;
        for (float a : grid)
            for (float b : grid)
                for (float c : grid)
                {
                    const Level l =
                        measureStereo(plaits, m, pitch, a, b, c, seconds, true,
                                      percussive);
                    rmsMin = std::min(rmsMin, l.rmsDb);
                    rmsMax = std::max(rmsMax, l.rmsDb);
                    peakMax = std::max(peakMax, l.peakDb);
                }
        stereoCenterRms.push_back(center.rmsDb);
        std::printf("%-4d %-16s %10s %9s %9s %9s %9s\n", m,
                    plaitsInfo[(size_t) m].name,
                    fixed(center.rmsDb).c_str(), fixed(peakMax).c_str(),
                    fixed(rmsMin).c_str(), fixed(rmsMax).c_str(),
                    fixed(center.peakDb).c_str());
    }

    if (! stereoCenterRms.empty())
    {
        std::vector<double> sorted = stereoCenterRms;
        std::sort(sorted.begin(), sorted.end());
        std::printf("Native-stereo median RMSc@0.5: %s\n",
                    fixed(sorted[sorted.size() / 2]).c_str());
    }

    return 0;
}
