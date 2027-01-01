#include "PluginProcessor.h"
#include "PluginEditor.h"

#include <BinaryData.h>

#include <algorithm>
#include <cmath>
#include <utility>

using motor::numPistas;

namespace
{
constexpr int notaDelPatronA = 60;      // C5 en FL
constexpr float complicadoDeFabrica = 50.0f;
constexpr int primerPad = 36;           // los del Akai MPK Mini 3, como viene de fábrica
constexpr double negrasPorCompas = motor::pasosPorCompas * motor::negrasPorPaso;
constexpr int notaOriginal = 60, notaDeBajo = 36;       // C5 y C3 en FL
constexpr int largoDeOrden = 1000;      // muestras
constexpr double esperaPorSonar = 2.0;  // segundos desde que Omnisphere leyó la lista
constexpr int vecesPorSegundo = 2;      // que revisa si la leyó
constexpr auto abreLaLista = "Primero abre tu lista en Omnisphere. Los pasos están en Librerías.";
constexpr auto comoSepararlas = " Si no se separa, en la ventana de Omnisphere: Processing > Auto map outputs.";
constexpr double esperaDePrueba = 0.35, largoDePrueba = 0.4;    // segundos; Omnisphere tarda 0.1 en cambiar
constexpr double largoDePruebaDeOtro = 1.5;     // un pad o una voz tarda en entrar

struct PistaDeFabrica { const char* nombre; motor::Tipo tipo; motor::Dinamica dinamica; };

constexpr PistaDeFabrica deFabrica[numPistas] = {
    { "Kick",       motor::Tipo::kick,       motor::Dinamica::plana },
    { "Snare",      motor::Tipo::snare,      motor::Dinamica::plana },
    { "Clap",       motor::Tipo::clap,       motor::Dinamica::plana },
    { "Closed Hat", motor::Tipo::hatCerrado, motor::Dinamica::acentos },
    { "Open Hat",   motor::Tipo::hatAbierto, motor::Dinamica::acentos },
    { "Tom",        motor::Tipo::tom,        motor::Dinamica::plana },
    { "Crash",      motor::Tipo::crash,      motor::Dinamica::plana },
    { "Ride",       motor::Tipo::ride,       motor::Dinamica::plana } };

// Los nombres que usa generos.json.
motor::Tipo tipoDeSonido (const juce::String& sonido)
{
    using motor::Tipo;
    if (sonido == "Bombo")                  return Tipo::kick;
    if (sonido == "Tarola")                 return Tipo::snare;
    if (sonido == "Clap")                   return Tipo::clap;
    if (sonido == "Hat cerrado")            return Tipo::hatCerrado;
    if (sonido == "Hat abierto")            return Tipo::hatAbierto;
    if (sonido == "Tom")                    return Tipo::tom;
    if (sonido == "Crash")                  return Tipo::crash;
    if (sonido == txt ("Percusión"))        return Tipo::percusion;
    return Tipo::otro;
}

// Ningún género trae golpes para estos.
bool sinGenero (motor::Tipo tipo)
{
    return tipo == motor::Tipo::shaker || tipo == motor::Tipo::bajo || tipo == motor::Tipo::efecto || tipo == motor::Tipo::otro;
}

void mandar (juce::MidiBuffer& midi, const motor::Nota& n, int muestra)
{
    midi.addEvent (n.prende ? juce::MidiMessage::noteOn (n.pista + 1, n.nota, n.fuerza)
                            : juce::MidiMessage::noteOff (n.pista + 1, n.nota), muestra);
}
}

const juce::StringArray& OchoProcessor::nombresDeTipos()
{
    // En el orden de motor::Tipo.
    static const juce::StringArray lista { "Otro", "Kick", "Snare", "Clap", "Closed Hat", "Open Hat",
                                           "Tom", "Crash", "Ride", txt ("Percusión"), "Shaker", "Bajo", "Efecto" };
    return lista;
}

const juce::StringArray& OchoProcessor::nombresDeDinamicas()
{
    // En el orden de motor::Dinamica.
    static const juce::StringArray lista { "Plana", "Acentos", "Ola", "Humana", "Rebote" };
    return lista;
}

juce::AudioProcessorValueTreeState::ParameterLayout OchoProcessor::crearParametros()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout todos;

    todos.add (std::make_unique<AudioParameterChoice> (ParameterID { "patron", 1 }, txt ("Patrón"),
                                                       StringArray { "A", "B", "C", "D", "E", "F", "G", "H" }, 0));
    todos.add (std::make_unique<AudioParameterChoice> (ParameterID { "modo", 1 }, "Modo",
                                                       StringArray { "Libre", txt ("Canción") }, 0));
    todos.add (std::make_unique<AudioParameterFloat> (ParameterID { "humano", 1 }, "Humano",
                                                      NormalisableRange<float> (0.0f, 100.0f, 1.0f), 0.0f));
    todos.add (std::make_unique<AudioParameterBool> (ParameterID { "fill", 1 }, "Fill", false));

    for (int i = 0; i < numPistas; ++i)
    {
        const auto numero = String (i + 1);
        todos.add (std::make_unique<AudioParameterFloat> (ParameterID { id ("swing", i), 1 }, "Swing " + numero,
                                                          NormalisableRange<float> (0.0f, 60.0f, 1.0f), 0.0f));
        todos.add (std::make_unique<AudioParameterChoice> (ParameterID { id ("dinamica", i), 1 }, txt ("Dinámica ") + numero,
                                                           nombresDeDinamicas(), (int) deFabrica[i].dinamica));
        todos.add (std::make_unique<AudioParameterBool> (ParameterID { id ("mute", i), 1 }, "Mute " + numero, false));
    }

    // Los nuevos van al final, para que FL no confunda los que ya tenía.
    todos.add (std::make_unique<AudioParameterFloat> (ParameterID { "complicado", 1 }, "Complicado",
                                                      NormalisableRange<float> (0.0f, 100.0f, 1.0f), complicadoDeFabrica));
    return todos;
}

OchoProcessor::OchoProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      parametros (*this, nullptr, "Parametros", crearParametros()),
      generos (juce::JSON::parse (juce::String::fromUTF8 (BinaryData::generos_json, BinaryData::generos_jsonSize)))
{
    pPatron = parametros.getRawParameterValue ("patron");
    pModo = parametros.getRawParameterValue ("modo");
    pHumano = parametros.getRawParameterValue ("humano");
    pFill = parametros.getRawParameterValue ("fill");
    pComplicado = parametros.getRawParameterValue ("complicado");

    for (int i = 0; i < numPistas; ++i)
    {
        const auto n = (size_t) i;
        pSwing[n] = parametros.getRawParameterValue (id ("swing", i));
        pDinamica[n] = parametros.getRawParameterValue (id ("dinamica", i));
        pMute[n] = parametros.getRawParameterValue (id ("mute", i));
        nombres[n] = deFabrica[i].nombre;
        tipos[n] = (int) deFabrica[i].tipo;
        notas[n] = notaOriginal;
        ordenes[n] = -1;
        pads[n] = primerPad + i;
        salidas[n] = i;
    }

    listaActual = std::make_shared<const sonidos::Lista>();

    entrada.ensureSize (4096);
    carpetaDePatrones = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
                            .getChildFile ("Ultimate Omni Drum Design").getChildFile ("Patrones");
    captura.carpeta = carpetaDePatrones.getSiblingFile ("Audio");
    carpetaEscogida = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                          .getChildFile ("Ultimate Omni Drum Design").getChildFile ("Omnisphere.txt");
    buscarOmnisphere (sonidos::carpetaDeFabrica());
    startTimerHz (vecesPorSegundo);
}

bool OchoProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

//==============================================================================
void OchoProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    // Las notas que entran son pads o escogen patrón; no deben llegarle a Omnisphere.
    entrada.swapWith (midi);
    midi.clear();
    buffer.clear();

    const int muestras = buffer.getNumSamples();

    if (estaCallado() && ! isNonRealtime())
    {
        callarBloque (midi, muestras);
        return;
    }

    mandarOrdenes (midi, muestras);
    tocarBloque (midi, muestras);
    prenderOrdenes (midi);
    apuntarNotas (midi);
}

// Apaga lo que estaba prendido y ya no manda nada. Las órdenes se quedan esperando.
void OchoProcessor::callarBloque (juce::MidiBuffer& midi, int muestras)
{
    captura.parar();
    detener (midi);
    callarPruebas (midi);

    for (auto& orden : mandadas)
    {
        if (orden.lugar >= 0 && ! orden.porPrender)
            midi.addEvent (juce::MidiMessage::noteOff (orden.canal(), orden.lugar % 128), 0);

        orden = {};
    }

    if (silencio != porSonar)
        faltanPorSonar = -1;
    else if (faltanPorSonar < 0)
        faltanPorSonar = juce::roundToInt (getSampleRate() * esperaPorSonar);
    else if ((faltanPorSonar -= muestras) <= 0)
    {
        int antes = porSonar;
        silencio.compare_exchange_strong (antes, sonando);
        faltanPorSonar = -1;
    }
}

void OchoProcessor::apuntarNotas (const juce::MidiBuffer& midi)
{
    for (const auto meta : midi)
        if (meta.numBytes == 3 && (meta.data[0] & 0xf0) == 0x90 && meta.data[2] > 0)
        {
            ultimaNota = juce::Time::currentTimeMillis();
            return;
        }
}

void OchoProcessor::tocarBloque (juce::MidiBuffer& midi, int muestras)
{
    auto* cabezal = getPlayHead();
    const auto lugar = cabezal != nullptr ? cabezal->getPosition()
                                          : juce::Optional<juce::AudioPlayHead::PositionInfo>();

    if (! lugar.hasValue() || ! lugar->getIsPlaying())
    {
        captura.parar();
        detener (midi);
        tocarEnStop (midi, muestras);
        return;
    }

    callarPruebas (midi);

    const auto ppq = lugar->getPpqPosition();
    const auto bpm = lugar->getBpm();

    if (muestras <= 0 || ! ppq.hasValue() || ! bpm.hasValue() || *bpm <= 0.0 || getSampleRate() <= 0.0)
        return;

    leerAjustes (ajustes);
    const double negrasPorMuestra = *bpm / (60.0 * getSampleRate());
    const int modo = (int) valor (pModo);

    if (modo != modoAnterior)
    {
        detener (midi);
        modoAnterior = modo;
    }

    const bool fillAhora = valor (pFill) > 0.5f;

    if (pedirFill.exchange (false) || (fillAhora && ! fillAntes))
        fillPendiente = true;

    fillAntes = fillAhora;

    if (modo == cancion)
    {
        captura.parar();
        tocarCancion (midi, negrasPorMuestra, muestras);
    }
    else
        tocarLibre (midi, *ppq, negrasPorMuestra, muestras);
}

void OchoProcessor::leerAjustes (motor::Ajustes& a) const
{
    a.humano = valor (pHumano);
    a.repite = captura.pasosQueRepite();
    a.vuelta = captura.vueltaQueRepite();
    const int sola = captura.solo();

    for (size_t i = 0; i < (size_t) numPistas; ++i)
    {
        auto& pista = a.pistas[i];
        pista.swing = valor (pSwing[i]);
        pista.dinamica = (motor::Dinamica) (int) valor (pDinamica[i]);
        pista.mute = valor (pMute[i]) > 0.5f;
        pista.fuera = sola >= 0 && sola != (int) i;
        pista.tipo = (motor::Tipo) tipos[i].load (std::memory_order_relaxed);
        pista.nota = notas[i].load (std::memory_order_relaxed);
    }
}

void OchoProcessor::tocarLibre (juce::MidiBuffer& midi, double ppq, double negrasPorMuestra, int muestras)
{
    double inicio = finMotor;

    if (! tocando || std::abs (ppq - finPpq) >= 1.5 * negrasPorMuestra)
    {
        // Play, loop o clic en otra parte: toma de FL el lugar dentro del compás
        // y sigue contando los compases, para que un patrón nuestro de 2 se oiga
        // completo aunque el de FL dure 1.
        const double enCompas = ppq - std::floor (ppq / negrasPorCompas) * negrasPorCompas;
        double nuevo = enCompas;

        if (tocando)
            nuevo += std::max (0.0, std::ceil ((finMotor - enCompas) / negrasPorCompas - 1.0e-3)) * negrasPorCompas;

        desfase = nuevo - ppq;

        // Si cae justo donde íbamos (loop de compases enteros), nada se corta.
        if (! tocando || std::abs (nuevo - finMotor) >= 1.5 * negrasPorMuestra)
        {
            apagarTodo (midi, 0);
            // La media muestra de margen evita perder el golpe del arranque.
            inicio = nuevo - 0.5 * negrasPorMuestra;
        }

        tocando = true;
    }

    const double posicion = ppq + desfase;
    const int patron = numPatronElegido();
    int hecho = 0;
    finMotor = inicio;

    const auto avanzar = [&] (int hasta)
    {
        if (hasta > hecho)
        {
            const double fin = std::max (finMotor, posicion + hasta * negrasPorMuestra);
            tocar (midi, patron, finMotor, posicion + hecho * negrasPorMuestra, fin, negrasPorMuestra, hecho, hasta - hecho);
            finMotor = fin;
            hecho = hasta;
        }
    };

    for (const auto meta : entrada)
    {
        if (meta.numBytes > 3)
            continue;

        const auto mensaje = meta.getMessage();

        if (const int pista = pistaDePad (mensaje); pista >= 0)
        {
            const int muestra = juce::jlimit (0, muestras - 1, meta.samplePosition);
            avanzar (muestra);
            golpear (midi, pista, mensaje.getFloatVelocity(), patron, posicion + muestra * negrasPorMuestra, muestra);
        }
    }

    avanzar (muestras);
    finPpq = ppq + muestras * negrasPorMuestra;
    captura.avanzar (posicion, posicion + muestras * negrasPorMuestra, patron,
                     juce::jlimit (1, motor::maxPasos, patrones[(size_t) patron].numPasos.load (std::memory_order_relaxed)),
                     negrasPorMuestra * getSampleRate());
}

void OchoProcessor::tocarCancion (juce::MidiBuffer& midi, double negrasPorMuestra, int muestras)
{
    int hecho = 0, muestraDeInicio = -1;
    tocando = true;

    const auto avanzar = [&] (int hasta)
    {
        if (hasta <= hecho)
            return;

        const double fin = finMotor + (hasta - hecho) * negrasPorMuestra;

        if (notaActiva >= 0)
            tocar (midi, notaActiva - notaDelPatronA, finMotor, finMotor + 0.5 * negrasPorMuestra, fin,
                   negrasPorMuestra, hecho, hasta - hecho);
        else        // entre secciones, los pads siguen sonando
            reproductor.apagarVencidas (finMotor, fin, [&] (const motor::Nota& n)
            {
                mandar (midi, n, juce::jlimit (hecho, hasta - 1, hecho + (int) std::lround ((n.tiempo - finMotor) / negrasPorMuestra)));
            });

        finMotor = fin;
        hecho = hasta;
    };

    for (const auto meta : entrada)
    {
        if (meta.numBytes > 3)
            continue;

        const auto mensaje = meta.getMessage();
        const int nota = mensaje.getNoteNumber();
        const int muestra = juce::jlimit (0, muestras - 1, meta.samplePosition);

        if (mensaje.isNoteOn() && nota >= notaDelPatronA && nota < notaDelPatronA + numPatrones)
        {
            avanzar (muestra);
            apagarTodo (midi, muestra);
            notaActiva = nota;
            muestraDeInicio = muestra;
            // Media muestra antes: los cortes caen entre muestras y el redondeo no
            // mete el primer golpe de la vuelta siguiente al acabar la nota.
            finMotor = -0.5 * negrasPorMuestra;
            ajustes.compasDeFill = -1;
        }
        else if (mensaje.isNoteOff() && nota == notaActiva && muestra != muestraDeInicio)
        {
            avanzar (muestra);
            apagarTodo (midi, muestra);
            notaActiva = -1;
            pasoActual = -1;
            patronSonando = -1;
        }
        else if (const int pista = pistaDePad (mensaje); pista >= 0)
        {
            avanzar (muestra);
            golpear (midi, pista, mensaje.getFloatVelocity(), notaActiva < 0 ? -1 : notaActiva - notaDelPatronA,
                     finMotor + 0.5 * negrasPorMuestra, muestra);
        }
    }

    avanzar (muestras);
}

void OchoProcessor::tocar (juce::MidiBuffer& midi, int patron, double inicio, double posicion, double fin,
                           double negrasPorMuestra, int primeraMuestra, int muestras)
{
    const auto& elegido = patrones[(size_t) patron];

    if (ajustes.compasDeFill >= 0 && fin >= (double) (ajustes.compasDeFill + 1) * negrasPorCompas + 0.05)
    {
        ajustes.compasDeFill = -1;
        fillPendiente = false;
    }

    if (fillPendiente && ajustes.compasDeFill < 0)
        ajustes.compasDeFill = motor::compasParaFill (posicion);

    reproductor.procesar (elegido, ajustes, inicio, fin, [&] (const motor::Nota& n)
    {
        mandar (midi, n, primeraMuestra + juce::jlimit (0, muestras - 1, (int) std::lround ((n.tiempo - posicion) / negrasPorMuestra)));
    });

    const int numPasos = juce::jlimit (1, motor::maxPasos, elegido.numPasos.load (std::memory_order_relaxed));
    pasoActual = (int) ((std::int64_t) (std::max (0.0, posicion) / motor::negrasPorPaso) % numPasos);
    patronSonando = patron;
}

// La pista que toca este mensaje; -1 = ninguna.
int OchoProcessor::pistaDePad (const juce::MidiMessage& mensaje)
{
    if (! mensaje.isNoteOn())
        return -1;

    if (aprendiendo)
    {
        padTocado = mensaje.getNoteNumber();
        return -1;
    }

    const int sola = captura.solo();        // un pad se colaría en el audio de otra pista

    for (size_t i = 0; i < pads.size(); ++i)
        if (pads[i].load (std::memory_order_relaxed) == mensaje.getNoteNumber())
            return valor (pMute[i]) > 0.5f || (sola >= 0 && sola != (int) i) ? -1 : (int) i;

    if (mensaje.getNoteNumber() < notaDelPatronA)
        padSuelto = true;

    return -1;
}

// Un pad con FL en Play. Al grabar, el golpe va a su paso, y en esta vuelta ese paso ya no
// suena solo: si se le adelantó tantito, se oiría dos veces.
void OchoProcessor::golpear (juce::MidiBuffer& midi, int pista, float fuerza, int patron, double tiempo, int muestra)
{
    auto& suya = ajustes.pistas[(size_t) pista];
    const auto& elegido = patrones[(size_t) (patron < 0 ? numPatronEnPantalla() : patron)];
    const auto emitir = [&] (const motor::Nota& n) { mandar (midi, n, muestra); };
    const auto capa = elegido.leerCapa (pista);
    const float limpia = juce::jmax (0.08f, fuerza);
    reproductor.golpear (ajustes, pista, { tiempo, motor::largoDe (suya.tipo), motor::fuerzaDeCapa (limpia, capa.de < 0 ? 1.0 : capa.fuerza / 100.0) },
                         emitir, capa.afinacion);
    ++toques[(size_t) pista];

    for (int i = 0; i < numPistas; ++i)
        if (const auto otra = elegido.leerCapa (i); otra.de == pista && ! ajustes.pistas[(size_t) i].mute && ! ajustes.pistas[(size_t) i].fuera)
            reproductor.golpear (ajustes, i, { tiempo, motor::largoDe (ajustes.pistas[(size_t) i].tipo), motor::fuerzaDeCapa (limpia, otra.fuerza / 100.0) },
                                 emitir, otra.afinacion);

    // Una capa no tiene golpes propios que grabar: los suyos son los de la otra pista.
    if (! grabando || patron < 0 || capa.de >= 0)
        return;

    suya.saltar = motor::pasoMasCercano (tiempo, suya.swing);
    const Grabado golpe { patron, pista, patrones[(size_t) patron].numPasos.load (std::memory_order_relaxed),
                          motor::fuerzaParaGrabar (ajustes, pista, suya.saltar, fuerza), suya.saltar, tanda };
    cola.write (1).forEach ([&] (int i) { grabados[(size_t) i] = golpe; });
}

void OchoProcessor::processBlockBypassed (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    buffer.clear();
    midi.clear();
    mandarOrdenes (midi, buffer.getNumSamples());
    detener (midi);
    callarPruebas (midi);
    prenderOrdenes (midi);
}

// También van con FL en Stop, para ir probando sonidos. La nota se apaga en otro
// bloque: Omnisphere no obedece si se prende y se apaga en la misma muestra.
void OchoProcessor::mandarOrdenes (juce::MidiBuffer& midi, int muestras)
{
    if (muestras <= 0)
        return;

    if (pedirSalidas.exchange (false))
        for (size_t i = 0; i < salidas.size(); ++i)
            midi.addEvent (juce::MidiMessage::controllerEvent (sonidos::Lista::canalDeSalidas, sonidos::Lista::primerControl + (int) i,
                                                               sonidos::Lista::valorDeSalida (salidas[i])), 0);

    for (size_t i = 0; i < ordenes.size(); ++i)
    {
        auto& orden = mandadas[i];
        const bool hayOtra = ordenes[i].load (std::memory_order_relaxed) >= 0;

        if (orden.lugar >= 0 && (hayOtra || orden.faltan <= 0))
        {
            midi.addEvent (juce::MidiMessage::noteOff (orden.canal(), orden.lugar % 128), 0);
            orden.lugar = -1;
        }

        if (hayOtra)
        {
            if (pruebas[i].suena)
                midi.addEvent (juce::MidiMessage::noteOff ((int) i + 1, pruebas[i].nota), 0);

            orden = { ordenes[i].exchange (-1), largoDeOrden, true };
            pruebas[i] = {};

            if (pedirPrueba[i].exchange (false))
                pruebas[i].faltan = juce::roundToInt (getSampleRate() * esperaDePrueba);
        }

        orden.faltan -= juce::jmin (orden.faltan, muestras);
    }
}

// Al final del bloque, cuando ya se escribió todo lo que se apaga en esa muestra: Omnisphere no
// ve el canal al apagar y, si después de la orden se apaga otra nota con su número, la pierde.
void OchoProcessor::prenderOrdenes (juce::MidiBuffer& midi)
{
    for (auto& orden : mandadas)
        if (std::exchange (orden.porPrender, false))
            midi.addEvent (juce::MidiMessage::noteOn (orden.canal(), orden.lugar % 128, 1.0f), 0);
}

// Con FL en Stop se oyen los pads y el sonido recién puesto.
void OchoProcessor::tocarEnStop (juce::MidiBuffer& midi, int muestras)
{
    int hecho = 0;

    for (int i = 0; i < numPistas; ++i)
        if (pedirGolpe[(size_t) i].exchange (false))
            probarConCapas (midi, i, 0.82f, 0);

    for (const auto meta : entrada)
    {
        if (meta.numBytes > 3)
            continue;

        const auto mensaje = meta.getMessage();

        if (const int pista = pistaDePad (mensaje); pista >= 0)
        {
            const int muestra = juce::jlimit (hecho, juce::jmax (hecho, muestras - 1), meta.samplePosition);
            tocarPruebas (midi, hecho, muestra - hecho);
            hecho = muestra;
            probarConCapas (midi, pista, juce::jmax (0.08f, mensaje.getFloatVelocity()), muestra);
            ++toques[(size_t) pista];
        }
    }

    tocarPruebas (midi, hecho, muestras - hecho);
}

void OchoProcessor::probarConCapas (juce::MidiBuffer& midi, int pista, float fuerza, int muestra)
{
    probar (midi, pista, fuerza, muestra);

    for (int i = 0; i < numPistas; ++i)
        if (capaDePista (i).de == pista && ! silenciada (i))
            probar (midi, i, fuerza, muestra);
}

void OchoProcessor::probar (juce::MidiBuffer& midi, int pista, float fuerza, int muestra)
{
    auto& prueba = pruebas[(size_t) pista];
    const auto capa = capaDePista (pista);

    if (capa.de >= 0)
        fuerza = motor::fuerzaDeCapa (fuerza, capa.fuerza / 100.0);

    if (prueba.suena)
        midi.addEvent (juce::MidiMessage::noteOff (pista + 1, prueba.nota), muestra);

    const double largo = tipoDePista (pista) == motor::Tipo::otro ? largoDePruebaDeOtro : largoDePrueba;
    prueba = { juce::jmax (1, juce::roundToInt (getSampleRate() * largo)),
               juce::jlimit (0, 127, notas[(size_t) pista].load (std::memory_order_relaxed) + capa.afinacion), true };
    midi.addEvent (juce::MidiMessage::noteOn (pista + 1, prueba.nota, fuerza), muestra);
}

void OchoProcessor::tocarPruebas (juce::MidiBuffer& midi, int primeraMuestra, int muestras)
{
    for (int i = 0; i < numPistas; ++i)
    {
        auto& prueba = pruebas[(size_t) i];

        if (prueba.faltan <= 0 || (prueba.faltan -= muestras) > 0)
            continue;

        const int muestra = primeraMuestra + juce::jlimit (0, juce::jmax (0, muestras - 1), muestras + prueba.faltan);

        if (prueba.suena)
        {
            midi.addEvent (juce::MidiMessage::noteOff (i + 1, prueba.nota), muestra);
            prueba = {};
        }
        else
        {
            probar (midi, i, 0.82f, muestra);
        }
    }
}

void OchoProcessor::callarPruebas (juce::MidiBuffer& midi)
{
    for (int i = 0; i < numPistas; ++i)
    {
        if (pruebas[(size_t) i].suena)
            midi.addEvent (juce::MidiMessage::noteOff (i + 1, pruebas[(size_t) i].nota), 0);

        pruebas[(size_t) i] = {};
        pedirGolpe[(size_t) i] = false;
    }
}

void OchoProcessor::apagarTodo (juce::MidiBuffer& midi, int muestra)
{
    reproductor.apagarTodo (0.0, [&] (const motor::Nota& n) { mandar (midi, n, muestra); });

    // Se llama donde el tiempo brinca: los pasos se vuelven a contar.
    ++tanda;
    for (auto& pista : ajustes.pistas)
        pista.saltar = -1;
}

void OchoProcessor::detener (juce::MidiBuffer& midi)
{
    apagarTodo (midi, 0);

    if (ajustes.compasDeFill >= 0)
        fillPendiente = false;

    ajustes.compasDeFill = -1;
    tocando = false;
    notaActiva = -1;
    pasoActual = -1;
    patronSonando = -1;
}

//==============================================================================
void OchoProcessor::avisarCambio()
{
    ++cambios;
    updateHostDisplay (ChangeDetails().withNonParameterStateChanged (true));
}

juce::String OchoProcessor::nombreDePista (int pista) const
{
    const juce::ScopedLock candado (candadoNombres);
    return nombres[(size_t) pista];
}

void OchoProcessor::cambiarNombre (int pista, const juce::String& nombre)
{
    {
        const juce::ScopedLock candado (candadoNombres);
        nombres[(size_t) pista] = nombre;
    }

    avisarCambio();
}

void OchoProcessor::ponerInstrumento (int pista, motor::Tipo tipo)
{
    const auto n = (size_t) pista;
    const bool eraBajo = tipoDePista (pista) == motor::Tipo::bajo;

    // Un bajo va más grave; los demás, en su tono original. Si le puso otra nota, se respeta.
    if (tipo == motor::Tipo::bajo && notas[n] == notaOriginal)
        notas[n] = notaDeBajo;
    else if (eraBajo && tipo != motor::Tipo::bajo && notas[n] == notaDeBajo)
        notas[n] = notaOriginal;

    if (tipo != tipoDePista (pista))
    {
        const juce::ScopedLock candado (candadoNombres);
        puestos[n] = {};        // el sonido que sigue puesto es del instrumento anterior
    }

    tipos[n] = (int) tipo;
    cambiarNombre (pista, nombresDeTipos()[(int) tipo]);
}

void OchoProcessor::cambiarNota (int pista, int nota)
{
    notas[(size_t) pista] = juce::jlimit (0, 127, nota);
    avisarCambio();
}

void OchoProcessor::cerrarPista (int pista, bool cerrada)
{
    cerradas[(size_t) pista] = cerrada;
    avisarCambio();
}

bool OchoProcessor::puedeSerCapa (int pista, int de) const
{
    if (de < 0 || de >= numPistas || de == pista || capaDePista (de).de >= 0)
        return false;

    for (int i = 0; i < numPistas; ++i)
        if (capaDePista (i).de == pista)
            return false;       // ya tiene las suyas

    return true;
}

juce::String OchoProcessor::ponerCapa (int pista, int de)
{
    const int numero = numPatronEnPantalla();
    auto& patron = patrones[(size_t) numero];
    auto capa = patron.leerCapa (pista);
    const auto letra = juce::String::charToString ((juce::juce_wchar) ('A' + numero));

    if (de == capa.de)
        return {};

    if (de >= 0 && ! puedeSerCapa (pista, de))
        return txt ("Una capa no puede llevar otra capa encima. Escoge una pista que no lo sea.");

    guardarEnHistorial (tomarFoto());
    capa.de = de;
    patron.capas[(size_t) pista] = capa.empacar();
    avisarCambio();

    if (de < 0)
        return nombreDePista (pista) + txt (" ya no es capa en el patrón ") + letra + ". Regresaron sus golpes.";

    return nombreDePista (pista) + " es capa de " + nombreDePista (de) + txt (" en el patrón ") + letra
         + txt (": pega junto con cada golpe. Sus propios golpes quedan guardados.");
}

void OchoProcessor::ajustarCapa (int patron, int pista, int fuerza, int afinacion)
{
    auto& suyo = patrones[(size_t) patron];

    if (auto capa = suyo.leerCapa (pista); capa.de >= 0)
    {
        capa.fuerza = fuerza;
        capa.afinacion = afinacion;
        suyo.capas[(size_t) pista] = capa.empacar();
        ++cambios;
    }
}

void OchoProcessor::oirCapa (int pista)
{
    if (const int de = capaDePista (pista).de; de >= 0)
        pedirGolpe[(size_t) de] = true;
}

void OchoProcessor::ponerParametro (const juce::String& idParametro, float valorReal)
{
    if (auto* parametro = parametros.getParameter (idParametro))
    {
        parametro->beginChangeGesture();
        parametro->setValueNotifyingHost (parametro->convertTo0to1 (valorReal));
        parametro->endChangeGesture();
    }
}

int OchoProcessor::asignarPad (int pista, int nota)
{
    int otra = -1;

    for (int i = 0; i < numPistas; ++i)
        if (i != pista && pads[(size_t) i] == nota)
        {
            pads[(size_t) i] = pads[(size_t) pista].load();     // se queda con el que esta deja
            otra = i;
        }

    pads[(size_t) pista] = nota;
    pedirGolpe[(size_t) pista] = true;
    avisarCambio();
    return otra;
}

void OchoProcessor::grabar (bool prendido)
{
    grabando = prendido;

    if (prendido)
        startTimerHz (30);      // funciona aunque la ventana esté cerrada

    ++cambios;
}

void OchoProcessor::timerCallback()
{
    const bool deprisa = grabando || captura.enCurso();

    if (! deprisa && getTimerInterval() < 1000 / vecesPorSegundo)
        startTimerHz (vecesPorSegundo);

    escribirLoGrabado();
    atenderCaptura();

    if (++vueltasDelReloj % (deprisa ? 15 : 1) == 0)
        vigilarLista();
}

// Las pistas que se van a grabar una por una, con dónde cae cada golpe. Cada captura usa otra vuelta del
// azar; con probabilidad, una en la que suenen todas.
std::vector<Captura::Turno> OchoProcessor::turnosPara (int patron, int pasos)
{
    const auto& suyo = patrones[(size_t) patron];
    const double largo = pasos * motor::negrasPorPaso;
    std::vector<Captura::Turno> turnos;
    motor::Ajustes a;
    leerAjustes (a);
    a.repite = pasos;
    bool suenanTodas = false;

    for (int intentos = 0; intentos < 100 && ! suenanTodas; ++intentos)
    {
        a.vuelta = ++vueltaPorCapturar;
        turnos.clear();
        suenanTodas = true;

        for (int i = 0; i < numPistas; ++i)
        {
            bool tiene = false;
            std::vector<double> golpes;
            const int de = suyo.leerCapa (i).de;
            const int cual = de < 0 ? i : de;       // de quién son sus golpes

            for (int s = 0; s < pasos; ++s)
                tiene = tiene || suyo.leer (cual, s).prendido;

            motor::golpes (suyo, a, i, 0.0, largo, [&] (const motor::Golpe& g) { golpes.push_back (g.tiempo / largo); });

            if (! golpes.empty())
                turnos.push_back ({ i, nombreDePista (i), std::move (golpes) });
            else if (tiene && ! a.pistas[(size_t) i].mute && ! a.pistas[(size_t) cual].mute)
                suenanTodas = false;
        }
    }

    return turnos;
}

juce::String OchoProcessor::capturar()
{
    if ((int) valor (pModo) == cancion)
        return txt ("Pon el plugin en Libre para capturar: en Canción solo suena donde hay notas.");

    if (captura.deUnaEnUna())
    {
        captura.cancelar();
        const int patron = numPatronElegido();
        const int pasos = juce::jlimit (1, motor::maxPasos, patrones[(size_t) patron].numPasos.load());
        auto turnos = turnosPara (patron, pasos);

        if (turnos.empty())
            return txt ("Este patrón no tiene golpes que capturar.");

        if (turnos.size() > 1)
            turnos.push_back ({ -1, "Todo junto", {} });

        // Por el Master pasa toda la rola: antes, una vuelta callada para ver que no suene nada más.
        // A la segunda le cree.
        if (captura.hayMaster() && ! captura.seColoOtro())
            turnos.insert (turnos.begin(), { Captura::ninguna, "el silencio", {} });

        captura.pedir (std::move (turnos), patron, pasos, vueltaPorCapturar);
    }
    else
        captura.pedir();

    if (captura.enCurso())
        startTimerHz (30);      // funciona aunque la ventana esté cerrada

    ++cambios;
    return captura.enCurso() ? juce::String() : captura.porQueFallo();
}

// En Libre toca con cada Play, encima del audio que se soltó en el playlist.
void OchoProcessor::callarPorElAudio()
{
    if ((int) valor (pModo) == cancion)
        return;

    auto& modo = *parametros.getParameter ("modo");
    modo.beginChangeGesture();
    modo.setValueNotifyingHost (modo.convertTo0to1 ((float) cancion));
    modo.endChangeGesture();
    ++cambios;
}

void OchoProcessor::atenderCaptura()
{
    if (captura.enCurso() && (int) valor (pModo) == cancion)
    {
        captura.cancelar();
        ++cambios;
    }

    if (captura.atender (juce::Time::getMillisecondCounter()))
        ++cambios;
}

void OchoProcessor::sonarPronto()
{
    int antes = callado;
    silencio.compare_exchange_strong (antes, porSonar);
}

void OchoProcessor::dejarDeCallar()
{
    int antes = callado;
    silencio.compare_exchange_strong (antes, sonando);
}

// Funciona con la ventana cerrada: FL la cierra al ir a Omnisphere.
void OchoProcessor::vigilarLista()
{
    if (listaDeSonidos()->cuantos() == 0)
        return;

    const bool laLeyo = omnisphereLeyoLaLista();

    if (silencio == callado && laLeyo)
        sonarPronto();

    const auto leida = laLeyo ? sonidos::archivoDeLista (carpetaDeOmnisphere).getLastAccessTime().toMilliseconds() : 0;
    const auto vista = lecturaVista.exchange (leida);

    // Medio segundo de margen: la hora de la nota es la de su bloque.
    if (vista >= 0 && leida > vista && ultimaNota >= leida - 500)
    {
        enDuda = true;
        ++cambios;
    }
}

void OchoProcessor::escribirLoGrabado()
{
    bool cambio = false;
    cola.read (cola.getNumReady()).forEach ([&] (int i) { cambio = escribirGolpe (grabados[(size_t) i]) || cambio; });

    if (cambio)
        avisarCambio();
}

bool OchoProcessor::escribirGolpe (const Grabado& golpe)
{
    auto& patron = patrones[(size_t) golpe.patron];
    const int s = (int) (golpe.paso % golpe.numPasos);
    const auto numero = golpe.paso / golpe.numPasos;
    const auto antes = patron.leer (golpe.pista, s);
    auto nuevo = antes.prendido ? antes : motor::Paso();     // si ya había uno, solo cambia su fuerza
    nuevo.prendido = true;

    // Un pad a veces manda dos golpes seguidos, el segundo casi sin fuerza: si caen en el
    // mismo paso, se queda la del más fuerte.
    auto& ultimo = ultimos[(size_t) golpe.pista];
    const bool doble = antes.prendido && ultimo.paso == golpe.paso && ultimo.patron == golpe.patron && ultimo.tanda == golpe.tanda;
    nuevo.fuerza = doble ? juce::jmax (antes.fuerza, golpe.fuerza) : golpe.fuerza;
    ultimo = golpe;

    if (nuevo.empacar() == antes.empacar())
        return false;

    auto& vuelta = vueltas[(size_t) golpe.pista];

    if (vuelta.patron != golpe.patron || vuelta.numero != numero || vuelta.tanda != golpe.tanda)
    {
        auto foto = tomarFoto (golpe.patron);
        foto.soloPista = golpe.pista;
        guardarEnHistorial (foto);
        vuelta = { golpe.patron, numero, golpe.tanda };
    }

    // Un tresillo tapa el paso que le sigue: ahí el golpe nuevo no sonaría.
    if (s % motor::pasosPorCompas > 0)
        if (auto previo = patron.leer (golpe.pista, s - 1); previo.redoble == motor::Redoble::tresillo)
        {
            previo.redoble = motor::Redoble::doble;
            patron.escribir (golpe.pista, s - 1, previo);
        }

    patron.escribir (golpe.pista, s, nuevo);
    return true;
}

OchoProcessor::Foto OchoProcessor::tomarFoto (int numero) const
{
    Foto foto;
    foto.patron = numero;
    const auto& patron = patrones[(size_t) foto.patron];
    foto.numPasos = patron.numPasos;
    foto.lleno = true;

    for (size_t i = 0; i < foto.swing.size(); ++i)
    {
        foto.swing[i] = valor (pSwing[i]);
        foto.dinamica[i] = valor (pDinamica[i]);
        foto.sonidos[i] = sonidoDePista ((int) i);
    }

    for (size_t i = 0; i < foto.pasos.size(); ++i)
        for (size_t s = 0; s < foto.pasos[i].size(); ++s)
            foto.pasos[i][s] = patron.pasos[i][s];

    for (size_t i = 0; i < foto.capas.size(); ++i)
        foto.capas[i] = patron.capas[i];

    return foto;
}

void OchoProcessor::ponerFoto (const Foto& foto, int numero)
{
    auto& patron = patrones[(size_t) numero];
    patron.numPasos = foto.numPasos;

    for (size_t i = 0; i < foto.pasos.size(); ++i)
        for (size_t s = 0; s < foto.pasos[i].size(); ++s)
            patron.pasos[i][s] = foto.pasos[i][s];

    for (size_t i = 0; i < foto.capas.size(); ++i)
        patron.capas[i] = foto.capas[i];

    avisarCambio();
}

void OchoProcessor::guardarEnHistorial (const Foto& foto)
{
    if (historial.size() >= 40)
        historial.erase (historial.begin());

    historial.push_back (foto);

    if (foto.soloPista < 0)
        vueltas = {};       // lo que se grabe después se deshace aparte
}

void OchoProcessor::copiarPatron()      { copia = tomarFoto(); }

void OchoProcessor::pegarPatron()
{
    if (copia.lleno)
    {
        guardarEnHistorial (tomarFoto());
        ponerFoto (copia, numPatronEnPantalla());
    }
}

void OchoProcessor::limpiarPatron()
{
    const auto actual = tomarFoto();
    bool hayGolpes = false;

    for (const auto& pista : actual.pasos)
        for (const auto paso : pista)
            hayGolpes = hayGolpes || motor::Paso::desempacar (paso).prendido;

    if (! hayGolpes)
        return;

    guardarEnHistorial (actual);
    Foto vacio;
    vacio.numPasos = actual.numPasos;
    vacio.capas = actual.capas;     // son de sonido, no golpes
    ponerFoto (vacio, actual.patron);
}

juce::String OchoProcessor::deshacer()
{
    escribirLoGrabado();        // lo que se acaba de tocar también cuenta

    if (historial.empty())
        return {};

    if (historial.back().soloSonidos && porAbrir)
        return txt (abreLaLista);

    const auto anterior = historial.back();
    historial.pop_back();
    vueltas = {};

    if (anterior.soloSonidos)
        return regresarSonidos (anterior);

    // Enseña el patrón que regresa, por si ya estaba viendo otro.
    seguido = -1;
    ponerParametro ("patron", (float) anterior.patron);

    if (anterior.soloPista >= 0)
    {
        auto actual = tomarFoto (anterior.patron);
        actual.pasos[(size_t) anterior.soloPista] = anterior.pasos[(size_t) anterior.soloPista];
        ponerFoto (actual, anterior.patron);
        return txt ("Se quitó lo último que grabaste en ") + nombreDePista (anterior.soloPista) + ".";
    }

    if (anterior.genero != Foto::mismoGenero)
        generoElegido = anterior.genero;

    if (anterior.regresaAjustes)
        for (int i = 0; i < numPistas; ++i)
        {
            ponerParametro (id ("swing", i), anterior.swing[(size_t) i]);
            ponerParametro (id ("dinamica", i), anterior.dinamica[(size_t) i]);
        }

    ponerFoto (anterior, anterior.patron);
    return {};
}

//==============================================================================
void OchoProcessor::buscarOmnisphere (const juce::File& normal)
{
    const auto guardada = carpetaEscogida.loadFileAsString().trim();
    carpetaDeOmnisphere = sonidos::buscarCarpeta (normal, juce::File::isAbsolutePath (guardada) ? juce::File (guardada) : juce::File());
    todosLosSonidos.clear();
}

juce::String OchoProcessor::usarCarpeta (const juce::File& escogida)
{
    const auto encontrada = sonidos::carpetaDesde (escogida);

    if (encontrada == juce::File())
        return txt ("Ahí no están los sonidos de Omnisphere. Escoge la carpeta STEAM.");

    carpetaDeOmnisphere = encontrada;
    todosLosSonidos.clear();

    // Es de la PC y no de la rola: vale para todas.
    if (! carpetaEscogida.getParentDirectory().createDirectory() || ! carpetaEscogida.replaceWithText (encontrada.getFullPathName()))
        return txt ("Ya la encontré, pero no se pudo guardar: la próxima vez hay que escogerla otra vez.");

    return {};
}

const sonidos::Catalogo& OchoProcessor::catalogo()
{
    if (todosLosSonidos.empty())
        todosLosSonidos = sonidos::leerCatalogo (carpetaDeOmnisphere);

    return todosLosSonidos;
}

std::shared_ptr<const sonidos::Lista> OchoProcessor::listaDeSonidos() const
{
    const juce::ScopedLock candado (candadoNombres);
    return listaActual;
}

juce::StringArray OchoProcessor::libreriasElegidas() const
{
    const juce::ScopedLock candado (candadoNombres);
    return elegidas;
}

void OchoProcessor::elegirLibrerias (const juce::StringArray& cuales)
{
    {
        const juce::ScopedLock candado (candadoNombres);
        elegidas = cuales;
    }

    avisarCambio();
}

juce::String OchoProcessor::libreriaDe (const sonidos::Sonido& sonido) const
{
    const auto cuales = libreriasElegidas();

    if (! cuales.contains (sonido.libreria))
        for (const auto& cual : cuales)
            if (sonido.vieneEn (cual))
                return cual;

    return sonido.libreria;
}

void OchoProcessor::dejarDeEstrenar()
{
    if (estrenando.exchange (false))
        avisarCambio();
}

sonidos::Sonido OchoProcessor::sonidoDePista (int pista) const
{
    const juce::ScopedLock candado (candadoNombres);
    return puestos[(size_t) pista];
}

sonidos::Tipos OchoProcessor::tiposDePistas() const
{
    sonidos::Tipos t {};
    for (int i = 0; i < numPistas; ++i)
        t[(size_t) i] = tipoDePista (i);
    return t;
}

bool OchoProcessor::tieneSonidos (int pista) const
{
    const auto actual = listaDeSonidos();
    return actual->tipos[(size_t) pista] == tipoDePista (pista) && ! actual->pistas[(size_t) pista].empty();
}

bool OchoProcessor::haySonidos (int pista) const
{
    return ! candidatos (*listaDeSonidos(), pista).empty();
}

juce::StringArray OchoProcessor::loQueFalta (int pista) const
{
    const auto actual = listaDeSonidos();
    const auto tipo = tipoDePista (pista);

    if (actual->cuantos() == 0 || actual->tipos[(size_t) pista] != tipo)
        return { nombresDeTipos()[(int) tipo] };

    juce::StringArray librerias;

    for (const auto& cual : libreriasElegidas())
        if (! actual->trae (pista, cual))
            librerias.add (actual->librerias.contains (cual) ? cual + " (Otro)" : cual);

    return librerias;
}

juce::StringArray OchoProcessor::loQueFalta() const
{
    juce::StringArray todo;

    for (int i = 0; i < numPistas; ++i)
        for (const auto& falta : loQueFalta (i))
            todo.addIfNotAlreadyThere (falta);

    return todo;
}

bool OchoProcessor::faltanLosPasos() const
{
    bool faltan = false;

    for (int i = 0; i < numPistas; ++i)
    {
        if (pistaCerrada (i))
            continue;

        if (! porAbrir && haySonidos (i))
            return false;

        faltan = faltan || porAbrir || ! loQueFalta (i).isEmpty();
    }

    return faltan;
}

bool OchoProcessor::escribirLista (const sonidos::Lista& cual)
{
    const auto archivo = sonidos::archivoDeLista (carpetaDeOmnisphere);

    archivo.getParentDirectory().createDirectory();     // en otra PC puede no estar

    if (! archivo.replaceWithText (cual.texto(), false, false, "\n"))
        return false;

    listaEscrita = archivo.getLastModificationTime().toMilliseconds();
    lecturaVista = 0;
    enDuda = false;
    return true;
}

bool OchoProcessor::omnisphereLeyoLaLista() const
{
    const auto archivo = sonidos::archivoDeLista (carpetaDeOmnisphere);
    const auto escrita = archivo.getLastModificationTime().toMilliseconds();
    return escrita == listaEscrita && archivo.getLastAccessTime().toMilliseconds() > escrita + 2000;
}

void OchoProcessor::reponerLista()
{
    if (porAbrir && sonidos::archivoDeLista (carpetaDeOmnisphere).getLastModificationTime().toMilliseconds() != listaEscrita)
        escribirLista (*listaDeSonidos());
}

juce::String OchoProcessor::hacerLista()
{
    if (porAbrir && omnisphereLeyoLaLista())
        yaAbrioLista();

    const auto actual = listaDeSonidos();
    std::shared_ptr<const sonidos::Lista> abierta;      // la que Omnisphere trae, si se sabe

    {
        const juce::ScopedLock candado (candadoNombres);
        abierta = porAbrir ? listaDeAntes : listaActual;
    }

    const auto nueva = std::make_shared<const sonidos::Lista> (sonidos::armarLista (catalogo(), libreriasElegidas(), tiposDePistas(),
                                                                                    abierta != nullptr ? *abierta : *actual));

    if (catalogo().empty())
        return txt ("No aparecen las librerías de Omnisphere en ") + carpetaDeOmnisphere.getFullPathName();

    if (nueva->cuantos() == 0)      // todas sus pistas son de Otro
        return txt ("Escoge al menos una librería.");

    if (! escribirLista (*nueva))
        return txt ("No se pudo guardar la lista en ") + sonidos::archivoDeLista (carpetaDeOmnisphere).getParentDirectory().getFullPathName();

    const bool distinta = abierta == nullptr || nueva->texto() != abierta->texto();

    {
        const juce::ScopedLock candado (candadoNombres);
        listaDeAntes = distinta ? abierta : nullptr;
        listaActual = nueva;
    }

    porAbrir = distinta;
    avisarCambio();
    return {};
}

// Un Omnisphere nuevo saca todo por OUT A: aquí se entera de por dónde va cada pista.
void OchoProcessor::yaAbrioLista()
{
    {
        const juce::ScopedLock candado (candadoNombres);
        listaDeAntes = nullptr;
    }

    porAbrir = false;
    enDuda = false;
    pedirSalidas = true;
    sonarPronto();
    avisarCambio();
}

bool OchoProcessor::dejarLaDeAntes()
{
    ponerAlAbrir = false;

    {
        const juce::ScopedLock candado (candadoNombres);

        if (! porAbrir || listaDeAntes == nullptr || listaDeAntes->cuantos() == 0)
            return false;

        listaActual = std::exchange (listaDeAntes, nullptr);
    }

    porAbrir = false;
    avisarCambio();
    return true;
}

bool OchoProcessor::salenJuntas() const
{
    return std::all_of (salidas.begin(), salidas.end(), [this] (const auto& salida) { return salida.load() == salidas[0].load(); });
}

juce::String OchoProcessor::mandarAlMixer (int pista, int salida)
{
    if (! puedeCambiarSalidas())
        return txt (abreLaLista);

    const bool juntas = salenJuntas();
    salidas[(size_t) pista] = juce::jlimit (0, sonidos::Lista::numSalidas - 1, salida);
    pedirSalidas = true;
    avisarCambio();

    juce::StringArray junto;
    for (int i = 0; i < numPistas; ++i)
        if (i != pista && salidaDePista (i) == salidaDePista (pista))
            junto.add (nombreDePista (i));

    return nombreDePista (pista) + " sale por el canal " + juce::String (canalDelMixer (salidaDePista (pista))) + " del Mixer"
         + (junto.isEmpty() ? juce::String() : ", junto con " + junto.joinIntoString (", ")) + "."
         + (juntas && ! salenJuntas() ? comoSepararlas : "");
}

juce::String OchoProcessor::repartirEnElMixer()
{
    if (! puedeCambiarSalidas())
        return txt (abreLaLista);

    const bool juntas = salenJuntas();

    for (int i = 0; i < numPistas; ++i)
        salidas[(size_t) i] = i;

    pedirSalidas = true;
    avisarCambio();
    return "Cada pista sale por su propio canal del Mixer, del " + juce::String (canalDelMixer (0)) + " al "
         + juce::String (canalDelMixer (numPistas - 1)) + "." + (juntas ? comoSepararlas : "");
}

void OchoProcessor::ponerCanalDeOmnisphere (int canal)
{
    canalDeOmnisphere = juce::jmax (0, canal);
    avisarCambio();
}

// Los de su instrumento que están en la lista, de las librerías escogidas.
std::vector<int> OchoProcessor::candidatos (const sonidos::Lista& actual, int pista) const
{
    std::vector<int> indices;
    const auto cuales = libreriasElegidas();
    const auto& suyos = actual.pistas[(size_t) pista];

    if (tieneSonidos (pista))
        for (size_t n = 0; n < suyos.size(); ++n)
            if (std::any_of (cuales.begin(), cuales.end(), [&] (const auto& cual) { return suyos[n].vieneEn (cual); }))
                indices.push_back ((int) n);

    return indices;
}

void OchoProcessor::mandarSonido (const sonidos::Lista& actual, int pista, int indice, bool probar)
{
    const auto n = (size_t) pista;

    {
        const juce::ScopedLock candado (candadoNombres);
        puestos[n] = actual.pistas[n][(size_t) indice];
    }

    pedirPrueba[n] = probar;
    ordenes[n] = actual.lugar (pista, indice);
}

juce::String OchoProcessor::escogerSonido (int pista, int indice)
{
    const auto actual = listaDeSonidos();
    const auto indices = candidatos (*actual, pista);
    const auto& suyos = actual->pistas[(size_t) pista];

    if (! tieneSonidos (pista) || indice < 0 || indice >= (int) suyos.size())
        return {};

    if (porAbrir)
        return txt (abreLaLista);

    mandarSonido (*actual, pista, indice, true);
    avisarCambio();

    const auto& sonido = suyos[(size_t) indice];
    const auto lugar = std::find (indices.begin(), indices.end(), indice);
    auto mensaje = nombreDePista (pista) + ": " + sonido.corto() + ", " + libreriaDe (sonido);

    if (lugar != indices.end())
        mensaje += " (" + juce::String ((int) (lugar - indices.begin()) + 1) + " de " + juce::String ((int) indices.size()) + ")";

    return mensaje + ".";
}

juce::String OchoProcessor::cambiarSonido (int pista, int saltos)
{
    const auto actual = listaDeSonidos();
    const auto indices = candidatos (*actual, pista);

    if (indices.empty())
        return txt ("Tus librerías no traen ") + nombreDePista (pista) + txt (". Escoge otra en Librerías.");

    // El puesto puede ser de otra librería: sigue el más cercano en la lista.
    const int ahora = actual->buscar (pista, sonidoDePista (pista));

    if (saltos > 0)
    {
        const auto sigue = std::upper_bound (indices.begin(), indices.end(), ahora);
        return escogerSonido (pista, sigue == indices.end() ? indices.front() : *sigue);
    }

    const auto sigue = std::lower_bound (indices.begin(), indices.end(), ahora);
    return escogerSonido (pista, sigue == indices.begin() ? indices.back() : *std::prev (sigue));
}

// Cada clic saca el kit de una sola de las librerías escogidas, para que combine; lo que ella
// no trae sale de las demás.
juce::String OchoProcessor::nuevosSonidos (juce::Random& azar)
{
    if (cuantasCerradas() == numPistas)
        return txt ("Todas las pistas tienen candado. Abre alguna para cambiar su sonido.");

    if (porAbrir)
        return txt (abreLaLista);

    const auto actual = listaDeSonidos();
    const auto cuales = libreriasElegidas();
    std::array<std::vector<int>, motor::numPistas> opciones;
    std::array<juce::StringArray, motor::numPistas> suyas;      // las librerías que tienen algo para cada una
    juce::StringArray votos, acompanan, iguales;                // una por cada pista que puede cambiar
    bool regresan = true;

    for (int i = 0; i < numPistas; ++i)
    {
        if (pistaCerrada (i))
            continue;

        const auto puesto = sonidoDePista (i);

        for (const int n : candidatos (*actual, i))
        {
            const auto& sonido = actual->pistas[(size_t) i][(size_t) n];

            if (sonido.suenaIgual (puesto))
                continue;

            opciones[(size_t) i].push_back (n);

            for (const auto& cual : cuales)
                if (sonido.vieneEn (cual))
                    suyas[(size_t) i].addIfNotAlreadyThere (cual);
        }

        (sinGenero (tipoDePista (i)) ? acompanan : votos).addArray (suyas[(size_t) i]);

        if (opciones[(size_t) i].empty())
            iguales.add (nombreDePista (i));
        else
            regresan = regresan && puesto.nombre.isNotEmpty();
    }

    const auto conBateria = votos;

    if (votos.isEmpty())
        votos = acompanan;

    if (votos.isEmpty())
        return txt ("No hay otros sonidos para las pistas sin candado. Escoge otra librería en Librerías.");

    auto anterior = tomarFoto();
    anterior.soloSonidos = true;
    const auto libreria = votos[azar.nextInt (votos.size())];
    bool deOtras = false;

    for (int i = 0; i < numPistas; ++i)
    {
        const auto& todas = opciones[(size_t) i];

        if (todas.empty())
            continue;

        // El bajo y los demás que no son del kit salen también de las librerías que no traen
        // batería: si no, escogerlas no serviría de nada.
        auto cual = libreria;

        if (sinGenero (tipoDePista (i)))
        {
            juce::StringArray pueden;
            for (const auto& suya : suyas[(size_t) i])
                if (suya == libreria || ! conBateria.contains (suya))
                    pueden.add (suya);

            if (! pueden.isEmpty())
                cual = pueden[azar.nextInt (pueden.size())];
        }

        std::vector<int> deElla;

        for (const int n : todas)
            if (actual->pistas[(size_t) i][(size_t) n].vieneEn (cual))
                deElla.push_back (n);

        deOtras = deOtras || deElla.empty() || cual != libreria;
        const auto& donde = deElla.empty() ? todas : deElla;
        mandarSonido (*actual, i, donde[(size_t) azar.nextInt ((int) donde.size())], false);
    }

    guardarEnHistorial (anterior);
    avisarCambio();
    auto mensaje = "Sonidos nuevos de " + libreria + (deOtras ? " y otras." : ".");

    if (regresan)       // los que ya traía Omnisphere no los conoce el plugin
        mensaje += " Con Deshacer regresan los anteriores.";

    if (! iguales.isEmpty())
        mensaje += txt (" Se quedaron igual: ") + iguales.joinIntoString (", ") + ".";

    return mensaje;
}

juce::String OchoProcessor::regresarSonidos (const Foto& anterior)
{
    const auto actual = listaDeSonidos();
    juce::StringArray perdidos;

    for (int i = 0; i < numPistas; ++i)
    {
        const auto n = (size_t) i;

        if (anterior.sonidos[n].es (sonidoDePista (i)))
            continue;

        if (const int donde = actual->buscar (i, anterior.sonidos[n]); tieneSonidos (i) && donde >= 0)
            mandarSonido (*actual, i, donde, false);
        else
            perdidos.add (nombreDePista (i));
    }

    avisarCambio();
    return perdidos.isEmpty() ? juce::String()
                              : txt ("El plugin no conoce el sonido que traían antes: ") + perdidos.joinIntoString (", ") + txt (". Escógelo en Omnisphere.");
}

//==============================================================================
juce::Array<juce::File> OchoProcessor::patronesGuardados() const
{
    auto archivos = carpetaDePatrones.findChildFiles (juce::File::findFiles, false, "*.json");
    std::sort (archivos.begin(), archivos.end(), [] (const juce::File& a, const juce::File& b)
    {
        return a.getFileNameWithoutExtension().compareNatural (b.getFileNameWithoutExtension()) < 0;
    });
    return archivos;
}

juce::String OchoProcessor::guardarEnBiblioteca (const juce::String& nombre)
{
    const auto limpio = juce::File::createLegalFileName (nombre.trim()).trim();

    if (limpio.isEmpty())
        return txt ("Escribe un nombre para guardarlo.");

    const auto foto = tomarFoto();
    juce::Array<juce::var> pistas;

    for (int i = 0; i < numPistas; ++i)
    {
        juce::Array<juce::var> pasos;

        for (int s = 0; s < foto.numPasos; ++s)
        {
            const auto paso = motor::Paso::desempacar (foto.pasos[(size_t) i][(size_t) s]);

            if (! paso.prendido)
                continue;

            auto* objeto = new juce::DynamicObject();
            objeto->setProperty ("paso", s + 1);
            objeto->setProperty ("fuerza", paso.fuerza);
            objeto->setProperty ("probabilidad", paso.probabilidad);
            objeto->setProperty ("redoble", (int) paso.redoble);
            pasos.add (juce::var (objeto));
        }

        const auto capa = patrones[(size_t) foto.patron].leerCapa (i);

        if (pasos.isEmpty() && capa.de < 0)
            continue;

        auto* pista = new juce::DynamicObject();
        pista->setProperty ("nombre", nombreDePista (i));
        pista->setProperty ("tipo", nombresDeTipos()[(int) tipoDePista (i)]);
        pista->setProperty ("numero", i + 1);
        pista->setProperty ("swing", juce::roundToInt (valor (pSwing[(size_t) i])));
        pista->setProperty ("dinamica", nombresDeDinamicas()[(int) valor (pDinamica[(size_t) i])]);
        pista->setProperty ("pasos", pasos);

        if (capa.de >= 0)
        {
            pista->setProperty ("capaDe", capa.de + 1);
            pista->setProperty ("capaFuerza", capa.fuerza);
            pista->setProperty ("capaAfinacion", capa.afinacion);
        }

        pistas.add (juce::var (pista));
    }

    bool hayGolpes = false;
    for (const auto& pista : pistas)
        hayGolpes = hayGolpes || pista["pasos"].size() > 0;

    if (! hayGolpes)
        return txt ("El patrón está vacío: no hay nada que guardar.");

    auto* raiz = new juce::DynamicObject();
    const juce::var contenido (raiz);
    raiz->setProperty ("version", 1);
    raiz->setProperty ("compases", foto.numPasos / motor::pasosPorCompas);
    raiz->setProperty ("pistas", pistas);

    // Si ya hay uno con ese nombre, se guarda aparte: nunca encima.
    const auto archivo = carpetaDePatrones.getChildFile (limpio + ".json").getNonexistentSibling();

    if (carpetaDePatrones.createDirectory().failed() || ! archivo.replaceWithText (juce::JSON::toString (contenido)))
        return txt ("No se pudo guardar en ") + carpetaDePatrones.getFullPathName();

    return txt ("Guardado en la biblioteca: ") + archivo.getFileNameWithoutExtension();
}

juce::String OchoProcessor::cargarDeBiblioteca (const juce::File& archivo)
{
    const auto nombre = archivo.getFileNameWithoutExtension();
    const auto contenido = archivo.getSize() < 1024 * 1024 ? juce::JSON::parse (archivo.loadFileAsString()) : juce::var();
    const int compases = contenido["compases"];
    const auto* pistas = contenido["pistas"].getArray();

    if (pistas == nullptr || (compases != 1 && compases != 2 && compases != 4))
        return txt ("No se pudo leer: ") + nombre;

    struct Ajuste { int pista; float swing; int dinamica; };
    Foto nueva;
    nueva.numPasos = compases * motor::pasosPorCompas;
    std::vector<Ajuste> cambian;
    std::array<bool, motor::numPistas> usadas {};
    juce::StringArray sinPista;
    bool hayGolpes = false;

    // Primero las que siguen en su lugar; luego las demás buscan otra de su tipo.
    std::vector<int> destinos ((size_t) pistas->size(), -1);

    for (const bool enSuLugar : { true, false })
        for (int n = 0; n < pistas->size(); ++n)
        {
            const auto& guardada = pistas->getReference (n);
            const int tipo = nombresDeTipos().indexOf (guardada["tipo"].toString());

            for (int i = 0; i < numPistas && destinos[(size_t) n] < 0; ++i)
            {
                const bool mismoLugar = (int) guardada["numero"] == i + 1;
                // "Otro" no dice qué sonido es: solo vale en su mismo lugar.
                if (! usadas[(size_t) i] && (int) tipoDePista (i) == tipo && (mismoLugar || (! enSuLugar && tipo > 0)))
                {
                    destinos[(size_t) n] = i;
                    usadas[(size_t) i] = true;
                }
            }
        }

    for (int n = 0; n < pistas->size(); ++n)
    {
        const auto& guardada = pistas->getReference (n);
        const auto* pasos = guardada["pasos"].getArray();
        const int destino = destinos[(size_t) n];

        if (pasos == nullptr)
            continue;

        if (destino < 0)
        {
            sinPista.add (guardada["nombre"].toString());
            continue;
        }

        for (const auto& guardado : *pasos)
        {
            const int s = (int) guardado["paso"] - 1;

            if (s < 0 || s >= nueva.numPasos)
                continue;

            motor::Paso paso;
            paso.prendido = true;
            paso.fuerza = juce::jlimit (5, 100, (int) guardado["fuerza"]);
            paso.probabilidad = juce::jlimit (0, 100, (int) guardado["probabilidad"]);
            paso.redoble = (motor::Redoble) juce::jlimit (0, 2, (int) guardado["redoble"]);
            nueva.pasos[(size_t) destino][(size_t) s] = paso.empacar();
            hayGolpes = true;
        }

        cambian.push_back ({ destino, juce::jlimit (0.0f, 60.0f, (float) (double) guardada["swing"]),
                             juce::jmax (0, nombresDeDinamicas().indexOf (guardada["dinamica"].toString())) });

        // La pista a la que acompaña puede haber cambiado de lugar.
        for (int m = 0; m < pistas->size(); ++m)
            if (const int de = destinos[(size_t) m]; de >= 0 && de != destino && (int) guardada["capaDe"] > 0
                                                     && pistas->getReference (m)["numero"].equals (guardada["capaDe"]))
                nueva.capas[(size_t) destino] = motor::Capa { de, guardada["capaFuerza"], guardada["capaAfinacion"] }.empacar();
    }

    if (! hayGolpes)
        return sinPista.isEmpty() ? txt ("Ese patrón está vacío: ") + nombre
                                  : txt ("No se cargó. No tienes pista para: ") + sinPista.joinIntoString (", ");

    auto anterior = tomarFoto();
    anterior.regresaAjustes = true;
    guardarEnHistorial (anterior);

    for (const auto& ajuste : cambian)
    {
        ponerParametro (id ("swing", ajuste.pista), ajuste.swing);
        ponerParametro (id ("dinamica", ajuste.pista), (float) ajuste.dinamica);
    }

    ponerFoto (nueva, anterior.patron);
    auto mensaje = nombre + txt (" en el patrón ") + juce::String::charToString ((juce::juce_wchar) ('A' + anterior.patron)) + ".";

    if (! sinPista.isEmpty())
        mensaje += txt (" Se quedó sin pista: ") + sinPista.joinIntoString (", ") + ".";

    return mensaje;
}

//==============================================================================
juce::StringArray OchoProcessor::nombresDeGeneros() const
{
    juce::StringArray lista;

    if (const auto* todos = generos["generos"].getArray())
        for (const auto& genero : *todos)
            lista.add (genero["nombre"].toString());

    return lista;
}

void OchoProcessor::elegirCualquierGenero()
{
    generoElegido = -1;
    avisarCambio();
}

OchoProcessor::Foto OchoProcessor::armarGenero (int indice, bool conAjustes, juce::StringArray& sinPista)
{
    Foto nueva;
    const auto genero = generos["generos"][indice];
    const auto* sonidos = genero["pistas"].getDynamicObject();

    if (sonidos == nullptr)
        return nueva;

    const auto nombre = genero["nombre"].toString();
    const auto swing = (float) (double) genero["swing"];
    const auto dinamicaDeHats = nombre == "Trap" || nombre == "Drill" ? motor::Dinamica::rebote
                                                                       : motor::Dinamica::acentos;

    // A todas, también a las que el género no usa: que no quede swing del anterior.
    if (conAjustes)
        for (int i = 0; i < numPistas; ++i)
            if (! pistaCerrada (i))
                ponerParametro (id ("swing", i), swing);

    for (const auto& sonido : sonidos->getProperties())
    {
        auto tipo = tipoDeSonido (sonido.name.toString());
        const bool esRim = sonido.name.toString() == "Rim";

        if (esRim)
            tipo = tipoDeSonido (genero.isObject() ? generos["rim"][juce::Identifier (nombre)].toString() : juce::String());

        int pista = 0;

        while (pista < numPistas && (tipo == motor::Tipo::otro || tipoDePista (pista) != tipo))
            ++pista;

        if (pista == numPistas)
        {
            sinPista.add (sonido.name.toString());
            continue;
        }

        const auto pasos = sonido.value.toString();

        for (int s = 0; s < juce::jmin (motor::maxPasos, pasos.length()); ++s)
        {
            for (const auto& simbolo : *generos["simbolos"].getArray())
            {
                if (simbolo["simbolo"].toString()[0] != pasos[s])
                    continue;

                const int golpes = simbolo["golpes"];
                motor::Paso paso;
                paso.prendido = true;
                paso.fuerza = juce::roundToInt ((double) simbolo["fuerza"] * 100.0);
                paso.redoble = golpes == 3 ? motor::Redoble::tresillo
                             : golpes == 2 ? motor::Redoble::doble : motor::Redoble::ninguno;
                nueva.pasos[(size_t) pista][(size_t) s] = paso.empacar();
            }
        }

        if (! conAjustes || pistaCerrada (pista))
            continue;

        const bool varia = esRim || tipo == motor::Tipo::hatCerrado || tipo == motor::Tipo::hatAbierto
                        || tipo == motor::Tipo::percusion;
        ponerParametro (id ("dinamica", pista), (float) (int) (varia ? dinamicaDeHats : motor::Dinamica::plana));
    }

    nueva.lleno = true;
    return nueva;
}

int OchoProcessor::cuantasCerradas() const
{
    int n = 0;
    for (const auto& cerrada : cerradas)
        n += cerrada ? 1 : 0;
    return n;
}

// Lo que ningún género trae se queda como estaba, repetido si el patrón creció.
void OchoProcessor::conservarSinGenero (Foto& nueva, const Foto& anterior) const
{
    for (int i = 0; i < numPistas; ++i)
        if (sinGenero (tipoDePista (i)) && ! pistaCerrada (i))
            for (size_t s = 0; s < (size_t) motor::maxPasos; ++s)
                nueva.pasos[(size_t) i][s] = anterior.pasos[(size_t) i][s % (size_t) anterior.numPasos];
}

// Regresa a las pistas con candado los golpes que tenían.
void OchoProcessor::respetarCandados (Foto& nueva, const Foto& anterior) const
{
    using motor::Paso;

    for (int i = 0; i < numPistas; ++i)
        if (pistaCerrada (i))
            nueva.pasos[(size_t) i] = anterior.pasos[(size_t) i];

    // El hat abierto y el cerrado no suenan a la vez: cede el que no tiene candado.
    for (int i = 0; i < numPistas; ++i)
        for (int j = 0; j < numPistas; ++j)
        {
            const auto a = tipoDePista (i), b = tipoDePista (j);
            const bool sonHats = (a == motor::Tipo::hatCerrado && b == motor::Tipo::hatAbierto)
                              || (a == motor::Tipo::hatAbierto && b == motor::Tipo::hatCerrado);

            if (sonHats && pistaCerrada (i) && ! pistaCerrada (j))
                for (size_t s = 0; s < (size_t) motor::maxPasos; ++s)
                    if (Paso::desempacar (nueva.pasos[(size_t) i][s]).prendido)
                        nueva.pasos[(size_t) j][s] = 0u;
        }
}

// Una capa no pierde los golpes que tiene guardados. Si el género le daba a ella los golpes y a la
// pista que acompaña ninguno (un clap sin tarola), se los pasa: si no, no sonaría ninguna de las dos.
void OchoProcessor::respetarCapas (Foto& nueva, const Foto& anterior) const
{
    nueva.capas = anterior.capas;
    const auto& patron = patrones[(size_t) anterior.patron];
    const auto vacia = [&nueva] (int pista)
    {
        const auto& pasos = nueva.pasos[(size_t) pista];
        return std::none_of (pasos.begin(), pasos.begin() + nueva.numPasos,
                             [] (std::uint32_t paso) { return motor::Paso::desempacar (paso).prendido; });
    };

    for (int i = 0; i < numPistas; ++i)
        if (const int de = patron.leerCapa (i).de; de >= 0)
        {
            if (! pistaCerrada (i) && ! pistaCerrada (de) && ! sinGenero (tipoDePista (de)) && vacia (de))
                nueva.pasos[(size_t) de] = nueva.pasos[(size_t) i];

            nueva.pasos[(size_t) i] = anterior.pasos[(size_t) i];
        }
}

juce::String OchoProcessor::cargarGenero (int indice)
{
    const int numCerradas = cuantasCerradas();

    if (numCerradas == numPistas)
        return txt ("Todas las pistas tienen candado. Abre alguna para cambiar el ritmo.");

    juce::StringArray sinPista;
    auto anterior = tomarFoto();        // antes de que el género mueva las perillas
    anterior.regresaAjustes = true;
    anterior.genero = generoElegido;
    auto nueva = armarGenero (indice, true, sinPista);

    if (! nueva.lleno)
        return txt ("No se pudo leer el género.");

    if (numCerradas > 0)
    {
        // Lo que tiene candado sigue midiendo lo mismo; el género, de 2 compases, se repite.
        nueva.numPasos = anterior.numPasos;
        for (auto& pista : nueva.pasos)
            for (size_t s = 32; s < pista.size(); ++s)
                pista[s] = pista[s - 32];

        respetarCandados (nueva, anterior);
    }

    respetarCapas (nueva, anterior);
    conservarSinGenero (nueva, anterior);
    guardarEnHistorial (anterior);
    generoElegido = indice;
    ponerFoto (nueva, anterior.patron);

    const auto genero = generos["generos"][indice];
    auto mensaje = genero["nombre"].toString() + txt (" en el patrón ")
                 + juce::String::charToString ((juce::juce_wchar) ('A' + anterior.patron))
                 + txt (". Su tempo típico es ") + genero["bpm"].toString() + " bpm.";

    if (! sinPista.isEmpty())
        mensaje += txt (" Se quedó sin pista: ") + sinPista.joinIntoString (", ") + ".";

    return mensaje;
}

// Parte del ritmo base del género y lo varía: el primer bombo y los golpes de atrás,
// que lo hacen reconocible, siempre suenan. En cada clic cambian todas las pistas sin
// candado, también las que el género no usa.
juce::String OchoProcessor::nuevoRitmo (juce::Random& azar)
{
    if (cuantasCerradas() == numPistas)
        return txt ("Todas las pistas tienen candado. Abre alguna para cambiar el ritmo.");

    const auto laCambia = [this] (int pista) { return ! pistaCerrada (pista) && ! sinGenero (tipoDePista (pista)) && capaDePista (pista).de < 0; };
    bool hayCualCambiar = false;

    for (int i = 0; i < numPistas; ++i)
        hayCualCambiar = hayCualCambiar || laCambia (i);

    if (! hayCualCambiar)
        return txt ("Nuevo ritmo no cambia Shaker, Bajo, Efecto ni Otro. Abre el candado de otra pista.");

    const bool cualquiera = generoElegido < 0;
    const int indice = cualquiera ? azar.nextInt (juce::jmax (1, nombresDeGeneros().size())) : generoElegido.load();
    juce::StringArray sinPista;
    auto anterior = tomarFoto();        // antes de que el género mueva las perillas
    anterior.regresaAjustes = cualquiera;
    auto base = armarGenero (indice, cualquiera, sinPista);

    if (! base.lleno)
        return txt ("No se pudo leer el género.");

    base.numPasos = anterior.numPasos;
    respetarCandados (base, anterior);      // así el bombo nuevo esquiva la tarola con candado

    // Cuántas pistas se quedarían tocando lo mismo. Un golpe casi sin fuerza no cuenta: no se nota.
    const auto cuantasIguales = [&] (const Foto& foto)
    {
        const auto comoSuena = [] (std::uint32_t empacado)
        {
            const auto paso = motor::Paso::desempacar (empacado);
            return paso.prendido && paso.fuerza >= 50 ? 1 + (int) paso.redoble : 0;
        };

        int iguales = 0;
        bool algoCambia = false;

        for (int i = 0; i < numPistas; ++i)
        {
            bool cambia = false, tieneGolpes = false;

            for (size_t s = 0; laCambia (i) && s < (size_t) foto.numPasos; ++s)
            {
                const int suena = comoSuena (foto.pasos[(size_t) i][s]);
                tieneGolpes = tieneGolpes || suena != 0;
                cambia = cambia || suena != comoSuena (anterior.pasos[(size_t) i][s]);
            }

            algoCambia = algoCambia || cambia;
            iguales += tieneGolpes && ! cambia ? 1 : 0;
        }

        return algoCambia ? iguales : numPistas;
    };

    Foto nueva;
    int menosIguales = numPistas + 1;

    for (int intento = 0; intento < 1000 && menosIguales > 0; ++intento)
    {
        auto otra = variar (base, azar);
        respetarCandados (otra, anterior);
        respetarCapas (otra, anterior);
        conservarSinGenero (otra, anterior);
        const int iguales = cuantasIguales (otra);

        if (iguales < menosIguales)
        {
            menosIguales = iguales;
            nueva = otra;
        }
    }

    guardarEnHistorial (anterior);
    ponerFoto (nueva, anterior.patron);

    const auto genero = generos["generos"][indice];
    return txt ("Ritmo nuevo de ") + genero["nombre"].toString() + " (" + genero["bpm"].toString()
         + txt (" bpm). Con Deshacer regresa el anterior.");
}

OchoProcessor::Foto OchoProcessor::variar (const Foto& base, juce::Random& azar) const
{
    using motor::Paso;
    using motor::Redoble;
    using motor::Tipo;
    constexpr int largo = 32, compas = motor::pasosPorCompas;       // los géneros miden 2 compases
    auto nueva = base;
    const int vuelta = juce::jmin (largo, nueva.numPasos);          // lo que se oye de ellos

    // Con la perilla a la mitad los dos valen 0 y el ritmo sale como lo trae el género. En
    // cada orilla, uno de los dos llega a 1.
    const double nivel = valor (pComplicado) / 100.0;
    const double simple = juce::jmax (0.0, 1.0 - 2.0 * nivel), denso = juce::jmax (0.0, 2.0 * nivel - 1.0);
    const double mas = 1.0 - 0.75 * simple + 2.0 * denso;           // cuánto entra de lo que se agrega

    const auto toca = [&azar] (double probabilidad) { return azar.nextDouble() < probabilidad; };
    const auto entre = [&azar] (int menor, int mayor) { return menor + azar.nextInt (mayor - menor + 1); };
    const auto pistaDe = [this] (Tipo tipo)
    {
        for (int i = 0; i < numPistas; ++i)
            if (tipoDePista (i) == tipo)
                return i;
        return -1;
    };
    const auto leer = [] (const Foto& foto, int pista, int s)
    {
        return pista < 0 ? Paso() : Paso::desempacar (foto.pasos[(size_t) pista][(size_t) s]);
    };
    const auto poner = [&nueva] (int pista, int s, bool prendido, int fuerza = 82, Redoble redoble = Redoble::ninguno)
    {
        nueva.pasos[(size_t) pista][(size_t) s] = prendido ? Paso { true, fuerza, 100, redoble }.empacar() : 0u;
    };
    const auto suena = [&] (int pista, int s) { return leer (nueva, pista, s).prendido; };
    const auto abierta = [this] (int pista) { return pista >= 0 && ! pistaCerrada (pista); };
    const auto muda = [this] (int pista) { return pista >= 0 && valor (pMute[(size_t) pista]) > 0.5f; };

    const int kick = pistaDe (Tipo::kick), snare = pistaDe (Tipo::snare), clap = pistaDe (Tipo::clap);
    const int cerrado = pistaDe (Tipo::hatCerrado), abierto = pistaDe (Tipo::hatAbierto);
    const int tom = pistaDe (Tipo::tom), crash = pistaDe (Tipo::crash), ride = pistaDe (Tipo::ride);
    const int percusion = pistaDe (Tipo::percusion);
    const auto lleva = [&] (int pista)
    {
        for (int s = 0; s < largo; ++s)
            if (leer (base, pista, s).prendido)
                return true;
        return false;
    };

    //==========================================================================
    // Los golpes de atrás, de tarola y clap: hacen reconocible al género y siempre suenan.
    const auto fuerte = [&] (int pista, int s)
    {
        const auto p = leer (base, pista, s);
        return p.prendido && p.fuerza >= (abierta (pista) ? 70 : 50);       // con candado puede ir más suave
    };
    std::array<bool, largo> atras {};
    int enSnare = 0, enClap = 0, soloSnare = 0, soloClap = 0;

    for (int s = 0; s < largo; ++s)
    {
        const bool a = fuerte (snare, s), b = fuerte (clap, s);
        atras[(size_t) s] = a || b;
        enSnare += a;
        enClap += b;
        soloSnare += a && ! b;
        soloClap += b && ! a;
    }

    if (enSnare + enClap == 0 && (snare >= 0 || clap >= 0))     // el que los traía tiene candado o no tiene pista
        for (int s = 4; s < largo; s += 8)
            atras[(size_t) s] = true;

    const auto golpeDeAtras = [&] (int s) { return atras[(size_t) s] || leer (base, snare, s).prendido || leer (base, clap, s).prendido; };

    //==========================================================================
    bool cuatroPorCuatro = kick >= 0;
    for (int s = 0; s < largo; s += 4)
        cuatroPorCuatro = cuatroPorCuatro && leer (base, kick, s).prendido;

    if (lleva (kick))
    {
        const auto cabe = [&] (int s)
        {
            return ! golpeDeAtras (s) && (! suena (kick, s - 1) || toca (0.25 * denso))
                && (s % 2 == 0 || s % 16 == 3 || s % 16 == 7 || s % 16 == 11 || toca (0.4 * denso));
        };

        // En lo sencillo, el 4/4 lleva a lo mucho un golpe de más.
        const bool aLoMuchoUno = cuatroPorCuatro && toca (simple);
        int elDeMas = -1;
        for (int intento = 0; aLoMuchoUno && intento < 4 && elDeMas < 0; ++intento)
            if (const int s = azar.nextInt (vuelta); s % 4 != 0 && ! leer (base, kick, s).prendido && cabe (s))
                elDeMas = s;

        for (int s = 1; s < largo; ++s)
        {
            if (leer (base, kick, s).prendido)
            {
                if ((cuatroPorCuatro && s % 4 == 0) || (s == compas && toca (simple)))
                    continue;

                if (toca (0.4 + 0.2 * simple - 0.15 * denso))
                {
                    poner (kick, s, false);
                    const int otro = s + (toca (0.5) ? 1 : -1);

                    if (toca (0.6 - 0.6 * simple + 0.3 * denso) && otro > 0 && otro < largo && ! golpeDeAtras (otro))
                        poner (kick, otro, true);
                }
            }
            else if (aLoMuchoUno ? s == elDeMas : cabe (s) && toca ((cuatroPorCuatro ? 0.06 : 0.13) * mas))
            {
                poner (kick, s, true, 72, toca (0.2 * denso) ? Redoble::doble : Redoble::ninguno);
            }
        }
    }

    //==========================================================================
    // En cada clic cambia quién toca los de atrás y qué le agrega.
    const auto agregar = [&] (int pista, int cuantos)       // golpes propios, fuera de tiempo
    {
        constexpr int lugares[] { 6, 7, 7, 10, 13, 14, 15, 15 };
        cuantos = (int) (cuantos * mas + azar.nextDouble());       // 1.25 es a veces 1 y a veces 2

        for (int intento = 0; intento < 12 * juce::jmax (1.0, mas) && cuantos > 0 && abierta (pista); ++intento)
        {
            const int s = toca (0.5 * denso) ? azar.nextInt (vuelta)
                                             : lugares[azar.nextInt (8)] + (vuelta > compas && toca (0.65) ? compas : 0);

            if (s % 4 == 0 || golpeDeAtras (s) || suena (kick, s) || suena (snare, s) || suena (clap, s))
                continue;

            poner (pista, s, true, entre (56, 76), toca (0.15 * mas) ? Redoble::doble : Redoble::ninguno);
            --cuantos;
        }
    };

    if (snare >= 0 || clap >= 0)
    {
        enum { nada, todos, nones, pares, ultimos, primeraMitad, segundaMitad };
        const auto repartir = [&] (int pista, int parte)
        {
            if (! abierta (pista))
                return;

            for (int s = 0, cuenta = 0; s < largo; ++s)
            {
                if (! atras[(size_t) s])
                {
                    if (toca (0.3))
                        poner (pista, s, false);    // los suaves que trae el género también varían
                    continue;
                }

                bool ultimo = true;     // de su compás
                for (int otro = s + 1; otro < largo && otro % compas != 0; ++otro)
                    ultimo = ultimo && ! atras[(size_t) otro];

                const bool enSegunda = s % vuelta >= vuelta / 2;
                const bool leToca = parte == todos || (parte == nones && cuenta % 2 == 1) || (parte == pares && cuenta % 2 == 0)
                                 || (parte == ultimos && ultimo) || (parte == segundaMitad && enSegunda) || (parte == primeraMitad && ! enSegunda);
                poner (pista, s, leToca, juce::jmax (82, leer (base, snare, s).fuerza, leer (base, clap, s).fuerza));
                ++cuenta;
            }
        };

        // En el género los trae uno; el otro lo dobla, se los turna o le contesta.
        const int suyo = clap < 0 || (snare >= 0 && enSnare >= enClap) ? snare : clap;
        const int otro = suyo == snare ? clap : snare;
        const bool seOyenLosDos = abierta (suyo) && abierta (otro) && ! muda (suyo) && ! muda (otro);
        bool contesta = false;

        if (soloSnare > 0 && soloClap > 0)      // cada uno trae los suyos
        {
            if (seOyenLosDos && toca (0.35))
                std::swap (nueva.pasos[(size_t) snare], nueva.pasos[(size_t) clap]);
        }
        else if (otro < 0 || ! abierta (otro))
        {
            repartir (suyo, todos);
        }
        else if (muda (suyo))
        {
            repartir (otro, todos);
        }
        else if (seOyenLosDos && toca (0.3))
        {
            switch (azar.nextInt (4))
            {
                case 0:  repartir (suyo, pares);         repartir (otro, nones);        break;
                case 1:  repartir (suyo, primeraMitad);  repartir (otro, segundaMitad); break;
                case 2:  repartir (suyo, segundaMitad);  repartir (otro, todos);        break;
                default: repartir (suyo, ultimos);       repartir (otro, todos);        break;
            }
        }
        else
        {
            constexpr int partes[] { nada, nada, todos, ultimos, segundaMitad, nones };
            const int cual = azar.nextInt (6);
            repartir (suyo, todos);
            repartir (otro, partes[cual]);
            contesta = cual == 0;
        }

        const bool alSuyo = ! contesta && (! abierta (otro) || (abierta (suyo) && toca (0.6)));

        if (contesta)
            agregar (otro, entre (1, 3));
        else if (alSuyo)
            agregar (abierta (suyo) ? suyo : otro, entre (0, 2) + (seOyenLosDos ? 0 : 1));
        else
            agregar (otro, entre (0, 2));

        if (toca (0.8 * denso))
            agregar (alSuyo ? otro : suyo, 1);

        if (abierta (snare))
            for (int s = 1; s < largo; s += 2)
                if (! golpeDeAtras (s) && ! suena (snare, s) && ! suena (clap, s) && toca (0.08 * mas * (1.0 + denso)))
                    poner (snare, s, true, entre (30, 45));     // notas fantasma
    }

    //==========================================================================
    // Pocos géneros traen ride: entra a veces, suave, y le deja menos trabajo al hat cerrado.
    const auto ponerRide = [&] (int pista)
    {
        const int estilo = toca (simple) ? 0 : toca (0.5 * denso) ? 4 : azar.nextInt (4);
        const auto leToca = [estilo] (int s)
        {
            switch (estilo)
            {
                case 0:  return s % 4 == 0;
                case 1:  return s % 4 == 2;
                case 2:  return s % 8 == 0 || s % 8 == 4 || s % 8 == 7;
                case 3:  return s % 8 == 0 || s % 8 == 3 || s % 8 == 6;
                default: return s % 3 == 0;     // se cruza con el compás
            }
        };

        for (int s = 0; s < largo; ++s)
            if (leToca (s))
                poner (pista, s, true, (s % 4 == 0 ? 74 : 60) + azar.nextInt (9));
    };

    if (abierta (ride) && toca (0.35 - 0.25 * simple + 0.35 * denso))
        ponerRide (ride);

    bool llevaRide = false;
    for (int s = 0; s < largo && ! muda (ride); ++s)
        llevaRide = llevaRide || suena (ride, s);

    if (abierto >= 0)
    {
        const bool loTrae = lleva (abierto);
        const int estilo = toca (0.7 * simple) ? (toca (0.5) ? 1 : 4)
                         : loTrae && toca (0.5) ? 0 : entre (1, loTrae || toca (denso) ? 3 : 5);
        const int suelto = 2 + 4 * azar.nextInt (4), otroSuelto = toca (0.6) ? 2 + 4 * azar.nextInt (4) : 15;

        for (int s = 0; s < largo; ++s)
        {
            if (estilo == 0)        // el del género
            {
                if (leer (base, abierto, s).prendido ? toca (0.25) : false)
                    poner (abierto, s, false);
                else if (s % 4 == 2 && toca (0.07))
                    poner (abierto, s, true);
                continue;
            }

            const bool alFinal = s == vuelta - 2 || (s == 14 && suelto < 8);
            const bool contratiempo = cuatroPorCuatro ? s % 4 == 2 : s % 8 == 6;
            const bool unoPorCompas = s == suelto || s == compas + otroSuelto;
            poner (abierto, s, estilo == 1 ? alFinal : estilo == 2 ? contratiempo : estilo == 3 ? unoPorCompas : false, entre (70, 86));
        }

        for (int s = 0; s < largo; ++s)
            if (s % 4 >= 2 && ! suena (abierto, s) && toca (0.15 * denso))
                poner (abierto, s, true, entre (60, 76));
    }

    if (cerrado >= 0 && (lleva (cerrado) || toca (0.75)))
    {
        bool redobla = false;
        int contratiempos = 0;
        for (int s = 0; s < largo; ++s)
        {
            redobla = redobla || leer (base, cerrado, s).redoble != Redoble::ninguno;
            contratiempos += s % 4 == 2 && suena (abierto, s);
        }

        int estilo = lleva (cerrado) ? azar.nextInt (8) : entre (3, 7);     // 0 a 2: el del género
        if (toca (0.85 * simple))
            estilo = toca (0.5) ? 8 : toca (0.6) ? 3 : 6;
        else if (toca (0.85 * denso))
            estilo = toca (0.65) ? 4 : 7;
        else if (llevaRide && estilo > 2)
            estilo = toca (0.5) ? 5 : 6;
        if (estilo == 6 && contratiempos > 3)       // ahí va el abierto
            estilo = simple > 0.0 ? 8 : 7;

        const double siRedobla = redobla ? 1.0 - simple : 0.0;
        const double conDoble = 0.12 * siRedobla + 0.16 * denso, conTresillo = 0.08 * siRedobla + 0.08 * denso;

        for (int s = 0; s < largo; ++s)
        {
            const auto original = leer (base, cerrado, s);
            bool prendido = original.prendido;
            int fuerza = original.prendido && original.redoble == Redoble::ninguno ? original.fuerza : 78;

            if (estilo == 3)      prendido = s % 2 == 0;
            else if (estilo == 4) { prendido = true; fuerza = s % 2 == 0 ? 82 : 55; }
            else if (estilo == 5) prendido = s % 8 == 0 || s % 8 == 3 || s % 8 == 6;
            else if (estilo == 6) prendido = s % 4 == 2;
            else if (estilo == 7) prendido = s % 4 != 1;
            else if (estilo == 8) prendido = s % 4 == 0;

            if (s % 4 != 0 && toca (0.08 - 0.06 * simple + 0.04 * denso))
                prendido = ! prendido;

            auto redoble = Redoble::ninguno;
            if (prendido && s % 16 != 0)
                redoble = toca (conDoble) ? Redoble::doble
                        : s % 2 == 0 && s % 16 < 14 && toca (conTresillo) ? Redoble::tresillo : Redoble::ninguno;

            poner (cerrado, s, prendido, juce::jlimit (30, 100, fuerza - 8 + azar.nextInt (17)), redoble);
        }
    }

    //==========================================================================
    // Uno o dos golpes fuera de tiempo que se repiten cada medio compás; en lo más
    // complicado, cada 3 o 5 pasos, para que se crucen con él.
    const auto ponerCelda = [&] (int pista, int laPrimera)
    {
        constexpr int celdas[][2] { { 3, 6 }, { 2, 5 }, { 3, 7 }, { 6, 7 }, { 2, 6 }, { 5, 5 }, { 3, 3 } };
        const auto& celda = celdas[azar.nextInt (7)];
        const bool cruzada = toca (0.5 * denso);
        const int cada = toca (0.5) ? 3 : 5;

        for (int s = 0; s < largo; ++s)
            if ((cruzada ? s % cada == 2 : s % 8 == celda[0] || s % 8 == celda[1]) && ! suena (laPrimera, s) && ! toca (0.15))
                poner (pista, s, true, entre (56, 76), toca (0.15 * denso) ? Redoble::doble : Redoble::ninguno);
    };

    for (const int pista : { tom, percusion })
        if (lleva (pista))
            for (int s = 0; s < largo; ++s)
            {
                if (leer (base, pista, s).prendido)
                {
                    if (toca (0.2 + 0.35 * simple))
                        poner (pista, s, false);
                }
                else if (toca (0.08 * mas))
                {
                    poner (pista, s, true, 65);
                }
            }

    if (percusion >= 0 && ! lleva (percusion) && toca (0.7 - 0.45 * simple + 0.3 * denso))
        ponerCelda (percusion, -1);

    // Un tom que el género no trae cierra la frase, con dos golpes o con un remate corrido.
    const bool conTom = lleva (tom), entraTom = tom >= 0 && ! conTom && toca (0.6 - 0.45 * simple + 0.35 * denso);
    const bool remata = tom >= 0 && (conTom ? toca (0.3 * mas) : entraTom && toca (0.5));

    if (entraTom && ! remata)
    {
        const int antes = toca (0.5) ? 6 : 5;
        poner (tom, vuelta - antes, true, 68);
        poner (tom, vuelta - antes + 3, true, 82);
    }

    for (const int pista : { tom, percusion })
        if (pista >= 0 && toca (0.6 * denso))
            ponerCelda (pista, pista);

    if (crash >= 0)
    {
        const bool entra = toca (lleva (crash) ? 0.7 : 0.4), tarde = toca (0.2), dosVeces = toca (0.4 * denso);
        poner (crash, 0, entra && (! tarde || dosVeces), 95);
        poner (crash, compas, entra && (tarde || dosVeces), 95);
    }

    //==========================================================================
    // Si hay dos pistas con el mismo instrumento, la segunda acompaña a la primera.
    for (int i = 0; i < numPistas; ++i)
    {
        const auto tipo = tipoDePista (i);
        const int primera = pistaDe (tipo);

        if (primera == i || sinGenero (tipo) || ! toca (0.8 - 0.4 * simple))
            continue;

        if (tipo == Tipo::ride)
            ponerRide (i);
        else if (tipo == Tipo::crash)
            poner (i, compas, ! suena (crash, compas), 90);
        else if (tipo == Tipo::kick || tipo == Tipo::snare || tipo == Tipo::clap)
        {
            for (int s = 0; s < largo; ++s)
                if (suena (primera, s) && toca (0.45 + 0.3 * denso))
                    poner (i, s, true, leer (nueva, primera, s).fuerza);
        }
        else
            ponerCelda (i, primera);
    }

    //==========================================================================
    // El patrón puede medir 1, 2 o 4 compases.
    for (auto& pista : nueva.pasos)
        for (size_t s = (size_t) largo; s < pista.size(); ++s)
            pista[s] = pista[s - (size_t) largo];

    for (int i = 0; i < numPistas; ++i)
        if (tipoDePista (i) == Tipo::crash)
            for (int s = largo; s < motor::maxPasos; ++s)
                poner (i, s, false);

    if (remata)
        for (int i = 0; i < 4; ++i)
            if (i == 3 || toca (0.65))
                poner (tom, nueva.numPasos - 4 + i, true, 55 + 13 * i);

    // El abierto y el cerrado no suenan a la vez.
    for (int i = 0; i < numPistas; ++i)
        for (int j = 0; j < numPistas; ++j)
            if (tipoDePista (i) == Tipo::hatAbierto && tipoDePista (j) == Tipo::hatCerrado)
                for (int s = 0; s < motor::maxPasos; ++s)
                    if (suena (i, s))
                        poner (j, s, false);

    return nueva;
}

//==============================================================================
void OchoProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    juce::ValueTree raiz ("Ocho");
    raiz.setProperty ("version", 1, nullptr);
    // Por nombre: la lista de géneros puede cambiar de orden entre versiones.
    raiz.setProperty ("genero", generoElegido < 0 ? juce::String() : nombresDeGeneros()[generoElegido], nullptr);
    raiz.setProperty ("canalDeOmnisphere", canalDeOmnisphere.load(), nullptr);
    raiz.appendChild (parametros.copyState(), nullptr);

    for (int i = 0; i < numPistas; ++i)
    {
        juce::ValueTree pista ("Pista");
        pista.setProperty ("nombre", nombreDePista (i), nullptr);
        pista.setProperty ("tipo", tipos[(size_t) i].load(), nullptr);
        pista.setProperty ("nota", notas[(size_t) i].load(), nullptr);
        pista.setProperty ("candado", pistaCerrada (i), nullptr);
        pista.setProperty ("pad", padDePista (i), nullptr);
        pista.setProperty ("salida", salidaDePista (i), nullptr);

        if (const auto sonido = sonidoDePista (i); sonido.nombre.isNotEmpty())
        {
            pista.setProperty ("sonido", sonido.nombre, nullptr);
            pista.setProperty ("libreria", sonido.libreria, nullptr);
        }

        raiz.appendChild (pista, nullptr);
    }

    raiz.setProperty ("elegidas", libreriasElegidas().joinIntoString ("|"), nullptr);
    raiz.setProperty ("estrenar", estaVacio(), nullptr);

    // La lista va completa: debe ser igual a la que Omnisphere guarda en el proyecto.
    if (const auto actual = listaDeSonidos(); actual->cuantos() > 0)
    {
        raiz.appendChild (actual->guardar(), nullptr);
        raiz.setProperty ("porAbrir", porAbrir.load(), nullptr);
        raiz.setProperty ("listaEscrita", listaEscrita.load(), nullptr);
    }

    for (const auto& patron : patrones)
    {
        juce::ValueTree hijo ("Patron");
        hijo.setProperty ("numPasos", patron.numPasos.load(), nullptr);
        juce::StringArray capas;

        for (const auto& capa : patron.capas)
            capas.add (juce::String::toHexString ((int) capa.load()));

        hijo.setProperty ("capas", capas.joinIntoString (" "), nullptr);

        for (int i = 0; i < numPistas; ++i)
        {
            juce::StringArray pasos;

            for (const auto& paso : patron.pasos[(size_t) i])
                pasos.add (juce::String::toHexString ((int) paso.load()));

            hijo.setProperty (id ("p", i), pasos.joinIntoString (" "), nullptr);
        }

        raiz.appendChild (hijo, nullptr);
    }

    if (const auto xml = raiz.createXml())
        copyXmlToBinary (*xml, destData);
}

void OchoProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    const auto xml = getXmlFromBinary (data, sizeInBytes);

    if (xml == nullptr || ! xml->hasTagName ("Ocho"))
        return;

    const auto raiz = juce::ValueTree::fromXml (*xml);

    if (const auto guardados = raiz.getChildWithName (parametros.state.getType()); guardados.isValid())
    {
        auto copiados = guardados.createCopy();

        if (! copiados.getChildWithProperty ("id", "complicado").isValid())     // un proyecto de antes de esta perilla
            copiados.appendChild (juce::ValueTree ("PARAM", { { "id", "complicado" }, { "value", complicadoDeFabrica } }), nullptr);

        parametros.replaceState (copiados);
    }

    seguido = -1;
    grabando = false;
    ponerAlAbrir = false;
    estrenando = (bool) raiz["estrenar"];       // un proyecto de antes no lo trae: ya está empezado
    porAbrir = (bool) raiz["porAbrir"];
    listaEscrita = (juce::int64) raiz["listaEscrita"];
    lecturaVista = -1;
    enDuda = false;
    silencio = sonando;
    pedirSalidas = false;       // Omnisphere ya las trae en el proyecto
    canalDeOmnisphere = juce::jmax (0, (int) raiz.getProperty ("canalDeOmnisphere", 1));

    generoElegido = nombresDeGeneros().indexOf (raiz["genero"].toString());

    // Los proyectos de antes no traen lista, o la traen nada más de sus librerías: ahí el filtro
    // era una sola, o ninguna para usar todas.
    const auto guardada = std::make_shared<const sonidos::Lista> (sonidos::Lista::abrir (raiz.getChildWithName ("Lista")));

    {
        const auto deAntes = raiz["libreria"].toString();
        const juce::ScopedLock candado (candadoNombres);
        listaActual = guardada;
        listaDeAntes = nullptr;
        elegidas = raiz.hasProperty ("elegidas") ? juce::StringArray::fromTokens (raiz["elegidas"].toString(), "|", {})
                 : guardada->librerias.contains (deAntes) ? juce::StringArray (deAntes) : guardada->librerias;
    }

    int numPista = 0, numPatron = 0;

    for (const auto& hijo : raiz)
    {
        if (hijo.hasType ("Pista") && numPista < numPistas)
        {
            const auto i = (size_t) numPista++;
            tipos[i] = juce::jlimit (0, nombresDeTipos().size() - 1, (int) hijo["tipo"]);
            notas[i] = juce::jlimit (0, 127, (int) hijo["nota"]);
            cerradas[i] = (bool) hijo["candado"];     // los proyectos de antes no lo traen: abierto
            pads[i] = juce::jlimit (0, 127, (int) hijo.getProperty ("pad", primerPad + (int) i));
            salidas[i] = juce::jlimit (0, sonidos::Lista::numSalidas - 1, (int) hijo.getProperty ("salida", (int) i));
            ordenes[i] = -1;
            const juce::ScopedLock candado (candadoNombres);
            nombres[i] = hijo["nombre"].toString();
            puestos[i] = {};
            puestos[i].nombre = hijo["sonido"].toString();
            puestos[i].libreria = hijo["libreria"].toString();

            // La lista sabe en qué otras librerías viene.
            if (const int n = guardada->buscar ((int) i, puestos[i]); n >= 0 && guardada->pistas[i][(size_t) n].es (puestos[i]))
                puestos[i] = guardada->pistas[i][(size_t) n];
        }
        else if (hijo.hasType ("Patron") && numPatron < numPatrones)
        {
            auto& patron = patrones[(size_t) numPatron++];
            const int largo = hijo["numPasos"];
            patron.numPasos = largo == 16 || largo == 64 ? largo : 32;
            const auto capas = juce::StringArray::fromTokens (hijo["capas"].toString(), " ", {});      // los proyectos de antes no traen

            for (int i = 0; i < numPistas; ++i)
                patron.capas[(size_t) i] = motor::Capa::desempacar ((std::uint32_t) capas[i].getHexValue32()).empacar();

            for (int i = 0; i < numPistas; ++i)
            {
                const auto pasos = juce::StringArray::fromTokens (hijo[juce::Identifier (id ("p", i))].toString(), " ", {});

                for (int s = 0; s < motor::maxPasos; ++s)
                    patron.pasos[(size_t) i][(size_t) s] = (std::uint32_t) pasos[s].getHexValue32();
            }
        }
    }

    ++cambios;
}

juce::AudioProcessorEditor* OchoProcessor::createEditor()
{
    return new OchoEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new OchoProcessor();
}
