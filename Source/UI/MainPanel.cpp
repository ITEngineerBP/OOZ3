#include "MainPanel.h"

namespace ooz3
{
using namespace juce;
using R = Rectangle<int>;

namespace
{
    const R routingTitle { 928, 460, 252, 24 }, voiceCaption { 16, 698, 150, 14 }, arpCaption { 472, 698, 104, 14 };
    const R modBand { 0, 452, MainPanel::width, 238 };
}

/** Key and velocity ranges per layer: the only controls not on the main surface. */
class MainPanel::ZonesDrawer final : public Component
{
public:
    explicit ZonesDrawer (MainPanel& m) : owner (m), map (m.state)
    {
        addAndMakeVisible (map);
        map.setBounds (16, 44, 616, 84);
        const std::array<const char*, numLayers>* columns[] { &ids::layKeyLo, &ids::layKeyHi, &ids::layVelLo, &ids::layVelHi };
        for (int row = 0; row < numLayers; ++row)
            for (int col = 0; col < 4; ++col)
            {
                auto k = std::make_unique<Knob> (m.state, (*columns[col])[(size_t) row], "", col < 2 ? Fmt::Note : Fmt::Integer, Style::Field);
                addAndMakeVisible (*k);
                k->setBounds (120 + col * 130, 158 + row * 30, 110, 26);
                fields.push_back (std::move (k));
            }
        close.setButtonText ("Done");
        close.onClick = [this] { owner.showZones (false); };
        addAndMakeVisible (close);
        close.setBounds (572, 10, 60, 24);
    }

    void refresh()
    {
        map.refresh();
        for (auto& f : fields)
            f->refresh();
    }

    void paint (Graphics& g) override
    {
        g.fillAll (theme::panel);
        g.setColour (theme::ink);
        g.drawRect (getLocalBounds(), 2);
        g.setFont (theme::bold (14.0f));
        g.drawText ("Key zones", R (16, 10, 200, 24), Justification::centredLeft);
        g.setFont (theme::medium (11.5f));
        g.setColour (theme::ink2);
        const char* heads[] { "Key low", "Key high", "Velocity low", "Velocity high" };
        for (int i = 0; i < 4; ++i)
            g.drawText (heads[i], R (120 + i * 130, 140, 110, 14), Justification::centred);
        g.setFont (theme::medium (13.6f));
        const char* rows[] { "Oscillator A", "Oscillator B", "Sample" };
        for (int i = 0; i < 3; ++i)
            g.drawText (rows[i], R (16, 158 + i * 30, 100, 26), Justification::centredLeft);
    }

private:
    MainPanel& owner;
    KeyZoneDisplay map;
    std::vector<std::unique_ptr<Knob>> fields;
    TextButton close;
};

//==============================================================================
MainPanel::MainPanel (OOZ3AudioProcessor& p) : proc (p), state (p.getState())
{
    setSize (width, height);
    buildSources();
    buildMix();
    buildFilter();
    buildEffects();
    buildModulators();
    buildPerformance();

    zones = std::make_unique<ZonesDrawer> (*this);
    addChildComponent (*zones);
    zones->setBounds (16, 188, 648, 260);
}

MainPanel::~MainPanel() = default;

Knob& MainPanel::knob (R r, const char* id, const char* name, Fmt f, Style s, const char* enabledId)
{
    return add<Knob> (r, state, id, name, f, s, enabledId);
}

ParamCombo& MainPanel::combo (R r, const char* id, const StringArray& items, bool flat)
{
    auto& c = add<ParamCombo> (r, state, id, items);
    c.getProperties().set ("flat", flat);
    return c;
}

ParamToggle& MainPanel::toggle (R r, const char* id, const String& t) { return add<ParamToggle> (r, state, id, t); }

ParamBar& MainPanel::bar (R r, const char* id, Fmt f, bool modulation)
{
    auto& b = add<ParamBar> (r, state, id, f);
    b.getProperties().set ("modulation", modulation);
    return b;
}

TextButton& MainPanel::button (R r, const String& t, std::function<void()> fn, const String& tip)
{
    auto& b = add<TextButton> (r, t);
    b.onClick = std::move (fn);
    b.setTooltip (tip);
    return b;
}

void MainPanel::text (R r, const String& s, const Font& f, Colour c, Justification j) { texts.push_back ({ r, s, f, c, j }); }

//==============================================================================
void MainPanel::buildSources()
{
    using namespace ids;
    const auto letter = theme::semi (26.0f);

    struct Osc { const char *name, *on, *table, *pos, *detune, *third, *thirdName, *oct, *semi, *fine, *voices; bool b; int y; };
    const Osc oscs[] {
        { "A", oscOn, oscTable, oscPos, uniDetune, uniWidth, "Width A+B", oscOct, oscSemi, oscFine, uniVoices, false, 60 },
        { "B", oscBOn, oscBTable, oscBPos, oscBDetune, oscFm, "FM to A", oscBOct, oscBSemi, oscBFine, oscBUni, true, 188 } };

    for (auto& o : oscs)
    {
        const int y = o.y;
        text ({ 16, y + 6, 32, 32 }, o.name, letter, theme::ink);
        toggle ({ 16, y + 46, 30, 28 }, o.on);
        combo ({ 56, y + 8, 170, 24 }, o.table, wavetableNames);
        add<WavetableView> ({ 56, y + 36, 170, 84 }, state, proc.getWavetables(), o.b);
        knob ({ 238, y + 4, 80, 66 }, o.pos, "Position", Fmt::Percent, Style::Rotary, o.on);
        knob ({ 318, y + 4, 80, 66 }, o.detune, "Detune", Fmt::Percent, Style::Rotary, o.on);
        knob ({ 398, y + 4, 80, 66 }, o.third, o.thirdName, Fmt::Percent, Style::Rotary, o.b ? nullptr : o.on);
        knob ({ 238, y + 72, 54, 42 }, o.oct, "Octave", Fmt::SignedInteger, Style::Field, o.on);
        knob ({ 297, y + 72, 54, 42 }, o.semi, "Semi", Fmt::SignedInteger, Style::Field, o.on);
        knob ({ 356, y + 72, 54, 42 }, o.fine, "Fine", Fmt::Cents, Style::Field, o.on);
        knob ({ 415, y + 72, 59, 42 }, o.voices, "Voices", Fmt::Integer, Style::Field, o.on);
    }

    // Sample.
    text ({ 16, 322, 32, 32 }, "S", letter, theme::ink);
    toggle ({ 16, 362, 30, 28 }, smpOn);
    auto& prev = add<ArrowButton> ({ 56, 324, 24, 24 }, false);
    prev.onClick = [this] { stepSample (-1); };
    prev.setTooltip ("Previous sample in this folder");
    sampleName = &button ({ 82, 324, 118, 24 }, "No sample", [this] { if (onBrowseSamples) onBrowseSamples(); }, "Browse the sample library");
    auto& next = add<ArrowButton> ({ 202, 324, 24, 24 }, true);
    next.onClick = [this] { stepSample (1); };
    next.setTooltip ("Next sample in this folder");
    sampleView = &add<SampleDisplay> ({ 56, 352, 170, 88 }, state, proc.getSamples(), [this] (const String& path) { return proc.loadSample (path); });
    knob ({ 238, 320, 80, 66 }, smpStart, "Start", Fmt::Percent, Style::Rotary, smpOn);
    button ({ 330, 328, 70, 24 }, "Load file", [this] { sampleView->browse(); }, "Load an audio file (up to 60 s)");
    button ({ 404, 328, 70, 24 }, "Clear", [this] { sampleView->load ({}); }, "Remove the sample");
    toggle ({ 330, 358, 144, 24 }, smpLoop, "Loop");
    knob ({ 238, 390, 74, 42 }, smpRoot, "Root key", Fmt::Note, Style::Field, smpOn);
    knob ({ 319, 390, 74, 42 }, smpTune, "Tune", Fmt::SignedInteger, Style::Field, smpOn);
    knob ({ 400, 390, 74, 42 }, smpFine, "Fine", Fmt::Cents, Style::Field, smpOn);
}

void MainPanel::buildMix()
{
    using namespace ids;
    text ({ 498, 66, 154, 18 }, "Mix", theme::bold (14.0f), theme::ink);
    const std::tuple<const char*, const char*, const char*> faders[] {
        { oscLevel, "A", oscOn }, { oscBLevel, "B", oscBOn }, { smpLevel, "S", smpOn }, { subLevel, "Sub", oscOn }, { noiseLevel, "Noise", oscOn } };
    int x = 496;
    for (auto& [id, name, on] : faders)
    {
        knob ({ x, 88, 32, 202 }, id, name, Fmt::Percent, Style::Fader, on);
        x += 31;
    }
    const char* onIds[] { oscOn, oscBOn, smpOn };
    for (int i = 0; i < numLayers; ++i)
        knob ({ 497 + 31 * i, 296, 30, 40 }, layPan[(size_t) i], i == 1 ? "Pan" : "", Fmt::Pan, Style::Field, onIds[i]);
    knob ({ 590, 296, 30, 40 }, subOct, "Oct", Fmt::SignedInteger, Style::Field, oscOn);

    text ({ 498, 346, 90, 18 }, "Key zones", theme::medium (11.5f));
    button ({ 604, 343, 48, 22 }, "Edit", [this] { showZones (! zones->isVisible()); }, "Set each layer's key and velocity range");
    add<KeyZoneDisplay> ({ 498, 370, 154, 70 }, state);
}

void MainPanel::buildFilter()
{
    using namespace ids;
    toggle ({ 676, 66, 30, 24 }, fltOn);
    text ({ 710, 66, 80, 24 }, "Filter", theme::bold (14.0f), theme::ink);
    combo ({ 800, 66, 120, 24 }, fltType, filterTypeNames);
    add<FilterDisplay> ({ 676, 96, 244, 176 }, state);
    knob ({ 676, 278, 124, 162 }, fltCutoff, "Cutoff", Fmt::Hertz, Style::Hero, fltOn);
    knob ({ 798, 284, 62, 74 }, fltRes, "Resonance", Fmt::Percent, Style::Rotary, fltOn);
    knob ({ 860, 284, 62, 74 }, fltDrive, "Drive", Fmt::Percent, Style::Rotary, fltOn);
    knob ({ 798, 362, 62, 74 }, fltEnvAmt, "Env 2", Fmt::BipolarPercent, Style::Rotary, fltOn);
    knob ({ 860, 362, 62, 74 }, fltKeyTrk, "Key track", Fmt::Percent, Style::Rotary, fltOn);
}

void MainPanel::buildEffects()
{
    using namespace ids;
    struct Dial { int col; const char *id, *name; Fmt f; };
    auto unit = [this] (int y, const char* name, const char* on, std::initializer_list<Dial> dials)
    {
        toggle ({ 944, y + 7, 30, 24 }, on);
        text ({ 978, y + 7, 72, 24 }, name, theme::bold (14.0f), theme::ink);
        for (auto& d : dials)
            knob ({ 944 + 60 * d.col, y + 34, 60, 60 }, d.id, d.name, d.f, Style::Rotary, on);
    };
    unit (60, "Distortion", distOn, { { 0, distDrive, "Drive", Fmt::Percent }, { 3, distMix, "Mix", Fmt::Percent } });
    combo ({ 1094, 67, 90, 24 }, distType, distTypeNames);
    unit (157, "Chorus", chorOn, { { 0, chorRate, "Rate", Fmt::LfoHertz }, { 1, chorDepth, "Depth", Fmt::Percent }, { 3, chorMix, "Mix", Fmt::Percent } });
    unit (254, "Delay", dlyOn, { { 0, dlyFb, "Feedback", Fmt::Percent }, { 1, dlyTone, "Tone", Fmt::Hertz }, { 3, dlyMix, "Mix", Fmt::Percent } });
    combo ({ 1034, 261, 70, 24 }, dlyTime, syncRateNames);
    toggle ({ 1110, 261, 74, 24 }, dlyPing, "Ping-pong");
    unit (351, "Reverb", revOn, { { 0, revSize, "Size", Fmt::Percent }, { 1, revDamp, "Damping", Fmt::Percent },
                                  { 2, revWidth, "Width", Fmt::Percent }, { 3, revMix, "Mix", Fmt::Percent } });
}

void MainPanel::buildModulators()
{
    using namespace ids;
    struct Env { int x, w, index; const char *a, *d, *s, *r; };
    const Env envs[] { { 16, 188, 0, ampA, ampD, ampS, ampR }, { 218, 160, 1, fenvA, fenvD, fenvS, fenvR }, { 388, 160, 2, env3A, env3D, env3S, env3R } };
    for (auto& e : envs)
    {
        if (e.index == 0)
            text ({ e.x, 460, 120, 24 }, "Amp envelope", theme::bold (14.0f), theme::ink);
        else
            add<ModHandle> ({ e.x, 460, 90, 24 }, state, (int) (e.index == 1 ? ModSource::Env2 : ModSource::Env3), e.index == 1 ? "Env 2" : "Env 3", true);
        add<EnvelopeDisplay> ({ e.x, 490, e.w, 138 }, state, e.index, e.a, e.d, e.s, e.r);
        const int step = (e.w + 3) / 4;
        const std::pair<const char*, const char*> params[] { { e.a, "A" }, { e.d, "D" }, { e.s, "S" }, { e.r, "R" } };
        for (int i = 0; i < 4; ++i)
            knob ({ e.x + step * i, 634, step - 3, 44 }, params[i].first, params[i].second, i == 2 ? Fmt::ShortPercent : Fmt::ShortSeconds, Style::Field);
    }

    for (int i = 0; i < numLfos; ++i)
    {
        const auto k = (size_t) i;
        const int x = 558 + 132 * i;
        add<ModHandle> ({ x, 460, 90, 24 }, state, (int) (i == 0 ? ModSource::Lfo1 : ModSource::Lfo2), i == 0 ? "LFO 1" : "LFO 2", true);
        add<LfoDisplay> ({ x, 490, 120, 86 }, state, i);
        combo ({ x, 582, 120, 24 }, lfoShape[k], lfoShapeNames);
        lfos[k].rate = &knob ({ x, 612, 60, 68 }, lfoRate[k], "Rate", Fmt::LfoHertz);
        lfos[k].syncRate = &combo ({ x, 634, 58, 24 }, lfoSyncRate[k], syncRateNames);
        lfos[k].sync = state.getRawParameterValue (lfoSync[k]);
        toggle ({ x + 64, 616, 56, 24 }, lfoSync[k], "Sync");
        toggle ({ x + 64, 648, 56, 24 }, lfoRetrig[k], "Retrig");
    }

    text ({ 828, 460, 100, 24 }, "Modulation", theme::bold (14.0f), theme::ink);
    for (int i = 0; i < numModSlots; ++i)
    {
        const auto k = (size_t) i;
        const int y = 488 + 24 * i;
        text ({ 828, y, 14, 24 }, String (i + 1), theme::medium (11.5f));
        auto sources = modSourceNames, dests = modDestNames;
        sources.set (0, "Source");
        dests.set (0, "Destination");
        combo ({ 842, y + 1, 104, 22 }, modSrc[k], sources, true);
        combo ({ 948, y + 1, 132, 22 }, modDst[k], dests, true);
        bar ({ 1084, y + 2, 76, 20 }, modAmt[k], Fmt::BipolarPercent, true);
        auto& x = button ({ 1162, y + 2, 22, 20 }, "x", [this, i] { clearModSlot (state, i); }, "Clear this routing");
        x.getProperties().set ("flat", true);
    }
}

void MainPanel::buildPerformance()
{
    using namespace ids;
    const auto cap = theme::medium (11.5f);
    auto caption = [&] (int x, int w, const char* s) { text ({ x, 698, w, 14 }, s, cap); };

    add<SwitchBar> ({ 16, 716, 150, 28 }, state, polyMode, polyModeNames)
        .setTooltip ("Poly plays chords. Mono and Legato play one note at a time and slide between notes; Legato doesn't restart the envelopes while notes connect");
    caption (174, 72, "Glide");
    bar ({ 174, 716, 72, 28 }, glideTime, Fmt::Seconds);
    caption (254, 92, "Slide on");
    combo ({ 254, 716, 92, 28 }, glideWhen, glideWhenNames).setTooltip ("Which notes slide: only overlapping ones, back-to-back ones too, or every note");
    caption (354, 48, "Bend");
    bar ({ 354, 716, 48, 28 }, bendRange, Fmt::Integer);

    toggle ({ 436, 716, 30, 28 }, arpOn);
    combo ({ 472, 716, 104, 28 }, arpMode, arpModeNames);
    caption (584, 72, "Rate");
    combo ({ 584, 716, 72, 28 }, arpRate, syncRateNames);
    caption (664, 48, "Octaves");
    bar ({ 664, 716, 44, 28 }, arpOct, Fmt::Integer);
    caption (716, 88, "Gate");
    bar ({ 716, 716, 88, 28 }, arpGate, Fmt::Percent);

    caption (828, 300, "Drag onto a control to modulate it");
    const std::tuple<ModSource, const char*, int> sources[] { { ModSource::Velocity, "Velocity", 68 }, { ModSource::ModWheel, "Wheel", 62 }, { ModSource::KeyTrack, "Key", 50 },
                                                              { ModSource::Aftertouch, "Aftertouch", 82 }, { ModSource::Random, "Random", 68 } };
    int x = 828;
    for (auto& [src, name, w] : sources)
    {
        add<ModHandle> ({ x, 716, w, 28 }, state, (int) src, name, false);
        x += w + 4;
    }
}

//==============================================================================
void MainPanel::refresh()
{
    for (auto* d : displays) d->refresh();
    for (auto* k : knobs)    k->refresh();
    for (auto* h : handles)  h->refresh();
    if (zones->isVisible())
        zones->refresh();

    for (auto& l : lfos)
    {
        const bool synced = l.sync->load() > 0.5f;
        l.rate->setVisible (! synced);
        l.syncRate->setVisible (synced);
    }

    const auto file = proc.getSamples().getFile();
    const auto name = file == File() ? String ("Browse samples") : file.getFileNameWithoutExtension();
    if (sampleName->getButtonText() != name)
        sampleName->setButtonText (name);

    auto update = [this] (String& shown, const String& now, R area) { if (shown != now) { shown = now; repaint (area); } };
    const bool full = Time::getMillisecondCounter() < fullUntil;
    const int used = usedModSlots (state);
    update (routingText, full && used >= numModSlots ? String ("All slots used. Clear one to add another.")
                                                     : String (used) + " of " + String (numModSlots), routingTitle);
    update (voiceText, "Voice  " + String (proc.getMonitor().voices.load()) + "/16", voiceCaption);
    const int note = proc.getArp().getCurrentNote();
    update (arpText, note >= 0 ? "Arp  " + theme::noteName (note) : String ("Arp"), arpCaption);
}

void MainPanel::showSlotsFull()
{
    fullUntil = Time::getMillisecondCounter() + 5000;
    refresh();
}

void MainPanel::showZones (bool shouldShow)
{
    zones->setVisible (shouldShow);
    if (shouldShow)
    {
        zones->toFront (false);
        zones->refresh();
    }
}

bool MainPanel::keyPressed (const KeyPress& key)
{
    if (key != KeyPress::escapeKey || ! zones->isVisible())
        return false;
    showZones (false);
    return true;
}

void MainPanel::mouseDown (const MouseEvent&) { showZones (false); }
void MainPanel::mouseUp (const MouseEvent&) {}

void MainPanel::stepSample (int delta)
{
    const auto current = proc.getSamples().getFile();
    if (current == File())
    {
        // Nothing loaded yet: start at the top of the library.
        const auto& lib = proc.getLibrary();
        const auto cats = lib.getCategories();
        if (! cats.isEmpty() && ! lib.getFiles (cats[0]).isEmpty())
            sampleView->load (lib.getFiles (cats[0])[0].getFullPathName());
        return;
    }
    const auto files = SampleLibrary::siblings (current);
    if (files.isEmpty())
        return;
    const int index = files.indexOf (current);
    sampleView->load (files[((index < 0 ? 0 : index + delta) % files.size() + files.size()) % files.size()].getFullPathName());
}

//==============================================================================
void MainPanel::paint (Graphics& g)
{
    g.fillAll (theme::panel);
    g.setColour (theme::band);
    g.fillRect (modBand);

    // Heavy rules close the header and open the performance strip; hairlines separate stages.
    g.setColour (theme::ink);
    g.fillRect (0, headerHeight - 2, width, 2);
    g.fillRect (0, 690, width, 2);
    g.setColour (theme::rule);
    for (int x : { 486, 664, 932 })
        g.fillRect (x, 60, 1, 384);
    for (int y : { 188, 316 })
        g.fillRect (16, y, 458, 1);
    for (int y : { 157, 254, 351 })
        g.fillRect (944, y, 240, 1);
    for (int x : { 211, 382, 552, 684, 816 })
        g.fillRect (x, 462, 1, 216);
    for (int i = 1; i < numModSlots; ++i)
        g.fillRect (828, 488 + 24 * i, 356, 1);
    for (int x : { 420, 816 })
        g.fillRect (x, 700, 1, 48);

    for (auto& t : texts)
    {
        g.setColour (t.c);
        g.setFont (t.f);
        g.drawText (t.s, t.r, t.j, false);
    }

    // Sub and noise only sound while A is on.
    g.setColour (theme::ink2);
    g.setFont (theme::medium (11.0f));
    g.drawText ("with A", R (622, 314, 34, 20), Justification::centredLeft);

    g.setFont (theme::medium (11.5f));
    g.drawText (voiceText, voiceCaption, Justification::centredLeft);
    g.drawText (arpText, arpCaption, Justification::centredLeft);

    const bool full = routingText.startsWith ("All");
    g.setFont (full || routingText == "8 of 8" ? theme::bold (12.5f) : theme::medium (13.6f));
    g.setColour (full ? theme::ink : theme::ink2);
    g.drawText (routingText, routingTitle, Justification::centredRight);
}
} // namespace ooz3
