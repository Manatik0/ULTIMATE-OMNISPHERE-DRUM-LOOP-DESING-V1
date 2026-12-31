#pragma once

// El secuenciador. Sin nada de JUCE, sin memoria dinámica y sin candados.
// El tiempo va en negras (ppq) contadas desde que arrancó el patrón y no
// regresa a cero en cada vuelta: así el azar cambia de una vuelta a otra.

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace motor
{
constexpr int numPistas = 8;
constexpr int maxPasos = 64;            // 4 compases
constexpr int pasosPorCompas = 16;
constexpr int pasosDeFill = 4;
constexpr double negrasPorPaso = 0.25;

enum class Redoble : std::uint32_t { ninguno, doble, tresillo };   // tresillo: 3 golpes en 2 pasos
enum class Dinamica { plana, acentos, ola, humana, rebote };
// El número se guarda en los proyectos: los nuevos van al final.
enum class Tipo { otro, kick, snare, clap, hatCerrado, hatAbierto, tom, crash, ride, percusion, shaker, bajo, efecto };

struct Paso
{
    bool prendido = false;
    int fuerza = 82;            // 0 a 100
    int probabilidad = 100;     // 0 a 100
    Redoble redoble = Redoble::ninguno;

    std::uint32_t empacar() const
    {
        return (prendido ? 1u : 0u)
             | ((std::uint32_t) std::clamp (fuerza, 0, 100) << 1)
             | ((std::uint32_t) std::clamp (probabilidad, 0, 100) << 8)
             | ((std::uint32_t) redoble << 15);
    }

    static Paso desempacar (std::uint32_t v)
    {
        Paso p;
        p.prendido = (v & 1u) != 0;
        p.fuerza = (int) ((v >> 1) & 127u);
        p.probabilidad = (int) ((v >> 8) & 127u);
        p.redoble = (Redoble) ((v >> 15) & 3u);
        return p;
    }
};

// Una pista puede ser capa de otra: en ese patrón deja sus golpes y pega con cada uno de los de
// la otra, con su propio sonido, más suave y en otro tono si se quiere.
struct Capa
{
    int de = -1;                // la pista a la que acompaña; -1 = no es capa
    int fuerza = 80;            // 5 a 100, por ciento de la del golpe
    int afinacion = 0;          // semitonos, -12 a 12

    std::uint32_t empacar() const
    {
        return de < 0 || de >= numPistas ? 0u
             : (std::uint32_t) (de + 1)
             | ((std::uint32_t) std::clamp (fuerza, 5, 100) << 4)
             | ((std::uint32_t) (std::clamp (afinacion, -12, 12) + 12) << 11);
    }

    static Capa desempacar (std::uint32_t v)
    {
        const int de = (int) (v & 15u) - 1;
        if (de < 0 || de >= numPistas)
            return {};

        return { de, std::clamp ((int) ((v >> 4) & 127u), 5, 100), std::clamp ((int) ((v >> 11) & 31u) - 12, -12, 12) };
    }
};

// La ventana lo edita mientras suena; por eso cada paso es atómico.
struct Patron
{
    std::array<std::array<std::atomic<std::uint32_t>, maxPasos>, numPistas> pasos {};
    std::array<std::atomic<std::uint32_t>, numPistas> capas {};
    std::atomic<int> numPasos { 32 };

    // La capa de una pista. Una capa no puede acompañar a otra: ahí cuenta como que no lo es.
    Capa leerCapa (int pista) const
    {
        const auto capa = Capa::desempacar (capas[(std::size_t) pista].load (std::memory_order_relaxed));
        const bool sirve = capa.de >= 0 && capa.de != pista
                        && Capa::desempacar (capas[(std::size_t) capa.de].load (std::memory_order_relaxed)).de < 0;
        return sirve ? capa : Capa();
    }

    Paso leer (int pista, int paso) const
    {
        return Paso::desempacar (pasos[(std::size_t) pista][(std::size_t) paso].load (std::memory_order_relaxed));
    }

    void escribir (int pista, int paso, const Paso& p)
    {
        pasos[(std::size_t) pista][(std::size_t) paso].store (p.empacar(), std::memory_order_relaxed);
    }
};

struct AjustesPista
{
    Tipo tipo = Tipo::kick;
    Dinamica dinamica = Dinamica::plana;
    double swing = 0.0;         // 0 a 60
    int nota = 60;
    bool mute = false;          // calla también a sus capas
    bool fuera = false;         // se está capturando otra pista: solo se calla ella
    std::int64_t saltar = -1;   // el paso que en esta vuelta ya se tocó a mano
};

struct Ajustes
{
    std::array<AjustesPista, numPistas> pistas {};
    double humano = 0.0;                // 0 a 100
    std::uint64_t semilla = 1;
    std::int64_t compasDeFill = -1;     // compás desde el arranque, -1 = sin fill
    // Al capturar pista por pista todas las vueltas deben salir iguales: cada tantos pasos se repite
    // el azar de esa vuelta. En 0 cada vuelta es distinta.
    std::int64_t repite = 0, vuelta = 0;
};

struct Golpe
{
    double tiempo = 0.0;        // negras
    double largo = 0.0;         // negras
    float fuerza = 0.0f;
};

// Lo que dura una nota, en negras.
inline double largoDe (Tipo tipo, int total = 1)
{
    // Un bajo tan corto sonaría cortado: dura un tiempo o hasta su siguiente golpe.
    // En Otro van pads y voces, que tardan en entrar: hasta un compás.
    const double pasos = total > 1 ? 0.3
                       : tipo == Tipo::bajo ? 4.0
                       : tipo == Tipo::otro ? (double) pasosPorCompas : 0.5;
    return pasos * negrasPorPaso;
}

// Lo que el swing atrasa a los pasos de en medio, en pasos.
inline double atrasoDeSwing (double swing)
{
    return std::clamp (swing, 0.0, 60.0) / 100.0 * 0.5;
}

// El paso al que va un golpe tocado a mano.
inline std::int64_t pasoMasCercano (double negras, double swing)
{
    const double t = std::max (0.0, negras) / negrasPorPaso;
    const auto lejos = [t, atraso = atrasoDeSwing (swing)] (std::int64_t s)
    {
        return std::abs ((double) s + (s % 2 == 1 ? atraso : 0.0) - t);
    };
    const auto antes = (std::int64_t) std::floor (t);
    return lejos (antes) <= lejos (antes + 1) ? antes : antes + 1;
}

// Compás en el que cae un fill pedido en esta posición.
inline std::int64_t compasParaFill (double negras)
{
    const auto paso = (std::int64_t) std::floor (std::max (0.0, negras) / negrasPorPaso);
    const auto compas = paso / pasosPorCompas;
    return paso % pasosPorCompas >= pasosPorCompas - pasosDeFill ? compas + 1 : compas;
}

namespace detalle
{
enum class Uso : std::uint64_t { probabilidad = 1, tiempo, fuerza, dinamica };

// De 0 a 1. Sale solo de sus datos: da lo mismo cómo corte FL los bloques.
inline double azar (std::uint64_t semilla, int pista, std::int64_t s, Uso uso, int golpe = 0)
{
    const auto mezclar = [] (std::uint64_t x)
    {
        x += 0x9e3779b97f4a7c15ull;
        x = (x ^ (x >> 30)) * 0xbf58476d1ce4e5b9ull;
        x = (x ^ (x >> 27)) * 0x94d049bb133111ebull;
        return x ^ (x >> 31);
    };

    auto x = mezclar (semilla);
    x = mezclar (x ^ (std::uint64_t) s);
    x = mezclar (x ^ (((std::uint64_t) pista << 16) | ((std::uint64_t) uso << 8) | (std::uint64_t) golpe));
    return (double) (x >> 11) / 9007199254740992.0;
}

inline double azar (const Ajustes& a, int pista, std::int64_t s, Uso uso, int golpe = 0)
{
    return azar (a.semilla, pista, a.repite > 0 ? a.vuelta * a.repite + s % a.repite : s, uso, golpe);
}

inline bool enFill (const Ajustes& a, std::int64_t s)
{
    return a.compasDeFill >= 0
        && s / pasosPorCompas == a.compasDeFill
        && s % pasosPorCompas >= pasosPorCompas - pasosDeFill;
}

inline Paso leer (const Patron& patron, int pista, std::int64_t s, int numPasos)
{
    return patron.leer (pista, (int) (s % numPasos));
}

inline bool suena (const Paso& paso, const Ajustes& a, int pista, std::int64_t s)
{
    return paso.prendido
        && azar (a, pista, s, Uso::probabilidad) * 100.0 < (double) paso.probabilidad;
}

// Un tresillo ocupa también el paso que sigue. No cruza de compás ni entra al fill.
inline bool ocupado (const Patron& patron, const Ajustes& a, int pista, std::int64_t s, int numPasos)
{
    bool si = false;

    for (auto i = s - s % pasosPorCompas; i < s; ++i)
    {
        const auto paso = leer (patron, pista, i, numPasos);
        si = ! si && paso.redoble == Redoble::tresillo && suena (paso, a, pista, i);
    }

    return si;
}

inline double dinamica (Dinamica tipo, const Ajustes& a, int pista, std::int64_t s, int golpe, int total)
{
    switch (tipo)
    {
        case Dinamica::plana:   return 1.0;
        case Dinamica::acentos: return s % 4 == 0 ? 1.0 : (s % 2 == 0 ? 0.8 : 0.6);
        case Dinamica::humana:  return 0.6 + 0.4 * azar (a, pista, s, Uso::dinamica, golpe);

        case Dinamica::ola:
        {
            const auto d = (double) (s % 8);
            return d <= 4.0 ? 0.5 + 0.125 * d : 1.0 - 0.125 * (d - 4.0);
        }

        case Dinamica::rebote:
        {
            if (total > 1)
                return 0.55 + 0.45 * (double) (golpe + 1) / (double) total;

            constexpr double rebotes[] = { 1.0, 0.6, 0.8, 0.55 };
            return rebotes[s % 4];
        }
    }

    return 1.0;
}
}

// Con qué fuerza se guarda un golpe tocado a mano para que después suene igual: la
// dinámica de su pista la va a multiplicar. La Humana es al azar y no se puede compensar.
inline int fuerzaParaGrabar (const Ajustes& a, int pista, std::int64_t s, double fuerza)
{
    const auto tipo = a.pistas[(std::size_t) pista].dinamica;
    const double multiplica = tipo == Dinamica::humana ? 1.0 : detalle::dinamica (tipo, a, pista, s, 0, 1);
    return std::clamp ((int) std::lround (fuerza * 100.0 / multiplica), 5, 100);
}

// Tan suave que casi no se oiga, pero nunca en 0: para MIDI eso es apagar la nota.
inline float fuerzaDeCapa (double fuerza, double cuanto)
{
    return (float) std::max (0.02, fuerza * cuanto);
}

// Llama a emitir (Golpe) por cada golpe de la pista cuyo tiempo final cae en
// [inicio, fin), en orden.
template <typename Emitir>
void golpes (const Patron& patron, const Ajustes& a, int pista, double inicio, double fin, Emitir&& emitir)
{
    using namespace detalle;

    const auto& propios = a.pistas[(std::size_t) pista];
    const auto capa = patron.leerCapa (pista);
    const double cuanto = capa.de < 0 ? 1.0 : capa.fuerza / 100.0;

    // Una capa sigue en todo a la otra pista, también en el azar: caen siempre juntas.
    if (capa.de >= 0)
        pista = capa.de;

    const auto& ajustes = a.pistas[(std::size_t) pista];

    if (propios.mute || propios.fuera || ajustes.mute || fin <= inicio)
        return;

    const int numPasos = std::clamp (patron.numPasos.load (std::memory_order_relaxed), 1, maxPasos);
    const double humano = std::clamp (a.humano, 0.0, 100.0) / 100.0;
    const double swing = atrasoDeSwing (ajustes.swing);

    // Swing, humano y tresillos mueven los golpes: mira 2 pasos antes y 1 después.
    const auto primero = std::max<std::int64_t> (0, (std::int64_t) std::floor (inicio / negrasPorPaso) - 2);
    const auto ultimo = (std::int64_t) std::floor (fin / negrasPorPaso) + 1;

    for (auto s = primero; s <= ultimo; ++s)
    {
        const bool fill = enFill (a, s);
        double fuerzaBase = 0.0;
        int total = 1;
        double separacion = 0.0;    // pasos

        if (s == ajustes.saltar || (fill && ajustes.tipo == Tipo::hatCerrado))
            continue;

        const bool redobla = fill && (ajustes.tipo == Tipo::snare || ajustes.tipo == Tipo::tom);

        if (redobla)
        {
            constexpr double subida[] = { 0.55, 0.70, 0.85, 1.0 };
            fuerzaBase = subida[s % pasosDeFill];
        }
        else
        {
            const auto paso = leer (patron, pista, s, numPasos);

            if (! suena (paso, a, pista, s) || ocupado (patron, a, pista, s, numPasos))
                continue;

            fuerzaBase = paso.fuerza / 100.0;

            if (paso.redoble == Redoble::doble)         { total = 2; separacion = 0.5; }
            else if (paso.redoble == Redoble::tresillo) { total = 3; separacion = 2.0 / 3.0; }
        }

        const bool cortaTresillo = (s + 1) % pasosPorCompas == 0 || (enFill (a, s + 1) && ! fill);

        for (int g = 0; g < total; ++g)
        {
            if (total == 3 && g == 2 && cortaTresillo)
                break;

            double corrimiento = g * separacion;

            if (total == 1 && s % 2 == 1)
                corrimiento += swing;

            double mueve = humano * 0.06 * (2.0 * azar (a, pista, s, Uso::tiempo, g) - 1.0);

            // El primer paso de cada vuelta no se adelanta: si la sección acaba
            // ahí, se colaría un golpe del patrón que ya no toca.
            if (s % numPasos == 0 && g == 0)
                mueve = std::max (0.0, mueve);

            Golpe golpe;
            golpe.tiempo = ((double) s + corrimiento + mueve) * negrasPorPaso;

            if (golpe.tiempo < inicio || golpe.tiempo >= fin)
                continue;

            const double fuerza = fuerzaBase * (redobla ? 1.0 : dinamica (ajustes.dinamica, a, pista, s, g, total))
                                + humano * 0.15 * (2.0 * azar (a, pista, s, Uso::fuerza, g) - 1.0);

            golpe.fuerza = fuerzaDeCapa (std::clamp (fuerza, 0.08, 1.0), cuanto);
            golpe.largo = largoDe (propios.tipo, total);
            emitir (golpe);
        }
    }
}

struct Nota
{
    double tiempo = 0.0;    // negras
    int pista = 0;
    int nota = 60;
    float fuerza = 0.0f;
    bool prende = false;
};

// Convierte los golpes en notas y se encarga de que toda nota prendida se apague.
class Reproductor
{
public:
    // Los rangos deben ir pegados. Si la posición brinca, llama antes a apagarTodo.
    // Las notas de cada pista salen en orden; entre pistas, no.
    template <typename Emitir>
    void procesar (const Patron& patron, const Ajustes& a, double inicio, double fin, Emitir&& emitir)
    {
        for (int pista = 0; pista < numPistas; ++pista)
        {
            const auto& suya = a.pistas[(std::size_t) pista];
            const auto capa = patron.leerCapa (pista);

            // Las notas largas se callan en cuanto le pone Mute.
            if (suya.mute || suya.fuera || (capa.de >= 0 && a.pistas[(std::size_t) capa.de].mute))
                apagar (voces[(std::size_t) pista], pista, inicio, emitir);

            golpes (patron, a, pista, inicio, fin, [&] (const Golpe& golpe) { golpear (a, pista, golpe, emitir, capa.afinacion); });
        }

        apagarVencidas (inicio, fin, emitir);
    }

    // Un golpe suelto, del patrón o tocado a mano. Corta el anterior de su pista.
    template <typename Emitir>
    void golpear (const Ajustes& a, int pista, const Golpe& golpe, Emitir&& emitir, int afinacion = 0)
    {
        auto& voz = voces[(std::size_t) pista];
        apagar (voz, pista, std::min (voz.apagarEn, golpe.tiempo), emitir);
        voz = { true, std::clamp (a.pistas[(std::size_t) pista].nota + afinacion, 0, 127), golpe.tiempo + golpe.largo };
        emitir (Nota { golpe.tiempo, pista, voz.nota, golpe.fuerza, true });
    }

    // Las notas que ya cumplieron su largo.
    template <typename Emitir>
    void apagarVencidas (double inicio, double fin, Emitir&& emitir)
    {
        for (int pista = 0; pista < numPistas; ++pista)
            if (auto& voz = voces[(std::size_t) pista]; voz.apagarEn < fin)
                apagar (voz, pista, std::max (inicio, voz.apagarEn), emitir);
    }

    template <typename Emitir>
    void apagarTodo (double tiempo, Emitir&& emitir)
    {
        for (int pista = 0; pista < numPistas; ++pista)
            apagar (voces[(std::size_t) pista], pista, tiempo, emitir);
    }

private:
    struct Voz
    {
        bool prendida = false;
        int nota = 60;
        double apagarEn = 0.0;
    };

    template <typename Emitir>
    static void apagar (Voz& voz, int pista, double tiempo, Emitir&& emitir)
    {
        if (voz.prendida)
            emitir (Nota { tiempo, pista, voz.nota, 0.0f, false });

        voz.prendida = false;
    }

    std::array<Voz, numPistas> voces {};
};
}
