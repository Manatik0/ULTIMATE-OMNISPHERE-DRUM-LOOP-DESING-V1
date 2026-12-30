#pragma once

#include <juce_core/juce_core.h>
#include <juce_data_structures/juce_data_structures.h>

#include "Motor.h"

#include <array>
#include <vector>

// Los sonidos de fábrica de Omnisphere y la lista de MIDI Learn con la que una nota
// cambia el sonido de una parte. Omnisphere la carga una vez (Load Template) y se
// queda guardada con el proyecto. Nada de esto se usa en el hilo de audio.
namespace sonidos
{
using Tipos = std::array<motor::Tipo, motor::numPistas>;

struct Sonido
{
    juce::String libreria, nombre;      // tal como los pide Omnisphere: "EL │ Arcade Snare"
    motor::Tipo tipo = motor::Tipo::otro;
    int orden = 0;                      // bajos: los que mejor van con batería, primero; Otro: su grupo

    juce::String corto() const;         // sin el prefijo de su librería
    bool es (const Sonido& otro) const          { return libreria == otro.libreria && nombre == otro.nombre; }
    bool suenaIgual (const Sonido& otro) const  { return corto().trim() == otro.corto().trim(); }   // muchos vienen en varias librerías
};

using Catalogo = std::vector<Sonido>;

juce::File carpetaDeFabrica();
Catalogo leerCatalogo (const juce::File& omnisphere);
juce::StringArray libreriasDe (const Catalogo& catalogo);
const juce::StringArray& gruposDeOtro();    // voces, teclas, pads... para el menú de las pistas de Otro

// Qué sonido pone cada orden. Las órdenes son las notas de los canales 9 a 16, donde
// ninguna parte de Omnisphere escucha.
struct Lista
{
    static constexpr int primerCanal = 9, lugares = 8 * 128;

    juce::StringArray librerias;
    Tipos tipos {};
    std::array<std::vector<Sonido>, motor::numPistas> pistas;
    int inicio = 0;                     // lugar de la primera orden

    int cuantos() const;
    int lugar (int pista, int indice) const;
    double pausa() const;               // segundos que FL se detiene al abrir el proyecto
    juce::String texto() const;         // el archivo .midiLrn
    juce::ValueTree guardar() const;
    static Lista abrir (const juce::ValueTree& guardada);
};

// Si la anterior sigue cargada en Omnisphere, las órdenes de la nueva no le dicen
// nada: ocupan otros lugares mientras quepan las dos.
Lista armarLista (const Catalogo& catalogo, const juce::StringArray& librerias, const Tipos& tipos, const Lista& anterior);

juce::File archivoDeLista (const juce::File& omnisphere);
}
