#include "Sonidos.h"

#include <algorithm>
#include <string_view>

using motor::Tipo;

namespace sonidos
{
namespace
{
// Omnisphere escribe estos signos con su número. El & va al final para leer y al
// principio para escribir.
juce::String sinEntidades (std::string_view t)
{
    return juce::String::fromUTF8 (t.data(), (int) t.size())
               .replace ("&#60;", "<").replace ("&#62;", ">").replace ("&#34;", "\"").replace ("&#39;", "'").replace ("&#38;", "&");
}

juce::String conEntidades (const juce::String& t)
{
    return t.replace ("&", "&#38;").replace ("<", "&#60;").replace (">", "&#62;").replace ("\"", "&#34;").replace ("'", "&#39;");
}

// Los que más golpean y duran menos, primero. "Bass BPM" no está: trae su propio ritmo.
const juce::StringArray& bajosPorOrden()
{
    static const juce::StringArray lista { "Bass 808", "Bass Punch", "Bass Short", "Bass Percussive", "Bass Stab", "Bass Clicky",
                                           "Bass Deep", "Bass Solid", "Bass Juicy", "Bass Beefy", "Bass Analog", "Bass Digital",
                                           "Bass FM", "Bass Vintage", "Bass Character", "Bass Edgy", "Bass Crusty", "Bass Mellow",
                                           "Bass Aggressive", "Bass Distortion", "Bass Human", "Bass Sustain", "Bass Wobble",
                                           "Bass Noise", "Bass Effect", "Bass Swell" };
    return lista;
}

// De qué instrumento es, según su carpeta. En Hats y Cymbals lo dice su nombre; el que
// no dice nada cuenta como hat cerrado o como crash.
bool clasificar (Sonido& s, const juce::String& carpeta, const juce::String& sub)
{
    const auto dice = [&s] (const char* palabra) { return s.nombre.containsIgnoreCase (palabra); };

    if (carpeta == "Drums + Perc")
    {
        if (sub == "Kicks")                         s.tipo = Tipo::kick;
        else if (sub == "Snares")                   s.tipo = Tipo::snare;
        else if (sub == "Claps and Snaps")          s.tipo = Tipo::clap;
        else if (sub == "Toms")                     s.tipo = Tipo::tom;
        else if (sub == "Shakers")                  s.tipo = Tipo::shaker;
        else if (sub.startsWith ("Percussion"))     s.tipo = Tipo::percusion;
        else if (sub == "HiHats")                   s.tipo = dice ("open") && ! dice ("clos") ? Tipo::hatAbierto : Tipo::hatCerrado;
        else if (sub == "Cymbals")                  s.tipo = dice ("ride") ? Tipo::ride : Tipo::crash;
        else                                        return false;
    }
    else if (carpeta == "Electro Perc")
    {
        s.tipo = Tipo::percusion;
    }
    else if (carpeta == "Bass Sounds" || carpeta == "Synth Bass")
    {
        s.tipo = Tipo::bajo;
        s.orden = carpeta == "Synth Bass" ? 0 : bajosPorOrden().indexOf (sub);
        return s.orden >= 0;
    }
    else if (carpeta == "Hits + Bits" || carpeta == "Hits and Bits" || sub.startsWith ("FX Events/Hits Short")
             || sub.startsWith ("FX Events/Noise Hits"))
    {
        s.tipo = Tipo::efecto;
    }
    else
    {
        return false;
    }

    return true;
}

void leerIndice (Catalogo& catalogo, const juce::String& libreria, std::string_view t)
{
    constexpr std::string_view abre = "<DIR name=\"", cierra = "</DIR>", archivo = "<FILE name=\"", termina = ".prt_omn";
    std::vector<juce::String> carpetas;

    for (size_t i = t.find ('<'); i != std::string_view::npos; i = t.find ('<', i + 1))
    {
        const auto resto = t.substr (i);

        if (resto.substr (0, cierra.size()) == cierra)
        {
            if (! carpetas.empty())
                carpetas.pop_back();
        }
        else if (resto.substr (0, abre.size()) == abre)
        {
            const auto nombre = resto.substr (abre.size());
            carpetas.push_back (sinEntidades (nombre.substr (0, nombre.find ('"'))));
        }
        else if (resto.substr (0, archivo.size()) == archivo && ! carpetas.empty())
        {
            auto nombre = resto.substr (archivo.size());
            nombre = nombre.substr (0, nombre.find ('"'));

            if (nombre.size() <= termina.size() || nombre.substr (nombre.size() - termina.size()) != termina)
                continue;

            Sonido s;
            s.libreria = libreria;
            s.nombre = sinEntidades (nombre.substr (0, nombre.size() - termina.size()));
            juce::StringArray sub;

            for (size_t n = 1; n < carpetas.size(); ++n)
                sub.add (carpetas[n]);

            if (clasificar (s, carpetas[0], sub.joinIntoString ("/")))
                catalogo.push_back (std::move (s));
        }
    }
}
}

juce::String Sonido::corto() const
{
    const auto barra = juce::String::fromUTF8 (" \xe2\x94\x82 ");
    return nombre.contains (barra) ? nombre.fromFirstOccurrenceOf (barra, false, false) : nombre;
}

juce::File carpetaDeFabrica()
{
    return juce::File::getSpecialLocation (juce::File::commonApplicationDataDirectory)
               .getChildFile ("Spectrasonics").getChildFile ("STEAM").getChildFile ("Omnisphere");
}

juce::File archivoDeLista (const juce::File& omnisphere)
{
    return omnisphere.getChildFile ("Settings Library").getChildFile ("Presets").getChildFile ("MIDI Learn")
               .getChildFile ("Ultimate Omni Drum Design.midiLrn");
}

Catalogo leerCatalogo (const juce::File& omnisphere)
{
    Catalogo catalogo;
    auto archivos = omnisphere.getChildFile ("Settings Library").getChildFile ("Patches").getChildFile ("Factory")
                        .findChildFiles (juce::File::findFiles, false, "*.db");
    archivos.sort();

    for (const auto& archivo : archivos)
    {
        // El índice viene al principio; lo demás, varios megas, son los sonidos.
        constexpr std::string_view fin = "</FileSystem>";
        juce::FileInputStream entrada (archivo);
        juce::MemoryBlock leido;
        auto corte = std::string_view::npos;

        while (corte == std::string_view::npos && leido.getSize() < 8 * 1024 * 1024)
        {
            const auto desde = leido.getSize() > fin.size() ? leido.getSize() - fin.size() : 0;

            if (! entrada.openedOk() || entrada.readIntoMemoryBlock (leido, 256 * 1024) == 0)
                break;

            corte = std::string_view (static_cast<const char*> (leido.getData()), leido.getSize()).find (fin, desde);
        }

        if (corte != std::string_view::npos)
            leerIndice (catalogo, archivo.getFileNameWithoutExtension(),
                        std::string_view (static_cast<const char*> (leido.getData()), corte));
    }

    std::stable_sort (catalogo.begin(), catalogo.end(), [] (const Sonido& a, const Sonido& b)
    {
        const int librerias = a.libreria.compareNatural (b.libreria);
        return librerias != 0 ? librerias < 0 : a.orden != b.orden ? a.orden < b.orden : a.corto().compareNatural (b.corto()) < 0;
    });

    return catalogo;
}

juce::StringArray libreriasCon (const Catalogo& catalogo, const Tipos& tipos)
{
    juce::StringArray lista;

    for (const auto& s : catalogo)
        if (std::find (tipos.begin(), tipos.end(), s.tipo) != tipos.end())
            lista.addIfNotAlreadyThere (s.libreria);

    return lista;
}

//==============================================================================
int Lista::cuantos() const
{
    int n = 0;
    for (const auto& pista : pistas)
        n += (int) pista.size();
    return n;
}

int Lista::lugar (int pista, int indice) const
{
    int n = inicio + indice;
    for (int i = 0; i < pista; ++i)
        n += (int) pistas[(size_t) i].size();
    return n % lugares;
}

double Lista::pausa() const
{
    // Medido en FL el 30 de diciembre de 2026: crece con el cuadrado.
    const double n = cuantos();
    return 0.4 + 2.9e-6 * n * n;
}

juce::String Lista::texto() const
{
    juce::StringArray t;
    t.add ("<?xml version=\"1.0\"  encoding=\"ISO-8859-1\"  standalone=\"no\"?>");
    t.add ("<!DOCTYPE s1 SYSTEM \"sbk:/style/dtd/document.dtd\">");
    t.add ("<MIDIlearn2>");

    const auto fija = [&t] (int id, int canal, int clase, const char* que, int parte)
    {
        t.add ("<ML ID=\"" + juce::String (id) + "\"  Ch=\"" + juce::String (canal) + "\"  Kind=\"" + juce::String (clase)
               + "\"  PID=\"" + que + juce::String (parte) + "\">");
        t.add ("</ML>");
    };

    // Las que Omnisphere trae de fábrica: cargar una lista borra las que había.
    for (int i = 0; i < motor::numPistas; ++i)
        fija (10, i, 176, "pPan", i);

    for (int i = 0; i < motor::numPistas; ++i)
    {
        fija (i, -1, 16, "pLevel", i);
        fija (7, i, 176, "pLevel", i);
    }

    for (int i = 0; i < motor::numPistas; ++i)
        for (size_t n = 0; n < pistas[(size_t) i].size(); ++n)
        {
            const auto& s = pistas[(size_t) i][n];
            const int orden = lugar (i, (int) n);
            t.add ("<ML ID=\"" + juce::String (orden % 128) + "\"  Ch=\"" + juce::String (primerCanal - 1 + orden / 128)
                   + "\"  Kind=\"144\"  Patch=\"" + conEntidades (s.nombre) + "\" Lib=\"" + conEntidades (s.libreria)
                   + "\" PN=\"" + juce::String (i) + "\" >");
            t.add ("</ML>");
        }

    t.add ("</MIDIlearn2>");
    return t.joinIntoString ("\n") + "\n";
}

juce::ValueTree Lista::guardar() const
{
    juce::ValueTree raiz ("Lista");
    raiz.setProperty ("librerias", librerias.joinIntoString ("|"), nullptr);
    raiz.setProperty ("inicio", inicio, nullptr);

    for (size_t i = 0; i < pistas.size(); ++i)
    {
        juce::StringArray nombres;
        for (const auto& s : pistas[i])
            nombres.add (juce::String (librerias.indexOf (s.libreria)) + ":" + s.nombre);

        juce::ValueTree pista ("Sonidos");
        pista.setProperty ("tipo", (int) tipos[i], nullptr);
        pista.setProperty ("nombres", nombres.joinIntoString ("|"), nullptr);
        raiz.appendChild (pista, nullptr);
    }

    return raiz;
}

Lista Lista::abrir (const juce::ValueTree& guardada)
{
    Lista lista;
    lista.librerias = juce::StringArray::fromTokens (guardada["librerias"].toString(), "|", {});
    lista.librerias.removeEmptyStrings();
    lista.inicio = juce::jlimit (0, lugares - 1, (int) guardada["inicio"]);

    for (int i = 0; i < juce::jmin (motor::numPistas, guardada.getNumChildren()); ++i)
    {
        const auto pista = guardada.getChild (i);
        const auto tipo = (Tipo) (int) pista["tipo"];
        lista.tipos[(size_t) i] = tipo;
        auto nombres = juce::StringArray::fromTokens (pista["nombres"].toString(), "|", {});
        nombres.removeEmptyStrings();

        for (const auto& n : nombres)
        {
            Sonido s;
            s.libreria = lista.librerias[n.getIntValue()];
            s.nombre = n.fromFirstOccurrenceOf (":", false, false);
            s.tipo = tipo;

            if (lista.cuantos() < lugares)
                lista.pistas[(size_t) i].push_back (std::move (s));
        }
    }

    return lista;
}

Lista armarLista (const Catalogo& catalogo, const juce::StringArray& librerias, const Tipos& tipos, const Lista& anterior)
{
    constexpr int topePorLibreria = 128;    // solo los bajos lo alcanzan
    Lista nueva;
    nueva.librerias = librerias;
    nueva.tipos = tipos;

    for (size_t i = 0; i < tipos.size(); ++i)
        for (const auto& libreria : librerias)
        {
            int n = 0;
            for (const auto& s : catalogo)
                if (tipos[i] != Tipo::otro && s.tipo == tipos[i] && s.libreria == libreria && n++ < topePorLibreria)
                    nueva.pistas[i].push_back (s);
        }

    // Si no caben todos, ceden las pistas que traen más, sacando sonidos parejo.
    const auto suman = [&nueva] (int tope)
    {
        int n = 0;
        for (const auto& pista : nueva.pistas)
            n += juce::jmin (tope, (int) pista.size());
        return n;
    };

    int tope = Lista::lugares;
    while (suman (tope) > Lista::lugares)
        --tope;

    for (auto& pista : nueva.pistas)
        if ((int) pista.size() > tope)
        {
            std::vector<Sonido> menos;
            for (int n = 0; n < tope; ++n)
                menos.push_back (pista[(size_t) n * pista.size() / (size_t) tope]);
            pista = std::move (menos);
        }

    // La misma lista conserva sus lugares: la que ya está en Omnisphere sigue sirviendo.
    bool igual = true;
    for (size_t i = 0; i < tipos.size(); ++i)
        igual = igual && std::equal (nueva.pistas[i].begin(), nueva.pistas[i].end(), anterior.pistas[i].begin(), anterior.pistas[i].end(),
                                     [] (const Sonido& a, const Sonido& b) { return a.es (b); });

    nueva.inicio = igual ? anterior.inicio : (anterior.inicio + anterior.cuantos()) % Lista::lugares;
    return nueva;
}
}
