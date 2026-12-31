#include "Puente.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new PuenteProcessor();
}
