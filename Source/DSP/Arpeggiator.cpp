#include "Arpeggiator.h"

#include <algorithm>

namespace ooz3
{
void Arpeggiator::prepare (double sampleRate)
{
    sr = sampleRate;
    held.clear();
    currentNote = -1;
    lastStep = std::numeric_limits<juce::int64>::min();
    stepCounter = 0;
}

void Arpeggiator::release (juce::MidiBuffer& out, int samplePos)
{
    if (const int n = currentNote.load(); n >= 0)
    {
        out.addEvent (juce::MidiMessage::noteOff (soundingChannel, n), samplePos);
        currentNote = -1;
    }
}

int Arpeggiator::nextNote (float& velocity)
{
    const auto mode = static_cast<ArpMode> ((int) p.arpMode->load());
    const int octaves = juce::jlimit (1, 4, (int) p.arpOct->load());

    std::vector<Held> base (held);
    if (mode != ArpMode::AsPlayed)
        std::sort (base.begin(), base.end(), [] (const Held& a, const Held& b) { return a.note < b.note; });

    std::vector<Held> pattern;
    for (int o = 0; o < octaves; ++o)
        for (auto h : base)
            if (h.note + 12 * o <= 127)
                pattern.push_back ({ h.note + 12 * o, h.velocity });

    if (pattern.empty())
        return -1;

    if (mode == ArpMode::Down)
        std::reverse (pattern.begin(), pattern.end());

    if (mode == ArpMode::UpDown && pattern.size() > 2)
        for (size_t i = pattern.size() - 2; i > 0; --i)
            pattern.push_back (pattern[i]);

    const auto& pick = mode == ArpMode::Random ? pattern[(size_t) random.nextInt ((int) pattern.size())]
                                               : pattern[(size_t) (stepCounter % (int) pattern.size())];
    ++stepCounter;
    velocity = pick.velocity;
    return pick.note;
}

void Arpeggiator::process (juce::MidiBuffer& midi, int numSamples, double bpm, double hostPpq, bool hostPlaying)
{
    const bool enabled = p.arpOn->load() > 0.5f;
    const double ppqPerSample = (bpm / 60.0) / sr;

    if (enabled != wasEnabled)
    {
        // Switching modes: silence anything the other mode left sounding.
        juce::MidiBuffer out;
        release (out, 0);
        for (int ch = 1; ch <= 16; ++ch)
            out.addEvent (juce::MidiMessage::allNotesOff (ch), 0);
        out.addEvents (midi, 0, numSamples, 0);
        midi.swapWith (out);
        held.clear();
        wasEnabled = enabled;
    }

    if (! enabled)
        return;

    const double stepBeats = syncRateBeats ((int) p.arpRate->load());
    const double gate = p.arpGate->load();
    const double blockPpq = hostPlaying ? hostPpq : freePpq;

    juce::MidiBuffer out;
    auto it = midi.cbegin();
    const auto end = midi.cend();

    for (int s = 0; s < numSamples; ++s)
    {
        for (; it != end && (*it).samplePosition <= s; ++it)
        {
            const auto msg = (*it).getMessage();
            if (msg.isNoteOn())
            {
                if (held.empty())
                {
                    triggerNow = true;
                    stepCounter = 0;
                    if (! hostPlaying)
                        freePpq = -s * ppqPerSample; // restart the free clock at this key press
                }
                channel = msg.getChannel();
                held.push_back ({ msg.getNoteNumber(), msg.getFloatVelocity() });
            }
            else if (msg.isNoteOff())
            {
                held.erase (std::remove_if (held.begin(), held.end(),
                                            [n = msg.getNoteNumber()] (const Held& h) { return h.note == n; }),
                            held.end());
                if (held.empty())
                    release (out, s);
            }
            else if (msg.isAllNotesOff() || msg.isAllSoundOff())
            {
                held.clear();
                release (out, s);
                out.addEvent (msg, s);
            }
            else
            {
                out.addEvent (msg, s);
            }
        }

        const double ppq = (hostPlaying ? blockPpq : freePpq) + s * ppqPerSample;
        const auto step = (juce::int64) std::floor (ppq / stepBeats + 1.0e-9);

        if (currentNote.load() >= 0 && ppq >= noteOffPpq)
            release (out, s);

        if (! held.empty() && (step != lastStep || triggerNow))
        {
            release (out, s);
            float velocity = 1.0f;
            const int n = nextNote (velocity);
            if (n >= 0)
            {
                out.addEvent (juce::MidiMessage::noteOn (channel, n, velocity), s);
                soundingChannel = channel;
                currentNote = n;
                noteOffPpq = ppq + stepBeats * gate;
            }
            triggerNow = false;
        }
        lastStep = step;
    }

    for (; it != end; ++it)
        out.addEvent ((*it).getMessage(), numSamples - 1);

    if (! hostPlaying)
        freePpq += numSamples * ppqPerSample;

    midi.swapWith (out);
}
} // namespace ooz3
