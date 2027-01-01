#include "Sonidos.h"

#include <algorithm>
#include <charconv>
#include <cstdint>
#include <cstring>
#include <future>
#include <map>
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

// Los de un instrumento, cada nombre una vez: de los que vienen en varias librerías queda el
// de la primera, porque solo cambian de volumen o ajustes.
std::vector<Sonido> distintos (const Catalogo& catalogo, Tipo tipo, const juce::StringArray& librerias)
{
    std::vector<Sonido> todos;
    std::map<juce::String, size_t> donde;

    for (const auto& s : catalogo)
    {
        if (s.tipo != tipo || ! librerias.contains (s.libreria))
            continue;

        const auto [lugar, esNuevo] = donde.try_emplace (s.corto().trim(), todos.size());

        if (esNuevo)
            todos.push_back (s);
        else if (auto& primero = todos[lugar->second]; ! primero.vieneEn (s.libreria))
            primero.tambien.add (s.libreria);
    }

    return todos;
}

// Si no caben todos, uno de cada librería por vuelta, para que ninguna se quede sin lugares.
// Primero los bajos que más golpean; de lo demás, salteados para que haya de todo y, en Otro,
// de un grupo distinto cada vez.
void recortar (std::vector<Sonido>& pista, const juce::StringArray& librerias, int caben)
{
    std::vector<juce::int64> turno;
    for (const auto& s : pista)
        turno.push_back (s.tipo == Tipo::bajo ? s.orden : s.corto().hashCode64());

    std::vector<std::vector<size_t>> filas;

    for (const auto& libreria : librerias)
    {
        std::map<int, std::vector<size_t>> grupos;
        size_t mayor = 0;

        for (size_t n = 0; n < pista.size(); ++n)
            if (pista[n].vieneEn (libreria))
                grupos[pista[n].tipo == Tipo::otro ? pista[n].orden : 0].push_back (n);

        for (auto& [grupo, suyos] : grupos)
        {
            std::stable_sort (suyos.begin(), suyos.end(), [&turno] (size_t a, size_t b) { return turno[a] < turno[b]; });
            mayor = juce::jmax (mayor, suyos.size());
        }

        auto& fila = filas.emplace_back();
        for (size_t n = 0; n < mayor; ++n)
            for (const auto& [grupo, suyos] : grupos)
                if (n < suyos.size())
                    fila.push_back (suyos[n]);
    }

    std::vector<bool> tomado (pista.size(), false);
    std::vector<size_t> sigue (filas.size(), 0);
    std::vector<Sonido> quedan;

    while ((int) quedan.size() < caben)
        for (size_t f = 0; f < filas.size() && (int) quedan.size() < caben; ++f)
        {
            while (sigue[f] < filas[f].size() && tomado[filas[f][sigue[f]]])
                ++sigue[f];

            if (sigue[f] < filas[f].size())
            {
                tomado[filas[f][sigue[f]]] = true;
                quedan.push_back (pista[filas[f][sigue[f]]]);
            }
        }

    pista = std::move (quedan);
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

juce::File carpetaDesde (const juce::File& escogida)
{
    if (escogida == juce::File())
        return {};

    const auto traeSonidos = [] (const juce::File& omnisphere)
    {
        return omnisphere.getChildFile ("Settings Library").getChildFile ("Patches").getChildFile ("Factory")
                         .getNumberOfChildFiles (juce::File::findFiles, "*.db") > 0;
    };

    // Si no hay una carpeta STEAM, getLinkedTarget sigue "STEAM.lnk". Pero con el .lnk mismo
    // regresa la ruta del .lnk y no adonde lleva: ese se lee con getNativeLinkedTarget.
    const auto seguir = [] (const juce::File& cual)
    {
        if (cual.isDirectory())
            return cual;

        const auto destino = cual.isShortcut() ? cual.getNativeLinkedTarget() : juce::String();
        return juce::File::isAbsolutePath (destino) ? juce::File (destino) : cual.getLinkedTarget();
    };

    const auto dentro = [&seguir] (const juce::File& carpeta, const char* nombre) { return seguir (carpeta.getChildFile (nombre)); };
    const auto base = seguir (escogida);

    for (const auto& omnisphere : { base, dentro (base, "Omnisphere"), dentro (dentro (base, "STEAM"), "Omnisphere"),
                                    dentro (dentro (dentro (base, "Spectrasonics"), "STEAM"), "Omnisphere") })
        if (traeSonidos (omnisphere))
            return omnisphere;

    return {};
}

juce::File buscarCarpeta (const juce::File& deFabrica, const juce::File& escogida)
{
    for (const auto& donde : { escogida, deFabrica, deFabrica.getParentDirectory() })
        if (const auto encontrada = carpetaDesde (donde); encontrada != juce::File())
            return encontrada;

    return deFabrica;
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

int Lista::buscar (int pista, const Sonido& cual) const
{
    const auto& suyos = pistas[(size_t) pista];
    auto donde = std::find_if (suyos.begin(), suyos.end(), [&cual] (const Sonido& s) { return s.es (cual); });

    if (donde == suyos.end() && cual.nombre.isNotEmpty())
        donde = std::find_if (suyos.begin(), suyos.end(), [&cual] (const Sonido& s) { return s.suenaIgual (cual); });

    return donde == suyos.end() ? -1 : (int) (donde - suyos.begin());
}

bool Lista::trae (int pista, const juce::String& libreria) const
{
    return librerias.contains (libreria)
        && (! completa || tipos[(size_t) pista] != Tipo::otro || deOtro.contains (libreria));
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
    raiz.setProperty ("completa", completa, nullptr);
    raiz.setProperty ("deOtro", deOtro.joinIntoString ("|"), nullptr);
    raiz.setProperty ("inicio", inicio, nullptr);
    raiz.setProperty ("salidas", conSalidas, nullptr);

    for (size_t i = 0; i < pistas.size(); ++i)
    {
        juce::StringArray nombres;      // libreria.orden+otra+otra:nombre

        for (const auto& s : pistas[i])
        {
            juce::String t (librerias.indexOf (s.libreria));

            if (s.orden > 0)
                t << "." << s.orden;

            for (const auto& otra : s.tambien)
                t << "+" << librerias.indexOf (otra);

            nombres.add (t + ":" + s.nombre);
        }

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
    lista.completa = (bool) guardada["completa"];
    lista.deOtro = juce::StringArray::fromTokens (guardada["deOtro"].toString(), "|", {});
    lista.deOtro.removeEmptyStrings();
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
            const auto datos = n.upToFirstOccurrenceOf (":", false, false);
            Sonido s;
            s.libreria = lista.librerias[datos.getIntValue()];
            s.nombre = n.fromFirstOccurrenceOf (":", false, false);
            s.orden = datos.fromFirstOccurrenceOf (".", false, false).getIntValue();
            s.tipo = tipo;

            for (const auto& otra : juce::StringArray::fromTokens (datos.fromFirstOccurrenceOf ("+", false, false), "+", {}))
                s.tambien.add (lista.librerias[otra.getIntValue()]);

            if (lista.cuantos() < lugares)
                lista.pistas[(size_t) i].push_back (std::move (s));
        }
    }

    return lista;
}

Lista armarLista (const Catalogo& catalogo, const juce::StringArray& escogidas, const Tipos& tipos, const Lista& anterior)
{
    Lista nueva;
    nueva.librerias = libreriasDe (catalogo);
    nueva.tipos = tipos;
    nueva.completa = nueva.conSalidas = true;

    for (size_t i = 0; i < tipos.size(); ++i)
    {
        const bool esOtro = tipos[i] == Tipo::otro;
        nueva.pistas[i] = distintos (catalogo, tipos[i], esOtro ? escogidas : nueva.librerias);

        if (esOtro)
            nueva.deOtro = escogidas;
    }

    // Si no caben, ceden las pistas que traen más: los bajos y Otro.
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
    {
        if ((int) pista.size() > tope)
            recortar (pista, nueva.librerias, tope);

        std::stable_sort (pista.begin(), pista.end(), [] (const Sonido& a, const Sonido& b)
        {
            return a.orden != b.orden ? a.orden < b.orden : a.corto().compareNatural (b.corto()) < 0;
        });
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
