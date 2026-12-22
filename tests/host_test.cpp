// Runs the real plugin processor like a host: loop jump, tempo sync, state, presets range
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <cstdio>
#include <functional>
#include <cmath>
struct Head : juce::AudioPlayHead
{
    double sr = 48000, bpm = 120; juce::int64 pos = 0; bool playing = true;
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo p; p.setIsPlaying (playing); p.setTimeInSamples (pos); p.setBpm (bpm);
        const double q = (double) pos / sr * bpm / 60; p.setPpqPosition (q); p.setPpqPositionOfLastBarStart (std::floor (q / 4) * 4);
        p.setTimeSignature (TimeSignature { 4, 4 }); return p;
    }
};
int main()
{
    juce::ScopedJuceInitialiser_GUI init; int fails = 0;
    auto check = [&] (bool ok, const char* n, double v) { std::printf ("%-52s %8.3f %s\n", n, v, ok ? "OK" : "FAIL"); if (! ok) ++fails; };
    auto run = [&] (float speed, int sync, juce::int64 loopEnd, float& maxStep, float& maxLag)
    {
        ReelXSpeedProcessor p; Head h; p.setPlayHead (&h);
        auto set = [&] (const char* id, float v) { auto* q = p.apvts.getParameter (id); q->setValueNotifyingHost (q->convertTo0to1 (v)); };
        set ("speed", speed); set ("sync", (float) sync);
        p.setPlayConfigDetails (2, 2, 48000, 512); p.prepareToPlay (48000, 512);
        juce::AudioBuffer<float> b (2, 512); juce::MidiBuffer m; float last = 0; maxStep = maxLag = 0; juce::int64 t = 0;
        for (int k = 0; k < 1000; ++k)
        {
            for (int i = 0; i < 512; ++i, ++t) for (int c = 0; c < 2; ++c) b.setSample (c, i, 0.5f * (float) std::sin (2 * juce::MathConstants<double>::pi * 440 * (double) t / 48000));
            p.processBlock (b, m);
            for (int i = 0; i < 512; ++i) { const float y = b.getSample (0, i); if (k > 3) maxStep = std::max (maxStep, std::abs (y - last)); last = y; }
            maxLag = std::max (maxLag, p.lagSeconds.load());
            h.pos += 512; if (loopEnd > 0 && h.pos >= loopEnd) h.pos = 0;
        }
    };
    float st, lag;
    run (0.5f, 0, 96256, st, lag);  check (st < 0.05f, "slow + 2 s loop: biggest step (was 0.99)", st);
    run (0.5f, 0, 0, st, lag);      check (lag > 4, "slow, sync off: lag keeps growing (s)", lag);
    run (0.5f, 1, 0, st, lag);      check (lag < 0.27, "slow, sync 1/4 at 120 bpm: lag stays under a beat", lag); check (st < 0.05f, "   and no clicks", st);
    run (0.8f, 3, 0, st, lag);      check (lag < 0.42 && lag > 0.35, "0.8x, sync 1 bar: lag stays under 0.4 s", lag);
    run (1.5f, 3, 0, st, lag);      check (lag < 0.01f, "turbo stays in time", lag);
    {   // an old project (no sync saved) still opens
        ReelXSpeedProcessor p; juce::XmlElement x ("REELX"); auto* q = x.createNewChildElement ("PARAM"); q->setAttribute ("id", "speed"); q->setAttribute ("value", 0.75);
        juce::MemoryBlock mb; juce::AudioProcessor::copyXmlToBinary (x, mb); p.setStateInformation (mb.getData(), (int) mb.getSize());
        check (std::abs (p.apvts.getRawParameterValue ("speed")->load() - 0.75f) < 1e-4 && p.apvts.getRawParameterValue ("sync")->load() == 0, "old project opens: speed", p.apvts.getRawParameterValue ("speed")->load());
    }
    {   // a hit on every beat, 0.8x: with sync on, each has to be heard on its beat, at the reported delay
        ReelXSpeedProcessor p; Head h; p.setPlayHead (&h); for (auto [id, v] : { std::pair<const char*, float> { "speed", 0.8f }, { "sync", 1.0f } }) { auto* q = p.apvts.getParameter (id); q->setValueNotifyingHost (q->convertTo0to1 (v)); }
        p.setPlayConfigDetails (2, 2, 48000, 512); p.prepareToPlay (48000, 512); juce::AudioBuffer<float> b (2, 512); juce::MidiBuffer m; std::vector<float> o; juce::int64 t = 0;
        for (int k = 0; k < 900; ++k) { for (int i = 0; i < 512; ++i, ++t) { const double q = (double) (t % 24000); for (int c = 0; c < 2; ++c) b.setSample (c, i, (float) (0.8 * std::exp (-q / 300) * std::sin (q * 0.2))); } p.processBlock (b, m); h.pos += 512; o.insert (o.end(), b.getReadPointer (0), b.getReadPointer (0) + 512); }
        double worst = 0; const int lat = p.getLatencySamples(); for (int beat = 2; beat < 18; ++beat) { const int at = beat * 24000 + lat; int first = 99999; float top = 0; for (int i = at - 3000; i < at + 3000; ++i) top = std::max (top, std::abs (o[(size_t) i])); for (int i = at - 3000; i < at + 3000; ++i) if (std::abs (o[(size_t) i]) > 0.25f * top) { first = i - at; break; } worst = std::max (worst, std::abs (first / 48.0)); if (top < 0.4f) worst = 99; }
        check (worst < 4, "sync 1/4: each hit on its beat, furthest (ms)", worst);
    }
    {   // the song stops: what was still on the tape must not go on playing
        ReelXSpeedProcessor p; Head h; p.setPlayHead (&h); auto* q = p.apvts.getParameter ("speed"); q->setValueNotifyingHost (q->convertTo0to1 (0.5f));
        p.setPlayConfigDetails (2, 2, 48000, 512); p.prepareToPlay (48000, 512); juce::AudioBuffer<float> b (2, 512); juce::MidiBuffer m; juce::int64 t = 0; float after = 0, step = 0, last = 0;
        for (int k = 0; k < 700; ++k)
        {
            h.playing = k < 500;
            for (int i = 0; i < 512; ++i, ++t) for (int c = 0; c < 2; ++c) b.setSample (c, i, h.playing ? 0.5f * (float) (juce::jmin (1.0, (256000 - t) / 960.0) * std::sin (2 * juce::MathConstants<double>::pi * 440 * (double) t / 48000)) : 0.0f);
            p.processBlock (b, m); if (h.playing) h.pos += 512;
            for (int i = 0; i < 512; ++i) { const float y = b.getSample (0, i); if (k > 3) step = std::max (step, std::abs (y - last)); last = y; if (k > 504) after = std::max (after, std::abs (y)); }
        }
        check (after < 1e-4f, "song stopped: silence, no tail from the tape", after); check (step < 0.05f, "   and the stop does not click", step);
    }
    {   // the knob, as a hand moves it
        ReelXSpeedProcessor p; std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor()); SpeedKnob* k = nullptr; for (auto* c : ed->getChildren()) if (auto* q = dynamic_cast<SpeedKnob*> (c)) k = q;
        struct L : juce::AudioProcessorListener { int open = 0; void audioProcessorParameterChanged (juce::AudioProcessor*, int, float) override {} void audioProcessorChanged (juce::AudioProcessor*, const ChangeDetails&) override {} void audioProcessorParameterChangeGestureBegin (juce::AudioProcessor*, int) override { ++open; } void audioProcessorParameterChangeGestureEnd (juce::AudioProcessor*, int) override { --open; } } l; p.addListener (&l);
        auto ev = [&] (float y, int mods = 0) { return juce::MouseEvent (juce::Desktop::getInstance().getMainMouseSource(), { 60.0f, y }, juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier | mods), 0, 0, 0, 0, 0, k, k, juce::Time::getCurrentTime(), { 60.0f, y }, juce::Time::getCurrentTime(), 1, true); };
        auto v = [&] { return p.apvts.getRawParameterValue ("speed")->load(); }; auto put = [&] (float s) { auto* q = p.apvts.getParameter ("speed"); q->setValueNotifyingHost (q->convertTo0to1 (s)); };
        int lies = 0, ones = 0; juce::Random r (3);
        auto* sp = p.apvts.getParameter ("speed"); for (int i = 0; i < 400; ++i) { put (0.5f + r.nextFloat() * 1.5f); const float from = sp->getValue(); k->mouseDown (ev (100)); k->mouseDrag (ev (100 - (0.5f - from) * 200 + (r.nextFloat() - 0.5f) * 3)); k->mouseUp (ev (100)); if (std::abs (v() - 1.0f) < 0.005f) { ++ones; if (std::abs (v() - 1.0f) > 1e-6f) ++lies; } }
        check (ones > 20 && lies == 0, "reads 1.00x: it is exactly 1 (times it was not)", lies);
        put (1); k->mouseDown (ev (100)); k->mouseDrag (ev (80)); const float a = v(); k->mouseDrag (ev (80, juce::ModifierKeys::shiftModifier)); const float b = v(); k->mouseDrag (ev (70, juce::ModifierKeys::shiftModifier)); const float c = v(); k->mouseDrag (ev (70)); const float d = v(); k->mouseUp (ev (70));
        check (std::abs (a - b) < 1e-6f && std::abs (c - d) < 1e-6f && c > b && c - b < 0.02f, "Shift pressed and let go in a drag: jump", std::max (std::abs (a - b), std::abs (c - d)));
        juce::MouseWheelDetails w { 0, 0.23f, false, false, false }; put (1); for (int i = 0; i < 7; ++i) k->mouseWheelMove (ev (100), w); for (int i = 0; i < 7; ++i) { w.deltaY = -0.23f; k->mouseWheelMove (ev (100), w); } check (v() == 1.0f, "wheel, 7 up and 7 down: back to exactly 1", v());
        k->mouseDown (ev (100)); k->mouseDrag (ev (90)); ed.reset(); check (l.open == 0, "window closed in the middle of a drag: gesture ended", l.open); p.removeListener (&l);
    }
    {   // the scale of the knob and of the automation lane
        ReelXSpeedProcessor p; auto* q = p.apvts.getParameter ("speed"); double worst = 0; for (auto [n, v] : { std::pair<float, float> { 0, 0.5f }, { 0.25f, 0.75f }, { 0.5f, 1.0f }, { 0.75f, 1.5f }, { 1, 2.0f } }) worst = std::max (worst, (double) std::abs (q->convertFrom0to1 (n) - v)); check (worst == 0, "scale: 0.5  0.75  1  1.5  2 at each quarter turn", worst);
        worst = 0; for (int i = 0; i <= 1500; ++i) { const float v = 0.5f + (float) i * 0.001f; worst = std::max (worst, (double) std::abs (q->convertFrom0to1 (q->convertTo0to1 (v)) - v)); } check (worst < 1e-6, "every thousandth comes back as it was", worst);
        worst = 0; juce::Random r (9); for (int i = 0; i < 300; ++i) { ReelXSpeedProcessor a, b; const float v = 0.5f + r.nextFloat() * 1.5f; auto* x = a.apvts.getParameter ("speed"); x->setValueNotifyingHost (x->convertTo0to1 (v)); auto* y = a.apvts.getParameter ("sync"); y->setValueNotifyingHost (y->convertTo0to1 ((float) r.nextInt (6))); juce::MemoryBlock m; a.getStateInformation (m); b.setStateInformation (m.getData(), (int) m.getSize()); worst = std::max (worst, (double) std::abs (b.apvts.getRawParameterValue ("speed")->load() - a.apvts.getRawParameterValue ("speed")->load()) + std::abs (b.apvts.getRawParameterValue ("sync")->load() - a.apvts.getRawParameterValue ("sync")->load())); } check (worst < 1e-6, "300 random projects saved and opened", worst);
        int bad = 0; for (auto [t, want] : { std::pair<const char*, float> { "0.873", 0.873f }, { "1,25", 1.25f }, { "150%", 1.5f }, { "-12 st", 0.5f }, { "+7st", 1.498307f }, { "9", 2.0f }, { "0.1", 0.5f } }) { float v = 0; if (! SpeedValue::read (t, v) || std::abs (v - want) > 1e-4f) ++bad; } float v = 1; if (SpeedValue::read ("hola", v) || SpeedValue::read ("-1", v)) ++bad; check (bad == 0, "typed: 0.873  1,25  150%  -12 st  +7st, nonsense ignored", bad);
    }
    // a whole mix on the Master: two different channels, automation, every block size and rate
    auto drive = [&] (double sr, int block, double secs, std::function<float (double)> speed, std::function<float (int, juce::int64)> in, std::function<void (float, float)> out, std::function<bool (double)> playing = {}, int sync = 0, juce::AudioProcessorEditor** window = nullptr)
    {
        ReelXSpeedProcessor p; Head h; h.sr = sr; p.setPlayHead (&h); auto* q = p.apvts.getParameter ("speed"); auto* y = p.apvts.getParameter ("sync"); y->setValueNotifyingHost (y->convertTo0to1 ((float) sync)); q->setValueNotifyingHost (q->convertTo0to1 (speed (0)));
        p.setPlayConfigDetails (2, 2, sr, block); p.prepareToPlay (sr, block); juce::AudioBuffer<float> b (2, block); juce::MidiBuffer m; juce::int64 t = 0; juce::ignoreUnused (window); double cpu = 0, longest = 0;
        while ((double) t < secs * sr)
        {
            const double now = (double) t / sr; h.playing = ! playing || playing (now); q->setValueNotifyingHost (q->convertTo0to1 (speed (now)));
            for (int i = 0; i < block; ++i) for (int c = 0; c < 2; ++c) b.setSample (c, i, in (c, t + i));
            const auto a = juce::Time::getHighResolutionTicks(); p.processBlock (b, m); const double took = juce::Time::highResolutionTicksToSeconds (juce::Time::getHighResolutionTicks() - a); cpu += took; longest = std::max (longest, took);
            for (int i = 0; i < block; ++i) out (b.getSample (0, i), b.getSample (1, i)); if (h.playing) h.pos += block; t += block;
        }
        return std::pair<double, double> { 100 * cpu / secs, longest * 1000 };
    };
    const auto tone = [] (double hz, double sr) { return [hz, sr] (int c, juce::int64 t) { return 0.4f * (float) std::sin (2 * juce::MathConstants<double>::pi * hz * (c == 0 ? 1.0 : 1.5) * (double) t / sr); }; };
    for (float s : { 0.5f, 0.75f, 1.0f, 1.25f, 1.5f, 2.0f })
    {   // pitch and stereo: 200 Hz on the left and 300 on the right have to stay there, both times the speed
        std::vector<float> l, r; drive (48000, 512, 3, [=] (double) { return s; }, tone (200, 48000), [&] (float a, float b) { l.push_back (a); r.push_back (b); });
        auto level = [] (const std::vector<float>& x, double hz) { double re = 0, im = 0; for (int i = 0; i < 48000; ++i) { const double w = 0.5 - 0.5 * std::cos (2 * M_PI * i / 48000); re += w * x[(size_t) i + 90000] * std::cos (2 * M_PI * hz * i / 48000); im += w * x[(size_t) i + 90000] * std::sin (2 * M_PI * hz * i / 48000); } return 20 * std::log10 (std::sqrt (re * re + im * im) / 24000 * 2 + 1e-9); };
        const double own = std::min (level (l, 200 * s), level (r, 300 * s)), leak = std::max (level (l, 300 * s), level (r, 200 * s)); char n[80]; std::snprintf (n, 80, "%.2fx: %+.1f st, left %.0f Hz, right %.0f: level (dB)", s, 12 * std::log2 (s), 200 * s, 300 * s); check (std::abs (own + 7.96) < 1.2 && leak < -45, n, own);
    }
    for (int block : { 32, 128, 512, 2048 })
    {   // automation: slow ramps, sudden jumps, a fast wobble. No clicks, no holes
        float last = 0, step = 0; double quiet = 9, e = 0; long i = 0; const auto [cpu, longest] = drive (48000, block, 16, [] (double t) { return t < 6 ? 0.5f + 0.25f * (float) t : t < 11 ? ((int) (t * 4) % 3 == 0 ? 0.5f : (int) (t * 4) % 3 == 1 ? 2.0f : 1.0f) : 1.25f + 0.7f * (float) std::sin (t * 20); }, tone (220, 48000), [&] (float a, float) { if (i > 4000) step = std::max (step, std::abs (a - last)); last = a; e += a * a; if (++i % 2400 == 0) { if (i > 9600) quiet = std::min (quiet, std::sqrt (e / 2400)); e = 0; } });
        char n[80]; std::snprintf (n, 80, "automation, blocks of %d: biggest step (cpu %.1f%%)", block, cpu); check (step < 0.06f && quiet > 0.1, n, step);
    }
    {   // back to 1x: the input again, sample by sample, only later by the reported delay
        std::vector<float> o; std::vector<float> src; drive (48000, 256, 6, [] (double t) { return t < 2 ? 1.7f : 1.0f; }, [&] (int c, juce::int64 t) { const float v = 0.3f * (float) std::sin (0.031 * (double) t) + 0.2f * (float) std::sin (0.2113 * (double) t); if (c == 0) src.push_back (v); return v; }, [&] (float a, float) { o.push_back (a); });
        ReelXSpeedProcessor p; p.setPlayConfigDetails (2, 2, 48000, 256); p.prepareToPlay (48000, 256); const int lat = p.getLatencySamples(); double worst = 0; for (size_t i = 200000; i < 280000; ++i) worst = std::max (worst, (double) std::abs (o[i] - src[i - (size_t) lat])); check (worst < 1e-5, "back at 1.00x: exactly the input", worst); check (lat == 1200, "delay told to the host, samples at 48 kHz (25 ms)", lat);
    }
    {   // transport: start, stop, start. Each start in time, silence in between
        std::vector<float> o; auto on = [] (double t) { return t < 3 || t > 4; }; drive (48000, 512, 8, [] (double) { return 0.7f; }, [&] (int, juce::int64 t) { return on ((double) (t / 512 * 512) / 48000) ? 0.4f * (float) std::sin (0.03 * (double) t) : 0.0f; }, [&] (float a, float) { o.push_back (a); }, on);
        float still = 0; for (size_t i = (size_t) (3.1 * 48000); i < (size_t) (3.95 * 48000); ++i) still = std::max (still, std::abs (o[i])); float again = 0; for (size_t i = (size_t) (4.04 * 48000); i < (size_t) (4.2 * 48000); ++i) again = std::max (again, std::abs (o[i])); check (still < 1e-4f && again > 0.3f, "transport stopped: silence. Started again: there at once", still);
    }
    {   // half speed for longer than the tape lasts: the pitch has to stay down, without a click
        Varispeed v; v.prepare (48000, 1, 2.0); v.setSpeed (0.5); float last = 0, step = 0; int up = 0; long i = 0, first = 0; double least = 1e9, most = 0; for (; i < 48000 * 14; ++i) { float x = 0.4f * (float) std::sin (2 * M_PI * 440 * (double) i / 48000); float* q[1] = { &x }; v.process (q, 1, 1); if (i > 4000) step = std::max (step, std::abs (x - last)); if (last < 0 && x >= 0) { ++up; } last = x; if (i % 24000 == 23999) { if (i > 48000) { least = std::min (least, up * 2.0); most = std::max (most, up * 2.0); } up = 0; } } juce::ignoreUnused (first); check (least > 212 && most < 228 && step < 0.05f, "tape used up at 0.5x: still an octave down (Hz)", least);
    }
    for (double sr : { 44100.0, 48000.0, 96000.0, 192000.0 })
    { const auto [cpu, longest] = drive (sr, 128, 5, [] (double) { return 1.6f; }, tone (330, sr), [] (float, float) {}); char n[80]; std::snprintf (n, 80, "%.1f kHz at 1.6x: cpu %% of a core", sr / 1000); check (cpu < 12, n, cpu); }
    {   // the window: opened and closed again and again, the knob shaken, while the sound goes on. It may not touch the sound
        auto play = [&] (bool window) { std::vector<float> o; ReelXSpeedProcessor p; p.setPlayConfigDetails (2, 2, 48000, 256); auto* q = p.apvts.getParameter ("speed"); q->setValueNotifyingHost (q->convertTo0to1 (1.4f)); p.prepareToPlay (48000, 256); juce::AudioBuffer<float> b (2, 256); juce::MidiBuffer m; std::unique_ptr<juce::AudioProcessorEditor> ed;
            for (int k = 0; k < 1200; ++k) { if (window && k % 40 == 0) ed.reset (p.createEditor()); if (window && k % 40 == 30) ed.reset(); if (window && ed != nullptr && k % 10 == 0) ed->createComponentSnapshot (ed->getLocalBounds()); for (int i = 0; i < 256; ++i) for (int c = 0; c < 2; ++c) b.setSample (c, i, 0.4f * (float) std::sin (0.04 * (k * 256 + i))); p.processBlock (b, m); o.insert (o.end(), b.getReadPointer (0), b.getReadPointer (0) + 256); } return o; };
        const auto a = play (false), b = play (true); double worst = 0; for (size_t i = 0; i < a.size(); ++i) worst = std::max (worst, (double) std::abs (a[i] - b[i])); check (worst == 0, "30 windows opened and closed: the sound is identical", worst);
    }
    std::printf (fails ? "%d FAILED\n" : "ALL OK\n", fails); return fails;
}
