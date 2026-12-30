#include "PluginProcessor.h"
#include "PluginEditor.h"

#include <BinaryData.h>

#include <algorithm>
#include <cmath>

using motor::numPistas;

namespace
{
constexpr int notaDelPatronA = 60;      // C5 en FL
constexpr double negrasPorCompas = motor::pasosPorCompas * motor::negrasPorPaso;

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
}

const juce::StringArray& OchoProcessor::nombresDeTipos()
{
    // En el orden de motor::Tipo.
    static const juce::StringArray lista { "Otro", "Kick", "Snare", "Clap", "Closed Hat", "Open Hat",
                                           "Tom", "Crash", "Ride", txt ("Percusión") };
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

    for (int i = 0; i < numPistas; ++i)
    {
        const auto n = (size_t) i;
        pSwing[n] = parametros.getRawParameterValue (id ("swing", i));
        pDinamica[n] = parametros.getRawParameterValue (id ("dinamica", i));
        pMute[n] = parametros.getRawParameterValue (id ("mute", i));
        nombres[n] = deFabrica[i].nombre;
        tipos[n] = (int) deFabrica[i].tipo;
        notas[n] = 60;
    }

    entrada.ensureSize (4096);
    carpetaDePatrones = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
                            .getChildFile ("Ultimate Omni Drum Design").getChildFile ("Patrones");
}

bool OchoProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

//==============================================================================
void OchoProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    // Las notas que entran escogen patrón; no deben llegarle a Omnisphere.
    entrada.swapWith (midi);
    midi.clear();
    buffer.clear();

    const int muestras = buffer.getNumSamples();
    auto* cabezal = getPlayHead();
    const auto lugar = cabezal != nullptr ? cabezal->getPosition()
                                          : juce::Optional<juce::AudioPlayHead::PositionInfo>();

    if (! lugar.hasValue() || ! lugar->getIsPlaying())
    {
        detener (midi);
        return;
    }

    const auto ppq = lugar->getPpqPosition();
    const auto bpm = lugar->getBpm();

    if (muestras <= 0 || ! ppq.hasValue() || ! bpm.hasValue() || *bpm <= 0.0 || getSampleRate() <= 0.0)
        return;

    leerAjustes();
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
        tocarCancion (midi, entrada, negrasPorMuestra, muestras);
    else
        tocarLibre (midi, *ppq, negrasPorMuestra, muestras);
}

void OchoProcessor::leerAjustes()
{
    ajustes.humano = valor (pHumano);

    for (size_t i = 0; i < (size_t) numPistas; ++i)
    {
        auto& pista = ajustes.pistas[i];
        pista.swing = valor (pSwing[i]);
        pista.dinamica = (motor::Dinamica) (int) valor (pDinamica[i]);
        pista.mute = valor (pMute[i]) > 0.5f;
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
    const double fin = posicion + muestras * negrasPorMuestra;
    tocar (midi, numPatronElegido(), inicio, posicion, fin, negrasPorMuestra, 0, muestras);
    finMotor = std::max (inicio, fin);
    finPpq = ppq + muestras * negrasPorMuestra;
}

void OchoProcessor::tocarCancion (juce::MidiBuffer& midi, const juce::MidiBuffer& notasQueEntran,
                                  double negrasPorMuestra, int muestras)
{
    int hecho = 0, muestraDeInicio = -1;
    tocando = true;

    const auto avanzar = [&] (int hasta)
    {
        if (notaActiva >= 0 && hasta > hecho)
        {
            const double fin = finMotor + (hasta - hecho) * negrasPorMuestra;
            tocar (midi, notaActiva - notaDelPatronA, finMotor, finMotor + 0.5 * negrasPorMuestra, fin,
                   negrasPorMuestra, hecho, hasta - hecho);
            finMotor = fin;
        }

        hecho = std::max (hecho, hasta);
    };

    for (const auto meta : notasQueEntran)
    {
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
        const int muestra = primeraMuestra
            + juce::jlimit (0, muestras - 1, (int) std::lround ((n.tiempo - posicion) / negrasPorMuestra));
        midi.addEvent (n.prende ? juce::MidiMessage::noteOn (n.pista + 1, n.nota, n.fuerza)
                                : juce::MidiMessage::noteOff (n.pista + 1, n.nota), muestra);
    });

    const int numPasos = juce::jlimit (1, motor::maxPasos, elegido.numPasos.load (std::memory_order_relaxed));
    pasoActual = (int) ((std::int64_t) (std::max (0.0, posicion) / motor::negrasPorPaso) % numPasos);
    patronSonando = patron;
}

void OchoProcessor::processBlockBypassed (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    buffer.clear();
    midi.clear();
    detener (midi);
}

void OchoProcessor::apagarTodo (juce::MidiBuffer& midi, int muestra)
{
    reproductor.apagarTodo (0.0, [&] (const motor::Nota& n)
    {
        midi.addEvent (juce::MidiMessage::noteOff (n.pista + 1, n.nota), muestra);
    });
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

void OchoProcessor::cambiarTipo (int pista, motor::Tipo tipo)
{
    tipos[(size_t) pista] = (int) tipo;
    avisarCambio();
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

void OchoProcessor::ponerParametro (const juce::String& idParametro, float valorReal)
{
    if (auto* parametro = parametros.getParameter (idParametro))
    {
        parametro->beginChangeGesture();
        parametro->setValueNotifyingHost (parametro->convertTo0to1 (valorReal));
        parametro->endChangeGesture();
    }
}

OchoProcessor::Foto OchoProcessor::tomarFoto() const
{
    Foto foto;
    foto.patron = numPatronEnPantalla();
    const auto& patron = patrones[(size_t) foto.patron];
    foto.numPasos = patron.numPasos;
    foto.lleno = true;

    for (size_t i = 0; i < foto.swing.size(); ++i)
    {
        foto.swing[i] = valor (pSwing[i]);
        foto.dinamica[i] = valor (pDinamica[i]);
    }

    for (size_t i = 0; i < foto.pasos.size(); ++i)
        for (size_t s = 0; s < foto.pasos[i].size(); ++s)
            foto.pasos[i][s] = patron.pasos[i][s];

    return foto;
}

void OchoProcessor::ponerFoto (const Foto& foto, int numero)
{
    auto& patron = patrones[(size_t) numero];
    patron.numPasos = foto.numPasos;

    for (size_t i = 0; i < foto.pasos.size(); ++i)
        for (size_t s = 0; s < foto.pasos[i].size(); ++s)
            patron.pasos[i][s] = foto.pasos[i][s];

    avisarCambio();
}

void OchoProcessor::guardarEnHistorial (const Foto& foto)
{
    if (historial.size() >= 40)
        historial.erase (historial.begin());

    historial.push_back (foto);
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
    ponerFoto (vacio, actual.patron);
}

void OchoProcessor::deshacer()
{
    if (! historial.empty())
    {
        const auto anterior = historial.back();
        historial.pop_back();
        // Enseña el patrón que regresa, por si ya estaba viendo otro.
        seguido = -1;
        ponerParametro ("patron", (float) anterior.patron);

        if (anterior.genero != Foto::mismoGenero)
            generoElegido = anterior.genero;

        if (anterior.regresaAjustes)
            for (int i = 0; i < numPistas; ++i)
            {
                ponerParametro (id ("swing", i), anterior.swing[(size_t) i]);
                ponerParametro (id ("dinamica", i), anterior.dinamica[(size_t) i]);
            }

        ponerFoto (anterior, anterior.patron);
    }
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

        if (pasos.isEmpty())
            continue;

        auto* pista = new juce::DynamicObject();
        pista->setProperty ("nombre", nombreDePista (i));
        pista->setProperty ("tipo", nombresDeTipos()[(int) tipoDePista (i)]);
        pista->setProperty ("numero", i + 1);
        pista->setProperty ("swing", juce::roundToInt (valor (pSwing[(size_t) i])));
        pista->setProperty ("dinamica", nombresDeDinamicas()[(int) valor (pDinamica[(size_t) i])]);
        pista->setProperty ("pasos", pasos);
        pistas.add (juce::var (pista));
    }

    if (pistas.isEmpty())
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

// Parte del ritmo base del género y lo varía: lo que lo hace reconocible (el
// primer bombo, tarolas y claps) se queda, y lo demás cambia en cada clic.
juce::String OchoProcessor::nuevoRitmo (juce::Random& azar)
{
    if (cuantasCerradas() == numPistas)
        return txt ("Todas las pistas tienen candado. Abre alguna para cambiar el ritmo.");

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

    // Con pocas pistas abiertas puede salir lo mismo que ya estaba: se intenta otra vez.
    const auto cambio = [&anterior] (const Foto& foto)
    {
        for (size_t i = 0; i < foto.pasos.size(); ++i)
            for (size_t s = 0; s < (size_t) foto.numPasos; ++s)
                if (foto.pasos[i][s] != anterior.pasos[i][s])
                    return true;
        return false;
    };

    Foto nueva;

    for (int intento = 0; intento < 40; ++intento)
    {
        nueva = variar (base, azar);
        respetarCandados (nueva, anterior);

        if (cambio (nueva))
            break;
    }

    if (! cualquiera && ! cambio (nueva))
        return txt ("Este género no usa las pistas que dejaste abiertas. Abre otro candado.");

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
    constexpr int largo = 32;       // lo que miden los géneros
    auto nueva = base;

    const auto toca = [&azar] (double probabilidad) { return azar.nextDouble() < probabilidad; };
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

    const int kick = pistaDe (Tipo::kick), snare = pistaDe (Tipo::snare), clap = pistaDe (Tipo::clap);
    const int cerrado = pistaDe (Tipo::hatCerrado), abierto = pistaDe (Tipo::hatAbierto);
    const int tom = pistaDe (Tipo::tom), crash = pistaDe (Tipo::crash), percusion = pistaDe (Tipo::percusion);
    const auto golpeDeAtras = [&] (int s) { return leer (base, snare, s).prendido || leer (base, clap, s).prendido; };
    const auto lleva = [&] (int pista)
    {
        for (int s = 0; s < largo; ++s)
            if (leer (base, pista, s).prendido)
                return true;
        return false;
    };

    if (lleva (kick))
    {
        bool cuatroPorCuatro = true;
        for (int s = 0; s < largo; s += 4)
            cuatroPorCuatro = cuatroPorCuatro && leer (base, kick, s).prendido;

        for (int s = 1; s < largo; ++s)
        {
            if (leer (base, kick, s).prendido)
            {
                if (cuatroPorCuatro && s % 4 == 0)
                    continue;

                if (toca (0.4))
                {
                    poner (kick, s, false);
                    const int otro = s + (toca (0.5) ? 1 : -1);

                    if (toca (0.6) && otro > 0 && otro < largo && ! golpeDeAtras (otro))
                        poner (kick, otro, true);
                }
            }
            else if (! golpeDeAtras (s) && ! leer (nueva, kick, s - 1).prendido
                     && (s % 2 == 0 || s % 16 == 3 || s % 16 == 7 || s % 16 == 11))
            {
                if (toca (cuatroPorCuatro ? 0.06 : 0.13))
                    poner (kick, s, true, 72);
            }
        }
    }

    if (lleva (snare))
        for (int s = 1; s < largo; s += 2)
            if (! golpeDeAtras (s) && toca (0.08))
                poner (snare, s, true, 30 + azar.nextInt (16));    // notas fantasma

    if (lleva (cerrado))
    {
        bool redobla = false;
        for (int s = 0; s < largo; ++s)
            redobla = redobla || leer (base, cerrado, s).redoble != Redoble::ninguno;

        const int estilo = azar.nextInt (6);    // 0 a 2: el del género

        for (int s = 0; s < largo; ++s)
        {
            const auto original = leer (base, cerrado, s);
            bool prendido = original.prendido;
            int fuerza = original.prendido && original.redoble == Redoble::ninguno ? original.fuerza : 78;

            if (estilo == 3)      prendido = s % 2 == 0;
            else if (estilo == 4) { prendido = true; fuerza = s % 2 == 0 ? 82 : 55; }
            else if (estilo == 5) prendido = s % 8 == 0 || s % 8 == 3 || s % 8 == 6;

            if (s % 4 != 0 && toca (0.08))
                prendido = ! prendido;

            auto redoble = Redoble::ninguno;
            if (redobla && prendido && s % 16 != 0)
                redoble = toca (0.12) ? Redoble::doble
                        : s % 2 == 0 && s % 16 < 14 && toca (0.08) ? Redoble::tresillo : Redoble::ninguno;

            poner (cerrado, s, prendido, juce::jlimit (30, 100, fuerza - 8 + azar.nextInt (17)), redoble);
        }
    }

    if (lleva (abierto))
        for (int s = 2; s < largo; s += 2)
        {
            if (leer (base, abierto, s).prendido ? toca (0.25) : false)
                poner (abierto, s, false);
            else if (s % 4 == 2 && toca (0.07))
                poner (abierto, s, true);
        }

    for (const int pista : { tom, percusion })
        if (lleva (pista))
            for (int s = 0; s < largo; ++s)
            {
                if (leer (base, pista, s).prendido)
                {
                    if (toca (0.2))
                        poner (pista, s, false);
                }
                else if (toca (0.08))
                {
                    poner (pista, s, true, 65);
                }
            }

    if (crash >= 0)
        poner (crash, 0, toca (lleva (crash) ? 0.7 : 0.25), 95);

    // El patrón puede medir 1, 2 o 4 compases.
    for (auto& pista : nueva.pasos)
        for (size_t s = (size_t) largo; s < pista.size(); ++s)
            pista[s] = pista[s - (size_t) largo];

    if (crash >= 0 && nueva.numPasos > largo)
        poner (crash, largo, false);

    // A veces, un remate de tom al final.
    if (tom >= 0 && toca (0.3))
        for (int i = 0; i < 4; ++i)
            if (i == 3 || toca (0.65))
                poner (tom, nueva.numPasos - 4 + i, true, 55 + 13 * i);

    // El abierto y el cerrado no suenan a la vez.
    if (abierto >= 0 && cerrado >= 0)
        for (int s = 0; s < motor::maxPasos; ++s)
            if (leer (nueva, abierto, s).prendido)
                poner (cerrado, s, false);

    return nueva;
}

//==============================================================================
void OchoProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    juce::ValueTree raiz ("Ocho");
    raiz.setProperty ("version", 1, nullptr);
    // Por nombre: la lista de géneros puede cambiar de orden entre versiones.
    raiz.setProperty ("genero", generoElegido < 0 ? juce::String() : nombresDeGeneros()[generoElegido], nullptr);
    raiz.appendChild (parametros.copyState(), nullptr);

    for (int i = 0; i < numPistas; ++i)
    {
        juce::ValueTree pista ("Pista");
        pista.setProperty ("nombre", nombreDePista (i), nullptr);
        pista.setProperty ("tipo", tipos[(size_t) i].load(), nullptr);
        pista.setProperty ("nota", notas[(size_t) i].load(), nullptr);
        pista.setProperty ("candado", pistaCerrada (i), nullptr);
        raiz.appendChild (pista, nullptr);
    }

    for (const auto& patron : patrones)
    {
        juce::ValueTree hijo ("Patron");
        hijo.setProperty ("numPasos", patron.numPasos.load(), nullptr);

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
        parametros.replaceState (guardados.createCopy());

    seguido = -1;

    generoElegido = nombresDeGeneros().indexOf (raiz["genero"].toString());
    int numPista = 0, numPatron = 0;

    for (const auto& hijo : raiz)
    {
        if (hijo.hasType ("Pista") && numPista < numPistas)
        {
            const auto i = (size_t) numPista++;
            tipos[i] = juce::jlimit (0, nombresDeTipos().size() - 1, (int) hijo["tipo"]);
            notas[i] = juce::jlimit (0, 127, (int) hijo["nota"]);
            cerradas[i] = (bool) hijo["candado"];     // los proyectos de antes no lo traen: abierto
            const juce::ScopedLock candado (candadoNombres);
            nombres[i] = hijo["nombre"].toString();
        }
        else if (hijo.hasType ("Patron") && numPatron < numPatrones)
        {
            auto& patron = patrones[(size_t) numPatron++];
            const int largo = hijo["numPasos"];
            patron.numPasos = largo == 16 || largo == 64 ? largo : 32;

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
