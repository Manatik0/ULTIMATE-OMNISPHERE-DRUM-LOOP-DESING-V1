// Arrastra archivos a FL. El de JUCE entrega siempre los mismos; este los escoge según la ventana
// que hay debajo del mouse, porque el Channel Rack los toca más bajo que el playlist.
#pragma once

#include <juce_events/juce_events.h>

#include <functional>

struct IDataObject;

namespace arrastre
{
// Los que van en esa ventana (un HWND). Se llama desde el hilo del arrastre: que no toque la del plugin.
using Archivos = std::function<juce::StringArray (void* ventana)>;

// Regresa luego luego. Cuando se suelta avisa sobre qué ventana fue, en el hilo de mensajes y ya que
// FL los cargó. Sin ventana: se canceló.
void empezar (Archivos cuales, std::function<void (void* ventana)> alAcabar);

// Lo que FL recibe. Aparte, para probarlo sin mouse.
IDataObject* nuevosDatos (Archivos cuales, std::function<void*()> ventana);
}
