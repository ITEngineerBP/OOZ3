#pragma once

#include <juce_dsp/juce_dsp.h>

#include "../Parameters.h"

namespace ooz3
{
/** Master effects, in series: distortion -> chorus -> delay -> reverb. Each can be switched off. */
class EffectsChain
{
public:
    explicit EffectsChain (const ParamRefs& params) : p (params) {}

    void prepare (double sampleRate, int maxBlockSize, int numChannels);
    void reset();
    void process (juce::AudioBuffer<float>& buffer, double bpm);

    static constexpr double maxDelaySeconds = 4.0;

private:
    /** Dry/wet law that keeps the dry signal at full level until the mix passes 50%. */
    static void mixGains (float mix, float& dry, float& wet) noexcept
    {
        dry = std::min (1.0f, 2.0f * (1.0f - mix));
        wet = std::min (1.0f, 2.0f * mix);
    }

    void processDistortion (juce::AudioBuffer<float>&);
    void processDelay (juce::AudioBuffer<float>&, double bpm);

    const ParamRefs& p;
    double sr = 44100.0;
    int channels = 2;

    // Distortion, 2x oversampled to keep the shaper's harmonics from folding back.
    std::unique_ptr<juce::dsp::Oversampling<float>> oversampler;
    juce::SmoothedValue<float> distDrive, distMix;

    juce::dsp::Chorus<float> chorus;

    juce::AudioBuffer<float> delayLine;
    int delayWrite = 0;
    juce::SmoothedValue<float> delayTime; // in samples
    float toneState[2] {};

    juce::dsp::Reverb reverb;

    bool wasOn[4] {};
};
} // namespace ooz3
