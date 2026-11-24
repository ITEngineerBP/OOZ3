#include "WavetableBank.h"

#include <algorithm>
#include <cmath>
#include <juce_dsp/juce_dsp.h>

namespace ooz3
{
namespace
{
    constexpr double pi = 3.14159265358979323846;
    constexpr int N = WavetableBank::tableSize;
    constexpr int H = WavetableBank::maxHarmonics;

    /** Sine / cosine amplitudes per harmonic (index 1..H). */
    struct Spectrum
    {
        std::vector<double> s = std::vector<double> ((size_t) H + 1, 0.0);
        std::vector<double> c = std::vector<double> ((size_t) H + 1, 0.0);
    };

    using FrameSet = std::vector<Spectrum>;

    template <typename Fn>
    Spectrum additive (Fn amp)
    {
        Spectrum sp;
        for (int n = 1; n < H; ++n)
            sp.s[(size_t) n] = amp (n);
        return sp;
    }

    /** Analyses a waveform given as a function of phase (0..1). */
    template <typename Fn>
    Spectrum analyse (juce::dsp::FFT& fft, Fn wave)
    {
        std::vector<float> buf ((size_t) N * 2, 0.0f);
        constexpr int os = 8; // averaging keeps hard steps from folding back into the spectrum
        for (int i = 0; i < N; ++i)
        {
            double sum = 0.0;
            for (int k = 0; k < os; ++k)
                sum += wave (((double) i + (double) k / os) / N);
            buf[(size_t) i] = (float) (sum / os);
        }
        fft.performRealOnlyForwardTransform (buf.data(), true);

        Spectrum sp;
        for (int n = 1; n < H; ++n)
        {
            sp.c[(size_t) n] = buf[(size_t) n * 2] * 2.0 / N;
            sp.s[(size_t) n] = -buf[(size_t) n * 2 + 1] * 2.0 / N;
        }
        return sp;
    }

    /** Spreads harmonic phases (deterministically) for a smoother, less buzzy waveform. */
    void scatterPhases (Spectrum& sp, double amount)
    {
        for (int n = 1; n < H; ++n)
        {
            const double a = std::hypot (sp.s[(size_t) n], sp.c[(size_t) n]);
            const double ph = amount * 2.0 * pi * std::fmod (0.6180339887 * n * n, 1.0);
            sp.s[(size_t) n] = a * std::cos (ph);
            sp.c[(size_t) n] = a * std::sin (ph);
        }
    }

    double bump (double f, double centre, double width) { return std::exp (-0.5 * std::pow ((f - centre) / width, 2.0)); }
    double frac (double x) { return x - std::floor (x); }

    constexpr int framesPerTable = 8;

    template <typename Fn>
    FrameSet frames (Fn make)
    {
        FrameSet set;
        for (int f = 0; f < framesPerTable; ++f)
            set.push_back (make ((double) f / (framesPerTable - 1)));
        return set;
    }

    /** Harmonic source shaped by vowel-like peaks (at a reference pitch of about 130 Hz). */
    Spectrum vowel (double t, double tilt, double breath)
    {
        static constexpr double formants[5][3] { { 800, 1200, 2600 }, { 450, 1900, 2600 }, { 300, 2250, 3000 },
                                                 { 450, 800, 2700 }, { 320, 700, 2500 } };
        const double pos = t * 4.0;
        const int i = std::min ((int) pos, 3);
        const double k = pos - i;

        return additive ([&] (int n)
        {
            const double hz = 130.8 * n;
            double gain = breath;
            for (int f = 0; f < 3; ++f)
            {
                const double centre = formants[i][f] + k * (formants[i + 1][f] - formants[i][f]);
                gain += bump (hz, centre, 90.0 + centre * 0.07) * (f == 0 ? 1.0 : f == 1 ? 0.7 : 0.35);
            }
            return gain / std::pow ((double) n, tilt);
        });
    }
}

void WavetableBank::build()
{
    juce::dsp::FFT fft (11);
    std::vector<FrameSet> sets;

    // Basic: sine -> triangle -> saw -> square.
    sets.push_back ({ additive ([] (int n) { return n == 1 ? 1.0 : 0.0; }),
                      additive ([] (int n) { return n % 2 == 0 ? 0.0 : (((n - 1) / 2) % 2 == 0 ? 1.0 : -1.0) / ((double) n * n); }),
                      additive ([] (int n) { return 1.0 / n; }),
                      additive ([] (int n) { return n % 2 == 0 ? 0.0 : 1.0 / n; }) });

    // Pulse: square narrowing to a thin pulse.
    sets.push_back (frames ([] (double t)
    {
        const double duty = 0.5 - 0.46 * t;
        Spectrum sp;
        for (int n = 1; n < H; ++n)
        {
            sp.s[(size_t) n] = (1.0 - std::cos (2.0 * pi * n * duty)) / n;
            sp.c[(size_t) n] = std::sin (2.0 * pi * n * duty) / n;
        }
        return sp;
    }));

    // Sync: a saw hard-synced at rising ratios.
    sets.push_back (frames ([&] (double t)
    {
        const double ratio = 1.0 + 3.5 * t;
        return analyse (fft, [ratio] (double x) { return 1.0 - 2.0 * frac (x * ratio); });
    }));

    // Vocal: buzzy vowels a-e-i-o-u.
    sets.push_back (frames ([] (double t) { return vowel (t, 0.35, 0.03); }));

    // Choir: the same mouth shapes, darker and phase-scattered.
    sets.push_back (frames ([] (double t)
    {
        auto sp = vowel (t, 0.9, 0.06);
        scatterPhases (sp, 1.0);
        return sp;
    }));

    // Organ: drawbars pulled out one after another.
    sets.push_back (frames ([] (double t)
    {
        static constexpr int bars[] { 1, 2, 3, 4, 6, 8, 10, 12 };
        Spectrum sp;
        for (int b = 0; b < 8; ++b)
            sp.s[(size_t) bars[b]] = std::clamp (t * 8.0 - b + 1.0, 0.0, 1.0) / (1.0 + 0.22 * b);
        return sp;
    }));

    // FM: sine phase-modulated by its 3rd harmonic (and a little of itself) with rising depth.
    sets.push_back (frames ([&] (double t)
    {
        return analyse (fft, [t] (double x)
        {
            return std::sin (2.0 * pi * x + 3.2 * t * std::sin (6.0 * pi * x) + 0.8 * t * std::sin (2.0 * pi * x));
        });
    }));

    // Fold: a sine folded back on itself.
    sets.push_back (frames ([&] (double t)
    {
        return analyse (fft, [t] (double x) { return std::sin ((1.0 + 7.0 * t) * (pi / 2.0) * std::sin (2.0 * pi * x + 0.25 * t)); });
    }));

    // Chime: a fundamental with sparse, rising upper partials (octaves and fifths, so chords stay clean).
    sets.push_back (frames ([] (double t)
    {
        static constexpr int partials[] { 4, 8, 12, 16, 24, 32 };
        Spectrum sp;
        sp.s[1] = 1.0;
        for (int i = 0; i < 6; ++i)
            sp.s[(size_t) partials[i]] = 0.75 * bump (i, t * 5.0, 1.1) * (0.35 + t);
        scatterPhases (sp, 0.5);
        return sp;
    }));

    // Pick: a string excited at points from the middle towards the bridge.
    sets.push_back (frames ([] (double t)
    {
        const double point = 0.5 - 0.45 * t;
        return additive ([=] (int n) { return std::sin (n * pi * point) / std::pow ((double) n, 1.75 - 0.6 * t); });
    }));

    // Bow: rosin-bright saw with wooden body resonances.
    sets.push_back (frames ([] (double t)
    {
        auto sp = additive ([t] (int n)
        {
            const double hz = 196.0 * n;
            const double body = 0.35 + 0.9 * bump (hz, 480, 160) + 0.7 * bump (hz, 1150, 300) + (0.2 + 0.9 * t) * bump (hz, 2900, 700);
            return body / std::pow ((double) n, 1.15 - 0.35 * t);
        });
        scatterPhases (sp, 0.12);
        return sp;
    }));

    // Digital: a sine through fewer and fewer steps.
    sets.push_back (frames ([&] (double t)
    {
        const double steps = std::round (32.0 * std::pow (0.1, t)) + 1.0;
        return analyse (fft, [=] (double x)
        {
            const double held = std::floor (x * steps * 2.0) / (steps * 2.0);
            const double v = std::sin (2.0 * pi * held) + 0.5 * t * std::sin (6.0 * pi * held);
            return std::round (v * steps) / steps;
        });
    }));

    tables.clear();
    int total = 0;
    for (auto& set : sets)
    {
        tables.push_back ({ total, (int) set.size() });
        total += (int) set.size();
    }

    data.assign ((size_t) total * numLevels * (tableSize + 1), 0.0f);
    std::vector<float> buf ((size_t) N * 2);

    int frame = 0;
    for (auto& set : sets)
        for (auto& sp : set)
        {
            double normGain = 1.0;
            for (int level = 0; level < numLevels; ++level)
            {
                const int harmonics = std::min (maxHarmonics >> level, H - 1);
                std::fill (buf.begin(), buf.end(), 0.0f);
                for (int n = 1; n <= harmonics; ++n)
                {
                    const auto re = (float) (sp.c[(size_t) n] * 0.5 * N), im = (float) (-sp.s[(size_t) n] * 0.5 * N);
                    buf[(size_t) n * 2] = re;
                    buf[(size_t) n * 2 + 1] = im;
                    buf[(size_t) (N - n) * 2] = re;
                    buf[(size_t) (N - n) * 2 + 1] = -im;
                }
                fft.performRealOnlyInverseTransform (buf.data());

                // Normalise every level by the full-bandwidth peak so loudness stays constant across the keyboard.
                if (level == 0)
                {
                    double peak = 0.0;
                    for (int i = 0; i < N; ++i)
                        peak = std::max (peak, (double) std::abs (buf[(size_t) i]));
                    normGain = peak > 0.0 ? 1.0 / peak : 1.0;
                }

                auto* dst = data.data() + ((size_t) frame * numLevels + (size_t) level) * (tableSize + 1);
                for (int i = 0; i < N; ++i)
                    dst[i] = (float) (buf[(size_t) i] * normGain);
                dst[tableSize] = dst[0]; // guard sample for interpolation
            }
            ++frame;
        }
}

int WavetableBank::levelForIncrement (double increment) noexcept
{
    if (increment <= 0.0)
        return 0;

    const double maxAllowed = 0.5 / increment; // highest harmonic that stays below Nyquist
    if (maxAllowed >= maxHarmonics)
        return 0;

    const int level = (int) std::ceil (std::log2 (maxHarmonics / maxAllowed));
    return std::clamp (level, 0, numLevels - 1);
}

float WavetableBank::lookup (int tableIndex, float position, int level, double phase) const noexcept
{
    const auto& tab = tables[(size_t) tableIndex];
    const float framePos = std::clamp (position, 0.0f, 1.0f) * (float) (tab.frames - 1);
    const int f0 = (int) framePos;
    const int f1 = std::min (f0 + 1, tab.frames - 1);
    const float frameFrac = framePos - (float) f0;

    const double idx = phase * tableSize;
    const int i0 = std::min ((int) idx, tableSize - 1);
    const float t = (float) (idx - i0);

    const float* a = cycle (tab.firstFrame + f0, level);
    const float* b = cycle (tab.firstFrame + f1, level);

    const float va = a[i0] + t * (a[i0 + 1] - a[i0]);
    const float vb = b[i0] + t * (b[i0 + 1] - b[i0]);
    return va + frameFrac * (vb - va);
}
} // namespace ooz3
