// Runs the real plugin processor like a host: loop jump, tempo sync, state, presets range
#include "PluginProcessor.h"
#include <cstdio>
struct Head : juce::AudioPlayHead
{
    double sr = 48000, bpm = 120; juce::int64 pos = 0;
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo p; p.setIsPlaying (true); p.setTimeInSamples (pos); p.setBpm (bpm);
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
    std::printf (fails ? "%d FAILED\n" : "ALL OK\n", fails); return fails;
}
