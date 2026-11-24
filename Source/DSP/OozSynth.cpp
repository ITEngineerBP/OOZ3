#include "OozSynth.h"

namespace ooz3
{
PolyMode OozSynth::currentMode()
{
    const auto m = static_cast<PolyMode> ((int) p.polyMode->load());
    if (m != mode)
    {
        allNotesOff (0, true);
        mode = m;
    }
    return mode;
}

SynthVoice* OozSynth::activeMonoVoice()
{
    return monoVoice != nullptr && monoVoice->isVoiceActive() ? monoVoice : nullptr;
}

void OozSynth::noteOn (int channel, int note, float velocity)
{
    const juce::ScopedLock sl (lock);
    const auto m = currentMode();
    const auto when = static_cast<GlideWhen> ((int) p.glideWhen->load());
    const bool always = when == GlideWhen::Always;
    const bool glides = p.glideTime->load() > 0.0005f;

    if (m == PolyMode::Poly)
    {
        // Notes struck together all slide from the same place, not from each other.
        if (lastPolyOn < 0 || clock - lastPolyOn > (juce::int64) (0.02 * getSampleRate()))
            glideOrigin = lastPitch;
        lastPolyOn = clock;
        ctx.glideFrom = always && glides ? glideOrigin : -1.0;
        lastPitch = note;
        juce::Synthesiser::noteOn (channel, note, velocity);
        ctx.glideFrom = -1.0;
        return;
    }

    auto* voice = activeMonoVoice();
    const bool overlaps = voice != nullptr && (! held.empty() || pedalDown);
    const bool slides = voice != nullptr && (always || overlaps || (when == GlideWhen::Touching && samplesToRelease >= 0));
    const bool restrike = m == PolyMode::Mono || ! overlaps || (double) note == lastPitch || ! voice->isAudible();
    samplesToRelease = -1;

    held.erase (std::remove_if (held.begin(), held.end(), [note] (const Held& h) { return h.note == note; }), held.end());
    if (held.size() < 128)
        held.push_back ({ note, velocity });

    if (voice != nullptr)
    {
        voice->moveTo (note, velocity, restrike, slides);
    }
    else
    {
        ctx.glideFrom = always && glides ? lastPitch : -1.0;
        juce::Synthesiser::noteOn (channel, note, velocity);
        ctx.glideFrom = -1.0;

        monoVoice = nullptr;
        for (auto* v : voices)
            if (v->isVoiceActive() && v->getCurrentlyPlayingNote() == note
                && (monoVoice == nullptr || monoVoice->wasStartedBefore (*v)))
                monoVoice = dynamic_cast<SynthVoice*> (v);
    }
    lastPitch = note;
}

void OozSynth::noteOff (int channel, int note, float velocity, bool allowTailOff)
{
    const juce::ScopedLock sl (lock);
    const auto m = currentMode();

    if (m == PolyMode::Poly)
    {
        juce::Synthesiser::noteOff (channel, note, velocity, allowTailOff);
        return;
    }

    if (held.empty())
        return;

    const bool wasTop = held.back().note == note;
    held.erase (std::remove_if (held.begin(), held.end(), [note] (const Held& h) { return h.note == note; }), held.end());

    auto* voice = activeMonoVoice();
    if (voice == nullptr || ! wasTop)
        return;

    if (! held.empty())
    {
        voice->moveTo (held.back().note, held.back().velocity, m == PolyMode::Mono, true);
        lastPitch = held.back().note;
    }
    else if (! pedalDown)
    {
        if (allowTailOff)
            beginRelease();
        else
            voice->stopNote (velocity, false);
    }
}

void OozSynth::allNotesOff (int channel, bool allowTailOff)
{
    const juce::ScopedLock sl (lock);
    held.clear();
    pedalDown = false;
    samplesToRelease = -1;
    lastPitch = glideOrigin = -1.0;
    lastPolyOn = -1;
    // One shared voice: stop it whichever channel it came from, or its note-off would be lost along with the held list.
    juce::Synthesiser::allNotesOff (mode == PolyMode::Poly ? channel : 0, allowTailOff);
}

void OozSynth::handleSustainPedal (int channel, bool isDown)
{
    const juce::ScopedLock sl (lock);
    juce::Synthesiser::handleSustainPedal (channel, isDown);
    pedalDown = isDown;

    if (! isDown && mode != PolyMode::Poly && held.empty() && activeMonoVoice() != nullptr)
        beginRelease();
}

void OozSynth::beginRelease()
{
    samplesToRelease = juce::roundToInt (touchSeconds * getSampleRate());
}

void OozSynth::renderVoices (juce::AudioBuffer<float>& buffer, int start, int num)
{
    clock += num;
    if (samplesToRelease >= 0 && samplesToRelease < num)
    {
        const int first = samplesToRelease;
        samplesToRelease = -1;
        if (first > 0)
            juce::Synthesiser::renderVoices (buffer, start, first);
        if (auto* voice = activeMonoVoice())
            voice->stopNote (0.0f, true);
        juce::Synthesiser::renderVoices (buffer, start + first, num - first);
        return;
    }
    if (samplesToRelease >= 0)
        samplesToRelease -= num;
    juce::Synthesiser::renderVoices (buffer, start, num);
}
} // namespace ooz3
