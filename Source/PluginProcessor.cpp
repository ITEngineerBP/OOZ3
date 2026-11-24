#include "PluginProcessor.h"
#include "PluginEditor.h"

OOZ3AudioProcessor::OOZ3AudioProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "OOZ3", ooz3::createParameterLayout()),
      params (apvts)
{
    wavetables.build();
    voiceContext.monitor = &monitor;

    for (int i = 0; i < numVoices; ++i)
        synth.addVoice (new ooz3::SynthVoice (params, wavetables, samples, voiceContext));

    synth.addSound (new ooz3::SynthSound());
    synth.setNoteStealingEnabled (true);

    presets.getSamplePath = [this] { return apvts.state.getProperty (samplePathProperty).toString(); };
    presets.setSamplePath = [this] (const juce::String& path) { loadSample (path); };

    startTimer (2000);
}

juce::String OOZ3AudioProcessor::loadSample (const juce::String& pathOrReference)
{
    juce::String error, reference;
    if (pathOrReference.isEmpty())
    {
        samples.clear();
    }
    else
    {
        const auto file = library.resolve (pathOrReference);
        reference = library.toReference (file); // factory samples are stored portably
        error = file.existsAsFile() ? samples.loadFile (file) : "Can't find " + file.getFullPathName();
        if (error.isNotEmpty())
            samples.clear(); // silence, rather than the previous preset's sample
    }

    // The reference is kept even if loading failed, so a project opened on a machine missing the file
    // still finds it once the file is back.
    apvts.state.setProperty (samplePathProperty, reference, nullptr);
    return error;
}

void OOZ3AudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    synth.allNotesOff (0, false);
    synth.setCurrentPlaybackSampleRate (sampleRate);

    for (int i = 0; i < synth.getNumVoices(); ++i)
        if (auto* v = dynamic_cast<ooz3::SynthVoice*> (synth.getVoice (i)))
            v->prepare (sampleRate);

    arp.prepare (sampleRate);
    effects.prepare (sampleRate, samplesPerBlock, getTotalNumOutputChannels());

    limiterGain = 1.0f;
    limiterRelease = 1.0f - (float) std::exp (-1.0 / (0.08 * sampleRate));

    masterGain.reset (sampleRate, 0.02);
    masterGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (params.masterGain->load()));
}

void OOZ3AudioProcessor::releaseResources() {}

bool OOZ3AudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::stereo() || out == juce::AudioChannelSet::mono();
}

void OOZ3AudioProcessor::scanControllers (const juce::MidiBuffer& midi)
{
    for (const auto meta : midi)
    {
        const auto msg = meta.getMessage();
        if (msg.isControllerOfType (1))
            voiceContext.modWheel = (float) msg.getControllerValue() / 127.0f;
        else if (msg.isChannelPressure())
            voiceContext.aftertouch = (float) msg.getChannelPressureValue() / 127.0f;
        else if (msg.isAftertouch())
            voiceContext.aftertouch = (float) msg.getAfterTouchValue() / 127.0f;
    }
}

void OOZ3AudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    buffer.clear();

    const int numSamples = buffer.getNumSamples();
    const double sr = getSampleRate() > 0.0 ? getSampleRate() : 44100.0;

    // Tempo and transport, with sensible fallbacks for hosts (or the standalone app) that don't provide them.
    double bpm = 120.0, ppq = 0.0;
    bool playing = false;
    if (auto* head = getPlayHead())
        if (auto pos = head->getPosition())
        {
            if (auto b = pos->getBpm()) bpm = juce::jlimit (20.0, 999.0, *b);
            if (auto q = pos->getPpqPosition()) ppq = *q;
            playing = pos->getIsPlaying() && pos->getPpqPosition().hasValue();
        }

    voiceContext.bpm = bpm;
    voiceContext.ppq = ppq;
    voiceContext.hostPlaying = playing;
    voiceContext.timeSeconds = clockSeconds;
    clockSeconds += numSamples / sr;

    scanControllers (midi);
    arp.process (midi, numSamples, bpm, ppq, playing);
    synth.renderNextBlock (buffer, midi, 0, numSamples);

    effects.process (buffer, bpm);

    masterGain.setTargetValue (juce::Decibels::decibelsToGain (params.masterGain->load(), -48.0f));
    for (int s = 0; s < numSamples; ++s)
    {
        const float g = masterGain.getNextValue();
        for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
            buffer.getWritePointer (ch)[s] *= g;
    }

    int active = 0;
    for (int i = 0; i < synth.getNumVoices(); ++i)
        active += synth.getVoice (i)->isVoiceActive() ? 1 : 0;

    for (int s = 0; s < numSamples; ++s)
    {
        float peak = 0.0f;
        for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
            peak = std::max (peak, std::abs (buffer.getSample (ch, s)));

        // Safety limiter: transparent below the ceiling, stops big chords clipping the host above it.
        constexpr float ceiling = 0.98f;
        const float wanted = peak > ceiling ? ceiling / peak : 1.0f;
        limiterGain = wanted < limiterGain ? wanted : limiterGain + (wanted - limiterGain) * limiterRelease;
        for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
            buffer.getWritePointer (ch)[s] *= limiterGain;

        tap.push (buffer.getSample (0, s), buffer.getSample (buffer.getNumChannels() - 1, s));
    }

    if (numSamples > 0)
        tap.pushPeaks (buffer.getMagnitude (0, 0, numSamples), buffer.getMagnitude (buffer.getNumChannels() - 1, 0, numSamples));

    monitor.voices.store (active);
    if (active == 0)
        monitor.active.store (false);
}

juce::AudioProcessorEditor* OOZ3AudioProcessor::createEditor()
{
    return new OOZ3AudioProcessorEditor (*this);
}

void OOZ3AudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();

    // The tree rounds switches to on/off, but a host may hold a value in between and expects it back.
    juce::ValueTree switches (switchesType);
    for (auto* p : getParameters())
        if (auto* s = dynamic_cast<juce::AudioParameterBool*> (p))
            switches.setProperty (s->getParameterID(), static_cast<juce::AudioProcessorParameter*> (s)->getValue(), nullptr);
    state.appendChild (switches, nullptr);

    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void OOZ3AudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto state = juce::ValueTree::fromXml (*xml);
            const auto switches = state.getChildWithName (switchesType);
            state.removeChild (switches, nullptr);
            apvts.replaceState (state);

            for (auto* p : getParameters())
                if (auto* s = dynamic_cast<juce::AudioParameterBool*> (p))
                {
                    const auto exact = juce::jlimit (0.0f, 1.0f, (float) switches.getProperty (s->getParameterID(), s->get() ? 1.0f : 0.0f));
                    if (std::abs (p->getValue() - exact) > 1.0e-6f)
                        p->setValueNotifyingHost (exact);
                }

            presets.syncFromState();

            const auto path = apvts.state.getProperty (samplePathProperty).toString();
            if (library.resolve (path) != samples.getFile())
                juce::MessageManager::callAsync ([safe = juce::WeakReference<OOZ3AudioProcessor> (this)]
                                                 {
                                                     if (auto* self = safe.get())
                                                         self->loadSample (self->apvts.state.getProperty (samplePathProperty).toString()); // the latest, if it changed meanwhile
                                                 });
        }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new OOZ3AudioProcessor();
}
