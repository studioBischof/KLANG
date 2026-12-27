#pragma once

#include <array>
#include <atomic>

// Lock-free snapshot of the live envelope playhead positions.
//
// The audio thread publishes one value per voice and envelope after each
// block: stage + progress (0 = start of Attack, 1 = end of Attack,
// 2 = end of Decay, 3 = end of Release; a negative value means idle). The
// editor reads the snapshot at its repaint timer rate and draws dots on the
// envelope curves.
namespace klangenv
{

inline constexpr int kMaxDisplayVoices = 24;
inline constexpr int kEnvelopeCount = 3;

// Envelope channel indices (must match the order used by the processor).
inline constexpr int kAmpEnvelope = 0;
inline constexpr int kFilterEnvelope = 1;
inline constexpr int kAuxEnvelope = 2;

class EnvelopeDisplayState
{
public:
    EnvelopeDisplayState()
    {
        clear();
    }

    void clear() noexcept
    {
        for (auto& channel : stageProgress)
            for (auto& slot : channel)
                slot.store(-1.0f, std::memory_order_relaxed);
    }

    void publish(int envelope, int voice, float stageAndProgress) noexcept
    {
        if (envelope < 0 || envelope >= kEnvelopeCount || voice < 0
            || voice >= kMaxDisplayVoices)
            return;

        stageProgress[(size_t) envelope][(size_t) voice].store(
            stageAndProgress, std::memory_order_relaxed);
    }

    // One value per voice slot (negative = idle), aligned to slot index. Lets
    // the envelope graph track each voice across frames (e.g. to keep a
    // completed release playhead moving out of the graph).
    int readSlots(int envelope, float* out, int maxSlots) const noexcept
    {
        if (envelope < 0 || envelope >= kEnvelopeCount || out == nullptr)
            return 0;

        const int limit = maxSlots < kMaxDisplayVoices ? maxSlots
                                                       : kMaxDisplayVoices;

        for (int i = 0; i < limit; ++i)
            out[i] = stageProgress[(size_t) envelope][(size_t) i].load(
                std::memory_order_relaxed);

        return limit;
    }

    // Returns the number of active voices written to out (stage*1 + progress,
    // negative = idle). maxPoints is clamped to kMaxDisplayVoices.
    int read(int envelope, float* out, int maxPoints) const noexcept
    {
        if (envelope < 0 || envelope >= kEnvelopeCount || out == nullptr)
            return 0;

        const int limit = maxPoints < kMaxDisplayVoices ? maxPoints
                                                        : kMaxDisplayVoices;
        int count = 0;

        for (int i = 0; i < limit; ++i)
        {
            const float value =
                stageProgress[(size_t) envelope][(size_t) i].load(
                    std::memory_order_relaxed);

            if (value >= 0.0f)
                out[count++] = value;
        }

        return count;
    }

private:
    std::array<std::array<std::atomic<float>, kMaxDisplayVoices>,
               kEnvelopeCount>
        stageProgress;
};

} // namespace klangenv
