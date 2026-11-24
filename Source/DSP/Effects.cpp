#include "Effects.h"

namespace ooz3
{
void EffectsChain::prepare (double sampleRate, int maxBlockSize, int numChannels)
{
    sr = sampleRate;
    channels = juce::jlimit (1, 2, numChannels);

    oversampler = std::make_unique<juce::dsp::Oversampling<float>> (
        (size_t) channels, 1, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, false);
    oversampler->initProcessing ((size_t) maxBlockSize);

    const juce::dsp::ProcessSpec spec { sampleRate, (juce::uint32) maxBlockSize, (juce::uint32) channels };
    chorus.prepare (spec);
    chorus.setCentreDelay (7.0f);
    chorus.setFeedback (0.0f);
    reverb.prepare (spec);

    delayLine.setSize (2, (int) (maxDelaySeconds * sampleRate) + 4);

    distDrive.reset (sampleRate * 2.0, 0.05); // these tick at the oversampled rate
    distMix.reset (sampleRate * 2.0, 0.05);
    delayTime.reset (sampleRate, 0.12);
    delayTime.setCurrentAndTargetValue ((float) (0.375 * sampleRate));

    reset();
}

void EffectsChain::reset()
{
    if (oversampler != nullptr)
        oversampler->reset();
    chorus.reset();
    reverb.reset();
    delayLine.clear();
    delayWrite = 0;
    toneState[0] = toneState[1] = 0.0f;
}

void EffectsChain::process (juce::AudioBuffer<float>& buffer, double bpm)
{
    const bool on[4] { p.distOn->load() > 0.5f, p.chorOn->load() > 0.5f, p.dlyOn->load() > 0.5f, p.revOn->load() > 0.5f };

    // Clear stale state when an effect is switched back on so old tails don't burst out.
    if (on[0] && ! wasOn[0]) { oversampler->reset(); distDrive.setCurrentAndTargetValue (p.distDrive->load()); distMix.setCurrentAndTargetValue (p.distMix->load()); }
    if (on[1] && ! wasOn[1]) chorus.reset();
    if (on[2] && ! wasOn[2]) { delayLine.clear(); toneState[0] = toneState[1] = 0.0f; }
    if (on[3] && ! wasOn[3]) reverb.reset();
    std::copy (std::begin (on), std::end (on), std::begin (wasOn));

    const int numCh = std::min (channels, buffer.getNumChannels());
    auto block = juce::dsp::AudioBlock<float> (buffer).getSubsetChannelBlock (0, (size_t) numCh);
    juce::dsp::ProcessContextReplacing<float> context (block);

    if (on[0])
        processDistortion (buffer);

    if (on[1])
    {
        chorus.setRate (p.chorRate->load());
        chorus.setDepth (p.chorDepth->load());
        chorus.setMix (p.chorMix->load());
        chorus.process (context);
    }

    if (on[2])
        processDelay (buffer, bpm);

    if (on[3])
    {
        float dry, wet;
        mixGains (p.revMix->load(), dry, wet);
        juce::Reverb::Parameters rp;
        rp.roomSize = p.revSize->load();
        rp.damping = p.revDamp->load();
        rp.width = p.revWidth->load();
        // juce::Reverb doubles the dry signal internally; halving both keeps the balance without a volume jump.
        rp.wetLevel = wet * 0.25f;
        rp.dryLevel = dry * 0.5f;
        reverb.setParameters (rp);
        reverb.process (context);
    }
}

void EffectsChain::processDistortion (juce::AudioBuffer<float>& buffer)
{
    const int numCh = std::min (channels, buffer.getNumChannels());
    auto block = juce::dsp::AudioBlock<float> (buffer).getSubsetChannelBlock (0, (size_t) numCh);

    auto up = oversampler->processSamplesUp (block);
    const auto type = static_cast<DistType> ((int) p.distType->load());

    distDrive.setTargetValue (p.distDrive->load());
    distMix.setTargetValue (p.distMix->load());

    const int n = (int) up.getNumSamples();
    for (int i = 0; i < n; ++i)
    {
        const float drive = distDrive.getNextValue();
        const float mix = distMix.getNextValue();

        const float gain = juce::Decibels::decibelsToGain (drive * 36.0f);
        const float makeup = 1.0f / (1.0f + drive * 1.2f);

        for (int ch = 0; ch < numCh; ++ch)
        {
            float* x = up.getChannelPointer ((size_t) ch);
            const float in = x[i];
            const float driven = in * gain;
            float shaped;
            switch (type)
            {
                case DistType::Hard: shaped = juce::jlimit (-1.0f, 1.0f, driven); break;
                case DistType::Fold: shaped = std::sin (driven * juce::MathConstants<float>::halfPi); break;
                case DistType::Soft:
                default:             shaped = std::tanh (driven); break;
            }
            x[i] = in + mix * (shaped * makeup - in);
        }
    }

    oversampler->processSamplesDown (block);
}

void EffectsChain::processDelay (juce::AudioBuffer<float>& buffer, double bpm)
{
    const int numCh = std::min (channels, buffer.getNumChannels());
    const int len = delayLine.getNumSamples();

    const double seconds = juce::jlimit (0.01, maxDelaySeconds, syncRateBeats ((int) p.dlyTime->load()) * 60.0 / bpm);
    delayTime.setTargetValue ((float) (seconds * sr));

    const float feedback = p.dlyFb->load();
    const bool ping = p.dlyPing->load() > 0.5f && numCh == 2;
    const float toneCoef = 1.0f - std::exp (-juce::MathConstants<float>::twoPi * p.dlyTone->load() / (float) sr);
    float dry, wet;
    mixGains (p.dlyMix->load(), dry, wet);

    float* dl[2] { delayLine.getWritePointer (0), delayLine.getWritePointer (1) };
    float* io[2] { buffer.getWritePointer (0), numCh > 1 ? buffer.getWritePointer (1) : nullptr };

    for (int i = 0; i < buffer.getNumSamples(); ++i)
    {
        const float d = delayTime.getNextValue();
        double readPos = delayWrite - (double) d;
        if (readPos < 0.0)
            readPos += len;
        const int r0 = (int) readPos;
        const int r1 = (r0 + 1) % len;
        const float frac = (float) (readPos - r0);

        float tap[2];
        for (int ch = 0; ch < 2; ++ch)
        {
            const float v = dl[ch][r0] + frac * (dl[ch][r1] - dl[ch][r0]);
            toneState[ch] += toneCoef * (v - toneState[ch]);
            tap[ch] = toneState[ch];
        }

        const float inL = io[0][i];
        const float inR = io[1] != nullptr ? io[1][i] : inL;

        if (ping)
        {
            // Mono input enters the left line; each line feeds the other, so repeats bounce L/R.
            dl[0][delayWrite] = 0.5f * (inL + inR) + feedback * tap[1];
            dl[1][delayWrite] = feedback * tap[0];
        }
        else
        {
            dl[0][delayWrite] = inL + feedback * tap[0];
            dl[1][delayWrite] = inR + feedback * tap[1];
        }

        if (io[1] != nullptr)
        {
            io[0][i] = inL * dry + tap[0] * wet;
            io[1][i] = inR * dry + tap[1] * wet;
        }
        else
        {
            io[0][i] = inL * dry + 0.5f * (tap[0] + tap[1]) * wet;
        }

        if (++delayWrite >= len)
            delayWrite = 0;
    }
}
} // namespace ooz3
