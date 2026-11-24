#include "PluginEditor.h"

using namespace ooz3;
using namespace juce;

//==============================================================================
OOZ3AudioProcessorEditor::OOZ3AudioProcessorEditor (OOZ3AudioProcessor& p)
    : AudioProcessorEditor (&p), ooz3Processor (p), content (p)
{
    setLookAndFeel (&lookAndFeel);
    addAndMakeVisible (content);

    // Resizable 80%-200%, aspect ratio locked. Added after the content so the corner handle stays on top.
    setResizable (true, true);
    setResizeLimits (baseWidth * 4 / 5, baseHeight * 4 / 5, baseWidth * 2, baseHeight * 2);
    getConstrainer()->setFixedAspectRatio ((double) baseWidth / baseHeight);

    const float scale = jlimit (0.8f, 2.0f, p.getUiScale());
    setSize (roundToInt (baseWidth * scale), roundToInt (baseHeight * scale));

    startTimerHz (30);
}

OOZ3AudioProcessorEditor::~OOZ3AudioProcessorEditor()
{
    setLookAndFeel (nullptr);
}

void OOZ3AudioProcessorEditor::resized()
{
    const float scale = (float) getWidth() / (float) baseWidth;
    content.setBounds (0, 0, baseWidth, baseHeight);
    content.setTransform (AffineTransform::scale (scale));
    ooz3Processor.setUiScale (scale);
}

//==============================================================================
OOZ3AudioProcessorEditor::Content::Content (OOZ3AudioProcessor& p)
    : proc (p),
      panel (p),
      presetBar (p.getPresets(), p.getState()),
      scope (p.getState()),
      meter (p.getState()),
      master (p.getState(), ids::masterGain, "Master", Knob::Format::Decibels, Knob::Style::Side),
      browser (p)
{
    addAndMakeVisible (panel);
    addAndMakeVisible (presetBar);
    addAndMakeVisible (scope);
    addAndMakeVisible (meter);
    addAndMakeVisible (master);
    addChildComponent (browser); // last, so its drawer opens over the panel

    // Clicking the preset name toggles the browser; the sample name opens it on samples.
    presetBar.onBrowse = [this]
    {
        if (browser.isVisible() && browser.getMode() == SoundBrowser::Mode::Presets)
            browser.close();
        else
            browser.open (SoundBrowser::Mode::Presets);
    };
    panel.onBrowseSamples = [this] { browser.open (SoundBrowser::Mode::Samples); };
    browser.onSaveRequested = [this] { presetBar.showSaveDialog(); };
    browser.onDeleteRequested = [this] (int index) { presetBar.confirmDelete (index); };
}

void OOZ3AudioProcessorEditor::Content::refresh()
{
    presetBar.refresh();
    scope.refresh();
    meter.refresh();
    master.refresh();
    panel.refresh();
    if (browser.isVisible())
        browser.refresh();
}

void OOZ3AudioProcessorEditor::Content::resized()
{
    panel.setBounds (getLocalBounds());
    presetBar.setBounds (152, 11, 488, 28);
    scope.setBounds (676, 9, 244, 32);
    meter.setBounds (944, 11, 124, 34);
    master.setBounds (1088, 5, 96, 40);
    browser.setBounds (0, MainPanel::headerHeight, SoundBrowser::drawerWidth, 638);
}

void OOZ3AudioProcessorEditor::Content::paintOverChildren (Graphics& g)
{
    // Wordmark: two rings running together like thick liquid, counters sagging a little, and the 3 cut from a solid tab.
    const auto ring = [] (Path& p, float cx)
    {
        p.addEllipse (Rectangle<float> (27.0f, 27.0f).withCentre ({ cx, 25.0f }));
        p.addEllipse (Rectangle<float> (13.0f, 13.0f).withCentre ({ cx, 26.5f }));
    };
    g.setColour (theme::ink);
    for (float cx : { 30.0f, 55.0f })
    {
        Path p;
        p.setUsingNonZeroWinding (false);
        ring (p, cx);
        g.fillPath (p);
    }
    g.fillRect (Rectangle<float> (40.0f, 22.0f, 5.0f, 6.5f));

    Path z;
    z.startNewSubPath (72.0f, 11.5f);
    for (auto pt : { Point<float> (95.0f, 11.5f), { 95.0f, 18.0f }, { 81.5f, 31.5f }, { 95.0f, 31.5f }, { 95.0f, 38.5f }, { 72.0f, 38.5f }, { 72.0f, 32.0f }, { 85.5f, 18.5f }, { 72.0f, 18.5f } })
        z.lineTo (pt);
    z.closeSubPath();
    g.fillPath (z);

    g.fillRect (Rectangle<float> (99.0f, 11.5f, 21.0f, 27.0f));
    g.setColour (theme::panel);
    g.setFont (theme::bold (23.0f));
    g.drawText ("3", Rectangle<float> (99.0f, 11.0f, 21.0f, 27.0f), Justification::centred, false);
}
