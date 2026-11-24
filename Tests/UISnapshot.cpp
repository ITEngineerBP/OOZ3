// Renders the editor offscreen to PNG files for visual review.
// Usage: OOZ3Snapshot.exe <output-folder> [sample-file]

#include "../Source/PluginEditor.h"

namespace
{
void setParam (juce::AudioProcessorValueTreeState& s, const char* id, float value)
{
    auto* p = s.getParameter (id);
    p->setValueNotifyingHost (p->convertTo0to1 (value));
}
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI juceInit;

    const juce::File outDir (argc > 1 ? juce::String (argv[1]) : juce::File::getCurrentWorkingDirectory().getFullPathName());
    outDir.createDirectory();

    OOZ3AudioProcessor proc;
    proc.getPresets().load (1);

    // Light up the newer sections so the screenshots show them in use.
    auto& s = proc.getState();
    using namespace ooz3::ids;
    setParam (s, oscBOn, 1.0f);
    setParam (s, oscBPos, 0.9f);
    setParam (s, oscBUni, 3.0f);
    setParam (s, subLevel, 0.4f);
    setParam (s, smpOn, 1.0f);
    setParam (s, layKeyLo[2], 48.0f);
    setParam (s, layKeyHi[1], 84.0f);
    setParam (s, layPan[0], -0.3f);
    setParam (s, modSrc[0], (float) ooz3::ModSource::Lfo1);
    setParam (s, modDst[0], (float) ooz3::ModDest::Cutoff);
    setParam (s, modAmt[0], 0.35f);
    setParam (s, modSrc[1], (float) ooz3::ModSource::Env3);
    setParam (s, modDst[1], (float) ooz3::ModDest::PositionA);
    setParam (s, modAmt[1], -0.6f);
    setParam (s, lfoShape[1], (float) ooz3::LfoShape::SampleHold);
    setParam (s, lfoSync[1], 1.0f);
    setParam (s, arpOn, 1.0f);
    setParam (s, distOn, 1.0f);
    setParam (s, dlyOn, 1.0f);
    setParam (s, revOn, 1.0f);
    if (argc > 2)
        proc.loadSample (juce::String (argv[2]));
    else if (const auto cats = proc.getLibrary().getCategories(); ! cats.isEmpty())
        proc.loadSample (proc.getLibrary().getFiles (cats[0])[3].getFullPathName());

    // Play a few notes so the live displays have something to show.
    setParam (s, arpOn, 0.0f);
    proc.setPlayConfigDetails (0, 2, 48000.0, 512);
    proc.prepareToPlay (48000.0, 512);
    for (int i = 0; i < 40; ++i)
    {
        juce::AudioBuffer<float> audio (2, 512);
        juce::MidiBuffer midi;
        if (i == 0)
            for (int n : { 48, 55, 60 })
                midi.addEvent (juce::MidiMessage::noteOn (1, n, 0.9f), 0);
        proc.processBlock (audio, midi);
    }
    setParam (s, arpOn, 1.0f);

    std::unique_ptr<juce::AudioProcessorEditor> editor (proc.createEditor());
    auto* ed = dynamic_cast<OOZ3AudioProcessorEditor*> (editor.get());

    auto snap = [&] (const juce::String& name, float scale = 1.0f)
    {
        editor->setSize (juce::roundToInt (OOZ3AudioProcessorEditor::baseWidth * scale),
                         juce::roundToInt (OOZ3AudioProcessorEditor::baseHeight * scale));
        juce::MessageManager::getInstance()->runDispatchLoopUntil (200);

        auto image = editor->createComponentSnapshot (editor->getLocalBounds(), true, 1.0f);
        auto file = outDir.getChildFile ("ooz3_" + name + ".png");
        file.deleteFile();
        juce::FileOutputStream out (file);
        juce::PNGImageFormat().writeImageToStream (image, out);
        std::printf ("wrote %s\n", file.getFullPathName().toRawUTF8());
    };

    snap ("main");
    snap ("main_80", 0.8f);
    snap ("main_200", 2.0f);
    ed->showZones (true);
    snap ("zones");
    ed->showZones (false);

    // Modulation routing: fill the slots, check the limit, then free exactly one.
    {
        using D = ooz3::ModDest;
        bool ok = true;
        for (int d : { (int) D::LevelA, (int) D::LevelB, (int) D::Resonance, (int) D::Drive, (int) D::SubLevel, (int) D::NoiseLevel })
            ok = ooz3::addModRouting (s, (int) ooz3::ModSource::Velocity, d) && ok;
        ok = ok && ooz3::usedModSlots (s) == 8;
        ok = ok && ! ooz3::addModRouting (s, (int) ooz3::ModSource::Random, (int) D::Detune);           // full
        ok = ok && ooz3::addModRouting (s, (int) ooz3::ModSource::Velocity, (int) D::Drive);             // already there
        ok = ok && ooz3::usedModSlots (s) == 8;
        ed->showModSlotsFull();
        snap ("mod_full");
        ooz3::clearModSlot (s, 1); // the Env 3 routing
        ok = ok && ooz3::usedModSlots (s) == 7 && s.getRawParameterValue (modSrc[0])->load() == (float) ooz3::ModSource::Lfo1;
        std::printf ("mod routing checks: %s\n", ok ? "PASS" : "FAIL");
    }

    // Sound browser: presets (category view), a search, samples, and the scale extremes.
    auto& browser = ed->getBrowser();
    browser.open (ooz3::SoundBrowser::Mode::Presets);
    snap ("browser_presets");
    browser.setSearchText ("bass");
    snap ("browser_search");
    browser.setSearchText ({});
    browser.open (ooz3::SoundBrowser::Mode::Samples);
    snap ("browser_samples");
    snap ("browser_samples_80", 0.8f);
    browser.open (ooz3::SoundBrowser::Mode::Presets);
    snap ("browser_presets_200", 2.0f);

    browser.close();
    for (int i = 0; i < proc.getPresets().size(); ++i)
        if (proc.getPresets().get (i).name == "Warehouse Organ Bass")
            proc.getPresets().load (i);
    snap ("mono");
    proc.getPresets().load (0);
    snap ("init");

    editor = nullptr;
    return 0;
}
