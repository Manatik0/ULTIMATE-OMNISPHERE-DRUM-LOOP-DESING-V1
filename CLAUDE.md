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
- Botón "Nuevo ritmo", como el Playbeat 4: cada clic inventa otro patrón acorde al género escogido. Sin género escogido, toma uno al azar. Cambia todas las pistas sin candado: Open Hat, Tom, Crash y Ride entran aunque el género no los traiga.
- Perilla **Complicado**, de 0 a 100: qué tan cargado sale "Nuevo ritmo". En 0 salen los golpes básicos, en 50 como lo trae el género y en 100 con redobles, golpes suaves y cruzados. Doble clic regresa a 50.
- Candado por pista: con él cerrado, ni "Nuevo ritmo" ni un género le cambian golpes, swing o dinámica, ni "Nuevos sonidos" su sonido, y el patrón conserva sus compases. Vale para todas las letras y se guarda con el proyecto. "Borrar todo", la biblioteca y la edición a mano no lo toman en cuenta.
- Sonidos de Omnisphere desde el plugin (30 de diciembre de 2026): abre vacío, también desde la plantilla. Él nada más escoge librerías (siempre salen las 22) y pica "Nuevos sonidos": pone sonidos al azar solo de esas en las pistas sin candado, y en cada clic el kit sale de una misma librería. Las flechas de cada pista también usan solo las escogidas. Una rola guardada abre con lo que tenía. El Match de Omnisphere no se puede pedir desde fuera: lo parecido es la librería.
- Instrumento por pista: siguen siendo 8 y cada una se cambia con clic en su dibujo (también Shaker, Percusión, Bajo, Efecto u Otro). El bajo toca una sola nota por pista y dura hasta su siguiente golpe, máximo un tiempo. Ni los géneros ni "Nuevo ritmo" tocan los golpes de Shaker, Bajo, Efecto y Otro.
- Librerías sin batería (30 de diciembre de 2026): se usan en una pista con el instrumento Otro, que toma todo lo que no es batería, bajo ni efecto corto (voces, teclas, pads, texturas...).
- Modo en vivo con su Akai MPK Mini 3 (30 de diciembre de 2026): un pad por pista, que suena al pegarle, y con **Grabar** cae en la cuadrícula mientras el loop da vueltas. Lo arma por capas: primero el bajo, luego un kick, luego unos claps. Los 8 sonidos van en un solo banco de pads. Los tocó todos y dijo que suenan a tiempo y caen donde los toca.
- Canal del Mixer por pista (30 de diciembre de 2026): el número a la derecha de cada pista dice por cuál sale y con un clic se cambia. Varias pueden compartir uno, por ejemplo hats y platillos. Solo eso: los buses y los envíos los pone él en el Mixer y el plugin no los toca. En una plantilla que no es la nuestra salen todas juntas, por el canal que él le ponga a Omnisphere.
- Plantilla de FL (30 de diciembre de 2026): cada rola nueva empieza lista para hacer ritmo, sin librerías ni sonidos puestos. La pista 8 es Bajo y no Ride, y trae 8 patrones de FL, "Batería A" a "Batería H", para armar la rola en el playlist con el plugin en Canción.
- En cualquier otra plantilla (30 de diciembre de 2026): se agregan Omnisphere y el plugin juntos, ya conectados, y también abre vacío. Escoge librerías, "Nuevos sonidos" y listo.
- Loop al playlist como audio y no como MIDI, limpio o con efectos (31 de diciembre de 2026): botón **Audio** del plugin. Con Play en modo Libre, **Capturar** guarda una vuelta completa del patrón, y se arrastra al playlist una pista, **Todas, cada una en su track** o **Todo junto en un solo audio**. Necesita el efecto **Omni Drum Audio** en el Mixer (ver "Audio al playlist"): basta uno, y el plugin graba cada sonido solo, uno tras otro (lo pidió el 31 de diciembre de 2026 para no meter tantos). Con uno en cada canal los graba todos a la vez.
- El audio debe sonar igual que el plugin en vivo, caiga donde caiga (31 de diciembre de 2026): lo capturado en su bus le sonaba apagado. Quiere que suene igual, no un aviso que le diga dónde soltarlo. Para eso Omni Drum Audio va en el **Master**.
- Capas (31 de diciembre de 2026): una pista que no se use en un patrón puede volverse capa de otra y pegar junto con ella, para que el bombo o la tarola peguen más. Tiene su sonido, su **Fuerza** y su **Afinación**. Usa una de las 8 pistas, no otro Omnisphere. Es por patrón, porque él no ocupa todos los sonidos en cada uno.
- Fuera de esta versión: sonidos propios y arrastrar patrones al piano roll.

## Supuestos

No los ha confirmado. Pregúntale cuando llegues a cada uno.

- 8 espacios de patrón, de la A a la H, de 1, 2 o 4 compases de 4/4, en pasos de 1/16.
- Todas mandan la nota 60 (C5 en FL), el tono original del sonido. Se puede cambiar por pista.
- La nota de Otro dura hasta su siguiente golpe, máximo un compás: los pads y las voces tardan en entrar.
- Trae 15 géneros como patrones base (en `Resources/generos.json`).
- Los pads de fábrica son las notas 36 a 43 (el banco A del MPK); **Pads** los asigna tocándolos y se guardan con el proyecto. Grabar solo agrega: el golpe va al paso más cercano con su fuerza y, si ya había uno, cambia solo la fuerza. El candado no lo impide y Deshacer quita la última vuelta de una pista. Grabar no se guarda: el proyecto abre con él apagado. Si un pad manda dos golpes en el mismo paso y la misma vuelta, se queda el más fuerte.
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
4. Para mezclar cada sonido aparte: en el wrapper de Omnisphere, **Processing** > **Auto map outputs**, una vez por plantilla. FL pone sus 8 salidas (OUT A a H) en canales seguidos del Mixer, a partir del de Omnisphere. De fábrica todas las partes salen por OUT A; el plugin las reparte al picar "Ya la abrí" y cada pista escoge entre esos 8 canales. Las salidas no siguen al canal: si Omnisphere cambia de canal del Mixer, hay que picar otra vez Auto map outputs. FL no crea canales para las que no caben y las deja en "---", que es el canal de Omnisphere.
5. Así quedó en `prueba 888 - Omni Drum.flp` (30 de diciembre de 2026): Omnisphere en la pista 1 del Mixer y, con Auto map outputs, OUT A a H en las pistas 1 a 8. Snare y Clap van a BusCajas (10); los dos hats, Crash y Ride a BusPlatos (11); Kick, Tom y los dos buses a BATERIA (12), y esa al Master.

FL busca los plugins por nombre y ruta, no por su código: si cambia el nombre del `.vst3`, los proyectos guardados dicen que falta, aunque se vuelva a buscar. No lo cambies otra vez.

## Plantilla de FL

Se abre con **Archivo > Nuevo desde plantilla > Ultimate Omni Drum Design** y está en `Documentos\Image-Line\FL Studio\Projects\Templates\Ultimate Omni Drum Design`. Hecha y probada en FL Studio 2026 el 30 de diciembre de 2026.

- Desde el 31 de diciembre de 2026 los canales 1 a 8 del Mixer traen dos Omni Drum Audio: **Limpio** en la ranura 1 y **Con efectos** en la 10. Los efectos van en medio, de la 2 a la 9. El Master no trae uno, así que ahí los audios no llevan lo que se ponga en los buses. Manuel decidió que se queda así (31 de diciembre de 2026): si en una rola le hace falta, lo agrega él.
- Trae solo dos canales, Omnisphere y el plugin, por el puerto 4; la lista de las 22 librerías ya abierta, con 1,024 sonidos; ninguna librería escogida ni sonido puesto, así que el plugin abre en "Escoge tus librerías"; las partes de Omnisphere con su sonido de fábrica, callado (con su capa A apagada) hasta que se escoge otro; los canales 1 a 8 del Mixer con los buses del punto 5 (el Bajo va directo al Master); y la cuadrícula vacía. La rola sale sin nombre y no pide abrir la lista.
- "Batería A" a "Batería H" son los patrones 1 a 8 de FL: una nota de 4 compases cada uno, de C5 a G5. El 9 queda a la vista, vacío.
- Los pads van siempre al plugin y las teclas al canal escogido: en el canal del plugin, **Recibe notas de** > MPK mini 3 > Canal 10. FL apunta el controlador por su lugar en la lista y no por su nombre: si conecta otro, revísalo.
- `python Tests/plantilla.py "<plantilla.flp>"` la revisa sin tocarla, y ahí se ve cómo se lee un `.flp`.
- Para cambiarla: rola nueva desde ella, el cambio y **Archivo > Guardar como plantilla...** con otro nombre, porque FL no deja repetirlo. Se revisa, se copia ese `.flp` sobre `Ultimate Omni Drum Design.flp` (con respaldo) y se borra la carpeta provisional. Después de guardar, FL sigue trabajando sobre la plantilla: no le des Guardar.
- El `.flp` lleva por dentro el nombre de su licencia de FL: no va a Git ni se publica.

## En cualquier otra plantilla

En el **+** del Channel Rack hay dos canales ya conectados entre ellos: **Omnisphere para batería** y **Ultimate Omni Drum Design**. Probados en FL Studio 2026 el 30 de diciembre de 2026, en una rola nueva de su plantilla Manuel-Serum-Omni.

- Traen lo mismo que la plantilla: el puerto 4, la lista de las 22 librerías ya abierta, las partes calladas y **Recibe notas de** el MPK. Sus otras plantillas y rolas usan los puertos 1, 2, 10 y 11, así que el 4 no estorba. Los dos canales van por el mismo puerto: en una rola que ya los trae no se agregan otra vez.
- Todo sale junto, por el canal del Mixer que él le ponga a Omnisphere, para no caer sobre los suyos: Manuel-Serum-Omni tiene 16 canales y no hay 8 libres seguidos. En la columna Mixer el plugin enseña un guion hasta que se le dice en cuál está. Para separar una pista, se le escoge otro canal y luego Auto map outputs.
- Son dos `.fst` en `Documentos\Image-Line\FL Studio\Presets\Plugin database\Generators`: el canal completo, guardado por FL desde la plantilla y con las salidas cambiadas. El del plugin tomó el lugar del favorito que FL hizo el 30 de diciembre de 2026, que está respaldado en las notas. No llevan la licencia de FL.
- FL les pone el nombre del archivo y los manda al Master. Lee esa carpeta al abrirse; con FL abierto, al abrir y cerrar el Browser.
- Si cambia algo de lo que trae la plantilla (las pistas, la lista o el puerto), hay que hacerlos de nuevo: en las notas, `plantilla-de-fl\sueltos.py`.

## Audio al playlist

Medido en FL Studio 2026 el 31 de diciembre de 2026.

- Un instrumento del Channel Rack no recibe audio. Por eso hay un segundo plugin, **Omni Drum Audio** (`Source/Puente`, código `OdAu`, que tampoco se cambia): un efecto que deja pasar el sonido igual y se lo pasa al del rack por memoria compartida dentro de FL (`Source/Compartido.h`). `Source/Captura` junta la vuelta y escribe los `.wav`.
- **Va en el Master.** Ahí oye la batería con los efectos de todos los buses, y sus audios son los de **Con efectos**. Se reconoce solo por el nombre del canal y es uno por rola. Va antes de un limitador final: en su rola entra en la ranura 2 y se sube con **Subir**.
- Por el Master pasa toda la rola: primero graba una vuelta con la batería callada y, si suena otra cosa (otro canal, el metrónomo), avisa y no graba. A la segunda le cree.
- En un canal o en un bus toma su lugar solo: el primero es **Limpio** y el segundo del mismo canal, **Con efectos**. Sin uno en el Master, los audios no traen lo de los buses que siguen.
- Con uno en el Master, o con uno solo en un bus (`Captura::deUnaEnUna`), va por turnos: una pista a la vez, solo las que tienen golpes y no están en **M**, y al final todas para **Todo junto**. Entre una y otra deja 3 segundos para que se apague la cola. En su rola son unos 9 segundos por pista. Si le da Stop o FL brinca, repite solo ese turno; si cambia de patrón, avisa y no guarda. Con dos canales o más, y ninguno en el Master, graba todo de una vez.
- **Las sueltas suman exactamente Todo junto.** Grabadas solas no daban lo mismo: con Humano o probabilidad cada turno era otra vuelta; en FL cada golpe cae de 0 a 8 ms después de su paso, distinto cada vez; y los efectos no reaccionan igual a una pista sola que a todas (el Pro-Q 4 de BATERÍA trae 9 bandas dinámicas). Ahora todos los turnos repiten la misma vuelta (`Ajustes::repite`) y, al acabar, `Source/Reparto` pone cada golpe donde cayó en Todo junto y reparte lo que falte entre las pistas que suenan en ese momento y ese tono. Tarda menos de un segundo, en su propio hilo (`Captura::igualando`). Una pista suelta se oye como suena dentro del ritmo, no como si tocara sola.
- Los 0 a 8 ms no son de Omnisphere: solo, empieza de 0 a 10 muestras después de la nota. Es algo del camino dentro de FL (el puerto MIDI o la posición que FL le da al Mixer); no se separó cuál.
- Cuando los efectos tardan, FL le da al Mixer una posición atrasada (200 ms en su rola). Por eso el plugin dice cuánto falta para que empiece el patrón (`Todo::faltan`) y Omni Drum Audio espera hasta ahí.
- **Suena igual en el playlist y en el Channel Rack.** En el playlist un audio suena a su volumen exacto; en el Channel Rack y en el Mixer FL lo vuelve sampler y lo toca 8.19 dB más bajo. Ahí recibe una copia con ese volumen de regreso, de la subcarpeta `Para el Channel Rack`. El arrastre es nuestro (`Source/Arrastre`) porque el de JUCE entrega siempre los mismos archivos: este los escoge según la ventana que haya debajo del mouse. Su hilo se engancha al de la ventana con `AttachThreadInput`; sin eso no se entera de que se soltó el mouse y nunca acaba. Lo que se arrastra desde la carpeta no pasa por el plugin.
- Los de **Con efectos** se quedan en el Master, donde FL los pone: en otro canal pasarían dos veces por los mismos efectos. Los de **Limpio** se mandan a su canal.
- Comprobado con una copia de su rola y la versión instalada: sueltas o Todo junto, en el playlist o en el Channel Rack, 0.03 dB de volumen y hasta 0.4 dB por zona contra su plugin en vivo, lo mismo que cambia su loop de una vuelta a otra. Las sueltas sumadas contra Todo junto, -137 dB, también con uno solo en el Master y 64 golpes en 7 pistas. Manuel lo confirmó el 31 de diciembre de 2026: "Sí, suena igual".
- Los audios van en `Documentos\Ultimate Omni Drum Design\Audio`, una carpeta por captura y solo lo que se arrastra. Son de 32 bits flotante: no recortan. El proyecto de FL usa esos archivos: si se borran, los clips se quedan mudos.
- Con los 16 de la plantilla: las 8 pistas a la vez, largo exacto, limpio y con efectos alineados, también con un efecto que atrasa (Maximus, 0.15 ms de diferencia). Ese mismo día Manuel lo oyó y dijo que suenan bien.
- En Libre el plugin toca con cada Play, encima del audio soltado: Manuel oyó "las 8 pistas" con solo el clip del Kick (31 de diciembre de 2026). Pidió que se calle solo: al soltar en el playlist pasa a **Canción** (`callarPorElAudio`) y **Libre** lo regresa. En el Channel Rack sigue en Libre y dice, junto al mouse, que falta picarle al paso 1. `Captura::dondeCayo` reconoce las ventanas por su nombre interno, visto en FL Studio 2026: `TStepSeqForm` es el Channel Rack, `TFXForm` el Mixer y `TEventEditForm` el playlist; en cualquier otra no cambia nada.
- Arrastrado con el mouse en su FL, con una copia: en el Channel Rack y en el Mixer queda como canal del rack (en el Mixer, ya mandado a ese canal); en el playlist queda como clip; en el fondo de FL no cae nada. En el nombre de un track FL pregunta qué hacer: con **Clips de audio** queda en ese track. Cancelar con Escape no se probó en FL.
- Al soltar, el playlist queda al frente y tapa el plugin: F5 lo esconde, o en la flecha de la ventana del plugin, **Desacoplado**. El Channel Rack se queda en el grupo "Audio": arriba se regresa a **Todos**.

## Su MPK Mini 3

Medido en el aparato el 30 de diciembre de 2026.

- Los pads van por el canal MIDI 10 y las teclas por el 1.
- En los programas 1, 2, 3, 5 y 6 el banco A manda las notas 36 a 43 en orden: son los pads de fábrica del plugin. En el 4 (FLStudio20) salen revueltas. Manuel usa el 1.
- Se cambia dejando apretado **PROG SELECT** y tocando el pad con ese número.
- El mensaje `F0 47 7F 49 66 00 01 <programa> F7` solo pregunta. El que lleva `64` en lugar de `66` escribe el programa: no se manda sin su permiso.
- FL le sube la fuerza a los pads antes de dársela al plugin: 29 de 127 llega como 0.78 y 67 como 0.97.

## Su PC (revisada el 30 de diciembre de 2026)

- Sí están: Git, Omnisphere en VST3, FL Studio 2025 y FL Studio 2026. Trabaja en FL Studio 2026, en español: prueba en ese.
- El compilador ya está: Visual Studio Community 2022, puesto el 30 de diciembre de 2026. Si faltara, confírmalo con `vswhere` y, con su permiso, instálalo (pesa varios GB y pide administrador):

```powershell
& "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
winget install --id Microsoft.VisualStudio.2022.Community --override "--passive --add Microsoft.VisualStudio.Workload.NativeDesktop --includeRecommended"
```

- CMake viene con él: `<Visual Studio>\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe`.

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
- La ventana se dibuja por software (`setCurrentRenderingEngine (0)` en `OchoEditor::parentHierarchyChanged`) y no con la tarjeta de video, que es lo de fábrica en JUCE: Manuel vio que de repente se quedaba transparente en FL (31 de diciembre de 2026). No se pudo repetir fuera de FL; ese mismo día, con el arreglo instalado, dijo que ya quedó todo bien. Por software pintar cuesta más: mientras suena solo se repintan las dos columnas de la luz (`Cuadricula::moverLuz`, 1.7 ms contra 31 de la cuadrícula entera), y por eso la cuadrícula es opaca y pinta su propio fondo.
- Antes de usar una función de JUCE, mira su `.h` en `JUCE/modules` y `JUCE/BREAKING_CHANGES.md`. Cambian entre versiones: por ejemplo, `AudioPluginFormatManager::addDefaultFormats()` ya no existe.
- Licencia: JUCE es gratis (Starter) mientras Manuel gane menos de 20,000 dólares en 12 meses con lo que haga con él. Si lo vende y pasa de eso, necesita licencia comercial o publicar el código con AGPLv3. Recuérdaselo antes de que lo venda.

## Arquitectura

- `Source/Motor.h`: el secuenciador, **sin nada de JUCE**. Recibe patrón, ajustes, semilla y un rango de tiempo `[inicio, fin)` en negras (ppq), y regresa los golpes que caen ahí, con swing, humano, probabilidad y redobles ya aplicados.
- `Source/PluginProcessor`: lee la posición de FL con `getPlayHead()->getPosition()`, llama al motor y escribe las notas en el `MidiBuffer`, pista N por el canal N, cada una en su muestra. El audio sale en silencio.
- `Source/PluginEditor`: la ventana. `Source/Dibujos.h`: el dibujo de cada instrumento.
- `Source/Captura`, `Source/Puente`, `Source/Compartido.h`, `Source/Reparto` (que las sueltas sumen Todo junto) y `Source/Arrastre`: el audio al playlist. `instalar.ps1` instala los dos plugins.
- `Source/Sonidos`: lee las librerías de Omnisphere y hace la lista de sonidos. Nada de esto va en el hilo de audio.
- `Tests/`: pruebas del motor y un host de consola que carga el VST3 ya compilado.

Motor:
- El azar sale de un hash de semilla + pista + número de paso, no de un generador con estado. Así da lo mismo cómo corte FL los bloques.
- Los golpes se buscan por su tiempo **final**. En cada bloque revisa también 2 pasos antes y 1 después, porque el swing, el humano y los tresillos los mueven.
- Un golpe tocado a mano entra con `Reproductor::golpear`, partiendo el bloque en su muestra. Al grabarlo, `AjustesPista::saltar` calla ese paso en esa vuelta: si se adelantó tantito, sonaría dos veces.
- Si el bloque empieza donde acabó el anterior (menos de 1.5 muestras de diferencia), sigue desde ese fin. Si brincó (loop, Stop, clic en otra parte), apaga las notas y arranca de ahí.
- Toda nota que se prende se apaga: al cumplir su largo, con Stop, en el loop y al cambiar de patrón.

Capas (`motor::Capa`, una por pista en cada `Patron`):
- La capa sigue en todo a su pista: golpes, swing, dinámica, humano, probabilidad, redobles y fill, con el mismo azar. Suyos son el sonido, el largo de la nota, la fuerza (por ciento de la del golpe) y la afinación (se suma a su nota). Su propio swing y dinámica no cuentan mientras es capa.
- Sus golpes de antes se quedan guardados sin sonar y ni los géneros ni "Nuevo ritmo" los tocan. Si un género le da golpes a ella y a su pista ninguno, pasan a su pista (`respetarCapas`).
- Una capa no lleva otra encima. **M** en la pista calla a las dos; en la capa, solo a ella. Al capturar una por una, `AjustesPista::fuera` calla a las demás sin callar a la capa que se graba.
- El pad de la pista toca las dos; el de la capa, solo la suya, y no graba golpes.
- Se guardan en el proyecto (`capas` en cada `Patron`) y en la biblioteca. "Borrar todo" no las quita.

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
- STEAM puede estar en otro disco. El plugin usa la carpeta escogida a mano, si todavía sirve; si no, la de fábrica; si no, adonde lleve el acceso directo `STEAM` que haya en su lugar (`sonidos::buscarCarpeta`). Si no aparece, el panel de librerías ofrece **Buscar la carpeta STEAM** y la apunta en `%APPDATA%\Ultimate Omni Drum Design\Omnisphere.txt`: es de la PC y no de la rola. Probado con carpetas de prueba, no con un Omnisphere movido de verdad.
- Las órdenes son las notas de los canales 9 a 16, donde ninguna parte escucha: caben 1,024 sonidos. En el archivo `Ch` y `PN` (la parte) cuentan desde 0 y manda `PN`, no el canal.
- Si la nota se prende y se apaga en la misma muestra, Omnisphere no obedece. Tampoco si lo que se apaga ahí mismo, después, es otra nota con ese número en cualquier canal: 0 de 25; una muestra más tarde, o apagada antes, 25 de 25. Pasaba al cambiar sonidos mientras sonaba el Bajo. Por eso las órdenes se apagan en otro bloque, al principio, y se prenden al final (`prenderOrdenes`).
- Los nombres se escriben igual que en sus archivos `.db`: `&`, `<`, `>`, `"` y `'` van con su número (`&#62;`). Algunos acaban en espacio.
- Con `n` sonidos en la lista, FL se detiene unos `0.4 + 2.9e-6 × n²` segundos al abrir el proyecto. Se midió fuera de FL: con 1,024 da 3.4, y en FL la plantilla se detuvo 2.
- La lista trae los sonidos de todas las librerías (`Lista::completa`), así que escoger otras no obliga a abrir otra: con Ride son 711 y con Bajo en la 8 se llena, 1,024. Si no caben, ceden las pistas que traen más (Bajo y Otro), por turnos entre las librerías. De Otro hay 25 mil: esas pistas solo traen las librerías escogidas, repartidas entre sus grupos (`gruposDeOtro`), y agregar una sí pide abrir la lista nueva, igual que cambiarle el instrumento a una pista o usar una librería instalada después.
- Las listas de antes solo traen las librerías que él había escogido y siguen sirviendo. Si escoge otra, el plugin dice cuál falta y pide abrir la nueva.
- Quedan fuera los que traen su propio ritmo (carpetas con "BPM", unos 5,000) y los 12 "Pseudo Kits".
- Una lista distinta ocupa otros lugares, pero con más de 512 sonidos se enciman, y la que Omnisphere sigue trayendo le pondría a otra pista un sonido equivocado. Por eso, desde que se hace una lista distinta hasta que él pica "Ya la abrí", el plugin no manda órdenes.
- Omnisphere a veces enseña el nombre que el sonido trae por dentro (`#Plopmelk Snare`) y no el del archivo (`AV │ Plopmelk Snare`). Es el mismo.
- Muchos sonidos vienen con el mismo nombre en varias librerías (256 entre Analog Vibes y Electronic Production) y solo cambian de volumen o ajustes. En la lista van una vez, el de la primera librería por nombre, y `Sonido::tambien` dice en cuáles otras viene. Por eso Omnisphere puede enseñarlo con el prefijo de otra librería.
- La salida de cada parte (`out0` a `out7`; 0 es OUT A y 7 es OUT H) se cambia con un control de la misma lista: canal 16, controles 102 a 109. Lleva una tabla de 8 renglones, porque sin ella la parte N no baja de la salida N. `CapCC` es el valor MIDI desde el que cuenta el renglón y `CapV` los bits del float `(salida + 0.5) / 50` en hexadecimal. Con notas no sirve: al soltarlas, la parte regresa a OUT A.
- Las salidas se mandan al picar "Ya la abrí" y al escoger un canal, nunca al abrir el proyecto: Omnisphere ya las trae. Cambiar de sonido no las mueve. Las listas hechas antes de esto no traen los controles y hay que hacerlas otra vez.
- El plugin no puede saber en qué canal del Mixer está Omnisphere. Enseña del 1 al 8 y, si está en otro, se le dice en el menú del número. Con `canalDeOmnisphere` en 0 no lo sabe y enseña un guion: así vienen los canales para otras plantillas.
- FL cierra la ventana del plugin al abrir la de Omnisphere. Por eso, si falta abrir la lista, los pasos salen solos al volver.
- Si a Omnisphere le entra una nota mientras abre la lista, a veces la corta: los sonidos que seguían no entran y **Nuevos sonidos** ya no cambia esas pistas (en `mexclando` quedaron 290 de 1,024). Por eso el plugin se queda callado mientras se ven los pasos y vuelve solo 2 segundos después de que Omnisphere la leyó, también con la ventana cerrada (`callar`, `vigilarLista`). Si la abre por su cuenta con el ritmo sonando, el plugin lo nota y pide abrirla otra vez. Con el Omnisphere de verdad: sin esto se cortó 12 de 72 veces y con esto 0 de 36. Las teclas del MPK van directo a Omnisphere y el plugin no las puede callar.
- El plugin nota solo si Omnisphere ya abrió la lista: la hora de lectura del archivo queda más de 2 segundos después de la de escritura. Si pica "Ya la abrí" antes de eso, avisa y se queda en los pasos; a la segunda le cree. Cualquier programa que lea el archivo cuenta, también el `ls` de Git Bash en esa carpeta: las horas se ven con `os.stat` de Python.
- Para ver qué lista trae de verdad: clic derecho en Omnisphere > MIDI Learn and Automation > Show Current Assignments, que escribe `%LOCALAPPDATA%\Spectrasonics\MidiLearnReport.html`. También va escrita dentro del `.flp`, entre `<MIDIlearn2>` y `</MIDIlearn2>`.
- Quedan fuera de la lista los sonidos con su arpegiador prendido (589 de 30,417; lo dice `ArpOnOff` al principio de cada uno en su `.db`) y 35 que no se oyen, o casi, con un golpe corto (15 nombres, en `seCalla`). Quedan 29,793. Las listas hechas antes de 673b7e6 los siguen ofreciendo.
- En Otro hay sonidos que no suenan en C5, la nota que manda el plugin: `EL │ Clubbing Children Choir` ahí es silencio total, y en C4 y C6 sí suena (medido en FL el 31 de diciembre de 2026). De los 25 mil de Otro no se ha medido cuántos son así. Mientras, se cambia en el menú de la pista, **Nota que manda**.
- Un Omnisphere recién puesto trae 8 partes "Default", que sí suenan, y todas salen por OUT A.
- Al abrir su ventana, el Omnisphere de Manuel avisa "Magnification cannot exceed the size of the monitor". Le pasa también en sus rolas de antes: se quita con **Aceptar** y no es del plugin.
- El plugin no sabe qué sonido trae Omnisphere hasta que él pone uno. Al cambiar el instrumento de una pista, Omnisphere se queda con el que traía hasta que se escoge otro.
- `motor::Tipo` se guarda como número: los instrumentos nuevos van al final.

## Cosas de FL que hay que cuidar

- En modo Pattern, FL da vueltas al largo de su propio patrón y la posición regresa al inicio. Un patrón nuestro de 2 compases debe oírse completo aunque el de FL dure 1. En modo Libre, toma de FL la posición dentro del compás y cuenta los compases desde el Play. Compruébalo en FL.
- Si en FL está apagada la opción "Play truncated notes" (Audio settings, sección Mixer), una nota que empezó antes de donde se le dio Play no se manda. En modo Canción eso deja callada la batería al arrancar a media sección. Se arregla prendiendo esa opción o con una nota por vuelta del patrón.
- FL le manda los pads al canal escogido en el Channel Rack. Para que siempre le lleguen al plugin: clic derecho en su canal > **Receive notes from** > el controlador. Se graba con el botón del plugin y no con el de FL: ese apunta los pads en el piano roll y sonarían dos veces.
- Manuel tiene prendido **Auto close** (Audio settings): si otra ventana queda al frente, FL se pausa y se calla, con todo y pads. Cuando él pruebe algo, FL va al frente y las preguntas se hacen al final.
- Un clic en la ventana de un plugin escoge su canal en el Channel Rack, y las teclas se van con él.
- Al guardar una rola nueva, FL le propone la carpeta Templates (ya la traía así). Lo que se guarda ahí sale también en la lista de plantillas.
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
- `Tests/plantilla.py` revisa la plantilla de FL.
- FL de verdad, sin usar la pantalla de Manuel: `FL64.exe /R /Ewav "<rola.flp>"`, lanzado en un escritorio aparte, saca el audio de una rola y se cierra solo (18 s con su rola completa y Omnisphere). Así se compara el plugin en vivo contra los audios del playlist. Solo con una copia y con FL cerrado; deja la copia en los recientes del Browser. Los programas están en las notas, en `fl-escondido`.
- También escondido, `capturar_escondido.py` hace una captura completa en FL: abre una copia, pica los botones del plugin y le da Play, con el Master de la copia en 0 para que no suene.
- `OchoProcesador <carpeta> <parte>` corre una de sus 9 partes, y se pueden lanzar a la vez en la misma carpeta. Sin el número corre todas menos la 7, el arrastre de verdad, que solo va en un escritorio escondido (`probar.sh` lo hace). `OchoHost` usa el `estado.bin` que deja la parte 3.
- Si regresas un archivo de `Source` con `cp -p`, dale `touch`: con la fecha vieja no se vuelve a compilar y el plugin se queda con lo de antes.
- Hay programas que conectan el plugin con el Omnisphere de verdad sin abrir FL, uno que lee lo que el plugin guardó en un `.flp` y los que armaron la plantilla y los dos canales del **+**, con sus respaldos. Están, con su `LEEME.md`, en `C:\Users\MI PC\AppData\Local\Claude-Data\claude_pzs8sxrjxfjjc\side-session-notes\local_f3eb775b-3785-41a2-8041-9b482285ae7e\medir-omnisphere`.
- Que suene, que el groove se sienta bien y que no haya retraso solo lo confirma Manuel oyendo en FL. No lo des por hecho.
