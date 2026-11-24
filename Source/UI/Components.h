#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "../DSP/SampleSlot.h"
#include "../DSP/WavetableBank.h"
#include "../Presets/PresetManager.h"
#include "Theme.h"

namespace ooz3
{
using APVTS = juce::AudioProcessorValueTreeState;

/** One parameter as a knob, fader or number field, with drag-to-modulate, a menu and Alt-drag depth. */
class Knob final : public juce::Component, public juce::DragAndDropTarget
{
public:
    enum class Format { Percent, BipolarPercent, Seconds, Hertz, LfoHertz, Integer, SignedInteger, Cents, Decibels, Note, Pan, ShortSeconds, ShortPercent };
    /** Hero: the big cutoff knob, value always shown. Side: label and value to the left of the knob. */
    enum class Style { Rotary, Fader, Field, Hero, Side };

    Knob (APVTS& state, const juce::String& paramId, const juce::String& name, Format format,
          Style style = Style::Rotary, const char* enabledId = nullptr);

    void paint (juce::Graphics&) override;
    void resized() override;
    ~Knob() override;
    void paintOverChildren (juce::Graphics&) override;
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

    /** Called from the editor's timer: follows the modulation on this parameter. */
    void refresh();

    bool isInterestedInDragSource (const SourceDetails&) override;
    void itemDragEnter (const SourceDetails&) override { dropHover = true; repaint(); }
    void itemDragExit (const SourceDetails&) override { dropHover = false; repaint(); }
    void itemDropped (const SourceDetails&) override;

    static juce::String formatValue (Format, double value);

    static constexpr int labelHeight = 16;

private:
    /** Where a modulation amount puts this parameter, 0..1. */
    float modulated (float amount) const;

    APVTS& state;
    int dest = 0; // ModDest this parameter answers to, 0 = none
    void addRouting (int source);

    std::vector<float> depths, sourceIds;
    std::vector<int> slots;               // mod slot behind each ring
    juce::RangedAudioParameter* depthParam = nullptr; // being Alt-dragged
    float depthStart = 0.0f;
    float live = -1.0f;
    bool dropHover = false;
    Style style = Style::Rotary;
    std::atomic<float>* enabled = nullptr; // section switch: off draws the control hollow
    bool hollow = false;

    /** Right-clicks belong to the knob's menu and Alt-drags to its modulation depth. */
    struct RotarySlider final : public juce::Slider
    {
        void mouseDown (const juce::MouseEvent& e) override
        {
            // Decided once per press, so letting go of Alt mid-drag doesn't turn it into a value drag.
            ignoring = e.mods.isPopupMenu() || (e.mods.isAltDown() && hasModulation);
            if (! ignoring) juce::Slider::mouseDown (e);
        }
        void mouseDrag (const juce::MouseEvent& e) override { if (! ignoring) juce::Slider::mouseDrag (e); }
        void mouseUp (const juce::MouseEvent& e) override   { if (! ignoring) juce::Slider::mouseUp (e); }

        void mouseDoubleClick (const juce::MouseEvent& e) override { if (! ignoring) juce::Slider::mouseDoubleClick (e); }

        bool hasModulation = false;

    private:
        bool ignoring = false;
    };

    RotarySlider slider;
    juce::String name;
    Format format;
    juce::RangedAudioParameter* param = nullptr;
    std::unique_ptr<APVTS::SliderAttachment> attachment;
};

/** Compact horizontal value bar (for dense rows like the mod matrix and layer zones). */
class ParamBar final : public juce::Slider
{
public:
    ParamBar (APVTS& state, const juce::String& paramId, Knob::Format format);
    juce::String getTextFromValue (double value) override { return Knob::formatValue (format, value); }

private:
    Knob::Format format;
    std::unique_ptr<APVTS::SliderAttachment> attachment;
};

/** Combo box bound to a choice parameter. */
class ParamCombo final : public juce::ComboBox
{
public:
    ParamCombo (APVTS& state, const juce::String& paramId, const juce::StringArray& items);

private:
    std::unique_ptr<APVTS::ComboBoxAttachment> attachment;
};

/** Switch bound to a bool parameter: a latching key when labelled, a section power switch when not. */
class ParamToggle final : public juce::ToggleButton
{
public:
    /** Empty text = a bare switch (section power); its controls turn hollow when off. */
    ParamToggle (APVTS& state, const juce::String& paramId, const juce::String& text = {});

private:
    std::unique_ptr<APVTS::ButtonAttachment> attachment;
};

/** Choice parameter as a row of segments. */
class SwitchBar final : public juce::Component, public juce::SettableTooltipClient
{
public:
    SwitchBar (APVTS&, const juce::String& paramId, juce::StringArray items);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }

private:
    juce::RangedAudioParameter& param;
    juce::StringArray items;
    int selected = 0;
    juce::ParameterAttachment attachment;
};

/** Small square arrow key. */
struct ArrowButton final : public juce::Button
{
    explicit ArrowButton (bool pointsRight) : juce::Button (pointsRight ? "Next" : "Previous"), right (pointsRight) {}
    void paintButton (juce::Graphics&, bool highlighted, bool down) override;
    bool right;
};

/** Base for the live displays: dark glass, repainted only when inputs change. */
class Display : public juce::Component
{
public:
    /** Called from the editor's timer. Repaints if any watched value changed. */
    virtual void refresh();

protected:
    void addWatch (std::atomic<float>* value) { watched.push_back ({ value, -1.0e9f }); }
    void paintGlass (juce::Graphics&) const;
    juce::Rectangle<float> plotArea() const { return getLocalBounds().toFloat().reduced (7.0f, 7.0f); }

private:
    std::vector<std::pair<std::atomic<float>*, float>> watched;
};

class FilterDisplay final : public Display
{
public:
    explicit FilterDisplay (APVTS&);
    ~FilterDisplay() override;
    void refresh() override;
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

private:
    APVTS& state;
    std::unique_ptr<class SpectrumSource> spectrum;
    juce::RangedAudioParameter *cutoffParam, *resParam;
    float dragCutoff = 0, dragRes = 0, shownCutoff = 0;
    bool spectrumLive = false;
    std::atomic<float>* enabled;
    std::atomic<float>* type;
    std::atomic<float>* cutoff;
    std::atomic<float>* resonance;
};

class EnvelopeDisplay final : public Display
{
public:
    EnvelopeDisplay (APVTS&, int envIndex, const char* a, const char* d, const char* s, const char* r);
    void refresh() override;
    void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override { hoverNode = -1; repaint(); }
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

private:
    /** Attack peak, decay/sustain corner, end of sustain, end of release. */
    std::array<juce::Point<float>, 4> nodes() const;
    int nodeAt (juce::Point<float>) const;

    APVTS& state;
    const int index;
    std::array<juce::RangedAudioParameter*, 4> params {};
    int hoverNode = -1, dragNode = -1;
    float dragX = 0, dragY = 0, shownValue = -1;
    int shownStage = -1;
    std::atomic<float>* attack;
    std::atomic<float>* decay;
    std::atomic<float>* sustain;
    std::atomic<float>* release;
};

/** Two cycles of an LFO's shape plus its rate. */
class LfoDisplay final : public Display
{
public:
    LfoDisplay (APVTS&, int lfoIndex);
    void refresh() override;
    void paint (juce::Graphics&) override;

private:
    APVTS& state;
    const int index;
    float shownPhase = -1;
    std::atomic<float>* shape;
    std::atomic<float>* rate;
    std::atomic<float>* sync;
    std::atomic<float>* syncRate;
};

/** Overview of the loaded sample. Click to browse, or drop an audio file onto it. */
class SampleDisplay final : public Display, public juce::FileDragAndDropTarget
{
public:
    /** `loader` loads a path (empty = clear) and returns an error message or empty string. */
    SampleDisplay (APVTS&, SampleSlot&, std::function<juce::String (const juce::String&)> loader);

    void refresh() override;
    void paint (juce::Graphics&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void browse();

    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void filesDropped (const juce::StringArray& files, int, int) override;
    void fileDragEnter (const juce::StringArray&, int, int) override { dragOver = true; repaint(); }
    void fileDragExit (const juce::StringArray&) override { dragOver = false; repaint(); }

    /** Loads a file (empty path = clear) and shows any error. */
    void load (const juce::String& path);

private:
    void rebuildPeaks();

    SampleSlot& slot;
    std::function<juce::String (const juce::String&)> loader;
    std::atomic<float>* start;
    std::atomic<float>* enabled;
    SampleData::Ptr shown;
    std::vector<float> peaks;
    juce::String error;
    bool dragOver = false;
    std::unique_ptr<juce::FileChooser> chooser;
};

/** A 128-key strip with each layer's key range drawn above it. */
class KeyZoneDisplay final : public Display
{
public:
    explicit KeyZoneDisplay (APVTS&);
    void refresh() override;
    void paint (juce::Graphics&) override;

private:
    APVTS& state;
    std::array<std::atomic<float>*, 3> lo {}, hi {}, on {};
    int shownKey = -1;
};

/** Row of page tabs. */
class TabBar final : public juce::Component
{
public:
    explicit TabBar (juce::StringArray names);

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }

    int getSelected() const noexcept { return selected; }
    void setSelected (int index);
    std::function<void (int)> onChange;

private:
    juce::Rectangle<int> tabArea (int index) const;

    juce::StringArray names;
    int selected = 0;
};

/** Preset name with back/forward arrows and a save button; clicking the name opens the sound browser. */
class PresetBar final : public juce::Component
{
public:
    PresetBar (PresetManager&, APVTS&);

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }

    /** Called from the editor's timer so host-side program changes show up. */
    void refresh();

    /** Clicking the name calls this (the editor opens the sound browser). */
    std::function<void()> onBrowse;

    void showSaveDialog();
    void confirmDelete (int presetIndex);

private:
    juce::Rectangle<int> nameArea() const;

    PresetManager& presets;
    ArrowButton prev { false }, next { true };
    juce::TextButton save { "Save" };
    int shownIndex = -1;
    juce::String shownName;
    std::atomic<float>* polyMode;
    bool shownMono = false;
};
} // namespace ooz3
