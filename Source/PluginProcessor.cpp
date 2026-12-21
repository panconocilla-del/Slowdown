#include "PluginProcessor.h"
#include "PluginEditor.h"

static juce::AudioProcessorValueTreeState::ParameterLayout makeLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "speed", 1 }, "Speed",
        juce::NormalisableRange<float> (ReelXSpeedProcessor::kMin, ReelXSpeedProcessor::kMax, 0.0f),
        1.0f,
        juce::AudioParameterFloatAttributes()
            .withLabel ("x")
            .withStringFromValueFunction ([] (float v, int) { return juce::String (v, 3) + "x"; })
            .withValueFromStringFunction ([] (const juce::String& s) { return s.retainCharacters ("0123456789.").getFloatValue(); })));
    return layout;
}

ReelXSpeedProcessor::ReelXSpeedProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "REELX", makeLayout())
{
    speedParam = apvts.getRawParameterValue ("speed");
}

bool ReelXSpeedProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    return layouts.getMainInputChannelSet() == out;
}

void ReelXSpeedProcessor::prepareToPlay (double sampleRate, int)
{
    engine.setSpeed (speedParam->load());
    engine.prepare (sampleRate, getTotalNumOutputChannels());
    setLatencySamples (Varispeed::kLatency);
    wasPlaying = false;
    expectedHostPos = -1;
}

void ReelXSpeedProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    for (int c = getTotalNumInputChannels(); c < getTotalNumOutputChannels(); ++c)
        buffer.clear (c, 0, n);

    // Restart in sync whenever Ableton starts playing or jumps (loop, click on the timeline)
    bool playing = false;
    juce::int64 hostPos = -1;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            playing = pos->getIsPlaying();
            if (auto ts = pos->getTimeInSamples()) hostPos = *ts;
        }

    if (playing && (! wasPlaying || (hostPos >= 0 && expectedHostPos >= 0 && std::abs (hostPos - expectedHostPos) > 2)))
        engine.resync();

    wasPlaying = playing;
    expectedHostPos = (playing && hostPos >= 0) ? hostPos + n : -1;

    engine.setSpeed (speedParam->load());
    engine.process (buffer.getArrayOfWritePointers(), buffer.getNumChannels(), n);
    lagSeconds.store ((float) engine.lagSeconds());
}

juce::AudioProcessorEditor* ReelXSpeedProcessor::createEditor()
{
    return new ReelXSpeedEditor (*this);
}

void ReelXSpeedProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, dest);
}

void ReelXSpeedProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ReelXSpeedProcessor();
}
