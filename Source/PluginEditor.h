#pragma once

#include "PluginProcessor.h"

class OchoEditor final : public juce::AudioProcessorEditor
{
public:
    explicit OchoEditor (OchoProcessor& processorToUse);

    void paint (juce::Graphics& g) override;

private:
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (OchoEditor)
};
