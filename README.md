# j2me-engine – a from-scratch J2ME runtime in C and SDL2

A runtime for Java ME (J2ME) games, written from scratch in portable C11 on top of SDL2, for modern 64-bit
Windows. It does not interpret Java: a **bytecode-to-C translator** converts the classes of a game to C at
build time, and the runtime provides the libraries the game calls. No emulator, no virtual machine, no JVM.

> **You need your own copy of the original games.** This repository contains **no game data, no original
> code and no original assets**, and no code of any game. See [NOTICE.md](NOTICE.md).

## Status

**In development.** The translator and the Java runtime work: `j2c` translates a whole MIDlet JAR, the output
builds at `/W4` (MSVC) and `-Wall -Wextra` (GCC) without warnings, and the test classes in `port\tests\` print the same output as `java`.
The lcdui module opens an SDL2 window and draws the game's screens ([docs/LCDUI.md](docs/LCDUI.md)); sound (MIDI on a
SoundFont), record stores and `DeviceControl` work ([docs/AUDIO.md](docs/AUDIO.md)); the M3G (JSR-184) classes are bound to
the engine's own M3G loader and software renderer ([docs/M3G.md](docs/M3G.md)).
The first game that drives the work is a port of *Tower Bloxx* (see `tower-bloxx-j2me-port`); the engine is meant to be
usable by other MIDP 2.0 games later.

## Goal

| Area | What the engine will provide |
|---|---|
| Translator (`port\tools\`) | Java bytecode of a game JAR to C: methods, fields, exceptions, switch tables |
| Java runtime | objects, arrays, `String`, `StringBuffer`, `Vector`, `Hashtable`, `Random`, exceptions |
| MIDP 2.0 `lcdui` | `Canvas`, `GameCanvas`, Nokia `FullCanvas`, `Graphics`, `Image` (PNG), `Font`, `Command`, `Form` (not drawn), key input |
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

The first time, `tools\setup_tools.bat` lists what it is going to download (w64devkit with GCC, CMake and Ninja, SDL2, the SoundFont and `tsf.h`;
with no `-Only` also FreeJ2ME-Plus (group `compare`), a nightly whose hash changes at every build, so it needs a manual update), with URL, size and SHA-256 of
every file, asks for confirmation and checks each hash before
unpacking. Everything goes into `tools\` (`tsf.h` into `port\third_party\`; all ignored by git); nothing is installed on the system.
`build.bat` builds the translator `j2c` and the runtime into `build\engine\` and runs the tests; GCC
(`-Wall -Wextra`) and MSVC (`/W4`) both build without warnings. Options: `debug`, `clean`, `msvc`; after
switching between `msvc` and GCC run `build.bat clean` first.

## Building a game

A game repository (such as `tower-bloxx-j2me-port`) contains the engine as a git submodule in `engine\` and a
small `build.bat` that sets `GAME_NAME` (name of the executable), `GAME_JAR` (the user's own JAR) and
`GAME_MIDLET` (class of the MIDlet) and calls `engine\build.bat`. The engine translates the JAR to C into
`build\gen\` and compiles it into `build\<GAME_NAME>.exe`, with `SDL2.dll` and the JAR next to it.
On Windows the executable gets resources made at build time by `port\tools\j2icon` from the JAR: the icon that the
manifest names, enlarged with Scale3x/Scale2x into a `.ico` of 16 to 256 pixels; version information (name, vendor and
version of the game from the manifest, `GAME_VERSION` and `GAME_COPYRIGHT` of the port, and a statement that the port
is unofficial); a manifest (`asInvoker`). They are written in `build\game\res\` and never committed.
`tools\make_dist.bat` collects what is needed to play in `dist\`. `build\` and `dist\` contain files derived
from the game and are never committed or published.

## Running

A built game reads the resources of the JAR that is next to its executable (`--jar FILE` selects another)
and accepts `--run-ms N` (exit after N milliseconds: headless smoke test).

## Layout

| Folder | Content |
|---|---|
| `port\src\` | the runtime (C11 + SDL2), one module per task |
| `port\tools\` | the bytecode-to-C translator, the resource maker `j2icon`, the M3G viewer |
| `port\tests\` | own Java test classes and the scripts that compare their translation with `java` or run the native and device tests |
| `docs\` | technical documents of the engine ([ENGINE.md](docs/ENGINE.md): architecture and native ABI; [AUDIO.md](docs/AUDIO.md)) |

## Using the engine from a game repository

A game repository contains the engine as a git submodule in `engine\` and a small `build.bat` that calls the
engine's build. The game's own logic is translated to C on the user's computer, from the user's own copy of
the game, and compiled together with the engine; it is never stored in a repository.

## Third-party components (planned)

| Component | License | Use |
|---|---|---|
| SDL2 | zlib | window, input, audio output, 2D drawing (not stored here, CMake finds it through `SDL2_DIR`) |
| TinySoundFont | MIT | MIDI synthesis with a SoundFont (fetched, not committed) |
| GeneralUser GS | GeneralUser GS License | the SoundFont, downloaded by the build ([docs/AUDIO.md](docs/AUDIO.md)) |
| w64devkit (GCC, CMake, Ninja) | Unlicense (tools); GCC runtime exceptions | portable compiler downloaded on request |

## License

No license has been chosen yet for the code of this project: until then, all rights are reserved by its
author. The games, their names and their data belong to their respective owners ([NOTICE.md](NOTICE.md)).
