#include "PluginEditor.h"

OchoEditor::OchoEditor (OchoProcessor& processorToUse)
    : AudioProcessorEditor (processorToUse)
{
    setSize (480, 240);
}

void OchoEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colours::black);
    g.setColour (juce::Colours::white);
    g.setFont (32.0f);
    g.drawText (JucePlugin_Name, getLocalBounds(), juce::Justification::centred);
}
