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
    : param (p), attach (p, [this] (float v) { parameterMoved (v); }, nullptr), pixels (pixelsForFullRange), wheel (wheelStep)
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

//------------------------------ the pitch: fader and cents
float Knob::yFor (double st) const
{
    const float y0 = kTravelTop, y1 = (float) getHeight() - kTravelBottom;
    return y1 + (y0 - y1) * (float) ((st + 24.0) / 48.0);
}
float Knob::capY() const { return yFor (held && chosen ? choice() : (double) value); }

// On Windows JUCE does not read Shift from the mouse: a drag carries what the plugin last heard from the keyboard,
// and a DAW that keeps the keyboard for itself leaves it out of date. So the keyboard is asked directly.
// That question also rewrites JUCE's own idea of the buttons, which must stay as it was in the middle of a drag
bool Knob::fineKey (const juce::MouseEvent&)
{
    const auto before = juce::ModifierKeys::currentModifiers;
    const auto now = juce::ModifierKeys::getCurrentModifiersRealtime();
    juce::ModifierKeys::currentModifiers = before;
    return now.isShiftDown() || now.isCtrlDown();
}

void Knob::choose (double wanted)
{
    wanted = juce::jlimit (-2400.0, 2400.0, wanted);
    // rounded here and only here. Exactly half way it stays where it is, so up and down take the same distance
    if (std::abs (wanted - choiceCents) > 0.5) choiceCents = juce::roundToInt (wanted);
    chosen = true;
    attach.setValueAsPartOfGesture ((float) choice());
    repaint();
}

// Every change of the parameter ends here: the hand, the menu, the host, a loaded project.
// It only shows the value. It never writes another one, so fader and CENTS cannot chase each other.
void Knob::parameterMoved (float v)
{
    value = v;
    // Host updates are read-only here. Never write back from a parameter callback.
    // If old news comes in while this control is in the hand, the next move or the release puts the hand's value back
    repaint();
}

// The scale beside the slot: number, or either row of ticks, a finger's width around each octave.
// The strip where the cap runs is left alone
int Knob::markAt (juce::Point<float> p) const
{
    if (role != fader || std::abs (p.x - (float) getWidth() * 0.5f) < kCapW * 0.5f + 1.0f) return kNoMark;
    for (int st = -24; st <= 24; st += 12)
        if (std::abs (p.y - yFor (st)) <= 14.0f) return st;
    return kNoMark;
}
void Knob::mouseMove (const juce::MouseEvent& e)
{
    const int now = markAt (e.position);
    if (now == hot) return;
    hot = now;
    setMouseCursor (hot == kNoMark ? juce::MouseCursor::UpDownResizeCursor : juce::MouseCursor::PointingHandCursor);
    repaint();
}
void Knob::mouseExit (const juce::MouseEvent&) { if (hot != kNoMark) { hot = kNoMark; repaint(); } }

void Knob::mouseDown (const juce::MouseEvent& e)
{
    if (role == fader && onTouch) onTouch (false);
    onMark = false;
    wasDrag = std::exchange (isDrag, false);
    if (const int mark = markAt (e.position); mark != kNoMark)
    {   // straight to it, exactly. It is a button, not the start of a drag
        onMark = true;
        set ((float) mark, false);
        return;
    }
    held = true;
    chosen = false;
    fine = isFine (e);
    dragY = e.getScreenY();
    from = e.position.y;
    dragStart = value;
    choiceCents = juce::roundToInt (100.0 * param.convertFrom0to1 (param.getValue()));
    loose = choiceCents;
    lastY = from;
    attach.beginGesture();
}
void Knob::mouseDrag (const juce::MouseEvent& e)
{
    if (! held) return;
    const bool shift = isFine (e);
    if (role == fader)
    {
        // The unrounded position: getScreenY() is a whole number, and on a screen at 125 or 150 % some pixels
        // would do nothing and the next one double. No cursor warping or unbounded movement during this drag.
        const double deltaY = (double) lastY - (double) e.position.y;
        lastY = e.position.y;
        const bool careful = fine || shift;          // Shift pressed or let go just now: this move still counts as fine
        fine = shift;
        if (deltaY == 0.0) return;

        const double travel = juce::jmax (1.0, (double) getHeight() - kTravelTop - kTravelBottom);
        const double centsPerPixel = careful ? 1.0 / kFinePixelsPerCent : 4800.0 / travel;
        // Preserve the fractional remainder between events; clamp at the ends.
        loose = juce::jlimit (-2400.0, 2400.0, loose + deltaY * centsPerPixel);
        choose (loose);
        return;
    }
    if (role != plain && shift != fine)
    {   // CENTS, Shift pressed or let go on the way: carry on from here, without a jump
        fine = shift;
        from = e.position.y;
        dragStart = chosen ? (float) choice() : value;
        return;
    }
    const float up = from - e.position.y;
    if (role != plain && ! chosen && up == 0) return;
    if (role != plain) { choose (std::round ((double) dragStart * 100.0) + (double) up / (fine ? kFinePixelsPerCent : kPixelsPerCent)); return; }
    const auto r = param.getNormalisableRange();
    set (dragStart + (float) (dragY - e.getScreenY()) / pixels * (r.end - r.start) * (shift ? 0.15f : 1.0f), true);
}
void Knob::mouseUp (const juce::MouseEvent& e)
{
    if (! held) return;
    isDrag = chosen && e.getLengthOfMousePress() >= kClickMs;
    if (chosen) attach.setValueAsPartOfGesture ((float) choice());     // what is left is what was picked, whatever the host said meanwhile
    held = chosen = false;
    attach.endGesture();
    repaint();
}
void Knob::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (onMark) return;                              // two quick clicks on a mark are still that mark
    mouseUp (e);
    if (role != plain && (isDrag || wasDrag)) return;
    if (role == cents) set ((float) PitchPillProcessor::split (value).semitones, false);     // no cents, same semitone
    else set (param.convertFrom0to1 (param.getDefaultValue()), false);
}
void Knob::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    const float dir = w.deltaY > 0 ? 1.0f : (w.deltaY < 0 ? -1.0f : 0.0f);
    if (dir == 0 || held) return;
    if (role != plain)      // a cent a notch. Ctrl/Cmd: a semitone
    {
        if (role == fader && onTouch) onTouch (true);
        // fine wheels and trackpads send a notch in many pieces: a whole one counts, a piece does not
        bool pieces = w.isSmooth;
       #if JUCE_WINDOWS
        pieces = pieces || std::abs (w.deltaY) < 0.2f;
       #endif
        if (pieces)
        {
            if (wheelSum * dir < 0) wheelSum = 0;
            wheelSum += w.deltaY;
            if (std::abs (wheelSum) < 0.2f) return;
        }
        wheelSum = 0;
        set (value + dir * (e.mods.isCtrlDown() || e.mods.isCommandDown() ? 1.0f : 0.01f), false);
        return;
    }
    // Shift: tenths, on the knobs that have them
    const bool small = e.mods.isShiftDown() && param.getNormalisableRange().interval < 1.0f;
    set (value + dir * (small ? param.getNormalisableRange().interval : wheel), false);
}
bool Knob::keyPressed (const juce::KeyPress& k)
{
    const float unit = role == plain ? wheel : 0.01f;
    float step = 0;
    if (k.isKeyCode (juce::KeyPress::upKey) || k.isKeyCode (juce::KeyPress::rightKey)) step = unit;
    else if (k.isKeyCode (juce::KeyPress::downKey) || k.isKeyCode (juce::KeyPress::leftKey)) step = -unit;
    else if (role != plain && k.isKeyCode (juce::KeyPress::pageUpKey)) step = 1;
    else if (role != plain && k.isKeyCode (juce::KeyPress::pageDownKey)) step = -1;
    if (step != 0) { if (! held) set (value + step, false); return true; }
    if (k.isKeyCode (juce::KeyPress::homeKey)) { if (! held) set (role == cents ? (float) PitchPillProcessor::split (value).semitones : param.convertFrom0to1 (param.getDefaultValue()), false); return true; }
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
            if (st == hot)
            {   // a stroke of the red marker: this can be pressed
                g.setColour (juce::Colour (0xffd0342c));
                g.fillRoundedRectangle (cx + 47, y + 7.5f, st == 0 ? 9.0f : 25.0f, 2.2f, 1.1f);
                g.setColour (ink);
            }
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
    if (role == fader) { paintFader (g); return; }
    const auto b = getLocalBounds().toFloat();
    const auto c = b.getCentre();
    const float R = std::min (b.getWidth(), b.getHeight()) * 0.5f * 0.80f;
    const float start = -0.75f * pi, sweep = 1.5f * pi;
    const auto range = param.getNormalisableRange();
    const float norm = role == cents ? (float) (PitchPillProcessor::split (value).cents + 100.0) / 200.0f : (value - range.start) / (range.end - range.start);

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
StepButton::StepButton (int d) : juce::Button (d > 0 ? "Semitone up" : "Semitone down"), dir (d)
{
    setTitle (getName());
    setTooltip (d > 0 ? "One semitone up. The cents stay. Hold to repeat" : "One semitone down. The cents stay. Hold to repeat");
    setTriggeredOnMouseDown (true);
    setRepeatSpeed (450, 180, 90);
    setWantsKeyboardFocus (false);                   // the space bar is the DAW's
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}
void StepButton::paintButton (juce::Graphics& g, bool over, bool down)
{   // an ivory key in a dark well, like the slide switches
    const auto well = getLocalBounds().toFloat().reduced (0.5f, 1.0f).withTrimmedBottom (1.0f);
    g.setColour (juce::Colours::white.withAlpha (0.35f));
    g.drawRoundedRectangle (well.translated (0, 1.2f), 6.0f, 1.2f);
    g.setColour (bezel);
    g.fillRoundedRectangle (well, 6.0f);
    const auto key = down ? well.reduced (3.0f).translated (0, 1.0f) : well.reduced (2.5f).withTrimmedBottom (2.0f);
    if (! down) { g.setColour (juce::Colour (0xff6f6656)); g.fillRoundedRectangle (key.translated (0, 2.0f), 4.0f); }
    juce::ColourGradient face (down ? knobLo : over ? juce::Colours::white : knobHi, 0, key.getY(), down ? knobHi.interpolatedWith (knobLo, 0.6f) : knobLo, 0, key.getBottom(), false);
    g.setGradientFill (face);
    g.fillRoundedRectangle (key, 4.0f);
    g.setColour (valueInk.withAlpha (atLimit ? 0.28f : 1.0f));
    const auto c = key.getCentre();
    g.fillRoundedRectangle (juce::Rectangle<float> (13.0f, 3.2f).withCentre (c), 1.0f);
    if (dir > 0) g.fillRoundedRectangle (juce::Rectangle<float> (3.2f, 13.0f).withCentre (c), 1.0f);
}

SizeKey::SizeKey() : juce::Button ("Window size")
{
    setTitle ("Window size");
    setTooltip ("The size of this window: 100, 150 or 200 %");
    setWantsKeyboardFocus (false);                   // the space bar is the DAW's
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void SizeKey::paintButton (juce::Graphics& g, bool over, bool down)
{
    const auto r = getLocalBounds().toFloat().reduced (1.5f).translated (0, down ? 0.8f : 0.0f);
    const juce::Colour ink (0xff3a1c28);
    g.setColour (ink.withAlpha (over ? 0.22f : 0.10f));
    g.fillRoundedRectangle (r, 5.0f);
    g.setColour (ink.withAlpha (0.75f));
    g.drawRoundedRectangle (r, 5.0f, 1.2f);
    // a small window inside a bigger one
    const juce::Rectangle<float> big (r.getX() + 7, r.getCentreY() - 6, 15, 12);
    g.drawRect (big, 1.2f);
    g.fillRect (big.withTrimmedTop (6).withTrimmedRight (8));
    g.setColour (ink);
    g.setFont (Fonts::mono (13.5f));
    g.drawText (juce::String (percent) + "%", r.withTrimmedLeft (24).withTrimmedRight (4), juce::Justification::centred, false);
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
    g.setFont (Fonts::marker (positions.size() > 3 ? 18.0f : 16.5f));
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
    ed.setInputRestrictions (9, juce::String::fromUTF8 ("0123456789.,-+\xe2\x88\x92\xe2\x80\x93"));      // the typographic minus too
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
    const auto text = editor->getText().replaceCharacter (',', '.').replaceCharacter (0x2212, '-').replaceCharacter (0x2013, '-').trim();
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
      semis (*p.apvts.getParameter ("pitch"), 0.0f, 0.0f),
      cents (*p.apvts.getParameter ("pitch"), 0.0f, 0.0f),
      formant (*p.apvts.getParameter ("formant"), 200.0f, 0.5f),
      mix (*p.apvts.getParameter ("mix"), 160.0f, 2.0f),
      modeSwitch (*p.apvts.getParameter ("mode"), { { "LIVE", 2.0f }, { "FAST", 0.0f }, { "HQ", 1.0f }, { "DRUM", 3.0f } }),
      keepSwitch (*p.apvts.getParameter ("keepvoice"), { { "OFF", 0.0f }, { "ON", 1.0f } }),
      sourceField ("Source frequency", "Any note you know, in Hz. It only feeds the sum: the sound changes with the destination. Drag, or double-click to type"),
      destField ("Destination frequency", "Where that note should land, in Hz: sets the shift for you. Drag, or double-click to type"),
      ratioField ("Ratio", "0.25 to 4. 0.5 = an octave down, 2 = an octave up. Drag, or double-click to type"),
      semisField ("Semitones value", "Double-click to type"),
      centsField ("Cents value", "Double-click to type"),
      formantField ("Formant value", "Double-click to type"),
      mixField ("Mix value", "Double-click to type")
{
    semis.setRole (Knob::fader);
    semis.onTouch = [this] (bool wheel) { screen.showHint (wheel); };
    cents.setRole (Knob::cents);
    interval.get = [this] { return juce::roundToInt (proc.getShift()); };
    interval.set = [this] (int st) { setParam ("pitch", st); };
    sourceField.get = [this] { return source(); };
    sourceField.set = [this] (double hz) { proc.apvts.state.setProperty ("sourceFreq", juce::jlimit (20.0, 20000.0, std::round (hz * 10) / 10), nullptr); };
    destField.get = [this] { return source() * proc.pitchRatio(); };
    destField.set = [this] (double hz) { setRatio (std::max (1.0, hz) / source()); };
    ratioField.get = [this] { return proc.pitchRatio(); };
    ratioField.set = [this] (double r) { setRatio (r); };
    for (auto* f : { &sourceField, &destField, &ratioField }) { f->multiply = true; f->perPixel = 0.004; }
    ratioField.decimals = 4;
    struct Link { ValueField& f; const char* id; double k; int d; };
    for (auto l : { Link { formantField, "formant", 0.05, 1 }, Link { mixField, "mix", 0.5, 0 } })
    {
        l.f.get = [this, id = l.id] { return param (id); };
        l.f.set = [this, id = l.id] (double v) { setParam (id, v); };
        l.f.perPixel = l.k;
        l.f.decimals = l.d;
    }
    semisField.get = [this] { return proc.getShift(); };
    semisField.set = [this] (double v) { setParam ("pitch", v); };
    semisField.perPixel = 0.01;
    semiDown.onClick = [this] { stepSemitone (-1); };
    semiUp.onClick = [this] { stepSemitone (1); };
    semisField.decimals = 2;
    centsField.get = [this] { return PitchPillProcessor::split (proc.getShift()).cents; };
    centsField.set = [this] (double v) { setParam ("pitch", PitchPillProcessor::split (proc.getShift()).semitones + juce::jlimit (-100.0, 100.0, v) / 100.0); };
    centsField.perPixel = 0;                         // dragging is the knob's job
    centsField.setMouseCursor (juce::MouseCursor::IBeamCursor);
    cents.setTooltip ("Turns the whole pitch a cent at a time and goes on into the next semitone. Shift: slower still. Double-click: no cents");
    semis.setTitle ("Semitones");
    cents.setTitle ("Cents");
    semis.setTooltip ("The whole pitch, -24 to +24. Drag to move it with the mouse. With Shift: a cent every four pixels. Click a printed number to go exactly there. Wheel, or the CENTS knob: a cent. Ctrl/Cmd + wheel: a semitone. Double-click: 0");
    formant.setTitle ("Formant");
    mix.setTitle ("Mix");
    modeSwitch.setTitle ("Mode");
    keepSwitch.setTitle ("Keep voice");
    formant.setTooltip ("Voice character: down = bigger, deeper; up = smaller, thinner. The note does not move");
    mix.setTooltip ("Balance between the original and the shifted sound");
    modeSwitch.setTooltip ("LIVE: 25 ms, to sing through it, KEEP VOICE included.  FAST: 60 ms, voice, bass and leads, smoothest KEEP VOICE.  HQ: 132 ms, chords and full mixes.  DRUM: 50 ms, beats and percussion");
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
    addAndMakeVisible (semiDown);
    addAndMakeVisible (semiUp);
    sizeKey.onClick = [this] { showSizes(); };
    addAndMakeVisible (sizeKey);
    setResizeLimits (820, 470, 820, 470);            // it grows by scale only: a host that rounds a pixel must not stretch it
    setSize (820, 470);
    followZoom();
    setOpaque (true);
    startTimerHz (60);
}

static juce::PropertiesFile::Options settingsFile()
{
    juce::PropertiesFile::Options o;
    o.applicationName = "PITCH PILL";
    o.folderName = "panconocilla";
    o.filenameSuffix = ".settings";
    o.osxLibrarySubFolder = "Application Support";
    return o;
}

// What the project says; if it says nothing, the last size picked in any project
int PitchPillEditor::zoomWanted() const
{
    const int z = proc.apvts.state.getProperty ("windowSize", 0);
    for (int k : kZooms) if (k == z) return z;
    static const int last = juce::PropertiesFile (settingsFile()).getIntValue ("windowSize", 100);
    for (int k : kZooms) if (k == last) return last;
    return 100;
}

bool PitchPillEditor::fits (int percent) const
{
    if (percent == 100 || ! isShowing()) return true;
    const auto now = getScreenBounds();
    const auto* d = juce::Desktop::getInstance().getDisplays().getDisplayForRect (now);
    return d == nullptr || (now.getWidth() * percent / zoom <= d->userArea.getWidth() && now.getHeight() * percent / zoom <= d->userArea.getHeight());
}

// Asked when the window opens and when a project is loaded with it open. One saved on a bigger screen opens
// at the largest size that fits on this one, and the project keeps what it had
void PitchPillEditor::followZoom()
{
    const int wanted = zoomWanted();
    if (wanted == zoomAsked) return;
    int z = wanted;
    for (int i = (int) std::size (kZooms); --i > 0;) if (z == kZooms[i] && ! fits (z)) z = kZooms[i - 1];
    if (isShowing()) zoomAsked = wanted;             // only then is it known which screen it is on
    if (z == zoom) { sizeKey.setPercent (zoom); return; }
    zoom = z;
    sizeKey.setPercent (zoom);
    setScaleFactor (fromHost);
}

void PitchPillEditor::pickZoom (int percent)
{
    proc.apvts.state.setProperty ("windowSize", percent, nullptr);
    juce::PropertiesFile file (settingsFile());
    file.setValue ("windowSize", percent);
    file.saveIfNeeded();
    zoomAsked = 0;
    followZoom();
}

void PitchPillEditor::showSizes()
{
    juce::PopupMenu m;
    for (int z : kZooms) m.addItem (z, juce::String (z) + "%" + (fits (z) ? "" : "  (too big for this screen)"), fits (z), z == zoom);
    juce::Component::SafePointer<PitchPillEditor> self (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (sizeKey), [self] (int r) { if (self != nullptr && r > 0) self->pickZoom (r); });
}

// A whole semitone or nothing: past the end there would be no way to keep the cents
void PitchPillEditor::stepSemitone (int dir)
{
    const int cents = juce::roundToInt (proc.getShift() * 100.0) + dir * 100;
    if (std::abs (cents) <= 2400) setParam ("pitch", cents / 100.0);
}
void PitchPillEditor::resized()
{
    screenArea = { 22, 54, 460, 289 };
    screen.setBounds (screenArea.reduced (12));
    sizeKey.setBounds (524, 13, 74, 24);
    // the fader takes the whole height
    semis.setBounds (490, 48, 160, 350);
    semisValue = { 520, 402, 100, 32 };
    semisLabel = { 505, 436, 130, 25 };
    formant.setBounds (690, 48, 96, 96);
    formantLabel = { 684, 145, 108, 23 };
    formantValue = { 702, 171, 72, 22 };
    keepSwitch.setBounds (688, 206, 100, 56);
    keepLabel = { 680, 265, 116, 23 };
    cents.setBounds (654, 304, 74, 74);
    centsLabel = { 653, 382, 76, 23 };
    centsValue = { 657, 408, 68, 20 };
    mix.setBounds (732, 304, 74, 74);
    mixLabel = { 739, 382, 60, 23 };
    mixValue = { 735, 408, 68, 20 };
    modeSwitch.setBounds (34, 354, 196, 66);
    modeLabel = { 94, 426, 76, 23 };
    noteStrip = { 244, 374, 228, 38 };
    // over the LCD text (3 screen pixels per LCD pixel, picture starts at 36, 69)
    interval.setBounds (44, 218, 246, 28);
    sourceField.setBounds (44, 252, 80, 28);
    destField.setBounds (143, 252, 84, 28);
    ratioField.setBounds (44, 285, 84, 28);
    semisField.setBounds (semisValue);
    semiDown.setBounds (487, 401, 31, 35);
    semiUp.setBounds (622, 401, 31, 35);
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

void PitchPillEditor::timerCallback()
{
    followZoom();
    const double shift = proc.getShift();
    const auto parts = PitchPillProcessor::split (shift);
    screen.setReadout (shift, parts.semitones, parts.cents, source());
    const float fo = proc.apvts.getRawParameterValue ("formant")->load();
    const auto s3 = (fo > 0.04f ? "+" : "") + juce::String (fo, 1);
    const auto s4 = juce::String (juce::roundToInt (proc.apvts.getRawParameterValue ("mix")->load())) + "%";
    const auto ct = (float) parts.cents;
    const auto s1 = (shift > 0 ? "+" : "") + juce::String (shift, 2);
    const auto s2 = (ct > 0 ? "+" : "") + juce::String (juce::roundToInt (ct));
    // repaint only what has changed
    auto update = [this] (juce::String& shownText, const juce::String& now, juce::Rectangle<int> where) { if (shownText != now) { shownText = now; repaint (where); } };
    update (semisText, s1, semisValue);
    semiDown.setAtLimit (shift - 1.0 < -24.0001);
    semiUp.setAtLimit (shift + 1.0 > 24.0001);
    update (centsText, s2, centsValue);
    update (formantText, s3, formantValue);
    update (mixText, s4, mixValue);
    const bool lit = std::abs (shift) > 0.0005 || std::abs (fo) > 0.04f;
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
    tape (g, noteStrip.toFloat(), notes[juce::jlimit (0, 3, shownMode)], 21.0f, 77);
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
