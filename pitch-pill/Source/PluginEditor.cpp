#include "PluginEditor.h"
#include "BinaryData.h"
#include "Fonts.h"
#include <cmath>

namespace
{
    // faded 80s pink plastic
    const juce::Colour pinkTop (0xfff2abc6), pinkBot (0xffdc93b1), faded (0xffe9c3ad), edge (0xff8e5a6e),
                       ink (0xff4a2232), bezel (0xff2b2428), valueBg (0xffe6d7cf), valueInk (0xff2e1820),
                       ledOn (0xffe8251a), knobHi (0xffefe7da), knobLo (0xffd2c8b8), pointerCol (0xff5a2438),
                       bg (0xff231a1e);
    constexpr float pi = juce::MathConstants<float>::pi;

    float blotch (float x, float y)
    {
        return 0.5f + 0.25f * std::sin (x * 0.013f + 1.3f) * std::cos (y * 0.021f - 0.4f)
                    + 0.15f * std::sin ((x + y) * 0.031f + 2.1f) + 0.10f * std::cos (x * 0.057f - y * 0.043f);
    }

    void wornText (juce::Graphics& g, const juce::String& t, juce::Rectangle<int> r, juce::Justification j,
                   float size, juce::Colour ground, int seed)
    {
        g.setFont (Fonts::mono (size));
        g.setColour (juce::Colours::white.withAlpha (0.25f));
        g.drawText (t, r.translated (0, 1), j);
        g.setColour (ink.withAlpha (0.88f));
        g.drawText (t, r, j);
        juce::Random rng (seed);
        g.setColour (ground.withAlpha (0.8f));
        for (int i = 0; i < r.getWidth() * r.getHeight() / 260; ++i)
        {
            const float s = 0.6f + rng.nextFloat() * 1.5f;
            g.fillEllipse ((float) r.getX() + rng.nextFloat() * (float) r.getWidth(), (float) r.getY() + rng.nextFloat() * (float) r.getHeight(), s, s * (0.5f + rng.nextFloat()));
        }
    }

    // Years of fingers: the marker has flaked off in places. Drawn over the letters, in the tape's colour
    void rubbed (juce::Graphics& g, juce::Rectangle<float> r, int seed)
    {
        juce::Random rng (seed * 31 + 7);
        juce::Graphics::ScopedSaveState st (g);
        g.reduceClipRegion (r.toNearestInt());
        const juce::Colour paper (0xfff0e8d0);
        for (int i = 0; i < (int) (r.getWidth() * r.getHeight() / 19.0f); ++i)
        {
            const float s = 0.5f + rng.nextFloat() * rng.nextFloat() * 2.0f;
            g.setColour (paper.withAlpha (0.55f + rng.nextFloat() * 0.45f));
            g.fillEllipse (r.getX() + rng.nextFloat() * r.getWidth(), r.getY() + rng.nextFloat() * r.getHeight(), s * (0.8f + rng.nextFloat()), s);
        }
        for (int i = 0; i < 2 + (int) (r.getWidth() / 45.0f); ++i)
        {
            const float x = r.getX() + rng.nextFloat() * r.getWidth(), y = r.getY() + rng.nextFloat() * r.getHeight(), l = 6 + rng.nextFloat() * 16;
            g.setColour (paper.withAlpha (0.85f));
            g.drawLine (x, y, x + l, y + (rng.nextFloat() - 0.6f) * 7, 0.5f + rng.nextFloat() * 0.6f);
        }
    }

    // Console tape: a torn strip of masking tape, labelled with a marker like the channels of a mixer
    void tape (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& text, float size, int seed, juce::Justification j = juce::Justification::centred)
    {
        juce::Random rng (seed);
        juce::Graphics::ScopedSaveState st (g);
        g.addTransform (juce::AffineTransform::rotation ((rng.nextFloat() - 0.5f) * 0.035f, r.getCentreX(), r.getCentreY()));
        juce::Path p;
        const int teeth = juce::jmax (4, (int) (r.getHeight() / 3.0f));
        p.startNewSubPath (r.getX() + 2, r.getY());
        p.lineTo (r.getRight() - 2, r.getY());
        for (int i = 1; i <= teeth; ++i) p.lineTo (r.getRight() - (i % 2 ? 0.0f : 2.6f) - rng.nextFloat(), r.getY() + r.getHeight() * (float) i / (float) teeth);
        p.lineTo (r.getX() + 2, r.getBottom());
        for (int i = teeth - 1; i >= 1; --i) p.lineTo (r.getX() + (i % 2 ? 0.0f : 2.6f) + rng.nextFloat(), r.getY() + r.getHeight() * (float) i / (float) teeth);
        p.closeSubPath();
        for (int i = 3; i > 0; --i)
        {
            g.setColour (juce::Colour (0xff3a1626).withAlpha (0.09f));
            g.strokePath (p, juce::PathStrokeType ((float) i * 1.6f), juce::AffineTransform::translation (0.6f, 1.6f));
        }
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xfffaf5e2), 0, r.getY(), juce::Colour (0xffe9dfc0), 0, r.getBottom(), false));
        g.fillPath (p);
        g.saveState();
        g.reduceClipRegion (p);
        for (int i = 0; i < (int) r.getWidth() / 5; ++i)      // the paper's fine creases, kept faint so they never touch the letters
        {
            const float x = r.getX() + rng.nextFloat() * r.getWidth();
            g.setColour ((rng.nextBool() ? juce::Colours::white : juce::Colour (0xffb5a677)).withAlpha (0.16f));
            g.drawLine (x, r.getY(), x + (rng.nextFloat() - 0.5f) * 3, r.getBottom(), 0.8f);
        }
        {   // a stain and a grubby edge
            const float sx = r.getX() + rng.nextFloat() * r.getWidth(), sr = r.getHeight() * (0.5f + rng.nextFloat() * 0.5f);
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xff9a7440).withAlpha (0.26f), sx, r.getBottom(), juce::Colour (0x009a7440), sx + sr, r.getBottom(), true));
            g.fillEllipse (sx - sr, r.getBottom() - sr, sr * 2, sr * 2);
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xff6d5330).withAlpha (0.24f), r.getX(), 0, juce::Colour (0x006d5330), r.getX() + 12, 0, false));
            g.fillRect (r);
            const float fx = r.getX() + r.getWidth() * (0.2f + 0.6f * rng.nextFloat());      // a fold across the strip
            g.setColour (juce::Colour (0xff8d7a52).withAlpha (0.4f));
            g.drawLine (fx, r.getY(), fx + 4, r.getBottom(), 0.8f);
            g.setColour (juce::Colours::white.withAlpha (0.7f));
            g.drawLine (fx + 1, r.getY(), fx + 5, r.getBottom(), 0.8f);
        }
        g.restoreState();
        if (text.isEmpty()) return;
        g.setColour (juce::Colour (0xff17131c));
        g.setFont (Fonts::marker (size));
        g.drawFittedText (text, r.reduced (5, 0).toNearestInt(), j, 1, 0.75f);
        rubbed (g, r.reduced (5, 2), seed);
    }

    void screw (juce::Graphics& g, juce::Point<float> c, float r, float a)
    {
        g.setColour (juce::Colours::black.withAlpha (0.35f));
        g.fillEllipse (c.x - r - 1, c.y - r + 1, 2 * r + 2, 2 * r + 2);
        juce::ColourGradient m (juce::Colour (0xffbdb7aa), c.x - r * 0.5f, c.y - r * 0.6f, juce::Colour (0xff5d584c), c.x + r, c.y + r, true);
        g.setGradientFill (m);
        g.fillEllipse (c.x - r, c.y - r, 2 * r, 2 * r);
        g.setColour (juce::Colour (0xff7a4a22).withAlpha (0.4f));
        g.fillEllipse (c.x + r * 0.1f, c.y, r * 0.8f, r * 0.7f);
        g.setColour (juce::Colour (0xff2b2822));
        const float cs = std::cos (a) * r * 0.75f, sn = std::sin (a) * r * 0.75f;
        g.drawLine (c.x - cs, c.y - sn, c.x + cs, c.y + sn, 1.8f);
        g.drawLine (c.x + sn, c.y - cs, c.x - sn, c.y + cs, 1.8f);
    }

    void valueWindow (juce::Graphics& g, juce::Rectangle<float> v, const juce::String& text, float size)
    {
        g.setColour (juce::Colours::white.withAlpha (0.35f));
        g.drawRoundedRectangle (v.translated (0, 1.5f), 6.0f, 1.2f);
        g.setColour (valueBg);
        g.fillRoundedRectangle (v, 6.0f);
        juce::ColourGradient vg (juce::Colour (0x40000000), v.getX(), v.getY(), juce::Colour (0x00000000), v.getX(), v.getY() + 10, false);
        g.setGradientFill (vg);
        g.fillRoundedRectangle (v, 6.0f);
        g.setColour (valueInk);
        g.setFont (Fonts::mono (size));
        g.drawText (text, v, juce::Justification::centred);
    }
}

//============================== knob
Knob::Knob (juce::RangedAudioParameter& p, float pixelsForFullRange, float wheelStep)
    : param (p), attach (p, [this] (float v) { value = v; repaint(); }, nullptr), pixels (pixelsForFullRange), wheel (wheelStep)
{
    setWantsKeyboardFocus (true);
    setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
    attach.sendInitialUpdate();
}

void Knob::set (float v, bool gesture)
{
    const auto r = param.getNormalisableRange();
    v = r.snapToLegalValue (juce::jlimit (r.start, r.end, v));
    if (param.getNumSteps() > 0 && param.getNumSteps() < 1000) v = std::round (v);
    if (gesture) attach.setValueAsPartOfGesture (v);
    else attach.setValueAsCompleteGesture (v);
}

// The value follows the cap in about 40 ms: quick enough to feel solid, slow enough never to step
void Knob::glideTo (double st)
{
    goal = juce::jlimit (-24.0, 24.0, st);
    const double grid = juce::ModifierKeys::getCurrentModifiers().isShiftDown() ? 1000.0 : 100.0;
    rest = std::round (goal * grid) / grid;
    if (! open) { shown = fine.get(); fine.gesture (true); open = true; }
    if (! isTimerRunning()) { lastMs = juce::Time::getMillisecondCounterHiRes(); startTimerHz (90); }
}

float Knob::yFor (double st) const
{
    const float y0 = kTravelTop, y1 = (float) getHeight() - kTravelBottom;
    return y1 + (y0 - y1) * (float) ((st + 24.0) / 48.0);
}
double Knob::stFor (float y) const
{
    const double y0 = kTravelTop, y1 = getHeight() - kTravelBottom;
    return juce::jlimit (-24.0, 24.0, (y1 - y) / (y1 - y0) * 48.0 - 24.0);
}
float Knob::capY() const
{
    if (held && zoom) return juce::jlimit (kTravelTop, (float) getHeight() - kTravelBottom, place);
    if (held) return juce::jlimit (kTravelTop, (float) getHeight() - kTravelBottom, place);
    return yFor (open ? goal : fine.get()) + relax;
}

// From here on one pixel is one cent, around the value and the place where it is now
void Knob::enterZoom()
{
    zoom = true;
    anchorSt = goal = std::round (goal * 100.0) / 100.0;
    anchorY = place;
    repaint();
}

// Less than 10 pixels in a quarter of a second
bool Knob::stoodStill (double ms)
{
    if (std::abs (place - windowY) >= 10.0f) { windowY = place; windowMs = ms; }
    return ms - windowMs > 250.0;
}

void Knob::timerCallback()
{
    const double now = juce::Time::getMillisecondCounterHiRes();
    const double step = now - lastMs;
    shown += (rest - shown) * (1.0 - std::exp (-juce::jlimit (1.0, 100.0, step) / 22.0));
    lastMs = now;
    if (held && ! zoom && stoodStill (now))
    {
        const bool fromStart = ! decided && firstMove != 0;
        enterZoom();
        if (fromStart) anchorY = pressY;
        decided = true;
    }
    if (relax != 0) { relax *= (float) std::exp (-juce::jlimit (1.0, 100.0, step) / 45.0); if (std::abs (relax) < 0.3f) relax = 0; }
    const bool there = std::abs (rest - shown) < 0.0008 && relax == 0;
    if (there) shown = rest;
    fine.set (shown);
    repaint();
    if (there && ! held) settle();
}

void Knob::settle()
{
    stopTimer();
    if (! open) return;
    if (fine.get() != rest) fine.set (rest);
    goal = rest;
    relax = 0;
    zoom = false;
    fine.gesture (false);
    open = false;
}

void Knob::mouseDown (const juce::MouseEvent& e)
{
    if (fine.get)
    {
        relax = 0;
        zoom = false;
        const float y = capY();
        held = true;
        const bool onCap = std::abs (e.position.y - y) <= kCapH * 0.5f + 2.0f;
        grab = onCap ? e.position.y - y : 0.0f;          // taken by the cap: no jump. On the slot: it comes to the pointer
        place = pressY = windowY = e.position.y - grab;
        windowMs = juce::Time::getMillisecondCounterHiRes();
        firstMove = 0;
        decided = false;
        flickMs = windowMs;
        flickY = place;
        glideTo (onCap ? (open ? goal : fine.get()) : stFor (e.position.y));
        repaint();
        return;
    }
    dragY = e.getScreenY();
    dragStart = value;
    attach.beginGesture();
}
void Knob::mouseDrag (const juce::MouseEvent& e)
{
    if (fine.get)
    {
        if (! held) return;                       // the tail of a double-click
        const double ms = juce::Time::getMillisecondCounterHiRes();
        if (firstMove == 0) firstMove = ms;
        place = e.position.y - grab;
        if (! zoom && ! decided)
        {   // 9 pixels within 90 ms is a quick hand; anything slower wants the cents
            const bool quick = std::abs (place - pressY) >= 9.0f, late = ms - firstMove >= 90.0;
            if (! quick && ! late && ! e.mods.isShiftDown()) { repaint(); return; }
            decided = true;
            if (! quick) { enterZoom(); anchorY = pressY; }         // the first pixels count too
        }
        if (! zoom && (e.mods.isShiftDown() || stoodStill (ms))) enterZoom();
        // a clear flick while zoomed (40 pixels within 120 ms) goes back to the whole range
        if (ms - flickMs > 120.0) { flickMs = ms; flickY = place; }
        if (zoom && ! e.mods.isShiftDown() && std::abs (place - flickY) >= 40.0f) { zoom = false; windowY = place; windowMs = ms; }
        glideTo (zoom ? anchorSt + (double) (anchorY - place) * 0.01 : stFor (place));
        repaint();
        return;
    }
    const auto r = param.getNormalisableRange();
    const float k = (e.mods.isShiftDown() || e.mods.isCtrlDown()) ? 0.15f : 1.0f;
    set (dragStart + (float) (dragY - e.getScreenY()) / pixels * (r.end - r.start) * k, true);
}
void Knob::mouseUp (const juce::MouseEvent& e)
{
    juce::ignoreUnused (e);
    if (fine.get)
    {
        const float y = capY();
        if (! zoom && held && firstMove != 0 && ! decided) glideTo (goal + (double) (pressY - place) * 0.01);   // a tiny nudge
        held = false;
        if (zoom) { relax = 0; relax = y - capY(); zoom = false; if (! isTimerRunning()) glideTo (goal); }
        else if (std::abs (rest - fine.get()) < 0.0005) settle();
        repaint();
    }
    else attach.endGesture();
}
void Knob::mouseDoubleClick (const juce::MouseEvent&)
{
    if (fine.get) { held = zoom = false; relax = 0; glideTo (0); return; }
    set (param.convertFrom0to1 (param.getDefaultValue()), false); }
void Knob::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    const float dir = w.deltaY > 0 ? 1.0f : (w.deltaY < 0 ? -1.0f : 0.0f);
    if (fine.get)   // 1 cent a notch; Shift: a tenth; Ctrl/Cmd: a semitone
    {
        const double step = e.mods.isCommandDown() || e.mods.isCtrlDown() ? 1.0 : e.mods.isShiftDown() ? 0.001 : 0.01;
        glideTo ((open ? goal : fine.get()) + dir * step);
        return;
    }
    // Shift: tenths, on the knobs that have them
    const bool fine = e.mods.isShiftDown() && param.getNormalisableRange().interval < 1.0f;
    set (value + dir * (fine ? param.getNormalisableRange().interval : wheel), false);
}
bool Knob::keyPressed (const juce::KeyPress& k)
{
    if (fine.get)
    {
        double step = 0;
        const double unit = k.getModifiers().isShiftDown() ? 0.001 : 0.01;
        if (k.isKeyCode (juce::KeyPress::upKey) || k.isKeyCode (juce::KeyPress::rightKey)) step = unit;
        else if (k.isKeyCode (juce::KeyPress::downKey) || k.isKeyCode (juce::KeyPress::leftKey)) step = -unit;
        else if (k.isKeyCode (juce::KeyPress::pageUpKey)) step = 1;
        else if (k.isKeyCode (juce::KeyPress::pageDownKey)) step = -1;
        else if (k.isKeyCode (juce::KeyPress::homeKey)) { glideTo (0); return true; }
        else return false;
        glideTo ((open ? goal : fine.get()) + step);
        return true;
    }
    if (k.isKeyCode (juce::KeyPress::upKey) || k.isKeyCode (juce::KeyPress::rightKey)) { set (value + wheel, false); return true; }
    if (k.isKeyCode (juce::KeyPress::downKey) || k.isKeyCode (juce::KeyPress::leftKey)) { set (value - wheel, false); return true; }
    if (k.isKeyCode (juce::KeyPress::homeKey)) { set (param.convertFrom0to1 (param.getDefaultValue()), false); return true; }
    return false;
}

// A chunky cap from an old mixing desk: cream, finger-shaped, with a red line
void Knob::drawCap (juce::Graphics& g, juce::Point<float> c)
{
    const juce::Rectangle<float> r (c.x - kCapW / 2, c.y - kCapH / 2, kCapW, kCapH);
    for (int i = 6; i > 0; --i)
    {
        g.setColour (juce::Colours::black.withAlpha (0.055f));
        g.fillRoundedRectangle (r.expanded ((float) i * 0.8f).translated (1.0f, 4.0f + (float) i * 0.6f), 6.0f + (float) i);
    }
    g.setColour (juce::Colour (0xff6f6656));                                     // skirt
    g.fillRoundedRectangle (r, 5.0f);
    const auto top = r.reduced (2.0f, 1.5f).withTrimmedBottom (2.5f);
    juce::ColourGradient body (juce::Colour (0xfffbf6ea), 0, top.getY(), juce::Colour (0xffbdb29d), 0, top.getBottom(), false);
    body.addColour (0.16, juce::Colour (0xffe9e1d0));
    body.addColour (0.42, juce::Colour (0xffb9ae99));                             // the hollow for the finger
    body.addColour (0.58, juce::Colour (0xffd9d0bd));
    body.addColour (0.85, juce::Colour (0xfff3ecdd));
    g.setGradientFill (body);
    g.fillRoundedRectangle (top, 4.0f);
    for (int i = 1; i <= 3; ++i)                                                   // grip ridges, moulded into the cap
        for (float y : { c.y - (float) i * 3.2f - 0.6f, c.y + (float) i * 3.2f - 0.6f })
        {
            g.setColour (juce::Colour (0xff7d725d).withAlpha (0.7f));
            g.fillRect (top.getX() + 5, y, top.getWidth() - 10, 1.0f);
            g.setColour (juce::Colours::white.withAlpha (0.6f));
            g.fillRect (top.getX() + 5, y + 1.0f, top.getWidth() - 10, 0.8f);
        }
    g.setColour (juce::Colour (0xffc9302a));
    g.fillRect (top.getX(), c.y - 1.3f, top.getWidth(), 2.6f);
    g.setColour (juce::Colours::white.withAlpha (0.35f));
    g.fillRect (top.getX(), c.y - 1.3f, top.getWidth(), 0.8f);
    juce::ColourGradient side (juce::Colours::white.withAlpha (0.35f), top.getX(), 0, juce::Colours::black.withAlpha (0.22f), top.getRight(), 0, false);
    side.addColour (0.12, juce::Colours::transparentWhite);
    side.addColour (0.86, juce::Colours::transparentBlack);
    g.setGradientFill (side);
    g.fillRoundedRectangle (top, 4.0f);
}

void Knob::paintFader (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    const float cx = b.getCentreX(), y0 = b.getY() + kTravelTop, y1 = b.getBottom() - kTravelBottom;

    // brushed metal plate
    const juce::Rectangle<float> plate (cx - 17, b.getY() + 2, 34, b.getHeight() - 4);
    g.setColour (juce::Colours::black.withAlpha (0.28f));
    g.fillRoundedRectangle (plate.translated (0.8f, 2.2f), 5.0f);
    juce::ColourGradient metal (juce::Colour (0xffd9d6cf), plate.getX(), 0, juce::Colour (0xffa9a59c), plate.getRight(), 0, false);
    metal.addColour (0.35, juce::Colour (0xffc3c0b8));
    metal.addColour (0.55, juce::Colour (0xffe6e3dc));
    g.setGradientFill (metal);
    g.fillRoundedRectangle (plate, 5.0f);
    juce::Random rng (52);
    for (int i = 0; i < 70; ++i)
    {
        g.setColour ((rng.nextBool() ? juce::Colours::white : juce::Colours::black).withAlpha (0.05f));
        g.fillRect (plate.getX() + 1 + rng.nextFloat() * (plate.getWidth() - 2), plate.getY() + 3, 0.7f, plate.getHeight() - 6);
    }
    g.setColour (juce::Colour (0xff77726a));
    g.drawRoundedRectangle (plate, 5.0f, 1.0f);
    screw (g, { cx - 10.5f, plate.getY() + 6.5f }, 2.8f, 0.5f);
    screw (g, { cx + 10.5f, plate.getBottom() - 6.5f }, 2.8f, 1.1f);

    // slot
    const juce::Rectangle<float> slot (cx - 2.5f, y0 - 10, 5, y1 - y0 + 20);
    g.setColour (juce::Colours::white.withAlpha (0.7f));
    g.fillRoundedRectangle (slot.translated (0.8f, 1.0f), 2.5f);
    juce::ColourGradient hole (juce::Colour (0xff060507), slot.getX(), 0, juce::Colour (0xff2d282b), slot.getRight(), 0, false);
    g.setGradientFill (hole);
    g.fillRoundedRectangle (slot, 2.5f);

    if (held && zoom)
    {   // the same slot, now in cents: a mark every 5, numbers every 50
        const juce::Colour red (0xffb01e2c);
        const int now = juce::roundToInt (anchorSt * 100.0);
        for (int c = now - 160; c <= now + 160; ++c)
        {
            const float y = anchorY - (float) (c - anchorSt * 100.0);
            if (c % 5 != 0 || y < y0 - 8 || y > y1 + 8 || std::abs (c) > 2400) continue;
            const bool semitone = c % 100 == 0, half = c % 50 == 0;
            const float len = semitone ? 13.0f : half ? 11.0f : (c % 10 == 0 ? 8.0f : 5.0f);
            g.setColour (red.withAlpha (half ? 1.0f : 0.75f));
            g.fillRect (cx - 31 - len, y - (semitone ? 1.0f : 0.5f), len, semitone ? 2.0f : 1.0f);
            g.fillRect (cx + 31, y - (semitone ? 1.0f : 0.5f), len, semitone ? 2.0f : 1.0f);
            if (half)
            {
                g.setFont (Fonts::mono (11.5f));
                g.drawText ((c > 0 ? "+" : "") + juce::String (c / 100.0, 2), juce::Rectangle<float> (cx + 45, y - 8, 46, 16), juce::Justification::centredLeft, false);
            }
        }
        g.setFont (Fonts::marker (15.0f));
        g.setColour (red);
        g.drawText ("CENTS", juce::Rectangle<float> (0, y0 - 4, cx - 48, 18), juce::Justification::centredLeft, false);
    }
    else
    // printed scale: a mark every semitone, numbers at the octaves
    for (int st = -24; st <= 24; ++st)
    {
        const float y = y0 + (y1 - y0) * (float) (24 - st) / 48.0f;
        const bool octave = st % 12 == 0;
        const float len = octave ? 13.0f : (st % 6 == 0 ? 9.0f : 5.0f);
        g.setColour (ink.withAlpha (octave ? 1.0f : 0.7f));
        g.fillRect (cx - 31 - len, y - (octave ? 1.0f : 0.5f), len, octave ? 2.0f : 1.0f);
        g.fillRect (cx + 31, y - (octave ? 1.0f : 0.5f), len, octave ? 2.0f : 1.0f);
        if (octave)
        {
            g.setFont (Fonts::mono (13.0f));
            g.drawText ((st > 0 ? "+" : "") + juce::String (st), juce::Rectangle<float> (cx + 47, y - 8, 34, 16), juce::Justification::centredLeft, false);
        }
    }

    drawCap (g, { cx, capY() });
    if (hasKeyboardFocus (false))
    {
        g.setColour (ink);
        g.drawRoundedRectangle (juce::Rectangle<float> (kCapW + 6, kCapH + 6).withCentre ({ cx, capY() }), 7.0f, 2.0f);
    }
}

void Knob::paint (juce::Graphics& g)
{
    if (fine.get) { paintFader (g); return; }
    const auto b = getLocalBounds().toFloat();
    const auto c = b.getCentre();
    const float R = std::min (b.getWidth(), b.getHeight()) * 0.5f * 0.80f;
    const float start = -0.75f * pi, sweep = 1.5f * pi;
    const auto range = param.getNormalisableRange();
    const float norm = (value - range.start) / (range.end - range.start);

    // printed scale, rubbed
    juce::Random wear (13);
    const int ticks = param.getNumSteps() > 0 && param.getNumSteps() < 100 ? 16 : 20;
    for (int i = 0; i <= ticks; ++i)
    {
        const float a = start + sweep * (float) i / (float) ticks;
        const bool big = i == 0 || i == ticks || i * 2 == ticks || (ticks == 16 && i % 4 == 0);
        const float r1 = R * (big ? 1.08f : 1.12f), r2 = R * 1.2f;
        g.setColour (ink.withAlpha (0.45f + 0.45f * wear.nextFloat()));
        g.drawLine (c.x + r1 * std::sin (a), c.y - r1 * std::cos (a), c.x + r2 * std::sin (a), c.y - r2 * std::cos (a), big ? 2.0f : 1.0f);
    }

    // matte cream plastic, ribbed skirt
    g.setColour (juce::Colours::black.withAlpha (0.3f));
    g.fillEllipse (c.x - R + 1, c.y - R + R * 0.08f, 2 * R, 2 * R);
    juce::ColourGradient body (knobHi, c.x, c.y - R, knobLo, c.x, c.y + R, false);
    g.setGradientFill (body);
    g.fillEllipse (c.x - R, c.y - R, 2 * R, 2 * R);
    const float ang = start + norm * sweep;
    g.setColour (juce::Colour (0xffc4baa9));
    for (int i = 0; i < 40; ++i)
    {
        const float a0 = ang + (float) i * 2 * pi / 40;
        juce::Path w;
        w.addPieSegment (c.x - R, c.y - R, 2 * R, 2 * R, a0, a0 + pi / 80, 0.82f);
        g.fillPath (w);
    }
    g.setColour (juce::Colour (0xff9e9483));
    g.drawEllipse (c.x - R, c.y - R, 2 * R, 2 * R, 1.5f);
    const float rc = R * 0.78f;
    juce::ColourGradient top (juce::Colour (0xfff3ece1), c.x, c.y - rc, juce::Colour (0xffdcd3c4), c.x, c.y + rc, false);
    g.setGradientFill (top);
    g.fillEllipse (c.x - rc, c.y - rc, 2 * rc, 2 * rc);

    // fine grain
    const int gs = (int) std::ceil (2 * R);
    if (! grain.isValid() || grain.getWidth() != gs)
    {
        grain = juce::Image (juce::Image::ARGB, gs, gs, true);
        juce::Random gr (8);
        juce::Image::BitmapData bd (grain, juce::Image::BitmapData::writeOnly);
        for (int y = 0; y < gs; ++y)
            for (int x = 0; x < gs; ++x)
            {
                const float n = gr.nextFloat();
                bd.setPixelColour (x, y, (n > 0.5f ? juce::Colours::white : juce::Colours::black).withAlpha (std::abs (n - 0.5f) * 0.09f));
            }
    }
    {
        juce::Graphics::ScopedSaveState st (g);
        juce::Path clip; clip.addEllipse (c.x - R, c.y - R, 2 * R, 2 * R);
        g.reduceClipRegion (clip);
        g.drawImageAt (grain, (int) (c.x - R), (int) (c.y - R));
    }

    juce::Path ptr;
    ptr.addRoundedRectangle (-2.5f, -rc * 0.95f, 5.0f, rc * 0.5f, 2.5f);
    g.setColour (pointerCol);
    g.fillPath (ptr, juce::AffineTransform::rotation (ang).translated (c.x, c.y));

    if (hasKeyboardFocus (false))
    {
        g.setColour (ink);
        g.drawEllipse (c.x - R - 4, c.y - R - 4, 2 * R + 8, 2 * R + 8, 2.5f);
    }
}

//============================== slide switch
SlideSwitch::SlideSwitch (juce::RangedAudioParameter& p, std::vector<Pos> ps)
    : positions (std::move (ps)),
      attach (p, [this] (float v)
      {
          for (int i = 0; i < (int) positions.size(); ++i)
              if (std::abs (positions[(size_t) i].value - v) < 0.5f) current = i;
          repaint();
      }, nullptr)
{
    setWantsKeyboardFocus (true);
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    attach.sendInitialUpdate();
}
void SlideSwitch::choose (int i) { attach.setValueAsCompleteGesture (positions[(size_t) i].value); }
void SlideSwitch::mouseDown (const juce::MouseEvent& e)
{
    const int n = (int) positions.size();
    if (n == 2) choose (1 - current);
    else choose (juce::jlimit (0, n - 1, e.x * n / juce::jmax (1, getWidth())));
}
bool SlideSwitch::keyPressed (const juce::KeyPress& k)
{
    const int n = (int) positions.size();
    if (k.isKeyCode (juce::KeyPress::spaceKey) || k.isKeyCode (juce::KeyPress::returnKey)) { choose ((current + 1) % n); return true; }
    if (k.isKeyCode (juce::KeyPress::leftKey) && current > 0) { choose (current - 1); return true; }
    if (k.isKeyCode (juce::KeyPress::rightKey) && current < n - 1) { choose (current + 1); return true; }
    return false;
}
void SlideSwitch::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat().reduced (2);
    auto slot = b.removeFromTop (b.getHeight() * 0.5f).reduced (4, 2);
    const float n = (float) positions.size();
    g.setColour (juce::Colours::white.withAlpha (0.35f));
    g.drawRoundedRectangle (slot.translated (0, 1.2f), 6.0f, 1.2f);
    g.setColour (bezel);
    g.fillRoundedRectangle (slot, 6.0f);
    auto lane = slot.reduced (3);
    const auto thumb = lane.withWidth (lane.getWidth() / n).translated (lane.getWidth() / n * (float) current, 0);
    juce::ColourGradient tg (knobHi, thumb.getX(), thumb.getY(), knobLo, thumb.getX(), thumb.getBottom(), false);
    g.setGradientFill (tg);
    g.fillRoundedRectangle (thumb, 4.0f);
    g.setColour (juce::Colour (0xffb5ab9a));
    for (int i = -1; i <= 1; ++i) g.drawVerticalLine ((int) (thumb.getCentreX() + (float) i * 3), thumb.getY() + 4, thumb.getBottom() - 4);
    // names on a strip of tape; the one in use is circled with the marker
    const auto strip = b.withTrimmedTop (3).withTrimmedBottom (1);
    tape (g, strip, {}, 10.0f, 40 + (int) positions.size());
    g.setFont (Fonts::marker (positions.size() > 3 ? 14.5f : 16.5f));
    for (int i = 0; i < (int) positions.size(); ++i)
    {
        const auto cell = strip.withWidth (strip.getWidth() / n).translated (strip.getWidth() / n * (float) i, 0);
        g.setColour (juce::Colour (0xff17131c).withAlpha (i == current ? 1.0f : 0.78f));
        g.drawFittedText (positions[(size_t) i].label, cell.reduced (positions.size() > 3 ? 2.0f : 0.0f, 0).toNearestInt(), juce::Justification::centred, 1, 0.6f);
        rubbed (g, cell.reduced (2, 2), 71 + i * 3 + 10 * (int) positions.size());
        if (i == current) { g.setColour (juce::Colour (0xffd0342c)); g.fillRoundedRectangle (cell.getX() + 4, cell.getBottom() - 4.0f, cell.getWidth() - 8, 2.2f, 1.1f); }
    }
    if (hasKeyboardFocus (false)) { g.setColour (ink); g.drawRoundedRectangle (slot.expanded (3), 8.0f, 2.0f); }
}

//============================== typed and dragged values
static void hoverMark (juce::Graphics& g, juce::Component& c)
{
    if (! c.isMouseOver() && ! c.hasKeyboardFocus (false)) return;
    g.setColour (juce::Colour (0xff16301a).withAlpha (0.16f));
    g.fillRect (c.getLocalBounds());
}

ValueField::ValueField (const juce::String& title, const juce::String& tip)
{
    setTitle (title);
    setTooltip (tip);
    setWantsKeyboardFocus (true);
    setRepaintsOnMouseActivity (true);
    setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
}
void ValueField::paint (juce::Graphics& g) { hoverMark (g, *this); }
void ValueField::mouseDown (const juce::MouseEvent& e) { dragY = e.getScreenY(); start = get(); }
void ValueField::mouseDrag (const juce::MouseEvent& e)
{
    if (editor != nullptr) return;
    const double px = (dragY - e.getScreenY()) * (e.mods.isShiftDown() || e.mods.isCtrlDown() ? 0.1 : 1.0);
    set (multiply ? start * std::exp (px * perPixel) : start + px * perPixel);
}
bool ValueField::keyPressed (const juce::KeyPress& k)
{
    if (! k.isKeyCode (juce::KeyPress::returnKey)) return false;
    type();
    return true;
}
void ValueField::type()
{
    editor = std::make_unique<juce::TextEditor>();
    auto& ed = *editor;
    ed.setFont (Fonts::mono (16.0f));
    ed.setColour (juce::TextEditor::backgroundColourId, juce::Colour (0xffb2d987));
    ed.setColour (juce::TextEditor::textColourId, juce::Colour (0xff16301a));
    ed.setColour (juce::TextEditor::highlightColourId, juce::Colour (0xff85b56a));
    ed.setColour (juce::TextEditor::highlightedTextColourId, juce::Colour (0xff16301a));
    ed.setColour (juce::TextEditor::focusedOutlineColourId, juce::Colour (0xff16301a));
    ed.setColour (juce::CaretComponent::caretColourId, juce::Colour (0xff16301a));
    ed.setIndents (4, 1);
    ed.setInputRestrictions (9, "0123456789.,-+");
    ed.setText (juce::String (get(), decimals), false);
    addAndMakeVisible (ed);
    ed.setBounds (getLocalBounds());
    juce::Component::SafePointer<ValueField> self (this);
    // closed later: the editor must not be destroyed from inside its own callback
    auto close = [self] (bool keep) { juce::MessageManager::callAsync ([self, keep] { if (self != nullptr) self->finish (keep); }); };
    ed.onReturnKey = [close] { close (true); };
    ed.onEscapeKey = [close] { close (false); };
    ed.onFocusLost = [close] { close (true); };
    ed.grabKeyboardFocus();
    ed.selectAll();
}
void ValueField::finish (bool keep)
{
    if (editor == nullptr) return;
    const auto text = editor->getText().replaceCharacter (',', '.').trim();
    editor.reset();
    if (keep && text.containsAnyOf ("0123456789")) set (text.trimCharactersAtStart ("+").getDoubleValue());
}

IntervalField::IntervalField()
{
    setTitle ("Interval");
    setTooltip ("Click to pick a musical interval");
    setWantsKeyboardFocus (true);
    setRepaintsOnMouseActivity (true);
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}
void IntervalField::paint (juce::Graphics& g) { hoverMark (g, *this); }
bool IntervalField::keyPressed (const juce::KeyPress& k)
{
    if (! k.isKeyCode (juce::KeyPress::returnKey) && ! k.isKeyCode (juce::KeyPress::spaceKey)) return false;
    open();
    return true;
}
void IntervalField::open()
{
    juce::PopupMenu m;
    const int now = get();
    for (int i = 24; i >= -24; --i)
    {
        if (i == 11 || i == -12) m.addColumnBreak();
        m.addItem (i + 100, PillScreen::intervalName (i), true, i == now);
    }
    juce::Component::SafePointer<IntervalField> self (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this), [self] (int r) { if (self != nullptr && r > 0) self->set (r - 100); });
}

//============================== editor
PitchPillEditor::PitchPillEditor (PitchPillProcessor& p)
    : AudioProcessorEditor (&p), proc (p),
      semis (*p.apvts.getParameter ("semitones"), 260.0f, 1.0f),
      cents (*p.apvts.getParameter ("cents"), 200.0f, 1.0f),
      formant (*p.apvts.getParameter ("formant"), 200.0f, 0.5f),
      mix (*p.apvts.getParameter ("mix"), 160.0f, 2.0f),
      modeSwitch (*p.apvts.getParameter ("mode"), { { "LIVE", 2.0f }, { "FAST", 0.0f }, { "HQ", 1.0f }, { "DRUM", 3.0f } }),
      keepSwitch (*p.apvts.getParameter ("keepvoice"), { { "OFF", 0.0f }, { "ON", 1.0f } }),
      sourceField ("Source frequency", "Any note you know, in Hz. It only feeds the sum: the sound changes with the destination. Drag, or double-click to type"),
      destField ("Destination frequency", "Where that note should land, in Hz: sets the shift for you. Drag, or double-click to type"),
      ratioField ("Ratio", "0.25 to 4. 0.5 = an octave down, 2 = an octave up. Drag, or double-click to type"),
      semisField ("Semitones value", "Double-click to type"),
      centsField ("Cents value", "Double-click to type, in tenths if you like"),
      formantField ("Formant value", "Double-click to type"),
      mixField ("Mix value", "Double-click to type")
{
    semis.setFine ({ [this] { return proc.getShift(); },
                     [this] (double st) { setTotalShift (st, false, false); },
                     [this] (bool begins)
                     {
                         for (auto* id : { "semitones", "cents" })
                             if (begins) proc.apvts.getParameter (id)->beginChangeGesture();
                             else proc.apvts.getParameter (id)->endChangeGesture();
                     } });
    interval.get = [this] { return (int) param ("semitones"); };
    interval.set = [this] (int st) { setParam ("semitones", st); setParam ("cents", 0); };
    sourceField.get = [this] { return source(); };
    sourceField.set = [this] (double hz) { proc.apvts.state.setProperty ("sourceFreq", juce::jlimit (20.0, 20000.0, std::round (hz * 10) / 10), nullptr); };
    destField.get = [this] { return source() * std::pow (2.0, proc.getShift() / 12.0); };
    destField.set = [this] (double hz) { setRatio (std::max (1.0, hz) / source()); };
    ratioField.get = [this] { return std::pow (2.0, proc.getShift() / 12.0); };
    ratioField.set = [this] (double r) { setRatio (r); };
    for (auto* f : { &sourceField, &destField, &ratioField }) { f->multiply = true; f->perPixel = 0.004; }
    ratioField.decimals = 4;
    struct Link { ValueField& f; const char* id; double k; int d; };
    for (auto l : { Link { semisField, "semitones", 0.12, 0 }, Link { centsField, "cents", 0.5, 1 }, Link { formantField, "formant", 0.05, 1 }, Link { mixField, "mix", 0.5, 0 } })
    {
        l.f.get = [this, id = l.id] { return param (id); };
        l.f.set = [this, id = l.id] (double v) { setParam (id, v); };
        l.f.perPixel = l.k;
        l.f.decimals = l.d;
    }
    semisField.get = [this] { return proc.getShift(); };
    semisField.set = [this] (double v) { setTotalShift (v, false); };
    semisField.perPixel = 0.01;
    semisField.decimals = 2;
    semis.setTitle ("Semitones");
    cents.setTitle ("Cents");
    semis.setTooltip ("Quick drag: the whole range. Slow drag, or stop a moment: zooms in, 1 cent a pixel. Wheel: 1 cent. Ctrl/Cmd + wheel: semitones. Double-click: 0");
    formant.setTitle ("Formant");
    mix.setTitle ("Mix");
    modeSwitch.setTitle ("Mode");
    keepSwitch.setTitle ("Keep voice");
    formant.setTooltip ("Voice character: down = bigger, deeper; up = smaller, thinner. The note does not move");
    mix.setTooltip ("Balance between the original and the shifted sound");
    modeSwitch.setTooltip ("LIVE: 25 ms, to sing through it (60 with formants).  FAST: 60 ms, voice, bass and leads.  HQ: 160 ms, chords and full mixes.  DRUM: 50 ms, beats and percussion");
    keepSwitch.setTooltip ("ON: the voice keeps its natural character when the note moves (no chipmunk)");
    addAndMakeVisible (formant);
    addAndMakeVisible (mix);
    addAndMakeVisible (keepSwitch);
    addAndMakeVisible (screen);
    addAndMakeVisible (semis);
    addAndMakeVisible (cents);
    addAndMakeVisible (modeSwitch);
    addAndMakeVisible (interval);
    for (auto* f : { &sourceField, &destField, &ratioField, &semisField, &centsField, &formantField, &mixField }) addAndMakeVisible (f);
    setSize (820, 420);
    setOpaque (true);
    startTimerHz (60);
}

void PitchPillEditor::resized()
{
    screenArea = { 22, 54, 460, 289 };
    screen.setBounds (screenArea.reduced (12));
    semis.setBounds (500, 48, 174, 166);
    semisValue = { 537, 216, 100, 32 };
    semisLabel = { 522, 251, 130, 25 };
    formant.setBounds (696, 46, 92, 92);
    formantLabel = { 688, 137, 108, 23 };
    formantValue = { 706, 163, 72, 22 };
    keepSwitch.setBounds (692, 192, 100, 56);
    keepLabel = { 684, 251, 116, 23 };
    cents.setBounds (494, 283, 86, 86);
    centsLabel = { 494, 367, 86, 23 };
    centsValue = { 501, 392, 72, 20 };
    mix.setBounds (588, 283, 86, 86);
    mixLabel = { 598, 367, 66, 23 };
    mixValue = { 595, 392, 72, 20 };
    modeSwitch.setBounds (678, 292, 132, 66);
    modeLabel = { 706, 367, 76, 23 };
    noteStrip = { 40, 358, 424, 36 };
    // over the LCD text (3 screen pixels per LCD pixel, picture starts at 36, 69)
    interval.setBounds (44, 218, 246, 28);
    sourceField.setBounds (44, 252, 80, 28);
    destField.setBounds (143, 252, 84, 28);
    ratioField.setBounds (44, 285, 130, 28);
    semisField.setBounds (semisValue);
    centsField.setBounds (centsValue);
    formantField.setBounds (formantValue);
    mixField.setBounds (mixValue);
    buildPlate();
}

void PitchPillEditor::buildPlate()
{
    const int w = getWidth(), h = getHeight();
    if (w <= 0 || h <= 0) return;
    juce::Image img (juce::Image::ARGB, w, h, true);
    juce::Random rng (1986);
    {
        juce::Image::BitmapData bd (img, juce::Image::BitmapData::writeOnly);
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x)
            {
                auto col = pinkTop.interpolatedWith (pinkBot, (float) y / (float) h);
                const float e = std::min ({ (float) x, (float) y, (float) (w - x), (float) (h - y) });
                const float fade = juce::jlimit (0.0f, 1.0f, 0.55f * blotch ((float) x, (float) y) + 0.45f * std::exp (-e / 40.0f) - 0.15f);
                col = col.interpolatedWith (faded, fade * 0.55f);
                const float gr = (rng.nextFloat() - 0.5f) * 0.06f;
                col = gr > 0 ? col.brighter (gr) : col.darker (-gr);
                bd.setPixelColour (x, y, col);
            }
    }
    {
        juce::Graphics g (img);
        for (int i = 0; i < 110; ++i)
        {
            const float x = rng.nextFloat() * (float) w, y = rng.nextFloat() * (float) h;
            const float a = rng.nextFloat() * pi * (rng.nextFloat() < 0.6f ? 0.15f : 1.0f);
            const float l = 4 + rng.nextFloat() * (rng.nextFloat() < 0.2f ? 70.0f : 18.0f);
            g.setColour ((rng.nextFloat() < 0.6f ? juce::Colours::white : juce::Colour (0xff5a3040)).withAlpha (0.08f + rng.nextFloat() * 0.16f));
            g.drawLine (x, y, x + std::cos (a) * l, y + std::sin (a) * l, 0.6f + rng.nextFloat() * 0.6f);
        }
        for (int i = 0; i < 9; ++i)
        {
            const float x = rng.nextFloat() * (float) w, y = rng.nextFloat() * (float) h, r = 10 + rng.nextFloat() * 30;
            juce::ColourGradient sm (juce::Colour (0xff6a4a30).withAlpha (0.10f), x, y, juce::Colour (0x006a4a30), x + r, y, true);
            g.setGradientFill (sm);
            g.fillEllipse (x - r, y - r * 0.6f, 2 * r, 1.2f * r);
        }
        g.setColour (juce::Colours::black.withAlpha (0.10f));
        g.drawHorizontalLine (44, 14.0f, (float) w - 14);
        g.setColour (juce::Colours::white.withAlpha (0.25f));
        g.drawHorizontalLine (45, 14.0f, (float) w - 14);
        // 80s stripes under the brand
        const juce::Colour stripes[3] = { juce::Colour (0xff3fb5b0), juce::Colour (0xfff2c14e), juce::Colour (0xffe8573a) };
        for (int i = 0; i < 3; ++i)
        {
            g.setColour (stripes[i].withAlpha (0.8f));
            g.fillRect (182.0f + (float) i * 22.0f, 20.0f, 16.0f, 8.0f);
        }
        const auto sa = screenArea.toFloat();
        for (int i = 0; i < 3; ++i)
        {
            g.setColour (juce::Colour (0xff4a2e26).withAlpha (0.10f - (float) i * 0.03f));
            g.drawRoundedRectangle (sa.expanded (2.0f + (float) i * 2), 12.0f, 2.0f);
        }
    }

    plateImg = juce::Image (juce::Image::ARGB, w, h, true);
    juce::Graphics sg (plateImg);
    juce::Path outline;
    outline.addRoundedRectangle (juce::Rectangle<float> (2, 2, (float) w - 4, (float) h - 4), 16.0f);
    {
        juce::Graphics::ScopedSaveState st (sg);
        sg.reduceClipRegion (outline);
        sg.drawImageAt (img, 0, 0);
    }
    sg.setColour (edge);
    sg.strokePath (outline, juce::PathStrokeType (2.0f));
    juce::Random ch (91);
    for (int i = 0; i < 6; ++i)
    {
        const bool top = ch.nextBool();
        const float x = 40 + ch.nextFloat() * ((float) w - 80), s = 2.0f + ch.nextFloat() * 2.5f, y = top ? 2.0f : (float) h - 2.0f;
        juce::Path bite; bite.addEllipse (x - s, y - s * 0.7f, s * 2, s * 1.4f);
        sg.setColour (bg); sg.fillPath (bite);
    }
    screw (sg, { 14, 14 }, 6, 0.4f);
    screw (sg, { (float) w - 14, 14 }, 6, 1.2f);
    screw (sg, { 14, (float) h - 14 }, 6, 0.9f);
    screw (sg, { (float) w - 14, (float) h - 14 }, 6, 0.2f);
}

void PitchPillEditor::setParam (const char* id, double v)
{
    auto* p = proc.apvts.getParameter (id);
    const auto& r = p->getNormalisableRange();
    p->beginChangeGesture();
    p->setValueNotifyingHost (p->convertTo0to1 (r.snapToLegalValue (juce::jlimit (r.start, r.end, (float) v))));
    p->endChangeGesture();
}

// nearest: typed values read best as "-5 st +2 c". The knob counts up from the semitone instead: +7.99, +8.00
void PitchPillEditor::setTotalShift (double st, bool nearest, bool gesture)
{
    st = std::round (juce::jlimit (-24.0, 24.0, st) * 1000.0) / 1000.0;
    const double whole = nearest ? std::round (st) : std::trunc (st + (st < 0 ? -1.0e-6 : 1.0e-6));
    proc.holdShift (st);
    for (auto [id, v] : { std::pair<const char*, double> { "semitones", whole }, { "cents", (st - whole) * 100.0 } })
    {
        auto* p = proc.apvts.getParameter (id);
        const auto& r = p->getNormalisableRange();
        const float to = p->convertTo0to1 (r.snapToLegalValue (juce::jlimit (r.start, r.end, (float) v)));
        if (gesture) p->beginChangeGesture();
        if (std::abs (to - p->getValue()) > 1.0e-6f) p->setValueNotifyingHost (to);
        if (gesture) p->endChangeGesture();
    }
    proc.releaseShift();
}

void PitchPillEditor::timerCallback()
{
    const double shift = proc.getShift();
    screen.setReadout (shift, source(), (int) param ("semitones"));
    const float fo = proc.apvts.getRawParameterValue ("formant")->load();
    const auto s3 = (fo > 0.04f ? "+" : "") + juce::String (fo, 1);
    const auto s4 = juce::String (juce::roundToInt (proc.apvts.getRawParameterValue ("mix")->load())) + "%";
    const float ct = proc.apvts.getRawParameterValue ("cents")->load();
    const bool wholeCents = std::abs (ct - std::round (ct)) < 0.05f;
    // the big number is the whole shift, cents included: +7, +7.01, +7.02 ...
    const auto s1 = (shift > 0.0005 ? "+" : "") + (std::abs (shift - std::round (shift)) < 0.0005 ? juce::String (juce::roundToInt (shift)) : juce::String (shift, 2));
    const auto s2 = (ct > 0.04f ? "+" : "") + (wholeCents ? juce::String (juce::roundToInt (ct)) : juce::String (ct, 1));
    if (std::abs (shift - shownShift) > 1.0e-6) { shownShift = shift; semis.repaint(); }
    // repaint only what has changed
    auto update = [this] (juce::String& shownText, const juce::String& now, juce::Rectangle<int> where) { if (shownText != now) { shownText = now; repaint (where); } };
    update (semisText, s1, semisValue);
    update (centsText, s2, centsValue);
    update (formantText, s3, formantValue);
    update (mixText, s4, mixValue);
    const bool lit = std::abs (shift) > 0.001 || std::abs (fo) > 0.04f;
    if (lit != ledLit) { ledLit = lit; repaint (getWidth() - 56, 8, 36, 36); }
    if (shownMode != (int) param ("mode")) { shownMode = (int) param ("mode"); repaint(); }
}

// Everything that never moves: painted once at the screen's real resolution, then only copied.
// Painting it for every move of the fader took 20 to 70 ms and froze the whole window.
void PitchPillEditor::paintBackground (juce::Graphics& g)
{
    g.fillAll (bg);
    if (plateImg.isValid()) g.drawImageAt (plateImg, 0, 0);
    const auto ground = pinkTop.interpolatedWith (faded, 0.3f);

    wornText (g, "PITCH PILL", { 28, 12, 160, 24 }, juce::Justification::centredLeft, 20.0f, ground, 3);
    wornText (g, "PITCH SHIFTER", { getWidth() - 200, 16, 140, 20 }, juce::Justification::centredRight, 14.0f, ground, 9);

    // the frame of REEL-X Speed's screen: same 3D render, cut to this size (2x image)
    static const juce::Image frame = juce::ImageCache::getFromMemory (BinaryData::bezel_png, BinaryData::bezel_pngSize);
    g.setOpacity (1.0f);
    g.drawImage (frame, screenArea.toFloat());

    // the same sticker as REEL-X Speed (2x image drawn at half size)
    static const juce::Image sticker = juce::ImageCache::getFromMemory (BinaryData::sticker_png, BinaryData::sticker_pngSize);
    g.setOpacity (1.0f);
    g.drawImage (sticker, juce::Rectangle<float> (330.0f, 8.0f, 135.0f, 45.0f));

    // empty windows for the values, names on console tape
    for (auto r : { semisValue, formantValue, centsValue, mixValue }) valueWindow (g, r.toFloat(), {}, 10.0f);
    tape (g, semisLabel.toFloat(), "SEMITONES", 20.5f, 21);
    tape (g, formantLabel.toFloat(), "FORMANT", 19.0f, 39);
    tape (g, keepLabel.toFloat(), "KEEP VOICE", 18.0f, 51);
    tape (g, centsLabel.toFloat(), "CENTS", 19.0f, 27);
    tape (g, mixLabel.toFloat(), "MIX", 19.0f, 45);
    tape (g, modeLabel.toFloat(), "MODE", 19.0f, 33);

    // a longer strip under the screen: what the chosen mode is for
    static const char* const notes[] = { "FAST:  voice, bass, leads", "HQ:  chords, full mixes", "LIVE:  sing or play through it", "DRUM:  beats, percussion" };
    tape (g, noteStrip.toFloat(), notes[juce::jlimit (0, 3, shownMode)], 22.5f, 77);
}

void PitchPillEditor::paint (juce::Graphics& g)
{
    const float px = juce::jlimit (1.0f, 4.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
    if (! background.isValid() || std::abs (px - backgroundScale) > 0.001f || backgroundMode != shownMode)
    {
        backgroundScale = px;
        backgroundMode = shownMode;
        background = juce::Image (juce::Image::RGB, juce::roundToInt ((float) getWidth() * px), juce::roundToInt ((float) getHeight() * px), false);
        juce::Graphics bgr (background);
        bgr.addTransform (juce::AffineTransform::scale (px));
        paintBackground (bgr);
    }
    g.setOpacity (1.0f);
    g.drawImageTransformed (background, juce::AffineTransform::scale (1.0f / px));

    const juce::Rectangle<float> led ((float) getWidth() - 44, 20, 12, 12);
    g.setColour (juce::Colour (0xff8d877a)); g.fillEllipse (led.expanded (2.5f));
    g.setColour (ledLit ? ledOn : juce::Colour (0xff4e1511)); g.fillEllipse (led);
    g.setColour (juce::Colours::white.withAlpha (ledLit ? 0.6f : 0.2f)); g.fillEllipse (led.getX() + 3, led.getY() + 2, 4, 3);
    if (ledLit) { g.setColour (ledOn.withAlpha (0.3f)); g.fillEllipse (led.expanded (5)); }

    auto value = [&] (juce::Rectangle<int> r, const juce::String& t, float size)
    {
        if (! g.clipRegionIntersects (r)) return;
        g.setColour (valueInk);
        g.setFont (Fonts::mono (size));
        g.drawText (t, r, juce::Justification::centred, false);
    };
    value (semisValue, semisText, 21.0f);
    value (formantValue, formantText, 15.5f);
    value (centsValue, centsText, 15.5f);
    value (mixValue, mixText, 15.5f);
}
