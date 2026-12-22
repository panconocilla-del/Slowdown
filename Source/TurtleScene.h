#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <array>
#include "LcdNoise.h"
#include "LcdPanel.h"
#include <algorithm>
#include <vector>

/*
    The green retro LCD with the turtle. Drawn at 120x64 "real" pixels into a
    palette-index grid, then scaled up with hard edges, like the browser test.
*/
class TurtleScene : public juce::Component, private juce::Timer
{
public:
    TurtleScene();
    void setSpeed (float s) { speed = s; }
    void paint (juce::Graphics&) override;
    void triggerNoise() { noise.trigger (H); }

    static constexpr int W = 120, H = 64, GY = 50;

private:
    void timerCallback() override;
    void step (float dt);
    void px (float x, float y, int w, int h, int c);
    int drawTurtle (int cx, int mood);
    void shell (int cx, int base);
    void blob (int x0, int y0, int w, int hgt, int fill);
    void headAwake (int hx, int hy, int mood, bool blinking, bool isTurbo);
    void headAsleep (int hx, int base);
    void legs (int cx, int base, bool isTurbo, bool isSleep);
    void fire (int cx, int base, float power);
    void glyph (int x, int y, int size);
    int headX = 0, yOff = 0;
    float zTimer = 0;
    enum Mood { sleep, chill, walk, run, turbo };
    static Mood moodOf (float s);

    struct Part { int kind; float x, y, vx, vy, life, life0 = 1, ph = 0; };

    std::array<uint8_t, W * H> pix {};
    LcdPanel panel;
    float speed = 1.0f, scroll = 0, phase = 0, t = 0, blink = 0;
    double lastMs = 0;
    std::vector<Part> parts;
    juce::Random rng;
    Mood mood = walk;
    LcdNoise noise;
};
