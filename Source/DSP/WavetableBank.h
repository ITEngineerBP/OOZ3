#pragma once

#include <vector>

namespace ooz3
{
/**
    The factory wavetables. Every table is a set of single-cycle waveforms ("frames") that can be
    morphed between, all generated in code.

    Each frame is stored as a stack of band-limited copies (one per octave, a
    "mipmap") so high notes do not alias: the voice picks the copy whose
    highest harmonic still sits below Nyquist.
*/
class WavetableBank
{
public:
    static constexpr int tableSize = 2048;               // samples per cycle (power of two)
    static constexpr int maxHarmonics = tableSize / 2;   // 1024
    static constexpr int numLevels = 11;                 // 1024, 512, ... 1 harmonics

    /** Builds every factory table (order matches wavetableNames). */
    void build();

    int getNumTables() const noexcept { return (int) tables.size(); }
    int getNumFrames (int table) const noexcept { return tables[(size_t) table].frames; }

    /** Mip level to use for a given phase increment (cycles per sample). */
    static int levelForIncrement (double increment) noexcept;

    /** Reads a table. position 0..1 morphs across frames, phase is 0..1. */
    float lookup (int table, float position, int level, double phase) const noexcept;

private:
    struct Table { int firstFrame = 0, frames = 0; };

    const float* cycle (int frame, int level) const noexcept
    {
        return data.data() + ((size_t) frame * numLevels + (size_t) level) * (tableSize + 1);
    }

    std::vector<Table> tables;
    std::vector<float> data; // [frame][level][tableSize + 1 guard sample]
};
} // namespace ooz3
