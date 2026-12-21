#pragma once
#include <vector>
#include <cmath>
#include <cstdint>
#include <algorithm>

/*
    Tape-style varispeed on a live stream.

    Every incoming sample is written to a long circular "tape". A read head moves
    along it at the current speed, so pitch and duration change together, exactly
    like the SPEED knob of the REEL-X app (AudioBufferSourceNode.playbackRate).

    - Below 1x the read head falls behind the input (the sound gets longer).
    - Above 1x it catches up again; once it reaches the input it stays there
      (a live effect cannot play audio that has not arrived yet).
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
        reset();
    }

    // Jump the read head back onto the input (transport start, loop jump)
    void resync()
    {
        readPos = (double) (writePos - kLatency);
    }

    void reset()
    {
        for (auto& c : tape) std::fill (c.begin(), c.end(), 0.0f);
        writePos = 0;
        readPos = -(double) kLatency;
        speed = targetSpeed;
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
            readPos += speed;

            const double newest = (double) (writePos - kLatency);
            if (readPos > newest) readPos = newest;
            const double oldest = (double) (writePos - capacity + 2);
            if (readPos < oldest) readPos = oldest;

            const double fl = std::floor (readPos);
            const float frac = (float) (readPos - fl);
            const int64_t i0 = (int64_t) fl;

            for (int c = 0; c < ch; ++c)
            {
                const auto& t = tape[(size_t) c];
                auto at = [&] (int64_t k) -> float
                {
                    if (k < 0) return 0.0f;
                    return t[(size_t) (k % capacity)];
                };
                const float xm1 = at (i0 - 1), x0 = at (i0), x1 = at (i0 + 1), x2 = at (i0 + 2);
                // 4-point Hermite
                const float c1 = 0.5f * (x1 - xm1);
                const float c2 = xm1 - 2.5f * x0 + 2.0f * x1 - 0.5f * x2;
                const float c3 = 0.5f * (x2 - xm1) + 1.5f * (x0 - x1);
                data[c][i] = ((c3 * frac + c2) * frac + c1) * frac + x0;
            }
            // extra channels beyond what we store pass through unchanged
        }
    }

    // Seconds the sound currently runs behind the input (0 = in sync)
    double lagSeconds() const
    {
        const double lag = (double) (writePos - kLatency) - readPos;
        return std::max (0.0, lag) / sr;
    }

    double currentSpeed() const { return speed; }

private:
    std::vector<std::vector<float>> tape;
    int channels = 2;
    int64_t capacity = 1 << 16;
    int64_t writePos = 0;
    double readPos = 0.0;
    double sr = 48000.0;
    double speed = 1.0, targetSpeed = 1.0, smoothCoef = 0.001;
};
