#include "PluginEditor.h"
#include <cmath>

namespace
{
    const juce::Colour plateTop (0xffd9d0b6), plateBot (0xffbcb092), yellowed (0xffc4ae72), plateEdge (0xff6f6650),
                       labelInk (0xff3c3a30), bezel (0xff2a2924), valueBg (0xffc2b998), valueInk (0xff23221b),
                       ledOn (0xffe8251a);
    constexpr float kRange = ReelXSpeedProcessor::kMax - ReelXSpeedProcessor::kMin;
    constexpr float pi = juce::MathConstants<float>::pi;

    // Smooth value noise in 0..1, used for yellowing blotches
    float blotch (float x, float y)
    {
        return 0.5f + 0.25f * std::sin (x * 0.013f + 1.3f) * std::cos (y * 0.021f - 0.4f)
                    + 0.15f * std::sin ((x + y) * 0.031f + 2.1f)
                    + 0.10f * std::cos (x * 0.057f - y * 0.043f);
    }

    // Text that looks printed long ago: rubbed off in spots
    void wornText (juce::Graphics& g, const juce::String& t, juce::Rectangle<int> r, juce::Justification j,
                   float size, juce::Colour ink, juce::Colour ground, int seed)
    {
        g.setFont (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), size, juce::Font::bold));
        g.setColour (juce::Colours::white.withAlpha (0.25f));
        g.drawText (t, r.translated (0, 1), j);
        g.setColour (ink.withAlpha (0.85f));
        g.drawText (t, r, j);
        juce::Random rng (seed);
        g.setColour (ground.withAlpha (0.8f));
        for (int i = 0; i < (int) (r.getWidth() * r.getHeight() / 40); ++i)
        {
            const float x = (float) r.getX() + rng.nextFloat() * (float) r.getWidth();
            const float y = (float) r.getY() + rng.nextFloat() * (float) r.getHeight();
            const float s = 0.6f + rng.nextFloat() * 1.6f;
            g.fillEllipse (x, y, s, s * (0.5f + rng.nextFloat()));
        }
    }

    void screw (juce::Graphics& g, juce::Point<float> c, float r, float angle)
    {
        g.setColour (juce::Colours::black.withAlpha (0.35f));
        g.fillEllipse (c.x - r - 1, c.y - r + 1, 2 * r + 2, 2 * r + 2);
        juce::ColourGradient m (juce::Colour (0xffb7b2a4), c.x - r * 0.5f, c.y - r * 0.6f, juce::Colour (0xff5d584c), c.x + r, c.y + r, true);
        g.setGradientFill (m);
        g.fillEllipse (c.x - r, c.y - r, 2 * r, 2 * r);
        g.setColour (juce::Colour (0xff7a4a22).withAlpha (0.45f));   // rust
        g.fillEllipse (c.x + r * 0.1f, c.y + r * 0.05f, r * 0.8f, r * 0.7f);
        g.setColour (juce::Colour (0xff2b2822));
        const float cs = std::cos (angle) * r * 0.75f, sn = std::sin (angle) * r * 0.75f;
        g.drawLine (c.x - cs, c.y - sn, c.x + cs, c.y + sn, 1.8f);
        g.drawLine (c.x + sn, c.y - cs, c.x - sn, c.y + cs, 1.8f);
    }
}

//============================== knob
SpeedKnob::SpeedKnob (juce::RangedAudioParameter& p)
    : param (p),
      attach (p, [this] (float v) { value = v; repaint(); }, nullptr)
{
    setWantsKeyboardFocus (true);
    setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
    attach.sendInitialUpdate();
    setTitle ("Speed");
}

void SpeedKnob::set (float v, bool gesture)
{
    v = juce::jlimit (ReelXSpeedProcessor::kMin, ReelXSpeedProcessor::kMax, v);
    if (gesture) attach.setValueAsPartOfGesture (v);
    else attach.setValueAsCompleteGesture (v);
}

void SpeedKnob::mouseDown (const juce::MouseEvent& e)
{
    dragStartY = e.getScreenY();
    dragStartValue = value;
    attach.beginGesture();
}

void SpeedKnob::mouseDrag (const juce::MouseEvent& e)
{
    const float k = e.mods.isShiftDown() || e.mods.isCtrlDown() ? 0.1f : 1.0f;
    set (dragStartValue + (float) (dragStartY - e.getScreenY()) / 130.0f * kRange * k, true);
}

void SpeedKnob::mouseUp (const juce::MouseEvent&) { attach.endGesture(); }
void SpeedKnob::mouseDoubleClick (const juce::MouseEvent&) { set (1.0f, false); }

void SpeedKnob::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    const float dir = (w.deltaY > 0) ? 1.0f : (w.deltaY < 0 ? -1.0f : 0.0f);
    set (value + dir * kRange * (e.mods.isShiftDown() ? 0.004f : 0.02f), false);
}

bool SpeedKnob::keyPressed (const juce::KeyPress& k)
{
    const float st = k.getModifiers().isShiftDown() ? 0.005f : 0.02f;
    if (k.isKeyCode (juce::KeyPress::upKey) || k.isKeyCode (juce::KeyPress::rightKey)) { set (value + st, false); return true; }
    if (k.isKeyCode (juce::KeyPress::downKey) || k.isKeyCode (juce::KeyPress::leftKey)) { set (value - st, false); return true; }
    if (k.isKeyCode (juce::KeyPress::homeKey)) { set (1.0f, false); return true; }
    return false;
}

void SpeedKnob::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    const float size = std::min (b.getWidth(), b.getHeight());
    const auto c = b.getCentre();
    const float R = size * 0.5f * 0.84f;
    const float start = -0.75f * pi, sweep = 1.5f * pi;

    // printed scale on the plate, partly rubbed off
    juce::Random wear (11);
    for (int i = 0; i <= 20; ++i)
    {
        const float a = start + sweep * (float) i / 20.0f;
        const bool big = i % 10 == 0;
        const float r1 = R * (big ? 1.06f : 1.09f), r2 = R * 1.17f;
        g.setColour (labelInk.withAlpha (0.45f + 0.5f * wear.nextFloat()));
        g.drawLine (c.x + r1 * std::sin (a), c.y - r1 * std::cos (a), c.x + r2 * std::sin (a), c.y - r2 * std::cos (a), big ? 2.2f : 1.1f);
    }

    // skirt: worn black bakelite
    g.setColour (juce::Colours::black.withAlpha (0.4f));
    g.fillEllipse (c.x - R + 1, c.y - R + R * 0.09f, 2 * R, 2 * R);
    juce::ColourGradient ring (juce::Colour (0xff403b31), c.x - R * 0.3f, c.y - R * 0.5f, juce::Colour (0xff14130e), c.x + R * 0.4f, c.y + R, true);
    g.setGradientFill (ring);
    g.fillEllipse (c.x - R, c.y - R, 2 * R, 2 * R);
    // scuffs on the skirt edge (do not rotate: light catches the same spots)
    juce::Random sc (5);
    for (int i = 0; i < 14; ++i)
    {
        const float a = sc.nextFloat() * 2 * pi, len = 0.08f + sc.nextFloat() * 0.25f;
        juce::Path arc;
        arc.addCentredArc (c.x, c.y, R * 0.97f, R * 0.97f, 0, a, a + len, true);
        g.setColour (juce::Colour (0xffb8ad90).withAlpha (0.12f + 0.15f * sc.nextFloat()));
        g.strokePath (arc, juce::PathStrokeType (1.0f + sc.nextFloat() * 1.5f));
    }

    // ribbed body (rotates), dust settled in the grooves
    const float norm = (value - ReelXSpeedProcessor::kMin) / kRange;
    const float ang = start + norm * sweep;
    const float rb = R * 0.82f;
    g.setColour (juce::Colour (0xff2a2620));
    g.fillEllipse (c.x - rb, c.y - rb, 2 * rb, 2 * rb);
    juce::Random dust (23);
    for (int i = 0; i < 45; ++i)
    {
        const float a0 = ang + (float) i * 2 * pi / 45;
        juce::Path wedge;
        wedge.addPieSegment (c.x - rb, c.y - rb, 2 * rb, 2 * rb, a0, a0 + pi / 45, 0.55f);
        g.setColour (juce::Colour (0xff4a453b).interpolatedWith (juce::Colour (0xff7d7259), dust.nextFloat() * 0.35f));
        g.fillPath (wedge);
        // grime in the groove next to the rib
        juce::Path groove;
        groove.addPieSegment (c.x - rb, c.y - rb, 2 * rb, 2 * rb, a0 + pi / 45, a0 + pi / 45 * 1.35f, 0.6f);
        g.setColour (juce::Colour (0xff8c7f62).withAlpha (0.15f + 0.3f * dust.nextFloat()));
        g.fillPath (groove);
    }
    g.setColour (juce::Colour (0xff17150f));
    g.drawEllipse (c.x - rb, c.y - rb, 2 * rb, 2 * rb, 2.5f);

    // cap with scratches that turn with the knob
    const float rc = R * 0.6f;
    juce::ColourGradient cap (juce::Colour (0xff6e6857), c.x - rc * 0.35f, c.y - rc * 0.45f, juce::Colour (0xff27241e), c.x + rc * 0.5f, c.y + rc * 0.8f, true);
    g.setGradientFill (cap);
    g.fillEllipse (c.x - rc, c.y - rc, 2 * rc, 2 * rc);
    {
        juce::Graphics::ScopedSaveState s (g);
        juce::Path clip;
        clip.addEllipse (c.x - rc, c.y - rc, 2 * rc, 2 * rc);
        g.reduceClipRegion (clip);
        const auto rot = juce::AffineTransform::rotation (ang).translated (c.x, c.y);
        juce::Random scr (31);
        for (int i = 0; i < 26; ++i)
        {
            float x1 = (scr.nextFloat() * 2 - 1) * rc, y1 = (scr.nextFloat() * 2 - 1) * rc;
            const float a = scr.nextFloat() * pi, l = rc * (0.08f + scr.nextFloat() * 0.45f);
            float x2 = x1 + std::cos (a) * l, y2 = y1 + std::sin (a) * l;
            rot.transformPoints (x1, y1, x2, y2);
            g.setColour ((i % 3 ? juce::Colour (0xffd8ceb2) : juce::Colours::black).withAlpha (0.10f + 0.16f * scr.nextFloat()));
            g.drawLine (x1, y1, x2, y2, 0.7f);
        }
        // greasy fingerprint sheen
        g.setColour (juce::Colours::white.withAlpha (0.05f));
        g.fillEllipse (c.x - rc * 0.7f, c.y - rc * 0.8f, rc * 1.0f, rc * 0.6f);
    }

    // pointer: white paint, chipped and rubbed
    {
        const auto rot = juce::AffineTransform::rotation (ang).translated (c.x, c.y);
        juce::Path ptr;
        ptr.addRoundedRectangle (-3.0f, -rb * 0.98f, 6.0f, rb * 0.36f, 3.0f);
        g.setColour (juce::Colour (0xffe9dfc2));
        g.fillPath (ptr, rot);
        juce::Random chip (47);
        for (int i = 0; i < 7; ++i)
        {
            juce::Path d;
            const float y = -rb * (0.66f + chip.nextFloat() * 0.3f), x = -3.0f + chip.nextFloat() * 5.0f;
            const float s = 1.0f + chip.nextFloat() * 1.8f;
            d.addEllipse (x, y, s, s * (0.6f + chip.nextFloat()));
            g.setColour (juce::Colour (0xff3b372e).withAlpha (0.7f));
            g.fillPath (d, rot);
        }
    }

    if (hasKeyboardFocus (false))
    {
        g.setColour (juce::Colour (0xff8bac0f));
        g.drawEllipse (c.x - R - 3, c.y - R - 3, 2 * R + 6, 2 * R + 6, 3.0f);
    }
}

//============================== editor
ReelXSpeedEditor::ReelXSpeedEditor (ReelXSpeedProcessor& p)
    : AudioProcessorEditor (&p), proc (p), knob (*p.apvts.getParameter ("speed"))
{
    addAndMakeVisible (scene);
    addAndMakeVisible (knob);
    setSize (680, 320);
    startTimerHz (30);
}

void ReelXSpeedEditor::resized()
{
    auto b = getLocalBounds().reduced (22);
    b.removeFromTop (28);   // brand row
    auto right = b.removeFromRight (220);
    b.removeFromRight (20);
    screenArea = b.withSizeKeepingCentre (b.getWidth(), std::min (b.getHeight(), (int) (b.getWidth() * 64 / 120) + 24));
    scene.setBounds (screenArea.reduced (12));
    valueArea = right.removeFromBottom (78);
    knobArea = right;
    knob.setBounds (knobArea);
    buildPlate();
}

// Sun-yellowed plastic: grain, uneven yellowing, scratches, chipped corners, screws, grimy bezel
void ReelXSpeedEditor::buildPlate()
{
    const int w = getWidth(), h = getHeight();
    if (w <= 0 || h <= 0) return;
    plateImg = juce::Image (juce::Image::ARGB, w, h, true);
    juce::Random rng (1979);
    {
        juce::Image::BitmapData bd (plateImg, juce::Image::BitmapData::writeOnly);
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x)
            {
                auto col = plateTop.interpolatedWith (plateBot, (float) y / (float) h);
                const float edge = std::min ({ (float) x, (float) y, (float) (w - x), (float) (h - y) });
                const float yel = juce::jlimit (0.0f, 1.0f, 0.55f * blotch ((float) x, (float) y) + 0.45f * std::exp (-edge / 40.0f) - 0.15f);
                col = col.interpolatedWith (yellowed, yel * 0.55f);
                const float grain = (rng.nextFloat() - 0.5f) * 0.06f;
                col = grain > 0 ? col.brighter (grain) : col.darker (-grain);
                bd.setPixelColour (x, y, col);
            }
    }

    juce::Graphics g (plateImg);
    // scratches and scuffs
    for (int i = 0; i < 110; ++i)
    {
        const float x = rng.nextFloat() * (float) w, y = rng.nextFloat() * (float) h;
        const float a = rng.nextFloat() * pi * (rng.nextFloat() < 0.6f ? 0.15f : 1.0f);
        const float l = 4 + rng.nextFloat() * (rng.nextFloat() < 0.2f ? 70.0f : 18.0f);
        const bool light = rng.nextFloat() < 0.6f;
        g.setColour ((light ? juce::Colours::white : juce::Colour (0xff4a4232)).withAlpha (0.08f + rng.nextFloat() * 0.18f));
        g.drawLine (x, y, x + std::cos (a) * l, y + std::sin (a) * l, 0.6f + rng.nextFloat() * 0.6f);
    }
    // grimy smudges
    for (int i = 0; i < 9; ++i)
    {
        const float x = rng.nextFloat() * (float) w, y = rng.nextFloat() * (float) h, r = 10 + rng.nextFloat() * 30;
        juce::ColourGradient sm (juce::Colour (0xff5a4c30).withAlpha (0.10f), x, y, juce::Colour (0x005a4c30), x + r, y, true);
        g.setGradientFill (sm);
        g.fillEllipse (x - r, y - r * 0.6f, 2 * r, 1.2f * r);
    }
    // molded seam line
    g.setColour (juce::Colours::black.withAlpha (0.10f));
    g.drawHorizontalLine (46, 14.0f, (float) w - 14);
    g.setColour (juce::Colours::white.withAlpha (0.22f));
    g.drawHorizontalLine (47, 14.0f, (float) w - 14);

    // grime around the screen bezel
    const auto sa = screenArea.toFloat();
    for (int i = 0; i < 3; ++i)
    {
        g.setColour (juce::Colour (0xff3e3526).withAlpha (0.10f - (float) i * 0.03f));
        g.drawRoundedRectangle (sa.expanded (2.0f + (float) i * 2), 12.0f, 2.0f);
    }

    // round the corners and bite a few chips out of the edge
    juce::Image shaped (juce::Image::ARGB, w, h, true);
    {
        juce::Graphics sg (shaped);
        juce::Path outline;
        outline.addRoundedRectangle (juce::Rectangle<float> (2, 2, (float) w - 4, (float) h - 4), 16.0f);
        {
            juce::Graphics::ScopedSaveState st (sg);
            sg.reduceClipRegion (outline);
            sg.drawImageAt (plateImg, 0, 0);
        }
        sg.setColour (plateEdge);
        sg.strokePath (outline, juce::PathStrokeType (2.0f));
        juce::Random ch (77);
        for (int i = 0; i < 7; ++i)
        {
            const bool top = ch.nextBool();
            const float x = 40 + ch.nextFloat() * ((float) w - 80), s = 2.0f + ch.nextFloat() * 2.5f;
            const float y = top ? 2.0f : (float) h - 2.0f;
            juce::Path bite;
            bite.addEllipse (x - s, y - s * 0.7f, s * 2, s * 1.4f);
            sg.setColour (juce::Colour (0xff1b2216));
            sg.fillPath (bite);
            sg.setColour (juce::Colour (0xffe8dfc6).withAlpha (0.5f));   // pale broken plastic edge
            juce::Path rim;
            rim.addCentredArc (x, y, s, s * 0.7f, 0, top ? pi * 0.5f : -pi * 0.5f, top ? pi * 1.5f : pi * 0.5f, true);
            sg.strokePath (rim, juce::PathStrokeType (1.0f));
        }
    }
    plateImg = shaped;

    juce::Graphics g2 (plateImg);
    screw (g2, { 14, 14 }, 6, 0.3f);
    screw (g2, { (float) w - 14, 14 }, 6, 1.1f);
    screw (g2, { 14, (float) h - 14 }, 6, 0.8f);
    screw (g2, { (float) w - 14, (float) h - 14 }, 6, 0.1f);
}

void ReelXSpeedEditor::timerCallback()
{
    const float v = knob.getValue();
    scene.setSpeed (v);
    const auto txt = juce::String (v, 2) + "x";
    if (txt != shown) { shown = txt; repaint (valueArea); }
    repaint (getLocalBounds().removeFromTop (50));   // LED
}

void ReelXSpeedEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff1b2216));
    if (plateImg.isValid()) g.drawImageAt (plateImg, 0, 0);

    // printed labels, worn
    const auto ground = plateTop.interpolatedWith (yellowed, 0.3f);
    wornText (g, "REEL-X  SPEED", { 30, 18, 300, 20 }, juce::Justification::centredLeft, 14.0f, labelInk, ground, 3);
    wornText (g, "VARISPEED", { getWidth() - 200, 18, 150, 20 }, juce::Justification::centredRight, 14.0f, labelInk, ground, 9);

    // LED in a little chrome ring
    const bool behind = proc.lagSeconds.load() > 0.01f;
    const juce::Rectangle<float> led ((float) getWidth() - 44, 22, 12, 12);
    g.setColour (juce::Colour (0xff8d877a));
    g.fillEllipse (led.expanded (2.5f));
    g.setColour (behind ? ledOn : juce::Colour (0xff4e1511));
    g.fillEllipse (led);
    g.setColour (juce::Colours::white.withAlpha (behind ? 0.6f : 0.2f));
    g.fillEllipse (led.getX() + 3, led.getY() + 2, 4, 3);
    if (behind) { g.setColour (ledOn.withAlpha (0.3f)); g.fillEllipse (led.expanded (5)); }

    // screen bezel: dark plastic, recessed
    const auto sa = screenArea.toFloat();
    g.setColour (juce::Colours::white.withAlpha (0.35f));
    g.drawRoundedRectangle (sa.translated (0, 1.5f), 10.0f, 1.5f);
    g.setColour (bezel);
    g.fillRoundedRectangle (sa, 10.0f);
    juce::ColourGradient bz (juce::Colour (0xff15140f), sa.getX(), sa.getY(), juce::Colour (0x0015140f), sa.getX(), sa.getY() + 18, false);
    g.setGradientFill (bz);
    g.fillRoundedRectangle (sa, 10.0f);
    juce::Random bs (19);
    for (int i = 0; i < 40; ++i)
    {
        const float x = sa.getX() + bs.nextFloat() * sa.getWidth(), y = sa.getY() + bs.nextFloat() * sa.getHeight();
        g.setColour (juce::Colour (0xff8a826c).withAlpha (0.12f + bs.nextFloat() * 0.12f));
        g.drawLine (x, y, x + 2 + bs.nextFloat() * 8, y + (bs.nextFloat() - 0.5f) * 3, 0.6f);
    }

    // value window: old yellowed readout, scratched
    auto v = valueArea.withSizeKeepingCentre (150, 48).translated (0, -8).toFloat();
    g.setColour (juce::Colours::white.withAlpha (0.35f));
    g.drawRoundedRectangle (v.translated (0, 1.5f), 8.0f, 1.2f);
    g.setColour (valueBg);
    g.fillRoundedRectangle (v, 8.0f);
    juce::ColourGradient vg (juce::Colour (0x40000000), v.getX(), v.getY(), juce::Colour (0x00000000), v.getX(), v.getY() + 12, false);
    g.setGradientFill (vg);
    g.fillRoundedRectangle (v, 8.0f);
    g.setColour (valueInk.withAlpha (0.12f));   // faint ghost of unlit segments
    g.setFont (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), 34.0f, juce::Font::bold));
    g.drawText ("8.88x", v, juce::Justification::centred);
    g.setColour (valueInk);
    g.drawText (shown, v, juce::Justification::centred);
    juce::Random vs (61);
    for (int i = 0; i < 14; ++i)
    {
        const float x = v.getX() + vs.nextFloat() * v.getWidth(), y = v.getY() + vs.nextFloat() * v.getHeight();
        g.setColour (juce::Colours::white.withAlpha (0.12f + vs.nextFloat() * 0.15f));
        g.drawLine (x, y, x + 4 + vs.nextFloat() * 18, y + (vs.nextFloat() - 0.5f) * 4, 0.6f);
    }

    wornText (g, "SPEED", valueArea.withTrimmedTop (60), juce::Justification::centred, 13.0f, labelInk, ground, 27);
}
