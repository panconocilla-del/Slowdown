#include "PillScreen.h"
#include <cmath>

// 80s reflective LCD: 4 shades from dark to background
static const juce::Colour kPal[4] = { juce::Colour (0xff1f2a1c), juce::Colour (0xff4a5a3a),
                                      juce::Colour (0xff9aa77a), juce::Colour (0xffc5cf9f) };

static constexpr int kCols = 6, kRows = 2;
static constexpr int kPocketW = 19, kPocketH = 11;
static int pocketX (int col) { return 11 + col * 21; }
static int pocketY (int row) { return 9 + row * 17; }

PillScreen::PillScreen()
{
    setOpaque (true);
    lastMs = juce::Time::getMillisecondCounterHiRes();
    startTimerHz (40);
}

juce::String PillScreen::intervalName (int semis)
{
    static const char* names[] = { "Unison", "Minor 2nd", "Major 2nd", "Minor 3rd", "Major 3rd", "Fourth",
                                   "Tritone", "Fifth", "Minor 6th", "Major 6th", "Minor 7th", "Major 7th" };
    const int a = std::abs (semis);
    juce::String s;
    if (a == 0) return "Unison";
    if (a == 12) s = "Octave";
    else if (a == 24) s = "2 Octaves";
    else if (a > 12) s = juce::String ("Octave + ") + names[a - 12];
    else s = names[a];
    return (semis < 0 ? "- " : "+ ") + s;
}

void PillScreen::px (float xf, float yf, int w, int h, int c)
{
    const int x0 = (int) std::lround (xf), y0 = (int) std::lround (yf);
    for (int y = std::max (0, y0); y < std::min (H, y0 + h); ++y)
        for (int x = std::max (0, x0); x < std::min (W, x0 + w); ++x)
            pix[(size_t) (y * W + x)] = (uint8_t) c;
}

// One blister pocket. leftAmt/rightAmt: how much of each capsule half is still there (0..1)
void PillScreen::drawPocket (int x, int y, bool, float leftAmt, float rightAmt)
{
    // pocket bubble
    px ((float) x + 1, (float) y, kPocketW - 2, 1, 1);
    px ((float) x + 1, (float) y + kPocketH - 1, kPocketW - 2, 1, 1);
    px ((float) x, (float) y + 1, 1, kPocketH - 2, 1);
    px ((float) x + kPocketW - 1, (float) y + 1, 1, kPocketH - 2, 1);
    px ((float) x + 1, (float) y + 1, kPocketW - 2, kPocketH - 2, 3);
    px ((float) x + 2, (float) y + 1, 4, 1, 3);   // shine on the plastic

    const int cx = x + 2, cy = y + 2, hw = 7, ch = 7;   // capsule halves, 7x7 each
    auto half = [&] (int hx, bool left, float amt, int fill)
    {
        if (amt <= 0.02f)
        {
            // empty: torn foil at the bottom of the pocket
            for (int i = 0; i < hw; i += 2) px ((float) (hx + i), (float) (cy + ch - 1 - (i % 4 == 0 ? 0 : 1)), 1, 1, 0);
            return;
        }
        const int w = std::max (1, (int) std::lround (hw * amt));
        const int sx = left ? hx + hw - w : hx;   // a cracked half crumbles from its outer end
        px ((float) sx, (float) cy, w, ch, 0);
        px ((float) sx + 1, (float) cy + 1, std::max (0, w - 2 + (left ? 1 : 1)), ch - 2, fill);
        if (left && w >= hw) { px ((float) hx, (float) cy, 1, 1, 3); px ((float) hx, (float) (cy + ch - 1), 1, 1, 3); }
        if (! left && w >= hw) { px ((float) (hx + hw - 1), (float) cy, 1, 1, 3); px ((float) (hx + hw - 1), (float) (cy + ch - 1), 1, 1, 3); }
        if (amt < 0.999f) { px ((float) (left ? sx : sx + w - 1), (float) cy + 2, 1, 2, 3); }   // crack
        if (left && w >= 3) px ((float) sx + 2, (float) cy + 1, 2, 1, 3);                         // highlight
    };
    half (cx, true, leftAmt, 1);              // dark half
    half (cx + hw + 1, false, rightAmt, 2);   // light half
}

void PillScreen::step (float dt)
{
    t += dt;
    if (glitch > 0) glitch -= dt;
    else if (rng.nextFloat() < dt * 0.06f) { glitch = 0.08f + rng.nextFloat() * 0.1f; glitchY = rng.nextFloat(); }

    const double a = std::min (24.0, std::abs (shift));
    const int halves = (int) std::floor (a + 1e-6);
    const float partial = (float) (a - halves);

    pix.fill (3);

    // foil card with its stamped lines
    px (3, 3, W - 6, 41, 2);
    for (int x = 5; x < W - 5; x += 3) px ((float) x, 42, 1, 1, 1);
    px (3, 3, W - 6, 1, 1);
    px (3, 43, W - 6, 1, 1);
    px (3, 3, 1, 41, 1);
    px ((float) W - 4, 3, 1, 41, 1);

    // pockets: halves are taken in order, capsule by capsule, dark half first
    for (int i = 0; i < kCols * kRows; ++i)
    {
        const int h0 = i * 2, h1 = i * 2 + 1;
        auto amtFor = [&] (int h) -> float
        {
            if (h < halves) return 0.0f;
            if (h == halves) return 1.0f - partial;
            return 1.0f;
        };
        drawPocket (pocketX (i % kCols), pocketY (i / kCols), true, amtFor (h0), amtFor (h1));
    }

    // a half that just came out falls off the screen
    if (halves > lastHalves)
        for (int h = lastHalves; h < halves && h < 24; ++h)
        {
            const int i = h / 2;
            const float x = (float) (pocketX (i % kCols) + 2 + (h % 2) * 8), y = (float) (pocketY (i / kCols) + 2);
            bits.push_back ({ x, y, (rng.nextFloat() - 0.5f) * 30.0f, -25.0f - rng.nextFloat() * 15.0f, 1.2f, (h % 2) ? 2 : 1 });
        }
    lastHalves = halves;

    for (auto& b : bits)
    {
        b.life -= dt; b.vy += 120 * dt; b.x += b.vx * dt; b.y += b.vy * dt;
        if (b.life > 0) { px (b.x + 1, b.y, 5, 7, 0); px (b.x, b.y + 1, 7, 5, 0); px (b.x + 1, b.y + 1, 5, 5, b.dark); }
    }
    bits.erase (std::remove_if (bits.begin(), bits.end(), [] (const Bit& b) { return b.life <= 0 || b.y > H; }), bits.end());

    // direction arrow on the card's corner
    const bool up = shift > 0.0001, down = shift < -0.0001;
    if (up || down)
    {
        const float ax = (float) W - 10, ay = 48;
        for (int r = 0; r < 4; ++r)
            px (ax - (float) r, up ? ay + (float) r : ay + 3 - (float) r, 1 + 2 * r, 1, 0);
    }
    // divider
    px (3, 47, W - 6 - 16, 1, 1);
}

void PillScreen::timerCallback()
{
    const double now = juce::Time::getMillisecondCounterHiRes();
    step ((float) std::min (0.05, (now - lastMs) / 1000.0));
    lastMs = now;
    repaint();
}

void PillScreen::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds();
    const int scale = std::max (1, std::min (b.getWidth() / W, b.getHeight() / H));
    const int sw = W * scale, sh = H * scale;
    if (! scaled.isValid() || scaled.getWidth() != sw || scaled.getHeight() != sh)
        scaled = juce::Image (juce::Image::RGB, sw, sh, false);
    {
        juce::Image::BitmapData bd (scaled, juce::Image::BitmapData::writeOnly);
        for (int y = 0; y < sh; ++y)
            for (int x = 0; x < sw; ++x)
                bd.setPixelColour (x, y, kPal[pix[(size_t) ((y / scale) * W + (x / scale))]]);
    }
    g.fillAll (kPal[3]);
    const int ox = (b.getWidth() - sw) / 2, oy = (b.getHeight() - sh) / 2;
    g.drawImageAt (scaled, ox, oy);
    if (glitch > 0)
    {
        const int bandH = scale * (3 + (int) (glitchY * 5)), by = (int) (glitchY * (float) (sh - bandH));
        g.drawImage (scaled, ox + scale * 3, oy + by, sw, bandH, 0, by, sw, bandH);
    }

    const auto area = juce::Rectangle<float> ((float) ox, (float) oy, (float) sw, (float) sh);
    const float S = (float) scale;

    // readouts under the blister, in LCD segments' ink
    const int semis = (int) std::lround (shift >= 0 ? std::floor (shift + 1e-6) : -std::floor (-shift + 1e-6));
    const double ratio = std::pow (2.0, shift / 12.0);
    const double dst = src * ratio;
    const auto mono = juce::Font::getDefaultMonospacedFontName();
    g.setColour (kPal[0]);
    g.setFont (juce::FontOptions (mono, S * 7.0f, juce::Font::bold));
    g.drawText (intervalName (semis).toUpperCase(), area.getX() + S * 4, area.getY() + S * 50, area.getWidth() - S * 20, S * 9, juce::Justification::centredLeft);
    g.setFont (juce::FontOptions (mono, S * 5.6f, juce::Font::bold));
    juce::String line = "RATIO " + juce::String (ratio, 4) + "   "
                      + juce::String (src, src < 1000 ? 1 : 0) + " > " + juce::String (dst, dst < 1000 ? 1 : 0) + " HZ";
    g.drawText (line, area.getX() + S * 4, area.getY() + S * 62, area.getWidth() - S * 8, S * 8, juce::Justification::centredLeft);
    g.setColour (kPal[1]);
    g.drawText ("PITCH PILL  " + juce::String (shift >= 0 ? "+" : "") + juce::String (shift, 2) + " ST",
                area.getX() + S * 4, area.getY() + S * 73, area.getWidth() - S * 8, S * 8, juce::Justification::centredLeft);

    // pixel gaps
    g.setColour (kPal[0].withAlpha (0.06f));
    for (int x = 1; x < W; ++x) g.fillRect (area.getX() + (float) x * S, area.getY(), 1.0f, area.getHeight());
    for (int y = 1; y < H; ++y) g.fillRect (area.getX(), area.getY() + (float) y * S, area.getWidth(), 1.0f);

    // damage: dead column, stuck pixels, a stain creeping from a corner, tired backlight
    g.setColour (kPal[1].withAlpha (0.5f));
    g.fillRect (area.getX() + 113 * S, area.getY(), S, area.getHeight());
    g.setColour (kPal[0]);
    for (auto p : { juce::Point<int> (20, 52), juce::Point<int> (86, 5), juce::Point<int> (134, 80) })
        g.fillRect (area.getX() + (float) p.x * S, area.getY() + (float) p.y * S, S, S);
    {
        const auto c = juce::Point<float> (area.getX() + area.getWidth() * 0.06f, area.getBottom() - area.getHeight() * 0.1f);
        const float rr = area.getHeight() * 0.36f;
        juce::ColourGradient rot (kPal[0].withAlpha (0.5f), c.x, c.y, kPal[0].withAlpha (0.0f), c.x + rr, c.y, true);
        g.setGradientFill (rot);
        g.fillEllipse (c.x - rr, c.y - rr * 0.8f, 2 * rr, 1.6f * rr);
        g.setColour (juce::Colour (0xffe6f0b0).withAlpha (0.16f));
        g.drawEllipse (c.x - rr * 1.02f, c.y - rr * 0.84f, rr * 2.04f, rr * 1.68f, 1.5f);
    }
    juce::ColourGradient vig (kPal[0].withAlpha (0.0f), area.getCentreX(), area.getCentreY(), kPal[0].withAlpha (0.32f), area.getX(), area.getY(), true);
    g.setGradientFill (vig);
    g.fillRect (area);
    juce::Path glare;
    glare.startNewSubPath (area.getX() + area.getWidth() * 0.55f, area.getY());
    glare.lineTo (area.getX() + area.getWidth() * 0.85f, area.getY());
    glare.lineTo (area.getX() + area.getWidth() * 0.6f, area.getBottom());
    glare.lineTo (area.getX() + area.getWidth() * 0.3f, area.getBottom());
    glare.closeSubPath();
    g.setColour (juce::Colours::white.withAlpha (0.07f));
    g.fillPath (glare);
}
