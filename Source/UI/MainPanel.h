#pragma once

#include "../PluginProcessor.h"
#include "Components.h"
#include "Live.h"

namespace ooz3
{
/**
    The whole instrument on one panel: sources > mix > filter > effects across the top, modulators in
    the darker band below, performance controls along the bottom edge.
*/
class MainPanel final : public juce::Component
{
public:
    static constexpr int width = 1200, height = 760, headerHeight = 52;

    explicit MainPanel (OOZ3AudioProcessor&);
    ~MainPanel() override;

    void paint (juce::Graphics&) override;
    bool keyPressed (const juce::KeyPress&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

    /** Called from the editor's timer. */
    void refresh();
    void showSlotsFull();
    void showZones (bool);

    /** Opens the sound browser on the sample library. */
    std::function<void()> onBrowseSamples;

private:
    class ZonesDrawer;
    using Fmt = Knob::Format;
    using Style = Knob::Style;

    template <typename T, typename... Args>
    T& add (juce::Rectangle<int> r, Args&&... args)
    {
        auto c = std::make_unique<T> (std::forward<Args> (args)...);
        auto& ref = *c;
        addAndMakeVisible (ref);
        ref.setBounds (r);
        if constexpr (std::is_base_of_v<Display, T>)   displays.push_back (&ref);
        if constexpr (std::is_same_v<Knob, T>)         knobs.push_back (&ref);
        if constexpr (std::is_same_v<ModHandle, T>)    handles.push_back (&ref);
        owned.push_back (std::move (c));
        return ref;
    }

    Knob& knob (juce::Rectangle<int>, const char* id, const char* name, Fmt, Style = Style::Rotary, const char* enabledId = nullptr);
    ParamCombo& combo (juce::Rectangle<int>, const char* id, const juce::StringArray&, bool flat = false);
    ParamToggle& toggle (juce::Rectangle<int>, const char* id, const juce::String& text = {});
    ParamBar& bar (juce::Rectangle<int>, const char* id, Fmt, bool modulation = false);
    juce::TextButton& button (juce::Rectangle<int>, const juce::String& text, std::function<void()>, const juce::String& tip);

    void text (juce::Rectangle<int> r, const juce::String& s, const juce::Font& f, juce::Colour c = theme::ink2,
               juce::Justification j = juce::Justification::centredLeft);

    void buildSources();
    void buildMix();
    void buildFilter();
    void buildEffects();
    void buildModulators();
    void buildPerformance();
    void stepSample (int delta);

    OOZ3AudioProcessor& proc;
    APVTS& state;

    struct Text { juce::Rectangle<int> r; juce::String s; juce::Font f; juce::Colour c; juce::Justification j; };
    std::vector<Text> texts;

    std::vector<std::unique_ptr<juce::Component>> owned;
    std::vector<Display*> displays;
    std::vector<Knob*> knobs;
    std::vector<ModHandle*> handles;
    SampleDisplay* sampleView = nullptr;
    juce::TextButton* sampleName = nullptr;

    struct Lfo { Knob* rate; ParamCombo* syncRate; std::atomic<float>* sync; };
    std::array<Lfo, numLfos> lfos {};
    std::unique_ptr<ZonesDrawer> zones;

    juce::uint32 fullUntil = 0;
    juce::String routingText, voiceText, arpText;
};
} // namespace ooz3
