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
    // One value holds the whole pitch: the parameter "pitch", in semitones, -24 to +24.
    // The fader, CENTS, the screen and the sound all read it. Semitones and cents are only
    // two ways of writing it down: -8.98 is -8 semitones and -98 cents.
    // It moves in whole cents: 4801 values, ends included, and no others.
    double getShift() const { return std::round ((double) pitch->load() * 100.0) / 100.0; }
    double pitchRatio() const { return std::pow (2.0, getShift() / 12.0); }
    struct Parts { int semitones; double cents; };
    static Parts split (double total)
    {
        const int all = juce::roundToInt (total * 100.0);
        return { all / 100, (double) (all % 100) };      // both cut towards zero, so they share the sign
    }

private:
    PitchEngine engine;
    std::atomic<float>* pitch = nullptr;
    std::atomic<float>* mode = nullptr;
    std::atomic<float>* formant = nullptr;
    std::atomic<float>* keepVoice = nullptr;
    std::atomic<float>* mix = nullptr;
    double sr = 48000;
    int maxBlock = 512;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PitchPillProcessor)
};
