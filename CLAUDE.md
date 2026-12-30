# Ultimate Omni Drum Design: secuenciador de batería para FL Studio

Se llama **Ultimate Omni Drum Design** (decidido por Manuel el 30 de diciembre de 2026). "Ocho" fue el nombre provisional y se queda solo por dentro: la carpeta, el código, los programas de prueba, `PLUGIN_CODE` y la etiqueta "Ocho" del estado guardado. No cambies esa etiqueta ni los códigos, porque los proyectos guardados perderían sus patrones.

**Para Claude Code:** si este texto te llegó pegado en el chat, crea la carpeta `%USERPROFILE%\source\repos\ocho`, guárdalo ahí completo como `CLAUDE.md` y trabaja desde esa carpeta. Después pasa la sección "Patrones por género" a `Resources/generos.json` y bórrala de aquí. Empieza por la fase 1.

Habla con Manuel en español y en corto. Cuando necesites algo de él (un permiso, un clic en FL, que escuche si suena), dale el paso exacto y espera su respuesta.

## Qué vamos a hacer

Un plugin VST3 para FL Studio en Windows. Es una cuadrícula de pasos como la del Channel Rack, con 8 pistas. No hace sonido: manda MIDI a **un solo Omnisphere**, cada pista por su propio canal, del 1 al 8. Cada parte de Omnisphere trae un sonido de batería.

Hoy Manuel usa un MIDI Out por cada sonido y el Channel Rack se le llena. Con esto le quedan dos canales: el plugin y el Omnisphere.

## Acordado con Manuel

- 8 pistas hacia un solo Omnisphere, sin canales MIDI Out.
- Pistas de fábrica, con nombres en inglés y en este orden (confirmado el 30 de diciembre de 2026): 1 Kick, 2 Snare, 3 Clap, 4 Closed Hat, 5 Open Hat, 6 Tom, 7 Crash, 8 Ride. El nombre y el tipo se pueden cambiar, porque sus sets no siempre traen los mismos sonidos.
- En `generos.json` los sonidos van en español: Bombo = Kick, Tarola = Snare, Hat cerrado = Closed Hat, Hat abierto = Open Hat. Percusión no tiene pista de fábrica (la usan Drill, House, Cumbia y Afrobeats): al cargar esos géneros, avísale. Ningún género usa Ride.
- Varios patrones dentro del plugin (A, B, C, D...). Se brinca de uno a otro con un clic y se guardan con el proyecto de FL.
- Biblioteca: guarda un patrón que le gustó y lo carga en otra rola.
- En el playlist decide cuándo toca cada patrón.
- Swing por pista, para que el hat vaya arrastrado y el bombo derecho.
- Fuerza por golpe y una perilla "Humano".
- Probabilidad por golpe: que a veces suene y a veces no.
- Botón de fill: un redoble al final del compás.
- El hi-hat varía de fuerza solo, sin clips de automatización.
- Botón para borrar toda la cuadrícula de una vez.
- Botón "Nuevo ritmo", como el Playbeat 4: cada clic inventa otro patrón acorde al género escogido. Sin género escogido, toma uno al azar.
- Candado por pista: con él cerrado, ni "Nuevo ritmo" ni un género le cambian golpes, swing o dinámica, ni "Nuevos sonidos" su sonido, y el patrón conserva sus compases. Vale para todas las letras y se guarda con el proyecto. "Borrar todo", la biblioteca y la edición a mano no lo toman en cuenta.
- Sonidos de Omnisphere desde el plugin (30 de diciembre de 2026): él escoge librerías (siempre salen las 22), cada pista tiene flechas para probar sus sonidos y "Nuevos sonidos" le cambia el sonido a las pistas sin candado, todos de una misma librería. El Match de Omnisphere no se puede pedir desde fuera: lo parecido es la librería.
- Instrumento por pista: siguen siendo 8 y cada una se cambia con clic en su dibujo (también Shaker, Percusión, Bajo, Efecto u Otro). El bajo toca una sola nota por pista y dura hasta su siguiente golpe, máximo un tiempo. Ni los géneros ni "Nuevo ritmo" tocan los golpes de Shaker, Bajo, Efecto y Otro.
- Librerías sin batería (30 de diciembre de 2026): se usan en una pista con el instrumento Otro, que toma todo lo que no es batería, bajo ni efecto corto (voces, teclas, pads, texturas...).
- Modo en vivo con su Akai MPK Mini 3 (30 de diciembre de 2026): un pad por pista, que suena al pegarle, y con **Grabar** cae en la cuadrícula mientras el loop da vueltas. Lo arma por capas: primero el bajo, luego un kick, luego unos claps.
- Canal del Mixer por pista (30 de diciembre de 2026): el número a la derecha de cada pista dice por cuál sale y con un clic se cambia. Varias pueden compartir uno, por ejemplo hats y platillos. Solo eso: los buses y los envíos los pone él en el Mixer y el plugin no los toca.
- Fuera de esta versión: sonidos propios y arrastrar patrones al piano roll.

## Supuestos

No los ha confirmado. Pregúntale cuando llegues a cada uno.

- 8 espacios de patrón, de la A a la H, de 1, 2 o 4 compases de 4/4, en pasos de 1/16.
- Todas mandan la nota 60 (C5 en FL), el tono original del sonido. Se puede cambiar por pista.
- La nota de Otro dura hasta su siguiente golpe, máximo un compás: los pads y las voces tardan en entrar.
- Trae 15 géneros como patrones base (en `Resources/generos.json`).
- Los pads de fábrica son las notas 36 a 43 (el banco A del MPK); **Pads** los asigna tocándolos y se guardan con el proyecto. Grabar solo agrega: el golpe va al paso más cercano con su fuerza y, si ya había uno, cambia solo la fuerza. El candado no lo impide y Deshacer quita la última vuelta de una pista. Grabar no se guarda: el proyecto abre con él apagado.
- Dos modos:
  - **Libre**, el de fábrica: con Play suena el patrón que está en pantalla.
  - **Canción**: solo suena mientras hay una nota en el piano roll del plugin, y la nota escoge el patrón: C5 toca el A, C#5 el B, D5 el C y así hasta G5, que toca el H. Cada nota arranca el patrón desde el paso 1 y, si dura más, da vueltas. Así cada sección de la rola es un patrón de FL en el playlist.

```
[A][B][C][D][E][F][G][H]    Género v    FILL    Humano (o)    Libre / Canción
1 Kick         # . . .  # . . .  # . . .  # . . .    M   Swing (o)   Dinámica v
2 Snare        . . . #  . . # .  . . . #  . . # .    M   Swing (o)   Dinámica v
4 Closed Hat   # . # .  # . # .  # . # .  # . # .    M   Swing (o)   Dinámica v
Clic: prende o apaga. Arrastrar: pinta. Clic derecho: fuerza, probabilidad y redoble.
```

## Cómo se conecta en FL

1. El plugin va en el Channel Rack como instrumento. En su ventana, ajustes del wrapper > **Settings** > MIDI > **Output port**: un número que no usen sus MIDI Out de ahora, por ejemplo 20.
2. En la ventana de Omnisphere, el mismo lugar, **Input port**: el mismo número.
3. En Omnisphere las partes 1 a 8 ya escuchan los canales 1 a 8 de fábrica. Live Mode y Stack Mode van apagados, porque con ellos todas las partes responden a un solo canal.
4. Para mezclar cada sonido aparte: en el wrapper de Omnisphere, **Processing** > **Auto map outputs**, una vez por plantilla. FL pone sus 8 salidas (OUT A a H) en canales seguidos del Mixer, a partir del de Omnisphere. De fábrica todas las partes salen por OUT A; el plugin las reparte al picar "Ya la abrí" y cada pista escoge entre esos 8 canales.
5. Así quedó en `prueba 888 - Omni Drum.flp` (30 de diciembre de 2026): Omnisphere en la pista 1 del Mixer y, con Auto map outputs, OUT A a H en las pistas 1 a 8. Snare y Clap van a BusCajas (10); los dos hats, Crash y Ride a BusPlatos (11); Kick, Tom y los dos buses a BATERIA (12), y esa al Master.

FL busca los plugins por nombre y ruta, no por su código: si cambia el nombre del `.vst3`, los proyectos guardados dicen que falta, aunque se vuelva a buscar. No lo cambies otra vez.

## Su PC (revisada el 30 de diciembre de 2026)

- Sí están: Git, Omnisphere en VST3, FL Studio 2025 y FL Studio 2026. Pregúntale en cuál FL trabaja y prueba en ese.
- **No aparece el compilador de C++.** Tiene Visual Studio Code y el Visual Studio Installer, pero las carpetas de Visual Studio 2019 y 2022 están vacías y faltan los archivos del SDK de Windows. Confírmalo con `vswhere` y, con su permiso, instala Visual Studio Community (pesa varios GB y pide administrador):

```powershell
& "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
winget install --id Microsoft.VisualStudio.2022.Community --override "--passive --add Microsoft.VisualStudio.Workload.NativeDesktop --includeRecommended"
```

- CMake tampoco aparece, pero viene con lo anterior: `<Visual Studio>\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe`.

## Herramientas

C++17, **JUCE 9.0.7** (versión fija), CMake 3.22 o más nuevo y Visual Studio 2022 o 2026. Compila en Windows, no dentro de WSL.

```powershell
git clone --depth 1 --branch 9.0.7 https://github.com/juce-framework/JUCE JUCE   # y JUCE/ en .gitignore
cmake -B build
cmake --build build --config Release --parallel
# queda en build\Ocho_artefacts\Release\VST3\Ultimate Omni Drum Design.vst3
```

`CMakeLists.txt` de arranque:

```cmake
cmake_minimum_required(VERSION 3.22)
project(Ocho VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_subdirectory(JUCE)

juce_add_plugin(Ocho
    COMPANY_NAME "Manuel"
    PLUGIN_MANUFACTURER_CODE Mnel
    PLUGIN_CODE Ocho
    PRODUCT_NAME "Ultimate Omni Drum Design"
    FORMATS VST3 Standalone
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT TRUE
    IS_MIDI_EFFECT FALSE
    VST3_CATEGORIES Instrument Drum
    COPY_PLUGIN_AFTER_BUILD FALSE)

target_sources(Ocho PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

target_compile_definitions(Ocho PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(Ocho
    PRIVATE juce::juce_audio_utils
    PUBLIC juce::juce_recommended_config_flags
           juce::juce_recommended_warning_flags)
```

- Con este archivo ya se compiló un plugin mínimo (JUCE 9.0.7, en Linux). En un host de prueba sacó notas por los canales 1 a 8, con los mismos golpes en bloques de 1 a 2048 muestras y sin notas colgadas. Ya corre en Windows y en FL Studio 2026: el 30 de diciembre de 2026 Manuel confirmó de oído los 8 sonidos y que la batería cae junto con el Fruit Kick.
- `IS_SYNTH TRUE` e `IS_MIDI_EFFECT FALSE` van así a propósito: en VST3 no existe el "efecto MIDI" y marcarlo da problemas.
- No cambies nunca `PLUGIN_CODE` ni `PLUGIN_MANUFACTURER_CODE`: los proyectos guardados dejarían de encontrar el plugin.
- `COPY_PLUGIN_AFTER_BUILD` va en FALSE porque `C:\Program Files\Common Files\VST3` pide administrador. Haz un `instalar.ps1` que pida el permiso y copie ahí el `.vst3`, con FL cerrado, porque Windows bloquea el archivo mientras está cargado. La primera vez, en FL: Options > File settings > Manage plugins > Find installed plugins, con Verify plugins marcado.
- Antes de usar una función de JUCE, mira su `.h` en `JUCE/modules` y `JUCE/BREAKING_CHANGES.md`. Cambian entre versiones: por ejemplo, `AudioPluginFormatManager::addDefaultFormats()` ya no existe.
- Licencia: JUCE es gratis (Starter) mientras Manuel gane menos de 20,000 dólares en 12 meses con lo que haga con él. Si lo vende y pasa de eso, necesita licencia comercial o publicar el código con AGPLv3. Recuérdaselo antes de que lo venda.

## Arquitectura

- `Source/Motor.h`: el secuenciador, **sin nada de JUCE**. Recibe patrón, ajustes, semilla y un rango de tiempo `[inicio, fin)` en negras (ppq), y regresa los golpes que caen ahí, con swing, humano, probabilidad y redobles ya aplicados.
- `Source/PluginProcessor`: lee la posición de FL con `getPlayHead()->getPosition()`, llama al motor y escribe las notas en el `MidiBuffer`, pista N por el canal N, cada una en su muestra. El audio sale en silencio.
- `Source/PluginEditor`: la ventana. `Source/Dibujos.h`: el dibujo de cada instrumento.
- `Source/Sonidos`: lee las librerías de Omnisphere y hace la lista de sonidos. Nada de esto va en el hilo de audio.
- `Tests/`: pruebas del motor y un host de consola que carga el VST3 ya compilado.

Motor:
- El azar sale de un hash de semilla + pista + número de paso, no de un generador con estado. Así da lo mismo cómo corte FL los bloques.
- Los golpes se buscan por su tiempo **final**. En cada bloque revisa también 2 pasos antes y 1 después, porque el swing, el humano y los tresillos los mueven.
- Un golpe tocado a mano entra con `Reproductor::golpear`, partiendo el bloque en su muestra. Al grabarlo, `AjustesPista::saltar` calla ese paso en esa vuelta: si se adelantó tantito, sonaría dos veces.
- Si el bloque empieza donde acabó el anterior (menos de 1.5 muestras de diferencia), sigue desde ese fin. Si brincó (loop, Stop, clic en otra parte), apaga las notas y arranca de ahí.
- Toda nota que se prende se apaga: al cumplir su largo, con Stop, en el loop y al cambiar de patrón.

`processBlock`:
- Sin memoria dinámica, candados, archivos ni mensajes a consola.
- FL cambia el tamaño del bloque en cada llamada y puede bajar a 1 muestra. Avanza el tiempo con las muestras de esa llamada, nunca con el tamaño de `prepareToPlay`.
- Quita del `MidiBuffer` las notas que entran. Son pads o escogen patrón, y no deben llegarle a Omnisphere. Los pads se reconocen por su nota, no por su canal; en modo Canción, de C5 a G5 siempre escogen patrón.
- Lo grabado sale por una cola sin candados y un `Timer` del procesador lo escribe en la cuadrícula, aunque la ventana esté cerrada.
- La cuadrícula se edita mientras suena: guarda cada paso empacado en un `std::atomic<uint32_t>` (prendido, fuerza, probabilidad, redoble).

Guardado:
- Las perillas son parámetros (`AudioProcessorValueTreeState`) para poder automatizarlas en FL: patrón, modo, humano, fill y, por pista, swing, dinámica y mute.
- Los pasos van en `getStateInformation` con número de versión. Al editar la cuadrícula avisa con `updateHostDisplay (ChangeDetails().withNonParameterStateChanged (true))`.
- Biblioteca: un JSON por patrón en `Documentos\Ultimate Omni Drum Design\Patrones`, a la vista. Guarda también el swing y la dinámica de cada pista, y al cargar busca la pista por su tipo.

## Groove

Mismas fórmulas del script de piano roll que se le hizo en diciembre. `s` es el número de paso, desde 0.

- Swing, 0 a 60: atrasa los pasos con `s % 2 == 1` un `swing/100 × 0.5` de paso. No aplica a redobles.
- Humano, 0 a 100: mueve cada golpe hasta ±0.06 de paso y su fuerza hasta ±0.15. El primer paso no se adelanta.
- Dinámica por pista, multiplica la fuerza. De fábrica: Acentos en hats, rim y percusión (Rebote en Trap y Drill) y Plana en lo demás.
  - Plana: 1.
  - Acentos: 1.0 si `s % 4 == 0`, 0.8 si `s % 2 == 0`, 0.6 en los demás.
  - Ola: sube de 0.5 a 1.0 en 4 pasos y baja en otros 4.
  - Humana: al azar entre 0.6 y 1.0.
  - Rebote: 1.0, 0.6, 0.8, 0.55 y repite. Dentro de un redoble va subiendo: `0.55 + 0.45 × golpe/total`.
- Fuerza final entre 0.08 y 1.0. Largo de nota: 0.5 de paso, y 0.3 en redobles.
- Fill: en los últimos 4 pasos del compás, tarola y tom tocan todos los pasos con fuerza 0.55, 0.70, 0.85 y 1.0, y el hat cerrado se calla. Se apaga solo. Si se pica ya dentro de esos 4 pasos, cae en el compás siguiente.

## Sonidos de Omnisphere

Medido con Omnisphere 3.0.1 y comprobado dentro de FL Studio 2026 el 30 de diciembre de 2026: las órdenes pasan por el puerto también en Stop y la lista regresa al abrir el proyecto.

- Omnisphere cambia el sonido de una parte cuando recibe una nota que tiene asignada en MIDI Learn. El plugin escribe esa lista en `C:\ProgramData\Spectrasonics\STEAM\Omnisphere\Settings Library\Presets\MIDI Learn\Ultimate Omni Drum Design.midiLrn` y Manuel la abre una vez por proyecto: clic derecho en una parte vacía de Omnisphere > MIDI Learn and Automation > Load Template. Reemplaza las asignaciones que hubiera y se guarda con el proyecto.
- Las órdenes son las notas de los canales 9 a 16, donde ninguna parte escucha: caben 1,024 sonidos. En el archivo `Ch` y `PN` (la parte) cuentan desde 0 y manda `PN`, no el canal.
- Si la nota se prende y se apaga en la misma muestra, Omnisphere no obedece. Por eso se apaga en otro bloque.
- Los nombres se escriben igual que en sus archivos `.db`: `&`, `<`, `>`, `"` y `'` van con su número (`&#62;`). Algunos acaban en espacio.
- Con `n` sonidos en la lista, FL se detiene unos `0.4 + 2.9e-6 × n²` segundos al abrir el proyecto.
- De Otro (y de Bajo) hay cientos por librería: salen hasta 512 en total si escoge pocas y 128 de cada una si escoge muchas, repartidos entre sus grupos (`gruposDeOtro`). Quedan fuera los que traen su propio ritmo (carpetas con "BPM", unos 5,000) y los 12 "Pseudo Kits".
- Una lista distinta ocupa otros lugares, pero con más de 512 sonidos se enciman, y la que Omnisphere sigue trayendo le pondría a otra pista un sonido equivocado. Por eso, desde que se hace una lista distinta hasta que él pica "Ya la abrí", el plugin no manda órdenes.
- Omnisphere a veces enseña el nombre que el sonido trae por dentro (`#Plopmelk Snare`) y no el del archivo (`AV │ Plopmelk Snare`). Es el mismo.
- Muchos sonidos vienen con el mismo nombre en varias librerías (256 entre Analog Vibes y Electronic Production) y solo cambian de volumen o ajustes. Para "Nuevos sonidos" son el mismo.
- La salida de cada parte (`out0` a `out7`; 0 es OUT A y 7 es OUT H) se cambia con un control de la misma lista: canal 16, controles 102 a 109. Lleva una tabla de 8 renglones, porque sin ella la parte N no baja de la salida N. `CapCC` es el valor MIDI desde el que cuenta el renglón y `CapV` los bits del float `(salida + 0.5) / 50` en hexadecimal. Con notas no sirve: al soltarlas, la parte regresa a OUT A.
- Las salidas se mandan al picar "Ya la abrí" y al escoger un canal, nunca al abrir el proyecto: Omnisphere ya las trae. Cambiar de sonido no las mueve. Las listas hechas antes de esto no traen los controles y hay que hacerlas otra vez.
- El plugin no puede saber en qué canal del Mixer está Omnisphere. Enseña del 1 al 8 y, si está en otro, se le dice en el menú del número.
- FL cierra la ventana del plugin al abrir la de Omnisphere. Por eso, si falta abrir la lista, los pasos salen solos al volver.
- El plugin no sabe qué sonido trae Omnisphere hasta que él pone uno.
- `motor::Tipo` se guarda como número: los instrumentos nuevos van al final.

## Cosas de FL que hay que cuidar

- En modo Pattern, FL da vueltas al largo de su propio patrón y la posición regresa al inicio. Un patrón nuestro de 2 compases debe oírse completo aunque el de FL dure 1. En modo Libre, toma de FL la posición dentro del compás y cuenta los compases desde el Play. Compruébalo en FL.
- Si en FL está apagada la opción "Play truncated notes" (Audio settings, sección Mixer), una nota que empezó antes de donde se le dio Play no se manda. En modo Canción eso deja callada la batería al arrancar a media sección. Se arregla prendiendo esa opción o con una nota por vuelta del patrón.
- FL le manda los pads al canal escogido en el Channel Rack. Para que siempre le lleguen al plugin: clic derecho en su canal > **Receive notes from** > el controlador. Se graba con el botón del plugin y no con el de FL: ese apunta los pads en el piano roll y sonarían dos veces.
- Patcher puede llamar a `process()` antes de activar el plugin (lo dice el código de JUCE). Deja todo listo desde el constructor.

## Fases

No pases a la siguiente sin probar la anterior. Haz un commit al cerrar cada una.

1. **Preparar la PC.** Compilador, JUCE y que el `CMakeLists.txt` de arriba compile con un plugin vacío. Pregúntale qué 8 sonidos usa, en qué orden, y si le gusta el nombre.
2. **Prueba de fuego.** Sin cuadrícula: con Play, una nota por tiempo, primero el canal 1, luego el 2, hasta el 8. Manuel pone 8 sonidos distintos en Omnisphere. Pasa si oye los 8 en orden, se callan con Stop y no suenan atrasados contra un kick puesto en el Channel Rack.
3. **Motor**, con sus pruebas.
4. **Cuadrícula**: prender, pintar, fuerza por golpe y el paso que suena iluminado.
5. **Patrones** A a H, guardado en el proyecto y modos Libre y Canción.
6. **Groove**: swing, humano, dinámica, probabilidad, redobles, fill y géneros.
7. **Biblioteca** y pulido.

Si la fase 2 falla, confirma puertos y canales y prueba el plugin en el AudioPluginHost de JUCE (`JUCE/extras`), para saber si el problema es nuestro o de FL. Hay antecedentes de los dos lados: Scaler en VST3 no sacaba MIDI en FL 20, y bartMidiRingsVST3 (JUCE 8, septiembre de 2026) sí manda varios canales desde FL, según su autor. Plan B: que nuestro plugin cargue Omnisphere por dentro (`JUCE_PLUGINHOST_VST3=1`) y le mande las notas directo. Es más trabajo, así que pregúntale antes.

## Cómo comprobar tu trabajo sin FL

- Motor: el mismo patrón da los mismos golpes con bloques de 1, 37, 64, 480, 2048 y tamaños al azar, y cada nota prendida tiene su apagada.
- VST3: el host de consola carga el archivo, simula Play y confirma notas por los canales 1 a 8.
- `pluginval --strictness-level 5 <ruta del .vst3>` pasa sin errores (github.com/Tracktion/pluginval).
- Que suene, que el groove se sienta bien y que no haya retraso solo lo confirma Manuel oyendo en FL. No lo des por hecho.
