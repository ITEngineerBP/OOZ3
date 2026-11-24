#include "Live.h"

#include "../PluginProcessor.h"

namespace ooz3
{
using namespace juce;

OOZ3AudioProcessor& processorOf (APVTS& s) { return static_cast<OOZ3AudioProcessor&> (s.processor); }
const VoiceMonitor& monitorOf (APVTS& s) { return processorOf (s).getMonitor(); }

void setPlain (RangedAudioParameter& p, float plainValue)
{
    p.setValueNotifyingHost (p.convertTo0to1 (p.getNormalisableRange().snapToLegalValue (plainValue)));
}

namespace
{
    void setWithGesture (APVTS& s, const char* id, float plain)
    {
        auto* p = s.getParameter (id);
        p->beginChangeGesture();
        setPlain (*p, plain);
        p->endChangeGesture();
    }

    int choice (APVTS& s, const char* id) { return (int) s.getRawParameterValue (id)->load(); }
}

bool addModRouting (APVTS& s, int source, int destination)
{
    int slot = -1;
    for (int i = numModSlots; --i >= 0;)
    {
        const int src = choice (s, ids::modSrc[(size_t) i]), dst = choice (s, ids::modDst[(size_t) i]);
        if (src == source && dst == destination)
            return true;
        if (src == 0 && dst == 0)
            slot = i;
    }
    if (slot < 0)
        return false;

    // Pitch is in +-24 semitones, so a useful starting depth is far smaller there.
    const auto d = static_cast<ModDest> (destination);
    const bool pitch = d == ModDest::PitchA || d == ModDest::PitchB || d == ModDest::SamplePitch;
    const auto i = (size_t) slot;
    setWithGesture (s, ids::modAmt[i], pitch ? 0.02f : 0.25f);
    setWithGesture (s, ids::modSrc[i], (float) source);
    setWithGesture (s, ids::modDst[i], (float) destination);
    return true;
}

void clearModRoutings (APVTS& s, int destination)
{
    for (size_t i = 0; i < (size_t) numModSlots; ++i)
        if (choice (s, ids::modDst[i]) == destination)
            clearModSlot (s, (int) i);
}

void clearModSlot (APVTS& s, int slot)
{
    const auto i = (size_t) slot;
    setWithGesture (s, ids::modSrc[i], 0.0f);
    setWithGesture (s, ids::modDst[i], 0.0f);
    setWithGesture (s, ids::modAmt[i], 0.0f);
}

int usedModSlots (APVTS& s)
{
    int n = 0;
    for (size_t i = 0; i < (size_t) numModSlots; ++i)
        n += choice (s, ids::modSrc[i]) != 0 || choice (s, ids::modDst[i]) != 0 ? 1 : 0;
    return n;
}

//==============================================================================
WavetableView::WavetableView (APVTS& s, const WavetableBank& b, bool oscB)
    : state (s), bank (b), monitor (monitorOf (s)), isB (oscB),
      posParam (s.getParameter (oscB ? ids::oscBPos : ids::oscPos)),
      table (s.getRawParameterValue (oscB ? ids::oscBTable : ids::oscTable)),
      position (s.getRawParameterValue (oscB ? ids::oscBPos : ids::oscPos)),
      voices (s.getRawParameterValue (oscB ? ids::oscBUni : ids::uniVoices)),
      detune (s.getRawParameterValue (oscB ? ids::oscBDetune : ids::uniDetune)),
      enabled (s.getRawParameterValue (oscB ? ids::oscBOn : ids::oscOn)),
      fm (s.getRawParameterValue (ids::oscFm))
{
    for (auto* w : { table, position, voices, detune, enabled })
        addWatch (w);
    setMouseCursor (MouseCursor::UpDownResizeCursor);
}

float WavetableView::livePosition() const
{
    if (monitor.active.load() && enabled->load() > 0.5f)
        return isB ? monitor.posB.load() : monitor.posA.load();
    return position->load();
}

void WavetableView::refresh()
{
    if (std::abs (livePosition() - shown) > 0.002f)
        repaint();
    Display::refresh();
}

WavetableView::Slice WavetableView::sliceAt (float t) const
{
    // Front frame sits low and left; later frames recede up and to the right.
    const auto a = getLocalBounds().toFloat().reduced (10.0f, 7.0f);
    const float depthX = a.getWidth() * 0.17f, depthY = a.getHeight() * 0.40f;
    const float w = (a.getWidth() - depthX) * (1.0f - 0.04f * t);
    return { a.getX() + depthX * t, a.getBottom() - a.getHeight() * 0.30f - depthY * t, w, a.getHeight() * 0.32f * (1.0f - 0.15f * t) };
}

Path WavetableView::wavePath (float pos, Slice s, int points) const
{
    const int tab = jlimit (0, bank.getNumTables() - 1, (int) table->load());
    Path p;
    p.preallocateSpace (points * 3 + 8);
    for (int i = 0; i <= points; ++i)
    {
        const float x = s.x + s.w * (float) i / (float) points;
        const float y = s.y - s.amp * bank.lookup (tab, pos, 1, (double) i / points * 0.99999);
        if (i == 0) p.startNewSubPath (x, y);
        else        p.lineTo (x, y);
    }
    return p;
}

void WavetableView::renderStack (int tab, bool on)
{
    const int key = tab * 2 + (on ? 1 : 0);
    if (key == stackKey && stack.isValid())
        return;
    stackKey = key;

    constexpr int scale = 2;
    stack = Image (Image::ARGB, jmax (1, getWidth() * scale), jmax (1, getHeight() * scale), true);
    Graphics g (stack);
    g.addTransform (AffineTransform::scale ((float) scale));

    constexpr int slices = 7;
    for (int i = slices; --i >= 0;)
    {
        const float t = (float) i / (slices - 1);
        const auto s = sliceAt (t);
        const auto p = wavePath (t, s, 120);

        // Each ridge hides the ones behind it.
        Path mask (p);
        mask.lineTo (s.x + s.w, s.y + s.amp * 1.2f);
        mask.lineTo (s.x, s.y + s.amp * 1.2f);
        mask.closeSubPath();
        g.setColour (theme::glass);
        g.fillPath (mask);

        g.setColour (on ? theme::glassDim.withAlpha (0.75f) : theme::glassLine);
        g.strokePath (p, PathStrokeType (1.0f));
    }
}

void WavetableView::paint (Graphics& g)
{
    paintGlass (g);
    const bool on = enabled->load() > 0.5f;
    const int tab = jlimit (0, bank.getNumTables() - 1, (int) table->load());
    const float pos = shown = livePosition();
    const auto b = getLocalBounds().toFloat();
    const auto colour = on ? theme::oil : theme::glassDim;

    if (flat)
    {
        const auto a = b.reduced (10.0f, 8.0f);
        const auto p = wavePath (pos, { a.getX(), a.getCentreY(), a.getWidth(), a.getHeight() * 0.45f }, 360);
        Path fill (p);
        fill.lineTo (a.getRight(), a.getCentreY());
        fill.lineTo (a.getX(), a.getCentreY());
        fill.closeSubPath();
        g.setColour (on ? theme::oilFill : theme::glassLine);
        g.fillPath (fill);
        g.setColour (colour);
        g.strokePath (p, PathStrokeType (1.5f));
    }
    else
    {
        renderStack (tab, on);
        g.drawImage (stack, b);
        const auto p = wavePath (pos, sliceAt (pos), 260);
        Path fill (p);
        const auto s = sliceAt (pos);
        fill.lineTo (s.x + s.w, s.y);
        fill.lineTo (s.x, s.y);
        fill.closeSubPath();
        g.setColour (on ? theme::oilFill : theme::glassLine);
        g.fillPath (fill);
        g.setColour (colour);
        g.strokePath (p, PathStrokeType (1.5f));
    }
}

void WavetableView::mouseDown (const MouseEvent& e)
{
    if (e.mods.isPopupMenu())
        return;
    dragStart = position->load();
    posParam->beginChangeGesture();
}

void WavetableView::mouseDrag (const MouseEvent& e)
{
    if (e.mods.isPopupMenu())
        return;
    setPlain (*posParam, jlimit (0.0f, 1.0f, dragStart - (float) e.getDistanceFromDragStartY() / 120.0f));
}

void WavetableView::mouseUp (const MouseEvent& e)
{
    if (! e.mods.isPopupMenu())
        posParam->endChangeGesture();
}

void WavetableView::mouseDoubleClick (const MouseEvent&)
{
    flat = ! flat;
    repaint();
}

//==============================================================================
SpectrumSource::SpectrumSource (APVTS& s) : proc (processorOf (s)) {}

bool SpectrumSource::update()
{
    buffer.fill (0.0f);
    proc.getTap().read (buffer.data(), size);
    window.multiplyWithWindowingTable (buffer.data(), (size_t) size);
    fft.performFrequencyOnlyForwardTransform (buffer.data(), true);

    bool any = false;
    for (size_t i = 0; i < level.size(); ++i)
    {
        const float db = Decibels::gainToDecibels (buffer[i] * 4.0f / (float) size, -100.0f);
        // A gentle tilt keeps the top end readable.
        const float tilt = 3.0f * std::log2 (jmax (1.0f, (float) i) / 32.0f);
        const float target = jlimit (0.0f, 1.0f, (db + (db > -95.0f ? tilt : 0.0f) + 72.0f) / 72.0f);
        level[i] += (target - level[i]) * (target > level[i] ? 0.6f : 0.16f);
        any = any || level[i] > 0.004f;
    }
    return any;
}

float SpectrumSource::levelAt (double hz) const
{
    const double sr = proc.getSampleRate() > 0.0 ? proc.getSampleRate() : 44100.0;
    const double bin = jlimit (0.0, (double) level.size() - 2.0, hz * size / sr);
    const auto i = (size_t) bin;
    const auto f = (float) (bin - (double) i);
    float v = level[i] + f * (level[i + 1] - level[i]);

    // Up high several bins share a pixel: show the loudest.
    const auto to = jmin (level.size() - 1, (size_t) (bin * 1.02));
    for (size_t k = i; k <= to; ++k)
        v = jmax (v, level[k]);
    return v;
}

//==============================================================================
OutputScope::OutputScope (APVTS& s) : proc (processorOf (s)) {}

void OutputScope::refresh()
{
    proc.getTap().read (samples.data(), (int) samples.size());
    float peak = 0.0f;
    for (auto v : samples)
        peak = jmax (peak, std::abs (v));
    const bool now = peak > 0.0005f;
    if (now || live)
        repaint();
    live = now;
}

void OutputScope::paint (Graphics& g)
{
    paintGlass (g);
    const auto a = getLocalBounds().toFloat().reduced (6.0f, 5.0f);

    // Start at a rising zero crossing so the trace stands still.
    constexpr int window = 1400;
    int start = 0;
    for (int i = 1; i < (int) samples.size() - window; ++i)
        if (samples[(size_t) i - 1] <= 0.0f && samples[(size_t) i] > 0.0f)
        {
            start = i;
            break;
        }

    float peak = 0.0f;
    for (int i = 0; i < window; ++i)
        peak = jmax (peak, std::abs (samples[(size_t) (start + i)]));
    const float zoom = peak > 0.002f ? jmin (6.0f, 0.9f / peak) : 1.0f;

    Path p;
    const int points = (int) a.getWidth();
    for (int i = 0; i <= points; ++i)
    {
        const float v = samples[(size_t) (start + i * (window - 1) / jmax (1, points))];
        const float y = a.getCentreY() - v * zoom * a.getHeight() * 0.48f;
        if (i == 0) p.startNewSubPath (a.getX(), y);
        else        p.lineTo (a.getX() + (float) i, y);
    }
    g.setColour (theme::oil);
    g.strokePath (p, PathStrokeType (1.5f));
}

//==============================================================================
OutputMeter::OutputMeter (APVTS& s) : proc (processorOf (s)) {}

void OutputMeter::refresh()
{
    const auto now = Time::getMillisecondCounter();
    const float seconds = last == 0 ? 0.03f : jlimit (0.0f, 0.5f, (float) (now - last) * 0.001f);
    last = now;
    const float in[] { proc.getTap().takePeakL(), proc.getTap().takePeakR() };
    const float fall = Decibels::decibelsToGain (-30.0f * seconds), holdFall = Decibels::decibelsToGain (-9.0f * seconds);
    for (int i = 0; i < 2; ++i)
    {
        meter[i] = jmax (in[i], meter[i] * fall);
        hold[i] = jmax (in[i], hold[i] * holdFall);
    }
    const bool showing = jmax (hold[0], hold[1]) > 0.003f;
    if (showing || live)
        repaint();
    live = showing;
}

void OutputMeter::paint (Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    auto xFor = [&] (float db) { return b.getX() + b.getWidth() * jlimit (0.0f, 1.0f, (db + 36.0f) / 36.0f); };
    for (int i = 0; i < 2; ++i)
    {
        const auto r = b.withHeight (7.0f).translated (0.0f, 9.0f * (float) i);
        g.setColour (theme::cap);
        g.fillRect (r);
        g.setColour (theme::oil);
        g.fillRect (r.reduced (0.0f, 1.0f).withRight (xFor (Decibels::gainToDecibels (meter[i], -60.0f))));
        g.setColour (theme::pointer);
        if (hold[i] > 0.02f)
            g.fillRect (Rectangle<float> (xFor (Decibels::gainToDecibels (hold[i], -60.0f)) - 1.0f, r.getY(), 1.0f, r.getHeight()));
    }
    g.setFont (theme::medium (11.0f));
    for (int db : { -24, -12, -6, 0 })
    {
        const float x = jmin (xFor ((float) db), b.getRight() - 1.0f);
        g.setColour (theme::ink2);
        g.fillRect (Rectangle<float> (x, 18.0f, 1.0f, 3.0f));
        g.drawText (String (db), Rectangle<float> (x - (db == 0 ? 20.0f : 14.0f), 20.0f, db == 0 ? 21.0f : 28.0f, 12.0f), db == 0 ? Justification::centredRight : Justification::centred, false);
    }
}

//==============================================================================
ModHandle::ModHandle (APVTS& s, int src, const String& n, bool isTitle) : state (s), source (src), name (n), title (isTitle)
{
    setTooltip ("Drag onto a control to modulate it with " + modSourceNames[src]);
    setMouseCursor (MouseCursor::DraggingHandCursor);
}

float ModHandle::liveValue() const
{
    const auto& m = monitorOf (state);
    if (! m.active.load())
        return 0.0f;
    switch (static_cast<ModSource> (source))
    {
        case ModSource::Lfo1: return m.lfoValue[0].load();
        case ModSource::Lfo2: return m.lfoValue[1].load();
        case ModSource::Env2: return m.envValue[1].load();
        case ModSource::Env3: return m.envValue[2].load();
        default:              return 0.0f;
    }
}

int ModHandle::routings() const
{
    int n = 0;
    for (size_t i = 0; i < (size_t) numModSlots; ++i)
        n += choice (state, ids::modSrc[i]) == source && choice (state, ids::modDst[i]) > 0 ? 1 : 0;
    return n;
}

void ModHandle::refresh()
{
    const float v = liveValue();
    const int n = routings();
    if (std::abs (v - shown) > 0.01f || n != shownRoutings)
    {
        shown = v;
        shownRoutings = n;
        repaint();
    }
}

void ModHandle::mouseDrag (const MouseEvent& e)
{
    if (e.getDistanceFromDragStart() < 4)
        return;
    if (auto* container = DragAndDropContainer::findParentDragContainerFor (this))
        if (! container->isDragAndDropActive())
            container->startDragging ("mod:" + String (source), this);
}

void ModHandle::paint (Graphics& g)
{
    const auto b = getLocalBounds().toFloat().reduced (0.5f);
    const bool hover = isMouseOver();
    if (! title)
    {
        g.setColour (hover ? theme::fieldHot : theme::field);
        g.fillRoundedRectangle (b, 2.0f);
        g.setColour (hover ? theme::ink : theme::ink2);
        g.drawRoundedRectangle (b, 2.0f, hover ? 2.0f : 1.0f);
    }

    // Grip.
    const float gx = title ? 1.0f : 6.0f, gy = b.getCentreY() - 5.5f;
    g.setColour (hover ? theme::ink : theme::ink2);
    for (int i = 0; i < 6; ++i)
        g.fillRect (Rectangle<float> (2.0f, 2.0f).withPosition (gx + 4.0f * (float) (i % 2), gy + 4.0f * (float) (i / 2)));

    g.setColour (theme::ink);
    const auto font = title ? theme::bold (14.0f) : theme::medium (11.5f);
    g.setFont (font);
    g.drawText (name, b.withTrimmedLeft (gx + 11.0f), Justification::centredLeft, false);

    // Assigned: an oxide underline that follows the live level where there is one.
    if (shownRoutings > 0)
    {
        const bool lfo = source == (int) ModSource::Lfo1 || source == (int) ModSource::Lfo2;
        const bool env = source == (int) ModSource::Env2 || source == (int) ModSource::Env3;
        const auto line = Rectangle<float> (gx + 11.0f, b.getBottom() - 4.0f, GlyphArrangement::getStringWidth (font, name), 2.0f);
        g.setColour (theme::oxide);
        if (lfo || env)
        {
            g.fillRect (line.withSizeKeepingCentre (line.getWidth(), 1.0f).withX (line.getX()));
            const float x0 = lfo ? line.getCentreX() : line.getX();
            const float x1 = x0 + line.getWidth() * (lfo ? 0.5f : 1.0f) * jlimit (-1.0f, 1.0f, shown);
            g.fillRect (Rectangle<float>::leftTopRightBottom (jmin (x0, x1), line.getY() - 1.0f, jmax (x0, x1), line.getBottom() + 1.0f));
        }
        else
        {
            g.fillRect (line);
        }
    }
}
} // namespace ooz3
