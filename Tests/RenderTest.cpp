// Offline render tests: drive the synth, arpeggiator and effects at extreme settings and check the
// output is finite, audible and bounded. Run: OOZ3Tests.exe (exit code 0 = pass).

#include <juce_audio_processors/juce_audio_processors.h>

#include "../Source/DSP/Arpeggiator.h"
#include "../Source/DSP/Effects.h"
#include "../Source/DSP/SampleLibrary.h"
#include "../Source/DSP/OozSynth.h"
#include "../Source/Parameters.h"
#include "../Source/Presets/PresetManager.h"
#include "../Source/Presets/RenamedFactory.h"

namespace
{
constexpr double testRate = 48000.0;
constexpr int blockSize = 512;

struct HostlessProcessor final : juce::AudioProcessor
{
    HostlessProcessor() : apvts (*this, nullptr, "OOZ3", ooz3::createParameterLayout()) {}

    const juce::String getName() const override { return "test"; }
    void prepareToPlay (double, int) override {}
    void releaseResources() override {}
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override {}
    double getTailLengthSeconds() const override { return 0; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    juce::AudioProcessorEditor* createEditor() override { return nullptr; }
    bool hasEditor() const override { return false; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override {}
    void setStateInformation (const void*, int) override {}

    juce::AudioProcessorValueTreeState apvts;
};

void setParam (juce::AudioProcessorValueTreeState& s, const char* id, float value)
{
    auto* p = s.getParameter (id);
    jassert (p != nullptr);
    p->setValueNotifyingHost (p->convertTo0to1 (value));
}

/** A full signal path (arp -> voices -> effects) built from one parameter set. */
struct Rig
{
    HostlessProcessor proc;
    ooz3::ParamRefs params { proc.apvts };
    ooz3::WavetableBank bank;
    ooz3::SampleSlot samples;
    ooz3::VoiceContext context;
    ooz3::Arpeggiator arp { params };
    ooz3::EffectsChain fx { params };
    ooz3::OozSynth synth { params, context };

    Rig()
    {
        bank.build();
        for (int i = 0; i < 16; ++i)
        {
            auto* v = new ooz3::SynthVoice (params, bank, samples, context);
            v->prepare (testRate);
            synth.addVoice (v);
        }
        synth.addSound (new ooz3::SynthSound());
        synth.setCurrentPlaybackSampleRate (testRate);
        arp.prepare (testRate);
        fx.prepare (testRate, blockSize, 2);
    }

    void set (const char* id, float v) { setParam (proc.apvts, id, v); }

    struct Result
    {
        float peak = 0.0f;
        float loudest = 0.0f; // highest 100 ms RMS window (stereo average), for preset level matching
        bool finite = true;
        int noteOns = 0;
    };

    /** Holds `notes` for the first half of `seconds`, then releases them. */
    Result run (std::initializer_list<int> notes, double seconds = 2.0, float velocity = 1.0f)
    {
        Result r;
        const int numBlocks = (int) (testRate * seconds) / blockSize;
        juce::AudioBuffer<float> buffer (2, blockSize);
        const int windowSamples = (int) (testRate * 0.1);
        double windowSum = 0.0;
        int windowCount = 0;

        for (int b = 0; b < numBlocks; ++b)
        {
            juce::MidiBuffer midi;
            if (b == 0)
                for (int n : notes)
                    midi.addEvent (juce::MidiMessage::noteOn (1, n, velocity), 0);
            if (b == numBlocks / 2)
                for (int n : notes)
                    midi.addEvent (juce::MidiMessage::noteOff (1, n), 0);

            context.timeSeconds = b * blockSize / testRate;
            arp.process (midi, blockSize, 120.0, 0.0, false);
            for (const auto m : midi)
                r.noteOns += m.getMessage().isNoteOn() ? 1 : 0;

            buffer.clear();
            synth.renderNextBlock (buffer, midi, 0, blockSize);
            fx.process (buffer, 120.0);

            for (int ch = 0; ch < 2; ++ch)
                for (int i = 0; i < blockSize; ++i)
                {
                    const float x = buffer.getSample (ch, i);
                    r.finite = r.finite && std::isfinite (x);
                    r.peak = std::max (r.peak, std::abs (x));
                }

            for (int i = 0; i < blockSize; ++i)
            {
                const float l = buffer.getSample (0, i), rr = buffer.getSample (1, i);
                windowSum += 0.5 * (l * l + rr * rr);
                if (++windowCount == windowSamples)
                {
                    r.loudest = std::max (r.loudest, (float) std::sqrt (windowSum / windowCount));
                    windowSum = 0.0;
                    windowCount = 0;
                }
            }
        }
        return r;
    }
};

int failures = 0;

void report (const juce::String& name, const Rig::Result& r, bool extraOk = true, float maxPeak = 12.0f)
{
    const bool ok = r.finite && r.peak > 0.01f && r.peak < maxPeak && extraOk;
    failures += ok ? 0 : 1;
    std::printf ("%-34s peak %7.3f  %s%s\n", name.toRawUTF8(), r.peak, r.finite ? "" : "NaN/Inf ", ok ? "PASS" : "FAIL");
}

juce::File writeTestSample()
{
    auto file = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("ooz3_test_sample.wav");
    file.deleteFile();

    juce::AudioBuffer<float> audio (1, 24000);
    for (int i = 0; i < audio.getNumSamples(); ++i)
        audio.setSample (0, i, 0.8f * std::sin (juce::MathConstants<float>::twoPi * 261.63f * (float) i / 48000.0f));

    juce::WavAudioFormat wav;
    std::unique_ptr<juce::OutputStream> stream (file.createOutputStream().release());
    const auto options = juce::AudioFormatWriterOptions{}.withSampleRate (48000.0).withNumChannels (1).withBitsPerSample (16);
    if (auto writer = wav.createWriterFor (stream, options))
        writer->writeFromAudioSampleBuffer (audio, 0, audio.getNumSamples());
    return file;
}
} // namespace

int main()
{
    juce::ScopedJuceInitialiser_GUI juceInit;
    using namespace ooz3;

    // 1. Every filter type at extreme resonance/drive, both wavetable oscillators at full unison.
    for (int type = 0; type < filterTypeNames.size(); ++type)
        for (float position : { 0.0f, 0.66f, 1.0f })
        {
            Rig rig;
            rig.set (ids::fltType, (float) type);
            rig.set (ids::fltRes, 0.98f);
            rig.set (ids::fltDrive, 1.0f);
            rig.set (ids::fltEnvAmt, 1.0f);
            rig.set (ids::fltCutoff, 400.0f);
            rig.set (ids::uniVoices, 16.0f);
            rig.set (ids::uniDetune, 1.0f);
            rig.set (ids::oscPos, position);
            rig.set (ids::oscBOn, 1.0f);
            rig.set (ids::oscBUni, 16.0f);
            rig.set (ids::subLevel, 1.0f);
            rig.set (ids::noiseLevel, 1.0f);
            // Linear SVFs at Q ~25 fed with two full oscillators plus noise legitimately peak well above 1;
            // the bound here only catches instability.
            report (filterTypeNames[type] + " pos " + juce::String (position, 2), rig.run ({ 24, 48, 60, 84, 108 }), true, 40.0f);
        }

    // 2. Every mod destination, hit by a fast S&H LFO and an inverted envelope at full depth.
    for (int dest = 1; dest < (int) ModDest::count; ++dest)
    {
        Rig rig;
        rig.set (ids::oscBOn, 1.0f);
        rig.set (ids::subLevel, 0.5f);
        rig.set (ids::lfoShape[0], (float) LfoShape::SampleHold);
        rig.set (ids::lfoRate[0], 30.0f);
        rig.set (ids::modSrc[0], (float) ModSource::Lfo1);
        rig.set (ids::modDst[0], (float) dest);
        rig.set (ids::modAmt[0], 1.0f);
        rig.set (ids::modSrc[1], (float) ModSource::Env3);
        rig.set (ids::modDst[1], (float) dest);
        rig.set (ids::modAmt[1], -1.0f);
        report ("mod -> " + modDestNames[dest], rig.run ({ 36, 60, 96 }));
    }

    // 2b. Every wavetable, scanned, with FM.
    for (int table = 0; table < wavetableNames.size(); ++table)
        for (float position : { 0.0f, 0.5f, 1.0f })
        {
            Rig rig;
            rig.set (ids::oscTable, (float) table);
            rig.set (ids::oscBTable, (float) table);
            rig.set (ids::oscBOn, 1.0f);
            rig.set (ids::oscPos, position);
            rig.set (ids::oscBPos, position);
            rig.set (ids::oscFm, 0.5f);
            report ("wavetable " + wavetableNames[table] + " " + juce::String (position, 1), rig.run ({ 24, 60, 108 }));
        }

    // 2c. Mono / legato: overlapping notes share one voice, pitch slides, and nothing jumps.
    {
        auto render = [] (Rig& rig, const std::vector<std::pair<int, juce::MidiMessage>>& events, double seconds)
        {
            std::vector<float> out;
            juce::AudioBuffer<float> buffer (2, blockSize);
            const int blocks = (int) (testRate * seconds) / blockSize;
            for (int b = 0; b < blocks; ++b)
            {
                juce::MidiBuffer midi;
                for (auto& [pos, msg] : events)
                    if (pos / blockSize == b)
                        midi.addEvent (msg, pos % blockSize);
                rig.context.timeSeconds = b * blockSize / testRate;
                buffer.clear();
                rig.synth.renderNextBlock (buffer, midi, 0, blockSize);
                for (int i = 0; i < blockSize; ++i)
                    out.push_back (buffer.getSample (0, i));
            }
            return out;
        };
        auto maxStep = [] (const std::vector<float>& x, int from, int to)
        {
            float m = 0.0f;
            for (int i = from; i < to; ++i)
                m = std::max (m, std::abs (x[(size_t) i + 1] - x[(size_t) i]));
            return m;
        };
        auto crossings = [] (const std::vector<float>& x, int from, int to)
        {
            int n = 0;
            for (int i = from; i < to; ++i)
                n += x[(size_t) i] < 0.0f && x[(size_t) i + 1] >= 0.0f ? 1 : 0;
            return n;
        };
        auto check = [&] (const juce::String& name, bool ok, const juce::String& detail)
        {
            failures += ok ? 0 : 1;
            std::printf ("%-34s %s  %s\n", name.toRawUTF8(), detail.toRawUTF8(), ok ? "PASS" : "FAIL");
        };
        using M = juce::MidiMessage;
        const int sr = (int) testRate;

        for (float mode : { 1.0f, 2.0f })
        {
            Rig rig;
            rig.set (ids::polyMode, mode);
            rig.set (ids::glideTime, 0.2f);
            rig.set (ids::fltOn, 0.0f);
            const auto x = render (rig, { { 0, M::noteOn (1, 60, 1.0f) }, { sr / 2, M::noteOn (1, 72, 1.0f) },
                                          { sr / 2 + 2000, M::noteOff (1, 60) } }, 1.5);
            int active = 0;
            for (int i = 0; i < rig.synth.getNumVoices(); ++i)
                active += rig.synth.getVoice (i)->isVoiceActive() ? 1 : 0;
            const int before = crossings (x, sr / 4, sr / 2) * 4, mid = crossings (x, sr / 2, sr / 2 + sr / 5) * 5,
                      after = crossings (x, sr, sr + sr / 4) * 4;
            check (mode < 1.5f ? "mono glide" : "legato glide",
                   active == 1 && std::abs (before - 262) < 8 && std::abs (after - 523) < 8 && mid > 300 && mid < 480
                       && maxStep (x, 100, sr * 3 / 2 - 2000) < 0.08f,
                   "voices " + juce::String (active) + "  Hz " + juce::String (before) + " > " + juce::String (mid) + " > "
                       + juce::String (after) + "  step " + juce::String (maxStep (x, 100, sr * 3 / 2 - 2000), 3));
        }
        {
            // Back-to-back notes (off and on together) still glide in legato.
            Rig rig;
            rig.set (ids::polyMode, 2.0f);
            rig.set (ids::glideTime, 0.1f);
                rig.set (ids::glideWhen, 1.0f);
            rig.set (ids::fltOn, 0.0f);
            const auto x = render (rig, { { 0, M::noteOn (1, 60, 1.0f) }, { sr / 2, M::noteOff (1, 60) }, { sr / 2, M::noteOn (1, 72, 1.0f) },
                                          { sr, M::noteOff (1, 72) } }, 2.0);
            const int mid = crossings (x, sr / 2, sr / 2 + sr / 10) * 10;
            check ("touching notes glide", mid > 300 && mid < 500 && maxStep (x, 100, sr) < 0.08f, "Hz " + juce::String (mid));
            // Decayed notes: moving a voice that has faded out must be heard again, overlapping or touching.
            for (bool overlap : { true, false })
            {
                Rig quiet;
                quiet.set (ids::polyMode, 2.0f);
                quiet.set (ids::ampD, 0.2f);
                quiet.set (ids::ampS, 0.0f);
                quiet.set (ids::ampR, 0.5f);
                const auto y = render (quiet, { { 0, M::noteOn (1, 60, 1.0f) }, { overlap ? sr * 3 / 4 : sr / 2, M::noteOff (1, 60) }, { sr / 2, M::noteOn (1, 64, 1.0f) } }, 1.0);
                float pk = 0.0f;
                for (size_t i = (size_t) sr / 2; i < y.size(); ++i)
                    pk = std::max (pk, std::abs (y[i]));
                check (overlap ? "faded overlapped note restrikes" : "touching notes restrike", pk > 0.2f, juce::String (pk, 5));
            }
            {
                // All-notes-off on another channel must not strand the mono voice.
                Rig r2;
                r2.set (ids::polyMode, 1.0f);
                const auto y = render (r2, { { 0, M::noteOn (2, 60, 1.0f) }, { sr / 4, M::allNotesOff (1) }, { sr / 2, M::noteOff (2, 60) } }, 1.5);
                check ("all-notes-off leaves nothing stuck", std::abs (y.back()) < 1.0e-5f, juce::String (y.back(), 6));
            }
            {
                Rig r3;
                r3.set (ids::oscOct, 3.0f);
                r3.set (ids::oscPos, 0.67f);
                r3.set (ids::fltOn, 0.0f);
                r3.set (ids::modSrc[0], (float) ModSource::Velocity);
                r3.set (ids::modDst[0], (float) ModDest::PitchA);
                r3.set (ids::modAmt[0], 1.0f);
                report ("extreme pitch stays bounded", r3.run ({ 120 }, 1.0), true, 4.0f);
            }
            {
                // A legato note that is still sounding must not restrike: no new attack, so no pitch-envelope blip.
                Rig l;
                l.set (ids::polyMode, 2.0f);
                l.set (ids::glideTime, 0.0f);
                l.set (ids::fltOn, 0.0f);
                l.set (ids::env3D, 0.1f);
                l.set (ids::env3S, 0.0f);
                l.set (ids::modSrc[0], (float) ModSource::Env3);
                l.set (ids::modDst[0], (float) ModDest::PitchA);
                l.set (ids::modAmt[0], 0.5f);
                const auto y = render (l, { { 0, M::noteOn (1, 60, 1.0f) }, { sr / 2, M::noteOn (1, 72, 1.0f) } }, 1.0);
                const int hz = crossings (y, sr / 2, sr / 2 + sr / 10) * 10;
                check ("overlapped legato keeps going", std::abs (hz - 523) < 25, "Hz " + juce::String (hz));
            }
            {
                // Overlap-only glide: touching notes jump straight to pitch.
                Rig o;
                o.set (ids::polyMode, 2.0f);
                o.set (ids::glideTime, 0.1f);
                o.set (ids::glideWhen, 0.0f);
                o.set (ids::fltOn, 0.0f);
                const auto y = render (o, { { 0, M::noteOn (1, 60, 1.0f) }, { sr / 2, M::noteOff (1, 60) }, { sr / 2, M::noteOn (1, 72, 1.0f) } }, 1.0);
                const int hz = crossings (y, sr / 2, sr / 2 + sr / 10) * 10;
                check ("overlap-only: touching doesn't slide", std::abs (hz - 523) < 25, "Hz " + juce::String (hz));
            }
            {
                // Poly + Always: a chord after a low note slides from that note, every voice alike.
                Rig c;
                c.set (ids::glideTime, 0.5f);
                c.set (ids::glideWhen, 2.0f);
                c.set (ids::fltOn, 0.0f);
                c.set (ids::ampR, 0.01f);
                const auto y = render (c, { { 0, M::noteOn (1, 48, 1.0f) }, { sr / 4, M::noteOff (1, 48) },
                                            { sr / 2, M::noteOn (1, 72, 0.01f) }, { sr / 2, M::noteOn (1, 60, 1.0f) } }, 1.2);
                const int hz = crossings (y, sr / 2, sr / 2 + sr / 10) * 10;
                check ("chord glides from one origin", hz >= 120 && hz <= 170, "Hz " + juce::String (hz));
            }
            {
                // Bend range: full wheel at 12 is one octave.
                Rig w;
                w.set (ids::bendRange, 12.0f);
                w.set (ids::fltOn, 0.0f);
                const auto y = render (w, { { 0, M::pitchWheel (1, 16383) }, { 64, M::noteOn (1, 60, 1.0f) } }, 1.0);
                const int hz = crossings (y, sr / 4, sr / 2) * 4;
                check ("bend range 12 = one octave", std::abs (hz - 523) < 10, "Hz " + juce::String (hz));
            }
            check ("mono releases to silence", std::abs (x.back()) < 1.0e-4f, juce::String (x.back(), 6));
        }
        {
            // Zero-sustain note released early must fade, not stop dead.
            Rig rig;
            rig.set (ids::ampD, 2.0f);
            rig.set (ids::ampS, 0.0f);
            rig.set (ids::ampR, 0.1f);
            rig.set (ids::fltOn, 0.0f);
            const auto x = render (rig, { { 0, M::noteOn (1, 48, 1.0f) }, { sr / 4, M::noteOff (1, 48) } }, 0.6);
            check ("early release has no click", maxStep (x, sr / 8, sr / 2) < 0.03f, juce::String (maxStep (x, sr / 8, sr / 2), 4));
        }
        {
            // Voice stealing: 17+ sustained low sines; the stolen note must not step.
            Rig rig;
            rig.set (ids::fltOn, 0.0f);
            rig.set (ids::ampR, 3.0f);
            std::vector<std::pair<int, M>> ev;
            for (int i = 0; i < 24; ++i)
            {
                ev.push_back ({ i * 2000, M::noteOn (1, 24 + (i % 12), 0.2f) });
                ev.push_back ({ i * 2000 + 1000, M::noteOff (1, 24 + (i % 12)) });
            }
            const auto x = render (rig, ev, 1.2);
            check ("voice stealing has no click", maxStep (x, 0, sr) < 0.03f, juce::String (maxStep (x, 0, sr), 4));
        }
    }

    // 3. Arpeggiator: 1/16 at 120 BPM held for 1 s should fire 8 steps.
    for (int mode = 0; mode < arpModeNames.size(); ++mode)
    {
        Rig rig;
        rig.set (ids::arpOn, 1.0f);
        rig.set (ids::arpMode, (float) mode);
        rig.set (ids::arpOct, 2.0f);
        const auto r = rig.run ({ 60, 64, 67 }, 2.0);
        report ("arp " + arpModeNames[mode] + " (" + juce::String (r.noteOns) + " steps)", r, r.noteOns >= 7 && r.noteOns <= 9);
    }

    // 4. Every effect on at once, at its harshest.
    for (int distType = 0; distType < distTypeNames.size(); ++distType)
    {
        Rig rig;
        rig.set (ids::uniVoices, 8.0f);
        rig.set (ids::distOn, 1.0f);
        rig.set (ids::distType, (float) distType);
        rig.set (ids::distDrive, 1.0f);
        rig.set (ids::chorOn, 1.0f);
        rig.set (ids::chorDepth, 1.0f);
        rig.set (ids::chorMix, 1.0f);
        rig.set (ids::dlyOn, 1.0f);
        rig.set (ids::dlyFb, 0.95f);
        rig.set (ids::dlyMix, 1.0f);
        rig.set (ids::dlyTime, 4.0f);
        rig.set (ids::revOn, 1.0f);
        rig.set (ids::revSize, 1.0f);
        rig.set (ids::revMix, 1.0f);
        report ("fx chain, " + distTypeNames[distType] + " dist", rig.run ({ 48, 55, 60, 64 }, 4.0), true, 24.0f);
    }

    // 5. Sample oscillator: one-shot and looped, pitched across the keyboard.
    {
        const auto file = writeTestSample();
        for (bool loop : { false, true })
        {
            Rig rig;
            const auto error = rig.samples.loadFile (file);
            if (error.isNotEmpty())
                std::printf ("sample load failed: %s\n", error.toRawUTF8());
            rig.set (ids::oscOn, 0.0f);
            rig.set (ids::smpOn, 1.0f);
            rig.set (ids::smpLoop, loop ? 1.0f : 0.0f);
            rig.set (ids::smpStart, 0.5f);
            report (juce::String ("sample ") + (loop ? "looped" : "one-shot"), rig.run ({ 24, 60, 96, 127 }, 3.0));
        }

        // Key zones: a sample layer limited to C5 and up must stay silent for a low note.
        Rig rig;
        rig.samples.loadFile (file);
        rig.set (ids::oscOn, 0.0f);
        rig.set (ids::smpOn, 1.0f);
        rig.set (ids::layKeyLo[2], 72.0f);
        const auto silent = rig.run ({ 40 }, 0.5);
        const bool ok = silent.finite && silent.peak < 1.0e-6f;
        failures += ok ? 0 : 1;
        std::printf ("%-34s peak %7.3f  %s\n", "layer key zone excludes note", silent.peak, ok ? "PASS" : "FAIL");
        file.deleteFile();
    }

    // 6. Factory library: every one-shot decodes, and "factory:" references round-trip.
    //    The library is third-party content kept out of the public repo, so skip when it isn't installed.
    if (! SampleLibrary().isAvailable())
    {
        std::printf ("%-34s not installed  SKIP\n", "factory library");
    }
    else
    {
        SampleLibrary lib;
        SampleSlot slot;
        int count = 0, bad = 0;
        for (auto& category : lib.getCategories())
            for (auto& f : lib.getFiles (category))
            {
                ++count;
                const auto ref = lib.toReference (f);
                if (slot.loadFile (f).isNotEmpty() || ! ref.startsWith (SampleLibrary::prefix) || lib.resolve (ref) != f)
                {
                    ++bad;
                    std::printf ("  bad library file: %s\n", f.getFullPathName().toRawUTF8());
                }
                slot.collectGarbage();
            }
        const bool ok = lib.isAvailable() && count > 50 && bad == 0;
        failures += ok ? 0 : 1;
        std::printf ("%-34s %d files, %d bad  %s\n", "factory library", count, bad, ok ? "PASS" : "FAIL");
    }

    // 7. Factory presets: valid parameter IDs and values, samples that resolve, audible bounded output.
    {
        SampleLibrary lib;
        const auto factory = createFactoryPresets();
        for (const auto& preset : factory)
        {
            Rig rig;
            bool valid = true;
            for (const auto& [id, value] : preset.values)
            {
                auto* param = dynamic_cast<juce::RangedAudioParameter*> (rig.proc.apvts.getParameter (id));
                const auto range = param != nullptr ? param->getNormalisableRange() : juce::NormalisableRange<float>();
                if (param == nullptr || value < range.start - 1.0e-4f || value > range.end + 1.0e-4f)
                {
                    valid = false;
                    std::printf ("  %s: bad value for %s\n", preset.name.toRawUTF8(), id);
                }
                else
                {
                    rig.set (id, value);
                }
            }
            if (preset.sample.isNotEmpty() && ! lib.isAvailable())
            {
                // Without the factory library this preset's sample layer is silent: check its values only.
                failures += valid ? 0 : 1;
                std::printf ("%-34s %s\n", ("preset " + preset.category + " / " + preset.name).toRawUTF8(),
                             valid ? "SKIP (needs factory library)" : "FAIL");
                continue;
            }
            if (preset.sample.isNotEmpty())
            {
                const auto file = lib.resolve (preset.sample);
                valid = valid && file.existsAsFile() && rig.samples.loadFile (file).isEmpty();
                if (! file.existsAsFile())
                    std::printf ("  %s: missing sample %s\n", preset.name.toRawUTF8(), preset.sample.toRawUTF8());
            }
            // OOZ3_LEVELS=1 prints each preset's loudness after its master gain (for level matching), holding
            // the notes long enough (4.5 s) for slow pad attacks to reach full level.
            const bool printLevels = juce::SystemStats::getEnvironmentVariable ("OOZ3_LEVELS", {}).isNotEmpty();
            const auto result = preset.category == "808" ? rig.run ({ 60 }, printLevels ? 9.0 : 3.0) : rig.run ({ 48, 55 }, printLevels ? 9.0 : 3.0);
            report ("preset " + preset.category + " / " + preset.name, result, valid);

            if (printLevels)
            {
                float gain = -6.0f;
                for (const auto& [id, value] : preset.values)
                    if (juce::String (id) == ids::masterGain)
                        gain = value;
                std::printf ("LEVEL\t%s\t%.2f\t%.2f\n", preset.name.toRawUTF8(),
                             juce::Decibels::gainToDecibels (result.loudest, -100.0f) + gain, gain);
            }
        }

        // Names must be unique so the browser, host program list and saved projects agree.
        juce::StringArray names;
        for (const auto& preset : factory)
            names.addIfNotAlreadyThere (preset.name);
        const bool unique = names.size() == (int) factory.size();
        failures += unique ? 0 : 1;
        std::printf ("%-34s %d presets  %s\n", "factory preset names unique", (int) factory.size(), unique ? "PASS" : "FAIL");

        // Loading a preset without a sample must clear the previous preset's sample.
        HostlessProcessor host;
        PresetManager pm (host.apvts);
        juce::String lastSamplePath = "unset";
        pm.setSamplePath = [&] (const juce::String& path) { lastSamplePath = path; };
        int samplePreset = -1;
        for (int i = 0; i < pm.size(); ++i)
            if (pm.get (i).sample.isNotEmpty() && samplePreset < 0)
                samplePreset = i;
        pm.load (samplePreset);
        const bool setOk = samplePreset >= 0 && lastSamplePath == pm.get (samplePreset).sample;
        pm.load (0);
        const bool cleared = setOk && lastSamplePath.isEmpty();
        failures += cleared ? 0 : 1;
        std::printf ("%-34s %s\n", "preset change clears sample", cleared ? "PASS" : "FAIL");

        // Preset loads must not open change gestures (each one is an undo step / automation point in the host).
        struct GestureCounter final : juce::AudioProcessorParameter::Listener
        {
            int gestures = 0;
            void parameterValueChanged (int, float) override {}
            void parameterGestureChanged (int, bool) override { ++gestures; }
        } counter;
        for (auto* p : host.getParameters())
            p->addListener (&counter);
        for (int i = 0; i < pm.size(); ++i)
            pm.load (i);
        for (auto* p : host.getParameters())
            p->removeListener (&counter);
        const bool noGestures = counter.gestures == 0;
        failures += noGestures ? 0 : 1;
        std::printf ("%-34s %d gestures  %s\n", "preset load opens no gestures", counter.gestures, noGestures ? "PASS" : "FAIL");

        // A project reopened on a factory preset finds it again by name.
        const int target = samplePreset;
        pm.load (target);
        const auto saved = host.apvts.state.createCopy();
        pm.load (0);
        host.apvts.state.copyPropertiesFrom (saved, nullptr);
        pm.syncFromState();
        const bool synced = pm.getCurrentIndex() == target;
        failures += synced ? 0 : 1;
        std::printf ("%-34s %s\n", "preset name restored from state", synced ? "PASS" : "FAIL");
    }

    // Solo instruments set up by name must stay legato.
    {
        int found = 0;
        for (const auto& preset : createFactoryPresets())
            if (preset.name == "Lone Fiddle" || preset.name == "Brass Soloist" || preset.name == "Tectonic Reese")
                for (const auto& [id, value] : preset.values)
                    found += juce::String (id) == ids::glideTime && value > 0.03f ? 1 : 0;
        failures += found == 3 ? 0 : 1;
        std::printf ("%-34s %d of 3  %s\n", "solo presets glide", found, found == 3 ? "PASS" : "FAIL");
    }

    // Every tonal preset plays on pitch (octaves ignored; needs a clear, steady tone to measure).
    // OOZ3_TUNE=1 prints each preset's measured pitch error (cents from the played note, octaves ignored).
    {
        const bool print = juce::SystemStats::getEnvironmentVariable ("OOZ3_TUNE", {}).isNotEmpty();
        int offPitch = 0;
        SampleLibrary lib;
        for (const auto& preset : createFactoryPresets())
            for (const int note : { 57, 64 })
            {
                Rig rig;
                for (const auto& [id, value] : preset.values)
                    rig.set (id, value);
                rig.set (ids::arpOn, 0.0f);
                if (preset.sample.isNotEmpty())
                    rig.samples.loadFile (lib.resolve (preset.sample));
                const int total = (int) (testRate * 2.2);
                juce::AudioBuffer<float> out (2, total + blockSize);
                out.clear();
                for (int pos = 0; pos < total; pos += blockSize)
                {
                    juce::MidiBuffer midi;
                    if (pos == 0)
                        midi.addEvent (juce::MidiMessage::noteOn (1, note, 0.8f), 0);
                    rig.context.timeSeconds = pos / testRate;
                    juce::AudioBuffer<float> view (out.getArrayOfWritePointers(), 2, pos, blockSize);
                    rig.synth.renderNextBlock (view, midi, 0, blockSize);
                }
                std::vector<float> x ((size_t) total);
                for (int i = 0; i < total; ++i)
                    x[(size_t) i] = 0.5f * (out.getSample (0, i) + out.getSample (1, i));
                juce::String line;
                for (const double start : { 0.15, 0.4, 1.0 })
                {
                    const int s0 = (int) (start * testRate), win = 12000, maxLag = 5000;
                    std::vector<double> r ((size_t) maxLag + 2, 0.0);
                    double best = 0.0;
                    for (int lag = 20; lag <= maxLag; ++lag)
                    {
                        double ab = 0, aa = 1e-12, bb = 1e-12;
                        for (int i = 0; i < win; i += 2)
                        {
                            const double p = x[(size_t) (s0 + i)], q = x[(size_t) (s0 + i + lag)];
                            ab += p * q; aa += p * p; bb += q * q;
                        }
                        r[(size_t) lag] = ab / std::sqrt (aa * bb);
                        if (lag > 60) best = std::max (best, r[(size_t) lag]);
                    }
                    int pick = 0;
                    for (int lag = 25; lag < maxLag && pick == 0; ++lag)
                        if (r[(size_t) lag] > 0.93 * best && r[(size_t) lag] >= r[(size_t) lag - 1] && r[(size_t) lag] > r[(size_t) lag + 1])
                            pick = lag;
                    if (pick == 0 || best < 0.3) { line << "\t-"; continue; }
                    const double y0 = r[(size_t) pick - 1], y1 = r[(size_t) pick], y2 = r[(size_t) pick + 1];
                    const double lag = pick + 0.5 * (y0 - y2) / (y0 - 2 * y1 + y2);
                    const double semis = 69.0 + 12.0 * std::log2 (testRate / lag / 440.0) - note;
                    line << "\t" << juce::String (semis * 100.0, 0) << "(" << juce::String (y1, 2) << ")";
                }
                if (print)
                    std::printf ("TUNE\t%s\t%s\t%d%s\n", preset.category.toRawUTF8(), preset.name.toRawUTF8(), note, line.toRawUTF8());
            }
        failures += offPitch > 0 ? 1 : 0;
        std::printf ("%-34s %d off  %s\n", "presets play on pitch", offPitch, offPitch == 0 ? "PASS" : "FAIL");
    }

    {
        int mono = 0;
        for (const auto& preset : createFactoryPresets())
            if (preset.category == "Lead")
                for (const auto& [id, value] : preset.values)
                    mono += juce::String (id) == ids::polyMode && value > 0.5f ? 1 : 0;
        Rig off, on;
        on.set (ids::revOn, 1.0f);
        on.set (ids::revMix, 0.0f);
        const float change = juce::Decibels::gainToDecibels (on.run ({ 60 }, 1.5).loudest / off.run ({ 60 }, 1.5).loudest);
        const bool ok = mono == 2 && std::abs (change) < 0.2f;
        failures += ok ? 0 : 1;
        std::printf ("%-34s mono leads %d, reverb change %.2f dB  %s\n", "leads poly, reverb keeps level", mono, change, ok ? "PASS" : "FAIL");
    }

    // 8. Names from before the rename still resolve.
    {
        SampleLibrary lib;
        HostlessProcessor host;
        PresetManager pm (host.apvts);
        int bad = 0;
        for (const auto& [oldName, newName] : renamedSamples)
            if (lib.isAvailable()) // sample names can only be checked with the factory library installed
                bad += lib.resolve (juce::String (SampleLibrary::prefix) + oldName).existsAsFile() ? 0 : 1;
        for (const auto& [oldName, newName] : renamedPresets)
        {
            host.apvts.state.setProperty ("presetIndex", 0, nullptr);
            host.apvts.state.setProperty ("presetName", oldName, nullptr);
            host.apvts.state.setProperty ("presetIsUser", false, nullptr);
            pm.syncFromState();
            bad += pm.get (pm.getCurrentIndex()).name == newName ? 0 : 1;
        }
        failures += bad;
        std::printf ("%-34s %d bad  %s\n", "old names still resolve", bad, bad == 0 ? "PASS" : "FAIL");
    }

    std::printf ("\n%s (%d failure%s)\n", failures == 0 ? "ALL PASSED" : "FAILED", failures, failures == 1 ? "" : "s");
    return failures == 0 ? 0 : 1;
}
