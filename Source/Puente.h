// Omni Drum Audio: va en los canales del Mixer. Deja pasar el sonido igual y, cuando el plugin
// de la batería lo pide, le copia una vuelta del patrón.
#pragma once

#include <juce_audio_utils/juce_audio_utils.h>

#include "Compartido.h"

#include <cmath>
#include <limits>

class PuenteProcessor final : public juce::AudioProcessor,
                              private juce::Timer
{
public:
    PuenteProcessor()
        : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                           .withOutput ("Output", juce::AudioChannelSet::stereo(), true))
    {
        if (memoria.sirve())
        {
            yo = ++memoria.todo->siguiente;
            startTimerHz (10);
        }
    }

    ~PuenteProcessor() override
    {
        stopTimer();
        soltar();
    }

    bool isBusesLayoutSupported (const BusesLayout& l) const override
    {
        return l.getMainInputChannelSet() == juce::AudioChannelSet::stereo()
            && l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
    }

    void prepareToPlay (double, int) override   { llevo = -1; }
    void releaseResources() override            {}
    using juce::AudioProcessor::processBlock;

    // El sonido no se toca: entra y sale por el mismo buffer.
    void processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&) override
    {
        const int m = mio, n = buffer.getNumSamples();

        if (m < 0 || n <= 0 || buffer.getNumChannels() < 2)
            return;

        auto& l = memoria.todo->lugares[m];
        l.hz = getSampleRate();
        l.vivo.fetch_add (1);
        const auto pedida = memoria.todo->armada.load (std::memory_order_acquire);

        if (pedida != orden || m != lugarDeLaOrden)
        {
            orden = pedida;
            lugarDeLaOrden = m;
            llevo = -1;
            faltan = memoria.todo->faltan.load() / 1000.0 - holgura;
        }

        if (pedida == 0 || pedida != memoria.todo->orden.load() || pedida == l.terminada.load() || l.cabe.load() == 0)
            return;

        const auto lugar = getPlayHead() != nullptr ? getPlayHead()->getPosition() : juce::Optional<juce::AudioPlayHead::PositionInfo>();

        if (! lugar.hasValue() || ! lugar->getIsPlaying() || ! lugar->getPpqPosition().hasValue() || lugar->getBpm().orFallback (0.0) <= 0.0)
        {
            llevo = -1;     // el plugin de la batería vuelve a pedirla
            return;
        }

        const double ppq = *lugar->getPpqPosition(), bpm = *lugar->getBpm();
        const double porNegra = 60.0 * getSampleRate() / bpm;
        int desde = 0;

        if (llevo < 0)
        {
            const double compas = std::ceil (ppq / compartido::negrasPorCompas - 1.0e-6) * compartido::negrasPorCompas;
            desde = juce::jmax (0, (int) std::lround ((compas - ppq) * porNegra));

            // FL le da al Mixer una posición atrasada, para compensar lo que tardan los efectos: el
            // compás que sigue aquí puede ser todavía el de antes de que empiece el patrón.
            const bool elDeAntes = compas - ppq < faltan;
            faltan -= n / porNegra;

            if (desde >= n || elDeAntes)
                return;

            llevo = 0;
            total = juce::jmin (l.cabe.load(), (int) std::lround (memoria.todo->compases.load() * compartido::negrasPorCompas * porNegra));
            l.bpm = bpm;
            l.cortes = 0;
        }
        else
        {
            // FL le da vueltas a su propio patrón: importa que siga en el mismo lugar del compás.
            const double dif = std::fmod (std::abs (ppq - esperado), compartido::negrasPorCompas);

            if (juce::jmin (dif, compartido::negrasPorCompas - dif) > 0.01 || std::abs (bpm - l.bpm.load()) > 1.0e-6)
                l.cortes.fetch_add (1);
        }

        esperado = ppq + n / porNegra;
        const int copiar = juce::jmin (n - desde, total - llevo);

        for (int c = 0; c < 2; ++c)
            juce::FloatVectorOperations::copy (memoria.canal (m, c) + llevo, buffer.getReadPointer (c, desde), copiar);

        llevo += copiar;

        if (llevo >= total)
        {
            l.muestras = total;
            llevo = -1;
            l.terminada.store (pedida, std::memory_order_release);
        }
    }

    void updateTrackProperties (const TrackProperties& p) override
    {
        const auto nuevo = p.name.value_or ("");
        const juce::ScopedLock candado (candadoNombre);
        nombre = nuevo;
    }

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override                             { return true; }
    const juce::String getName() const override                 { return "Omni Drum Audio"; }
    bool acceptsMidi() const override                           { return false; }
    bool producesMidi() const override                          { return false; }
    // Sin fin, para que el host no lo apague cuando la pista está callada.
    double getTailLengthSeconds() const override                { return std::numeric_limits<double>::infinity(); }
    int getNumPrograms() override                               { return 1; }
    int getCurrentProgram() override                            { return 0; }
    void setCurrentProgram (int) override                       {}
    const juce::String getProgramName (int) override            { return {}; }
    void changeProgramName (int, const juce::String&) override  {}

    void getStateInformation (juce::MemoryBlock& m) override
    {
        juce::XmlElement xml ("OmniDrumAudio");
        xml.setAttribute ("numero", numero.load());
        xml.setAttribute ("punto", punto.load());
        copyXmlToBinary (xml, m);
    }

    void setStateInformation (const void* datos, int largo) override
    {
        if (const auto xml = getXmlFromBinary (datos, largo); xml != nullptr && xml->hasTagName ("OmniDrumAudio"))
        {
            punto = juce::jlimit (0, (int) compartido::enElMaster, xml->getIntAttribute ("punto"));
            numero = juce::jlimit (-1, compartido::numCanales - 1, xml->getIntAttribute ("numero", -1));
            intentos = 0;
            aCiegas = false;
        }
    }

    // --- Para la ventana ---
    void ponerPunto (int cual)      { punto = cual; intentos = 0; aCiegas = false; avisar(); }
    int cualPunto() const           { return punto; }
    bool conectado() const          { return mio >= 0; }
    bool sobra() const              { return punto == compartido::enElMaster && memoria.sirve() && ocupado (compartido::elMaster); }
    juce::String canal() const
    {
        const juce::ScopedLock candado (candadoNombre);
        return nombre;
    }

    void acomodarse()               // se llama solo
    {
        if (! memoria.sirve())
            return;

        // Uno nuevo espera tantito a que FL le diga su canal. Si el nombre llega después, escoge otra vez.
        if (const bool hayNombre = canal().isNotEmpty();
            punto != compartido::enElMaster && (numero < 0 ? hayNombre || ++espera > 5 : hayNombre && aCiegas))
        {
            aCiegas = ! hayNombre;
            escoger();
        }

        if (const int quiero = punto == compartido::enElMaster ? compartido::elMaster
                                               : numero < 0 ? -1 : punto * compartido::numCanales + numero; quiero != mio)
        {
            soltar();

            if (quiero >= 0 && ! tomar (quiero) && ++intentos > 20)
            {
                // Otro la tiene desde hace rato: es una copia del canal, así que toma una libre.
                intentos = 0;
                escoger();
            }
        }

        if (const int m = mio; m >= 0)
            canal().copyToUTF8 (memoria.todo->lugares[m].nombre, sizeof (compartido::Lugar::nombre));
    }

private:
    void timerCallback() override   { acomodarse(); }
    void avisar()                   { updateHostDisplay (ChangeDetails().withNonParameterStateChanged (true)); }
    bool ocupado (int i) const      { return i != mio && memoria.todo->lugares[i].dueno.load() != 0; }

    // En el Master va el que lo oye todo. Si en su canal ya hay uno, este es el de después de los
    // efectos. Si no, el primero libre.
    void escoger()
    {
        const auto suyo = canal();

        if (suyo.containsIgnoreCase ("master"))
        {
            punto = (int) compartido::enElMaster;
            avisar();
            return;
        }

        for (int i = 0; i < compartido::numCanales && suyo.isNotEmpty(); ++i)
            if (ocupado (i) && ! ocupado (i + compartido::numCanales)
                && suyo == juce::String::fromUTF8 (memoria.todo->lugares[i].nombre))
            {
                numero = i;
                punto = (int) compartido::conEfectos;
                avisar();
                return;
            }

        for (int i = 0; i < compartido::numCanales; ++i)
            if (! ocupado (i) && ! ocupado (i + compartido::numCanales))
            {
                numero = i;

                if (punto == compartido::enElMaster)        // copia del que está en el Master
                    punto = (int) compartido::limpio;

                avisar();
                return;
            }
    }

    bool tomar (int i)
    {
        auto& l = memoria.todo->lugares[i];
        std::uint32_t nadie = 0;

        if (! l.dueno.compare_exchange_strong (nadie, yo))
            return false;

        l.cabe = 0;         // entra en la siguiente captura
        l.nombre[0] = 0;
        intentos = 0;
        mio = i;
        return true;
    }

    void soltar()
    {
        if (const int m = mio.exchange (-1); m >= 0)
            memoria.todo->lugares[m].dueno = 0;
    }

    compartido::Memoria memoria;
    std::uint32_t yo = 0;
    std::atomic<int> numero { -1 }, punto { 0 }, mio { -1 };
    std::atomic<int> intentos { 0 };
    std::atomic<bool> aCiegas { false };        // tomó lugar sin saber en qué canal está
    int espera = 0;
    juce::CriticalSection candadoNombre;        // el hilo de audio no lo toca
    juce::String nombre;

    // Solo del hilo de audio.
    std::uint32_t orden = 0;
    static constexpr double holgura = 0.5;      // negras, por si la orden tarda en llegar
    double esperado = 0.0, faltan = 0.0;
    int llevo = -1, total = 0, lugarDeLaOrden = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PuenteProcessor)
};

class PuenteEditor final : public juce::AudioProcessorEditor,
                           private juce::Timer
{
public:
    explicit PuenteEditor (PuenteProcessor& p) : AudioProcessorEditor (p), puente (p)
    {
        setOpaque (true);

        for (int i = 0; i < 3; ++i)
        {
            auto& boton = puntos[i];
            boton.setButtonText (i == compartido::limpio ? "Limpio" : i == compartido::conEfectos ? "Con efectos" : "Master");
            boton.setColour (juce::TextButton::buttonColourId, juce::Colour { 0xff242734 });
            boton.setColour (juce::TextButton::buttonOnColourId, juce::Colour { 0xffffb547 });
            boton.setColour (juce::TextButton::textColourOffId, juce::Colour { 0xffeceef5 });
            boton.setColour (juce::TextButton::textColourOnId, juce::Colour { 0xff12131a });
            boton.onClick = [this, i] { puente.ponerPunto (i); timerCallback(); };
            addAndMakeVisible (boton);
        }

        setSize (360, 150);
        timerCallback();
        startTimerHz (5);
    }

    // Por software, como la ventana de la batería: con la tarjeta de video a veces se ve transparente.
    void parentHierarchyChanged() override
    {
        if (auto* ventana = getPeer())
            ventana->setCurrentRenderingEngine (0);
    }

    void resized() override
    {
        for (int i = 0; i < 3; ++i)
            puntos[i].setBounds (16 + i * 112, 58, 104, 34);
    }

    void paint (juce::Graphics& g) override
    {
        const auto letra = [] (float t, bool negrita) { return juce::Font (juce::FontOptions ("Segoe UI", t, negrita ? juce::Font::bold : juce::Font::plain)); };
        g.fillAll (juce::Colour { 0xff12131a });
        g.setColour (juce::Colour { 0xffeceef5 });
        g.setFont (letra (18.0f, true));
        g.drawText ("Omni Drum Audio", 16, 8, 328, 24, juce::Justification::centredLeft);
        g.setFont (letra (14.0f, false));
        g.setColour (juce::Colour { 0xff8d94ab });
        g.drawText (linea, 16, 31, 328, 20, juce::Justification::centredLeft);
        g.drawFittedText (juce::String::fromUTF8 (puente.cualPunto() == compartido::limpio     ? "Ponlo en la primera ranura, antes de tus efectos."
                                                : puente.cualPunto() == compartido::conEfectos ? "Ponlo en la última ranura, después de tus efectos."
                                                                                               : "Ponlo en la primera ranura del Master: graba tu batería como la oyes, con los efectos de todos tus buses."),
                          16, 100, 328, 40, juce::Justification::topLeft, 2);
    }

private:
    void timerCallback() override
    {
        const auto canal = puente.canal();
        linea = puente.conectado() ? (canal.isEmpty() ? juce::String ("Conectado") : "Canal: " + canal)
              : puente.sobra() ? juce::String ("Ya hay otro en el Master: quita este.") : juce::String ("Conectando...");

        for (int i = 0; i < 3; ++i)
            puntos[i].setToggleState (i == puente.cualPunto(), juce::dontSendNotification);

        repaint();
    }

    PuenteProcessor& puente;
    juce::TextButton puntos[3];
    juce::String linea;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PuenteEditor)
};

inline juce::AudioProcessorEditor* PuenteProcessor::createEditor()  { return new PuenteEditor (*this); }
