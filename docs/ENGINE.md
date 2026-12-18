# ENGINE – architecture and native ABI

This document describes how j2me-engine runs a J2ME game: the translator that turns the classes of a JAR into
C, the runtime the generated C links against, and the ABI that a C module follows to implement a system
class such as `javax/microedition/lcdui/Graphics`.

## 1. Layers

| Layer | Folder | What it does |
|---|---|---|
| Translator `j2c` | `port/tools/j2c/` | reads the classes of a JAR, writes one C file per class plus a header and an entry file |
| JAR reader | `port/src/jar/` | ZIP directory and an own raw-inflate decoder (RFC 1951); used by `j2c` and at run time for resources |
| Core runtime | `port/src/rt/` | objects, arrays, classes, GC, exceptions, dispatch, Java arithmetic, startup |
| Java library | `port/src/java/` | `java.lang`, `java.util`, `java.io` implemented in C |
| MIDP | `port/src/midp/` | MIDlet lifecycle; for now a **stub** of the M3G binding (`stub_m3g.c`) |
| LCDUI | `port/src/lcdui/` | window, loop, keys, `Graphics`, `Image`, `Font` on SDL2 ([LCDUI.md](LCDUI.md)) |
| M3G | `port/src/m3g/` | M3G file loader and software renderer ([M3G.md](M3G.md)) |
| Sound | `port/src/media/` | MMAPI: MIDI players, sequencer, TinySoundFont, SDL2 audio ([AUDIO.md](AUDIO.md)) |
| Record stores, devices | `port/src/rms/`, `port/src/device/` | `RecordStore` in files, `DeviceControl` (section 12) |
| Tests | `port/tests/` | own Java test classes translated and compared with `java`; native and device tests (section 13) |

The game is never interpreted. At build time `j2c` translates the user's JAR into C in a build folder (that
output is derived from the game and is never committed), and CMake compiles it together with the runtime.

```
game.jar --j2c--> gen/*.c + j2c_game.h + j2c_entry.c --cc--> game.exe <-- j2me_midp (lcdui, m3g, stubs) + j2me_rt
```

## 2. Build

- CMake, C11. `build.bat` builds with the portable GCC of w64devkit (default) or with MSVC 2022 (`build.bat msvc`);
  `cmake/warnings.cmake` puts every target at `/W4` (MSVC) or `-Wall -Wextra` (GCC): both build without warnings.
- `tools/setup_tools.bat` downloads the portable tools into `tools/` after listing URL, size and SHA-256 of each
  file and asking; it checks every hash before unpacking. `tools/env.bat` puts them on the `PATH`.
- `port/CMakeLists.txt` builds `j2c` and the static library `j2me_rt` (runtime and Java library). When CMake
  finds SDL2 (`SDL2_DIR` set to the folder of `SDL2Config.cmake`, or `CMAKE_PREFIX_PATH`), it also builds `m3g`
  and `j2me_midp` (MIDlet lifecycle, lcdui, stubs), linked with `SDL2::SDL2`.
- `cmake/j2me.cmake` provides `j2me_add_game(<target> <dir>)`: an executable from the generated files in
  `<dir>`, linked with `j2me_midp` when it exists (the SDL2 DLL is copied next to it), otherwise with `j2me_rt`
  only, as the tests do.
- `cmake/game/CMakeLists.txt` is the project of one game: it includes the engine with `add_subdirectory` and calls
  `j2me_add_game` (`-DENGINE_PORT -DGAME_NAME -DGAME_GEN -DGAME_OUT`).
- **Game build.** `build.bat` with `GAME_NAME`, `GAME_JAR` and `GAME_MIDLET` set (a game repository's own
  `build.bat` sets them) builds `j2c`, translates the JAR into `<GAME_ROOT>/build/gen`, compiles the result with the
  engine into `<GAME_ROOT>/build/<GAME_NAME>.exe` and copies `SDL2.dll` and the JAR next to it. Without them it
  builds the engine alone and runs `port/tests` when a JDK is available. `tools/make_dist.bat` collects the
  executable, the DLL, the JAR and the SoundFont (if any) into `dist/`.
- **Resources.** The game's files (images, levels, 3D models, sounds) are read from the JAR at run time, through
  `Class.getResourceAsStream` and `rt_resource_bytes`: nothing is extracted to disk and no derived game file is
  stored. The program opens `--jar <path>`, otherwise the first `*.jar` in the folder of its executable
  (`rt_platform_find_jar`).

Commands of the translator:

```
j2c <game.jar> --out <dir> --midlet <Class>     translate a MIDlet (entry: its constructor, then startApp)
j2c <game.jar> --out <dir> --main <Class>       translate a program with public static void main(String[])
j2c <game.jar> --list-externals                 list the system classes, methods and fields the JAR uses
```

The run-time options of a built program are `--jar <path>` (the JAR to read resources from, used by
`Class.getResourceAsStream`) and `--run-ms <n>` (exit after n milliseconds: headless smoke tests). Other
`--name value` pairs are left to the modules, which read them with `rt_option` (the lcdui options are in
[LCDUI.md](LCDUI.md)); an option no module reads stops the program with a message.

## 3. Translator pipeline

1. **Read.** `zip.c` lists the JAR and inflates each `.class`; `classfile.c` parses the constant pool, fields,
   methods, `Code` (with its exception table) and `ConstantValue`.
2. **Resolve.** `program.c` keeps every class of the JAR. A reference to a member is resolved by walking the
   superclasses inside the JAR; a member that is not found there belongs to a *system* class and is recorded
   as an *external* (`--list-externals` prints them: that list, not memory, is what the runtime must provide).
3. **Analyse.** `flow.c` runs a worklist over the bytecode and computes, for every instruction, the depth and
   the type of each stack word (`I`, `J`, `F`, `D`, `A`, or `T` where two paths disagree and the value is
   dead). Exception handlers start with one reference on the stack. `jsr`/`ret` are rejected (javac has not
   emitted them since Java 6, and the game has none).
4. **Emit.** Each stack word and each local gets a C variable of a fixed type, so every bytecode becomes one or
   two C statements with no virtual stack at run time. `optable.c` holds a C template for the simple opcodes;
   `emit_ops.c`, `emit_obj.c` and `emit_method.c` handle constants, fields, calls, objects, switches and
   exceptions; `emit_class.c` writes the class descriptor; `emit_header.c` writes `j2c_game.h` and
   `j2c_entry.c`.

### Names

| Java | C |
|---|---|
| class `a/b/C$D` | `a_b_C_4D` (`/`→`_`, `_`→`_1`, `;`→`_2`, `[`→`_3`, `$`→`_4`, other non-ASCII-alnum → `_0xxxx`) |
| class descriptor | `a_b_C__class` (an `RtClass`) |
| instance layout | `struct a_b_C { struct <super> super; <fields> }` |
| instance field `x` | member `f_x` (`f_x__<desc>` if two fields of the class share the name) |
| static field `x` | global `a_b_C__s_x` |
| method `m(II)V` | `a_b_C_m__II`; `<init>` → `_init`, `<clinit>` → `_clinit`; `__<ret>` appended if two methods differ only by return type |

Names are stable: they depend only on the names in the class file, so a diff of two translations is readable.

### Shape of a generated method

From `tests/java/TestExceptions.java`:

```java
static int depth(int n) throws GameError {
    if (n == 0)
        throw new Detail(42);
    return depth(n - 1) + 1;
}
```

```c
jint TestExceptions_depth__I(jint i0)
{
	jref l[1] = {0}, s[3] = {0};
	jint si0 = 0;
	jint si1 = 0;
	jint si2 = 0;
	RtFrame F;
	rt_enter(&F, l, 1, s, 3, "TestExceptions.depth(I)I");
	si0 = i0; /* 0: iload_0 */
	if (si0 != 0) goto L14; /* 1: ifne */
	if (rt_init_class(&TestExceptions_4Detail__class)) goto UNWIND; /* 4: new */
	s[0] = rt_new(&TestExceptions_4Detail__class); /* 4: new */
	if (rt_exc) goto UNWIND; /* 4: new */
	s[1] = s[0];  /* 7: dup */
	si2 = 42; /* 8: bipush */
	TestExceptions_4Detail__init__I(s[1], si2); /* 10: invokespecial */
	if (rt_exc) goto UNWIND; /* 10: invokespecial */
	rt_throw(s[0]); goto UNWIND; /* 13: athrow */
L14:;
	si0 = i0; /* 14: iload_0 */
	si1 = 1; /* 15: iconst_1 */
	si0 = rt_isub(si0, si1); /* 16: isub */
	si0 = TestExceptions_depth__I(si0); /* 17: invokestatic */
	if (rt_exc) goto UNWIND; /* 17: invokestatic */
	si1 = 1; /* 20: iconst_1 */
	si0 = rt_iadd(si0, si1); /* 21: iadd */
	rt_leave(&F); return si0; /* 22: ireturn */
UNWIND:
	rt_leave(&F);
	return 0;
}
```

- Primitive stack words are `si<n>`, `sj<n>`, `sf<n>`, `sd<n>`; primitive locals `i<n>`, `j<n>`, `f<n>`, `d<n>`.
- Reference stack words and locals live in the arrays `s[]` and `l[]`, which the frame `F` shows to the
  GC (section 5). Reference parameters arrive as `p<n>` and are copied into `l[]`.
- Every statement ends with the bytecode offset and opcode, so a crash in C maps back to the bytecode.
- The C compiler removes the copies between the variables. MSVC warnings C4102 (unused label) and C4702
  (unreachable code) and GCC's `-Wunused-but-set-variable` are disabled in `j2c_game.h` only: all are normal in mechanical output.

## 4. Java semantics in C

C leaves signed overflow, out-of-range shifts and out-of-range float conversions undefined; Java defines them.
`rt/rt_ops.h` implements the Java rules with defined C:

| Operation | Implementation |
|---|---|
| `iadd isub imul ineg` (and `l*`) | computed on `uint32_t`/`uint64_t`, converted back (two's complement wrap) |
| `ishl ishr iushr` (and `l*`) | shift count masked with `& 31` / `& 63`; `>>` without implementation-defined behaviour; `>>>` on the unsigned type |
| `idiv irem` (and `l*`) | `MIN_VALUE / -1` gives `MIN_VALUE` and `% -1` gives 0; a zero divisor throws `ArithmeticException("/ by zero")` |
| `f2i f2l d2i d2l` | NaN → 0, saturated at `MIN_VALUE`/`MAX_VALUE`, otherwise truncated |
| `i2b i2s i2c` | sign extension through xor/subtract, no implementation-defined casts |
| `fcmpl fcmpg dcmpl dcmpg` | NaN gives -1 or +1 depending on the opcode |
| `frem drem` | `fmodf` / `fmod` (same as Java's `%`) |
| float constants | decimal when it round-trips, otherwise the bit pattern (`rt_f32bits`), so NaN and -0.0 survive |

Values of type `boolean`, `byte`, `char` and `short` are `jint` in C, both on the stack and in fields and
arrays of objects; arrays store them at their real width (`int8_t`, `uint16_t`, `int16_t`).

## 5. Memory: precise mark and sweep

Every object starts with `struct RtObject { cls, gc_next, gc_mark, gc_size }`; arrays add `length` and keep
the elements at offset 32. All objects are in one list. When the bytes allocated since the last collection
exceed twice the live heap of the last collection
(minimum 4 MiB), the next `rt_alloc` collects:

- **Roots.** The chain of frames (`rt_top`: every translated method links its `l[]` and `s[]`), the pending
  exception, the static reference fields of every class that lists them in `RtClass.statics`, the `Class`
  objects, the interned strings, and C globals registered with `rt_root_add`/`rt_root_range`.
- **Mark.** An explicit stack (no recursion). An object's references are found from `RtClass.refs` of its
  class and superclasses; reference arrays are scanned whole.
- **Sweep.** Unmarked objects are freed; a class may set `finalize` to release native resources first.

Why this model: games allocate small temporary objects all the time (`String`, `StringBuffer`), so memory
must be reclaimed; reference counting would cost a write on every assignment and leak cycles (game objects
often point at each other); a conservative scan of the C stack is not portable and is unreliable with an
optimising compiler. Because collection happens only inside `rt_alloc`, only the slots in the frames can be
live across it, and they are exactly known: the collector is precise and needs no compiler support.

## 6. Exceptions: return codes, not setjmp

A thrown exception is stored in `rt_exc`. After every call that can throw, the generated code tests it:
`if (rt_exc) goto X3;`. The block `X3` lists the handlers that cover that bytecode offset, in order:

```c
X0:
	if (rt_instanceof(rt_exc, &java_lang_IllegalStateException__class)) {
		s[0] = rt_catch();   /* takes the exception and clears rt_exc */
		goto L47;
	}
	goto UNWIND;             /* no handler matches: leave the frame and return to the caller */
```

`setjmp`/`longjmp` was rejected because: (1) C11 7.13.2.1 makes every local changed after `setjmp`
indeterminate after the `longjmp` unless it is `volatile`, which would make every local of a method with a
`try` volatile and slow; (2) each `try` would pay a `setjmp` on entry, and MSVC's `longjmp` on x64 unwinds
through SEH; (3) the frames would need extra bookkeeping to be unlinked during the jump. With return codes,
the cost is a predictable branch after each call, the control flow stays plain C that a debugger can follow,
and no undefined behaviour is involved. `finally` needs nothing special: javac already copies it into
normal and handler paths.

Implicit exceptions use the same path: `rt_nchk` (null receiver), `rt_achk` (array bounds), `rt_aschk`
(array store), `rt_cast` (checkcast), the divisor test, `rt_new_array` (negative size). The messages
follow the JVM (`Index 5 out of bounds for length 3`, `/ by zero`). An uncaught exception in `main` or in
a thread prints `Exception in thread "main": ` (or the thread, constructor or lifecycle method) and the
captured trace on stderr.

`monitorenter` and `monitorexit` only throw `NullPointerException` for a null object: threads are cooperative
(section 9), so there is nothing to lock.

## 7. Classes, initialization and dispatch

`RtClass` (see `rt/rt.h`) holds the name, superclass, interfaces, instance size, offsets of reference fields,
the table of virtual methods the class declares (`RtMethod { name, desc, fn }`), its static references, and
the static initializer driver `init`.

- **Initialization.** Before `new`, `getstatic`, `putstatic` and `invokestatic` of another translated class, the code
  calls `rt_init_class(&C__class)`: a test of `init_state`, then once per class the superclass, then
  `init` (ConstantValue fields, then `<clinit>`). An exception in `<clinit>` marks the class failed and
  propagates. A class does not check itself, since it is already initialized when its code runs.
- **Direct calls.** `invokestatic`, `invokespecial`, and `invokevirtual` of a private or final method or of
  a method of a final class are plain C calls.
- **Virtual and interface calls** go through a call site with a monomorphic inline cache:

```c
static RtSite site3 = {"area", "()I", NULL, NULL};
...
if (!(fn = rt_vfn(s[0], &site3))) goto X1;   /* null receiver: NullPointerException */
si0 = ((jint (*)(jref))fn)(s[0]);
```

  `rt_vfn` compares the receiver's class with the cached one; on a miss `rt_lookup_site` searches the
  method tables from the receiver's class upwards (by name and descriptor) and refills the cache. The same
  search serves interface calls, so no itable is needed. A missing method is a fatal `AbstractMethodError`.
- `instanceof`/`checkcast` use `rt_instanceof`: superclass chain, interfaces (recursively), and array
  covariance. Array classes (`[I`, `[[Ljava/lang/String;`) are created on demand by `rt_array_of`.

## 8. Strings

`java/lang/String` is UTF-16. A literal is stored once as modified UTF-8 in `j2c_entry.c`, converted and
interned at startup into `j2c_lits[n]`, so `==` between equal literals holds as in Java. Strings built at run
time keep their chars right after the object; `new String(...)` keeps them in a `char[]` member. `hashCode`,
`equals`, `compareTo`, `indexOf` and the rest follow the Java algorithms. String concatenation with `+`
compiled by javac 1.4 or older uses `StringBuffer`, which is provided; javac 5–8 would use
`StringBuilder` and javac 9+ `invokedynamic`, which are not (no J2ME game uses them).

## 9. Threads

J2ME games run their main loop in a `Thread`. The runtime is single-threaded and cooperative:
`Thread.start()` queues the thread; queued threads run, one at a time, when the current code calls
`Thread.sleep`/`yield` or returns from `startApp`. `rt_set_sleep_hook` lets the platform layer pump events
and present the screen during each `sleep`; it returns the previous hook, which the new one calls in
turn (the lcdui loop is described in [LCDUI.md](LCDUI.md)). This matches the usual game structure (one loop thread that
sleeps every frame) and keeps the GC and the runtime free of locks. A game that waits for another thread
in a busy loop without sleeping would not progress: none is known so far.

`rt_add_sleep_pump(fn)` registers a service (up to four) that runs on the game thread at every `sleep` and
`yield`, before the sleep hook. The sound module uses it to deliver `PlayerListener` events where a MIDP
callback would run ([AUDIO.md](AUDIO.md), section 4); the audio thread itself never enters Java.

## 10. Native ABI

A system class is implemented in C by any module of the runtime (or of a game repository): its methods are
C functions with fixed names, its class is an `RtClass`, its instances a struct. `j2c --list-externals`
says which members a game needs.

### Functions

- Name: the mangled name of section 3: `javax/microedition/lcdui/Graphics.fillRect(IIII)V` is
  `javax_microedition_lcdui_Graphics_fillRect__IIII`.
- Parameters: `jref self` first for instance methods and constructors, then one parameter per argument;
  return type from the descriptor. Types: `Z B C S I` → `jint`, `J` → `jlong`, `F` → `jfloat`,
  `D` → `jdouble`, objects and arrays → `jref`, `V` → `void`.
- A constructor `<init>(Ljava/lang/String;)V` is `void X__init__Ljava_lang_String_2(jref self, jref s)`; the
  object is already allocated (zeroed) by the caller.
- To throw, call `rt_throw_new(&java_io_IOException__class, "message")` (or `rt_throw`) and return any
  value: the caller tests `rt_exc`.

```c
void javax_microedition_lcdui_Graphics_fillRect__IIII(jref self, jint x, jint y, jint w, jint h)
{
	struct javax_microedition_lcdui_Graphics *g = (struct javax_microedition_lcdui_Graphics *)self;
	/* draw with g->color into the current target */
}
```

### The class

```c
static const uint16_t graphics_refs[] = {offsetof(struct javax_microedition_lcdui_Graphics, font)};
static const RtMethod graphics_methods[] = {
	{"fillRect", "(IIII)V", (RtFn)javax_microedition_lcdui_Graphics_fillRect__IIII},
	/* every *virtual* method the games call; static methods and constructors are linked directly */
};
RtClass javax_microedition_lcdui_Graphics__class = {
	.name = "javax/microedition/lcdui/Graphics", .super = &java_lang_Object__class, .flags = RT_ACC_PUBLIC,
	.size = sizeof(struct javax_microedition_lcdui_Graphics), .refs = graphics_refs, .nrefs = 1,
	.methods = graphics_methods, .nmethods = 1, .init_state = RT_INIT_DONE,
};
```

- The struct of a class starts with the struct of its superclass (`struct java_lang_Object super;`), and is
  declared in a header included by `j2me.h`, because a game class may extend it (`Canvas`, `Thread`, the
  exceptions). Fields that translated code reads or writes are named `f_<name>`; static fields are globals `C__s_<name>`.
- `refs` must list every `jref` member the class adds, or the GC will free what it points to.
- Virtual methods are found by name and descriptor, so a game class that overrides `paint` is called by the
  runtime through the same tables. Methods that games may override must be called through a site or
  `rt_find_method`, never directly.
- System classes are not initialized by the translated code: give them `.init_state = RT_INIT_DONE` and set up
  their static state at startup (as `jl_init` does for `System.out`).
- Interfaces are `RtClass` with `RT_ACC_INTERFACE`; a class lists them in `interfaces`/`ninterfaces`.

### Objects, strings and arrays

| Task | Code |
|---|---|
| new object | `rt_init_class(&C__class)` then `jref o = rt_new(&C__class);` then call its `<init>` function |
| string from C | `rt_string_from_utf8("text")`; length `RT_STR_LEN(s)`, chars `RT_STR_CHARS(s)` (`jchar *`) |
| string to C | `char *u = rt_string_to_utf8(s);` … `free(u);` |
| constant string | `rt_intern(rt_string_from_utf8("endOfMedia"))`, kept in a global registered with `rt_root_add` |
| new array | `rt_new_array(rt_array_of(&rt_prim_B), n)`; objects: `rt_array_of(&java_lang_String__class)` |
| array data | `RT_ALEN(a)`, `RT_ADATA(a, int8_t)` (`Z B`→`int8_t`, `C`→`uint16_t`, `S`→`int16_t`, `I`→`jint`, …, refs→`jref`) |
| call Java | `RtFn f = rt_find_method(obj->cls, "run", "()V"); ((void (*)(jref))f)(obj);` then test `rt_exc` |

### Rooting rule

Any allocation may collect. A native that holds a reference in a C local **across an allocation or a call
into Java** must keep it in a frame:

```c
jref make_pair(void)
{
	RT_NATIVE_FRAME(F, r, 2, "make_pair");
	r[0] = rt_string_from_utf8("a");
	r[1] = rt_string_from_utf8("b");   /* may collect: r[0] survives because it is in the frame */
	jref arr = rt_new_array(rt_array_of(&java_lang_String__class), 2);
	if (arr) { RT_ADATA(arr, jref)[0] = r[0]; RT_ADATA(arr, jref)[1] = r[1]; }
	rt_leave(&F);
	return arr;
}
```

Parameters received from translated code are already rooted by the caller's frame. Global C variables
that hold references are registered once with `rt_root_add`.

## 11. Stubs and limits

The module `port/src/midp/stub_m3g.c` implements only enough of the M3G classes for a game to link and run: 3D
draws nothing (but `Transform` and `Camera.setPerspective` do their math, because games also use them for 2D
logic) and `Loader.load` returns no objects. The binding to the M3G module will replace it with the same ABI.
lcdui ([LCDUI.md](LCDUI.md)), MMAPI ([AUDIO.md](AUDIO.md)), RMS and DeviceControl (section 12) are real.

| Limit | Status |
|---|---|
| `jsr`/`ret`, `invokedynamic`, `StringBuilder` | not supported (rejected or missing at link time) |
| threads | cooperative, see section 9 |
| screen size | `--screen WxH`, default 240×320 ([LCDUI.md](LCDUI.md), section 2) |
| `float`/`double` to text (`String.valueOf(float)`, `append(F)`) | not provided: the game does not use it |
| reflection | only `getClass().getName()`, `Class.forName` is absent |
| sound | MIDI only, no `Long` in event data, no tone or WAV players ([AUDIO.md](AUDIO.md), section 6) |
| record stores | no `RecordEnumeration` and its helpers; 4 MiB of data per store |
| vibration | no-op until a handler is installed (section 12) |

## 12. Record stores (RMS) and device control

`javax.microedition.rms.RecordStore` lives in `port/src/rms/`; `com.nokia.mid.ui.DeviceControl` in
`port/src/device/`. The MIDP rules are followed, including the exceptions: the first `openRecordStore(name,
false)` of a game throws `RecordStoreNotFoundException` (games use this to detect their first start), a closed
store throws `RecordStoreNotOpenException`, an unknown id `InvalidRecordIDException`, a store over 4 MiB
`RecordStoreFullException`. Not provided: `RecordEnumeration`, `RecordFilter`, `RecordComparator`,
`RecordListener` (no game seen so far uses them; a missing one fails at link time).

| Module | Task |
|---|---|
| `rms_store.c` | the store in memory: records with ids that start at 1 and are never reused, version, modification time |
| `rms_file.c` | file format `J2RS` (CRC-32) and the **atomic save**: written to `<name>.tmp`, flushed, renamed over the old file |
| `rms_names.c` | store name to file name: `rs_` + the name with every byte that is not a letter, digit, `-` or `_` as `%XX` + `.rms` (`CON` is harmless) |
| `rms_suite.c`, `rms_os.c` | where the files live (below); the only module that knows Windows: folders, UTF-8 names, replace, flush |
| `rms_java.c`, `rms_records.c` | the Java class on top of the above; a store opened twice is one object in memory (changes are visible in both) |

**Where the files are.** As on a phone, record stores belong to a MIDlet suite, so two games with a store
called `settings` do not meet and a new version of a game keeps its saves:
`<data folder>/<MIDlet-Vendor> <MIDlet-Name>/rms/rs_<store>.rms`. Vendor and name come from the manifest of the
JAR (a test program without one uses `default`). The data folder is the per-user application data folder,
`%APPDATA%\j2me-engine` on Windows (`$XDG_DATA_HOME` or `~/.local/share/j2me-engine` elsewhere): it survives updates of the program and is never inside a
repository. The environment variable `J2ME_DATADIR` replaces it (tests, portable installs). Every change is
written to disk before the call returns, so closing the window or killing the process loses nothing.

**DeviceControl.** `startVibra(freq, ms)`, `stopVibra()` and `setLights(num, level)` check their arguments as
the Nokia UI API does and call a handler installed with `device_set_vibra_handler` /
`device_set_lights_handler` (`port/src/device/device.h`). With no handler (the default) they do nothing:
vibration is a no-op. The one place to attach a gamepad rumble is `device_set_vibra_handler`.

## 13. Tests

`port/tests/run-tests.ps1 -Jdk <JDK folder>` compiles every `port/tests/java/*.java` with `javac --release 8`,
runs it with `java`, translates it with `j2c --main`, builds it at `/W4` and compares the two outputs line
by line. The classes cover arithmetic and overflow, conversions, strings, exceptions (implicit, user and
nested, `finally`), `tableswitch`/`lookupswitch`, primitive and multi-dimensional arrays, `Vector`,
`Hashtable`, `Random` with fixed seeds, virtual and interface dispatch, static initialization order and a
GC stress loop. The JDK is used only here; the engine and the games never need it.

Two more scripts cover sound, record stores and devices ([AUDIO.md](AUDIO.md), section 7); both write only
outside the repository (`%TEMP%`, or `-Work`):

- `port/tests/run-native-tests.ps1 [-Cmake <exe>]`: C programs with no Java (SMF reader, sequencer, mixer,
  record store and file format); also builds `midirender` (MIDI to WAV).
- `port/tests/run-device-tests.ps1 -Jdk <JDK> -MidpApi <jar> [-Sdl2 <folder>]`: Java programs of
  `port/tests/device/`, translated, run and compared with hand-written `.expected` files; the record store test
  runs twice on one data folder to prove that saves are read again. `-MidpApi` is any jar with the
  `javax.microedition` classes (javac only).
