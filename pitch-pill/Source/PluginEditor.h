#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"
#include "PillScreen.h"

// Matte plastic knob for one parameter. Drag up/down, Shift = fine, wheel, double-click = default.
class Knob : public juce::Component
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

private:
    void set (float v, bool gesture);
    juce::RangedAudioParameter& param;
    juce::ParameterAttachment attach;
    float value = 0, dragStart = 0, pixels, wheel;
    int dragY = 0;
    juce::Image grain;
};

// Two-position slide switch: FAST / HQ
class ModeSwitch : public juce::Component
{
public:
    explicit ModeSwitch (juce::RangedAudioParameter& p);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    bool keyPressed (const juce::KeyPress&) override;
private:
    juce::ParameterAttachment attach;
    bool hq = false;
};

// Reference frequency shown on the screen: drag up/down to change, double-click = 440
class SourceBox : public juce::Component
{
public:
    explicit SourceBox (juce::ValueTree& state);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    double get() const;
private:
    void set (double hz);
    juce::ValueTree& tree;
    double start = 440;
    int dragY = 0;
};

class PitchPillEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit PitchPillEditor (PitchPillProcessor&);
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void buildPlate();
    PitchPillProcessor& proc;
    PillScreen screen;
    Knob semis, cents;
    ModeSwitch modeSwitch;
    SourceBox source;
    juce::Rectangle<int> screenArea, semisLabel, centsLabel, modeLabel, srcLabel;
    juce::Image plateImg;
    juce::String semisText, centsText;
};
