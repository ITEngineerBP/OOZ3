#pragma once

#include <juce_audio_formats/juce_audio_formats.h>

namespace ooz3
{
/** A decoded sample, stereo, at its file's own sample rate. Immutable once published. */
struct SampleData final : public juce::ReferenceCountedObject
{
    using Ptr = juce::ReferenceCountedObjectPtr<SampleData>;

    juce::AudioBuffer<float> audio; // 2 channels, one guard sample at the end for interpolation
    int length = 0;                 // playable samples (excluding the guard)
    double sampleRate = 44100.0;
    juce::File file;
};

/**
    Holds the sample oscillator's current sample and hands it to voices without locking the audio thread.

    The message thread loads and swaps samples. Voices grab a reference at note-on; old samples are kept
    in a pool and only freed on the message thread once no voice uses them, so the audio thread never
    deallocates.
*/
class SampleSlot
{
public:
    static constexpr double maxSeconds = 60.0;

    SampleSlot();

    /** Message thread. Returns an empty string on success, otherwise an error message. */
    juce::String loadFile (const juce::File& file);
    void clear();

    /** Message thread: frees samples no voice is using any more. */
    void collectGarbage();

    /** Audio thread. Returns false (leaving out untouched) if a swap is in progress. */
    bool tryGet (SampleData::Ptr& out) const;

    juce::File getFile() const;
    juce::AudioFormatManager& getFormats() noexcept { return formats; }

private:
    void publish (SampleData::Ptr data);

    juce::AudioFormatManager formats;
    mutable juce::SpinLock lock;
    SampleData::Ptr current;
    juce::ReferenceCountedArray<SampleData> pool;
};
} // namespace ooz3
