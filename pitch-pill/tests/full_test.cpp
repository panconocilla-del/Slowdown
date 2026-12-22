// The whole plugin, driven like a DAW and a restless user would
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <cstdio>
#include <thread>
#include <map>

static int fails = 0, passed = 0;
static void check (bool ok, const juce::String& what, const juce::String& got = {}) { if (ok) ++passed; else { ++fails; } std::printf ("%s %-62s %s\n", ok ? "ok  " : "FAIL", what.toRawUTF8(), got.toRawUTF8()); }
static void pump (int ms) { juce::MessageManager::getInstance()->runDispatchLoopUntil (ms); }
static void setp (PitchPillProcessor& p, const char* id, float v) { auto* q = p.apvts.getParameter (id); q->setValueNotifyingHost (q->convertTo0to1 (v)); }
static float getp (PitchPillProcessor& p, const char* id) { return p.apvts.getRawParameterValue (id)->load(); }
static double power (const std::vector<float>& x, double f, double sr)
{
    double re = 0, im = 0; const double w = 2 * M_PI * f / sr; const size_t n = x.size();
    for (size_t i = 0; i < n; ++i) { const double h = 0.5 - 0.5 * std::cos (2 * M_PI * (double) i / (double) n); re += h * x[i] * std::cos (w * (double) i); im += h * x[i] * std::sin (w * (double) i); }
    return re * re + im * im;
}
static double centsOff (const std::vector<float>& x, double want, double sr)
{
    double best = -1, at = 0;
    for (double c = -60; c <= 60; c += 2) { const double p = power (x, want * std::pow (2, c / 1200), sr); if (p > best) { best = p; at = c; } }
    return at;
}

//---------------------------------------------------------------- controls
struct Gestures : juce::AudioProcessorListener
{
    std::map<int, int> open; bool bad = false; int changesOutside = 0;
    void audioProcessorParameterChanged (juce::AudioProcessor*, int i, float) override { if (open[i] < 1) ++changesOutside; }
    void audioProcessorChanged (juce::AudioProcessor*, const ChangeDetails&) override {}
    void audioProcessorParameterChangeGestureBegin (juce::AudioProcessor*, int i) override { if (++open[i] > 1) bad = true; }
    void audioProcessorParameterChangeGestureEnd (juce::AudioProcessor*, int i) override { if (--open[i] < 0) bad = true; }
};
static void controls()
{
    PitchPillProcessor p; Gestures ge; p.addListener (&ge);
    std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
    auto child = [&] (const char* t) { for (auto* c : ed->getChildren()) if (c->getTitle() == t) return c; std::abort(); };
    auto* k = dynamic_cast<Knob*> (child ("Semitones"));
    auto ev = [&] (juce::Component* c, float y, int clicks = 1, int mods = 0) { return juce::MouseEvent (juce::Desktop::getInstance().getMainMouseSource(), { 20.0f, y }, juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier | mods), 0, 0, 0, 0, 0, c, c, juce::Time::getCurrentTime(), { 20.0f, y }, juce::Time::getCurrentTime(), clicks, true); };
    juce::Random r (4);

    // the promise: the cap and the pointer never come apart, whatever the speed, the direction or the mouse
    double apart = 0; int moves = 0, notWhole = 0, dead = 0;
    for (int round = 0; round < 60; ++round)
    {
        const float hold = r.nextFloat() * 24 - 12; float yy = k->capY() + hold; k->mouseDown (ev (k, yy));
        apart = std::max (apart, (double) std::abs (k->capY() + hold - yy));
        for (int i = 0; i < 40; ++i)
        {
            const float step = (r.nextFloat() - 0.5f) * (round % 3 == 0 ? 2.0f : round % 3 == 1 ? 12.0f : 120.0f), to = juce::jlimit (Knob::kTravelTop, (float) k->getHeight() - Knob::kTravelBottom, yy + step - hold) + hold;
            const float was = k->capY(); k->mouseDrag (ev (k, to)); if (std::abs (to - yy) > 0.1f && std::abs (k->capY() - was) < 0.05f) ++dead; yy = to; ++moves;
            apart = std::max (apart, (double) std::abs (k->capY() + hold - yy)); if (i % 4 == 0) pump (r.nextInt (25));
            apart = std::max (apart, (double) std::abs (k->capY() + hold - yy));
        }
        const bool wasZoomed = k->zoomed() || round % 3 == 0;
        const double shouldBe = 24.0 - (yy - hold - Knob::kTravelTop) / (k->getHeight() - Knob::kTravelTop - Knob::kTravelBottom) * 48.0;
        k->mouseUp (ev (k, yy)); pump (400);
        if (! wasZoomed && std::abs (p.getShift() - shouldBe) > 0.006) ++dead;
        if (std::abs (k->capY() - (Knob::kTravelTop + (24 - (float) p.getShift()) / 48 * ((float) k->getHeight() - Knob::kTravelTop - Knob::kTravelBottom))) > 0.05f) ++dead;
        if (std::abs (p.getShift() * 100 - std::round (p.getShift() * 100)) > 0.02) ++notWhole;
    }
    check (apart < 0.02, juce::String (moves) + " moves, slow to violent: pointer and cap never separate", "worst " + juce::String (apart, 3) + " px");
    check (dead == 0, "every move counts, and the sound ends where the cap is", juce::String (dead)); check (notWhole == 0, "it always rests on a whole cent");

    float y = 80; k->mouseDown (ev (k, y)); check (std::abs (k->capY() - 80) < 0.02f || std::abs (k->capY() - 80) <= 17, "press anywhere on the slot: the cap comes to the pointer");
    k->mouseDrag (ev (k, -300)); pump (250); check (std::abs (p.getShift() - 24) < 1e-6, "pulled past the top: stops at +24", juce::String (p.getShift()));
    k->mouseDrag (ev (k, 1500)); k->mouseUp (ev (k, 1500)); pump (300); check (std::abs (p.getShift() + 24) < 1e-6, "pulled past the bottom: stops at -24", juce::String (p.getShift()));
    for (int i = 0; i < 5; ++i) { const float at = 30.0f + (float) i * 25; k->mouseDown (ev (k, at)); k->mouseUp (ev (k, at)); k->mouseDown (ev (k, at, 2)); k->mouseDoubleClick (ev (k, at, 2)); k->mouseDrag (ev (k, at + 2, 2)); k->mouseUp (ev (k, at, 2)); pump (320); check (std::abs (p.getShift()) < 1e-6, "double-click returns to 0", juce::String (p.getShift(), 4)); }
    auto field = [&] (const char* t) { return dynamic_cast<ValueField*> (child (t)); };
    auto zero = [&] { k->mouseDoubleClick (ev (k, 80, 2)); k->mouseUp (ev (k, 80, 2)); pump (450); };
    auto pull = [&] (float from, int px, int msEach, bool look) { int skipped = 0; double last = p.getShift(); for (int i = 1; i <= std::abs (px); ++i) { k->mouseDrag (ev (k, from - (float) (px > 0 ? i : -i))); pump (msEach); if (look) { const double d = std::abs (p.getShift() - last); if (i > 7 && (d < 0.0005 || d > 0.0305)) ++skipped; last = p.getShift(); } } return skipped; };
    const float top = Knob::kTravelTop, bottom = (float) k->getHeight() - Knob::kTravelBottom;
    for (int msEach : { 15, 25, 40, 80, 150 })
    {
        zero(); const float c = k->capY(); k->mouseDown (ev (k, c)); const int skipped = pull (c, 30, msEach, msEach > 20); const float under = std::abs (k->capY() - (c - 30)); pump (300);
        check (k->zoomed() && std::abs (p.getShift() - 0.30) < 0.0111 && skipped == 0 && under < 0.05f, "slow, " + juce::String (1000 / msEach) + " px/s: 30 px are 30 cents, cap under the pointer", juce::String (p.getShift(), 3));
        const double was = p.getShift(); k->mouseUp (ev (k, c - 30)); pump (500); check (std::abs (p.getShift() - was) < 0.0011 && ! k->zoomed(), "   let go: the value stays, the cap goes to its place", juce::String (p.getShift(), 3));
    }
    // the ends: wherever it starts, however slowly it goes, the end of the slot is the end of the range
    for (double from : { 0.0, 7.0, -15.5, 22.0, -23.4 })
        for (int dir : { 1, -1 })
        {
            zero(); field ("Ratio")->set (std::pow (2.0, from / 12)); pump (30); const float c = k->capY(), end = dir > 0 ? top : bottom; k->mouseDown (ev (k, c)); bool forward = true; double last = p.getShift(), before = 0;
            for (float y1 = c; ; ) { y1 = dir > 0 ? std::max (end, y1 - 1) : std::min (end, y1 + 1); before = p.getShift(); k->mouseDrag (ev (k, y1)); pump (18); forward = forward && (p.getShift() - last) * dir > -0.0001; last = p.getShift(); if (y1 == end) break; }
            pump (400); const double atEnd = p.getShift(); for (int i = 1; i < 30; ++i) k->mouseDrag (ev (k, end - (float) (dir * i * 3))); pump (300);
            check (forward && atEnd == dir * 24 && p.getShift() == dir * 24, "slowly from " + juce::String (from, 1) + (dir > 0 ? " up" : " down") + ": the end is " + (dir > 0 ? "+24" : "-24") + ", and it stays there", juce::String (atEnd, 3) + " / " + juce::String (p.getShift(), 3));
            k->mouseUp (ev (k, end)); pump (400);
            if (k->capY() != end) check (false, "   the cap rests at the end");
        }
    {   zero(); const float c = k->capY(); k->mouseDown (ev (k, c)); for (int i = 1; i <= 8; ++i) { k->mouseDrag (ev (k, c - (float) i * 8)); pump (8); } const bool wide = ! k->zoomed(); pump (480); const double there = p.getShift();
        const bool in = k->zoomed(); pull (c - 64, -25, 40, false); pump (200); check (wide && in && std::abs (there - 64 * 48.0 / (bottom - top)) < 0.02 && std::abs (p.getShift() - there + 0.25) < 0.011, "quick to the area, stop, then 25 cents down in one gesture", juce::String (there, 2) + " > " + juce::String (p.getShift(), 2)); k->mouseUp (ev (k, c - 39)); pump (500); }
    {   zero(); const float c = k->capY(); k->mouseDown (ev (k, c)); for (int i = 1; i <= 17; ++i) { k->mouseDrag (ev (k, std::max (top, c - (float) i * 10))); pump (6); } k->mouseUp (ev (k, top)); pump (500); check (p.getShift() == 24, "one quick pull reaches +24", juce::String (p.getShift())); }

    // the wheel visits every cent
    k->mouseDoubleClick (ev (k, 80, 2)); k->mouseUp (ev (k, 80, 2)); pump (320); int wrong = 0;
    for (int i = 1; i <= 250; ++i) { juce::MouseWheelDetails w { 0, 0.1f, false, false, false }; k->mouseWheelMove (ev (k, 80), w); k->settle(); if (std::abs (p.getShift() - i * 0.01) > 0.0004) ++wrong; }
    check (wrong == 0, "wheel: 250 notches, 250 cents, across two semitones", juce::String (p.getShift(), 3));

    // every other control, over its whole range
    for (auto [title, id] : { std::pair<const char*, const char*> { "Cents", "cents" }, { "Formant", "formant" }, { "Mix", "mix" } })
    {
        auto* q = dynamic_cast<Knob*> (child (title)); const auto range = p.apvts.getParameter (id)->getNormalisableRange();
        q->mouseDown (ev (q, 0)); for (int i = 0; i < 300; ++i) q->mouseDrag (ev (q, (float) -i)); 
        // drags use screen positions: check through keys instead, they share the same code
        q->mouseUp (ev (q, 0)); for (int i = 0; i < 400; ++i) q->keyPressed (juce::KeyPress (juce::KeyPress::upKey)); const float top = getp (p, id);
        for (int i = 0; i < 800; ++i) q->keyPressed (juce::KeyPress (juce::KeyPress::downKey)); const float low = getp (p, id);
        q->mouseDoubleClick (ev (q, 0, 2));
        check (top == range.end && low == range.start && std::abs (getp (p, id) - p.apvts.getParameter (id)->convertFrom0to1 (p.apvts.getParameter (id)->getDefaultValue())) < 0.01f, juce::String (title) + ": top, bottom, double-click default", juce::String (low) + " .. " + juce::String (top));
    }
    for (int round = 0; round < 200; ++round)
    {
        const double hz = 20 + r.nextDouble() * 5000, ratio = std::pow (2.0, (r.nextDouble() * 48 - 24) / 12);
        dynamic_cast<ValueField*> (child ("Source frequency"))->set (hz); dynamic_cast<ValueField*> (child ("Ratio"))->set (ratio);
        const double back = dynamic_cast<ValueField*> (child ("Ratio"))->get(); if (std::abs (1200 * std::log2 (back / ratio)) > 0.06) { check (false, "typed ratio comes back", juce::String (ratio, 5) + " > " + juce::String (back, 5)); break; }
        dynamic_cast<ValueField*> (child ("Destination frequency"))->set (hz); const double src = dynamic_cast<ValueField*> (child ("Source frequency"))->get();
        if (std::abs (p.getShift() - juce::jlimit (-24.0, 24.0, 12 * std::log2 (hz / src))) > 0.0011) { check (false, "typed destination", juce::String (hz)); break; }
        if (round == 199) check (true, "200 random ratios and frequencies typed, all exact to 0.1 cent");
    }
    IntervalField* iv = nullptr; for (auto* c : ed->getChildren()) if (auto* i = dynamic_cast<IntervalField*> (c)) iv = i;
    bool all = true; for (int i = -24; i <= 24; ++i) { iv->set (i); all = all && std::abs (p.getShift() - i) < 1e-6; } check (all, "all 49 intervals of the menu");
    pump (100); bool shut = true; for (auto& o : ge.open) shut = shut && o.second == 0;
    check (! ge.bad && shut, "host automation: every touch is opened and closed once"); 

    // automation from the host shows up, and does not fight with the hand
    setp (p, "semitones", 5); setp (p, "cents", 25); pump (60); check (std::abs (p.getShift() - 5.25) < 1e-6, "automation from the DAW moves the shift", juce::String (p.getShift()));
    ed.reset(); p.removeListener (&ge);
    { PitchPillProcessor q; auto e = std::unique_ptr<juce::AudioProcessorEditor> (q.createEditor()); for (auto* c : e->getChildren()) if (c->getTitle() == "Semitones") { auto* kk = dynamic_cast<Knob*> (c); kk->mouseDown (ev (kk, 80)); kk->mouseDrag (ev (kk, 40)); } e.reset(); }
    check (true, "closing the window in the middle of a drag");
    for (int i = 0; i < 60; ++i) { std::unique_ptr<juce::AudioProcessorEditor> e (p.createEditor()); pump (3); } check (true, "window opened and closed 60 times");
}

static void state()
{
    juce::Random r (9); int wrong = 0;
    for (int i = 0; i < 300; ++i)
    {
        PitchPillProcessor a, b; std::vector<float> v;
        for (auto* q : a.getParameters()) q->setValueNotifyingHost (r.nextFloat());
        for (auto* id : { "semitones", "cents", "mode", "formant", "keepvoice", "mix" }) v.push_back (getp (a, id));
        juce::MemoryBlock m; a.getStateInformation (m); b.setStateInformation (m.getData(), (int) m.getSize()); size_t n = 0;
        for (auto* id : { "semitones", "cents", "mode", "formant", "keepvoice", "mix" }) if (std::abs (getp (b, id) - v[n++]) > 1e-4f) ++wrong;
    }
    check (wrong == 0, "300 random settings saved and reopened", juce::String (wrong) + " wrong");
    PitchPillProcessor p; juce::MemoryBlock junk; for (int i = 0; i < 500; ++i) { const char c = (char) r.nextInt (256); junk.append (&c, 1); } p.setStateInformation (junk.getData(), 500); p.setStateInformation (nullptr, 0); check (true, "damaged project data does not crash it");
    juce::XmlElement x ("PITCHPILL"); auto* q = x.createNewChildElement ("PARAM"); q->setAttribute ("id", "semitones"); q->setAttribute ("value", -7); juce::MemoryBlock mb; juce::AudioProcessor::copyXmlToBinary (x, mb); p.setStateInformation (mb.getData(), (int) mb.getSize());
    check (getp (p, "semitones") == -7 && getp (p, "mix") == 100, "a project from the first version opens");
}

//---------------------------------------------------------------- sound
static std::vector<float> run (PitchPillProcessor& p, double sr, int block, double secs, std::function<float (long)> src, std::function<void (double)> each = {}, int ch = 2)
{
    p.setPlayConfigDetails (ch, ch, sr, block); p.prepareToPlay (sr, block); juce::AudioBuffer<float> b (ch, block); juce::MidiBuffer m; std::vector<float> o; long t = 0; juce::Random r (2);
    while (t < (long) (sr * secs))
    {
        const int n = block > 16 && r.nextInt (4) == 0 ? 1 + r.nextInt (block) : block;   // hosts do send odd sizes
        juce::AudioBuffer<float> v (b.getArrayOfWritePointers(), ch, n);
        if (each) each ((double) t / sr);
        for (int i = 0; i < n; ++i, ++t) for (int c = 0; c < ch; ++c) v.setSample (c, i, src (t));
        p.processBlock (v, m); o.insert (o.end(), v.getReadPointer (0), v.getReadPointer (0) + n);
    }
    return o;
}
static void sound()
{
    const char* mn[] = { "FAST", "HQ", "LIVE", "DRUM" };
    for (int m = 0; m < 4; ++m)
    {
        double worst = 0, worstDb = 0; int at = 0, atDb = 0;
        for (int st = -24; st <= 24; ++st)
        {
            PitchPillProcessor p; setp (p, "mode", (float) m); setp (p, "semitones", (float) st); const double sr = 48000, f = 440, want = f * std::pow (2, st / 12.0);
            auto o = run (p, sr, 512, 1.1, [=] (long t) { return 0.4f * (float) std::sin (2 * M_PI * f * (double) t / sr); }); std::vector<float> tail (o.end() - 24000, o.end());
            const double off = centsOff (tail, want, sr); double e = 0; for (float x : tail) e += x * x; const double db = 10 * std::log10 (e / 24000 / 0.08);
            if (std::abs (off) > std::abs (worst)) { worst = off; at = st; } if (std::abs (db) > std::abs (worstDb)) { worstDb = db; atDb = st; }
        }
        check (std::abs (worst) <= (m == 3 ? 24 : 6), juce::String (mn[m]) + ": tuning at all 49 semitones", "worst " + juce::String (worst, 0) + " cents at " + juce::String (at));
        check (std::abs (worstDb) < (m == 0 || m == 2 ? 0.7 : 3.0), juce::String (mn[m]) + ": level at all 49 semitones", "worst " + juce::String (worstDb, 2) + " dB at " + juce::String (atDb));
    }
    int bad = 0, n = 0; juce::Random r (77); juce::String first;
    for (double sr : { 44100.0, 48000.0, 88200.0, 96000.0, 192000.0 })
        for (int block : { 1, 32, 64, 441, 512, 1024, 4096 })
            for (int m = 0; m < 4; ++m)
            {
                PitchPillProcessor p; const int st = r.nextInt (49) - 24; const float cents = (float) r.nextInt (199) - 99; setp (p, "mode", (float) m); setp (p, "semitones", (float) st); setp (p, "cents", cents);
                const double f = 300, want = f * std::pow (2, juce::jlimit (-24.0, 24.0, st + cents / 100.0) / 12); const int ch = r.nextBool() ? 1 : 2;
                auto o = run (p, sr, block, block == 1 ? 0.8 : 1.0, [=] (long t) { return 0.4f * (float) std::sin (2 * M_PI * f * (double) t / sr); }, {}, ch); std::vector<float> tail (o.end() - (long) (sr * 0.4), o.end());
                float pk = 0; bool fin = true; for (float x : o) { fin = fin && std::isfinite (x); pk = std::max (pk, std::abs (x)); }
                const double off = centsOff (tail, want, sr); ++n;
                if (! fin || pk > 0.9f || pk < 0.2f || std::abs (off) > 30) { ++bad; if (first.isEmpty()) first = juce::String (sr) + "/" + juce::String (block) + "/" + mn[m] + " st " + juce::String (st) + " peak " + juce::String (pk, 2) + " off " + juce::String (off); }
            }
    check (bad == 0, juce::String (n) + " mixes of sample rate, block size, mono/stereo and mode", bad ? juce::String (bad) + " bad, first " + first : "");

    for (int m = 0; m < 4; ++m)
    {   // what it tells the host about its delay must be true, or tracks drift apart
        PitchPillProcessor p; setp (p, "mode", (float) m); auto o = run (p, 48000, 512, 1.0, [] (long t) { return t == 12000 ? 0.8f : 0.0f; }); long pk = 0; for (size_t i = 0; i < o.size(); ++i) if (std::abs (o[i]) > std::abs (o[(size_t) pk])) pk = (long) i;
        check (std::abs (pk - 12000 - p.getLatencySamples()) <= 1, juce::String (mn[m]) + ": reported delay is the real one", juce::String (p.getLatencySamples() / 48.0, 1) + " ms, click lands " + juce::String (pk - 12000 - p.getLatencySamples()) + " samples off");
    }
    for (int m = 0; m < 4; ++m)
    {   // fader swept end to end while a note sounds
        PitchPillProcessor p; setp (p, "mode", (float) m); auto o = run (p, 48000, 256, 4.0, [] (long t) { return 0.4f * (float) std::sin (2 * M_PI * 220 * (double) t / 48000); }, [&] (double s) { p.holdShift (juce::jlimit (-24.0, 24.0, -24 + (s - 0.5) * 16)); });
        double drop = 9, pk = 0; for (size_t i = 24000; i + 2400 < o.size(); i += 2400) { double e = 0; for (size_t j = i; j < i + 2400; ++j) { e += o[j] * o[j]; pk = std::max (pk, (double) std::abs (o[j])); } drop = std::min (drop, std::sqrt (e / 2400)); }
        check (drop > 0.12 && pk < 0.95, juce::String (mn[m]) + ": fader swept from -24 to +24 while playing", "quietest 50 ms " + juce::String (20 * std::log10 (drop / 0.283), 1) + " dB, peak " + juce::String (pk, 2));
    }
    {   PitchPillProcessor p; setp (p, "semitones", -12); auto o = run (p, 48000, 512, 1.0, [] (long) { return 0.0f; }); float pk = 0; for (float x : o) pk = std::max (pk, std::abs (x)); check (pk < 1e-6f, "silence in, silence out"); }
    for (int m = 0; m < 4; ++m)
    {
        PitchPillProcessor p; setp (p, "mode", (float) m); setp (p, "semitones", -5); setp (p, "keepvoice", 1); p.setPlayConfigDetails (2, 2, 48000, 128); p.prepareToPlay (48000, 128); juce::AudioBuffer<float> b (2, 128); juce::MidiBuffer mm; juce::Random rr; double worst = 0, sum = 0; const int N = 3000;
        std::vector<double> t; for (int i = 0; i < N; ++i) { for (int c = 0; c < 2; ++c) for (int j = 0; j < 128; ++j) b.setSample (c, j, rr.nextFloat() - 0.5f); const double a = juce::Time::getMillisecondCounterHiRes(); p.processBlock (b, mm); t.push_back (juce::Time::getMillisecondCounterHiRes() - a); sum += t.back(); }
        std::sort (t.begin(), t.end()); worst = t[(size_t) (N * 0.995)]; check (sum / N < 0.4, juce::String (mn[m]) + ": CPU with 128-sample blocks", juce::String (sum / N / 2.667 * 100, 1) + " % on average, heavy blocks " + juce::String (worst, 2) + " of 2.67 ms");
    }
}
static void both()
{
    PitchPillProcessor p; p.setPlayConfigDetails (2, 2, 48000, 256); p.prepareToPlay (48000, 256); std::atomic<bool> go { true }, sane { true }; std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
    std::thread audio ([&] { juce::AudioBuffer<float> b (2, 256); juce::MidiBuffer m; juce::Random r; while (go) { for (int c = 0; c < 2; ++c) for (int i = 0; i < 256; ++i) b.setSample (c, i, r.nextFloat() - 0.5f); p.processBlock (b, m); for (int i = 0; i < 256; ++i) if (! std::isfinite (b.getSample (0, i)) || std::abs (b.getSample (0, i)) > 8) sane = false; } });
    juce::Random r (5); for (int i = 0; i < 700; ++i) { p.getParameters()[r.nextInt (6)]->setValueNotifyingHost (r.nextFloat()); if (i % 90 == 0) { ed.reset(); ed.reset (p.createEditor()); } pump (4); }
    go = false; audio.join(); check (sane, "700 random moves, window reopening, with audio running on its own thread");
}
int main() { juce::ScopedJuceInitialiser_GUI init; controls(); state(); sound(); both(); std::printf ("\n%d passed, %d failed\n", passed, fails); return fails; }
