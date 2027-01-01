# Ultimate Omni Drum Design

A drum designer for FL Studio that connects to **Omnisphere 3** and makes it much easier to build beats with Omnisphere's own sounds.

It is a VST3 step sequencer with 8 tracks. It makes no sound by itself: it plays a single Omnisphere, one part per track. Pick your libraries, press a button, and you get a new drum kit to work with.

![Plugin window](docs/window.png)

> The plugin window is in Spanish for now. Help with an English version is welcome.

## What it does

- **8 drum tracks, one Omnisphere.** No need for a separate MIDI Out channel for every sound.
- **New sounds in one click** (*Nuevos sonidos*): random drum sounds taken only from the Omnisphere libraries you choose. Arrows on each track browse them one by one.
- **New rhythm in one click** (*Nuevo ritmo*): writes a new pattern based on 15 genres, with a knob for how busy it gets.
- **Layers:** a track can hit together with another one, such as a clap on top of the snare, with its own strength and tuning.
- **Groove:** swing and dynamics per track, humanize, and velocity, probability and rolls per step.
- **8 patterns (A to H)** per project, and a library to reuse patterns in other songs.
- **Live pads:** play and record the tracks from a MIDI controller.
- **Audio to the playlist:** capture the loop and drag it into FL Studio as audio, using the included *Omni Drum Audio* effect.

## What you need

- Windows
- FL Studio (tested on FL Studio 2026)
- Omnisphere 3 (tested on 3.0.1). Omnisphere and its sounds are **not** included.

## Install

There is no ready-made download yet, so you have to build it. You need Git, CMake 3.22 or newer, and Visual Studio 2022 with the C++ desktop tools.

```powershell
git clone https://github.com/Manatik0/ULTIMATE-OMNISPHERE-DRUM-LOOP-DESING-V1.git
cd ULTIMATE-OMNISPHERE-DRUM-LOOP-DESING-V1
git clone --depth 1 --branch 9.0.7 https://github.com/juce-framework/JUCE JUCE
cmake -B build
cmake --build build --config Release --parallel
powershell -ExecutionPolicy Bypass -File .\instalar.ps1
```

Close FL Studio before the last step. It asks for administrator permission and copies both plugins to the VST3 folder. Then, in FL Studio, open the plugin manager and scan for installed plugins.

## Connect it to Omnisphere

1. Add **Omnisphere** and **Ultimate Omni Drum Design** to the Channel Rack.
2. In the plugin's wrapper settings, set the MIDI **Output port** to a number you are not using, for example 20.
3. In Omnisphere's wrapper settings, set the MIDI **Input port** to the same number.
4. In Omnisphere, leave Live Mode and Stack Mode off.
5. In the plugin, click *Escoge tus librerías*, choose your libraries and follow the steps on screen. If you moved Omnisphere's STEAM folder and your libraries do not show up, click *Buscar la carpeta STEAM* and choose it. Once per project, they ask you to load a MIDI Learn template in Omnisphere.
6. Press *Nuevos sonidos*, then *Nuevo ritmo*, and hit Play.

## Questions, ideas and help

Questions, bug reports and ideas are all welcome. Please [open an issue](https://github.com/Manatik0/ULTIMATE-OMNISPHERE-DRUM-LOOP-DESING-V1/issues), in English or Spanish. For a bug, include your FL Studio and Omnisphere versions and what you did before it happened.

Want to help improve it? Open an issue to say what you would like to work on, or send a pull request.

## License

Copyright (C) 2026 Manatik0. Released under the [GNU Affero General Public License v3.0](LICENSE). You can use it, change it and share it. If you distribute a modified version, you must share its source code under the same license.

Built with [JUCE](https://juce.com).

---

This is an independent project. It is not affiliated with or endorsed by Spectrasonics or Image-Line. Omnisphere and FL Studio are trademarks of their respective owners.
