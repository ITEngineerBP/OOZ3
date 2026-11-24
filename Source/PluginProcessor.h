#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "DSP/Arpeggiator.h"
#include "DSP/Effects.h"
#include "DSP/Monitor.h"
#include "DSP/OozSynth.h"
#include "DSP/SampleLibrary.h"
#include "DSP/SampleSlot.h"
#include "DSP/SynthVoice.h"
#include "DSP/WavetableBank.h"
#include "Parameters.h"
#include "Presets/PresetManager.h"

class OOZ3AudioProcessor final : public juce::AudioProcessor, private juce::Timer
{
public:
    static constexpr int numVoices = 16;

    OOZ3AudioProcessor();
    ~OOZ3AudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 8.0; } // delay + reverb tails

    // The host sees factory presets only: VST3 fixes the program count at creation, so user presets saved later
    // would fall off the end and load the wrong sound. While a user preset is active it reports program 0.
    int getNumPrograms() override { return presets.getNumFactory(); }
    int getCurrentProgram() override { return presets.getCurrentIndex() < presets.getNumFactory() ? presets.getCurrentIndex() : 0; }
    // Hosts may re-send the current program on project load; ignoring that keeps the user's tweaks.
    void setCurrentProgram (int index) override
    {
        if (index != getCurrentProgram() && index < presets.getNumFactory())
            presets.load (index);
    }
    const juce::String getProgramName (int index) override
    {
        return juce::isPositiveAndBelow (index, presets.getNumFactory()) ? presets.get (index).name : juce::String();
    }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState& getState() noexcept { return apvts; }
    ooz3::PresetManager& getPresets() noexcept { return presets; }
    const ooz3::WavetableBank& getWavetables() const noexcept { return wavetables; }
    ooz3::SampleSlot& getSamples() noexcept { return samples; }
    const ooz3::Arpeggiator& getArp() const noexcept { return arp; }
    const ooz3::SampleLibrary& getLibrary() const noexcept { return library; }

    const ooz3::VoiceMonitor& getMonitor() const noexcept { return monitor; }
    ooz3::OutputTap& getTap() noexcept { return tap; }

    /** Message thread. Loads a file path or "factory:" reference (empty = clear). Returns an error or empty. */
    juce::String loadSample (const juce::String& pathOrReference);

    float getUiScale() const { return (float) apvts.state.getProperty ("uiScale", 1.0f); }
    void setUiScale (float scale) { apvts.state.setProperty ("uiScale", scale, nullptr); }

private:
    static constexpr const char* samplePathProperty = "samplePath";
    static constexpr const char* switchesType = "Switches";

    void timerCallback() override { samples.collectGarbage(); }
    void scanControllers (const juce::MidiBuffer&);

    juce::AudioProcessorValueTreeState apvts;
    ooz3::ParamRefs params;
    ooz3::SampleSlot samples;
    ooz3::SampleLibrary library;
    ooz3::PresetManager presets { apvts };
    ooz3::WavetableBank wavetables;
    ooz3::VoiceContext voiceContext;
    ooz3::Arpeggiator arp { params };
    ooz3::EffectsChain effects { params };
    ooz3::OozSynth synth { params, voiceContext };
    ooz3::VoiceMonitor monitor;
    ooz3::OutputTap tap;
    juce::SmoothedValue<float> masterGain;
    double clockSeconds = 0.0;
    float limiterGain = 1.0f, limiterRelease = 0.001f;

    JUCE_DECLARE_WEAK_REFERENCEABLE (OOZ3AudioProcessor)
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (OOZ3AudioProcessor)
};
