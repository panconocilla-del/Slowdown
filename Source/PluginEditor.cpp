#include "PluginEditor.h"
#include <cmath>

namespace
{
    const juce::Colour ledOn (0xffe8251a), amberHot (0xffffe296), amberGlow (0xffffa028);
    constexpr float pi = juce::MathConstants<float>::pi;

    // Panel and knob are 3D renders at 2x; they are drawn at half size so HiDPI screens stay sharp
    const juce::Image& caseImage()
    {
        static juce::Image img = juce::ImageCache::getFromMemory (BinaryData::case_png, BinaryData::case_pngSize);
        return img;
    }
    const juce::Image& knobStrip()
    {
        static juce::Image img = juce::ImageCache::getFromMemory (BinaryData::knob_strip_png, BinaryData::knob_strip_pngSize);
        return img;
    }
    juce::Font readoutFont (float h)
    {
        static auto tf = juce::Typeface::createSystemTypefaceFor (BinaryData::DejaVuSansMonoBold_ttf, BinaryData::DejaVuSansMonoBold_ttfSize);
        return juce::Font (juce::FontOptions (tf).withHeight (h));
    }

    // Where the knob sprite sits, in sprite fractions (from the render's camera)
    constexpr float kSpriteMid = 0.4987f, kSpriteCap = 0.4849f, kSpriteCapR = 0.316f, kSpriteSq = 0.9943f;
    constexpr int kSprite2x = 272, kFrames = 4;
    constexpr float kKnurlPeriod = 5.0f;   // degrees: 72 ridges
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

// Whole hundredths, or thousandths with Shift: what the display says is what sounds, and 1.00x is exactly 1
static float tidy (float v, bool fine) { const float k = fine ? 1000.0f : 100.0f; return std::round (v * k) / k; }

void SpeedKnob::set (float v, bool gesture)
{
    v = juce::jlimit (ReelXSpeedProcessor::kMin, ReelXSpeedProcessor::kMax, v);
    if (gesture) attach.setValueAsPartOfGesture (v);
    else attach.setValueAsCompleteGesture (v);
}

void SpeedKnob::mouseDown (const juce::MouseEvent& e)
{
    held = true;
    fine = e.mods.isShiftDown() || e.mods.isCtrlDown();
    dragStartY = e.position.y;
    dragStartValue = value;
    attach.beginGesture();
}

void SpeedKnob::mouseDrag (const juce::MouseEvent& e)
{
    if (! held) return;
    const bool shift = e.mods.isShiftDown() || e.mods.isCtrlDown();
    if (shift != fine)
    {   // pressed or let go on the way: carry on from here, without a jump
        fine = shift;
        dragStartY = e.position.y;
        dragStartValue = value;
        return;
    }
    if (e.position.y == dragStartY && value == dragStartValue) return;
    // 200 pixels for the whole turn
    const float n = param.convertTo0to1 (dragStartValue) + (dragStartY - e.position.y) / 200.0f * (fine ? 0.1f : 1.0f);
    set (tidy (param.convertFrom0to1 (juce::jlimit (0.0f, 1.0f, n)), fine), true);
}

void SpeedKnob::mouseUp (const juce::MouseEvent&)
{
    if (! held) return;
    held = false;
    attach.endGesture();
}
void SpeedKnob::mouseDoubleClick (const juce::MouseEvent& e) { mouseUp (e); set (1.0f, false); }

void SpeedKnob::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    const float dir = (w.deltaY > 0) ? 1.0f : (w.deltaY < 0 ? -1.0f : 0.0f);
    if (dir == 0 || held) return;
    const bool small = e.mods.isShiftDown();
    set (tidy (value + dir * (small ? 0.001f : 0.01f), small), false);
}

bool SpeedKnob::keyPressed (const juce::KeyPress& k)
{
    const bool small = k.getModifiers().isShiftDown();
    const float st = small ? 0.001f : 0.01f;
    if (k.isKeyCode (juce::KeyPress::upKey) || k.isKeyCode (juce::KeyPress::rightKey)) { set (tidy (value + st, small), false); return true; }
    if (k.isKeyCode (juce::KeyPress::downKey) || k.isKeyCode (juce::KeyPress::leftKey)) { set (tidy (value - st, small), false); return true; }
    if (k.isKeyCode (juce::KeyPress::homeKey)) { set (1.0f, false); return true; }
    return false;
}

void SpeedKnob::paint (juce::Graphics& g)
{
    // the scale is printed on the panel; the knob is the machined aluminium render
    const auto c = getLocalBounds().toFloat().getCentre();
    const float norm = param.convertTo0to1 (value);
    const float angDeg = -135.0f + 270.0f * norm;
    const auto& strip = knobStrip();
    const float S = (float) kSprite2x * 0.5f;                       // logical size
    const float wrapped = std::fmod (angDeg + 3600.0f, kKnurlPeriod);
    const int f = juce::jlimit (0, kFrames - 1, (int) (wrapped / (kKnurlPeriod / (float) kFrames)));
    const float x0 = c.x - S * 0.5f, y0 = c.y - S * kSpriteMid;
    g.drawImage (strip, x0, y0, S, S, f * kSprite2x, 0, kSprite2x, kSprite2x);

    // engraved pointer on the cap (follows the cap's slight ellipse)
    const float u = S * kSpriteCapR, cy = y0 + S * kSpriteCap, a = angDeg * pi / 180.0f;
    const juce::Point<float> p1 (c.x + 0.42f * u * std::sin (a), cy - 0.42f * u * kSpriteSq * std::cos (a));
    const juce::Point<float> p2 (c.x + 0.90f * u * std::sin (a), cy - 0.90f * u * kSpriteSq * std::cos (a));
    g.setColour (juce::Colour (0xff121214));
    g.drawLine ({ p1, p2 }, 3.5f);

    if (hasKeyboardFocus (false))
    {
        g.setColour (amberGlow.withAlpha (0.8f));
        g.drawEllipse (c.x - S * 0.42f, c.y - S * 0.42f, S * 0.84f, S * 0.84f, 2.0f);
    }
}

//============================== the number
SpeedValue::SpeedValue()
{
    setWantsKeyboardFocus (true);
    setMouseCursor (juce::MouseCursor::IBeamCursor);
}
bool SpeedValue::keyPressed (const juce::KeyPress& k)
{
    if (! k.isKeyCode (juce::KeyPress::returnKey)) return false;
    type();
    return true;
}
void SpeedValue::paint (juce::Graphics& g)
{
    if (hasKeyboardFocus (false)) { g.setColour (amberGlow.withAlpha (0.8f)); g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (1.0f), 4.0f, 2.0f); }
}
bool SpeedValue::read (const juce::String& typed, float& speed)
{
    const auto s = typed.trim().toLowerCase().replaceCharacter (',', '.');
    if (! s.containsAnyOf ("0123456789")) return false;
    const double n = s.getDoubleValue();
    const double v = s.contains ("st") ? std::pow (2.0, n / 12.0) : s.containsChar ('%') ? n / 100.0 : n;
    if (! std::isfinite (v) || v <= 0) return false;
    speed = (float) juce::jlimit ((double) ReelXSpeedProcessor::kMin, (double) ReelXSpeedProcessor::kMax, v);
    return true;
}
void SpeedValue::type()
{
    box = std::make_unique<juce::TextEditor>();
    box->setFont (readoutFont (28.0f));
    box->setJustification (juce::Justification::centred);
    box->setColour (juce::TextEditor::backgroundColourId, juce::Colour (0xff0a0806));
    box->setColour (juce::TextEditor::textColourId, amberHot);
    box->setColour (juce::TextEditor::outlineColourId, amberGlow);
    box->setColour (juce::TextEditor::focusedOutlineColourId, amberGlow);
    box->setColour (juce::CaretComponent::caretColourId, amberHot);
    box->setText (juce::String (get(), 3), false);
    box->setBounds (getLocalBounds());
    addAndMakeVisible (*box);
    box->selectAll();
    box->grabKeyboardFocus();
    // the box may not be destroyed from inside its own callback
    auto close = [safe = juce::Component::SafePointer<SpeedValue> (this)] (bool keep)
    {
        if (safe == nullptr || safe->box == nullptr) return;
        float v = 1.0f;
        const bool good = keep && read (safe->box->getText(), v);
        safe->box->onReturnKey = safe->box->onEscapeKey = safe->box->onFocusLost = nullptr;
        juce::MessageManager::callAsync ([safe] { if (safe != nullptr) safe->box.reset(); });
        safe->box->setVisible (false);
        if (good) safe->set (v);
    };
    box->onReturnKey = [close] { close (true); };
    box->onFocusLost = [close] { close (true); };
    box->onEscapeKey = [close] { close (false); };
}

//============================== LCD keys
LcdKey::LcdKey()
{
    setWantsKeyboardFocus (true);
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}
bool LcdKey::keyPressed (const juce::KeyPress& k)
{
    if (! k.isKeyCode (juce::KeyPress::spaceKey) && ! k.isKeyCode (juce::KeyPress::returnKey)) return false;
    if (onClick) onClick();
    return true;
}
void LcdKey::paint (juce::Graphics& g)
{
    const juce::Colour dark (0xff0f380f), light (0xff9bbc0f);
    const bool hot = isMouseOver() || hasKeyboardFocus (false);
    g.setColour (hot ? dark : light);
    g.fillRect (getLocalBounds());
    g.setColour (hot ? light : dark);
    g.drawRect (getLocalBounds(), 2);
    g.setFont (readoutFont (15.0f));
    g.drawText (text, getLocalBounds().reduced (6, 0), juce::Justification::centred);
}

//============================== presets
namespace
{
    struct Preset { const char* name; float speed; int sync; };
    const Preset kPresets[] = {
        { "NORMAL",    1.00f, 0 },
        { "DRAG",      0.92f, 3 },
        { "SCREWED",   0.80f, 3 },
        { "HALF TIME", 0.50f, 2 },
        { "STUMBLE",   0.70f, 1 },
        { "SPED UP",   1.20f, 0 },
        { "TURBO",     2.00f, 0 },
    };
    const char* const kSyncNames[] = { "OFF", "1/4", "1/2", "1 BAR", "2 BARS", "4 BARS" };
}

//============================== editor
ReelXSpeedEditor::ReelXSpeedEditor (ReelXSpeedProcessor& p)
    : AudioProcessorEditor (&p), proc (p), knob (*p.apvts.getParameter ("speed"))
{
    addAndMakeVisible (scene);
    addAndMakeVisible (knob);
    addAndMakeVisible (presetKey);
    addAndMakeVisible (syncKey);
    addAndMakeVisible (number);
    number.get = [this] { return knob.getValue(); };
    number.set = [this] (float v) { setParam ("speed", v); };
    number.setTitle ("Speed value");
    number.setTooltip ("Double-click to type a speed (0.873) or semitones (-3 st)");
    presetKey.setTitle ("Preset");
    syncKey.setTitle ("Sync");
    presetKey.setTooltip ("Ready-made settings");
    syncKey.setTooltip ("Below 1x: the tape jumps back onto the song at every beat or bar");
    presetKey.onClick = [this] { showPresets(); };
    syncKey.onClick = [this] { showSync(); };
    setSize (680, 320);
    setOpaque (true);
    startTimerHz (60);
}

void ReelXSpeedEditor::resized()
{
    auto b = getLocalBounds().reduced (22);
    b.removeFromTop (28);   // brand row
    auto right = b.removeFromRight (220);
    b.removeFromRight (20);
    screenArea = b.withSizeKeepingCentre (b.getWidth(), std::min (b.getHeight(), (int) (b.getWidth() * 64 / 120) + 24));
    scene.setBounds (screenArea.reduced (12));
    auto keys = scene.getBounds().reduced (12).removeFromBottom (24);
    presetKey.setBounds (keys.removeFromLeft (keys.getWidth() / 2 - 4));
    syncKey.setBounds (keys.withTrimmedLeft (8));
    valueArea = right.removeFromBottom (78);
    knobArea = right;
    knob.setBounds (knobArea);
    number.setBounds (474, 228, 148, 46);
}

void ReelXSpeedEditor::setParam (const char* id, float value)
{
    auto* p = proc.apvts.getParameter (id);
    p->beginChangeGesture();
    p->setValueNotifyingHost (p->convertTo0to1 (value));
    p->endChangeGesture();
}

void ReelXSpeedEditor::showPresets()
{
    juce::PopupMenu m;
    int id = 1;
    for (const auto& p : kPresets) m.addItem (id++, p.name);
    juce::Component::SafePointer<ReelXSpeedEditor> self (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (presetKey), [self] (int r)
    {
        if (self == nullptr || r < 1) return;
        const auto& p = kPresets[r - 1];
        self->setParam ("speed", p.speed);
        self->setParam ("sync", (float) p.sync);
    });
}

void ReelXSpeedEditor::showSync()
{
    juce::PopupMenu m;
    const int now = (int) proc.apvts.getRawParameterValue ("sync")->load();
    for (int i = 0; i < 6; ++i) m.addItem (i + 1, kSyncNames[i], true, i == now);
    juce::Component::SafePointer<ReelXSpeedEditor> self (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (syncKey), [self] (int r)
    {
        if (self != nullptr && r > 0) self->setParam ("sync", (float) (r - 1));
    });
}

void ReelXSpeedEditor::timerCallback()
{
    const int sync = juce::jlimit (0, 5, (int) proc.apvts.getRawParameterValue ("sync")->load());
    juce::String name ("PRESETS");
    for (const auto& p : kPresets)
        if (p.sync == sync && std::abs (p.speed - knob.getValue()) < 0.0005f) name = p.name;
    presetKey.setText (name);
    syncKey.setText (juce::String ("SYNC ") + kSyncNames[sync]);
    const float v = knob.getValue();
    scene.setSpeed (v);
    const bool whole = std::abs (v * 100.0f - std::round (v * 100.0f)) < 0.02f;
    const auto txt = juce::String (v, whole ? 2 : 3) + "x";
    if (txt != shown) { shown = txt; repaint (valueArea); }
    const bool behind = proc.lagSeconds.load() > 0.01f;
    if (behind != ledLit) { ledLit = behind; repaint (622, 8, 40, 40); }
}

void ReelXSpeedEditor::paint (juce::Graphics& g)
{
    // the case is a big render: shrink it once for this screen, then only copy it
    const float px = juce::jlimit (1.0f, 4.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
    if (! background.isValid() || std::abs (px - backgroundScale) > 0.001f)
    {
        backgroundScale = px;
        background = juce::Image (juce::Image::RGB, juce::roundToInt ((float) getWidth() * px), juce::roundToInt ((float) getHeight() * px), false);
        juce::Graphics bg (background);
        bg.fillAll (juce::Colour (0xff1c1e21));
        bg.drawImage (caseImage(), background.getBounds().toFloat());
    }
    g.setOpacity (1.0f);
    g.drawImageTransformed (background, juce::AffineTransform::scale (1.0f / px));

    // LED inside its chrome ring (lit while the tape lags behind real time)
    const bool behind = ledLit;
    const juce::Rectangle<float> led (636.0f, 22.0f, 12.0f, 12.0f);
    if (behind)
    {
        g.setColour (ledOn.withAlpha (0.25f)); g.fillEllipse (led.expanded (6));
        g.setColour (ledOn.withAlpha (0.35f)); g.fillEllipse (led.expanded (3));
    }
    g.setColour (behind ? ledOn : juce::Colour (0xff4e1511));
    g.fillEllipse (led.reduced (1.0f));
    g.setColour (juce::Colours::white.withAlpha (behind ? 0.65f : 0.18f));
    g.fillEllipse (led.getX() + 3.5f, led.getY() + 2.5f, 3.5f, 2.5f);

    // amber readout behind the dark glass, with a soft glow
    const juce::Rectangle<float> glass (474.0f, 228.0f, 148.0f, 46.0f);
    g.setColour (juce::Colour (0xaa080604));
    g.fillRoundedRectangle (glass, 4.0f);
    if (glowImg.isNull() || glowFor != shown)
    {
        glowFor = shown;
        const float sc = 2.0f;
        juce::Image img (juce::Image::ARGB, (int) (glass.getWidth() * sc) + 40, (int) (glass.getHeight() * sc) + 40, true);
        {
            juce::Graphics gi (img);
            gi.setFont (readoutFont (30.0f * sc * 1.18f));
            gi.setColour (amberGlow);
            gi.drawText (shown, img.getBounds(), juce::Justification::centred);
        }
        juce::ImageConvolutionKernel k (15);
        k.createGaussianBlur (5.0f);
        juce::Image blurred (juce::Image::ARGB, img.getWidth(), img.getHeight(), true);
        k.applyToImage (blurred, img, img.getBounds());
        glowImg = blurred;
    }
    const auto gb = glass.expanded (10.0f);
    g.setOpacity (0.9f);
    g.drawImage (glowImg, gb);
    g.setOpacity (1.0f);
    g.setFont (readoutFont (30.0f * 1.18f));
    g.setColour (amberHot);
    g.drawText (shown, glass, juce::Justification::centred);
}
