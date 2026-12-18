# Third-party components

| File | Project | License | Versioned |
|---|---|---|---|
| `tsf.h` | TinySoundFont (Bernhard Schelling), MIDI synthesis with a SoundFont | MIT (text in the header of the file) | no |

`tsf.h` is a single-header library that the engine compiles unmodified (`src/media/tsf_impl.c`). It is **not
committed** (its size breaks the module-length rules of this repository): `tools\setup_tools.bat build` fetches it (`build.bat` runs it when `tsf.h`
is missing; the hash is checked), and a build
without it still works, with a silent synthesizer (`cmake/media.cmake`). To fetch it by hand:

| | |
|---|---|
| Version | TinySoundFont v0.9, commit `853a0a171759f1ddba0de1442133a75912bbeffa` of the `main` branch |
| URL | `https://raw.githubusercontent.com/schellingb/TinySoundFont/853a0a171759f1ddba0de1442133a75912bbeffa/tsf.h` |
| Size | 92,719 bytes |
| SHA-256 | `70d55963c98f60ebb81518eaa1f25d46888d5180eb5f5289fd6b74ffc177d197` |
| git blob SHA-1 | `a81f25d5ca2e210720d646dec2dbfaeb119acb09` (`git hash-object --no-filters tsf.h`) |

Save it as `port/third_party/tsf.h`. The SoundFont that goes with it is described in
[docs/AUDIO.md](../../docs/AUDIO.md).
