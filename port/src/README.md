# port/src

The runtime: C11 and SDL2, one module per task, each with a header comment (what it does, source, reliability).
The architecture and the native ABI are described in [docs/ENGINE.md](../../docs/ENGINE.md).

| Folder | Content |
|---|---|
| `rt/` | core: object and class layout (`rt.h`), Java arithmetic (`rt_ops.h`), GC, classes and dispatch, exceptions, strings, clock, startup |
| `java/` | `java.lang` (Object, String, StringBuffer, Integer, Math, System, Thread, exceptions…), `java.util` (`Vector`, `Hashtable`, `Timer`…), `java.io` |
| `jar/` | byte helpers (`bytes.h`), ZIP reader, manifest, the one raw DEFLATE decoder and encoder (`j2me_deflate`: translator, runtime, M3G module) |
| `midp/` | MIDlet lifecycle |
| `m3gbind/` | `javax.microedition.m3g` on the M3G module: wrappers under the GC, `Graphics3D`, `Loader` ([docs/M3G.md](../../docs/M3G.md)) |
| `lcdui/` | lcdui on SDL2: window, loop, keys, Graphics, Image, Font, HD images, `List` and `Form` ([docs/LCDUI.md](../../docs/LCDUI.md)) |
| `media/` | MMAPI: MIDI file reader, sequencer, TinySoundFont, mixer, SDL2 audio, `Manager`/`Player`, Nokia `Sound` ([docs/AUDIO.md](../../docs/AUDIO.md)) |
| `rms/` | `RecordStore` in files of a per-user folder, atomic save ([docs/RMS.md](../../docs/RMS.md)) |
| `device/` | `com.nokia.mid.ui.DeviceControl`: vibration and lights, both without effect |
| `m3g/` | M3G (JSR-184): file loader, software renderer on SDL2, HD textures ([docs/M3G.md](../../docs/M3G.md)) |
| `icon/` | the JAR icon enlarged for the window and the `.ico` of the executable (used by `j2icon`) |

`j2me.h` is the single header included by the generated code. The build produces the static libraries `j2me_rt` and, with SDL2, `j2me_midp`.
