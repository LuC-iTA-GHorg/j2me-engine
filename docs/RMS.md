# RMS – record stores and device control

How `RecordStore` (MIDP 2.0) and `com.nokia.mid.ui.DeviceControl` work in the engine (`port/src/rms/`, `port/src/device/`).
Sound is in [AUDIO.md](AUDIO.md); the rest of the runtime in [ENGINE.md](ENGINE.md).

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
JAR (a test program without one uses `default`). The data folder is the per-user application data folder:
`j2me-engine` inside the folder named by the variable `APPDATA` on Windows (`$XDG_DATA_HOME` or
`~/.local/share/j2me-engine` elsewhere). It survives updates of the program and is never inside a repository.
The environment variable `J2ME_DATADIR` replaces it (tests, portable installs). Every change is
written to disk before the call returns, so closing the window or killing the process loses nothing.

**DeviceControl.** `startVibra(freq, ms)`, `stopVibra()` and `setLights(num, level)` check their arguments as
the Nokia UI API does and call a handler installed with `device_set_vibra_handler` /
`device_set_lights_handler` (`port/src/device/device.h`). With no handler (the default) they do nothing:
vibration is a no-op. The one place to attach a gamepad rumble is `device_set_vibra_handler`.

