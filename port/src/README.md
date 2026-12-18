# port/src

The runtime: C11 and SDL2, one module per task, each with a header comment (what it does, source, reliability).
The architecture and the native ABI are described in [docs/ENGINE.md](../../docs/ENGINE.md).

| Folder | Content |
|---|---|
| `rt/` | core: object and class layout (`rt.h`), Java arithmetic (`rt_ops.h`), GC, classes and dispatch, exceptions, strings, startup |
| `java/` | `java.lang` (Object, Class, String, StringBuffer, Integer, Math, System, Runtime, Thread, Throwable, exceptions), |
| | `java.util` (Vector, Hashtable, Random), `java.io` (streams) |
| `jar/` | ZIP reader and raw-inflate decoder, shared with the translator |
| `midp/` | MIDlet lifecycle and **stubs** of the M3G classes, MMAPI, RMS and the Nokia device classes (`stub_*.c`) |
| `lcdui/` | lcdui on SDL2: window, loop, keys, Graphics, Image, Font, HD images ([docs/LCDUI.md](../../docs/LCDUI.md)) |
| `m3g/` | M3G (JSR-184): file loader, software renderer on SDL2, HD textures; not yet bound to the Java classes ([docs/M3G.md](../../docs/M3G.md)) |

`j2me.h` is the single header included by the generated code. The build produces the static libraries `j2me_rt` and, with SDL2, `j2me_midp`.
