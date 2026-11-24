#include "Components.h"

#include <complex>

#include "../Parameters.h"
#include "../PluginProcessor.h"
#include "Live.h"

namespace ooz3
{
using namespace juce;

//==============================================================================
Knob::Knob (APVTS& apvts, const String& paramId, const String& knobName, Format fmt, Style st, const char* enabledId)
    : state (apvts), style (st), enabled (enabledId != nullptr ? apvts.getRawParameterValue (enabledId) : nullptr), name (knobName), format (fmt),
      param (apvts.getParameter (paramId))
{
    static const std::pair<const char*, ModDest> targets[] {
        { ids::oscPos, ModDest::PositionA }, { ids::oscLevel, ModDest::LevelA }, { ids::oscSemi, ModDest::PitchA },
        { ids::oscBPos, ModDest::PositionB }, { ids::oscBLevel, ModDest::LevelB }, { ids::oscBSemi, ModDest::PitchB },
        { ids::uniDetune, ModDest::Detune }, { ids::oscBDetune, ModDest::Detune }, { ids::subLevel, ModDest::SubLevel },
        { ids::noiseLevel, ModDest::NoiseLevel }, { ids::smpTune, ModDest::SamplePitch }, { ids::smpLevel, ModDest::SampleLevel },
        { ids::fltCutoff, ModDest::Cutoff }, { ids::fltRes, ModDest::Resonance }, { ids::fltDrive, ModDest::Drive },
        { ids::lfoRate[0], ModDest::Lfo1Rate }, { ids::lfoRate[1], ModDest::Lfo2Rate }, { ids::oscFm, ModDest::OscFm } };
    for (auto& [id, d] : targets)
        if (paramId == id)
            dest = (int) d;

    const bool bipolar = fmt == Format::BipolarPercent || fmt == Format::SignedInteger || fmt == Format::Cents
                         || fmt == Format::Pan;

    slider.setSliderStyle (style == Style::Fader ? Slider::LinearVertical : Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
    slider.setRotaryParameters (MathConstants<float>::pi * 1.25f, MathConstants<float>::pi * 2.75f, true);
    slider.setMouseDragSensitivity (220);
    slider.setSliderSnapsToMousePosition (false);
    slider.getProperties().set ("bipolar", bipolar);
    slider.getProperties().set ("field", style == Style::Field);
    if (param != nullptr)
        slider.setTitle (param->getName (64));
    slider.onValueChange = [this] { repaint(); };
    slider.addMouseListener (this, false);
    addAndMakeVisible (slider);

    attachment = std::make_unique<APVTS::SliderAttachment> (state, paramId, slider);

    slider.textFromValueFunction = [fmt] (double v) { return formatValue (fmt, v); };
    slider.updateText();

    if (param != nullptr)
        slider.setDoubleClickReturnValue (true, param->convertFrom0to1 (param->getDefaultValue()), ModifierKeys()); // Alt belongs to depth
}

String Knob::formatValue (Format format, double value)
{
    const auto v = (float) value;
    switch (format)
    {
        case Format::Percent:        return String (roundToInt (v * 100.0f)) + "%";
        case Format::BipolarPercent: return (roundToInt (v * 100.0f) > 0 ? "+" : "") + String (roundToInt (v * 100.0f)) + "%";
        case Format::Seconds:        return v < 1.0f ? String (roundToInt (v * 1000.0f)) + " ms" : String (v, 2) + " s";
        case Format::Hertz:          return v < 1000.0f ? String (roundToInt (v)) + " Hz" : String (v / 1000.0f, 2) + " kHz";
        case Format::LfoHertz:       return String (v, v < 10.0f ? 2 : 1) + " Hz";
        case Format::Integer:        return String (roundToInt (v));
        case Format::SignedInteger:  return (v > 0.0f ? "+" : "") + String (roundToInt (v));
        case Format::Cents:          return (v > 0.0f ? "+" : "") + String (roundToInt (v)) + " ct";
        case Format::Decibels:       return (v > 0.0f ? "+" : "") + String (v, 1) + " dB";
        case Format::Note:           return theme::noteName (roundToInt (v));
        case Format::ShortSeconds:   return v < 0.9995f ? String (roundToInt (v * 1000.0f)) : String (v, 1) + "s";
        case Format::ShortPercent:   return String (roundToInt (v * 100.0f));
        case Format::Pan:
        {
            const int pct = roundToInt (v * 100.0f);
            return pct == 0 ? String ("C") : pct < 0 ? "L" + String (-pct) : "R" + String (pct);
        }
    }
    return {};
}

void Knob::paint (Graphics& g)
{
    auto b = getLocalBounds();
    const auto value = depthParam != nullptr ? "Mod " + formatValue (Format::BipolarPercent, depthParam->convertFrom0to1 (depthParam->getValue()))
                                             : formatValue (format, slider.getValue());
    const bool active = slider.isMouseOverOrDragging() || depthParam != nullptr;
    g.setColour (active ? theme::ink : theme::ink2);
    g.setFont (theme::medium (11.5f));

    switch (style)
    {
        case Style::Field:  g.drawText (depthParam != nullptr ? value : name, b.removeFromTop (b.getHeight() - slider.getHeight() - 2), Justification::centred, false); break;
        case Style::Fader:  g.drawText (active ? value : name, b.removeFromTop (14), Justification::centred, false); break;
        case Style::Side:
            g.drawText (name, b.removeFromLeft (b.getWidth() - 44).removeFromTop (20), Justification::bottomLeft, false);
            g.setColour (theme::ink);
            g.setFont (theme::semi (12.5f));
            g.drawText (value, getLocalBounds().withTrimmedTop (20).withTrimmedRight (40), Justification::topLeft, false);
            break;
        case Style::Hero:
            g.drawText (name, b.removeFromBottom (38).removeFromTop (16), Justification::centred, false);
            g.setColour (theme::ink);
            g.setFont (theme::semi (17.0f));
            g.drawText (value, getLocalBounds().removeFromBottom (22), Justification::centred, false);
            break;
        case Style::Rotary: g.drawText (active ? value : name, b.removeFromBottom (labelHeight), Justification::centred, false); break;
    }
}

namespace
{
    /** A modulation depth bar inside a popup menu. Holds no link to the plugin, so a menu outliving it is harmless. */
    class DepthItem final : public PopupMenu::CustomComponent
    {
    public:
        explicit DepthItem (float value) : PopupMenu::CustomComponent (false)
        {
            bar.setSliderStyle (Slider::LinearBar);
            bar.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
            bar.setSliderSnapsToMousePosition (false);
            bar.setMouseDragSensitivity (160);
            bar.setRange (-1.0, 1.0);
            bar.setValue (value, dontSendNotification);
            bar.getProperties().set ("modulation", true);
            bar.getProperties().set ("bipolar", true);
            bar.textFromValueFunction = [] (double v) { return String (v > 0.0005 ? "+" : "") + String (v * 100.0, 1) + "%"; };
            addAndMakeVisible (bar);
        }

        void getIdealSize (int& w, int& h) override { w = 190; h = 34; }
        void resized() override { bar.setBounds (getLocalBounds().reduced (8, 5)); }

        Slider bar;
    };
}

Knob::~Knob()
{
    if (depthParam != nullptr)
        depthParam->endChangeGesture();
}

float Knob::modulated (float amount) const
{
    const float base = param->convertFrom0to1 (param->getValue());
    float v = base;
    switch (static_cast<ModDest> (dest))
    {
        case ModDest::PitchA: case ModDest::PitchB: case ModDest::SamplePitch: v = base + 24.0f * amount; break;
        case ModDest::Cutoff:                                                  v = base * std::exp2 (8.0f * amount); break;
        case ModDest::Lfo1Rate: case ModDest::Lfo2Rate:                        v = base * std::exp2 (4.0f * amount); break;
        default:                                                              v = base + amount; break;
    }
    const auto range = param->getNormalisableRange();
    // Continuous position (not snapped), so integer knobs still show smooth pitch movement.
    v = jlimit (range.start, range.end, v);
    return range.convertTo0to1 (v);
}

void Knob::refresh()
{
    if (enabled != nullptr)
        if (const bool off = enabled->load() < 0.5f; off != hollow)
        {
            hollow = off;
            slider.getProperties().set ("hollow", off);
            repaint();
        }

    if (dest == 0 || param == nullptr)
        return;

    std::vector<float> now, srcs;
    std::vector<int> used;
    for (size_t i = 0; i < (size_t) numModSlots; ++i)
        if ((int) state.getRawParameterValue (ids::modDst[i])->load() == dest)
            if (const float s = state.getRawParameterValue (ids::modSrc[i])->load(); s > 0.5f)
            {
                now.push_back (state.getRawParameterValue (ids::modAmt[i])->load());
                srcs.push_back (s);
                used.push_back ((int) i);
            }

    const auto& mon = monitorOf (state);
    const float l = ! now.empty() && mon.active.load() ? modulated (mon.mod[(size_t) dest].load()) : -1.0f;
    if (now != depths || srcs != sourceIds || used != slots || std::abs (l - live) > 0.003f)
    {
        depths = std::move (now);
        sourceIds = std::move (srcs);
        slots = std::move (used);
        slider.hasModulation = ! slots.empty();
        live = l;
        repaint();
    }
}

void Knob::paintOverChildren (Graphics& g)
{
    const auto b = slider.getBounds().toFloat();
    if (dropHover)
    {
        g.setColour (theme::oxide);
        Path outline, dashed;
        if (style == Style::Field || style == Style::Fader)
            outline.addRectangle (b.reduced (1.0f));
        else
            outline.addEllipse (b.withSizeKeepingCentre (jmin (b.getWidth(), b.getHeight()), jmin (b.getWidth(), b.getHeight())).reduced (1.0f));
        const float dash[] { 5.0f, 3.0f };
        PathStrokeType (2.0f).createDashedStroke (dashed, outline, dash, 2);
        g.fillPath (dashed);
    }
    if (depths.empty())
        return;

    // One mark per routing (up to two), from the value to where the source pushes it.
    const float base = param->getValue();
    const float startA = MathConstants<float>::pi * 1.25f, span = MathConstants<float>::pi * 1.5f;
    const auto c = b.getCentre();
    const float r = jmin (b.getWidth(), b.getHeight()) * 0.5f;
    g.setColour (theme::oxide);
    for (size_t i = 0; i < depths.size() && i < 2; ++i)
    {
        const bool lfo = sourceIds[i] == (float) ModSource::Lfo1 || sourceIds[i] == (float) ModSource::Lfo2;
        const float from = lfo ? modulated (-std::abs (depths[i])) : base, to = modulated (lfo ? std::abs (depths[i]) : depths[i]);
        const float lo = jmin (from, to), hi = jmax (from, to);
        if (style == Style::Field)
        {
            g.fillRect (Rectangle<float>::leftTopRightBottom (b.getX() + b.getWidth() * lo, b.getY() + 3.0f * (float) i,
                                                              b.getX() + b.getWidth() * hi + 1.0f, b.getY() + 2.0f + 3.0f * (float) i));
        }
        else if (style == Style::Fader)
        {
            const float top = b.getY() + 9.0f, h = b.getHeight() - 18.0f;
            g.fillRect (Rectangle<float>::leftTopRightBottom (c.x + 12.0f - 3.0f * (float) i, top + h * (1.0f - hi), c.x + 14.0f - 3.0f * (float) i, top + h * (1.0f - lo) + 1.0f));
        }
        else
        {
            Path p;
            const float rr = r - 1.0f - 3.0f * (float) i;
            p.addCentredArc (c.x, c.y, rr, rr, 0.0f, startA + span * lo, startA + span * hi + 0.01f, true);
            g.strokePath (p, PathStrokeType (2.0f));
        }
    }

    if (live >= 0.0f && style != Style::Field && style != Style::Fader)
    {
        const float a = startA + span * live;
        Path tri;
        tri.addTriangle (0.0f, -(r - 8.0f), -3.0f, -(r - 2.5f), 3.0f, -(r - 2.5f));
        g.fillPath (tri, AffineTransform::rotation (a).translated (c.x, c.y));
    }
}

void Knob::mouseDown (const MouseEvent& e)
{
    if (param == nullptr)
        return;

    if (! e.mods.isPopupMenu())
    {
        if (e.mods.isAltDown() && ! slots.empty())
        {
            // Alt-drag: depth of the first (outer) routing.
            depthParam = state.getParameter (ids::modAmt[(size_t) slots[0]]);
            depthStart = depthParam->convertFrom0to1 (depthParam->getValue());
            depthParam->beginChangeGesture();
            repaint();
        }
        return;
    }

    PopupMenu menu;
    menu.setLookAndFeel (&getLookAndFeel());
    const SafePointer<Knob> safe (this); // the editor may close before a choice arrives
    menu.addItem ("Reset to default", [safe]
    {
        if (safe != nullptr)
            safe->slider.setValue (safe->param->convertFrom0to1 (safe->param->getDefaultValue()), sendNotificationSync);
    });
    if (dest > 0)
    {
        PopupMenu sources;
        for (int s = 1; s < modSourceNames.size(); ++s)
            sources.addItem (modSourceNames[s], [safe, s] { if (safe != nullptr) safe->addRouting (s); });
        menu.addSubMenu ("Modulate with", sources);

        // One entry per routing: its depth, and removing just that one.
        for (size_t i = 0; i < slots.size(); ++i)
        {
            const int slot = slots[i], src = jlimit (0, modSourceNames.size() - 1, (int) sourceIds[i]);
            PopupMenu routing;
            auto item = std::make_unique<DepthItem> (depths[i]);
            auto& bar = item->bar;
            auto amount = [safe, slot] () -> RangedAudioParameter* { return safe != nullptr ? safe->state.getParameter (ids::modAmt[(size_t) slot]) : nullptr; };
            bar.onDragStart = [amount] { if (auto* a = amount()) a->beginChangeGesture(); };
            bar.onDragEnd = [amount] { if (auto* a = amount()) a->endChangeGesture(); };
            bar.onValueChange = [amount, &bar] { if (auto* a = amount()) setPlain (*a, (float) bar.getValue()); };
            routing.addCustomItem (-1, std::move (item), nullptr, "Depth");
            routing.addItem ("Remove " + modSourceNames[src], [safe, slot, src]
            {
                // Only if the slot still holds what the menu showed.
                if (safe != nullptr && (int) safe->state.getRawParameterValue (ids::modSrc[(size_t) slot])->load() == src
                    && (int) safe->state.getRawParameterValue (ids::modDst[(size_t) slot])->load() == safe->dest)
                    clearModSlot (safe->state, slot);
            });
            menu.addSubMenu (modSourceNames[src] + "  (" + formatValue (Format::BipolarPercent, depths[i]) + ")", routing);
        }
        if (slots.size() > 1)
            menu.addItem ("Remove all modulation", [safe] { if (safe != nullptr) clearModRoutings (safe->state, safe->dest); });
    }
    menu.showMenuAsync (PopupMenu::Options().withTargetComponent (slider).withParentComponent (getTopLevelComponent()));
}

bool Knob::isInterestedInDragSource (const SourceDetails& d)
{
    return dest > 0 && d.description.toString().startsWith ("mod:");
}

void Knob::itemDropped (const SourceDetails& d)
{
    dropHover = false;
    addRouting (d.description.toString().fromFirstOccurrenceOf (":", false, false).getIntValue());
    repaint();
}

void Knob::addRouting (int source)
{
    if (! addModRouting (state, source, dest))
        if (auto* host = findParentComponentOfClass<ModRoutingHost>())
            host->modSlotsFull();
}

void Knob::mouseDrag (const MouseEvent& e)
{
    if (depthParam == nullptr)
        return;
    // Pitch depths are tiny (100% is two octaves), so they move ten times slower.
    const auto d = static_cast<ModDest> (dest);
    const bool isPitch = d == ModDest::PitchA || d == ModDest::PitchB || d == ModDest::SamplePitch;
    const float perPixel = (isPitch ? 0.0005f : 0.005f) * (e.mods.isShiftDown() ? 0.2f : 1.0f);
    setPlain (*depthParam, jlimit (-1.0f, 1.0f, depthStart - perPixel * (float) e.getDistanceFromDragStartY()));
    repaint();
}

void Knob::mouseUp (const MouseEvent&)
{
    if (depthParam == nullptr)
        return;
    depthParam->endChangeGesture();
    depthParam = nullptr;
    repaint();
}

void Knob::resized()
{
    auto area = getLocalBounds();
    switch (style)
    {
        case Style::Field:  slider.setBounds (area.removeFromBottom (jmin (26, area.getHeight()))); break;
        case Style::Fader:  slider.setBounds (area.withTrimmedTop (16)); break;
        case Style::Side:   slider.setBounds (area.removeFromRight (area.getHeight())); break;
        case Style::Hero:   area.removeFromBottom (38); slider.setBounds (area.withSizeKeepingCentre (jmin (area.getWidth(), area.getHeight()), jmin (area.getWidth(), area.getHeight()))); break;
        case Style::Rotary: area.removeFromBottom (labelHeight - 2); slider.setBounds (area.withSizeKeepingCentre (jmin (area.getWidth(), area.getHeight()), jmin (area.getWidth(), area.getHeight()))); break;
    }
}

//==============================================================================
ParamBar::ParamBar (APVTS& state, const String& paramId, Knob::Format fmt) : format (fmt)
{
    setSliderStyle (Slider::LinearBar);
    setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
    setSliderSnapsToMousePosition (false);
    setMouseDragSensitivity (160);
    setVelocityBasedMode (false);
    getProperties().set ("bipolar", fmt == Knob::Format::BipolarPercent || fmt == Knob::Format::Pan);
    attachment = std::make_unique<APVTS::SliderAttachment> (state, paramId, *this);

    if (auto* p = state.getParameter (paramId))
    {
        setDoubleClickReturnValue (true, p->convertFrom0to1 (p->getDefaultValue()));
        setTooltip (p->getName (64) + "  (drag, double-click to reset)");
    }
}

ParamCombo::ParamCombo (APVTS& state, const String& paramId, const StringArray& items)
{
    addItemList (items, 1);
    attachment = std::make_unique<APVTS::ComboBoxAttachment> (state, paramId, *this);
    if (auto* p = state.getParameter (paramId))
        setTooltip (p->getName (64));
}

ParamToggle::ParamToggle (APVTS& state, const String& paramId, const String& text) : ToggleButton (text)
{
    attachment = std::make_unique<APVTS::ButtonAttachment> (state, paramId, *this);
    if (auto* p = state.getParameter (paramId))
    {
        setTooltip (text.isEmpty() ? p->getName (64) + " on/off" : p->getName (64));
        setTitle (p->getName (64));
    }
}

//==============================================================================
SwitchBar::SwitchBar (APVTS& s, const String& paramId, StringArray names)
    : param (*s.getParameter (paramId)), items (std::move (names)),
      attachment (param, [this] (float v) { selected = roundToInt (v); repaint(); })
{
    setTitle (param.getName (64));
    attachment.sendInitialUpdate();
}

void SwitchBar::mouseDown (const MouseEvent& e)
{
    if (! e.mods.isPopupMenu())
        attachment.setValueAsCompleteGesture ((float) jlimit (0, items.size() - 1, e.x * items.size() / jmax (1, getWidth())));
}

void SwitchBar::paint (Graphics& g)
{
    const auto b = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (theme::field);
    g.fillRoundedRectangle (b, 2.0f);
    const float w = b.getWidth() / (float) items.size();
    for (int i = 0; i < items.size(); ++i)
    {
        const auto r = b.withX (b.getX() + w * (float) i).withWidth (w);
        if (i == selected)
        {
            g.setColour (theme::ink);
            g.fillRect (r);
        }
        else if (i > 0)
        {
            g.setColour (theme::ink2);
            g.fillRect (r.withWidth (1.0f));
        }
        g.setColour (i == selected ? theme::pointer : theme::ink);
        g.setFont (theme::medium (13.6f));
        g.drawText (items[i], r, Justification::centred, false);
    }
    g.setColour (isMouseOver() ? theme::ink : theme::ink2);
    g.drawRoundedRectangle (b, 2.0f, 1.0f);
}

//==============================================================================
void Display::refresh()
{
    bool changed = false;
    for (auto& [ptr, last] : watched)
    {
        const float v = ptr->load();
        if (v != last)
        {
            last = v;
            changed = true;
        }
    }
    if (changed)
        repaint();
}

void Display::paintGlass (Graphics& g) const
{
    const auto b = getLocalBounds().toFloat();
    g.setColour (theme::glass);
    g.fillRoundedRectangle (b, 3.0f);
    g.setColour (theme::ink);
    g.drawRoundedRectangle (b.reduced (0.5f), 3.0f, 1.0f);
}

namespace
{
    /** A crisp trace over a flat fill, like a liquid level in a sight glass. */
    void drawTrace (Graphics& g, const Path& curve, const Rectangle<float>& area, float baselineY, bool on = true)
    {
        Path fill (curve);
        fill.lineTo (curve.getCurrentPosition().x, baselineY);
        fill.lineTo (area.getX(), baselineY);
        fill.closeSubPath();
        g.setColour (on ? theme::oilFill : theme::glassLine);
        g.fillPath (fill);
        g.setColour (on ? theme::oil : theme::glassDim);
        g.strokePath (curve, PathStrokeType (1.5f));
    }

    void drawNode (Graphics& g, Point<float> p, bool hot)
    {
        const float size = hot ? 9.0f : 7.0f;
        g.setColour (theme::glass);
        g.fillRect (Rectangle<float> (size, size).withCentre (p));
        g.setColour (theme::oil);
        g.drawRect (Rectangle<float> (size, size).withCentre (p), 1.5f);
    }

    void drawPlayhead (Graphics& g, Point<float> p, Rectangle<float> area)
    {
        g.setColour (theme::oxideLit);
        g.fillRect (Rectangle<float> (p.x - 0.5f, area.getY(), 1.0f, area.getHeight()));
        g.fillRect (Rectangle<float> (5.0f, 5.0f).withCentre (p));
    }

    void drawCornerText (Graphics& g, Rectangle<float> area, const String& left, const String& right)
    {
        auto strip = area.reduced (8.0f, 5.0f).removeFromTop (14.0f);
        g.setFont (theme::medium (11.5f));
        g.setColour (theme::glassText);
        g.drawText (left, strip, Justification::centredLeft);
        g.drawText (right, strip, Justification::centredRight);
    }
}

//==============================================================================
FilterDisplay::~FilterDisplay() = default;

void FilterDisplay::refresh()
{
    const bool now = spectrum->update();
    const auto& mon = monitorOf (state);
    const float live = mon.active.load() ? mon.cutoff.load() : cutoff->load();
    if (now || spectrumLive || std::abs (live - shownCutoff) > 1.0f)
        repaint();
    spectrumLive = now;
    shownCutoff = live;
    Display::refresh();
}

void FilterDisplay::mouseDown (const MouseEvent& e)
{
    if (e.mods.isPopupMenu())
        return;
    dragCutoff = cutoffParam->getValue();
    dragRes = resParam->getValue();
    cutoffParam->beginChangeGesture();
    resParam->beginChangeGesture();
}

void FilterDisplay::mouseDrag (const MouseEvent& e)
{
    if (e.mods.isPopupMenu())
        return;
    cutoffParam->setValueNotifyingHost (jlimit (0.0f, 1.0f, dragCutoff + (float) e.getDistanceFromDragStartX() / plotArea().getWidth()));
    resParam->setValueNotifyingHost (jlimit (0.0f, 1.0f, dragRes - (float) e.getDistanceFromDragStartY() / 160.0f));
}

void FilterDisplay::mouseUp (const MouseEvent& e)
{
    if (e.mods.isPopupMenu())
        return;
    cutoffParam->endChangeGesture();
    resParam->endChangeGesture();
}

FilterDisplay::FilterDisplay (APVTS& s)
    : state (s), spectrum (std::make_unique<SpectrumSource> (s)), cutoffParam (s.getParameter (ids::fltCutoff)),
      resParam (s.getParameter (ids::fltRes)), enabled (s.getRawParameterValue (ids::fltOn)), type (s.getRawParameterValue (ids::fltType)),
      cutoff (s.getRawParameterValue (ids::fltCutoff)), resonance (s.getRawParameterValue (ids::fltRes))
{
    addWatch (enabled);
    addWatch (type);
    addWatch (cutoff);
    addWatch (resonance);
    setMouseCursor (MouseCursor::PointingHandCursor);
}

void FilterDisplay::paint (Graphics& g)
{
    paintGlass (g);

    const auto area = plotArea().withTrimmedTop (14.0f).withTrimmedBottom (13.0f);
    const bool on = enabled->load() > 0.5f;
    const auto ft = static_cast<FilterType> ((int) type->load());
    const double fc = cutoff->load();
    const float res = resonance->load();

    // Evaluate the same filter topologies as the DSP, with bilinear frequency warping at 48 kHz.
    constexpr double fs = 48000.0, minHz = 20.0, maxHz = 20000.0;
    constexpr float minDb = -36.0f, maxDb = 24.0f;
    auto magnitudeDb = [&] (double f, double centre)
    {
        const double warpC = std::tan (MathConstants<double>::pi * jmin (centre, fs * 0.45) / fs);
        using C = std::complex<double>;
        const C s (0.0, std::tan (MathConstants<double>::pi * f / fs) / warpC);
        C h;

        if (ft == FilterType::Ladder12 || ft == FilterType::Ladder24)
        {
            const double k = res * 3.9;
            const C G = 1.0 / (1.0 + s);
            const C G4 = G * G * G * G;
            h = (1.0 + 0.5 * k) * (ft == FilterType::Ladder12 ? G * G : G4) / (1.0 + k * G4);
        }
        else
        {
            const double k = 2.0 - 1.96 * res;
            const double k2 = jmax (k, 1.0);
            const C d1 = s * s + k * s + 1.0;
            const C d2 = s * s + k2 * s + 1.0;
            switch (ft)
            {
                case FilterType::LP12:  h = 1.0 / d1; break;
                case FilterType::LP24:  h = 1.0 / (d1 * d2); break;
                case FilterType::HP12:  h = s * s / d1; break;
                case FilterType::HP24:  h = (s * s / d1) * (s * s / d2); break;
                case FilterType::BP12:  h = k * s / d1; break;
                case FilterType::Notch: h = (s * s + 1.0) / d1; break;
                default:                h = 1.0 / d1; break;
            }
        }
        return (float) Decibels::gainToDecibels (std::abs (h), -100.0);
    };

    auto yFor = [&] (float db) { return jmap (jlimit (minDb, maxDb, db), maxDb, minDb, area.getY(), area.getBottom()); };

    g.setFont (theme::medium (11.0f));
    for (auto [f, label] : { std::pair (100.0, "100"), std::pair (1000.0, "1k"), std::pair (10000.0, "10k") })
    {
        const float x = area.getX() + area.getWidth() * (float) (std::log (f / minHz) / std::log (maxHz / minHz));
        g.setColour (theme::glassLine);
        g.fillRect (Rectangle<float> (x, area.getY(), 1.0f, area.getHeight()));
        g.setColour (theme::glassDim);
        g.drawText (label, Rectangle<float> (40.0f, 12.0f).withCentre ({ x, area.getBottom() + 7.0f }), Justification::centred);
    }

    // 0 dB reference line.
    g.setColour (theme::glassLine);
    g.fillRect (Rectangle<float> (area.getX(), yFor (0.0f), area.getWidth(), 1.0f));

    constexpr int points = 240;
    auto responseAt = [&] (double centre)
    {
        Path p;
        for (int i = 0; i <= points; ++i)
        {
            const double f = minHz * std::pow (maxHz / minHz, (double) i / points);
            const float x = area.getX() + area.getWidth() * (float) i / (float) points;
            const float y = on ? yFor (magnitudeDb (f, centre)) : yFor (0.0f);
            if (i == 0) p.startNewSubPath (x, y);
            else        p.lineTo (x, y);
        }
        return p;
    };

    // Live output spectrum behind the curve.
    if (spectrumLive)
    {
        Path sp;
        sp.startNewSubPath (area.getX(), area.getBottom());
        for (int i = 0; i <= points; ++i)
        {
            const double f = minHz * std::pow (maxHz / minHz, (double) i / points);
            sp.lineTo (area.getX() + area.getWidth() * (float) i / (float) points, area.getBottom() - area.getHeight() * 0.92f * spectrum->levelAt (f));
        }
        sp.lineTo (area.getRight(), area.getBottom());
        sp.closeSubPath();
        g.setColour (theme::glassLine);
        g.fillPath (sp);
    }

    // Where envelopes and LFOs have the cutoff right now.
    if (on && std::abs (std::log2 (jmax (20.0f, shownCutoff) / (float) fc)) > 0.03f)
    {
        g.setColour (theme::oxideLit);
        g.strokePath (responseAt (shownCutoff), PathStrokeType (1.2f));
    }

    {
        // The fill would hide the spectrum, so this trace is a line only.
        g.setColour (on ? theme::oil : theme::glassDim);
        g.strokePath (responseAt (fc), PathStrokeType (1.5f));
    }

    if (on)
    {
        // Drag handle: cutoff across, resonance up.
        const float hx = area.getX() + area.getWidth() * (float) (std::log (fc / minHz) / std::log (maxHz / minHz));
        const Point<float> node (hx, yFor (magnitudeDb (fc, fc)));
        drawNode (g, node, isMouseOverOrDragging());
    }

    const String hz = fc < 1000.0 ? String (roundToInt (fc)) + " Hz" : String (fc / 1000.0, 2) + " kHz";
    drawCornerText (g, getLocalBounds().toFloat(), on ? filterTypeNames[(int) ft] : "Off",
                    on ? hz + "  Q " + String (roundToInt (res * 100.0f)) + "%" : String());
}

//==============================================================================
EnvelopeDisplay::EnvelopeDisplay (APVTS& st, int envIndex, const char* a, const char* d, const char* su, const char* r)
    : state (st), index (envIndex), attack (st.getRawParameterValue (a)), decay (st.getRawParameterValue (d)),
      sustain (st.getRawParameterValue (su)), release (st.getRawParameterValue (r))
{
    params = { st.getParameter (a), st.getParameter (d), st.getParameter (su), st.getParameter (r) };
    addWatch (attack);
    addWatch (decay);
    addWatch (sustain);
    addWatch (release);
}

std::array<Point<float>, 4> EnvelopeDisplay::nodes() const
{
    const auto area = plotArea().withTrimmedTop (8.0f);

    // Square-root time scaling keeps both short plucks and long pads readable.
    const float a = std::sqrt (attack->load()), d = std::sqrt (decay->load()), r = std::sqrt (release->load());
    constexpr float hold = 0.6f;
    const float scale = area.getWidth() / jmax (0.001f, a + d + hold + r);
    const float yS = jmap (sustain->load(), area.getBottom(), area.getY());
    const float x1 = area.getX() + a * scale, x2 = x1 + d * scale, x3 = x2 + hold * scale;
    return { Point<float> (x1, area.getY()), { x2, yS }, { x3, yS }, { x3 + r * scale, area.getBottom() } };
}

int EnvelopeDisplay::nodeAt (Point<float> p) const
{
    const auto n = nodes();
    int best = -1;
    float nearest = 18.0f;
    for (int i : { 0, 1, 3 })
        if (const float dist = n[(size_t) i].getDistanceFrom (p); dist < nearest)
        {
            nearest = dist;
            best = i;
        }
    return best;
}

void EnvelopeDisplay::refresh()
{
    const auto& mon = monitorOf (state);
    const int stage = mon.active.load() ? mon.envStage[(size_t) index].load() : 0;
    const float value = mon.envProgress[(size_t) index].load();
    if (stage != shownStage || (stage > 0 && value != shownValue))
    {
        shownStage = stage;
        shownValue = value;
        repaint();
    }
    Display::refresh();
}

void EnvelopeDisplay::mouseMove (const MouseEvent& e)
{
    const int n = nodeAt (e.position);
    if (n != hoverNode)
    {
        hoverNode = n;
        setMouseCursor (n >= 0 ? MouseCursor::DraggingHandCursor : MouseCursor::NormalCursor);
        repaint();
    }
}

void EnvelopeDisplay::mouseDown (const MouseEvent& e)
{
    dragNode = e.mods.isPopupMenu() ? -1 : nodeAt (e.position);
    if (dragNode < 0)
        return;
    auto* px = params[(size_t) (dragNode == 0 ? 0 : dragNode == 1 ? 1 : 3)];
    dragX = px->getValue();
    dragY = params[2]->getValue();
    px->beginChangeGesture();
    if (dragNode == 1)
        params[2]->beginChangeGesture();
}

void EnvelopeDisplay::mouseDrag (const MouseEvent& e)
{
    if (dragNode < 0)
        return;
    auto* px = params[(size_t) (dragNode == 0 ? 0 : dragNode == 1 ? 1 : 3)];
    px->setValueNotifyingHost (jlimit (0.0f, 1.0f, dragX + (float) e.getDistanceFromDragStartX() / 260.0f));
    if (dragNode == 1)
        params[2]->setValueNotifyingHost (jlimit (0.0f, 1.0f, dragY - (float) e.getDistanceFromDragStartY() / plotArea().getHeight()));
}

void EnvelopeDisplay::mouseUp (const MouseEvent&)
{
    if (dragNode < 0)
        return;
    params[(size_t) (dragNode == 0 ? 0 : dragNode == 1 ? 1 : 3)]->endChangeGesture();
    if (dragNode == 1)
        params[2]->endChangeGesture();
    dragNode = -1;
}

void EnvelopeDisplay::paint (Graphics& g)
{
    paintGlass (g);

    const auto area = plotArea().withTrimmedTop (8.0f);
    const auto n = nodes();
    const float yBottom = area.getBottom();

    // Same shapes as the DSP: eased attack, squared decay and release.
    auto yDecay = [&] (float p) { return n[1].y + (n[0].y - n[1].y) * (1.0f - p) * (1.0f - p); };
    auto yRelease = [&] (float p) { return yBottom + (n[2].y - yBottom) * (1.0f - p) * (1.0f - p); };

    Path curve;
    curve.startNewSubPath (area.getX(), yBottom);
    curve.lineTo (n[0]);
    constexpr int steps = 24;
    for (int i = 1; i <= steps; ++i)
        curve.lineTo (jmap ((float) i / steps, n[0].x, n[1].x), yDecay ((float) i / steps));
    curve.lineTo (n[2]);
    for (int i = 1; i <= steps; ++i)
        curve.lineTo (jmap ((float) i / steps, n[2].x, n[3].x), yRelease ((float) i / steps));

    drawTrace (g, curve, area, yBottom);

    for (int i : { 0, 1, 3 })
        drawNode (g, n[(size_t) i], i == hoverNode || i == dragNode);

    // Playhead of the newest voice.
    const auto stage = static_cast<Envelope::Stage> (jmax (0, shownStage));
    if (stage != Envelope::Stage::Idle)
    {
        const float p = shownValue;
        Point<float> pt;
        switch (stage)
        {
            case Envelope::Stage::Attack:  pt = { jmap (p, area.getX(), n[0].x), jmap (p, yBottom, n[0].y) }; break;
            case Envelope::Stage::Decay:   pt = { jmap (p, n[0].x, n[1].x), yDecay (p) }; break;
            case Envelope::Stage::Release: pt = { jmap (p, n[2].x, n[3].x), yRelease (p) }; break;
            default:                       pt = { (n[1].x + n[2].x) * 0.5f, n[1].y }; break;
        }
        drawPlayhead (g, pt, area);
    }
}

//==============================================================================
LfoDisplay::LfoDisplay (APVTS& s, int i)
    : state (s), index (i), shape (s.getRawParameterValue (ids::lfoShape[(size_t) i])), rate (s.getRawParameterValue (ids::lfoRate[(size_t) i])),
      sync (s.getRawParameterValue (ids::lfoSync[(size_t) i])), syncRate (s.getRawParameterValue (ids::lfoSyncRate[(size_t) i]))
{
    addWatch (shape);
    addWatch (rate);
    addWatch (sync);
    addWatch (syncRate);
}

void LfoDisplay::refresh()
{
    const auto& mon = monitorOf (state);
    const float ph = mon.active.load() ? mon.lfoPhase[(size_t) index].load() : -1.0f;
    if (ph != shownPhase)
    {
        shownPhase = ph;
        repaint();
    }
    Display::refresh();
}

void LfoDisplay::paint (Graphics& g)
{
    paintGlass (g);

    const auto area = plotArea().reduced (0.0f, 4.0f);
    const auto type = static_cast<LfoShape> ((int) shape->load());
    const float midY = area.getCentreY();
    const float amp = area.getHeight() * 0.5f;

    // Fixed pseudo-random steps so the S&H preview doesn't flicker between repaints.
    static const float steps[] { 0.6f, -0.3f, 0.9f, -0.8f, 0.1f, -0.5f, 0.75f, -0.1f };

    auto valueAt = [&] (float phase)
    {
        const float ph = phase - std::floor (phase);
        switch (type)
        {
            case LfoShape::Sine:       return std::sin (MathConstants<float>::twoPi * ph);
            case LfoShape::Triangle:   { const float t = ph + 0.25f - std::floor (ph + 0.25f); return 1.0f - 4.0f * std::abs (t - 0.5f); }
            case LfoShape::SawUp:      return 2.0f * ph - 1.0f;
            case LfoShape::SawDown:    return 1.0f - 2.0f * ph;
            case LfoShape::Square:     return ph < 0.5f ? 1.0f : -1.0f;
            case LfoShape::SampleHold: return steps[jlimit (0, 7, (int) (phase * 4.0f))];
        }
        return 0.0f;
    };

    g.setColour (theme::glassLine);
    g.fillRect (Rectangle<float> (area.getX(), midY, area.getWidth(), 1.0f));

    Path curve;
    constexpr int points = 400;
    constexpr float cycles = 2.0f;
    for (int i = 0; i <= points; ++i)
    {
        const float t = (float) i / (float) points;
        const float x = area.getX() + area.getWidth() * t;
        const float y = midY - amp * valueAt (jmin (t * cycles, cycles - 1.0e-4f));
        if (i == 0) curve.startNewSubPath (x, y);
        else        curve.lineTo (x, y);
    }
    drawTrace (g, curve, area, midY);

    if (shownPhase >= 0.0f)
    {
        const Point<float> pt (area.getX() + area.getWidth() * shownPhase / cycles,
                               midY - amp * jlimit (-1.0f, 1.0f, monitorOf (state).lfoValue[(size_t) index].load()));
        drawPlayhead (g, pt, area);
    }

}

//==============================================================================
SampleDisplay::SampleDisplay (APVTS& s, SampleSlot& sampleSlot, std::function<String (const String&)> load)
    : slot (sampleSlot), loader (std::move (load)), start (s.getRawParameterValue (ids::smpStart)),
      enabled (s.getRawParameterValue (ids::smpOn))
{
    addWatch (start);
    addWatch (enabled);
    setMouseCursor (MouseCursor::PointingHandCursor);
}

void SampleDisplay::refresh()
{
    SampleData::Ptr current;
    if (slot.tryGet (current) && current != shown)
    {
        shown = current;
        rebuildPeaks();
        repaint();
    }
    Display::refresh();
}

void SampleDisplay::rebuildPeaks()
{
    peaks.clear();
    if (shown == nullptr || shown->length == 0)
        return;

    constexpr int buckets = 360;
    peaks.resize (buckets);
    float maxPeak = 0.0f;

    for (int b = 0; b < buckets; ++b)
    {
        const int from = b * shown->length / buckets;
        const int to = jmax (from + 1, (b + 1) * shown->length / buckets);
        float pk = 0.0f;
        for (int ch = 0; ch < 2; ++ch)
            pk = jmax (pk, shown->audio.getMagnitude (ch, from, jmin (to, shown->length) - from));
        peaks[(size_t) b] = pk;
        maxPeak = jmax (maxPeak, pk);
    }

    if (maxPeak > 0.0f)
        for (auto& p : peaks)
            p /= maxPeak;
}

void SampleDisplay::paint (Graphics& g)
{
    paintGlass (g);
    auto bounds = getLocalBounds().toFloat();
    const auto area = plotArea().withTrimmedTop (12.0f);
    const bool on = enabled->load() > 0.5f;
    const auto colour = on ? theme::oil : theme::glassDim;

    if (dragOver)
    {
        g.setColour (theme::oil);
        g.drawRoundedRectangle (bounds.reduced (1.0f), 3.0f, 2.0f);
    }

    if (peaks.empty())
    {
        g.setColour (error.isNotEmpty() ? theme::oxideLit : theme::glassText);
        g.setFont (theme::medium (13.6f));
        g.drawFittedText (error.isNotEmpty() ? error : String ("Drop an audio file here"),
                          area.toNearestInt().reduced (10, 0), Justification::centred, 2);
        return;
    }

    const float midY = area.getCentreY();
    const float half = area.getHeight() * 0.48f;
    const float barW = area.getWidth() / (float) peaks.size();
    const float startX = area.getX() + area.getWidth() * start->load();

    for (size_t i = 0; i < peaks.size(); ++i)
    {
        const float x = area.getX() + (float) i * barW;
        const float h = jmax (1.0f, peaks[i] * half);
        g.setColour (x < startX ? theme::oilFill : colour);
        g.fillRect (Rectangle<float> (x, midY - h, jmax (1.0f, barW - 0.5f), h * 2.0f));
    }

    g.setColour (theme::glassText);
    g.fillRect (Rectangle<float> (startX - 0.5f, area.getY(), 1.0f, area.getHeight()));

    const double seconds = shown->length / shown->sampleRate;
    drawCornerText (g, bounds, {}, String (seconds, 2) + " s");
}

void SampleDisplay::mouseUp (const MouseEvent& e)
{
    if (e.mouseWasClicked())
        browse();
}

void SampleDisplay::browse()
{
    chooser = std::make_unique<FileChooser> ("Load a sample", slot.getFile(), slot.getFormats().getWildcardForAllFormats());
    chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles,
                          [safe = SafePointer<SampleDisplay> (this)] (const FileChooser& fc)
                          {
                              if (safe != nullptr && fc.getResult() != File())
                                  safe->load (fc.getResult().getFullPathName());
                          });
}

void SampleDisplay::load (const String& path)
{
    error = loader (path);
    shown = nullptr;
    peaks.clear();
    refresh();
    repaint();
}

bool SampleDisplay::isInterestedInFileDrag (const StringArray& files)
{
    for (auto& f : files)
        if (slot.getFormats().findFormatForFileExtension (File (f).getFileExtension()) != nullptr)
            return true;
    return false;
}

void SampleDisplay::filesDropped (const StringArray& files, int, int)
{
    dragOver = false;
    for (auto& f : files)
        if (slot.getFormats().findFormatForFileExtension (File (f).getFileExtension()) != nullptr)
        {
            load (f);
            return;
        }
    repaint();
}

//==============================================================================
void KeyZoneDisplay::refresh()
{
    const auto& mon = monitorOf (state);
    const int key = mon.active.load() ? roundToInt (mon.pitch.load()) : -1;
    if (key != shownKey)
    {
        shownKey = key;
        repaint();
    }
    Display::refresh();
}

KeyZoneDisplay::KeyZoneDisplay (APVTS& s) : state (s)
{
    const char* enabledIds[] { ids::oscOn, ids::oscBOn, ids::smpOn };
    for (size_t i = 0; i < 3; ++i)
    {
        lo[i] = s.getRawParameterValue (ids::layKeyLo[i]);
        hi[i] = s.getRawParameterValue (ids::layKeyHi[i]);
        on[i] = s.getRawParameterValue (enabledIds[i]);
        addWatch (lo[i]);
        addWatch (hi[i]);
        addWatch (on[i]);
    }
}

void KeyZoneDisplay::paint (Graphics& g)
{
    paintGlass (g);
    auto area = getLocalBounds().toFloat().reduced (8.0f, 6.0f);

    auto keys = area.removeFromBottom (area.getHeight() * 0.45f);
    auto labels = keys.removeFromBottom (12.0f);
    area.removeFromBottom (4.0f);

    const float keyW = keys.getWidth() / 128.0f;
    auto xFor = [&] (int key) { return keys.getX() + (float) key * keyW; };

    for (int k = 0; k < 128; ++k)
    {
        const bool black = MidiMessage::isMidiNoteBlack (k);
        g.setColour (k == shownKey ? theme::oil : black ? theme::glassLine : theme::glassText);
        g.fillRect (Rectangle<float> (xFor (k), keys.getY(), jmax (1.0f, keyW - 0.5f), keys.getHeight()));
    }

    g.setFont (theme::medium (11.0f));
    g.setColour (theme::glassDim);
    for (int k = 0; k < 120; k += 48)
        g.drawText (theme::noteName (k), Rectangle<float> (xFor (k), labels.getY(), 40.0f, labels.getHeight()), Justification::centredLeft);

    const float rowH = area.getHeight() / 3.0f;
    for (size_t i = 0; i < 3; ++i)
    {
        const int a = (int) lo[i]->load(), b = (int) hi[i]->load();
        const bool enabled = on[i]->load() > 0.5f;
        auto row = Rectangle<float> (area.getX(), area.getY() + rowH * (float) i, area.getWidth(), rowH).reduced (0.0f, 2.0f);

        g.setColour (theme::glassLine);
        g.fillRect (row.withSizeKeepingCentre (row.getWidth(), 1.0f));

        if (a <= b)
        {
            auto zone = Rectangle<float>::leftTopRightBottom (xFor (a), row.getY(), xFor (b + 1), row.getBottom());
            g.setColour (enabled ? theme::oil : theme::glassLine);
            if (enabled) g.fillRect (zone); else g.drawRect (zone, 1.0f);
        }
    }
}

//==============================================================================
TabBar::TabBar (StringArray tabNames) : names (std::move (tabNames)) {}

Rectangle<int> TabBar::tabArea (int index) const
{
    const int w = getWidth() / jmax (1, names.size());
    return { index * w, 0, w, getHeight() };
}

void TabBar::setSelected (int index)
{
    if (index == selected || ! isPositiveAndBelow (index, names.size()))
        return;
    selected = index;
    repaint();
    if (onChange)
        onChange (index);
}

void TabBar::mouseDown (const MouseEvent& e)
{
    for (int i = 0; i < names.size(); ++i)
        if (tabArea (i).contains (e.getPosition()))
            setSelected (i);
}

void TabBar::paint (Graphics& g)
{
    for (int i = 0; i < names.size(); ++i)
    {
        const auto r = tabArea (i).toFloat();
        const bool sel = i == selected, hover = isMouseOver() && tabArea (i).contains (getMouseXYRelative());
        g.setColour (sel ? theme::ink : theme::field);
        g.fillRect (r);
        g.setColour (hover ? theme::ink : theme::ink2);
        g.drawRect (r, hover ? 2.0f : 1.0f);
        g.setColour (sel ? theme::pointer : theme::ink);
        g.setFont (theme::medium (13.6f));
        g.drawText (names[i], r, Justification::centred);
    }
}

//==============================================================================
PresetBar::PresetBar (PresetManager& pm, APVTS& s) : presets (pm), polyMode (s.getRawParameterValue (ids::polyMode))
{
    prev.onClick = [this] { presets.previous(); refresh(); };
    next.onClick = [this] { presets.next(); refresh(); };
    save.onClick = [this] { showSaveDialog(); };
    prev.setTooltip ("Previous preset");
    next.setTooltip ("Next preset");
    save.setTooltip ("Save the current sound as a user preset");
    addAndMakeVisible (prev);
    addAndMakeVisible (next);
    addAndMakeVisible (save);
}

juce::Rectangle<int> PresetBar::nameArea() const { return { 32, 0, 360, getHeight() }; }

void PresetBar::resized()
{
    const int h = getHeight();
    prev.setBounds (0, 0, 28, h);
    next.setBounds (396, 0, 28, h);
    save.setBounds (432, 0, 56, h);
}

void PresetBar::refresh()
{
    const int index = presets.getCurrentIndex();
    const bool isMono = polyMode->load() > 0.5f;
    if (index != shownIndex || presets.get (index).name != shownName || isMono != shownMono)
    {
        shownMono = isMono;
        shownIndex = index;
        shownName = presets.get (index).name;
        repaint();
    }
}

void PresetBar::showSaveDialog()
{
    const int index = presets.getCurrentIndex();
    auto* w = new AlertWindow ("Save Preset", "Saved to " + PresetManager::getUserFolder().getFullPathName(),
                               MessageBoxIconType::NoIcon, this);
    w->setLookAndFeel (&getLookAndFeel());
    w->addTextEditor ("name", presets.isUserPreset (index) ? presets.get (index).name : String(), "Name:");
    w->addButton ("Save", 1, KeyPress (KeyPress::returnKey));
    w->addButton ("Cancel", 0, KeyPress (KeyPress::escapeKey));

    w->enterModalState (true, ModalCallbackFunction::create ([safe = SafePointer<PresetBar> (this), w] (int result)
    {
        if (safe == nullptr || result != 1)
            return;

        const auto error = safe->presets.saveUserPreset (w->getTextEditorContents ("name"));
        if (error.isNotEmpty())
            AlertWindow::showMessageBoxAsync (MessageBoxIconType::WarningIcon, "Couldn't save preset", error);
        safe->refresh();
        safe->repaint();
    }), true);
}

void PresetBar::confirmDelete (int index)
{
    if (! presets.isUserPreset (index))
        return;

    const auto options = MessageBoxOptions().withIconType (MessageBoxIconType::QuestionIcon)
                                            .withTitle ("Delete Preset")
                                            .withMessage ("Delete \"" + presets.get (index).name + "\"? This removes the file.")
                                            .withButton ("Delete")
                                            .withButton ("Cancel")
                                            .withAssociatedComponent (this);

    AlertWindow::showAsync (options, [safe = SafePointer<PresetBar> (this), index] (int result)
    {
        if (safe != nullptr && result == 1)
        {
            safe->presets.deleteUserPreset (index);
            safe->refresh();
            safe->repaint();
        }
    });
}

void PresetBar::paint (Graphics& g)
{
    const auto area = nameArea().toFloat().reduced (0.5f);
    const bool hover = isMouseOver (false) && nameArea().contains (getMouseXYRelative());
    g.setColour (hover ? theme::fieldHot : theme::field);
    g.fillRoundedRectangle (area, 2.0f);
    g.setColour (hover ? theme::ink : theme::ink2);
    g.drawRoundedRectangle (area, 2.0f, hover ? 2.0f : 1.0f);

    const auto& preset = presets.get (presets.getCurrentIndex());
    g.setColour (theme::ink2);
    g.setFont (theme::medium (13.6f));
    g.drawText (preset.category, area.withTrimmedLeft (10.0f).withWidth (58.0f), Justification::centredLeft, false);
    g.setColour (theme::rule);
    g.fillRect (Rectangle<float> (area.getX() + 70.0f, area.getY() + 6.0f, 1.0f, area.getHeight() - 12.0f));
    g.setColour (theme::ink);
    g.setFont (theme::semi (15.0f));
    g.drawText (preset.name, area.withTrimmedLeft (82.0f).withTrimmedRight (shownMono ? 76.0f : 26.0f), Justification::centredLeft);

    // One note at a time: says why a chord plays a single note.
    if (shownMono)
    {
        const auto tag = Rectangle<float> (42.0f, 18.0f).withCentre ({ area.getRight() - 50.0f, area.getCentreY() });
        g.drawRoundedRectangle (tag, 2.0f, 1.0f);
        g.setFont (theme::medium (12.0f));
        g.drawText ("Mono", tag, Justification::centred, false);
    }

    Path p;
    const float cx = area.getRight() - 14.0f, cy = area.getCentreY();
    p.addTriangle (cx - 4.0f, cy - 2.5f, cx + 4.0f, cy - 2.5f, cx, cy + 2.5f);
    g.fillPath (p);
}

void PresetBar::mouseUp (const MouseEvent& e)
{
    if (nameArea().contains (e.getPosition()) && onBrowse)
        onBrowse();
}

void ArrowButton::paintButton (Graphics& g, bool highlighted, bool down)
{
    const auto b = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (down ? theme::rule : highlighted ? theme::fieldHot : theme::field);
    g.fillRoundedRectangle (b, 2.0f);
    g.setColour (highlighted || hasKeyboardFocus (false) ? theme::ink : theme::ink2);
    g.drawRoundedRectangle (b, 2.0f, highlighted || hasKeyboardFocus (false) ? 2.0f : 1.0f);
    const auto c = b.getCentre();
    const float d = right ? 1.0f : -1.0f;
    Path p;
    p.addTriangle (c.x - 2.5f * d, c.y - 4.5f, c.x - 2.5f * d, c.y + 4.5f, c.x + 3.5f * d, c.y);
    g.setColour (theme::ink);
    g.fillPath (p);
}
} // namespace ooz3
