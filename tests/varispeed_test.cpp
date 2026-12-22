// Offline check of the varispeed engine: pitch follows speed, lag grows and recovers.
#include "Varispeed.h"
#include <cstdio>
#include <vector>
#include <cmath>

static double freqOf (const std::vector<float>& x, double sr)
{
    int zc = 0;
    for (size_t i = 1; i < x.size(); ++i) if (x[i - 1] < 0 && x[i] >= 0) ++zc;
    return zc * sr / (double) x.size();
}

int main()
{
    const double sr = 48000;
    Varispeed v;
    v.prepare (sr, 2, 30);
    double ph = 0;
    int fails = 0;

    auto run = [&] (double speed, double seconds, const char* name, double expectHz)
    {
        v.setSpeed (speed);
        const int total = (int) (sr * seconds);
        std::vector<float> outL;
        std::vector<float> L (256), R (256);
        float peak = 0;
        for (int done = 0; done < total; done += 256)
        {
            for (int i = 0; i < 256; ++i) { L[i] = R[i] = (float) std::sin (ph); ph += 2 * M_PI * 440 / sr; }
            float* chans[2] = { L.data(), R.data() };
            v.process (chans, 2, 256);
            for (int i = 0; i < 256; ++i) { outL.push_back (L[i]); peak = std::max (peak, std::abs (L[i])); }
        }
        // measure on the last half (after the 30 ms glide)
        std::vector<float> tail (outL.begin() + (long) outL.size() / 2, outL.end());
        const double f = freqOf (tail, sr);
        const bool ok = std::isfinite (peak) && peak < 1.05f && (expectHz < 0 || std::abs (f - expectHz) < expectHz * 0.02);
        if (! ok) ++fails;
        std::printf ("%-28s speed %.3f  out %.1f Hz (want %.1f)  lag %.3f s  peak %.3f  %s\n",
                     name, speed, f, expectHz, v.lagSeconds(), peak, ok ? "OK" : "FAIL");
    };

    run (1.0, 1.0, "1x in sync", 440);
    run (0.5, 2.0, "slow down 0.5x", 220);
    run (0.873, 1.0, "fine value 0.873x", 440 * 0.873);
    run (1.5, 1.0, "speed up while behind", 660);
    run (1.5, 4.0, "speed up until caught up", 660);   // no tape left: turbo keeps the pitch up
    run (1.0, 0.5, "back to 1x", 440);
    std::printf (fails ? "\n%d FAILED\n" : "\nALL OK\n", fails);
    return fails ? 1 : 0;
}
