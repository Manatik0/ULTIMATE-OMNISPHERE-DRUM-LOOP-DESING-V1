#include "Arrastre.h"

#ifndef NOMINMAX
 #define NOMINMAX
#endif
#include <windows.h>
#include <ole2.h>
#include <shlobj.h>

#include <atomic>
#include <cstring>
#include <memory>
#include <string>

namespace
{
template <typename Interfaz>
struct Contado : Interfaz
{
    virtual ~Contado() = default;

    HRESULT STDMETHODCALLTYPE QueryInterface (REFIID id, void** salida) override
    {
        if (salida == nullptr)
            return E_POINTER;

        const bool es = id == __uuidof (IUnknown) || id == __uuidof (Interfaz);
        *salida = es ? static_cast<Interfaz*> (this) : nullptr;

        if (es)
            AddRef();

        return es ? S_OK : E_NOINTERFACE;
    }

    ULONG STDMETHODCALLTYPE AddRef() override       { return ++cuenta; }

    ULONG STDMETHODCALLTYPE Release() override
    {
        const auto quedan = --cuenta;

        if (quedan == 0)
            delete this;

        return quedan;
    }

    std::atomic<ULONG> cuenta { 1 };
};

// La lista de archivos como la espera Windows: uno tras otro, cada uno con su cero, y otro al final.
HGLOBAL comoLista (const juce::StringArray& archivos)
{
    std::wstring nombres;

    for (const auto& archivo : archivos)
        nombres.append (archivo.toWideCharPointer()).push_back (L'\0');

    nombres.push_back (L'\0');
    const auto bytes = nombres.size() * sizeof (wchar_t);
    auto* memoria = GlobalAlloc (GHND, sizeof (DROPFILES) + bytes);

    if (memoria == nullptr)
        return nullptr;

    auto* lista = static_cast<DROPFILES*> (GlobalLock (memoria));
    lista->pFiles = sizeof (DROPFILES);
    lista->fWide = TRUE;
    std::memcpy (lista + 1, nombres.data(), bytes);
    GlobalUnlock (memoria);
    return memoria;
}

struct Datos final : Contado<IDataObject>
{
    Datos (arrastre::Archivos a, std::function<void*()> v) : cuales (std::move (a)), ventana (std::move (v)) {}

    HRESULT STDMETHODCALLTYPE GetData (FORMATETC* pedido, STGMEDIUM* salida) override
    {
        if (salida == nullptr)
            return E_POINTER;

        if (const auto no = QueryGetData (pedido); no != S_OK)
            return no;

        *salida = {};
        salida->tymed = TYMED_HGLOBAL;
        salida->hGlobal = comoLista (cuales (ventana()));
        return salida->hGlobal != nullptr ? S_OK : E_OUTOFMEMORY;
    }

    HRESULT STDMETHODCALLTYPE QueryGetData (FORMATETC* f) override
    {
        if (f == nullptr)
            return E_POINTER;

        return f->cfFormat == CF_HDROP && (f->tymed & TYMED_HGLOBAL) != 0 && f->dwAspect == DVASPECT_CONTENT ? S_OK : DV_E_FORMATETC;
    }

    HRESULT STDMETHODCALLTYPE EnumFormatEtc (DWORD direccion, IEnumFORMATETC** salida) override
    {
        const FORMATETC formato { CF_HDROP, nullptr, DVASPECT_CONTENT, -1, TYMED_HGLOBAL };
        return direccion == DATADIR_GET ? SHCreateStdEnumFmtEtc (1, &formato, salida) : E_NOTIMPL;
    }

    HRESULT STDMETHODCALLTYPE GetCanonicalFormatEtc (FORMATETC*, FORMATETC* salida) override
    {
        if (salida != nullptr)
            salida->ptd = nullptr;

        return E_NOTIMPL;
    }

    HRESULT STDMETHODCALLTYPE GetDataHere (FORMATETC*, STGMEDIUM*) override                 { return DV_E_FORMATETC; }
    HRESULT STDMETHODCALLTYPE SetData (FORMATETC*, STGMEDIUM*, BOOL) override               { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE DAdvise (FORMATETC*, DWORD, IAdviseSink*, DWORD*) override    { return OLE_E_ADVISENOTSUPPORTED; }
    HRESULT STDMETHODCALLTYPE DUnadvise (DWORD) override                                    { return OLE_E_ADVISENOTSUPPORTED; }
    HRESULT STDMETHODCALLTYPE EnumDAdvise (IEnumSTATDATA**) override                        { return OLE_E_ADVISENOTSUPPORTED; }

    const arrastre::Archivos cuales;
    const std::function<void*()> ventana;
};

struct Mouse
{
    // Ya que se soltó, el mouse puede irse a otro lado mientras FL los carga.
    HWND ventana() const        { return soltado ? donde : debajo(); }
    void soltar()               { donde = debajo(); soltado = true; }

    // El lugar del mensaje, no el de ahora: el mouse no se detiene a esperar.
    static HWND debajo()
    {
        const auto lugar = GetMessagePos();
        return WindowFromPoint ({ (SHORT) LOWORD (lugar), (SHORT) HIWORD (lugar) });
    }

    HWND donde = nullptr;
    bool soltado = false;
};

struct Fuente final : Contado<IDropSource>
{
    explicit Fuente (std::shared_ptr<Mouse> m) : mouse (std::move (m)) {}

    HRESULT STDMETHODCALLTYPE QueryContinueDrag (BOOL escape, DWORD teclas) override
    {
        if (escape)
            return DRAGDROP_S_CANCEL;

        if ((teclas & (MK_LBUTTON | MK_RBUTTON)) != 0)
            return S_OK;

        mouse->soltar();
        return DRAGDROP_S_DROP;
    }

    HRESULT STDMETHODCALLTYPE GiveFeedback (DWORD) override      { return DRAGDROP_S_USEDEFAULTCURSORS; }

    const std::shared_ptr<Mouse> mouse;
};

struct Trabajo
{
    arrastre::Archivos cuales;
    std::function<void (void*)> alAcabar;
    HMODULE nuestro = nullptr;
    DWORD delMouse = GetCurrentThreadId();      // el hilo de la ventana donde se apretó el botón
};

// En su propio hilo, como el de JUCE: así FL sigue andando mientras se arrastra.
DWORD WINAPI correr (void* dato)
{
    HMODULE nuestro = nullptr;

    {
        const std::unique_ptr<Trabajo> trabajo (static_cast<Trabajo*> (dato));
        nuestro = trabajo->nuestro;
        void* donde = nullptr;

        // Los hilos de JUCE hacen esto al nacer. Sin ello, el mouse le sigue llegando nada más a la
        // ventana donde se apretó: el arrastre no se entera de que lo soltaron y nunca acaba.
        const bool conMouse = AttachThreadInput (trabajo->delMouse, GetCurrentThreadId(), TRUE) != 0;

        if (SUCCEEDED (OleInitialize (nullptr)))
        {
            const auto mouse = std::make_shared<Mouse>();
            auto* datos = arrastre::nuevosDatos (std::move (trabajo->cuales), [mouse] { return mouse->ventana(); });
            auto* fuente = new Fuente (mouse);
            DWORD efecto = DROPEFFECT_NONE;

            if (DoDragDrop (datos, fuente, DROPEFFECT_COPY, &efecto) == DRAGDROP_S_DROP)
                donde = mouse->ventana();

            fuente->Release();
            datos->Release();
            OleUninitialize();
        }

        if (conMouse)
            AttachThreadInput (trabajo->delMouse, GetCurrentThreadId(), FALSE);

        juce::MessageManager::callAsync ([avisar = std::move (trabajo->alAcabar), donde] { avisar (donde); });
    }

    FreeLibraryAndExitThread (nuestro, 0);
}
}

IDataObject* arrastre::nuevosDatos (Archivos cuales, std::function<void*()> ventana)
{
    return new Datos (std::move (cuales), std::move (ventana));
}

void arrastre::empezar (Archivos cuales, std::function<void (void*)> alAcabar)
{
    auto trabajo = std::make_unique<Trabajo>();
    trabajo->cuales = std::move (cuales);
    trabajo->alAcabar = std::move (alAcabar);

    // Con esto Windows no descarga el plugin mientras el hilo siga vivo.
    if (! GetModuleHandleExW (GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS, reinterpret_cast<LPCWSTR> (&correr), &trabajo->nuestro))
        return;

    if (auto* hilo = CreateThread (nullptr, 0, correr, trabajo.get(), 0, nullptr); hilo != nullptr)
    {
        trabajo.release();
        CloseHandle (hilo);
    }
    else
    {
        FreeLibrary (trabajo->nuestro);
    }
}
