#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <array>
#include "LcdNoise.h"
#include <vector>
#include <algorithm>

/*
    The worn LCD: a blister of 12 capsules. Every semitone of shift pops half a
    capsule out (24 semitones empties it); the cents crack the next half.
    Drawn at 144x86 real pixels and scaled up with hard edges.
*/
class PillScreen : public juce::Component, private juce::Timer
{
public:
    PillScreen();
    void setReadout (double shiftSemis, double sourceHz) { shift = shiftSemis; src = sourceHz; }
    void paint (juce::Graphics&) override;
    void triggerNoise() { noise.trigger (H); }

    static constexpr int W = 144, H = 86;
    static juce::String intervalName (int semis);

private:
    void timerCallback() override;
    void step (float dt);
    void px (float x, float y, int w, int h, int c);
    void drawPocket (int x, int y, bool full, float leftAmt, float rightAmt);

    struct Bit { float x, y, vx, vy, life; int dark; };
    std::array<uint8_t, W * H> pix {};
    juce::Image scaled;
    double shift = 0, src = 440;
    int lastHalves = 0;
    float t = 0;
    LcdNoise noise;
    double lastMs = 0;
    std::vector<Bit> bits;
    juce::Random rng;
};
