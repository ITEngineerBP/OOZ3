#pragma once

#include <cmath>

namespace ooz3
{
/** Zero-delay-feedback state-variable filter (Simper/Cytomic topology). */
struct SVFilter
{
    float ic1 = 0.0f, ic2 = 0.0f;

    void reset() noexcept { ic1 = ic2 = 0.0f; }

    /** g = tan(pi * fc / fs), k = 1 / Q. Writes all three outputs at once. */
    void process (float v0, float g, float k, float& low, float& band, float& high) noexcept
    {
        const float a1 = 1.0f / (1.0f + g * (g + k));
        const float a2 = g * a1;
        const float a3 = g * a2;

        const float v3 = v0 - ic2;
        const float v1 = a1 * ic1 + a2 * v3;
        const float v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2.0f * v1 - ic1;
        ic2 = 2.0f * v2 - ic2;

        low = v2;
        band = v1;
        high = v0 - k * v1 - v2;
    }
};

/** Four-stage zero-delay-feedback ladder low-pass with a soft-saturating input. */
struct LadderFilter
{
    float s[4] {};

    void reset() noexcept { s[0] = s[1] = s[2] = s[3] = 0.0f; }

    /** G = g / (1 + g), k = feedback 0..~4, poles = 2 or 4. */
    float process (float x, float G, float k, int poles) noexcept
    {
        const float oneMinusG = 1.0f - G;
        const float G2 = G * G;
        const float G3 = G2 * G;
        const float G4 = G3 * G;

        // Solve the feedback loop instantaneously, then saturate.
        const float S = G3 * s[0] * oneMinusG + G2 * s[1] * oneMinusG + G * s[2] * oneMinusG + s[3] * oneMinusG;
        float u = std::tanh ((x - k * S) / (1.0f + k * G4));

        float y2 = 0.0f;
        for (int i = 0; i < 4; ++i)
        {
            const float v = (u - s[i]) * G;
            const float y = v + s[i];
            s[i] = y + v;
            u = y;
            if (i == 1)
                y2 = y;
        }

        return poles == 2 ? y2 : u;
    }
};
} // namespace ooz3
