# j2me-engine – a from-scratch J2ME runtime in C and SDL2

A runtime for Java ME (J2ME) games, written from scratch in portable C11 on top of SDL2, for modern 64-bit
Windows. It does not interpret Java: a **bytecode-to-C translator** converts the classes of a game to C at
build time, and the runtime provides the libraries the game calls. No emulator, no virtual machine, no JVM.

> **You need your own copy of the original games.** This repository contains **no game data, no original
> code and no original assets**, and no code of any game. See [NOTICE.md](NOTICE.md).

## Status

**In development.** The translator and the Java runtime work: `j2c` translates a whole MIDlet JAR, the output
builds at `/W4` together with the runtime, and the test classes in `port\tests\` print the same output as `java`.
Sound (MIDI on a SoundFont), record stores and `DeviceControl` work ([docs/AUDIO.md](docs/AUDIO.md)); graphics and 3D
are still stubs that do nothing (see [docs/ENGINE.md](docs/ENGINE.md)).
The first game that drives the work is a port of *Tower Bloxx* (see `tower-bloxx-j2me-port`); the engine is meant to be
usable by other MIDP 2.0 games later.

## Goal

| Area | What the engine will provide |
|---|---|
| Translator (`port\tools\`) | Java bytecode of a game JAR to C: methods, fields, exceptions, switch tables |
| Java runtime | objects, arrays, `String`, `StringBuffer`, `Vector`, `Hashtable`, `Random`, exceptions |
| MIDP 2.0 `lcdui` | `Canvas`, Nokia `FullCanvas`, `Graphics`, `Image` (PNG), `Font`, `Command`, key input |
| M3G (JSR-184) | file loader and a software renderer on top of SDL2 |
| MMAPI | MIDI playback with a SoundFont (TinySoundFont) |
| RMS | record stores kept in files |
| Device extras | vibration (no-op), `com.nokia.mid.ui` helpers |

## Layout

| Folder | Content |
|---|---|
| `port\src\` | the runtime (C11 + SDL2), one module per task |
| `port\tools\` | the bytecode-to-C translator |
| `port\tests\` | own Java test classes and the scripts that compare their translation with `java` or run the native and device tests |
| `docs\` | technical documents of the engine ([ENGINE.md](docs/ENGINE.md): architecture and native ABI; [AUDIO.md](docs/AUDIO.md)) |

## Using the engine from a game repository

A game repository contains the engine as a git submodule in `engine\` and a small `build.bat` that calls the
engine's build. The game's own logic is translated to C on the user's computer, from the user's own copy of
the game, and compiled together with the engine; it is never stored in a repository.

## Third-party components (planned)

| Component | License | Use |
|---|---|---|
| SDL2 | zlib | window, input, audio output, 2D drawing |
| TinySoundFont | MIT | MIDI synthesis with a SoundFont (fetched, not committed) |
| GeneralUser GS | GeneralUser GS License | the SoundFont, downloaded by the build ([docs/AUDIO.md](docs/AUDIO.md)) |
| w64devkit (GCC) | Unlicense (tools); GCC runtime exceptions | portable compiler downloaded on request |

## License

No license has been chosen yet for the code of this project: until then, all rights are reserved by its
author. The games, their names and their data belong to their respective owners ([NOTICE.md](NOTICE.md)).
