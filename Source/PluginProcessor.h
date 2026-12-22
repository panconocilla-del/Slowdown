#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <atomic>
#include "Varispeed.h"

class ReelXSpeedProcessor : public juce::AudioProcessor
{
public:
    ReelXSpeedProcessor();

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "REEL-X Speed"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::AudioProcessorValueTreeState apvts;
    std::atomic<float> lagSeconds { 0.0f };

    static constexpr float kMin = 0.5f, kMax = 1.5f;

private:
    Varispeed engine;
    std::atomic<float>* speedParam = nullptr;
    std::atomic<float>* syncParam = nullptr;
    bool wasPlaying = false;
    juce::int64 expectedHostPos = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ReelXSpeedProcessor)
};
