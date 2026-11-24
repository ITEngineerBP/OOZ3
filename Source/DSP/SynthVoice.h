#pragma once

#include <array>
#include <juce_audio_basics/juce_audio_basics.h>

#include "../Parameters.h"
#include "Envelope.h"
#include "Filters.h"
#include "Monitor.h"
#include "SampleSlot.h"
#include "WavetableBank.h"

namespace ooz3
{
struct SynthSound final : public juce::SynthesiserSound
{
    bool appliesToNote (int) override { return true; }
    bool appliesToChannel (int) override { return true; }
};

/** Per-block information the processor shares with every voice (written before rendering). */
struct VoiceContext
{
    double bpm = 120.0;
    double ppq = 0.0;           // host position in quarter notes at the start of the block
    bool hostPlaying = false;
    double timeSeconds = 0.0;   // free-running clock at the start of the block
    float modWheel = 0.0f;      // 0..1
    float aftertouch = 0.0f;    // 0..1
    double glideFrom = -1.0;    // pitch the next note slides in from, or < 0 for none
    VoiceMonitor* monitor = nullptr;
};

/**
    One playing note. Three layers (Osc A + sub + noise, Osc B, Sample), each gated by its own
    key/velocity zone, are mixed, filtered and shaped by the amp envelope. Two LFOs, a third
    envelope and the 8-slot mod matrix are evaluated every `controlRate` samples.
*/
class SynthVoice final : public juce::SynthesiserVoice
{
public:
    static constexpr int maxUnison = 16;
    static constexpr int controlRate = 32;

    SynthVoice (const ParamRefs& params, const WavetableBank& bank, const SampleSlot& samples, const VoiceContext& context);

    void prepare (double sampleRate);

    bool canPlaySound (juce::SynthesiserSound* s) override { return dynamic_cast<SynthSound*> (s) != nullptr; }
    void startNote (int midiNote, float velocity, juce::SynthesiserSound*, int pitchWheel) override;
    void stopNote (float velocity, bool allowTailOff) override;
    /** Mono/legato: moves this sounding voice to another note. */
    /** False once the sound has decayed away or its one-shot has ended, even though the key is still down. */
    bool isAudible() const noexcept;
    void moveTo (int midiNote, float velocity, bool retrigger, bool glide);
    void pitchWheelMoved (int value) override;
    void controllerMoved (int, int) override {}
    void renderNextBlock (juce::AudioBuffer<float>& output, int startSample, int numSamples) override;

private:
    struct WaveOsc
    {
        std::array<double, maxUnison> phases {};
        float smoothedPos = 0.0f;
    };

    /** Values that ramp sample-by-sample across a control-rate chunk to avoid zipper noise. */
    struct Ramped
    {
        float levelA = 0, levelB = 0, sub = 0, noise = 0, sample = 0, amp = 1, pan = 0, cutoffOct = 0;
    };

    void updateEnvelopes();
    void updateZones (int midiNote, float vel);
    void startGlide (double from);
    void startSample();
    void publish (const std::array<float, (size_t) ModDest::count>& mod, float posA, float posB, float cutoff);
    void resetFilters();
    float filterChannel (int ch, float x, float g, float res, int type) noexcept;
    float lfoValue (int index) noexcept;
    double lfoFrequency (int index, float rateModOctaves) const noexcept;
    void startLfos();
    void renderChunk (float* outL, float* outR, int start, int n);
    static float bendAmount (int wheel) noexcept { return (float) (wheel - 8192) / 8192.0f; }

    const ParamRefs& p;
    const WavetableBank& bank;
    const SampleSlot& samples;
    const VoiceContext& ctx;

    double sr = 44100.0;
    int note = 60;
    float velocity = 1.0f, smoothedVelocity = 1.0f;
    double pitch = 60.0;        // gliding note number
    double glideStep = 0.0;     // semitones per sample
    float lastL = 0.0f, lastR = 0.0f;         // most recent output of this voice
    float residualL = 0.0f, residualR = 0.0f; // fades out the jump left by a stolen note
    float lastSampleL = 0.0f, lastSampleR = 0.0f, sampleResidualL = 0.0f, sampleResidualR = 0.0f;
    float residualCoef = 0.99f;
    float noteRandom = 0.0f;
    float bend = 0.0f;          // -1..1, scaled by the bend range
    float smoothedCutoff = 8000.0f;
    std::array<bool, numLayers> inZone {};

    WaveOsc oscA, oscB;
    double subPhase = 0.0;
    float fmDepth = 0.0f;

    SampleData::Ptr sample;
    double samplePos = 0.0;
    double sampleLoopStart = 0.0;
    bool sampleFinished = false;

    std::array<double, numLfos> lfoPhase {};
    std::array<float, numLfos> lfoHeld {};
    std::array<float, numLfos> lfoRateMod {};

    Ramped ramp;
    bool firstChunk = true;

    Envelope ampEnv, filterEnv, modEnv;
    float lastFilterEnv = 0.0f, lastModEnv = 0.0f;
    SVFilter svfA[2], svfB[2];
    LadderFilter ladder[2];
    juce::Random random;
};
} // namespace ooz3
