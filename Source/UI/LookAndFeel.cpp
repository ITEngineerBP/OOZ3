#include "LookAndFeel.h"

#include "Theme.h"

namespace ooz3
{
using namespace juce;

namespace
{
    bool flag (const Component& c, const char* name) { return c.getProperties().getWithDefault (name, false); }

    /** Keyboard focus: ink outside, a light line inside, so it reads on panel and glass alike. */
    void drawFocusRing (Graphics& g, const Component& c, Rectangle<float> r, float radius)
    {
        if (! c.hasKeyboardFocus (false))
            return;
        g.setColour (theme::ink);
        g.drawRoundedRectangle (r, radius, 2.0f);
        g.setColour (theme::pointer);
        g.drawRoundedRectangle (r.reduced (2.0f), radius, 1.0f);
    }

    void drawTriangle (Graphics& g, Point<float> c, Colour colour)
    {
        Path p;
        p.addTriangle (c.x - 3.0f, c.y - 2.0f, c.x + 3.0f, c.y - 2.0f, c.x, c.y + 2.0f);
        g.setColour (colour);
        g.fillPath (p);
    }
}

OOZ3LookAndFeel::OOZ3LookAndFeel()
{
    setDefaultSansSerifTypeface (theme::typeface());

    setColour (ComboBox::textColourId, theme::ink);
    setColour (PopupMenu::backgroundColourId, theme::field);
    setColour (PopupMenu::textColourId, theme::ink);
    setColour (Label::textColourId, theme::ink);
    setColour (TooltipWindow::backgroundColourId, theme::ink);
    setColour (TooltipWindow::textColourId, theme::pointer);
    setColour (TooltipWindow::outlineColourId, theme::ink);
    setColour (TextButton::textColourOffId, theme::ink);
    setColour (TextButton::textColourOnId, theme::pointer);
    setColour (AlertWindow::backgroundColourId, theme::panel);
    setColour (AlertWindow::textColourId, theme::ink);
    setColour (AlertWindow::outlineColourId, theme::ink);
    setColour (TextEditor::backgroundColourId, theme::field);
    setColour (TextEditor::textColourId, theme::ink);
    setColour (TextEditor::outlineColourId, theme::ink2);
    setColour (TextEditor::focusedOutlineColourId, theme::ink);
    setColour (TextEditor::highlightColourId, theme::ink);
    setColour (TextEditor::highlightedTextColourId, theme::pointer);
    setColour (CaretComponent::caretColourId, theme::ink);
    setColour (ScrollBar::thumbColourId, theme::ink2);
}

void OOZ3LookAndFeel::drawTextEditorOutline (Graphics& g, int width, int height, TextEditor& editor)
{
    const bool focused = editor.hasKeyboardFocus (true) && ! editor.isReadOnly();
    g.setColour (focused ? theme::ink : theme::ink2);
    g.drawRoundedRectangle (Rectangle<int> (width, height).toFloat().reduced (0.5f), 2.0f, focused ? 2.0f : 1.0f);
}

void OOZ3LookAndFeel::drawCornerResizer (Graphics& g, int w, int h, bool, bool)
{
    g.setColour (theme::ink2);
    for (const float k : { 5.0f, 9.0f })
        g.drawLine ((float) w - k, (float) h - 2.0f, (float) w - 2.0f, (float) h - k, 1.0f);
}

void OOZ3LookAndFeel::drawRotarySlider (Graphics& g, int x, int y, int width, int height, float sliderPos,
                                        float startAngle, float endAngle, Slider& slider)
{
    const bool bipolar = flag (slider, "bipolar");
    const bool hollow = flag (slider, "hollow");
    const bool active = slider.isMouseOverOrDragging() && slider.isEnabled();
    const auto bounds = Rectangle<int> (x, y, width, height).toFloat();

    if (flag (slider, "field"))
    {
        // Number field: a pale cell with an inked bottom edge.
        g.setColour (active ? theme::fieldHot : theme::field);
        g.fillRoundedRectangle (bounds, 2.0f);
        g.setColour (active ? theme::ink : theme::ink2);
        g.fillRect (bounds.withTop (bounds.getBottom() - (active ? 2.0f : 1.0f)));
        g.setColour (hollow ? theme::ink2 : theme::ink);
        g.setFont (theme::semi (12.5f));
        g.drawText (slider.getTextFromValue (slider.getValue()), bounds, Justification::centred, false);
        drawFocusRing (g, slider, bounds.reduced (1.0f), 2.0f);
        return;
    }

    const auto c = bounds.getCentre();
    const float r = jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const bool big = r > 40.0f, small = r < 20.0f;
    const float capR = r - (big ? 11.0f : 7.0f);
    const float angle = startAngle + sliderPos * (endAngle - startAngle);

    // Printed scale.
    const int steps = slider.getInterval() > 0.0 ? roundToInt ((slider.getMaximum() - slider.getMinimum()) / slider.getInterval()) : 0;
    const int ticks = steps > 0 && steps <= 12 ? steps + 1 : small ? 3 : 11;
    g.setColour (theme::ink2);
    for (int i = 0; i < ticks; ++i)
    {
        const float a = startAngle + (endAngle - startAngle) * (float) i / (float) (ticks - 1);
        const bool mid = bipolar && i * 2 == ticks - 1;
        const float out = capR + (big ? 8.0f : 5.5f) + (mid ? 1.5f : 0.0f);
        g.drawLine ({ c.getPointOnCircumference (capR + 2.0f, a), c.getPointOnCircumference (out, a) }, mid ? 1.6f : 1.0f);
    }

    const auto body = Rectangle<float> (capR * 2.0f, capR * 2.0f).withCentre (c);
    Path cap;
    if (big)
    {
        // Fluted edge.
        constexpr int flutes = 24, points = flutes * 8;
        for (int i = 0; i <= points; ++i)
        {
            const float a = MathConstants<float>::twoPi * (float) i / (float) points;
            const float rr = capR - 0.7f + 0.7f * std::cos (a * (float) flutes);
            const auto p = c.getPointOnCircumference (rr, angle + a);
            if (i == 0) cap.startNewSubPath (p); else cap.lineTo (p);
        }
        cap.closeSubPath();
    }
    else
    {
        cap.addEllipse (body);
    }

    if (hollow)
    {
        g.setColour (theme::ink2);
        g.strokePath (cap, PathStrokeType (2.0f));
    }
    else
    {
        g.setColour (theme::ink.withAlpha (0.25f));
        g.fillPath (cap, AffineTransform::translation (0.0f, 1.2f));
        g.setColour (theme::cap);
        g.fillPath (cap);
        if (big)
        {
            g.setColour (theme::ink);
            g.drawEllipse (body.reduced (9.0f), 1.0f);
        }
    }
    if (active)
    {
        g.setColour (theme::ink);
        g.drawEllipse (body.expanded (1.0f), 2.0f);
    }

    g.setColour (hollow ? theme::ink2 : theme::pointer);
    g.drawLine ({ c.getPointOnCircumference (capR * 0.45f, angle), c.getPointOnCircumference (capR - 1.0f, angle) }, big ? 3.0f : 2.0f);
    drawFocusRing (g, slider, bounds.reduced (1.0f), 3.0f);
}

void OOZ3LookAndFeel::drawLinearSlider (Graphics& g, int x, int y, int width, int height, float sliderPos,
                                        float minSliderPos, float maxSliderPos, Slider::SliderStyle style, Slider& slider)
{
    const bool active = slider.isMouseOverOrDragging() && slider.isEnabled();
    const bool hollow = flag (slider, "hollow");

    if (style == Slider::LinearVertical)
    {
        const auto b = Rectangle<int> (x, y, width, height).toFloat();
        const float cx = b.getCentreX();
        g.setColour (theme::ink2);
        for (int i = 0; i < 5; ++i)
            g.fillRect (Rectangle<float> (cx - 12.0f, b.getY() + b.getHeight() * (float) i / 4.0f - 0.5f, 5.0f, 1.0f));
        g.setColour (theme::ink);
        g.fillRect (Rectangle<float> (cx - 2.0f, b.getY() - 3.0f, 4.0f, b.getHeight() + 6.0f));

        const auto cap = Rectangle<float> (22.0f, 12.0f).withCentre ({ cx, sliderPos });
        if (hollow)
        {
            g.setColour (theme::panel);
            g.fillRect (cap);
            g.setColour (theme::ink2);
            g.drawRect (cap, 2.0f);
        }
        else
        {
            g.setColour (theme::ink.withAlpha (0.25f));
            g.fillRect (cap.translated (0.0f, 1.0f));
            g.setColour (theme::cap);
            g.fillRect (cap);
        }
        if (active)
        {
            g.setColour (theme::ink);
            g.drawRect (cap.expanded (1.0f), 2.0f);
        }
        g.setColour (hollow ? theme::ink2 : theme::pointer);
        g.fillRect (cap.withSizeKeepingCentre (hollow ? 14.0f : 22.0f, 2.0f));
        return;
    }

    if (style != Slider::LinearBar)
    {
        LookAndFeel_V4::drawLinearSlider (g, x, y, width, height, sliderPos, minSliderPos, maxSliderPos, style, slider);
        return;
    }

    // Value bar: a field with a solid level along its bottom edge (from the centre when bipolar).
    const bool bipolar = flag (slider, "bipolar");
    const auto b = Rectangle<int> (x, y, width, height).toFloat();
    g.setColour (active ? theme::fieldHot : theme::field);
    g.fillRoundedRectangle (b, 2.0f);

    const float zero = bipolar ? b.getCentreX() : b.getX();
    const float pos = jlimit (b.getX(), b.getRight(), sliderPos);
    g.setColour (flag (slider, "modulation") ? theme::oxide : theme::ink);
    g.fillRect (Rectangle<float>::leftTopRightBottom (jmin (zero, pos), b.getBottom() - 3.0f, jmax (zero, pos), b.getBottom()));
    g.setColour (theme::ink2);
    g.fillRect (b.withTop (b.getBottom() - 1.0f));
    if (bipolar)
        g.fillRect (Rectangle<float> (b.getCentreX() - 0.5f, b.getBottom() - 4.0f, 1.0f, 4.0f));
    if (active)
        g.drawRoundedRectangle (b.reduced (0.5f), 2.0f, 1.0f);

    g.setColour (theme::ink);
    g.setFont (theme::semi (12.0f));
    g.drawText (slider.getTextFromValue (slider.getValue()), b.withTrimmedBottom (4.0f), Justification::centred, false);
    drawFocusRing (g, slider, b.reduced (1.0f), 2.0f);
}

void OOZ3LookAndFeel::drawButtonBackground (Graphics& g, Button& button, const Colour&, bool highlighted, bool down)
{
    const auto b = button.getLocalBounds().toFloat().reduced (0.5f);
    if (! flag (button, "flat"))
    {
        g.setColour (down ? theme::rule : highlighted ? theme::fieldHot : theme::field);
        g.fillRoundedRectangle (b, 2.0f);
        g.setColour (highlighted ? theme::ink : theme::ink2);
        g.drawRoundedRectangle (highlighted ? b.reduced (0.5f) : b, 2.0f, highlighted ? 2.0f : 1.0f);
    }
    else if (highlighted)
    {
        g.setColour (theme::ink);
        g.drawRoundedRectangle (b, 2.0f, 1.0f);
    }
    drawFocusRing (g, button, b, 2.0f);
}

Font OOZ3LookAndFeel::getTextButtonFont (TextButton&, int) { return theme::medium (13.6f); }

void OOZ3LookAndFeel::drawToggleButton (Graphics& g, ToggleButton& button, bool highlighted, bool)
{
    const auto bounds = button.getLocalBounds().toFloat();
    const bool on = button.getToggleState();

    if (button.getButtonText().isNotEmpty())
    {
        // Latching key.
        const auto b = bounds.reduced (0.5f);
        g.setColour (on ? theme::ink : highlighted ? theme::fieldHot : theme::field);
        g.fillRoundedRectangle (b, 2.0f);
        g.setColour (highlighted ? theme::ink : theme::ink2);
        g.drawRoundedRectangle (b, 2.0f, highlighted ? 2.0f : 1.0f);
        g.setColour (on ? theme::pointer : theme::ink);
        g.setFont (theme::medium (13.6f));
        g.drawText (button.getButtonText(), b, Justification::centred, false);
        drawFocusRing (g, button, b, 2.0f);
        return;
    }

    // Power: a slide switch; the lamp shows in the slot the tab leaves behind.
    const auto slot = Rectangle<float> (24.0f, 14.0f).withCentre ({ bounds.getX() + 13.0f, bounds.getCentreY() });
    g.setColour (theme::cap);
    g.fillRoundedRectangle (slot, 1.0f);
    const auto tab = Rectangle<float> (11.0f, 10.0f).withCentre ({ on ? slot.getRight() - 7.5f : slot.getX() + 7.5f, slot.getCentreY() });
    g.setColour (on ? theme::pointer : theme::rule);
    g.fillRect (tab);
    if (on)
    {
        g.setColour (theme::oil);
        g.fillRect (Rectangle<float> (3.0f, 8.0f).withCentre ({ slot.getX() + 6.0f, slot.getCentreY() }));
    }
    if (highlighted)
    {
        g.setColour (theme::ink);
        g.drawRoundedRectangle (slot.expanded (2.0f), 2.0f, 1.0f);
    }
    drawFocusRing (g, button, slot.expanded (3.0f), 2.0f);
}

void OOZ3LookAndFeel::drawComboBox (Graphics& g, int width, int height, bool, int, int, int, int, ComboBox& box)
{
    const auto b = Rectangle<int> (width, height).toFloat().reduced (0.5f);
    const bool hover = box.isMouseOver (true);
    if (! flag (box, "flat"))
    {
        g.setColour (hover ? theme::fieldHot : theme::field);
        g.fillRoundedRectangle (b, 2.0f);
        g.setColour (hover ? theme::ink : theme::ink2);
        g.drawRoundedRectangle (b, 2.0f, hover ? 2.0f : 1.0f);
    }
    else if (hover)
    {
        g.setColour (theme::ink);
        g.drawRoundedRectangle (b, 2.0f, 1.0f);
    }
    drawTriangle (g, { (float) width - 10.0f, (float) height * 0.5f }, theme::ink2);
    drawFocusRing (g, box, b, 2.0f);
}

void OOZ3LookAndFeel::positionComboBoxText (ComboBox& box, Label& label)
{
    label.setBounds (4, 0, box.getWidth() - 20, box.getHeight());
    label.setFont (getComboBoxFont (box));
    label.setBorderSize ({ 0, 2, 0, 0 });
    label.setMinimumHorizontalScale (1.0f);
}

Font OOZ3LookAndFeel::getComboBoxFont (ComboBox&) { return theme::medium (13.6f); }
Font OOZ3LookAndFeel::getPopupMenuFont() { return theme::medium (14.0f); }

void OOZ3LookAndFeel::drawPopupMenuBackground (Graphics& g, int width, int height)
{
    g.fillAll (theme::field);
    g.setColour (theme::ink);
    g.drawRect (0, 0, width, height, 1);
}

void OOZ3LookAndFeel::drawPopupMenuItem (Graphics& g, const Rectangle<int>& area, bool isSeparator, bool isActive,
                                         bool isHighlighted, bool isTicked, bool hasSubMenu, const String& text,
                                         const String&, const Drawable*, const Colour*)
{
    if (isSeparator)
    {
        g.setColour (theme::rule);
        g.fillRect (area.reduced (8, 0).withHeight (1).withY (area.getCentreY()));
        return;
    }

    const bool lit = isHighlighted && isActive;
    if (lit)
    {
        g.setColour (theme::ink);
        g.fillRect (area.reduced (1, 0));
    }
    const auto r = area.reduced (4, 1);
    const auto colour = lit ? theme::pointer : isActive ? theme::ink : theme::rule.darker (0.2f);
    g.setColour (colour);
    if (isTicked)
        g.fillRect (Rectangle<float> (6.0f, 6.0f).withCentre ({ (float) r.getX() + 9.0f, (float) r.getCentreY() }));
    g.setFont (getPopupMenuFont());
    g.drawText (text, r.withTrimmedLeft (20).withTrimmedRight (16), Justification::centredLeft);

    if (hasSubMenu)
    {
        const float cx = (float) r.getRight() - 8.0f, cy = (float) r.getCentreY();
        Path p;
        p.addTriangle (cx - 2.0f, cy - 4.0f, cx - 2.0f, cy + 4.0f, cx + 3.0f, cy);
        g.fillPath (p);
    }
}

void OOZ3LookAndFeel::drawPopupMenuSectionHeader (Graphics& g, const Rectangle<int>& area, const String& name)
{
    g.setColour (theme::ink2);
    g.setFont (theme::bold (12.0f));
    g.drawText (name, area.reduced (12, 0), Justification::bottomLeft);
}
} // namespace ooz3
