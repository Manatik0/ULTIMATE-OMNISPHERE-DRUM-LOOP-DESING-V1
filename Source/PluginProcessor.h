#pragma once

#include <juce_audio_utils/juce_audio_utils.h>

#include "Captura.h"
#include "Motor.h"
#include "Sonidos.h"

#include <array>
#include <atomic>
#include <memory>
#include <vector>

// Los textos del código van en UTF-8.
inline juce::String txt (const char* t) { return juce::String::fromUTF8 (t); }

class OchoProcessor final : public juce::AudioProcessor,
                            private juce::Timer
{
public:
    static constexpr int numPatrones = 8;
    enum Modo { libre, cancion };

    OchoProcessor();
    ~OchoProcessor() override                                   { stopTimer(); }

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
    void ponerInstrumento (int pista, motor::Tipo tipo);        // el tipo, su nombre y su nota
    motor::Tipo tipoDePista (int pista) const                   { return (motor::Tipo) tipos[(size_t) pista].load(); }
    int notaDePista (int pista) const                           { return notas[(size_t) pista].load(); }
    void cambiarNota (int pista, int nota);
    // Con candado, ni Nuevo ritmo ni un género le cambian golpes, swing o dinámica, y
    // Nuevos sonidos no le cambia el sonido.
    bool pistaCerrada (int pista) const                         { return cerradas[(size_t) pista]; }
    void cerrarPista (int pista, bool cerrada);

    // Capas: en el patrón en pantalla, una pista deja sus golpes y pega junto con otra. Sus
    // golpes se quedan guardados para cuando la quiten.
    motor::Capa capaDePista (int pista) const                   { return patrones[(size_t) numPatronEnPantalla()].leerCapa (pista); }
    bool puedeSerCapa (int pista, int de) const;
    juce::String ponerCapa (int pista, int de);                 // -1 = la quita; regresa el mensaje para el usuario
    void ajustarCapa (int patron, int pista, int fuerza, int afinacion);
    void oirCapa (int pista);                                   // las dos juntas, con FL en Stop

    juce::StringArray nombresDeGeneros() const;
    juce::String cargarGenero (int indice);     // regresa el mensaje para el usuario
    // Inventa uno del género escogido. La perilla Complicado dice con cuántos golpes: 50 es
    // lo que trae el género.
    juce::String nuevoRitmo (juce::Random& azar);
    int numGeneroElegido() const                { return generoElegido; }   // -1 = cualquiera
    void elegirCualquierGenero();

    // Biblioteca: un archivo JSON por patrón, para usarlo en otra rola. Regresan el
    // mensaje para el usuario.
    juce::Array<juce::File> patronesGuardados() const;
    juce::String guardarEnBiblioteca (const juce::String& nombre);
    juce::String cargarDeBiblioteca (const juce::File& archivo);

    // Sonidos de Omnisphere. Una nota por los canales 9 a 16 le cambia el sonido a una
    // parte; qué nota es de qué sonido lo dice la lista que Omnisphere tiene cargada.
    const sonidos::Catalogo& catalogo();                        // la primera vez lee el disco
    std::shared_ptr<const sonidos::Lista> listaDeSonidos() const;
    juce::String hacerLista();                                  // vacío = quedó
    // Con una lista recién hecha no se manda nada: la que Omnisphere sigue trayendo
    // podría ponerle a otra pista un sonido equivocado.
    bool faltaAbrirLista() const                                { return porAbrir; }
    // Windows apunta cuándo se leyó cada archivo: si fue después de escribir la lista,
    // Omnisphere ya la abrió. Por eso el plugin nunca la lee.
    bool omnisphereLeyoLaLista() const;
    void reponerLista();                                        // si otro proyecto puso la suya encima
    void yaAbrioLista();
    bool dejarLaDeAntes();                                      // si al final no la abre
    // Una nota que le entra a Omnisphere mientras abre la lista se la corta. Mientras se ven los
    // pasos el plugin no manda nada, y vuelve solo un rato después de que la leyó.
    void callar()                                               { silencio = callado; }
    void sonarPronto();                                         // ya la leyó
    void dejarDeCallar();                                       // no la va a abrir
    bool estaCallado() const                                    { return silencio != sonando; }
    bool esperaLectura() const                                  { return silencio == callado; }
    // La abrió por su cuenta con el ritmo sonando: puede haber quedado cortada.
    bool listaEnDuda() const                                    { return enDuda; }
    void vigilarLista();                                        // se llama sola
    // Lo que Omnisphere todavía no trae: el instrumento de una pista, si lo cambió, o librerías,
    // si su lista es de antes, si las instaló después o si la pista es de Otro.
    juce::StringArray loQueFalta (int pista) const;
    juce::StringArray loQueFalta() const;                       // de todas
    bool faltanLosPasos() const;                                // para que Nuevos sonidos tenga de dónde

    // Las flechas y Nuevos sonidos solo usan las librerías escogidas. Se cambian cuando sea:
    // Omnisphere ya trae los sonidos de todas.
    juce::StringArray libreriasElegidas() const;
    void elegirLibrerias (const juce::StringArray& cuales);
    juce::String libreriaDe (const sonidos::Sonido& sonido) const;  // de las escogidas, en la que viene
    bool estaVacio() const                                      { return estrenando && libreriasElegidas().isEmpty(); }
    void dejarDeEstrenar();                                     // la ventana ya no abre en las librerías

    sonidos::Tipos tiposDePistas() const;
    bool tieneSonidos (int pista) const;                        // en la lista, de su instrumento
    bool haySonidos (int pista) const;                          // y de las librerías escogidas
    sonidos::Sonido sonidoDePista (int pista) const;            // sin nombre = no lo puso el plugin
    juce::String cambiarSonido (int pista, int saltos);         // el siguiente o el anterior
    juce::String escogerSonido (int pista, int indice);
    juce::String nuevosSonidos (juce::Random& azar);

    // Canal del Mixer. Cada pista sale por una de las 8 salidas de Omnisphere, y FL pone
    // las salidas en canales seguidos, a partir del de Omnisphere (Auto map outputs).
    bool puedeCambiarSalidas() const                            { return ! porAbrir && listaDeSonidos()->conSalidas; }
    int salidaDePista (int pista) const                         { return salidas[(size_t) pista]; }     // 0 = OUT A
    juce::String mandarAlMixer (int pista, int salida);         // regresa el mensaje para el usuario
    juce::String repartirEnElMixer();                           // cada pista por la suya
    int canalDelMixer (int salida) const                        { return canalDeOmnisphere + salida; }
    void ponerCanalDeOmnisphere (int canal);                    // solo cambia los números que se ven; 0 = no se sabe
    // Agregados a otra plantilla no se sabe en qué canal está Omnisphere, y las pistas salen
    // juntas: FL no crea canales para separarlas.
    bool sabeSuCanal() const                                    { return canalDeOmnisphere > 0; }
    bool salenJuntas() const;

    // Pads del controlador: cada uno toca su pista, también con FL en Stop. Con Grabar
    // prendido, lo que se toca cae en el paso más cercano de la cuadrícula y las vueltas
    // se van sumando. El candado no lo impide.
    int padDePista (int pista) const                            { return pads[(size_t) pista]; }    // su nota
    int asignarPad (int pista, int nota);       // regresa la pista que lo traía, o -1
    bool estaGrabando() const                                   { return grabando; }
    void grabar (bool prendido);
    void escribirLoGrabado();                   // se llama sola mientras graba

    // Audio: una vuelta del patrón, por canal del Mixer, para arrastrarla al playlist.
    juce::String capturar();                    // vacío = va en camino
    void callarPorElAudio();                    // ya está en el playlist: que no suene doble
    void atenderCaptura();                      // se llama sola

    void copiarPatron();
    void pegarPatron();
    void limpiarPatron();
    juce::String deshacer();                    // regresa lo último que se borró o reemplazó
    bool hayCopia() const                                       { return copia.lleno; }
    bool hayDeshacer() const                                    { return ! historial.empty(); }
    void avisarCambio();                        // para que FL sepa que hay algo que guardar

    juce::AudioProcessorValueTreeState parametros;
    std::array<motor::Patron, numPatrones> patrones;
    juce::File carpetaDePatrones, carpetaDeOmnisphere;
    juce::File carpetaEscogida;                 // el archivo que dice dónde está Omnisphere, si se escogió a mano
    void buscarOmnisphere (const juce::File& normal);
    juce::String usarCarpeta (const juce::File& escogida);      // vacío = ahí están los sonidos
    Captura captura;

    std::atomic<int> pasoActual { -1 };         // -1 = detenido
    std::atomic<int> patronSonando { -1 };
    std::atomic<int> seguido { -1 };            // el que la ventana sigue en Canción; -1 = el escogido
    std::atomic<bool> pedirFill { false };      // lo prende el botón
    std::atomic<bool> fillPendiente { false };
    std::atomic<int> cambios { 0 };             // sube con cada cambio que la ventana debe pintar
    std::atomic<bool> aprendiendo { false };    // los pads no suenan: dicen cuál son en padTocado
    std::atomic<int> padTocado { -1 };
    std::atomic<bool> padSuelto { false };      // se tocó uno que no es de ninguna pista
    std::array<std::atomic<int>, motor::numPistas> toques {};   // sube con cada golpe a mano
    std::atomic<bool> ponerAlAbrir { false };   // picó Nuevos sonidos y faltaba abrir la lista

private:
    using Valor = std::atomic<float>*;
    static float valor (Valor v)                                { return v->load (std::memory_order_relaxed); }
    static juce::AudioProcessorValueTreeState::ParameterLayout crearParametros();

    struct Foto
    {
        std::array<std::array<std::uint32_t, motor::maxPasos>, motor::numPistas> pasos {};
        std::array<std::uint32_t, motor::numPistas> capas {};
        int numPasos = 32;
        int patron = 0;
        bool lleno = false;
        std::array<float, motor::numPistas> swing {}, dinamica {};
        static constexpr int mismoGenero = -2;
        int genero = mismoGenero;       // el que Deshacer regresa; -1 = cualquiera
        bool regresaAjustes = false;    // Deshacer las pone solo si lo que se hizo las cambió
        std::array<sonidos::Sonido, motor::numPistas> sonidos;
        bool soloSonidos = false;       // Deshacer regresa los sonidos y no toca los golpes
        int soloPista = -1;             // Deshacer regresa solo los golpes de esta
    };

    // Un golpe grabado, camino al hilo de la ventana.
    struct Grabado { int patron = 0, pista = 0, numPasos = 32, fuerza = 82; std::int64_t paso = -1; std::uint32_t tanda = 0; };
    // Cada vuelta de cada pista se deshace por separado.
    struct Vuelta { int patron = -1; std::int64_t numero = -1; std::uint32_t tanda = 0; };

    enum Silencio { sonando, callado, porSonar };
    void callarBloque (juce::MidiBuffer& midi, int muestras);
    void apuntarNotas (const juce::MidiBuffer& midi);
    void timerCallback() override;
    bool escribirGolpe (const Grabado& golpe);
    Foto tomarFoto() const                                      { return tomarFoto (numPatronEnPantalla()); }
    Foto tomarFoto (int patron) const;
    void ponerFoto (const Foto& foto, int patron);
    void guardarEnHistorial (const Foto& foto);
    Foto armarGenero (int indice, bool conAjustes, juce::StringArray& sinPista);
    Foto variar (const Foto& base, juce::Random& azar) const;
    void respetarCandados (Foto& nueva, const Foto& anterior) const;
    void respetarCapas (Foto& nueva, const Foto& anterior) const;
    void conservarSinGenero (Foto& nueva, const Foto& anterior) const;
    std::vector<int> candidatos (const sonidos::Lista& actual, int pista) const;
    void mandarSonido (const sonidos::Lista& actual, int pista, int indice, bool probar);
    bool escribirLista (const sonidos::Lista& cual);
    juce::String regresarSonidos (const Foto& anterior);
    int cuantasCerradas() const;
    void ponerParametro (const juce::String& idParametro, float valorReal);
    std::vector<Captura::Turno> turnosPara (int patron, int pasos);

    void leerAjustes (motor::Ajustes& a) const;
    void tocar (juce::MidiBuffer& midi, int patron, double inicio, double posicion, double fin,
                double negrasPorMuestra, int primeraMuestra, int muestras);
    void tocarLibre (juce::MidiBuffer& midi, double ppq, double negrasPorMuestra, int muestras);
    void tocarCancion (juce::MidiBuffer& midi, double negrasPorMuestra, int muestras);
    void tocarBloque (juce::MidiBuffer& midi, int muestras);
    void tocarEnStop (juce::MidiBuffer& midi, int muestras);
    int pistaDePad (const juce::MidiMessage& mensaje);
    void golpear (juce::MidiBuffer& midi, int pista, float fuerza, int patron, double tiempo, int muestra);
    void probar (juce::MidiBuffer& midi, int pista, float fuerza, int muestra);
    void probarConCapas (juce::MidiBuffer& midi, int pista, float fuerza, int muestra);
    bool silenciada (int pista) const                           { return valor (pMute[(size_t) pista]) > 0.5f; }
    void apagarTodo (juce::MidiBuffer& midi, int muestra);
    void detener (juce::MidiBuffer& midi);
    void mandarOrdenes (juce::MidiBuffer& midi, int muestras);
    void prenderOrdenes (juce::MidiBuffer& midi);
    void tocarPruebas (juce::MidiBuffer& midi, int primeraMuestra, int muestras);
    void callarPruebas (juce::MidiBuffer& midi);

    Valor pPatron = nullptr, pModo = nullptr, pHumano = nullptr, pFill = nullptr, pComplicado = nullptr;
    std::array<Valor, motor::numPistas> pSwing {}, pDinamica {}, pMute {};

    std::array<std::atomic<int>, motor::numPistas> tipos {}, notas {};
    std::array<std::atomic<bool>, motor::numPistas> cerradas {};
    std::array<std::atomic<int>, motor::numPistas> ordenes {};      // lugar en la lista; -1 = ninguna
    std::array<std::atomic<bool>, motor::numPistas> pedirPrueba {}; // que se oiga al cambiarlo
    std::atomic<bool> porAbrir { false };
    std::atomic<bool> estrenando { true };                          // recién puesto, o de la plantilla
    std::atomic<juce::int64> listaEscrita { 0 };                    // hora de su archivo, para reconocerlo
    std::atomic<int> silencio { sonando };
    std::atomic<bool> enDuda { false };
    std::atomic<juce::int64> ultimaNota { 0 };                      // a qué hora salió
    std::atomic<juce::int64> lecturaVista { -1 };                   // la última de la lista; -1 = no se ha visto
    int vueltasDelReloj = 0;
    std::array<std::atomic<int>, motor::numPistas> salidas {};
    std::atomic<bool> pedirSalidas { false };                       // que se las diga todas a Omnisphere
    std::atomic<int> canalDeOmnisphere { 1 };
    std::array<std::atomic<int>, motor::numPistas> pads {};
    std::array<std::atomic<bool>, motor::numPistas> pedirGolpe {};  // que se oiga el pad recién asignado
    std::atomic<bool> grabando { false };
    juce::AbstractFifo cola { 256 };                                // del hilo de audio al de la ventana
    std::array<Grabado, 256> grabados;

    juce::CriticalSection candadoNombres;       // de lo que sigue; el hilo de audio no lo toca
    std::array<juce::String, motor::numPistas> nombres;
    std::array<sonidos::Sonido, motor::numPistas> puestos;
    std::shared_ptr<const sonidos::Lista> listaActual, listaDeAntes;    // la que Omnisphere trae, si falta abrir la nueva
    juce::StringArray elegidas;

    sonidos::Catalogo todosLosSonidos;
    juce::var generos;
    Foto copia;
    std::vector<Foto> historial;                // para Deshacer, el más nuevo al final
    int vueltaPorCapturar = 0;
    std::array<Vuelta, motor::numPistas> vueltas;   // la última que se guardó en el historial
    std::array<Grabado, motor::numPistas> ultimos;  // el último golpe grabado en cada pista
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
    std::uint32_t tanda = 0;        // sube cada vez que el tiempo vuelve a empezar
    struct Orden { int lugar = -1, faltan = 0; bool porPrender = false; int canal() const { return sonidos::Lista::primerCanal + lugar / 128; } };
    std::array<Orden, motor::numPistas> mandadas;
    int faltanPorSonar = -1;        // muestras
    struct Prueba { int faltan = 0, nota = 60; bool suena = false; };   // faltan: muestras
    std::array<Prueba, motor::numPistas> pruebas;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (OchoProcessor)
};
