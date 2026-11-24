#pragma once

#include <array>
#include <juce_audio_processors/juce_audio_processors.h>

namespace ooz3
{
inline constexpr int numLfos = 2;
inline constexpr int numModSlots = 8;
inline constexpr int numLayers = 3; // Osc A, Osc B, Sample

namespace ids
{
    // Osc A (layer 1)
    inline constexpr const char* oscOn      = "oscOn";
    inline constexpr const char* oscPos     = "oscPos";
    inline constexpr const char* oscOct     = "oscOct";
    inline constexpr const char* oscSemi    = "oscSemi";
    inline constexpr const char* oscFine    = "oscFine";
    inline constexpr const char* oscLevel   = "oscLevel";

    inline constexpr const char* uniVoices  = "uniVoices";
    inline constexpr const char* uniDetune  = "uniDetune";
    inline constexpr const char* uniWidth   = "uniWidth";

    inline constexpr const char* oscTable   = "oscTable";
    inline constexpr const char* oscFm      = "oscFm";     // phase modulation of Osc A by Osc B

    // Osc B (layer 2)
    inline constexpr const char* oscBTable  = "oscBTable";
    inline constexpr const char* oscBOn     = "oscBOn";
    inline constexpr const char* oscBPos    = "oscBPos";
    inline constexpr const char* oscBOct    = "oscBOct";
    inline constexpr const char* oscBSemi   = "oscBSemi";
    inline constexpr const char* oscBFine   = "oscBFine";
    inline constexpr const char* oscBLevel  = "oscBLevel";
    inline constexpr const char* oscBUni    = "oscBUni";
    inline constexpr const char* oscBDetune = "oscBDetune";

    // Voicing
    inline constexpr const char* polyMode    = "polyMode";
    inline constexpr const char* glideTime   = "glideTime";
    inline constexpr const char* glideWhen   = "glideWhen";
    inline constexpr const char* bendRange   = "bendRange";

    // Sub + noise (part of Osc A's layer)
    inline constexpr const char* subLevel   = "subLevel";
    inline constexpr const char* subOct     = "subOct";
    inline constexpr const char* noiseLevel = "noiseLevel";

    // Sample oscillator (layer 3)
    inline constexpr const char* smpOn      = "smpOn";
    inline constexpr const char* smpLevel   = "smpLevel";
    inline constexpr const char* smpRoot    = "smpRoot";
    inline constexpr const char* smpTune    = "smpTune";
    inline constexpr const char* smpFine    = "smpFine";
    inline constexpr const char* smpStart   = "smpStart";
    inline constexpr const char* smpLoop    = "smpLoop";

    // Layer zones, indexed by layer (A, B, Sample)
    inline constexpr std::array<const char*, numLayers> layKeyLo { "layAKeyLo", "layBKeyLo", "laySKeyLo" };
    inline constexpr std::array<const char*, numLayers> layKeyHi { "layAKeyHi", "layBKeyHi", "laySKeyHi" };
    inline constexpr std::array<const char*, numLayers> layVelLo { "layAVelLo", "layBVelLo", "laySVelLo" };
    inline constexpr std::array<const char*, numLayers> layVelHi { "layAVelHi", "layBVelHi", "laySVelHi" };
    inline constexpr std::array<const char*, numLayers> layPan   { "layAPan",   "layBPan",   "laySPan" };

    // Filter
    inline constexpr const char* fltOn      = "fltOn";
    inline constexpr const char* fltType    = "fltType";
    inline constexpr const char* fltCutoff  = "fltCutoff";
    inline constexpr const char* fltRes     = "fltRes";
    inline constexpr const char* fltDrive   = "fltDrive";
    inline constexpr const char* fltEnvAmt  = "fltEnvAmt";
    inline constexpr const char* fltKeyTrk  = "fltKeyTrk";

    // Envelopes
    inline constexpr const char* ampA       = "ampA";
    inline constexpr const char* ampD       = "ampD";
    inline constexpr const char* ampS       = "ampS";
    inline constexpr const char* ampR       = "ampR";

    inline constexpr const char* fenvA      = "fenvA";
    inline constexpr const char* fenvD      = "fenvD";
    inline constexpr const char* fenvS      = "fenvS";
    inline constexpr const char* fenvR      = "fenvR";

    inline constexpr const char* env3A      = "env3A";
    inline constexpr const char* env3D      = "env3D";
    inline constexpr const char* env3S      = "env3S";
    inline constexpr const char* env3R      = "env3R";

    // LFOs, indexed by LFO
    inline constexpr std::array<const char*, numLfos> lfoShape    { "lfo1Shape", "lfo2Shape" };
    inline constexpr std::array<const char*, numLfos> lfoRate     { "lfo1Rate", "lfo2Rate" };
    inline constexpr std::array<const char*, numLfos> lfoSync     { "lfo1Sync", "lfo2Sync" };
    inline constexpr std::array<const char*, numLfos> lfoSyncRate { "lfo1SyncRate", "lfo2SyncRate" };
    inline constexpr std::array<const char*, numLfos> lfoRetrig   { "lfo1Retrig", "lfo2Retrig" };

    // Mod matrix, indexed by slot
    inline constexpr std::array<const char*, numModSlots> modSrc { "mod1Src", "mod2Src", "mod3Src", "mod4Src",
                                                                   "mod5Src", "mod6Src", "mod7Src", "mod8Src" };
    inline constexpr std::array<const char*, numModSlots> modDst { "mod1Dst", "mod2Dst", "mod3Dst", "mod4Dst",
                                                                   "mod5Dst", "mod6Dst", "mod7Dst", "mod8Dst" };
    inline constexpr std::array<const char*, numModSlots> modAmt { "mod1Amt", "mod2Amt", "mod3Amt", "mod4Amt",
                                                                   "mod5Amt", "mod6Amt", "mod7Amt", "mod8Amt" };

    // Arpeggiator
    inline constexpr const char* arpOn      = "arpOn";
    inline constexpr const char* arpMode    = "arpMode";
    inline constexpr const char* arpRate    = "arpRate";
    inline constexpr const char* arpOct     = "arpOct";
    inline constexpr const char* arpGate    = "arpGate";

    // Effects
    inline constexpr const char* distOn     = "distOn";
    inline constexpr const char* distType   = "distType";
    inline constexpr const char* distDrive  = "distDrive";
    inline constexpr const char* distMix    = "distMix";

    inline constexpr const char* chorOn     = "chorOn";
    inline constexpr const char* chorRate   = "chorRate";
    inline constexpr const char* chorDepth  = "chorDepth";
    inline constexpr const char* chorMix    = "chorMix";

    inline constexpr const char* dlyOn      = "dlyOn";
    inline constexpr const char* dlyTime    = "dlyTime";
    inline constexpr const char* dlyFb      = "dlyFb";
    inline constexpr const char* dlyPing    = "dlyPing";
    inline constexpr const char* dlyTone    = "dlyTone";
    inline constexpr const char* dlyMix     = "dlyMix";

    inline constexpr const char* revOn      = "revOn";
    inline constexpr const char* revSize    = "revSize";
    inline constexpr const char* revDamp    = "revDamp";
    inline constexpr const char* revWidth   = "revWidth";
    inline constexpr const char* revMix     = "revMix";

    inline constexpr const char* masterGain = "masterGain";
}

enum class Wavetable { Basic, Pulse, Sync, Vocal, Choir, Organ, FM, Fold, Chime, Pick, Bow, Digital };
inline const juce::StringArray wavetableNames { "Basic", "Pulse", "Sync", "Vocal", "Choir", "Organ",
                                                "FM", "Fold", "Chime", "Pick", "Bow", "Digital" };

enum class PolyMode { Poly, Mono, Legato };
/** Which notes slide: only overlapping ones, also notes that touch, or every note. */
enum class GlideWhen { Overlap, Touching, Always };
inline const juce::StringArray glideWhenNames { "Overlap", "Touching", "Always" };

inline const juce::StringArray polyModeNames { "Poly", "Mono", "Legato" };

enum class FilterType { LP12, LP24, HP12, HP24, BP12, Notch, Ladder12, Ladder24 };
inline const juce::StringArray filterTypeNames { "LP 12", "LP 24", "HP 12", "HP 24",
                                                 "BP 12", "Notch", "Ladder 12", "Ladder 24" };

enum class LfoShape { Sine, Triangle, SawUp, SawDown, Square, SampleHold };
inline const juce::StringArray lfoShapeNames { "Sine", "Triangle", "Saw Up", "Saw Down", "Square", "S&H" };

/** Note divisions shared by LFO sync, delay time and arp rate. */
inline const juce::StringArray syncRateNames { "1/1", "1/2", "1/4", "1/8", "1/16", "1/32",
                                               "1/2 T", "1/4 T", "1/8 T", "1/16 T",
                                               "1/2 D", "1/4 D", "1/8 D" };
/** Length of a sync division in quarter-note beats. */
double syncRateBeats (int index) noexcept;

enum class ModSource { None, Lfo1, Lfo2, Env2, Env3, Velocity, ModWheel, KeyTrack, Aftertouch, Random, count };
inline const juce::StringArray modSourceNames { "None", "LFO 1", "LFO 2", "Env 2", "Env 3", "Velocity",
                                                "Mod Wheel", "Key Track", "Aftertouch", "Random" };

enum class ModDest { None, PitchA, PositionA, LevelA, PitchB, PositionB, LevelB, Detune, SubLevel, NoiseLevel,
                     SamplePitch, SampleLevel, Cutoff, Resonance, Drive, Pan, Amp, Lfo1Rate, Lfo2Rate, OscFm, count };
inline const juce::StringArray modDestNames { "None", "Osc A Pitch", "Osc A Position", "Osc A Level",
                                              "Osc B Pitch", "Osc B Position", "Osc B Level", "Unison Detune",
                                              "Sub Level", "Noise Level", "Sample Pitch", "Sample Level",
                                              "Filter Cutoff", "Filter Resonance", "Filter Drive", "Pan", "Amp",
                                              "LFO 1 Rate", "LFO 2 Rate", "Osc A FM" };

enum class ArpMode { Up, Down, UpDown, Random, AsPlayed };
inline const juce::StringArray arpModeNames { "Up", "Down", "Up / Down", "Random", "As Played" };

enum class DistType { Soft, Hard, Fold };
inline const juce::StringArray distTypeNames { "Soft", "Hard", "Fold" };

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

/** Cached raw pointers to parameter values, safe to read from the audio thread. */
struct ParamRefs
{
    using P = std::atomic<float>*;
    explicit ParamRefs (juce::AudioProcessorValueTreeState& state);

    P oscTable, oscFm, oscBTable;
    P polyMode, glideTime, glideWhen, bendRange;
    P oscOn, oscPos, oscOct, oscSemi, oscFine, oscLevel;
    P uniVoices, uniDetune, uniWidth;
    P oscBOn, oscBPos, oscBOct, oscBSemi, oscBFine, oscBLevel, oscBUni, oscBDetune;
    P subLevel, subOct, noiseLevel;
    P smpOn, smpLevel, smpRoot, smpTune, smpFine, smpStart, smpLoop;
    std::array<P, numLayers> layKeyLo, layKeyHi, layVelLo, layVelHi, layPan;

    P fltOn, fltType, fltCutoff, fltRes, fltDrive, fltEnvAmt, fltKeyTrk;

    P ampA, ampD, ampS, ampR;
    P fenvA, fenvD, fenvS, fenvR;
    P env3A, env3D, env3S, env3R;

    std::array<P, numLfos> lfoShape, lfoRate, lfoSync, lfoSyncRate, lfoRetrig;
    std::array<P, numModSlots> modSrc, modDst, modAmt;

    P arpOn, arpMode, arpRate, arpOct, arpGate;

    P distOn, distType, distDrive, distMix;
    P chorOn, chorRate, chorDepth, chorMix;
    P dlyOn, dlyTime, dlyFb, dlyPing, dlyTone, dlyMix;
    P revOn, revSize, revDamp, revWidth, revMix;

    P masterGain;
};
} // namespace ooz3
