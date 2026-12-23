#include "PillScreen.h"
#include "Fonts.h"
#include <cmath>

// 80s reflective LCD: 4 shades from dark to background
static const juce::Colour kPal[4] = { juce::Colour (0xff16301a), juce::Colour (0xff376238),
                                      juce::Colour (0xff85b56a), juce::Colour (0xffb2d987) };

static constexpr int kCols = 6, kRows = 2;
static constexpr int kPocketW = 19, kPocketH = 11;
static constexpr float kHeadX = 117.0f;
static int pocketX (int col) { return 11 + col * 21; }
static int pocketY (int row) { return 9 + row * 17; }

PillScreen::PillScreen()
{
    setOpaque (true);
    lastMs = juce::Time::getMillisecondCounterHiRes();
    startTimerHz (60);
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

void PillScreen::ellipse (float cx, float cy, float rx, float ry, int c)
{
    for (int y = (int) std::floor (cy - ry); y <= (int) std::ceil (cy + ry); ++y)
    {
        const float d = ((float) y - cy) / ry;
        if (std::abs (d) > 1.0f) continue;
        const int half = (int) std::lround (rx * std::sqrt (1.0f - d * d));
        px (cx - (float) half, (float) y, half * 2 + 1, 1, c);
    }
}

// Eyes go from sleepy to wide open, then stars, then spinning spirals
void PillScreen::drawEye (int x, int y, float lookX, float lookY)
{
    const auto X = (float) x, Y = (float) y;
    if (joy > 0.86f)
    {
        ellipse (X, Y, 4, 4, 0);
        ellipse (X, Y, 3, 3, 3);
        for (int k = 0; k < 15; ++k)
        {
            const float a = (float) k * 0.75f + t * 11.0f, r = (float) k * 0.21f;
            px (X + r * std::cos (a), Y + r * std::sin (a), 1, 1, 0);
        }
        return;
    }
    if (joy > 0.62f)
    {
        const int big = std::fmod (t * 3.0f, 1.0f) < 0.5f ? 1 : 0;
        px (X, Y - 3 - (float) big, 1, 7 + 2 * big, 0);
        px (X - 3 - (float) big, Y, 7 + 2 * big, 1, 0);
        px (X - 1, Y - 1, 3, 3, 0);
        px (X - 2, Y + 2, 1, 1, 0); px (X + 2, Y + 2, 1, 1, 0); px (X - 2, Y - 2, 1, 1, 0); px (X + 2, Y - 2, 1, 1, 0);
        return;
    }
    if (blink > 0 && joy > 0.05f) { px (X - 2, Y, 5, 1, 0); return; }
    const float r = joy > 0.35f ? 4.0f : 3.0f;
    ellipse (X, Y, r, r, 0);
    ellipse (X, Y, r - 1, r - 1, 3);
    px (X + std::round (lookX), Y + std::round (lookY), 2, 2, 0);
    if (joy < 0.05f) { px (X - 3, Y - 3, 7, 3, 3); px (X - 3, Y, 7, 1, 0); }   // heavy eyelids
}

void PillScreen::drawHead()
{
    const float bob = std::round (std::abs (std::sin (t * (3.0f + 6.0f * joy))) * 2.4f * joy);
    const float cx = kHeadX + (joy > 0.86f ? std::round (std::sin (t * 38.0f)) : 0.0f), dy = -bob;

    // T-shirt, ears, then a round skull on much rounder cheeks
    ellipse (kHeadX, 93, 25, 11, 0);
    ellipse (kHeadX, 94, 24, 11, 1);
    for (float s : { -1.0f, 1.0f }) { ellipse (cx + s * 16, 63 + dy, 3, 4, 0); ellipse (cx + s * 16, 63 + dy, 2, 3, 2); }
    ellipse (cx, 61 + dy, 15, 12, 0);
    ellipse (cx, 71 + dy, 21, 12, 0);
    ellipse (cx, 71 + dy, 20, 11, 2);
    ellipse (cx, 61 + dy, 14, 11, 3);
    ellipse (cx - 1, 70 + dy, 18, 9.4f, 3);
    px (cx - 7, 81 + dy, 15, 1, 0);   // double chin
    px (cx - 9, 80 + dy, 2, 1, 0); px (cx + 8, 80 + dy, 2, 1, 0);

    // hair: a flat parting that ends up standing on end
    for (int i = -3; i <= 3; ++i)
    {
        const int len = 2 + (int) std::lround (joy * 4.0f * (0.7f + 0.3f * std::sin (t * 14.0f + (float) i)));
        px (cx + (float) i * 3, 51 + dy + (float) std::abs (i) * 0.7f - (float) len + 2, 2, len, 0);
    }

    // eyes follow the pill that is coming
    float lx = -0.5f, ly = 0;
    for (const auto& p : pills) if (p.wait <= 0) { lx = -1.6f + p.u * 1.2f; ly = -1.5f + p.u * 2.5f; }
    drawEye ((int) cx - 6, (int) (61 + dy), lx, ly);
    drawEye ((int) cx + 6, (int) (61 + dy), lx, ly);
    if (joy > 0.12f)
    {
        const float up = std::round (joy * 2.0f);
        px (cx - 8, 56 + dy - up, 5, 1, 0); px (cx + 4, 56 + dy - up, 5, 1, 0);
    }
    if (joy > 0.2f)   // rosy cheeks
        for (float s : { -1.0f, 1.0f })
            for (int k = 0; k < 3; ++k) px (cx + s * 14 - 2 + (float) k * 2, 68 + dy + (float) (k % 2), 1, 1, joy > 0.6f ? 0 : 1);

    // mouth
    const float my = 73 + dy;
    if (gape > 0.15f)
    {
        ellipse (cx, my, 5 + 2 * gape, 1 + 5 * gape, 0);
        if (gape > 0.6f) ellipse (cx, my + 4, 4, 1.6f, 2);
    }
    else if (chew > 0)
    {
        const float w = std::fmod (chew * 14.0f, 1.0f) < 0.5f ? 0.0f : 1.0f;
        px (cx - 4, my + w, 3, 1, 0); px (cx - 1, my + 1 - w, 3, 1, 0); px (cx + 2, my + w, 3, 1, 0);
    }
    else
    {
        const int half = 4 + (int) std::lround (joy * 7.0f);
        const float depth = joy * 7.5f;
        for (int x = -half; x <= half; ++x)
        {
            const float f = (float) x / (float) half, bottom = std::round (depth * (1 - f * f));
            const float top = my - std::round (joy * 2.5f);
            px (cx + (float) x, top, 1, (int) bottom + 1, 0);
            if (joy > 0.3f && bottom > 2 && std::abs (x) < half - 1) px (cx + (float) x, top + 1, 1, joy > 0.6f ? 2 : 1, 3);   // teeth
        }
        if (joy > 0.7f) ellipse (cx, my - std::round (joy * 2.5f) + depth - 1.2f, 4, 1.4f, 2);                                    // tongue
    }
}

void PillScreen::step (float dt)
{
    t += dt;
    noise.step (dt, H);
    hintLeft = std::max (0.0f, hintLeft - dt);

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

    // a half that just came out hops off the card and flies into his mouth
    if (halves > lastHalves)
    {
        float queue = 0;
        for (const auto& p : pills) queue = std::max (queue, p.wait);
        if (! pills.empty()) queue += 0.05f;
        for (int h = lastHalves; h < halves && h < 24; ++h, queue += 0.05f)
        {
            const int i = h / 2;
            pills.push_back ({ h, (float) (pocketX (i % kCols) + 2 + (h % 2) * 8), (float) (pocketY (i / kCols) + 2), queue, 0.0f, (h % 2) ? 2 : 1 });
        }
    }
    else if (halves < lastHalves)
        pills.erase (std::remove_if (pills.begin(), pills.end(), [halves] (const Pill& p) { return p.half >= halves; }), pills.end());
    lastHalves = halves;

    constexpr float flight = 0.38f;
    float nextIn = 1.0f;
    for (auto& p : pills)
    {
        if (p.wait > 0) { p.wait -= dt; nextIn = std::min (nextIn, p.wait + flight); continue; }
        p.u += dt / flight;
        nextIn = std::min (nextIn, (1.0f - p.u) * flight);
        if (p.u >= 1.0f)
        {
            chew = 0.22f;
            for (int k = 0; k < 3; ++k) sparks.push_back ({ kHeadX + (rng.nextFloat() - 0.5f) * 8, 73, (rng.nextFloat() - 0.5f) * 50, -20 - rng.nextFloat() * 25, 0.35f, 0 });
        }
    }
    pills.erase (std::remove_if (pills.begin(), pills.end(), [] (const Pill& p) { return p.u >= 1.0f; }), pills.end());
    eaten = halves - (int) pills.size();

    // mood: follows what he has eaten; the mouth opens just before a pill lands
    const float want = (float) std::max (0, eaten) / 24.0f;
    joy += (want - joy) * std::min (1.0f, dt * 7.0f);
    gape += ((nextIn < 0.24f ? 1.0f : 0.0f) - gape) * std::min (1.0f, dt * 28.0f);
    if (chew > 0) chew -= dt;
    if (blink > 0) blink -= dt; else if (rng.nextFloat() < dt * 0.35f) blink = 0.12f;
    if (joy > 0.35f && (sparkIn -= dt) <= 0)
    {
        sparkIn = 0.75f - joy * 0.6f;
        const bool right = rng.nextBool();
        sparks.push_back ({ kHeadX + (right ? 17.0f : -21.0f), 64.0f, (right ? 5.0f : -5.0f) * rng.nextFloat(), -16.0f - 10.0f * joy, 0.8f, joy > 0.7f && rng.nextBool() ? 2 : 1 });
    }

    drawHead();

    for (const auto& p : pills)
    {
        if (p.wait > 0) { px (p.x, p.y, 7, 7, 0); px (p.x + 1, p.y + 1, 5, 5, p.fill); continue; }
        const float u = p.u, x = p.x + (kHeadX - 3 - p.x) * u, y = p.y + (70.0f - p.y) * u * u - 9.0f * std::sin (juce::MathConstants<float>::pi * u) * (1 - u);
        const bool flat = std::fmod (u * 3.0f + (float) p.half * 0.3f, 1.0f) < 0.5f;   // tumbling
        px (x, y + (flat ? 1 : 0), 7, flat ? 5 : 7, 0);
        px (x + (flat ? 1 : 2), y + (flat ? 2 : 1), flat ? 5 : 3, flat ? 3 : 5, p.fill);
    }
    for (auto& s : sparks)
    {
        s.life -= dt; s.x += s.vx * dt; s.y += s.vy * dt;
        if (s.kind == 0) { s.vy += 190 * dt; px (s.x, s.y, 1, 1, 0); }
        else if (s.kind == 1) { px (s.x + 2, s.y, 1, 5, 0); px (s.x + 3, s.y, 1, 2, 0); px (s.x, s.y + 4, 2, 2, 0); }
        else { px (s.x + 1, s.y, 1, 3, 0); px (s.x, s.y + 1, 3, 1, 0); }
    }
    sparks.erase (std::remove_if (sparks.begin(), sparks.end(), [] (const Spark& s) { return s.life <= 0; }), sparks.end());

    // direction arrow on the card's corner
    const bool up = shift > 0.0001, down = shift < -0.0001;
    if (up || down)
    {
        const float ax = 86, ay = 53;
        for (int r = 0; r < 4; ++r)
            px (ax - (float) r, up ? ay + (float) r : ay + 3 - (float) r, 1 + 2 * r, 1, 0);
    }
    // divider
    px (3, 47, 88, 1, 1);
}

void PillScreen::timerCallback()
{
    const double now = juce::Time::getMillisecondCounterHiRes();
    step ((float) std::min (0.1, (now - lastMs) / 1000.0));
    lastMs = now;
    repaint();
}

void PillScreen::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds();
    const auto box = LcdPanel::areaFor (b, W, H);
    g.fillAll (kPal[3]);
    panel.drawPixels (g, box, pix.data(), W, H, kPal, noise);

    const auto area = box.toFloat();
    const float S = (float) LcdPanel::scaleFor (b, W, H);

    // readouts under the blister, in LCD segments' ink
    const double ratio = std::pow (2.0, shift / 12.0);
    const double dst = src * ratio;
    g.setColour (kPal[0]);
    g.setFont (Fonts::mono (S * 7.0f));
    g.drawText (intervalName (juce::roundToInt (shift)).toUpperCase(), area.getX() + S * 4, area.getY() + S * 50, area.getWidth() - S * 20, S * 9, juce::Justification::centredLeft);
    g.setFont (Fonts::mono (S * 5.6f));
    auto hz = [] (double v) { return juce::String (v, v < 1000 ? 1 : 0); };
    const float y2 = area.getY() + S * 62;
    g.drawText (hz (src), area.getX() + S * 4, y2, S * 25, S * 8, juce::Justification::centredLeft);
    g.drawText (">", area.getX() + S * 29, y2, S * 6, S * 8, juce::Justification::centred);
    g.drawText (hz (dst), area.getX() + S * 37, y2, S * 25, S * 8, juce::Justification::centredLeft);
    g.drawText ("HZ", area.getX() + S * 64, y2, S * 12, S * 8, juce::Justification::centredLeft);
    // ratio, semitones, cents. Two decimals say it all at the octaves; in between, four
    const float y3 = area.getY() + S * 73;
    const bool exact = std::abs (ratio * 100.0 - std::round (ratio * 100.0)) < 1.0e-6, whole = std::abs (cents - std::round (cents)) < 0.05;
    g.drawText (juce::String (ratio, exact ? 2 : 4) + "x", area.getX() + S * 4, y3, S * 28, S * 8, juce::Justification::centredLeft);
    g.drawText ((semis > 0 ? "+" : "") + juce::String (semis) + " ST", area.getX() + S * 35, y3, S * 24, S * 8, juce::Justification::centredLeft);
    g.drawText ((cents > 0.04 ? "+" : "") + (whole ? juce::String (juce::roundToInt (cents)) : juce::String (cents, 1)) + " CT", area.getX() + S * 60, y3, S * 30, S * 8, juce::Justification::centredLeft);
    // dotted underline: these can be changed
    for (auto r : { juce::Point<int> (4, 58), juce::Point<int> (4, 69), juce::Point<int> (37, 69), juce::Point<int> (4, 80) })
        for (int i = 0; i < (r.y == 58 ? 40 : 11); ++i)
            g.fillRect (area.getX() + ((float) r.x + (float) i * 2) * S, area.getY() + (float) (r.y + 1) * S, S, S * 0.6f);

    if (hintLeft > 0)
    {   // dark strip with light letters, over the foil's lower edge: no capsule and no number is under it
        const float a = std::min (1.0f, hintLeft / 0.4f);
        const juce::Rectangle<float> r (area.getX() + S * 3, area.getY() + S * 38, S * 138, S * 8);
        g.setColour (kPal[0].withAlpha (a));
        g.fillRect (r);
        g.setColour (kPal[3].withAlpha (a));
        g.setFont (Fonts::mono (S * 5.6f));
        g.drawText (juce::String::fromUTF8 (hintWheel ? "RUEDA = 1 CENT  \xc2\xb7  DOBLE CLIC = 0" : "1 CENT: SHIFT  \xc2\xb7  RUEDA  \xc2\xb7  CENTS"), r, juce::Justification::centred, false);
    }

    noise.paint (g, area, S, W, H, kPal[0], kPal[3]);

    panel.drawStatic (g, b, [&] (juce::Graphics& g)
    {
    // pixel gaps
    g.setColour (kPal[0].withAlpha (0.06f));
    for (int x = 1; x < W; ++x) g.fillRect (area.getX() + (float) x * S, area.getY(), 1.0f, area.getHeight());
    for (int y = 1; y < H; ++y) g.fillRect (area.getX(), area.getY() + (float) y * S, area.getWidth(), 1.0f);

    // damage: dead column, stuck pixels, a stain creeping from a corner, tired backlight
    g.setColour (kPal[1].withAlpha (0.5f));
    g.fillRect (area.getX() + 91 * S, area.getY(), S, area.getHeight());
    g.setColour (kPal[0]);
    for (auto p : { juce::Point<int> (20, 52), juce::Point<int> (86, 5), juce::Point<int> (88, 80) })
        g.fillRect (area.getX() + (float) p.x * S, area.getY() + (float) p.y * S, S, S);
    {
        const auto c = juce::Point<float> (area.getX() + area.getWidth() * 0.06f, area.getBottom() - area.getHeight() * 0.1f);
        const float rr = area.getHeight() * 0.36f;
        juce::ColourGradient rot (kPal[0].withAlpha (0.5f), c.x, c.y, kPal[0].withAlpha (0.0f), c.x + rr, c.y, true);
        g.setGradientFill (rot);
        g.fillEllipse (c.x - rr, c.y - rr * 0.8f, 2 * rr, 1.6f * rr);
        g.setColour (juce::Colour (0xffd2f5a0).withAlpha (0.16f));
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
    });
}
