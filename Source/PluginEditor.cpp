#include "PluginEditor.h"
#include <cmath>

namespace
{
    const juce::Colour plateTop (0xffd6cfbb), plateBot (0xffb9b19b), plateEdge (0xff6f6956),
                       labelInk (0xff3c3a30), bezel (0xff2b2b24), valueBg (0xffc6bfa8), valueInk (0xff23221b),
                       ledOn (0xffe8251a);
    constexpr float kRange = ReelXSpeedProcessor::kMax - ReelXSpeedProcessor::kMin;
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
    const float R = size * 0.5f * 0.84f;   // leave room for the tick marks
    const float pi = juce::MathConstants<float>::pi;
    const float start = -0.75f * pi, sweep = 1.5f * pi;

    // ticks
    g.setColour (labelInk);
    for (int i = 0; i <= 20; ++i)
    {
        const float a = start + sweep * (float) i / 20.0f;
        const bool big = i % 10 == 0;
        const float r1 = R * (big ? 1.06f : 1.09f), r2 = R * 1.17f;
        g.drawLine (c.x + r1 * std::sin (a), c.y - r1 * std::cos (a), c.x + r2 * std::sin (a), c.y - r2 * std::cos (a), big ? 2.2f : 1.1f);
    }

    // outer ring + shadow
    g.setColour (juce::Colours::black.withAlpha (0.35f));
    g.fillEllipse (c.x - R, c.y - R + R * 0.08f, 2 * R, 2 * R);
    juce::ColourGradient ring (juce::Colour (0xff3d3a31), c.x, c.y - R * 0.3f, juce::Colour (0xff16150f), c.x, c.y + R, true);
    g.setGradientFill (ring);
    g.fillEllipse (c.x - R, c.y - R, 2 * R, 2 * R);

    // ribbed body (rotates)
    const float norm = (value - ReelXSpeedProcessor::kMin) / kRange;
    const float ang = start + norm * sweep;
    const float rb = R * 0.82f;
    g.setColour (juce::Colour (0xff2a2822));
    g.fillEllipse (c.x - rb, c.y - rb, 2 * rb, 2 * rb);
    g.setColour (juce::Colour (0xff46423a));
    for (int i = 0; i < 45; ++i)
    {
        const float a0 = ang + (float) i * 2 * pi / 45;
        juce::Path wedge;
        wedge.addPieSegment (c.x - rb, c.y - rb, 2 * rb, 2 * rb, a0, a0 + pi / 45, 0.0f);
        g.fillPath (wedge);
    }
    g.setColour (juce::Colour (0xff1a1914));
    g.drawEllipse (c.x - rb, c.y - rb, 2 * rb, 2 * rb, 2.5f);

    // cap
    const float rc = R * 0.6f;
    juce::ColourGradient cap (juce::Colour (0xff6c675a), c.x - rc * 0.3f, c.y - rc * 0.4f, juce::Colour (0xff2b2923), c.x + rc * 0.5f, c.y + rc * 0.8f, true);
    g.setGradientFill (cap);
    g.fillEllipse (c.x - rc, c.y - rc, 2 * rc, 2 * rc);

    // pointer
    juce::Path ptr;
    ptr.addRoundedRectangle (-3.0f, -rb * 0.98f, 6.0f, rb * 0.36f, 3.0f);
    g.setColour (juce::Colour (0xfff3ecd6));
    g.fillPath (ptr, juce::AffineTransform::rotation (ang).translated (c.x, c.y));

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
    const auto b = getLocalBounds().toFloat();
    g.fillAll (juce::Colour (0xff1b2216));
    juce::ColourGradient plate (plateTop, 0, 0, plateBot, 0, b.getHeight(), false);
    g.setGradientFill (plate);
    g.fillRoundedRectangle (b.reduced (2), 16.0f);
    g.setColour (plateEdge);
    g.drawRoundedRectangle (b.reduced (2), 16.0f, 2.0f);

    // brand row
    g.setColour (labelInk);
    g.setFont (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), 14.0f, juce::Font::bold));
    g.drawText ("REEL-X  SPEED", 26, 18, 300, 20, juce::Justification::centredLeft);
    g.drawText ("VARISPEED", getWidth() - 200, 18, 150, 20, juce::Justification::centredRight);
    const bool behind = proc.lagSeconds.load() > 0.01f;
    const juce::Rectangle<float> led ((float) getWidth() - 42, 22, 12, 12);
    g.setColour (behind ? ledOn : juce::Colour (0xff5a1410));
    g.fillEllipse (led);
    if (behind) { g.setColour (ledOn.withAlpha (0.35f)); g.fillEllipse (led.expanded (4)); }

    // LCD bezel
    g.setColour (bezel);
    g.fillRoundedRectangle (screenArea.toFloat(), 10.0f);

    // value window
    auto v = valueArea.withSizeKeepingCentre (150, 48).translated (0, -8).toFloat();
    g.setColour (valueBg);
    g.fillRoundedRectangle (v, 8.0f);
    g.setColour (valueInk);
    g.setFont (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), 34.0f, juce::Font::bold));
    g.drawText (shown, v, juce::Justification::centred);
    g.setColour (labelInk);
    g.setFont (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), 13.0f, juce::Font::bold));
    g.drawText ("SPEED", valueArea.withTrimmedTop (60), juce::Justification::centred);
}
