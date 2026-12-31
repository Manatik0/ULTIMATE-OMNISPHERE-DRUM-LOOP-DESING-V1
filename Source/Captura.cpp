#include "Captura.h"
#include "Reparto.h"

#include <algorithm>
#include <cmath>
#include <cwchar>

namespace
{
constexpr double segundosQueCaben = 30.0;       // 4 compases a 32 bpm
constexpr double margen = 0.25;                 // negras
constexpr juce::uint32 esperaALosDemas = 1000;  // ms
constexpr double segundosDeCola = 3.0;          // para que se apague la pista anterior
constexpr float silencio = 0.01f;               // -40 dB
constexpr const char* seCorto = "FL brincó o cambió de tempo mientras capturaba. Pica Capturar otra vez.";

// FL pone los samplers del Channel Rack al 78 % de volumen y los clips del playlist al 100 %. Medido
// en FL Studio 2026: tocan el mismo archivo, muestra por muestra, 8.19 dB más bajo.
constexpr float loQueQuitaElRack = 0.38962335f;

// Con decimales: lo que pasa de 0 dB no se recorta.
bool escribir (const juce::AudioBuffer<float>& sonido, double hz, const juce::File& archivo)
{
    archivo.getParentDirectory().createDirectory();
    std::unique_ptr<juce::OutputStream> salida = archivo.createOutputStream();

    if (salida == nullptr)
        return false;

    const auto escritor = juce::WavAudioFormat().createWriterFor (salida, juce::AudioFormatWriterOptions()
                                                                              .withSampleRate (hz)
                                                                              .withNumChannels (2)
                                                                              .withBitsPerSample (32)
                                                                              .withSampleFormat (juce::AudioFormatWriterOptions::SampleFormat::floatingPoint));
    return escritor != nullptr && escritor->writeFromAudioSampleBuffer (sonido, 0, sonido.getNumSamples());
}
}

using compartido::elMaster;
using compartido::numCanales;
using compartido::numLugares;

bool Captura::deUnaEnUna() const
{
    if (hayMaster())
        return true;

    int canales = 0;

    for (int i = 0; i < numCanales; ++i)
        canales += hayPuente (i, compartido::limpio) || hayPuente (i, compartido::conEfectos) ? 1 : 0;

    return canales == 1;
}

void Captura::pedir (std::vector<Turno> cuales, int patron, int numPasos, int cualVuelta)
{
    cancelar();

    if (! memoria.sirve())
    {
        fallar ("Windows no prestó la memoria para capturar. Cierra FL y vuelve a abrirlo.");
        return;
    }

    std::uint32_t quienes = 0;

    for (int i = 0; i < numLugares; ++i)
    {
        auto& l = memoria.todo->lugares[i];

        if (l.dueno.load() == 0)
            continue;

        const int cabe = juce::jmin (compartido::muestrasMaximas, (int) (segundosQueCaben * juce::jmax (44100.0, l.hz.load())));

        if (! memoria.apartar (i, cabe))
        {
            fallar ("No hay memoria libre para capturar. Cierra otros programas y vuelve a intentar.");
            return;
        }

        l.cabe = cabe;
        quienes |= 1u << i;
    }

    if (quienes == 0)
    {
        fallar ("Falta Omni Drum Audio: pon uno en el Master del Mixer, en la primera ranura.");
        return;
    }

    std::uint32_t nadie = 0;

    if (! memoria.todo->capturador.compare_exchange_strong (nadie, yo))
    {
        fallar ("Otro Ultimate Omni Drum Design de esta rola está capturando. Espera a que acabe.");
        return;
    }

    turnos = std::move (cuales);
    turno = 0;
    intentos = 0;
    muestrasPorVuelta = 0;
    porTurno = {};
    mezclaPorTurno = {};
    patronDeTurnos = patron;
    pasosDeTurnos = numPasos;
    vueltaDeTurnos = cualVuelta;
    cambioElPatron = false;
    segundosPorTurno = 0.0;
    pistaSola = turnos.empty() ? -1 : turnos.front().pista;
    porTurnos = ! turnos.empty();
    participan = quienes;
    ordenVista = ++memoria.todo->orden;
    estado = esperando;
    activa = true;
}

void Captura::cancelar()
{
    if (activa.exchange (false))
    {
        ++memoria.todo->orden;      // los del Mixer dejan la que llevaban
        memoria.todo->capturador = 0;
    }

    porTurnos = false;
    pistaSola = -1;

    if (igualador.joinable())
        igualador.join();           // si es largo, un segundo o dos

    if (enCurso())
        estado = nada;
}

void Captura::fallar (const char* porQue)
{
    cancelar();
    motivo = juce::String::fromUTF8 (porQue);
    estado = fallo;
}

bool Captura::terminaron (std::uint32_t orden) const
{
    const auto quienes = participan.load();

    for (int i = 0; i < numLugares; ++i)
        if ((quienes >> i & 1u) != 0 && memoria.todo->lugares[i].terminada.load (std::memory_order_acquire) != orden)
            return false;

    return true;
}

// Los del Mixer solo ven los compases de FL, no en cuál va nuestro patrón: por eso se arma en el
// compás de antes de que el patrón vuelva a empezar, lejos de las orillas.
void Captura::avanzar (double posicion, double fin, int patron, int numPasos, double negrasPorSegundo)
{
    if (! activa)
        return;

    const auto orden = memoria.todo->orden.load();
    const bool deUna = porTurnos;

    // Los turnos se hicieron para ese patrón: con otro saldrían revueltos.
    if (deUna && (patron != patronDeTurnos || numPasos != pasosDeTurnos))
    {
        cambioElPatron = true;
        return;
    }

    if (orden != ordenDeEspera)
    {
        ordenDeEspera = orden;
        esperaDesde = posicion;
    }

    if (memoria.todo->armada.load() == orden)
    {
        // Cambió de patrón a media captura: empieza otra vez.
        if ((patron != patronArmado || numPasos != pasosArmados) && ! terminaron (orden))
            ++memoria.todo->orden;

        return;
    }

    const double largo = numPasos * 0.25;
    const double otraVuelta = (std::floor (posicion / largo) + 1.0) * largo;

    // Le toca a otra pista: que antes se apague la cola de la que sonaba.
    if (deUna)
    {
        const double cola = segundosDeCola * negrasPorSegundo;
        segundosPorTurno = (std::ceil (cola / largo) + 1.0) * largo / negrasPorSegundo;

        if (otraVuelta - esperaDesde < cola)
            return;
    }

    if (otraVuelta - posicion < compartido::negrasPorCompas - margen && otraVuelta - fin > margen)
    {
        patronArmado = patron;
        pasosArmados = numPasos;
        memoria.todo->compases = juce::jmax (1, numPasos / 16);
        memoria.todo->faltan = (int) std::lround ((otraVuelta - posicion) * 1000.0);
        memoria.todo->armada.store (orden, std::memory_order_release);
    }
}

void Captura::parar()
{
    if (! activa)
        return;

    ordenDeEspera = 0;
    const auto orden = memoria.todo->orden.load();

    if (memoria.todo->armada.load() == orden && ! terminaron (orden))
        ++memoria.todo->orden;      // con el siguiente Play empieza otra vez
}

bool Captura::atender (juce::uint32 ahora)
{
    if (! enCurso())
        return false;

    if (estado == igualando)
    {
        if (! yaIgualo)
            return false;

        igualador.join();
        pistas = std::move (porTurno);
        mezcla = std::move (mezclaPorTurno);
        porTurno = {};
        mezclaPorTurno = {};
        quedoLista();
        return true;
    }

    if (cambioElPatron)
    {
        fallar ("Cambiaste de patrón mientras capturaba. Pica Capturar otra vez.");
        return true;
    }

    const auto orden = memoria.todo->orden.load();

    if (orden != ordenVista || memoria.todo->armada.load (std::memory_order_acquire) != orden)
    {
        const bool cambio = estado != esperando;
        ordenVista = orden;
        estado = esperando;
        return cambio;
    }

    const bool empieza = estado == esperando;

    if (empieza)
    {
        estado = capturando;
        desde = ahora;
    }

    if (terminaron (orden))
    {
        recoger (orden);
        return true;
    }

    // Uno apagado en el Mixer no contesta: no se le espera para siempre.
    double dura = 0.0;
    int acabados = 0;

    for (int i = 0; i < numLugares; ++i)
    {
        const auto& l = memoria.todo->lugares[i];

        if ((participan.load() >> i & 1u) == 0)
            continue;

        acabados += l.terminada.load (std::memory_order_acquire) == orden ? 1 : 0;

        if (l.bpm.load() > 0.0)
            dura = juce::jmax (dura, (memoria.todo->compases + 1) * compartido::negrasPorCompas * 60000.0 / l.bpm.load());
    }

    if (ahora - desde > (juce::uint32) juce::jmax (dura, acabados > 0 ? 0.0 : 30000.0) + esperaALosDemas)
    {
        if (acabados > 0)
            recoger (orden);
        else
            fallar ("Los Omni Drum Audio no contestan. Revisa que estén prendidos en el Mixer.");

        return true;
    }

    return empieza;
}

void Captura::recoger (std::uint32_t orden)
{
    Lugares nuevas;
    bool cortada = false, larga = false;

    for (int i = 0; i < numLugares; ++i)
    {
        const auto& l = memoria.todo->lugares[i];

        if ((participan.load() >> i & 1u) == 0 || l.terminada.load (std::memory_order_acquire) != orden)
            continue;

        auto& p = nuevas[(size_t) i];
        const int muestras = l.muestras;
        cortada = cortada || l.cortes.load() > 0;
        larga = larga || muestras >= l.cabe.load();
        hz = l.hz;
        p.nombre = nombreDelCanal (i % numCanales);
        p.sonido.setSize (2, muestras);

        for (int c = 0; c < 2; ++c)
            p.sonido.copyFrom (c, 0, memoria.canal (i, c), muestras);

        p.pico = p.sonido.getMagnitude (0, muestras);
    }

    if (larga)
    {
        fallar ("El patrón dura demasiado con este tempo: ponlo de menos compases.");
        return;
    }

    if (porTurnos)
    {
        recogerTurno (nuevas, cortada);
        return;
    }

    if (cortada)
    {
        fallar (seCorto);
        return;
    }

    std::move (nuevas.begin(), nuevas.begin() + elMaster, pistas.begin());
    mezcla = {};
    quedoLista();
}

void Captura::otraVez()
{
    ordenVista = ++memoria.todo->orden;
    estado = esperando;
}

void Captura::recogerTurno (Lugares& nuevas, bool cortada)
{
    // Son muchas vueltas: por un brinco se repite esta y no se pierden las demás.
    if (cortada)
    {
        if (++intentos > 3)
            fallar (seCorto);
        else
            otraVez();

        return;
    }

    const auto& t = turnos[turno];
    const auto quienes = participan.load();
    const bool conMaster = (quienes >> elMaster & 1u) != 0;
    int limpios = 0;

    for (int i = 0; i < numCanales; ++i)
        limpios += (int) (quienes >> i & 1u);

    std::uint32_t contestaron = 0;

    for (int i = 0; i < numLugares; ++i)
    {
        auto& p = nuevas[(size_t) i];

        if (! p.hay())
            continue;

        contestaron |= 1u << i;

        if (muestrasPorVuelta == 0)
            muestrasPorVuelta = p.sonido.getNumSamples();

        if (p.sonido.getNumSamples() != muestrasPorVuelta)
        {
            fallar (seCorto);       // cambió el tempo entre una y otra
            return;
        }

        // Con la batería callada, lo que suene en el Master se metería en todos los audios. Solo la
        // segunda mitad de la vuelta: en la primera puede quedar cola.
        if (t.pista == ninguna)
        {
            const int mitad = muestrasPorVuelta / 2;

            if (i == elMaster && p.sonido.getMagnitude (mitad, muestrasPorVuelta - mitad) > silencio)
            {
                otroSuena = true;
                fallar ("Suena algo más que tu batería: otro canal o el metrónomo. Cállalo y captura otra vez.");
                return;
            }

            continue;
        }

        const int punto = i == elMaster ? (int) compartido::conEfectos : i / numCanales;

        if (conMaster && punto == compartido::conEfectos && i != elMaster)
            continue;               // esos no traen los efectos de los buses

        // Con uno en cada canal, los limpios salen todos en la última vuelta.
        if (limpios > 1 && punto == compartido::limpio)
        {
            if (turno + 1 == turnos.size())
                porTurno[(size_t) i] = std::move (p);

            continue;
        }

        p.nombre = t.nombre;
        (t.pista < 0 ? mezclaPorTurno[(size_t) punto] : porTurno[(size_t) (punto * numCanales + t.pista)]) = std::move (p);
    }

    participan = contestaron;       // a uno apagado no se le espera en cada turno
    intentos = 0;

    if (++turno < turnos.size())
    {
        pistaSola = turnos[turno].pista;
        otraVez();
        return;
    }

    cancelar();                     // vuelven a sonar todas
    estado = igualando;
    yaIgualo = false;
    igualador = std::thread ([this]
    {
        igualar();
        yaIgualo = true;
    });
}

// Para que las que se grabaron una por una sumen lo mismo que todas juntas. En su propio hilo: con
// patrones largos tarda, y FL se trabaría.
void Captura::igualar()
{
    for (int punto = 0; punto < compartido::numPuntos; ++punto)
    {
        const auto& juntas = mezclaPorTurno[(size_t) punto];

        if (! juntas.hay())
            continue;

        std::vector<Pista*> suyas;
        std::vector<reparto::Suelta> sueltas;

        for (const auto& t : turnos)
            if (t.pista >= 0 && t.pista != ninguna)
                if (auto& p = porTurno[(size_t) (punto * numCanales + t.pista)]; p.suena())
                {
                    suyas.push_back (&p);
                    sueltas.push_back ({ &p.sonido, t.golpes });
                }

        reparto::repartir (juntas.sonido, sueltas, hz);

        for (auto* p : suyas)
            p->pico = p->sonido.getMagnitude (0, p->sonido.getNumSamples());
    }
}

void Captura::quedoLista()
{
    juntos = {};
    otroSuena = false;
    carpetaDeEsta = carpeta.getNonexistentChildFile (juce::Time::getCurrentTime().formatted ("%Y-%m-%d %H.%M.%S"), {}, true);
    cancelar();
    estado = lista;
}

juce::String Captura::avance() const
{
    if (! porTurnos || turno >= turnos.size())
        return {};

    const auto faltan = juce::roundToInt ((double) (turnos.size() - turno) * segundosPorTurno.load());
    return turnos[turno].nombre + ", " + juce::String (turno + 1) + " de " + juce::String (turnos.size())
         + (faltan > 0 ? ". Faltan unos " + juce::String (faltan) + " segundos" : juce::String());
}

//==============================================================================
bool Captura::hayPuente (int canal, int punto) const
{
    return ocupado (punto * numCanales + canal);
}

bool Captura::hayPuentes (int punto) const
{
    for (int i = 0; i < numCanales; ++i)
        if (hayPuente (i, punto))
            return true;

    return punto == compartido::conEfectos && hayMaster();
}

juce::String Captura::nombreDelCanal (int canal) const
{
    for (int punto = 0; punto < compartido::numPuntos; ++punto)
        if (hayPuente (canal, punto))
            if (const auto nombre = juce::String::fromUTF8 (memoria.todo->lugares[punto * numCanales + canal].nombre); nombre.isNotEmpty())
                return nombre;

    return "Canal " + juce::String (canal + 1);
}

bool Captura::sePuedeArrastrar (int punto) const
{
    for (int i = 0; i < numCanales; ++i)
        if (pista (i, punto).suena())
            return true;

    return false;
}

// FL les llama así por dentro. Lo que está bajo el mouse casi siempre es una parte de ellas.
Captura::Cayo Captura::dondeCayo (void* ventana)
{
    for (auto esta = (HWND) ventana; esta != nullptr; esta = GetAncestor (esta, GA_PARENT))
    {
        wchar_t clase[32] {};
        GetClassNameW (esta, clase, 32);

        if (std::wcscmp (clase, L"TEventEditForm") == 0)
            return enElPlaylist;

        if (std::wcscmp (clase, L"TStepSeqForm") == 0 || std::wcscmp (clase, L"TFXForm") == 0)
            return enElRack;
    }

    return afuera;
}

juce::StringArray Captura::paraElRack (const juce::StringArray& archivos)
{
    juce::StringArray fuertes;

    for (const auto& ruta : archivos)
    {
        const juce::File original (ruta);
        const auto copia = original.getSiblingFile ("Para el Channel Rack").getChildFile (original.getFileName());

        if (! copia.existsAsFile())
        {
            auto entrada = original.createInputStream();
            const std::unique_ptr<juce::AudioFormatReader> lector (entrada == nullptr ? nullptr : juce::WavAudioFormat().createReaderFor (entrada.release(), true));

            if (lector == nullptr)
                return archivos;

            juce::AudioBuffer<float> sonido (2, (int) lector->lengthInSamples);
            lector->read (&sonido, 0, sonido.getNumSamples(), 0, true, true);
            sonido.applyGain (1.0f / loQueQuitaElRack);

            if (! escribir (sonido, lector->sampleRate, copia))
            {
                copia.deleteFile();
                return archivos;
            }
        }

        fuertes.add (copia.getFullPathName());
    }

    return fuertes;
}

juce::StringArray Captura::archivoDe (int canal, int punto)
{
    auto& p = pistas[(size_t) (punto * numCanales + canal)];

    if (! p.suena())
        return {};

    if (! p.archivo.existsAsFile())
    {
        const auto nombre = juce::File::createLegalFileName (p.nombre + (punto == compartido::limpio ? " limpio" : " con efectos"));
        const auto archivo = carpetaDeEsta.getNonexistentChildFile (nombre, ".wav", true);

        if (! escribir (p.sonido, hz, archivo))
        {
            archivo.deleteFile();
            return {};
        }

        p.archivo = archivo;
    }

    return p.archivo.getFullPathName();
}

juce::StringArray Captura::archivosDeTodas (int punto)
{
    juce::StringArray todas;

    for (int i = 0; i < numCanales; ++i)
        todas.addArray (archivoDe (i, punto));

    return todas;
}

juce::StringArray Captura::archivoDeTodoJunto (int punto)
{
    auto& archivo = juntos[(size_t) punto];

    if (! sePuedeArrastrar (punto))
        return {};

    if (! archivo.existsAsFile())
    {
        juce::AudioBuffer<float> suma;

        // Lo que sonó en el bus. Sumar las pistas no da igual si trae un compresor.
        const auto& aparte = mezcla[(size_t) punto];

        if (aparte.hay())
            suma.makeCopyOf (aparte.sonido);

        for (int i = 0; i < numCanales && ! aparte.hay(); ++i)
        {
            const auto& p = pista (i, punto);

            if (! p.suena())
                continue;

            if (suma.getNumSamples() == 0)
            {
                suma.makeCopyOf (p.sonido);
                continue;
            }

            for (int c = 0; c < 2; ++c)
                suma.addFrom (c, 0, p.sonido, c, 0, juce::jmin (suma.getNumSamples(), p.sonido.getNumSamples()));
        }

        const auto nuevo = carpetaDeEsta.getChildFile (punto == compartido::limpio ? "Todo junto limpio.wav" : "Todo junto con efectos.wav");

        if (! escribir (suma, hz, nuevo))
        {
            nuevo.deleteFile();
            return {};
        }

        archivo = nuevo;
    }

    return archivo.getFullPathName();
}
