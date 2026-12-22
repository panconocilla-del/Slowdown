// HQ against LIVE on the same sounds, and KEEP VOICE: what it does, what it costs in delay, no clicks
#include "PitchEngine.h"
#include <cstdio>
#include <functional>
static const double sr = 48000, tau = 6.283185307179586;
static int fails = 0;
static void check (bool ok, const char* what, double got, const char* unit) { std::printf ("%s %-66s %8.2f %s\n", ok ? "ok  " : "FAIL", what, got, unit); if (! ok) ++fails; }
static std::vector<float> render (int mode, double st, std::function<double (long)> src, double secs, std::function<void (PitchEngine&, double)> each = {})
{
    PitchEngine e; e.setShift (st); e.prepare (sr, 2, 256, mode); std::vector<float> o; long t = 0;
    const long total = (long) (secs * sr) + e.latency();
    while (t < total) { float a[256], b[256]; for (int i = 0; i < 256; ++i) a[i] = b[i] = (float) src (t + i); if (each) each (e, (double) t / sr); float* io[2] = { a, b }; e.process (io, 2, 256); o.insert (o.end(), a, a + 256); t += 256; }
    return { o.begin() + e.latency(), o.end() };
}
// energy that is not on any of the expected notes, dB under the whole
static double residue (const std::vector<float>& x, const std::vector<double>& notes, double width)
{
    const int n = 32768; signalsmith::linear::RealFFT<float> fft; fft.resize (n); std::vector<float> w (n); std::vector<std::complex<float>> f (n / 2);
    for (int i = 0; i < n; ++i) w[(size_t) i] = x[(size_t) (i + 48000)] * (float) (0.5 - 0.5 * std::cos (tau * i / n));
    fft.fft (w.data(), f.data()); double all = 1e-20, out = 1e-20;
    for (int b = 8; b < n / 2; ++b) { const double hz = b * sr / n, e = std::norm (f[(size_t) b]); all += e; bool on = false; for (double q : notes) on = on || std::abs (hz - q) < width; if (! on) out += e; }
    return 10 * std::log10 (out / all);
}
int main()
{
    char s[128];
    const std::vector<double> tones { 220, 277.18, 329.63, 440 }, low { 82.41, 110, 130.81, 164.81 };
    std::vector<double> dense; for (double f : low) for (int h = 1; h < 12; ++h) dense.push_back (f * h);
    for (double st : { -5.0, -12.0, 5.0, 12.0 })
    {
        const double r = std::pow (2, st / 12); double got[2][2];
        for (int k = 0; k < 2; ++k) for (int m : { 1, 2 })
        {
            const auto& set = k == 0 ? tones : dense; std::vector<double> want; for (double f : set) want.push_back (f * r);
            got[k][m - 1] = residue (render (m, st, [&] (long t) { double y = 0; for (size_t i = 0; i < set.size(); ++i) y += std::sin (tau * set[i] * (double) t / sr + (double) (i * i)) / (k == 0 ? 1.0 : 1.0 + (double) (i % 11)); return y * (k == 0 ? 0.12 : 0.08); }, 2.0), want, 5);
        }
        std::snprintf (s, 128, "%+.0f st, chord of pure tones: residue in HQ (LIVE %.1f)", st, got[0][1]); check (got[0][0] < -35 && got[0][0] < got[0][1] - 5, s, got[0][0], "dB");
        std::snprintf (s, 128, "%+.0f st, low dense chord: residue in HQ (LIVE %.1f)", st, got[1][1]); check (got[1][0] < got[1][1] - 4, s, got[1][0], "dB");
    }
    for (int m : { 1, 2 }) for (double st : { -12.0, -5.0, 5.0, 12.0 })
    {   // ten hits: each on its moment, as many out as in, same length
        auto o = render (m, st, [] (long t) { const long k = (t - 9600) % 19200; return t < 9600 || t > 9600 + 192000 ? 0.0 : 0.7 * std::sin (tau * 180 * (double) k / sr) * std::exp (-(double) k / 1800); }, 4.6);
        double worst = 0; int seen = 0; for (int h = 0; h < 10; ++h) { const long at = 9600 + h * 19200; double top = 0, before = 0; long rise = -1; for (long i = at - 4000; i < at + 6000; ++i) top = std::max (top, (double) std::abs (o[(size_t) i])); for (long i = at - 4000; i < at + 6000; ++i) if (std::abs (o[(size_t) i]) > 0.3 * top) { rise = i - at; break; } (void) before; if (top > 0.25) ++seen; worst = std::max (worst, std::abs ((double) rise) / sr * 1000); }
        std::snprintf (s, 128, "%s %+.0f st: ten hits stay ten, furthest from its moment", m == 1 ? "HQ" : "LIVE", st); check (seen == 10 && worst < (m == 1 ? 5 : 20), s, worst, "ms");
    }
    for (int m : { 2, 1, 0, 3 })
    {
        const char* n[] = { "FAST", "HQ", "LIVE", "DRUM" }; PitchEngine e; e.setShift (-5); e.prepare (sr, 2, 256, m); const double off = e.latency() * 1000 / sr; e.setFormant (0, true); e.setMode (m); const double on = e.latency() * 1000 / sr;
        std::snprintf (s, 128, "%s delay without KEEP VOICE %.1f ms, with it", n[m], off); check (m != 2 || (on == off && on <= 25.01), s, on, "ms");
        double kink = 0, top = 0; auto o = render (m, -5, [] (long t) { return 0.4 * std::sin (tau * 220 * (double) t / sr); }, 4.0, [&] (PitchEngine& q, double t) { q.setFormant (t > 2.5 ? 5 * std::sin (t * 9) : 0, ((int) (t * 6)) % 2 == 1); });
        for (size_t i = 14400; i < o.size(); ++i) { kink = std::max (kink, (double) std::abs (o[i] - 2 * o[i - 1] + o[i - 2])); top = std::max (top, (double) std::abs (o[i])); }
        std::snprintf (s, 128, "%s KEEP VOICE on and off, FORMANT moving: sharpest bend (peak %.2f)", n[m], top); check (kink < (m == 0 ? 0.4 : 0.01) && top < 0.8, s, kink, "");
    }
    std::printf (fails ? "%d FAILED\n" : "ALL OK\n", fails); return fails;
}
