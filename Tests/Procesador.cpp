// Prueba el plugin por dentro, saca fotos de la ventana y deja un estado
// guardado para que OchoHost se lo cargue al VST3 compilado.
#include "../Source/PluginProcessor.h"
#include "../Source/Puente.h"
#include "../Source/Arrastre.h"
#include "../Source/Dibujos.h"

#include <ole2.h>
#include <shellapi.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <iostream>
#include <map>
#include <set>
#include <stdexcept>
#include <vector>

namespace
{
constexpr double hz = 48000.0, bpm = 120.0, porNegra = 60.0 * hz / bpm;
int fallas = 0;

void revisar (bool bien, const juce::String& que)
{
    if (! bien && ++fallas < 30)
        std::cout << "  FALLA: " << que.toRawUTF8() << std::endl;
}

struct Cabezal final : juce::AudioPlayHead
{
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo info;
        info.setIsPlaying (tocando);
        info.setBpm (bpm);
        info.setPpqPosition (ppq);
        return info;
    }

    bool tocando = true;
    double ppq = 0.0;
};

struct Evento { juce::int64 muestra; int canal, nota, fuerza; bool prende; };
struct Entrada { juce::int64 muestra; int nota; bool prende; float fuerza = 1.0f; };

// Toca "negras" con loop de FL cada "loop" negras (0 = sin loop) y al final da Stop.
std::vector<Evento> tocar (OchoProcessor& ocho, double negras, double loop, int tamano, const std::vector<Entrada>& entran = {},
                           const std::function<void (juce::int64)>& alAvanzar = {})
{
    Cabezal cabezal;
    ocho.setPlayHead (&cabezal);
    ocho.setRateAndBufferSizeDetails (hz, 2048);
    ocho.prepareToPlay (hz, 2048);
    std::vector<Evento> salen;
    juce::Random azar (7);
    const auto total = (juce::int64) std::llround (negras * porNegra);
    const auto largo = (juce::int64) std::llround (loop * porNegra);
    juce::int64 hechas = 0;

    const auto bloque = [&] (int n)
    {
        juce::AudioBuffer<float> audio (2, n);
        juce::MidiBuffer midi;

        for (const auto& e : entran)
            if (cabezal.tocando && e.muestra >= hechas && e.muestra < hechas + n)
                midi.addEvent (e.prende ? juce::MidiMessage::noteOn (1, e.nota, e.fuerza) : juce::MidiMessage::noteOff (1, e.nota),
                               (int) (e.muestra - hechas));

        ocho.processBlock (audio, midi);

        for (const auto meta : midi)
        {
            const auto m = meta.getMessage();
            if (m.isNoteOnOrOff())      // los controles son las salidas del Mixer
                salen.push_back ({ hechas + meta.samplePosition, m.getChannel(), m.getNoteNumber(), m.getVelocity(), m.isNoteOn() });
        }

        hechas += n;
    };

    while (hechas < total)
    {
        if (alAvanzar)
            alAvanzar (hechas);

        auto n = juce::jmin<juce::int64> (total - hechas, tamano > 0 ? tamano : 1 + azar.nextInt (2048));
        const auto lugar = largo > 0 ? hechas % largo : hechas;

        if (largo > 0)
            n = juce::jmin (n, largo - lugar);

        cabezal.ppq = (double) lugar / porNegra;
        bloque ((int) n);
    }

    cabezal.tocando = false;
    bloque (64);
    ocho.setPlayHead (nullptr);

    // Cada pista toca una a la vez; las ordenes de sonido (canales 9 a 16) se pueden juntar.
    std::map<int, int> sonando;
    for (const auto& e : salen)
    {
        auto& s = sonando[e.canal <= 8 ? e.canal : e.canal * 128 + e.nota];
        s += e.prende ? 1 : -1;
        revisar (s == 0 || s == 1, "prendida y apagada no van en par");
    }
    for (const auto& [cual, s] : sonando)
        revisar (s == 0, "nota colgada");

    return salen;
}

std::vector<Evento> soloPrendidas (const std::vector<Evento>& todos)
{
    std::vector<Evento> v;
    for (const auto& e : todos)
        if (e.prende)
            v.push_back (e);
    return v;
}

void poner (OchoProcessor& ocho, const char* idParametro, float valor)
{
    auto* p = ocho.parametros.getParameter (idParametro);
    p->setValueNotifyingHost (p->convertTo0to1 (valor));
}

void guardarFoto (const juce::Image& imagen, const juce::File& archivo)
{
    archivo.deleteFile();
    juce::FileOutputStream salida (archivo);
    revisar (salida.openedOk() && juce::PNGImageFormat().writeImageToStream (imagen, salida), "no se guardó la foto");
}

void foto (OchoProcessor& ocho, const juce::File& archivo)
{
    ocho.dejarDeEstrenar();     // si no, abre en las librerias
    const std::unique_ptr<juce::AudioProcessorEditor> ventana (ocho.createEditor());
    guardarFoto (ventana->createComponentSnapshot (ventana->getLocalBounds(), true, 1.5f), archivo);
}
}

// Busca la cuadrícula por su tamaño y le hace clics de verdad.
juce::Component* buscarCuadricula (juce::Component& c)
{
    if (c.getWidth() == 812 && c.getHeight() == 424)
        return &c;

    for (auto* hijo : c.getChildren())
        if (auto* encontrada = buscarCuadricula (*hijo))
            return encontrada;

    return nullptr;
}

juce::TextButton* buscarBoton (juce::Component& c, const juce::String& texto)
{
    if (auto* boton = dynamic_cast<juce::TextButton*> (&c); boton != nullptr && boton->getButtonText() == texto)
        return boton;

    for (auto* hijo : c.getChildren())
        if (auto* encontrado = buscarBoton (*hijo, texto))
            return encontrado;

    return nullptr;
}

void probarClics (const juce::File& archivo)
{
    OchoProcessor ocho;
    ocho.dejarDeEstrenar();
    const std::unique_ptr<juce::AudioProcessorEditor> ventana (ocho.createEditor());
    auto* rejilla = buscarCuadricula (*ventana);
    revisar (rejilla != nullptr, "no aparece la cuadricula");

    if (rejilla == nullptr)
        return;

    const auto centro = [] (int pista, int paso) { return juce::Point<float> (((float) paso + 0.5f) * 812.0f / 32.0f, ((float) pista + 0.5f) * 53.0f); };
    const auto evento = [&] (juce::Point<float> donde, juce::ModifierKeys teclas)
    {
        const auto ahora = juce::Time::getCurrentTime();
        return juce::MouseEvent (juce::Desktop::getInstance().getMainMouseSource(), donde, teclas, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                                 rejilla, rejilla, ahora, donde, ahora, 1, false);
    };
    const juce::ModifierKeys izquierdo (juce::ModifierKeys::leftButtonModifier), derecho (juce::ModifierKeys::rightButtonModifier);
    const auto cuantos = [&] { int n = 0; for (int i = 0; i < 8; ++i) for (int s = 0; s < 64; ++s) n += ocho.patrones[0].leer (i, s).prendido; return n; };

    rejilla->mouseDown (evento (centro (0, 0), izquierdo));
    rejilla->mouseUp (evento (centro (0, 0), izquierdo));
    revisar (cuantos() == 1 && ocho.patrones[0].leer (0, 0).prendido, "un clic prende un paso");

    // Arrastre rapido del paso 0 al 15: no debe dejar huecos.
    rejilla->mouseDown (evento (centro (3, 0), izquierdo));
    rejilla->mouseDrag (evento (centro (3, 15), izquierdo));
    rejilla->mouseUp (evento (centro (3, 15), izquierdo));
    revisar (cuantos() == 17, "arrastrar pinta 16 pasos seguidos");

    rejilla->mouseDown (evento (centro (0, 0), izquierdo));
    rejilla->mouseUp (evento (centro (0, 0), izquierdo));
    revisar (cuantos() == 16, "otro clic apaga el paso");

    juce::MouseWheelDetails rueda {};
    rueda.deltaY = -0.1f;
    rejilla->mouseWheelMove (evento (centro (3, 2), {}), rueda);
    revisar (ocho.patrones[0].leer (3, 2).fuerza == motor::Paso().fuerza - 5, "la rueda baja la fuerza");

    rejilla->mouseDown (evento (centro (6, 30), derecho));
    revisar (ocho.patrones[0].leer (6, 30).prendido, "clic derecho prende y abre el panel");
    const auto imagen = ventana->createComponentSnapshot (ventana->getLocalBounds(), true, 1.0f);
    archivo.deleteFile();
    juce::FileOutputStream salida (archivo);
    revisar (salida.openedOk() && juce::PNGImageFormat().writeImageToStream (imagen, salida), "no se guardo la foto");

    // Al hacer clic, el boton encendido debe ser el que se escogio, no el anterior.
    for (const auto& par : { std::pair<const char*, const char*> { "C", "A" }, { "A", "C" }, { "Libre", "Canci\xc3\xb3n" } })
    {
        auto* nuevo = buscarBoton (*ventana, juce::String::fromUTF8 (par.second));
        auto* viejo = buscarBoton (*ventana, juce::String::fromUTF8 (par.first));
        revisar (nuevo != nullptr && viejo != nullptr, "faltan botones de patron o modo");

        if (nuevo == nullptr || viejo == nullptr)
            continue;

        viejo->onClick();
        nuevo->onClick();
        revisar (nuevo->getToggleState() && ! viejo->getToggleState(), "se queda encendido el boton anterior: " + viejo->getButtonText());
        viejo->onClick();
        revisar (viejo->getToggleState() && ! nuevo->getToggleState(), "no regresa el boton: " + viejo->getButtonText());
    }

    auto* borrar = buscarBoton (*ventana, "Borrar todo");
    auto* deshacer = buscarBoton (*ventana, "Deshacer");
    revisar (borrar != nullptr && deshacer != nullptr, "faltan Borrar todo o Deshacer");

    if (borrar == nullptr || deshacer == nullptr)
        return;

    ocho.patrones[1].escribir (0, 0, motor::Paso { true, 80, 100, motor::Redoble::ninguno });
    const int antes = cuantos();
    revisar (! deshacer->isEnabled(), "Deshacer prendido sin nada que regresar");
    borrar->onClick();
    revisar (antes == 17 && cuantos() == 0, "Borrar todo deja golpes");
    revisar (ocho.patrones[1].leer (0, 0).prendido, "Borrar todo toco otro patron");
    borrar->onClick();      // otro clic no debe perder lo borrado
    revisar (deshacer->isEnabled(), "Deshacer apagado tras borrar");
    foto (ocho, archivo.getSiblingFile ("borrado.png"));
    deshacer->onClick();
    revisar (cuantos() == antes && ! deshacer->isEnabled(), "Deshacer no regresa la cuadricula");
}

// Una pista que pega junto con otra, con su propio sonido, en un solo patron.
void armarOmnisphere (const juce::File& carpeta);

// Omnisphere deja mover STEAM a otro disco: en su lugar queda un acceso directo, o nada.
void probarCarpeta (const juce::File& carpeta)
{
    const auto aqui = carpeta.getChildFile ("carpetas");
    aqui.deleteRecursively();
    const auto conSonidos = [&aqui] (const juce::String& donde)
    {
        const auto omnisphere = aqui.getChildFile (donde);
        const auto db = omnisphere.getChildFile ("Settings Library/Patches/Factory/Una.db");
        db.create();
        return omnisphere;
    };

    const auto otro = conSonidos ("otro disco/STEAM/Omnisphere"), normal = conSonidos ("normal/Spectrasonics/STEAM/Omnisphere");
    const auto movida = aqui.getChildFile ("movida/Spectrasonics/STEAM/Omnisphere"), perdida = aqui.getChildFile ("perdida/Spectrasonics/STEAM/Omnisphere");
    const auto enlace = aqui.getChildFile ("movida/Spectrasonics/STEAM.lnk");
    enlace.getParentDirectory().createDirectory();
    perdida.getParentDirectory().createDirectory();
    revisar (otro.getParentDirectory().createShortcut ("STEAM", enlace) && enlace.existsAsFile(), "no se hizo el acceso directo de la prueba");

    revisar (sonidos::buscarCarpeta (normal, {}) == normal, "ya no usa la carpeta de fabrica");
    // El acceso directo da la ruta larga y la de la prueba puede venir corta (MIPC~1).
    const auto esOtro = [&otro] (const juce::File& cual) { return cual.isDirectory() && cual.getFileIdentifier() == otro.getFileIdentifier(); };
    revisar (esOtro (sonidos::buscarCarpeta (movida, {})), "no sigue el acceso directo de STEAM: " + sonidos::buscarCarpeta (movida, {}).getFullPathName());
    revisar (sonidos::buscarCarpeta (perdida, {}) == perdida, "inventa una carpeta");
    revisar (sonidos::buscarCarpeta (perdida, otro) == otro && sonidos::buscarCarpeta (normal, otro) == otro, "no respeta la escogida");
    revisar (sonidos::buscarCarpeta (normal, perdida) == normal, "se queda con una escogida que ya no esta");

    for (const auto& escogida : { otro, otro.getParentDirectory(), otro.getParentDirectory().getParentDirectory(), enlace })
        revisar (esOtro (sonidos::carpetaDesde (escogida)), "no la encuentra desde " + escogida.getFullPathName());

    revisar (sonidos::carpetaDesde (aqui.getChildFile ("normal")) == normal, "no la encuentra desde la que trae Spectrasonics");
    revisar (sonidos::carpetaDesde (perdida) == juce::File() && sonidos::carpetaDesde ({}) == juce::File(), "acepta una carpeta sin sonidos");

    // Sin encontrarla, la ventana ofrece buscarla; al escogerla quedan sus librerias, tambien para la siguiente rola.
    const auto deVerdad = aqui.getChildFile ("de verdad/STEAM/Omnisphere");
    armarOmnisphere (deVerdad);
    OchoProcessor ocho;
    ocho.carpetaEscogida = aqui.getChildFile ("ajustes/Omnisphere.txt");
    ocho.buscarOmnisphere (perdida);
    revisar (ocho.catalogo().empty() && ocho.carpetaDeOmnisphere == perdida, "encontro sonidos donde no hay");

    {
        std::unique_ptr<juce::AudioProcessorEditor> ventana (ocho.createEditor());
        auto* buscar = buscarBoton (*ventana, "Buscar la carpeta STEAM");
        revisar (buscar != nullptr && buscar->isVisible() && buscar->getParentComponent()->isVisible(), "no ofrece buscar la carpeta");
        guardarFoto (ventana->createComponentSnapshot (ventana->getLocalBounds(), true, 1.5f), carpeta.getChildFile ("sin-steam.png"));
    }

    revisar (ocho.usarCarpeta (perdida).isNotEmpty() && ocho.carpetaDeOmnisphere == perdida && ! ocho.carpetaEscogida.exists(), "acepto una carpeta sin sonidos");
    revisar (ocho.usarCarpeta (deVerdad.getParentDirectory()).isEmpty() && ocho.carpetaDeOmnisphere == deVerdad && ! ocho.catalogo().empty(), "no uso la carpeta escogida");

    {
        std::unique_ptr<juce::AudioProcessorEditor> ventana (ocho.createEditor());
        auto* buscar = buscarBoton (*ventana, "Buscar la carpeta STEAM");
        auto* una = buscarBoton (*ventana, "Todas");
        revisar (buscar != nullptr && ! buscar->isVisible(), "sigue pidiendo la carpeta");
        revisar (una != nullptr && una->isVisible() && una->getParentComponent()->isVisible(), "no ensena las librerias que encontro");
    }

    OchoProcessor luego;
    luego.carpetaEscogida = ocho.carpetaEscogida;
    luego.buscarOmnisphere (perdida);
    revisar (luego.carpetaDeOmnisphere == deVerdad && ! luego.catalogo().empty(), "no se acuerda de la carpeta en otra rola");

    // La carpeta de MIDI Learn puede no estar: la hace.
    sonidos::archivoDeLista (deVerdad).getParentDirectory().deleteRecursively();
    luego.elegirLibrerias ({ "Uno" });
    revisar (luego.hacerLista().isEmpty() && sonidos::archivoDeLista (deVerdad).existsAsFile(), "no guarda la lista si falta su carpeta");
}

void probarCapas (const juce::File& carpeta)
{
    using motor::Paso;
    const Paso golpe { true, 100, 100, motor::Redoble::ninguno };
    OchoProcessor ocho;
    for (int i = 0; i < 8; ++i)
        poner (ocho, OchoProcessor::id ("dinamica", i).toRawUTF8(), 0.0f);

    ocho.patrones[0].numPasos = 16;
    ocho.patrones[0].escribir (1, 4, golpe);
    ocho.patrones[0].escribir (1, 12, golpe);
    ocho.patrones[0].escribir (2, 7, golpe);
    revisar (ocho.ponerCapa (2, 1).isNotEmpty() && ocho.capaDePista (2).de == 1, "no se puso la capa");
    ocho.ajustarCapa (0, 2, 50, -5);
    revisar (! ocho.puedeSerCapa (3, 2) && ! ocho.puedeSerCapa (1, 0) && ! ocho.puedeSerCapa (2, 2) && ocho.puedeSerCapa (3, 1), "a quien puede acompanar");
    ocho.ponerCapa (1, 0);
    revisar (ocho.capaDePista (1).de < 0, "dejo una capa de una capa");

    const auto deCanal = [] (const std::vector<Evento>& todos, int canal)
    {
        std::vector<Evento> v;
        for (const auto& e : soloPrendidas (todos))
            if (e.canal == canal)
                v.push_back (e);
        return v;
    };
    const auto juntas = [&] (const std::vector<Evento>& todos, size_t cuantas, const juce::String& que)
    {
        const auto base = deCanal (todos, 2), capa = deCanal (todos, 3);
        bool bien = base.size() == cuantas && capa.size() == cuantas;
        for (size_t i = 0; bien && i < base.size(); ++i)
            bien = base[i].muestra == capa[i].muestra && capa[i].nota == 55 && base[i].nota == 60
                && std::abs (capa[i].fuerza * 2 - base[i].fuerza) <= 2;
        revisar (bien, que);
    };
    juntas (tocar (ocho, 4.0, 0.0, 0), 2, "la capa no pega con su pista");

    // El pad de la pista toca las dos y el de la capa solo la suya.
    const std::vector<Entrada> pads { { 6000, 37, true }, { 30000, 38, true } };
    ocho.patrones[0].escribir (1, 4, Paso());
    ocho.patrones[0].escribir (1, 12, Paso());
    const auto tocados = tocar (ocho, 4.0, 0.0, 480, pads);
    revisar (deCanal (tocados, 2).size() == 1 && deCanal (tocados, 3).size() == 2, "los pads no tocan la capa");
    ocho.grabar (true);
    tocar (ocho, 4.0, 0.0, 480, pads);
    ocho.escribirLoGrabado();
    ocho.grabar (false);
    int propios = 0;
    for (int s = 0; s < 16; ++s)
        propios += ocho.patrones[0].leer (2, s).prendido;
    revisar (propios == 1, "grabar le puso golpes a la capa");
    ocho.patrones[0].escribir (1, 4, golpe);

    // Mute de la pista calla a las dos.
    poner (ocho, "mute2", 1.0f);
    revisar (deCanal (tocar (ocho, 4.0, 0.0, 480), 3).empty(), "Mute no calla a la capa");
    poner (ocho, "mute2", 0.0f);

    // Se guarda con el proyecto; en los de antes no hay ninguna.
    juce::MemoryBlock estado, vacio;
    ocho.getStateInformation (estado);
    OchoProcessor().getStateInformation (vacio);
    OchoProcessor otro;
    otro.setStateInformation (estado.getData(), (int) estado.getSize());
    const auto suya = otro.patrones[0].leerCapa (2);
    revisar (suya.de == 1 && suya.fuerza == 50 && suya.afinacion == -5 && otro.patrones[1].leerCapa (2).de < 0, "la capa no regresa con el proyecto");
    otro.setStateInformation (vacio.getData(), (int) vacio.getSize());
    revisar (otro.patrones[0].leerCapa (2).de < 0, "un proyecto sin capas se queda con las de antes");

    // Ni un genero, ni Nuevo ritmo, ni Borrar todo tocan la capa ni sus golpes guardados.
    juce::Random azar (3);
    const auto intacta = [&] (const juce::String& que)
    {
        bool bien = ocho.capaDePista (2).de == 1;
        for (int s = 0; s < 16; ++s)
            bien = bien && ocho.patrones[0].leer (2, s).prendido == (s == 7);
        revisar (bien, que + " toco la capa");
    };
    for (int g = 0; g < ocho.nombresDeGeneros().size(); ++g)
    {
        ocho.cargarGenero (g);
        intacta (ocho.nombresDeGeneros()[g]);
        bool suena = false;
        for (int s = 0; s < 32; ++s)
            suena = suena || ocho.patrones[0].leer (1, s).prendido;
        OchoProcessor limpio;
        limpio.cargarGenero (g);
        bool deberia = false;
        for (int s = 0; s < 32; ++s)
            deberia = deberia || limpio.patrones[0].leer (1, s).prendido || limpio.patrones[0].leer (2, s).prendido;
        revisar (suena == deberia, ocho.nombresDeGeneros()[g] + ": la tarola y su capa se quedan calladas");
        ocho.nuevoRitmo (azar);
        intacta ("Nuevo ritmo");
    }

    ocho.dejarDeEstrenar();
    {
        // Clic en su fila: abre el panel y no cambia golpes.
        const std::unique_ptr<juce::AudioProcessorEditor> ventana (ocho.createEditor());
        auto* rejilla = buscarCuadricula (*ventana);
        revisar (rejilla != nullptr, "no aparece la cuadricula");
        if (rejilla != nullptr)
        {
            const juce::Point<float> donde (400.0f, 2.5f * 53.0f);
            const auto ahora = juce::Time::getCurrentTime();
            const juce::MouseEvent clic (juce::Desktop::getInstance().getMainMouseSource(), donde, juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier),
                                         0.0f, 0.0f, 0.0f, 0.0f, 0.0f, rejilla, rejilla, ahora, donde, ahora, 1, false);
            rejilla->mouseDown (clic);
            rejilla->mouseUp (clic);
            intacta ("un clic");
            auto* quitar = buscarBoton (*ventana, "Quitar capa");
            revisar (quitar != nullptr && quitar->getParentComponent()->isVisible(), "no abre el panel de la capa");
            guardarFoto (ventana->createComponentSnapshot (ventana->getLocalBounds(), true, 1.5f), carpeta.getChildFile ("capa.png"));
            if (quitar != nullptr)
                quitar->onClick();
            revisar (ocho.capaDePista (2).de < 0 && ocho.patrones[0].leer (2, 7).prendido, "Quitar capa no la quita");
            ocho.deshacer();
            intacta ("Deshacer");
        }
    }

    // Biblioteca, con sus pistas en otro orden.
    ocho.carpetaDePatrones = carpeta.getChildFile ("biblioteca-de-capas");
    ocho.carpetaDePatrones.deleteRecursively();
    ocho.guardarEnBiblioteca ("Con capa");
    OchoProcessor cambiada;
    cambiada.ponerInstrumento (1, motor::Tipo::ride);
    cambiada.ponerInstrumento (7, motor::Tipo::snare);
    const auto archivos = ocho.patronesGuardados();
    revisar (archivos.size() == 1, "no se guardo el de la capa");
    if (! archivos.isEmpty())
        cambiada.cargarDeBiblioteca (archivos[0]);
    const auto cargada = cambiada.capaDePista (2);
    revisar (cargada.de == 7 && cargada.fuerza == 50 && cargada.afinacion == -5, "la capa no regresa de la biblioteca");

    ocho.limpiarPatron();
    revisar (ocho.capaDePista (2).de == 1, "Borrar todo quito la capa");
}

// En Cancion la cuadricula sigue al patron que suena, sin mover el parametro.
void probarSeguir()
{
    OchoProcessor ocho;
    ocho.dejarDeEstrenar();
    const std::unique_ptr<juce::AudioProcessorEditor> ventana (ocho.createEditor());
    auto* rejilla = buscarCuadricula (*ventana);
    juce::TextButton* letras[8] = {};
    for (int i = 0; i < 8; ++i)
        letras[i] = buscarBoton (*ventana, juce::String::charToString ((juce::juce_wchar) ('A' + i)));
    auto* libre = buscarBoton (*ventana, "Libre");
    revisar (rejilla != nullptr && libre != nullptr && letras[0] != nullptr && letras[7] != nullptr, "faltan botones para seguir");

    if (rejilla == nullptr || libre == nullptr || letras[0] == nullptr || letras[7] == nullptr)
        return;

    const auto suena = [&] (int patron)
    {
        ocho.patronSonando = patron;
        juce::Thread::sleep (80);
        juce::Timer::callPendingTimersSynchronously();
    };
    const auto seVe = [&] (int patron, const juce::String& que)
    {
        bool bien = ocho.numPatronEnPantalla() == patron;
        for (int i = 0; i < 8; ++i)
            bien = bien && letras[i]->getToggleState() == (i == patron);
        revisar (bien, que);
    };
    const auto parametro = [&] { return (int) ocho.parametros.getRawParameterValue ("patron")->load(); };
    const auto clic = [&] (int paso)
    {
        const auto donde = juce::Point<float> (((float) paso + 0.5f) * 812.0f / 32.0f, 26.5f);
        const auto ahora = juce::Time::getCurrentTime();
        return juce::MouseEvent (juce::Desktop::getInstance().getMainMouseSource(), donde, juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier),
                                 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, rejilla, rejilla, ahora, donde, ahora, 1, false);
    };

    suena (2);
    seVe (0, "en Libre no debe seguir");
    suena (-1);

    poner (ocho, "modo", 1.0f);
    suena (2);
    seVe (2, "no siguio al C");
    revisar (parametro() == 0, "seguir movio el parametro");

    rejilla->mouseDown (clic (5));
    suena (3);
    seVe (2, "cambio a medio pintar");
    rejilla->mouseUp (clic (5));
    revisar (ocho.patrones[2].leer (0, 5).prendido && ! ocho.patrones[0].leer (0, 5).prendido && ! ocho.patrones[3].leer (0, 5).prendido,
             "pinto en otro patron");
    suena (3);
    seVe (3, "no alcanzo a la seccion al soltar");

    letras[0]->onClick();
    seVe (0, "el clic no regresa al A");
    suena (3);
    seVe (0, "le quito de la vista el que escogio");
    suena (7);
    seVe (7, "no siguio a la seccion nueva");
    suena (-1);
    seVe (7, "con Stop debe quedarse en el ultimo");

    ocho.patrones[7].escribir (0, 0, { true, 80, 100, motor::Redoble::ninguno });
    ocho.limpiarPatron();
    revisar (! ocho.patrones[7].leer (0, 0).prendido && ocho.patrones[2].leer (0, 5).prendido, "borro otro patron");
    ocho.deshacer();
    seVe (7, "Deshacer no ensena el que regreso");
    revisar (ocho.patrones[7].leer (0, 0).prendido, "Deshacer no lo regreso");

    suena (2);
    libre->onClick();
    seVe (2, "al pasar a Libre brinco de patron");
    revisar (parametro() == 2, "Libre tocaria otro patron");
}

void probarBiblioteca (const juce::File& carpeta)
{
    const auto lugar = carpeta.getChildFile ("biblioteca-de-prueba");
    lugar.deleteRecursively();
    OchoProcessor uno, otro;
    uno.carpetaDePatrones = otro.carpetaDePatrones = lugar;
    revisar (uno.patronesGuardados().isEmpty(), "la biblioteca no empieza vacia");
    uno.guardarEnBiblioteca ("Vacio");
    revisar (uno.patronesGuardados().isEmpty(), "guardo un patron vacio");

    uno.cargarGenero (uno.nombresDeGeneros().indexOf ("Trap"));
    uno.patrones[0].numPasos = 64;
    uno.patrones[0].escribir (1, 63, { true, 45, 50, motor::Redoble::tresillo });
    poner (uno, "swing4", 35.0f);
    poner (uno, "dinamica1", 2.0f);
    uno.guardarEnBiblioteca (txt ("Ni\xc3\xb1o: 1/2"));
    uno.guardarEnBiblioteca (txt ("Ni\xc3\xb1o: 1/2"));
    uno.guardarEnBiblioteca ("   ");
    auto archivos = uno.patronesGuardados();
    revisar (archivos.size() == 2, "repetir el nombre debe guardar otro, no encimar");

    if (archivos.isEmpty())
        return;

    const auto iguales = [] (OchoProcessor& a, size_t pa, OchoProcessor& b, size_t pb)
    {
        for (int i = 0; i < 8; ++i)
            for (int s = 0; s < 64; ++s)
                if (a.patrones[pa].leer (i, s).empacar() != b.patrones[pb].leer (i, s).empacar() && (a.patrones[pa].leer (i, s).prendido || b.patrones[pb].leer (i, s).prendido))
                    return false;
        return a.patrones[pa].numPasos == b.patrones[pb].numPasos;
    };
    const auto numero = [] (OchoProcessor& o, const char* p) { return o.parametros.getRawParameterValue (p)->load(); };

    // En otra rola, en el patron C, sin tocar el A.
    poner (otro, "patron", 2.0f);
    otro.patrones[0].escribir (0, 3, { true, 80, 100, motor::Redoble::ninguno });
    otro.cargarDeBiblioteca (archivos[0]);
    revisar (iguales (uno, 0, otro, 2), "el patron no regresa igual");
    revisar (std::abs (numero (otro, "swing4") - 35.0f) < 0.6f && std::abs (numero (otro, "dinamica1") - 2.0f) < 0.1f, "swing o dinamica no regresan");
    revisar (otro.patrones[0].leer (0, 3).prendido, "cargar toco otro patron");
    otro.deshacer();
    revisar (! otro.patrones[2].leer (0, 0).prendido, "Deshacer no quita lo cargado");

    // Con las pistas en otro orden, cada sonido busca la de su tipo.
    OchoProcessor revuelto;
    revuelto.ponerInstrumento (0, motor::Tipo::snare);
    revuelto.ponerInstrumento (1, motor::Tipo::kick);
    revuelto.ponerInstrumento (3, motor::Tipo::otro);
    const auto mensaje = revuelto.cargarDeBiblioteca (archivos[0]);
    revisar (revuelto.patrones[0].leer (0, 63).prendido && revuelto.patrones[0].leer (1, 0).prendido, "no busco la pista por tipo");
    revisar (mensaje.contains ("Closed Hat"), "no avisa que falta pista");

    // Archivos rotos: no truenan ni borran lo que hay.
    const auto roto = lugar.getChildFile ("roto.json");
    for (const char* texto : { "", "hola", "{}", "{\"compases\":3,\"pistas\":[]}", "{\"compases\":1,\"pistas\":[5,{\"tipo\":\"Kick\",\"numero\":1,\"pasos\":[{\"paso\":-4},{\"paso\":99999},7]}]}" })
    {
        roto.replaceWithText (texto);
        const auto antes = revuelto.patrones[0].leer (1, 0).empacar();
        revuelto.cargarDeBiblioteca (roto);
        revisar (revuelto.patrones[0].leer (1, 0).empacar() == antes, "un archivo roto cambio el patron");
    }

    foto (otro, carpeta.getChildFile ("biblioteca.png"));
    lugar.deleteRecursively();
}

// Deshacer regresa swing y dinamica solo si lo que se deshace los cambio.
void probarDeshacerAjustes (const juce::File& carpeta)
{
    const auto lugar = carpeta.getChildFile ("biblioteca-de-prueba");
    lugar.deleteRecursively();
    OchoProcessor ocho;
    ocho.carpetaDePatrones = lugar;
    juce::Random azar (3);
    const auto numero = [&] (const juce::String& p) { return ocho.parametros.getRawParameterValue (p)->load(); };
    const auto perillas = [&] (float swing, float dinamica)
    {
        for (int i = 0; i < 8; ++i)
        {
            poner (ocho, OchoProcessor::id ("swing", i).toRawUTF8(), swing);
            poner (ocho, OchoProcessor::id ("dinamica", i).toRawUTF8(), dinamica);
        }
    };
    const auto siguen = [&] (float swing, float dinamica, const juce::String& que)
    {
        for (int i = 0; i < 8; ++i)
            revisar (std::abs (numero (OchoProcessor::id ("swing", i)) - swing) < 0.01f
                     && std::abs (numero (OchoProcessor::id ("dinamica", i)) - dinamica) < 0.01f, que);
    };

    ocho.cargarGenero (ocho.nombresDeGeneros().indexOf ("Lo-fi"));
    ocho.guardarEnBiblioteca ("Uno");
    const auto archivos = ocho.patronesGuardados();
    revisar (archivos.size() == 1, "no guardo para probar Deshacer");

    perillas (13.0f, 2.0f);
    ocho.cargarDeBiblioteca (archivos[0]);
    revisar (std::abs (numero ("swing1") - 13.0f) > 1.0f, "la prueba no cambia el swing");
    ocho.deshacer();
    siguen (13.0f, 2.0f, "Deshacer no regresa las perillas tras la biblioteca");

    ocho.cargarGenero (ocho.nombresDeGeneros().indexOf ("Trap"));
    ocho.deshacer();
    siguen (13.0f, 2.0f, "Deshacer no regresa las perillas tras el genero");

    revisar (ocho.nombresDeGeneros()[ocho.numGeneroElegido()] == "Lo-fi", "Deshacer no regresa el genero");

    ocho.elegirCualquierGenero();
    ocho.cargarGenero (0);
    ocho.cargarGenero (1);
    ocho.deshacer();
    revisar (ocho.numGeneroElegido() == 0, "Deshacer no regresa el genero de en medio");
    ocho.deshacer();
    revisar (ocho.numGeneroElegido() == -1, "Deshacer no regresa a Cualquiera");

    // Un borrado o la biblioteca no cambian el genero: Deshacer tampoco.
    ocho.cargarDeBiblioteca (archivos[0]);
    ocho.cargarGenero (2);
    ocho.limpiarPatron();
    ocho.elegirCualquierGenero();
    ocho.deshacer();
    revisar (ocho.numGeneroElegido() == -1, "Deshacer un borrado cambio el genero");
    ocho.deshacer();
    ocho.deshacer();

    ocho.nuevoRitmo (azar);
    ocho.nuevoRitmo (azar);
    ocho.deshacer();
    ocho.deshacer();
    siguen (13.0f, 2.0f, "Deshacer no regresa las perillas tras Nuevo ritmo");

    ocho.limpiarPatron();
    perillas (50.0f, 4.0f);
    ocho.deshacer();
    siguen (50.0f, 4.0f, "Deshacer un borrado movio las perillas");
    lugar.deleteRecursively();
}

juce::Component* buscarPorID (juce::Component& c, const juce::String& cual)
{
    if (c.getComponentID() == cual)
        return &c;

    for (auto* hijo : c.getChildren())
        if (auto* encontrado = buscarPorID (*hijo, cual))
            return encontrado;

    return nullptr;
}

// Con candado, Nuevo ritmo y los generos no tocan golpes, swing ni dinamica de la pista.
void probarCandado (const juce::File& archivo)
{
    juce::Random azar (11);
    const auto pista = [] (OchoProcessor& o, int i)
    {
        std::vector<std::uint32_t> v;
        for (auto& s : o.patrones[0].pasos[(size_t) i])
            v.push_back (s);
        return v;
    };
    const auto perilla = [] (OchoProcessor& o, const char* que, int i) { return o.parametros.getRawParameterValue (OchoProcessor::id (que, i))->load(); };
    const auto juntos = [] (OchoProcessor& o)
    {
        for (int s = 0; s < 64; ++s)
            if (o.patrones[0].leer (3, s).prendido && o.patrones[0].leer (4, s).prendido)
                return true;
        return false;
    };

    for (const int cerrada : { 0, 1, 3, 4, 6 })
        for (const int largo : { 16, 32, 64 })
        {
            OchoProcessor ocho;
            ocho.patrones[0].numPasos = largo;
            // Golpes que ningun genero trae, con probabilidad.
            for (int s = 1; s < 64; s += 5)
                ocho.patrones[0].escribir (cerrada, s, { true, 41, 73, motor::Redoble::doble });
            poner (ocho, OchoProcessor::id ("swing", cerrada).toRawUTF8(), 17.0f);
            poner (ocho, OchoProcessor::id ("dinamica", cerrada).toRawUTF8(), 2.0f);
            ocho.cerrarPista (cerrada, true);
            const auto suya = pista (ocho, cerrada);
            const auto sigue = [&] (const juce::String& que)
            {
                revisar (pista (ocho, cerrada) == suya, que + " cambio la pista cerrada " + juce::String (cerrada + 1));
                revisar (std::abs (perilla (ocho, "swing", cerrada) - 17.0f) < 0.01f && std::abs (perilla (ocho, "dinamica", cerrada) - 2.0f) < 0.01f,
                         que + " movio las perillas de la pista cerrada");
                revisar (ocho.patrones[0].numPasos == largo, que + " cambio los compases con candado");
                // Sin candado en un hat, algunos generos ya los traen juntos de fabrica.
                revisar ((cerrada != 3 && cerrada != 4) || ! juntos (ocho), que + " junto hat abierto y cerrado");
            };

            for (int g = 0; g < ocho.nombresDeGeneros().size(); ++g)
            {
                ocho.cargarGenero (g);
                sigue ("El genero");
                ocho.nuevoRitmo (azar);
                sigue ("Nuevo ritmo");
            }

            ocho.elegirCualquierGenero();
            const auto antes = pista (ocho, cerrada == 0 ? 1 : 0);
            bool cambiaOtra = false;
            for (int vez = 0; vez < 10; ++vez)
            {
                ocho.nuevoRitmo (azar);
                sigue ("Cualquiera");
                cambiaOtra = cambiaOtra || pista (ocho, cerrada == 0 ? 1 : 0) != antes;
            }
            revisar (cambiaOtra, "las pistas abiertas no cambian");

            ocho.limpiarPatron();
            revisar (pista (ocho, cerrada) != suya, "Borrar todo respeta el candado y no debe");
            ocho.deshacer();
            sigue ("Deshacer");
        }

    // Una sola pista abierta: cada clic debe cambiar algo.
    {
        OchoProcessor ocho;
        ocho.cargarGenero (ocho.nombresDeGeneros().indexOf ("Trap"));
        for (int i = 0; i < 8; ++i)
            ocho.cerrarPista (i, i != 1);
        for (int vez = 0; vez < 30; ++vez)
        {
            const auto antes = pista (ocho, 1);
            ocho.nuevoRitmo (azar);
            revisar (pista (ocho, 1) != antes, "un clic no cambio nada");
        }

        // Todas cerradas: no pasa nada y lo dice.
        ocho.cerrarPista (1, true);
        juce::MemoryBlock antes, despues;
        ocho.getStateInformation (antes);
        revisar (ocho.nuevoRitmo (azar).contains ("candado"), "no avisa que todas estan cerradas");
        revisar (ocho.cargarGenero (0).contains ("candado"), "el genero no avisa que todas estan cerradas");
        ocho.getStateInformation (despues);
        revisar (antes == despues, "con todas cerradas cambio algo");
    }

    // El boton, y que se guarde con el proyecto.
    OchoProcessor ocho;
    ocho.cargarGenero (0);
    ocho.dejarDeEstrenar();
    const std::unique_ptr<juce::AudioProcessorEditor> ventana (ocho.createEditor());
    auto* boton = dynamic_cast<juce::Button*> (buscarPorID (*ventana, "candado4"));
    revisar (boton != nullptr, "no aparece el candado");
    if (boton == nullptr)
        return;
    boton->setToggleState (true, juce::sendNotificationSync);
    revisar (ocho.pistaCerrada (3) && ! ocho.pistaCerrada (2), "el boton no cierra su pista");
    foto (ocho, archivo);

    juce::MemoryBlock estado;
    ocho.getStateInformation (estado);
    OchoProcessor copia;
    copia.cerrarPista (0, true);
    copia.setStateInformation (estado.getData(), (int) estado.getSize());
    revisar (copia.pistaCerrada (3) && ! copia.pistaCerrada (0), "el candado no se guarda");
}

// Cada clic de Nuevo ritmo les cambia los golpes, de forma que se note, a todas las pistas
// sin candado, y los de atras del genero siguen sonando en la tarola o en el clap.
// De 0 a 100, cada vez mas golpes. En 50 es lo que trae el genero.
void probarComplicado (const juce::File& carpeta)
{
    juce::Random azar (8);
    OchoProcessor ocho;
    const auto generos = ocho.nombresDeGeneros();
    constexpr int clics = 150;

    for (int g = 0; g < generos.size(); ++g)
    {
        std::array<double, 5> golpes {}, adornos {};     // adornos: redobles y golpes que no caen en el tiempo ni a la mitad

        for (size_t n = 0; n < 5; ++n)
        {
            ocho.cargarGenero (g);
            poner (ocho, "complicado", (float) n * 25.0f);

            for (int clic = 0; clic < clics; ++clic)
            {
                ocho.nuevoRitmo (azar);
                int suenan = 0;

                for (int i = 0; i < 8; ++i)
                    for (int s = 0; s < 32; ++s)
                        if (const auto p = ocho.patrones[0].leer (i, s); p.prendido)
                        {
                            ++suenan;
                            golpes[n] += 1.0 / clics;
                            adornos[n] += (p.redoble != motor::Redoble::ninguno || s % 2 == 1 ? 1.0 : 0.0) / clics;
                        }

                revisar (ocho.patrones[0].leer (0, 0).prendido, "sin bombo al inicio en " + generos[g]);
                revisar (suenan >= 8 && suenan <= 130, generos[g] + " en " + juce::String ((int) n * 25) + " con " + juce::String (suenan) + " golpes");
            }

            if (n > 0)
                revisar (golpes[n] > golpes[n - 1] + 2.0 && adornos[n] > adornos[n - 1],
                         generos[g] + " no sale mas complicado de " + juce::String ((int) n * 25 - 25) + " a " + juce::String ((int) n * 25));
        }

        revisar (golpes[4] > 1.8 * golpes[0], generos[g] + ": casi no hay diferencia entre 0 y 100");
    }

    // Moverla no cambia el ritmo: eso lo hace el boton.
    juce::MemoryBlock antes, despues;
    const auto golpesDe = [] (OchoProcessor& o)
    {
        std::vector<std::uint32_t> v;
        for (auto& patron : o.patrones)
            for (auto& pista : patron.pasos)
                for (auto& s : pista)
                    v.push_back (s);
        return v;
    };
    const auto comoEstaba = golpesDe (ocho);
    poner (ocho, "complicado", 12.0f);
    revisar (golpesDe (ocho) == comoEstaba, "mover Complicado cambio golpes");

    // Se guarda con el proyecto. Uno de antes de la perilla abre en 50, aunque estuviera en otro lado.
    const auto cuanto = [] (OchoProcessor& o) { return juce::roundToInt (o.parametros.getRawParameterValue ("complicado")->load()); };
    ocho.getStateInformation (antes);
    OchoProcessor copia;
    revisar (cuanto (copia) == 50, "Complicado no empieza en 50");
    copia.setStateInformation (antes.getData(), (int) antes.getSize());
    copia.getStateInformation (despues);
    revisar (cuanto (copia) == 12 && antes == despues, "Complicado no se guarda");

    const auto xml = juce::AudioProcessor::getXmlFromBinary (antes.getData(), (int) antes.getSize());
    int quitados = 0;
    for (auto* hijo : xml->getChildIterator())
        for (int i = hijo->getNumChildElements(); --i >= 0;)
            if (auto* p = hijo->getChildElement (i); p->getStringAttribute ("id") == "complicado")
            {
                hijo->removeChildElement (p, true);
                ++quitados;
            }
    revisar (quitados == 1, "no aparece Complicado en lo guardado");
    juce::MemoryBlock viejo;
    juce::AudioProcessor::copyXmlToBinary (*xml, viejo);
    copia.setStateInformation (viejo.getData(), (int) viejo.getSize());
    revisar (cuanto (copia) == 50, "un proyecto de antes no abre en 50, sino en " + juce::String (cuanto (copia)));
    revisar (golpesDe (copia) == comoEstaba, "un proyecto de antes pierde golpes");

    // FL reconoce las perillas por su lugar: la nueva va al final.
    juce::StringArray ids { "patron", "modo", "humano", "fill" };
    for (int i = 0; i < 8; ++i)
        for (const char* cual : { "swing", "dinamica", "mute" })
            ids.add (OchoProcessor::id (cual, i));
    ids.add ("complicado");
    juce::StringArray hay;
    for (auto* p : ocho.getParameters())
        if (const auto* conId = dynamic_cast<juce::AudioProcessorParameterWithID*> (p))
            hay.add (conId->paramID);
    revisar (hay == ids, "cambio el orden de los parametros: " + hay.joinIntoString (" "));

    // En la ventana: no se encima con nada y mueve el parametro.
    ocho.dejarDeEstrenar();
    const std::unique_ptr<juce::AudioProcessorEditor> ventana (ocho.createEditor());
    juce::Slider* perilla = nullptr;
    std::function<void (juce::Component&)> buscar = [&] (juce::Component& c)
    {
        if (c.getComponentID() == "complicado")
            perilla = dynamic_cast<juce::Slider*> (&c);
        for (auto* hijo : c.getChildren())
            buscar (*hijo);
    };
    buscar (*ventana);
    revisar (perilla != nullptr, "no aparece la perilla Complicado");

    if (perilla != nullptr)
    {
        revisar (juce::roundToInt (perilla->getValue()) == 12, "la perilla no ensena lo guardado");
        for (auto* otro : perilla->getParentComponent()->getChildren())
            revisar (otro == perilla || ! otro->isVisible() || ! otro->getBounds().intersects (perilla->getBounds()), "Complicado se encima con " + otro->getName());
        perilla->setValue (90.0, juce::sendNotificationSync);
        revisar (cuanto (ocho) == 90, "la perilla no mueve el parametro");
        revisar (juce::approximatelyEqual (perilla->getDoubleClickReturnValue(), 50.0), "con doble clic no regresa a 50");
    }

    ocho.cargarGenero (generos.indexOf ("Trap"));
    for (const int nivel : { 0, 50, 100 })
    {
        poner (ocho, "complicado", (float) nivel);
        ocho.nuevoRitmo (azar);
        foto (ocho, carpeta.getChildFile ("complicado-" + juce::String (nivel) + ".png"));
    }
}

// nivel: lo que marca la perilla Complicado.
void probarQueCambienTodas (float nivel)
{
    std::cout << "  Complicado en " << nivel << std::endl;
    constexpr int clics = 60;
    juce::Random azar (21);
    using Oido = std::vector<int>;
    // Un golpe casi sin fuerza no cuenta: no se nota.
    const auto oido = [] (OchoProcessor& o, int pista)
    {
        Oido v;
        for (int s = 0; s < o.patrones[0].numPasos; ++s)
        {
            const auto p = o.patrones[0].leer (pista, s);
            v.push_back (p.prendido && p.fuerza >= 50 ? 1 + (int) p.redoble : 0);
        }
        return v;
    };
    const auto vacia = [] (const Oido& v) { return std::all_of (v.begin(), v.end(), [] (int x) { return x == 0; }); };
    const auto fuertes = [] (OchoProcessor& o)
    {
        std::vector<int> v;
        for (int s = 0; s < 32; ++s)
            if (o.patrones[0].leer (1, s).fuerza >= 70 && o.patrones[0].leer (1, s).prendido)
                v.push_back (s);
            else if (o.patrones[0].leer (2, s).fuerza >= 70 && o.patrones[0].leer (2, s).prendido)
                v.push_back (s);
        return v;
    };
    // Da clics y cuenta en cuantos cambio cada pista.
    const auto picar = [&] (OchoProcessor& o, const juce::String& caso)
    {
        std::array<int, 8> cambios {};
        for (int clic = 0; clic < clics; ++clic)
        {
            std::array<Oido, 8> antes;
            for (int i = 0; i < 8; ++i)
                antes[(size_t) i] = oido (o, i);
            o.nuevoRitmo (azar);
            for (int i = 0; i < 8; ++i)
            {
                const auto ahora = oido (o, i);
                const bool cambio = ahora != antes[(size_t) i];
                cambios[(size_t) i] += cambio;
                if (o.pistaCerrada (i))
                    revisar (! cambio, "cambio con candado la pista " + juce::String (i + 1) + caso);
                else
                    revisar (cambio || vacia (ahora), "se quedo igual la pista " + juce::String (i + 1) + caso);
            }
        }
        return cambios;
    };

    const int cuantosGeneros = OchoProcessor().nombresDeGeneros().size();

    for (int g = 0; g < cuantosGeneros; ++g)
        for (const int largo : { 16, 32, 64 })
        {
            OchoProcessor ocho;
            poner (ocho, "complicado", nivel);
            ocho.cargarGenero (g);
            const auto deAtras = fuertes (ocho);
            ocho.patrones[0].numPasos = largo;
            const auto caso = " en " + ocho.nombresDeGeneros()[g] + " de " + juce::String (largo) + " pasos";
            const auto cambios = picar (ocho, caso);

            // En lo sencillo, el tom y los platillos casi no entran.
            for (int i = 0; i < 8; ++i)
                revisar (cambios[(size_t) i] >= clics * (i < 4 ? 7 : nivel < 50.0f ? 0 : 2) / 10, "casi no cambia la pista " + juce::String (i + 1) + caso + ": " + juce::String (cambios[(size_t) i]));

            for (int clic = 0; clic < clics; ++clic)
            {
                ocho.nuevoRitmo (azar);
                const auto ahora = fuertes (ocho);
                revisar (std::includes (ahora.begin(), ahora.end(), deAtras.begin(), deAtras.end()), "perdio un golpe de atras" + caso);
            }
        }

    // Con candado en una pista, o en todas menos una.
    for (int pista = 0; pista < 8; ++pista)
        for (const bool soloEsa : { false, true })
            for (const auto* genero : { "Trap", "House", "Rock", "Afrobeats" })
            {
                OchoProcessor ocho;
                poner (ocho, "complicado", nivel);
                ocho.cargarGenero (ocho.nombresDeGeneros().indexOf (genero));
                for (int i = 0; i < 8; ++i)
                    ocho.cerrarPista (i, (i == pista) != soloEsa);
                const auto cambios = picar (ocho, juce::String (soloEsa ? " con todas cerradas menos la " : " con candado en la ") + juce::String (pista + 1) + " en " + genero);
                // El hat abierto le cede sus pasos al cerrado cuando ese tiene candado.
                revisar (! soloEsa || pista == 4 || cambios[(size_t) pista] == clics, "un clic no cambio la unica pista abierta: " + juce::String (pista + 1) + " en " + genero);
            }

    // En Mute no se oye: los de atras los toca la otra.
    for (const int muda : { 1, 2 })
    {
        OchoProcessor ocho;
        poner (ocho, "complicado", nivel);
        ocho.cargarGenero (ocho.nombresDeGeneros().indexOf ("Boom bap"));
        poner (ocho, OchoProcessor::id ("mute", muda).toRawUTF8(), 1.0f);
        for (int clic = 0; clic < clics; ++clic)
        {
            ocho.nuevoRitmo (azar);
            for (const int s : { 4, 12, 20, 28 })
                revisar (ocho.patrones[0].leer (3 - muda, s).prendido, "en Mute se perdio un golpe de atras");
        }
    }

    // Una tarola con candado manda aunque vaya suave: el clap no inventa otros golpes de atras.
    {
        OchoProcessor ocho;
        poner (ocho, "complicado", nivel);
        ocho.cargarGenero (ocho.nombresDeGeneros().indexOf ("Boom bap"));
        for (int s = 0; s < 32; ++s)
            ocho.patrones[0].escribir (1, s, { s % 16 == 8, 60, 100, motor::Redoble::ninguno });
        ocho.cerrarPista (1, true);
        for (int clic = 0; clic < clics; ++clic)
        {
            ocho.nuevoRitmo (azar);
            for (const int s : { 4, 12, 20, 28 })
                revisar (! ocho.patrones[0].leer (2, s).prendido, "el clap no sigue a la tarola con candado");
        }
    }

    // Dos pistas con el mismo instrumento, o sin tarola ni clap.
    using motor::Tipo;
    for (const auto tipo : { Tipo::kick, Tipo::snare, Tipo::clap, Tipo::hatCerrado, Tipo::hatAbierto, Tipo::tom, Tipo::crash, Tipo::ride, Tipo::percusion })
    {
        OchoProcessor ocho;
        poner (ocho, "complicado", nivel);
        ocho.ponerInstrumento (6, tipo);
        ocho.ponerInstrumento (7, tipo);
        const auto cambios = picar (ocho, " con dos pistas del tipo " + juce::String ((int) tipo));
        revisar (nivel < 50.0f || (cambios[6] >= clics / 5 && cambios[7] >= clics / 5), "la segunda pista del mismo instrumento casi no cambia: " + juce::String ((int) tipo));

        for (int i = 0; i < 8; ++i)
            ocho.ponerInstrumento (i, tipo);
        picar (ocho, " con las ocho del tipo " + juce::String ((int) tipo));
    }

    for (const int quitar : { 1, 2, 3 })        // sin tarola, sin clap y sin ninguno de los dos
    {
        OchoProcessor ocho;
        poner (ocho, "complicado", nivel);
        for (const int pista : { 1, 2 })
            if ((quitar & pista) != 0)
                ocho.ponerInstrumento (pista, Tipo::otro);
        ocho.cerrarPista (quitar == 1 ? 2 : 1, true);
        picar (ocho, " sin tarola o sin clap");
        ocho.cerrarPista (quitar == 1 ? 2 : 1, false);
        picar (ocho, " sin tarola o sin clap, abierta");
    }

    // Lo que Nuevo ritmo no toca: si solo eso queda abierto, lo dice y no cambia nada.
    {
        OchoProcessor ocho;
        poner (ocho, "complicado", nivel);
        ocho.cargarGenero (0);
        ocho.ponerInstrumento (7, Tipo::bajo);
        ocho.patrones[0].escribir (7, 3, { true, 80, 100, motor::Redoble::ninguno });
        for (int i = 0; i < 7; ++i)
            ocho.cerrarPista (i, true);
        juce::MemoryBlock antes, despues;
        ocho.getStateInformation (antes);
        revisar (ocho.nuevoRitmo (azar).contains ("Bajo"), "no dice que el bajo no lo toca");
        ocho.getStateInformation (despues);
        revisar (antes == despues, "solo con el bajo abierto cambio algo");
    }
}

//==============================================================================
// Los pads del controlador: suenan siempre y, con Grabar, su golpe cae en la cuadricula.
void probarPads (const juce::File& archivo)
{
    const auto en = [] (double pasos) { return (juce::int64) std::llround (pasos * porNegra / 4.0); };
    const auto deCanal = [] (const std::vector<Evento>& todos, int canal)
    {
        std::vector<Evento> v;
        for (const auto& e : todos)
            if (e.prende && e.canal == canal)
                v.push_back (e);
        return v;
    };
    const auto caenEn = [&] (const std::vector<Evento>& suyos, const std::vector<double>& pasos)
    {
        bool bien = suyos.size() == pasos.size();
        for (size_t i = 0; bien && i < pasos.size(); ++i)
            bien = std::abs (suyos[i].muestra - en (pasos[i])) <= 1;
        return bien;
    };
    const auto prendidos = [] (OchoProcessor& o, int patron, int pista)
    {
        std::vector<int> v;
        for (int s = 0; s < 64; ++s)
            if (o.patrones[(size_t) patron].leer (pista, s).prendido)
                v.push_back (s);
        return v;
    };
    using Pasos = std::vector<int>;
    const auto planas = [] (OchoProcessor& o)
    {
        for (int i = 0; i < 8; ++i)
            poner (o, OchoProcessor::id ("dinamica", i).toRawUTF8(), 0.0f);
    };
    const auto cerca = [] (int fuerza, double esperada) { return std::abs (fuerza - esperada * 127.0) <= 2.0; };

    for (const int tamano : { 1, 37, 64, 480, 2048, 0 })
        for (const double loop : { 0.0, 4.0, 8.0 })
        {
            const auto caso = " con bloque " + juce::String (tamano) + " y loop " + juce::String (loop);

            // Sin Grabar: suena en su muestra, con su fuerza, y no toca la cuadricula.
            {
                OchoProcessor ocho;
                const auto salen = tocar (ocho, 8.0, loop, tamano, { { en (5.3), 37, true, 0.5f }, { en (5.6), 37, false }, { en (9.0), 99, true }, { en (31.9), 43, true, 0.01f } });
                const auto snare = deCanal (salen, 2);
                revisar (caenEn (snare, { 5.3 }) && snare[0].nota == 60 && cerca (snare[0].fuerza, 0.5), "el pad no suena bien" + caso);
                revisar (caenEn (deCanal (salen, 8), { 31.9 }) && soloPrendidas (salen).size() == 2, "suena un pad de mas" + caso);
                revisar (prendidos (ocho, 0, 1).empty() && ! ocho.hayDeshacer(), "sin Grabar escribio en la cuadricula" + caso);
            }

            // Con Grabar: cae en su paso, se repite en las vueltas que siguen y en la suya no
            // suena doble, ni el que se adelanta al primer tiempo de la vuelta.
            OchoProcessor ocho;
            planas (ocho);
            poner (ocho, "swing3", 60.0f);
            ocho.grabar (true);
            const auto salen = tocar (ocho, 24.0, loop, tamano,
                                      { { en (3.7), 36, true }, { en (8.2), 36, true, 0.6f }, { en (31.8), 36, true, 0.4f }, { en (44.1), 37, true }, { en (45.3), 38, true } },
                                      [&] (juce::int64) { ocho.escribirLoGrabado(); });
            const auto kick = deCanal (salen, 1);
            revisar (caenEn (kick, { 3.7, 8.2, 31.8, 36, 40, 64, 68, 72 }), "el kick grabado cae mal" + caso);
            revisar (kick.size() == 8 && cerca (kick[4].fuerza, 0.6) && cerca (kick[5].fuerza, 0.4) && cerca (kick[6].fuerza, 1.0), "cambia la fuerza grabada" + caso);
            revisar (caenEn (deCanal (salen, 2), { 44.1, 76 }), "la tarola grabada cae mal" + caso);
            revisar (caenEn (deCanal (salen, 3), { 45.3, 77.3 }), "con swing cae en otro paso" + caso);
            revisar (prendidos (ocho, 0, 0) == Pasos { 0, 4, 8 } && prendidos (ocho, 0, 1) == Pasos { 12 } && prendidos (ocho, 0, 2) == Pasos { 13 }, "grabo otros pasos" + caso);

            // Deshacer: una pista a la vez y vuelta por vuelta.
            revisar (ocho.deshacer().contains ("Clap") && prendidos (ocho, 0, 2).empty() && prendidos (ocho, 0, 1) == Pasos { 12 }, "Deshacer no quita solo el clap" + caso);
            revisar (ocho.deshacer().contains ("Snare") && prendidos (ocho, 0, 1).empty(), "Deshacer no quita la tarola" + caso);
            revisar (ocho.deshacer().contains ("Kick") && prendidos (ocho, 0, 0) == Pasos { 4, 8 }, "Deshacer no quita la segunda vuelta" + caso);
            ocho.deshacer();
            revisar (prendidos (ocho, 0, 0).empty() && ! ocho.hayDeshacer(), "Deshacer no quita la primera vuelta" + caso);
        }

    // Con la dinamica de la pista, la vuelta que sigue suena con la fuerza que se toco.
    for (const float dinamica : { 1.0f, 2.0f, 4.0f })
    {
        OchoProcessor ocho;
        poner (ocho, "dinamica4", dinamica);
        ocho.grabar (true);
        const auto hat = deCanal (tocar (ocho, 16.0, 0.0, 480, { { en (5.1), 39, true, 0.5f } }, [&] (juce::int64) { ocho.escribirLoGrabado(); }), 4);
        revisar (hat.size() == 2 && cerca (hat[1].fuerza, 0.5), "la dinamica cambia la fuerza grabada");
    }

    // Sobre un paso que ya estaba solo cambia la fuerza; un tresillo antes le deja lugar.
    {
        OchoProcessor ocho;
        ocho.patrones[0].escribir (0, 4, { true, 40, 70, motor::Redoble::doble });
        ocho.patrones[0].escribir (0, 8, { true, 80, 100, motor::Redoble::tresillo });
        ocho.cerrarPista (0, true);     // el candado no impide grabar
        ocho.grabar (true);
        tocar (ocho, 4.0, 0.0, 480, { { en (4.1), 36, true }, { en (9.0), 36, true } }, [&] (juce::int64) { ocho.escribirLoGrabado(); });
        const auto cuatro = ocho.patrones[0].leer (0, 4);
        revisar (cuatro.fuerza == 100 && cuatro.probabilidad == 70 && cuatro.redoble == motor::Redoble::doble, "grabar encima borro el redoble o la probabilidad");
        revisar (ocho.patrones[0].leer (0, 8).redoble == motor::Redoble::doble && ocho.patrones[0].leer (0, 9).prendido, "el tresillo tapa el golpe grabado");

        // Lo grabado despues de otro cambio se deshace aparte.
        const auto antes = prendidos (ocho, 0, 0);
        ocho.cerrarPista (0, false);
        ocho.cargarGenero (0);
        const auto base = prendidos (ocho, 0, 0);
        tocar (ocho, 2.0, 0.0, 480, { { en (1.0), 36, true }, { en (7.0), 36, true } });
        ocho.deshacer();                // tambien lo que todavia no se escribia
        revisar (prendidos (ocho, 0, 0) == base, "Deshacer no quita solo lo grabado");
        ocho.deshacer();
        revisar (prendidos (ocho, 0, 0) == antes, "Deshacer no regresa el genero tras grabar");
    }

    // Un pad a veces manda dos golpes seguidos, el segundo casi sin fuerza: se queda la del
    // fuerte. En otra vuelta, uno mas suave si la cambia.
    for (const int tamano : { 1, 480, 2048, 0 })
    {
        OchoProcessor ocho;
        planas (ocho);
        ocho.grabar (true);
        const auto fuerza = [&ocho] (int s) { return ocho.patrones[0].leer (0, s).fuerza; };
        const auto anotar = [&ocho] (juce::int64) { ocho.escribirLoGrabado(); };
        tocar (ocho, 8.0, 0.0, tamano, { { en (4.0), 36, true, 0.9f }, { en (4.2), 36, true, 0.1f }, { en (11.8), 36, true, 0.2f }, { en (12.1), 36, true, 0.7f } }, anotar);
        ocho.escribirLoGrabado();
        revisar (prendidos (ocho, 0, 0) == Pasos { 4, 12 } && std::abs (fuerza (4) - 90) <= 1 && std::abs (fuerza (12) - 70) <= 1, "un golpe doble baja la fuerza");
        tocar (ocho, 8.0, 0.0, tamano, { { en (4.1), 36, true, 0.3f } }, anotar);
        ocho.escribirLoGrabado();
        revisar (std::abs (fuerza (4) - 30) <= 1, "en otra vuelta no cambia la fuerza");
    }

    // Aqui nadie atiende los mensajes de JUCE y su reloj a veces se queda esperando.
    const auto esperar = [] (const std::function<bool()>& listo)
    {
        for (int vez = 0; vez < 25 && ! listo(); ++vez)
        {
            juce::Thread::sleep (40);
            juce::Timer::callPendingTimersSynchronously();
        }
    };

    // Con la ventana cerrada tambien graba, y al apagar Grabar ya no.
    {
        OchoProcessor ocho;
        ocho.grabar (true);
        tocar (ocho, 2.0, 0.0, 480, { { en (2.0), 36, true } });
        ocho.grabar (false);
        esperar ([&] { return prendidos (ocho, 0, 0) == Pasos { 2 }; });
        revisar (prendidos (ocho, 0, 0) == Pasos { 2 }, "no graba con la ventana cerrada");
        tocar (ocho, 2.0, 0.0, 480, { { en (5.0), 36, true } });
        ocho.escribirLoGrabado();
        revisar (prendidos (ocho, 0, 0) == Pasos { 2 }, "graba con Grabar apagado");
    }

    // En Cancion las notas de C5 a G5 siguen escogiendo patron, y se graba en el que suena.
    for (const int tamano : { 1, 37, 480, 2048, 0 })
    {
        OchoProcessor ocho;
        planas (ocho);
        poner (ocho, "modo", 1.0f);
        ocho.asignarPad (7, 62);        // en Cancion manda el patron
        ocho.grabar (true);
        const auto salen = tocar (ocho, 24.0, 0.0, tamano,
                                  { { en (2.0), 36, true }, { en (16.0), 62, true }, { en (18.2), 36, true }, { en (60.0), 62, false }, { en (64.0), 37, true }, { en (70.0), 60, true }, { en (74.0), 37, true } },
                                  [&] (juce::int64) { ocho.escribirLoGrabado(); });
        const auto caso = " con bloque " + juce::String (tamano);
        revisar (caenEn (deCanal (salen, 1), { 2.0, 18.2, 50.0 }), "en Cancion el kick cae mal" + caso);
        revisar (caenEn (deCanal (salen, 2), { 64.0, 74.0 }) && deCanal (salen, 8).empty(), "en Cancion los pads suenan mal" + caso);
        revisar (prendidos (ocho, 2, 0) == Pasos { 2 } && prendidos (ocho, 0, 0).empty() && prendidos (ocho, 0, 1) == Pasos { 4 } && prendidos (ocho, 2, 1).empty(),
                 "en Cancion graba en otro patron" + caso);
        // Sin seccion sonando, el pad tambien se apaga solo.
        for (const auto& e : salen)
            if (! e.prende && e.canal == 1 && e.muestra < en (10.0))
                revisar (std::abs (e.muestra - en (2.5)) <= 1, "sin seccion, el pad se apaga a otra hora" + caso);
    }

    // En Stop: suena, se apaga solo, no graba, y la pista en Mute se calla.
    const auto enStop = [] (OchoProcessor& o, const std::vector<Entrada>& entran, double segundos, int tamano)
    {
        std::vector<Evento> salen;
        o.setRateAndBufferSizeDetails (hz, 2048);
        o.prepareToPlay (hz, 2048);
        for (juce::int64 hechas = 0; hechas < (juce::int64) (segundos * hz); hechas += tamano)
        {
            juce::AudioBuffer<float> audio (2, tamano);
            juce::MidiBuffer midi;
            for (const auto& e : entran)
                if (e.muestra >= hechas && e.muestra < hechas + tamano)
                    midi.addEvent (e.prende ? juce::MidiMessage::noteOn (10, e.nota, e.fuerza) : juce::MidiMessage::noteOff (10, e.nota), (int) (e.muestra - hechas));
            o.processBlock (audio, midi);
            for (const auto meta : midi)
            {
                const auto m = meta.getMessage();
                salen.push_back ({ hechas + meta.samplePosition, m.getChannel(), m.getNoteNumber(), m.getVelocity(), m.isNoteOn() });
            }
        }
        int sonando[17] = {};
        for (const auto& e : salen)
        {
            sonando[e.canal] += e.prende ? 1 : -1;
            revisar (sonando[e.canal] == 0 || sonando[e.canal] == 1, "en Stop, prendida y apagada no van en par");
        }
        for (const int s : sonando)
            revisar (s == 0, "en Stop queda una nota colgada");
        return salen;
    };

    for (const int tamano : { 1, 37, 480, 2048 })
    {
        OchoProcessor ocho;
        ocho.grabar (true);
        ocho.ponerInstrumento (4, motor::Tipo::otro);
        poner (ocho, "mute2", 1.0f);
        const auto salen = enStop (ocho, { { 1000, 36, true, 0.3f }, { 1500, 36, false }, { 5000, 36, true, 0.9f }, { 6000, 37, true }, { 7000, 40, true }, { 7000, 41, true } }, 2.0, tamano);
        const auto caso = " con bloque " + juce::String (tamano);
        std::vector<juce::int64> prende, apaga;
        for (const auto& e : salen)
            if (e.canal == 1)
                (e.prende ? prende : apaga).push_back (e.muestra);
        revisar (prende == std::vector<juce::int64> { 1000, 5000 } && apaga.size() == 2 && apaga[0] == 5000 && std::abs (apaga[1] - (5000 + 19200)) <= 1, "en Stop el pad suena mal" + caso);
        revisar (cerca (deCanal (salen, 1)[0].fuerza, 0.3) && cerca (deCanal (salen, 1)[1].fuerza, 0.9), "en Stop cambia la fuerza" + caso);
        revisar (deCanal (salen, 2).empty() && deCanal (salen, 5).size() == 1 && deCanal (salen, 6).size() == 1, "en Stop suena otra pista" + caso);
        ocho.escribirLoGrabado();
        revisar (prendidos (ocho, 0, 0).empty() && ! ocho.hayDeshacer(), "grabo con FL en Stop" + caso);
        // De Stop a Play con el pad sonando: tocar() revisa que nada quede colgado.
        enStop (ocho, {}, 0.01, tamano);
        revisar (deCanal (tocar (ocho, 2.0, 0.0, tamano, { { 100, 37, true } }), 2).empty(), "la pista en Mute suena con su pad" + caso);
    }

    // Lo que sea que toque: el mismo patron con cualquier bloque y cada golpe suena en su muestra.
    for (int vez = 0; vez < 6; ++vez)
    {
        std::vector<std::uint32_t> primero;
        for (const int tamano : { 64, 1, 441, 2048, 0 })
        {
            juce::Random azar (100 + vez);
            OchoProcessor ocho;
            ocho.cargarGenero (vez * 2);
            for (int i = 0; i < 8; ++i)
                poner (ocho, OchoProcessor::id ("swing", i).toRawUTF8(), (float) azar.nextInt (60));
            poner (ocho, "humano", (float) (vez * 20));
            std::vector<Entrada> entran;
            for (juce::int64 m = 50; m < en (120.0); m += 200 + azar.nextInt (6000))
                entran.push_back ({ m, 36 + azar.nextInt (8), true, 0.2f + 0.8f * azar.nextFloat() });
            ocho.grabar (true);
            const auto salen = tocar (ocho, 30.0, vez % 2 == 0 ? 4.0 : 0.0, tamano, entran, [&] (juce::int64) { ocho.escribirLoGrabado(); });
            ocho.escribirLoGrabado();
            for (const auto& e : entran)
                revisar (std::any_of (salen.begin(), salen.end(), [&] (const Evento& s)
                         { return s.prende && s.muestra == e.muestra && s.canal == e.nota - 35 && std::abs (s.fuerza - e.fuerza * 127.0f) <= 1.0f; }), "un pad no sono en su muestra");

            std::vector<std::uint32_t> v;
            for (auto& pista : ocho.patrones[0].pasos)
                for (auto& paso : pista)
                    v.push_back (paso);
            if (primero.empty())
                primero = v;
            revisar (v == primero, "grabar da otro patron con bloque " + juce::String (tamano));
        }
    }

    // Que pad toca cada pista se guarda con el proyecto; los de antes traen los de fabrica.
    {
        OchoProcessor ocho;
        revisar (ocho.padDePista (0) == 36 && ocho.padDePista (7) == 43, "los pads de fabrica no son los del MPK");
        revisar (ocho.asignarPad (2, 50) == -1 && ocho.asignarPad (0, 37) == 1, "no avisa a quien le quito el pad");
        revisar (ocho.padDePista (0) == 37 && ocho.padDePista (1) == 36 && ocho.padDePista (2) == 50, "dos pistas con el mismo pad");
        juce::MemoryBlock estado, viejo;
        ocho.grabar (true);
        ocho.getStateInformation (estado);
        OchoProcessor copia;
        copia.grabar (true);
        copia.setStateInformation (estado.getData(), (int) estado.getSize());
        revisar (copia.padDePista (0) == 37 && copia.padDePista (1) == 36 && copia.padDePista (2) == 50 && ! copia.estaGrabando(), "los pads no se guardan");
        const auto xml = juce::AudioProcessor::getXmlFromBinary (estado.getData(), (int) estado.getSize());
        int quitados = 0;
        const std::function<void (juce::XmlElement&)> quitar = [&] (juce::XmlElement& e)
        {
            quitados += e.hasAttribute ("pad") ? 1 : 0;
            e.removeAttribute ("pad");
            for (auto* hijo : e.getChildIterator())
                quitar (*hijo);
        };
        quitar (*xml);
        juce::AudioProcessor::copyXmlToBinary (*xml, viejo);
        copia.setStateInformation (viejo.getData(), (int) viejo.getSize());
        revisar (quitados == 8 && copia.padDePista (0) == 36 && copia.padDePista (2) == 38, "un proyecto de antes no trae los pads de fabrica");
    }

    // La ventana: Pads pide el de cada pista y no acepta dos veces el mismo.
    OchoProcessor ocho;
    ocho.dejarDeEstrenar();
    std::unique_ptr<juce::AudioProcessorEditor> ventana (ocho.createEditor());
    auto* pads = buscarBoton (*ventana, "Pads");
    auto* grabar = buscarBoton (*ventana, "Grabar");
    revisar (pads != nullptr && grabar != nullptr, "faltan los botones Pads o Grabar");
    if (pads == nullptr || grabar == nullptr)
        return;

    const auto tocarPad = [&] (int nota)
    {
        const auto salen = enStop (ocho, { { 10, nota, true } }, 0.5, 480);
        esperar ([&] { return ocho.padTocado < 0; });
        return salen;
    };

    revisar (deCanal (tocarPad (36), 1).size() == 1, "el pad no suena antes de asignar");

    // El MPK tiene otros programas y otro banco: un pad que no es de nadie lo dice.
    enStop (ocho, { { 10, 36, true }, { 20, 72, true }, { 30, 54, false } }, 0.5, 480);
    revisar (! ocho.padSuelto, "avisa de un pad que si toca una pista");
    revisar (soloPrendidas (enStop (ocho, { { 10, 54, true } }, 0.5, 480)).empty() && ocho.padSuelto, "no avisa que ese pad no es de nadie");
    esperar ([&] { return ! ocho.padSuelto; });
    revisar (! ocho.padSuelto, "la ventana no dice que ese pad no es de nadie");
    guardarFoto (ventana->createComponentSnapshot (ventana->getLocalBounds(), true, 1.5f), archivo.getSiblingFile ("pad-suelto.png"));
    pads->onClick();
    revisar (pads->getToggleState() && ocho.aprendiendo, "Pads no se pone a esperar");
    revisar (soloPrendidas (tocarPad (50)).empty(), "asignando, suena con el pad de antes");
    revisar (ocho.padDePista (0) == 50, "no asigno el primer pad");
    revisar (deCanal (tocarPad (50), 1).size() == 1 && ocho.padDePista (1) == 37, "acepto dos veces el mismo pad o no se oyo la pista");
    for (int i = 1; i < 8; ++i)
    {
        revisar (ocho.aprendiendo, "dejo de esperar antes de tiempo");
        tocarPad (50 - i);
        revisar (ocho.padDePista (i) == 50 - i, "no asigno el pad " + juce::String (i + 1));
    }
    revisar (! pads->getToggleState() && ! ocho.aprendiendo, "no acabo de asignar");
    tocarPad (45);      // aqui suena el ultimo que se asigno, ademas del que se toca
    revisar (deCanal (tocarPad (45), 6).size() == 1, "el pad asignado no toca su pista");

    pads->onClick();
    tocarPad (30);
    pads->onClick();
    revisar (! ocho.aprendiendo && ocho.padDePista (0) == 30 && ocho.padDePista (1) == 49, "otro clic no lo termina");
    pads->onClick();
    ventana = nullptr;
    revisar (! ocho.aprendiendo, "con la ventana cerrada sigue esperando un pad");

    ventana.reset (ocho.createEditor());
    grabar = buscarBoton (*ventana, "Grabar");
    grabar->onClick();
    esperar ([&] { return grabar->getToggleState(); });
    revisar (ocho.estaGrabando() && grabar->getToggleState(), "Grabar no se enciende");
    ocho.cargarGenero (0);
    tocar (ocho, 2.0, 0.0, 480, { { en (3.0), 49, true }, { en (6.0), 45, true } });
    esperar ([&] { return ocho.patrones[0].leer (1, 3).prendido; });
    revisar (ocho.patrones[0].leer (1, 3).prendido, "con la ventana abierta no graba");
    auto* deshacer = buscarBoton (*ventana, "Deshacer");
    esperar ([&] { return deshacer->isEnabled(); });
    revisar (deshacer->isEnabled(), "la ventana no se entera de lo grabado");
    guardarFoto (ventana->createComponentSnapshot (ventana->getLocalBounds(), true, 1.5f), archivo);
    grabar->onClick();
    revisar (! ocho.estaGrabando(), "Grabar no se apaga");
}

//==============================================================================
// Un Omnisphere de mentira: dos librerias con baterias y una que solo trae bajos.
void armarOmnisphere (const juce::File& carpeta)
{
    const auto fabrica = carpeta.getChildFile ("Settings Library").getChildFile ("Patches").getChildFile ("Factory");
    carpeta.deleteRecursively();
    fabrica.createDirectory();
    sonidos::archivoDeLista (carpeta).getParentDirectory().createDirectory();

    const auto archivo = [] (const juce::String& nombre, int desde = 12) { return "<FILE name=\"" + nombre + "\" offset=\"" + juce::String (desde) + "\" size=\"34\"/>\n"; };
    const auto varios = [&] (const juce::String& prefijo, const juce::String& nombre, int cuantos)
    {
        juce::String t;
        for (int i = cuantos; i > 0; --i)       // al reves: la lista los ordena
            t << archivo (txt (prefijo.toRawUTF8()) + txt (" \xe2\x94\x82 ") + nombre + " " + juce::String (i) + ".prt_omn");
        return t;
    };
    const auto dir = [] (const juce::String& nombre, const juce::String& dentro) { return "<DIR name=\"" + nombre + "\">\n" + dentro + "</DIR>\n"; };
    const auto guardar = [&] (const juce::String& nombre, const juce::String& indice, int relleno)
    {
        juce::MemoryOutputStream s;
        s << "<FileSystem>\n";
        for (int i = 0; i < relleno; ++i)
            s << "<FILE name=\"x.txt\" offset=\"0\" size=\"0\"/>\n";
        s << indice << "</FileSystem>\n";
        for (int i = 0; i < 5000; ++i)
            s.writeByte ((char) (i * 37));

        // Y luego dos sonidos como los guarda Omnisphere: con y sin su arpegiador, en 5000 y 6000.
        for (const auto* arpegiador : { "3f800000", "0" })
            s << (juce::String ("<AmberPart>\n<SynthEngine>\n<ARP ArpMode=\"8\"  ArpClock=\"4\"  ArpLen=\"3f800000\"  ArpOct=\"0\"  ArpOnOff=\"") + arpegiador
                  + "\"  ArpPhase=\"0\" >\n").paddedRight (' ', 999) + "\n";
        fabrica.getChildFile (nombre + ".db").replaceWithData (s.getData(), s.getDataSize());
    };

    const auto bateria = [&] (const juce::String& p, int n)
    {
        return dir ("Drums + Perc", dir ("Kicks", varios (p, "Kick", n) + archivo (txt (p.toRawUTF8()) + txt (" \xe2\x94\x82 ") + txt ("Raro\xe2\x95\x91" "e\xcc\x81 .prt_omn")) + archivo (txt (p.toRawUTF8()) + txt (" \xe2\x94\x82 ") + "Rock &#38; Roll -&#62; 9 &#34;Kick&#34; &#39;s &#60;.prt_omn"))
                                  + dir ("Snares", varios (p, "Snare", n)) + dir ("Claps and Snaps", varios (p, "Clap", n))
                                  + dir ("HiHats", varios (p, "Hat Closed", n) + varios (p, "Hat Open", n) + varios (p, "Hat Open to Closed", 1) + varios (p, "Hat", 1))
                                  + dir ("Toms", varios (p, "Tom", n)) + dir ("Cymbals", varios (p, "Crash", n) + varios (p, "Ride", n))
                                  + dir ("Pseudo Kits", varios (p, "Kit", n)));
    };

    // El indice de Uno pasa de los 256 KB que se leen por vuelta.
    guardar ("Uno", bateria ("UN", 5) + dir ("Pads", dir ("Kicks", varios ("UN", "No soy kick", 3))) + archivo ("suelto.prt_omn")
                        + dir ("Drums + Perc", dir ("Kicks", archivo ("mal.mlt_omn"))), 6000);
    guardar ("Arpegios", dir ("Drums + Perc", dir ("HiHats", archivo ("Brincos.prt_omn", 5000) + archivo ("Derecho.prt_omn", 6000))
                                                  + dir ("Cymbals", archivo (txt ("AR \xe2\x94\x82 Various Cymbals.prt_omn"))))
                             + dir ("Pads", dir ("Pads Lush", archivo ("Olas.prt_omn", 5000) + archivo ("Quieto.prt_omn", 6000) + archivo (txt ("AR \xe2\x94\x82 Noise Crash.prt_omn")))), 0);
    guardar ("Dos", bateria ("DO", 3) + dir ("Drums + Perc", dir ("Shakers", varios ("DO", "Shaker", 4)) + dir ("Percussion High", varios ("DO", "Conga", 4))), 0);
    guardar ("Tres", dir ("Bass Sounds", dir ("Bass Sustain", varios ("TR", "Largo", 3)) + dir ("Bass 808", varios ("TR", "Ocho", 3)) + dir ("Bass BPM", varios ("TR", "Ritmo", 3)))
                         + dir ("Hits + Bits", dir ("Zaps", varios ("TR", "Zap", 2))), 0);
    guardar ("Voces", dir ("Vox Humana", dir ("Vox", varios ("VO", "Voz", 3))) + dir ("Keyboards", dir ("Keys", varios ("VO", "Piano", 200)))
                          + dir ("Pads", dir ("Pads Lush", varios ("VO", "Nube", 4))) + dir ("Effects", dir ("FX Risers", varios ("VO", "Sube", 2)))
                          + dir ("ARP + BPM", dir ("Arps", varios ("VO", "Arpegio", 5))) + dir ("Synths", dir ("Synth BPM", varios ("VO", "Pulso", 5))), 0);
    for (int i = 1; i <= 5; ++i)
        guardar ("Grande " + juce::String (i), dir ("Drums + Perc", dir ("Kicks", varios ("GR", "Kick", 120)) + dir ("Snares", varios ("GR", "Snare", 90)) + dir ("Toms", varios ("GR", "Tom", 2)))
                             + dir ("Bass Sounds", dir ("Bass 808", varios ("GR", "Ocho", i == 1 ? 200 : 0))), 0);
    fabrica.getChildFile ("Rota.db").replaceWithText ("<FileSystem><DIR name=\"Drums + Perc\"><DIR name=\"Kicks\"><FILE name=\"a.prt_omn\"");
}

// Lo que hace Omnisphere con un control que trae tabla: toma el valor de abajo mas
// cercano y saca la salida de sus 50 posiciones. Medido con el Omnisphere de verdad.
int salidaQueEscoge (const juce::XmlElement& e, int control)
{
    int salida = -1;
    for (int n = 0; n < 8 && e.getIntAttribute ("CapCC" + juce::String (n), 999) <= control; ++n)
    {
        const auto bits = (std::uint32_t) e.getStringAttribute ("CapV" + juce::String (n)).getHexValue32();
        float valor;
        std::memcpy (&valor, &bits, sizeof (valor));
        salida = (int) std::floor (valor * 50.0f);
    }
    return salida;
}

// Que dice el archivo .midiLrn: orden (canal * 128 + nota) -> parte y sonido.
struct Renglon { int parte; juce::String libreria, nombre; };

std::map<int, Renglon> leerLista (const juce::File& archivo)
{
    std::map<int, Renglon> lista;
    const auto texto = archivo.loadFileAsString();
    const auto xml = juce::parseXML (texto.fromFirstOccurrenceOf ("<MIDIlearn2>", true, false));
    revisar (texto.startsWith ("<?xml version=\"1.0\"") && ! texto.contains ("\r") && xml != nullptr, "el archivo de la lista no se lee");

    if (xml == nullptr)
        return lista;

    int fijas = 0, salidas = 0;

    for (const auto* e : xml->getChildIterator())
    {
        if (e->getStringAttribute ("PID").startsWith ("out"))
        {
            revisar (e->getStringAttribute ("PID") == "out" + juce::String (salidas) && e->getIntAttribute ("ID") == 102 + salidas
                     && e->getIntAttribute ("Ch") == 15 && e->getIntAttribute ("Kind") == 176, "control de salida mal escrito");
            for (int s = 0; s < 8; ++s)
                revisar (salidaQueEscoge (*e, sonidos::Lista::valorDeSalida (s)) == s, "la tabla de salidas no da la " + juce::String (s));
            ++salidas;
            continue;
        }

        if (! e->hasAttribute ("Patch"))
        {
            ++fijas;
            continue;
        }

        const int canal = e->getIntAttribute ("Ch") + 1, nota = e->getIntAttribute ("ID");
        revisar (canal >= 9 && canal <= 16 && nota >= 0 && nota < 128 && e->getIntAttribute ("Kind") == 144, "orden fuera de lugar");
        revisar (lista.count (canal * 128 + nota) == 0, "dos sonidos con la misma orden");
        lista[canal * 128 + nota] = { e->getIntAttribute ("PN"), e->getStringAttribute ("Lib"), e->getStringAttribute ("Patch") };
    }

    revisar (fijas == 24 && salidas == 8, "faltan asignaciones fijas");
    return lista;
}

void probarSonidos (const juce::File& carpeta)
{
    using motor::Tipo;
    const auto omnisphere = carpeta.getChildFile ("omnisphere-de-prueba");
    armarOmnisphere (omnisphere);
    const auto archivo = sonidos::archivoDeLista (omnisphere);
    juce::Random azar (21);

    // El catalogo: cada sonido en su instrumento.
    const auto catalogo = sonidos::leerCatalogo (omnisphere);
    const auto cuenta = [&catalogo] (const juce::String& libreria, Tipo tipo)
    {
        return (int) std::count_if (catalogo.begin(), catalogo.end(), [&] (const auto& s) { return s.libreria == libreria && s.tipo == tipo; });
    };
    revisar (cuenta ("Uno", Tipo::kick) == 7 && cuenta ("Uno", Tipo::snare) == 5 && cuenta ("Uno", Tipo::clap) == 5 && cuenta ("Uno", Tipo::tom) == 5
             && cuenta ("Uno", Tipo::crash) == 5 && cuenta ("Uno", Tipo::ride) == 5, "cuenta mal los instrumentos");
    revisar (cuenta ("Uno", Tipo::hatCerrado) == 7 && cuenta ("Uno", Tipo::hatAbierto) == 5, "confunde los hats");
    revisar (cuenta ("Dos", Tipo::shaker) == 4 && cuenta ("Dos", Tipo::percusion) == 4 && cuenta ("Tres", Tipo::bajo) == 6
             && cuenta ("Tres", Tipo::efecto) == 2 && cuenta ("Rota", Tipo::kick) == 0, "cuenta mal percusion, bajos o efectos");
    revisar (std::any_of (catalogo.begin(), catalogo.end(), [] (const auto& s) { return s.corto() == "Rock & Roll -> 9 \"Kick\" 's <"; }), "nombre con signos raros");

    // Lo que no es bateria es de Otro, en su grupo; lo que trae su propio ritmo se queda fuera.
    std::map<juce::String, int> grupos;
    for (const auto& s : catalogo)
        if (s.libreria == "Voces" && s.tipo == Tipo::otro)
            ++grupos[sonidos::gruposDeOtro()[s.orden]];
    revisar (grupos == std::map<juce::String, int> { { "Voces", 3 }, { "Teclas", 200 }, { "Pads", 4 }, { "Efectos", 2 } } && cuenta ("Uno", Tipo::otro) == 3,
             "cuenta mal los sonidos de Otro");

    // Con su arpegiador prendido, un golpe corto a veces ni suena.
    const auto trae = [&catalogo] (const char* nombre) { return std::any_of (catalogo.begin(), catalogo.end(), [nombre] (const auto& s) { return s.corto() == nombre; }); };
    revisar (trae ("Derecho") && trae ("Quieto") && ! trae ("Brincos") && ! trae ("Olas"), "ofrece sonidos con su arpegiador prendido");
    revisar (cuenta ("Arpegios", Tipo::crash) == 0 && trae ("Noise Crash"), "ofrece sonidos que no se oyen con un golpe corto");

    const auto primerBajo = std::find_if (catalogo.begin(), catalogo.end(), [] (const auto& s) { return s.libreria == "Tres" && s.tipo == Tipo::bajo; });
    revisar (primerBajo != catalogo.end() && primerBajo->corto() == "Ocho 1", "los 808 van primero y en orden");

    OchoProcessor ocho;
    ocho.carpetaDeOmnisphere = omnisphere;
    const juce::StringArray todas { "Arpegios", "Dos", "Grande 1", "Grande 2", "Grande 3", "Grande 4", "Grande 5", "Tres", "Uno", "Voces" };
    revisar (sonidos::libreriasDe (ocho.catalogo()) == todas, "no ofrece todas las librerias");
    const auto guardarYAbrir = [&omnisphere] (OchoProcessor& o)
    {
        juce::MemoryBlock estado;
        o.getStateInformation (estado);
        auto copia = std::make_unique<OchoProcessor>();
        copia->carpetaDeOmnisphere = omnisphere;
        copia->setStateInformation (estado.getData(), (int) estado.getSize());
        return copia;
    };

    // Recien puesto esta vacio, y asi se guarda: es como va en la plantilla.
    {
        revisar (ocho.estaVacio() && ocho.libreriasElegidas().isEmpty() && ! ocho.tieneSonidos (0) && ! ocho.haySonidos (0), "no empieza vacio");
        const auto copia = guardarYAbrir (ocho);
        revisar (copia->estaVacio(), "una rola nueva desde la plantilla no abre vacia");
        copia->elegirLibrerias ({ "Dos", "Uno" });
        const auto escogidas = guardarYAbrir (*copia);
        revisar (! copia->estaVacio() && ! escogidas->estaVacio() && escogidas->libreriasElegidas() == juce::StringArray { "Dos", "Uno" }, "las librerias escogidas no se guardan");
        copia->elegirLibrerias ({});
        copia->dejarDeEstrenar();
        revisar (! guardarYAbrir (*copia)->estaVacio(), "ya cerro las librerias y se las vuelve a abrir");

        // Con puras pistas de Otro no hay de donde hasta que escoja.
        for (int i = 0; i < 8; ++i)
            copia->ponerInstrumento (i, Tipo::otro);
        revisar (copia->hacerLista().contains ("al menos una") && ! archivo.existsAsFile() && ! copia->faltaAbrirLista(), "hizo una lista vacia");
    }

    // La lista: los sonidos de todas las librerias aunque no haya escogido ninguna. Cada nombre
    // va una vez por pista y sabe en cuales viene.
    revisar (ocho.hacerLista().isEmpty() && archivo.existsAsFile(), "no hizo la lista");
    auto enArchivo = leerLista (archivo);
    revisar ((int) enArchivo.size() == ocho.listaDeSonidos()->cuantos() && enArchivo.size() == 245, "la lista mide " + juce::String ((int) enArchivo.size()));
    for (const auto& [orden, r] : enArchivo)
        revisar (std::any_of (catalogo.begin(), catalogo.end(), [&r_ = r, &ocho] (const auto& s)
                 { return s.nombre == r_.nombre && s.libreria == r_.libreria && s.tipo == ocho.tipoDePista (r_.parte); }), "un sonido en la parte equivocada");
    {
        const auto lista = ocho.listaDeSonidos();
        revisar (lista->completa && lista->conSalidas && lista->librerias == todas && lista->deOtro.isEmpty(), "la lista no es de todas las librerias");

        for (size_t i = 0; i < 8; ++i)
        {
            std::map<juce::String, juce::StringArray> hay, dice;    // nombre -> librerias
            for (const auto& s : catalogo)
                if (s.tipo == lista->tipos[i])
                    hay[s.corto().trim()].addIfNotAlreadyThere (s.libreria);
            for (const auto& s : lista->pistas[i])
            {
                auto& suyas = dice[s.corto().trim()];
                revisar (suyas.isEmpty(), "repite " + s.corto());
                suyas.add (s.libreria);
                suyas.addArray (s.tambien);
            }
            revisar (hay == dice, "le faltan sonidos o librerias a la pista " + juce::String ((int) i + 1));
        }
    }
    ocho.elegirLibrerias ({ "Dos", "Uno" });

    // Corre el plugin en Stop o en Play y apunta lo que Omnisphere obedeceria.
    Cabezal cabezal;
    cabezal.tocando = false;
    ocho.setPlayHead (&cabezal);
    std::map<int, Renglon> obedece;     // parte -> sonido
    std::map<int, int> salidas;         // parte -> salida
    std::vector<Evento> salen;
    std::map<int, int> sonando;         // las ordenes pueden ir varias juntas por un canal
    bool sigue = false;
    const auto correr = [&] (OchoProcessor& o, int bloques, int tamano, bool quedaSonando = false)      // y se apaga en la que sigue
    {
        if (! std::exchange (sigue, quedaSonando))
            sonando.clear();

        obedece.clear();
        salidas.clear();
        salen.clear();
        o.setPlayHead (&cabezal);
        for (int b = 0; b < bloques; ++b)
        {
            juce::AudioBuffer<float> audio (2, tamano);
            juce::MidiBuffer midi;
            o.processBlock (audio, midi);
            if (cabezal.tocando)
                cabezal.ppq += tamano / porNegra;
            std::map<int, int> ordenEn;     // numero de nota -> muestra: Omnisphere la pierde si ahi mismo se apaga otra igual
            for (const auto meta : midi)
            {
                const auto m = meta.getMessage();
                if (m.isNoteOn() && m.getChannel() >= 9)
                    ordenEn[m.getNoteNumber()] = meta.samplePosition;
                if (const auto r = ordenEn.find (m.getNoteNumber()); m.isNoteOff() && r != ordenEn.end())
                    revisar (r->second != meta.samplePosition, "un apagado tapa una orden");
                if (m.isController())
                {
                    revisar (m.getChannel() == 16 && m.getControllerNumber() >= 102 && m.getControllerNumber() < 110 && b == 0, "un control que no toca");
                    revisar (salidas.insert ({ m.getControllerNumber() - 102, m.getControllerValue() / 16 }).second, "manda dos veces la salida");
                    continue;
                }
                salen.push_back ({ (juce::int64) b * tamano + meta.samplePosition, m.getChannel(), m.getNoteNumber(), m.getVelocity(), m.isNoteOn() });
                auto& suena = sonando[m.getChannel() * 128 + (m.getChannel() >= 9 ? m.getNoteNumber() : 0)];
                suena += m.isNoteOn() ? 1 : -1;
                revisar (meta.samplePosition < tamano, "nota fuera del bloque");
                revisar (suena == 0 || suena == 1, "ordenes o pruebas encimadas");
                if (m.isNoteOn() && m.getChannel() >= 9)
                {
                    const auto r = enArchivo.find (m.getChannel() * 128 + m.getNoteNumber());
                    revisar (r != enArchivo.end(), "mando una orden que no esta en la lista");
                    if (r != enArchivo.end())
                        obedece[r->second.parte] = r->second;
                }
            }
        }
        if (! cabezal.tocando && ! quedaSonando)
            for (const auto& s : sonando)
                revisar (s.second == 0, "queda sonando algo en Stop");
    };
    const auto quedo = [&] (OchoProcessor& o, int pista)
    {
        const auto r = obedece.find (pista);
        return r != obedece.end() && r->second.nombre == o.sonidoDePista (pista).nombre && r->second.libreria == o.sonidoDePista (pista).libreria;
    };

    ocho.prepareToPlay (hz, 512);
    ocho.setRateAndBufferSizeDetails (hz, 512);

    // Mientras no diga que ya abrio la lista en Omnisphere, no se manda nada.
    revisar (ocho.faltaAbrirLista(), "no sabe que falta abrir la lista");
    revisar (ocho.cambiarSonido (3, 1).contains ("Primero abre") && ocho.nuevosSonidos (azar).contains ("Primero abre"), "no avisa que falta abrir la lista");
    revisar (! ocho.puedeCambiarSalidas() && ocho.mandarAlMixer (3, 5).contains ("Primero abre") && ocho.repartirEnElMixer().contains ("Primero abre")
             && ocho.salidaDePista (3) == 3, "cambia el canal del Mixer sin la lista abierta");
    correr (ocho, 100, 512);
    revisar (salen.empty() && salidas.empty() && ocho.sonidoDePista (3).nombre.isEmpty() && ! ocho.hayDeshacer(), "manda ordenes sin la lista abierta");
    ocho.yaAbrioLista();

    // El canal del Mixer: al abrir la lista, cada pista por su salida; y luego la que escoja.
    {
        using Salidas = std::map<int, int>;
        const Salidas propias { { 0, 0 }, { 1, 1 }, { 2, 2 }, { 3, 3 }, { 4, 4 }, { 5, 5 }, { 6, 6 }, { 7, 7 } };
        correr (ocho, 4, 512);
        revisar (salidas == propias && salen.empty(), "al abrir la lista no reparte las pistas");
        correr (ocho, 4, 512);
        revisar (salidas.empty(), "repite las salidas sin que se lo pidan");

        for (const bool tocando : { false, true })
            for (const int tamano : { 1, 37, 512, 2048 })
            {
                cabezal = {};
                cabezal.tocando = tocando;
                const auto mensaje = ocho.mandarAlMixer (4, 3);
                correr (ocho, 4, tamano);
                revisar (ocho.salidaDePista (4) == 3 && salidas == Salidas { { 0, 0 }, { 1, 1 }, { 2, 2 }, { 3, 3 }, { 4, 3 }, { 5, 5 }, { 6, 6 }, { 7, 7 } }, "no cambia la salida");
                revisar (mensaje == "Open Hat sale por el canal 4 del Mixer, junto con Closed Hat.", mensaje);
                revisar (ocho.mandarAlMixer (4, 4) == "Open Hat sale por el canal 5 del Mixer.", "dice que comparte canal y no");
                correr (ocho, 4, tamano);
                revisar (salidas == propias, "no regresa a su salida");
            }
        cabezal = {};
        cabezal.tocando = false;
        correr (ocho, 4, 512);

        // Se guarda con el proyecto, y abrirlo no le mueve nada a Omnisphere.
        ocho.mandarAlMixer (7, 0);
        ocho.mandarAlMixer (6, 3);
        ocho.ponerCanalDeOmnisphere (20);
        juce::MemoryBlock estado;
        ocho.getStateInformation (estado);
        OchoProcessor copia;
        copia.setStateInformation (estado.getData(), (int) estado.getSize());
        revisar (copia.salidaDePista (7) == 0 && copia.salidaDePista (6) == 3 && copia.salidaDePista (5) == 5 && copia.canalDelMixer (3) == 23
                 && copia.puedeCambiarSalidas(), "el canal del Mixer no se guarda");
        copia.prepareToPlay (hz, 512);
        copia.setRateAndBufferSizeDetails (hz, 512);
        correr (copia, 4, 512);
        revisar (salidas.empty() && salen.empty(), "abrir el proyecto mueve las salidas");
        copia.setPlayHead (nullptr);

        // Los proyectos de antes: su lista no trae los controles y hay que hacerla otra vez.
        if (auto xml = juce::AudioProcessor::getXmlFromBinary (estado.getData(), (int) estado.getSize()))
        {
            xml->removeAttribute ("canalDeOmnisphere");
            for (auto* hijo : xml->getChildIterator())
                hijo->removeAttribute (hijo->hasTagName ("Lista") ? "salidas" : "salida");
            juce::AudioProcessor::copyXmlToBinary (*xml, estado);
            copia.carpetaDeOmnisphere = omnisphere;
            copia.setStateInformation (estado.getData(), (int) estado.getSize());
            revisar (copia.salidaDePista (7) == 7 && copia.canalDelMixer (0) == 1 && ! copia.puedeCambiarSalidas() && ! copia.faltaAbrirLista() && copia.tieneSonidos (0),
                     "un proyecto de antes abre mal");
            revisar (! copia.listaDeSonidos()->texto().contains ("out0"), "inventa que la lista de antes trae salidas");
            const auto deAntes = copia.listaDeSonidos()->inicio;
            revisar (copia.hacerLista().isEmpty() && copia.faltaAbrirLista() && copia.listaDeSonidos()->inicio == deAntes, "no pide abrir la lista con salidas");
        }

        ocho.ponerCanalDeOmnisphere (1);
        revisar (ocho.repartirEnElMixer() == "Cada pista sale por su propio canal del Mixer, del 1 al 8.", "mensaje al repartir");
        correr (ocho, 4, 512);
        revisar (salidas == propias, "no reparte las pistas");

        // Agregado a otra plantilla: salen juntas y no se sabe por cual canal hasta que el lo dice.
        const auto ayuda = juce::String ("Auto map outputs");
        for (int i = 0; i < motor::numPistas; ++i)
            revisar (! ocho.mandarAlMixer (i, 0).contains (ayuda), "explica como separarlas al juntarlas");
        ocho.ponerCanalDeOmnisphere (0);
        correr (ocho, 4, 512);
        revisar (salidas == Salidas { { 0, 0 }, { 1, 0 }, { 2, 0 }, { 3, 0 }, { 4, 0 }, { 5, 0 }, { 6, 0 }, { 7, 0 } } && ocho.salenJuntas() && ! ocho.sabeSuCanal(),
                 "no salen juntas");
        ocho.getStateInformation (estado);
        copia.setStateInformation (estado.getData(), (int) estado.getSize());
        revisar (! copia.sabeSuCanal() && copia.salenJuntas(), "al guardar inventa el canal de Omnisphere");
        copia.ponerCanalDeOmnisphere (9);
        revisar (copia.sabeSuCanal() && copia.canalDelMixer (copia.salidaDePista (7)) == 9, "no toma el canal de Omnisphere");
        revisar (copia.mandarAlMixer (1, 1) == "Snare sale por el canal 10 del Mixer. Si no se separa, en la ventana de Omnisphere: Processing > Auto map outputs.",
                 "no explica como separarlas");
        revisar (! copia.mandarAlMixer (2, 2).contains (ayuda) && ! copia.mandarAlMixer (2, 1).contains (ayuda), "repite como separarlas");
        copia.setStateInformation (estado.getData(), (int) estado.getSize());
        copia.ponerCanalDeOmnisphere (9);
        revisar (copia.repartirEnElMixer().startsWith ("Cada pista sale por su propio canal del Mixer, del 9 al 16. Si no se separa")
                 && ! copia.repartirEnElMixer().contains (ayuda), "mensaje al separarlas");
        ocho.ponerCanalDeOmnisphere (1);
        ocho.repartirEnElMixer();
        correr (ocho, 4, 512);
    }

    // Las flechas, en Stop: una orden y luego el sonido, con cualquier tamano de bloque.
    for (const int tamano : { 1, 37, 512, 2048 })
    {
        const auto mensaje = ocho.cambiarSonido (3, 1);
        correr (ocho, 48000 / tamano, tamano);
        revisar (obedece.size() == 1 && quedo (ocho, 3), "la flecha no cambia el sonido, bloque " + juce::String (tamano));
        revisar (mensaje.contains (ocho.sonidoDePista (3).corto()), "no dice que sonido puso");
        const auto prendidas = soloPrendidas (salen);
        revisar (prendidas.size() == 2 && prendidas[1].canal == 4 && prendidas[1].nota == 60 && prendidas[1].muestra > hz * 0.3 && prendidas[1].muestra < hz * 0.4,
                 "no se oye el sonido nuevo");
        // Omnisphere no obedece una nota que se prende y se apaga en la misma muestra.
        for (const auto& e : salen)
            if (! e.prende && e.canal >= 9)
                revisar (e.muestra - prendidas[0].muestra >= 1000, "la orden dura muy poco");
    }

    // Dan la vuelta completa y regresan.
    {
        std::set<juce::String> vistos;
        const auto primero = ocho.sonidoDePista (0).nombre;
        ocho.cambiarSonido (0, 1);
        const auto inicio = ocho.sonidoDePista (0).nombre;
        revisar (primero.isEmpty() && inicio.isNotEmpty(), "el primer clic no pone sonido");
        for (int i = 0; i < 7; ++i)
        {
            vistos.insert (ocho.sonidoDePista (0).nombre);
            ocho.cambiarSonido (0, 1);
        }
        revisar (vistos.size() == 7 && ocho.sonidoDePista (0).nombre == inicio, "la flecha no pasa una vez por cada uno");
        ocho.cambiarSonido (0, -1);
        ocho.cambiarSonido (0, 1);
        revisar (ocho.sonidoDePista (0).nombre == inicio, "ir y regresar no da el mismo");
        correr (ocho, 100, 512);
        revisar (quedo (ocho, 0), "muchos clics seguidos dejan otro sonido");
    }

    // En Play: la orden sale, no hay sonido de prueba y los golpes siguen igual.
    {
        ocho.patrones[0].escribir (1, 0, { true, 100, 100, motor::Redoble::ninguno });
        cabezal = {};
        ocho.cambiarSonido (1, 1);
        correr (ocho, 180, 512);
        const auto prendidas = soloPrendidas (salen);
        revisar (quedo (ocho, 1) && prendidas.size() == 2 && prendidas[0].canal == 2 && prendidas[0].muestra == 0, "en Play cambia mal o suena de mas");
        correr (ocho, 4, 512);      // ya sin golpes sonando
        ocho.limpiarPatron();
        cabezal.tocando = false;
        correr (ocho, 4, 512);

        // Darle Play mientras suena la prueba: se calla.
        ocho.cambiarSonido (0, 1);
        correr (ocho, 100, 512);
        ocho.cambiarSonido (0, 1);
        for (int b = 0; b < 40; ++b)
        {
            juce::AudioBuffer<float> audio (2, 512);
            juce::MidiBuffer midi;
            ocho.processBlock (audio, midi);
        }
        cabezal = {};
        juce::AudioBuffer<float> audio (2, 512);
        juce::MidiBuffer midi;
        ocho.processBlock (audio, midi);
        bool callo = false;
        for (const auto meta : midi)
            callo = callo || (meta.getMessage().isNoteOff() && meta.getMessage().getChannel() == 1);
        revisar (callo, "al dar Play se queda sonando la prueba");
        cabezal.tocando = false;
        correr (ocho, 4, 512);
    }

    // Omnisphere no ve el canal al apagar: si en la muestra de una orden se apaga despues otra nota
    // con su numero, la pierde. Pasaba con el Bajo sonando. correr() revisa que nunca salgan asi.
    {
        const int nota = ocho.notaDePista (7);
        ocho.cambiarNota (7, ocho.listaDeSonidos()->lugar (0, 2) % 128);
        const auto cambiarDos = [&] (int tamano)
        {
            ocho.escogerSonido (0, 2);
            ocho.escogerSonido (7, 1);
            correr (ocho, 2000 / tamano + 4, tamano);
            revisar (obedece.size() == 2 && quedo (ocho, 0) && quedo (ocho, 7), "no manda las dos ordenes");
            revisar (std::any_of (salen.begin(), salen.end(), [] (const Evento& e) { return e.canal == 8 && ! e.prende && e.muestra == 0; }), "la prueba no apaga nada en esa muestra");
            cabezal = {};
            cabezal.tocando = false;
            correr (ocho, 48000 / tamano, tamano);
        };

        for (const int tamano : { 1, 37, 512, 2048 })
        {
            ocho.asignarPad (7, ocho.padDePista (7));       // la hace sonar en Stop
            correr (ocho, 1, tamano, true);
            revisar (salen.size() == 1 && salen[0].canal == 8 && salen[0].prende, "no suena la ultima pista");
            cambiarDos (tamano);
        }

        // En Play, justo cuando acaba el golpe.
        ocho.patrones[0].escribir (7, 0, { true, 100, 100, motor::Redoble::ninguno });
        cabezal = {};
        correr (ocho, 6000, 1);
        const auto golpe = salen;
        revisar (golpe.size() == 2 && ! golpe[1].prende, "el golpe no acaba a tiempo");
        cabezal.tocando = false;
        correr (ocho, 4, 1);
        cabezal = {};
        correr (ocho, (int) golpe.back().muestra, 1, true);
        cambiarDos (1);
        ocho.limpiarPatron();
        ocho.cambiarNota (7, nota);
    }

    // Nuevos sonidos: cambia los abiertos y respeta los candados.
    ocho.cerrarPista (2, true);
    ocho.cerrarPista (5, true);
    const auto mensaje = ocho.nuevosSonidos (azar);
    revisar (! mensaje.contains ("Deshacer"), "promete regresar sonidos que no conoce");
    correr (ocho, 100, 512);
    revisar (obedece.size() == 6 && obedece.count (2) == 0 && obedece.count (5) == 0, "Nuevos sonidos no respeta los candados");
    revisar (soloPrendidas (salen).size() == 6, "Nuevos sonidos hace ruido en Stop");
    revisar (ocho.sonidoDePista (2).nombre.isEmpty(), "dice que cambio una pista cerrada");

    std::set<juce::String> usadas;
    for (int vez = 0; vez < 40; ++vez)
    {
        std::array<sonidos::Sonido, 8> antes;
        for (int i = 0; i < 8; ++i)
            antes[(size_t) i] = ocho.sonidoDePista (i);
        const auto dice = ocho.nuevosSonidos (azar);
        const auto kit = dice.fromFirstOccurrenceOf ("Sonidos nuevos de ", false, false).upToFirstOccurrenceOf (".", false, false);
        revisar (dice.contains ("Deshacer"), "no dice que hay Deshacer");
        correr (ocho, 4, 512);
        for (const int i : { 0, 1, 3, 4, 6, 7 })
        {
            revisar (quedo (ocho, i) && ocho.sonidoDePista (i).corto() != antes[(size_t) i].corto(), "Nuevos sonidos dejo el mismo en la pista " + juce::String (i + 1));
            revisar (ocho.sonidoDePista (i).vieneEn (kit), "Nuevos sonidos mezcla librerias");
        }
        usadas.insert (kit);
        if (vez % 4 == 0)
        {
            revisar (ocho.deshacer().isEmpty(), "Deshacer se queja sin razon");
            correr (ocho, 4, 512);
            for (const int i : { 0, 1, 3, 4, 6, 7 })
                revisar (quedo (ocho, i) && ocho.sonidoDePista (i).es (antes[(size_t) i]), "Deshacer no regresa el sonido");
        }
    }

    revisar (usadas == std::set<juce::String> { "Dos", "Uno" }, "Nuevos sonidos no usa las librerias escogidas");

    // Con el candado puesto, las flechas si cambian: es a proposito.
    ocho.cambiarSonido (2, 1);
    correr (ocho, 100, 512);
    revisar (quedo (ocho, 2), "la flecha no sirve con candado");

    // Deshacer sonidos no toca los golpes, y deshacer golpes no toca los sonidos.
    {
        ocho.patrones[0].escribir (0, 0, { true, 80, 100, motor::Redoble::ninguno });
        const auto sonido = ocho.sonidoDePista (0);
        ocho.nuevosSonidos (azar);
        ocho.patrones[0].escribir (0, 8, { true, 80, 100, motor::Redoble::ninguno });
        ocho.deshacer();
        revisar (ocho.patrones[0].leer (0, 8).prendido && ocho.sonidoDePista (0).es (sonido), "Deshacer sonidos toco los golpes");
        ocho.limpiarPatron();
        ocho.cambiarSonido (0, 1);
        const auto nuevo = ocho.sonidoDePista (0);
        ocho.deshacer();
        revisar (ocho.patrones[0].leer (0, 8).prendido && ocho.sonidoDePista (0).es (nuevo), "Deshacer golpes toco los sonidos");
        correr (ocho, 4, 512);
    }

    // Escoger otras: al momento todo sale de ahi, sin hacer ni abrir otra lista.
    {
        const auto texto = archivo.loadFileAsString();
        const auto escrita = archivo.getLastModificationTime();

        for (const auto& escogidas : { juce::StringArray { "Dos" }, juce::StringArray { "Grande 3" }, juce::StringArray { "Arpegios", "Grande 5" }, juce::StringArray { "Uno" } })
        {
            ocho.elegirLibrerias (escogidas);
            const auto deEllas = [&] (int i) { return escogidas.contains (ocho.libreriaDe (ocho.sonidoDePista (i))); };
            const auto cuales = escogidas.joinIntoString (", ");

            for (int vez = 0; vez < 20; ++vez)
            {
                const auto dice = ocho.nuevosSonidos (azar);
                correr (ocho, 4, 512);
                for (const int i : { 0, 1, 3, 4, 6, 7 })
                    revisar (obedece.count (i) > 0 ? quedo (ocho, i) && deEllas (i)
                                                   : i > 1 && dice.fromFirstOccurrenceOf ("Se quedaron igual", false, false).contains (ocho.nombreDePista (i)),
                             "Nuevos sonidos se sale de " + cuales);
                ocho.cambiarSonido (0, vez % 2 == 0 ? 1 : -1);
                correr (ocho, 100, 512);
                revisar (quedo (ocho, 0) && deEllas (0), "la flecha se sale de " + cuales);
            }
        }
        revisar (! ocho.faltaAbrirLista() && ! ocho.faltanLosPasos() && ocho.loQueFalta().isEmpty() && archivo.loadFileAsString() == texto
                 && archivo.getLastModificationTime() == escrita, "escoger librerias obliga a abrir otra lista");

        // Lo que no traen, lo dice.
        ocho.elegirLibrerias ({ "Grande 3" });
        revisar (ocho.tieneSonidos (6) && ! ocho.haySonidos (6) && ocho.cambiarSonido (6, 1).contains ("no traen Crash"), "no dice lo que no traen sus librerias");
        ocho.elegirLibrerias ({ "Tres" });
        revisar (ocho.nuevosSonidos (azar).contains (txt ("Escoge otra librer\xc3\xad" "a")) && ! ocho.faltanLosPasos(), "con una libreria sin bateria no avisa");
        ocho.elegirLibrerias ({ "Dos" });
        correr (ocho, 4, 512);
        revisar (salen.empty(), "escoger librerias cambia sonidos solo");
    }

    for (int i = 0; i < 8; ++i)
        ocho.cerrarPista (i, true);
    revisar (ocho.nuevosSonidos (azar).contains ("candado"), "no avisa que todas estan cerradas");
    correr (ocho, 4, 512);
    revisar (salen.empty(), "con todo cerrado mando algo");

    // Se guarda con el proyecto, igualito.
    {
        juce::MemoryBlock estado, otraVez;
        ocho.getStateInformation (estado);
        OchoProcessor copia;
        copia.setStateInformation (estado.getData(), (int) estado.getSize());
        copia.getStateInformation (otraVez);
        revisar (estado == otraVez, "los sonidos no se guardan igual");
        const auto suya = copia.listaDeSonidos(), original = ocho.listaDeSonidos();
        revisar (copia.libreriasElegidas() == juce::StringArray { "Dos" } && suya->texto() == original->texto() && suya->completa, "la lista no regresa igual");
        for (size_t i = 0; i < 8; ++i)
            revisar (std::equal (suya->pistas[i].begin(), suya->pistas[i].end(), original->pistas[i].begin(), original->pistas[i].end(),
                                 [] (const auto& a, const auto& b) { return a.tambien == b.tambien && a.orden == b.orden; })
                     && copia.sonidoDePista ((int) i).tambien == ocho.sonidoDePista ((int) i).tambien, "la lista olvida en que librerias viene cada sonido");
        copia.prepareToPlay (hz, 512);
        copia.setRateAndBufferSizeDetails (hz, 512);
        correr (copia, 100, 512);
        revisar (salen.empty(), "abrir el proyecto manda ordenes");
        copia.cambiarSonido (6, 1);
        correr (copia, 100, 512);
        revisar (quedo (copia, 6), "tras abrir el proyecto las flechas fallan");
        copia.setPlayHead (nullptr);

        // Un proyecto de antes, sin lista, la quita.
        OchoProcessor viejo;
        viejo.getStateInformation (estado);
        copia.setStateInformation (estado.getData(), (int) estado.getSize());
        revisar (copia.listaDeSonidos()->cuantos() == 0 && copia.sonidoDePista (0).nombre.isEmpty() && ! copia.tieneSonidos (0), "queda la lista del proyecto anterior");
    }

    // Hacerla igual sirve con la que ya esta en Omnisphere; una distinta ocupa otros lugares.
    {
        const auto texto = archivo.loadFileAsString();
        ocho.hacerLista();
        revisar (archivo.loadFileAsString() == texto, "la misma lista cambio de lugares");
        revisar (! ocho.faltaAbrirLista(), "pide abrir otra vez la misma lista");

        // Con otra, ni Deshacer manda sonidos hasta que la abra; y lo recuerda el proyecto.
        ocho.cerrarPista (0, false);
        ocho.nuevosSonidos (azar);
        const auto puesto = ocho.sonidoDePista (0);
        ocho.ponerInstrumento (2, Tipo::shaker);
        revisar (ocho.loQueFalta() == juce::StringArray { "Shaker" } && ! ocho.tieneSonidos (2) && ! ocho.faltaAbrirLista() && ! ocho.faltanLosPasos(), "no sabe que falta el Shaker");
        ocho.hacerLista();
        revisar (ocho.loQueFalta().isEmpty() && ocho.tieneSonidos (2) && ocho.faltanLosPasos(), "la lista nueva no trae el Shaker");
        correr (ocho, 4, 512);
        revisar (ocho.faltaAbrirLista() && ocho.deshacer().contains ("Primero abre") && ocho.hayDeshacer() && ocho.sonidoDePista (0).es (puesto), "Deshacer sin la lista abierta");
        correr (ocho, 4, 512);
        revisar (salen.empty(), "Deshacer manda ordenes sin la lista abierta");
        juce::MemoryBlock estado;
        OchoProcessor copia;
        ocho.getStateInformation (estado);
        copia.setStateInformation (estado.getData(), (int) estado.getSize());
        revisar (copia.faltaAbrirLista(), "al abrir el proyecto olvida que falta la lista");
        ocho.yaAbrioLista();
        ocho.getStateInformation (estado);
        copia.setStateInformation (estado.getData(), (int) estado.getSize());
        revisar (! copia.faltaAbrirLista(), "al abrir el proyecto pide la lista otra vez");
        const auto nueva = leerLista (archivo);
        for (const auto& [orden, r] : nueva)
            revisar (enArchivo.count (orden) == 0, "una orden nueva significa otra cosa en la lista vieja");
        enArchivo = nueva;
    }

    // Un proyecto de antes trae una lista de sus librerias nada mas: abre como estaba y no pide
    // abrir nada mientras no escoja otra.
    {
        OchoProcessor base;
        base.carpetaDeOmnisphere = omnisphere;
        base.hacerLista();
        base.yaAbrioLista();
        juce::MemoryBlock estado;
        base.getStateInformation (estado);
        const auto xml = juce::AudioProcessor::getXmlFromBinary (estado.getData(), (int) estado.getSize());
        auto* suLista = xml->getChildByName ("Lista");
        int i = 0;

        for (const auto* de : { "elegidas", "estrenar" })
            xml->removeAttribute (de);
        for (const auto* de : { "completa", "deOtro" })
            suLista->removeAttribute (de);
        suLista->setAttribute ("librerias", "Dos|Uno");
        suLista->setAttribute ("inicio", 100);
        for (auto* pista : suLista->getChildIterator())
        {
            juce::StringArray nombres;
            for (const auto& s : catalogo)
                if (s.tipo == base.tipoDePista (i) && (s.libreria == "Dos" || s.libreria == "Uno"))
                    nombres.add ((s.libreria == "Dos" ? "0:" : "1:") + s.nombre);
            pista->setAttribute ("nombres", nombres.joinIntoString ("|"));
            ++i;
        }

        const auto abrir = [&] (OchoProcessor& o, const juce::String& filtro)
        {
            xml->setAttribute ("libreria", filtro);
            juce::AudioProcessor::copyXmlToBinary (*xml, estado);
            o.carpetaDeOmnisphere = omnisphere;
            o.setStateInformation (estado.getData(), (int) estado.getSize());
            o.prepareToPlay (hz, 512);
            o.setRateAndBufferSizeDetails (hz, 512);
        };
        OchoProcessor o, una;
        abrir (una, "Uno");
        revisar (una.libreriasElegidas() == juce::StringArray { "Uno" }, "un proyecto de antes pierde su libreria");
        abrir (o, {});
        const auto vieja = o.listaDeSonidos();
        revisar (! o.estaVacio() && ! o.faltaAbrirLista() && ! o.faltanLosPasos() && o.loQueFalta().isEmpty() && o.puedeCambiarSalidas()
                 && o.libreriasElegidas() == juce::StringArray { "Dos", "Uno" } && ! vieja->completa && vieja->cuantos() == 28 + 44, "un proyecto de antes no abre como estaba");

        archivo.replaceWithText (vieja->texto(), false, false, "\n");
        enArchivo = leerLista (archivo);
        cabezal = {};
        cabezal.tocando = false;
        for (int vez = 0; vez < 20; ++vez)
        {
            o.nuevosSonidos (azar);
            correr (o, 4, 512);
            for (int p = 0; p < 8; ++p)
                revisar (quedo (o, p), "con la lista de antes cambia mal");
        }
        revisar (guardarYAbrir (o)->listaDeSonidos()->texto() == vieja->texto() && ! guardarYAbrir (o)->faltaAbrirLista(), "la lista de antes no se vuelve a guardar igual");

        // Una libreria que no trae: lo dice, y lo demas sigue. Con esa sola, van los pasos.
        o.elegirLibrerias ({ "Grande 1", "Uno" });
        revisar (o.loQueFalta() == juce::StringArray { "Grande 1" } && o.haySonidos (0) && ! o.faltanLosPasos(), "no sabe que falta una libreria");
        o.elegirLibrerias ({ "Grande 1" });
        revisar (! o.haySonidos (0) && o.faltanLosPasos(), "no pide los pasos para la libreria que falta");
        const auto puesto = o.sonidoDePista (0).corto();

        // Ahora no: se queda con la que ya trae Omnisphere.
        revisar (o.hacerLista().isEmpty() && o.faltaAbrirLista() && o.loQueFalta().isEmpty() && o.listaDeSonidos()->completa, "no hace la lista completa");
        revisar (o.dejarLaDeAntes() && ! o.faltaAbrirLista() && o.listaDeSonidos()->texto() == vieja->texto() && ! o.dejarLaDeAntes(), "Ahora no pierde la lista de antes");
        o.elegirLibrerias ({ "Dos", "Uno" });
        o.nuevosSonidos (azar);
        correr (o, 4, 512);
        revisar (quedo (o, 0), "tras Ahora no los sonidos ya no cambian");

        // Y si la abre, Deshacer encuentra el sonido aunque ahora salga de otra libreria.
        o.hacerLista();
        o.yaAbrioLista();
        const auto nueva = leerLista (archivo);
        for (const auto& [orden, r] : nueva)
            revisar (enArchivo.count (orden) == 0, "la lista completa ocupa lugares de la de antes");
        enArchivo = nueva;
        correr (o, 4, 512);
        revisar (o.deshacer().isEmpty(), "Deshacer no conoce los sonidos de la lista de antes");
        correr (o, 4, 512);
        revisar (o.sonidoDePista (0).corto() == puesto && quedo (o, 0), "Deshacer no encuentra el sonido en la lista completa");
        o.setPlayHead (nullptr);
    }

    // Mas de 1,024: ceden las pistas que traen mas y ninguna libreria se queda sin lugares.
    {
        // 122 kicks, 90 snares, 5 claps, 8 hats y cuatro veces 203 bajos: no caben.
        OchoProcessor grande;
        grande.carpetaDeOmnisphere = omnisphere;
        for (int i = 4; i < 8; ++i)
            grande.ponerInstrumento (i, Tipo::bajo);
        revisar (grande.hacerLista().isEmpty(), "no hizo la lista grande");
        const auto lista = grande.listaDeSonidos();
        const auto& bajos = lista->pistas[7];
        revisar (leerLista (archivo).size() == 1021 && lista->cuantos() == 1021, "lista grande de " + juce::String (lista->cuantos()));
        revisar (lista->pistas[0].size() == 122 && lista->pistas[1].size() == 90 && lista->pistas[3].size() == 8 && bajos.size() == 199, "reparte mal los lugares");
        revisar (std::count_if (bajos.begin(), bajos.end(), [] (const auto& s) { return s.vieneEn ("Tres"); }) == 6 && bajos.front().corto() == "Ocho 1"
                 && std::none_of (bajos.begin(), bajos.end(), [] (const auto& s) { return s.corto() == "Ocho 200"; }), "recorta de un solo lado");

        // En Otro van solo las librerias escogidas. Si no caben, ceden las teclas, que son 200.
        const auto porGrupo = [&grande]
        {
            std::map<int, int> cuantos;
            for (const auto& s : grande.listaDeSonidos()->pistas[7])
                if (s.libreria == "Voces")
                    ++cuantos[s.orden];
            return cuantos;
        };
        for (int i = 4; i < 8; ++i)
            grande.ponerInstrumento (i, i == 7 ? Tipo::otro : Tipo::tom);
        grande.elegirLibrerias ({ "Uno", "Voces" });
        revisar (grande.hacerLista().isEmpty() && porGrupo() == std::map<int, int> { { 0, 3 }, { 1, 200 }, { 7, 4 }, { 9, 2 } }
                 && grande.listaDeSonidos()->pistas[7].size() == 212 && grande.loQueFalta().isEmpty(), "Otro no trae todo");
        grande.elegirLibrerias ({ "Arpegios", "Uno", "Voces" });
        revisar (grande.loQueFalta() == juce::StringArray { "Arpegios (Otro)" }, "no sabe que a Otro le falta una libreria");
        grande.elegirLibrerias ({ "Uno", "Voces" });
        for (int i = 3; i < 8; ++i)
            grande.ponerInstrumento (i, Tipo::otro);
        revisar (grande.hacerLista().isEmpty() && porGrupo() == std::map<int, int> { { 0, 3 }, { 1, 149 }, { 7, 4 }, { 9, 2 } }
                 && grande.listaDeSonidos()->cuantos() == 122 + 90 + 5 + 5 * 161, "Otro reparte mal los grupos");
        const auto deOtro = grande.listaDeSonidos();

        juce::MemoryBlock estado;
        grande.getStateInformation (estado);
        OchoProcessor copia;
        copia.setStateInformation (estado.getData(), (int) estado.getSize());
        const auto regresa = copia.listaDeSonidos();
        bool igual = regresa->texto() == deOtro->texto() && regresa->deOtro == juce::StringArray { "Uno", "Voces" } && copia.loQueFalta().isEmpty();
        for (size_t n = 0; igual && n < deOtro->pistas[7].size(); ++n)
            igual = regresa->pistas[7][n].orden == deOtro->pistas[7][n].orden;
        revisar (igual, "los grupos de Otro no se guardan");
    }

    // Cambiar el instrumento.
    {
        OchoProcessor o;
        o.carpetaDeOmnisphere = omnisphere;
        o.elegirLibrerias ({ "Dos", "Tres" });
        o.hacerLista();
        o.yaAbrioLista();
        enArchivo = leerLista (archivo);
        o.cambiarSonido (7, 1);
        o.ponerInstrumento (7, Tipo::bajo);
        revisar (o.nombreDePista (7) == "Bajo" && o.notaDePista (7) == 36 && ! o.tieneSonidos (7) && o.sonidoDePista (7).nombre.isEmpty(), "Ride a Bajo");
        o.hacerLista();
        revisar (o.faltaAbrirLista(), "cambio la lista y no pide abrirla");
        o.yaAbrioLista();
        enArchivo = leerLista (archivo);
        revisar (o.tieneSonidos (7), "la lista nueva no trae bajos");
        o.prepareToPlay (hz, 512);
        o.setRateAndBufferSizeDetails (hz, 512);
        cabezal = {};
        cabezal.tocando = false;
        o.cambiarSonido (7, 1);
        correr (o, 100, 512);
        revisar (quedo (o, 7) && o.sonidoDePista (7).corto() == "Ocho 1" && soloPrendidas (salen).back().nota == 36, "el bajo no se prueba en su nota");
        o.setPlayHead (nullptr);

        // Dura un tiempo, o hasta su siguiente golpe.
        poner (o, "dinamica8", 0.0f);
        for (const int s : { 0, 2, 8 })
            o.patrones[0].escribir (7, s, { true, 100, 100, motor::Redoble::ninguno });
        std::vector<double> largos;
        juce::int64 prendio = 0;
        for (const auto& e : tocar (o, 7.9, 0.0, 480))
        {
            if (e.prende) prendio = e.muestra;
            else          largos.push_back ((double) (e.muestra - prendio) / porNegra * 4.0);
        }
        revisar (largos.size() == 3 && std::abs (largos[0] - 2.0) < 0.01 && std::abs (largos[1] - 4.0) < 0.01 && std::abs (largos[2] - 4.0) < 0.01, "el bajo dura mal");

        // Ningun genero trae bajo: sus golpes se quedan, tambien si el patron crece.
        o.patrones[0].numPasos = 16;
        o.cargarGenero (o.nombresDeGeneros().indexOf ("Trap"));
        const auto intacto = [&] (const juce::String& que)
        {
            for (int s = 0; s < 32; ++s)
                revisar (o.patrones[0].leer (7, s).prendido == (s % 16 == 0 || s % 16 == 2 || s % 16 == 8), que + " cambio el bajo");
        };
        intacto ("El genero");
        for (int vez = 0; vez < 10; ++vez)
            o.nuevoRitmo (azar);
        intacto ("Nuevo ritmo");

        // Otro, igual; su nota dura hasta un compas y la calla Mute.
        o.ponerInstrumento (7, Tipo::otro);
        poner (o, "dinamica8", 0.0f);
        intacto ("Pasar a Otro");
        o.cargarGenero (o.nombresDeGeneros().indexOf ("House"));
        o.nuevoRitmo (azar);
        intacto ("Con Otro, el genero");
        o.limpiarPatron();
        o.patrones[0].numPasos = 64;
        o.patrones[0].escribir (7, 0, { true, 100, 100, motor::Redoble::ninguno });
        o.patrones[0].escribir (7, 20, { true, 100, 100, motor::Redoble::ninguno });
        for (const bool mute : { false, true })
        {
            const auto v = tocar (o, 9.9, 0.0, 480, {}, [&] (juce::int64 hechas) { if (mute && hechas >= (juce::int64) porNegra) poner (o, "mute8", 1.0f); });
            const double dura = v.size() > 1 ? (double) (v[1].muestra - v[0].muestra) / porNegra : 0.0;
            revisar (v.size() == (mute ? 2 : 4) && v[0].canal == 8 && std::abs (dura - (mute ? 1.0 : 4.0)) < 0.02, "Otro dura mal: " + juce::String (dura));
        }
        poner (o, "mute8", 0.0f);

        // Su sonido se prueba mas tiempo, y no decide de que libreria sale el kit.
        o.elegirLibrerias ({ "Dos", "Voces" });
        revisar (o.hacerLista().isEmpty() && o.tieneSonidos (7), "Otro no usa la libreria sin bateria");
        o.yaAbrioLista();
        enArchivo = leerLista (archivo);
        o.prepareToPlay (hz, 512);
        o.setRateAndBufferSizeDetails (hz, 512);
        cabezal.tocando = false;
        o.cambiarSonido (7, 1);
        correr (o, 250, 512);
        revisar (quedo (o, 7) && o.sonidoDePista (7).corto() == "Voz 1" && salen.back().canal == 8 && ! salen.back().prende
                 && std::abs ((double) (salen.back().muestra - soloPrendidas (salen).back().muestra) / hz - 1.5) < 0.02, "Otro no se prueba bien");
        for (int vez = 0; vez < 30; ++vez)
        {
            revisar (o.nuevosSonidos (azar).startsWith ("Sonidos nuevos de Dos y otras."), "el kit sale de una libreria sin bateria");
            correr (o, 4, 512);
            revisar (quedo (o, 7) && o.sonidoDePista (7).libreria == "Voces" && quedo (o, 0) && o.sonidoDePista (0).libreria == "Dos", "Nuevos sonidos con Otro");
        }
        for (int i = 0; i < 7; ++i)
            o.cerrarPista (i, true);
        revisar (o.nuevosSonidos (azar).startsWith ("Sonidos nuevos de Voces"), "solo Otro abierta y no cambia");
        correr (o, 4, 512);
        for (int i = 0; i < 7; ++i)
            o.cerrarPista (i, false);

        // El bajo sale tambien de las que solo traen bajos, aunque la del kit tenga los suyos.
        o.ponerInstrumento (7, Tipo::bajo);
        o.elegirLibrerias ({ "Grande 1", "Tres" });
        o.hacerLista();
        o.yaAbrioLista();
        enArchivo = leerLista (archivo);
        std::map<bool, int> deTres;
        for (int vez = 0; vez < 80; ++vez)
        {
            revisar (o.nuevosSonidos (azar).startsWith ("Sonidos nuevos de Grande 1"), "el kit sale de la libreria que solo trae bajos");
            correr (o, 4, 512);
            revisar (quedo (o, 7), "Nuevos sonidos con Bajo");
            ++deTres[o.sonidoDePista (7).vieneEn ("Tres")];
        }
        revisar (deTres[true] > 20 && deTres[false] > 20, "el bajo sale de una sola libreria: " + juce::String (deTres[true]));
        o.setPlayHead (nullptr);

        o.ponerInstrumento (7, Tipo::ride);
        revisar (o.notaDePista (7) == 60 && o.nombreDePista (7) == "Ride", "Bajo a Ride");
        o.cambiarNota (7, 48);
        o.ponerInstrumento (7, Tipo::bajo);
        revisar (o.notaDePista (7) == 48, "cambio una nota escogida a mano");

        // Todos los instrumentos se guardan y regresan.
        for (int t = 0; t < OchoProcessor::nombresDeTipos().size(); ++t)
        {
            o.ponerInstrumento (0, (Tipo) t);
            juce::MemoryBlock estado;
            o.getStateInformation (estado);
            OchoProcessor copia;
            copia.setStateInformation (estado.getData(), (int) estado.getSize());
            revisar (copia.tipoDePista (0) == (Tipo) t && copia.nombreDePista (0) == OchoProcessor::nombresDeTipos()[t], "un instrumento no se guarda");
        }
    }

    // Una nota mientras Omnisphere abre la lista se la corta: con los pasos a la vista no sale nada,
    // ni cuadricula, ni pads, ni ordenes, y regresa solo cuando la leyo, tambien sin ventana.
    {
        OchoProcessor o;
        o.carpetaDeOmnisphere = omnisphere;
        o.elegirLibrerias ({ "Uno" });
        o.hacerLista();
        o.yaAbrioLista();
        tocar (o, 1.0, 0.0, 512);       // se lleva las salidas del Mixer
        for (int s = 0; s < 32; ++s)
            o.patrones[0].escribir (0, s, [] { motor::Paso p; p.prendido = true; return p; }());
        const auto lee = [&archivo] (double segundos) { archivo.setLastAccessTime (archivo.getLastModificationTime() + juce::RelativeTime (segundos)); };
        const auto suenan = [&o] (double negras, const std::vector<Entrada>& pads = {}) { return soloPrendidas (tocar (o, negras, 0.0, 480, pads)).size(); };
        revisar (suenan (4.0) == 16 && ! o.estaCallado(), "sin los pasos no suena");

        o.callar();
        o.nuevosSonidos (azar);
        revisar (suenan (8.0, { { 5000, 36, true }, { 9000, 36, false } }) == 0 && o.estaCallado(), "suena con los pasos a la vista");
        o.vigilarLista();
        revisar (suenan (8.0) == 0, "regresa sin que Omnisphere la lea");
        lee (5.0);
        o.vigilarLista();
        revisar (suenan (3.0) == 0, "regresa antes de los dos segundos");
        revisar (suenan (8.0) > 16 && ! o.estaCallado() && ! o.listaEnDuda(), "no regresa cuando ya la leyo, o duda de una lista abierta en silencio");

        // A media nota: tocar() revisa que ninguna se quede colgada.
        tocar (o, 4.0, 0.0, 300, {}, [&o] (juce::int64 hechas) { if (hechas > 30000 && hechas < 30400) o.callar(); });
        revisar (o.estaCallado(), "no se callo a media nota");
        o.dejarDeCallar();
        revisar (suenan (4.0) == 16, "Ahora no lo deja callado");

        // La abre por su cuenta con el ritmo sonando.
        o.vigilarLista();
        lee (juce::jmax (6.0, (juce::Time::getCurrentTime() - archivo.getLastModificationTime()).inSeconds()));
        const auto leida = archivo.getLastAccessTime().toMilliseconds();
        while (juce::Time::currentTimeMillis() < leida)
            juce::Thread::sleep (20);
        suenan (1.0);
        o.vigilarLista();
        revisar (o.listaEnDuda(), "no nota que la abrio sonando");
        std::unique_ptr<juce::AudioProcessorEditor> ventana (o.createEditor());
        auto* ya = buscarBoton (*ventana, txt ("Ya la abr\xc3\xad"));
        revisar (ya != nullptr && ya->isVisible() && o.estaCallado() && ! o.listaEnDuda() && ! o.omnisphereLeyoLaLista(), "no pide abrirla otra vez");
        guardarFoto (ventana->createComponentSnapshot (ventana->getLocalBounds(), true, 1.5f), carpeta.getChildFile ("cortada.png"));

        // FL cierra la ventana: sigue callado y, al volver, siguen los pasos.
        ventana.reset();
        revisar (suenan (4.0) == 0, "al cerrar la ventana vuelve a sonar");
        ventana.reset (o.createEditor());
        revisar (buscarBoton (*ventana, txt ("Ya la abr\xc3\xad"))->isVisible(), "callado y sin decir por que");
        buscarBoton (*ventana, "Ahora no")->onClick();
        revisar (! o.estaCallado() && suenan (4.0) == 16, "Ahora no no regresa el sonido");
    }

    // La ventana.
    {
        OchoProcessor o;
        o.carpetaDeOmnisphere = omnisphere;
        std::unique_ptr<juce::AudioProcessorEditor> ventana (o.createEditor());
        const auto boton = [&ventana] (const juce::String& cual) { return dynamic_cast<juce::Button*> (buscarPorID (*ventana, cual)); };
        const auto nuevos = [&ventana] { return buscarBoton (*ventana, "Nuevos sonidos"); };    // el de la ventana va antes que el del panel
        revisar (boton ("despues1") != nullptr && boton ("antes1") != nullptr && boton ("mixer8") != nullptr && boton ("librerias") != nullptr
                 && boton ("dibujo8") != nullptr && nuevos() != nullptr && buscarBoton (*ventana, "Todas") != nullptr, "faltan botones de sonido");
        if (fallas > 0)
            return;

        // Sin la tarjeta de video: con ella a veces se quedaba transparente en FL.
        ventana->setVisible (false);
        ventana->addToDesktop (0);
        revisar (ventana->isOpaque() && ventana->getPeer() != nullptr && ventana->getPeer()->getCurrentRenderingEngine() == 0, "la ventana se dibuja con la tarjeta de video");
        ventana->removeFromDesktop();
        ventana->setVisible (true);

        const auto panel = [&ventana] { return buscarBoton (*ventana, "Todas")->getParentComponent(); };
        const auto seVe = [&] (const juce::String& cual) { auto* b = buscarBoton (*panel(), cual); return panel()->isVisible() && b != nullptr && b->isVisible(); };
        const auto picar = [&] (const juce::String& cual)
        {
            revisar (seVe (cual) && buscarBoton (*panel(), cual)->isEnabled(), "no se puede picar " + cual);
            if (seVe (cual))
                buscarBoton (*panel(), cual)->onClick();
        };
        const auto yaLaAbri = txt ("Ya la abr\xc3\xad"), noCambian = txt ("\xc2\xbfNo cambian los sonidos?");
        const auto enLosPasos = [&] { return seVe (yaLaAbri) && ! seVe ("Listo"); };
        const auto escogiendo = [&] { return seVe ("Listo") && ! seVe (yaLaAbri); };
        const auto cerrado = [&] { return ! panel()->isVisible(); };
        const auto otraVez = [&] { ventana.reset(); ventana.reset (o.createEditor()); };        // como hace FL
        const auto retrato = [&] (const char* nombre) { guardarFoto (ventana->createComponentSnapshot (ventana->getLocalBounds(), true, 1.5f), carpeta.getChildFile (nombre)); };
        const auto libreria = [&] (const juce::String& nombre) -> juce::TextButton*
        {
            for (auto* hijo : panel()->getChildren())
                if (hijo->getName() == nombre)
                    return dynamic_cast<juce::TextButton*> (hijo);
            revisar (false, "falta la libreria " + nombre);
            return nullptr;
        };
        const auto pasa = [] (const std::function<bool()>& que)
        {
            for (int vez = 0; vez < 60 && ! que(); ++vez)
            {
                juce::Thread::sleep (40);
                juce::Timer::callPendingTimersSynchronously();
            }
            return que();
        };
        const auto elBotonDice = [&] (const juce::String& que) { return pasa ([&] { return boton ("librerias")->getButtonText() == que; }); };
        const auto todasDe = [&o] (const juce::StringArray& cuales)
        {
            for (int i = 0; i < 8; ++i)
                if (! cuales.contains (o.libreriaDe (o.sonidoDePista (i))))
                    return false;
            return true;
        };

        // Recien puesto abre en las librerias, sin ninguna escogida, hasta que escoja o las cierre.
        revisar (escogiendo() && o.libreriasElegidas().isEmpty() && ! buscarBoton (*panel(), "Nuevos sonidos")->isEnabled(), "no abre vacio, en las librerias");
        for (const auto& nombre : todas)
            revisar (libreria (nombre) != nullptr && ! libreria (nombre)->getToggleState(), "abre con librerias ya escogidas");
        if (fallas > 0)
            return;
        revisar (libreria ("Uno")->getButtonText() == "Uno  44" && libreria ("Dos")->getButtonText() == "Dos  28" && libreria ("Voces")->getButtonText() == "Voces"
                 && libreria ("Uno")->getClickingTogglesState() && ! libreria ("Voces")->getClickingTogglesState() && ! libreria ("Tres")->getClickingTogglesState(),
                 "no distingue las librerias sin bateria");
        retrato ("librerias-vacio.png");
        otraVez();
        revisar (escogiendo(), "al volver a abrir la ventana ya no salen las librerias");
        picar ("Listo");
        revisar (cerrado() && ! o.estaVacio() && o.listaDeSonidos()->cuantos() == 0, "Listo no cierra las librerias");
        otraVez();
        revisar (cerrado() && boton ("librerias")->getButtonText() == txt ("Escoge tus librer\xc3\xad" "as"), "salen las librerias aunque ya las cerro");

        // Sin librerias, las flechas, Nuevos sonidos y su boton las ensenan.
        for (const auto* cual : { "despues1", "", "librerias" })
        {
            (*cual == 0 ? nuevos() : boton (cual))->onClick();
            revisar (escogiendo() && ! o.faltaAbrirLista(), "sin librerias no las ensena");
            boton ("librerias")->onClick();
            revisar (cerrado(), "el boton de las librerias no las cierra");
        }

        // Escoger vale al momento.
        boton ("librerias")->onClick();
        picar ("Todas");
        revisar (o.libreriasElegidas() == juce::StringArray { "Arpegios", "Dos", "Grande 1", "Grande 2", "Grande 3", "Grande 4", "Grande 5", "Uno" }, "Todas no escoge las que sirven");
        picar ("Ninguna");
        revisar (o.libreriasElegidas().isEmpty(), "Ninguna deja escogidas");
        for (const auto* nombre : { "Uno", "Dos" })
            libreria (nombre)->setToggleState (true, juce::sendNotificationSync);
        revisar (o.libreriasElegidas() == juce::StringArray { "Dos", "Uno" }, "no escoge las librerias");
        retrato ("librerias.png");

        // Nuevos sonidos en un Omnisphere que todavia no abre la lista: ensena los pasos.
        picar ("Nuevos sonidos");
        revisar (enLosPasos() && o.faltaAbrirLista() && o.listaDeSonidos()->cuantos() == 245 && o.sonidoDePista (0).nombre.isEmpty(), "no ensena los pasos");
        revisar (elBotonDice ("Falta un paso en Omnisphere"), "el boton de librerias no dice que falta un paso");
        retrato ("pasos.png");
        otraVez();      // FL cierra la ventana al ir a Omnisphere
        revisar (enLosPasos(), "al volver de Omnisphere no salen los pasos");
        for (const auto* cual : { "despues1", "mixer8", "" })
        {
            picar ("Ahora no");
            revisar (cerrado() && o.faltaAbrirLista(), "Ahora no no cierra los pasos");
            (*cual == 0 ? nuevos() : boton (cual))->onClick();
            revisar (enLosPasos() && o.sonidoDePista (0).nombre.isEmpty(), "no regresa a los pasos");
        }

        // Si dice que ya la abrio y no es cierto, no le cree; a la segunda si, y pone los sonidos que pidio.
        picar (yaLaAbri);
        revisar (enLosPasos() && o.faltaAbrirLista(), "cree que ya abrio la lista sin que Omnisphere la leyera");
        retrato ("todavia-no.png");
        picar (yaLaAbri);
        revisar (cerrado() && ! o.faltaAbrirLista(), "Ya la abri no cierra los pasos");
        revisar (todasDe ({ "Dos", "Uno" }), "al abrir la lista no pone los sonidos que habia pedido");
        otraVez();
        revisar (cerrado(), "los pasos salen aunque ya la abrio");

        // Desde ahi, otras librerias son dos clics: sin pasos.
        boton ("librerias")->onClick();
        libreria ("Dos")->setToggleState (false, juce::sendNotificationSync);
        picar ("Nuevos sonidos");
        revisar (cerrado() && ! o.faltaAbrirLista() && todasDe ({ "Uno" }), "cambiar de librerias pide pasos o no se respeta");
        revisar (elBotonDice (txt ("Librer\xc3\xad" "a: Uno")), "el boton no dice la libreria");
        nuevos()->onClick();
        revisar (cerrado() && todasDe ({ "Uno" }), "Nuevos sonidos se sale de la libreria");

        // Con otro instrumento va la lista otra vez. Cuando Omnisphere la lee, sigue solo: con la
        // ventana abierta o al volver a abrirla.
        const auto omnisphereLaLee = [&archivo] { archivo.setLastAccessTime (archivo.getLastModificationTime() + juce::RelativeTime (5.0)); };
        o.ponerInstrumento (7, Tipo::bajo);
        o.elegirLibrerias ({ "Tres", "Uno" });
        boton ("despues8")->onClick();
        revisar (enLosPasos() && o.faltaAbrirLista() && ! o.omnisphereLeyoLaLista(), "con otro instrumento no ensena los pasos");
        omnisphereLaLee();
        revisar (o.omnisphereLeyoLaLista() && pasa ([&] { return ! o.faltaAbrirLista() && cerrado(); }), "no nota que Omnisphere ya la abrio");
        boton ("despues8")->onClick();
        revisar (cerrado() && o.sonidoDePista (7).corto() == "Ocho 1", "la flecha no da el bajo");
        boton ("librerias")->onClick();
        revisar (libreria ("Tres")->getButtonText() == "Tres  6" && libreria ("Tres")->getToggleState(), "no cuenta los bajos");
        retrato ("librerias-bajo.png");
        o.ponerInstrumento (7, Tipo::ride);
        boton ("despues8")->onClick();
        omnisphereLaLee();
        otraVez();
        revisar (cerrado() && ! o.faltaAbrirLista() && o.tieneSonidos (7), "al volver no nota que Omnisphere ya la abrio");

        // Ahora no: se queda con la que Omnisphere ya trae, y las demas pistas siguen cambiando.
        const auto laQueTrae = o.listaDeSonidos()->texto();
        o.ponerInstrumento (7, Tipo::shaker);
        o.elegirLibrerias ({ "Dos" });
        boton ("despues8")->onClick();
        revisar (enLosPasos() && o.faltaAbrirLista() && o.listaDeSonidos()->texto() != laQueTrae, "con Shaker no ensena los pasos");
        picar ("Ahora no");
        revisar (cerrado() && ! o.faltaAbrirLista() && o.listaDeSonidos()->texto() == laQueTrae, "Ahora no pierde la lista de antes");
        const auto kick = o.sonidoDePista (0).nombre;
        boton ("despues1")->onClick();
        revisar (cerrado() && o.sonidoDePista (0).nombre != kick, "tras Ahora no las flechas ya no sirven");
        o.ponerInstrumento (7, Tipo::ride);

        // Si los sonidos no cambian, los pasos con la misma lista: tambien nota cuando la abre.
        boton ("librerias")->onClick();
        picar (noCambian);
        revisar (enLosPasos() && ! o.faltaAbrirLista(), "con la misma lista no ensena los pasos");
        picar (yaLaAbri);
        revisar (enLosPasos(), "con la misma lista no revisa si ya la abrio");
        omnisphereLaLee();
        revisar (pasa (cerrado), "con la misma lista no nota que ya la abrio");

        // Las que no traen sus instrumentos, con una pista de Otro.
        o.ponerInstrumento (7, Tipo::otro);
        boton ("librerias")->onClick();
        revisar (libreria ("Voces")->getClickingTogglesState(), "con Otro no deja usar todas");
        libreria ("Voces")->setToggleState (true, juce::sendNotificationSync);
        revisar (o.libreriasElegidas() == juce::StringArray { "Dos", "Voces" }, "no escoge la libreria para Otro");
        retrato ("agregar.png");
        picar ("Agregar");
        revisar (enLosPasos() && o.listaDeSonidos()->deOtro == juce::StringArray { "Dos", "Voces" } && o.loQueFalta().isEmpty(), "Agregar no hace la lista");

        juce::MemoryBlock estado;
        o.getStateInformation (estado);
        OchoProcessor copia, vecino;
        copia.carpetaDeOmnisphere = vecino.carpetaDeOmnisphere = omnisphere;
        copia.setStateInformation (estado.getData(), (int) estado.getSize());
        omnisphereLaLee();
        revisar (copia.faltaAbrirLista() && copia.omnisphereLeyoLaLista(), "al abrir el proyecto no reconoce su lista");

        // Otro proyecto pone la suya en el mismo archivo: no cuenta, y al ensenar los pasos regresa la propia.
        const auto propia = archivo.loadFileAsString();
        juce::Thread::sleep (20);
        vecino.hacerLista();
        const auto ajena = archivo.loadFileAsString();
        omnisphereLaLee();
        revisar (ajena != propia && ! o.omnisphereLeyoLaLista() && vecino.omnisphereLeyoLaLista(), "confunde su lista con la de otro proyecto");
        boton ("librerias")->onClick();
        nuevos()->onClick();
        revisar (enLosPasos() && archivo.loadFileAsString() == propia && ! o.omnisphereLeyoLaLista(), "ensena los pasos con la lista de otro proyecto");
        o.yaAbrioLista();
        otraVez();
        o.ponerInstrumento (7, Tipo::ride);
        auto *despues = boton ("despues1"), *antes = boton ("antes1");
        despues->onClick();
        const auto uno = o.sonidoDePista (0).nombre;
        const auto numeroDe = [&boton] (int pista) { return boton ("mixer" + juce::String (pista + 1)); };
        o.mandarAlMixer (4, 3);
        o.ponerCanalDeOmnisphere (20);
        revisar (pasa ([&] { return numeroDe (0)->getButtonText() == "20" && numeroDe (4)->getButtonText() == "23" && juce::exactlyEqual (numeroDe (4)->getAlpha(), 1.0f); }),
                 "la ventana dice otro canal del Mixer");
        o.ponerCanalDeOmnisphere (0);
        revisar (pasa ([&] { return numeroDe (0)->getButtonText() == juce::String::fromUTF8 ("\xe2\x80\x93") && numeroDe (4)->getButtonText() == numeroDe (0)->getButtonText(); }),
                 "la ventana inventa un canal del Mixer");
        o.ponerCanalDeOmnisphere (1);
        o.repartirEnElMixer();
        despues->onClick();
        antes->onClick();
        revisar (uno.isNotEmpty() && o.sonidoDePista (0).nombre == uno, "las flechas de la ventana");
        nuevos()->onClick();
        revisar (o.sonidoDePista (6).nombre.isNotEmpty(), "el boton Nuevos sonidos");
        o.ponerInstrumento (5, Tipo::shaker);
        o.ponerInstrumento (6, Tipo::percusion);
        o.ponerInstrumento (7, Tipo::bajo);
        o.elegirLibrerias ({ "Dos", "Tres" });
        o.hacerLista();
        o.yaAbrioLista();
        o.nuevosSonidos (azar);
        foto (o, carpeta.getChildFile ("sonidos.png"));

        // Desde la plantilla: Omnisphere ya trae la lista, asi que escoger y Nuevos sonidos es todo.
        OchoProcessor plantilla;
        plantilla.carpetaDeOmnisphere = omnisphere;
        plantilla.hacerLista();
        plantilla.yaAbrioLista();
        plantilla.getStateInformation (estado);
        o.setStateInformation (estado.getData(), (int) estado.getSize());
        otraVez();
        revisar (escogiendo() && o.libreriasElegidas().isEmpty() && ! seVe (noCambian) && o.sonidoDePista (0).nombre.isEmpty(), "la plantilla no abre vacia");
        libreria ("Uno")->setToggleState (true, juce::sendNotificationSync);
        revisar (seVe (noCambian), "con la lista abierta no deja ver los pasos");
        picar ("Nuevos sonidos");
        revisar (cerrado() && ! o.faltaAbrirLista() && todasDe ({ "Uno" }), "desde la plantilla pide pasos");

        // Una libreria que instalo despues de guardar la rola: sale, y para usarla van los pasos.
        omnisphere.getChildFile ("Settings Library/Patches/Factory/Zeta.db")
                  .replaceWithText ("<FileSystem>\n<DIR name=\"Drums + Perc\">\n<DIR name=\"Kicks\">\n<FILE name=\"Kick Nuevo.prt_omn\" offset=\"12\" size=\"34\"/>\n</DIR>\n</DIR>\n</FileSystem>\n");
        ventana.reset();
        OchoProcessor luego;
        luego.carpetaDeOmnisphere = omnisphere;
        luego.setStateInformation (estado.getData(), (int) estado.getSize());
        ventana.reset (luego.createEditor());
        if (auto* zeta = libreria ("Zeta"))
        {
            revisar (zeta->getButtonText() == "Zeta  1", "no cuenta la libreria nueva");
            zeta->setToggleState (true, juce::sendNotificationSync);
            revisar (luego.loQueFalta() == juce::StringArray { "Zeta" } && seVe ("Agregar"), "no dice que falta la libreria nueva");
            picar ("Nuevos sonidos");
            revisar (enLosPasos() && luego.faltaAbrirLista() && luego.listaDeSonidos()->cuantos() == 246 && luego.loQueFalta().isEmpty(), "no agrega la libreria nueva");
        }
        ventana.reset();
    }

    omnisphere.deleteRecursively();
}

// Todos los dibujos, para verlos de cerca.
void fotoDeDibujos (const juce::File& archivo)
{
    const auto& nombres = OchoProcessor::nombresDeTipos();
    juce::Image imagen (juce::Image::ARGB, 1050, 330, true, juce::SoftwareImageType());
    juce::Graphics g (imagen);
    g.fillAll (juce::Colour (0xff15161c));
    for (int i = 0; i < nombres.size(); ++i)
    {
        const juce::Rectangle<float> lugar ((float) (i % 7) * 150.0f, (float) (i / 7) * 165.0f, 150.0f, 165.0f);
        dibujos::pintar (g, (motor::Tipo) i, lugar.withHeight (110.0f).reduced (8.0f), juce::Colour::fromHSV ((float) i / 13.0f, 0.55f, 1.0f, 1.0f));
        dibujos::pintar (g, (motor::Tipo) i, lugar.withTop (lugar.getY() + 108.0f).withHeight (25.0f), juce::Colour::fromHSV ((float) i / 13.0f, 0.55f, 1.0f, 1.0f));
        g.setColour (juce::Colours::white);
        g.drawText (nombres[i], lugar.withTop (lugar.getBottom() - 28.0f), juce::Justification::centred);
    }
    guardarFoto (imagen, archivo);
}

void probarSecuenciador (const juce::File& carpeta)
{
    const motor::Paso golpe { true, 100, 100, motor::Redoble::ninguno };

    std::cout << "Libre: un patron de 2 compases completo aunque el de FL dure 1" << std::endl;
    for (const int tamano : { 1, 37, 480, 2048, 0 })
    {
        OchoProcessor ocho;
        ocho.patrones[0].escribir (0, 0, golpe);
        ocho.patrones[0].escribir (1, 16, golpe);
        const auto v = soloPrendidas (tocar (ocho, 16.0, 4.0, tamano));
        revisar (v.size() == 4, "salieron " + juce::String ((int) v.size()) + " golpes, van 4");
        for (size_t i = 0; i < v.size(); ++i)
        {
            revisar (v[i].canal == (int) (i % 2) + 1 && v[i].nota == 60 && v[i].fuerza == 127, "canal, nota o fuerza");
            revisar (std::abs (v[i].muestra - (juce::int64) ((double) i * 4.0 * porNegra)) <= 1, "tiempo");
        }
    }

    std::cout << "Con humano y loop no se pierden ni se repiten golpes" << std::endl;
    for (const int tamano : { 1, 480, 0 })
    {
        OchoProcessor ocho;
        poner (ocho, "humano", 100.0f);
        for (int i = 0; i < 8; ++i)
            for (int s = 0; s < 32; ++s)
                ocho.patrones[0].escribir (i, s, golpe);
        const auto n = soloPrendidas (tocar (ocho, 31.9, 4.0, tamano)).size();
        revisar (n == 8 * 128, "salieron " + juce::String ((int) n) + " de 1024");
    }

    std::cout << "Cancion: la nota escoge el patron" << std::endl;
    for (const int tamano : { 1, 37, 480, 2048, 0 })
    {
        OchoProcessor ocho;
        poner (ocho, "modo", 1.0f);
        ocho.patrones[0].numPasos = 16;
        ocho.patrones[0].escribir (0, 0, golpe);
        ocho.patrones[7].escribir (7, 0, golpe);
        const auto en = [] (double negra) { return (juce::int64) std::llround (negra * porNegra); };
        // Nada hasta la negra 2, luego A por 8 negras (2 vueltas), H por 4 y silencio.
        const auto v = soloPrendidas (tocar (ocho, 20.0, 0.0, tamano,
            { { en (2), 60, true }, { en (10), 60, false }, { en (10), 67, true }, { en (14), 67, false } }));
        revisar (v.size() == 3, "salieron " + juce::String ((int) v.size()) + ", van 3");
        const double tiempos[] = { 2, 6, 10 };
        const int canales[] = { 1, 1, 8 };
        for (size_t i = 0; i < juce::jmin<size_t> (3, v.size()); ++i)
            revisar (v[i].canal == canales[i] && std::abs (v[i].muestra - en (tiempos[i])) <= 1, "golpe de Cancion " + juce::String ((int) i));
    }

    std::cout << "Fill desde el boton" << std::endl;
    {
        OchoProcessor ocho;
        bool pedido = false;
        const auto v = soloPrendidas (tocar (ocho, 16.0, 4.0, 480, {}, [&] (juce::int64 hechas)
        {
            if (! pedido && hechas > (juce::int64) (5.0 * porNegra))
            {
                pedido = true;
                ocho.pedirFill = true;
            }
        }));
        revisar (v.size() == 8, "el fill son 4 de snare y 4 de tom, salieron " + juce::String ((int) v.size()));
        for (const auto& e : v)
            revisar ((e.canal == 2 || e.canal == 6) && (double) e.muestra >= 7.0 * porNegra - 1.0 && (double) e.muestra < 8.0 * porNegra, "golpe del fill");
        revisar (! ocho.fillPendiente, "el fill no se apago");
    }

    std::cout << "Generos, guardado y fotos" << std::endl;
    {
        OchoProcessor ocho;
        const auto generos = ocho.nombresDeGeneros();
        revisar (generos.size() == 15, "deben ser 15 generos");

        for (int i = 0; i < generos.size(); ++i)
        {
            const auto mensaje = ocho.cargarGenero (i);
            std::cout << "  " << mensaje.toRawUTF8() << std::endl;
            const bool lleva = juce::StringArray { "Drill", "House", "Cumbia", "Afrobeats" }.contains (generos[i]);
            revisar (mensaje.contains (txt ("Percusión")) == lleva, "aviso de percusion en " + generos[i]);
            revisar (soloPrendidas (tocar (ocho, 8.0, 0.0, 480)).size() > 10, "genero vacio: " + generos[i]);
        }

        ocho.cargarGenero (generos.indexOf ("Trap"));
        ocho.patrones[0].escribir (1, 4, { true, 45, 50, motor::Redoble::ninguno });
        ocho.cambiarNombre (7, txt ("Güiro"));
        ocho.cambiarNota (7, 62);
        poner (ocho, "swing4", 35.0f);
        poner (ocho, "humano", 20.0f);
        ocho.patrones[3].numPasos = 64;
        ocho.patrones[3].escribir (5, 63, golpe);
        juce::MemoryBlock estado, otraVez;
        ocho.getStateInformation (estado);

        OchoProcessor copia;
        copia.setStateInformation (estado.getData(), (int) estado.getSize());
        copia.getStateInformation (otraVez);
        revisar (copia.nombreDePista (7) == txt ("Güiro") && copia.notaDePista (7) == 62, "nombre o nota no regresan");
        revisar (copia.patrones[3].numPasos == 64 && copia.patrones[3].leer (5, 63).prendido, "patron D no regresa");
        for (size_t p = 0; p < 8; ++p)
            for (int i = 0; i < 8; ++i)
                for (int s = 0; s < 64; ++s)
                    revisar (copia.patrones[p].leer (i, s).empacar() == ocho.patrones[p].leer (i, s).empacar(), "paso cambiado al guardar");
        revisar (estado == otraVez, "guardar y abrir no da lo mismo");
        const char basura[] = "no soy un estado";
        copia.setStateInformation (basura, sizeof (basura));

        ocho.pasoActual = 12;
        ocho.patronSonando = 0;
        foto (ocho, carpeta.getChildFile ("trap.png"));
        ocho.pasoActual = -1;
        ocho.patronSonando = -1;

        const auto antes = soloPrendidas (tocar (ocho, 8.0, 0.0, 480)).size();
        ocho.limpiarPatron();
        revisar (soloPrendidas (tocar (ocho, 8.0, 0.0, 480)).empty(), "limpiar deja golpes");
        ocho.deshacer();
        revisar (soloPrendidas (tocar (ocho, 8.0, 0.0, 480)).size() == antes, "deshacer no regresa todo");
        poner (ocho, "patron", 3.0f);
        foto (ocho, carpeta.getChildFile ("cuatro-compases.png"));
    }

    std::cout << "Nuevo ritmo" << std::endl;
    {
        OchoProcessor ocho;
        juce::Random azar (5);
        const auto generos = ocho.nombresDeGeneros();
        const auto copiar = [&] { std::vector<std::uint32_t> v; for (auto& f : ocho.patrones[0].pasos) for (auto& s : f) v.push_back (s); return v; };

        for (int g = 0; g < generos.size(); ++g)
        {
            ocho.cargarGenero (g);
            const auto base = copiar();
            const auto prendido = [] (const std::vector<std::uint32_t>& v, int pista, int s) { return motor::Paso::desempacar (v[(size_t) (pista * 64 + s)]).prendido; };
            poner (ocho, "swing4", 33.0f);
            std::vector<std::vector<std::uint32_t>> vistos { base };

            for (int vez = 0; vez < 40; ++vez)
            {
                ocho.patrones[0].numPasos = 16 << (vez % 3);
                const auto mensaje = ocho.nuevoRitmo (azar);
                const auto v = copiar();
                revisar (mensaje.contains (generos[g]), "el ritmo no es del genero " + generos[g]);
                revisar (ocho.patrones[0].numPasos == 16 << (vez % 3), "cambio los compases");
                revisar (std::find (vistos.begin(), vistos.end(), v) == vistos.end(), "ritmo repetido en " + generos[g]);
                vistos.push_back (v);
                int golpes = 0;

                for (int s = 0; s < 32; ++s)
                {
                    revisar (! (prendido (v, 3, s) && prendido (v, 4, s)), "hat abierto y cerrado juntos");
                    for (int i = 0; i < 8; ++i)
                        golpes += prendido (v, i, s);
                }

                revisar (prendido (v, 0, 0), "sin bombo al inicio: " + generos[g]);
                revisar (golpes >= 14 && golpes <= 110, generos[g] + " con " + juce::String (golpes) + " golpes");
            }

            revisar (std::abs (ocho.parametros.getRawParameterValue ("swing4")->load() - 33.0f) < 0.01f, "cambio el swing del usuario");
        }

        ocho.nuevoRitmo (azar);
        const auto uno = copiar();
        ocho.nuevoRitmo (azar);
        ocho.nuevoRitmo (azar);
        ocho.deshacer();
        ocho.deshacer();
        revisar (copiar() == uno, "Deshacer no regresa dos ritmos");

        juce::MemoryBlock estado;
        ocho.getStateInformation (estado);
        OchoProcessor copia;
        copia.setStateInformation (estado.getData(), (int) estado.getSize());
        revisar (copia.numGeneroElegido() == generos.size() - 1, "no guarda el genero");

        ocho.elegirCualquierGenero();
        juce::StringArray distintos;
        for (int i = 0; i < 60; ++i)
            distintos.addIfNotAlreadyThere (ocho.nuevoRitmo (azar).upToFirstOccurrenceOf ("(", false, false));
        revisar (distintos.size() > 8, "Cualquiera casi no cambia de genero");
        revisar (ocho.numGeneroElegido() == -1, "Cualquiera se quedo en un genero");

        poner (ocho, "patron", 1.0f);
        ocho.cargarGenero (generos.indexOf ("Trap"));
        ocho.nuevoRitmo (azar);
        for (int i = 0; i < 8; ++i)
            revisar (ocho.parametros.getRawParameterValue (OchoProcessor::id ("swing", i))->load() < 0.01f, "queda swing del genero anterior");
        foto (ocho, carpeta.getChildFile ("nuevo.png"));
    }
}


// En FL pasan unas decimas de segundo mientras iguala las pistas. Aqui el reloj se espera.
void atender (OchoProcessor& ocho)
{
    ocho.atenderCaptura();

    while (ocho.captura.comoVa() == Captura::igualando)
    {
        juce::Thread::sleep (1);
        ocho.atenderCaptura();
    }
}

// Un FL de mentiras: la bateria en el rack y varios Omni Drum Audio en el Mixer, cada uno con un
// sonido distinto que dice en que muestra va.
struct Mezclador
{
    static constexpr int compas = 96000;        // a 120 bpm y 48 kHz

    explicit Mezclador (OchoProcessor& o) : ocho (o)
    {
        ocho.setPlayHead (&cabezal);
        ocho.setRateAndBufferSizeDetails (hz, 2048);
        cabezal.tocando = false;
        delMixer.tocando = false;
    }

    ~Mezclador()                                { ocho.setPlayHead (nullptr); }

    PuenteProcessor& agregar (const char* canal)
    {
        auto* p = puentes.add (new PuenteProcessor());
        p->setPlayHead (&delMixer);
        p->setRateAndBufferSizeDetails (hz, 2048);
        juce::AudioProcessor::TrackProperties suyo;
        suyo.name = juce::String (canal);
        p->updateTrackProperties (suyo);
        p->acomodarse();
        return *p;
    }

    // Pasa de 1 a proposito: no se debe recortar. Cada compas suena distinto, para saber en cual empezo.
    static float sonido (int puente, juce::int64 muestra)
    {
        return 0.4f * (float) (puente + 1) * (float) (((muestra + muestra / compas * 41) * 7919 + puente * 31) % 1000 - 500) / 500.0f;
    }

    void correr (juce::int64 muestras)
    {
        for (const auto fin = reloj + muestras; reloj < fin;)
        {
            const auto lugar = reloj % (loop * compas);
            const int n = (int) juce::jmin (fin - reloj, (juce::int64) (1 + azar.nextInt (2048)), loop * compas - lugar);
            cabezal.ppq = (double) lugar / porNegra;
            const auto suyo = reloj - atraso;       // lo que apenas va pasando por el Mixer
            delMixer.tocando = cabezal.tocando && suyo >= 0;
            delMixer.ppq = (double) (juce::jmax ((juce::int64) 0, suyo) % (loop * compas)) / porNegra;
            const bool antes = azar.nextBool();     // FL no promete a quien llama primero

            if (antes)
                tocarBateria (n);

            for (int i = 0; i < puentes.size(); ++i)
            {
                if (i == apagado)
                    continue;

                juce::AudioBuffer<float> b (2, n), original (2, n);
                juce::MidiBuffer midi;

                for (int s = 0; s < n; ++s)
                {
                    b.setSample (0, s, sonido (i, suyo + s));
                    b.setSample (1, s, -sonido (i, suyo + s));
                }

                original.makeCopyOf (b);
                puentes[i]->processBlock (b, midi);

                for (int c = 0; c < 2; ++c)
                    iguales = iguales && std::memcmp (b.getReadPointer (c), original.getReadPointer (c), (size_t) n * sizeof (float)) == 0;
            }

            if (! antes)
                tocarBateria (n);

            atender (ocho);
            reloj += n;
        }
    }

    void tocarBateria (int n)
    {
        juce::AudioBuffer<float> b (2, n);
        juce::MidiBuffer midi;
        ocho.processBlock (b, midi);
    }

    void darPlay()          { reloj = 0; cabezal.tocando = true; }
    void darStop()          { cabezal.tocando = false; correr (3000); }

    // Cuantas muestras de lo capturado no son las que sonaron desde "inicio".
    int malas (int puente, int canal, int punto, juce::int64 inicio) const
    {
        const auto& p = ocho.captura.pista (canal, punto);
        int cuantas = p.hay() ? 0 : -1;

        for (int s = 0; s < p.sonido.getNumSamples(); ++s)
            cuantas += juce::exactlyEqual (p.sonido.getSample (0, s), sonido (puente, inicio + s))
                    && juce::exactlyEqual (p.sonido.getSample (1, s), -sonido (puente, inicio + s)) ? 0 : 1;

        return cuantas;
    }

    OchoProcessor& ocho;
    Cabezal cabezal, delMixer;
    juce::OwnedArray<PuenteProcessor> puentes;
    juce::Random azar { 11 };
    juce::int64 reloj = 0, atraso = 0;
    int loop = 1;                   // compases del patron de FL
    int apagado = -1;
    bool iguales = true;
};

// Con cayo, como si ahí se hubiera soltado un audio.
juce::Image fotoDeAudio (OchoProcessor& ocho, const juce::File& archivo, int cayo = -1)
{
    ocho.dejarDeEstrenar();
    const std::unique_ptr<juce::AudioProcessorEditor> ventana (ocho.createEditor());

    for (auto* hijo : ventana->getChildComponent (0)->getChildren())
        if (auto* boton = dynamic_cast<juce::Button*> (hijo); boton != nullptr && hijo->getComponentID() == "audio")
            boton->onClick();

    if (cayo >= 0)
        for (auto* hijo : ventana->getChildComponent (0)->getChildren())
            if (hijo->getComponentID() == "panelDeAudio")
                hijo->handleCommandMessage (cayo);

    const auto foto = ventana->createComponentSnapshot (ventana->getLocalBounds(), true, 1.5f);
    guardarFoto (foto, archivo);
    return foto;
}

// Una ventana que se llama como las de FL, con otra adentro. Nunca se enseñan.
struct VentanaDeFL
{
    explicit VentanaDeFL (const wchar_t* nombre)
    {
        WNDCLASSW clase {};
        clase.lpfnWndProc = DefWindowProcW;
        clase.hInstance = GetModuleHandleW (nullptr);
        clase.lpszClassName = nombre;
        RegisterClassW (&clase);
        entera = CreateWindowExW (0, nombre, L"", WS_POPUP, 0, 0, 10, 10, nullptr, nullptr, clase.hInstance, nullptr);
        parte = CreateWindowExW (0, L"STATIC", L"", WS_CHILD, 0, 0, 5, 5, entera, nullptr, clase.hInstance, nullptr);
    }

    ~VentanaDeFL()      { DestroyWindow (entera); }

    HWND entera = nullptr, parte = nullptr;
};

void probarDondeCae()
{
    juce::Component nuestra;
    nuestra.addToDesktop (0);
    const VentanaDeFL rack (L"TStepSeqForm"), mixer (L"TFXForm"), playlist (L"TEventEditForm"), fondo (L"TWPControl");
    const auto cae = [] (void* ventana) { return Captura::dondeCayo (ventana); };
    revisar (rack.parte != nullptr && mixer.parte != nullptr && playlist.parte != nullptr && fondo.parte != nullptr, "no se hicieron las ventanas");
    revisar (cae (rack.entera) == Captura::enElRack && cae (rack.parte) == Captura::enElRack, "no reconoce el Channel Rack");
    revisar (cae (mixer.entera) == Captura::enElRack && cae (mixer.parte) == Captura::enElRack, "no reconoce el Mixer");
    revisar (cae (playlist.entera) == Captura::enElPlaylist && cae (playlist.parte) == Captura::enElPlaylist, "no reconoce el playlist");
    revisar (cae (fondo.entera) == Captura::afuera && cae (fondo.parte) == Captura::afuera, "cuenta el fondo de FL");
    revisar (cae (nuestra.getPeer()->getNativeHandle()) == Captura::afuera, "cuenta la ventana del plugin");
    revisar (cae (GetShellWindow()) == Captura::afuera && cae (nullptr) == Captura::afuera, "cuenta otro programa");
}

juce::AudioBuffer<float> leerWav (const juce::String& ruta)
{
    juce::AudioBuffer<float> b;
    auto entrada = ruta.isEmpty() ? nullptr : juce::File (ruta).createInputStream();

    if (const std::unique_ptr<juce::AudioFormatReader> l (entrada == nullptr ? nullptr : juce::WavAudioFormat().createReaderFor (entrada.release(), true)); l != nullptr)
    {
        revisar (l->usesFloatingPointData && juce::exactlyEqual (l->sampleRate, hz), "formato de " + ruta);
        b.setSize (2, (int) l->lengthInSamples);
        l->read (&b, 0, b.getNumSamples(), 0, true, true);
    }

    return b;
}

// Lo que FL recibe segun donde lo sueltan. En el Channel Rack, una copia con el volumen que le quita.
void probarArrastre (const juce::File& carpeta)
{
    const auto destino = carpeta.getChildFile (juce::String::fromUTF8 ("arrastre, canción"));
    destino.deleteRecursively();
    destino.createDirectory();
    juce::StringArray normales;
    juce::AudioBuffer<float> original (2, 5000);

    for (int i = 0; i < 2; ++i)
    {
        for (int s = 0; s < original.getNumSamples(); ++s)
            for (int c = 0; c < 2; ++c)
                original.setSample (c, s, 1.7f * std::sin (0.01f * (float) (s * (i + 1) + 40 * c)));

        const auto archivo = destino.getChildFile (i == 0 ? "Kick limpio.wav" : "Snare limpio.wav");
        std::unique_ptr<juce::OutputStream> salida = archivo.createOutputStream();
        juce::WavAudioFormat().createWriterFor (salida, juce::AudioFormatWriterOptions().withSampleRate (hz).withNumChannels (2).withBitsPerSample (32)
                                                            .withSampleFormat (juce::AudioFormatWriterOptions::SampleFormat::floatingPoint))
            ->writeFromAudioSampleBuffer (original, 0, original.getNumSamples());
        normales.add (archivo.getFullPathName());
    }

    const auto fuertes = Captura::paraElRack (normales);
    revisar (fuertes.size() == 2 && fuertes[0] != normales[0] && juce::File (fuertes[1]).getFileName() == "Snare limpio.wav", "copias: " + fuertes.joinIntoString (", "));
    revisar (Captura::paraElRack (normales) == fuertes && juce::File (fuertes[0]).getParentDirectory().getNumberOfChildFiles (juce::File::findFiles) == 2, "hace las copias dos veces");
    const auto uno = leerWav (normales[1]), otro = leerWav (fuertes[1]);
    float dif = 0.0f;

    for (int s = 0; s < uno.getNumSamples() && s < otro.getNumSamples(); ++s)
        for (int c = 0; c < 2; ++c)
            dif = juce::jmax (dif, std::abs (otro.getSample (c, s) * 0.38962335f - uno.getSample (c, s)));

    revisar (uno.getNumSamples() == 5000 && otro.getNumSamples() == 5000 && dif < 1.0e-6f && otro.getMagnitude (0, 5000) > 4.3f, "en el Channel Rack no sonaria igual");
    revisar (Captura::paraElRack ({ destino.getChildFile ("no existe.wav").getFullPathName() }).size() == 1, "sin el original no regresa lo que habia");

    const VentanaDeFL rack (L"TStepSeqForm"), mixer (L"TFXForm"), playlist (L"TEventEditForm"), fondo (L"TWPControl");
    HWND debajo = nullptr;
    auto* datos = arrastre::nuevosDatos ([&] (void* v) { return Captura::dondeCayo (v) == Captura::enElRack ? fuertes : normales; }, [&] { return (void*) debajo; });
    FORMATETC formato { CF_HDROP, nullptr, DVASPECT_CONTENT, -1, TYMED_HGLOBAL };
    const auto recibe = [&] (HWND ventana)
    {
        debajo = ventana;
        juce::StringArray lista;
        STGMEDIUM medio {};

        if (datos->GetData (&formato, &medio) == S_OK)
        {
            const auto h = (HDROP) medio.hGlobal;

            for (UINT i = 0, n = DragQueryFileW (h, 0xffffffffu, nullptr, 0); i < n; ++i)
            {
                wchar_t nombre[1024] {};
                DragQueryFileW (h, i, nombre, 1024);
                lista.add (nombre);
            }

            ReleaseStgMedium (&medio);
        }

        return lista;
    };
    revisar (recibe (playlist.parte) == normales && recibe (fondo.entera) == normales && recibe (nullptr) == normales, "fuera del Channel Rack no da el original");
    revisar (recibe (rack.parte) == fuertes && recibe (mixer.entera) == fuertes, "en el Channel Rack no da la copia");
    revisar (recibe (playlist.entera) == normales, "al regresar al playlist se queda con la copia");
    revisar (datos->QueryGetData (&formato) == S_OK, "no ofrece archivos");
    IEnumFORMATETC* formatos = nullptr;
    FORMATETC primero {};
    ULONG cuantos = 0;
    revisar (datos->EnumFormatEtc (DATADIR_GET, &formatos) == S_OK && formatos->Next (1, &primero, &cuantos) == S_OK && primero.cfFormat == CF_HDROP
             && formatos->Next (1, &primero, &cuantos) == S_FALSE, "no dice que trae archivos");
    formatos->Release();
    formato.cfFormat = CF_UNICODETEXT;
    STGMEDIUM nada {};
    revisar (datos->GetData (&formato, &nada) == DV_E_FORMATETC, "ofrece texto");
    void* otra = nullptr;
    revisar (datos->QueryInterface (__uuidof (IDropSource), &otra) == E_NOINTERFACE && otra == nullptr, "dice que es lo que no es");
    revisar (datos->AddRef() == 2 && datos->Release() == 1 && datos->Release() == 0, "se queda en la memoria");
}

// Una ventana que recibe archivos, como las de FL: los pide al entrar y al soltar.
struct Receptor final : IDropTarget
{
    HRESULT STDMETHODCALLTYPE QueryInterface (REFIID id, void** salida) override
    {
        const bool es = id == __uuidof (IUnknown) || id == __uuidof (IDropTarget);
        *salida = es ? this : nullptr;
        return es ? S_OK : E_NOINTERFACE;
    }

    ULONG STDMETHODCALLTYPE AddRef() override       { return 2; }
    ULONG STDMETHODCALLTYPE Release() override      { return 1; }

    juce::String leer (IDataObject* datos) const
    {
        FORMATETC formato { CF_HDROP, nullptr, DVASPECT_CONTENT, -1, TYMED_HGLOBAL };
        STGMEDIUM medio {};
        wchar_t nombre[1024] {};

        if (datos->GetData (&formato, &medio) == S_OK)
        {
            DragQueryFileW ((HDROP) medio.hGlobal, 0, nombre, 1024);
            ReleaseStgMedium (&medio);
        }

        return nombre;
    }

    HRESULT STDMETHODCALLTYPE DragEnter (IDataObject* d, DWORD, POINTL, DWORD* e) override      { alEntrar = leer (d); *e = DROPEFFECT_COPY; return S_OK; }
    HRESULT STDMETHODCALLTYPE DragOver (DWORD, POINTL, DWORD* e) override                       { *e = DROPEFFECT_COPY; return S_OK; }
    HRESULT STDMETHODCALLTYPE DragLeave() override                                              { return S_OK; }
    HRESULT STDMETHODCALLTYPE Drop (IDataObject* d, DWORD, POINTL, DWORD* e) override           { alSoltar = leer (d); *e = DROPEFFECT_COPY; return S_OK; }

    juce::String alEntrar, alSoltar;
};

// A un escritorio escondido no le llega el mouse, y Windows espera a que se mueva: se lo dice a la
// ventana con la que arrastra, que es de otro hilo de este mismo programa.
void moverMouse (UINT mensaje, WPARAM botones)
{
    for (HWND v = nullptr; (v = FindWindowExW (HWND_MESSAGE, v, L"CLIPBRDWNDCLASS", nullptr)) != nullptr;)
    {
        DWORD programa = 0;
        const auto hilo = GetWindowThreadProcessId (v, &programa);

        if (programa == GetCurrentProcessId() && hilo != GetCurrentThreadId())
            PostMessageW (v, mensaje, botones, MAKELPARAM (50, 50));
    }
}

// El arrastre completo, en su hilo. Solo en un escritorio escondido: sin el boton apretado lo suelta
// luego luego en lo que haya bajo el mouse, y en la pantalla de Manuel podria ser cualquier cosa.
void probarHiloDelArrastre()
{
    wchar_t escritorio[64] {};
    GetUserObjectInformationW (GetThreadDesktop (GetCurrentThreadId()), UOI_NAME, escritorio, sizeof (escritorio), nullptr);

    if (juce::String (escritorio) == "Default")
    {
        std::cout << "  Aqui no: solo en un escritorio escondido." << std::endl;
        return;
    }

    revisar (SUCCEEDED (OleInitialize (nullptr)), "OLE");

    struct Caso { const wchar_t* clase; const char* espero; Captura::Cayo cayo; bool escape; };

    for (const auto& caso : { Caso { L"TStepSeqForm", "C:\\fuerte.wav", Captura::enElRack, false }, { L"TFXForm", "C:\\fuerte.wav", Captura::enElRack, false },
                              { L"TEventEditForm", "C:\\normal.wav", Captura::enElPlaylist, false }, { L"TWPControl", "C:\\normal.wav", Captura::afuera, false },
                              { L"TEventEditForm", "C:\\normal.wav", Captura::enElPlaylist, true } })
    {
        const auto que = juce::String (caso.clase) + (caso.escape ? ", Escape" : "");
        const VentanaDeFL ventana (caso.clase);
        SetWindowPos (ventana.entera, HWND_TOPMOST, -4000, -4000, 12000, 12000, SWP_SHOWWINDOW | SWP_NOACTIVATE);
        Receptor receptor;
        revisar (RegisterDragDrop (ventana.entera, &receptor) == S_OK, que + ": no se registro");
        bool aviso = false, conMouse = false;
        void* donde = nullptr;
        arrastre::empezar ([] (void* v) { return juce::StringArray (Captura::dondeCayo (v) == Captura::enElRack ? "C:\\fuerte.wav" : "C:\\normal.wav"); },
                           [&] (void* v) { aviso = true; donde = v; });

        for (int i = 0; i < 600 && ! aviso; ++i)
        {
            for (MSG m; PeekMessageW (&m, nullptr, 0, 0, PM_REMOVE);)
                DispatchMessageW (&m);

            // El boton se apreto en una ventana de este hilo: el mouse debe pasar de aqui al arrastre. Si
            // no, en FL no se entera de que se movio ni de que lo soltaron, y nunca acaba.
            GUITHREADINFO este { sizeof (GUITHREADINFO) };
            wchar_t quien[32] {};

            if (GetGUIThreadInfo (GetCurrentThreadId(), &este) && este.hwndCapture != nullptr && GetClassNameW (este.hwndCapture, quien, 32) > 0)
                conMouse = conMouse || std::wcscmp (quien, L"CLIPBRDWNDCLASS") == 0;

            if (i % 20 == 10)
                moverMouse (i < 60 ? WM_MOUSEMOVE : caso.escape ? WM_KEYDOWN : WM_LBUTTONUP, i < 60 ? MK_LBUTTON : caso.escape ? VK_ESCAPE : 0);

            Sleep (5);
        }

        revisar (aviso, que + ": el arrastre no acaba");
        revisar (conMouse, que + ": el arrastre no se queda con el mouse");
        // Windows puede soltarlo antes de que le llegue el Escape, porque aqui no hay boton apretado.
        const bool cancelo = caso.escape && receptor.alSoltar.isEmpty();
        revisar (receptor.alEntrar == caso.espero && (cancelo || receptor.alSoltar == caso.espero),
                 que + ": recibio [" + receptor.alEntrar + "] y [" + receptor.alSoltar + "]");
        revisar ((donde == nullptr) == cancelo && Captura::dondeCayo (donde) == (cancelo ? Captura::afuera : caso.cayo), que + ": no supo donde cayo");
        RevokeDragDrop (ventana.entera);
    }

    OleUninitialize();
}

void probarAudio (const juce::File& carpeta)
{
    constexpr auto compas = (juce::int64) Mezclador::compas;
    const auto destino = carpeta.getChildFile ("audio");
    destino.deleteRecursively();

    {
        OchoProcessor ocho;
        ocho.captura.carpeta = destino;
        Mezclador fl (ocho);
        fotoDeAudio (ocho, carpeta.getChildFile ("audio-sin-puentes.png"));
        revisar (ocho.capturar().isNotEmpty() && ! ocho.captura.enCurso(), "captura sin nadie en el Mixer");

        // El segundo del mismo canal es el de despues de los efectos.
        auto& kick = fl.agregar ("Kick");
        auto& snare = fl.agregar ("Snare");
        auto& conReverb = fl.agregar ("Kick");
        revisar (kick.cualPunto() == 0 && snare.cualPunto() == 0 && conReverb.cualPunto() == 1, "no sabe cual va antes y cual despues");
        revisar (ocho.captura.hayPuente (0, 0) && ocho.captura.hayPuente (1, 0) && ocho.captura.hayPuente (0, 1)
                 && ! ocho.captura.hayPuente (2, 0) && ! ocho.captura.hayPuente (1, 1), "se acomodaron mal");
        revisar (ocho.captura.nombreDelCanal (0) == "Kick" && ocho.captura.nombreDelCanal (1) == "Snare", "no sabe los nombres");

        // De 1, 2 y 4 compases, con el patron de FL de 1 y de 4: siempre desde el paso 1 y completo.
        for (const int pasos : { 16, 32, 64 })
            for (const int loop : { 1, 4 })
            {
                const auto que = juce::String (pasos) + " pasos, FL de " + juce::String (loop) + ": ";
                const juce::int64 vuelta = pasos / 16 * compas;
                ocho.patrones[0].numPasos = pasos;
                fl.loop = loop;
                revisar (ocho.capturar().isEmpty() && ocho.captura.comoVa() == Captura::esperando, que + "no espera el Play");
                fl.correr (5000);
                revisar (ocho.captura.comoVa() == Captura::esperando, que + "captura sin Play");
                fl.darPlay();
                fl.correr (2 * vuelta - 3000);
                revisar (ocho.captura.comoVa() == Captura::capturando, que + "no esta capturando");
                fl.correr (6000);
                revisar (ocho.captura.comoVa() == Captura::lista, que + "no acabo");
                revisar (ocho.captura.pista (0, 0).sonido.getNumSamples() == vuelta, que + "no dura lo del patron");
                revisar (fl.malas (0, 0, 0, vuelta) == 0 && fl.malas (1, 1, 0, vuelta) == 0 && fl.malas (2, 0, 1, vuelta) == 0,
                         que + "no es lo que sono");

                // Ya sonando: espera a que el patron vuelva a empezar.
                ocho.capturar();
                fl.correr (4 * vuelta);
                revisar (ocho.captura.comoVa() == Captura::lista, que + "no acabo la segunda");
                bool enSuLugar = false;
                for (juce::int64 v = 2; v < 6; ++v)
                    enSuLugar = enSuLugar || fl.malas (0, 0, 0, v * vuelta) == 0;
                revisar (enSuLugar, que + "sonando, no empieza en el paso 1");
                fl.darStop();
            }

        // Con efectos que tardan, FL le da al Mixer una posicion atrasada: en la rola de Manuel, 200 ms.
        // Aun asi debe empezar en el paso 1 y no un compas antes.
        for (const int atrasado : { 700, 9600, 18400, 50000, 82000 })
            for (const int pasos : { 32, 64 })
                for (const int loop : { 1, 4 })
                {
                    const juce::int64 vuelta = pasos / 16 * compas;
                    ocho.patrones[0].numPasos = pasos;
                    fl.loop = loop;
                    fl.atraso = atrasado;
                    ocho.capturar();
                    fl.darPlay();
                    fl.correr (3 * vuelta + atrasado + 3000);
                    int cual = -1;
                    for (int c = 0; c < 3 * pasos / 16; ++c)
                        if (fl.malas (0, 0, 0, c * compas) == 0 && fl.malas (1, 1, 0, c * compas) == 0 && fl.malas (2, 0, 1, c * compas) == 0)
                            cual = c;
                    revisar (ocho.captura.comoVa() == Captura::lista && cual > 0 && cual % (pasos / 16) == 0,
                             juce::String (pasos) + " pasos, FL de " + juce::String (loop) + ", Mixer atrasado " + juce::String (atrasado / 48)
                                 + " ms: empieza en el compas " + juce::String (cual));
                    fl.darStop();
                }

        fl.atraso = 0;

        // Stop a la mitad: con el siguiente Play empieza otra vez.
        ocho.patrones[0].numPasos = 32;
        fl.loop = 1;
        ocho.capturar();
        fl.darPlay();
        fl.correr (3 * compas);
        fl.darStop();
        revisar (ocho.captura.comoVa() == Captura::esperando, "Stop a la mitad no la regresa a esperar");
        fl.darPlay();
        fl.correr (4 * compas + 3000);
        revisar (ocho.captura.comoVa() == Captura::lista && fl.malas (1, 1, 0, 2 * compas) == 0, "despues de Stop sale mal");

        // Cambiar de patron a la mitad: captura completo el nuevo.
        ocho.patrones[1].numPasos = 16;
        fl.darStop();
        ocho.capturar();
        fl.darPlay();
        fl.correr (3 * compas);
        poner (ocho, "patron", 1.0f);
        fl.correr (3 * compas);
        revisar (ocho.captura.comoVa() == Captura::lista && ocho.captura.pista (0, 0).sonido.getNumSamples() == compas,
                 "cambiar de patron a la mitad");
        poner (ocho, "patron", 0.0f);

        // Un clic en otra parte de la rola la echa a perder: lo dice.
        fl.darStop();
        ocho.capturar();
        fl.darPlay();
        fl.correr (3 * compas);
        fl.reloj += 20000;
        fl.correr (3 * compas);
        revisar (ocho.captura.comoVa() == Captura::fallo && ocho.captura.porQueFallo().isNotEmpty(), "brincar no avisa");
        revisar (fl.malas (0, 0, 0, 0) != -1, "una falla borra lo que ya tenia");

        // Uno apagado no detiene a los demas, y en Cancion no captura.
        fl.darStop();
        fl.apagado = 1;
        ocho.capturar();
        fl.darPlay();
        fl.correr (4 * compas + 3000);
        revisar (ocho.captura.enCurso(), "no espero al apagado");
        ocho.captura.atender (juce::Time::getMillisecondCounter() + 60000);
        revisar (ocho.captura.comoVa() == Captura::lista && ocho.captura.pista (0, 0).hay() && ! ocho.captura.pista (1, 0).hay(), "el apagado la detiene");
        fl.apagado = -1;
        fl.darStop();
        poner (ocho, "modo", 1.0f);
        revisar (ocho.capturar().isNotEmpty() && ! ocho.captura.enCurso(), "captura en Cancion");
        poner (ocho, "modo", 0.0f);

        ocho.capturar();
        {
            OchoProcessor otra;
            revisar (otra.capturar().isNotEmpty(), "dos capturan a la vez");
            ocho.captura.cancelar();
            revisar (otra.capturar().isEmpty(), "cancelar no le da el turno a otra");
        }
        revisar (ocho.capturar().isEmpty(), "al quitar un plugin se queda con el turno");
        fl.darPlay();
        fl.correr (4 * compas + 3000);
        fl.darStop();
        revisar (fl.iguales, "el del Mixer cambia el sonido");

        // Los archivos: se escriben al arrastrar, con lo que pasa de 1 completo.
        revisar (! destino.exists(), "escribe antes de arrastrar");
        const auto todas = ocho.captura.archivosDeTodas (0);
        revisar (todas.size() == 2 && juce::File (todas[0]).getFileName() == "Kick limpio.wav" && juce::File (todas[1]).getFileName() == "Snare limpio.wav",
                 "archivos de todas: " + todas.joinIntoString (", "));
        revisar (ocho.captura.archivosDeTodas (0) == todas, "los escribe dos veces");
        const auto snareLeido = leerWav (todas[1]), junto = leerWav (ocho.captura.archivoDeTodoJunto (0)[0]);
        int distintas = 0, malSumadas = 0;
        for (int s = 0; s < 2 * compas; ++s)
        {
            distintas += juce::exactlyEqual (snareLeido.getSample (0, s), Mezclador::sonido (1, 2 * compas + s)) ? 0 : 1;
            malSumadas += std::abs (junto.getSample (0, s) - Mezclador::sonido (0, 2 * compas + s) - Mezclador::sonido (1, 2 * compas + s)) < 1.0e-6f ? 0 : 1;
        }
        revisar (distintas == 0 && malSumadas == 0, "los archivos no traen lo que sono");
        revisar (junto.getMagnitude (0, junto.getNumSamples()) > 1.1f, "recorta lo que pasa de 1");
        const auto normal = fotoDeAudio (ocho, carpeta.getChildFile ("audio.png"));

        // Si cae en el Channel Rack lo dice y sigue en Libre. Si se suelta afuera no pasa nada.
        {
            const auto cambia = [&] (const juce::Image& otra)
            {
                const juce::Image::BitmapData a (normal, juce::Image::BitmapData::readOnly), b (otra, juce::Image::BitmapData::readOnly);
                for (int y = 0; y < a.height; ++y)
                    if (std::memcmp (a.getLinePointer (y), b.getLinePointer (y), (size_t) (a.width * a.pixelStride)) != 0)
                        return true;
                return false;
            };
            const auto modo = [&] { return ocho.parametros.getRawParameterValue ("modo")->load(); };
            const auto enElRack = fotoDeAudio (ocho, carpeta.getChildFile ("audio-en-el-rack.png"), Captura::enElRack);
            revisar (cambia (enElRack) && juce::exactlyEqual (modo(), 0.0f), "en el Channel Rack no avisa, o se calla");
            const auto afuera = fotoDeAudio (ocho, carpeta.getChildFile ("audio-afuera.png"), Captura::afuera);
            revisar (! cambia (afuera) && juce::exactlyEqual (modo(), 0.0f), "soltado afuera cambia algo");
            fotoDeAudio (ocho, carpeta.getChildFile ("audio-en-el-playlist.png"), Captura::enElPlaylist);
            revisar (juce::exactlyEqual (modo(), 1.0f), "en el playlist no se calla");
            poner (ocho, "modo", 0.0f);
        }

        // Con el audio en el playlist se calla solo, apaga lo que sonaba, y Libre lo regresa.
        {
            const auto prendidas = [&] (int bloques)
            {
                int cuantas = 0;
                for (int i = 0; i < bloques; ++i)
                {
                    juce::AudioBuffer<float> b (2, 1000);
                    juce::MidiBuffer midi;
                    fl.cabezal.ppq = (double) fl.reloj / porNegra;
                    ocho.processBlock (b, midi);
                    fl.reloj += 1000;
                    for (const auto m : midi)
                        cuantas += m.getMessage().isNoteOn() && m.getMessage().getChannel() <= 8 ? 1 : 0;
                }
                return cuantas;
            };
            for (int s = 0; s < 32; s += 4)
                ocho.patrones[0].escribir (0, s, { true, 100, 100, motor::Redoble::ninguno });
            fl.darPlay();
            revisar (prendidas (200) > 0, "en Libre no toca");
            ocho.callarPorElAudio();
            revisar (juce::exactlyEqual (ocho.parametros.getRawParameterValue ("modo")->load(), 1.0f), "no pasa a Cancion");
            revisar (prendidas (400) == 0, "sigue tocando encima del audio");
            ocho.callarPorElAudio();
            revisar (juce::exactlyEqual (ocho.parametros.getRawParameterValue ("modo")->load(), 1.0f), "la segunda vez lo regresa a Libre");
            revisar (ocho.captura.pista (0, 0).suena(), "al callarse pierde lo capturado");
            fotoDeAudio (ocho, carpeta.getChildFile ("audio-callado.png"));
            poner (ocho, "modo", 0.0f);
            revisar (prendidas (400) > 0, "Libre no lo regresa");
            fl.darStop();
            for (int s = 0; s < 32; s += 4)
                ocho.patrones[0].escribir (0, s, {});
        }

        // Guarda su lugar, y una copia del canal toma otro.
        juce::MemoryBlock estado;
        snare.getStateInformation (estado);
        auto* copia = fl.puentes.add (new PuenteProcessor());
        copia->setStateInformation (estado.getData(), (int) estado.getSize());
        copia->acomodarse();
        revisar (! copia->conectado(), "dos en el mismo lugar");
        for (int i = 0; i < 30; ++i)
            copia->acomodarse();
        revisar (copia->conectado() && ocho.captura.hayPuente (2, 0), "la copia no encuentra lugar");
    }

    // Uno en cada canal y ademas el del Master: con efectos, un audio por pista; limpio, uno por canal.
    {
        OchoProcessor ocho;
        ocho.captura.carpeta = destino;
        Mezclador fl (ocho);
        fl.agregar ("Kick");
        fl.agregar ("Snare");
        fl.agregar ("Kick");
        auto& master = fl.agregar ("Master");
        revisar (master.cualPunto() == compartido::enElMaster && ocho.captura.deUnaEnUna(), "con el del Master no van de una en una");
        for (const int pista : { 0, 2 })
            ocho.patrones[0].escribir (pista, 0, { true, 100, 100, motor::Redoble::ninguno });
        ocho.patrones[0].numPasos = 16;
        ocho.capturar();
        fl.darPlay();
        fl.correr (20 * compas);
        revisar (ocho.captura.comoVa() == Captura::fallo && ocho.captura.seColoOtro(), "no nota que el Master suena siempre");
        ocho.capturar();
        fl.correr (60 * compas);
        revisar (ocho.captura.comoVa() == Captura::lista && ! ocho.captura.seColoOtro(), "no acabo: " + ocho.captura.porQueFallo());
        const auto nombre = [&] (int i, int punto) { return ocho.captura.pista (i, punto).nombre; };
        revisar (nombre (0, 0) == "Kick" && nombre (1, 0) == "Snare" && ! ocho.captura.pista (2, 0).hay(), "limpios: " + nombre (0, 0) + ", " + nombre (1, 0));
        revisar (nombre (0, 1) == ocho.nombreDePista (0) && nombre (2, 1) == ocho.nombreDePista (2) && ! ocho.captura.pista (1, 1).hay(),
                 "con efectos: " + nombre (0, 1) + ", " + nombre (2, 1));
        fl.darStop();
    }

    // Al abrir un proyecto cada uno regresa al suyo, sin importar el orden.
    {
        juce::MemoryBlock estados[2];
        for (int i = 0; i < 2; ++i)
        {
            juce::XmlElement xml ("OmniDrumAudio");
            xml.setAttribute ("numero", i == 0 ? 7 : 0);
            xml.setAttribute ("punto", i);
            juce::AudioProcessor::copyXmlToBinary (xml, estados[i]);
        }
        OchoProcessor ocho;
        PuenteProcessor a, b;
        a.setStateInformation (estados[0].getData(), (int) estados[0].getSize());
        b.setStateInformation (estados[1].getData(), (int) estados[1].getSize());
        a.acomodarse();
        b.acomodarse();
        revisar (ocho.captura.hayPuente (7, 0) && ocho.captura.hayPuente (0, 1) && ! ocho.captura.hayPuente (0, 0), "no regresan a su lugar");

        const std::unique_ptr<juce::AudioProcessorEditor> ventana (a.createEditor());
        guardarFoto (ventana->createComponentSnapshot (ventana->getLocalBounds(), true, 1.5f), carpeta.getChildFile ("puente.png"));
    }

    OchoProcessor solo;
    revisar (! solo.captura.hayPuentes (0) && ! solo.captura.hayPuentes (1), "queda ocupado el lugar de los que se quitaron");
}

// Uno solo en el bus de baterias: graba una pista a la vez. Cada una suena con su propio
// volumen y deja cola, para ver que ninguna se cuele en la de otra.
void probarBus (const juce::File& carpeta, int atraso)
{
    constexpr int numPistas = motor::numPistas, compas = Mezclador::compas, cola = 100000;        // la cola pasa de un compas
    const auto destino = carpeta.getChildFile ("audio-bus");
    destino.deleteRecursively();
    const auto volumen = [] (int pista) { return 0.05f * (float) (1 << pista) / 8.0f; };
    const auto cae = [&] (juce::int64 edad) { return edad < 0 || edad >= cola ? 0.0f : 1.0f - (float) edad / (float) cola; };

    OchoProcessor ocho;
    ocho.captura.carpeta = destino;
    Cabezal cabezal, delMixer;
    cabezal.tocando = delMixer.tocando = false;
    ocho.setPlayHead (&cabezal);
    ocho.setRateAndBufferSizeDetails (hz, 2048);
    PuenteProcessor puente;
    puente.setPlayHead (&delMixer);
    puente.setRateAndBufferSizeDetails (hz, 2048);
    juce::AudioProcessor::TrackProperties suyo;
    suyo.name = juce::String ("BATERIA");
    puente.updateTrackProperties (suyo);
    puente.acomodarse();
    revisar (ocho.captura.deUnaEnUna(), "no nota que hay uno solo");

    for (int i = 0; i < numPistas; ++i)
        poner (ocho, OchoProcessor::id ("dinamica", i).toRawUTF8(), 0.0f);

    // Lo que le hacen los buses antes de llegar al Master: aqui, bajarle a la mitad. Y lo que toca otro canal.
    constexpr float porLosBuses = 0.5f;
    PuenteProcessor* delMaster = nullptr;
    float otroCanal = 0.0f;

    juce::Random azar { 5 };
    juce::int64 reloj = 0;
    std::vector<float> enCamino (1 << 18);      // lo que todavia no llega al Mixer
    std::array<juce::int64, 8> ultimo;
    ultimo.fill (-cola);
    std::set<int> sonaron;

    const auto correr = [&] (juce::int64 muestras, const std::function<bool()>& hasta)
    {
        for (const auto fin = reloj + muestras; reloj < fin && ! hasta();)
        {
            const int n = (int) juce::jmin ((juce::int64) (1 + azar.nextInt (2048)), compas - reloj % compas);
            cabezal.ppq = (double) (reloj % compas) / porNegra;     // el patron de FL dura 1 compas
            delMixer.tocando = cabezal.tocando && reloj >= atraso;
            delMixer.ppq = (double) (juce::jmax ((juce::int64) 0, reloj - atraso) % compas) / porNegra;
            juce::AudioBuffer<float> b (2, n);
            juce::MidiBuffer midi;
            ocho.processBlock (b, midi);
            b.clear();
            auto sig = midi.begin();

            for (int s = 0; s < n; ++s)
            {
                for (; sig != midi.end() && (*sig).samplePosition <= s; ++sig)
                    if (const auto m = (*sig).getMessage(); m.isNoteOn() && m.getChannel() <= 8)
                    {
                        ultimo[(size_t) m.getChannel() - 1] = reloj + s;
                        sonaron.insert (m.getChannel() - 1);
                    }

                float suma = 0.0f;
                for (int i = 0; i < numPistas; ++i)
                    suma += volumen (i) * cae (reloj + s - ultimo[(size_t) i]);

                const auto lugar = [&] (juce::int64 cual) -> float& { return enCamino[(size_t) cual % enCamino.size()]; };
                lugar (reloj + s) = suma;
                const float llega = reloj + s >= atraso ? lugar (reloj + s - atraso) : 0.0f;
                b.setSample (0, s, llega);
                b.setSample (1, s, llega);
            }

            juce::MidiBuffer nada;
            puente.processBlock (b, nada);

            if (delMaster != nullptr)
            {
                for (int c = 0; c < 2; ++c)
                    for (int s = 0; s < n; ++s)
                        b.setSample (c, s, porLosBuses * b.getSample (c, s) + otroCanal * std::sin (0.05f * (float) (reloj + s)));

                delMaster->processBlock (b, nada);
            }

            atender (ocho);
            reloj += n;
        }
    };
    const auto acabo = [&] { return ! ocho.captura.enCurso(); };
    const auto nunca = [] { return false; };

    // Lo que debe traer: sus golpes, con la cola de los de la vuelta anterior.
    const auto malas = [&] (const juce::AudioBuffer<float>& sonido, int pasos, const std::vector<int>& cuales, float porCuanto = 1.0f)
    {
        const int vuelta = pasos * compas / 16;
        int mal = sonido.getNumSamples() == vuelta ? 0 : 1000000;

        for (int s = 0; s < sonido.getNumSamples(); s += 7)
        {
            float espero = 0.0f;
            for (const int i : cuales)
            {
                int edad = cola;
                for (int paso = 0; paso < pasos; ++paso)
                    if (ocho.patrones[0].leer (i, paso).prendido)
                        for (const int v : { 0, vuelta })
                            if (const int e = s + v - paso * compas / 16; e >= 0)
                                edad = juce::jmin (edad, e);
                espero += porCuanto * volumen (i) * cae (edad);
            }
            mal += std::abs (sonido.getSample (0, s) - espero) < 0.0005f ? 0 : 1;
        }
        return mal;
    };

    revisar (ocho.capturar().isNotEmpty() && ! ocho.captura.enCurso(), "captura un patron vacio");

    // Abre en Con efectos y dice que falta el del Master. Si aun asi captura con el del bus, se pasa a
    // Limpio: si no, parece que no esta grabando.
    {
        ocho.patrones[0].escribir (0, 0, { true, 100, 100, motor::Redoble::ninguno });
        ocho.dejarDeEstrenar();
        const std::unique_ptr<juce::AudioProcessorEditor> ventana (ocho.createEditor());
        juce::Component* panel = nullptr;

        for (auto* hijo : ventana->getChildComponent (0)->getChildren())
        {
            if (hijo->getComponentID() == "panelDeAudio")
                panel = hijo;

            if (auto* boton = dynamic_cast<juce::Button*> (hijo); boton != nullptr && hijo->getComponentID() == "audio")
                boton->onClick();
        }

        const auto boton = [&] (const juce::String& texto) -> juce::Button&
        {
            for (auto* hijo : panel->getChildren())
                if (auto* b = dynamic_cast<juce::Button*> (hijo); b != nullptr && b->getButtonText() == texto)
                    return *b;

            throw std::runtime_error (("no hay boton " + texto).toStdString());
        };
        revisar (boton ("Con efectos").getToggleState() && ! boton ("Limpio").getToggleState(), "no abre en Con efectos");
        guardarFoto (ventana->createComponentSnapshot (ventana->getLocalBounds(), true, 1.5f), carpeta.getChildFile ("audio-falta-master.png"));
        boton ("Capturar").onClick();
        revisar (ocho.captura.enCurso() && boton ("Limpio").getToggleState(), "no se ve lo que graba");
        boton ("Cancelar").onClick();
        revisar (! ocho.captura.enCurso() && boton ("Limpio").getToggleState(), "no cancela");
    }

    for (const int pasos : { 16, 32, 64 })
    {
        const auto que = juce::String (pasos) + " pasos en el bus: ";
        ocho.patrones[0].numPasos = pasos;

        for (int i = 0; i < numPistas; ++i)
            for (int s = 0; s < 64; ++s)
                ocho.patrones[0].escribir (i, s, { i != 5 && s < pasos && (s + i) % (4 + i) == 0, 100, 100, motor::Redoble::ninguno });

        poner (ocho, OchoProcessor::id ("mute", 6).toRawUTF8(), 1.0f);
        reloj = 0;
        ultimo.fill (-cola);
        cabezal.tocando = true;
        revisar (ocho.capturar().isEmpty(), que + "no empieza");
        correr (20000, nunca);
        revisar (ocho.captura.avance().startsWith (ocho.nombreDePista (0) + ", 1 de 7"), que + "avance: " + ocho.captura.avance());
        if (pasos == 32)
            fotoDeAudio (ocho, carpeta.getChildFile ("audio-bus-grabando.png"));
        sonaron.clear();
        correr (compas / 2, nunca);
        revisar (sonaron.size() == 1 && sonaron.count (0) == 1, que + "no toca una sola");
        correr ((juce::int64) 200 * compas, acabo);
        revisar (ocho.captura.comoVa() == Captura::lista, que + "no acabo: " + ocho.captura.porQueFallo());

        for (int i = 0; i < numPistas; ++i)
        {
            const auto& p = ocho.captura.pista (i, 0);
            const bool va = i != 5 && i != 6;
            revisar (p.hay() == va, que + "pista de mas o de menos: " + juce::String (i));
            if (va)
                revisar (malas (p.sonido, pasos, { i }) == 0 && p.nombre == ocho.nombreDePista (i), que + "no trae solo lo suyo: " + juce::String (i) + ", malas " + juce::String (malas (p.sonido, pasos, { i })));
        }

        // El de todo junto es lo que sono en el bus.
        juce::WavAudioFormat wav;
        juce::AudioBuffer<float> junto;
        const auto ruta = ocho.captura.archivoDeTodoJunto (0);
        if (const std::unique_ptr<juce::AudioFormatReader> l (ruta.isEmpty() ? nullptr : wav.createReaderFor (juce::File (ruta[0]).createInputStream().release(), true)); l != nullptr)
        {
            junto.setSize (2, (int) l->lengthInSamples);
            l->read (&junto, 0, junto.getNumSamples(), 0, true, true);
        }
        revisar (malas (junto, pasos, { 0, 1, 2, 3, 4, 7 }) == 0, que + "todo junto");
        revisar (ocho.captura.archivosDeTodas (0).size() == 6, que + "archivos");

        // Al acabar vuelven a sonar todas.
        sonaron.clear();
        correr (4 * compas, nunca);
        revisar (sonaron.size() == 6, que + "no regresan las demas");
        cabezal.tocando = false;
        correr (5000, nunca);

        if (pasos == 32)
            fotoDeAudio (ocho, carpeta.getChildFile ("audio-bus.png"));
    }

    // Stop y un brinco a la mitad: repite la que iba y las demas salen bien.
    ocho.patrones[0].numPasos = 32;
    for (int i = 0; i < numPistas; ++i)
        for (int s = 0; s < 64; ++s)
            ocho.patrones[0].escribir (i, s, { (i == 0 || i == 3) && s % (4 + i) == 0, 100, 100, motor::Redoble::ninguno });
    reloj = 0;
    ultimo.fill (-cola);
    cabezal.tocando = true;
    ocho.capturar();
    correr (3 * compas, nunca);
    cabezal.tocando = false;
    correr (300000, nunca);
    cabezal.tocando = true;
    reloj += compas - reloj % compas;
    correr (3 * compas, nunca);
    reloj += 20000;
    correr ((juce::int64) 100 * compas, acabo);
    revisar (ocho.captura.comoVa() == Captura::lista && malas (ocho.captura.pista (0, 0).sonido, 32, { 0 }) == 0
             && malas (ocho.captura.pista (3, 0).sonido, 32, { 3 }) == 0, "Stop y brinco en el bus: " + ocho.captura.porQueFallo());

    // Cambiar de patron o cancelar: lo dice y vuelven a sonar todas.
    ocho.capturar();
    correr (compas, nunca);
    poner (ocho, "patron", 1.0f);
    correr (compas, nunca);
    revisar (ocho.captura.comoVa() == Captura::fallo && ocho.captura.porQueFallo().contains ("patr") && ocho.captura.solo() == -1, "cambiar de patron en el bus");
    revisar (ocho.captura.pista (0, 0).hay(), "una falla en el bus borra lo que ya tenia");
    poner (ocho, "patron", 0.0f);
    ocho.capturar();
    correr (compas, nunca);
    revisar (ocho.captura.solo() == 0, "no la deja sola");
    ocho.captura.cancelar();
    revisar (ocho.captura.solo() == -1 && ocho.captura.avance().isEmpty(), "cancelar la deja sola");

    // Con otro en el Master, los audios con efectos son los suyos y los limpios siguen siendo los del bus.
    {
        PuenteProcessor enMaster;
        enMaster.setPlayHead (&delMixer);
        enMaster.setRateAndBufferSizeDetails (hz, 2048);
        suyo.name = juce::String ("Master");
        enMaster.updateTrackProperties (suyo);
        enMaster.acomodarse();
        revisar (enMaster.conectado() && enMaster.cualPunto() == compartido::enElMaster && ocho.captura.hayMaster() && ocho.captura.deUnaEnUna()
                 && ocho.captura.hayPuentes (compartido::conEfectos), "no reconoce el Master");
        delMaster = &enMaster;

        // Suena otro canal: lo dice antes de grabar nada, y a la segunda le cree.
        otroCanal = 0.05f;
        cabezal.tocando = true;
        sonaron.clear();
        ocho.capturar();
        correr (compas, nunca);
        revisar (ocho.captura.avance().startsWith ("el silencio, 1 de 4"), "no empieza callado: " + ocho.captura.avance());
        sonaron.clear();
        correr ((juce::int64) 100 * compas, acabo);
        revisar (sonaron.empty() && ocho.captura.comoVa() == Captura::fallo && ocho.captura.porQueFallo().contains ("algo") && ocho.captura.solo() == -1,
                 "no nota que suena otro canal: " + ocho.captura.porQueFallo());
        fotoDeAudio (ocho, carpeta.getChildFile ("audio-suena-otro.png"));
        ocho.capturar();
        correr (compas, nunca);
        revisar (ocho.captura.avance().startsWith (ocho.nombreDePista (0) + ", 1 de 3"), "a la segunda no le cree: " + ocho.captura.avance());
        ocho.captura.cancelar();

        // Ya nadie mas suena.
        otroCanal = 0.0f;
        for (const bool deNuevo : { false, true })
        {
            const juce::String que = deNuevo ? "Master, otra vez: " : "Master: ";
            revisar (ocho.capturar().isEmpty(), que + "no empieza");
            correr (compas, nunca);
            revisar (ocho.captura.avance().startsWith (deNuevo ? juce::String ("el silencio, 1 de 4") : ocho.nombreDePista (0)), que + ocho.captura.avance());
            correr ((juce::int64) 100 * compas, acabo);
            revisar (ocho.captura.comoVa() == Captura::lista, que + "no acabo: " + ocho.captura.porQueFallo());

            for (const int i : { 0, 3 })
            {
                revisar (malas (ocho.captura.pista (i, 0).sonido, 32, { i }) == 0, que + "el limpio no es el del bus");
                revisar (malas (ocho.captura.pista (i, 1).sonido, 32, { i }, porLosBuses) == 0 && ocho.captura.pista (i, 1).nombre == ocho.nombreDePista (i),
                         que + "el que trae efectos no es el del Master");
            }
            revisar (! ocho.captura.pista (1, 0).hay() && ! ocho.captura.pista (1, 1).hay(), que + "pistas de mas");
            revisar (malas (leerWav (ocho.captura.archivoDeTodoJunto (0)[0]), 32, { 0, 3 }) == 0
                     && malas (leerWav (ocho.captura.archivoDeTodoJunto (1)[0]), 32, { 0, 3 }, porLosBuses) == 0, que + "todo junto");
        }
        fotoDeAudio (ocho, carpeta.getChildFile ("audio-master.png"));
        cabezal.tocando = false;
        correr (5000, nunca);
        delMaster = nullptr;

        // Uno de mas en el Master se queda esperando. Una copia que cae en otro canal deja de ser el del Master.
        PuenteProcessor deMas, copia;
        deMas.updateTrackProperties (suyo);
        deMas.acomodarse();
        revisar (! deMas.conectado() && deMas.sobra() && ! enMaster.sobra() && ocho.captura.hayMaster(), "dos en el Master");
        const std::unique_ptr<juce::AudioProcessorEditor> ventana (enMaster.createEditor()), ventanaDeMas (deMas.createEditor());
        guardarFoto (ventana->createComponentSnapshot (ventana->getLocalBounds(), true, 1.5f), carpeta.getChildFile ("puente-master.png"));
        guardarFoto (ventanaDeMas->createComponentSnapshot (ventanaDeMas->getLocalBounds(), true, 1.5f), carpeta.getChildFile ("puente-de-mas.png"));
        juce::MemoryBlock estado;
        enMaster.getStateInformation (estado);
        copia.setStateInformation (estado.getData(), (int) estado.getSize());
        suyo.name = juce::String ("Voz");
        copia.updateTrackProperties (suyo);
        for (int i = 0; i < 30; ++i)
            copia.acomodarse();
        revisar (copia.conectado() && copia.cualPunto() == compartido::limpio, "la copia sigue creyendo que es el del Master");
        for (int i = 0; i < 30; ++i)
            deMas.acomodarse();
        revisar (! deMas.conectado(), "el que sobra toma el lugar de un canal");
    }
    revisar (! ocho.captura.hayMaster() && ocho.captura.deUnaEnUna(), "sigue contando el del Master");

    // El nombre del canal llega tarde: escoge otra vez, menos si el ya escogio a mano.
    for (const juce::String canal : { "Master", "BATERIA", "Voz" })
        for (const bool aMano : { false, true })
        {
            const auto que = "nombre tarde, " + canal + (aMano ? ", a mano: " : ": ");
            PuenteProcessor nuevo;
            for (int i = 0; i < 10; ++i)
                nuevo.acomodarse();
            revisar (nuevo.conectado() && nuevo.cualPunto() == compartido::limpio, que + "sin nombre no toma lugar");
            if (aMano)
                nuevo.ponerPunto (compartido::limpio);
            suyo.name = canal;
            nuevo.updateTrackProperties (suyo);
            nuevo.acomodarse();
            nuevo.acomodarse();
            revisar (nuevo.conectado() && nuevo.cualPunto() == (aMano || canal == "Voz" ? (int) compartido::limpio
                                                                : canal == "Master"     ? (int) compartido::enElMaster : (int) compartido::conEfectos),
                     que + "quedo en " + juce::String (nuevo.cualPunto()));
        }
    suyo.name = juce::String ("BATERIA");

    // Antes y despues de los efectos del mismo bus sigue siendo uno; en otro canal ya no.
    PuenteProcessor despues, otro;
    despues.updateTrackProperties (suyo);
    despues.acomodarse();
    revisar (ocho.captura.deUnaEnUna() && ocho.captura.hayPuentes (1), "antes y despues del mismo bus");
    suyo.name = juce::String ("Kick");
    otro.updateTrackProperties (suyo);
    otro.acomodarse();
    revisar (! ocho.captura.deUnaEnUna(), "con varios canales se graban juntas");
    ocho.setPlayHead (nullptr);
    puente.setPlayHead (nullptr);
}

// Lo que le pasa en FL: cada golpe llega de 0 a 8 ms tarde, distinto en cada vuelta, y el bus trae un
// compresor que a una pista sola la trata distinto que a todas. Aun asi, las sueltas suman Todo junto y cada
// una queda como suena adentro de el. Con todo al azar: Humano al tope y golpes que a veces no suenan.
void probarQueSumen (const juce::File& carpeta)
{
    static constexpr int numPistas = motor::numPistas, vuelta = 2 * Mezclador::compas, largo = 30000;
    const auto destino = carpeta.getChildFile ("audio-suman");
    destino.deleteRecursively();

    OchoProcessor ocho;
    ocho.captura.carpeta = destino;
    Cabezal cabezal;
    ocho.setPlayHead (&cabezal);
    ocho.setRateAndBufferSizeDetails (hz, 2048);
    PuenteProcessor enMaster;
    enMaster.setPlayHead (&cabezal);
    enMaster.setRateAndBufferSizeDetails (hz, 2048);
    juce::AudioProcessor::TrackProperties suyo;
    suyo.name = juce::String ("Master");
    enMaster.updateTrackProperties (suyo);
    enMaster.acomodarse();
    poner (ocho, "humano", 100.0f);

    const char* pasos[] = { "x.....x.x.......x.....x.x.......", "....x.......x.......x.......x...", "....x...............x...........", "x.x.x.x.x.x.x.x.x.x.x.x.x.x.x.x.",
                            "..............x...............x.", "...........................x.x.x", "x...............................", "x.x.x.x.x.x.x.x.x.x.x.x.x.x.x.x." };
    ocho.patrones[0].numPasos = 32;
    for (int i = 0; i < numPistas; ++i)
        for (int s = 0; s < 32; ++s)
            ocho.patrones[0].escribir (i, s, { pasos[i][s] == 'x', 100, i == 6 ? 20 : i == 3 ? 60 : 100, motor::Redoble::ninguno });
    poner (ocho, OchoProcessor::id ("mute", 7).toRawUTF8(), 1.0f);

    // Un tono que se apaga, con algo de ruido. El kick y el tom casi en la misma nota.
    constexpr float tonos[] = { 55.0f, 190.0f, 1200.0f, 8000.0f, 6500.0f, 70.0f, 4000.0f, 2800.0f }, apagan[] = { 0.15f, 0.08f, 0.05f, 0.02f, 0.1f, 0.12f, 0.2f, 0.1f };
    std::array<std::vector<float>, (size_t) numPistas> formas;
    juce::Random azar { 21 };
    for (size_t i = 0; i < formas.size(); ++i)
        for (int s = 0; s < largo; ++s)
        {
            const float t = (float) s / (float) hz;
            formas[i].push_back (0.4f * std::exp (-t / apagan[i]) * (1.0f - (float) s / (float) largo)
                                 * (std::sin (juce::MathConstants<float>::twoPi * tonos[i] * t) + (i == 0 || i == 5 ? 0.1f : 0.8f) * (2.0f * azar.nextFloat() - 1.0f)));
        }

    // Lo que puso cada una en las dos ultimas vueltas con todas juntas, ya con el compresor.
    std::array<std::array<juce::AudioBuffer<float>, (size_t) numPistas>, 2> verdad;
    for (auto& v : verdad)
        for (auto& pista : v)
            pista.setSize (2, vuelta);

    struct Voz { int edad = largo, falta = -1; float fuerza = 0.0f, sigue = 0.0f; };
    std::array<Voz, (size_t) numPistas> voces;
    juce::int64 reloj = 0;
    float nivel = 0.0f;

    const auto correr = [&] (juce::int64 muestras, const std::function<bool()>& hasta, bool esperar)
    {
        for (const auto fin = reloj + muestras; reloj < fin && ! hasta();)
        {
            const int n = (int) juce::jmin ((juce::int64) (1 + azar.nextInt (2048)), vuelta - reloj % vuelta);
            cabezal.ppq = (double) (reloj % vuelta) / porNegra;
            const bool todas = ocho.captura.solo() == -1;
            juce::AudioBuffer<float> b (2, n);
            juce::MidiBuffer midi, nada;
            ocho.processBlock (b, midi);
            b.clear();
            auto sig = midi.begin();

            for (int s = 0; s < n; ++s)
            {
                for (; sig != midi.end() && (*sig).samplePosition <= s; ++sig)
                    if (const auto m = (*sig).getMessage(); m.isNoteOn() && m.getChannel() <= numPistas)
                    {
                        auto& voz = voces[(size_t) m.getChannel() - 1];
                        voz.falta = azar.nextInt (390);
                        voz.sigue = m.getFloatVelocity();
                    }

                std::array<float, (size_t) numPistas> van {};
                float suma = 0.0f;

                for (size_t i = 0; i < voces.size(); ++i)
                {
                    auto& voz = voces[i];

                    if (voz.falta >= 0 && voz.falta-- == 0)
                    {
                        voz.edad = 0;
                        voz.fuerza = voz.sigue;
                    }

                    if (voz.edad < largo)
                        suma += van[i] = voz.fuerza * formas[i][(size_t) voz.edad++];
                }

                const float entra = std::abs (suma);
                nivel += (entra > nivel ? 0.01f : 0.0003f) * (entra - nivel);
                const float baja = nivel > 0.05f ? std::pow (0.05f / nivel, 0.75f) : 1.0f;

                for (size_t i = 0; i < voces.size(); ++i)
                    for (int c = 0; c < 2; ++c)
                    {
                        const float sale = baja * van[i] * ((int) i % 2 == c ? 1.0f : 0.6f);
                        b.addSample (c, s, sale);

                        if (todas)
                            verdad[(size_t) (reloj / vuelta % 2)][i].setSample (c, (int) (reloj % vuelta) + s, sale);
                    }
            }

            enMaster.processBlock (b, nada);

            if (esperar)
                atender (ocho);
            else
                ocho.atenderCaptura();

            reloj += n;
        }
    };
    const auto acabo = [&] { return ! ocho.captura.enCurso(); };

    // Que tan distinto es de lo que debe ser, en dB. Menos es mejor.
    const auto lejos = [] (const juce::AudioBuffer<float>& a, const juce::AudioBuffer<float>& b)
    {
        double falta = 0.0, todo = 1.0e-20;

        for (int c = 0; c < 2; ++c)
            for (int s = 0; s < b.getNumSamples(); ++s)
            {
                const double d = s < a.getNumSamples() ? a.getSample (c, s) - b.getSample (c, s) : 1.0;
                falta += d * d;
                todo += (double) b.getSample (c, s) * b.getSample (c, s);
            }

        return 10.0 * std::log10 (falta / todo + 1.0e-20);
    };
    const auto sumar = [&] (const std::vector<const juce::AudioBuffer<float>*>& cuales)
    {
        juce::AudioBuffer<float> suma (2, vuelta);
        suma.clear();
        for (const auto* b : cuales)
            for (int c = 0; c < 2; ++c)
                suma.addFrom (c, 0, *b, c, 0, juce::jmin (vuelta, b->getNumSamples()));
        return suma;
    };

    juce::AudioBuffer<float> anterior;

    for (int toma = 0; toma < 3; ++toma)
    {
        const auto que = "toma " + juce::String (toma) + ": ";
        revisar (ocho.capturar().isEmpty(), que + "no empieza");
        correr ((juce::int64) 100 * vuelta, acabo, true);
        revisar (ocho.captura.comoVa() == Captura::lista, que + "no acabo: " + ocho.captura.porQueFallo());

        const auto junto = leerWav (ocho.captura.archivoDeTodoJunto (1)[0]);
        std::vector<const juce::AudioBuffer<float>*> sueltas, estas, otras;
        for (int i = 0; i < numPistas; ++i)
        {
            revisar (ocho.captura.pista (i, 1).suena() == (i < 7), que + "pista de mas o de menos: " + juce::String (i));
            sueltas.push_back (&ocho.captura.pista (i, 1).sonido);
            estas.push_back (&verdad[0][(size_t) i]);
            otras.push_back (&verdad[1][(size_t) i]);
        }
        revisar (lejos (sumar (sueltas), junto) < -100.0, que + "las sueltas no suman Todo junto: " + juce::String (lejos (sumar (sueltas), junto), 1) + " dB");

        const auto& suya = verdad[lejos (sumar (estas), junto) < lejos (sumar (otras), junto) ? 0u : 1u];
        revisar (juce::jmin (lejos (sumar (estas), junto), lejos (sumar (otras), junto)) < -100.0, que + "Todo junto no es lo que sono");
        juce::String como;
        for (int i = 0; i < 7; ++i)
        {
            const auto cuanto = lejos (ocho.captura.pista (i, 1).sonido, suya[(size_t) i]);
            como << " " << juce::String (cuanto, 1);
            revisar (cuanto < -10.0, que + ocho.nombreDePista (i) + " no suena como adentro de Todo junto: " + juce::String (cuanto, 1) + " dB");
        }
        std::cout << "  " << que << "cada una contra la suya, dB:" << como << std::endl;

        revisar (toma == 0 || lejos (junto, anterior) > -10.0, que + "con Humano sale igual que la de antes");
        anterior.makeCopyOf (junto);
    }

    // Mientras las iguala ya suenan todas, y se puede cancelar sin perder lo que habia.
    ocho.capturar();
    correr ((juce::int64) 100 * vuelta, [&] { return ocho.captura.comoVa() == Captura::igualando || acabo(); }, false);
    revisar (ocho.captura.comoVa() == Captura::igualando && ocho.captura.solo() == -1, "no iguala aparte");
    fotoDeAudio (ocho, carpeta.getChildFile ("audio-igualando.png"));
    ocho.captura.cancelar();
    revisar (ocho.captura.comoVa() == Captura::nada && lejos (leerWav (ocho.captura.archivoDeTodoJunto (1)[0]), anterior) < -100.0, "cancelar al ultimo pierde lo que habia");
    ocho.setPlayHead (nullptr);
    enMaster.setPlayHead (nullptr);
}

// Con un segundo argumento, de 1 a 9, corre solo esa parte: asi se corren todas a la vez. La 7 es el
// arrastre de verdad y solo corre en un escritorio escondido.
int main (int argc, char* argv[])
{
    const juce::ScopedJuceInitialiser_GUI juce_;
    const auto carpeta = juce::File::getCurrentWorkingDirectory().getChildFile (argc > 1 ? juce::String::fromUTF8 (argv[1]) : juce::String ("."));
    carpeta.createDirectory();
    const int parte = argc > 2 ? juce::String (argv[2]).getIntValue() : 0;

    if (parte == 7)
    {
        std::cout << "Arrastre de verdad" << std::endl;
        probarHiloDelArrastre();
    }

    if (parte == 0 || parte == 1)
    {
        probarSecuenciador (carpeta);

        std::cout << "Candado por pista" << std::endl;
        probarCandado (carpeta.getChildFile ("candado.png"));
    }

    if (parte == 0 || parte == 2)
    {
        std::cout << "Pads y grabar en la cuadricula" << std::endl;
        probarPads (carpeta.getChildFile ("pads.png"));
    }

    if (parte == 0 || parte == 3)
    {
        std::cout << "Sonidos de Omnisphere e instrumentos" << std::endl;
        fotoDeDibujos (carpeta.getChildFile ("dibujos.png"));
        probarSonidos (carpeta);

        std::cout << "STEAM en otro disco" << std::endl;
        probarCarpeta (carpeta);

        std::cout << "Clics en la cuadricula" << std::endl;
        probarClics (carpeta.getChildFile ("panel.png"));

        std::cout << "Capas" << std::endl;
        probarCapas (carpeta);

        std::cout << "Cancion: la pantalla sigue la rola" << std::endl;
        probarSeguir();

        std::cout << "Biblioteca" << std::endl;
        probarBiblioteca (carpeta);
        probarDeshacerAjustes (carpeta);

        // Una nota por tiempo, canales 1 a 8: lo que espera OchoHost.
        OchoProcessor ocho;
        for (int i = 0; i < 8; ++i)
        {
            ocho.patrones[0].escribir (i, i * 4, { true, 100, 100, motor::Redoble::ninguno });
            poner (ocho, OchoProcessor::id ("dinamica", i).toRawUTF8(), 0.0f);
        }
        juce::MemoryBlock estado;
        ocho.getStateInformation (estado);
        revisar (carpeta.getChildFile ("estado.bin").replaceWithData (estado.getData(), estado.getSize()), "no se guardo estado.bin");
    }

    if (parte == 0 || parte == 4)
    {
        std::cout << "Que tan complicado sale Nuevo ritmo" << std::endl;
        probarComplicado (carpeta);
    }

    if (parte == 0 || parte == 6)
    {
        std::cout << "Audio al playlist" << std::endl;
        probarDondeCae();
        probarArrastre (carpeta);
        probarAudio (carpeta);
        std::cout << "Audio con uno solo en el bus" << std::endl;
        probarBus (carpeta, 0);
    }

    if (parte == 0 || parte == 8)
    {
        std::cout << "Audio con uno solo en el bus y el Mixer atrasado" << std::endl;
        const auto suya = carpeta.getChildFile ("atrasado");
        suya.createDirectory();
        probarBus (suya, 18400);
    }

    if (parte == 0 || parte == 9)
    {
        std::cout << "Las pistas sueltas suman Todo junto" << std::endl;
        probarQueSumen (carpeta);
    }

    if (parte == 0 || parte == 4 || parte == 5)
        std::cout << "Nuevo ritmo cambia todas las pistas sin candado" << std::endl;

    for (const int nivel : { 0, 25, 50, 75, 100 })
        if (parte == 0 || parte == (nivel < 50 ? 4 : 5))
            probarQueCambienTodas ((float) nivel);

    std::cout << (fallas == 0 ? "TODO BIEN" : "HAY FALLAS") << std::endl;
    return fallas == 0 ? 0 : 1;
}
