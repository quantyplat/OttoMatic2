<p align="center"><img src="docs/logo.png" alt="Otto Matic 2" width="640"></p>

# Otto Matic 2

A free, fan-made sequel to **Otto Matic**, the 2001 game by Pangea Software: ten new levels for Windows and macOS,
in English, French and Italian.

![Zaffira](docs/screenshot1.jpg)
![The dragon of Smeralda](docs/screenshot2.jpg)
![Rome](docs/screenshot3.jpg)

*[Leggi in italiano](#in-italiano)*

## The story

The Giant Brain has been defeated and the Earth is safe, but some of the humans abducted by the Brain Aliens never came home.
Otto follows their trail to the laboratory planets Zaffira, Rubina, Smeralda, Ambra and Opale, where he finds out that the Giant
Brain had a son, and that he wants revenge.

## Ten levels

1. **Zaffira**: The Hovering Peaks
2. **Rubina**: The Abandoned Lab
3. **Smeralda**: The Emerald Fields
4. **Ambra**: The Shattered Planet
5. **Opale**: The Endless Maze
6. **The Son's Ship**
7. **Opale**: The Crystal Storm
8. **Opale**: The Throne Hall
9. **The Space-Time Tunnel**
10. **The Earth**: Rome

New weapons and tools, among them the boomerang, the emerald bomb, the ring gun and the invincibility bubble; new aliens and bosses;
a filmed prologue that tells what happened in the first game. As always, rescue as many humans as you can before the saucers take them.

## Play

Ready-to-play versions are in the **Releases** section of this page, when available. Download the zip for your computer and unpack it.

- **Windows** (10 or later, 64 bit): open `OttoMatic2.exe`. If SmartScreen stops it, choose *More info*, then *Run anyway*.
- **macOS** (12 or later, Apple silicon and Intel): open `Otto Matic 2.app`. The app isn't notarized by Apple: the first time macOS
  refuses to open it, go to *System Settings → Privacy & Security* and choose *Open Anyway*.

No release for your computer? Build the game: it takes a few minutes, and everything it needs is in this repository.

| | Keyboard | Mouse | Gamepad |
|---|---|---|---|
| Move | arrows or W A S D | | left stick |
| Jump, and again in the air for the jump-jet | space | right button | A |
| Shoot | Ctrl (Windows), Command (Mac) | left button | X |
| Punch, pick up | Alt / Option | middle button | B |
| Change weapon | Shift | wheel | shoulder buttons |
| Pause | Esc | | Start |

The keys can be changed in the settings of the game.

## Build

Download the code with **Code → Download ZIP**, or with `git clone`. Then:

### Windows

1. Install [Visual Studio](https://visualstudio.microsoft.com/) 2022 or later with *Desktop development with C++* (CMake is included),
   and [Python 3](https://www.python.org/).
2. Open *Developer PowerShell for VS*, go to the folder of the game and run `python build.py`
3. The game is `build/Release/OttoMatic2.exe`. Keep it in its folder, together with `Data` and `SDL3.dll`.

### macOS

1. Install Xcode from the App Store, open it once, and install [CMake](https://cmake.org/download/) (or `brew install cmake`).
2. In the Terminal, go to the folder of the game and run `python3 build.py`
3. The game is `build/Release/OttoMatic2.app`.

`build.py --package` also writes a zip to share, in `dist`. Without Python:

    cmake -S . -B build            (on a Mac: cmake -G Xcode -S . -B build)
    cmake --build build --config Release

### On GitHub

In a copy of this repository on GitHub, *Actions → Build → Run workflow* builds both versions, without installing anything.
Pushing a tag such as `v1.0.0` also publishes them as a release.

## What is where

| Folder | Content |
|---|---|
| `src` | source code (C and C++) |
| `Data` | models, maps, pictures, music, sounds, texts (`Data/System/strings.csv`) and the opening film |
| `extern` | libraries: [SDL 3](https://libsdl.org), ready to use for both systems, and [Pomme](https://github.com/jorio/Pomme) |
| `packaging` | icons and other files for the finished program |

The code still contains the logic of the levels of the first game, which the new ones build on. Their maps and models aren't included.

## Credits and license

- **Otto Matic 2**: Giambattista Albora, with the help of Claude to generate textures and code
- **Otto Matic** (2001): Pangea Software. Programming and game design Brian Greenstone, art and game design Duncan Knarr,
  music Aleksander Dimitrijevic
- **Version for modern computers**, on which this game is based: [Iliyas Jorio](https://github.com/jorio/ottomatic)

Like the original material, the game is distributed under the [CC BY-NC-SA 4.0 license](LICENSE.md): you can share and change it,
with credit, under the same license, and not for commercial purposes. Changes from the original: new levels, story, characters,
weapons, scenes, graphics and logo. Music, sounds and part of the graphics and code come from the original game.

Libraries keep their own licenses: SDL (zlib), Pomme (see `extern/Pomme`), PL_MPEG (MIT, `src/Headers/pl_mpeg.h`).

Otto Matic is a trademark of Pangea Software, Inc. © 2001 Pangea Software, Inc. This is a fan project, not made or endorsed by Pangea Software.

## In italiano

**Otto Matic 2** è un seguito gratuito, creato da un appassionato, di Otto Matic (Pangea Software, 2001): dieci nuovi livelli per Windows
e Mac. La lingua si cambia nelle impostazioni.

**La storia:** il Cervello Gigante è stato sconfitto, ma alcuni degli umani rapiti non sono mai tornati a casa. Otto li cerca sui pianeti
laboratorio degli alieni e scopre che il Cervello Gigante aveva un figlio, in cerca di vendetta. Il viaggio finisce a Roma.

**Giocare:** scarica lo zip dalla sezione *Releases*, se presente. Su Windows apri `OttoMatic2.exe` (se compare SmartScreen: *Ulteriori
informazioni → Esegui comunque*). Su Mac apri `Otto Matic 2.app`; se macOS lo blocca, vai in *Impostazioni di Sistema → Privacy e
sicurezza → Apri comunque*.

**Compilare:** su Windows servono Visual Studio (con *Sviluppo di applicazioni desktop con C++*) e Python 3; su Mac servono Xcode e CMake.
Poi, dalla cartella del gioco, `python build.py` (su Mac `python3 build.py`). Il gioco compare in `build/Release`. Tutto il resto è già incluso.
