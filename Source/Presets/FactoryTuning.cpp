// Keeps every factory preset in tune and ready to play: per-category limits on detune, vibrato, pitch
// scoops, chorus wobble and wash, then exact settings for the presets that need their own.

#include "../Parameters.h"
#include "PresetManager.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace ooz3
{
namespace
{
    using namespace ids;

    struct Rule
    {
        const char* category;
        float detune;       // unison detune (1 = +-50 cents)
        int maxVoices;
        bool soloIfTwo;     // two unison voices become one (else three)
        float vibrato;      // pitch LFO amount (1 = 24 semitones)
        float fine;         // Osc B offset, cents
        float chorusCents;  // peak chorus pitch swing
        float attack, release;
        float reverb, delay;
        float velCutoff;    // velocity -> cutoff
        float keyTrack;
    };

    constexpr Rule rules[] {
        { "Keys",    0.04f, 3, true,  0.0017f, 2, 8,  0.005f, 0.5f,  0.15f, 0.10f, 0.15f, 0.35f },
        { "Bells",   0.03f, 1, true,  0.0015f, 2, 5,  0.003f, 1.2f,  0.22f, 0.18f, 0.15f, 0.35f },
        { "Pluck",   0.06f, 5, true,  0.0f,    2, 7,  0.004f, 0.4f,  0.18f, 0.18f, 0.15f, 0.35f },
        { "Guitar",  0.05f, 3, true,  0.0025f, 3, 8,  0.005f, 0.4f,  0.18f, 0.18f, 0.15f, 0.35f },
        { "Organ",   0.03f, 3, true,  0.0f,    2, 14, 0.010f, 0.15f, 0.15f, 0.10f, 0.0f,  0.0f },
        { "Lead",    0.12f, 7, false, 0.0030f, 3, 8,  0.015f, 0.25f, 0.15f, 0.18f, 0.12f, 0.2f },
        { "Synth",   0.14f, 7, false, 0.0017f, 4, 11, 0.020f, 0.45f, 0.20f, 0.15f, 0.12f, 0.2f },
        { "Pad",     0.14f, 7, false, 0.0017f, 4, 11, 0.8f,   1.8f,  0.32f, 0.18f, 0.06f, 0.2f },
        { "Strings", 0.14f, 9, false, 0.0030f, 4, 11, 0.25f,  0.8f,  0.25f, 0.10f, 0.12f, 0.35f },
        { "Choir",   0.12f, 7, false, 0.0030f, 4, 9,  0.35f,  1.2f,  0.30f, 0.15f, 0.06f, 0.2f },
        { "Brass",   0.10f, 5, false, 0.0020f, 3, 9,  0.05f,  0.35f, 0.18f, 0.10f, 0.15f, 0.2f },
        { "Winds",   0.03f, 3, true,  0.0025f, 2, 6,  0.08f,  0.3f,  0.25f, 0.15f, 0.12f, 0.35f },
        { "Bass",    0.05f, 3, true,  0.0f,    3, 6,  0.006f, 0.15f, 0.10f, 0.08f, 0.0f,  0.0f },
        { "Arp",     0.10f, 3, true,  0.0017f, 2, 8,  0.005f, 0.4f,  0.20f, 0.20f, 0.12f, 0.2f },
    };

    struct Exact
    {
        const char* name;
        std::vector<PresetValue> values;
    };

    /** Deliberately wide, slow or interval-based presets, and fixes a rule can't express. */
    const std::vector<Exact>& exacts()
    {
        static const std::vector<Exact> list {
            // Wide by design, but tighter than before.
            { "Phantom Hoover", { { uniVoices, 7 }, { uniDetune, 0.28f } } },
            { "Radiant Supersaw", { { uniVoices, 7 }, { uniDetune, 0.20f } } },
            { "Skyline Stack", { { uniVoices, 7 }, { uniDetune, 0.20f } } },
            { "Prism Chords", { { uniDetune, 0.18f } } },
            { "Panorama Saws", { { uniVoices, 7 }, { uniDetune, 0.18f } } },
            { "Sidechain Bloom", { { uniVoices, 7 }, { uniDetune, 0.18f } } },
            { "Voltage Bloom", { { uniVoices, 7 }, { uniDetune, 0.16f }, { distMix, 0.3f } } },
            { "Mach Saw", { { uniVoices, 7 }, { uniDetune, 0.20f } } },
            { "Overdrive Saw", { { uniVoices, 7 }, { uniDetune, 0.18f } } },
            { "Redline Siren", { { uniDetune, 0.14f } } },
            { "Neon Rage Pluck", { { uniVoices, 5 }, { uniDetune, 0.14f }, { distMix, 0.25f } } },
            { "Skyline Pluck", { { uniVoices, 5 }, { uniDetune, 0.14f } } },
            { "Tectonic Reese", { { uniVoices, 3 }, { uniDetune, 0.15f }, { uniWidth, 0.3f } } },

            // Baked-in intervals: an octave keeps the weight and fits any chord.
            { "Binary Stab", { { oscBSemi, 0 }, { oscBOct, 1 } } },
            { "Marble Stab", { { oscBSemi, 0 }, { oscBOct, 1 } } },
            { "Monastery", { { oscBSemi, 0 }, { oscBOct, -2 }, { oscBLevel, 0.25f } } },
            { "Titan Horns", { { oscBSemi, 0 }, { oscBOct, -2 }, { oscBLevel, 0.3f } } },
            { "Kalimba Rain", { { oscBSemi, 0 } } },
            { "Crystal Digital Keys", { { oscBSemi, 0 } } },
            { "Parallel Fifths", { { oscBFine, 2 } } },
            { "Stadium Power", { { oscBFine, 2 } } },

            // Bells with partials that fought the key.
            { "Cold Trap Bell", { { oscBFine, 0 }, { oscBPos, 0.33f }, { oscBLevel, 0.18f } } },
            { "Glass Bell", { { uniVoices, 1 }, { oscBOct, 2 }, { oscBSemi, 0 }, { oscBFine, 0 }, { oscBLevel, 0.25f }, { chorOn, 0 } } },
            { "Crystal Rain", { { oscOct, 1 }, { oscBOct, 2 }, { oscBSemi, 0 }, { oscBFine, 0 }, { oscBLevel, 0.25f } } },
            { "Electric FM Bell", { { oscBOct, 2 }, { oscBSemi, 0 }, { oscBFine, 0 }, { oscFm, 0.10f } } },
            { "Tubular Bells", { { oscBOct, 1 }, { oscBSemi, 12 }, { oscBFine, 0 }, { oscFm, 0.10f } } },
            { "Bronze Gamelan", { { oscBOct, 1 }, { oscBSemi, 7 }, { oscBFine, 2 } } },
            { "Warped Toy Bell", { { oscBSemi, 0 }, { oscBOct, 2 }, { oscBFine, 0 } } },
            { "Clock Tower", { { oscBSemi, 0 }, { oscBOct, 2 }, { oscBFine, 0 } } },
            { "Drift Cowbell", { { oscBFine, 0 } } },
            { "Forged Metal", { { oscBSemi, 0 }, { oscBOct, 2 }, { oscBFine, 0 } } },
            { "Crystal FM Pluck", { { oscBFine, 2 } } },
            { "Glass Pluck", { { oscBFine, 0 } } },
            { "Tremolo Electric", { { oscBFine, 0 } } },
            { "Chorus Heartbreak", { { uniVoices, 1 }, { oscBFine, 0 }, { chorMix, 0.35f } } },

            // Slow by name.
            { "Vast Wash", { { ampA, 1.0f }, { ampR, 2.2f } } },
            { "Slow Procession", { { ampA, 0.4f }, { ampR, 1.2f } } },

            { "West Coast Whine", { { glideTime, 0.10f } } },
            { "Gliding Sub", { { glideTime, 0.10f } } },
            { "Sliding Trombone", { { glideTime, 0.10f } } },
        };
        return list;
    }

    struct Editor
    {
        Preset& p;

        float get (const char* id, float fallback) const
        {
            for (auto it = p.values.rbegin(); it != p.values.rend(); ++it)
                if (std::strcmp (it->id, id) == 0)
                    return it->value;
            return fallback;
        }

        void set (const char* id, float v)
        {
            p.values.erase (std::remove_if (p.values.begin(), p.values.end(),
                                            [id] (const PresetValue& x) { return std::strcmp (x.id, id) == 0; }),
                            p.values.end());
            p.values.push_back ({ id, v });
        }

        void cap (const char* id, float fallback, float limit)
        {
            if (get (id, fallback) > limit)
                set (id, limit);
        }

        void capMagnitude (const char* id, float limit)
        {
            const float v = get (id, 0.0f);
            if (std::abs (v) > limit)
                set (id, v < 0.0f ? -limit : limit);
        }

        ModSource source (size_t i) const { return (ModSource) (int) get (modSrc[i], 0.0f); }
        ModDest dest (size_t i) const { return (ModDest) (int) get (modDst[i], 0.0f); }

        bool routed (ModSource s, ModDest d) const
        {
            for (size_t i = 0; i < (size_t) numModSlots; ++i)
                if (source (i) == s && dest (i) == d)
                    return true;
            return false;
        }

        bool route (ModSource s, ModDest d, float amount)
        {
            for (size_t i = 0; i < (size_t) numModSlots; ++i)
                if (source (i) == ModSource::None || dest (i) == ModDest::None)
                {
                    set (modSrc[i], (float) s);
                    set (modDst[i], (float) d);
                    set (modAmt[i], amount);
                    return true;
                }
            return false;
        }
    };

    bool isPitch (ModDest d) { return d == ModDest::PitchA || d == ModDest::PitchB || d == ModDest::SamplePitch; }

    /** Odd counts keep one voice exactly on pitch. */
    float oddVoices (float count, const Rule& r)
    {
        int n = std::min ((int) count, r.maxVoices);
        if (n == 2)
            n = r.soloIfTwo ? 1 : 3;
        if (n > 1 && n % 2 == 0)
            --n;
        return (float) std::max (1, n);
    }

    void apply (Editor e, const Rule& r)
    {
        // Unison.
        e.set (uniVoices, oddVoices (e.get (uniVoices, 1), r));
        e.cap (uniDetune, 0.1f, r.detune);
        const float bVoices = oddVoices (e.get (oscBUni, 1), r);
        e.set (oscBUni, bVoices);
        if (bVoices > 1)
            e.set (oscBDetune, std::min (0.6f * r.detune, e.get (oscBDetune, 0.1f)));
        if (e.get (oscFm, 0.0f) <= 0.0f || e.get (oscBOn, 0.0f) > 0.5f)
            e.capMagnitude (oscBFine, r.fine);

        // Pitch modulation.
        for (size_t i = 0; i < (size_t) numModSlots; ++i)
        {
            if (! isPitch (e.dest (i)))
                continue;
            const auto s = e.source (i);
            if (s == ModSource::Lfo1 || s == ModSource::Lfo2)
            {
                const size_t l = s == ModSource::Lfo1 ? 0 : 1;
                if ((int) e.get (lfoShape[l], 0) <= (int) LfoShape::Triangle) // trills keep their steps
                {
                    e.capMagnitude (modAmt[i], r.vibrato);
                    e.set (lfoRetrig[l], 1); // start on pitch
                }
            }
            else if (s == ModSource::Random)
            {
                e.capMagnitude (modAmt[i], 0.001f);
            }
            else if ((s == ModSource::Env2 || s == ModSource::Env3) && std::strcmp (r.category, "Bass") != 0)
            {
                e.capMagnitude (modAmt[i], 0.003f);
            }
        }

        // Chorus: peak swing in cents = 108.8 * rate * depth.
        if (e.get (chorOn, 0) > 0.5f)
        {
            const float rate = e.get (chorRate, 0.4f);
            e.cap (chorDepth, 0.2f, r.chorusCents / (108.8f * rate));
            e.cap (chorMix, 0.3f, 0.45f);
        }

        // Shape and space.
        e.cap (ampA, 0.005f, r.attack);
        e.cap (ampR, 0.25f, r.release);
        if (e.get (revOn, 0) > 0.5f)
            e.cap (revMix, 0.18f, r.reverb);
        if (e.get (dlyOn, 0) > 0.5f)
            e.cap (dlyMix, 0.18f, r.delay);

        // Back-to-back notes land on pitch; overlapped notes slide.
        if (e.get (polyMode, 0) > 0.5f)
        {
            e.set (glideWhen, (float) GlideWhen::Overlap);
            e.cap (glideTime, 0.0f, 0.05f);
        }

        // The filter follows the keyboard, velocity and the mod wheel.
        const int type = (int) e.get (fltType, 1);
        const bool lowPass = type == (int) FilterType::LP12 || type == (int) FilterType::LP24 || type >= (int) FilterType::Ladder12;
        if (e.get (fltOn, 1) > 0.5f && lowPass)
        {
            const float track = e.get (fltRes, 0.15f) >= 0.5f && std::strcmp (r.category, "Bass") != 0 ? 1.0f : r.keyTrack;
            if (e.get (fltKeyTrk, 0) < track)
                e.set (fltKeyTrk, track);

            if (r.velCutoff > 0.0f && ! e.routed (ModSource::Velocity, ModDest::Cutoff)
                && e.route (ModSource::Velocity, ModDest::Cutoff, r.velCutoff))
                e.set (fltCutoff, std::max (20.0f, e.get (fltCutoff, 8000.0f) * std::exp2 (-8.0f * 0.787f * r.velCutoff))); // same at velocity 100

            if (! e.routed (ModSource::ModWheel, ModDest::Cutoff))
                e.route (ModSource::ModWheel, ModDest::Cutoff, 0.15f);
        }
    }
}

void tuneFactoryPresets (std::vector<Preset>& presets)
{
    for (auto& p : presets)
    {
        Editor e { p };
        for (auto& r : rules)
            if (p.category == r.category)
                apply (e, r);
        // Leads play chords, except the two built around the slide.
        if (p.category == "Lead" && p.name != "West Coast Whine" && p.name != "Velvet Solo")
        {
            e.set (polyMode, (float) PolyMode::Poly);
            e.set (glideTime, 0.0f);
        }
        for (auto& x : exacts())
            if (p.name == x.name)
                for (auto& v : x.values)
                    e.set (v.id, v.value);
        if (p.sample == "factory:808s/Kerosene (A).wav")
            e.set (smpFine, -36);
    }
}
} // namespace ooz3
