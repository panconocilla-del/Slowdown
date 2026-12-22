#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <atomic>
#include "PitchEngine.h"

class PitchPillProcessor : public juce::AudioProcessor
{
public:
    PitchPillProcessor();
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "PITCH PILL"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.15; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::AudioProcessorValueTreeState apvts;
    double getShift() const;   // semitones incl. cents

private:
    PitchEngine engine;
    std::atomic<float>* semis = nullptr;
    std::atomic<float>* cents = nullptr;
    std::atomic<float>* mode = nullptr;
    std::atomic<float>* formant = nullptr;
    std::atomic<float>* keepVoice = nullptr;
    std::atomic<float>* mix = nullptr;
    double sr = 48000;
    int maxBlock = 512;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PitchPillProcessor)
};
