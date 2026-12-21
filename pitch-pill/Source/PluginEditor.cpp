#include "PluginEditor.h"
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
        g.setFont (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), size, juce::Font::bold));
        g.setColour (juce::Colours::white.withAlpha (0.25f));
        g.drawText (t, r.translated (0, 1), j);
        g.setColour (ink.withAlpha (0.88f));
        g.drawText (t, r, j);
        juce::Random rng (seed);
        g.setColour (ground.withAlpha (0.8f));
        for (int i = 0; i < r.getWidth() * r.getHeight() / 45; ++i)
        {
            const float s = 0.6f + rng.nextFloat() * 1.5f;
            g.fillEllipse ((float) r.getX() + rng.nextFloat() * (float) r.getWidth(), (float) r.getY() + rng.nextFloat() * (float) r.getHeight(), s, s * (0.5f + rng.nextFloat()));
        }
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
        g.setFont (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), size, juce::Font::bold));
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

void Knob::mouseDown (const juce::MouseEvent& e) { dragY = e.getScreenY(); dragStart = value; attach.beginGesture(); }
void Knob::mouseDrag (const juce::MouseEvent& e)
{
    const auto r = param.getNormalisableRange();
    const float k = (e.mods.isShiftDown() || e.mods.isCtrlDown()) ? 0.15f : 1.0f;
    set (dragStart + (float) (dragY - e.getScreenY()) / pixels * (r.end - r.start) * k, true);
}
void Knob::mouseUp (const juce::MouseEvent&) { attach.endGesture(); }
void Knob::mouseDoubleClick (const juce::MouseEvent&) { set (param.convertFrom0to1 (param.getDefaultValue()), false); }
void Knob::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w)
{
    const float dir = w.deltaY > 0 ? 1.0f : (w.deltaY < 0 ? -1.0f : 0.0f);
    set (value + dir * wheel, false);
}
bool Knob::keyPressed (const juce::KeyPress& k)
{
    if (k.isKeyCode (juce::KeyPress::upKey) || k.isKeyCode (juce::KeyPress::rightKey)) { set (value + wheel, false); return true; }
    if (k.isKeyCode (juce::KeyPress::downKey) || k.isKeyCode (juce::KeyPress::leftKey)) { set (value - wheel, false); return true; }
    if (k.isKeyCode (juce::KeyPress::homeKey)) { set (param.convertFrom0to1 (param.getDefaultValue()), false); return true; }
    return false;
}

void Knob::paint (juce::Graphics& g)
{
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

//============================== mode switch
ModeSwitch::ModeSwitch (juce::RangedAudioParameter& p)
    : attach (p, [this] (float v) { hq = v > 0.5f; repaint(); }, nullptr)
{
    setWantsKeyboardFocus (true);
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    attach.sendInitialUpdate();
    setTitle ("Mode");
}
void ModeSwitch::mouseDown (const juce::MouseEvent&) { attach.setValueAsCompleteGesture (hq ? 0.0f : 1.0f); }
bool ModeSwitch::keyPressed (const juce::KeyPress& k)
{
    if (k.isKeyCode (juce::KeyPress::spaceKey) || k.isKeyCode (juce::KeyPress::returnKey)) { attach.setValueAsCompleteGesture (hq ? 0.0f : 1.0f); return true; }
    return false;
}
void ModeSwitch::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat().reduced (2);
    auto slot = b.removeFromTop (b.getHeight() * 0.55f).reduced (4, 2);
    g.setColour (juce::Colours::white.withAlpha (0.35f));
    g.drawRoundedRectangle (slot.translated (0, 1.2f), 6.0f, 1.2f);
    g.setColour (bezel);
    g.fillRoundedRectangle (slot, 6.0f);
    auto thumb = slot.reduced (3).withWidth (slot.getWidth() * 0.5f - 3);
    if (hq) thumb.setX (slot.getCentreX());
    juce::ColourGradient tg (knobHi, thumb.getX(), thumb.getY(), knobLo, thumb.getX(), thumb.getBottom(), false);
    g.setGradientFill (tg);
    g.fillRoundedRectangle (thumb, 4.0f);
    g.setColour (juce::Colour (0xffb5ab9a));
    for (int i = -1; i <= 1; ++i) g.drawVerticalLine ((int) (thumb.getCentreX() + (float) i * 3), thumb.getY() + 4, thumb.getBottom() - 4);
    g.setFont (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), 12.0f, juce::Font::bold));
    g.setColour (ink.withAlpha (hq ? 0.45f : 1.0f));
    g.drawText ("FAST", b.withWidth (b.getWidth() * 0.5f), juce::Justification::centred);
    g.setColour (ink.withAlpha (hq ? 1.0f : 0.45f));
    g.drawText ("HQ", b.withTrimmedLeft (b.getWidth() * 0.5f), juce::Justification::centred);
    if (hasKeyboardFocus (false)) { g.setColour (ink); g.drawRoundedRectangle (slot.expanded (3), 8.0f, 2.0f); }
}

//============================== source frequency
SourceBox::SourceBox (juce::ValueTree& state) : tree (state)
{
    setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
    setTitle ("Source frequency");
}
double SourceBox::get() const { return (double) tree.getProperty ("sourceFreq", 440.0); }
void SourceBox::set (double hz) { tree.setProperty ("sourceFreq", juce::jlimit (20.0, 20000.0, std::round (hz * 10) / 10), nullptr); repaint(); }
void SourceBox::mouseDown (const juce::MouseEvent& e) { dragY = e.getScreenY(); start = get(); }
void SourceBox::mouseDrag (const juce::MouseEvent& e)
{
    const double k = e.mods.isShiftDown() ? 0.0008 : 0.008;
    set (start * std::exp ((double) (dragY - e.getScreenY()) * k));
}
void SourceBox::mouseDoubleClick (const juce::MouseEvent&) { set (440.0); }
void SourceBox::paint (juce::Graphics& g)
{
    const double v = get();
    valueWindow (g, getLocalBounds().toFloat().reduced (2), juce::String (v, v < 1000 ? 1 : 0), 18.0f);
}

//============================== editor
PitchPillEditor::PitchPillEditor (PitchPillProcessor& p)
    : AudioProcessorEditor (&p), proc (p),
      semis (*p.apvts.getParameter ("semitones"), 260.0f, 1.0f),
      cents (*p.apvts.getParameter ("cents"), 200.0f, 1.0f),
      modeSwitch (*p.apvts.getParameter ("mode")),
      source (p.apvts.state)
{
    semis.setTitle ("Semitones");
    cents.setTitle ("Cents");
    addAndMakeVisible (screen);
    addAndMakeVisible (semis);
    addAndMakeVisible (cents);
    addAndMakeVisible (modeSwitch);
    addAndMakeVisible (source);
    setSize (820, 380);
    startTimerHz (30);
}

void PitchPillEditor::resized()
{
    screenArea = { 22, 54, 460, 289 };
    screen.setBounds (screenArea.reduced (12));
    semis.setBounds (560, 46, 180, 180);
    semisLabel = { 560, 226, 180, 40 };
    cents.setBounds (506, 268, 92, 92);
    centsLabel = { 506, 352, 92, 20 };
    modeSwitch.setBounds (608, 280, 96, 56);
    modeLabel = { 608, 336, 96, 20 };
    source.setBounds (714, 286, 88, 40);
    srcLabel = { 704, 336, 108, 20 };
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

void PitchPillEditor::timerCallback()
{
    const double shift = proc.getShift();
    screen.setReadout (shift, source.get());
    const int st = (int) proc.apvts.getRawParameterValue ("semitones")->load();
    const int ct = (int) std::lround (proc.apvts.getRawParameterValue ("cents")->load());
    const auto s1 = (st > 0 ? "+" : "") + juce::String (st);
    const auto s2 = (ct > 0 ? "+" : "") + juce::String (ct);
    if (s1 != semisText || s2 != centsText) { semisText = s1; centsText = s2; repaint(); }
    else repaint (getLocalBounds().removeFromTop (46));
    source.repaint();
}

void PitchPillEditor::paint (juce::Graphics& g)
{
    g.fillAll (bg);
    if (plateImg.isValid()) g.drawImageAt (plateImg, 0, 0);
    const auto ground = pinkTop.interpolatedWith (faded, 0.3f);

    wornText (g, "PITCH PILL", { 28, 14, 160, 22 }, juce::Justification::centredLeft, 17.0f, ground, 3);
    wornText (g, "panconocilla  PITCH SHIFTER", { getWidth() - 330, 16, 270, 20 }, juce::Justification::centredRight, 12.0f, ground, 9);

    const bool on = std::abs (proc.getShift()) > 0.001;
    const juce::Rectangle<float> led ((float) getWidth() - 44, 20, 12, 12);
    g.setColour (juce::Colour (0xff8d877a)); g.fillEllipse (led.expanded (2.5f));
    g.setColour (on ? ledOn : juce::Colour (0xff4e1511)); g.fillEllipse (led);
    g.setColour (juce::Colours::white.withAlpha (on ? 0.6f : 0.2f)); g.fillEllipse (led.getX() + 3, led.getY() + 2, 4, 3);
    if (on) { g.setColour (ledOn.withAlpha (0.3f)); g.fillEllipse (led.expanded (5)); }

    // screen bezel
    const auto sa = screenArea.toFloat();
    g.setColour (juce::Colours::white.withAlpha (0.35f));
    g.drawRoundedRectangle (sa.translated (0, 1.5f), 10.0f, 1.5f);
    g.setColour (bezel);
    g.fillRoundedRectangle (sa, 10.0f);
    juce::ColourGradient bz (juce::Colour (0xff140f12), sa.getX(), sa.getY(), juce::Colour (0x00140f12), sa.getX(), sa.getY() + 18, false);
    g.setGradientFill (bz);
    g.fillRoundedRectangle (sa, 10.0f);

    // labels and readouts
    valueWindow (g, semisLabel.withSizeKeepingCentre (96, 32).translated (0, -6).toFloat(), semisText, 22.0f);
    wornText (g, "SEMITONES", semisLabel.withTrimmedTop (28), juce::Justification::centred, 12.0f, ground, 21);
    wornText (g, "CENTS " + centsText, centsLabel, juce::Justification::centred, 11.0f, ground, 27);
    wornText (g, "MODE", modeLabel, juce::Justification::centred, 11.0f, ground, 33);
    wornText (g, "SOURCE HZ", srcLabel, juce::Justification::centred, 11.0f, ground, 39);
}
