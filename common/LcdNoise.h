#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <array>
#include <cmath>

/*
    Small interference for the retro LCDs, shared by the plugins.
    - always: a faint band rolling down and a few specks of static
    - every few seconds: a short burst that bends the picture sideways, row by row
    Low contrast and no flashing of the whole screen, so it never gets in the way.
*/
class LcdNoise
{
public:
    void step (float dt, int rows)
    {
        t += dt;
        grain += dt;
        if (grain > 0.09f) { grain = 0; seed = rng.nextInt(); }

        if (burst > 0) burst = std::max (0.0f, burst - dt);
        else if ((wait -= dt) <= 0)
        {
            burstLen = burst = 0.25f + rng.nextFloat() * 0.35f;
            wait = 3.0f + rng.nextFloat() * 5.0f;
            centre = rng.nextFloat() * (float) rows;
            reach = (0.12f + rng.nextFloat() * 0.2f) * (float) rows;
            strength = (rng.nextBool() ? 1.0f : -1.0f) * (1.5f + rng.nextFloat() * 2.0f);
        }
    }

    // Force a burst (previews)
    void trigger (int rows) { burstLen = 0.5f; burst = 0.25f; centre = (float) rows * 0.4f; reach = (float) rows * 0.25f; strength = 3.0f; wait = 5.0f; }

    // How many LCD pixels this row is pushed sideways right now
    int rowShift (int y) const
    {
        if (burst <= 0) return 0;
        const float env = std::sin (juce::MathConstants<float>::pi * burst / burstLen);
        const float d = ((float) y - centre) / reach;
        return (int) std::lround (strength * env * std::exp (-d * d * 2.0f) * (0.7f + 0.5f * std::sin ((float) y * 1.9f + t * 45.0f)));
    }

    // Draws over the finished picture (text included)
    void paint (juce::Graphics& g, juce::Rectangle<float> area, float S, int W, int H, juce::Colour dark, juce::Colour light) const
    {
        // rolling band, one pass every 7 seconds
        const float bandH = 14.0f, y0 = std::fmod (t / 7.0f, 1.0f) * ((float) H + bandH * 2) - bandH;
        for (int i = 0; i < (int) bandH; ++i)
        {
            const float y = std::floor (y0) + (float) i;
            if (y < 0 || y >= (float) H) continue;
            g.setColour (dark.withAlpha (0.13f * std::sin (juce::MathConstants<float>::pi * ((float) i + 0.5f) / bandH)));
            g.fillRect (area.getX(), area.getY() + y * S, area.getWidth(), S);
        }

        juce::Random r (seed);
        auto speck = [&] (int x, int y, int w, juce::Colour c, float a)
        {
            w = std::min (w, W - x);
            if (x < 0 || y < 0 || y >= H || w <= 0) return;
            g.setColour (c.withAlpha (a));
            g.fillRect (area.getX() + (float) x * S, area.getY() + (float) y * S, (float) w * S, S);
        };
        for (int i = 0; i < 9; ++i)
        {
            const int x = r.nextInt (W), y = r.nextInt (H), w = 1 + r.nextInt (2);
            speck (x, y, w, r.nextBool() ? dark : light, 0.28f);
        }

        // dashes of static around the bend
        if (burst > 0)
        {
            const float env = std::sin (juce::MathConstants<float>::pi * burst / burstLen);
            for (int i = 0; i < 26; ++i)
            {
                const int y = (int) (centre + (r.nextFloat() - 0.5f) * reach * 1.6f), x = r.nextInt (W), w = 2 + r.nextInt (9);
                speck (x, y, w, r.nextBool() ? dark : light, 0.45f * env);
            }
        }
    }

private:
    juce::Random rng;
    juce::int64 seed = 1;
    float t = 0, grain = 0, burst = 0, burstLen = 1, wait = 2.5f, centre = 0, reach = 1, strength = 0;
};
