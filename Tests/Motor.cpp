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
    probarBloques();
    std::printf ("%s: %d revisiones, %d fallas\n", fallas == 0 ? "TODO BIEN" : "HAY FALLAS", revisiones, fallas);
    return fallas == 0 ? 0 : 1;
}
