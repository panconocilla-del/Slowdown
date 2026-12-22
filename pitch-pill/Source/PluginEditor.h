#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"
#include "PillScreen.h"

// Matte plastic knob for one parameter. Drag up/down, Shift = fine, wheel, double-click = default.
class Knob : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
{
public:
    Knob (juce::RangedAudioParameter& p, float pixelsForFullRange, float wheelStep);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    bool keyPressed (const juce::KeyPress&) override;
    float getValue() const { return value; }

    // Drawn as a vertical console fader over both parameters. While it is held, the cap stays
    // under the pointer, always. Quick moves cover the whole range. A slow start, a short
    // stop or Shift zooms the scale in: one cent a pixel until it is let go.
    struct Fine
    {
        std::function<double()> get;                 // semitones, with cents
        std::function<void (double)> set;
        std::function<void (bool)> gesture;          // true = begins
    };
    void setFine (Fine f) { fine = std::move (f); }
    bool zoomed() const { return zoom; }
    float capY() const;                              // centre of the cap, in this component
    void settle();                                   // finish a glide at once
    static void drawCap (juce::Graphics&, juce::Point<float> centre);
    static constexpr float kCapW = 54.0f, kCapH = 30.0f, kTravelTop = 18.0f, kTravelBottom = 18.0f;

private:
    void paintFader (juce::Graphics&);
    Fine fine;
    void timerCallback() override;
    void glideTo (double st);
    float yFor (double st) const;
    double stFor (float y) const;
    double zoomedValue() const;
    double goal = 0, rest = 0, shown = 0, lastMs = 0;
    float grab = 0;                                  // where on the cap it was taken
    float lastY = 0;
    void enterZoom();
    bool stoodStill (double ms);
    bool held = false, open = false, zoom = false, decided = false;
    double anchorSt = 0, firstMove = 0, windowMs = 0, flickMs = 0;
    float anchorY = 0, place = 0, pressY = 0, windowY = 0, flickY = 0, relax = 0;
    void set (float v, bool gesture);
    juce::RangedAudioParameter& param;
    juce::ParameterAttachment attach;
    float value = 0, dragStart = 0, pixels, wheel;
    int dragY = 0;
    juce::Image grain;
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
    ~PitchPillEditor() override { semis.settle(); }
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void buildPlate();
    void paintBackground (juce::Graphics&);
    juce::Image background;
    float backgroundScale = 0;
    int backgroundMode = -1;
    bool ledLit = false;
    double param (const char* id) const { return proc.apvts.getRawParameterValue (id)->load(); }
    void setParam (const char* id, double v);
    void setTotalShift (double semitones, bool nearest = true, bool gesture = true);   // splits it into semitones and cents
    void setRatio (double r) { setTotalShift (12.0 * std::log2 (juce::jlimit (0.25, 4.0, r))); }
    double source() const { return (double) proc.apvts.state.getProperty ("sourceFreq", 440.0); }
    PitchPillProcessor& proc;
    PillScreen screen;
    Knob semis, cents, formant, mix;
    SlideSwitch modeSwitch, keepSwitch;
    IntervalField interval;
    ValueField sourceField, destField, ratioField, semisField, centsField, formantField, mixField;
    juce::Rectangle<int> screenArea, semisLabel, centsLabel, formantLabel, mixLabel, modeLabel, keepLabel;
    juce::Rectangle<int> semisValue, centsValue, formantValue, mixValue, noteStrip;
    int shownMode = 0;
    double shownShift = 0;
    juce::Image plateImg;
    juce::String semisText, centsText, formantText, mixText;
    juce::TooltipWindow tips { this, 600 };
};
