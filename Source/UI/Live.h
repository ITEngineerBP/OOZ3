#pragma once

#include <juce_dsp/juce_dsp.h>

#include "Components.h"

class OOZ3AudioProcessor;

namespace ooz3
{
struct VoiceMonitor;
class OutputTap;

/** The processor behind a parameter tree (every tree in the UI belongs to one). */
OOZ3AudioProcessor& processorOf (APVTS&);
const VoiceMonitor& monitorOf (APVTS&);
/** Sets a parameter from a drag on a display; call between begin/endChangeGesture. */
void setPlain (juce::RangedAudioParameter&, float plainValue);

/** Adds a routing to the first free mod slot (or re-uses the same source/destination). False if all are taken. */
bool addModRouting (APVTS&, int source, int destination);
void clearModRoutings (APVTS&, int destination);
void clearModSlot (APVTS&, int slot);
int usedModSlots (APVTS&);

/** Implemented by the editor: told when a routing couldn't be added. */
struct ModRoutingHost
{
    virtual ~ModRoutingHost() = default;
    virtual void modSlotsFull() = 0;
};

/** Stacked 3D view of a wavetable with the playing frame lit. Drag to scan, double-click for a flat view. */
class WavetableView final : public Display
{
public:
    WavetableView (APVTS&, const WavetableBank&, bool oscB);

    void refresh() override;
    void paint (juce::Graphics&) override;
    void resized() override { stackKey = -1; }
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;

private:
    struct Slice { float x, y, w, amp; };
    Slice sliceAt (float t) const;
    juce::Path wavePath (float position, Slice, int points) const;
    void renderStack (int table, bool on);
    float livePosition() const;

    APVTS& state;
    const WavetableBank& bank;
    const VoiceMonitor& monitor;
    const bool isB;
    juce::RangedAudioParameter* posParam;
    std::atomic<float>*table, *position, *voices, *detune, *enabled, *fm;
    juce::Image stack;
    int stackKey = -1;
    float shown = -1.0f, dragStart = 0.0f;
    bool flat = false;
};

/** Magnitude spectrum of the plugin's output, smoothed for drawing. */
class SpectrumSource
{
public:
    explicit SpectrumSource (APVTS&);
    /** Returns true if there is anything to show. */
    bool update();
    /** Level at a frequency, 0..1 over a 72 dB range. */
    float levelAt (double hz) const;

private:
    static constexpr int order = 11, size = 1 << order;
    OOZ3AudioProcessor& proc;
    juce::dsp::FFT fft { order };
    juce::dsp::WindowingFunction<float> window { (size_t) size, juce::dsp::WindowingFunction<float>::hann };
    std::array<float, size * 2> buffer {};
    std::array<float, size / 2> level {};
};

/** Pitch-stable oscilloscope for the header. */
class OutputScope final : public Display
{
public:
    explicit OutputScope (APVTS&);
    void refresh() override;
    void paint (juce::Graphics&) override;

private:
    OOZ3AudioProcessor& proc;
    std::array<float, 4096> samples {};
    bool live = false;
};

/** Stereo peak meters with a printed scale. */
class OutputMeter final : public Display
{
public:
    explicit OutputMeter (APVTS&);
    void refresh() override;
    void paint (juce::Graphics&) override;

private:
    OOZ3AudioProcessor& proc;
    float meter[2] {}, hold[2] {};
    juce::uint32 last = 0;
    bool live = false;
};

/** A modulation source: drag it onto a control. Doubles as a section title. */
class ModHandle final : public juce::Component, public juce::SettableTooltipClient
{
public:
    ModHandle (APVTS&, int source, const juce::String& name, bool isTitle);
    void paint (juce::Graphics&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
    void refresh();

private:
    float liveValue() const;
    int routings() const;

    APVTS& state;
    const int source;
    juce::String name;
    const bool title;
    float shown = 0.0f;
    int shownRoutings = 0;
};
} // namespace ooz3
