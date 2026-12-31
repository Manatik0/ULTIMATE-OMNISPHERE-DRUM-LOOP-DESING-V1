// Pide el audio de los canales del Mixer a los Omni Drum Audio y lo deja listo para arrastrarlo
// al playlist. Los archivos se escriben hasta que se arrastran.
#pragma once

#include <juce_audio_utils/juce_audio_utils.h>

#include "Compartido.h"

#include <array>
#include <thread>
#include <vector>

class Captura
{
public:
    enum Estado { nada, esperando, capturando, igualando, lista, fallo };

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

    // En qué ventana de FL se suelta lo que se arrastra. Solo en el playlist queda como clip: en el
    // Channel Rack y en el Mixer, FL lo pone en un sampler, que lo toca más bajo. Afuera es todo lo
    // demás, también el fondo de FL, donde no pone nada.
    enum Cayo { afuera, enElPlaylist, enElRack };
    static Cayo dondeCayo (void* ventana);

    // Copias con el volumen que FL les quita ahí, para que suenen igual que en el playlist. Las
    // escribe si todavía no están. Se puede llamar desde cualquier hilo.
    static juce::StringArray paraElRack (const juce::StringArray& archivos);

    // --- Para la ventana. Nada de esto se llama desde el hilo de audio. ---
    // Con uno solo en el Mixer, en el bus o en el Master: se graba una pista a la vez. Con varios,
    // todas juntas. Si hay uno en el Master, los audios con efectos son los suyos.
    static constexpr int ninguna = compartido::numCanales;
    struct Turno
    {
        int pista;                              // -1 = todas a la vez
        juce::String nombre;
        std::vector<double> golpes;             // dónde cae cada uno en la vuelta, de 0 a 1
    };
    bool deUnaEnUna() const;
    bool hayMaster() const                      { return ocupado (compartido::elMaster); }
    bool seColoOtro() const                     { return otroSuena; }     // ya se le avisó
    void pedir (std::vector<Turno> cuales = {}, int patron = -1, int numPasos = 0, int cualVuelta = 0);
    void cancelar();
    bool atender (juce::uint32 ahora);          // revisa cómo va; true = cambió algo
    Estado comoVa() const                       { return estado; }
    bool enCurso() const                        { return estado == esperando || estado == capturando || estado == igualando; }
    const juce::String& porQueFallo() const     { return motivo; }

    bool hayPuente (int canal, int punto) const;
    bool hayPuentes (int punto) const;
    juce::String nombreDelCanal (int canal) const;
    juce::String avance() const;                // "Kick, 1 de 8..."; vacío si no va de una en una
    const Pista& pista (int canal, int punto) const     { return pistas[(size_t) (punto * compartido::numCanales + canal)]; }
    bool sePuedeArrastrar (int punto) const;

    // Los archivos de lo capturado; los escribe si todavía no están. Las calladas no van.
    juce::StringArray archivoDe (int canal, int punto);
    juce::StringArray archivosDeTodas (int punto);
    juce::StringArray archivoDeTodoJunto (int punto);

    juce::File carpeta;

    // --- Del hilo de audio ---
    // De "posicion" a "fin" en negras desde el inicio del patrón, que da vueltas cada numPasos.
    void avanzar (double posicion, double fin, int patron, int numPasos, double negrasPorSegundo);
    int solo() const                            { return pistaSola.load (std::memory_order_relaxed); }     // -1 = suenan todas
    // De una en una, el patrón da siempre la misma vuelta: si no, con Humano cada pista saldría con
    // otros golpes que los de Todo junto. 0 = que cada vuelta sea distinta.
    int pasosQueRepite() const                  { return porTurnos ? pasosDeTurnos.load (std::memory_order_relaxed) : 0; }
    int vueltaQueRepite() const                 { return vueltaDeTurnos.load (std::memory_order_relaxed); }
    void parar();                               // Stop

private:
    using Pistas = std::array<Pista, compartido::elMaster>;         // por punto y pista
    using Lugares = std::array<Pista, compartido::numLugares>;      // por Omni Drum Audio

    bool ocupado (int lugar) const              { return memoria.sirve() && memoria.todo->lugares[lugar].dueno.load() != 0; }
    bool terminaron (std::uint32_t orden) const;
    void fallar (const char* porQue);
    void recoger (std::uint32_t orden);
    void recogerTurno (Lugares& nuevas, bool cortada);
    void igualar();
    void otraVez();
    void quedoLista();

    compartido::Memoria memoria;
    std::uint32_t yo = memoria.sirve() ? ++memoria.todo->siguiente : 0;
    Pistas pistas;
    std::array<Pista, compartido::numPuntos> mezcla;    // la vuelta con todas, si se grabó aparte
    std::array<juce::File, compartido::numPuntos> juntos;
    std::vector<Turno> turnos;
    Pistas porTurno;
    std::array<Pista, compartido::numPuntos> mezclaPorTurno;
    std::thread igualador;                      // mientras trabaja, lo de los turnos es suyo
    std::atomic<bool> yaIgualo { false };
    size_t turno = 0;
    int intentos = 0, muestrasPorVuelta = 0;
    bool otroSuena = false;
    juce::File carpetaDeEsta;
    juce::String motivo;
    Estado estado = nada;
    double hz = 48000.0;
    juce::uint32 desde = 0;                     // cuándo empezó a capturar
    std::uint32_t ordenVista = 0;

    std::atomic<bool> activa { false };
    std::atomic<std::uint32_t> participan { 0 };        // un bit por lugar
    std::atomic<bool> porTurnos { false }, cambioElPatron { false };
    std::atomic<int> pistaSola { -1 }, patronDeTurnos { -1 }, pasosDeTurnos { 0 }, vueltaDeTurnos { 0 };
    std::atomic<double> segundosPorTurno { 0.0 };

    // Solo del hilo de audio.
    int patronArmado = -1, pasosArmados = 0;
    std::uint32_t ordenDeEspera = 0;
    double esperaDesde = 0.0;
};
