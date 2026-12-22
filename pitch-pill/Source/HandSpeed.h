#pragma once
#include <cmath>
#include <algorithm>

/*
    How far the fader goes for each pixel of the mouse, from the real speed of the hand.
    Slow = 1 cent a pixel. From a normal pace up, the cap travels as far as the mouse does.
    It is timed, not counted per event: a 1000 Hz gaming mouse and a 60 Hz trackpad feel the same.
*/
struct HandSpeed
{
    static constexpr double fullTracking = 42.0;       // cents a pixel at which cap and mouse move together
    double speed = 0;                                   // pixels a second, over the last 45 ms or so

    void reset() { speed = 0; }

    double cents (double pixels, double milliseconds)
    {
        const double tau = 0.045, dt = std::clamp (milliseconds / 1000.0, 0.0, 0.5);
        speed = speed * std::exp (-dt / tau) + std::abs (pixels) / tau;
        const double x = std::clamp ((speed - 45.0) / 215.0, 0.0, 1.0);
        return pixels * (1.0 + (fullTracking - 1.0) * x * x * (3.0 - 2.0 * x));
    }
};
