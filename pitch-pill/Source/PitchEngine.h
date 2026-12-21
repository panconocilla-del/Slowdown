#pragma once
#include <signalsmith-stretch/signalsmith-stretch.h>
#include <vector>
#include <cmath>
#include <algorithm>

/*
    Pitch shift without changing duration (Signalsmith Stretch, MIT licence).
    FAST: short analysis blocks, low latency, good for vocals and leads.
    HQ:   long blocks, more latency, smoother on full mixes and bass.
*/
class PitchEngine
{
public:
    void prepare (double sampleRate, int numChannels, int maxBlock, bool hq)
    {
        sr = sampleRate;
        channels = std::max (1, numChannels);
        highQuality = hq;
        if (hq) stretch.presetDefault (channels, (float) sampleRate);
        else    stretch.configure (channels, (int) (sampleRate * 0.05), (int) (sampleRate * 0.0125));
        stretch.reset();
        scratch.assign ((size_t) channels, std::vector<float> ((size_t) std::max (64, maxBlock), 0.0f));
        setShift (shift);
    }

    // total shift in semitones (cents included as fractions)
    void setShift (double semitones)
    {
        shift = semitones;
        stretch.setTransposeFactor ((float) std::pow (2.0, semitones / 12.0));
    }

    void process (float* const* io, int numCh, int n)
    {
        const int ch = std::min (numCh, channels);
        int done = 0;
        while (done < n)
        {
            const int len = std::min (n - done, (int) scratch[0].size());
            in.assign ((size_t) channels, nullptr);
            out.assign ((size_t) channels, nullptr);
            for (int c = 0; c < channels; ++c)
            {
                auto& s = scratch[(size_t) c];
                const float* src = io[std::min (c, ch - 1)] + done;
                std::copy (src, src + len, s.begin());
                in[(size_t) c] = s.data();
                out[(size_t) c] = (c < ch) ? io[c] + done : s.data();
            }
            stretch.process (in.data(), len, out.data(), len);
            done += len;
        }
    }

    int latency() const { return stretch.inputLatency() + stretch.outputLatency(); }
    bool isHQ() const { return highQuality; }

private:
    signalsmith::stretch::SignalsmithStretch<float> stretch;
    std::vector<std::vector<float>> scratch;
    std::vector<float*> in, out;
    double sr = 48000, shift = 0;
    int channels = 2;
    bool highQuality = true;
};
