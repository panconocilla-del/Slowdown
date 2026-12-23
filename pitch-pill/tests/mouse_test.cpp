// The fader in a real window, moved with the system's own mouse: whole screen pixels, real buttons, real Shift.
// Windows: SetCursorPos and SendInput. Linux: xdotool (xvfb-run mouse_test). Do not touch the mouse meanwhile.
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <cstdio>
#include "hand.h"

static int fails = 0, passed = 0;
static void pump (int ms) { juce::MessageManager::getInstance()->runDispatchLoopUntil (ms); }
static void check (bool ok, const juce::String& what, const juce::String& got) { ok ? ++passed : ++fails; std::printf ("%s %s\n       %s\n", ok ? "ok  " : "FAIL", what.toRawUTF8(), got.toRawUTF8()); std::fflush (stdout); }

int main (int argc, char** argv)      // mouse_test 1.5: as on a screen at 150 %
{
    juce::ScopedJuceInitialiser_GUI init;
    if (argc > 1) juce::Desktop::getInstance().setGlobalScaleFactor (juce::String (argv[1]).getFloatValue());
    PitchPillProcessor p;
    std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
    // a window around it that follows its size, as a DAW does
    struct Holder : juce::Component { void childBoundsChanged (juce::Component* c) override { setSize (c->getBoundsInParent().getWidth(), c->getBoundsInParent().getHeight()); } } holder;
    auto* pill = dynamic_cast<PitchPillEditor*> (ed.get());
    p.apvts.state.setProperty ("windowSize", 100, nullptr);
    holder.addAndMakeVisible (*ed);
    ed->setTopLeftPosition (0, 0);
    holder.setBounds (60, 40, ed->getWidth(), ed->getHeight());
    holder.addToDesktop (0);
    holder.setVisible (true);
    holder.toFront (true);
    pump (500);
    Knob* k = nullptr;
    for (auto* c : ed->getChildren()) if (c->getTitle() == "Semitones") k = dynamic_cast<Knob*> (c);
    // every drag the window gets. The next pixel waits for the one before to arrive: two that arrive together are
    // one move of two pixels, for Windows too, and here each one has to be seen by itself
    struct Ear : juce::MouseListener { int drags = 0; bool shift = false; void mouseDrag (const juce::MouseEvent& e) override { ++drags; shift = e.mods.isShiftDown(); } } ear;
    k->addMouseListener (&ear, false);
    int lost = 0, moved = 0; double waited = 0, longest = 0;
    auto* host = p.apvts.getParameter ("pitch");
    // the parameter as the host has it, not the text on the screen
    auto cents = [&] { return juce::roundToInt ((double) host->convertFrom0to1 (host->getValue()) * 100.0); };
    auto text = [] (int c) { return juce::String (c / 100.0, 2); };
    auto set = [&] (int c) { host->setValueNotifyingHost (host->convertTo0to1 ((float) c / 100.0f)); pump (30); };
    auto grab = [&]
    {
        const auto g = k->localPointToGlobal (juce::Point<float> ((float) k->getWidth() * 0.5f, k->capY()));
        const double s = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay()->scale;
        hand::at (juce::roundToInt (g.x * s), juce::roundToInt (g.y * s)); pump (30);
        hand::button (true); pump (100);
    };
    auto letGo = [&] { pump (80); hand::button (false); pump (60); };
    // moves of dy pixels, one by one; the values seen on the way, each one once
    auto drag = [&] (int moves, int dy)
    {
        std::vector<int> v { cents() };
        for (int i = 0; i < moves; ++i) {
            const int before = ear.drags; const double t0 = juce::Time::getMillisecondCounterHiRes();
            hand::by (dy); ++moved;
            while (ear.drags == before && juce::Time::getMillisecondCounterHiRes() - t0 < 500) pump (1);
            const double ms = juce::Time::getMillisecondCounterHiRes() - t0; waited += ms; longest = std::max (longest, ms);
            if (ear.drags == before) ++lost;
            if (cents() != v.back()) v.push_back (cents());
        }
        return v;
    };
    auto list = [&] (const std::vector<int>& v) { juce::StringArray a; for (int c : v) a.add (text (c)); return a.joinIntoString ("  "); };
    auto run = [] (int from, int to) { std::vector<int> v; for (int c = from; ; c += to > from ? 1 : -1) { v.push_back (c); if (c == to) return v; } };

    std::printf ("display scale %.2f\n", juce::Desktop::getInstance().getDisplays().getPrimaryDisplay()->scale);
    const double scale = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay()->scale;
    struct Way { int from, to; };
    const Way ways[] = { { 217, 222 }, { 222, 217 }, { 420, 423 }, { -1237, -1240 }, { -1240, -1237 }, { -2, 2 }, { 2, -2 }, { 2395, 2400 }, { -2395, -2400 } };
    // the plain drag: the cap goes with the pointer, one to one
    const double perPixel = 4800.0 / ((double) k->getHeight() - Knob::kTravelTop - Knob::kTravelBottom) / scale;      // cents in a screen pixel
    auto drawn = [&] { return k->localPointToGlobal (juce::Point<float> (0, k->capY())).y * scale; };
    for (int from : { 217, -1237, 0 }) for (int dy : { -1, 1 })
    {
        set (from); grab(); const auto y0 = drawn(); bool good = true; juce::StringArray seen { text (from) };
        for (int i = 1; i <= 20; ++i) { drag (1, dy); good = good && std::abs (cents() - (from - dy * i * perPixel)) <= 0.51 && std::abs (drawn() - y0 - dy * i) < 0.1; if (i <= 5) seen.add (text (cents())); }
        const int last = cents(); letGo(); pump (400);
        check (good && cents() == last, "plain drag from " + text (from) + (dy < 0 ? " up" : " down") + ", 20 px one by one: every pixel counts the same, and it stays", seen.joinIntoString ("  ") + "  ...  " + text (last) + "  | after letting go " + text (cents()));
    }
    for (auto w : ways)
    {
        const int n = std::abs (w.to - w.from), up = w.to > w.from ? -1 : 1;
        set (w.from); hand::shift (true); grab();
        const auto v = drag (juce::roundToInt (n * scale * 4), up);
        letGo(); hand::shift (false); pump (400);
        check (v == run (w.from, w.to) && cents() == w.to, "Shift drag, a screen pixel at a time, " + text (w.from) + " to " + text (w.to), list (v) + "  | after letting go " + text (cents()));
    }

    {   // the same distance fast and slow
        int got[3]; const int many[3] = { 120, 12, 3 };
        for (int i = 0; i < 3; ++i) { set (0); grab(); drag (many[i], -120 / many[i]); got[i] = cents(); letGo(); pump (400); }
        check (got[0] == got[1] && got[1] == got[2] && got[0] == juce::roundToInt (120 * perPixel), "120 px in 120, 12 and 3 moves: the same pitch, no acceleration", text (got[0]) + "  " + text (got[1]) + "  " + text (got[2]));
    }
    for (int dir : { -1, 1 })
    {   // the whole slot, and turning round at the end
        set (dir * 2400); grab(); const int slot = juce::roundToInt (4800 / perPixel) + 20; const auto v = drag (slot / 5 + 1, dir * 5); const int end = cents(); const auto back = drag (1, -dir); letGo(); pump (400);
        auto w = v; if (dir > 0) std::reverse (w.begin(), w.end());
        check (end == -dir * 2400 && std::is_sorted (w.begin(), w.end()) && std::abs (std::abs (back.back() - end) - perPixel) < 1.01, juce::String ("from end to end, ") + (dir < 0 ? "up" : "down") + ": never stuck, never back, and the first pixel of return counts", text (v.front()) + " .. " + text (end) + " in " + juce::String ((int) v.size()) + " steps, back " + text (back.back()));
    }
    {   // the wheel, over the fader
        for (int dir : { 1, -1 })
        {
            set (217); const auto g = k->localPointToGlobal (juce::Point<float> ((float) k->getWidth() * 0.5f, k->capY())); hand::at (juce::roundToInt (g.x * scale), juce::roundToInt (g.y * scale)); pump (50);
            std::vector<int> v { cents() }; for (int i = 0; i < 5; ++i) { hand::wheel (dir); pump (150); v.push_back (cents()); }
            check (v == run (217, 217 + 5 * dir), juce::String ("the wheel ") + (dir > 0 ? "up" : "down") + ": a cent a notch", list (v));
        }
    }
    for (auto [name, from, to] : { std::tuple<const char*, int, int> { "Semitone up", 217, 317 }, { "Semitone down", 217, 117 }, { "Semitone up", -1237, -1137 }, { "Semitone down", -1237, -1337 }, { "Semitone up", 2350, 2350 } })
    {   // the two buttons, clicked
        set (from); juce::Component* b = nullptr; for (auto* c : ed->getChildren()) if (c->getTitle() == name) b = c;
        const auto g = b->localPointToGlobal (b->getLocalBounds().toFloat().getCentre()); hand::at (juce::roundToInt (g.x * scale), juce::roundToInt (g.y * scale)); pump (50); hand::button (true); pump (80); hand::button (false); pump (300);
        check (cents() == to && std::abs (p.getShift() * 100 - to) < 1e-6, juce::String (name) + " clicked at " + text (from), text (from) + "  " + text (cents()));
    }
    {   // holding still
        set (217); grab(); drag (3, -1); const int c = cents(); pump (700); const int still = cents(); letGo(); pump (500);
        check (c == still && cents() == c, "stopped with the button down, then let go: nothing moves by itself", text (c) + "  " + text (still) + "  " + text (cents()));
    }
    {   // Shift half way, with the keyboard in another window, like a DAW that keeps it
        set (217); grab(); drag (10, -1); const int a = cents();
       #if JUCE_WINDOWS
        HWND other = CreateWindowW (L"EDIT", L"", WS_OVERLAPPEDWINDOW, 0, 0, 50, 50, nullptr, nullptr, nullptr, nullptr); SetFocus (other);
       #endif
        hand::shift (true); pump (50); const int b = cents(); const auto f = drag (juce::roundToInt (12 * scale), -1);
        const bool juceKnew = ear.shift;
        hand::shift (false); pump (50); const int c = cents(); drag (juce::roundToInt (5 * scale), -1); const int d = cents(); letGo();
       #if JUCE_WINDOWS
        DestroyWindow (other);
       #endif
check (a == b && f == run (b, b + 3) && c == b + 3 && d > c && d - c <= 5 * scale * perPixel + 1, "Shift pressed and let go half way: no jump, 12 px are 3 cents, then plain again", text (a) + "  |  " + list (f) + "  |  " + text (d));
        std::printf ("       (JUCE's own mouse event said Shift was %s)\n", juceKnew ? "down: right" : "UP: wrong");
    }
    {   // small corrections one after another are not a double click; a double click still is one
        set (217); pump (900); juce::StringArray seen; bool good = true; int want = 217;
        for (int i = 0; i < 4; ++i) { const int dy = i == 2 ? 1 : -1; grab(); drag (1, dy); letGo(); want -= juce::roundToInt (dy * perPixel); good = good && std::abs (cents() - want) <= 1; seen.add (text (cents())); }
        check (good, "four corrections of a pixel, one right after another: the pitch does not go to 0", seen.joinIntoString ("  "));
        pump (900); set (217); const auto g = k->localPointToGlobal (juce::Point<float> ((float) k->getWidth() * 0.5f, k->capY())); hand::at (juce::roundToInt (g.x * scale), juce::roundToInt (g.y * scale)); pump (50);
        for (int i = 0; i < 2; ++i) { hand::button (true); pump (40); hand::button (false); pump (60); }
        check (cents() == 0, "a real double click: 0.00", text (cents()));
    }
    for (int z : { 150, 200, 100 })
    {   // the other sizes: the cap still goes with the pointer, and Shift is still cent by cent
        p.apvts.state.setProperty ("windowSize", z, nullptr); pump (400);
        const auto area = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay()->userArea;
        if (820 * z / 100 > area.getWidth() || 470 * z / 100 > area.getHeight()) { check (pill->getZoom() < z, "size " + juce::String (z) + "% does not fit on this screen: a smaller one", juce::String (pill->getZoom()) + "%"); continue; }
        const bool size = pill->getZoom() == z && holder.getWidth() == 820 * z / 100 && holder.getHeight() == 470 * z / 100;
        set (217); grab(); const auto y0 = drawn(); drag (20, -1); const auto moved20 = y0 - drawn(); const int up = cents(); letGo(); pump (500);
        set (217); hand::shift (true); grab(); const auto v = drag (juce::roundToInt (20 * scale * z / 100), -1); letGo(); hand::shift (false); pump (500);
        check (size && std::abs (moved20 - 20) < 0.2 && up > 217 && v == run (217, 222), "size " + juce::String (z) + "%: 20 px of mouse are 20 px of cap, and Shift goes cent by cent", juce::String (holder.getWidth()) + " x " + juce::String (holder.getHeight()) + ", cap " + juce::String (moved20, 2) + " px  |  " + list (v));
    }
    std::printf ("\n%d moves, %d never arrived; the window took %.1f ms on average, %.0f at most\n", moved, lost, waited / std::max (1, moved), longest);
    k->removeMouseListener (&ear);
    holder.removeChildComponent (ed.get());
    std::printf ("\n%d passed, %d failed\n", passed, fails);
    return fails;
}
