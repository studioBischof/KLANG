// Offline level comparison for the Braids and Plaits oscillator models.
//
// Renders every model at a fixed pitch and across a grid of macro-knob
// positions and prints RMS / peak levels in dBFS. Used to keep the base
// loudness of the Plaits models in line with the Braids models.
//
// Usage: OscLevelCheck [secondsToRender] [pitchSemis]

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

    double sumSq = 0.0;
    double peak = 0.0;
    long long counted = 0;
    float out[64];
    long long produced = 0;

    while (produced < totalSamples)
    {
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
        if (percussive && produced < startSample)
            continue;
    }

    Level l;
    const double rms = counted > 0 ? std::sqrt(sumSq / (double) counted) : 0.0;
    l.rmsDb = rms > 1.0e-9 ? 20.0 * std::log10(rms) : -120.0;
    l.peakDb = peak > 1.0e-9 ? 20.0 * std::log10(peak) : -120.0;
    return l;
}

std::string fixed(double v, int decimals = 1)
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

    const auto& braidsInfo = braidsModelInfo();
    const auto& plaitsInfo = plaitsModelInfo();

    BraidsEngine braids;
    PlaitsEngine plaits;

    const float grid[] = { 0.25f, 0.5f, 0.75f };

    std::printf("Pitch %.1f semitones, %.2f s per render\n", pitch, seconds);
    std::printf("\n=== Braids (%d models) ===\n", modelcatalog::braidsCount);
    std::printf("%-4s %-6s %8s %8s %8s %8s\n",
                "Idx", "Name", "RMS@0.5", "Peak", "RMSmin", "RMSmax");

    std::vector<double> braidsCenterRms;
    std::vector<double> braidsAllRms;

    for (int m = 0; m < modelcatalog::braidsCount; ++m)
    {
        const Level center = measure(braids, m, pitch, 0.5f, 0.5f, 0.5f,
                                     seconds, true, true);
        double rmsMin = center.rmsDb;
        double rmsMax = center.rmsDb;

        for (float a : grid)
            for (float b : grid)
                for (float c : grid)
                {
                    const Level l =
                        measure(braids, m, pitch, a, b, c, seconds, true, true);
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
        const bool percussive = m >= 11;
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
        std::vector<double> rms;
        double peak = -120.0;
        for (float a : grid)
            for (float b : grid)
                for (float c : grid)
                {
                    const Level l =
                        measure(braids, m, pitch, a, b, c, seconds, true, true);
                    rms.push_back(l.rmsDb);
                    peak = std::max(peak, l.peakDb);
                }
        std::printf("B      %-11s %10s %10s\n", braidsInfo[(size_t) m].name,
                    fixed(median(rms)).c_str(), fixed(peak).c_str());
    }

    for (int m = 0; m < modelcatalog::plaitsCount; ++m)
    {
        const bool percussive = m >= 11;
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

    return 0;
}
