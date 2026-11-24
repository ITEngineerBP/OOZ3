// Factory presets, part two: sounds built on the wavetable set, FM and mono/legato glide.
// Small helpers keep each patch to a few readable lines. Output levels live in FactoryLevels.h.

#include "../Parameters.h"
#include "PresetManager.h"

namespace ooz3
{
namespace
{
    using namespace ids;
    using V = std::vector<PresetValue>;
    using W = Wavetable;
    using S = ModSource;
    using D = ModDest;

    // Filter types.
    constexpr int LP12 = 0, LP24 = 1, HP12 = 2, BP12 = 4, NOTCH = 5, LAD12 = 6, LAD24 = 7;
    // Sync divisions.
    constexpr int r1_1 = 0, r1_2 = 1, r1_4 = 2, r1_8 = 3, r1_16 = 4, r1_32 = 5, r1_8T = 8, r1_16T = 9, r1_4D = 11, r1_8D = 12;

    /** Osc A: table, position, octave, unison voices, detune, level. */
    V A (W t, float pos, int oct = 0, int uni = 1, float det = 0.2f, float level = 0.75f)
    {
        return { { oscTable, (float) t }, { oscPos, pos }, { oscOct, (float) oct }, { uniVoices, (float) uni },
                 { uniDetune, det }, { oscLevel, level } };
    }

    /** Osc B: table, position, octave, level, semitones, cents, unison voices. */
    V B (W t, float pos, int oct, float level, int semi = 0, float fine = 0.0f, int uni = 1)
    {
        return { { oscBOn, 1 }, { oscBTable, (float) t }, { oscBPos, pos }, { oscBOct, (float) oct }, { oscBLevel, level },
                 { oscBSemi, (float) semi }, { oscBFine, fine }, { oscBUni, (float) uni } };
    }

    /** Osc B as a silent sine FM operator. */
    V FM (float depth, int oct, int semi = 0, float fine = 0.0f)
    {
        return { { oscFm, depth }, { oscBTable, 0 }, { oscBPos, 0 }, { oscBOct, (float) oct }, { oscBSemi, (float) semi }, { oscBFine, fine } };
    }

    V F (int type, float cutoff, float res = 0.1f, float env = 0.0f, float drive = 0.0f, float key = 0.0f)
    {
        return { { fltType, (float) type }, { fltCutoff, cutoff }, { fltRes, res }, { fltEnvAmt, env }, { fltDrive, drive }, { fltKeyTrk, key } };
    }

    V noFilter() { return { { fltOn, 0 } }; }
    V FE (float a, float d, float s, float r = 0.3f) { return { { fenvA, a }, { fenvD, d }, { fenvS, s }, { fenvR, r } }; }
    V E (float a, float d, float s, float r) { return { { ampA, a }, { ampD, d }, { ampS, s }, { ampR, r } }; }
    V E3 (float d, float a = 0.001f, float s = 0.0f) { return { { env3A, a }, { env3D, d }, { env3S, s }, { env3R, d } }; }
    V M (size_t slot, S s, D d, float amount) { return { { modSrc[slot], (float) s }, { modDst[slot], (float) d }, { modAmt[slot], amount } }; }
    V L (size_t i, LfoShape s, float rate) { return { { lfoShape[i], (float) s }, { lfoRate[i], rate }, { lfoRetrig[i], 0 } }; }
    V LS (size_t i, LfoShape s, int div) { return { { lfoShape[i], (float) s }, { lfoSync[i], 1 }, { lfoSyncRate[i], (float) div } }; }
    V sub (float level, int oct = -1) { return { { subLevel, level }, { subOct, (float) oct } }; }
    V noise (float level) { return { { noiseLevel, level } }; }
    V width (float w) { return { { uniWidth, w } }; }

    V Rev (float mix, float size = 0.6f, float damp = 0.5f) { return { { revOn, 1 }, { revMix, mix }, { revSize, size }, { revDamp, damp } }; }
    V Cho (float mix, float depth = 0.4f, float rate = 0.6f) { return { { chorOn, 1 }, { chorMix, mix }, { chorDepth, depth }, { chorRate, rate } }; }
    V Dly (int time, float fb, float mix) { return { { dlyOn, 1 }, { dlyTime, (float) time }, { dlyFb, fb }, { dlyMix, mix } }; }
    V Dist (DistType t, float drive, float mix) { return { { distOn, 1 }, { distType, (float) t }, { distDrive, drive }, { distMix, mix } }; }
    V Arp (ArpMode m, int rate, int oct, float gate) { return { { arpOn, 1 }, { arpMode, (float) m }, { arpRate, (float) rate }, { arpOct, (float) oct }, { arpGate, gate } }; }
    V legato (float seconds) { return { { polyMode, (float) PolyMode::Legato }, { glideTime, seconds } }; }
    V mono (float seconds) { return { { polyMode, (float) PolyMode::Mono }, { glideTime, seconds } }; }

    /** Vibrato on both oscillators (LFO 1, mod slots 1-2); fades in with Env 3 left to the patch. */
    V Vib (float rate, float amount)
    {
        auto v = L (0, LfoShape::Sine, rate);
        for (auto& part : { M (0, S::Lfo1, D::PitchA, amount), M (1, S::Lfo1, D::PitchB, amount) })
            v.insert (v.end(), part.begin(), part.end());
        return v;
    }

    /** A library one-shot: root key and amp release. */
    V Smp (int root, float release, float level = 0.85f)
    {
        return { { oscOn, 0 }, { smpOn, 1 }, { smpLevel, level }, { smpRoot, (float) root }, { fltOn, 0 },
                 { ampA, 0.001f }, { ampD, 8.0f }, { ampS, 1.0f }, { ampR, release } };
    }
}

void addModernPresets (std::vector<Preset>& list)
{
    auto add = [&list] (const char* name, const char* category, std::initializer_list<V> parts, const char* sample = "")
    {
        Preset p;
        p.name = name;
        p.category = category;
        p.sample = sample;
        for (auto& part : parts)
            p.values.insert (p.values.end(), part.begin(), part.end());
        list.push_back (std::move (p));
    };

    const auto Soft = DistType::Soft, Hard = DistType::Hard, Fold = DistType::Fold;
    const auto Sine = LfoShape::Sine, Tri = LfoShape::Triangle, SH = LfoShape::SampleHold;

    // ---- Synth -------------------------------------------------------------------------------
    add ("Prism Chords", "Synth", { A (W::Basic, 0.667f, 0, 9, 0.35f), B (W::Pulse, 0.2f, 1, 0.3f, 0, 0, 3), F (LP24, 3500, 0.15f, 0.2f), FE (0.005f, 0.4f, 0.4f),
        E (0.01f, 0.4f, 0.9f, 0.35f), LS (0, Sine, r1_8), M (0, S::Lfo1, D::Cutoff, 0.12f), Rev (0.2f) });
    add ("Pulse Reverie", "Synth", { A (W::Pulse, 0.3f, 0, 3, 0.12f), F (LP24, 4500, 0.1f), E (0.02f, 0.5f, 0.85f, 0.5f), L (0, Tri, 0.35f),
        M (0, S::Lfo1, D::PositionA, 0.25f), Cho (0.4f), Rev (0.2f) });
    add ("Binary Stab", "Synth", { A (W::Digital, 0.6f, 0, 3, 0.15f), B (W::FM, 0.4f, 0, 0.4f, 7), F (LP24, 2500, 0.2f, 0.35f), FE (0.001f, 0.2f, 0.1f),
        E (0.001f, 0.35f, 0.0f, 0.2f), Dly (r1_8D, 0.3f, 0.15f), Rev (0.2f) });
    add ("Porcelain Poly", "Synth", { A (W::Chime, 0.3f, 0, 4, 0.12f), B (W::Basic, 0.33f, 0, 0.4f), F (LP12, 5000), E (0.005f, 0.8f, 0.5f, 0.6f), Cho (0.35f), Rev (0.25f) });
    add ("Voltage Bloom", "Synth", { A (W::Sync, 0.15f, 0, 8, 0.4f), B (W::Basic, 0.667f, 1, 0.35f, 0, 0, 5), F (LP12, 9000), E (0.002f, 0.3f, 0.85f, 0.2f),
        Dist (Soft, 0.25f, 0.5f), Rev (0.15f) });
    add ("Sepia Poly", "Synth", { A (W::Fold, 0.15f, 0, 2, 0.1f), noise (0.03f), F (LP12, 1500, 0.1f, 0.2f), FE (0.005f, 0.5f, 0.3f), E (0.005f, 0.8f, 0.5f, 0.4f),
        L (0, Sine, 0.5f), M (0, S::Lfo1, D::PitchA, 0.004f), Cho (0.4f), Rev (0.2f) });

    // ---- Lead --------------------------------------------------------------------------------
    add ("Razor Sync", "Lead", { A (W::Sync, 0.2f, 0, 2, 0.1f), F (LP24, 8000, 0.15f), E (0.004f, 0.3f, 0.95f, 0.2f), E3 (0.5f), M (2, S::Env3, D::PositionA, 0.5f),
        Vib (5.5f, 0.003f), Dly (r1_8D, 0.3f, 0.18f), Rev (0.15f), legato (0.07f) });
    add ("Pastel Glide", "Lead", { A (W::Basic, 0.33f, 0, 2, 0.06f), B (W::Chime, 0.2f, 1, 0.2f), F (LP12, 4000, 0.05f), E (0.006f, 0.5f, 0.8f, 0.3f), Vib (5.0f, 0.003f),
        Cho (0.3f), Dly (r1_8D, 0.35f, 0.2f), Rev (0.25f), legato (0.06f) });
    add ("Spoken Wire", "Lead", { A (W::Vocal, 0.1f), F (LP12, 6000), E (0.005f, 0.3f, 1.0f, 0.2f), L (1, Tri, 1.2f), M (2, S::Lfo2, D::PositionA, 0.5f),
        Vib (5.2f, 0.003f), Dist (Soft, 0.2f, 0.4f), Rev (0.15f), legato (0.09f) });
    add ("Photon FM", "Lead", { A (W::Basic, 0.0f, 0, 2, 0.08f), FM (0.35f, 1), F (LP24, 9000), E (0.004f, 0.3f, 1.0f, 0.2f), E3 (0.4f), M (2, S::Env3, D::OscFm, 0.35f),
        Vib (5.5f, 0.003f), Dly (r1_8D, 0.3f, 0.2f), legato (0.07f) });
    add ("West Coast Whine", "Lead", { A (W::Basic, 0.55f, 1), F (LP12, 3200, 0.1f), E (0.01f, 0.3f, 1.0f, 0.2f), Vib (5.0f, 0.004f), Rev (0.15f), legato (0.12f) });
    add ("Riot Square", "Lead", { A (W::Pulse, 0.15f, 0, 5, 0.3f), B (W::Basic, 1.0f, 1, 0.25f), F (LP24, 5500, 0.15f), E (0.004f, 0.3f, 1.0f, 0.2f),
        Dist (Hard, 0.3f, 0.4f), Rev (0.2f), legato (0.05f) });
    add ("Velvet Solo", "Lead", { A (W::Organ, 0.2f), F (LP12, 2800), E (0.015f, 0.3f, 0.95f, 0.25f), Vib (4.8f, 0.003f), Cho (0.25f), Rev (0.25f), legato (0.08f) });
    add ("Parallel Fifths", "Lead", { A (W::Basic, 0.667f, 0, 3, 0.15f), B (W::Basic, 0.667f, 0, 0.5f, 7, 0, 2), F (LP24, 4500, 0.1f, 0.2f), FE (0.005f, 0.4f, 0.4f),
        E (0.005f, 0.3f, 0.95f, 0.25f), Dly (r1_8D, 0.3f, 0.15f), Rev (0.15f), legato (0.06f) });

    // ---- Pluck -------------------------------------------------------------------------------
    add ("Crystal FM Pluck", "Pluck", { A (W::Basic, 0.0f), FM (0.1f, 1, 7), noFilter(), E (0.001f, 0.6f, 0.0f, 0.4f), E3 (0.25f), M (0, S::Env3, D::OscFm, 0.4f), Rev (0.25f) });
    add ("Vocal Fragment", "Pluck", { A (W::Vocal, 0.5f, 0, 2, 0.08f), F (LP12, 6000), E (0.002f, 0.35f, 0.0f, 0.25f), E3 (0.2f), M (0, S::Env3, D::PositionA, -0.4f),
        Dly (r1_8D, 0.3f, 0.15f), Rev (0.25f) });
    add ("Kyoto Koto", "Pluck", { A (W::Pick, 0.75f), F (LP24, 5000, 0.1f, 0.2f, 0, 0.4f), FE (0.001f, 0.3f, 0.0f), E (0.001f, 1.0f, 0.0f, 0.5f), E3 (0.05f), M (0, S::Env3, D::PitchA, 0.012f), Rev (0.25f) });
    add ("Noir Pluck", "Pluck", { A (W::Digital, 0.35f), B (W::Pick, 0.6f, 1, 0.3f), F (LP24, 2500, 0.15f, 0.3f), FE (0.001f, 0.15f, 0.0f), E (0.001f, 0.4f, 0.0f, 0.3f), Dly (r1_8T, 0.3f, 0.15f), Rev (0.3f) });

    // ---- Keys --------------------------------------------------------------------------------
    add ("Struck Tines", "Keys", { A (W::Basic, 0.0f, 0, 2, 0.03f), FM (0.08f, 3, 10, -31.0f), F (LP12, 7000), E (0.001f, 2.5f, 0.0f, 0.5f), E3 (0.25f), M (0, S::Env3, D::OscFm, 0.2f),
        M (1, S::Velocity, D::OscFm, 0.1f), Cho (0.35f), Rev (0.15f) });
    add ("Warm FM Electric", "Keys", { A (W::Basic, 0.0f), FM (0.25f, 0), F (LP12, 3500), E (0.002f, 2.2f, 0.1f, 0.5f), E3 (0.8f), M (0, S::Env3, D::OscFm, 0.15f), M (1, S::Velocity, D::OscFm, 0.15f),
        L (0, Sine, 4.5f), M (2, S::Lfo1, D::Pan, 0.3f), Cho (0.3f) });
    add ("Plucked Upright", "Keys", { A (W::Pick, 0.35f, 0, 2, 0.03f), B (W::Basic, 0.33f, 0, 0.3f), F (LP12, 1800, 0.05f, 0.35f, 0, 0.5f), FE (0.001f, 0.6f, 0.1f), E (0.001f, 2.8f, 0.0f, 0.4f),
        M (0, S::Velocity, D::Cutoff, 0.25f), Rev (0.2f) });

    // ---- Organ -------------------------------------------------------------------------------
    add ("Full Drawbars", "Organ", { A (W::Organ, 1.0f), noFilter(), E (0.004f, 0.1f, 1.0f, 0.06f), Cho (0.5f, 0.35f, 5.0f), Rev (0.12f) });
    add ("Mellow Drawbars", "Organ", { A (W::Organ, 0.3f), F (LP12, 4000), E (0.006f, 0.1f, 1.0f, 0.1f), Cho (0.45f, 0.3f, 1.0f), Rev (0.15f) });
    add ("Classic House Organ", "Organ", { A (W::Organ, 0.55f), B (W::Basic, 0.0f, -1, 0.4f), F (LP24, 2500, 0.1f, 0.25f), FE (0.001f, 0.15f, 0.2f), E (0.002f, 0.35f, 0.35f, 0.1f), Rev (0.12f) });
    add ("Amapiano Organ", "Organ", { A (W::Organ, 0.4f), E3 (0.03f), M (0, S::Env3, D::PitchA, 0.04f), F (LP12, 3000), E (0.002f, 0.5f, 0.4f, 0.15f), Cho (0.3f), Rev (0.2f) });
    add ("Chapel Pipes", "Organ", { A (W::Organ, 0.8f, 0, 3, 0.05f), B (W::Organ, 0.5f, 1, 0.3f), sub (0.4f), noFilter(), E (0.06f, 0.1f, 1.0f, 0.35f), Rev (0.45f, 0.95f) });
    add ("Percussive Drawbars", "Organ", { A (W::Organ, 0.25f), B (W::Basic, 0.0f, 1, 0.1f, 7), E3 (0.2f), M (0, S::Env3, D::LevelB, 0.5f), noFilter(), E (0.002f, 0.1f, 0.9f, 0.06f), Cho (0.4f, 0.3f, 4.8f) });
    add ("Garage Organ", "Organ", { A (W::Organ, 0.65f, 0, 2, 0.06f), F (LP24, 1800, 0.2f, 0.4f), FE (0.001f, 0.2f, 0.1f), E (0.001f, 0.3f, 0.1f, 0.12f), Dly (r1_8D, 0.25f, 0.12f) });
    add ("Parlor Reed", "Organ", { A (W::Pulse, 0.55f, 0, 2, 0.06f), F (LP12, 2800, 0.1f), E (0.05f, 0.2f, 0.95f, 0.15f), Rev (0.2f) });

    // ---- Pad ---------------------------------------------------------------------------------
    add ("Glacier", "Pad", { A (W::Chime, 0.2f, 0, 6, 0.15f), B (W::Choir, 0.6f, 0, 0.4f, 0, 5), F (LP12, 4500), E (1.5f, 1.0f, 1.0f, 3.5f), L (0, Tri, 0.07f), M (0, S::Lfo1, D::PositionA, 0.5f), Rev (0.45f, 0.9f) });
    add ("Analog Dusk", "Pad", { A (W::Pulse, 0.3f, 0, 5, 0.2f), B (W::Basic, 0.667f, -1, 0.35f), F (LP24, 1500, 0.15f, 0.2f), FE (1.5f, 2.0f, 0.5f, 2.0f), E (0.8f, 1.0f, 0.9f, 2.5f), L (0, Sine, 0.2f),
        M (0, S::Lfo1, D::PositionA, 0.2f), Cho (0.45f), Rev (0.3f) });
    add ("Nebula Drift", "Pad", { A (W::Fold, 0.1f, 0, 6, 0.2f), F (LP24, 2200, 0.1f), E (1.5f, 1.0f, 1.0f, 3.0f), L (0, Sine, 0.06f), M (0, S::Lfo1, D::PositionA, 0.15f), L (1, Tri, 0.13f), M (1, S::Lfo2, D::Pan, 0.3f), Rev (0.45f, 0.9f) });
    add ("Slow Jam Haze", "Pad", { A (W::Organ, 0.2f, 0, 4, 0.12f), B (W::Chime, 0.3f, 0, 0.25f), F (LP12, 2500), E (0.25f, 1.0f, 0.85f, 1.8f), Cho (0.5f), Rev (0.35f, 0.8f) });

    // ---- Choir -------------------------------------------------------------------------------
    add ("Seraph Choir", "Choir", { A (W::Choir, 0.0f, 0, 7, 0.18f), B (W::Choir, 0.1f, 1, 0.3f, 0, 0, 4), F (LP12, 6500), E (0.4f, 1.0f, 0.95f, 1.5f), Vib (4.8f, 0.0015f), Rev (0.4f, 0.85f) });
    add ("Velvet Oohs", "Choir", { A (W::Choir, 1.0f, 0, 6, 0.15f), F (LP12, 3500), E (0.3f, 1.0f, 0.95f, 1.0f), Vib (5.0f, 0.002f), Rev (0.35f, 0.8f) });
    add ("Open Aahs", "Choir", { A (W::Choir, 0.0f, 0, 6, 0.15f), F (LP12, 5500), E (0.2f, 1.0f, 0.95f, 0.9f), Vib (5.0f, 0.002f), Rev (0.35f, 0.8f) });
    add ("Monastery", "Choir", { A (W::Choir, 0.8f, -1, 6, 0.2f), B (W::Choir, 0.9f, -1, 0.4f, 7, 0, 3), F (LP24, 1600, 0.1f), E (0.6f, 1.0f, 1.0f, 2.0f), Rev (0.45f, 0.9f, 0.7f) });
    add ("Shifting Vowels", "Choir", { A (W::Choir, 0.5f, 0, 5, 0.15f), F (LP12, 6000), E (0.3f, 1.0f, 1.0f, 1.2f), L (0, Tri, 0.25f), M (0, S::Lfo1, D::PositionA, 0.5f), Rev (0.35f, 0.8f) });
    add ("Android Choir", "Choir", { A (W::Vocal, 0.2f, 0, 3, 0.06f), F (LP12, 7000), E (0.02f, 0.3f, 0.95f, 0.3f), LS (0, SH, r1_8), M (0, S::Lfo1, D::PositionA, 0.4f), Cho (0.4f), Rev (0.2f) });
    add ("Staccato Vox", "Choir", { A (W::Vocal, 0.0f, 0, 5, 0.18f), F (LP12, 6500), E (0.004f, 0.4f, 0.0f, 0.25f), Rev (0.3f) });
    add ("Exhaled Voices", "Choir", { A (W::Choir, 0.25f, 0, 5, 0.2f), noise (0.12f), F (BP12, 1800, 0.1f), E (0.6f, 1.0f, 0.95f, 1.8f), Rev (0.45f, 0.9f) });
    add ("Noir Choir", "Choir", { A (W::Choir, 0.7f, 0, 7, 0.25f), B (W::Choir, 0.8f, 1, 0.3f, 0, 0, 3), F (LP24, 2800, 0.1f), E (0.15f, 1.0f, 0.95f, 0.8f), Rev (0.4f, 0.8f, 0.6f) });
    add ("Chopped Vox", "Choir", { A (W::Vocal, 0.35f, 0, 2, 0.08f), F (LP12, 5000), E (0.005f, 0.3f, 0.5f, 0.12f), E3 (0.12f), M (2, S::Env3, D::PositionA, -0.35f), M (3, S::Env3, D::PitchA, -0.04f), Vib (6.0f, 0.004f),
        Dly (r1_8D, 0.35f, 0.2f), Rev (0.25f), legato (0.05f) });
    add ("Solitary Soprano", "Choir", { A (W::Choir, 0.05f, 1), F (LP12, 6500), E (0.1f, 0.4f, 0.95f, 0.5f), Vib (5.6f, 0.006f), Rev (0.4f, 0.85f), legato (0.1f) });
    add ("Gated Choir", "Choir", { A (W::Choir, 0.3f, 0, 5, 0.2f), F (LP12, 5500), E (0.05f, 0.5f, 1.0f, 0.5f), LS (0, LfoShape::Square, r1_8), M (0, S::Lfo1, D::Amp, 1.0f), Rev (0.3f) });

    // ---- Strings -----------------------------------------------------------------------------
    add ("Bowed Section", "Strings", { A (W::Bow, 0.4f, 0, 8, 0.22f), B (W::Bow, 0.2f, -1, 0.3f, 0, 0, 3), F (LP12, 6000), E (0.3f, 0.5f, 0.95f, 0.7f), Vib (5.0f, 0.002f), Rev (0.35f, 0.8f) });
    add ("Intimate Violin", "Strings", { A (W::Bow, 0.6f), F (LP12, 7000, 0.05f), E (0.1f, 0.3f, 0.95f, 0.3f), Vib (5.6f, 0.006f), Rev (0.3f), legato (0.07f) });
    add ("Intimate Cello", "Strings", { A (W::Bow, 0.2f, -1), F (LP12, 3500), E (0.14f, 0.3f, 0.95f, 0.4f), Vib (4.8f, 0.005f), Rev (0.3f), legato (0.1f) });
    add ("Sharp Spiccato", "Strings", { A (W::Bow, 0.5f, 0, 5, 0.18f), F (LP24, 4500, 0.05f, 0.15f), FE (0.001f, 0.12f, 0.0f), E (0.006f, 0.25f, 0.0f, 0.15f), Rev (0.3f) });
    add ("Glass Harmonics", "Strings", { A (W::Chime, 0.05f, 1, 3, 0.06f), noise (0.02f), F (HP12, 400), E (0.2f, 0.5f, 0.9f, 0.8f), Vib (5.0f, 0.003f), Rev (0.4f, 0.85f) });
    add ("Orchestral Strike", "Strings", { A (W::Bow, 0.7f, 0, 9, 0.3f), B (W::Bow, 0.5f, -1, 0.5f, 0, 0, 5), noise (0.08f), F (LP24, 5000, 0.05f, 0.2f), FE (0.001f, 0.3f, 0.1f), E (0.003f, 0.6f, 0.0f, 0.3f), Rev (0.35f, 0.8f) });

    // ---- Brass -------------------------------------------------------------------------------
    add ("Menace Horns", "Brass", { A (W::Basic, 0.667f, 0, 5, 0.15f), B (W::Basic, 0.667f, -1, 0.4f, 0, 0, 3), F (LP24, 900, 0.1f, 0.4f), FE (0.02f, 0.3f, 0.4f), E (0.015f, 0.4f, 0.85f, 0.25f), Dist (Soft, 0.2f, 0.4f), Rev (0.2f) });
    add ("Smoky Muted Trumpet", "Brass", { A (W::Pulse, 0.75f), F (BP12, 1800, 0.15f, 0.1f), FE (0.03f, 0.3f, 0.5f), E (0.02f, 0.3f, 0.9f, 0.15f), Vib (5.2f, 0.004f), Rev (0.2f), legato (0.04f) });
    add ("Alpine Horn", "Brass", { A (W::Organ, 0.4f, 0, 2, 0.05f), B (W::Basic, 0.667f, 0, 0.25f), F (LP12, 900, 0.05f, 0.2f), FE (0.08f, 0.5f, 0.6f), E (0.06f, 0.4f, 0.95f, 0.35f), Vib (4.6f, 0.002f), Rev (0.35f, 0.8f) });
    add ("Sliding Trombone", "Brass", { A (W::Basic, 0.667f, -1), F (LP24, 800, 0.1f, 0.35f), FE (0.04f, 0.4f, 0.5f), E (0.03f, 0.3f, 0.95f, 0.2f), Vib (4.8f, 0.002f), Rev (0.2f), legato (0.12f) });
    add ("Retro Poly Brass", "Brass", { A (W::Basic, 0.667f, 0, 4, 0.18f), B (W::Pulse, 0.2f, 0, 0.5f, 0, 8), F (LP24, 700, 0.15f, 0.5f), FE (0.06f, 0.6f, 0.35f), E (0.02f, 0.4f, 0.9f, 0.4f), Cho (0.4f), Rev (0.2f) });
    add ("Reed Saxophone", "Brass", { A (W::Pulse, 0.45f), noise (0.04f), F (LP24, 1500, 0.2f, 0.25f, 0.2f), FE (0.04f, 0.3f, 0.6f), E (0.03f, 0.3f, 0.95f, 0.2f), Vib (5.0f, 0.004f), Rev (0.25f), legato (0.05f) });
    add ("Titan Horns", "Brass", { A (W::Basic, 0.667f, -1, 6, 0.18f), B (W::Bow, 0.8f, -1, 0.5f, 7, 0, 3), F (LP24, 700, 0.15f, 0.35f, 0.3f), FE (0.1f, 0.8f, 0.5f), E (0.06f, 0.4f, 0.95f, 0.6f), Rev (0.35f, 0.85f) });
    add ("Sunset Horn Stab", "Brass", { A (W::Basic, 0.667f, 0, 4, 0.12f), B (W::Pulse, 0.5f, 1, 0.25f), F (LP24, 1200, 0.1f, 0.4f), FE (0.008f, 0.2f, 0.15f), E (0.006f, 0.3f, 0.2f, 0.15f), Rev (0.18f) });

    // ---- Winds -------------------------------------------------------------------------------
    add ("Recital Flute", "Winds", { A (W::Organ, 0.15f, 1), noise (0.06f), F (LP12, 4500), E (0.06f, 0.3f, 0.9f, 0.2f), Vib (5.0f, 0.003f), Rev (0.3f), legato (0.04f) });
    add ("Onyx Flute", "Winds", { A (W::Basic, 0.12f), noise (0.1f), F (LP12, 1800, 0.05f), E (0.07f, 0.3f, 0.9f, 0.25f), Vib (4.6f, 0.004f), Rev (0.35f, 0.8f), legato (0.06f) });
    add ("Bamboo Grove", "Winds", { A (W::Basic, 0.2f), noise (0.16f), F (BP12, 1400, 0.1f, 0.1f), FE (0.03f, 0.2f, 0.4f), E (0.04f, 0.4f, 0.85f, 0.2f), E3 (0.08f), M (2, S::Env3, D::PitchA, -0.03f), Vib (5.2f, 0.006f), Rev (0.35f), legato (0.07f) });
    add ("Andes Pipes", "Winds", { A (W::Organ, 0.1f), noise (0.12f), E3 (0.08f), M (2, S::Env3, D::NoiseLevel, 0.35f), F (LP12, 3000), E (0.02f, 0.5f, 0.6f, 0.25f), Vib (4.8f, 0.003f), Rev (0.35f) });
    add ("Walnut Clarinet", "Winds", { A (W::Basic, 0.85f), F (LP24, 1500, 0.05f, 0.1f), FE (0.05f, 0.3f, 0.6f), E (0.05f, 0.3f, 0.95f, 0.15f), Vib (4.8f, 0.002f), Rev (0.25f), legato (0.03f) });
    add ("Amber Oboe", "Winds", { A (W::Pulse, 0.65f), F (LP12, 3500, 0.15f), E (0.05f, 0.3f, 0.95f, 0.15f), Vib (5.2f, 0.004f), Rev (0.25f), legato (0.03f) });
    add ("Clay Ocarina", "Winds", { A (W::Basic, 0.02f, 1), noise (0.03f), F (LP12, 5000), E (0.03f, 0.3f, 0.95f, 0.15f), Vib (5.5f, 0.004f), Rev (0.3f), legato (0.05f) });
    add ("Noir Flute", "Winds", { A (W::Organ, 0.2f), noise (0.08f), F (LP12, 2500), E (0.03f, 0.5f, 0.7f, 0.3f), Vib (5.0f, 0.003f), Dly (r1_8T, 0.3f, 0.15f), Rev (0.4f, 0.85f) });
    add ("Airborne Whistle", "Winds", { A (W::Basic, 0.03f, 1, 4, 0.1f), noise (0.05f), F (LP12, 5000), E (0.4f, 0.5f, 0.95f, 1.2f), Vib (5.0f, 0.002f), Rev (0.45f, 0.9f) });
    add ("Riviera Accordion", "Winds", { A (W::Pulse, 0.5f, 0, 3, 0.15f), B (W::Pulse, 0.4f, 1, 0.25f), F (LP12, 4000), E (0.04f, 0.2f, 1.0f, 0.12f), Rev (0.15f) });

    // ---- Guitar ------------------------------------------------------------------------------
    add ("Nylon Concert", "Guitar", { A (W::Pick, 0.3f), F (LP24, 3000, 0.05f, 0.2f, 0, 0.4f), FE (0.001f, 0.4f, 0.1f), E (0.002f, 1.8f, 0.0f, 0.4f), M (0, S::Velocity, D::Cutoff, 0.2f), Rev (0.18f) });
    add ("Steel Concert", "Guitar", { A (W::Pick, 0.75f, 0, 2, 0.04f), F (LP24, 5500, 0.05f, 0.2f, 0, 0.4f), FE (0.001f, 0.5f, 0.1f), E (0.001f, 2.2f, 0.0f, 0.4f), M (0, S::Velocity, D::Cutoff, 0.2f), Rev (0.18f) });
    add ("Clean Pickup", "Guitar", { A (W::Pick, 0.55f), F (LP12, 3500, 0.15f, 0.15f, 0, 0.3f), FE (0.001f, 0.4f, 0.1f), E (0.002f, 2.0f, 0.1f, 0.3f), Cho (0.4f), Rev (0.2f) });
    add ("Chorus Heartbreak", "Guitar", { A (W::Pick, 0.6f, 0, 2, 0.08f), B (W::Pick, 0.4f, 1, 0.2f, 0, 4), F (LP12, 4500, 0.1f), E (0.002f, 2.2f, 0.1f, 0.6f), Cho (0.5f, 0.6f), Dly (r1_8D, 0.35f, 0.2f), Rev (0.35f, 0.8f) });
    add ("Palm Mute Chug", "Guitar", { A (W::Pick, 0.5f), F (LP24, 900, 0.1f, 0.3f), FE (0.001f, 0.1f, 0.0f), E (0.001f, 0.22f, 0.0f, 0.1f), Rev (0.12f) });
    add ("Singing Overdrive", "Guitar", { A (W::Pick, 0.8f), F (LP24, 4000, 0.1f), E (0.003f, 3.0f, 0.6f, 0.25f), Vib (5.2f, 0.004f), Dist (Soft, 0.75f, 0.9f), Dly (r1_8D, 0.25f, 0.15f), Rev (0.2f), legato (0.06f) });
    add ("Stadium Power", "Guitar", { A (W::Pick, 0.85f, -1, 2, 0.08f), B (W::Pick, 0.8f, -1, 0.6f, 7), F (LP24, 3500, 0.1f), E (0.002f, 3.0f, 0.4f, 0.2f), Dist (Hard, 0.6f, 0.8f), Rev (0.12f) });
    add ("Bedroom Tape Guitar", "Guitar", { A (W::Pick, 0.35f), noise (0.02f), F (LP12, 1500, 0.1f), E (0.002f, 1.6f, 0.0f, 0.4f), L (0, Sine, 0.6f), M (0, S::Lfo1, D::PitchA, 0.004f), Cho (0.35f), Rev (0.25f) });
    add ("Empty Room Guitar", "Guitar", { A (W::Pick, 0.45f, 0, 2, 0.05f), F (LP12, 2500, 0.05f), E (0.003f, 2.0f, 0.1f, 0.7f), Dly (r1_4D, 0.4f, 0.22f), Rev (0.4f, 0.9f) });
    add ("Twelve String", "Guitar", { A (W::Pick, 0.7f, 0, 2, 0.1f), B (W::Pick, 0.75f, 1, 0.45f, 0, 6, 2), F (LP24, 6000, 0.05f, 0.15f), FE (0.001f, 0.5f, 0.1f), E (0.001f, 2.0f, 0.0f, 0.4f), Rev (0.2f) });
    add ("Wah Groove", "Guitar", { A (W::Pick, 0.7f), F (BP12, 900, 0.45f, 0.3f), FE (0.05f, 0.25f, 0.1f), E (0.002f, 0.8f, 0.2f, 0.15f), Dist (Soft, 0.2f, 0.5f), Rev (0.12f) });
    add ("Resonant Sitar", "Guitar", { A (W::Pick, 0.95f), B (W::Sync, 0.5f, 0, 0.15f), F (LP12, 5000, 0.2f), E (0.001f, 1.5f, 0.0f, 0.5f), E3 (0.1f), M (0, S::Env3, D::PitchA, 0.015f), Rev (0.25f) });

    // ---- Bells -------------------------------------------------------------------------------
    add ("Electric FM Bell", "Bells", { A (W::Basic, 0.0f), FM (0.15f, 1, 6, 0), noFilter(), E (0.001f, 2.5f, 0.0f, 1.5f), E3 (1.2f), M (0, S::Env3, D::OscFm, 0.35f), Rev (0.3f) });
    add ("Tubular Bells", "Bells", { A (W::Basic, 0.0f), FM (0.15f, 1, 10, 20), noFilter(), E (0.001f, 4.0f, 0.0f, 2.5f), E3 (2.0f), M (0, S::Env3, D::OscFm, 0.4f), Rev (0.4f, 0.85f) });
    add ("Frostbite Bell", "Bells", { A (W::Chime, 0.7f, 1, 2, 0.05f), F (HP12, 300), E (0.001f, 1.2f, 0.0f, 0.9f), E3 (0.4f), M (0, S::Env3, D::PositionA, 0.3f), Dly (r1_8D, 0.35f, 0.2f), Rev (0.35f, 0.85f) });
    add ("Pastel Bell", "Bells", { A (W::Basic, 0.05f, 1), FM (0.1f, 2), F (LP12, 5500), E (0.001f, 1.0f, 0.0f, 0.6f), E3 (0.2f), M (0, S::Env3, D::OscFm, 0.25f), Cho (0.3f), Dly (r1_8D, 0.3f, 0.18f), Rev (0.25f) });
    add ("Warped Toy Bell", "Bells", { A (W::Chime, 0.25f, 1), B (W::Basic, 0.0f, 1, 0.45f, 0, 22), F (LP12, 5000), E (0.001f, 1.0f, 0.0f, 0.6f), L (0, Sine, 0.7f), M (0, S::Lfo1, D::PitchA, 0.004f), Rev (0.25f) });
    add ("Bronze Gamelan", "Bells", { A (W::Basic, 0.0f), FM (0.2f, 1, 3, 35), noFilter(), E (0.001f, 1.5f, 0.0f, 1.0f), E3 (0.5f), M (0, S::Env3, D::OscFm, 0.45f), Rev (0.3f) });

    // ---- Bass --------------------------------------------------------------------------------
    add ("Machine Growl", "Bass", { A (W::Basic, 0.0f, -1), FM (0.35f, 0), sub (0.3f, 0), F (LP24, 3500, 0.1f), E (0.003f, 0.3f, 1.0f, 0.12f), LS (0, Sine, r1_8), M (0, S::Lfo1, D::OscFm, 0.25f), Dist (Soft, 0.3f, 0.5f), mono (0.05f) });
    add ("Cyber Vowel", "Bass", { A (W::Vocal, 0.3f, -1, 2, 0.1f), sub (0.5f, 0), F (LP24, 4500, 0.2f), E (0.003f, 0.3f, 1.0f, 0.12f), LS (0, Tri, r1_4), M (0, S::Lfo1, D::PositionA, 0.5f), Dist (Hard, 0.35f, 0.5f), mono (0.06f), width (0.4f) });
    add ("Rubber Mallet Bass", "Bass", { A (W::Basic, 0.0f, -1), FM (0.15f, 1), noFilter(), E (0.001f, 0.35f, 0.0f, 0.15f), E3 (0.08f), M (0, S::Env3, D::OscFm, 0.45f), mono (0.02f) });
    add ("Thumb Slap", "Bass", { A (W::Pick, 0.8f, -1), sub (0.3f, 0), F (LP24, 1500, 0.2f, 0.4f), FE (0.001f, 0.15f, 0.1f), E (0.001f, 0.8f, 0.3f, 0.1f), mono (0.02f) });
    add ("Night Drive Bass", "Bass", { A (W::Basic, 0.667f, -1, 2, 0.1f), B (W::Pulse, 0.1f, -1, 0.5f, 0, -6), F (LP24, 600, 0.2f, 0.4f), FE (0.001f, 0.2f, 0.2f), E (0.002f, 0.3f, 0.8f, 0.1f), mono (0.02f) });
    add ("Concrete Groove", "Bass", { A (W::Fold, 0.15f, -1), sub (0.4f, 0), F (LP24, 700, 0.25f, 0.35f), FE (0.001f, 0.12f, 0.0f), E (0.001f, 0.22f, 0.2f, 0.08f), Dist (Soft, 0.2f, 0.5f), mono (0.03f) });
    add ("Gliding Sub", "Bass", { A (W::Basic, 0.08f, -1), F (LP12, 700), E (0.005f, 0.3f, 1.0f, 0.15f), Dist (Soft, 0.2f, 0.4f), legato (0.12f) });

    // ---- 808 ---------------------------------------------------------------------------------
    add ("Long Slide 808", "808", { A (W::Basic, 0.02f, -3, 1, 0, 0.9f), noFilter(), E (0.002f, 3.0f, 0.7f, 0.25f), E3 (0.08f), M (0, S::Env3, D::PitchA, 0.3f), Dist (Soft, 0.4f, 0.7f), legato (0.15f) });
    add ("Impact 808", "808", { A (W::Basic, 0.0f, -3, 1, 0, 0.9f), noFilter(), E (0.001f, 1.2f, 0.3f, 0.2f), E3 (0.05f), M (0, S::Env3, D::PitchA, 0.75f), Dist (Soft, 0.3f, 0.6f), legato (0.08f) });
    add ("Saturated 808", "808", { A (W::Basic, 0.1f, -3, 1, 0, 0.9f), F (LP24, 3000), E (0.001f, 2.5f, 0.7f, 0.25f), E3 (0.07f), M (0, S::Env3, D::PitchA, 0.35f), Dist (Hard, 0.75f, 0.8f), legato (0.1f) });
    add ("Wavefold 808", "808", { A (W::Fold, 0.05f, -3, 1, 0, 0.9f), F (LP24, 2500), E (0.001f, 2.2f, 0.6f, 0.25f), E3 (0.25f), M (0, S::Env3, D::PositionA, 0.25f), M (1, S::Env3, D::PitchA, 0.15f), Dist (Soft, 0.25f, 0.5f), legato (0.1f) });
    add ("Low Growl 808", "808", { A (W::Basic, 0.0f, -3, 1, 0, 0.9f), FM (0.25f, -2), F (LP24, 2200), E (0.001f, 2.5f, 0.7f, 0.25f), E3 (0.1f), M (0, S::Env3, D::PitchA, 0.25f), M (1, S::Env3, D::OscFm, 0.2f), Dist (Soft, 0.35f, 0.6f), legato (0.1f) });
    add ("Tight Knock 808", "808", { A (W::Basic, 0.0f, -3, 1, 0, 0.9f), noise (0.04f), F (LP12, 2500), E (0.001f, 0.6f, 0.0f, 0.2f), E3 (0.06f), M (0, S::Env3, D::PitchA, 0.6f), Dist (Soft, 0.35f, 0.6f), legato (0.06f) });
    add ("Concrete Slide 808", "808", { A (W::Basic, 0.04f, -3, 1, 0, 0.9f), F (LP24, 5000), E (0.001f, 2.5f, 0.8f, 0.2f), E3 (0.05f), M (0, S::Env3, D::PitchA, 0.5f), Dist (Hard, 0.45f, 0.55f), legato (0.12f) });
    add ("Pocket Speaker 808", "808", { A (W::Basic, 0.0f, -3, 1, 0, 0.9f), B (W::Fold, 0.25f, -2, 0.3f), noFilter(), E (0.001f, 2.0f, 0.6f, 0.2f), E3 (0.06f), M (0, S::Env3, D::PitchA, 0.3f), Dist (Soft, 0.5f, 0.7f), mono (0.0f) });
    add ("Kerosene 808", "808", { Smp (57, 0.25f), legato (0.08f) }, "factory:808s/Kerosene (A).wav");
    add ("Mindbender 808", "808", { Smp (65, 0.25f), legato (0.08f) }, "factory:808s/Mindbender (F).wav");

    // ---- Arp ---------------------------------------------------------------------------------
    add ("Glass Staircase", "Arp", { Arp (ArpMode::Up, r1_16, 2, 0.5f), A (W::Chime, 0.4f, 0, 2, 0.06f), F (LP12, 6000), E (0.001f, 0.4f, 0.0f, 0.35f), Dly (r1_8D, 0.4f, 0.25f), Rev (0.3f) });
    add ("FM Circuit", "Arp", { Arp (ArpMode::UpDown, r1_16, 2, 0.5f), A (W::Basic, 0.0f), FM (0.2f, 1), F (LP24, 7000), E (0.001f, 0.25f, 0.1f, 0.15f), E3 (0.12f), M (0, S::Env3, D::OscFm, 0.3f), Dly (r1_8D, 0.35f, 0.2f) });
    add ("Vox Sequence", "Arp", { Arp (ArpMode::Up, r1_8, 2, 0.6f), A (W::Vocal, 0.4f, 0, 3, 0.1f), F (LP12, 6000), E (0.003f, 0.3f, 0.3f, 0.2f), LS (0, SH, r1_8), M (0, S::Lfo1, D::PositionA, 0.4f), Rev (0.3f) });
    add ("Noir Triplets", "Arp", { Arp (ArpMode::AsPlayed, r1_16T, 1, 0.5f), A (W::Pick, 0.6f), F (LP24, 3000, 0.1f, 0.25f), FE (0.001f, 0.12f, 0.0f), E (0.001f, 0.3f, 0.0f, 0.2f), Rev (0.35f, 0.8f) });
    add ("Acid Circuit", "Arp", { Arp (ArpMode::UpDown, r1_16, 2, 0.7f), A (W::Basic, 0.667f), F (LAD24, 500, 0.7f, 0.45f, 0.3f), FE (0.001f, 0.15f, 0.0f), E (0.002f, 0.2f, 0.7f, 0.08f), L (0, Sine, 0.12f), M (0, S::Lfo1, D::Cutoff, 0.2f), Dist (Soft, 0.2f, 0.4f) });
    add ("Koto Waterfall", "Arp", { Arp (ArpMode::Down, r1_16, 3, 0.6f), A (W::Pick, 0.75f), F (LP12, 5000), E (0.001f, 0.7f, 0.0f, 0.5f), Dly (r1_8D, 0.35f, 0.2f), Rev (0.35f, 0.8f) });

    // ---- FX ----------------------------------------------------------------------------------
    add ("White Noise Rise", "FX", { A (W::Basic, 0, 0, 1, 0, 0.0f), noise (0.9f), F (BP12, 800, 0.4f), E (1.5f, 1.0f, 1.0f, 0.4f), L (0, LfoShape::SawUp, 0.125f), { { lfoRetrig[0], 1 } }, M (0, S::Lfo1, D::Cutoff, 0.5f), Rev (0.4f, 0.9f) });
    add ("White Noise Fall", "FX", { A (W::Basic, 0, 0, 1, 0, 0.0f), noise (0.9f), F (LP24, 6000, 0.2f, 0.0f), E (0.005f, 4.0f, 0.0f, 1.0f), E3 (4.0f), M (0, S::Env3, D::Cutoff, 0.3f), Rev (0.45f, 0.9f) });
    add ("Emergency Siren", "FX", { A (W::Basic, 0.667f, 1, 2, 0.1f), F (LP24, 5000, 0.1f), E (0.01f, 0.3f, 1.0f, 0.4f), L (0, Tri, 0.5f), M (0, S::Lfo1, D::PitchA, 0.3f), Dly (r1_8D, 0.4f, 0.2f), Rev (0.3f) });
    add ("Tape Stop", "FX", { A (W::Basic, 0.667f, 0, 4, 0.2f), F (LP24, 4000), E (0.005f, 0.1f, 1.0f, 0.1f), E3 (1.2f, 1.2f, 1.0f), M (0, S::Env3, D::PitchA, -1.0f), M (1, S::Env3, D::Cutoff, -0.4f), Rev (0.2f) });
    add ("Data Transmission", "FX", { A (W::Digital, 0.7f, 1), F (LP12, 6000), E (0.003f, 0.3f, 1.0f, 0.1f), L (0, SH, 12.0f), M (0, S::Lfo1, D::PitchA, 0.5f), L (1, SH, 7.0f), M (1, S::Lfo2, D::PositionA, 0.5f), Rev (0.2f) });
    add ("Otherworld Choir", "FX", { A (W::Vocal, 0.5f, -1, 5, 0.5f), FM (0.2f, 0, 5), F (NOTCH, 1200, 0.3f), E (1.0f, 1.0f, 1.0f, 2.5f), L (0, Sine, 0.15f), M (0, S::Lfo1, D::OscFm, 0.2f), Rev (0.5f, 0.95f) });
    add ("Scraped Steel", "FX", { A (W::Digital, 1.0f, 0, 6, 0.9f), FM (0.5f, 2, 5, 30), F (HP12, 800, 0.3f), E (0.02f, 1.5f, 0.0f, 1.0f), Rev (0.4f, 0.9f) });
    add ("Sub Drop", "FX", { A (W::Basic, 0.0f, -1, 1, 0, 0.9f), noFilter(), E (0.003f, 3.5f, 0.0f, 1.0f), E3 (3.0f), M (0, S::Env3, D::PitchA, 0.9f), Dist (Soft, 0.3f, 0.5f) });
    add ("Glitch Particles", "FX", { A (W::Digital, 0.9f), F (LP12, 8000), E (0.002f, 0.3f, 1.0f, 0.1f), LS (0, SH, r1_32), M (0, S::Lfo1, D::PitchA, 0.8f), LS (1, LfoShape::Square, r1_16), M (1, S::Lfo2, D::Amp, 0.9f), Dly (r1_16, 0.5f, 0.25f) });
    add ("Catacomb Air", "FX", { A (W::Choir, 0.8f, -2, 8, 0.6f), noise (0.1f), F (LP24, 900, 0.2f), E (3.0f, 1.0f, 1.0f, 4.0f), L (0, Sine, 0.07f), M (0, S::Lfo1, D::Cutoff, 0.25f), Rev (0.6f, 1.0f) });
    add ("Reverse Swell", "FX", { A (W::Bow, 0.6f, 0, 8, 0.3f), F (LP24, 500, 0.1f, 0.5f), FE (2.5f, 0.05f, 0.0f, 0.05f), E (2.5f, 0.05f, 0.0f, 0.05f), Rev (0.3f, 0.8f) });
    add ("Tension Riser", "FX", { Smp (60, 0.5f, 1.0f) }, "factory:FX/Tension Riser.wav");
    (void) r1_1; (void) r1_2; (void) LAD12; (void) Fold;
}
} // namespace ooz3
