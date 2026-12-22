# port/tools

`j2c/`: the bytecode-to-C translator. It reads the classes of a game JAR and writes C that is compiled with the
runtime (`j2me_add_game` in `cmake/j2me.cmake`).

```
j2c <game.jar> --out <dir> --midlet <Class>    translate a MIDlet
j2c <game.jar> --out <dir> --main <Class>      translate a program with main(String[]) (used by the tests)
j2c <game.jar> --list-externals                list the system members the JAR needs
```

| Module | Content |
|---|---|
| `classfile.c` | class file parser |
| `program.c` | all classes of the JAR, member resolution, externals, string literals |
| `optable.c` | opcode table: length, stack effect, C template |
| `flow.c` | stack depth and type of every instruction (worklist) |
| `emit_method.c` | method body: frame, variables, labels, exception dispatch |
| `emit_ops.c` | constants, loads and stores, stack shuffles, switches, returns |
| `emit_obj.c` | fields, calls, `new`, arrays, casts, `athrow` |
| `emit_class.c`, `emit_header.c` | class descriptors, `j2c_game.h`, `j2c_entry.c` |
| `main.c` | command line |

The generated files are derived from the game: they stay in the build folder and are never committed.
See [docs/ENGINE.md](../../docs/ENGINE.md).

`m3gview/`: test tool of the M3G module (object tree, renders of every mesh, test scenes, image comparison).
See [docs/M3G.md](../../docs/M3G.md).

`j2icon/`: Windows resources of a game executable, made from the user's own JAR at build time (`j2me_add_game` with
`JAR`, in `cmake/j2me.cmake`). Nothing it writes may be committed: the icon is derived from the game.

```
j2icon <game.jar> --out <dir> --name <exe name> [--version a.b.c] [--copyright <text>]
```

| Output | Content |
|---|---|
| `<name>.ico` | the icon that the manifest names, at 16, 24, 32, 48, 64 (32-bit BMP) and 256 pixels (PNG) |
| `<name>_icon.png` | the 256-pixel image, to look at |
| `<name>.manifest` | `asInvoker`, Windows 10 compatibility; no DPI awareness (window size stays a choice of the game) |
| `<name>.rc` | `ICON`, `RT_MANIFEST`, `VERSIONINFO` (game name, vendor and version; port version and copyright; unofficial port) |

Sizes come from `src/icon/icon_image.c`: the icon on a transparent square, enlarged with Scale3x and Scale2x to the
smallest multiple of the size (a 32-pixel icon: 256 = Scale2x three times, 48 = Scale3x then halved), then reduced by
alpha-weighted box averages. A JAR without an icon gives version information only.

| Module | Content |
|---|---|
| `j2icon.c` | command line, manifest, icon sizes |
| `ico_write.c` | the `.ico` file |
| `rc_write.c` | the resource script and the application manifest |

The icon is `MIDlet-Icon`, else the icon field of `MIDlet-1`. The version information says that the executable is an
unofficial port, not made or endorsed by the vendor of the game.

`j2sf2/`: the SoundFont of a game with only the samples that the MIDI files of its JAR play (`j2me_game_soundfont`, in
`cmake/j2me.cmake`). Built when `third_party/tsf.h` is present. What it writes depends on the music of the game and is
never committed. How it chooses, sizes and sound: [docs/AUDIO.md](../../docs/AUDIO.md), section 3.

```
j2sf2 <game.jar> <font.sf2> --out <file.sf2>
```

| Module | Content |
|---|---|
| `j2sf2.c` | command line; the whole SoundFont when it cannot be reduced |
| `jar_songs.c` | finds the MIDI files in the entries of the JAR |
| `sf2_reduce.c` | plays their notes on the synthesizer of the engine and marks the samples |
| `sf2_file.c` | reads the layout of the `.sf2` and writes it with the marked samples only |
| `tsf_voices.c` | TinySoundFont compiled with access to its voices |
