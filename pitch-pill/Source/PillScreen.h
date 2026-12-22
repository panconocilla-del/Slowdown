#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <array>
#include "LcdNoise.h"
#include "LcdPanel.h"
#include <vector>
#include <algorithm>

/*
    The worn LCD: a blister of 12 capsules. Every semitone of shift pops half a
    capsule out (24 semitones empties it); the cents crack the next half.
    Every half that comes out drops into the mouth of a chubby fellow, who gets
    happier with each one. Drawn at 144x86 real pixels, scaled up with hard edges.
*/
class PillScreen : public juce::Component, private juce::Timer
{
public:
    PillScreen();
    // total: the pitch. The other two are the same number, split for reading
    void setReadout (double total, int wholeSemis, double fineCents, double sourceHz) { shift = total; semis = wholeSemis; cents = fineCents; src = sourceHz; }
    void paint (juce::Graphics&) override;
    void triggerNoise() { noise.trigger (H); }
    void showHint (bool wheel) { hintLeft = 3.0f; hintWheel = wheel; }             // how to tune, for three seconds, on the card's empty edge
    bool hintShown() const { return hintLeft > 0; }

    static constexpr int W = 144, H = 86;
    static juce::String intervalName (int semis);

private:
    void timerCallback() override;
    void step (float dt);
    void px (float x, float y, int w, int h, int c);
    void drawPocket (int x, int y, bool full, float leftAmt, float rightAmt);

    void ellipse (float cx, float cy, float rx, float ry, int c);
    void drawHead();
    void drawEye (int x, int y, float lookX, float lookY);

    struct Pill { int half; float x, y, wait, u; int fill; };         // on its way to the mouth
    struct Spark { float x, y, vx, vy, life; int kind; };             // 0 crumb, 1 note, 2 star
    std::array<uint8_t, W * H> pix {};
    LcdPanel panel;
    double shift = 0, cents = 0, src = 440;
    int semis = 0;
    int lastHalves = 0;
    float t = 0;
    LcdNoise noise;
    double lastMs = 0;
    std::vector<Pill> pills;
    std::vector<Spark> sparks;
    float joy = 0, chew = 0, gape = 0, blink = 0, sparkIn = 0;
    int eaten = 0;
    float hintLeft = 0;
    bool hintWheel = false;
    juce::Random rng;
};
