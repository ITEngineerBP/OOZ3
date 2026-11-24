#pragma once

#include <vector>
#include <juce_audio_basics/juce_audio_basics.h>

#include "../Parameters.h"

namespace ooz3
{
/**
    MIDI arpeggiator that runs ahead of the synth. Held keys are swallowed and replayed one at a
    time on a tempo grid. Follows the host's beat position while it plays, otherwise runs its own
    clock that restarts when the first key goes down.
*/
class Arpeggiator
{
public:
    explicit Arpeggiator (const ParamRefs& params) : p (params) {}

    void prepare (double sampleRate);

    /** Rewrites `midi` in place. */
    void process (juce::MidiBuffer& midi, int numSamples, double bpm, double hostPpq, bool hostPlaying);

    /** For the UI: the note currently sounding, or -1. */
    int getCurrentNote() const noexcept { return currentNote.load(); }

private:
    struct Held
    {
        int note;
        float velocity;
    };

    int nextNote (float& velocity);
    void release (juce::MidiBuffer& out, int samplePos);

    const ParamRefs& p;
    double sr = 44100.0;
    bool wasEnabled = false;

    std::vector<Held> held; // in the order they were pressed
    std::atomic<int> currentNote { -1 };
    int channel = 1;         // of the newest held key
    int soundingChannel = 1; // of the note currently playing
    double noteOffPpq = 0.0;
    double freePpq = 0.0;
    juce::int64 lastStep = std::numeric_limits<juce::int64>::min();
    bool triggerNow = false;
    int stepCounter = 0;
    juce::Random random;
};
} // namespace ooz3
