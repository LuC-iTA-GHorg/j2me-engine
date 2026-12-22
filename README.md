# j2me-engine – a from-scratch J2ME runtime in C and SDL2

A runtime for Java ME (J2ME) games, written from scratch in portable C11 on top of SDL2, for modern 64-bit
Windows. It does not interpret Java: a **bytecode-to-C translator** converts the classes of a game to C at
build time, and the runtime provides the libraries the game calls. No emulator, no virtual machine, no JVM.

> **You need your own copy of the original games.** This repository contains **no game data, no original
> code and no original assets**, and no code of any game. See [NOTICE.md](NOTICE.md).

## Status

**In development.** `j2c` translates a whole MIDlet JAR; the output builds without warnings at `/W4` (MSVC) and
`-Wall -Wextra` (GCC), and the test classes in `port\tests\` print the same output as `java`. Graphics, keys and mouse
([docs/LCDUI.md](docs/LCDUI.md)), MIDI sound ([docs/AUDIO.md](docs/AUDIO.md)), record stores and `DeviceControl`
([docs/RMS.md](docs/RMS.md)) and M3G 3D ([docs/M3G.md](docs/M3G.md)) work. The first game is *Tower Bloxx*
(`tower-bloxx-j2me-port`); the engine is meant for other MIDP 2.0 games too.

## What it provides

| Area | Content |
|---|---|
| Translator (`port\tools\`) | Java bytecode of a game JAR to C: methods, fields, exceptions, switch tables |
| Java runtime | objects, arrays, `String`, `StringBuffer`, `Vector`, `Hashtable`, `Random`, exceptions |
| MIDP 2.0 `lcdui` | `Canvas`, `GameCanvas`, Nokia `FullCanvas` and `DirectGraphics`, `Graphics`, `Image` (PNG), `Font`, `Command`, `Form` (not drawn), keys |
| Generic Connection Framework, WMA | no network: `Connector.open` always throws `ConnectionNotFoundException` |
| M3G (JSR-184) | file loader and a software renderer on top of SDL2 |
| MMAPI | MIDI playback with a SoundFont (TinySoundFont) |
| RMS | record stores kept in files |
| Device extras | vibration (no-op), `com.nokia.mid.ui` helpers |

## Requirements

- Windows 10 or 11, 64-bit, and git.
- About 100 MB of free space for the portable build tools (GCC, SDL2), downloaded only on request.
  Alternatively Visual Studio 2022 (or its Build Tools) with the C++ and CMake components: `build.bat msvc`.
- A JDK (17 or newer) only to run the tests in `port\tests\` (`JAVA_HOME`, or `tools\setup_tools.bat test`).

## Building

```bat
git clone https://github.com/LuC-iTA-GHorg/j2me-engine.git
cd j2me-engine
build.bat
```

The first time, `tools\setup_tools.bat` lists what it will download (w64devkit with GCC, CMake and Ninja; SDL2; the
SoundFont; `tsf.h`) with the URL, size and SHA-256 of every file, asks for confirmation and checks each hash before
unpacking. Everything goes into `tools\` (`tsf.h` into `port\third_party\`), all ignored by git; nothing is installed on
the system. With no `-Only`, it also offers the FreeJ2ME-Plus emulator (group `compare`, only to compare behaviour): it
is a nightly whose hash changes at every build, so its entry needs a manual update.

`build.bat` builds the translator `j2c` and the runtime into `build\engine\` and runs the tests. Options: `debug`,
`clean`, `msvc`; after switching between `msvc` and GCC run `build.bat clean` first.

## Building a game

A game repository (such as `tower-bloxx-j2me-port`) contains the engine as a git submodule in `engine\` and a small
`build.bat` that sets `GAME_NAME` (name of the executable), `GAME_MIDLET` (class of the MIDlet), `GAME_VERSIONS` (the list of
tested copies) and a few more, and calls `engine\build.bat`. The engine first says if the user's own JAR is compatible, was never
tested, or cannot work ([docs/JAR-CHECK.md](docs/JAR-CHECK.md)); then it translates the JAR to C into `build\gen\` on the user's
computer and compiles it into `build\<GAME_NAME>.exe`, with `SDL2.dll` and the JAR next to it. On Windows `port\tools\j2icon` adds
resources made from the JAR: the manifest's icon as a `.ico` of 16 to 256 pixels, version information (game name,
vendor and version, the port's `GAME_VERSION` and `GAME_COPYRIGHT`, a statement that the port is unofficial) and an
`asInvoker` manifest; `port\tools\j2sf2` puts next to it the SoundFont with only the samples the game plays (3.5 MB
instead of 32 for *Tower Bloxx*). Only these files are needed to play (executable, JAR, `SDL2.dll`, SoundFont): the last
message of `build.bat` lists them, so the player can move them elsewhere and delete the rest; `tools\make_dist.bat` collects
them in `dist\`. `build\` and `dist\` contain files derived from the game: they are never committed or published.

## Running

A built game reads the resources of the JAR next to its executable (`--jar FILE` selects another) and accepts
`--run-ms N` (exit after N milliseconds: headless smoke test). The other options are in [docs/LCDUI.md](docs/LCDUI.md).

## Layout

| Folder | Content |
|---|---|
| `port\src\` | the runtime (C11 + SDL2), one module per task ([port/src/README.md](port/src/README.md)) |
| `port\tools\` | `j2c` (translator), `j2icon` (exe resources), `j2sf2` (smaller SoundFont), the M3G viewer ([port/tools/README.md](port/tools/README.md)) |
| `port\tests\` | own Java test classes, compared with `java`, and the native and device tests |
| `docs\` | technical documents of the engine ([docs/README.md](docs/README.md)) |
| `tools\` | setup of the portable tools, check of the player's JAR, `env.bat`, `make_dist.bat` |

## Third-party components

None is stored in this repository; each is downloaded on request, with its hash checked.

| Component | License | Use |
|---|---|---|
| SDL2 | zlib | window, input, audio output, 2D drawing (CMake finds it through `SDL2_DIR`) |
| TinySoundFont | MIT | MIDI synthesis with a SoundFont ([port/third_party/README.md](port/third_party/README.md)) |
| GeneralUser GS | GeneralUser GS License | the SoundFont ([docs/AUDIO.md](docs/AUDIO.md)) |
| w64devkit (GCC, CMake, Ninja) | Unlicense (tools); GCC runtime exceptions | portable compiler |

## License

No license has been chosen yet for the code of this project: until then, all rights are reserved by its
author. The games, their names and their data belong to their respective owners ([NOTICE.md](NOTICE.md)).
