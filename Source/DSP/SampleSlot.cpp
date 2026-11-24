#include "SampleSlot.h"

namespace ooz3
{
SampleSlot::SampleSlot()
{
    formats.registerBasicFormats();
}

juce::String SampleSlot::loadFile (const juce::File& file)
{
    std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file));
    if (reader == nullptr)
        return "Couldn't read \"" + file.getFileName() + "\" (supported: " + formats.getWildcardForAllFormats() + ")";

    if (reader->sampleRate <= 0.0 || reader->lengthInSamples <= 0)
        return "\"" + file.getFileName() + "\" is empty.";

    const auto maxSamples = (juce::int64) (maxSeconds * reader->sampleRate);
    const int length = (int) std::min (reader->lengthInSamples, maxSamples);

    SampleData::Ptr data = new SampleData();
    data->audio.setSize (2, length + 1);
    data->audio.clear();
    data->length = length;
    data->sampleRate = reader->sampleRate;
    data->file = file;

    // Mono files are copied to both channels.
    reader->read (&data->audio, 0, length, 0, true, reader->numChannels > 1);
    if (reader->numChannels == 1)
        data->audio.copyFrom (1, 0, data->audio, 0, 0, length);

    publish (data);
    return {};
}

void SampleSlot::clear()
{
    publish (nullptr);
}

void SampleSlot::publish (SampleData::Ptr data)
{
    if (data != nullptr)
        pool.add (data);

    const juce::SpinLock::ScopedLockType sl (lock);
    current = data;
}

void SampleSlot::collectGarbage()
{
    SampleData::Ptr keep;
    {
        const juce::SpinLock::ScopedLockType sl (lock);
        keep = current;
    }

    for (int i = pool.size(); --i >= 0;)
    {
        auto* d = pool.getObjectPointerUnchecked (i);
        // Pool + nobody else = refcount 1 (plus one if it's the one we just copied).
        if (d != keep.get() && d->getReferenceCount() == 1)
            pool.remove (i);
    }
}

bool SampleSlot::tryGet (SampleData::Ptr& out) const
{
    const juce::SpinLock::ScopedTryLockType sl (lock);
    if (! sl.isLocked())
        return false;
    out = current;
    return true;
}

juce::File SampleSlot::getFile() const
{
    const juce::SpinLock::ScopedLockType sl (lock);
    return current != nullptr ? current->file : juce::File();
}
} // namespace ooz3
