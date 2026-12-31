// Pide el audio de los canales del Mixer a los Omni Drum Audio y lo deja listo para arrastrarlo
// al playlist. Los archivos se escriben hasta que se arrastran.
#pragma once

#include <juce_audio_utils/juce_audio_utils.h>

#include "Compartido.h"

#include <array>
#include <vector>

class Captura
{
public:
    enum Estado { nada, esperando, capturando, lista, fallo };

    struct Pista
    {
        juce::String nombre;
        juce::AudioBuffer<float> sonido;        // vacío = no se capturó
        juce::File archivo;
        float pico = 0.0f;
        bool hay() const                        { return sonido.getNumSamples() > 0; }
        bool suena() const                      { return pico > 0.0001f; }
    };

    ~Captura()                                  { cancelar(); }

    // Al acabar un arrastre: ¿cayó en FL? No, si se canceló con Escape, si se soltó otra vez en
    // la ventana del plugin o en otro programa.
    static bool cayoEnFL (const juce::Component& deDonde);

    // --- Para la ventana. Nada de esto se llama desde el hilo de audio. ---
    void pedir();
    void cancelar();
    bool atender (juce::uint32 ahora);          // revisa cómo va; true = cambió algo
    Estado comoVa() const                       { return estado; }
    bool enCurso() const                        { return estado == esperando || estado == capturando; }
    const juce::String& porQueFallo() const     { return motivo; }

    bool hayPuente (int canal, int punto) const;
    bool hayPuentes (int punto) const;
    juce::String nombreDelCanal (int canal) const;
    const Pista& pista (int canal, int punto) const     { return pistas[(size_t) (punto * compartido::numCanales + canal)]; }
    bool sePuedeArrastrar (int punto) const;

    // Los archivos de lo capturado; los escribe si todavía no están. Las calladas no van.
    juce::StringArray archivoDe (int canal, int punto);
    juce::StringArray archivosDeTodas (int punto);
    juce::StringArray archivoDeTodoJunto (int punto);

    juce::File carpeta;

    // --- Del hilo de audio ---
    // De "posicion" a "fin" en negras desde el inicio del patrón, que da vueltas cada numPasos.
    void avanzar (double posicion, double fin, int patron, int numPasos);
    void parar();                               // Stop

private:
    bool terminaron (std::uint32_t orden) const;
    void fallar (const char* porQue);
    void recoger (std::uint32_t orden);
    bool escribir (const juce::AudioBuffer<float>& sonido, const juce::File& archivo) const;

    compartido::Memoria memoria;
    std::uint32_t yo = memoria.sirve() ? ++memoria.todo->siguiente : 0;
    std::array<Pista, compartido::numLugares> pistas;
    std::array<juce::File, compartido::numPuntos> juntos;
    juce::File carpetaDeEsta;
    juce::String motivo;
    Estado estado = nada;
    double hz = 48000.0;
    juce::uint32 desde = 0;                     // cuándo empezó a capturar
    std::uint32_t ordenVista = 0;

    std::atomic<bool> activa { false };
    std::atomic<std::uint32_t> participan { 0 };        // un bit por lugar

    // Solo del hilo de audio.
    int patronArmado = -1, pasosArmados = 0;
};
