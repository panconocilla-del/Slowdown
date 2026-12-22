// Turbo (above 1x), click-free jumps and tempo grid
#include "Varispeed.h"
#include "TempoGrid.h"
#include <cstdio>
#include <functional>
static double domFreq (const std::vector<float>& x, double sr, double lo, double hi)
{
    double best = 0, bf = 0; const size_t n = x.size();
    for (double f = lo; f <= hi; f += 0.5)
    {
        double re = 0, im = 0; const double w = 2 * M_PI * f / sr;
        for (size_t i = 0; i < n; i += 2) { const double h = 0.5 - 0.5 * std::cos (2 * M_PI * i / n); re += h * x[i] * std::cos (w * i); im += h * x[i] * std::sin (w * i); }
        if (re * re + im * im > best) { best = re * re + im * im; bf = f; }
    }
    return bf;
}
int main()
{
    int fails = 0; const double sr = 48000;
    auto check = [&] (bool ok, const char* n, double a, double b) { std::printf ("%-44s %8.3f (limit/want %8.3f) %s\n", n, a, b, ok ? "OK" : "FAIL"); if (! ok) ++fails; };
    auto run = [&] (std::function<void (Varispeed&, long)> ctl, double f, double secs)
    {
        Varispeed v; v.prepare (sr, 1); std::vector<float> out; 
        for (long i = 0; i < (long) (sr * secs); ++i) { ctl (v, i); float x = 0.5f * (float) std::sin (2 * M_PI * f * i / sr); float* q[1] = { &x }; v.process (q, 1, 1); out.push_back (x); }
        return out;
    };
    auto maxStep = [] (const std::vector<float>& x, size_t from) { double m = 0; for (size_t i = from + 1; i < x.size(); ++i) m = std::max (m, (double) std::abs (x[i] - x[i - 1])); return m; };
    for (double f : { 55.0, 110.0, 440.0, 1000.0 })
        for (double s : { 1.05, 1.25, 1.5 })
        {
            auto o = run ([&] (Varispeed& v, long) { v.setSpeed (s); }, f, 2.0);
            std::vector<float> tail (o.begin() + 48000, o.end());
            const double got = domFreq (tail, sr, f * 0.8, f * 1.8);
            char n[64]; std::snprintf (n, 64, "turbo %.2fx %4.0f Hz: pitch", s, f);
            check (std::abs (got - f * s) < std::max (3.0, f * s * 0.02), n, got, f * s);
            const double lim = 1.35 * 0.5 * 2 * M_PI * f * s / sr;
            std::snprintf (n, 64, "turbo %.2fx %4.0f Hz: biggest step", s, f);
            check (maxStep (o, 4000) < lim, n, maxStep (o, 4000), lim);
        }
    {   // loop jump while behind: worst of many phases
        double worst = 0;
        for (int k = 0; k < 60; ++k)
        {
            const long at = 48000 + k * 37;
            auto o = run ([&] (Varispeed& v, long i) { v.setSpeed (0.5); if (i == at) v.resync(); }, 440, 1.2);
            worst = std::max (worst, maxStep (o, 4000));
        }
        check (worst < 0.05, "loop jump: biggest step", worst, 0.05);
    }
    {   // back to 1x after turbo: bit-exact and in time
        auto o = run ([&] (Varispeed& v, long i) { v.setSpeed (i < 48000 ? 1.4 : 1.0); }, 440, 2.0);
        Varispeed probe; probe.prepare (sr, 1); const int lat = probe.latency();
        double err = 0; for (long i = 80000; i < 96000; ++i) err = std::max (err, std::abs (o[(size_t) i] - 0.5 * std::sin (2 * M_PI * 440 * (i - lat + 0) / sr)));
        double err1 = 0; for (long i = 80000; i < 96000; ++i) err1 = std::max (err1, std::abs (o[(size_t) i] - 0.5 * std::sin (2 * M_PI * 440 * (i - lat + 1) / sr)));
        check (std::min (err, err1) < 1e-4, "1x after turbo: difference with the input", std::min (err, err1), 1e-4);
    }
    {   // the knob shaken through 1x, slow and fast: no clicks
        double worst = 0; for (double hz : { 0.7, 3.0, 11.0 }) worst = std::max (worst, maxStep (run ([&] (Varispeed& v, long i) { v.setSpeed (1.0 + 0.4 * std::sin (2 * M_PI * hz * i / sr)); }, 440, 6.0), 4000));
        check (worst < 0.06, "shaken through 1x: biggest step", worst, 0.06);
    }
    {   // tempo grid: 120 bpm, 1 beat = 24000 samples; blocks of 512
        int hits = 0; long firstErr = 0;
        for (long p = 0; p < 24000 * 8; p += 512)
        {
            const int o = TempoGrid::nextLine (p / 24000.0, 120.0, sr, 1.0, 0.0, 512);
            if (o >= 0) { ++hits; firstErr = std::max (firstErr, std::abs ((p + o) - std::lround ((p + o) / 24000.0) * 24000)); }
        }
        check (hits == 8, "tempo grid: lines in 8 beats", hits, 8);
        check (firstErr <= 1, "tempo grid: timing error (samples)", (double) firstErr, 1);
    }
    std::printf (fails ? "%d FAILED\n" : "ALL OK\n", fails);
    return fails;
}
