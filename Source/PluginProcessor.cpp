#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "TempoGrid.h"

static juce::AudioProcessorValueTreeState::ParameterLayout makeLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "speed", 1 }, "Speed",
        // 1x sits in the middle: half a turn down to an octave below, half a turn up to an octave above.
        // From 1x down it is the same scale as in version 0.x, so older automation still means the same there
        juce::NormalisableRange<float> (ReelXSpeedProcessor::kMin, ReelXSpeedProcessor::kMax,
            [] (float, float, float n) { return n <= 0.5f ? 0.5f + n : 2.0f * n; },
            [] (float, float, float v) { return v <= 1.0f ? v - 0.5f : 0.5f * v; },
            [] (float a, float b, float v) { return juce::jlimit (a, b, v); }),
        1.0f,
        juce::AudioParameterFloatAttributes()
            .withLabel ("x")
            .withStringFromValueFunction ([] (float v, int) { return juce::String (v, 3) + "x"; })
            .withValueFromStringFunction ([] (const juce::String& s) { return s.retainCharacters ("0123456789.").getFloatValue(); })));
    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { "sync", 1 }, "Sync",
        juce::StringArray { "Off", "1/4", "1/2", "1 Bar", "2 Bars", "4 Bars" }, 0));
    return layout;
}

ReelXSpeedProcessor::ReelXSpeedProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "REELX", makeLayout())
{
    speedParam = apvts.getRawParameterValue ("speed");
    syncParam = apvts.getRawParameterValue ("sync");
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
    setLatencySamples (engine.latency());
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
    int gridAt = -1;   // sample of this block where a beat to snap back onto arrives
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            playing = pos->getIsPlaying();
            if (auto ts = pos->getTimeInSamples()) hostPos = *ts;

            const int sync = (int) syncParam->load();
            const auto ppq = pos->getPpqPosition();
            const auto bpm = pos->getBpm();
            if (playing && sync > 0 && ppq && bpm)
            {
                const auto sig = pos->getTimeSignature().orFallback (juce::AudioPlayHead::TimeSignature { 4, 4 });
                const double bar = 4.0 * sig.numerator / juce::jmax (1, sig.denominator);
                const double grids[] = { 0.0, 1.0, 2.0, bar, 2.0 * bar, 4.0 * bar };
                // one bar follows the host's bar lines; longer grids count from the start of the song
                const double origin = sync == 3 ? pos->getPpqPositionOfLastBarStart().orFallback (0.0) : 0.0;
                gridAt = TempoGrid::nextLine (*ppq, *bpm, getSampleRate(), grids[sync], origin, n);
            }
        }

    // what arrives now is heard latency() samples later: that is when the tape has to jump
    if (playing && (! wasPlaying || (hostPos >= 0 && expectedHostPos >= 0 && std::abs (hostPos - expectedHostPos) > 2)))
        engine.resyncWhenHeard();
    else if (gridAt >= 0)
        engine.resyncWhenHeard (gridAt);
    else if (wasPlaying && ! playing)
        engine.resync();          // the song stopped: the tape stops with it

    wasPlaying = playing;
    expectedHostPos = (playing && hostPos >= 0) ? hostPos + n : -1;

    engine.setSpeed (speedParam->load());
    float* ptrs[2] = {};
    const int nch = juce::jmin (2, buffer.getNumChannels());
    for (int c = 0; c < nch; ++c) ptrs[c] = buffer.getWritePointer (c);
    engine.process (ptrs, nch, n);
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
