#include "TurtleScene.h"
#include <cmath>

// The four greens of the screen, and four more for the fire: from its glowing heart to its dark edge
static const juce::Colour kPal[TurtleScene::kColours] = { juce::Colour (0xff0f380f), juce::Colour (0xff306230), juce::Colour (0xff8bac0f), juce::Colour (0xff9bbc0f),
                                                          juce::Colour (0xff64891c), juce::Colour (0xff3f6f25), juce::Colour (0xff234f24), juce::Colour (0xff0f380f) };
static const char* const kWords[] = { "SLOW", "WALK", "RUN!", "FAST!!", "TURBO!!!" };

static float fmodPos (float a, float m) { const float r = std::fmod (a, m); return r < 0 ? r + m : r; }
static float ramp (float from, float to, float x) { const float u = juce::jlimit (0.0f, 1.0f, (x - from) / (to - from)); return u * u * (3 - 2 * u); }
static float mix (float a, float b, float k) { return a + (b - a) * k; }
static float toward (float dt, float seconds) { return 1.0f - std::exp (-dt / seconds); }
static int whole (float v) { return (int) std::lround (v); }
static uint32_t hash (int64_t n) { auto h = (uint32_t) n * 2654435761u; h ^= h >> 15; h *= 2246822519u; return h ^ (h >> 13); }

TurtleScene::TurtleScene()
{
    setOpaque (true);
    makeShell();
    step (0.016f);                      // there is a picture from the very first moment
    lastMs = juce::Time::getMillisecondCounterHiRes();
    startTimerHz (60);
}

// Ground speed in LCD pixels per second: a heavy step at 0.50x, a walk at 1x, eight times that at 2x
float TurtleScene::groundSpeed (float s)
{
    const float over = std::max (0.0f, s - 1.0f);
    return 22.0f * std::pow (s, 1.7f) + 105.0f * over * std::sqrt (over);
}

void TurtleScene::px (int x0, int y0, int w, int h, int c)
{
    for (int y = std::max (0, y0); y < std::min (H, y0 + h); ++y)
        for (int x = std::max (0, x0); x < std::min (W, x0 + w); ++x)
            pix[(size_t) (y * W + x)] = (uint8_t) c;
}

void TurtleScene::disc (float cx, float cy, float r, int c)
{
    for (int y = (int) std::floor (cy - r); y <= (int) std::ceil (cy + r); ++y)
        for (int x = (int) std::floor (cx - r); x <= (int) std::ceil (cx + r); ++x)
        {
            const float dx = (float) x - cx, dy = (float) y - cy;
            if (dx * dx + dy * dy <= r * r) px (x, y, 1, 1, c);
        }
}

void TurtleScene::step (float dt)
{
    dt = std::min (dt, 0.05f);
    t += dt;
    shown += (speed - shown) * toward (dt, 0.13f);        // quick to answer, never a jump
    const float s = shown, v = groundSpeed (s), wanted = ramp (1.38f, 2.0f, s);
    power += (wanted - power) * toward (dt, wanted > power ? 0.16f : 0.50f);   // fire takes, and dies down slowly
    scroll += (double) (v * dt);
    noise.step (dt, H);
    if ((nextBlink -= dt) <= 0) { blink = 0.12f; nextBlink = 1.6f + rng.nextFloat() * 3.4f; }
    blink = std::max (0.0f, blink - dt);

    static constexpr float limits[] = { 0.88f, 1.05f, 1.36f, 1.70f };
    while (word < 4 && s > limits[word] + 0.02f) ++word;
    while (word > 0 && s < limits[word - 1] - 0.02f) --word;

    pix.fill (3);
    landscape (s, v);
    moveBits (dt, v);
    turtle (s, v, dt);
}

//------------------------------ the world goes by, each layer at its own pace
void TurtleScene::landscape (float s, float v)
{
    const auto away = [this] (double pace, double wrap) { return (float) std::fmod (scroll * pace, wrap); };

    // clouds, far away
    for (int i = 0; i < 4; ++i)
    {
        const int x = whole (fmodPos ((float) i * 41.0f + 9.0f - away (0.06, 164.0), 164.0f)) - 24, y = 9 + (i * 7) % 13, w = 11 + (i * 5) % 7;
        px (x, y, w, 2, 2); px (x + 3, y - 1, w - 6, 1, 2); px (x + 5, y - 2, w - 10, 1, 2);
    }
    // two rows of hills
    const float far = away (0.14, 1256.637), close = away (0.38, 1256.637);
    for (int x = 0; x < W; ++x)
    {
        const float a = (float) x + far, b = (float) x + close;
        const int h1 = whole (13 + 4 * std::sin (a * 0.045f) + 2 * std::sin (a * 0.11f)), h2 = whole (6 + 3 * std::sin (b * 0.06f) + 2 * std::sin (b * 0.145f));
        for (int y = GY - h1; y < GY - h2; ++y) if (((x + y) & 1) == 0) px (x, y, 1, 1, 2);
        px (x, GY - h2, 1, h2, 2);
    }
    // lines of wind, longer and more of them the faster it goes
    const float wind = ramp (1.12f, 1.9f, s);
    for (int i = 0; i < 11; ++i)
    {
        const float mine = juce::jlimit (0.0f, 1.0f, wind * 11.0f - (float) i);
        if (mine <= 0) continue;
        const float pace = 1.5f + (float) ((i * 5) % 7) * 0.17f, len = (5 + 24 * wind) * mine;
        const float x = 150.0f - fmodPos ((float) (std::fmod (scroll * pace, 190.0)) + (float) i * 53.0f, 190.0f);
        px (whole (x), 11 + (i * 17) % 35, whole (len), 1, i % 3 == 0 ? 1 : 2);
    }
    // ground: what stands on it, stones, tracks. At speed it smears
    const int smear = whole (juce::jlimit (0.0f, 7.0f, (v - 50.0f) / 18.0f));
    px (0, GY, W, 1, 0);
    px (0, GY + 1, W, H - GY - 1, 1);
    const auto first = (int64_t) std::floor (scroll / 19.0);
    for (int64_t n = first; n < first + 9; ++n)
    {
        const auto h = hash (n);
        const int x = (int) std::floor ((double) n * 19.0 - scroll) + (int) (h % 11);
        const int kind = (int) (h >> 8) % 5;
        if (kind == 0) { px (x, GY - 5, 2 + smear / 2, 5, 1); px (x - 2, GY - 4, 1, 2, 1); px (x - 2, GY - 2, 3, 1, 1); px (x + 3 + smear / 2, GY - 5, 1, 2, 1); px (x + 2, GY - 3, 2 + smear / 2, 1, 1); }      // cactus
        else if (kind < 3) { px (x, GY - 2, 1 + smear, 2, 1); px (x + 2, GY - 3, 1 + smear, 3, 1); px (x + 4, GY - 1, 1 + smear, 1, 1); }                                                                          // grass
        px (x + 5, GY + 2 + (int) (h >> 12) % 3, 3 + smear, 1, 0);
        px (x + 13, GY + 3 + (int) (h >> 16) % 3, 2 + smear, 1, 2);
    }
}

//------------------------------ particles
void TurtleScene::moveBits (float dt, float v)
{
    for (auto& f : flames)
        if (f.life > 0) { f.life -= dt; f.x += f.vx * dt; f.y += (f.vy + 9.0f * std::sin (t * 11.0f + f.spin)) * dt; f.vx *= 1.0f - 1.1f * dt; f.vy -= 14.0f * dt; }
    for (auto& f : sparks)
        if (f.life > 0) { f.life -= dt; f.x += f.vx * dt; f.y += (f.vy + 16.0f * std::sin (t * 13.0f + f.spin)) * dt; f.vy += 10.0f * dt; }
    for (auto& f : puffs)
        if (f.life > 0) { f.life -= dt; f.x -= v * 0.72f * dt; f.x += f.vx * dt; f.y += f.vy * dt; f.vy *= 1.0f - 2.0f * dt; f.size += 3.6f * dt; }
}

// Fuel: a steady flow, never a throw of the dice per frame, so the flame does not flicker
void TurtleScene::burn (float dt, float s, float x, float y)
{
    if (power > 0.025f) oweFlames += dt * (70.0f + 150.0f * power);      // it lights as a small steady flame
    while (oweFlames >= 1.0f)
    {
        oweFlames -= 1.0f;
        auto& f = fresh (flames);
        const float side = rng.nextFloat() * 2 - 1;
        f.life = f.life0 = (0.15f + 0.23f * power) * (0.55f + 0.75f * rng.nextFloat()) * (1.15f - 0.55f * std::abs (side));
        f.x = x + rng.nextFloat() * 2; f.y = y + side * (1.2f + 2.6f * power);
        f.vx = -(42.0f + 105.0f * power) * (0.8f + 0.45f * rng.nextFloat()); f.vy = side * (4 + 9 * power);
        f.size = (2.0f + 2.3f * power) * (0.75f + 0.5f * rng.nextFloat());
        f.spin = rng.nextFloat() * 6.28f;
    }
    oweSparks += dt * power * power * 26.0f;
    while (oweSparks >= 1.0f)
    {
        oweSparks -= 1.0f;
        auto& f = fresh (sparks);
        f.life = f.life0 = 0.35f + 0.5f * rng.nextFloat();
        f.x = x - 4 - rng.nextFloat() * 14; f.y = y + (rng.nextFloat() * 2 - 1) * 5;
        f.vx = -(60.0f + 80.0f * rng.nextFloat()) * (0.5f + 0.5f * s * 0.5f); f.vy = (rng.nextFloat() * 2 - 1.3f) * 22;
        f.spin = rng.nextFloat() * 6.28f;
    }
}

void TurtleScene::drawFire()
{
    bool any = false;
    for (const auto& f : flames) any = any || f.life > 0;
    if (any)
    {
        heat.fill (0);
        for (const auto& f : flames)
        {
            if (f.life <= 0) continue;
            const float age = 1.0f - f.life / f.life0, r = f.size * (1.12f - 0.72f * age), hot = std::pow (1.0f - age, 0.7f);
            for (int y = std::max (0, (int) std::floor (f.y - r)); y <= std::min (GY - 1, (int) std::ceil (f.y + r)); ++y)
                for (int x = std::max (0, (int) std::floor (f.x - r)); x <= std::min (W - 1, (int) std::ceil (f.x + r)); ++x)
                {
                    const float dx = ((float) x - f.x) / (r * 1.25f), dy = ((float) y - f.y) / r, d = dx * dx + dy * dy;
                    if (d < 1) heat[(size_t) (y * W + x)] += hot * (1 - d);
                }
        }
        // coarser than the rest: every tongue is built of blocks of 2 x 2
        for (int y = 0; y < GY; y += 2)
            for (int x = 0; x < W; x += 2)
            {
                const auto i = (size_t) (y * W + x);
                const float h = 0.25f * (heat[i] + heat[i + 1] + heat[i + W] + heat[i + W + 1]);
                if (h > 0.2f) px (x, y, 2, 2, h > 2.3f ? 4 : h > 1.2f ? 5 : h > 0.5f ? 6 : 7);
            }
    }
    for (const auto& f : sparks)
        if (f.life > 0)
        {
            const float left = f.life / f.life0;
            px (whole (f.x * 0.5f) * 2, whole (f.y * 0.5f) * 2, left > 0.4f ? 2 : 1, left > 0.4f ? 2 : 1, left > 0.6f ? 6 : 7);
        }
}

void TurtleScene::drawDust()
{
    for (const auto& f : puffs)
    {
        if (f.life <= 0) continue;
        const float left = f.life / f.life0;
        const int cx = whole (f.x), cy = whole (f.y), r = whole (f.size);
        for (int y = -r; y <= r; ++y)
            for (int x = -r; x <= r; ++x)
            {
                const int at = (cy + y) * W + cx + x;
                if (x * x + y * y > r * r + 1 || cy + y >= GY || cy + y < 0 || cx + x < 0 || cx + x >= W || pix[(size_t) at] > 3) continue;     // never over the fire
                if (left < 0.6f && ((x + y + cx + cy) & 1) != 0) continue;             // it thins out before it goes
                if (left < 0.3f && ((x + cx) & 1) != 0) continue;
                px (cx + x, cy + y, 1, 1, x * x + y * y >= r * r - 1 && left > 0.35f && y > -r ? 1 : 3);
            }
    }
}

//------------------------------ the turtle
void TurtleScene::makeShell()
{
    // one big plate in the middle, two on each side, and the rim. Drawn once and kept
    const auto inside = [] (float x, float y) { return y <= 0 && (x * x) / (14.6f * 14.6f) + (y * y) / (13.2f * 13.2f) <= 1.0f; };
    const auto line = [] (float px_, float py, float ax, float ay, float bx, float by)
    {
        const float u = juce::jlimit (0.0f, 1.0f, ((px_ - ax) * (bx - ax) + (py - ay) * (by - ay)) / ((bx - ax) * (bx - ax) + (by - ay) * (by - ay)));
        return std::hypot (px_ - ax - u * (bx - ax), py - ay - u * (by - ay));
    };
    static constexpr float seams[][4] = { { -4, -14, -7, -7 }, { 4, -14, 7, -7 }, { -7, -7, -4, 0 }, { 7, -7, 4, 0 }, { -7, -7, -16, -6 }, { 7, -7, 16, -6 } };
    static constexpr float plates[][2] = { { 0, -7 }, { -10, -9 }, { 10, -9 }, { -10, -3 }, { 10, -3 } };
    shellPix.fill (255);
    const auto put = [this] (int x, int y, int c) { if (x >= 0 && x < SW && y >= 0 && y < SH) shellPix[(size_t) (y * SW + x)] = (uint8_t) c; };
    for (int y = -14; y <= 0; ++y)
        for (int x = -16; x <= 16; ++x)
        {
            const auto fx = (float) x, fy = (float) y;
            if (! inside (fx, fy)) continue;
            int c = 2;
            if (! inside (fx - 1, fy) || ! inside (fx + 1, fy) || ! inside (fx, fy - 1)) c = 0;
            else
            {
                float d = 9, near = 99; int k = 0;
                for (const auto& q : seams) d = std::min (d, line (fx, fy, q[0], q[1], q[2], q[3]));
                for (int i = 0; i < 5; ++i) if (const float e = std::hypot (fx - plates[i][0], (fy - plates[i][1]) * 1.3f); e < near) { near = e; k = i; }
                const float rx = fx - plates[k][0], ry = fy - plates[k][1];
                if (d < 0.62f) c = 0;
                else if (rx + ry * 1.2f < -2.4f && near < 5.4f) c = 3;
                else if (rx + ry * 1.2f > 2.6f || d < 1.4f) c = 1;
            }
            put (x + 16, y + 14, c);
        }
    for (int x = -15; x <= 15; ++x) { put (x + 16, 15, (x + 15) % 5 == 0 ? 0 : 3); put (x + 16, 14, 0); put (x + 16, 16, (x + 15) % 5 == 0 ? 0 : 2); if (std::abs (x) < 15) put (x + 16, 17, 0); }
    put (0, 15, 0); put (0, 16, 0); put (32, 15, 0); put (32, 16, 0);
}

void TurtleScene::shell (int cx, int base, float tilt)
{
    for (int x = 0; x < SW; ++x)
    {
        const int down = whole ((float) (x - 16) / 16.0f * tilt);
        for (int y = 0; y < SH; ++y)
            if (const auto c = shellPix[(size_t) (y * SW + x)]; c != 255) px (cx + x - 16, base - 15 + y + down, 1, 1, c);
    }
}

// From under the shell to the foot, always in one piece: the knee bends as far as it has to
void TurtleScene::leg (float hipX, float hipY, float footX, float footY, bool front, bool near)
{
    const float reach = std::hypot (footX - hipX, footY - hipY), spare = std::sqrt (std::max (0.0f, 9.5f * 9.5f - reach * reach)) * 0.55f;
    const float kneeX = (hipX + footX) * 0.5f + (front ? spare : -spare) * 0.8f, kneeY = (hipY + footY) * 0.5f - spare * 0.15f;
    for (int pass = 0; pass < 2; ++pass)
        for (int i = 0; i <= 10; ++i)
        {
            const float u = (float) i / 10, a = (1 - u) * (1 - u), b = 2 * u * (1 - u), c = u * u;
            const float x = a * hipX + b * kneeX + c * footX, y = a * hipY + b * kneeY + c * (footY - 1);
            disc (x, y, mix (2.5f, 1.35f, u) + (pass == 0 ? 0.95f : 0.0f), pass == 0 || ! near ? 0 : 1);
        }
    const int fx = whole (footX), fy = whole (footY);
    px (fx - 2, fy - 1, 6, 2, 0);
    if (near) px (fx - 1, fy - 1, 4, 1, 2);
}

void TurtleScene::head (int hx, int hy, float s)
{
    // hx, hy: top left corner of a 13 x 10 head
    static const char* const shape[10] = { "...000000....", "..03333220...", ".0333222220..", "0332222222200", "0322222222220", "0322222222220", "0222222222220", ".02222222110.", "..021111110..", "...0000000..." };
    for (int y = 0; y < 10; ++y) for (int x = 0; x < 13; ++x) if (shape[y][x] != '.') px (hx + x, hy + y, 1, 1, shape[y][x] - '0');
    const int ex = hx + 7, ey = hy + 2;
    if (blink > 0) px (ex - 1, ey + 2, 4, 1, 0);
    else
    {
        px (ex - 1, ey, 4, 4, 3);                                                               // the white, and a big pupil looking ahead
        px (ex + 1, ey, 2, 4, 0); px (ex, ey + 1, 1, 2, 0); px (ex + 1, ey + 1, 1, 1, 3);
        if (s < 0.86f) { px (ex - 1, ey - 1, 4, 2, 2); px (ex - 1, ey + 1, 4, 1, 0); }          // heavy lid
        else if (s > 1.22f) { px (ex - 2, ey - 1, 2, 1, 0); px (ex, ey, 2, 1, 0); px (ex + 2, ey + 1, 1, 1, 0); }     // brow down, set on it
    }
    px (hx + 11, hy + 4, 1, 1, 0);
    if (s < 0.86f) px (hx + 7, hy + 7, 4, 1, 0);
    else if (s < 1.45f) { px (hx + 7, hy + 7, 4, 1, 0); px (hx + 6, hy + 6, 1, 1, 0); }
    else { px (hx + 6, hy + 6, 6, 1, 0); px (hx + 7, hy + 7, 4, 1, 3); px (hx + 7, hy + 8, 4, 1, 0); }                 // teeth
}

void TurtleScene::turtle (float s, float v, float dt)
{
    const float run = ramp (1.03f, 1.42f, s), slow = 1.0f - ramp (0.55f, 0.98f, s), flat = ramp (1.45f, 2.0f, s);
    // stride: how far a foot travels on the ground, and what part of the time it is down.
    // The pace of the legs comes out of those two and the ground, so a planted foot never slides
    const float half = mix (mix (3.4f, 3.0f, slow), 7.2f, run) + flat, duty = mix (mix (0.64f, 0.72f, slow), 0.40f, run), lift = mix (mix (2.4f, 1.6f, slow), 4.6f, run);
    gait = fmodPos (gait + v * dt * duty / (2 * half), 1.0f);
    sway += dt * mix (0.5f, 1.3f, run);
    const float two = juce::MathConstants<float>::twoPi;
    const float bob = mix (0.55f * std::sin (two * 2 * gait), 1.25f * std::sin (two * gait + 0.6f), run) + 0.25f * std::sin (sway * 2.1f);
    const float shake = flat * 0.55f * std::sin (t * 71.0f) * std::sin (t * 23.0f);            // under a pixel: felt, not seen
    const float cxf = 48.0f + 12.0f * (s - 0.5f) + 14.0f * flat + 0.8f * std::sin (sway * 1.7f) * run;
    const int cx = whole (cxf), base = whole ((float) GY - 6.4f - 1.4f * (1 - slow) - 0.8f * run + bob + shake);
    const float tilt = 1.5f * run + 0.8f * run * std::sin (two * gait + 2.0f) - 0.5f * slow;

    const float tailX = (float) cx - 16.5f, fireY = (float) base - 3.0f - tilt * 0.8f;
    burn (dt, s, tailX - 1.0f, fireY);
    drawFire();

    // front near, back near, front far, back far. Walking: crossed pairs. Running: the front ones together, then the back ones
    const float offset[4] = { 0.0f, 0.5f, mix (0.5f, 0.16f, run), mix (1.0f, 0.66f, run) };
    const float hipX[4] = { 9.0f, -9.0f, 12.0f, -6.0f };
    for (const int i : { 3, 2, 1, 0 })
    {
        const float p = fmodPos (gait + offset[i], 1.0f);
        const bool down = p < duty;
        float x, y = 0;
        if (down) x = half * (1 - 2 * p / duty);
        else { const float u = (p - duty) / (1 - duty); x = half * (2 * u * u * (3 - 2 * u) - 1); y = -lift * std::sin (juce::MathConstants<float>::pi * std::pow (u, 0.8f)); }
        const bool front = i % 2 == 0, near = i < 2;
        const float hx = (float) cx + hipX[i], hy = (float) base + 0.5f + tilt * hipX[i] / 16.0f, fx = hx + x + (front ? 1.0f : -1.0f) * run, fy = (float) GY - 1 + y;
        leg (hx, hy, fx, fy, front, near);
        if (down && ! legs[(size_t) i].down && s > 1.1f)
        {   // it lands: dust, more of it the harder it hits
            const float hit = ramp (1.1f, 1.7f, s);
            for (int k = 0; k < 1 + whole (hit * (near ? 1.6f : 0.6f)); ++k)
            {
                auto& f = fresh (puffs);
                f.life = f.life0 = 0.26f + 0.3f * hit * (0.6f + 0.6f * rng.nextFloat());
                f.x = fx - 2 - rng.nextFloat() * 3; f.y = (float) GY - 1.5f - rng.nextFloat() * 1.5f;
                f.vx = 14 * rng.nextFloat(); f.vy = -(6 + 13 * hit * rng.nextFloat()); f.size = 0.6f + 1.0f * hit * rng.nextFloat();
            }
        }
        legs[(size_t) i].down = down;
    }

    // tail
    const int wag = whole (std::sin (two * gait) * mix (0.6f, 1.2f, run) - run), tx = cx - 16, ty = whole ((float) base - 1.0f - tilt);
    px (tx - 2, ty - 1, 4, 4, 0); px (tx - 5, ty + wag, 4, 2, 0); px (tx - 2, ty, 4, 2, 2); px (tx - 4, ty + wag, 2, 1, 2);

    // neck and head: hanging when slow, stretched out into the wind when fast, always a little late on the body
    const float late = mix (0.5f, 1.1f, run) * std::sin (two * (run > 0.5f ? 1.0f : 2.0f) * gait - 0.9f);
    const float hx = (float) cx + mix (mix (15.5f, 14.0f, slow), 18.5f, run) + 1.5f * flat, hy = (float) base - mix (mix (13.0f, 8.0f, slow), 10.5f, run) + 1.5f * flat + tilt * 0.6f + late;
    const float nx = (float) cx + 11.0f, ny = (float) base - 3.0f + tilt * 0.7f, mx = hx + 4.5f, my = hy + 6.0f;
    for (int pass = 0; pass < 2; ++pass)
        for (int i = 0; i <= 8; ++i) { const float u = (float) i / 8; disc (mix (nx, mx, u), mix (ny, my, u) + 1.2f * std::sin (u * 3.14f), 2.5f + (pass == 0 ? 0.95f : 0.0f), pass == 0 ? 0 : 2); }
    shell (cx, base, tilt);
    head (whole (hx), whole (hy), s);
    drawDust();
}

void TurtleScene::timerCallback()
{
    const double now = juce::Time::getMillisecondCounterHiRes();
    const float dt = (float) ((now - lastMs) / 1000.0);
    lastMs = now;
    if (getPeer() != nullptr && ! isShowing()) return;          // the window is hidden: no work
    step (dt);
    repaint();
}

void TurtleScene::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds();
    const auto box = LcdPanel::areaFor (b, W, H);
    const int scale = LcdPanel::scaleFor (b, W, H), ox = box.getX(), oy = box.getY(), sw = box.getWidth();
    g.fillAll (kPal[3]);
    panel.drawPixels (g, box, pix.data(), W, H, kPal, noise, kColours);

    g.setColour (kPal[0]);
    g.setFont (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), (float) scale * 5.0f, juce::Font::bold));
    g.drawText (kWords[word], ox + scale * 3, oy + scale * 2, sw / 2, scale * 7, juce::Justification::topLeft);
    const float st = 12.0f * std::log2 (std::max (0.01f, speed));       // what the speed does to the pitch
    g.drawText ((st > 0.005f ? "+" : "") + juce::String (std::abs (st) < 0.005f ? 0.0f : st, 2) + " ST", ox + sw / 2, oy + scale * 2, sw / 2 - scale * 3, scale * 7, juce::Justification::topRight);

    const auto area = box.toFloat();
    const float S = (float) scale;

    noise.paint (g, area, S, W, H, kPal[0], kPal[3]);

    panel.drawStatic (g, b, [&] (juce::Graphics& o)
    {
    // the gaps between LCD pixels
    o.setColour (kPal[0].withAlpha (0.07f));
    for (int x = 1; x < W; ++x) o.fillRect (area.getX() + (float) x * S, area.getY(), 1.0f, area.getHeight());
    for (int y = 1; y < H; ++y) o.fillRect (area.getX(), area.getY() + (float) y * S, area.getWidth(), 1.0f);

    // uneven, aging backlight
    juce::ColourGradient vig (kPal[0].withAlpha (0.0f), area.getCentreX() - area.getWidth() * 0.1f, area.getCentreY(),
                              kPal[0].withAlpha (0.22f), area.getX(), area.getY(), true);
    o.setGradientFill (vig);
    o.fillRect (area);

    // glare on the glass
    juce::Path glare;
    glare.startNewSubPath (area.getX(), area.getY());
    glare.lineTo (area.getX() + area.getWidth() * 0.45f, area.getY());
    glare.lineTo (area.getX() + area.getWidth() * 0.15f, area.getBottom());
    glare.lineTo (area.getX(), area.getBottom());
    glare.closeSubPath();
    o.setColour (juce::Colours::white.withAlpha (0.06f));
    o.fillPath (glare);
    });
}
