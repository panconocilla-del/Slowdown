#pragma once
#include <vector>
#include <array>
#include <cmath>
#include <cstdint>
#include <algorithm>

/*
    Pitch shift in the time domain, made for a voice, a bass or a lead.

    The sound is read back slower (lower) or faster (higher), like tape, and every few
    milliseconds the read head hops by a whole number of waveform periods to stay in time.
    The waveform is never taken apart, so low shifts keep their body, level and attack.
*/
class TimeShifter
{
public:
    void prepare (double sampleRate, int numChannels, double latencySeconds, double maxHopSeconds, double windowSeconds)
    {
        sr = sampleRate;
        channels = std::max (1, numChannels);
        delay = (int) (latencySeconds * sr);
        maxHop = (int) (maxHopSeconds * sr);
        minHop = (int) (0.0025 * sr);
        window = (int) (windowSeconds * sr);          // half of the span compared around the splice
        guard = (int) (0.002 * sr);
        quickUp = (float) (1.0 / (0.0004 * sr));
        quickDown = (float) (1.0 / (0.004 * sr));
        slowRate = (float) (1.0 / (0.03 * sr));
        size = 1;
        while (size < delay * 2 + maxHop * 4 + window * 4 + 8192) size *= 2;
        ring.assign ((size_t) channels, std::vector<float> ((size_t) size, 0.0f));
        mono.assign ((size_t) size, 0.0f);
        for (auto& b : bank) b.state.assign ((size_t) channels, {});
        blendStep = (float) (1.0 / (0.012 * sr));
        buildSinc();
        reset();
    }

    void reset()
    {
        for (auto& c : ring) std::fill (c.begin(), c.end(), 0.0f);
        std::fill (mono.begin(), mono.end(), 0.0f);
        for (auto& b : bank) for (auto& c : b.state) c = {};
        blend = 1.0f;
        writePos = size;
        attacks.fill (-1000000);
        quick = slow = 0;
        pos = old = (double) (writePos - delay - 1);
        fade = 1.0;
    }

    void setRatio (double r) { target = r; }
    void snapRatio() { now = target; }
    int latency() const { return delay; }
    // the sound being shifted (all channels, filtered as it is read), samples away from the moment now coming out
    float heard (double away) const { return read (mono, (double) (writePos - 1 - delay) + away); }

    void process (float* const* io, int numCh, int n)
    {
        const int ch = std::min (numCh, channels);
        const double glide = 1.0 - std::exp (-1.0 / (0.005 * sr));
        if (blend >= 1.0f) setLowPass();
        for (int i = 0; i < n; ++i)
        {
            const auto w = (size_t) (writePos & (size - 1));
            float m = 0;
            for (int c = 0; c < ch; ++c)
            {
                float x = io[c][i];
                x = blend < 1.0f ? bank[1].run (x, c) * (1.0f - blend) + bank[0].run (x, c) * blend : bank[0].run (x, c);
                ring[(size_t) c][w] = x;
                m += x;
            }
            mono[w] = m;
            ++writePos;
            if (blend < 1.0f) blend = std::min (1.0f, blend + blendStep);

            // attacks (a drum, a plucked note): the splices must neither swallow nor repeat them
            const float mag = std::abs (m);
            quick += (mag - quick) * (mag > quick ? quickUp : quickDown);
            slow += (mag - slow) * slowRate;
            if (quick > slow * 5.0f + 0.01f && writePos - lastAttack() > (int64_t) (0.05 * sr))
            {
                attacks[(size_t) nextAttack] = writePos - (int64_t) (0.0015 * sr);
                nextAttack = (nextAttack + 1) % (int) attacks.size();
            }

            now += (target - now) * glide;
            if (std::abs (target - now) < 1.0e-6) now = target;
            pos += now;
            old += now;
            const double lag = (double) (writePos - 1) - pos;
            if (fade >= 1.0)
            {
                if (now == 1.0) { if (std::abs (lag - delay) > 1.0e-6) { match = 0; startFade ((double) (writePos - 1 - delay), 0.010); } }
                else if (now < 1.0 && lag > delay + maxHop * 0.5) hop (+1, lag < delay + maxHop * 0.65);
                else if (now > 1.0 && lag < delay - maxHop * 0.5) hop (-1, false);
            }

            float a = 1.0f, b = 0.0f;
            if (fade < 1.0)
            {
                fade = std::min (1.0, fade + step);
                a = (float) (0.5 - 0.5 * std::cos (3.14159265358979 * fade));
                b = 1.0f - a;
                // unlike material would dip in the middle of the splice: hold its power
                const float g = 1.0f / std::sqrt (a * a + b * b + 2.0f * a * b * std::max (0.0f, match));
                a *= g;
                b *= g;
            }
            for (int c = 0; c < ch; ++c)
            {
                float y = a * read (ring[(size_t) c], pos);
                if (b > 0.0f) y += b * read (ring[(size_t) c], old);
                io[c][i] = y;
            }
        }
    }

private:
    static constexpr int kTaps = 16, kPhases = 256;

    // Windowed-sinc interpolation: reading slowly with a cheaper one adds a harsh, metallic haze
    void buildSinc()
    {
        sinc.resize ((size_t) ((kPhases + 1) * kTaps));
        for (int p = 0; p <= kPhases; ++p)
        {
            double sum = 0;
            for (int k = 0; k < kTaps; ++k)
            {
                const double x = (double) (k - kTaps / 2 + 1) - (double) p / kPhases, u = x / (kTaps / 2.0);
                const double s = std::abs (x) < 1e-9 ? 1.0 : std::sin (3.14159265358979 * x * 0.94) / (3.14159265358979 * x * 0.94);
                const double win = std::abs (u) >= 1 ? 0.0 : 0.42 + 0.5 * std::cos (3.14159265358979 * u) + 0.08 * std::cos (2 * 3.14159265358979 * u);
                sinc[(size_t) (p * kTaps + k)] = (float) (s * win);
                sum += s * win;
            }
            for (int k = 0; k < kTaps; ++k) sinc[(size_t) (p * kTaps + k)] /= (float) sum;
        }
    }

    float read (const std::vector<float>& r, double p) const
    {
        const double fl = std::floor (p);
        const auto i = (int64_t) fl;
        const double ph = (p - fl) * kPhases;
        if (ph == 0.0) return r[(size_t) (i & (size - 1))];
        const int q = (int) ph;
        const auto f = (float) (ph - q);
        const float* s0 = &sinc[(size_t) (q * kTaps)];
        const float* s1 = s0 + kTaps;
        float y = 0;
        for (int k = 0; k < kTaps; ++k)
            y += r[(size_t) ((i + k - kTaps / 2 + 1) & (size - 1))] * (s0[k] + f * (s1[k] - s0[k]));
        return y;
    }

    // Shifting up would fold the top octaves back down: remove them first
    struct Coef { double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0; };
    struct State { double z1 = 0, z2 = 0; float run (float x, const Coef& c) { const double y = c.b0 * x + z1; z1 = c.b1 * x - c.a1 * y + z2; z2 = c.b2 * x - c.a2 * y; return (float) y; } };
    struct Bank
    {
        std::array<Coef, 4> coef;
        std::vector<std::array<State, 4>> state;
        double cut = 0;                               // the ratio it was made for, 0 = open
        float run (float x, int c) { if (cut > 0) for (size_t s = 0; s < 4; ++s) x = state[(size_t) c][s].run (x, coef[s]); return x; }
    };
    // A jump of an octave needs another filter at once: the old one hands over in 12 ms, or it clicks
    void setLowPass()
    {
        const double want = target > 1.02 ? target : 0.0;
        if (want == bank[0].cut) return;
        std::swap (bank[0], bank[1]);
        blend = 0.0f;
        bank[0].cut = want;
        if (want == 0.0) return;
        for (size_t c = 0; c < bank[0].state.size(); ++c) bank[0].state[c] = bank[1].cut > 0 ? bank[1].state[c] : std::array<State, 4> {};
        const double w = 2 * 3.14159265358979 * std::min (0.45, 0.44 / target), cw = std::cos (w), sw = std::sin (w);
        static constexpr double q[4] = { 0.5098, 0.6013, 0.9000, 2.5629 };   // 8th-order Butterworth
        for (int s = 0; s < 4; ++s)
        {
            const double al = sw / (2 * q[s]), a0 = 1 + al;
            bank[0].coef[(size_t) s] = { (1 - cw) / 2 / a0, (1 - cw) / a0, (1 - cw) / 2 / a0, -2 * cw / a0, (1 - al) / a0 };
        }
    }

    void startFade (double newPos, double seconds)
    {
        old = pos;
        pos = newPos;
        fade = 0.0;
        step = 1.0 / (seconds * sr);
    }

    // Hop to where the waveform continues this one best (coarse search, then exact)
    void hop (int dir, bool canWait)
    {
        const auto p = (int64_t) pos;
        int limit = maxHop;
        for (const auto a : attacks)
        {
            const auto away = (int) std::clamp<int64_t> ((a - p) * dir, -1, maxHop + 1);
            if (dir > 0 && away >= 0 && away <= maxHop)
            {
                if (away - guard < minHop) { if (canWait) return; }        // play it first, hop afterwards
                else limit = std::min (limit, away - guard);
            }
            if (dir < 0 && away >= 0 && away <= maxHop && away - guard >= minHop) limit = std::min (limit, away - guard);
        }
        // compare only sound that has already arrived, and always land back inside the working range:
        // otherwise it can settle into a run of tiny hops, out of tune
        const auto lag = (int) (writePos - 1 - p);
        const int ahead = std::clamp (dir > 0 ? lag - maxHop : lag, 0, window);
        const int shortest = dir > 0 ? minHop : std::clamp (delay - maxHop / 2 - lag + minHop, minHop, std::max (minHop, limit - 8));
        const int coarse = std::max (1, (int) (sr / 16000.0));
        auto score = [&] (int h, int st)
        {
            double xy = 0, xx = 1e-9, yy = 1e-9;
            for (int k = -window; k < ahead; k += st)
            {
                const double x = mono[(size_t) ((p + k) & (size - 1))], y = mono[(size_t) ((p + dir * h + k) & (size - 1))];
                xy += x * y;
                xx += x * x;
                yy += y * y;
            }
            return xy / std::sqrt (xx * yy);
        };
        int best = limit / 2;
        double top = -2;
        for (int h = shortest; h <= limit; h += coarse)
            if (const double s = score (h, coarse) + 0.04 * h / maxHop; s > top) { top = s; best = h; }   // same match: fewer, longer hops
        const int mid = best;
        top = -2;
        for (int h = std::max (shortest, mid - coarse); h <= std::min (limit, mid + coarse); ++h)
            if (const double s = score (h, 1); s > top) { top = s; best = h; }
        match = (float) top;
        const double e1 = score (best - 1, 1), e2 = score (best + 1, 1), den = e1 - 2 * top + e2;
        const double exact = best + (den < -1e-12 ? std::clamp (0.5 * (e1 - e2) / den, -0.5, 0.5) : 0.0);
        double fadeTime = std::clamp (exact / sr * 0.6, 0.004, 0.012);
        if (now > 1.0)
        {   // shifting up, the outgoing head runs towards the present: it must fade out before it gets there
            const double room = (double) (writePos - 1) - pos - kTaps;
            fadeTime = std::max (0.0008, std::min (fadeTime, 0.9 * room / (now - 1.0) / sr));
        }
        startFade (pos + dir * exact, fadeTime);
    }

    int64_t lastAttack() const { return attacks[(size_t) ((nextAttack + (int) attacks.size() - 1) % (int) attacks.size())]; }

    std::array<int64_t, 8> attacks {};
    int nextAttack = 0, guard = 96;
    float quick = 0, slow = 0, quickUp = 0.1f, quickDown = 0.01f, slowRate = 0.001f;
    std::vector<std::vector<float>> ring;
    std::vector<float> mono, sinc;
    std::array<Bank, 2> bank;
    float blend = 1.0f, blendStep = 0.002f;
    double sr = 48000, pos = 0, old = 0, now = 1, target = 1, fade = 1, step = 0.01;
    float match = 1;
    int channels = 2, delay = 2400, maxHop = 1344, minHop = 120, window = 480;
    int64_t size = 1, writePos = 0;
};
