#pragma once

#include <algorithm>
#include <cmath>

namespace ooz3
{
/**
    Click-free ADSR. Every stage starts from the current level, so retriggering or releasing early never jumps;
    very short attacks and releases are stretched to a couple of milliseconds and decays follow a natural curve.
*/
class Envelope
{
public:
    enum class Stage { Idle, Attack, Decay, Sustain, Release };

    static constexpr float minAttack = 0.002f, minRelease = 0.006f;

    void setSampleRate (double sampleRate) noexcept { sr = (float) sampleRate; }

    void setParameters (float a, float d, float s, float r) noexcept
    {
        const float at = std::max (a, minAttack);
        attackInc = 1.0f / (at * sr);
        decayInc = 1.0f / (std::max (d, 0.002f) * sr);
        releaseInc = 1.0f / (std::max (r, minRelease) * sr);
        sustain = s;
        // Short attacks ease in and out; long ones are linear so pads start moving straight away.
        ease = std::clamp (1.0f - (at - 0.02f) / 0.08f, 0.0f, 1.0f);
    }

    void noteOn() noexcept { enter (Stage::Attack); }
    void noteOff() noexcept { if (stage != Stage::Idle) enter (Stage::Release); }
    void reset() noexcept { stage = Stage::Idle; value = start = progress = 0.0f; }

    bool isActive() const noexcept { return stage != Stage::Idle; }
    bool isReleasing() const noexcept { return stage == Stage::Release; }
    Stage getStage() const noexcept { return stage; }
    float getProgress() const noexcept { return progress; }
    float getValue() const noexcept { return value; }

    float getNextSample() noexcept
    {
        switch (stage)
        {
            case Stage::Idle: return 0.0f;

            case Stage::Attack:
            {
                progress += attackInc;
                if (progress >= 1.0f)
                {
                    value = 1.0f;
                    enter (Stage::Decay);
                    break;
                }
                const float smooth = progress * progress * (3.0f - 2.0f * progress);
                value = start + (1.0f - start) * (progress + ease * (smooth - progress));
                break;
            }

            case Stage::Decay:
            {
                progress += decayInc;
                if (progress >= 1.0f)
                {
                    enter (Stage::Sustain);
                    break;
                }
                const float y = 1.0f - progress;
                value = sustain + (start - sustain) * y * y;
                break;
            }

            case Stage::Sustain:
                value += (sustain - value) * 0.002f; // follows the knob without zipper noise
                break;

            case Stage::Release:
            {
                progress += releaseInc;
                if (progress >= 1.0f)
                {
                    reset();
                    break;
                }
                const float y = 1.0f - progress;
                value = start * y * y;
                break;
            }
        }
        return value;
    }

private:
    void enter (Stage s) noexcept { stage = s; start = value; progress = 0.0f; }

    Stage stage = Stage::Idle;
    float sr = 44100.0f;
    float attackInc = 1.0f, decayInc = 1.0f, releaseInc = 1.0f, sustain = 1.0f, ease = 1.0f;
    float value = 0.0f, start = 0.0f, progress = 0.0f;
};
} // namespace ooz3
