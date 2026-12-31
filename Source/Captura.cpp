#include "Captura.h"

#include <cmath>

namespace
{
constexpr double segundosQueCaben = 30.0;       // 4 compases a 32 bpm
constexpr double margen = 0.25;                 // negras
constexpr juce::uint32 esperaALosDemas = 1000;  // ms
}

using compartido::numCanales;
using compartido::numLugares;

void Captura::pedir()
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
        fallar ("Falta Omni Drum Audio en los canales del Mixer.");
        return;
    }

    std::uint32_t nadie = 0;

    if (! memoria.todo->capturador.compare_exchange_strong (nadie, yo))
    {
        fallar ("Otro Ultimate Omni Drum Design de esta rola está capturando. Espera a que acabe.");
        return;
    }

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
void Captura::avanzar (double posicion, double fin, int patron, int numPasos)
{
    if (! activa)
        return;

    const auto orden = memoria.todo->orden.load();

    if (memoria.todo->armada.load() == orden)
    {
        // Cambió de patrón a media captura: empieza otra vez.
        if ((patron != patronArmado || numPasos != pasosArmados) && ! terminaron (orden))
            ++memoria.todo->orden;

        return;
    }

    const double largo = numPasos * 0.25;
    const double otraVuelta = (std::floor (posicion / largo) + 1.0) * largo;

    if (otraVuelta - posicion < compartido::negrasPorCompas - margen && otraVuelta - fin > margen)
    {
        patronArmado = patron;
        pasosArmados = numPasos;
        memoria.todo->compases = juce::jmax (1, numPasos / 16);
        memoria.todo->armada.store (orden, std::memory_order_release);
    }
}

void Captura::parar()
{
    if (! activa)
        return;

    const auto orden = memoria.todo->orden.load();

    if (memoria.todo->armada.load() == orden && ! terminaron (orden))
        ++memoria.todo->orden;      // con el siguiente Play empieza otra vez
}

bool Captura::atender (juce::uint32 ahora)
{
    if (! enCurso())
        return false;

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
    std::array<Pista, numLugares> nuevas;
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

    if (cortada || larga)
    {
        fallar (larga ? "El patrón dura demasiado con este tempo: ponlo de menos compases."
                      : "FL brincó o cambió de tempo mientras capturaba. Pica Capturar otra vez.");
        return;
    }

    pistas = std::move (nuevas);
    juntos = {};
    carpetaDeEsta = carpeta.getNonexistentChildFile (juce::Time::getCurrentTime().formatted ("%Y-%m-%d %H.%M.%S"), {}, true);
    cancelar();
    estado = lista;
}

//==============================================================================
bool Captura::hayPuente (int canal, int punto) const
{
    return memoria.sirve() && memoria.todo->lugares[punto * numCanales + canal].dueno.load() != 0;
}

bool Captura::hayPuentes (int punto) const
{
    for (int i = 0; i < numCanales; ++i)
        if (hayPuente (i, punto))
            return true;

    return false;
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

// JUCE avisa que acabó el arrastre, pero no cómo. Escape lo cancela con el botón todavía apretado.
bool Captura::cayoEnFL (const juce::Component& deDonde)
{
    if ((GetAsyncKeyState (VK_LBUTTON) & 0x8000) != 0 || (GetAsyncKeyState (VK_RBUTTON) & 0x8000) != 0)
        return false;

    POINT punto {};
    GetCursorPos (&punto);
    const auto ventana = WindowFromPoint (punto);
    DWORD proceso = 0;
    GetWindowThreadProcessId (ventana, &proceso);

    if (ventana == nullptr || proceso != GetCurrentProcessId())
        return false;

    const auto* peer = deDonde.getPeer();
    const auto nuestra = peer != nullptr ? (HWND) peer->getNativeHandle() : nullptr;
    return nuestra == nullptr || (ventana != nuestra && ! IsChild (nuestra, ventana));
}

// Con decimales: lo que pasa de 0 dB no se recorta.
bool Captura::escribir (const juce::AudioBuffer<float>& sonido, const juce::File& archivo) const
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

juce::StringArray Captura::archivoDe (int canal, int punto)
{
    auto& p = pistas[(size_t) (punto * numCanales + canal)];

    if (! p.suena())
        return {};

    if (! p.archivo.existsAsFile())
    {
        const auto nombre = juce::File::createLegalFileName (p.nombre + (punto == compartido::limpio ? " limpio" : " con efectos"));
        const auto archivo = carpetaDeEsta.getNonexistentChildFile (nombre, ".wav", true);

        if (! escribir (p.sonido, archivo))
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

        for (int i = 0; i < numCanales; ++i)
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

        if (! escribir (suma, nuevo))
        {
            nuevo.deleteFile();
            return {};
        }

        archivo = nuevo;
    }

    return archivo.getFullPathName();
}
