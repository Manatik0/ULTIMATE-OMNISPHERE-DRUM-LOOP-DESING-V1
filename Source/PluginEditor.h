#pragma once

#include "PluginProcessor.h"

#include <memory>

class Interfaz;

// La interfaz se dibuja siempre a 1312 x 606 y se escala al tamaño de la ventana.
class OchoEditor final : public juce::AudioProcessorEditor
{
public:
    explicit OchoEditor (OchoProcessor& procesador);
    ~OchoEditor() override;

    void paint (juce::Graphics& g) override;
    void resized() override;
    void parentHierarchyChanged() override;

private:
    std::unique_ptr<Interfaz> interfaz;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (OchoEditor)
};
