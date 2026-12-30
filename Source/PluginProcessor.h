#pragma once

#include <juce_audio_utils/juce_audio_utils.h>

#include "Motor.h"

#include <array>
#include <atomic>
#include <vector>

// Los textos del código van en UTF-8.
inline juce::String txt (const char* t) { return juce::String::fromUTF8 (t); }

class OchoProcessor final : public juce::AudioProcessor
{
public:
    static constexpr int numPatrones = 8;
    enum Modo { libre, cancion };

    OchoProcessor();

    void prepareToPlay (double, int) override {}
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) override;
    void processBlockBypassed (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) override;
    using juce::AudioProcessor::processBlock;
    using juce::AudioProcessor::processBlockBypassed;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override                             { return true; }

    const juce::String getName() const override                 { return JucePlugin_Name; }
    bool acceptsMidi() const override                           { return true; }
    bool producesMidi() const override                          { return true; }
    double getTailLengthSeconds() const override                { return 0.0; }

    int getNumPrograms() override                               { return 1; }
    int getCurrentProgram() override                            { return 0; }
    void setCurrentProgram (int) override                       {}
    const juce::String getProgramName (int) override            { return {}; }
    void changeProgramName (int, const juce::String&) override  {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    static juce::String id (const char* nombre, int pista)      { return nombre + juce::String (pista + 1); }
    static const juce::StringArray& nombresDeTipos();
    static const juce::StringArray& nombresDeDinamicas();

    // --- Para la ventana. Nada de esto se llama desde el hilo de audio. ---
    // En modo Canción la ventana sigue al que suena, sin mover el parámetro "patron":
    // si lo moviera, FL grabaría automatización y marcaría cambios con solo dar Play.
    motor::Patron& patronEnPantalla()                           { return patrones[(size_t) numPatronEnPantalla()]; }
    int numPatronEnPantalla() const                             { return seguido >= 0 ? seguido.load() : numPatronElegido(); }
    int numPatronElegido() const                                { return juce::jlimit (0, numPatrones - 1, (int) valor (pPatron)); }

    juce::String nombreDePista (int pista) const;
    void cambiarNombre (int pista, const juce::String& nombre);
    void cambiarTipo (int pista, motor::Tipo tipo);
    motor::Tipo tipoDePista (int pista) const                   { return (motor::Tipo) tipos[(size_t) pista].load(); }
    int notaDePista (int pista) const                           { return notas[(size_t) pista].load(); }
    void cambiarNota (int pista, int nota);
    // Con candado, ni Nuevo ritmo ni un género le cambian golpes, swing o dinámica.
    bool pistaCerrada (int pista) const                         { return cerradas[(size_t) pista]; }
    void cerrarPista (int pista, bool cerrada);

    juce::StringArray nombresDeGeneros() const;
    juce::String cargarGenero (int indice);     // regresa el mensaje para el usuario
    juce::String nuevoRitmo (juce::Random& azar);   // inventa uno del género escogido
    int numGeneroElegido() const                { return generoElegido; }   // -1 = cualquiera
    void elegirCualquierGenero();

    // Biblioteca: un archivo JSON por patrón, para usarlo en otra rola. Regresan el
    // mensaje para el usuario.
    juce::Array<juce::File> patronesGuardados() const;
    juce::String guardarEnBiblioteca (const juce::String& nombre);
    juce::String cargarDeBiblioteca (const juce::File& archivo);

    void copiarPatron();
    void pegarPatron();
    void limpiarPatron();
    void deshacer();                            // regresa lo último que se borró o reemplazó
    bool hayCopia() const                                       { return copia.lleno; }
    bool hayDeshacer() const                                    { return ! historial.empty(); }
    void avisarCambio();                        // para que FL sepa que hay algo que guardar

    juce::AudioProcessorValueTreeState parametros;
    std::array<motor::Patron, numPatrones> patrones;
    juce::File carpetaDePatrones;

    std::atomic<int> pasoActual { -1 };         // -1 = detenido
    std::atomic<int> patronSonando { -1 };
    std::atomic<int> seguido { -1 };            // el que la ventana sigue en Canción; -1 = el escogido
    std::atomic<bool> pedirFill { false };      // lo prende el botón
    std::atomic<bool> fillPendiente { false };
    std::atomic<int> cambios { 0 };             // sube con cada cambio que la ventana debe pintar

private:
    using Valor = std::atomic<float>*;
    static float valor (Valor v)                                { return v->load (std::memory_order_relaxed); }
    static juce::AudioProcessorValueTreeState::ParameterLayout crearParametros();

    struct Foto
    {
        std::array<std::array<std::uint32_t, motor::maxPasos>, motor::numPistas> pasos {};
        int numPasos = 32;
        int patron = 0;
        bool lleno = false;
        std::array<float, motor::numPistas> swing {}, dinamica {};
        static constexpr int mismoGenero = -2;
        int genero = mismoGenero;       // el que Deshacer regresa; -1 = cualquiera
        bool regresaAjustes = false;    // Deshacer las pone solo si lo que se hizo las cambió
    };

    Foto tomarFoto() const;
    void ponerFoto (const Foto& foto, int patron);
    void guardarEnHistorial (const Foto& foto);
    Foto armarGenero (int indice, bool conAjustes, juce::StringArray& sinPista);
    Foto variar (const Foto& base, juce::Random& azar) const;
    void respetarCandados (Foto& nueva, const Foto& anterior) const;
    int cuantasCerradas() const;
    void ponerParametro (const juce::String& idParametro, float valorReal);

    void leerAjustes();
    void tocar (juce::MidiBuffer& midi, int patron, double inicio, double posicion, double fin,
                double negrasPorMuestra, int primeraMuestra, int muestras);
    void tocarLibre (juce::MidiBuffer& midi, double ppq, double negrasPorMuestra, int muestras);
    void tocarCancion (juce::MidiBuffer& midi, const juce::MidiBuffer& entrada, double negrasPorMuestra, int muestras);
    void apagarTodo (juce::MidiBuffer& midi, int muestra);
    void detener (juce::MidiBuffer& midi);

    Valor pPatron = nullptr, pModo = nullptr, pHumano = nullptr, pFill = nullptr;
    std::array<Valor, motor::numPistas> pSwing {}, pDinamica {}, pMute {};

    std::array<std::atomic<int>, motor::numPistas> tipos {}, notas {};
    std::array<std::atomic<bool>, motor::numPistas> cerradas {};
    std::array<juce::String, motor::numPistas> nombres;
    juce::CriticalSection candadoNombres;       // el hilo de audio no lo toca
    juce::var generos;
    Foto copia;
    std::vector<Foto> historial;                // para Deshacer, el más nuevo al final
    std::atomic<int> generoElegido { -1 };

    // Solo del hilo de audio.
    motor::Reproductor reproductor;
    motor::Ajustes ajustes;
    juce::MidiBuffer entrada;
    bool tocando = false, fillAntes = false;
    int modoAnterior = -1;
    double finPpq = 0.0;            // donde acabó el bloque anterior, según FL
    double finMotor = 0.0;          // lo mismo en el tiempo del motor
    double desfase = 0.0;           // tiempo del motor = ppq + desfase
    int notaActiva = -1;            // modo Canción

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (OchoProcessor)
};
