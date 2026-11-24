#include "SynthVoice.h"

namespace ooz3
{
namespace
{
    constexpr float pitchModRange = 24.0f;   // semitones at 100% amount
    constexpr float cutoffModRange = 8.0f;   // octaves at 100% amount
    constexpr float lfoRateModRange = 4.0f;  // octaves at 100% amount

    float clamp01 (float v) noexcept { return juce::jlimit (0.0f, 1.0f, v); }

    /** Balance-style pan: centre leaves both sides untouched, never boosts. */
    void panGains (float pan, float& l, float& r) noexcept
    {
        l = std::min (1.0f, 1.0f - pan);
        r = std::min (1.0f, 1.0f + pan);
    }

    struct Unison
    {
        int count = 1;
        std::array<double, SynthVoice::maxUnison> inc {};
        std::array<int, SynthVoice::maxUnison> mip {};
        std::array<float, SynthVoice::maxUnison> gainL {}, gainR {};
        float gain = 1.0f;

        void setup (int numVoices, float detune, float width, double midiNote, double sampleRate)
        {
            count = juce::jlimit (1, SynthVoice::maxUnison, numVoices);
            const float maxCents = 50.0f * clamp01 (detune);
            float power = 0.0f;

            for (int i = 0; i < count; ++i)
            {
                const float spread = count == 1 ? 0.0f : 2.0f * (float) i / (float) (count - 1) - 1.0f;
                // Voices bunch towards the true pitch, and the outer ones are quieter, so a wide sound still reads in tune.
                const float shaped = std::copysign (std::pow (std::abs (spread), 1.5f), spread);
                const double freq = 440.0 * std::pow (2.0, (midiNote + shaped * maxCents * 0.01 - 69.0) / 12.0);
                inc[(size_t) i] = freq / sampleRate;
                mip[(size_t) i] = WavetableBank::levelForIncrement (inc[(size_t) i]);

                // Pairs swap sides, so neither ear hears only the sharp or only the flat half.
                const float side = std::min (i, count - 1 - i) % 2 == 0 ? spread : -spread;
                const float level = 1.0f - 0.35f * std::abs (spread);
                const float angle = (side * width + 1.0f) * juce::MathConstants<float>::pi * 0.25f;
                gainL[(size_t) i] = level * std::cos (angle);
                gainR[(size_t) i] = level * std::sin (angle);
                power += level * level;
            }

            // sqrt2 restores unity for a centred voice after equal-power panning.
            gain = juce::MathConstants<float>::sqrt2 / std::sqrt (power);
        }
    };
}

SynthVoice::SynthVoice (const ParamRefs& params, const WavetableBank& wavetables, const SampleSlot& sampleSlot,
                        const VoiceContext& context)
    : p (params), bank (wavetables), samples (sampleSlot), ctx (context)
{
}

void SynthVoice::prepare (double sampleRate)
{
    sr = sampleRate;
    residualCoef = std::exp (-1.0f / (0.003f * (float) sampleRate));
    ampEnv.setSampleRate (sampleRate);
    filterEnv.setSampleRate (sampleRate);
    modEnv.setSampleRate (sampleRate);
    resetFilters();
}

void SynthVoice::updateEnvelopes()
{
    ampEnv.setParameters (p.ampA->load(), p.ampD->load(), p.ampS->load(), p.ampR->load());
    filterEnv.setParameters (p.fenvA->load(), p.fenvD->load(), p.fenvS->load(), p.fenvR->load());
    modEnv.setParameters (p.env3A->load(), p.env3D->load(), p.env3S->load(), p.env3R->load());
}

void SynthVoice::resetFilters()
{
    for (int ch = 0; ch < 2; ++ch)
    {
        svfA[ch].reset();
        svfB[ch].reset();
        ladder[ch].reset();
    }
}

double SynthVoice::lfoFrequency (int i, float rateModOctaves) const noexcept
{
    const bool sync = p.lfoSync[(size_t) i]->load() > 0.5f;
    const double base = sync ? (ctx.bpm / 60.0) / syncRateBeats ((int) p.lfoSyncRate[(size_t) i]->load())
                             : (double) p.lfoRate[(size_t) i]->load();
    return juce::jlimit (0.001, 200.0, base * std::exp2 ((double) (rateModOctaves * lfoRateModRange)));
}

void SynthVoice::startLfos()
{
    for (int i = 0; i < numLfos; ++i)
    {
        const auto idx = (size_t) i;
        if (p.lfoRetrig[idx]->load() > 0.5f)
        {
            lfoPhase[idx] = 0.0;
        }
        else
        {
            // Free-running: derive the phase from a shared clock so every voice's LFO lines up.
            const bool sync = p.lfoSync[idx]->load() > 0.5f;
            const double cycles = sync && ctx.hostPlaying ? ctx.ppq / syncRateBeats ((int) p.lfoSyncRate[idx]->load())
                                                          : ctx.timeSeconds * lfoFrequency (i, 0.0f);
            lfoPhase[idx] = cycles - std::floor (cycles);
        }

        lfoHeld[idx] = random.nextFloat() * 2.0f - 1.0f;
        lfoRateMod[idx] = 0.0f;
    }
}

float SynthVoice::lfoValue (int i) noexcept
{
    const auto ph = (float) lfoPhase[(size_t) i];
    switch (static_cast<LfoShape> ((int) p.lfoShape[(size_t) i]->load()))
    {
        case LfoShape::Sine:       return std::sin (juce::MathConstants<float>::twoPi * ph);
        case LfoShape::Triangle:
        {
            const float t = ph + 0.25f - std::floor (ph + 0.25f);
            return 1.0f - 4.0f * std::abs (t - 0.5f);
        }
        case LfoShape::SawUp:      return 2.0f * ph - 1.0f;
        case LfoShape::SawDown:    return 1.0f - 2.0f * ph;
        case LfoShape::Square:     return ph < 0.5f ? 1.0f : -1.0f;
        case LfoShape::SampleHold: return lfoHeld[(size_t) i];
    }
    return 0.0f;
}

void SynthVoice::startNote (int midiNote, float vel, juce::SynthesiserSound*, int pitchWheel)
{
    note = midiNote;
    velocity = smoothedVelocity = vel;
    startGlide (ctx.glideFrom);
    lastSampleL = lastSampleR = sampleResidualL = sampleResidualR = 0.0f;
    if (ctx.monitor != nullptr)
        ctx.monitor->owner.store (this);
    noteRandom = random.nextFloat() * 2.0f - 1.0f;
    bend = bendAmount (pitchWheel);
    smoothedCutoff = p.fltCutoff->load();
    oscA.smoothedPos = p.oscPos->load();
    oscB.smoothedPos = p.oscBPos->load();

    // A single voice starts at phase 0 for a consistent attack; unison voices get random phases
    // so they don't all line up and "flange" on the attack.
    const bool uniA = (int) p.uniVoices->load() > 1;
    const bool uniB = (int) p.oscBUni->load() > 1;
    for (auto& ph : oscA.phases) ph = uniA ? random.nextDouble() : 0.0;
    for (auto& ph : oscB.phases) ph = uniB ? random.nextDouble() : 0.0;
    subPhase = 0.0;
    fmDepth = p.oscFm->load();

    updateZones (midiNote, vel);
    startSample();

    startLfos();

    if (! ampEnv.isActive())
        resetFilters();

    updateEnvelopes();
    ampEnv.noteOn();
    filterEnv.noteOn();
    modEnv.noteOn();
    lastFilterEnv = lastModEnv = 0.0f;
    firstChunk = true;
}

void SynthVoice::updateZones (int midiNote, float vel)
{
    const int vel127 = juce::jlimit (1, 127, juce::roundToInt (vel * 127.0f));
    for (size_t i = 0; i < (size_t) numLayers; ++i)
        inZone[i] = midiNote >= (int) p.layKeyLo[i]->load() && midiNote <= (int) p.layKeyHi[i]->load()
                    && vel127 >= (int) p.layVelLo[i]->load() && vel127 <= (int) p.layVelHi[i]->load();
}

void SynthVoice::startSample()
{
    samples.tryGet (sample); // keeps the previous sample if a swap is in progress
    sampleFinished = sample == nullptr;
    if (sample != nullptr)
    {
        samplePos = std::floor (p.smpStart->load() * (float) sample->length);
        sampleLoopStart = samplePos;
    }
}

void SynthVoice::startGlide (double from)
{
    const double seconds = p.glideTime->load();
    if (from >= 0.0 && seconds > 0.0005)
    {
        pitch = from;
        glideStep = (note - pitch) / (seconds * sr);
    }
    else
    {
        pitch = note;
        glideStep = 0.0;
    }
}

bool SynthVoice::isAudible() const noexcept
{
    // Still rising counts as audible.
    if (ampEnv.getStage() != Envelope::Stage::Attack && ampEnv.getValue() < 0.01f)
        return false;

    // `ramp` holds the levels really being heard, modulation included.
    const float oscillators = std::max ({ ramp.levelA, ramp.levelB, ramp.sub, ramp.noise });
    const bool hasSample = inZone[2] && p.smpOn->load() > 0.5f && sample != nullptr;

    // When a one-shot is the loudest layer, the note is over once it ends, even if a quieter layer carries on.
    if (hasSample && p.smpLevel->load() > oscillators)
        return ! sampleFinished;
    return oscillators > 0.001f;
}

void SynthVoice::moveTo (int midiNote, float vel, bool retrigger, bool glide)
{
    note = midiNote;
    velocity = vel;
    startGlide (glide ? pitch : -1.0);
    updateZones (midiNote, vel);
    if (ctx.monitor != nullptr)
        ctx.monitor->owner.store (this);

    if (retrigger || ampEnv.isReleasing())
    {
        // Envelopes restart from wherever they are, so the sound swells rather than jumps.
        updateEnvelopes();
        ampEnv.noteOn();
        filterEnv.noteOn();
        modEnv.noteOn();
    }

    if (retrigger)
    {
        noteRandom = random.nextFloat() * 2.0f - 1.0f;
        startLfos();
        // The sample starts over; its old tail fades out underneath.
        sampleResidualL += lastSampleL;
        sampleResidualR += lastSampleR;
        startSample();
    }
}

void SynthVoice::stopNote (float, bool allowTailOff)
{
    if (allowTailOff)
    {
        ampEnv.noteOff();
        filterEnv.noteOff();
        modEnv.noteOff();
    }
    else
    {
        // Stolen or silenced: let the last output level fade over a few milliseconds instead of clicking.
        if (ampEnv.isActive())
        {
            residualL += lastL;
            residualR += lastR;
        }
        lastL = lastR = 0.0f;
        ampEnv.reset();
        filterEnv.reset();
        modEnv.reset();
        clearCurrentNote();
    }
}

void SynthVoice::pitchWheelMoved (int value)
{
    bend = bendAmount (value);
}

float SynthVoice::filterChannel (int ch, float x, float g, float res, int type) noexcept
{
    const auto ft = static_cast<FilterType> (type);

    if (ft == FilterType::Ladder12 || ft == FilterType::Ladder24)
    {
        const float k = res * 3.9f;
        const float G = g / (1.0f + g);
        return ladder[ch].process (x * (1.0f + 0.5f * k), G, k, ft == FilterType::Ladder12 ? 2 : 4);
    }

    const float k = 2.0f - 1.96f * res; // 1/Q: 2 (no resonance) down to 0.04
    float lo, bp, hi;
    svfA[ch].process (x, g, k, lo, bp, hi);

    switch (ft)
    {
        case FilterType::LP12:  return lo;
        case FilterType::HP12:  return hi;
        case FilterType::BP12:  return bp * k;
        case FilterType::Notch: return lo + hi;
        case FilterType::LP24:  svfB[ch].process (lo, g, std::max (k, 1.0f), lo, bp, hi); return lo;
        case FilterType::HP24:
        {
            float lo2, bp2, hi2;
            svfB[ch].process (hi, g, std::max (k, 1.0f), lo2, bp2, hi2);
            return hi2;
        }
        default: return lo;
    }
}

void SynthVoice::renderNextBlock (juce::AudioBuffer<float>& output, int startSample, int numSamples)
{
    float* outL = output.getWritePointer (0);
    float* outR = output.getNumChannels() > 1 ? output.getWritePointer (1) : nullptr;

    if (std::abs (residualL) + std::abs (residualR) > 1.0e-6f)
    {
        for (int i = startSample; i < startSample + numSamples; ++i)
        {
            outL[i] += outR != nullptr ? residualL : 0.5f * (residualL + residualR);
            if (outR != nullptr)
                outR[i] += residualR;
            residualL *= residualCoef;
            residualR *= residualCoef;
        }
    }
    else
    {
        residualL = residualR = 0.0f;
    }

    if (! isVoiceActive())
        return;

    updateEnvelopes();

    for (int done = 0; done < numSamples;)
    {
        const int n = std::min (controlRate, numSamples - done);
        renderChunk (outL, outR, startSample + done, n);
        done += n;

        if (! ampEnv.isActive())
            break;
    }

    if (! ampEnv.isActive())
    {
        clearCurrentNote();
        resetFilters();
        sample = nullptr;
        lastL = lastR = 0.0f;
        if (ctx.monitor != nullptr && ctx.monitor->owner.load() == this)
            ctx.monitor->active.store (false);
    }
}

void SynthVoice::renderChunk (float* outL, float* outR, int start, int n)
{
    using S = ModSource;
    using D = ModDest;

    // ---- Modulation sources (sampled once per chunk) --------------------------------------------
    std::array<float, (size_t) S::count> src {};
    src[(size_t) S::Lfo1] = lfoValue (0);
    src[(size_t) S::Lfo2] = lfoValue (1);
    src[(size_t) S::Env2] = lastFilterEnv;
    src[(size_t) S::Env3] = lastModEnv;
    src[(size_t) S::Velocity] = velocity;
    src[(size_t) S::ModWheel] = ctx.modWheel;
    src[(size_t) S::KeyTrack] = (float) (pitch - 60.0) / 60.0f;
    src[(size_t) S::Aftertouch] = ctx.aftertouch;
    src[(size_t) S::Random] = noteRandom;

    for (int i = 0; i < numLfos; ++i)
    {
        auto& ph = lfoPhase[(size_t) i];
        ph += lfoFrequency (i, lfoRateMod[(size_t) i]) * n / sr;
        if (ph >= 1.0)
        {
            ph -= std::floor (ph);
            lfoHeld[(size_t) i] = random.nextFloat() * 2.0f - 1.0f;
        }
    }

    // ---- Mod matrix ------------------------------------------------------------------------------
    std::array<float, (size_t) D::count> mod {};
    for (size_t i = 0; i < (size_t) numModSlots; ++i)
    {
        const int s = (int) p.modSrc[i]->load();
        const int d = (int) p.modDst[i]->load();
        if (s > 0 && d > 0 && s < (int) S::count && d < (int) D::count)
            mod[(size_t) d] += p.modAmt[i]->load() * src[(size_t) s];
    }
    auto m = [&mod] (D d) { return mod[(size_t) d]; };

    lfoRateMod[0] = m (D::Lfo1Rate);
    lfoRateMod[1] = m (D::Lfo2Rate);

    // ---- Layer state and ramp targets ------------------------------------------------------------
    const bool onA = inZone[0] && p.oscOn->load() > 0.5f;
    const bool onB = inZone[1] && p.oscBOn->load() > 0.5f;
    const bool onS = inZone[2] && p.smpOn->load() > 0.5f && sample != nullptr && ! sampleFinished;

    Ramped target;
    target.levelA = onA ? clamp01 (p.oscLevel->load() + m (D::LevelA)) : 0.0f;
    target.sub = onA ? clamp01 (p.subLevel->load() + m (D::SubLevel)) : 0.0f;
    target.noise = onA ? clamp01 (p.noiseLevel->load() + m (D::NoiseLevel)) : 0.0f;
    target.levelB = onB ? clamp01 (p.oscBLevel->load() + m (D::LevelB)) : 0.0f;
    target.sample = onS ? clamp01 (p.smpLevel->load() + m (D::SampleLevel)) : 0.0f;
    target.amp = juce::jlimit (0.0f, 2.0f, 1.0f + m (D::Amp));
    target.pan = juce::jlimit (-1.0f, 1.0f, m (D::Pan));
    target.cutoffOct = cutoffModRange * m (D::Cutoff);

    if (firstChunk)
    {
        ramp = target;
        firstChunk = false;
    }

    const float invN = 1.0f / (float) n;
    const Ramped step { (target.levelA - ramp.levelA) * invN, (target.levelB - ramp.levelB) * invN,
                        (target.sub - ramp.sub) * invN,       (target.noise - ramp.noise) * invN,
                        (target.sample - ramp.sample) * invN, (target.amp - ramp.amp) * invN,
                        (target.pan - ramp.pan) * invN,       (target.cutoffOct - ramp.cutoffOct) * invN };

    const bool runA = target.levelA > 0.0f || ramp.levelA > 0.0f;
    const bool runSub = target.sub > 0.0f || ramp.sub > 0.0f;
    const bool runNoise = target.noise > 0.0f || ramp.noise > 0.0f;
    const bool runB = target.levelB > 0.0f || ramp.levelB > 0.0f;
    const bool runS = sample != nullptr && ! sampleFinished && (target.sample > 0.0f || ramp.sample > 0.0f);

    // ---- Pitch ---------------------------------------------------------------------------------
    if (glideStep != 0.0)
    {
        pitch += glideStep * n;
        if ((glideStep > 0.0 && pitch >= note) || (glideStep < 0.0 && pitch <= note))
        {
            pitch = note;
            glideStep = 0.0;
        }
    }

    const float width = p.uniWidth->load();
    const double bendSemis = bend * p.bendRange->load();
    const double noteA = pitch + 12.0 * p.oscOct->load() + p.oscSemi->load() + 0.01 * p.oscFine->load() + bendSemis
                         + pitchModRange * m (D::PitchA);
    const double noteB = pitch + 12.0 * p.oscBOct->load() + p.oscBSemi->load() + 0.01 * p.oscBFine->load() + bendSemis
                         + pitchModRange * m (D::PitchB);

    Unison uniA, uniB;
    if (runA)
        uniA.setup ((int) p.uniVoices->load(), p.uniDetune->load() + m (D::Detune), width, noteA, sr);
    const float fm = runA ? clamp01 (p.oscFm->load() + m (D::OscFm)) : 0.0f;
    const bool runFm = runA && (fm > 0.0f || fmDepth > 0.0001f);
    if (runB || runFm)
        uniB.setup ((int) p.oscBUni->load(), p.oscBDetune->load() + m (D::Detune), width, noteB, sr);

    const float posA = clamp01 (p.oscPos->load() + m (D::PositionA));
    const float posB = clamp01 (p.oscBPos->load() + m (D::PositionB));

    const double subNote = noteA + 12.0 * p.subOct->load();
    const double subInc = 440.0 * std::pow (2.0, (subNote - 69.0) / 12.0) / sr;
    const int subMip = WavetableBank::levelForIncrement (subInc);

    double sampleInc = 0.0;
    const bool sampleLoop = p.smpLoop->load() > 0.5f;
    if (sample != nullptr)
    {
        const double semis = pitch - p.smpRoot->load() + p.smpTune->load() + 0.01 * p.smpFine->load() + bendSemis + pitchModRange * m (D::SamplePitch);
        sampleInc = std::exp2 (semis / 12.0) * sample->sampleRate / sr;
    }

    const int tableA = juce::jlimit (0, bank.getNumTables() - 1, (int) p.oscTable->load());
    const int tableB = juce::jlimit (0, bank.getNumTables() - 1, (int) p.oscBTable->load());

    float panL[numLayers], panR[numLayers];
    for (int i = 0; i < numLayers; ++i)
        panGains (p.layPan[(size_t) i]->load(), panL[i], panR[i]);

    // ---- Filter settings -------------------------------------------------------------------------
    const bool filterOn = p.fltOn->load() > 0.5f;
    const int filterType = (int) p.fltType->load();
    const float cutoffTarget = p.fltCutoff->load();
    const float res = clamp01 (p.fltRes->load() + m (D::Resonance));
    const float drive = clamp01 (p.fltDrive->load() + m (D::Drive));
    const float envAmt = p.fltEnvAmt->load();
    const float keyTrackOct = p.fltKeyTrk->load() * (float) (pitch - 60.0) / 12.0f;
    const float maxCutoff = (float) std::min (20000.0, sr * 0.45);
    const float driveGain = 1.0f + drive * 9.0f;
    const float driveNorm = 1.0f / std::tanh (driveGain);

    if (ctx.monitor != nullptr && ctx.monitor->owner.load() == this)
        publish (mod, posA, posB, juce::jlimit (20.0f, maxCutoff, cutoffTarget * std::exp2 (envAmt * 8.0f * lastFilterEnv + target.cutoffOct + keyTrackOct)));

    // ---- Render ----------------------------------------------------------------------------------
    for (int s = 0; s < n; ++s)
    {
        const float ampValue = ampEnv.getNextSample();
        const float fenv = filterEnv.getNextSample();
        lastModEnv = modEnv.getNextSample();
        lastFilterEnv = fenv;

        float aL = 0.0f, aR = 0.0f, bL = 0.0f, bR = 0.0f, sL = 0.0f, sR = 0.0f;

        // Osc B first: it can modulate Osc A's phase.
        float modulator = 0.0f;
        if (runB || runFm)
        {
            oscB.smoothedPos += (posB - oscB.smoothedPos) * 0.01f;
            float l = 0.0f, r = 0.0f;
            const int count = runB ? uniB.count : 1;
            for (int i = 0; i < count; ++i)
            {
                const auto u = (size_t) i;
                const float v = bank.lookup (tableB, oscB.smoothedPos, uniB.mip[u], oscB.phases[u]);
                oscB.phases[u] += uniB.inc[u];
                if (oscB.phases[u] >= 1.0) oscB.phases[u] -= std::floor (oscB.phases[u]);
                if (i == 0) modulator = v;
                l += v * uniB.gainL[u];
                r += v * uniB.gainR[u];
            }
            const float g = uniB.gain * ramp.levelB;
            bL = l * g;
            bR = r * g;
        }
        fmDepth += (fm - fmDepth) * 0.005f;
        const double fmPhase = runFm ? (double) (modulator * fmDepth * fmDepth * 1.5f) : 0.0;

        if (runA)
        {
            oscA.smoothedPos += (posA - oscA.smoothedPos) * 0.01f;
            float l = 0.0f, r = 0.0f;
            for (int i = 0; i < uniA.count; ++i)
            {
                const auto u = (size_t) i;
                double ph = oscA.phases[u] + fmPhase;
                ph -= std::floor (ph);
                const float v = bank.lookup (tableA, oscA.smoothedPos, uniA.mip[u], ph);
                oscA.phases[u] += uniA.inc[u];
                if (oscA.phases[u] >= 1.0) oscA.phases[u] -= std::floor (oscA.phases[u]);
                l += v * uniA.gainL[u];
                r += v * uniA.gainR[u];
            }
            const float g = uniA.gain * ramp.levelA;
            aL += l * g;
            aR += r * g;
        }

        if (runSub)
        {
            const float v = bank.lookup (0, 0.0f, subMip, subPhase) * ramp.sub;
            subPhase += subInc;
            if (subPhase >= 1.0) subPhase -= std::floor (subPhase);
            aL += v;
            aR += v;
        }

        if (runNoise)
        {
            const float v = (random.nextFloat() * 2.0f - 1.0f) * 0.5f * ramp.noise;
            aL += v;
            aR += v;
        }

        if (runS && ! sampleFinished)
        {
            const int i0 = (int) samplePos;
            const float frac = (float) (samplePos - i0);
            const float* srcL = sample->audio.getReadPointer (0);
            const float* srcR = sample->audio.getReadPointer (1);
            sL = (srcL[i0] + frac * (srcL[i0 + 1] - srcL[i0])) * ramp.sample;
            sR = (srcR[i0] + frac * (srcR[i0 + 1] - srcR[i0])) * ramp.sample;

            samplePos += sampleInc;
            if (samplePos >= sample->length)
            {
                const double loopLength = sample->length - sampleLoopStart;
                if (sampleLoop && loopLength >= 2.0)
                    samplePos = sampleLoopStart + std::fmod (samplePos - sampleLoopStart, loopLength);
                else
                    sampleFinished = true;
            }
        }

        lastSampleL = sL;
        lastSampleR = sR;
        if (sampleResidualL != 0.0f || sampleResidualR != 0.0f)
        {
            sL += sampleResidualL;
            sR += sampleResidualR;
            sampleResidualL = std::abs (sampleResidualL) > 1.0e-6f ? sampleResidualL * residualCoef : 0.0f;
            sampleResidualR = std::abs (sampleResidualR) > 1.0e-6f ? sampleResidualR * residualCoef : 0.0f;
        }

        float l = aL * panL[0] + bL * panL[1] + sL * panL[2];
        float r = aR * panR[0] + bR * panR[1] + sR * panR[2];

        if (filterOn)
        {
            if (drive > 0.001f)
            {
                l = std::tanh (l * driveGain) * driveNorm;
                r = std::tanh (r * driveGain) * driveNorm;
            }

            smoothedCutoff += (cutoffTarget - smoothedCutoff) * 0.005f;
            const float fc = juce::jlimit (20.0f, maxCutoff,
                                           smoothedCutoff * std::exp2 (envAmt * 8.0f * fenv + ramp.cutoffOct + keyTrackOct));
            const float g = std::tan (juce::MathConstants<float>::pi * fc / (float) sr);

            l = filterChannel (0, l, g, res, filterType);
            r = filterChannel (1, r, g, res, filterType);
        }

        float pl, pr;
        panGains (ramp.pan, pl, pr);
        smoothedVelocity += (velocity - smoothedVelocity) * 0.004f;
        const float gain = ampValue * smoothedVelocity * ramp.amp;
        lastL = l * gain * pl;
        lastR = r * gain * pr;

        if (outR != nullptr)
        {
            outL[start + s] += lastL;
            outR[start + s] += lastR;
        }
        else
        {
            outL[start + s] += 0.5f * (lastL + lastR);
        }

        ramp.levelA += step.levelA; ramp.levelB += step.levelB; ramp.sub += step.sub; ramp.noise += step.noise;
        ramp.sample += step.sample; ramp.amp += step.amp; ramp.pan += step.pan; ramp.cutoffOct += step.cutoffOct;
    }

    ramp = target; // remove float drift
}

void SynthVoice::publish (const std::array<float, (size_t) ModDest::count>& mod, float posA, float posB, float cutoff)
{
    auto& mon = *ctx.monitor;
    mon.active.store (true);
    mon.posA.store (posA);
    mon.posB.store (posB);
    mon.cutoff.store (cutoff);
    mon.pitch.store ((float) pitch);

    const Envelope* envs[] { &ampEnv, &filterEnv, &modEnv };
    for (size_t i = 0; i < 3; ++i)
    {
        mon.envStage[i].store ((int) envs[i]->getStage());
        mon.envProgress[i].store (envs[i]->getProgress());
        mon.envValue[i].store (envs[i]->getValue());
    }
    for (int i = 0; i < numLfos; ++i)
    {
        mon.lfoPhase[(size_t) i].store ((float) lfoPhase[(size_t) i]);
        mon.lfoValue[(size_t) i].store (lfoValue (i));
    }
    for (size_t i = 0; i < mod.size(); ++i)
        mon.mod[i].store (mod[i]);
}
} // namespace ooz3
