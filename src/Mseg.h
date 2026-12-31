#pragma once

// MSEG (multi-segment) LFO shape: data model, piecewise evaluation, preset
// file helpers and the lock-free store that hands a snapshot to the audio
// thread without allocating or locking there.

#include <juce_core/juce_core.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>

#include "PresetFileUtils.h"

namespace klang::mseg
{

inline constexpr int kMaxPoints = 64;
inline constexpr float kMinPointGap = 1.0f / 1024.0f;

struct Point
{
    float x = 0.0f;      // 0..1 phase
    float y = 0.0f;      // -1..+1 value
    float curve = 0.0f;  // -1..+1 curvature of the segment leaving this point
};

struct Curve
{
    int count = 0;
    bool unipolar = false; // true: Y runs 0..+1, false: -1..+1
    std::array<Point, kMaxPoints> points{};
};

inline Curve defaultCurve()
{
    Curve c;
    // Init shape: a positive triangle ratchet that gets louder cycle by cycle
    // (8 linear triangle pulses, amplitude rising from 1/8 to 1).
    c.unipolar = true;
    constexpr int kPulses = 8;

    for (int k = 0; k < kPulses; ++k)
    {
        const float start = (float) k / (float) kPulses;
        const float mid = ((float) k + 0.5f) / (float) kPulses;
        const float amp = (float) (k + 1) / (float) kPulses;

        if (c.count < kMaxPoints)
            c.points[(size_t) c.count++] = { start, 0.0f, 0.0f };

        if (c.count < kMaxPoints)
            c.points[(size_t) c.count++] = { mid, amp, 0.0f };

        if (k == kPulses - 1 && c.count < kMaxPoints)
            c.points[(size_t) c.count++] = { 1.0f, 0.0f, 0.0f };
    }

    return c;
}

inline float clamp01(float v)
{
    return std::isnan(v) ? 0.0f : std::min(1.0f, std::max(0.0f, v));
}

inline float clampBipolar(float v)
{
    return std::isnan(v) ? 0.0f : std::min(1.0f, std::max(-1.0f, v));
}

// Sorts, clamps and enforces the invariants: 2..kMaxPoints points, strictly
// rising X, first point at 0 and last point at 1. Returns false when the
// curve was unusable and had to fall back to the default shape.
inline bool sanitize(Curve& c)
{
    if (c.count > kMaxPoints)
        c.count = kMaxPoints;

    if (c.count < 2)
    {
        c = defaultCurve();
        return false;
    }

    for (int i = 0; i < c.count; ++i)
    {
        auto& p = c.points[(size_t) i];
        p.x = clamp01(p.x);
        p.y = c.unipolar ? clamp01(p.y) : clampBipolar(p.y);
        p.curve = clampBipolar(p.curve);
    }

    bool ok = true;

    // insertion sort by X (stable)
    for (int i = 1; i < c.count; ++i)
    {
        const auto key = c.points[(size_t) i];
        int j = i - 1;

        while (j >= 0 && c.points[(size_t) j].x > key.x)
        {
            c.points[(size_t) (j + 1)] = c.points[(size_t) j];
            --j;
        }

        c.points[(size_t) (j + 1)] = key;
    }

    // Keep the last point at/before 0 as the start anchor and the first point
    // at/after 1 as the end anchor; drop out-of-range duplicates.
    Curve out;
    out.count = 0;
    out.unipolar = c.unipolar;

    auto push = [&out](Point p)
    {
        if (out.count < kMaxPoints)
            out.points[(size_t) out.count++] = p;
    };

    for (int i = 0; i < c.count; ++i)
    {
        const auto p = c.points[(size_t) i];

        if (p.x <= 0.0f)
        {
            if (out.count == 0)
            {
                Point start = p;
                start.x = 0.0f;
                push(start);
            }

            continue;
        }

        if (p.x >= 1.0f)
            continue;

        if (out.count > 0
            && p.x <= out.points[(size_t) (out.count - 1)].x + kMinPointGap)
            continue;

        push(p);
    }

    // Last point at x >= 1 becomes the end anchor.
    Point endAnchor { 1.0f, 0.0f, 0.0f };
    bool haveEnd = false;

    for (int i = c.count - 1; i >= 0; --i)
    {
        if (c.points[(size_t) i].x >= 1.0f)
        {
            endAnchor = c.points[(size_t) i];
            endAnchor.x = 1.0f;
            haveEnd = true;
            break;
        }
    }

    if (out.count == 0)
    {
        ok = false;
        c = defaultCurve();
        return false;
    }

    if (! haveEnd)
    {
        endAnchor.y = out.points[(size_t) (out.count - 1)].y;
        endAnchor.curve = 0.0f;
    }

    if (out.points[(size_t) (out.count - 1)].x >= 1.0f)
    {
        out.points[(size_t) (out.count - 1)] = endAnchor;
    }
    else if (out.count < kMaxPoints)
    {
        push(endAnchor);
    }
    else
    {
        // Full curve: the last slot becomes the end anchor.
        out.points[(size_t) (kMaxPoints - 1)] = endAnchor;
    }

    if (out.count < 2
        || out.points[0].x > 0.0f
        || out.points[(size_t) (out.count - 1)].x < 1.0f)
    {
        ok = false;
        c = defaultCurve();
        return false;
    }

    c = out;
    return ok;
}

// MSEG segments may bend much more aggressively than the other LFO shapes:
// curve +/-1 spans four octaves of exponent (1/16 .. 16), so the ends of the
// range approach hard exponential/hold shapes.
inline constexpr float kCurveOctaves = 4.0f;

inline float segmentProgress(float t, float curve) noexcept
{
    t = clamp01(t);
    const float e =
        std::pow(2.0f, -kCurveOctaves * clampBipolar(curve));

    if (e == 1.0f)
        return t;

    return std::pow(t, e);
}

// Piecewise evaluation of one LFO cycle (phase 0..1); curve > 0 bends the
// segment outward (fast start), curve < 0 inward (slow start).
inline float evaluate(const Curve& c, float phase) noexcept
{
    const int count = std::min(kMaxPoints, std::max(0, c.count));

    if (count < 2)
        return 0.0f;

    // Phase 1.0 is the curve's end point (the right edge of the editor and
    // preview); only phases outside 0..1 wrap around to the next cycle.
    float p = std::isnan(phase) ? 0.0f : phase;

    if (p < 0.0f || p > 1.0f)
        p -= std::floor(p);

    p = clamp01(p);

    const auto& first = c.points[0];
    const auto& last = c.points[(size_t) (count - 1)];

    if (p <= first.x)
        return first.y;

    if (p >= last.x)
        return last.y;

    for (int i = 0; i < count - 1; ++i)
    {
        const auto& a = c.points[(size_t) i];
        const auto& b = c.points[(size_t) (i + 1)];

        if (p <= b.x)
        {
            const float span = b.x - a.x;

            if (span <= 1.0e-6f)
                return b.y;

            const float t = (p - a.x) / span;
            float s = segmentProgress(t, a.curve);

            // Falling segments mirror the rising bend (like saw down).
            if (b.y < a.y)
                s = 1.0f - segmentProgress(1.0f - t, a.curve);

            return clampBipolar(a.y + (b.y - a.y) * s);
        }
    }

    return last.y;
}

inline bool curvesEqual(const Curve& a, const Curve& b)
{
    if (a.count != b.count || a.unipolar != b.unipolar)
        return false;

    for (int i = 0; i < a.count; ++i)
    {
        if (std::abs(a.points[(size_t) i].x - b.points[(size_t) i].x) > 1.0e-5f
            || std::abs(a.points[(size_t) i].y - b.points[(size_t) i].y) > 1.0e-5f
            || std::abs(a.points[(size_t) i].curve - b.points[(size_t) i].curve)
                   > 1.0e-5f)
            return false;
    }

    return true;
}

// ---- state encoding (root ValueTree property, no host parameter) ----------
inline juce::String encode(const Curve& c)
{
    juce::String out;

    if (c.unipolar)
        out << "U;";

    for (int i = 0; i < c.count; ++i)
    {
        const auto& p = c.points[(size_t) i];

        if (i > 0)
            out << ";";

        out << juce::String(p.x, 4) << "," << juce::String(p.y, 4) << ","
            << juce::String(p.curve, 4);
    }

    return out;
}

inline bool decode(const juce::String& text, Curve& c)
{
    c = Curve{};
    c.count = 0;

    auto payload = text.trim();

    if (payload.startsWith("U;"))
    {
        c.unipolar = true;
        payload = payload.substring(2);
    }

    if (payload.isEmpty())
        return false;

    auto rows = juce::StringArray::fromTokens(payload, ";", "");

    for (const auto& row : rows)
    {
        if (row.trim().isEmpty())
            continue;

        auto cols = juce::StringArray::fromTokens(row, ",", "");

        if (cols.size() < 2 || c.count >= kMaxPoints)
            break;

        Point p;
        p.x = (float) cols[0].getDoubleValue();
        p.y = (float) cols[1].getDoubleValue();
        p.curve = cols.size() > 2 ? (float) cols[2].getDoubleValue() : 0.0f;
        c.points[(size_t) c.count++] = p;
    }

    if (c.count < 2)
        return false;

    return sanitize(c);
}

// ---- preset library: Documents/KLANG/MSEG/*.xml ----------------------------
struct PresetEntry
{
    juce::String name;
    juce::File file;
    bool builtin = false;
};

inline constexpr const char* kInitName = "INIT";

inline juce::File presetDirectory()
{
    auto dir = juce::File::getSpecialLocation(
                   juce::File::userDocumentsDirectory)
                   .getChildFile("KLANG")
                   .getChildFile("MSEG");
    dir.createDirectory();
    return dir;
}

inline std::vector<PresetEntry> scanPresets()
{
    std::vector<PresetEntry> out;
    out.push_back({ juce::String(kInitName), {}, true });

    auto dir = presetDirectory();
    juce::Array<juce::File> files;
    dir.findChildFiles(files, juce::File::findFiles, false, "*.xml");

    struct Item
    {
        juce::String name;
        juce::File file;
    };

    std::vector<Item> items;

    for (const auto& f : files)
        items.push_back({ f.getFileNameWithoutExtension(), f });

    std::sort(items.begin(), items.end(),
              [](const Item& a, const Item& b)
              {
                  return a.name.compareNatural(b.name) < 0;
              });

    for (auto& it : items)
    {
        if (it.name.equalsIgnoreCase(kInitName))
            it.name = it.name.toUpperCase(); // never shadow the built-in

        out.push_back({ it.name, it.file, false });
    }

    return out;
}

inline juce::File fileForPresetName(const juce::String& rawName)
{
    auto name = klang::sanitizePresetFileName(rawName);

    if (name.isEmpty() || name.equalsIgnoreCase(kInitName))
        return {};

    return presetDirectory().getChildFile(name + ".xml");
}

inline bool savePresetFile(const juce::File& file, const juce::String& name,
                           const Curve& curve)
{
    if (file == juce::File{})
        return false;

    juce::XmlElement xml("MSEG");
    xml.setAttribute("version", 1);
    xml.setAttribute("name", name);
    xml.setAttribute("points", curve.count);
    xml.setAttribute("range", curve.unipolar ? "unipolar" : "bipolar");

    for (int i = 0; i < curve.count; ++i)
    {
        const auto& p = curve.points[(size_t) i];
        auto* node = xml.createNewChildElement("P");
        node->setAttribute("x", (double) p.x);
        node->setAttribute("y", (double) p.y);
        node->setAttribute("c", (double) p.curve);
    }

    return xml.writeTo(file);
}

inline bool loadPresetFile(const juce::File& file, Curve& curve,
                           juce::String* nameOut = nullptr)
{
    if (! file.existsAsFile())
        return false;

    auto xml = juce::XmlDocument::parse(file);

    if (xml == nullptr || ! xml->hasTagName("MSEG"))
        return false;

    Curve c;
    c.count = 0;
    c.unipolar = xml->getStringAttribute("range", "bipolar")
                     .equalsIgnoreCase("unipolar");

    for (int i = 0; i < xml->getNumChildElements(); ++i)
    {
        auto* node = xml->getChildElement(i);

        if (node == nullptr || ! node->hasTagName("P"))
            continue;

        if (c.count >= kMaxPoints)
            break;

        Point p;
        p.x = (float) node->getDoubleAttribute("x");
        p.y = (float) node->getDoubleAttribute("y");
        p.curve = (float) node->getDoubleAttribute("c");
        c.points[(size_t) c.count++] = p;
    }

    if (c.count < 2)
        return false;

    sanitize(c);
    curve = c;

    if (nameOut != nullptr)
    {
        *nameOut = xml->getStringAttribute("name",
                                           file.getFileNameWithoutExtension());
    }

    return true;
}

// ---- lock-free snapshot store (one writer, one audio reader) ---------------
class Store
{
public:
    Store() { set(defaultCurve()); }

    void set(const Curve& source)
    {
        Curve c = source;
        sanitize(c);

        const auto v = version.load(std::memory_order_relaxed);
        version.store(v + 1, std::memory_order_release);

        count.store(c.count, std::memory_order_relaxed);
        unipolar.store(c.unipolar ? 1u : 0u, std::memory_order_relaxed);

        for (int i = 0; i < c.count; ++i)
        {
            points[(size_t) i].x.store(c.points[(size_t) i].x,
                                       std::memory_order_relaxed);
            points[(size_t) i].y.store(c.points[(size_t) i].y,
                                       std::memory_order_relaxed);
            points[(size_t) i].curve.store(c.points[(size_t) i].curve,
                                           std::memory_order_relaxed);
        }

        version.store(v + 2, std::memory_order_release);
    }

    // Real-time safe: lock-free, no allocation, retries a few times if the
    // writer was active, otherwise keeps the last good local copy.
    void snapshot(Curve& out) const noexcept
    {
        for (int attempt = 0; attempt < 8; ++attempt)
        {
            const auto v1 = version.load(std::memory_order_acquire);

            if ((v1 & 1u) != 0u)
                continue;

            Curve tmp;
            const int n = std::min(kMaxPoints,
                                   std::max(0, count.load(
                                                   std::memory_order_relaxed)));
            tmp.count = n;
            tmp.unipolar = unipolar.load(std::memory_order_relaxed) != 0u;

            for (int i = 0; i < n; ++i)
            {
                tmp.points[(size_t) i].x =
                    points[(size_t) i].x.load(std::memory_order_relaxed);
                tmp.points[(size_t) i].y =
                    points[(size_t) i].y.load(std::memory_order_relaxed);
                tmp.points[(size_t) i].curve =
                    points[(size_t) i].curve.load(std::memory_order_relaxed);
            }

            std::atomic_thread_fence(std::memory_order_acquire);
            const auto v2 = version.load(std::memory_order_acquire);

            if (v1 == v2)
            {
                out = tmp;
                return;
            }
        }

        // Fall back to the last snapshot (out keeps whatever the caller had).
    }

private:
    struct AtomicPoint
    {
        std::atomic<float> x{ 0.0f };
        std::atomic<float> y{ 0.0f };
        std::atomic<float> curve{ 0.0f };
    };

    std::atomic<juce::uint32> version{ 0 };
    std::atomic<int> count{ 0 };
    std::atomic<unsigned char> unipolar{ 0 };
    std::array<AtomicPoint, kMaxPoints> points;
};

} // namespace klang::mseg
