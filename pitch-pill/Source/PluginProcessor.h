#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <atomic>
#include <cmath>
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
    double getTailLengthSeconds() const override { return 0.2; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::AudioProcessorValueTreeState apvts;
    // The only two values the pitch is made of. Neither is ever worked out from the other.
    int transposeSemitones() const { return juce::roundToInt (semis->load()); }     // the fader
    double fineCents() const { return (double) cents->load(); }                     // the CENTS knob
    double getShift() const { return transposeSemitones() + fineCents() / 100.0; }
    double pitchRatio() const { return std::pow (2.0, transposeSemitones() / 12.0 + fineCents() / 1200.0); }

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
