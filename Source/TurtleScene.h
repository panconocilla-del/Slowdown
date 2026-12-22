#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <array>
#include "LcdNoise.h"
#include "LcdPanel.h"
#include <algorithm>

/*
    The green retro LCD with the turtle. Drawn at 120x64 "real" pixels into a
    palette-index grid, then scaled up with hard edges, like the browser test.

    There are no separate animations for walking and running: one body, whose
    stride, posture, dust and fire all follow the same smoothed speed. Nothing
    switches, so nothing can jump or flicker between two states.
    - The feet are planted: while one is down it moves exactly with the ground.
    - The fire is a stream of particles with their own speed, size and life. They
      add up in a heat map, and the heat decides the colour.
    - Everything lives in fixed arrays: no memory is asked for while it runs.
*/
class TurtleScene : public juce::Component, private juce::Timer
{
public:
    TurtleScene();
    void setSpeed (float s) { speed = s; }
    void paint (juce::Graphics&) override;
    void triggerNoise() { noise.trigger (H); }

    static constexpr int W = 120, H = 64, GY = 50, kColours = 8;

private:
    void timerCallback() override;
    void step (float dt);

    struct Bit { float x = 0, y = 0, vx = 0, vy = 0, life = 0, life0 = 1, size = 1, spin = 0; };
    struct Leg { float phase = 0; bool down = true; };
    template <size_t N> static Bit& fresh (std::array<Bit, N>& all)      // a free one, or the one nearest its end
    {
        return *std::min_element (all.begin(), all.end(), [] (const Bit& a, const Bit& b) { return a.life < b.life; });
    }
    static float groundSpeed (float s);

    void px (int x, int y, int w, int h, int c);
    void disc (float x, float y, float r, int c);
    void landscape (float s, float v);
    void moveBits (float dt, float v);
    void burn (float dt, float s, float x, float y);
    void drawFire();
    void drawDust();
    void leg (float hipX, float hipY, float footX, float footY, bool front, bool near);
    void turtle (float s, float v, float dt);
    void shell (int cx, int base, float tilt);
    void head (int hx, int hy, float s);
    void makeShell();

    static constexpr int SW = 33, SH = 18;
    std::array<uint8_t, SW * SH> shellPix {};
    std::array<uint8_t, W * H> pix {};
    std::array<float, W * H> heat {};
    std::array<Bit, 96> flames {};
    std::array<Bit, 28> sparks {};
    std::array<Bit, 26> puffs {};
    std::array<Leg, 4> legs {};
    LcdPanel panel;
    float speed = 1.0f, shown = 1.0f, power = 0, t = 0, gait = 0, blink = 0, nextBlink = 2, sway = 0;
    float oweFlames = 0, oweSparks = 0;
    double scroll = 0, lastMs = 0;
    juce::Random rng;
    int word = 1;               // what the screen says, with some slack around each limit
    LcdNoise noise;
};
