#pragma once
#include <signalsmith-stretch/signalsmith-stretch.h>
#include <vector>
#include <array>
#include <complex>
#include <cmath>
#include <cstdint>
#include <algorithm>

/*
    HQ: pitch shift for chords and full mixes, in two halves split at 1.5 kHz.

    Below it are the notes. Grains of the input are read slower or faster, which moves their
    pitch exactly: harmonics are never placed between two bins of a spectrum, the cause of the
    roughness that chords had. Each grain has to go on where the last one was, so every harmonic
    is turned, as a block with its neighbours, to the phase it would have reached: the grain one
    step earlier in the same reading says how far that is. A steady note comes out as it went in.
    An attack starts everything afresh: one grain is centred on it and none reaches across it.

    Above it are attacks, breath and shine, where Signalsmith Stretch keeps time better.
*/
class GrainShifter      // the lower half. Runs at a low sample rate: there is nothing up there for it
{
public:
    void prepare (double sampleRate, int numChannels, int delaySamples, double bandFrom, double bandTo)
    {
        sr = sampleRate;
        channels = std::max (1, numChannels);
        delay = delaySamples;
        lowEdge = bandFrom;
        highEdge = bandTo;
        hop = std::max (16, (int) (0.0125 * sr));
        size = (int) Fft::fastSizeAbove ((size_t) (0.21 * sr));
        size += size % 2;
        bins = size / 2;
        fft.resize ((size_t) size);
        ringSize = 1;
        while (ringSize < delay * 6 + 8 * hop) ringSize *= 2;
        ring.assign ((size_t) channels, std::vector<float> ((size_t) ringSize));
        out.assign ((size_t) channels, std::vector<float> ((size_t) ringSize));
        weight.assign ((size_t) ringSize, 0.0f);
        read.assign ((size_t) (size + hop + 4), 0.0f);
        time.assign ((size_t) size, 0.0f);
        window.assign ((size_t) size, 0.0f);
        open.assign (read.size(), 0.0f);
        edge = std::max (4, (int) (0.0015 * sr));
        for (auto* v : { &now, &before, &last }) v->assign ((size_t) channels, std::vector<Complex> ((size_t) bins));
        energy.assign ((size_t) bins, 0.0f);
        peaks.assign ((size_t) bins, 0);
        buildSinc();
        reset();
    }
    void reset()
    {
        for (auto& c : ring) std::fill (c.begin(), c.end(), 0.0f);
        for (auto& c : out) std::fill (c.begin(), c.end(), 0.0f);
        for (auto& c : last) std::fill (c.begin(), c.end(), Complex {});
        std::fill (weight.begin(), weight.end(), 0.0f);
        pos = ringSize;
        next = pos + hop;
        lastCentre = pos;
        half = 0;
        attacks.fill (0);
        nextAttack = 0;
    }
    void setRatio (double r) { ratio = r; }
    void attack (int samplesAgo)
    {
        attacks[(size_t) nextAttack] = pos - 1 - samplesAgo;
        nextAttack = (nextAttack + 1) % (int) attacks.size();
    }
    // one sample of every channel, in and out
    void tick (const float* in, float* result)
    {
        const auto w = (size_t) (pos & (ringSize - 1));
        for (int c = 0; c < channels; ++c) ring[(size_t) c][w] = in[c];
        ++pos;
        if (pos - 1 - delay + reach() >= next) frame();
        const auto o = (size_t) ((pos - 1 - delay) & (ringSize - 1));
        const float g = weight[o] > 1.0e-3f ? 1.0f / weight[o] : 0.0f;
        for (int c = 0; c < channels; ++c) { result[c] = out[(size_t) c][o] * g; out[(size_t) c][o] = 0.0f; }
        weight[o] = 0.0f;
    }

private:
    using Complex = std::complex<float>;
    using Fft = signalsmith::linear::RealFFT<float>;
    static constexpr int kTaps = 8, kPhases = 512;

    void buildSinc()
    {
        sinc.resize ((size_t) (kTaps / 2 * kPhases + 2));
        for (size_t i = 0; i < sinc.size(); ++i)
        {
            const double x = (double) i / kPhases, u = std::min (1.0, x / (kTaps / 2.0)), pi = 3.14159265358979;
            const double s = x < 1e-9 ? 1.0 : std::sin (pi * x * 0.6) / (pi * x * 0.6);
            sinc[i] = (float) (0.6 * s * (0.42 + 0.5 * std::cos (pi * u) + 0.08 * std::cos (2 * pi * u)));
        }
    }
    // the input at a fractional place. It only holds the lower half, far from the top, so few taps do
    float at (const std::vector<float>& r, double p) const
    {
        const double fl = std::floor (p);
        const auto i = (int64_t) fl;
        const auto f = (float) (p - fl);
        float y = 0;
        for (int k = 1 - kTaps / 2; k <= kTaps / 2; ++k)
        {
            const float x = std::abs ((float) k - f) * (float) kPhases;
            const int q = (int) x;
            const float s0 = sinc[(size_t) q], s1 = sinc[(size_t) q + 1];
            y += r[(size_t) ((i + k) & (ringSize - 1))] * (s0 + (x - (float) q) * (s1 - s0));
        }
        return y;
    }

    // 38 ms each way, longer going down: low notes stand closer together
    int reach() const { return std::min ((int) (sr * std::min (0.1, 0.038 * std::pow (std::min (1.0, ratio), -0.9))), (int) (delay / (1.0 + ratio)) - kTaps); }

    void frame()
    {
        // As long a grain as the delay allows: it must be ready before its first sample is due,
        // and it can only look at sound that has arrived
        const int h = reach();
        if (h != half)
        {
            half = h;
            std::fill (window.begin(), window.end(), 0.0f);
            for (int i = -half; i <= half; ++i) window[(size_t) ((i + size) % size)] = (float) (0.5 + 0.5 * std::cos (3.14159265358979 * i / (half + 1)));
        }
        // the attacks on either side; if one lies before the next grain, that grain goes right on it
        int64_t centre = next, start = 0, end = INT64_MAX;
        for (const auto a : attacks) if (a > lastCentre && a < centre) centre = a;
        for (const auto a : attacks) { if (a <= centre) start = std::max (start, a); else end = std::min (end, a); }
        const bool fresh = start > lastCentre;
        const int step = (int) (centre - lastCentre);
        lastCentre = centre;
        next = centre + hop;
        auto side = [&] (double t)      // 1 between both attacks, 0 beyond them
        {
            const double a = start > 0 ? (t - (double) start) / edge + 1.0 : 1.0, b = end < INT64_MAX ? ((double) end - t) / edge : 1.0;
            return (float) std::clamp (std::min (a, b), 0.0, 1.0);
        };
        const bool cut = (double) centre - (double) start < ratio * (half + hop) + edge || (double) (end - centre) < ratio * (half + hop) + edge || centre - start < half + edge || end - centre < half + edge;
        for (int j = -half - step; j <= half; ++j) open[(size_t) (j + half + step)] = cut ? side ((double) centre + ratio * j) : 1.0f;
        for (int c = 0; c < channels; ++c)
        {
            for (int j = -half - step; j <= half; ++j)
            {
                const auto k = (size_t) (j + half + step);
                read[k] = open[k] > 0 ? open[k] * at (ring[(size_t) c], (double) centre + ratio * j) : 0.0f;
            }
            transform (step, now[(size_t) c]);
            transform (0, before[(size_t) c]);
        }
        if (fresh) last = now; else turn();
        const float scale = 1.0f / (float) size;
        const int64_t due = pos - 1 - delay;                    // anything earlier has already been played
        const int first = (int) std::max<int64_t> (-half, due - centre), soft = 4 * edge;
        // after a big jump down the grains grow, and the first ones start late: let those in gently
        auto enter = [&] (int j) { return first == -half || j - first >= soft ? 1.0f : (float) (j - first) / (float) soft; };
        for (int c = 0; c < channels; ++c)
        {
            fft.ifft (last[(size_t) c].data(), time.data());
            auto& o = out[(size_t) c];
            for (int j = first; j <= half; ++j)
            {
                const auto t = (size_t) ((j + size) % size);
                o[(size_t) ((centre + j) & (ringSize - 1))] += time[t] * window[t] * scale * enter (j) * (cut ? side ((double) (centre + j)) : 1.0f);
            }
        }
        for (int j = first; j <= half; ++j)
        {
            const float w = window[(size_t) ((j + size) % size)];
            weight[(size_t) ((centre + j) & (ringSize - 1))] += w * w * enter (j) * open[(size_t) (j + half + step)] * (cut ? side ((double) (centre + j)) : 1.0f);
        }
    }
    void transform (int offset, std::vector<Complex>& to)
    {
        std::fill (time.begin(), time.end(), 0.0f);
        for (int j = -half; j <= half; ++j) { const auto t = (size_t) ((j + size) % size); time[t] = read[(size_t) (j + half + offset)] * window[t]; }
        fft.fft (time.data(), to.data());
        to[0] = {};
        // keep the lower half only: a smooth edge, the mirror image of the filter in front of the upper one
        const double hz = sr / size / ratio;
        top = std::min (bins, (int) (highEdge / hz) + 1);
        for (int b = (int) (lowEdge / hz); b < top; ++b) if (b > 0) { const double x = std::clamp ((b * hz - lowEdge) / (highEdge - lowEdge), 0.0, 1.0); to[(size_t) b] *= (float) (0.5 + 0.5 * std::cos (3.14159265358979 * x)); }
        std::fill (to.begin() + top, to.end(), Complex {});
    }
    // Turn every harmonic, with the bins around it, to go on from the last grain
    void turn()
    {
        for (int b = 0; b < top; ++b) { float e = 0; for (int c = 0; c < channels; ++c) e += std::norm (now[(size_t) c][(size_t) b]); energy[(size_t) b] = e; }
        int found = 0;
        for (int b = 2; b < top - 2; ++b)
        {
            const float e = energy[(size_t) b];
            if (e > energy[(size_t) b - 1] && e >= energy[(size_t) b + 1] && e > energy[(size_t) b - 2] && e >= energy[(size_t) b + 2]) peaks[(size_t) found++] = b;
        }
        int from = 1;
        for (int k = 0; k < found; ++k)
        {
            const int p = peaks[(size_t) k];
            int to = top;
            if (k + 1 < found) { to = p + 1; for (int b = p + 1; b < peaks[(size_t) k + 1]; ++b) if (energy[(size_t) b] < energy[(size_t) to]) to = b; }
            Complex r {};
            for (int c = 0; c < channels; ++c)
                for (int b = std::max (from, p - 1); b <= std::min (to - 1, p + 1); ++b)
                    r += last[(size_t) c][(size_t) b] * std::conj (before[(size_t) c][(size_t) b]);
            const float m = std::abs (r);
            r = m > 1.0e-12f ? r / m : Complex { 1.0f, 0.0f };
            for (int c = 0; c < channels; ++c) for (int b = from; b < to; ++b) last[(size_t) c][(size_t) b] = now[(size_t) c][(size_t) b] * r;
            from = to;
        }
        if (found == 0) { last = now; return; }
        for (auto& c : last) std::fill (c.begin() + top, c.end(), Complex {});
    }

    Fft fft;
    std::vector<std::vector<float>> ring, out;
    std::array<int64_t, 16> attacks {};
    std::vector<float> open, weight, read, time, window, energy, sinc;
    std::vector<std::vector<Complex>> now, before, last;
    std::vector<int> peaks;
    double sr = 48000, ratio = 1;
    int channels = 2, delay = 7680, hop = 480, size = 8192, bins = 4096, half = 0, edge = 72, nextAttack = 0, top = 0;
    double lowEdge = 1000, highEdge = 1400;
    int64_t ringSize = 1, pos = 0, next = 0, lastCentre = 0;
};

// A delay line that can always be read in one straight run
struct Line
{
    std::vector<float> data;
    int64_t size = 1;
    void prepare (int64_t least) { size = 1; while (size < least) size *= 2; data.assign ((size_t) size * 2, 0.0f); }
    void clear() { std::fill (data.begin(), data.end(), 0.0f); }
    void put (int64_t at, float v) { const auto i = (size_t) (at & (size - 1)); data[i] = data[i + (size_t) size] = v; }
    float get (int64_t at) const { return data[(size_t) (at & (size - 1))]; }
    const float* from (int64_t at) const { return data.data() + (at & (size - 1)); }
};

// Both halves together. Every part is lined up to one delay
class HqShifter
{
public:
    void prepare (double sampleRate, int numChannels, int maxBlock)
    {
        sr = sampleRate;
        channels = std::max (1, numChannels);
        maxLen = maxBlock;
        upper.configure (channels, (int) (sr * 0.12), (int) (sr * 0.03), sr > 60000.0);     // at high rates its work is spread out: 30 ms later, no peaks
        every = std::max (1, (int) (sr / 22050.0));
        const double low = sr / every;
        down = lowPass (3000.0 / sr, (int) (sr * 0.0012));
        up = lowPass (11000.0 / sr, 6 * every);
        for (auto& v : up) v *= (float) every;
        // the split: linear phase, so that the halves meet again without a seam. Done down at the low rate
        const double pi = 3.14159265358979;
        const int half = (int) (0.0105 * low);
        split.assign ((size_t) half * 2 + 1, 0.0f);
        for (int i = 0; i <= half; ++i)
        {   // the impulse response of a raised-cosine edge from kFrom to kTo
            const double f = (kFrom + kTo) / 2, d = (kTo - kFrom) / 2, t = i / low, x = 4 * d * t;
            const double s = i == 0 ? 2 * f / low : std::sin (2 * pi * f * t) / (pi * i), roll = std::abs (x - 1) < 1e-6 ? pi / 4 : std::cos (2 * pi * d * t) / (1 - x * x);
            split[(size_t) (half + i)] = split[(size_t) (half - i)] = (float) (s * roll * (0.5 + 0.5 * std::cos (pi * i / (half + 1))));
        }
        const int filters = reach (down) + reach (up);
        splitDelay = filters + half * every;
        delay = splitDelay + upper.inputLatency() + upper.outputLatency();
        lower.prepare (low, channels, (delay - filters) / every, kFrom, kTo);
        spare = delay - filters - (delay - filters) / every * every;

        for (auto* v : { &ring, &lowIn, &lowSplit, &lowOut }) { v->resize ((size_t) channels); for (auto& l : *v) l.prepare (std::max ((size_t) splitDelay, down.size()) + 64); }
        for (auto* v : { &highIn, &highOut }) v->assign ((size_t) channels, std::vector<float> ((size_t) maxLen, 0.0f));
        in.assign ((size_t) channels, nullptr);
        out.assign ((size_t) channels, nullptr);
        a.assign ((size_t) channels, 0.0f);
        b = a;
        block = std::max (4, (int) (0.0015 * sr));
        whole = wholeWanted;
        reset();
    }
    void reset()
    {
        upper.reset();
        lower.reset();
        for (auto* v : { &ring, &lowIn, &lowSplit, &lowOut }) for (auto& l : *v) l.clear();
        pos = (int64_t) every << 20;
        level = sum = previous = 0;
        counted = quiet = 0;
        whole = wholeWanted;
    }
    int latency() const { return delay; }
    // keepFormants or a moved formant need the whole voice in one piece: then the upper engine takes it all
    void set (double newRatio, double formantFactor, bool keepFormants)
    {
        lower.setRatio (newRatio);
        upper.setTransposeFactor ((float) newRatio);
        upper.setFormantFactor ((float) formantFactor, keepFormants);
        wholeWanted = keepFormants || std::abs (formantFactor - 1.0) > 1.0e-4 ? 1.0f : 0.0f;
    }

    void process (const float* const* input, float* const* output, int n)
    {
        const float fade = (float) (1.0 / (0.02 * sr));
        for (int i = 0; i < n; ++i)
        {
            float m = 0;
            for (int c = 0; c < channels; ++c) { ring[(size_t) c].put (pos, input[c][i]); m += input[c][i]; }
            whole += std::clamp (wholeWanted - whole, -fade, fade);
            const bool both = whole < 1.0f;
            if (listen (m)) lower.attack ((block + block / 2 - reach (down)) / every);
            if ((pos + 1) % every == 0)
            {
                const int64_t q = pos / every;
                for (int c = 0; c < channels; ++c)
                {
                    const float v = dot (ring[(size_t) c].from (pos - (int64_t) down.size() + 1), down);
                    lowIn[(size_t) c].put (q, v);
                    a[(size_t) c] = both ? (1.0f - whole) * v : 0.0f;
                    lowSplit[(size_t) c].put (q, dot (lowIn[(size_t) c].from (q - (int64_t) split.size() + 1), split));
                }
                lower.tick (a.data(), b.data());
                for (int c = 0; c < channels; ++c) lowOut[(size_t) c].put (q, b[(size_t) c]);
            }
            for (int c = 0; c < channels; ++c)
            {
                const float dry = ring[(size_t) c].get (pos - splitDelay);
                highIn[(size_t) c][(size_t) i] = both ? dry - (1.0f - whole) * raised (lowSplit[(size_t) c], pos - reach (up)) : dry;
                output[c][i] = raised (lowOut[(size_t) c], pos - reach (up) - spare);
            }
            ++pos;
        }
        for (int c = 0; c < channels; ++c) { in[(size_t) c] = highIn[(size_t) c].data(); out[(size_t) c] = highOut[(size_t) c].data(); }
        upper.process (in.data(), n, out.data(), n);
        for (int c = 0; c < channels; ++c) for (int i = 0; i < n; ++i) output[c][i] += highOut[(size_t) c][(size_t) i];
    }

private:
    static constexpr double kFrom = 1260.0, kTo = 1760.0;

    static int reach (const std::vector<float>& h) { return (int) h.size() / 2; }
    static std::vector<float> lowPass (double cut, int half)
    {
        std::vector<float> h ((size_t) half * 2 + 1);
        const double pi = 3.14159265358979;
        double total = 0;
        for (int i = -half; i <= half; ++i)
        {
            const double u = (double) i / (half + 1), s = i == 0 ? 2 * cut : std::sin (2 * pi * cut * i) / (pi * i);
            h[(size_t) (i + half)] = (float) (s * (0.42 + 0.5 * std::cos (pi * u) + 0.08 * std::cos (2 * pi * u)));
            total += h[(size_t) (i + half)];
        }
        for (auto& v : h) v /= (float) total;
        return h;
    }
    static float dot (const float* x, const std::vector<float>& h)
    {
        float s[8] = {};
        const int n = (int) h.size();
        const float* c = h.data();
        int k = 0;
        for (; k + 8 <= n; k += 8) for (int q = 0; q < 8; ++q) s[q] += x[k + q] * c[k + q];
        for (; k < n; ++k) s[0] += x[k] * c[k];
        return s[0] + s[1] + s[2] + s[3] + s[4] + s[5] + s[6] + s[7];
    }
    // a low-rate line, back at the full rate. Its sample q was made at q * every + every - 1
    float raised (const Line& l, int64_t t) const
    {
        const int half = reach (up);
        const int64_t first = (t - half) / every - 1;
        float y = 0;
        for (int64_t q = first; ; ++q)
        {
            const int64_t away = q * every + every - 1 - t;
            if (away > half) break;
            if (away >= -half) y += up[(size_t) (away + half)] * l.get (q);
        }
        return y;
    }
    // Energy, mostly of the treble, in slices of 1.5 ms: an attack is a slice far above what was sounding
    bool listen (float m)
    {
        const float d = m - 0.95f * previous;
        previous = m;
        sum += d * d + 0.02f * m * m;
        ++quiet;
        if (++counted < block) return false;
        const float e = sum / (float) (block * channels);
        const bool hit = e > level * 30.0f + 1.0e-7f && quiet > (int) (0.05 * sr);
        if (hit) quiet = 0;
        level += (e - level) * (e > level ? 0.25f : 0.05f);
        sum = 0;
        counted = 0;
        return hit;
    }

    GrainShifter lower;
    signalsmith::stretch::SignalsmithStretch<float> upper;
    std::vector<Line> ring, lowIn, lowSplit, lowOut;
    std::vector<std::vector<float>> highIn, highOut;
    std::vector<float> split, down, up, a, b;
    std::vector<float*> in, out;
    double sr = 48000;
    int channels = 2, maxLen = 512, delay = 0, splitDelay = 0, every = 1, spare = 0, block = 72, counted = 0, quiet = 0;
    float level = 0, sum = 0, previous = 0, whole = 0, wholeWanted = 0;
    int64_t pos = 0;
};
