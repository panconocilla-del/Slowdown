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

    auto field = [&] (const char* t) { return dynamic_cast<ValueField*> (child (t)); };
    auto* ck = dynamic_cast<Knob*> (child ("Cents"));
    const float top = Knob::kTravelTop, bottom = (float) k->getHeight() - Knob::kTravelBottom, gap = (bottom - top) / 4;
    auto at = [&] (int st) { return top + (24 - (float) st) / 48 * (bottom - top); };
    auto st = [&] { return getp (p, "semitones"); };
    auto ct = [&] { return getp (p, "cents"); };

    // 1. five stops, 2. their ratio
    for (auto [want, ratio] : { std::pair<int, double> { 24, 4.0 }, { 12, 2.0 }, { 0, 1.0 }, { -12, 0.5 }, { -24, 0.25 } })
    {
        k->mouseDown (ev (k, at (want))); k->mouseUp (ev (k, at (want))); pump (30);
        check (st() == want && ct() == 0 && p.pitchRatio() == ratio && k->capY() == at (want) && std::abs (field ("Destination frequency")->get() - 440 * ratio) < 1e-9, "stop " + juce::String (want) + ": exact ratio, destination and cap", juce::String (p.pitchRatio(), 4) + "x  " + juce::String (field ("Destination frequency")->get(), 1) + " Hz");
    }

    // 3. thousands of drags, slow and violent, with a different value in CENTS each time
    int off = 0, moved = 0, notNearest = 0, lost = 0, wrongWay = 0, centsMoved = 0, moves = 0;
    for (int round = 0; round < 300; ++round)
    {
        const float c = (float) (r.nextInt (2001) - 1000) / 10.0f; setp (p, "cents", c); const float was = ct(), hold = r.nextFloat() * 24 - 12; float yy = k->capY() + hold; const float before = st();
        k->mouseDown (ev (k, yy)); if (st() != before) ++moved;
        for (int i = 0; i < 40; ++i)
        {
            const float step = (r.nextFloat() - 0.5f) * (round % 3 == 0 ? 3.0f : round % 3 == 1 ? 30.0f : 400.0f), old = st(); yy = juce::jlimit (-200.0f, 600.0f, yy + step); k->mouseDrag (ev (k, yy)); ++moves;
            const float v = st(), place = yy - hold; float nearest = 0, best = 1e9f; for (int o = -24; o <= 24; o += 12) if (std::abs (place - at (o)) < best) { best = std::abs (place - at (o)); nearest = (float) o; }
            if (std::fmod (v, 12.0f) != 0 || std::abs (v) > 24) ++off;
            if (i > 0 && v != nearest && v != old) ++notNearest;
            if (i > 0 && (v - old) * -step < 0) ++wrongWay;
            if (ct() != was) ++centsMoved; if (k->capY() != at ((int) v)) ++lost;
            if (i % 8 == 0) pump (r.nextInt (8));
        }
        const float last = st(); k->mouseUp (ev (k, yy)); if (st() != last) ++lost; pump (round % 10 == 0 ? 300 : 2); if (st() != last || k->capY() != at ((int) last)) ++lost;
    }
    check (off == 0, juce::String (moves) + " drag moves: only -24, -12, 0, +12, +24", juce::String (off)); check (notNearest == 0, "it goes to the nearest octave"); check (wrongWay == 0, "up only raises, down only lowers");
    check (moved == 0, "taking the cap does not move it"); check (lost == 0, "300 releases: value and cap stay where they were left", juce::String (lost)); check (centsMoved == 0, "the fader never touches the cents");

    // slow, one pixel at a time, end to end and past the ends
    setp (p, "cents", 0); setp (p, "semitones", -24); pump (30); { k->mouseDown (ev (k, bottom)); int changes = 0; bool half = true; float last = st(); for (float y1 = bottom; y1 > top - 80; y1 -= 1) { k->mouseDrag (ev (k, y1)); pump (3); if (st() != last) { ++changes; const float mid = (at ((int) last) + at ((int) st())) / 2; half = half && std::abs (y1 - mid) <= 1.01f && st() - last == 12; last = st(); } }
        check (changes == 4 && half && st() == 24, "slow pull, bottom to top: four jumps, each half way between stops", juce::String (changes)); k->mouseUp (ev (k, top - 80)); pump (400); check (st() == 24, "released outside the fader: +24 stays"); }

    // CENTS on its own
    int faderMoved = 0; for (int o : { -24, -12, 0, 12, 24 }) { setp (p, "semitones", (float) o); for (int i = 0; i < 230; ++i) { ck->keyPressed (juce::KeyPress (i < 115 ? juce::KeyPress::upKey : juce::KeyPress::downKey)); if (st() != o || k->capY() != at (o)) ++faderMoved; } ck->mouseDoubleClick (ev (ck, 0, 2));
        for (float c : { -100.0f, 37.5f, 100.0f }) { setp (p, "cents", c); if (std::abs (p.pitchRatio() - std::pow (2.0, o / 12.0 + c / 1200.0)) > 1e-12 || st() != o) ++faderMoved; } setp (p, "cents", 0); }
    check (faderMoved == 0, "CENTS over its whole range at each octave: the fader never moves, ratio = formula");
    setp (p, "cents", 35); for (int i = 0; i < 5; ++i) { k->mouseDown (ev (k, at (12))); k->mouseUp (ev (k, at (12))); k->mouseDoubleClick (ev (k, at (12), 2)); k->mouseDrag (ev (k, at (24), 2)); } check (st() == 0 && ct() == 35, "double-click on the fader: 0, cents untouched", juce::String (st()) + " / " + juce::String (ct()));

    // the jump back: old news from the host during and right after a drag
    { setp (p, "semitones", 0); setp (p, "cents", 0); pump (30); std::atomic<bool> go { true }; k->mouseDown (ev (k, at (0))); k->mouseDrag (ev (k, at (12)));
      std::thread host ([&] { while (go) { setp (p, "semitones", -24); juce::Thread::sleep (3); } }); bool cap = true; for (int i = 0; i < 40; ++i) { k->mouseDrag (ev (k, at (12) + (float) (i % 3))); pump (5); cap = cap && k->capY() == at (12); } go = false; host.join(); k->mouseUp (ev (k, at (12))); const float now = st(); pump (400);
      check (cap && now == 12 && st() == 12 && k->capY() == at (12), "host insists on -24 during the drag: the hand wins and +12 stays", juce::String (st())); }
    { k->mouseDown (ev (k, at (12))); k->mouseDrag (ev (k, at (24))); k->mouseUp (ev (k, at (24))); pump (15); setp (p, "semitones", -12); pump (400); check (st() == -12 && k->capY() == at (-12), "automation after the release is obeyed, nothing old writes over it", juce::String (st())); }
    { int writes = 0; struct L : juce::AudioProcessorListener { int& n; L (int& x) : n (x) {} void audioProcessorParameterChanged (juce::AudioProcessor*, int, float) override { ++n; } void audioProcessorChanged (juce::AudioProcessor*, const ChangeDetails&) override {} } l (writes); p.addListener (&l); for (int i = 0; i < 30; ++i) { ed->createComponentSnapshot (ed->getLocalBounds()); pump (10); } p.removeListener (&l); check (writes == 0, "drawing the window never writes a parameter"); }

    // wheel and keys: an octave at a time
    k->mouseDoubleClick (ev (k, 80, 2)); { juce::MouseWheelDetails w { 0, 0.23f, false, false, false }; juce::String t; for (int i = 0; i < 3; ++i) { k->mouseWheelMove (ev (k, 80), w); t << st() << " "; } w.deltaY = -0.23f; for (int i = 0; i < 5; ++i) { k->mouseWheelMove (ev (k, 80), w); t << st() << " "; } check (t == "12 24 24 12 0 -12 -24 -24 ", "wheel: one octave a notch", t); }
    setp (p, "semitones", 7); k->keyPressed (juce::KeyPress (juce::KeyPress::upKey)); { const float a1 = st(); setp (p, "semitones", 7); k->keyPressed (juce::KeyPress (juce::KeyPress::downKey)); check (a1 == 12 && st() == 0, "from +7 (menu): up goes to +12, down to 0"); }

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
    setp (p, "cents", 12); bool all = true; for (int i = -24; i <= 24; ++i) { iv->set (i); all = all && getp (p, "semitones") == i && getp (p, "cents") == 12; } check (all, "all 49 intervals of the menu, cents untouched");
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
                const double f = 300, want = f * std::pow (2, (st + cents / 100.0) / 12); const int ch = r.nextBool() ? 1 : 2;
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
    {   // the fader jumps between octaves while a note sounds: no clicks, no holes
        const int path[] = { 0, 12, 24, 12, 0, -12, -24, 24, -24, 0 };
        PitchPillProcessor p; setp (p, "mode", (float) m); auto o = run (p, 48000, 256, 5.0, [] (long t) { return 0.4f * (float) std::sin (2 * M_PI * 220 * (double) t / 48000); }, [&] (double s) { setp (p, "semitones", (float) path[juce::jlimit (0, 9, (int) (s / 0.5))]); });
        double drop = 9, pk = 0, kink = 0; for (size_t i = 24000; i + 2400 < o.size(); i += 2400) { double e = 0; for (size_t j = i; j < i + 2400; ++j) { e += o[j] * o[j]; pk = std::max (pk, (double) std::abs (o[j])); kink = std::max (kink, (double) std::abs (o[j] - 2 * o[j - 1] + o[j - 2])); } drop = std::min (drop, std::sqrt (e / 2400)); }
        check (drop > 0.12 && pk < 0.95 && kink < 0.06, juce::String (mn[m]) + ": octave jumps while playing", "quietest 50 ms " + juce::String (20 * std::log10 (drop / 0.283), 1) + " dB, peak " + juce::String (pk, 2) + ", sharpest bend " + juce::String (kink, 4));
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
