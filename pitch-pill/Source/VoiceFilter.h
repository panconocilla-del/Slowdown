#pragma once
#include <vector>
#include <cmath>
#include <cstdint>
#include <algorithm>
#include "TimeShifter.h"

/*
    KEEP VOICE and FORMANT for LIVE, with no delay of its own.

    Shifting a voice drags its resonances (the shape of the mouth) along with the note. Linear
    prediction describes that shape with a short filter: one undoes the shape that came out,
    another puts back the one that went in, or that one made bigger or smaller. Both are measured
    around the moment that is sounding, on the 25 ms that the shifter holds back anyway, so
    nothing has to wait. The filters are lattices: moving them smoothly can never make them ring away.
*/
class VoiceFilter
{
public:
    void prepare (double sampleRate, int numChannels, int shifterDelay)
    {
        sr = sampleRate;
        channels = std::max (1, numChannels);
        delay = shifterDelay;
        order = std::clamp ((int) (56.0 * sr / 48000.0), 48, kMost);
        every = (int) (0.005 * sr);
        size = 1;
        while (size < delay * 6) size *= 2;
        ring.assign ((size_t) size, 0.0f);
        grain.assign ((size_t) (0.036 * sr) + 2, 0.0f);
        lagWindow.resize ((size_t) order + 1);
        for (int i = 0; i <= order; ++i) lagWindow[(size_t) i] = std::exp (-0.5 * std::pow (2 * 3.14159265358979 * 60.0 * i / sr, 2.0));   // 60 Hz wide: the mouth, not the note
        for (auto* v : { &from, &to, &fromStep, &toStep }) v->assign ((size_t) order, 0.0f);
        state.assign ((size_t) channels, {});
        reset();
    }
    void reset()
    {
        std::fill (ring.begin(), ring.end(), 0.0f);
        for (auto* v : { &from, &to, &fromStep, &toStep }) std::fill (v->begin(), v->end(), 0.0f);
        for (auto& s : state) s = {};
        pos = size;
        until = 0;
        powerIn = powerOut = 0;
    }
    // before the shifter runs: the untouched input
    void feed (const float* const* in, int numCh, int n)
    {
        for (int i = 0; i < n; ++i)
        {
            float m = 0;
            for (int c = 0; c < numCh; ++c) m += in[c][i];
            ring[(size_t) ((pos + i) & (size - 1))] = m;
        }
    }
    bool ready() const { return worked > (int) (0.02 * sr); }      // the filters have settled
    void skip (int n) { pos += n; resting = true; }      // not in use: only keep the clock
    // after it. carried: what the shift did to the shape. wanted: 1 = as it went in, more = a smaller mouth
    void process (float* const* io, int numCh, int n, const TimeShifter& shifter, double carried, double wanted)
    {
        if (resting) { for (auto& q : state) q = {}; for (auto* v : { &from, &to, &fromStep, &toStep }) std::fill (v->begin(), v->end(), 0.0f); until = 0; powerIn = powerOut = 0; resting = false; worked = 0; }
        const float fall = (float) (1.0 / (0.02 * sr)), rise = (float) (1.0 / (0.002 * sr));     // quick upwards: a hit after silence must not come out loud
        for (int i = 0; i < n; ++i)
        {
            if (--until <= 0) { until = every; measure (shifter, i, n - 1 - i, carried, wanted); }
            for (int k = 0; k < order; ++k) { from[(size_t) k] += fromStep[(size_t) k]; to[(size_t) k] += toStep[(size_t) k]; }
            float before = 0, after = 0;
            for (int c = 0; c < numCh; ++c)
            {
                const float x = io[c][i];
                const float y = shape (state[(size_t) c], flatten (state[(size_t) c], x));
                before += x * x;
                after += y * y;
                io[c][i] = y;
            }
            powerIn += (before - powerIn) * (before > powerIn ? rise : fall);
            powerOut += (after - powerOut) * (after > powerOut ? rise : fall);
            const float g = std::clamp (std::sqrt ((powerIn + 1.0e-9f) / (powerOut + 1.0e-9f)), 0.02f, 16.0f);
            for (int c = 0; c < numCh; ++c) io[c][i] *= g;
        }
        pos += n;
        worked = std::min (worked + n, 1 << 24);
    }

private:
    static constexpr int kMost = 96;
    struct State { float a[kMost + 1] = {}, b[kMost + 1] = {}; };

    // whitening lattice: takes away the shape in 'from'
    float flatten (State& s, float f) const
    {
        float g = f;
        for (int k = 0; k < order; ++k)
        {
            const float was = s.a[k], q = from[(size_t) k];
            s.a[k] = g;
            g = was + q * f;
            f = f + q * was;
        }
        return f;
    }
    // its inverse: puts on the shape in 'to'
    float shape (State& s, float f) const
    {
        for (int k = order - 1; k >= 0; --k)
        {
            const float q = to[(size_t) k];
            f -= q * s.b[k];
            s.b[k + 1] = s.b[k] + q * f;
        }
        s.b[0] = f;
        return f + 1.0e-20f;
    }

    // the shapes around the moment that sample i of this block brings out
    void measure (const TimeShifter& shifter, int i, int still, double carried, double wanted)
    {
        const double centre = (double) (pos + i - delay);
        reflect (wanted, still, to, toStep, [&] (double away)
        {
            const double p = centre + away, fl = std::floor (p);
            const auto at = (int64_t) fl;
            const auto f = (float) (p - fl);
            return ring[(size_t) (at & (size - 1))] * (1 - f) + ring[(size_t) ((at + 1) & (size - 1))] * f;
        });
        reflect (carried, still, from, fromStep, [&] (double away) { return shifter.heard (away - still); });
    }

    template <class Read>
    void reflect (double speed, int still, std::vector<float>& k, std::vector<float>& step, Read&& sound)
    {
        // as far as the sound has arrived on one side, the same on the other
        const int half = (int) std::min ((double) (grain.size() / 2 - 1), (delay + still - 10) / std::max (0.25, speed));
        float last = 0;
        for (int i = -half; i <= half; ++i)
        {
            const float x = sound (speed * i);
            grain[(size_t) (i + half)] = (x - 0.95f * last) * (float) (0.5 + 0.5 * std::cos (3.14159265358979 * i / (half + 1)));
            last = x;
        }
        const int n = 2 * half + 1;
        double r[kMost + 1];
        for (int l = 0; l <= order; ++l)
        {
            float s[4] = {};
            int i = l;
            for (; i + 3 < n; i += 4) for (int q = 0; q < 4; ++q) s[q] += grain[(size_t) (i + q)] * grain[(size_t) (i + q - l)];
            for (; i < n; ++i) s[0] += grain[(size_t) i] * grain[(size_t) (i - l)];
            r[l] = ((double) s[0] + s[1] + s[2] + s[3]) * lagWindow[(size_t) l];
        }
        r[0] = r[0] * 1.0002 + 1.0e-8 * n;
        double a[kMost + 1] = { 1.0 }, e = r[0];
        for (int i = 1; i <= order; ++i)
        {
            double sum = r[i];
            for (int j = 1; j < i; ++j) sum += a[j] * r[i - j];
            const double q = std::clamp (-sum / e, -0.996, 0.996);
            double t[kMost + 1];
            for (int j = 1; j < i; ++j) t[j] = a[j] + q * a[i - j];
            for (int j = 1; j < i; ++j) a[j] = t[j];
            a[i] = q;
            e *= 1 - q * q;
            step[(size_t) i - 1] = ((float) q - k[(size_t) i - 1]) / (float) every;
        }
    }

    std::vector<float> ring, grain, from, to, fromStep, toStep;
    std::vector<double> lagWindow;
    std::vector<State> state;
    double sr = 48000;
    int channels = 2, delay = 1200, order = 40, every = 240, until = 0, worked = 0;
    float powerIn = 0, powerOut = 0;
    bool resting = true;
    int64_t size = 1, pos = 0;
};
