#pragma once
#include <vector>
#include <array>
#include <cmath>
#include <cstdint>
#include <algorithm>

/*
    Tape-style varispeed on a live stream.

    Every incoming sample is written to a long circular "tape". A read head moves
    along it at the current speed, so pitch and duration change together, exactly
    like the SPEED knob of the REEL-X app (AudioBufferSourceNode.playbackRate).

    - Below 1x the read head falls behind the input (the sound gets longer).
    - Above 1x it first catches up. A live effect cannot play audio that has not
      arrived yet, so once there is no tape left TURBO takes over: the head hops
      back a few milliseconds, to the spot whose waveform matches best, and keeps
      running fast. The pitch stays up; only the duration stops changing.
    - Every jump of the head (turbo hop, loop, sync) is crossfaded: no clicks.
    - The head is kept kLatency samples behind the input so the 4-point
      interpolation always has real samples on both sides. That small fixed
      delay is reported to the host, which compensates it.
*/
class Varispeed
{
public:
    static constexpr int kLatency = 4;

    void prepare (double sampleRate, int numChannels, double maxLagSeconds = 120.0)
    {
        sr = sampleRate;
        channels = std::max (1, numChannels);
        const double wanted = sampleRate * maxLagSeconds;
        capacity = (int64_t) std::min (wanted, (double) (1 << 24));   // 16M samples per channel at most
        capacity = std::max<int64_t> (capacity, 1 << 16);
        tape.assign ((size_t) channels, std::vector<float> ((size_t) capacity, 0.0f));
        smoothCoef = 1.0 - std::exp (-1.0 / (0.03 * sampleRate));       // 30 ms glide, like the app
        fadeStep = 1.0 / std::max (1.0, 0.008 * sampleRate);             // 8 ms crossfade
        minHop = (int) (0.015 * sampleRate);
        maxHop = (int) (0.050 * sampleRate);
        window = (int) (0.012 * sampleRate);
        reset();
    }

    // Jump the read head back onto the input (transport start, loop jump, tempo grid)
    void resync()
    {
        if (writePos > 0 && (turbo || lagSamples() > 0.5)) jumpTo ((double) (writePos - kLatency));
        turbo = false;
    }

    void reset()
    {
        for (auto& c : tape) std::fill (c.begin(), c.end(), 0.0f);
        writePos = 0;
        readPos = -(double) kLatency;
        speed = targetSpeed;
        mainGain = 1.0;
        for (auto& v : old) v.gain = 0.0;
        turbo = false;
    }

    void setSpeed (double s) { targetSpeed = std::clamp (s, 0.25, 2.0); }

    // In-place processing of n samples on up to `channels` channel pointers
    void process (float* const* data, int numCh, int n)
    {
        const int ch = std::min (numCh, channels);
        for (int i = 0; i < n; ++i)
        {
            const int64_t w = writePos % capacity;
            for (int c = 0; c < ch; ++c)
                tape[(size_t) c][(size_t) w] = data[c][i];
            ++writePos;

            speed += (targetSpeed - speed) * smoothCoef;
            const double newest = (double) (writePos - kLatency);
            const double oldest = (double) (writePos - capacity + 2);

            readPos += speed;
            if (targetSpeed > 1.0005)
            {
                // room for the outgoing head to keep running during the crossfade
                const double margin = std::max (0.0, speed - 1.0) / fadeStep + 1.0;
                if (speed > 1.0 && mainGain >= 1.0 && newest - readPos < margin && writePos > maxHop + window * 2)
                {
                    const double from = readPos;
                    jumpTo (from - bestHop (from), speed);
                    turbo = true;
                }
            }
            else if (turbo)
            {
                if (targetSpeed < 0.9995) turbo = false;          // slowing down: normal tape again
                else if (speed < 1.004) { jumpTo (newest, speed); turbo = false; }                // back to 1x: exactly in time again
            }
            readPos = std::clamp (readPos, oldest, newest);

            float g0 = 1.0f;
            if (mainGain < 1.0)
            {
                const double next = std::min (1.0, mainGain + fadeStep);
                const double k = (1.0 - next) / (1.0 - mainGain);   // all heads always add up to 1
                for (auto& v : old)
                {
                    v.gain *= k;
                    v.pos = std::clamp (v.pos + v.speed, oldest, newest);
                }
                mainGain = next;
                g0 = (float) next;
            }

            for (int c = 0; c < ch; ++c)
            {
                const auto& t = tape[(size_t) c];
                float y = g0 * read (t, readPos);
                if (g0 < 1.0f)
                    for (const auto& v : old)
                        if (v.gain > 0.0) y += (float) v.gain * read (t, v.pos);
                data[c][i] = y;
            }
            // extra channels beyond what we store pass through unchanged
        }
    }

    // Seconds the sound currently runs behind the input (0 = in sync; turbo counts as in sync)
    double lagSeconds() const { return turbo ? 0.0 : std::max (0.0, lagSamples()) / sr; }
    double currentSpeed() const { return speed; }
    bool isTurbo() const { return turbo; }

private:
    struct Head { double pos = 0.0, speed = 1.0, gain = 0.0; };

    double lagSamples() const { return (double) (writePos - kLatency) - readPos; }

    float at (const std::vector<float>& t, int64_t k) const { return k < 0 ? 0.0f : t[(size_t) (k % capacity)]; }

    float read (const std::vector<float>& t, double pos) const
    {
        const double fl = std::floor (pos);
        const float frac = (float) (pos - fl);
        const int64_t i0 = (int64_t) fl;
        const float xm1 = at (t, i0 - 1), x0 = at (t, i0), x1 = at (t, i0 + 1), x2 = at (t, i0 + 2);
        // 4-point Hermite
        const float c1 = 0.5f * (x1 - xm1);
        const float c2 = xm1 - 2.5f * x0 + 2.0f * x1 - 0.5f * x2;
        const float c3 = 0.5f * (x2 - xm1) + 1.5f * (x0 - x1);
        return ((c3 * frac + c2) * frac + c1) * frac + x0;
    }

    // The head moves; where it was keeps sounding while it fades out
    // (alreadyMoved: how far this sample's step has moved the head before the jump)
    void jumpTo (double pos, double alreadyMoved = 0.0)
    {
        auto& slot = *std::min_element (old.begin(), old.end(), [] (const Head& a, const Head& b) { return a.gain < b.gain; });
        slot = { readPos - alreadyMoved, speed, mainGain };
        double sum = 0.0;
        for (auto& v : old) sum += v.gain;
        if (sum > 0.0) for (auto& v : old) v.gain /= sum;
        mainGain = 0.0;
        readPos = pos;
    }

    float mixAt (int64_t k) const
    {
        float s = 0.0f;
        for (const auto& t : tape) s += at (t, k);
        return s;
    }

    // How far back to hop so that the waveform continues smoothly (coarse search, then fine)
    int bestHop (double fromPos) const
    {
        const int64_t p = (int64_t) fromPos;
        auto score = [&] (int hop, int step)
        {
            double xy = 0.0, yy = 1e-9;
            for (int k = 0; k < window; k += step)
            {
                const double a = mixAt (p - k), b = mixAt (p - hop - k);
                xy += a * b;
                yy += b * b;
            }
            return xy / std::sqrt (yy);
        };
        const int coarse = std::max (1, (int) (sr / 12000.0));
        int best = maxHop;
        double bestScore = -1e30;
        for (int h = minHop; h <= maxHop; h += coarse)
            if (const double s = score (h, coarse); s > bestScore) { bestScore = s; best = h; }
        const int centre = best;
        bestScore = -1e30;
        for (int h = std::max (minHop, centre - coarse); h <= std::min (maxHop, centre + coarse); ++h)
            if (const double s = score (h, 1); s > bestScore) { bestScore = s; best = h; }
        return best;
    }

    std::vector<std::vector<float>> tape;
    std::array<Head, 4> old;
    int channels = 2, minHop = 720, maxHop = 2400, window = 576;
    int64_t capacity = 1 << 16;
    int64_t writePos = 0;
    double readPos = 0.0;
    double sr = 48000.0;
    double speed = 1.0, targetSpeed = 1.0, smoothCoef = 0.001;
    double mainGain = 1.0, fadeStep = 1.0 / 384.0;
    bool turbo = false;
};
