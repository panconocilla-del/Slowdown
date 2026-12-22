#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"
#include "TurtleScene.h"
#include "BinaryData.h"

// The one knob: drag up/down, Shift for fine, wheel, double-click = 1.00x, arrow keys
class SpeedKnob : public juce::Component
{
public:
    SpeedKnob (juce::RangedAudioParameter& p);
    ~SpeedKnob() override { if (held) attach.endGesture(); }     // the window was closed in the middle of a drag
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    bool keyPressed (const juce::KeyPress&) override;
    float getValue() const { return value; }

private:
    void set (float v, bool gesture);
    juce::RangedAudioParameter& param;
    juce::ParameterAttachment attach;
    float value = 1.0f, dragStartValue = 1.0f;
    float dragStartY = 0;
    bool held = false, fine = false;
};

// The amber number: double-click (or Enter) to type a speed, or semitones ("-3 st")
class SpeedValue : public juce::Component, public juce::SettableTooltipClient
{
public:
    SpeedValue();
    std::function<float()> get;
    std::function<void (float)> set;
    void mouseDoubleClick (const juce::MouseEvent&) override { type(); }
    bool keyPressed (const juce::KeyPress&) override;
    void focusGained (FocusChangeType) override { repaint(); }
    void focusLost (FocusChangeType) override { repaint(); }
    void paint (juce::Graphics&) override;
    static bool read (const juce::String& typed, float& speed);
    void type();
    std::unique_ptr<juce::TextEditor> box;
};

// A soft key printed on the LCD: shows a text, opens a menu
class LcdKey : public juce::Component, public juce::SettableTooltipClient
{
public:
    LcdKey();
    std::function<void()> onClick;
    void setText (const juce::String& t) { if (t != text) { text = t; repaint(); } }
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override { if (onClick) onClick(); }
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
    void focusGained (FocusChangeType) override { repaint(); }
    void focusLost (FocusChangeType) override { repaint(); }
    bool keyPressed (const juce::KeyPress&) override;
private:
    juce::String text;
};

class ReelXSpeedEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit ReelXSpeedEditor (ReelXSpeedProcessor&);
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void setParam (const char* id, float value);
    void showPresets();
    void showSync();
    ReelXSpeedProcessor& proc;
    TurtleScene scene;
    SpeedKnob knob;
    SpeedValue number;
    LcdKey presetKey, syncKey;
    juce::TooltipWindow tips { this, 600 };
    juce::Rectangle<int> screenArea, valueArea, knobArea;
    juce::String shown;
    juce::Image glowImg;    // blurred readout, rebuilt only when the number changes
    juce::String glowFor;
    juce::Image background;
    float backgroundScale = 0;
    bool ledLit = false;
};
