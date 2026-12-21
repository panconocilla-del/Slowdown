#include "PitchEngine.h"
#include <cstdio>
static double freqOf (const std::vector<float>& x, double sr)
{ int zc = 0; for (size_t i = 1; i < x.size(); ++i) if (x[i-1] < 0 && x[i] >= 0) ++zc; return zc * sr / (double) x.size(); }
int main()
{
    const double sr = 48000; int fails = 0;
    for (bool hq : { false, true })
    {
        const double shifts[] = { 0, -12, 7, 0.5, -24, 12 };
        for (double st : shifts)
        {
            PitchEngine e; e.prepare (sr, 2, 512, hq); e.setShift (st);
            std::vector<float> L (512), R (512), outL; double ph = 0; float peak = 0;
            for (int b = 0; b < (int) (sr * 1.5 / 512); ++b)
            {
                for (int i = 0; i < 512; ++i) { L[i] = R[i] = 0.5f * (float) std::sin (ph); ph += 2 * M_PI * 440 / sr; }
                float* io[2] = { L.data(), R.data() }; e.process (io, 2, 512);
                for (float v : L) { outL.push_back (v); peak = std::max (peak, std::abs (v)); }
            }
            std::vector<float> tail (outL.begin() + (long) (sr * 0.5), outL.end());
            const double f = freqOf (tail, sr), want = 440 * std::pow (2.0, st / 12);
            const bool ok = std::isfinite (peak) && std::abs (f - want) < want * 0.01 && peak > 0.2f && peak < 1.0f;
            if (! ok) ++fails;
            std::printf ("%s %+6.1f st  out %7.1f Hz (want %7.1f)  peak %.2f  latency %d smp (%.0f ms)  %s\n", hq ? "HQ  " : "FAST", st, f, want, peak, e.latency(), e.latency() * 1000 / sr, ok ? "OK" : "FAIL");
        }
    }
    std::printf (fails ? "%d FAILED\n" : "ALL OK\n", fails);
    return fails;
}
