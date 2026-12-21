#include "PluginProcessor.h"
#include "PluginEditor.h"

static juce::AudioProcessorValueTreeState::ParameterLayout makeLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    l.add (std::make_unique<juce::AudioParameterInt> (juce::ParameterID { "semitones", 1 }, "Semitones", -24, 24, 0,
        juce::AudioParameterIntAttributes().withLabel ("st")));
    l.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "cents", 1 }, "Cents",
        juce::NormalisableRange<float> (-100.0f, 100.0f, 1.0f), 0.0f, juce::AudioParameterFloatAttributes().withLabel ("c")));
    l.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "mode", 1 }, "Mode",
        juce::StringArray { "Fast", "HQ" }, 0));
    return l;
}

PitchPillProcessor::PitchPillProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PITCHPILL", makeLayout())
{
    semis = apvts.getRawParameterValue ("semitones");
    cents = apvts.getRawParameterValue ("cents");
    mode = apvts.getRawParameterValue ("mode");
    if (! apvts.state.hasProperty ("sourceFreq")) apvts.state.setProperty ("sourceFreq", 440.0, nullptr);
}

double PitchPillProcessor::getShift() const { return (double) semis->load() + (double) cents->load() / 100.0; }

bool PitchPillProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo()) return false;
    return layouts.getMainInputChannelSet() == out;
}

void PitchPillProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sr = sampleRate;
    maxBlock = std::max (64, samplesPerBlock);
    engineHQ = mode->load() > 0.5f;
    engine.prepare (sr, getTotalNumOutputChannels(), maxBlock, engineHQ);
    engine.setShift (getShift());
    setLatencySamples (engine.latency());
}

void PitchPillProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals nd;
    const int n = buffer.getNumSamples();
    for (int c = getTotalNumInputChannels(); c < getTotalNumOutputChannels(); ++c) buffer.clear (c, 0, n);

    const bool hq = mode->load() > 0.5f;
    if (hq != engineHQ)   // switching mode changes the latency: rebuild and tell the host
    {
        engineHQ = hq;
        engine.prepare (sr, getTotalNumOutputChannels(), maxBlock, engineHQ);
        setLatencySamples (engine.latency());
    }
    engine.setShift (getShift());
    engine.process (buffer.getArrayOfWritePointers(), buffer.getNumChannels(), n);
}

juce::AudioProcessorEditor* PitchPillProcessor::createEditor() { return new PitchPillEditor (*this); }

void PitchPillProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    if (auto xml = apvts.copyState().createXml()) copyXmlToBinary (*xml, dest);
}

void PitchPillProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new PitchPillProcessor(); }
