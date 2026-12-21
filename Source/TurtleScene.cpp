#include "TurtleScene.h"
#include <cmath>

static const juce::Colour kPal[4] = { juce::Colour (0xff0f380f), juce::Colour (0xff306230),
                                      juce::Colour (0xff8bac0f), juce::Colour (0xff9bbc0f) };

static float fmodPos (float a, float m) { float r = std::fmod (a, m); return r < 0 ? r + m : r; }

TurtleScene::TurtleScene()
{
    setOpaque (true);
    lastMs = juce::Time::getMillisecondCounterHiRes();
    startTimerHz (40);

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
    const int x0 = (int) std::lround (xf), y0 = (int) std::lround (yf) + yOff;
    for (int y = std::max (0, y0); y < std::min (H, y0 + h); ++y)
        for (int x = std::max (0, x0); x < std::min (W, x0 + w); ++x)
            pix[(size_t) (y * W + x)] = (uint8_t) c;
}

// ---- turtle v2: real-looking shell (irregular scutes), round head with a big eye, sleep bubble, rocket fire
void TurtleScene::shell (int cx, int base)
{
    const float R = 13.5f, Hd = 12.0f;
    int top[27];
    for (int dx = -13; dx <= 13; ++dx)
    {
        const float q = ((float) dx + 0.5f) / R;
        top[dx + 13] = base - (int) std::lround (Hd * std::sqrt (std::max (0.0f, 1.0f - q * q)));
    }
    static const float C[7][2] = { { -6, -9 }, { 1, -10 }, { 8, -8 }, { -11, -4 }, { -4, -4.5f }, { 3, -4.5f }, { 10, -3.5f } };
    for (int dx = -13; dx <= 13; ++dx)
        for (int y = top[dx + 13]; y < base; ++y)
        {
            const float dy = (float) (y - base);
            float d1 = 1e9f, d2 = 1e9f; int k = 0;
            for (int i = 0; i < 7; ++i)
            {
                const float d = std::hypot (((float) dx - C[i][0]) * 0.9f, (dy - C[i][1]) * 1.25f);
                if (d < d1) { d2 = d1; d1 = d; k = i; } else if (d < d2) d2 = d;
            }
            int c;
            if (d2 - d1 < 1.5f) c = 0;
            else
            {
                const float rx = (float) dx - C[k][0], ry = dy - C[k][1];
                c = 2;
                if (ry < -1.0f && rx < 1.2f && d1 < 3.0f) c = 3;
                else if (ry > 1.2f || d2 - d1 < 2.3f) c = 1;
            }
            px ((float) (cx + dx), (float) y, 1, 1, c);
        }
    for (int dx = -13; dx <= 13; ++dx) px ((float) (cx + dx), (float) (top[dx + 13] - 1), 1, 1, 0);
    for (int dx = -13; dx <= 12; ++dx)
    {
        const int a = top[dx + 13], b = top[dx + 14];
        if (std::abs (a - b) > 1)
            for (int y = std::min (a, b); y < std::max (a, b); ++y) px ((float) (cx + (a > b ? dx : dx + 1)), (float) (y - 1), 1, 1, 0);
    }
    px ((float) (cx - 14), (float) (base - 3), 1, 3, 0); px ((float) (cx + 14), (float) (base - 3), 1, 3, 0);
    px ((float) (cx - 14), (float) base, 29, 1, 0); px ((float) (cx - 13), (float) (base + 1), 27, 1, 2);
    px ((float) (cx - 12), (float) (base + 1), 25, 1, 3);
    px ((float) (cx - 14), (float) (base + 1), 1, 1, 0); px ((float) (cx + 14), (float) (base + 1), 1, 1, 0);
    px ((float) (cx - 13), (float) (base + 2), 27, 1, 0);
}

void TurtleScene::blob (int x0, int y0, int w, int hgt, int fill)
{
    const float rx = (float) w / 2, ry = (float) hgt / 2, cx = (float) x0 + rx - 0.5f, cy = (float) y0 + ry - 0.5f;
    auto inside = [&] (int x, int y) { const float a = ((float) x - cx) / rx, b = ((float) y - cy) / ry; return a * a + b * b <= 1.0f; };
    for (int y = y0; y < y0 + hgt; ++y)
        for (int x = x0; x < x0 + w; ++x)
            if (inside (x, y))
            {
                const bool edge = ! inside (x - 1, y) || ! inside (x + 1, y) || ! inside (x, y - 1) || ! inside (x, y + 1);
                px ((float) x, (float) y, 1, 1, edge ? 0 : (y < y0 + 3 ? 2 : fill));
            }
}

void TurtleScene::headAwake (int hx, int hy, int m, bool blinking, bool isTurbo)
{
    px ((float) (hx - 4), (float) (hy + 4), 6, 4, 0); px ((float) (hx - 3), (float) (hy + 5), 5, 2, 1); px ((float) (hx - 3), (float) (hy + 5), 5, 1, 2);
    blob (hx, hy, 12, 9, 1);
    const int ex = hx + 6, ey = hy + 2;
    if (blinking || m == chill) { px ((float) ex, (float) (ey + 2), 3, 1, 0); if (m == chill) px ((float) (ex - 1), (float) (ey + 1), 1, 1, 0); }
    else { px ((float) (ex - 1), (float) (ey - 1), 4, 5, 0); px ((float) ex, (float) ey, 2, 3, 3); px ((float) (ex + 1), (float) (ey + 1), 1, 2, 0); }
    px ((float) (hx + 10), (float) (hy + 3), 1, 1, 0);
    if (m == chill) { px ((float) (hx + 6), (float) (hy + 6), 4, 1, 0); px ((float) (hx + 10), (float) (hy + 5), 1, 1, 0); }
    else px ((float) (hx + 7), (float) (hy + 6), 3, 1, 0);
    if (isTurbo)
    {
        px ((float) (hx + 2), (float) hy, 8, 1, 1); px ((float) (hx + 1), (float) (hy + 1), 1, 1, 1);
        px ((float) (hx - 1), (float) (hy + 1), 2, 1, 1); px ((float) (hx - 3), (float) (hy + 2), 2, 1, 1); px ((float) (hx - 4), (float) (hy + 3), 1, 1, 1);
    }
}

void TurtleScene::headAsleep (int hx, int base)
{
    px ((float) (hx - 3), (float) (base - 3), 5, 3, 0); px ((float) (hx - 2), (float) (base - 2), 4, 1, 1);
    blob (hx, base - 7, 12, 8, 1);
    px ((float) (hx + 5), (float) (base - 4), 1, 1, 0); px ((float) (hx + 6), (float) (base - 3), 2, 1, 0); px ((float) (hx + 8), (float) (base - 4), 1, 1, 0);
    px ((float) (hx + 10), (float) (base - 4), 1, 1, 0);
    const float k = fmodPos (t * 0.55f, 1.0f);
    if (k < 0.82f)
    {
        const int r = (int) std::lround (1 + k * 4);
        const int bx = hx + 13 + r, by = base - 4 - r;
        for (int a = 0; a < 28; ++a)
        {
            const float an = (float) a / 28 * juce::MathConstants<float>::twoPi;
            px ((float) std::lround ((float) bx + (float) r * std::cos (an)), (float) std::lround ((float) by + (float) r * std::sin (an)), 1, 1, 0);
        }
        if (r > 2) px ((float) (bx - 1), (float) (by - r + 1), 1, 1, 3);
    }
}

void TurtleScene::legs (int cx, int base, bool isTurbo, bool isSleep)
{
    if (isSleep)
    {
        for (int lx : { -11, 8 }) { px ((float) (cx + lx), GY - 2, 5, 2, 0); px ((float) (cx + lx + 1), GY - 2, 3, 1, 2); }
        return;
    }
    const int spots[4] = { -10, -5, 4, 9 };
    for (int i = 0; i < 4; ++i)
    {
        const float p = phase + ((i % 2) ? juce::MathConstants<float>::pi : 0.0f);
        const int sw = (int) std::lround (std::sin (p) * (isTurbo ? 2.5f : 1.5f));
        const int lift = std::max (0, (int) std::lround (std::cos (p) * (isTurbo ? 2.0f : 1.0f)));
        const int top = base + 2, hgt = GY - top - lift;
        const int x = cx + spots[i] + sw;
        px ((float) x, (float) top, 4, hgt, 0); px ((float) (x + 1), (float) top, 2, hgt - 1, 1); px ((float) (x + 1), (float) top, 1, hgt - 1, 2);
        px ((float) (x + 3), (float) (top + hgt - 1), 2, 1, 0);
    }
}

void TurtleScene::fire (int cx, int base, float power)
{
    const int x0 = cx - 15, y0 = base - 4;
    const int L = (int) std::lround (16 + power * 14 + std::sin (t * 37) * 3 + std::sin (t * 23) * 2);
    for (int i = 0; i < L; ++i)
    {
        const float f = (float) i / (float) L;
        const int w = std::max (0, (int) std::lround (7.5f * std::pow (1 - f, 0.55f) * (0.85f + 0.15f * std::sin (t * 29 + (float) i * 1.3f)) + std::sin (t * 41 + (float) i * 0.9f) * 1.1f));
        const int yc = y0 + (int) std::lround (std::sin (t * 19 + (float) i * 0.45f) * f * 2);
        for (int y = -w; y <= w; ++y)
        {
            const float e = (float) std::abs (y) / (float) std::max (1, w);
            const int c = (std::abs (y) >= w || f > 0.88f) ? 0 : (e < 0.28f && f < 0.55f ? 3 : (e < 0.55f && f < 0.72f ? 2 : 1));
            px ((float) (x0 - i), (float) (yc + y), 1, 1, c);
        }
    }
    for (int s = 0; s < 7; ++s)
    {
        const float ph = fmodPos (t * 3.1f + (float) s * 0.37f, 1.0f);
        const int sx = x0 - L + 3 - (int) std::lround (ph * 20), sy = y0 + (int) std::lround (std::sin ((float) s * 12.9f + t * 6) * 5 * ph);
        if (s % 3 == 0) { px ((float) sx, (float) sy, 2, 2, 0); px ((float) sx, (float) sy, 1, 1, 2); }
        else px ((float) sx, (float) sy, 1, 1, 0);
    }
}

void TurtleScene::glyph (int x, int y, int size)
{
    static const char* Z5[5] = { "11111", "...1.", "..1..", ".1...", "11111" };
    static const char* Z7[7] = { "1111111", ".....1.", "....1..", "...1...", "..1....", ".1.....", "1111111" };
    static const char* Z9[9] = { "111111111", ".......11", "......11.", ".....11..", "....11...", "...11....", "..11.....", ".11......", "111111111" };
    const char** rows = size == 5 ? Z5 : (size == 7 ? Z7 : Z9);
    for (int pass = 0; pass < 2; ++pass)
        for (int r = 0; r < size; ++r)
            for (int c = 0; c < size; ++c)
                if (rows[r][c] == '1')
                {
                    if (pass == 0) { px ((float) (x + c - 1), (float) (y + r), 1, 1, 3); px ((float) (x + c + 1), (float) (y + r), 1, 1, 3);
                                     px ((float) (x + c), (float) (y + r - 1), 1, 1, 3); px ((float) (x + c), (float) (y + r + 1), 1, 1, 3); }
                    else px ((float) (x + c), (float) (y + r), 1, 1, 0);
                }
}

int TurtleScene::drawTurtle (int cx, int m)
{
    const bool isSleep = m == sleep, isTurbo = m == turbo;
    int bob = 0;
    if (isSleep) bob = std::sin (t * 2.2f) > 0.7f ? 1 : 0;
    else if (m != chill) bob = (int) std::lround (std::abs (std::sin (phase)));
    const int base = isSleep ? GY - 3 + bob : GY - 7 - bob;
    if (isTurbo) fire (cx, base, 1.0f);
    legs (cx, base, isTurbo, isSleep);
    px ((float) (cx - 16), (float) (base - 1), 3, 2, 0); px ((float) (cx - 17), (float) base, 1, 1, 0); px ((float) (cx - 15), (float) (base - 1), 1, 1, 2);
    shell (cx, base);
    if (isSleep) { headX = cx + 13; headAsleep (headX, GY - 1); }
    else
    {
        const int lean = (m == run || isTurbo) ? 2 : 0;
        headX = cx + 14 + lean;
        headAwake (headX, base - 11 + (isTurbo ? -1 : 0) + (m == chill ? 2 : 0), m, blink > 0, isTurbo);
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
    // draw turtle with vertical shake by temporarily offsetting GY-based drawing
    yOff = shake;
    const int base = drawTurtle (cx, m);
    yOff = 0;

    // particles
    if ((m == run || m == turbo) && rng.nextFloat() < dt * (m == turbo ? 30.0f : 10.0f))
        parts.push_back ({ 0, (float) (cx - 9), (float) (GY - 2), -v * 0.6f - 10, -6, 0.5f });
    if (s > 1.2f && rng.nextFloat() < dt * (m == turbo ? 6.0f : 2.0f))
        parts.push_back ({ 1, (float) (headX + 2), (float) (base - 12), -25, -18, 0.7f });
    if (m == sleep)
    {
        zTimer -= dt;
        if (zTimer <= 0) { zTimer = 1.1f; parts.push_back ({ 2, (float) (headX + 11), (float) (GY - 16), 6, -9, 2.6f, 2.6f, rng.nextFloat() * 6 }); }
    }
    else zTimer = 0;
    if (m == chill && rng.nextFloat() < dt * 0.25f)
        parts.push_back ({ 3, (float) (headX + 12), (float) (base - 14), 3, -6, 1.6f });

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
            const float age = 1.0f - p.life / p.life0;
            glyph ((int) std::lround (p.x + std::sin (t * 2 + p.ph) * 1.5f), (int) std::lround (p.y), age < 0.33f ? 5 : (age < 0.66f ? 7 : 9));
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

    // uneven, aging backlight
    juce::ColourGradient vig (kPal[0].withAlpha (0.0f), area.getCentreX() - area.getWidth() * 0.1f, area.getCentreY(),
                              kPal[0].withAlpha (0.22f), area.getX(), area.getY(), true);
    g.setGradientFill (vig);
    g.fillRect (area);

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
