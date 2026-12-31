// Pruebas del motor. No usa JUCE.
#include "../Source/Motor.h"

#include <cstdio>
#include <memory>
#include <random>
#include <string>
#include <vector>

using namespace motor;

namespace
{
int fallas = 0, revisiones = 0;

void revisar (bool bien, const std::string& que)
{
    ++revisiones;

    if (! bien && ++fallas <= 30)
        std::printf ("  FALLA: %s\n", que.c_str());
}

bool cerca (double a, double b) { return std::abs (a - b) < 1.0e-6; }

std::vector<Golpe> juntar (const Patron& p, const Ajustes& a, int pista, double inicio, double fin)
{
    std::vector<Golpe> v;
    golpes (p, a, pista, inicio, fin, [&] (const Golpe& g) { v.push_back (g); });
    return v;
}

void llenar (Patron& p, int pista, const Paso& paso)
{
    for (int s = 0; s < maxPasos; ++s)
        p.escribir (pista, s, paso);
}

// Patrón revuelto: todo mezclado, para que los bloques corten en lugares feos.
void revolver (Patron& p, Ajustes& a, unsigned semilla)
{
    std::mt19937 r (semilla);
    const auto de = [&r] (int n) { return (int) (r() % (unsigned) n); };
    p.numPasos = 16 << de (3);
    a.humano = de (101);
    a.semilla = r();
    a.compasDeFill = de (4) - 1;

    for (int pista = 0; pista < numPistas; ++pista)
    {
        auto& ajustes = a.pistas[(size_t) pista];
        ajustes.tipo = (Tipo) de (13);
        ajustes.dinamica = (Dinamica) de (5);
        ajustes.swing = de (61);
        ajustes.nota = 48 + pista;

        for (int s = 0; s < maxPasos; ++s)
            p.escribir (pista, s, { de (3) > 0, de (101), 40 + de (61), (Redoble) de (3) });
    }
}

std::vector<std::vector<Nota>> tocar (const Patron& p, const Ajustes& a, int tamano, double bpm, double negras)
{
    std::vector<std::vector<Nota>> porPista ((size_t) numPistas);
    const auto anotar = [&] (const Nota& n) { porPista[(size_t) n.pista].push_back (n); };
    const double porMuestra = bpm / (60.0 * 48000.0);
    const auto total = (long long) (negras / porMuestra);
    std::mt19937 r (99);
    Reproductor rep;

    for (long long hechas = 0; hechas < total;)
    {
        const long long n = std::min<long long> (total - hechas, tamano > 0 ? tamano : 1 + (int) (r() % 4096u));
        rep.procesar (p, a, (double) hechas * porMuestra, (double) (hechas + n) * porMuestra, anotar);
        hechas += n;
    }

    rep.apagarTodo ((double) total * porMuestra, anotar);
    return porPista;
}

void probarBloques()
{
    std::puts ("Mismos golpes con cualquier bloque, y toda nota se apaga");

    for (unsigned caso = 0; caso < 12; ++caso)
    {
        auto p = std::make_unique<Patron>();
        Ajustes a;
        revolver (*p, a, caso + 1);
        const double bpm = caso % 2 == 0 ? 140.0 : 93.7;
        const auto base = tocar (*p, a, 480, bpm, 16.0);
        size_t prendidas = 0;

        for (const int tamano : { 1, 37, 64, 2048, 0 })
        {
            const auto otra = tocar (*p, a, tamano, bpm, 16.0);

            for (size_t pista = 0; pista < base.size(); ++pista)
            {
                bool igual = base[pista].size() == otra[pista].size();

                for (size_t i = 0; igual && i < base[pista].size(); ++i)
                    igual = base[pista][i].tiempo == otra[pista][i].tiempo
                         && base[pista][i].prende == otra[pista][i].prende
                         && base[pista][i].nota == otra[pista][i].nota
                         && base[pista][i].fuerza == otra[pista][i].fuerza;

                revisar (igual, "caso " + std::to_string (caso) + ", bloque " + std::to_string (tamano)
                                    + ", pista " + std::to_string (pista));
            }
        }

        for (const auto& notas : base)
        {
            for (size_t i = 0; i < notas.size(); ++i)
            {
                revisar (notas[i].prende == (i % 2 == 0), "prendida y apagada no van en par");
                revisar (i == 0 || notas[i].tiempo >= notas[i - 1].tiempo, "notas fuera de orden");

                if (notas[i].prende)
                {
                    ++prendidas;
                    revisar (notas[i].fuerza >= 0.08f && notas[i].fuerza <= 1.0f, "fuerza fuera de rango");
                }
            }

            revisar (notas.size() % 2 == 0, "nota colgada");
        }

        revisar (prendidas > 100, "el caso casi no tiene notas");
    }
}

void probarGroove()
{
    std::puts ("Swing, humano, dinámica, probabilidad y redobles");
    Patron p;
    Ajustes a;
    llenar (p, 0, { true, 100, 100, Redoble::ninguno });

    a.pistas[0].swing = 60.0;
    auto g = juntar (p, a, 0, 0.0, 4.0);
    revisar (g.size() == 16, "16 pasos por compás");
    for (size_t i = 0; i < g.size(); ++i)
        revisar (cerca (g[i].tiempo, ((double) i + (i % 2 == 1 ? 0.3 : 0.0)) * 0.25), "swing 60");

    revisar (juntar (p, a, 1, 0.0, 4.0).empty(), "una pista vacía suena");
    a.pistas[0].swing = 0.0;

    const struct { Dinamica d; double v[8]; } tablas[] = {
        { Dinamica::plana,   { 1, 1, 1, 1, 1, 1, 1, 1 } },
        { Dinamica::acentos, { 1, 0.6, 0.8, 0.6, 1, 0.6, 0.8, 0.6 } },
        { Dinamica::ola,     { 0.5, 0.625, 0.75, 0.875, 1, 0.875, 0.75, 0.625 } },
        { Dinamica::rebote,  { 1, 0.6, 0.8, 0.55, 1, 0.6, 0.8, 0.55 } } };

    for (const auto& t : tablas)
    {
        a.pistas[0].dinamica = t.d;
        g = juntar (p, a, 0, 0.0, 4.0);
        for (size_t i = 0; i < g.size(); ++i)
            revisar (cerca (g[i].fuerza, t.v[i % 8]), "tabla de dinámica " + std::to_string ((int) t.d));
    }

    a.pistas[0].dinamica = Dinamica::humana;
    for (const auto& x : juntar (p, a, 0, 0.0, 400.0))
        revisar (x.fuerza >= 0.6f && x.fuerza <= 1.0f, "dinámica humana entre 0.6 y 1");

    a.pistas[0].dinamica = Dinamica::plana;
    llenar (p, 0, { true, 50, 100, Redoble::ninguno });
    a.humano = 100.0;
    g = juntar (p, a, 0, 0.0, 400.0);
    double masTarde = 0.0, masTemprano = 0.0, masFuerte = 0.0;
    for (size_t i = 0; i < g.size(); ++i)
    {
        const double d = g[i].tiempo / 0.25 - (double) i;
        masTarde = std::max (masTarde, d);
        masTemprano = std::min (masTemprano, d);
        masFuerte = std::max (masFuerte, std::abs (g[i].fuerza - 0.5));
    }
    revisar (masTarde <= 0.0600001 && masTarde > 0.05, "humano atrasa hasta 0.06");
    revisar (masTemprano >= -0.0600001 && masTemprano < -0.05, "humano adelanta hasta 0.06");
    revisar (masFuerte <= 0.1500001 && masFuerte > 0.13, "humano mueve la fuerza hasta 0.15");
    for (std::uint64_t semilla = 0; semilla < 200; ++semilla)
    {
        a.semilla = semilla;
        revisar (! juntar (p, a, 0, 0.0, 0.1).empty(), "el primer paso se perdió");
    }
    for (size_t i = 0; i < g.size(); i += 32)
        revisar (g[i].tiempo >= 0.25 * (double) i, "el primer paso de la vuelta se adelanta");
    a.humano = 0.0;

    llenar (p, 0, { true, 80, 30, Redoble::ninguno });
    const auto cuantos = juntar (p, a, 0, 0.0, 2500.0).size();
    revisar (cuantos > 2800 && cuantos < 3200, "probabilidad 30: " + std::to_string (cuantos) + " de 10000");
    llenar (p, 0, { true, 80, 0, Redoble::ninguno });
    revisar (juntar (p, a, 0, 0.0, 2500.0).empty(), "probabilidad 0 suena");

    llenar (p, 0, {});
    a.pistas[0].swing = 60.0;
    p.escribir (0, 1, { true, 100, 100, Redoble::doble });
    p.escribir (0, 4, { true, 100, 100, Redoble::tresillo });
    p.escribir (0, 5, { true, 100, 100, Redoble::ninguno });
    p.escribir (0, 6, { true, 100, 100, Redoble::ninguno });
    g = juntar (p, a, 0, 0.0, 4.0);
    const double esperados[] = { 1.0, 1.5, 4.0, 4.0 + 2.0 / 3.0, 4.0 + 4.0 / 3.0, 6.0 };
    revisar (g.size() == 6, "doble + tresillo + paso = 6 golpes, salieron " + std::to_string (g.size()));
    for (size_t i = 0; i < std::min<size_t> (6, g.size()); ++i)
        revisar (cerca (g[i].tiempo, esperados[i] * 0.25), "tiempo del redoble " + std::to_string (i));

    a.pistas[0].mute = true;
    revisar (juntar (p, a, 0, 0.0, 4.0).empty(), "mute suena");
}

void probarFill()
{
    std::puts ("Fill");
    Patron p;
    Ajustes a;
    a.pistas[0].tipo = Tipo::kick;
    a.pistas[1].tipo = Tipo::snare;
    a.pistas[3].tipo = Tipo::hatCerrado;
    a.pistas[5].tipo = Tipo::tom;
    a.pistas[1].dinamica = Dinamica::acentos;
    llenar (p, 0, { true, 80, 100, Redoble::ninguno });
    llenar (p, 3, { true, 80, 100, Redoble::ninguno });
    a.compasDeFill = 1;

    for (const int pista : { 1, 5 })
    {
        const auto g = juntar (p, a, pista, 0.0, 16.0);
        const double sube[] = { 0.55, 0.70, 0.85, 1.0 };
        revisar (g.size() == 4, "el fill son 4 golpes y se apaga solo");
        for (size_t i = 0; i < std::min<size_t> (4, g.size()); ++i)
            revisar (cerca (g[i].tiempo, 7.0 + 0.25 * (double) i) && cerca (g[i].fuerza, sube[i]), "golpe del fill");
    }

    revisar (juntar (p, a, 0, 4.0, 8.0).size() == 16, "el kick sigue en el fill");
    revisar (juntar (p, a, 3, 4.0, 8.0).size() == 12, "el hat cerrado se calla en el fill");
    revisar (juntar (p, a, 3, 8.0, 12.0).size() == 16, "el hat cerrado regresa");
    revisar (compasParaFill (0.0) == 0 && compasParaFill (2.99) == 0, "fill en este compás");
    revisar (compasParaFill (3.0) == 1 && compasParaFill (3.9) == 1, "fill al compás siguiente");
}

void probarLargos()
{
    std::puts ("Cuánto dura cada nota");
    Patron p;
    Ajustes a;
    p.numPasos = 64;
    p.escribir (0, 0, { true, 100, 100, Redoble::ninguno });

    const struct { Tipo tipo; double negras; } largos[] = { { Tipo::kick, 0.125 }, { Tipo::bajo, 1.0 }, { Tipo::otro, 4.0 } };

    for (const auto& l : largos)
    {
        a.pistas[0].tipo = l.tipo;
        const auto n = tocar (p, a, 480, 120.0, 8.0)[0];
        revisar (n.size() == 2 && cerca (n[1].tiempo - n[0].tiempo, l.negras), "largo del tipo " + std::to_string ((int) l.tipo));
    }

    // Una larga acaba en el siguiente golpe o en cuanto le ponen Mute.
    p.escribir (0, 6, { true, 100, 100, Redoble::ninguno });
    const auto n = tocar (p, a, 480, 120.0, 8.0)[0];
    revisar (n.size() == 4 && cerca (n[1].tiempo, 1.5) && cerca (n[2].tiempo, 1.5), "el siguiente golpe no corta la nota");

    std::vector<Nota> salen;
    const auto anotar = [&] (const Nota& nota) { salen.push_back (nota); };
    Reproductor rep;
    rep.procesar (p, a, 0.0, 0.5, anotar);
    revisar (salen.size() == 1, "la nota larga se apagó antes");
    a.pistas[0].mute = true;
    rep.procesar (p, a, 0.5, 1.0, anotar);
    rep.procesar (p, a, 1.0, 2.0, anotar);
    revisar (salen.size() == 2 && ! salen[1].prende && cerca (salen[1].tiempo, 0.5), "Mute no calla la nota larga");
}

// Golpes tocados a mano, con los pads.
void probarPads()
{
    std::puts ("Golpes a mano: su paso, su fuerza y que no se dupliquen");

    const struct { double pasos, swing; long long paso; } casos[] = {
        { 0.0, 0, 0 },   { 0.49, 0, 0 },  { 0.51, 0, 1 },  { 3.9, 0, 4 },    { 4.2, 0, 4 },   { -0.1, 0, 0 },
        { 15.6, 0, 16 }, { 5.3, 60, 5 },  { 5.05, 60, 5 }, { 4.6, 60, 4 },   { 4.7, 60, 5 },  { 5.6, 60, 5 },
        { 5.7, 60, 6 },  { 6.6, 60, 6 },  { 4.6, 0, 5 },   { 1000.4, 0, 1000 } };

    for (const auto& c : casos)
        revisar (pasoMasCercano (c.pasos * 0.25, c.swing) == c.paso, "paso de un golpe en " + std::to_string (c.pasos) + " con swing " + std::to_string (c.swing));

    // Grabado y repetido por el patrón, suena con la fuerza que se tocó, si la dinámica la alcanza.
    Patron p;
    Ajustes a;
    for (const auto d : { Dinamica::plana, Dinamica::acentos, Dinamica::ola, Dinamica::rebote })
    {
        a.pistas[0].dinamica = d;
        for (int s = 0; s < 32; ++s)
        {
            llenar (p, 0, {});
            p.escribir (0, s, { true, fuerzaParaGrabar (a, 0, s, 0.5), 100, Redoble::ninguno });
            const auto g = juntar (p, a, 0, 0.0, 8.0);
            revisar (g.size() == 1 && std::abs (g[0].fuerza - 0.5) < 0.011, "la fuerza grabada cambia con la dinámica " + std::to_string ((int) d));
            revisar (fuerzaParaGrabar (a, 0, s, 1.0) == 100 && fuerzaParaGrabar (a, 0, s, 0.001) == 5, "fuerza grabada fuera de rango");
        }
    }

    // El paso tocado a mano se calla en esa vuelta, no en la siguiente.
    a = {};
    p.numPasos = 16;
    llenar (p, 0, { true, 80, 100, Redoble::ninguno });
    llenar (p, 1, { true, 80, 100, Redoble::ninguno });
    a.pistas[0].saltar = 20;
    const auto conHueco = juntar (p, a, 0, 0.0, 12.0);
    revisar (conHueco.size() == 47, "saltar quita más de un paso");
    for (const auto& g : conHueco)
        revisar (! cerca (g.tiempo, 5.0), "el paso que ya se tocó suena otra vez");
    revisar (juntar (p, a, 1, 0.0, 12.0).size() == 48, "saltar tocó otra pista");

    // Con golpes a mano en cualquier lugar, da lo mismo cómo se corten los bloques.
    for (unsigned caso = 0; caso < 8; ++caso)
    {
        revolver (p, a, 40 + caso);
        std::mt19937 r (caso);
        std::vector<Nota> aMano;        // en orden
        for (double t = 0.1; t < 15.9; t += 0.01 * (double) (1 + r() % 60u))
            aMano.push_back ({ t, (int) (r() % 8u), 0, 0.5f, true });

        std::vector<std::vector<Nota>> base;
        for (const double bloque : { 0.02, 0.0007, 0.37 })
        {
            std::vector<std::vector<Nota>> salen ((size_t) numPistas);
            const auto anotar = [&] (const Nota& n) { salen[(size_t) n.pista].push_back (n); };
            Reproductor rep;
            double hecho = 0.0;
            size_t sigue = 0;
            for (double fin = bloque; hecho < 16.0; fin += bloque)
            {
                for (; sigue < aMano.size() && aMano[sigue].tiempo < fin; ++sigue)
                {
                    const auto& n = aMano[sigue];
                    rep.procesar (p, a, hecho, n.tiempo, anotar);
                    rep.golpear (a, n.pista, { n.tiempo, largoDe (a.pistas[(size_t) n.pista].tipo), n.fuerza }, anotar);
                    hecho = n.tiempo;
                }
                rep.procesar (p, a, hecho, std::min (16.0, fin), anotar);
                hecho = fin;
            }
            rep.apagarTodo (16.0, anotar);

            size_t deMano = 0;
            for (const auto& notas : salen)
            {
                revisar (notas.size() % 2 == 0, "golpe a mano colgado");
                for (size_t i = 0; i < notas.size(); ++i)
                {
                    revisar (notas[i].prende == (i % 2 == 0) && (i == 0 || notas[i].tiempo >= notas[i - 1].tiempo - 1.0e-9), "golpe a mano fuera de orden");
                    deMano += notas[i].prende && notas[i].fuerza == 0.5f ? 1 : 0;
                }
            }
            revisar (deMano >= aMano.size(), "se perdió un golpe a mano");

            if (base.empty())
                base = salen;

            bool igual = true;
            for (size_t pista = 0; pista < salen.size(); ++pista)
            {
                igual = igual && salen[pista].size() == base[pista].size();
                for (size_t i = 0; igual && i < salen[pista].size(); ++i)
                    igual = cerca (salen[pista][i].tiempo, base[pista][i].tiempo) && salen[pista][i].prende == base[pista][i].prende;
            }
            revisar (igual, "con golpes a mano cambia según el bloque, caso " + std::to_string (caso));
        }
    }

    // Sin patrón, las notas a mano también se apagan.
    std::vector<Nota> salen;
    const auto anotar = [&] (const Nota& n) { salen.push_back (n); };
    Reproductor rep;
    a = {};
    rep.golpear (a, 0, { 1.0, largoDe (Tipo::kick), 0.7f }, anotar);
    rep.apagarVencidas (1.0, 1.1, anotar);
    revisar (salen.size() == 1, "se apagó antes de tiempo");
    rep.apagarVencidas (1.1, 1.2, anotar);
    rep.apagarVencidas (1.2, 9.0, anotar);
    revisar (salen.size() == 2 && ! salen[1].prende && cerca (salen[1].tiempo, 1.125), "no se apagó sola");
}

// Para capturar pista por pista: todas las vueltas salen como la que se pidió, y otra que se pida es distinta.
void probarQueRepite()
{
    std::puts ("La misma vuelta una y otra vez");

    for (unsigned caso = 0; caso < 12; ++caso)
    {
        auto p = std::make_unique<Patron>();
        Ajustes a;
        revolver (*p, a, caso + 1);
        a.humano = 100.0;
        a.compasDeFill = -1;
        const double largo = p->numPasos * negrasPorPaso;

        const auto vuelta = [&] (int cual)
        {
            std::vector<Golpe> v;

            for (int pista = 0; pista < numPistas; ++pista)
                for (auto g : juntar (*p, a, pista, cual * largo, (cual + 1) * largo))
                {
                    g.tiempo -= cual * largo;
                    v.push_back (g);
                }

            return v;
        };
        const auto iguales = [] (const std::vector<Golpe>& x, const std::vector<Golpe>& y)
        {
            bool si = x.size() == y.size();

            for (size_t i = 0; si && i < x.size(); ++i)
                si = cerca (x[i].tiempo, y[i].tiempo) && x[i].fuerza == y[i].fuerza;

            return si;
        };

        const auto tercera = vuelta (3);
        revisar (! iguales (vuelta (0), tercera), "sin pedirlo, las vueltas salen iguales");
        a.repite = p->numPasos;
        a.vuelta = 3;

        for (const int cual : { 0, 1, 7 })
            revisar (iguales (vuelta (cual), tercera), "caso " + std::to_string (caso) + ": la vuelta " + std::to_string (cual) + " no es la que se pidió");

        a.vuelta = 4;
        revisar (! iguales (vuelta (0), tercera), "otra vuelta sale igual");
    }
}

// Una capa cae siempre junto con su pista, con su nota y su fuerza, y sus golpes no suenan.
void probarCapas()
{
    std::puts ("Capas");

    for (int de = -1; de < numPistas; ++de)
        for (int fuerza = 5; fuerza <= 100; fuerza += 19)
            for (int tono = -12; tono <= 12; ++tono)
            {
                const auto c = Capa::desempacar (Capa { de, fuerza, tono }.empacar());
                revisar (c.de == de && (de < 0 || (c.fuerza == fuerza && c.afinacion == tono)), "capa empacada");
            }

    for (unsigned caso = 0; caso < 12; ++caso)
    {
        auto p = std::make_unique<Patron>();
        Ajustes a;
        revolver (*p, a, caso + 200);
        a.pistas[2].tipo = Tipo::clap;
        const auto antes = juntar (*p, a, 1, 0.0, 32.0);
        p->capas[2] = Capa { 1, 50, -5 }.empacar();
        const auto base = juntar (*p, a, 1, 0.0, 32.0), capa = juntar (*p, a, 2, 0.0, 32.0);
        bool bien = ! base.empty() && base.size() == capa.size() && base.size() == antes.size();

        for (size_t i = 0; bien && i < base.size(); ++i)
            bien = base[i].tiempo == capa[i].tiempo && base[i].tiempo == antes[i].tiempo && base[i].fuerza == antes[i].fuerza
                && std::abs (capa[i].fuerza - base[i].fuerza * 0.5f) < 1.0e-5f;

        revisar (bien, "caso " + std::to_string (caso) + ": la capa no cae con su pista");

        const auto entera = tocar (*p, a, 480, 140.0, 16.0);
        for (const auto& n : entera[2])
            revisar (n.nota == a.pistas[2].nota - 5, "la capa no va en su tono");

        for (const int tamano : { 1, 37, 2048, 0 })
        {
            const auto otra = tocar (*p, a, tamano, 140.0, 16.0);
            bool igual = entera[2].size() == otra[2].size();

            for (size_t i = 0; igual && i < entera[2].size(); ++i)
                igual = entera[2][i].tiempo == otra[2][i].tiempo && entera[2][i].fuerza == otra[2][i].fuerza && entera[2][i].prende == otra[2][i].prende;

            revisar (igual, "la capa cambia con el bloque " + std::to_string (tamano));
        }

        a.pistas[1].fuera = true;
        revisar (juntar (*p, a, 1, 0.0, 32.0).empty() && juntar (*p, a, 2, 0.0, 32.0).size() == capa.size(), "capturada sola, la capa se calla");
        a.pistas[1].fuera = false;
        a.pistas[1].mute = true;
        revisar (juntar (*p, a, 2, 0.0, 32.0).empty(), "Mute de la pista no calla a su capa");
        a.pistas[1].mute = false;
        a.pistas[2].mute = true;
        revisar (juntar (*p, a, 2, 0.0, 32.0).empty() && juntar (*p, a, 1, 0.0, 32.0).size() == base.size(), "Mute de la capa");
        a.pistas[2].mute = false;

        // Una capa de otra capa no vale: vuelve a ser normal.
        p->capas[1] = Capa { 0, 80, 0 }.empacar();
        revisar (p->leerCapa (2).de < 0 && p->leerCapa (1).de == 0, "capa de una capa");
    }
}

void probarPatron()
{
    std::puts ("Pasos empacados y vueltas del patrón");

    for (int fuerza = 0; fuerza <= 100; ++fuerza)
        for (int r = 0; r < 3; ++r)
        {
            const auto q = Paso::desempacar (Paso { fuerza % 2 == 0, fuerza, 100 - fuerza, (Redoble) r }.empacar());
            revisar (q.prendido == (fuerza % 2 == 0) && q.fuerza == fuerza && q.probabilidad == 100 - fuerza
                         && (int) q.redoble == r, "paso empacado");
        }

    Patron p;
    Ajustes a;
    p.escribir (0, 0, { true, 80, 100, Redoble::ninguno });

    for (const int largo : { 16, 32, 64 })
    {
        p.numPasos = largo;
        const auto g = juntar (p, a, 0, 0.0, 64.0);
        revisar ((int) g.size() == 256 / largo, "vueltas de " + std::to_string (largo) + " pasos");
        for (size_t i = 0; i < g.size(); ++i)
            revisar (cerca (g[i].tiempo, (double) i * largo * 0.25), "inicio de vuelta");
    }
}
}

int main()
{
    probarPatron();
    probarGroove();
    probarFill();
    probarLargos();
    probarPads();
    probarQueRepite();
    probarCapas();
    probarBloques();
    std::printf ("%s: %d revisiones, %d fallas\n", fallas == 0 ? "TODO BIEN" : "HAY FALLAS", revisiones, fallas);
    return fallas == 0 ? 0 : 1;
}
