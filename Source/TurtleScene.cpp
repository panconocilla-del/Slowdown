#include "TurtleScene.h"
#include <cmath>
#include <functional>

static const juce::Colour kPal[4] = { juce::Colour (0xff0f380f), juce::Colour (0xff306230),
                                      juce::Colour (0xff8bac0f), juce::Colour (0xff9bbc0f) };

static float fmodPos (float a, float m) { float r = std::fmod (a, m); return r < 0 ? r + m : r; }

TurtleScene::TurtleScene()
{
    setOpaque (true);
    lastMs = juce::Time::getMillisecondCounterHiRes();
    startTimerHz (40);

    // A crack from the lower-left corner, with a couple of branches
    juce::Random r (404);
    std::function<void (juce::Point<float>, float, int)> branch = [&] (juce::Point<float> p, float a, int depth)
    {
        crack.startNewSubPath (p);
        const int n = 4 + r.nextInt (3);
        for (int i = 0; i < n; ++i)
        {
            a += (r.nextFloat() - 0.5f) * 0.9f;
            p += { std::cos (a) * (0.018f + r.nextFloat() * 0.03f), std::sin (a) * (0.03f + r.nextFloat() * 0.04f) };
            crack.lineTo (p);
            if (depth < 2 && r.nextFloat() < 0.22f)
            {
                branch (p, a + (r.nextBool() ? 0.8f : -0.8f), depth + 1);
                crack.startNewSubPath (p);
            }
        }
    };
    branch ({ 0.06f, 1.02f }, -1.1f, 0);
    branch ({ 0.06f, 1.02f }, -0.35f, 1);
}

TurtleScene::Mood TurtleScene::moodOf (float s)
{
    if (s < 0.62f) return sleep;
    if (s < 0.85f) return chill;
    if (s < 1.08f) return walk;
    if (s < 1.30f) return run;
    return turbo;
}

void TurtleScene::px (float xf, float yf, int w, int h, int c)
{
    const int x0 = (int) std::lround (xf), y0 = (int) std::lround (yf);
    for (int y = std::max (0, y0); y < std::min (H, y0 + h); ++y)
        for (int x = std::max (0, x0); x < std::min (W, x0 + w); ++x)
            pix[(size_t) (y * W + x)] = (uint8_t) c;
}

int TurtleScene::drawTurtle (int cx, int m)
{
    const bool isSleep = m == sleep, isTurbo = m == turbo;
    int bob = 0;
    if (isSleep) bob = std::sin (t * 2.2f) > 0.6f ? 1 : 0;
    else if (m != chill) bob = (int) std::lround (std::abs (std::sin (phase)));
    const int base = isSleep ? GY - 2 : GY - 5 - bob;

    // legs
    if (isSleep)
    {
        for (int lx : { -9, 7 }) { px ((float) (cx + lx), GY - 2, 4, 2, 0); px ((float) (cx + lx + 1), GY - 2, 2, 1, 2); }
    }
    else
    {
        const int lxs[4] = { -8, -4, 3, 7 };
        for (int i = 0; i < 4; ++i)
        {
            const float p = phase + ((i % 2) ? juce::MathConstants<float>::pi : 0.0f);
            const int sw = (int) std::lround (std::sin (p) * (isTurbo ? 2.5f : 1.5f));
            const int lift = std::max (0, (int) std::lround (std::cos (p) * (isTurbo ? 2.0f : 1.0f)));
            const int top = base + 1, hgt = GY - top - lift;
            px ((float) (cx + lxs[i] + sw), (float) top, 3, hgt, 0);
            px ((float) (cx + lxs[i] + sw + 1), (float) top, 1, hgt - 1, 2);
        }
    }
    // tail
    px ((float) (cx - 13), (float) (base - 1), 2, 2, 0);
    px ((float) (cx - 14), (float) base, 1, 1, 0);

    // shell
    for (int dx = -10; dx <= 10; ++dx)
    {
        const float q = (float) dx / 10.7f;
        const int h = (int) std::lround (9.0f * std::sqrt (std::max (0.0f, 1.0f - q * q)));
        const int top = base - h;
        px ((float) (cx + dx), (float) top, 1, 1, 0);
        for (int y = top + 1; y < base; ++y)
        {
            const bool line = (((dx + 11) % 6 == 0) && y > top + 1) || (base - y) == 4;
            const bool hi = dx >= -6 && dx <= -3 && y <= top + 3 && y > top + 1;
            px ((float) (cx + dx), (float) y, 1, 1, line ? 0 : (hi ? 3 : 1));
        }
    }
    // rim
    px ((float) (cx - 11), (float) base, 23, 1, 0);
    px ((float) (cx - 10), (float) (base + 1), 21, 1, 2);
    px ((float) (cx - 11), (float) (base + 1), 1, 1, 0);
    px ((float) (cx + 11), (float) (base + 1), 1, 1, 0);

    // head
    if (isSleep)
    {
        px ((float) (cx + 11), GY - 4, 6, 4, 0);
        px ((float) (cx + 12), GY - 3, 4, 2, 2);
        px ((float) (cx + 14), GY - 3, 2, 1, 0);   // closed eye
    }
    else
    {
        const int hy = base - 5 - (isTurbo ? 1 : 0);
        const int hx = cx + 12 + ((m == run || isTurbo) ? 1 : 0);
        px ((float) (cx + 10), (float) (base - 3), 4, 4, 0);
        px ((float) (cx + 11), (float) (base - 2), 3, 3, 2);
        px ((float) hx, (float) hy, 7, 5, 0);
        px ((float) (hx + 1), (float) (hy + 1), 5, 3, 2);
        if (m == chill || blink > 0) px ((float) (hx + 3), (float) (hy + 2), 2, 1, 0);
        else { px ((float) (hx + 3), (float) (hy + 1), 2, 2, 3); px ((float) (hx + 4), (float) (hy + 1 + (isTurbo ? 0 : 1)), 1, 1, 0); }
        if (m == chill) px ((float) (hx + 5), (float) (hy + 3), 1, 1, 0);   // smile
        if (isTurbo)
        {
            px ((float) (hx + 1), (float) (hy - 1), 5, 1, 1);   // headband
            px ((float) (hx - 1), (float) hy, 2, 1, 1);
            px ((float) (hx - 2), (float) (hy + 1), 1, 1, 1);
        }
    }
    return base;
}

void TurtleScene::step (float dt)
{
    t += dt;
    const float s = speed;
    const auto m = moodOf (s);
    mood = m;
    const float v = (m == sleep) ? 0.0f : 20.0f * s * s * s * (m == turbo ? 1.4f : 1.0f);
    scroll += v * dt;
    phase += dt * ((m == sleep) ? 0.0f : 5.0f * s * s * (m == turbo ? 1.6f : 1.0f));
    if (glitch > 0) glitch -= dt;
    else if (rng.nextFloat() < dt * 0.07f) { glitch = 0.08f + rng.nextFloat() * 0.12f; glitchY = rng.nextFloat(); }
    if (blink > 0) blink -= dt;
    else if (rng.nextFloat() < dt * 0.35f) blink = 0.12f;

    pix.fill (3);   // sky

    // clouds
    const float clouds[3][2] = { { 14, 10 }, { 60, 17 }, { 100, 7 } };
    for (auto& c : clouds)
    {
        const float x = fmodPos (c[0] - scroll * 0.2f, (float) W + 30) - 20;
        px (x, c[1], 14, 3, 2);
        px (x + 3, c[1] - 2, 7, 2, 2);
    }
    // hills
    for (int x = 0; x < W; ++x)
    {
        const float wx = (float) x + scroll * 0.45f;
        const int h = (int) std::lround (7 + 4 * std::sin (wx * 0.05f) + 3 * std::sin (wx * 0.13f));
        px ((float) x, (float) (GY - h), 1, h, 2);
    }
    // speed lines
    if (s > 1.05f)
    {
        const int n = (int) std::lround ((s - 1.05f) * 26);
        for (int i = 0; i < n; ++i)
        {
            const float y = (float) (6 + (i * 37) % 38), len = 6 + (s - 1) * 30;
            const float x = (float) W - fmodPos (scroll * 2.2f + (float) i * 53, (float) W + len);
            px (x, y, (int) len, 1, (i % 3) ? 2 : 1);
        }
    }
    // ground
    px (0, GY, W, 1, 0);
    px (0, GY + 1, W, H - GY - 1, 1);
    for (int i = 0; i < 12; ++i)
    {
        const float x = fmodPos ((float) (i * 29) - scroll, (float) W);
        px (x, (float) (GY + 3 + (i * 5) % 9), 2, 1, 0);
        px (x + 9, (float) (GY + 7 + (i * 3) % 6), 1, 1, 2);
    }

    // turtle (+ flames)
    int cx = 50;
    if (m == run) cx = 54;
    if (m == turbo) cx = 62 + (int) std::lround (std::sin (t * 40));
    const int shake = (m == turbo) ? (int) std::lround (std::sin (t * 55)) : 0;
    if (m == turbo)
    {
        const int fl = 9 + (int) std::lround (rng.nextFloat() * 5 + (s - 1.3f) * 25);
        for (int i = 0; i < fl; ++i)
        {
            const int w = std::max (1, 6 - i / 3);
            const float fx = (float) (cx - 15 - i);
            px (fx, (float) (GY - 6 + shake) + std::round (std::sin (t * 30 + (float) i)) - (float) (w >> 1), 1, w + 1, (i < 4) ? 0 : ((i % 2) ? 1 : 0));
            if (w > 2) px (fx, (float) (GY - 6 + shake - (w >> 2)), 1, std::max (1, w >> 1), 2);
        }
    }
    // draw turtle with vertical shake by temporarily offsetting GY-based drawing
    const int base = drawTurtle (cx, m) + shake;

    // particles
    if ((m == run || m == turbo) && rng.nextFloat() < dt * (m == turbo ? 30.0f : 10.0f))
        parts.push_back ({ 0, (float) (cx - 9), (float) (GY - 2), -v * 0.6f - 10, -6, 0.5f });
    if (s > 1.2f && rng.nextFloat() < dt * (m == turbo ? 6.0f : 2.0f))
        parts.push_back ({ 1, (float) (cx + 15), (float) (base - 8), -25, -18, 0.7f });
    if (m == sleep && rng.nextFloat() < dt * 0.9f)
        parts.push_back ({ 2, (float) (cx + 15), (float) (GY - 10), 4, -7, 2.2f });
    if (m == chill && rng.nextFloat() < dt * 0.25f)
        parts.push_back ({ 3, (float) (cx + 17), (float) (base - 10), 3, -6, 1.6f });

    static const int Z[7][2] = { { 0, 0 }, { 1, 0 }, { 2, 0 }, { 1, 1 }, { 0, 2 }, { 1, 2 }, { 2, 2 } };
    for (auto& p : parts)
    {
        p.life -= dt;
        p.x += p.vx * dt;
        p.y += p.vy * dt;
        if (p.kind == 1) p.vy += 60 * dt;
        if (p.life <= 0) continue;
        if (p.kind == 0) { const int r = p.life > 0.25f ? 2 : 1; px (p.x, p.y - (float) r, r * 2, r, 2); }
        else if (p.kind == 1) { px (p.x, p.y, 1, 2, 0); px (p.x, p.y - 1, 1, 1, 2); }
        else if (p.kind == 2)
        {
            const int sz = p.life < 1.2f ? 2 : 1;
            for (auto& z : Z) px (p.x + (float) (z[0] * sz), p.y + (float) (z[1] * sz), sz, sz, 0);
        }
        else { px (p.x, p.y, 1, 4, 0); px (p.x - 2, p.y + 3, 2, 2, 0); px (p.x + 1, p.y, 2, 1, 0); }
    }
    parts.erase (std::remove_if (parts.begin(), parts.end(), [] (const Part& p) { return p.life <= 0; }), parts.end());
    if (parts.size() > 200) parts.erase (parts.begin(), parts.begin() + (long) (parts.size() - 200));
}

void TurtleScene::timerCallback()
{
    const double now = juce::Time::getMillisecondCounterHiRes();
    const float dt = (float) std::min (0.05, (now - lastMs) / 1000.0);
    lastMs = now;
    step (dt);
    repaint();
}

void TurtleScene::paint (juce::Graphics& g)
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

    // signal glitch: a band of the picture jumps sideways for a moment
    if (glitch > 0)
    {
        const int bandH = scale * (3 + (int) (glitchY * 5)), by = (int) (glitchY * (float) (sh - bandH));
        g.drawImage (scaled, ox + scale * 3, oy + by, sw, bandH, 0, by, sw, bandH);
    }

    static const char* labels[] = { "ZZZ...", "CHILL", "WALK", "RUN!", "TURBO!!" };
    g.setColour (kPal[0]);
    g.setFont (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), (float) scale * 5.0f, juce::Font::bold));
    g.drawText (labels[(int) mood], ox + scale * 3, oy + scale * 2, sw / 2, scale * 7, juce::Justification::topLeft);

    const auto area = juce::Rectangle<float> ((float) ox, (float) oy, (float) sw, (float) sh);
    const float S = (float) scale;

    // the gaps between LCD pixels
    g.setColour (kPal[0].withAlpha (0.07f));
    for (int x = 1; x < W; ++x) g.fillRect (area.getX() + (float) x * S, area.getY(), 1.0f, area.getHeight());
    for (int y = 1; y < H; ++y) g.fillRect (area.getX(), area.getY() + (float) y * S, area.getWidth(), 1.0f);

    // dead column, a stuck-bright half row, stuck pixels
    g.setColour (kPal[1].withAlpha (0.55f));
    g.fillRect (area.getX() + 87 * S, area.getY(), S, area.getHeight());
    g.setColour (kPal[3].withAlpha (0.6f));
    g.fillRect (area.getX(), area.getY() + 23 * S, 38 * S, S);
    g.setColour (kPal[0]);
    for (auto p : { juce::Point<int> (12, 41), juce::Point<int> (101, 12), juce::Point<int> (66, 58), juce::Point<int> (31, 8) })
        g.fillRect (area.getX() + (float) p.x * S, area.getY() + (float) p.y * S, S, S);

    // LCD rot spreading from the top-right corner
    {
        const auto c = juce::Point<float> (area.getRight() - area.getWidth() * 0.06f, area.getY() + area.getHeight() * 0.08f);
        const float rads[3] = { 0.34f, 0.24f, 0.16f };
        const float offs[3][2] = { { 0, 0 }, { -0.10f, 0.05f }, { 0.02f, 0.18f } };
        for (int i = 0; i < 3; ++i)
        {
            const float rr = area.getHeight() * rads[i];
            const auto cc = c + juce::Point<float> (offs[i][0] * area.getWidth(), offs[i][1] * area.getHeight());
            juce::ColourGradient rot (kPal[0].withAlpha (0.55f), cc.x, cc.y, kPal[0].withAlpha (0.0f), cc.x + rr, cc.y, true);
            g.setGradientFill (rot);
            g.fillEllipse (cc.x - rr, cc.y - rr * 0.8f, 2 * rr, 1.6f * rr);
        }
        g.setColour (juce::Colour (0xffd8f07a).withAlpha (0.18f));   // the pale rim of the stain
        g.drawEllipse (c.x - area.getHeight() * 0.36f, c.y - area.getHeight() * 0.3f, area.getHeight() * 0.72f, area.getHeight() * 0.62f, 1.5f);
    }

    // uneven, aging backlight
    juce::ColourGradient vig (kPal[0].withAlpha (0.0f), area.getCentreX() - area.getWidth() * 0.1f, area.getCentreY(),
                              kPal[0].withAlpha (0.38f), area.getX(), area.getY(), true);
    g.setGradientFill (vig);
    g.fillRect (area);

    // cracked glass
    const auto tf = juce::AffineTransform::scale (area.getWidth(), area.getHeight()).translated (area.getX(), area.getY());
    g.setColour (juce::Colours::black.withAlpha (0.45f));
    g.strokePath (crack, juce::PathStrokeType (2.2f), tf.translated (1.0f, 1.0f));
    g.setColour (juce::Colours::white.withAlpha (0.65f));
    g.strokePath (crack, juce::PathStrokeType (1.0f), tf);
    g.setColour (juce::Colours::white.withAlpha (0.25f));   // impact chip
    g.fillEllipse (area.getX() + area.getWidth() * 0.04f, area.getBottom() - 10, 10, 10);

    // glare on the glass
    juce::Path glare;
    glare.startNewSubPath (area.getX(), area.getY());
    glare.lineTo (area.getX() + area.getWidth() * 0.45f, area.getY());
    glare.lineTo (area.getX() + area.getWidth() * 0.15f, area.getBottom());
    glare.lineTo (area.getX(), area.getBottom());
    glare.closeSubPath();
    g.setColour (juce::Colours::white.withAlpha (0.06f));
    g.fillPath (glare);
}
