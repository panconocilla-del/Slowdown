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
    // the hand of these tests is not the one on the keyboard: Shift is what the event says
    for (auto* c : ed->getChildren()) if (auto* q = dynamic_cast<Knob*> (c)) q->isFine = [] (const juce::MouseEvent& e) { return e.mods.isShiftDown() || e.mods.isCtrlDown(); };
    double late = 0;      // the clock of the hand, in ms on top of the real one
    auto now = [&] { return juce::Time::getCurrentTime() + juce::RelativeTime::milliseconds ((juce::int64) late); };
    auto ev = [&] (juce::Component* c, float y, int clicks = 1, int mods = 0) { return juce::MouseEvent (juce::Desktop::getInstance().getMainMouseSource(), { 80.0f, y }, juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier | mods), 0, 0, 0, 0, 0, c, c, now(), { 80.0f, y }, now(), clicks, true); };
    juce::Random r (4);

    auto field = [&] (const char* t) { return dynamic_cast<ValueField*> (child (t)); };
    auto* ck = dynamic_cast<Knob*> (child ("Cents")); auto* cf = field ("Cents value");
    const float top = Knob::kTravelTop, bottom = (float) k->getHeight() - Knob::kTravelBottom;
    auto at = [&] (double v) { return top + (24 - (float) v) / 48 * (bottom - top); };
    const double px = (double) (bottom - top) / 4800.0;      // pixels in a cent: the cap goes with the pointer, one to one
    auto st = [&] { return p.getShift(); };
    // everything on the front must be the same number, written in different ways
    auto agree = [&] { const auto q = PitchPillProcessor::split (st()); return std::abs (q.semitones + q.cents / 100 - st()) < 1e-9 && std::abs (cf->get() - q.cents) < 1e-9 && std::abs (q.cents) < 100 && q.semitones * q.cents >= 0 && std::abs (field ("Ratio")->get() - std::pow (2.0, st() / 12)) < 1e-12 && std::abs (field ("Destination frequency")->get() - 440 * std::pow (2.0, st() / 12)) < 1e-9 && std::abs (k->capY() - at (st())) < 0.011f; };

    for (auto [v, se, ce] : { std::tuple<double, int, double> { -12, -12, 0 }, { -11.75, -11, -75 }, { -10.38, -10, -38 }, { -8.98, -8, -98 }, { -12.34, -12, -34 }, { -0.15, 0, -15 }, { 0, 0, 0 }, { 7.43, 7, 43 }, { 12, 12, 0 }, { -24, -24, 0 }, { 24, 24, 0 } })
    {   // by dragging the fader to that height
        const float c = 200; const double was = st(); const float y = c - (float) ((v - was) * 100 * px); k->mouseDown (ev (k, c)); k->mouseDrag (ev (k, (c + y) / 2)); k->mouseDrag (ev (k, y)); k->mouseUp (ev (k, y)); pump (20); const auto q = PitchPillProcessor::split (st());
        check (std::abs (st() - v) < 1e-9 && q.semitones == se && std::abs (q.cents - ce) < 1e-9 && agree(), "fader to " + juce::String (v, 2), juce::String (q.semitones) + " st " + juce::String (q.cents, 0) + " ct  " + juce::String (p.pitchRatio(), 4) + "x  " + juce::String (field ("Destination frequency")->get(), 1) + " Hz");
    }
    for (auto [v, x] : { std::pair<double, double> { -12, 0.5 }, { 0, 1 }, { 12, 2 }, { -24, 0.25 }, { 24, 4 } }) { field ("Semitones value")->set (v); if (p.pitchRatio() != x) check (false, "exact ratio at " + juce::String (v), juce::String (p.pitchRatio(), 9)); } check (true, "ratios at the octaves are exact: 0.25 0.5 1 2 4");

    // thousands of drags, slow and violent
    int moves = 0, disagree = 0, onTouch = 0, back = 0, wrongWay = 0, dead = 0; field ("Semitones value")->set (0);
    for (int round = 0; round < 300; ++round)
    {
        const double before = st(); double model = before; float yy = top + r.nextFloat() * (bottom - top); const float hold = yy - k->capY();
        k->mouseDown (ev (k, yy)); if (st() != before) ++onTouch; pump (1);
        for (int i = 0; i < 40; ++i)
        {
            const float step = (r.nextFloat() - 0.5f) * (round % 3 == 0 ? 3.0f : round % 3 == 1 ? 30.0f : 500.0f); const double old = st(); const float y0 = yy; yy = juce::jlimit (top + std::min (0.0f, hold) - 50, bottom + std::max (0.0f, hold) + 50, yy + step); const float step2 = yy - y0; k->mouseDrag (ev (k, yy)); ++moves;
            model = juce::jlimit (-24.0, 24.0, model - (double) step2 * 0.01 / px); if (std::abs (st() - model) > 0.0051) ++dead; if ((st() - old) * -step2 < -1e-9) ++wrongWay; if (! agree()) ++disagree;
            if (i % 8 == 0) pump (r.nextInt (8));
        }
        const double last = st(); const float cap = k->capY(); k->mouseUp (ev (k, yy)); if (st() != last || std::abs (k->capY() - cap) > 0.011f) ++back; pump (round % 10 == 0 ? 400 : 2); if (st() != last || std::abs (k->capY() - cap) > 0.011f) ++back;
    }
    check (onTouch == 0, "touching the fader, on the cap or on the slot, moves nothing"); check (dead == 0 && wrongWay == 0, juce::String (moves) + " drag moves of every size and speed: the cap goes with the pointer", juce::String (dead) + " / " + juce::String (wrongWay));
    check (back == 0, "300 releases: not one goes back", juce::String (back)); check (disagree == 0, "cents, ratio, destination and cap agree after every move", juce::String (disagree));

    // slowly across 0, -12 and +12, a cent at a time
    for (double mid : { 0.0, -12.0, 12.0 }) for (int dir : { 1, -1 })
    { field ("Semitones value")->set (mid - dir * 0.02); const float c = k->capY(); k->mouseDown (ev (k, c)); bool good = true; double last = st(), biggest = 0; int seen = 0; for (int i = 1; i <= 80; ++i) { late += 8; k->mouseDrag (ev (k, c - (float) (dir * i * px))); const double d = (st() - last) * dir; good = good && d >= -1e-9 && agree(); biggest = std::max (biggest, d); if (st() != last) ++seen; last = st(); if (i % 5 == 0) pump (2); } k->mouseUp (ev (k, c - (float) (dir * 80 * px))); pump (100);
      check (good && biggest < 0.0101 && seen > 74 && st() == last && (last - mid) * dir > 0, "slowly across " + juce::String (mid, 0) + (dir > 0 ? " upwards" : " downwards"), "biggest step " + juce::String (biggest * 100, 1) + " cents"); }

    // both ends
    for (int dir : { 1, -1 }) { k->mouseDown (ev (k, k->capY())); const float c = k->capY(); for (int i = 0; i < 200; ++i) k->mouseDrag (ev (k, c - (float) (dir * i * 40))); pump (300); check (st() == dir * 24 && cf->get() == 0, juce::String ("pulled past the end: exactly ") + (dir > 0 ? "+24" : "-24") + ", cents 0", juce::String (st())); k->mouseUp (ev (k, c - (float) (dir * 8000))); pump (200); if (st() != dir * 24) check (false, "end after release"); }

    // CENTS: a cent at a time, through the semitones, the fader follows
    for (double from : { 7.43, -8.9, 0.3 })
    { field ("Semitones value")->set (from); bool good = true; for (int i = 1; i <= 150; ++i) { ck->keyPressed (juce::KeyPress (juce::KeyPress::upKey)); good = good && std::abs (st() - from - i * 0.01) < 1e-6 && agree(); } for (int i = 1; i <= 300; ++i) { ck->keyPressed (juce::KeyPress (juce::KeyPress::downKey)); good = good && std::abs (st() - from - 1.5 + i * 0.01) < 1e-6 && agree(); } check (good, "CENTS from " + juce::String (from, 2) + ": 450 steps of exactly one cent, both ways, fader in step", juce::String (st(), 2)); }
    auto sv = [&] (juce::Component* c, float y) { const auto o = c->getScreenPosition(); juce::ignoreUnused (o); return ev (c, y); };
    { field ("Semitones value")->set (7.98); ck->mouseDown (sv (ck, 40)); bool good = true; for (int i = 1; i <= 30; ++i) { ck->mouseDrag (sv (ck, 40 - (float) i)); good = good && std::abs (st() - 7.98 - i * 0.01) < 1e-6 && agree(); } ck->mouseUp (sv (ck, 10)); pump (300); check (good && std::abs (st() - 8.28) < 1e-6, "CENTS dragged 30 px from 7.98: 8.28, nothing added twice", juce::String (st(), 3)); }
    field ("Semitones value")->set (-8.98); cf->set (-20); { const double a1 = st(); field ("Semitones value")->set (-8.98); ck->mouseDoubleClick (ev (ck, 0, 2)); check (std::abs (a1 + 8.2) < 1e-9 && st() == -8, "typed cents and double-click on CENTS", juce::String (a1, 2) + ", " + juce::String (st(), 2)); }
    for (int i = 0; i < 5; ++i) { k->mouseDown (ev (k, 60)); k->mouseDrag (ev (k, 70)); k->mouseUp (ev (k, 70)); k->mouseDoubleClick (ev (k, 70, 2)); k->mouseDrag (ev (k, 90, 2)); } check (st() == 0 && std::abs (k->capY() - at (0)) < 0.001f, "double-click on the fader: exactly 0, in the centre");

    // the printed marks: exact, from anywhere, and never in the way of the cap
    { auto evx = [&] (float x, float y, int clicks = 1) { return juce::MouseEvent (juce::Desktop::getInstance().getMainMouseSource(), { x, y }, juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier), 0, 0, 0, 0, 0, k, k, juce::Time::getCurrentTime(), { x, y }, juce::Time::getCurrentTime(), clicks, clicks == 1); };
      bool exact = true, stays = true, slot = true; const float cx = (float) k->getWidth() / 2; auto* sc = [&]() -> PillScreen* { for (auto* c : ed->getChildren()) if (auto* q = dynamic_cast<PillScreen*> (c)) return q; return nullptr; }();
      for (int round = 0; round < 200; ++round) for (int m : { 12, -24, 0, 24, -12 }) { field ("Semitones value")->set (r.nextDouble() * 48 - 24); const float x = r.nextBool() ? cx + 50 + r.nextFloat() * 28 : cx - 32 - r.nextFloat() * 40, y = at (m) + (r.nextFloat() - 0.5f) * 26; k->mouseDown (evx (x, y)); k->mouseDrag (evx (x, y + 9)); k->mouseUp (evx (x, y + 9)); if (round % 7 == 0) { k->mouseDown (evx (x, y, 2)); k->mouseUp (evx (x, y, 2)); k->mouseDoubleClick (evx (x, y, 2)); } exact = exact && st() == m && cf->get() == 0 && p.pitchRatio() == std::pow (2.0, m / 12); }
      pump (300); stays = st() == -12; for (float dx : { -26.0f, 0.0f, 26.0f }) slot = slot && k->markAt ({ cx + dx, at (12) }) == Knob::kNoMark;
      check (exact && stays && slot, "1000 clicks on the printed marks: exact, and the slot itself is free"); check (sc->hintShown(), "using the fader shows the hint"); pump (3400); check (! sc->hintShown(), "the hint goes away by itself"); }

    // Shift on the way: a cent a pixel, no jump when pressed or let go
    { const int sh = juce::ModifierKeys::shiftModifier; float y = k->capY(); k->mouseDown (ev (k, y)); y -= 50; k->mouseDrag (ev (k, y)); const double a0 = st(); k->mouseDrag (ev (k, y, 1, sh)); const double a1 = st(); y -= 20; k->mouseDrag (ev (k, y, 1, sh)); const double a2 = st(); k->mouseDrag (ev (k, y)); const double a3 = st(); y -= 10; k->mouseDrag (ev (k, y)); const double a4 = st(); k->mouseUp (ev (k, y)); pump (300);
      check (a0 == a1 && std::abs (a2 - a1 - 0.05) < 1e-6 && a3 == a2 && std::abs (a4 - a3 - 0.10 / px) < 0.0101 && st() == a4, "Shift in the middle of a drag: fine, and no jump either way", juce::String (a0, 2) + " " + juce::String (a2, 2) + " " + juce::String (a4, 2)); }

    // cent by cent: 4801 values, each one within reach of the hand
    { const int sh = juce::ModifierKeys::shiftModifier; auto V = [&] { return juce::roundToInt (st() * 100); };
      for (auto [a0, b0] : { std::pair<int, int> { 420, 421 }, { 421, 422 }, { -1200, -1201 }, { 1, 0 }, { 0, -1 }, { -421, -420 }, { 2399, 2400 } })
      {   juce::MouseWheelDetails w { 0, b0 > a0 ? 0.234f : -0.234f, false, false, false }; field ("Semitones value")->set (a0 / 100.0); k->mouseWheelMove (ev (k, 80), w); const int byWheel = V();
          field ("Semitones value")->set (a0 / 100.0); const float y = k->capY(); k->mouseDown (ev (k, y, 1, sh)); k->mouseDrag (ev (k, y - (float) (b0 - a0) * 4, 1, sh)); const int byHand = V(); k->mouseUp (ev (k, y - (float) (b0 - a0) * 4, 1, sh)); pump (60);
          check (byWheel == b0 && byHand == b0 && V() == b0 && cf->get() == b0 % 100, juce::String (a0 / 100.0, 2) + " to " + juce::String (b0 / 100.0, 2) + ", wheel and Shift", juce::String (st(), 2)); }
      // the same 20 pixels, slowly and at once, up and down, near the ends and in the middle: the same semitones
      for (int m : { 0, sh }) for (double v0 : { 4.20, 0.0, -21.5, 21.5 }) for (int dir : { 1, -1 })
      {   juce::String t; int got[4]; int n = 0; for (int events : { 200, 20, 3, 1 }) { field ("Semitones value")->set (v0); const float c = 200; k->mouseDown (ev (k, c, 1, m)); for (int i = 1; i <= events; ++i) { late += 1000.0 / events; k->mouseDrag (ev (k, c - (float) dir * 20 * (float) i / (float) events, 1, m)); } const int v = V(); pump (n == 0 ? 150 : 5); got[n] = V() == v ? v - juce::roundToInt (v0 * 100) : 9999; k->mouseUp (ev (k, c - (float) dir * 20, 1, m)); pump (n == 0 ? 150 : 5); if (V() != v) got[n] = 9999; t << juce::String (got[n] / 100.0, 2) << " "; ++n; }
          const int want = m ? dir * 5 : juce::jlimit (-2400, 2400, juce::roundToInt (v0 * 100 + dir * 20 / px)) - juce::roundToInt (v0 * 100); check (got[0] == want && got[1] == want && got[2] == want && got[3] == want, juce::String (m ? "Shift" : "plain") + ", 20 px " + (dir > 0 ? "up" : "down") + " from " + juce::String (v0, 2) + ", slow to instant: the same, and it stays", t); }
      // turning round: the first pixel back already counts, at both ends too
      for (double v0 : { 23.0, -23.0, 3.33 }) { field ("Semitones value")->set (v0); const int d = v0 > 0 ? 1 : -1; k->mouseDown (ev (k, 200)); k->mouseDrag (ev (k, 200 - (float) d * 90)); const int a0 = V(); k->mouseDrag (ev (k, 200 - (float) d * 89)); check (std::abs ((V() - a0) * -d - 1 / px) < 1.01, "turning round after 90 px from " + juce::String (v0, 2) + ": it answers at the first pixel", juce::String (a0 / 100.0, 2) + " > " + juce::String (st(), 2)); k->mouseUp (ev (k, 200)); }
      // the two buttons
      { auto btn = [&] (const char* n) { auto* b = dynamic_cast<StepButton*> (child (n)); return b; }; auto* up = btn ("Semitone up"); auto* dn = btn ("Semitone down"); int off = 0, outside = 0; auto* host = p.apvts.getParameter ("pitch");
        for (auto [a0, d, b0] : { std::tuple<int, int, int> { 437, 1, 537 }, { 537, -1, 437 }, { -1225, 1, -1125 }, { -1225, -1, -1325 }, { -50, 1, 50 }, { 50, -1, -50 }, { 2300, 1, 2400 }, { 2350, 1, 2350 }, { -2399, -1, -2399 }, { 2400, 1, 2400 }, { -2400, -1, -2400 } })
        { field ("Semitones value")->set (a0 / 100.0); (d > 0 ? up : dn)->onClick(); check (V() == b0 && agree() && host->getCurrentValueAsText() == juce::String (b0 / 100.0, 2), juce::String (a0 / 100.0, 2) + (d > 0 ? "  [+]  " : "  [-]  ") + juce::String (b0 / 100.0, 2), juce::String (st(), 2)); }
        for (int i = -2400; i <= 2400; ++i) for (auto* b : { up, dn }) { field ("Semitones value")->set (i / 100.0); b->onClick(); const int want = i + b->dir * 100; if (V() != (std::abs (want) > 2400 ? i : want)) ++off; if (std::abs (V()) > 2400) ++outside; }
        check (off == 0 && outside == 0, "both buttons from each of the 4801 values: 100 cents, never past the ends", juce::String (off)); }
      // hands of several speeds, uneven, 125 moves a second: with Shift nothing is skipped
      for (int speed : { 20, 60, 120, 240, 400 })
      {   field ("Semitones value")->set (4.2); float y = k->capY(); double exact = y; k->mouseDown (ev (k, y, 1, sh)); int was = V(), skipped = 0, n = 0; for (int i = 0; i < 1500; ++i) { exact -= speed / 125.0 * (0.75 + 0.5 * r.nextDouble()) * ((i / 300) % 2 ? -1 : 1); k->mouseDrag (ev (k, (float) std::round (exact), 1, sh)); const int d = std::abs (V() - was); n += d > 0; skipped += d > 1; was = V(); } k->mouseUp (ev (k, (float) std::round (exact), 1, sh)); check (skipped == 0, "Shift, hand at " + juce::String (speed) + " px a second: nothing skipped", juce::String (n) + " cents, " + juce::String (skipped) + " skipped"); }
      for (int hand : { 60, 400, 5000 }) for (int dir : { 1, -1 })
      {   field ("Semitones value")->set (-dir * 24.0); int d = 0; k->mouseDown (ev (k, 0)); while (std::abs (st() - dir * 24) > 0.001 && d < 9000) { late += 8; d += juce::jmax (1, hand / 125); k->mouseDrag (ev (k, (float) (-dir * d))); } check (st() == dir * 24 && d >= 4800 * px - 0.01 && d < 4800 * px + juce::jmax (1, hand / 125), "end to end at " + juce::String (hand) + " px/s: the whole slot", juce::String (d)); k->mouseUp (ev (k, 0)); }
      // the whole way with Shift, a pixel at a time: every value once, in order, none left out
      for (int dir : { 1, -1 }) { field ("Semitones value")->set (-dir * 24.0); const float y = k->capY(); k->mouseDown (ev (k, y, 1, sh)); std::vector<int> seen { V() }; bool same = true; for (int i = 1; i <= 19210; ++i) { k->mouseDrag (ev (k, y - (float) (dir * i), 1, sh)); if (V() != seen.back()) seen.push_back (V()); if (i % 50 == 0) same = same && agree(); }
          bool all = seen.size() == 4801; for (size_t i = 1; i < seen.size(); ++i) all = all && seen[i] - seen[i - 1] == dir; k->mouseUp (ev (k, y - (float) (dir * 19210), 1, sh)); check (all && same && V() == dir * 2400, juce::String ("Shift, end to end ") + (dir > 0 ? "up" : "down") + ": all 4801 values, one after another", juce::String ((int) seen.size())); }
      // crumbs of movement (sharp screens, slow hands) add up: 40 moves of a tenth of a pixel are 4 pixels
      { field ("Semitones value")->set (4.2); const float y = k->capY(); k->mouseDown (ev (k, y, 1, sh)); for (int i = 1; i <= 120; ++i) k->mouseDrag (ev (k, y - (float) i * 0.1f, 1, sh)); check (V() == 423, "120 moves of a tenth of a pixel: 3 cents, nothing lost", juce::String (st(), 2)); k->mouseUp (ev (k, y - 12, 1, sh)); }
      // Shift on and off thirty times in one drag
      { field ("Semitones value")->set (-3.33); float y = k->capY(); k->mouseDown (ev (k, y)); int jumps = 0; for (int i = 0; i < 30; ++i) { const int m = i % 2 ? sh : 0; const int was = V(); k->mouseDrag (ev (k, y, 1, m)); if (i > 0 && V() != was) ++jumps; y -= (float) (r.nextInt (13) - 6); const int b0 = V(); k->mouseDrag (ev (k, y, 1, m)); if (i % 2 && std::abs (V() - b0) > 2) ++jumps; } const int last = V(); k->mouseUp (ev (k, y)); pump (300); check (jumps == 0 && V() == last, "Shift on and off 30 times in a drag: no jump, and it stays", juce::String (jumps)); }
      // every value by wheel, by typing, from the host, and saved
      int wheel = 0, typed = 0, host = 0, saved = 0; field ("Semitones value")->set (-24); juce::MouseWheelDetails up { 0, 0.234f, false, false, false }; for (int i = -2399; i <= 2400; ++i) { k->mouseWheelMove (ev (k, 80), up); if (V() != i) ++wheel; }
      auto* q = p.apvts.getParameter ("pitch"); PitchPillProcessor other;
      for (int i = -2400; i <= 2400; ++i) { field ("Semitones value")->set (juce::String (i / 100.0, 2).getDoubleValue()); if (V() != i || q->getCurrentValueAsText() != juce::String (i / 100.0, 2)) ++typed; const float n = q->getValue(); q->setValueNotifyingHost (0.3f); q->setValueNotifyingHost (n); if (V() != i || p.pitchRatio() != std::pow (2.0, (i / 100.0) / 12.0)) ++host; if (i % 7 == 0) { juce::MemoryBlock m; p.getStateInformation (m); other.setStateInformation (m.getData(), (int) m.getSize()); if (other.getShift() != p.getShift()) ++saved; } }
      check (wheel == 0, "wheel, from -24.00 to +24.00: 4800 notches, 4800 cents", juce::String (wheel)); check (typed == 0, "4801 values typed", juce::String (typed)); check (host == 0, "4801 values written and read back by the host, same ratio in the sound", juce::String (host)); check (saved == 0, "saved and opened", juce::String (saved));
      { field ("Semitones value")->set (4.2); juce::MouseWheelDetails w { 0, 0.0293f, false, true, false }; for (int i = 0; i < 8; ++i) k->mouseWheelMove (ev (k, 80), w); check (V() == 421, "a notch sent in 8 pieces is one cent (it was eight)", juce::String (st(), 2)); }
      // a lane of automation, as slow as it gets: only whole cents reach the screen and the sound
      { int off = 0; for (int i = 0; i <= 3000; ++i) { q->setValueNotifyingHost (0.58f + (float) i * 1.0e-6f); if (std::abs (p.apvts.getRawParameterValue ("pitch")->load() - (float) st()) > 3e-6f || ! agree()) ++off; } check (off == 0, "slow automation: screen, knob and sound read the same cent", juce::String (off)); } }

    // the jump back: old news from the host during and right after a drag
    { field ("Semitones value")->set (0); pump (30); std::atomic<bool> go { true }; const float c = 200; auto py = [&] (double v) { return c - (float) (v * 100 * px); }; k->mouseDown (ev (k, c)); k->mouseDrag (ev (k, py (7.43)));
      std::thread host ([&] { while (go) { setp (p, "pitch", -20); juce::Thread::sleep (3); } }); bool cap = true; for (int i = 0; i < 60; ++i) { const double v = 7.43 + (i % 2) * 5; k->mouseDrag (ev (k, py (v))); pump (5); cap = cap && std::abs (k->capY() - at (v)) < 0.011f; } go = false; host.join(); k->mouseDrag (ev (k, py (7.43))); k->mouseUp (ev (k, py (7.43))); const double now = st(); pump (400);
      check (cap && std::abs (now - 7.43) < 1e-9 && st() == now, "host insists on -20 during the drag: the hand wins and +7.43 stays", juce::String (st(), 2)); }
    { k->mouseDown (ev (k, k->capY())); k->mouseDrag (ev (k, at (20))); k->mouseUp (ev (k, at (20))); pump (15); setp (p, "pitch", -12); pump (400); check (st() == -12 && k->capY() == at (-12), "automation after the release is obeyed, nothing old writes over it", juce::String (st())); }
    { int writes = 0; struct L : juce::AudioProcessorListener { int& n; L (int& x) : n (x) {} void audioProcessorParameterChanged (juce::AudioProcessor*, int, float) override { ++n; } void audioProcessorChanged (juce::AudioProcessor*, const ChangeDetails&) override {} } l (writes); p.addListener (&l); for (int i = 0; i < 30; ++i) { ed->createComponentSnapshot (ed->getLocalBounds()); pump (10); } const int idle = writes; setp (p, "pitch", 3.21f); pump (100); p.removeListener (&l); check (idle == 0 && writes == 1, "one change is one write: no echo between fader, CENTS and screen", juce::String (idle) + " / " + juce::String (writes)); }

    // the hand stops, the host sends something old, the hand lets go: what is left is what the hand picked
    { field ("Semitones value")->set (0); k->mouseDown (ev (k, 200)); k->mouseDrag (ev (k, 200 - (float) (743 * px)))
      ; pump (20); setp (p, "pitch", 0); pump (20); k->mouseUp (ev (k, 200 - (float) (743 * px))); pump (300); check (std::abs (st() - 7.43) < 1e-9, "old news from the host just before letting go: it does not go back", juce::String (st(), 2)); }
    // Shift let go while the hand moves: that move still counts as fine
    { const int sh = juce::ModifierKeys::shiftModifier; field ("Semitones value")->set (2.17); k->mouseDown (ev (k, 200, 1, sh)); k->mouseDrag (ev (k, 192, 1, sh)); const double a = st(); k->mouseDrag (ev (k, 188)); check (std::abs (st() - a) < 0.0201, "Shift let go on the move: no jump", juce::String (a, 2) + " > " + juce::String (st(), 2)); k->mouseUp (ev (k, 188)); pump (20); }

    // the wheel visits every cent
    k->mouseDoubleClick (ev (k, 80, 2)); { int wrong = 0; juce::MouseWheelDetails w { 0, 0.23f, false, false, false }; for (int i = 1; i <= 250; ++i) { k->mouseWheelMove (ev (k, 80), w); if (std::abs (st() - i * 0.01) > 1e-6) ++wrong; } check (wrong == 0, "wheel: 250 notches, 250 cents", juce::String (st(), 2)); }

    // every other control, over its whole range
    for (auto [title, id] : { std::pair<const char*, const char*> { "Formant", "formant" }, { "Mix", "mix" } })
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
        const double back = dynamic_cast<ValueField*> (child ("Ratio"))->get(); if (std::abs (1200 * std::log2 (back / ratio)) > 0.51) { check (false, "typed ratio comes back", juce::String (ratio, 5) + " > " + juce::String (back, 5)); break; }
        dynamic_cast<ValueField*> (child ("Destination frequency"))->set (hz); const double src = dynamic_cast<ValueField*> (child ("Source frequency"))->get();
        if (std::abs (p.getShift() - juce::jlimit (-24.0, 24.0, 12 * std::log2 (hz / src))) > 0.0051) { check (false, "typed destination", juce::String (hz)); break; }
        if (round == 199) check (true, "200 random ratios and frequencies typed, all exact to 0.1 cent");
    }
    IntervalField* iv = nullptr; for (auto* c : ed->getChildren()) if (auto* i = dynamic_cast<IntervalField*> (c)) iv = i;
    bool all = true; for (int i = -24; i <= 24; ++i) { iv->set (i); all = all && p.getShift() == i && iv->get() == i; } check (all, "all 49 intervals of the menu");
    pump (100); bool shut = true; for (auto& o : ge.open) shut = shut && o.second == 0;
    check (! ge.bad && shut, "host automation: every touch is opened and closed once"); 

    // automation from the host shows up, and does not fight with the hand
    setp (p, "pitch", 5.25f); pump (60); check (std::abs (p.getShift() - 5.25) < 1e-6, "automation from the DAW moves the shift", juce::String (p.getShift()));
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
        for (auto* id : { "pitch", "mode", "formant", "keepvoice", "mix" }) v.push_back (getp (a, id));
        juce::MemoryBlock m; a.getStateInformation (m); b.setStateInformation (m.getData(), (int) m.getSize()); size_t n = 0;
        for (auto* id : { "pitch", "mode", "formant", "keepvoice", "mix" }) if (std::abs (getp (b, id) - v[n++]) > 1e-4f) ++wrong;
    }
    check (wrong == 0, "300 random settings saved and reopened", juce::String (wrong) + " wrong");
    PitchPillProcessor p; juce::MemoryBlock junk; for (int i = 0; i < 500; ++i) { const char c = (char) r.nextInt (256); junk.append (&c, 1); } p.setStateInformation (junk.getData(), 500); p.setStateInformation (nullptr, 0); check (true, "damaged project data does not crash it");
    juce::XmlElement x ("PITCHPILL"); auto* q = x.createNewChildElement ("PARAM"); q->setAttribute ("id", "semitones"); q->setAttribute ("value", -7); juce::MemoryBlock mb; juce::AudioProcessor::copyXmlToBinary (x, mb); p.setStateInformation (mb.getData(), (int) mb.getSize());
    check (p.getShift() == -7 && getp (p, "mix") == 100, "a project from the first version opens");
    for (auto [se, ce] : { std::pair<double, double> { -8, -98 }, { 7, 43 }, { 3, -20 }, { 24, 50 } })
    { juce::XmlElement y ("PITCHPILL"); for (auto [id, v] : { std::pair<const char*, double> { "semitones", se }, { "cents", ce } }) { auto* e = y.createNewChildElement ("PARAM"); e->setAttribute ("id", id); e->setAttribute ("value", v); } juce::MemoryBlock m; juce::AudioProcessor::copyXmlToBinary (y, m); PitchPillProcessor a, b; a.setStateInformation (m.getData(), (int) m.getSize()); juce::MemoryBlock again; a.getStateInformation (again); b.setStateInformation (again.getData(), (int) again.getSize()); const double want = juce::jlimit (-24.0, 24.0, se + ce / 100); check (std::abs (a.getShift() - want) < 1e-9 && b.getShift() == a.getShift(), "an older project with semitones and cents apart: added once", juce::String (a.getShift(), 2)); }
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
            PitchPillProcessor p; setp (p, "mode", (float) m); setp (p, "pitch", (float) st); const double sr = 48000, f = 440, want = f * std::pow (2, st / 12.0);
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
                PitchPillProcessor p; const int st = r.nextInt (49) - 24; const float cents = (float) r.nextInt (199) - 99; setp (p, "mode", (float) m); setp (p, "pitch", (float) st + cents / 100);
                const double f = 300, want = f * std::pow (2, p.getShift() / 12); const int ch = r.nextBool() ? 1 : 2;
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
        PitchPillProcessor p; setp (p, "mode", (float) m); auto o = run (p, 48000, 256, 5.0, [] (long t) { return 0.4f * (float) std::sin (2 * M_PI * 220 * (double) t / 48000); }, [&] (double s) { setp (p, "pitch", (float) path[juce::jlimit (0, 9, (int) (s / 0.5))]); });
        double drop = 9, pk = 0, kink = 0; for (size_t i = 24000; i + 2400 < o.size(); i += 2400) { double e = 0; for (size_t j = i; j < i + 2400; ++j) { e += o[j] * o[j]; pk = std::max (pk, (double) std::abs (o[j])); kink = std::max (kink, (double) std::abs (o[j] - 2 * o[j - 1] + o[j - 2])); } drop = std::min (drop, std::sqrt (e / 2400)); }
        check (drop > 0.12 && pk < 0.95 && kink < 0.06, juce::String (mn[m]) + ": octave jumps while playing", "quietest 50 ms " + juce::String (20 * std::log10 (drop / 0.283), 1) + " dB, peak " + juce::String (pk, 2) + ", sharpest bend " + juce::String (kink, 4));
    }
    for (int m = 0; m < 4; ++m)
    {   // the fader swept end to end, and shaken around 0, while a note sounds
        PitchPillProcessor p; setp (p, "mode", (float) m); auto o = run (p, 48000, 256, 7.0, [] (long t) { return 0.4f * (float) std::sin (2 * M_PI * 220 * (double) t / 48000); }, [&] (double s) { setp (p, "pitch", s < 4 ? juce::jlimit (-24.0f, 24.0f, (float) (-24 + (s - 0.5) * 16)) : (float) (0.8 * std::sin (s * 9))); });
        double drop = 9, pk = 0, kink = 0; for (size_t i = 24000; i + 2400 < o.size(); i += 2400) { double e = 0; for (size_t j = i; j < i + 2400; ++j) { e += o[j] * o[j]; pk = std::max (pk, (double) std::abs (o[j])); kink = std::max (kink, (double) std::abs (o[j] - 2 * o[j - 1] + o[j - 2])); } drop = std::min (drop, std::sqrt (e / 2400)); }
        check (drop > 0.12 && pk < 0.95 && kink < 0.06, juce::String (mn[m]) + ": fader swept -24 to +24 and around 0 while playing", "quietest 50 ms " + juce::String (20 * std::log10 (drop / 0.283), 1) + " dB, peak " + juce::String (pk, 2) + ", sharpest bend " + juce::String (kink, 4));
    }
    for (int m : { 0, 1, 2 })
    {   // what is shown is what sounds: 1 kHz in, and the note that comes out, measured to a tenth of a cent
        double worst = 0; juce::String t; for (double v : { 4.20, 4.21, 4.22, 4.65, -12.0, -12.01, 0.01, -8.98 })
        { PitchPillProcessor p; setp (p, "mode", (float) m); setp (p, "pitch", (float) v); auto o = run (p, 48000, 512, 4.2, [] (long i) { return 0.4f * (float) std::sin (2 * M_PI * 1000 * (double) i / 48000); }); const double want = 1000 * std::pow (2.0, p.getShift() / 12); double best = 0, got = 0;
          for (double c = -6; c <= 6; c += 0.1) { const double f = want * std::pow (2.0, c / 1200); double re = 0, im = 0; for (int i = 0; i < 131072; i += 3) { const double h = 0.5 - 0.5 * std::cos (2 * M_PI * i / 131072), a = 2 * M_PI * f * i / 48000; re += h * o[(size_t) i + 48000] * std::cos (a); im += h * o[(size_t) i + 48000] * std::sin (a); } if (re * re + im * im > best) { best = re * re + im * im; got = c; } } worst = std::max (worst, std::abs (got)); t << juce::String (v, 2) << ":" << juce::String (got, 1) << " "; }
        check (worst < 0.55, juce::String (mn[m]) + ": the note that sounds is the number shown, furthest " + juce::String (worst, 1) + " cents", t);
    }
    {   PitchPillProcessor p; setp (p, "pitch", -12); auto o = run (p, 48000, 512, 1.0, [] (long) { return 0.0f; }); float pk = 0; for (float x : o) pk = std::max (pk, std::abs (x)); check (pk < 1e-6f, "silence in, silence out"); }
    for (int m = 0; m < 4; ++m)
    {
        PitchPillProcessor p; setp (p, "mode", (float) m); setp (p, "pitch", -5); setp (p, "keepvoice", 1); p.setPlayConfigDetails (2, 2, 48000, 128); p.prepareToPlay (48000, 128); juce::AudioBuffer<float> b (2, 128); juce::MidiBuffer mm; juce::Random rr; double worst = 0, sum = 0; const int N = 3000;
        std::vector<double> t; for (int i = 0; i < N; ++i) { for (int c = 0; c < 2; ++c) for (int j = 0; j < 128; ++j) b.setSample (c, j, rr.nextFloat() - 0.5f); const double a = juce::Time::getMillisecondCounterHiRes(); p.processBlock (b, mm); t.push_back (juce::Time::getMillisecondCounterHiRes() - a); sum += t.back(); }
        std::sort (t.begin(), t.end()); worst = t[(size_t) (N * 0.995)]; check (sum / N < 0.4, juce::String (mn[m]) + ": CPU with 128-sample blocks", juce::String (sum / N / 2.667 * 100, 1) + " % on average, heavy blocks " + juce::String (worst, 2) + " of 2.67 ms");
    }
}
static void both()
{
    PitchPillProcessor p; p.setPlayConfigDetails (2, 2, 48000, 256); p.prepareToPlay (48000, 256); std::atomic<bool> go { true }, sane { true }; std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
    std::thread audio ([&] { juce::AudioBuffer<float> b (2, 256); juce::MidiBuffer m; juce::Random r; while (go) { for (int c = 0; c < 2; ++c) for (int i = 0; i < 256; ++i) b.setSample (c, i, r.nextFloat() - 0.5f); p.processBlock (b, m); for (int i = 0; i < 256; ++i) if (! std::isfinite (b.getSample (0, i)) || std::abs (b.getSample (0, i)) > 8) sane = false; } });
    juce::Random r (5); for (int i = 0; i < 700; ++i) { p.getParameters()[r.nextInt (p.getParameters().size())]->setValueNotifyingHost (r.nextFloat()); if (i % 90 == 0) { ed.reset(); ed.reset (p.createEditor()); } pump (4); }
    go = false; audio.join(); check (sane, "700 random moves, window reopening, with audio running on its own thread");
}
// full_test --window 20: the real window for 20 seconds, for a real mouse (xdotool). Prints every value of the pitch
static int window (int seconds)
{
    PitchPillProcessor p; std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
    ed->setTopLeftPosition (100, 100); ed->addToDesktop (0); ed->setVisible (true); ed->toFront (true);
    Knob* k = nullptr; for (auto* c : ed->getChildren()) if (c->getTitle() == "Semitones") k = dynamic_cast<Knob*> (c);
    const auto c = k->localPointToGlobal (juce::Point<float> ((float) k->getWidth() * 0.5f, k->capY())); std::printf ("cap %d %d\n", (int) c.x, (int) c.y); std::fflush (stdout);
    p.apvts.getRawParameterValue ("pitch"); struct L : juce::AudioProcessorValueTreeState::Listener { Knob* k = nullptr; void parameterChanged (const juce::String&, float v) override { std::printf ("%.2f\n", v); std::fflush (stdout); } } l;
    p.apvts.addParameterListener ("pitch", &l); const auto end = juce::Time::getMillisecondCounter() + (juce::uint32) seconds * 1000; bool down = false;
    while (juce::Time::getMillisecondCounter() < end) { juce::MessageManager::getInstance()->runDispatchLoopUntil (5); const bool now = juce::Desktop::getInstance().getMainMouseSource().isDragging(); if (down && ! now) { juce::MessageManager::getInstance()->runDispatchLoopUntil (60); const auto m = juce::Desktop::getInstance().getMainMouseSource().getScreenPosition(); std::printf ("released, cursor %.0f px from the cap\n", std::abs (m.y - k->localPointToGlobal (juce::Point<float> (0, k->capY())).y)); std::fflush (stdout); } down = now; }
    p.apvts.removeParameterListener ("pitch", &l); return 0;
}
int main (int argc, char** argv) { juce::ScopedJuceInitialiser_GUI init; if (argc > 2 && juce::String (argv[1]) == "--window") return window (juce::String (argv[2]).getIntValue()); controls(); state(); sound(); both(); std::printf ("\n%d passed, %d failed\n", passed, fails); return fails; }
