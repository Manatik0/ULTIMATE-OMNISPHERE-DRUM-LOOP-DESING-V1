// Las pistas que se graban una por una no suman igual que "Todo junto": en cada vuelta FL atrasa cada
// golpe de 0 a 8 ms distinto, y los efectos del bus no reaccionan igual a una pista sola que a todas.
// Esto pone cada golpe donde cayó en Todo junto y les reparte lo que les falte, a cada quien según lo
// que suena en ese momento y en ese tono. Sumadas dan exactamente Todo junto.
#pragma once

#include <juce_audio_basics/juce_audio_basics.h>

#include <vector>

namespace reparto
{
struct Suelta
{
    juce::AudioBuffer<float>* sonido = nullptr;     // del mismo largo que "juntas"
    std::vector<double> golpes;                     // dónde va cada uno en la vuelta, de 0 a 1
};

// Tarda unas centésimas de segundo: no se llama desde el hilo de audio.
void repartir (const juce::AudioBuffer<float>& juntas, const std::vector<Suelta>& sueltas, double hz);
}
