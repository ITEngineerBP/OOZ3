#include "Parameters.h"

namespace ooz3
{
using namespace juce;

double syncRateBeats (int index) noexcept
{
    static constexpr double beats[] { 4.0, 2.0, 1.0, 0.5, 0.25, 0.125,
                                      4.0 / 3.0, 2.0 / 3.0, 1.0 / 3.0, 1.0 / 6.0,
                                      3.0, 1.5, 0.75 };
    return beats[jlimit (0, (int) std::size (beats) - 1, index)];
}

namespace
{
    using Layout = AudioProcessorValueTreeState::ParameterLayout;

    void addFloat (Layout& layout, const char* id, const String& name, NormalisableRange<float> range, float def,
                   const String& label = {})
    {
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, range, def,
                                                           AudioParameterFloatAttributes().withLabel (label)));
    }

    void addInt (Layout& layout, const char* id, const String& name, int lo, int hi, int def)
    {
        layout.add (std::make_unique<AudioParameterInt> (ParameterID { id, 1 }, name, lo, hi, def));
    }

    void addBool (Layout& layout, const char* id, const String& name, bool def)
    {
        layout.add (std::make_unique<AudioParameterBool> (ParameterID { id, 1 }, name, def));
    }

    void addChoice (Layout& layout, const char* id, const String& name, const StringArray& choices, int def)
    {
        layout.add (std::make_unique<AudioParameterChoice> (ParameterID { id, 1 }, name, choices, def));
    }

    NormalisableRange<float> skewed (float lo, float hi, float centre)
    {
        NormalisableRange<float> r (lo, hi);
        r.setSkewForCentre (centre);
        return r;
    }

    NormalisableRange<float> timeRange() { return skewed (0.001f, 10.0f, 0.5f); }

    void addAdsr (Layout& layout, const char* a, const char* d, const char* s, const char* r, const String& prefix,
                  float da, float dd, float ds, float dr)
    {
        addFloat (layout, a, prefix + " Attack", timeRange(), da, "s");
        addFloat (layout, d, prefix + " Decay", timeRange(), dd, "s");
        addFloat (layout, s, prefix + " Sustain", { 0.0f, 1.0f }, ds);
        addFloat (layout, r, prefix + " Release", timeRange(), dr, "s");
    }
}

AudioProcessorValueTreeState::ParameterLayout createParameterLayout()
{
    Layout layout;

    // Osc A
    addBool (layout, ids::oscOn, "Osc A On", true);
    addFloat (layout, ids::oscPos, "Osc A Position", { 0.0f, 1.0f }, 0.0f);
    addInt (layout, ids::oscOct, "Osc A Octave", -3, 3, 0);
    addInt (layout, ids::oscSemi, "Osc A Semi", -12, 12, 0);
    addFloat (layout, ids::oscFine, "Osc A Fine", { -100.0f, 100.0f }, 0.0f, "ct");
    addFloat (layout, ids::oscLevel, "Osc A Level", { 0.0f, 1.0f }, 0.75f);
    addInt (layout, ids::uniVoices, "Osc A Unison", 1, 16, 1);
    addFloat (layout, ids::uniDetune, "Osc A Detune", { 0.0f, 1.0f }, 0.1f);
    addFloat (layout, ids::uniWidth, "Unison Width", { 0.0f, 1.0f }, 1.0f);

    addChoice (layout, ids::oscTable, "Osc A Wavetable", wavetableNames, 0);
    addFloat (layout, ids::oscFm, "Osc A FM from B", { 0.0f, 1.0f }, 0.0f);
    addChoice (layout, ids::oscBTable, "Osc B Wavetable", wavetableNames, 0);

    // Voicing
    addChoice (layout, ids::polyMode, "Voice Mode", polyModeNames, 0);
    addFloat (layout, ids::glideTime, "Glide Time", skewed (0.0f, 2.0f, 0.2f), 0.0f, "s");
    addChoice (layout, ids::glideWhen, "Glide When", glideWhenNames, 0);
    addInt (layout, ids::bendRange, "Pitch Bend Range", 1, 24, 2);

    // Osc B (off by default so older presets sound the same)
    addBool (layout, ids::oscBOn, "Osc B On", false);
    addFloat (layout, ids::oscBPos, "Osc B Position", { 0.0f, 1.0f }, 0.667f);
    addInt (layout, ids::oscBOct, "Osc B Octave", -3, 3, 0);
    addInt (layout, ids::oscBSemi, "Osc B Semi", -12, 12, 0);
    addFloat (layout, ids::oscBFine, "Osc B Fine", { -100.0f, 100.0f }, 0.0f, "ct");
    addFloat (layout, ids::oscBLevel, "Osc B Level", { 0.0f, 1.0f }, 0.75f);
    addInt (layout, ids::oscBUni, "Osc B Unison", 1, 16, 1);
    addFloat (layout, ids::oscBDetune, "Osc B Detune", { 0.0f, 1.0f }, 0.1f);

    // Sub + noise
    addFloat (layout, ids::subLevel, "Sub Level", { 0.0f, 1.0f }, 0.0f);
    addInt (layout, ids::subOct, "Sub Octave", -2, 0, -1);
    addFloat (layout, ids::noiseLevel, "Noise Level", { 0.0f, 1.0f }, 0.0f);

    // Sample oscillator
    addBool (layout, ids::smpOn, "Sample On", false);
    addFloat (layout, ids::smpLevel, "Sample Level", { 0.0f, 1.0f }, 0.75f);
    addInt (layout, ids::smpRoot, "Sample Root Key", 0, 127, 60);
    addInt (layout, ids::smpTune, "Sample Tune", -24, 24, 0);
    addFloat (layout, ids::smpFine, "Sample Fine", { -100.0f, 100.0f }, 0.0f, "ct");
    addFloat (layout, ids::smpStart, "Sample Start", { 0.0f, 0.95f }, 0.0f);
    addBool (layout, ids::smpLoop, "Sample Loop", false);

    // Layer zones
    static const char* layerNames[] { "Osc A", "Osc B", "Sample" };
    for (int i = 0; i < numLayers; ++i)
    {
        const String n (layerNames[i]);
        addInt (layout, ids::layKeyLo[(size_t) i], n + " Key Low", 0, 127, 0);
        addInt (layout, ids::layKeyHi[(size_t) i], n + " Key High", 0, 127, 127);
        addInt (layout, ids::layVelLo[(size_t) i], n + " Vel Low", 1, 127, 1);
        addInt (layout, ids::layVelHi[(size_t) i], n + " Vel High", 1, 127, 127);
        addFloat (layout, ids::layPan[(size_t) i], n + " Pan", { -1.0f, 1.0f }, 0.0f);
    }

    // Filter
    addBool (layout, ids::fltOn, "Filter On", true);
    addChoice (layout, ids::fltType, "Filter Type", filterTypeNames, 1);
    addFloat (layout, ids::fltCutoff, "Filter Cutoff", skewed (20.0f, 20000.0f, 1000.0f), 8000.0f, "Hz");
    addFloat (layout, ids::fltRes, "Filter Resonance", { 0.0f, 1.0f }, 0.15f);
    addFloat (layout, ids::fltDrive, "Filter Drive", { 0.0f, 1.0f }, 0.0f);
    addFloat (layout, ids::fltEnvAmt, "Filter Env Amount", { -1.0f, 1.0f }, 0.0f);
    addFloat (layout, ids::fltKeyTrk, "Filter Key Track", { 0.0f, 1.0f }, 0.0f);

    // Envelopes
    addAdsr (layout, ids::ampA, ids::ampD, ids::ampS, ids::ampR, "Amp", 0.005f, 0.3f, 0.8f, 0.25f);
    addAdsr (layout, ids::fenvA, ids::fenvD, ids::fenvS, ids::fenvR, "Filter Env", 0.01f, 0.5f, 0.3f, 0.4f);
    addAdsr (layout, ids::env3A, ids::env3D, ids::env3S, ids::env3R, "Env 3", 0.01f, 0.5f, 0.5f, 0.4f);

    // LFOs
    for (int i = 0; i < numLfos; ++i)
    {
        const String n ("LFO " + String (i + 1));
        addChoice (layout, ids::lfoShape[(size_t) i], n + " Shape", lfoShapeNames, 0);
        addFloat (layout, ids::lfoRate[(size_t) i], n + " Rate", skewed (0.02f, 30.0f, 2.0f), 2.0f, "Hz");
        addBool (layout, ids::lfoSync[(size_t) i], n + " Sync", false);
        addChoice (layout, ids::lfoSyncRate[(size_t) i], n + " Sync Rate", syncRateNames, 2);
        addBool (layout, ids::lfoRetrig[(size_t) i], n + " Retrigger", true);
    }

    // Mod matrix
    for (int i = 0; i < numModSlots; ++i)
    {
        const String n ("Mod " + String (i + 1));
        addChoice (layout, ids::modSrc[(size_t) i], n + " Source", modSourceNames, 0);
        addChoice (layout, ids::modDst[(size_t) i], n + " Destination", modDestNames, 0);
        addFloat (layout, ids::modAmt[(size_t) i], n + " Amount", { -1.0f, 1.0f }, 0.0f);
    }

    // Arpeggiator
    addBool (layout, ids::arpOn, "Arp On", false);
    addChoice (layout, ids::arpMode, "Arp Mode", arpModeNames, 0);
    addChoice (layout, ids::arpRate, "Arp Rate", syncRateNames, 4);
    addInt (layout, ids::arpOct, "Arp Octaves", 1, 4, 1);
    addFloat (layout, ids::arpGate, "Arp Gate", { 0.05f, 1.0f }, 0.6f);

    // Effects (all off by default)
    addBool (layout, ids::distOn, "Distortion On", false);
    addChoice (layout, ids::distType, "Distortion Type", distTypeNames, 0);
    addFloat (layout, ids::distDrive, "Distortion Drive", { 0.0f, 1.0f }, 0.4f);
    addFloat (layout, ids::distMix, "Distortion Mix", { 0.0f, 1.0f }, 1.0f);

    addBool (layout, ids::chorOn, "Chorus On", false);
    addFloat (layout, ids::chorRate, "Chorus Rate", skewed (0.05f, 5.0f, 0.8f), 0.4f, "Hz");
    addFloat (layout, ids::chorDepth, "Chorus Depth", { 0.0f, 1.0f }, 0.2f);
    addFloat (layout, ids::chorMix, "Chorus Mix", { 0.0f, 1.0f }, 0.3f);

    addBool (layout, ids::dlyOn, "Delay On", false);
    addChoice (layout, ids::dlyTime, "Delay Time", syncRateNames, 11);
    addFloat (layout, ids::dlyFb, "Delay Feedback", { 0.0f, 0.95f }, 0.3f);
    addBool (layout, ids::dlyPing, "Delay Ping-Pong", true);
    addFloat (layout, ids::dlyTone, "Delay Tone", skewed (500.0f, 18000.0f, 4000.0f), 6000.0f, "Hz");
    addFloat (layout, ids::dlyMix, "Delay Mix", { 0.0f, 1.0f }, 0.18f);

    addBool (layout, ids::revOn, "Reverb On", false);
    addFloat (layout, ids::revSize, "Reverb Size", { 0.0f, 1.0f }, 0.5f);
    addFloat (layout, ids::revDamp, "Reverb Damping", { 0.0f, 1.0f }, 0.5f);
    addFloat (layout, ids::revWidth, "Reverb Width", { 0.0f, 1.0f }, 1.0f);
    addFloat (layout, ids::revMix, "Reverb Mix", { 0.0f, 1.0f }, 0.18f);

    addFloat (layout, ids::masterGain, "Master Gain", { -48.0f, 6.0f }, -6.0f, "dB");

    return layout;
}

ParamRefs::ParamRefs (AudioProcessorValueTreeState& s)
{
    auto get = [&s] (const char* id)
    {
        auto* p = s.getRawParameterValue (id);
        jassert (p != nullptr);
        return p;
    };

    oscTable = get (ids::oscTable); oscFm = get (ids::oscFm); oscBTable = get (ids::oscBTable);
    polyMode = get (ids::polyMode); glideTime = get (ids::glideTime); glideWhen = get (ids::glideWhen); bendRange = get (ids::bendRange);
    oscOn = get (ids::oscOn); oscPos = get (ids::oscPos); oscOct = get (ids::oscOct); oscSemi = get (ids::oscSemi);
    oscFine = get (ids::oscFine); oscLevel = get (ids::oscLevel);
    uniVoices = get (ids::uniVoices); uniDetune = get (ids::uniDetune); uniWidth = get (ids::uniWidth);

    oscBOn = get (ids::oscBOn); oscBPos = get (ids::oscBPos); oscBOct = get (ids::oscBOct); oscBSemi = get (ids::oscBSemi);
    oscBFine = get (ids::oscBFine); oscBLevel = get (ids::oscBLevel); oscBUni = get (ids::oscBUni);
    oscBDetune = get (ids::oscBDetune);

    subLevel = get (ids::subLevel); subOct = get (ids::subOct); noiseLevel = get (ids::noiseLevel);

    smpOn = get (ids::smpOn); smpLevel = get (ids::smpLevel); smpRoot = get (ids::smpRoot); smpTune = get (ids::smpTune); smpFine = get (ids::smpFine);
    smpStart = get (ids::smpStart); smpLoop = get (ids::smpLoop);

    for (size_t i = 0; i < (size_t) numLayers; ++i)
    {
        layKeyLo[i] = get (ids::layKeyLo[i]);
        layKeyHi[i] = get (ids::layKeyHi[i]);
        layVelLo[i] = get (ids::layVelLo[i]);
        layVelHi[i] = get (ids::layVelHi[i]);
        layPan[i] = get (ids::layPan[i]);
    }

    fltOn = get (ids::fltOn); fltType = get (ids::fltType); fltCutoff = get (ids::fltCutoff); fltRes = get (ids::fltRes);
    fltDrive = get (ids::fltDrive); fltEnvAmt = get (ids::fltEnvAmt); fltKeyTrk = get (ids::fltKeyTrk);

    ampA = get (ids::ampA); ampD = get (ids::ampD); ampS = get (ids::ampS); ampR = get (ids::ampR);
    fenvA = get (ids::fenvA); fenvD = get (ids::fenvD); fenvS = get (ids::fenvS); fenvR = get (ids::fenvR);
    env3A = get (ids::env3A); env3D = get (ids::env3D); env3S = get (ids::env3S); env3R = get (ids::env3R);

    for (size_t i = 0; i < (size_t) numLfos; ++i)
    {
        lfoShape[i] = get (ids::lfoShape[i]);
        lfoRate[i] = get (ids::lfoRate[i]);
        lfoSync[i] = get (ids::lfoSync[i]);
        lfoSyncRate[i] = get (ids::lfoSyncRate[i]);
        lfoRetrig[i] = get (ids::lfoRetrig[i]);
    }

    for (size_t i = 0; i < (size_t) numModSlots; ++i)
    {
        modSrc[i] = get (ids::modSrc[i]);
        modDst[i] = get (ids::modDst[i]);
        modAmt[i] = get (ids::modAmt[i]);
    }

    arpOn = get (ids::arpOn); arpMode = get (ids::arpMode); arpRate = get (ids::arpRate); arpOct = get (ids::arpOct);
    arpGate = get (ids::arpGate);

    distOn = get (ids::distOn); distType = get (ids::distType); distDrive = get (ids::distDrive); distMix = get (ids::distMix);
    chorOn = get (ids::chorOn); chorRate = get (ids::chorRate); chorDepth = get (ids::chorDepth); chorMix = get (ids::chorMix);
    dlyOn = get (ids::dlyOn); dlyTime = get (ids::dlyTime); dlyFb = get (ids::dlyFb); dlyPing = get (ids::dlyPing);
    dlyTone = get (ids::dlyTone); dlyMix = get (ids::dlyMix);
    revOn = get (ids::revOn); revSize = get (ids::revSize); revDamp = get (ids::revDamp); revWidth = get (ids::revWidth);
    revMix = get (ids::revMix);

    masterGain = get (ids::masterGain);
}
} // namespace ooz3
