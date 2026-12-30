// Carga el VST3 ya compilado, simula el Play de FL y revisa las notas.
#include <juce_audio_processors/juce_audio_processors.h>

#include <cmath>
#include <iostream>
#include <vector>

namespace
{
constexpr double hz = 48000.0;
constexpr int bloqueMaximo = 2048;

struct Cabezal final : juce::AudioPlayHead
{
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo info;
        info.setIsPlaying (tocando);
        info.setBpm (bpm);
        info.setPpqPosition (ppq);
        info.setTimeInSamples ((juce::int64) std::llround (ppq * 60.0 / bpm * hz));
        info.setTimeSignature (TimeSignature { 4, 4 });
        return info;
    }

    bool tocando = false;
    double bpm = 120.0, ppq = 0.0;
};

struct Evento { juce::int64 muestra; int canal; bool prende; };

int fallas = 0;

void revisar (bool bien, const juce::String& que)
{
    if (! bien)
    {
        ++fallas;
        std::cout << "  FALLA: " << que << std::endl;
    }
}

// tamano 0 = tamanos al azar. loop en negras, 0 = sin loop.
void probar (juce::AudioPluginInstance& plugin, int tamano, double bpm, double loop, int tiempos)
{
    std::cout << "bloque " << (tamano > 0 ? juce::String (tamano) : juce::String ("al azar"))
              << ", " << bpm << " bpm, loop " << loop << std::endl;

    Cabezal cabezal;
    cabezal.bpm = bpm;
    plugin.setPlayHead (&cabezal);

    juce::Random azar (1234);
    std::vector<Evento> eventos;
    juce::int64 reloj = 0;
    bool silencio = true;

    const auto correr = [&] (int muestras)
    {
        juce::AudioBuffer<float> audio (juce::jmax (plugin.getTotalNumInputChannels(),
                                                    plugin.getTotalNumOutputChannels()), muestras);
        audio.clear();
        juce::MidiBuffer midi;
        midi.addEvent (juce::MidiMessage::noteOn (1, 72, 1.0f), 0);   // no debe pasar
        plugin.processBlock (audio, midi);
        silencio = silencio && audio.getMagnitude (0, muestras) == 0.0f;

        for (const auto meta : midi)
        {
            const auto m = meta.getMessage();

            if (m.isNoteOnOrOff())
            {
                revisar (m.getNoteNumber() == 60, "nota ajena: " + juce::String (m.getNoteNumber()));
                eventos.push_back ({ reloj + meta.samplePosition, m.getChannel(), m.isNoteOn() });
            }
        }

        reloj += muestras;
    };

    correr (64);
    revisar (eventos.empty(), "suena sin Play");

    const double muestrasPorNegra = 60.0 * hz / bpm;
    const auto inicio = reloj;
    // Se detiene poco después de un tiempo, con la nota todavía prendida.
    const auto total = (juce::int64) std::llround ((tiempos - 0.95) * muestrasPorNegra);
    const auto largoLoop = (juce::int64) std::llround (loop * muestrasPorNegra);
    cabezal.tocando = true;

    for (juce::int64 hechas = 0; hechas < total;)
    {
        auto n = (juce::int64) (tamano > 0 ? tamano : 1 + azar.nextInt (bloqueMaximo));
        n = juce::jmin (n, total - hechas);
        auto lugar = hechas;

        if (largoLoop > 0)
        {
            lugar = hechas % largoLoop;
            n = juce::jmin (n, largoLoop - lugar);
        }

        cabezal.ppq = (double) lugar / muestrasPorNegra;
        correr ((int) n);
        hechas += n;
    }

    cabezal.tocando = false;
    const auto alto = reloj;
    correr (64);
    correr (64);

    std::vector<Evento> prendidas;
    int sonando[17] = {};

    for (const auto& e : eventos)
    {
        sonando[e.canal] += e.prende ? 1 : -1;
        revisar (sonando[e.canal] == 0 || sonando[e.canal] == 1, "prendida y apagada no van en par");

        if (e.prende)
            prendidas.push_back (e);
    }

    for (int canal = 1; canal <= 16; ++canal)
        revisar (sonando[canal] == 0, "nota colgada en el canal " + juce::String (canal));

    revisar ((int) prendidas.size() == tiempos, "notas: " + juce::String ((int) prendidas.size())
                                                  + ", esperadas: " + juce::String (tiempos));

    for (size_t i = 0; i < prendidas.size(); ++i)
    {
        const auto esperada = inicio + (juce::int64) std::llround ((double) i * muestrasPorNegra);
        revisar (prendidas[i].canal == (int) (i % 8) + 1, "canal fuera de orden en la nota " + juce::String ((int) i));
        revisar (std::abs (prendidas[i].muestra - esperada) <= 1,
                 "nota " + juce::String ((int) i) + " movida " + juce::String (prendidas[i].muestra - esperada) + " muestras");
    }

    revisar (! eventos.empty() && ! eventos.back().prende && eventos.back().muestra == alto, "Stop no apaga de inmediato");
    revisar (silencio, "el audio no sale en silencio");
    plugin.setPlayHead (nullptr);
}
}

int main (int argc, char* argv[])
{
    if (argc < 3)
    {
        std::cout << "Uso: OchoHost <ruta del .vst3> <estado.bin de OchoProcesador>" << std::endl;
        return 2;
    }

    juce::ScopedJuceInitialiser_GUI juce_;
    juce::VST3PluginFormat formato;
    juce::OwnedArray<juce::PluginDescription> tipos;
    formato.findAllTypesForFile (tipos, juce::File::getCurrentWorkingDirectory()
                                            .getChildFile (juce::String::fromUTF8 (argv[1])).getFullPathName());

    if (tipos.isEmpty())
    {
        std::cout << "No cargó el VST3" << std::endl;
        return 1;
    }

    juce::String error;
    auto plugin = formato.createInstanceFromDescription (*tipos[0], hz, bloqueMaximo, error);

    if (plugin == nullptr)
    {
        std::cout << "No abrió: " << error << std::endl;
        return 1;
    }

    std::cout << tipos[0]->name << " | instrumento: " << tipos[0]->isInstrument
              << " | saca MIDI: " << plugin->producesMidi() << std::endl;
    revisar (tipos[0]->isInstrument, "FL no lo vería como instrumento");
    // El estado de un VST3 va envuelto así cuando lo guarda un host de JUCE.
    juce::MemoryBlock interno, envuelto;
    revisar (juce::File::getCurrentWorkingDirectory().getChildFile (juce::String::fromUTF8 (argv[2])).loadFileAsData (interno),
             "no hay estado guardado");
    juce::XmlElement xml ("VST3PluginState");
    xml.createNewChildElement ("IComponent")->addTextElement (interno.toBase64Encoding());
    juce::AudioProcessor::copyXmlToBinary (xml, envuelto);
    plugin->setStateInformation (envuelto.getData(), (int) envuelto.getSize());
    plugin->prepareToPlay (hz, bloqueMaximo);

    for (const int tamano : { 1, 37, 64, 480, 2048, 0 })
    {
        probar (*plugin, tamano, 120.0, 0.0, 18);
        probar (*plugin, tamano, 97.3, 0.0, 18);
        probar (*plugin, tamano, 120.0, 4.0, 18);   // patrón de FL de 1 compás
    }

    plugin->releaseResources();
    std::cout << (fallas == 0 ? "TODO BIEN" : "FALLAS: " + juce::String (fallas)) << std::endl;
    return fallas == 0 ? 0 : 1;
}
