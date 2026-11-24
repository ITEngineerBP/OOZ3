#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

namespace ooz3
{
struct PresetValue
{
    const char* id;
    float value;
};

struct Preset
{
    juce::String name;
    juce::String category;
    std::vector<PresetValue> values; // factory: parameters not listed use their defaults
    juce::File file;                 // user presets only
    juce::String sample;             // factory: sample osc file ("factory:..." reference), empty = none
};

/**
    Factory presets followed by the user's saved presets (category "User"), with back/forward
    navigation. Also backs the host's program list.

    User presets are XML files in Documents/OOZ3/Presets.
*/
class PresetManager
{
public:
    static constexpr const char* userCategory = "User";
    static constexpr const char* fileExtension = ".ooz3preset";

    explicit PresetManager (juce::AudioProcessorValueTreeState& state);

    int getNumFactory() const noexcept { return numFactory; }
    int size() const noexcept { return (int) presets.size(); }
    const Preset& get (int index) const { return presets[(size_t) index]; }
    bool isUserPreset (int index) const { return juce::isPositiveAndBelow (index, size()) && get (index).file != juce::File(); }

    /** Categories in display order. */
    juce::StringArray getCategories() const;

    void load (int index);
    void next() { load ((getCurrentIndex() + 1) % size()); }
    void previous() { load ((getCurrentIndex() - 1 + size()) % size()); }

    int getCurrentIndex() const noexcept { return current.load(); }

    /** Saves the current sound as a user preset and selects it. Returns an error message, or empty on success. */
    juce::String saveUserPreset (const juce::String& name);
    bool deleteUserPreset (int index);
    void rescanUserPresets();
    static juce::File getUserFolder();

    /** Call after the host restores state so the displayed preset name matches. */
    void syncFromState();

    /** Hooks for the sample oscillator's file, which lives outside the parameters. */
    std::function<juce::String()> getSamplePath;
    std::function<void (const juce::String&)> setSamplePath;

private:
    static constexpr const char* indexProperty = "presetIndex";
    static constexpr const char* nameProperty = "presetName";
    static constexpr const char* isUserProperty = "presetIsUser";

    void select (int index);
    void applyValue (juce::RangedAudioParameter&, float plainValue);

    juce::AudioProcessorValueTreeState& state;
    std::vector<Preset> presets;
    int numFactory = 0;
    std::atomic<int> current { 0 };
};

std::vector<Preset> createFactoryPresets();
void tuneFactoryPresets (std::vector<Preset>&);
} // namespace ooz3
