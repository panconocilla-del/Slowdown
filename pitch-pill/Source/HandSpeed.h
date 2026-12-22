#pragma once
#include <cmath>
#include <algorithm>

/*
    Cents for each pixel of the mouse, from the real speed of the hand (timed, so any mouse feels the same).
    Slowly: exactly one cent a pixel, so no cent is ever skipped. As the hand speeds up the stride
    grows smoothly, until the cap travels as far as the mouse does.
*/
struct HandSpeed
{
    double speed = 0;                                   // pixels a second, over the last 45 ms or so
    void reset() { speed = 0; }

    double cents (double pixels, double milliseconds, double fullStride)
    {
        const double tau = 0.045, dt = std::clamp (milliseconds / 1000.0, 0.0, 0.5);
        speed = speed * std::exp (-dt / tau) + std::abs (pixels) / tau;
        const double x = std::clamp ((speed - 38.0) / 105.0, 0.0, 1.0);
        return pixels * (1.0 + (fullStride - 1.0) * x * x * (3.0 - 2.0 * x));
    }
};
