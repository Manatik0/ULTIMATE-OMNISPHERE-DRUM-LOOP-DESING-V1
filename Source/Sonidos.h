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
    juce::StringArray tambien;          // las otras librerías que lo traen: muchos vienen en varias

    juce::String corto() const;         // sin el prefijo de su librería
    bool es (const Sonido& otro) const          { return libreria == otro.libreria && nombre == otro.nombre; }
    bool suenaIgual (const Sonido& otro) const  { return corto().trim() == otro.corto().trim(); }
    bool vieneEn (const juce::String& cual) const   { return libreria == cual || tambien.contains (cual); }
};

using Catalogo = std::vector<Sonido>;

juce::File carpetaDeFabrica();
// La de Omnisphere a partir de la que se escoja: ella misma, STEAM, la que los trae o un acceso
// directo a cualquiera. Un File vacío = ahí no están los sonidos.
juce::File carpetaDesde (const juce::File& escogida);
// La que se escogió a mano, la de fábrica o, si movieron STEAM a otro disco, adonde lleva su
// acceso directo. Si no aparece ninguna, la de fábrica.
juce::File buscarCarpeta (const juce::File& deFabrica, const juce::File& escogida);
Catalogo leerCatalogo (const juce::File& omnisphere);
juce::StringArray libreriasDe (const Catalogo& catalogo);
const juce::StringArray& gruposDeOtro();    // voces, teclas, pads... para el menú de las pistas de Otro

// Qué sonido pone cada orden. Las órdenes son las notas de los canales 9 a 16, donde
// ninguna parte de Omnisphere escucha. Trae también un control por parte que escoge por
// cuál de las 8 salidas de Omnisphere sale (OUT A a H).
//
// Trae los sonidos de todas las librerías, así que escoger otras no obliga a abrir otra
// lista. Solo las pistas de Otro traen nada más las escogidas: de eso hay 25 mil.
struct Lista
{
    static constexpr int primerCanal = 9, lugares = 8 * 128;
    static constexpr int canalDeSalidas = 16, primerControl = 102, numSalidas = 8;
    static constexpr int valorDeSalida (int salida)     { return 16 * salida + 8; }     // a media ranura: aguanta redondeos

    juce::StringArray librerias;        // todas; en las listas de antes, las que él escogió
    juce::StringArray deOtro;           // las que traen algo para las pistas de Otro
    bool completa = false;              // las de antes solo traen lo de sus librerías
    Tipos tipos {};
    std::array<std::vector<Sonido>, motor::numPistas> pistas;
    int inicio = 0;                     // lugar de la primera orden
    bool conSalidas = false;            // las listas de antes no traen los controles

    int cuantos() const;
    int lugar (int pista, int indice) const;
    int buscar (int pista, const Sonido& cual) const;   // o el que suena igual; -1 = no está
    bool trae (int pista, const juce::String& libreria) const;  // si no, falta hacer otra
    double pausa() const;               // segundos que FL se detiene al abrir el proyecto
    juce::String texto() const;         // el archivo .midiLrn
    juce::ValueTree guardar() const;
    static Lista abrir (const juce::ValueTree& guardada);
};

// Las librerías escogidas solo cuentan para las pistas de Otro. Si la anterior sigue cargada
// en Omnisphere, las órdenes de la nueva no le dicen nada mientras quepan las dos.
Lista armarLista (const Catalogo& catalogo, const juce::StringArray& escogidas, const Tipos& tipos, const Lista& anterior);

juce::File archivoDeLista (const juce::File& omnisphere);
}
