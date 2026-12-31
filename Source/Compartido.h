// Lo que comparten el plugin de la batería y los de audio que van en el Mixer. Son dos archivos
// distintos cargados en el mismo programa, así que se encuentran por el nombre de esta memoria.
// Empieza en ceros (lo garantiza Windows) y se maneja con atómicos, sin candados. Cada quien
// tiene la suya abierta: si FL quita a uno, a los demás no se les va.
#pragma once

#include <atomic>
#include <cstdint>
#include <string>

#ifndef NOMINMAX
 #define NOMINMAX
#endif
#include <windows.h>

namespace compartido
{
constexpr int numCanales = 8;
// Antes o después de los efectos del canal. El del Master oye lo que sale al final, con los efectos
// de todos los buses, y es uno solo.
enum Punto { limpio, conEfectos, numPuntos, enElMaster = numPuntos };
constexpr int elMaster = numCanales * enElMaster;
constexpr int numLugares = elMaster + 1;
constexpr int muestrasMaximas = 1 << 21;
constexpr double negrasPorCompas = 4.0;

struct Lugar
{
    std::atomic<std::uint32_t> dueno;       // 0 = libre
    std::atomic<std::uint32_t> vivo;        // sube con cada bloque: si no se mueve, FL no lo usa
    std::atomic<std::uint32_t> terminada;   // la última captura que acabó
    std::atomic<std::uint32_t> cortes;      // FL brincó o cambió de tempo a media captura
    std::atomic<std::int32_t> cabe, muestras;
    std::atomic<double> hz, bpm;
    char nombre[128];                       // el canal del Mixer, según FL. Solo en el hilo de la ventana
};

struct Todo
{
    std::atomic<std::uint32_t> siguiente;   // para darle un número a cada quien
    std::atomic<std::uint32_t> capturador;  // qué plugin de batería está capturando; 0 = ninguno
    std::atomic<std::uint32_t> orden;       // la captura pedida
    std::atomic<std::uint32_t> armada;      // cuando es igual a orden, arranca donde empieza el patrón
    std::atomic<std::int32_t> compases;
    std::atomic<std::int32_t> faltan;       // al armarse, milésimas de negra para que empiece el patrón
    Lugar lugares[numLugares];
};

static_assert (std::atomic<double>::is_always_lock_free && std::atomic<std::uint32_t>::is_always_lock_free, "sin candados");

class Memoria
{
public:
    Memoria()
    {
        const auto nombre = L"Local\\OmniDrumAudio-2-" + std::to_wstring (GetCurrentProcessId());
        todo = static_cast<Todo*> (abrir (nombre, sizeof (Todo), 0, mapaDeTodo));
        // Del audio solo se reserva el lugar; la memoria se aparta al capturar.
        audio = static_cast<float*> (abrir (nombre + L"-audio", bytesPorCanal * 2 * numLugares, SEC_RESERVE, mapaDeAudio));
    }

    ~Memoria()
    {
        if (todo != nullptr)        UnmapViewOfFile (todo);
        if (audio != nullptr)       UnmapViewOfFile (audio);
        if (mapaDeTodo != nullptr)  CloseHandle (mapaDeTodo);
        if (mapaDeAudio != nullptr) CloseHandle (mapaDeAudio);
    }

    Memoria (const Memoria&) = delete;
    Memoria& operator= (const Memoria&) = delete;

    bool sirve() const                              { return todo != nullptr && audio != nullptr; }
    float* canal (int lugar, int cual) const        { return audio + (std::size_t) (lugar * 2 + cual) * muestrasMaximas; }

    // No se llama desde el hilo de audio.
    bool apartar (int lugar, int muestras) const
    {
        for (int c = 0; c < 2; ++c)
            if (VirtualAlloc (canal (lugar, c), (std::size_t) muestras * sizeof (float), MEM_COMMIT, PAGE_READWRITE) == nullptr)
                return false;

        return true;
    }

    Todo* todo = nullptr;

private:
    static constexpr std::uint64_t bytesPorCanal = (std::uint64_t) muestrasMaximas * sizeof (float);

    static void* abrir (const std::wstring& nombre, std::uint64_t bytes, DWORD modo, HANDLE& mapa)
    {
        mapa = CreateFileMappingW (INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE | modo,
                                   (DWORD) (bytes >> 32), (DWORD) (bytes & 0xffffffffu), nombre.c_str());
        return mapa == nullptr ? nullptr : MapViewOfFile (mapa, FILE_MAP_ALL_ACCESS, 0, 0, (SIZE_T) bytes);
    }

    float* audio = nullptr;
    HANDLE mapaDeTodo = nullptr, mapaDeAudio = nullptr;
};
}
