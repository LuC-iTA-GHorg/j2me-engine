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
