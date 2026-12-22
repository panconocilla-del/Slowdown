#pragma once
#include <cmath>
#include <algorithm>

/*
    Cents for each pixel of the mouse. Two things set the stride, whichever asks for more:

    - the real speed of the hand (timed, so any mouse feels the same): up to the point
      where the cap travels as far as the mouse does;
    - how far it has gone in one direction without stopping: the first pixels are exactly
      one cent each, and a slow but steady pull gathers pace, so it never feels stuck.

    Pausing or turning back returns to one cent a pixel, to land on any cent.
*/
struct HandSpeed
{
    double speed = 0;                                   // pixels a second, over the last 45 ms or so
    double run = 0;                                     // pixels in this direction since the last pause

    void reset() { speed = run = 0; }

    double cents (double pixels, double milliseconds, double fullStride)
    {
        const double tau = 0.045, dt = std::clamp (milliseconds / 1000.0, 0.0, 0.5);
        if (dt > 0.3 || pixels * run < 0) run = 0;
        const double before = std::abs (run);
        run += pixels;
        speed = speed * std::exp (-dt / tau) + std::abs (pixels) / tau;
        const double hand = 1.0 + (fullStride - 1.0) * ease ((speed - 38.0) / 105.0);
        const double pull = 1.0 + 9.0 * ease ((before - 10.0) / 45.0);
        return pixels * std::max (hand, pull);
    }

private:
    static double ease (double x) { x = std::clamp (x, 0.0, 1.0); return x * x * (3.0 - 2.0 * x); }
};
