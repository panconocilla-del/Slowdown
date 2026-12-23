// The fader in a real window, moved with the system's own mouse: whole screen pixels, real buttons, real Shift.
// Windows: SetCursorPos and SendInput. Linux: xdotool (xvfb-run mouse_test). Do not touch the mouse meanwhile.
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <cstdio>
#if JUCE_WINDOWS
 #define NOMINMAX
 #include <windows.h>
#endif

static int fails = 0, passed = 0;
static void pump (int ms) { juce::MessageManager::getInstance()->runDispatchLoopUntil (ms); }
static void check (bool ok, const juce::String& what, const juce::String& got) { ok ? ++passed : ++fails; std::printf ("%s %s\n       %s\n", ok ? "ok  " : "FAIL", what.toRawUTF8(), got.toRawUTF8()); std::fflush (stdout); }

namespace hand
{
   #if JUCE_WINDOWS
    static void at (int x, int y) { SetCursorPos (x, y); }
    static void by (int dy) { POINT p; GetCursorPos (&p); SetCursorPos (p.x, p.y + dy); }
    static void send (INPUT i) { SendInput (1, &i, sizeof (INPUT)); }
    static void button (bool down) { INPUT i {}; i.type = INPUT_MOUSE; i.mi.dwFlags = down ? MOUSEEVENTF_LEFTDOWN : MOUSEEVENTF_LEFTUP; send (i); }
    static void shift (bool down) { INPUT i {}; i.type = INPUT_KEYBOARD; i.ki.wVk = VK_SHIFT; i.ki.dwFlags = down ? 0 : KEYEVENTF_KEYUP; send (i); }
   #else
    static void run (const juce::String& s) { if (std::system (("xdotool " + s).toRawUTF8()) != 0) { std::printf ("xdotool is missing\n"); std::exit (2); } }
    static void at (int x, int y) { run ("mousemove " + juce::String (x) + " " + juce::String (y)); }
    static void by (int dy) { run ("mousemove_relative -- 0 " + juce::String (dy)); }
    static void button (bool down) { run (down ? "mousedown 1" : "mouseup 1"); }
    static void shift (bool down) { run (down ? "keydown shift" : "keyup shift"); }
   #endif
}

int main (int argc, char** argv)      // mouse_test 1.5: as on a screen at 150 %
{
    juce::ScopedJuceInitialiser_GUI init;
    if (argc > 1) juce::Desktop::getInstance().setGlobalScaleFactor (juce::String (argv[1]).getFloatValue());
    PitchPillProcessor p;
    std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
    ed->setTopLeftPosition (60, 60);
    ed->addToDesktop (0);
    ed->setVisible (true);
    ed->toFront (true);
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
    for (bool fine : { false, true })
        for (auto w : ways)
        {
            const int n = std::abs (w.to - w.from), up = w.to > w.from ? -1 : 1;
            set (w.from); if (fine) hand::shift (true); grab();
            const auto v = drag (juce::roundToInt (n * scale * (fine ? 4 : 1)), up);
            letGo(); if (fine) hand::shift (false); pump (200);
            check (v == run (w.from, w.to) && cents() == w.to, juce::String (fine ? "Shift" : "plain") + " drag, a screen pixel at a time, " + text (w.from) + " to " + text (w.to), list (v) + "  | after letting go " + text (cents()));
        }

    {   // the same distance fast and slow
        int got[3]; const int many[3] = { 120, 12, 3 };
        for (int i = 0; i < 3; ++i) { set (0); grab(); drag (many[i], -120 / many[i]); got[i] = cents(); letGo(); }
        check (got[0] == got[1] && got[1] == got[2] && got[0] == juce::roundToInt (120 / scale), "120 px in 120, 12 and 3 moves: the same pitch, no acceleration", text (got[0]) + "  " + text (got[1]) + "  " + text (got[2]));
    }
    {   // up to the edge of the screen and beyond: the drag goes on (at the edge the system eats a few pixels of a move)
        set (0); grab(); const auto v = drag (300, -8); letGo(); pump (300); const int whole = juce::roundToInt (2400 / scale);
        check (std::is_sorted (v.begin(), v.end()) && v.back() <= whole * 101 / 100 && v.back() > whole * 95 / 100 && cents() == v.back(), "2400 px up, past the edge of the screen: it goes on, never back, and stays when let go", text (v.back()) + "  " + text (cents()));
    }
    {   // turning round
        set (500); grab(); const auto a = drag (8, -1); const auto b = drag (8, 1); letGo();
        check (a.back() - 500 == juce::roundToInt (8 / scale) && b.back() == 500 && (scale > 1 || b[1] == a.back() - 1), "turning round: the first pixel back already counts", list (a) + "  |  " + list (b));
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
        check (a == b && f == run (b, b + 3) && c == b + 3 && std::abs (d - c - 5) <= 1, "Shift pressed and let go half way: no jump, 12 px are 3 cents, then plain again", text (a) + "  |  " + list (f) + "  |  " + text (d));
        std::printf ("       (JUCE's own mouse event said Shift was %s)\n", juceKnew ? "down: right" : "UP: wrong");
    }
    {   // small corrections one after another are not a double click; a double click still is one
        set (217); pump (900); juce::StringArray seen; bool good = true; int want = 217;
        for (int i = 0; i < 4; ++i) { const int dy = i == 2 ? 1 : -1; grab(); drag (1, dy); letGo(); want -= dy; good = good && (scale > 1 || cents() == want) && std::abs (cents() - 217) < 5; seen.add (text (cents())); }
        check (good, "four corrections of a pixel, one right after another: the pitch does not go to 0", seen.joinIntoString ("  "));
        pump (900); set (217); const auto g = k->localPointToGlobal (juce::Point<float> ((float) k->getWidth() * 0.5f, k->capY())); hand::at (juce::roundToInt (g.x * scale), juce::roundToInt (g.y * scale)); pump (50);
        for (int i = 0; i < 2; ++i) { hand::button (true); pump (40); hand::button (false); pump (60); }
        check (cents() == 0, "a real double click: 0.00", text (cents()));
    }
    std::printf ("\n%d moves, %d never arrived; the window took %.1f ms on average, %.0f at most\n", moved, lost, waited / std::max (1, moved), longest);
    k->removeMouseListener (&ear);
    std::printf ("\n%d passed, %d failed\n", passed, fails);
    return fails;
}
