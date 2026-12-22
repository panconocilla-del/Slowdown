#include "PitchEngine.h"
#include <cstdio>
#include <chrono>
#include <functional>
static constexpr double sr = 48000;
static double power (const std::vector<float>& x, double f)
{
    double re = 0, im = 0; const double w = 2 * M_PI * f / sr; const size_t n = x.size();
    for (size_t i = 0; i < n; ++i) { const double h = 0.5 - 0.5 * std::cos (2 * M_PI * i / n); re += h * x[i] * std::cos (w * i); im += h * x[i] * std::sin (w * i); }
    return (re * re + im * im) / (double) (n * n);
}
static double domFreq (const std::vector<float>& x, double lo, double hi)
{
    double best = 0, bf = 0;
    for (double f = lo; f <= hi; f *= 1.0006) { const double p = power (x, f); if (p > best) { best = p; bf = f; } }
    return bf;
}
static std::vector<float> render (PitchEngine& e, std::function<float (long)> src, double secs, std::function<void (int)> onBlock = {})
{
    std::vector<float> L (512), R (512), o; long t = 0;
    for (int b = 0; b < (int) (sr * secs / 512); ++b)
    {
        if (onBlock) onBlock (b);
        for (int i = 0; i < 512; ++i) L[(size_t) i] = R[(size_t) i] = src (t++);
        float* io[2] = { L.data(), R.data() }; e.process (io, 2, 512);
        o.insert (o.end(), L.begin(), L.end());
    }
    return o;
}
// voice-like sound: harmonics of f0 under one broad resonance at 1000 Hz
static float voice (long t, double f0)
{
    double s = 0;
    for (int h = 1; h * f0 < 6000; ++h) { const double f = h * f0, a = std::exp (-0.5 * std::pow ((f - 1000) / 300, 2)); s += a * std::sin (2 * M_PI * f * t / sr); }
    return (float) (0.1 * s);
}
static double centre (const std::vector<float>& x)
{
    double a = 0, b = 0;
    for (double f = 200; f < 4000; f += 2) { const double p = power (x, f); a += p * f; b += p; }
    return a / b;
}
int main()
{
    int fails = 0; const char* names[] = { "FAST", "HQ", "LIVE", "DRUM" };
    auto check = [&] (bool ok, const char* n, double got, double want) { std::printf ("%-46s %9.2f (want %9.2f) %s\n", n, got, want, ok ? "OK" : "FAIL"); if (! ok) ++fails; };
    char n[96];
    auto sine = [] (long t) { return 0.5f * (float) std::sin (2 * M_PI * 440 * t / sr); };
    for (int m = 0; m < 4; ++m)
    {
        for (double st : { 0.0, -12.0, 7.0, 0.5, -24.0, 12.0, 24.0 })
        {
            PitchEngine e; e.prepare (sr, 2, 512, m); e.setShift (st);
            auto o = render (e, sine, 1.5); std::vector<float> tail (o.begin() + 24000, o.end());
            const double want = 440 * std::pow (2.0, st / 12);
            std::snprintf (n, 96, "%s %+5.1f st: pitch", names[m], st); const double f = domFreq (tail, want * 0.9, want * 1.11);
            check (std::abs (1200 * std::log2 (f / want)) < (m == 3 ? 22 : m == 1 ? 6 : 4), n, f, want);
        }
        PitchEngine e; e.prepare (sr, 2, 512, m); e.setMix (0); 
        std::printf ("%s latency %.1f ms\n", names[m], e.latency() * 1000 / sr);
        e.prepare (sr, 2, 512, m); auto o = render (e, sine, 0.5); double err = 0; const int l = e.latency();
        for (long i = 12000; i < 23000; ++i) err = std::max (err, (double) std::abs (o[(size_t) i] - sine (i - l)));
        std::snprintf (n, 96, "%s mix 0%%: difference with the delayed input", names[m]); check (err < 1e-5, n, err, 0);
    }
    for (int m : { 0, 1, 2 })
    {
        double c[3]; int k = 0;
        for (auto cfg : { std::pair<double, bool> { 0, false }, { 0, true }, { 5, true } })
        {
            PitchEngine e; e.prepare (sr, 2, 512, m); e.setShift (7); e.setFormant (cfg.first, cfg.second);
            auto o = render (e, [] (long t) { return voice (t, 150); }, 1.5); std::vector<float> tail (o.begin() + 24000, o.end());
            c[k++] = centre (tail);
        }
        std::snprintf (n, 96, "%s +7 st: resonance moves with pitch", names[m]); check (std::abs (c[0] - 1498) < 150, n, c[0], 1498);
        std::snprintf (n, 96, "%s +7 st KEEP VOICE: resonance stays", names[m]); check (std::abs (c[1] - 1000) < 150, n, c[1], 1000);
        std::snprintf (n, 96, "%s +7 st KEEP VOICE, formant +5: moves up", names[m]); check (c[2] > 1200 && c[2] < 1800, n, c[2], 1335);
    }
    {
        PitchEngine e; e.prepare (sr, 2, 512, 0); e.setShift (3); float peak = 0;
        for (float v : render (e, sine, 2.0, [&] (int b) { e.setMode ((b / 9) % 4); })) peak = std::max (peak, std::abs (v));
        check (std::isfinite (peak) && peak < 1.0f, "switching modes while playing: peak", peak, 0.5);
    }
    for (int m = 0; m < 3; ++m)
    {
        PitchEngine e; e.prepare (sr, 2, 512, m); e.setShift (5); e.setFormant (2, true);
        const auto t0 = std::chrono::steady_clock::now(); render (e, sine, 10.0);
        const double pct = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() * 10.0;
        std::snprintf (n, 96, "%s CPU (%% of one core)", names[m]); check (pct < 15, n, pct, 0);
    }
    std::printf (fails ? "%d FAILED\n" : "ALL OK\n", fails);
    return fails;
}
