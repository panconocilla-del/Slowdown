// The fader must feel the same with any mouse: slow is fine, a normal pace tracks the hand
#include "HandSpeed.h"
#include <cstdio>
int main()
{
    int fails = 0;
    auto drag = [] (double pixels, double seconds, double hz) { HandSpeed h; double c = 0, sent = 0; const int n = (int) (seconds * hz); for (int i = 1; i <= n; ++i) { const double to = std::floor (pixels * i / n + 1e-9); if (to > sent) { c += h.cents (to - sent, 0); sent = to; } h.speed *= std::exp (-(1.0 / hz) / 0.045); } return c; };
    for (double hz : { 60.0, 125.0, 1000.0 })
    {
        const double slow = drag (10, 1.0, hz), normal = drag (60, 0.4, hz), quick = drag (120, 0.35, hz);
        const bool ok = slow < 14 && normal > 500 && quick > 3600;
        if (! ok) ++fails;
        std::printf ("%5.0f Hz: 10 px slowly %5.1f c | 60 px in 0.4 s %6.0f c | 120 px in 0.35 s %6.0f c  %s\n", hz, slow, normal, quick, ok ? "OK" : "FAIL");
    }
    return fails;
}
