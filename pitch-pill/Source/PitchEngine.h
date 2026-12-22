#pragma once
#include <signalsmith-stretch/signalsmith-stretch.h>
#include <array>
#include <vector>
#include <cmath>
#include <algorithm>

/*
    Pitch shift without changing duration (Signalsmith Stretch, MIT licence).
    FAST: medium blocks, about 50 ms, good for vocals and leads.
    HQ:   long blocks, about 120 ms, smoother on full mixes and bass.
    LIVE: short blocks, about 35 ms, to sing or play through it; rougher on low notes.
    Blocks overlap 8 times: with 4, short blocks drifted up to half a semitone out of tune.

    All three engines are created up front, so changing mode never allocates on
    the audio thread. The dry signal is delayed to match, so MIX never phases.
*/
class PitchEngine
{
public:
    enum Mode { fast = 0, hq = 1, live = 2 };

    void prepare (double sampleRate, int numChannels, int maxBlock, int newMode)
    {
        sr = sampleRate;
        channels = std::max (1, numChannels);
        for (int m = 0; m < 3; ++m)
        {
            static constexpr double block[] = { 0.05, 0.12, 0.035 };
            stretch[(size_t) m].configure (channels, (int) (sr * block[m]), (int) (sr * block[m] / 8.0));
            stretch[(size_t) m].reset();
        }
        scratch.assign ((size_t) channels, std::vector<float> ((size_t) std::max (64, maxBlock), 0.0f));
        in.assign ((size_t) channels, nullptr);
        out.assign ((size_t) channels, nullptr);
        dry.assign ((size_t) channels, std::vector<float> ((size_t) (sr * 0.25) + 1, 0.0f));
        dryPos = 0;
        mode = std::clamp (newMode, 0, 2);
        fadeStep = (float) (1.0 / (0.01 * sr));
        fadeIn = 1.0f;
        mixNow = mix;
    }

    // Returns true if the latency changed
    bool setMode (int newMode)
    {
        newMode = std::clamp (newMode, 0, 2);
        if (newMode == mode) return false;
        mode = newMode;
        stretch[(size_t) mode].reset();
        fadeIn = 0.0f;
        return true;
    }

    // total shift in semitones (cents included as fractions)
    void setShift (double semitones) { shift = semitones; }
    // moves the character of the voice; keepVoice holds it still while the pitch moves
    void setFormant (double semitones, bool keep) { formant = semitones; keepVoice = keep; }
    void setMix (float m) { mix = std::clamp (m, 0.0f, 1.0f); }

    void process (float* const* io, int numCh, int n)
    {
        auto& s = stretch[(size_t) mode];
        s.setTransposeFactor ((float) std::pow (2.0, shift / 12.0));
        s.setFormantFactor ((float) std::pow (2.0, formant / 12.0), keepVoice);

        const int ch = std::min (numCh, channels), lat = latency(), size = (int) dry[0].size();
        const float mixStep = (float) (1.0 / (0.02 * sr));
        for (int done = 0; done < n;)
        {
            const int len = std::min (n - done, (int) scratch[0].size());
            for (int c = 0; c < channels; ++c)
            {
                auto& b = scratch[(size_t) c];
                const float* src = io[std::min (c, ch - 1)] + done;
                std::copy (src, src + len, b.begin());
                for (int i = 0; i < len; ++i) dry[(size_t) c][(size_t) ((dryPos + i) % size)] = src[i];
            }
            for (int c = 0; c < channels; ++c)
            {
                in[(size_t) c] = scratch[(size_t) c].data();
                out[(size_t) c] = (c < ch) ? io[c] + done : scratch[(size_t) c].data();
            }
            s.process (in.data(), len, out.data(), len);
            for (int i = 0; i < len; ++i)
            {
                mixNow += std::clamp (mix - mixNow, -mixStep, mixStep);
                fadeIn = std::min (1.0f, fadeIn + fadeStep);
                for (int c = 0; c < ch; ++c)
                {
                    const float d = dry[(size_t) c][(size_t) ((dryPos + i - lat + size) % size)];
                    float& y = io[c][done + i];
                    y = fadeIn * (y * mixNow + d * (1.0f - mixNow));
                }
            }
            dryPos = (dryPos + len) % size;
            done += len;
        }
    }

    int latency() const { const auto& s = stretch[(size_t) mode]; return s.inputLatency() + s.outputLatency(); }

private:
    std::array<signalsmith::stretch::SignalsmithStretch<float>, 3> stretch;
    std::vector<std::vector<float>> scratch, dry;
    std::vector<float*> in, out;
    double sr = 48000, shift = 0, formant = 0;
    float mix = 1.0f, mixNow = 1.0f, fadeIn = 1.0f, fadeStep = 0.002f;
    int channels = 2, mode = fast, dryPos = 0;
    bool keepVoice = false;
};
