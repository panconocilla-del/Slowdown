#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <array>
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

    static constexpr int W = 120, H = 64, GY = 50;

private:
    void timerCallback() override;
    void step (float dt);
    void px (float x, float y, int w, int h, int c);
    int drawTurtle (int cx, int mood);
    enum Mood { sleep, chill, walk, run, turbo };
    static Mood moodOf (float s);

    struct Part { int kind; float x, y, vx, vy, life; };

    std::array<uint8_t, W * H> pix {};
    juce::Image scaled;
    float speed = 1.0f, scroll = 0, phase = 0, t = 0, blink = 0;
    double lastMs = 0;
    std::vector<Part> parts;
    juce::Random rng;
    Mood mood = walk;
    juce::Path crack;          // in 0..1 screen units
    float glitch = 0, glitchY = 0;
};
