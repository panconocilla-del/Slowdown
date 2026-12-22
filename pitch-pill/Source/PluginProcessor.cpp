#include "PluginProcessor.h"
#include "PluginEditor.h"

static juce::AudioProcessorValueTreeState::ParameterLayout makeLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    l.add (std::make_unique<juce::AudioParameterInt> (juce::ParameterID { "semitones", 1 }, "Semitones", -24, 24, 0,
        juce::AudioParameterIntAttributes().withLabel ("st")));
    l.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "cents", 1 }, "Cents",
        juce::NormalisableRange<float> (-100.0f, 100.0f, 0.1f), 0.0f, juce::AudioParameterFloatAttributes().withLabel ("c")));
    l.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "mode", 1 }, "Mode",
        juce::StringArray { "Fast", "HQ", "Live", "Drum" }, 0));
    l.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "formant", 1 }, "Formant",
        juce::NormalisableRange<float> (-12.0f, 12.0f, 0.1f), 0.0f, juce::AudioParameterFloatAttributes().withLabel ("st")));
    l.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "keepvoice", 1 }, "Keep Voice", false));
    l.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "mix", 1 }, "Mix",
        juce::NormalisableRange<float> (0.0f, 100.0f, 1.0f), 100.0f, juce::AudioParameterFloatAttributes().withLabel ("%")));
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
    formant = apvts.getRawParameterValue ("formant");
    keepVoice = apvts.getRawParameterValue ("keepvoice");
    mix = apvts.getRawParameterValue ("mix");
    if (! apvts.state.hasProperty ("sourceFreq")) apvts.state.setProperty ("sourceFreq", 440.0, nullptr);
}

double PitchPillProcessor::getShift() const
{
    const double h = held.load();
    if (h < kFree) return h;
    return juce::jlimit (-24.0, 24.0, (double) semis->load() + (double) cents->load() / 100.0);
}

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
    engine.setShift (getShift());
    engine.setFormant (formant->load(), keepVoice->load() > 0.5f);
    engine.setMix (mix->load() / 100.0f);
    engine.prepare (sr, getTotalNumOutputChannels(), maxBlock, juce::roundToInt (mode->load()));
    setLatencySamples (engine.latency());
}

void PitchPillProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals nd;
    const int n = buffer.getNumSamples();
    for (int c = getTotalNumInputChannels(); c < getTotalNumOutputChannels(); ++c) buffer.clear (c, 0, n);

    engine.setShift (getShift());
    engine.setFormant (formant->load(), keepVoice->load() > 0.5f);
    if (engine.setMode (juce::roundToInt (mode->load())))   // another mode (or formants in LIVE), another latency: tell the host
        setLatencySamples (engine.latency());
    engine.setMix (mix->load() / 100.0f);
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
