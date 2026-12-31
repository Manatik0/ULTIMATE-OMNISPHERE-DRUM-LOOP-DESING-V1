#include "Reparto.h"

#include <juce_dsp/juce_dsp.h>

#include <algorithm>
#include <cmath>
#include <numeric>

namespace
{
// Los dos lados viajan juntos: izquierdo + i·derecho. La vuelta es redonda: el final sigue en el inicio.
using Numero = juce::dsp::Complex<float>;
using Vuelta = std::vector<Numero>;

constexpr double antesMs = 1.5, dentroMs = 31.0, separadosMs = 6.0;    // lo que se compara de cada golpe
constexpr double topeMs = 12.0;             // hasta cuánto se recorre un golpe
constexpr double cruceMs = 2.0;             // entre un golpe recorrido y el que sigue
constexpr float graves = 0.98f;             // al comparar pesan menos: el ataque está en los agudos
constexpr float castigo = 0.3f;             // un kick se parece a sí mismo un ciclo después
constexpr float apenas = 0.05f;             // si recorrido no se parece bastante más, se queda donde estaba
constexpr int vueltas = 3;

int dentro (int i, int n)
{
    i %= n;
    return i < 0 ? i + n : i;
}

float energia (Numero x)                    { return std::norm (x); }

Vuelta leer (const juce::AudioBuffer<float>& b)
{
    Vuelta v ((size_t) b.getNumSamples());

    for (size_t i = 0; i < v.size(); ++i)
        v[i] = { b.getSample (0, (int) i), b.getSample (1, (int) i) };

    return v;
}

struct Golpe
{
    int lugar = 0, recorre = 0;             // muestras
};

using Golpes = std::vector<Golpe>;          // los de una pista, en orden

//==============================================================================
// Busca cada golpe en Todo junto por su forma de onda, del más fuerte al más quedito, quitando los que
// ya encontró. En las vueltas que siguen vuelve a buscar cada uno sin los demás.
void buscar (const Vuelta& juntas, const std::vector<Vuelta>& sueltas, std::vector<Golpes>& golpes, double hz)
{
    const auto ms = [hz] (double cuantos) { return juce::roundToInt (cuantos * hz / 1000.0); };
    const auto ataques = [] (const Vuelta& x)
    {
        Vuelta y (x.size());

        for (size_t i = 0; i < x.size(); ++i)
            y[i] = x[i] - graves * x[i > 0 ? i - 1 : x.size() - 1];

        return y;
    };

    struct Buscado
    {
        Golpe* golpe;
        const Vuelta* pista;
        int largo, comparado;               // hasta que acaba de entrar el siguiente de su pista, y lo que se compara
        Vuelta espectro;
        float fuerza = 0.0f, volumen = 0.0f;
    };

    const int n = (int) juntas.size(), tope = ms (topeMs), antes = ms (antesMs);
    const juce::dsp::FFT fft ((int) std::ceil (std::log2 (antes + ms (dentroMs) + 2 * tope)));
    const auto tamano = (size_t) fft.getSize();
    // Entero, uno baja justo mientras sube el que sigue: juntos dan la pista completa.
    const auto orilla = [antes] (int i, int largo, int baja)
    {
        return juce::jlimit (0.0f, 1.0f, juce::jmin ((float) i / (float) antes, (float) (largo - i) / (float) baja));
    };

    auto resto = ataques (juntas);
    Vuelta tramo (tamano), cambio (tamano);
    std::vector<Vuelta> suyos;
    std::vector<Buscado> buscados;

    for (const auto& suelta : sueltas)
        suyos.push_back (ataques (suelta));

    for (size_t p = 0; p < sueltas.size(); ++p)
        for (size_t g = 0; g < golpes[p].size(); ++g)
        {
            const int lugar = golpes[p][g].lugar;
            const int sigue = g + 1 < golpes[p].size() ? golpes[p][g + 1].lugar : golpes[p].front().lugar + n;
            const int despues = juce::jlimit (ms (separadosMs), ms (dentroMs), sigue - lugar - ms (separadosMs));
            const int baja = juce::jmin (ms (8.0), despues / 3);
            Buscado b { &golpes[p][g], &suyos[p], sigue - lugar + antes, antes + despues, Vuelta (tamano) };
            std::fill (tramo.begin(), tramo.end(), Numero());

            for (int i = 0; i < b.comparado; ++i)
            {
                const auto x = suyos[p][(size_t) dentro (lugar - antes + i, n)];
                tramo[(size_t) i] = orilla (i, b.comparado, baja) * x;
                b.fuerza += orilla (i, b.comparado, baja) * orilla (i, b.largo, antes) * energia (x);
            }

            fft.perform (tramo.data(), b.espectro.data(), false);

            if (b.fuerza > 0.0f)
                buscados.push_back (std::move (b));
        }

    std::stable_sort (buscados.begin(), buscados.end(), [] (const Buscado& a, const Buscado& b) { return a.fuerza > b.fuerza; });

    for (int vez = 0; vez < vueltas; ++vez)
        for (auto& b : buscados)
        {
            const int inicio = b.golpe->lugar - antes;
            const auto sumar = [&] (float cuanto)
            {
                int de = dentro (inicio, n), a = dentro (inicio + b.golpe->recorre, n);

                for (int i = 0; i < b.largo; ++i)
                {
                    resto[(size_t) a] += cuanto * orilla (i, b.largo, antes) * (*b.pista)[(size_t) de];
                    a = a + 1 < n ? a + 1 : 0;
                    de = de + 1 < n ? de + 1 : 0;
                }
            };

            sumar (b.volumen);
            std::fill (tramo.begin(), tramo.end(), Numero());

            for (int i = 0; i < b.comparado + 2 * tope; ++i)
                tramo[(size_t) i] = resto[(size_t) dentro (inicio - tope + i, n)];

            fft.perform (tramo.data(), cambio.data(), false);

            for (size_t i = 0; i < tamano; ++i)
                cambio[i] *= std::conj (b.espectro[i]);

            fft.perform (cambio.data(), tramo.data(), true);
            const auto volumen = [&] (int recorrido) { return tramo[(size_t) (recorrido + tope)].real() / b.fuerza; };
            const auto vale = [&] (int recorrido) { return volumen (recorrido) * (1.0f - castigo * (float) std::abs (recorrido) / (float) tope); };
            int mejor = 0;

            for (int i = -tope; i <= tope; ++i)
                if (vale (i) > vale (mejor))
                    mejor = i;

            b.golpe->recorre = volumen (mejor) > juce::jmax (0.0f, volumen (0)) + apenas ? mejor : 0;
            b.volumen = juce::jlimit (0.0f, 2.0f, volumen (b.golpe->recorre));
            sumar (-b.volumen);
        }

    // Si sin mover nada se parecen más a Todo junto, ya venían en su lugar.
    const auto toda = [] (const Vuelta& x)
    {
        return std::accumulate (x.begin(), x.end(), 0.0, [] (double suma, Numero y) { return suma + energia (y); });
    };
    auto quietas = ataques (juntas);

    for (const auto& x : suyos)
        std::transform (quietas.begin(), quietas.end(), x.begin(), quietas.begin(), std::minus<>());

    if (toda (quietas) <= toda (resto))
        for (auto& b : buscados)
            b.golpe->recorre = 0;
}

// Cada golpe con lo suyo. El corte entre dos cae antes del segundo, ya recorrido: ni se asoma dos veces
// ni pierde su ataque.
Vuelta recorrer (const Vuelta& x, const Golpes& golpes, double hz)
{
    const int n = (int) x.size(), cruce = juce::jmax (1, juce::roundToInt (cruceMs * hz / 1000.0));
    const int antes = juce::roundToInt (antesMs * hz / 1000.0), cuantos = (int) golpes.size();
    std::vector<int> cortes;

    for (int g = 0; g < cuantos; ++g)
    {
        const auto& este = golpes[(size_t) g];
        const int corte = este.lugar - antes + juce::jmin (este.recorre, golpes[(size_t) dentro (g - 1, cuantos)].recorre);
        cortes.push_back (g == 0 ? corte : juce::jmax (corte, cortes.back() + cruce));
    }

    Vuelta y (x.size());

    for (int g = 0; g < cuantos; ++g)
    {
        const int fin = g + 1 < cuantos ? cortes[(size_t) g + 1] : cortes.front() + n;
        const int suyo = golpes[(size_t) g].recorre, otro = golpes[(size_t) dentro (g + 1, cuantos)].recorre;

        for (int i = cortes[(size_t) g]; i < fin; ++i)
        {
            const float sube = juce::jlimit (0.0f, 1.0f, (float) (i - fin + cruce + 1) / (float) (cruce + 1));
            y[(size_t) dentro (i, n)] = (1.0f - sube) * x[(size_t) dentro (i - suyo, n)] + sube * x[(size_t) dentro (i - otro, n)];
        }
    }

    return y;
}

//==============================================================================
// Parte la vuelta en ventanas de unos 21 ms, encimadas a la mitad.
class Ventanas
{
public:
    Ventanas (int muestras, double hz)
        : n (muestras), fft (10 + juce::jmax (0, juce::roundToInt (std::log2 (hz / 48000.0)))), tamano (fft.getSize()),
          cuantas ((n + tamano / 2 - 1) / (tamano / 2)), forma ((size_t) tamano), peso ((size_t) n), tramo ((size_t) tamano)
    {
        for (int i = 0; i < tamano; ++i)
            forma[(size_t) i] = std::sin (juce::MathConstants<float>::pi * (float) i / (float) tamano);

        for (int v = 0; v < cuantas; ++v)
            for (int i = 0; i < tamano; ++i)
                peso[lugar (v, i)] += forma[(size_t) i] * forma[(size_t) i];
    }

    void abrir (const Vuelta& x, int ventana, Vuelta& tonos)
    {
        for (int i = 0; i < tamano; ++i)
            tramo[(size_t) i] = forma[(size_t) i] * x[lugar (ventana, i)];

        fft.perform (tramo.data(), tonos.data(), false);
    }

    void cerrar (const Vuelta& tonos, int ventana, Vuelta& x)
    {
        fft.perform (tonos.data(), tramo.data(), true);

        for (int i = 0; i < tamano; ++i)
            x[lugar (ventana, i)] += forma[(size_t) i] / peso[lugar (ventana, i)] * tramo[(size_t) i];
    }

    // Lo que suena en ese tono, sumando los dos lados.
    float fuerza (const Vuelta& tonos, int tono) const
    {
        return 0.5f * (energia (tonos[(size_t) tono]) + energia (tonos[(size_t) dentro (-tono, tamano)]));
    }

    const int n;

private:
    juce::dsp::FFT fft;

public:
    const int tamano, cuantas;

private:
    size_t lugar (int ventana, int i) const
    {
        return (size_t) dentro ((int) ((juce::int64) ventana * n / cuantas) - tamano / 2 + i, n);
    }

    std::vector<float> forma, peso;
    Vuelta tramo;
};

// Cuánto subieron o bajaron los efectos cada tono en cada momento, con todas juntas contra la suma de las
// sueltas. Va suavizado, para que sea lo que hizo un compresor o un ecualizador y no el detalle.
class Cambios
{
public:
    Cambios (Ventanas& ventanas, const Vuelta& juntas, const Vuelta& suma)
        : tonos (ventanas.tamano / 2 + 1), cuantas (ventanas.cuantas)
    {
        const auto a = fuerzas (ventanas, juntas), b = fuerzas (ventanas, suma);
        const float piso = juce::jmax (1.0e-20f, 1.0e-7f * *std::max_element (a.begin(), a.end()));
        cambio.resize (a.size());

        for (size_t i = 0; i < a.size(); ++i)
            cambio[i] = std::sqrt (juce::jlimit (1.0f / 256.0f, 256.0f, (a[i] + piso) / (b[i] + piso)));
    }

    float en (int ventana, int tono) const      { return cambio[(size_t) (ventana * tonos + tono)]; }

private:
    std::vector<float> fuerzas (Ventanas& ventanas, const Vuelta& x) const
    {
        constexpr int lados = 12;
        std::vector<float> parejo ((size_t) (tonos * cuantas)), r (parejo.size());
        Vuelta suyos ((size_t) ventanas.tamano);

        for (int v = 0; v < cuantas; ++v)
        {
            ventanas.abrir (x, v, suyos);
            double suma = 0.0;

            for (int t = -lados; t < lados; ++t)
                suma += ventanas.fuerza (suyos, dentro (t, ventanas.tamano));

            for (int t = 0; t < tonos; ++t)
            {
                suma += ventanas.fuerza (suyos, dentro (t + lados, ventanas.tamano));
                parejo[(size_t) (v * tonos + t)] = (float) (juce::jmax (0.0, suma) / (2 * lados + 1));
                suma -= ventanas.fuerza (suyos, dentro (t - lados, ventanas.tamano));
            }
        }

        for (int v = 0; v < cuantas; ++v)
            for (int t = 0; t < tonos; ++t)
                for (const int cual : { v - 1, v, v + 1 })
                    r[(size_t) (v * tonos + t)] += parejo[(size_t) (dentro (cual, cuantas) * tonos + t)] / 3.0f;

        return r;
    }

    const int tonos, cuantas;
    std::vector<float> cambio;
};
}

//==============================================================================
void reparto::repartir (const juce::AudioBuffer<float>& juntas, const std::vector<Suelta>& sueltas, double hz)
{
    const int n = juntas.getNumSamples();

    if (sueltas.empty() || hz <= 0.0 || n < hz * 0.25)
        return;

    const auto todas = leer (juntas);
    std::vector<Vuelta> pistas;
    std::vector<Golpes> golpes;

    for (const auto& suelta : sueltas)
    {
        jassert (suelta.sonido->getNumSamples() == n);
        pistas.push_back (leer (*suelta.sonido));
        golpes.emplace_back();

        for (const double g : suelta.golpes)
            golpes.back().push_back ({ dentro (juce::roundToInt (g * n), n), 0 });

        std::sort (golpes.back().begin(), golpes.back().end(), [] (const Golpe& a, const Golpe& b) { return a.lugar < b.lugar; });
    }

    buscar (todas, pistas, golpes, hz);
    Vuelta suma ((size_t) n);

    for (size_t p = 0; p < pistas.size(); ++p)
    {
        if (! golpes[p].empty())
            pistas[p] = recorrer (pistas[p], golpes[p], hz);

        std::transform (suma.begin(), suma.end(), pistas[p].begin(), suma.begin(), std::plus<>());
    }

    Ventanas ventanas (n, hz);
    const Cambios cambios (ventanas, todas, suma);
    const auto tamano = (size_t) ventanas.tamano;
    std::vector<Vuelta> tonos (pistas.size(), Vuelta (tamano)), listas (pistas.size(), Vuelta ((size_t) n));
    std::vector<float> fuerzas (pistas.size());
    Vuelta falta (tamano);

    for (int v = 0; v < ventanas.cuantas; ++v)
    {
        ventanas.abrir (todas, v, falta);

        for (size_t p = 0; p < pistas.size(); ++p)
        {
            ventanas.abrir (pistas[p], v, tonos[p]);

            for (int t = 0; t < ventanas.tamano; ++t)
            {
                tonos[p][(size_t) t] *= cambios.en (v, juce::jmin (t, ventanas.tamano - t));
                falta[(size_t) t] -= tonos[p][(size_t) t];
            }
        }

        for (int t = 0; t <= ventanas.tamano / 2; ++t)
        {
            for (size_t p = 0; p < pistas.size(); ++p)
                fuerzas[p] = ventanas.fuerza (tonos[p], t) + 1.0e-20f;

            const float total = std::accumulate (fuerzas.begin(), fuerzas.end(), 0.0f);
            const auto uno = (size_t) t, otro = (size_t) dentro (-t, ventanas.tamano);

            for (size_t p = 0; p < pistas.size(); ++p)
            {
                tonos[p][uno] += fuerzas[p] / total * falta[uno];

                if (otro != uno)
                    tonos[p][otro] += fuerzas[p] / total * falta[otro];
            }
        }

        for (size_t p = 0; p < pistas.size(); ++p)
            ventanas.cerrar (tonos[p], v, listas[p]);
    }

    for (size_t p = 0; p < pistas.size(); ++p)
        for (int i = 0; i < n; ++i)
        {
            sueltas[p].sonido->setSample (0, i, listas[p][(size_t) i].real());
            sueltas[p].sonido->setSample (1, i, listas[p][(size_t) i].imag());
        }
}
