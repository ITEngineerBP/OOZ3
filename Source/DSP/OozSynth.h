#pragma once

#include "SynthVoice.h"

namespace ooz3
{
/**
    Adds mono and legato playing with glide to the JUCE synthesiser.

    Mono and Legato keep one voice that moves between notes instead of stacking them. Mono restarts the envelopes on
    every note, Legato only when notes don't overlap. Notes that merely touch (as piano rolls send them) still slide:
    the last note-off is held back a few milliseconds so the voice is there to move. They restart the envelopes from
    their current level, so decaying sounds stay audible; so does any note that moves a voice which has already faded out.
*/
class OozSynth final : public juce::Synthesiser
{
public:
    OozSynth (const ParamRefs& params, VoiceContext& context) : p (params), ctx (context) { held.reserve (256); }

    void noteOn (int channel, int note, float velocity) override;
    void noteOff (int channel, int note, float velocity, bool allowTailOff) override;
    void allNotesOff (int channel, bool allowTailOff) override;
    void handleSustainPedal (int channel, bool isDown) override;

protected:
    using juce::Synthesiser::renderVoices;
    void renderVoices (juce::AudioBuffer<float>&, int startSample, int numSamples) override;

private:
    struct Held { int note; float velocity; };
    static constexpr double touchSeconds = 0.008;

    void beginRelease();

    PolyMode currentMode();
    SynthVoice* activeMonoVoice();

    const ParamRefs& p;
    VoiceContext& ctx;
    PolyMode mode = PolyMode::Poly;
    std::vector<Held> held;
    SynthVoice* monoVoice = nullptr;
    bool pedalDown = false;
    double lastPitch = -1.0;
    double glideOrigin = -1.0;      // Poly + Always: where the current chord slides from
    juce::int64 clock = 0, lastPolyOn = -1;
    int samplesToRelease = -1; // pending note-off, or < 0
};
} // namespace ooz3
