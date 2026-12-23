#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"
#include "PillScreen.h"

// Matte plastic knob for one parameter. Drag up/down, Shift = fine, wheel, double-click = default.
class Knob : public juce::Component, public juce::SettableTooltipClient
{
public:
    Knob (juce::RangedAudioParameter& p, float pixelsForFullRange, float wheelStep);
    ~Knob() override { if (held) attach.endGesture(); }      // the window was closed in the middle of a drag
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    bool keyPressed (const juce::KeyPress&) override;
    float getValue() const { return value; }

    // Two controls show the same parameter, the whole pitch:
    //   fader: a vertical console fader, -24 to +24, continuous. The cap is always drawn where
    //          the value is, on one scale, so there is nothing for it to spring back to.
    //   cents: a knob without end stops. It turns the pitch a cent at a time and points at the cents.
    enum Role { plain, fader, cents };
    void setRole (Role r) { role = r; }
    float capY() const;                              // centre of the cap, in this component
    int markAt (juce::Point<float> p) const;         // the printed octave under a point (-24..24), or kNoMark
    static constexpr int kNoMark = 99;
    std::function<void (bool wheel)> onTouch;                   // the fader was used: a chance to show how it is tuned
    void mouseMove (const juce::MouseEvent&) override;
    void mouseEnter (const juce::MouseEvent&) override { if (role == fader && onTouch) onTouch (false); }      // seen before it is touched
    void mouseExit (const juce::MouseEvent&) override;
    static void drawCap (juce::Graphics&, juce::Point<float> centre);
    // How far the hand goes for a cent: the CENTS knob, and either of them with Shift.
    // The plain drag of the fader is one to one with the slot instead, some 15 cents a pixel: for single cents, Shift
    static constexpr double kPixelsPerCent = 1.0, kFinePixelsPerCent = 4.0;
    // Is Shift (or Ctrl) down right now? Asked to the system, not to the event: see fineKey. The tests put their own hand here
    std::function<bool (const juce::MouseEvent&)> isFine = fineKey;
    static bool fineKey (const juce::MouseEvent&);
    static constexpr float kCapW = 54.0f, kCapH = 30.0f, kTravelTop = 18.0f, kTravelBottom = 18.0f;

private:
    void paintFader (juce::Graphics&);
    float yFor (double st) const;
    void choose (double wantedCents);
    // The drag is relative and always the same, whatever the speed of the hand. Each movement is added to the
    // one before, unrounded. Without Shift the cap goes with the pointer, or the finger, one to one
    double loose = 0;                                // where the drag has it, in cents, before rounding
    float lastY = 0;
    void parameterMoved (float v);
    Role role = plain;
    bool held = false, chosen = false, fine = false, onMark = false;
    int hot = kNoMark;                               // the mark under the pointer
    // Two short drags, one right after the other, are a double click for JUCE, and that would send the pitch to 0.
    // A press that moved the pitch and lasted longer than a click is a drag, and no double click has one in it
    static constexpr int kClickMs = 150;
    bool isDrag = false, wasDrag = false;            // the last press, and the one before
    int choiceCents = 0;                             // the last pitch picked in this drag, in whole cents: 217 is 2.17
    double choice() const { return choiceCents / 100.0; }
    int valueCents() const { return juce::roundToInt ((double) value * 100.0); }
    float wheelSum = 0;                              // crumbs of a notch, from wheels that send it in pieces
    float from = 0;
    void set (float v, bool gesture);
    juce::RangedAudioParameter& param;
    juce::ParameterAttachment attach;
    float value = 0, dragStart = 0, pixels, wheel;
    int dragY = 0;
    juce::Image grain;
};

// Push button beside the semitones: one up or one down, the cents stay. Held down, it repeats
class StepButton : public juce::Button
{
public:
    explicit StepButton (int direction);
    void paintButton (juce::Graphics&, bool over, bool down) override;
    void setAtLimit (bool b) { if (atLimit != b) { atLimit = b; repaint(); } }
    const int dir;
private:
    bool atLimit = false;
};

// The size of the window, printed on the plate: opens a menu
class SizeKey : public juce::Button
{
public:
    SizeKey();
    void setPercent (int p) { if (percent != p) { percent = p; repaint(); } }
    void paintButton (juce::Graphics&, bool over, bool down) override;
private:
    int percent = 100;
};

// Slide switch with two or three positions. Each position sends one parameter value.
class SlideSwitch : public juce::Component, public juce::SettableTooltipClient
{
public:
    struct Pos { juce::String label; float value; };
    SlideSwitch (juce::RangedAudioParameter& p, std::vector<Pos> positions);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    bool keyPressed (const juce::KeyPress&) override;
private:
    void choose (int i);
    std::vector<Pos> positions;
    int current = 0;
    juce::ParameterAttachment attach;
};

// An invisible field over a printed value. Drag to change it, double-click to type.
class ValueField : public juce::Component, public juce::SettableTooltipClient
{
public:
    ValueField (const juce::String& title, const juce::String& tip);
    std::function<double()> get;
    std::function<void (double)> set;
    double perPixel = 0.01;          // drag: how much one pixel adds...
    bool multiply = false;           // ...or multiplies by (frequencies, ratio)
    int decimals = 1;
    void paint (juce::Graphics&) override;
    void resized() override { if (editor != nullptr) editor->setBounds (getLocalBounds()); }
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override { type(); }
    bool keyPressed (const juce::KeyPress&) override;
private:
    void type();
    void finish (bool keep);
    std::unique_ptr<juce::TextEditor> editor;
    double start = 0;
    int dragY = 0;
};

// Click to pick a musical interval
class IntervalField : public juce::Component, public juce::SettableTooltipClient
{
public:
    IntervalField();
    std::function<int()> get;
    std::function<void (int)> set;
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override { open(); }
    bool keyPressed (const juce::KeyPress&) override;
private:
    void open();
};

class PitchPillEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit PitchPillEditor (PitchPillProcessor&);
    void paint (juce::Graphics&) override;
    void resized() override;
    // The host's scale (the screen at 150 %, say) and the size picked here go one on top of the other
    void setScaleFactor (float hostScale) override { fromHost = hostScale; AudioProcessorEditor::setScaleFactor (fromHost * (float) zoom / 100.0f); }
    int getZoom() const { return zoom; }
    void pickZoom (int percent);                     // for this project, and for the next PITCH PILL that is opened

private:
    static constexpr int kZooms[] = { 100, 150, 200 };
    float fromHost = 1.0f;
    int zoom = 100, zoomAsked = 0;
    int zoomWanted() const;
    bool fits (int percent) const;
    void followZoom();
    void showSizes();
    SizeKey sizeKey;
    void timerCallback() override;
    void buildPlate();
    void paintBackground (juce::Graphics&);
    juce::Image background;
    float backgroundScale = 0;
    int backgroundMode = -1;
    bool ledLit = false;
    double param (const char* id) const { return proc.apvts.getRawParameterValue (id)->load(); }
    void setParam (const char* id, double v);
    void setRatio (double r) { setParam ("pitch", 12.0 * std::log2 (juce::jlimit (0.25, 4.0, r))); }
    double source() const { return (double) proc.apvts.state.getProperty ("sourceFreq", 440.0); }
    PitchPillProcessor& proc;
    PillScreen screen;
    Knob semis, cents, formant, mix;
    StepButton semiDown { -1 }, semiUp { 1 };
    void stepSemitone (int dir);
    SlideSwitch modeSwitch, keepSwitch;
    IntervalField interval;
    ValueField sourceField, destField, ratioField, semisField, centsField, formantField, mixField;
    juce::Rectangle<int> screenArea, semisLabel, centsLabel, formantLabel, mixLabel, modeLabel, keepLabel;
    juce::Rectangle<int> semisValue, centsValue, formantValue, mixValue, noteStrip;
    int shownMode = 0;
    juce::Image plateImg;
    juce::String semisText, centsText, formantText, mixText;
    juce::TooltipWindow tips { this, 600 };
};
