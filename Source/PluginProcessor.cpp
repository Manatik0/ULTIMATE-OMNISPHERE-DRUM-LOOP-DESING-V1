#include "PluginProcessor.h"
#include "PluginEditor.h"

OchoProcessor::OchoProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true))
{
}

void OchoProcessor::prepareToPlay (double, int) {}
void OchoProcessor::releaseResources() {}

bool OchoProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void OchoProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    // Las notas que entran no deben llegarle a Omnisphere.
    buffer.clear();
    midi.clear();
}

juce::AudioProcessorEditor* OchoProcessor::createEditor()
{
    return new OchoEditor (*this);
}

void OchoProcessor::getStateInformation (juce::MemoryBlock&) {}
void OchoProcessor::setStateInformation (const void*, int) {}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new OchoProcessor();
}
