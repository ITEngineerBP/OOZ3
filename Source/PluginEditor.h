#pragma once

#include "PluginProcessor.h"
#include "UI/Browser.h"
#include "UI/Components.h"
#include "UI/LookAndFeel.h"
#include "UI/MainPanel.h"

class OOZ3AudioProcessorEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    static constexpr int baseWidth = ooz3::MainPanel::width;
    static constexpr int baseHeight = ooz3::MainPanel::height;

    explicit OOZ3AudioProcessorEditor (OOZ3AudioProcessor&);
    ~OOZ3AudioProcessorEditor() override;

    void resized() override;

    /** The sound browser overlay (also used by the snapshot tool). */
    ooz3::SoundBrowser& getBrowser() noexcept { return content.getBrowser(); }
    // Used by the snapshot tool.
    void showModSlotsFull() { content.modSlotsFull(); }
    void showZones (bool shouldShow) { content.showZones (shouldShow); }

private:
    /** Everything is laid out at the base size inside this component, which is then scaled. */
    class Content final : public juce::Component, public juce::DragAndDropContainer, public ooz3::ModRoutingHost
    {
    public:
        explicit Content (OOZ3AudioProcessor&);
        void paintOverChildren (juce::Graphics&) override;
        void resized() override;
        void refresh();
        void modSlotsFull() override { panel.showSlotsFull(); }
        void showZones (bool shouldShow) { panel.showZones (shouldShow); }
        ooz3::SoundBrowser& getBrowser() noexcept { return browser; }

    private:
        OOZ3AudioProcessor& proc;
        ooz3::MainPanel panel;
        ooz3::PresetBar presetBar;
        ooz3::OutputScope scope;
        ooz3::OutputMeter meter;
        ooz3::Knob master;
        ooz3::SoundBrowser browser;
    };

    void timerCallback() override { content.refresh(); }

    OOZ3AudioProcessor& ooz3Processor;
    ooz3::OOZ3LookAndFeel lookAndFeel;
    juce::TooltipWindow tooltips { this, 600 };
    Content content;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (OOZ3AudioProcessorEditor)
};
