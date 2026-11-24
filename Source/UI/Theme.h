#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_gui_basics/juce_gui_basics.h>

/**
    "Enamel": a printed grey-green instrument panel, black caps, and amber traces behind dark glass.
    Amber is signal (only on glass or caps), oxide red is modulation, ink is everything else.
    Oscillators are told apart by letter and position, never by colour.
*/
namespace ooz3::theme
{
    // Panel.
    inline const juce::Colour panel     { 0xffb4b8aa };
    inline const juce::Colour band      { 0xffa3a899 }; // modulation section
    inline const juce::Colour field     { 0xffcdd0c4 }; // number fields, combos
    inline const juce::Colour fieldHot  { 0xffd9dbd1 };
    inline const juce::Colour rule      { 0xff7e8376 }; // decorative hairlines
    inline const juce::Colour ink       { 0xff161813 };
    inline const juce::Colour ink2      { 0xff363a32 };
    inline const juce::Colour cap       { 0xff22251f };
    inline const juce::Colour pointer   { 0xfff0f1ea };

    // Glass.
    inline const juce::Colour glass     { 0xff1d211c };
    inline const juce::Colour glassLine { 0xff3a4037 };
    inline const juce::Colour glassText { 0xffc9cdbd };
    inline const juce::Colour glassDim  { 0xff8e9484 };
    inline const juce::Colour oil       { 0xffe3b23c };
    inline const juce::Colour oilFill   { 0xff5e4d22 };

    // Modulation.
    inline const juce::Colour oxide     { 0xff8f2f1e };
    inline const juce::Colour oxideLit  { 0xffe9826a };

    /** Note names use FL Studio's convention: MIDI 60 = C5. */
    inline juce::String noteName (int midiNote) { return juce::MidiMessage::getMidiNoteName (midiNote, true, true, 5); }

    // Sizes are em heights.
    juce::Font medium (float size);
    juce::Font semi (float size);
    juce::Font bold (float size);

    juce::Typeface::Ptr typeface();
}
