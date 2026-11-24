#pragma once

#include <juce_core/juce_core.h>

namespace ooz3
{
/**
    The factory one-shot library that ships with OOZ3: Samples/<Category>/<name>.wav.

    It lives inside the VST3 bundle (Contents/Resources/Samples) or next to the Standalone app.
    Factory samples are stored in projects and presets as "factory:<Category>/<name>.wav" so they
    resolve on any machine; other files keep their full path.
*/
class SampleLibrary
{
public:
    SampleLibrary();

    bool isAvailable() const { return root.isDirectory(); }
    const juce::File& getRoot() const noexcept { return root; }

    juce::StringArray getCategories() const;
    juce::Array<juce::File> getFiles (const juce::String& category) const;

    /** "factory:..." -> file in the library; anything else -> that path. */
    juce::File resolve (const juce::String& reference) const;
    /** File in the library -> "factory:..."; anything else -> full path. */
    juce::String toReference (const juce::File& file) const;

    /** Audio files next to `file` (same folder), sorted, for prev/next stepping. */
    static juce::Array<juce::File> siblings (const juce::File& file);

    static constexpr const char* prefix = "factory:";

private:
    static juce::File locate();
    juce::File root;
};
} // namespace ooz3
