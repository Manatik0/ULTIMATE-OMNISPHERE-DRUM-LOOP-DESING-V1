#include "Sonidos.h"

#include <algorithm>
#include <charconv>
#include <cstdint>
#include <cstring>
#include <future>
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

// Así guarda Omnisphere los valores de una tabla: los bits del float, en hexadecimal.
juce::String bitsDe (float valor)
{
    std::uint32_t bits = 0;
    std::memcpy (&bits, &valor, sizeof (bits));
    return juce::String::toHexString ((int) bits);
}

// Los que más golpean y duran menos, primero.
const juce::StringArray& bajosPorOrden()
{
    static const juce::StringArray lista { "Bass 808", "Bass Punch", "Bass Short", "Bass Percussive", "Bass Stab", "Bass Clicky",
                                           "Bass Deep", "Bass Solid", "Bass Juicy", "Bass Beefy", "Bass Analog", "Bass Digital",
                                           "Bass FM", "Bass Vintage", "Bass Character", "Bass Edgy", "Bass Crusty", "Bass Mellow",
                                           "Bass Aggressive", "Bass Distortion", "Bass Human", "Bass Sustain", "Bass Wobble",
                                           "Bass Noise", "Bass Effect", "Bass Swell" };
    return lista;
}

// En el orden de gruposDeOtro().
enum Grupo { voces, teclas, campanas, guitarras, afinadas, synths, cuerdas, pads, texturas, efectos };

// Lo que no es batería, por las palabras de su carpeta: gana la primera que aparezca.
Grupo grupoDe (const juce::String& carpeta)
{
    struct Regla { const char* palabra; Grupo grupo; };
    static constexpr Regla reglas[] = { { "Vox", voces },         { "Voices", voces },    { "Key", teclas },     { "Organs", teclas },
                                        { "Trons", teclas },      { "Bell", campanas },   { "Guitars", guitarras }, { "Plucked", guitarras },
                                        { "Percussive", afinadas }, { "Ethnic", afinadas }, { "Synth", synths },   { "Retro", synths },
                                        { "MPE", synths },        { "Pads", pads },       { "String", cuerdas }, { "Winds", cuerdas },
                                        { "Bowed", cuerdas },     { "Textur", texturas }, { "Noise", texturas } };

    for (const auto& regla : reglas)
        if (carpeta.contains (regla.palabra))
            return regla.grupo;

    return efectos;
}

// De qué instrumento es, según su carpeta. En Hats y Cymbals lo dice su nombre; el que
// no dice nada cuenta como hat cerrado o como crash.
bool clasificar (Sonido& s, const juce::String& carpeta, const juce::String& sub)
{
    const auto dice = [&s] (const char* palabra) { return s.nombre.containsIgnoreCase (palabra); };

    // Los que traen su propio ritmo chocarían con el de la cuadrícula.
    if (carpeta.contains ("BPM") || sub.contains ("BPM"))
        return false;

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
        s.orden = grupoDe (carpeta);        // se queda en Otro
    }

    return true;
}

// Con un golpe corto, como los de la cuadrícula, estos no se oyen o casi. Medidos uno por uno
// con Omnisphere 3.0.1 y la nota 60: los Various traen un sonido por tecla y ahí ninguno, y
// los demás tardan en entrar.
bool seCalla (const Sonido& s)
{
    static const juce::StringArray nombres { "Various Cymbals", "Various Percussion", "Reversed Granular Cymbals", "Noise Crash",
                                             "Totem Tension Wheel", "Whoosh Lights Bend Clap", "Whoosh Lights Bender",
                                             "Glitch Osc Perc Blip", "Glitch Oscillator Perc 2", "Raspy Shaker Pistons",
                                             "Pushing Cabasas", "Shake 4 Quake", "Trinidad Fly-By Looper", "Threat Detection",
                                             "Ghost of Tommy Dorsey" };
    return s.tipo != Tipo::otro && s.tipo != Tipo::bajo && nombres.contains (s.corto().trim());
}

// Con el nombre corto ya sacado: son 30 mil para ordenar.
struct Renglon
{
    juce::String corto;
    Sonido sonido;
    juce::int64 desde = 0;              // dónde empieza, contando desde el final del índice
};

void leerIndice (std::vector<Renglon>& renglones, const juce::String& libreria, std::string_view t)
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
            const auto datos = resto.substr (archivo.size(), resto.find ('>') - archivo.size());
            const auto nombre = datos.substr (0, datos.find ('"'));

            if (nombre.size() <= termina.size() || nombre.substr (nombre.size() - termina.size()) != termina)
                continue;

            Sonido s;
            s.libreria = libreria;
            s.nombre = sinEntidades (nombre.substr (0, nombre.size() - termina.size()));
            juce::StringArray sub;

            for (size_t n = 1; n < carpetas.size(); ++n)
                sub.add (carpetas[n]);

            if (! clasificar (s, carpetas[0], sub.joinIntoString ("/")) || seCalla (s))
                continue;

            Renglon renglon { s.corto(), s };
            constexpr std::string_view offset = "offset=\"";

            if (const auto n = datos.find (offset, nombre.size()); n != std::string_view::npos)
                std::from_chars (datos.data() + n + offset.size(), datos.data() + datos.size(), renglon.desde);

            renglones.push_back (std::move (renglon));
        }
    }
}

// Con su arpegiador prendido, un sonido toca su propio ritmo encima del de la cuadrícula, y
// con un golpe corto algunos ni se oyen. Lo dice al principio de cada uno.
bool traeArpegiador (juce::FileInputStream& entrada, juce::int64 desde)
{
    constexpr std::string_view marca = "ArpOnOff=\"";
    std::array<char, 512> principio;

    if (! entrada.setPosition (desde))
        return false;

    const std::string_view t (principio.data(), (size_t) juce::jmax (0, entrada.read (principio.data(), (int) principio.size())));
    const auto n = t.find (marca);
    return n != std::string_view::npos && t.substr (n + marca.size(), 2) != "0\"";
}

Catalogo leerLibreria (const juce::File& archivo)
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

    if (corte == std::string_view::npos)
        return {};

    std::vector<Renglon> renglones;
    leerIndice (renglones, archivo.getFileNameWithoutExtension(),
                std::string_view (static_cast<const char*> (leido.getData()), corte));

    const auto primero = (juce::int64) (corte + fin.size());
    renglones.erase (std::remove_if (renglones.begin(), renglones.end(), [&] (const Renglon& r) { return traeArpegiador (entrada, primero + r.desde); }),
                     renglones.end());
    std::stable_sort (renglones.begin(), renglones.end(), [] (const Renglon& a, const Renglon& b)
    {
        return a.sonido.orden != b.sonido.orden ? a.sonido.orden < b.sonido.orden : a.corto.compareNatural (b.corto) < 0;
    });

    Catalogo suyos;
    for (auto& renglon : renglones)
        suyos.push_back (std::move (renglon.sonido));
    return suyos;
}

// Si no caben todos, ceden los grupos que traen más, sacando sonidos parejo.
template <typename Grupos>
void recortar (Grupos& grupos, int caben)
{
    const auto suman = [&grupos] (int tope)
    {
        int n = 0;
        for (const auto& grupo : grupos)
            n += juce::jmin (tope, (int) grupo.size());
        return n;
    };

    int tope = caben;
    while (suman (tope) > caben)
        --tope;

    for (auto& grupo : grupos)
        if ((int) grupo.size() > tope)
        {
            std::vector<Sonido> menos;
            for (int n = 0; n < tope; ++n)
                menos.push_back (grupo[(size_t) n * grupo.size() / (size_t) tope]);
            grupo = std::move (menos);
        }
}

// Lo que las librerías traen para cada pista. El tope por librería solo lo alcanzan
// los bajos y Otro.
void juntar (Lista& lista, const Catalogo& catalogo, int tope)
{
    for (size_t i = 0; i < lista.tipos.size(); ++i)
    {
        const bool esOtro = lista.tipos[i] == Tipo::otro;
        lista.pistas[i].clear();

        for (const auto& libreria : lista.librerias)
        {
            // En Otro, que no se lleve los lugares un solo grupo: salen parejo de todos.
            std::vector<std::vector<Sonido>> grupos (esOtro ? (size_t) gruposDeOtro().size() : 1);
            int n = 0;

            for (const auto& s : catalogo)
                if (s.tipo == lista.tipos[i] && s.libreria == libreria && (esOtro || n++ < tope))
                    grupos[esOtro ? (size_t) s.orden : 0].push_back (s);

            recortar (grupos, tope);

            for (const auto& grupo : grupos)
                lista.pistas[i].insert (lista.pistas[i].end(), grupo.begin(), grupo.end());
        }
    }
}
}

const juce::StringArray& gruposDeOtro()
{
    static const juce::StringArray lista { "Voces", "Teclas", "Campanas", "Guitarras y plucks", juce::String::fromUTF8 ("Percusión afinada"),
                                           "Synths", "Cuerdas y vientos", "Pads", "Texturas", "Efectos" };
    return lista;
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
    std::sort (archivos.begin(), archivos.end(), [] (const juce::File& a, const juce::File& b)
    {
        return a.getFileNameWithoutExtension().compareNatural (b.getFileNameWithoutExtension()) < 0;
    });

    // Todas a la vez: recién prendida la PC, una por una tardan varios segundos.
    std::vector<std::future<Catalogo>> librerias;
    for (const auto& archivo : archivos)
        librerias.push_back (std::async (std::launch::async, [archivo] { return leerLibreria (archivo); }));

    for (auto& libreria : librerias)
        for (auto& sonido : libreria.get())
            catalogo.push_back (std::move (sonido));

    return catalogo;
}

juce::StringArray libreriasDe (const Catalogo& catalogo)
{
    juce::StringArray lista;

    for (const auto& s : catalogo)          // vienen juntos los de cada una
        if (lista.isEmpty() || lista[lista.size() - 1] != s.libreria)
            lista.add (s.libreria);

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

    // La tabla dice qué salida es cada valor. Sin ella, la parte N no baja de la salida N.
    if (conSalidas)
        for (int i = 0; i < motor::numPistas; ++i)
        {
            juce::String tabla;
            for (int s = 0; s < numSalidas; ++s)
                tabla << "  CapCC" << s << "=\"" << 16 * s << "\"  CapV" << s << "=\"" << bitsDe ((float) ((s + 0.5) / 50.0)) << "\"";

            t.add ("<ML ID=\"" + juce::String (primerControl + i) + "\"  Ch=\"" + juce::String (canalDeSalidas - 1)
                   + "\"  Kind=\"176\"  PID=\"out" + juce::String (i) + "\"" + tabla + " >");
            t.add ("</ML>");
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
    raiz.setProperty ("salidas", conSalidas, nullptr);

    for (size_t i = 0; i < pistas.size(); ++i)
    {
        juce::StringArray nombres;
        for (const auto& s : pistas[i])
            nombres.add (juce::String (librerias.indexOf (s.libreria)) + (s.orden > 0 ? "." + juce::String (s.orden) : juce::String()) + ":" + s.nombre);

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
    lista.conSalidas = (bool) guardada["salidas"];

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
            s.orden = n.upToFirstOccurrenceOf (":", false, false).fromFirstOccurrenceOf (".", false, false).getIntValue();
            s.tipo = tipo;

            if (lista.cuantos() < lugares)
                lista.pistas[(size_t) i].push_back (std::move (s));
        }
    }

    return lista;
}

Lista armarLista (const Catalogo& catalogo, const juce::StringArray& librerias, const Tipos& tipos, const Lista& anterior)
{
    Lista nueva;
    nueva.librerias = librerias;
    nueva.tipos = tipos;
    nueva.conSalidas = true;

    // Entre menos librerías, más de cada una. Hasta la mitad de los lugares, la lista que
    // siga no se encima con esta y FL casi no se detiene al abrir el proyecto.
    int porLibreria = Lista::lugares / 2;
    juntar (nueva, catalogo, porLibreria);

    while (nueva.cuantos() > Lista::lugares / 2 && porLibreria > 128)
        juntar (nueva, catalogo, porLibreria /= 2);

    recortar (nueva.pistas, Lista::lugares);

    // La misma lista conserva sus lugares: la que ya está en Omnisphere sigue sirviendo.
    bool igual = true;
    for (size_t i = 0; i < tipos.size(); ++i)
        igual = igual && std::equal (nueva.pistas[i].begin(), nueva.pistas[i].end(), anterior.pistas[i].begin(), anterior.pistas[i].end(),
                                     [] (const Sonido& a, const Sonido& b) { return a.es (b); });

    nueva.inicio = igual ? anterior.inicio : (anterior.inicio + anterior.cuantos()) % Lista::lugares;
    return nueva;
}
}
