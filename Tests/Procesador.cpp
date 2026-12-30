// Prueba el plugin por dentro, saca fotos de la ventana y deja un estado
// guardado para que OchoHost se lo cargue al VST3 compilado.
#include "../Source/PluginProcessor.h"

#include <algorithm>
#include <cmath>
#include <iostream>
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
struct Entrada { juce::int64 muestra; int nota; bool prende; };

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
                midi.addEvent (e.prende ? juce::MidiMessage::noteOn (1, e.nota, 1.0f) : juce::MidiMessage::noteOff (1, e.nota),
                               (int) (e.muestra - hechas));

        ocho.processBlock (audio, midi);

        for (const auto meta : midi)
        {
            const auto m = meta.getMessage();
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

    int sonando[17] = {};
    for (const auto& e : salen)
    {
        sonando[e.canal] += e.prende ? 1 : -1;
        revisar (sonando[e.canal] == 0 || sonando[e.canal] == 1, "prendida y apagada no van en par");
    }
    for (const int s : sonando)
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

void foto (OchoProcessor& ocho, const juce::File& archivo)
{
    const std::unique_ptr<juce::AudioProcessorEditor> ventana (ocho.createEditor());
    const auto imagen = ventana->createComponentSnapshot (ventana->getLocalBounds(), true, 1.5f);
    archivo.deleteFile();
    juce::FileOutputStream salida (archivo);
    revisar (salida.openedOk() && juce::PNGImageFormat().writeImageToStream (imagen, salida), "no se guardó la foto");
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

// En Cancion la cuadricula sigue al patron que suena, sin mover el parametro.
void probarSeguir()
{
    OchoProcessor ocho;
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
    revuelto.cambiarTipo (0, motor::Tipo::snare);
    revuelto.cambiarTipo (1, motor::Tipo::kick);
    revuelto.cambiarTipo (3, motor::Tipo::otro);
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

int main (int argc, char* argv[])
{
    const juce::ScopedJuceInitialiser_GUI juce_;
    const auto carpeta = juce::File::getCurrentWorkingDirectory().getChildFile (argc > 1 ? juce::String::fromUTF8 (argv[1]) : juce::String ("."));
    carpeta.createDirectory();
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
                    revisar (! prendido (base, 1, s) || prendido (v, 1, s), "perdio una tarola: " + generos[g]);
                    revisar (! prendido (base, 2, s) || prendido (v, 2, s), "perdio un clap: " + generos[g]);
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

    std::cout << "Candado por pista" << std::endl;
    probarCandado (carpeta.getChildFile ("candado.png"));

    std::cout << "Clics en la cuadricula" << std::endl;
    probarClics (carpeta.getChildFile ("panel.png"));

    std::cout << "Cancion: la pantalla sigue la rola" << std::endl;
    probarSeguir();

    std::cout << "Biblioteca" << std::endl;
    probarBiblioteca (carpeta);
    probarDeshacerAjustes (carpeta);

    {
        // Una nota por tiempo, canales 1 a 8: lo que espera OchoHost.
        OchoProcessor ocho;
        for (int i = 0; i < 8; ++i)
        {
            ocho.patrones[0].escribir (i, i * 4, golpe);
            poner (ocho, OchoProcessor::id ("dinamica", i).toRawUTF8(), 0.0f);
        }
        juce::MemoryBlock estado;
        ocho.getStateInformation (estado);
        revisar (carpeta.getChildFile ("estado.bin").replaceWithData (estado.getData(), estado.getSize()), "no se guardo estado.bin");
    }

    std::cout << (fallas == 0 ? "TODO BIEN" : "HAY FALLAS") << std::endl;
    return fallas == 0 ? 0 : 1;
}
