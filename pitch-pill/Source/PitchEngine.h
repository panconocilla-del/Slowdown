#pragma once
#include <signalsmith-stretch/signalsmith-stretch.h>
#include "TimeShifter.h"
#include "VoiceFilter.h"
#include "ChordShifter.h"
#include <array>
#include <vector>
#include <cmath>
#include <algorithm>

/*
    Pitch shift without changing duration.

    LIVE and FAST: TimeShifter. It keeps the waveform whole, so a voice or a bass stays
      full and clean even two octaves down. FORMANT and KEEP VOICE are a second step that
      only reshapes the tone. In LIVE it is VoiceFilter, which adds no delay at all; in FAST
      a spectral one (Signalsmith Stretch with no transposition), smoother and 35 ms later.
    HQ: HqShifter, for chords and full mixes.
    DRUM: Signalsmith Stretch (MIT licence) with short blocks, so every hit lands on time.

    Everything is created up front, so nothing allocates on the audio thread. The dry
    signal is delayed to match, so MIX never phases.
*/
class PitchEngine
{
public:
    enum Mode { fast = 0, hq = 1, live = 2, drum = 3 };

    void prepare (double sampleRate, int numChannels, int maxBlock, int newMode)
    {
        sr = sampleRate;
        channels = std::max (1, numChannels);
        maxLen = std::max (64, maxBlock);
        time.prepare (sr, channels, 0.025, 0.028, 0.010);
        tone.configure (channels, (int) (sr * 0.035), (int) (sr * 0.035 / 8));
        voice.prepare (sr, channels, time.latency());
        chords.set (ratio(), std::pow (2.0, formant / 12.0), keepVoice);
        chords.prepare (sr, channels, maxLen);
        shortBlocks.configure (channels, (int) (sr * 0.05), (int) (sr * 0.05 / 8));
        shortBlocks.reset();
        tone.reset();
        for (auto* v : { &work, &wet }) v->assign ((size_t) channels, std::vector<float> ((size_t) maxLen, 0.0f));
        in.assign ((size_t) channels, nullptr);
        out.assign ((size_t) channels, nullptr);
        size = (int) (sr * 0.4) + maxLen + 1;
        dry.assign ((size_t) channels, std::vector<float> ((size_t) size, 0.0f));
        plain = dry;
        at = 0;
        mode = std::clamp (newMode, 0, 3);
        time.setRatio (ratio());
        time.snapRatio();
        fadeIn = 1.0f;
        mixNow = mix;
        shaped = shaping() ? 1.0f : 0.0f;
        reported = latency();
    }

    // Returns true if the latency changed
    bool setMode (int newMode)
    {
        newMode = std::clamp (newMode, 0, 3);
        if (newMode != mode)
        {
            if (newMode == hq) chords.reset();
            else if (newMode == drum) shortBlocks.reset();
            else if (mode == hq || mode == drum) { time.reset(); tone.reset(); voice.reset(); }
            else if (newMode == fast) tone.reset();
            mode = newMode;
            fadeIn = 0.0f;
        }
        const int l = latency();
        if (l == reported) return false;
        reported = l;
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
        const int ch = std::min (numCh, channels), lat = latency();
        const float mixStep = (float) (1.0 / (0.02 * sr)), fadeStep = (float) (1.0 / (0.01 * sr));
        for (int done = 0; done < n;)
        {
            const int len = std::min (n - done, maxLen);
            for (int c = 0; c < channels; ++c)
            {
                const float* src = io[std::min (c, ch - 1)] + done;
                std::copy (src, src + len, work[(size_t) c].begin());
                put (dry[(size_t) c], src, len);
                in[(size_t) c] = work[(size_t) c].data();
                out[(size_t) c] = wet[(size_t) c].data();
            }

            if (mode == hq)
            {
                chords.set (ratio(), std::pow (2.0, formant / 12.0), keepVoice);
                chords.process (in.data(), out.data(), len);
            }
            else if (mode == drum)
            {
                auto& s = shortBlocks;
                s.setTransposeFactor ((float) ratio());
                s.setFormantFactor ((float) std::pow (2.0, formant / 12.0), keepVoice);
                s.process (in.data(), len, out.data(), len);
                // long blocks lose a little level the lower they go: measured, about 0.05 dB a semitone
                const auto g = (float) std::pow (10.0, std::max (0.0, -shift) * 0.05 / 20.0);
                const float k = (float) (1.0 - std::exp (-1.0 / (0.01 * sr)));      // an octave jump must not step the level
                for (int i = 0; i < len; ++i) { levelNow += (g - levelNow) * k; for (auto& w : wet) w[(size_t) i] *= levelNow; }
            }
            else if (mode == live)
            {
                const float want = shaping() ? 1.0f : 0.0f;
                const bool busy = want > 0.0f || shaped > 0.0f;      // it settles first, then it fades in
                voice.feed (in.data(), channels, len);
                time.setRatio (ratio());
                time.process (in.data(), channels, len);
                for (int c = 0; c < channels; ++c) std::copy_n (work[(size_t) c].begin(), len, wet[(size_t) c].begin());
                const double shape = std::pow (2.0, formant / 12.0) * (keepVoice ? 1.0 : ratio());
                if (busy) voice.process (out.data(), channels, len, time, ratio(), shape); else voice.skip (len);
                if (busy)
                    for (int i = 0; i < len; ++i)
                    {
                        if (want < shaped || voice.ready()) shaped += std::clamp (want - shaped, -fadeStep, fadeStep);
                        for (int c = 0; c < channels; ++c) { float& y = wet[(size_t) c][(size_t) i]; y = y * shaped + work[(size_t) c][(size_t) i] * (1.0f - shaped); }
                    }
            }
            else
            {
                time.setRatio (ratio());
                time.process (in.data(), channels, len);
                for (int c = 0; c < channels; ++c) put (plain[(size_t) c], work[(size_t) c].data(), len);
                // the shifted voice drags its resonances along: undo that (KEEP VOICE), then add FORMANT
                tone.setTransposeFactor (1.0f);
                tone.setFormantFactor ((float) std::pow (2.0, (formant - (keepVoice ? shift : 0.0)) / 12.0), false);
                tone.process (in.data(), len, out.data(), len);
                const float want = shaping() ? 1.0f : 0.0f;
                const int back = lat - time.latency();
                for (int i = 0; i < len; ++i)
                {
                    shaped += std::clamp (want - shaped, -fadeStep, fadeStep);
                    for (int c = 0; c < channels; ++c)
                    {
                        float& y = wet[(size_t) c][(size_t) i];
                        y = y * shaped + get (plain[(size_t) c], i - back) * (1.0f - shaped);
                    }
                }
            }

            for (int i = 0; i < len; ++i)
            {
                mixNow += std::clamp (mix - mixNow, -mixStep, mixStep);
                fadeIn = std::min (1.0f, fadeIn + fadeStep);
                for (int c = 0; c < ch; ++c)
                    io[c][done + i] = fadeIn * (wet[(size_t) c][(size_t) i] * mixNow + get (dry[(size_t) c], i - lat) * (1.0f - mixNow));
            }
            at = (at + len) % size;
            done += len;
        }
    }

    // LIVE 25 ms, formants or not. FAST 60 ms, DRUM 50 ms, HQ 131 ms
    int latency() const
    {
        if (mode == hq) return chords.latency();
        if (mode == drum) return shortBlocks.inputLatency() + shortBlocks.outputLatency();
        if (mode == live) return time.latency();
        return time.latency() + tone.inputLatency() + tone.outputLatency();
    }

private:
    double ratio() const { return std::pow (2.0, shift / 12.0); }
    bool shaping() const { return std::abs (formant) > 0.01 || (keepVoice && std::abs (shift) > 0.001); }
    void put (std::vector<float>& r, const float* x, int len) { for (int i = 0; i < len; ++i) r[(size_t) ((at + i) % size)] = x[i]; }
    float get (const std::vector<float>& r, int offset) const { return r[(size_t) ((at + offset + size) % size)]; }

    TimeShifter time;
    signalsmith::stretch::SignalsmithStretch<float> tone, shortBlocks;
    VoiceFilter voice;
    HqShifter chords;
    std::vector<std::vector<float>> work, wet, dry, plain;
    std::vector<float*> in, out;
    double sr = 48000, shift = 0, formant = 0;
    float mix = 1.0f, mixNow = 1.0f, fadeIn = 1.0f, shaped = 0.0f, levelNow = 1.0f;
    int channels = 2, mode = fast, at = 0, size = 1, maxLen = 512, reported = 0;
    bool keepVoice = false;
};
