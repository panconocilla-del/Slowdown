// Runs the real plugin processor like a host: loop jump, tempo sync, state, presets range
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <cstdio>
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
        for (int i = 0; i < 400; ++i) { put (0.5f + r.nextFloat()); const float from = v(); k->mouseDown (ev (100)); k->mouseDrag (ev (100 - (1.0f - from) * 130 + (r.nextFloat() - 0.5f) * 3)); k->mouseUp (ev (100)); if (std::abs (v() - 1.0f) < 0.005f) { ++ones; if (std::abs (v() - 1.0f) > 1e-6f) ++lies; } }
        check (ones > 20 && lies == 0, "reads 1.00x: it is exactly 1 (times it was not)", lies);
        put (1); k->mouseDown (ev (100)); k->mouseDrag (ev (80)); const float a = v(); k->mouseDrag (ev (80, juce::ModifierKeys::shiftModifier)); const float b = v(); k->mouseDrag (ev (70, juce::ModifierKeys::shiftModifier)); const float c = v(); k->mouseDrag (ev (70)); const float d = v(); k->mouseUp (ev (70));
        check (std::abs (a - b) < 1e-6f && std::abs (c - d) < 1e-6f && c > b && c - b < 0.02f, "Shift pressed and let go in a drag: jump", std::max (std::abs (a - b), std::abs (c - d)));
        juce::MouseWheelDetails w { 0, 0.23f, false, false, false }; put (1); for (int i = 0; i < 7; ++i) k->mouseWheelMove (ev (100), w); for (int i = 0; i < 7; ++i) { w.deltaY = -0.23f; k->mouseWheelMove (ev (100), w); } check (v() == 1.0f, "wheel, 7 up and 7 down: back to exactly 1", v());
        k->mouseDown (ev (100)); k->mouseDrag (ev (90)); ed.reset(); check (l.open == 0, "window closed in the middle of a drag: gesture ended", l.open); p.removeListener (&l);
    }
    std::printf (fails ? "%d FAILED\n" : "ALL OK\n", fails); return fails;
}
