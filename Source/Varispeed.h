#pragma once
#include <vector>
#include <array>
#include <cmath>
#include <cstdint>
#include <algorithm>
#include "../pitch-pill/Source/TimeShifter.h"

/*
    Tape-style varispeed on a live stream.

    Every incoming sample is written to a long circular "tape". A read head moves
    along it at the current speed, so pitch and duration change together, exactly
    like the SPEED knob of the REEL-X app (AudioBufferSourceNode.playbackRate).

    - Below 1x the read head falls behind the input (the sound gets longer).
    - Above 1x it first catches up. A live effect cannot play audio that has not
      arrived yet, so once there is no tape left TURBO takes over: the same pitch
      shifter as in PITCH PILL, in time with the song. The pitch stays up; only the
      duration stops changing.
    - Every change of head (turbo, loop, sync) is crossfaded: no clicks.
    - Everything runs latency() samples behind the input (25 ms): the turbo looks that
      far ahead to keep hits whole. It is reported to the host, which compensates it.
*/
class Varispeed
{
public:
    int latency() const { return delay; }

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
        fast.prepare (sampleRate, channels, 0.025, 0.028, 0.010);
        delay = fast.latency();
        ahead.assign ((size_t) channels, std::vector<float> ((size_t) kChunk, 0.0f));
        reset();
    }

    // Jump the read head back onto the input (transport start, loop jump, tempo grid)
    void resync()
    {
        if (turbo || writePos == 0 || lagSamples() <= 0.5) return;      // the turbo is always in time
        if (targetSpeed > 1.0005) turbo = true;
        else jumpTo ((double) (writePos - 1 - delay));
    }

    // The same, when what is arriving now (or that many samples later) reaches the output.
    // The crossfade ends right there, so that a hit on the beat comes out whole
    void resyncWhenHeard (int samplesFromNow = 0) { pending = std::max (0, samplesFromNow + delay - (int) std::ceil (1.0 / fadeStep)); }

    void reset()
    {
        pending = -1;
        for (auto& c : tape) std::fill (c.begin(), c.end(), 0.0f);
        writePos = 0;
        readPos = -1.0 - (double) delay;
        speed = targetSpeed;
        mainGain = 1.0;
        for (auto& v : old) v.gain = 0.0;
        turbo = false;
        turboGain = 0.0;
        fast.setRatio (std::max (1.0, targetSpeed));
        fast.reset();
    }

    void setSpeed (double s) { targetSpeed = std::clamp (s, 0.25, 2.0); }

    // In-place processing of n samples on up to `channels` channel pointers
    void process (float* const* data, int numCh, int n)
    {
        const int ch = std::min (numCh, channels);
        for (int done = 0; done < n; done += kChunk)
        {
            float* part[2] = {};
            for (int c = 0; c < ch && c < 2; ++c) part[c] = data[c] + done;
            run (part, std::min (ch, 2), std::min (kChunk, n - done));
        }
    }

    // Seconds the sound currently runs behind the input (0 = in sync; turbo counts as in sync)
    double lagSeconds() const { return turbo ? 0.0 : std::max (0.0, lagSamples()) / sr; }
    double currentSpeed() const { return speed; }
    bool isTurbo() const { return turbo; }

private:
    void run (float* const* data, int ch, int n)
    {
        // the turbo listens all the time, so that it can take over at any moment
        float* f[2] = {};
        for (int c = 0; c < ch; ++c) { f[c] = ahead[(size_t) c].data(); std::copy_n (data[c], n, f[c]); }
        fast.setRatio (std::max (1.0, targetSpeed));
        fast.process (f, ch, n);
        for (int i = 0; i < n; ++i)
        {
            if (pending >= 0 && pending-- == 0) resync();
            const int64_t w = writePos % capacity;
            for (int c = 0; c < ch; ++c)
                tape[(size_t) c][(size_t) w] = data[c][i];
            ++writePos;

            speed += (targetSpeed - speed) * smoothCoef;
            const double newest = (double) (writePos - 1 - delay);
            const double oldest = (double) (writePos - capacity + 2);

            readPos += speed;
            if (! turbo && targetSpeed > 1.0005 && readPos >= newest) turbo = true;       // no tape left
            else if (turbo && (targetSpeed < 0.9995 || (targetSpeed <= 1.0005 && speed < 1.004)))
            {   // back to the tape, exactly in time
                turbo = false;
                if (turboGain < 1.0) jumpTo (newest);
                else { readPos = newest; mainGain = 1.0; }
            }
            if (! turbo) readPos = std::min (readPos, newest);
            // two minutes behind: the tape is full. Go back to now, gently, rather than fall off its end
            if (! turbo && speed < 1.0 && mainGain >= 1.0 && readPos < oldest + 2.0 / fadeStep) jumpTo (newest);
            // while it hands over to the turbo the tape may run on: 25 ms of it are already there
            readPos = std::clamp (readPos, oldest, (double) writePos - 3.0);
            turboGain = std::clamp (turboGain + (turbo ? fadeStep : -fadeStep), 0.0, 1.0);

            float g0 = 1.0f;
            if (mainGain < 1.0)
            {
                const double next = std::min (1.0, mainGain + fadeStep);
                const double k = (1.0 - next) / (1.0 - mainGain);   // all heads always add up to 1
                for (auto& v : old)
                {
                    v.gain *= k;
                    v.pos = std::clamp (v.pos + v.speed, oldest, (double) writePos - 3.0);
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
                const float t1 = (float) turboGain;
                data[c][i] = y * (1.0f - t1) + ahead[(size_t) c][(size_t) i] * t1;
            }
            // extra channels beyond what we store pass through unchanged
        }
    }

    struct Head { double pos = 0.0, speed = 1.0, gain = 0.0; };

    double lagSamples() const { return (double) (writePos - 1 - delay) - readPos; }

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
    void jumpTo (double pos)
    {
        auto& slot = *std::min_element (old.begin(), old.end(), [] (const Head& a, const Head& b) { return a.gain < b.gain; });
        slot = { readPos, speed, mainGain };
        double sum = 0.0;
        for (auto& v : old) sum += v.gain;
        if (sum > 0.0) for (auto& v : old) v.gain /= sum;
        mainGain = 0.0;
        readPos = pos;
    }

    static constexpr int kChunk = 256;
    TimeShifter fast;
    std::vector<std::vector<float>> ahead;
    double turboGain = 0.0;
    std::vector<std::vector<float>> tape;
    std::array<Head, 4> old;
    int channels = 2, delay = 1200, pending = -1;
    int64_t capacity = 1 << 16;
    int64_t writePos = 0;
    double readPos = 0.0;
    double sr = 48000.0;
    double speed = 1.0, targetSpeed = 1.0, smoothCoef = 0.001;
    double mainGain = 1.0, fadeStep = 1.0 / 384.0;
    bool turbo = false;
};
