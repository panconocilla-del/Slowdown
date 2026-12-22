// Low shifts must keep their level: a bass and a voice-like note, down to two octaves
#include "PitchEngine.h"
#include <cstdio>
int main()
{
    const double sr = 48000; int fails = 0;
    for (int mode : { 0, 2, 1 })
        for (double f0 : { 55.0, 110.0, 220.0 })
            for (double st : { 0.0, -5.0, -12.0, -24.0 })
            {
                PitchEngine e; e.prepare (sr, 1, 512, mode); e.setShift (st); if (e.setMode (mode)) {}
                double in = 0, out = 0; std::vector<float> b (512);
                for (int k = 0; k < 280; ++k)
                {
                    for (int i = 0; i < 512; ++i) { double y = 0; for (int h = 1; h < 12; ++h) y += std::sin (2 * M_PI * f0 * h * (k * 512 + i) / sr + h * h) / h; b[(size_t) i] = (float) (0.2 * y); if (k > 80) in += b[(size_t) i] * b[(size_t) i]; }
                    float* p[1] = { b.data() }; e.process (p, 1, 512);
                    if (k > 80) for (float v : b) out += v * v;
                }
                const double db = 10 * std::log10 (out / in); const bool ok = std::abs (db) < (mode == 1 ? 1.8 : 0.5);
                if (! ok) ++fails;
                std::printf ("%s %4.0f Hz %+4.0f st: level %+5.2f dB %s\n", mode == 0 ? "FAST" : mode == 1 ? "HQ  " : "LIVE", f0, st, db, ok ? "OK" : "FAIL");
            }
    std::printf (fails ? "%d FAILED\n" : "ALL OK\n", fails); return fails;
}
