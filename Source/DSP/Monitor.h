#pragma once

#include <array>
#include <atomic>

#include "../Parameters.h"

namespace ooz3
{
/** What the most recently played voice is doing right now, published for the UI's live displays. */
struct VoiceMonitor
{
    std::atomic<const void*> owner { nullptr };   // the voice allowed to publish
    std::atomic<bool> active { false };
    std::atomic<float> posA { 0 }, posB { 0 }, cutoff { 1000 }, pitch { 60 };
    std::array<std::atomic<int>, 3> envStage {};  // Envelope::Stage
    std::array<std::atomic<float>, 3> envProgress {}, envValue {};
    std::array<std::atomic<float>, numLfos> lfoPhase {}, lfoValue {};
    std::array<std::atomic<float>, (size_t) ModDest::count> mod {};
    std::atomic<int> voices { 0 };
};

/** Lock-free ring of recent output for the scope, spectrum and meters. Tearing is harmless here. */
class OutputTap
{
public:
    static constexpr int size = 8192;

    void push (float l, float r) noexcept
    {
        const int w = writePos.load (std::memory_order_relaxed);
        data[(size_t) w].store (0.5f * (l + r), std::memory_order_relaxed);
        writePos.store ((w + 1) & (size - 1), std::memory_order_release);
    }

    void pushPeaks (float l, float r) noexcept
    {
        if (l > peakL.load (std::memory_order_relaxed)) peakL.store (l, std::memory_order_relaxed);
        if (r > peakR.load (std::memory_order_relaxed)) peakR.store (r, std::memory_order_relaxed);
    }

    /** Copies the most recent `n` samples, oldest first. */
    void read (float* dst, int n) const noexcept
    {
        const int w = writePos.load (std::memory_order_acquire);
        for (int i = 0; i < n; ++i)
            dst[i] = data[(size_t) ((w - n + i + size) & (size - 1))].load (std::memory_order_relaxed);
    }

    float takePeakL() noexcept { return peakL.exchange (0.0f); }
    float takePeakR() noexcept { return peakR.exchange (0.0f); }

private:
    std::array<std::atomic<float>, size> data {};
    std::atomic<int> writePos { 0 };
    std::atomic<float> peakL { 0 }, peakR { 0 };
};
} // namespace ooz3
