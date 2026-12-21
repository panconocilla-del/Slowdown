#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"
#include "TurtleScene.h"

// The one knob: drag up/down, Shift for fine, wheel, double-click = 1.00x, arrow keys
class SpeedKnob : public juce::Component
{
public:
    SpeedKnob (juce::RangedAudioParameter& p);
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
    juce::Image grime;   // dust and scratches on the knob, generated once
    int dragStartY = 0;
};

class ReelXSpeedEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit ReelXSpeedEditor (ReelXSpeedProcessor&);
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    ReelXSpeedProcessor& proc;
    TurtleScene scene;
    SpeedKnob knob;
    void buildPlate();
    juce::Rectangle<int> screenArea, valueArea, knobArea;
    juce::String shown;
    juce::Image plateImg;   // aged plastic, generated once
};
