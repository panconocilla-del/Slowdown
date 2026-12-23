#pragma once
// The system's own mouse and keyboard, for the tests
#include <cstdio>
#include <cstdlib>
#if JUCE_WINDOWS
 #define NOMINMAX
 #include <windows.h>
#endif

namespace hand
{
   #if JUCE_WINDOWS
    [[maybe_unused]] static void at (int x, int y) { SetCursorPos (x, y); }
    [[maybe_unused]] static void by (int dy) { POINT p; GetCursorPos (&p); SetCursorPos (p.x, p.y + dy); }
    [[maybe_unused]] static void send (INPUT i) { SendInput (1, &i, sizeof (INPUT)); }
    [[maybe_unused]] static void button (bool down) { INPUT i {}; i.type = INPUT_MOUSE; i.mi.dwFlags = down ? MOUSEEVENTF_LEFTDOWN : MOUSEEVENTF_LEFTUP; send (i); }
    [[maybe_unused]] static void key (WORD vk) { INPUT i {}; i.type = INPUT_KEYBOARD; i.ki.wVk = vk; send (i); i.ki.dwFlags = KEYEVENTF_KEYUP; send (i); }
    [[maybe_unused]] static void down() { key (VK_DOWN); }
    [[maybe_unused]] static void enter() { key (VK_RETURN); }
    [[maybe_unused]] static void wheel (int n) { INPUT i {}; i.type = INPUT_MOUSE; i.mi.dwFlags = MOUSEEVENTF_WHEEL; i.mi.mouseData = (DWORD) (n * WHEEL_DELTA); send (i); }
    [[maybe_unused]] static void shift (bool down) { INPUT i {}; i.type = INPUT_KEYBOARD; i.ki.wVk = VK_SHIFT; i.ki.dwFlags = down ? 0 : KEYEVENTF_KEYUP; send (i); }
   #else
    [[maybe_unused]] static void run (const juce::String& s) { if (std::system (("xdotool " + s).toRawUTF8()) != 0) { std::printf ("xdotool is missing\n"); std::exit (2); } }
    [[maybe_unused]] static void at (int x, int y) { run ("mousemove " + juce::String (x) + " " + juce::String (y)); }
    [[maybe_unused]] static void by (int dy) { run ("mousemove_relative -- 0 " + juce::String (dy)); }
    [[maybe_unused]] static void button (bool down) { run (down ? "mousedown 1" : "mouseup 1"); }
    [[maybe_unused]] static void down() { run ("key Down"); }
    [[maybe_unused]] static void enter() { run ("key Return"); }
    [[maybe_unused]] static void wheel (int n) { run (n > 0 ? "click 4" : "click 5"); }
    [[maybe_unused]] static void shift (bool down) { run (down ? "keydown shift" : "keyup shift"); }
   #endif
}
