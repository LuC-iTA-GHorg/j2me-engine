# AUDIO – MMAPI, the MIDI synthesizer and the SoundFont

This document describes how the engine plays the music of a J2ME game: the `javax.microedition.media`
classes, the sequencer and synthesizer behind them, the audio output, and where the SoundFont comes from.
(Record stores and vibration are in [RMS.md](RMS.md).)

## 1. What a game sees

| API | Behaviour |
|---|---|
| `Manager.createPlayer(InputStream, String)` | `audio/midi`, `mid`, `x-midi`, `sp-midi`, or `null` if the stream starts with `MThd`; else `MediaException` |
| `Manager.createPlayer(String)`, `playTone` | not provided (a game that needs them fails at link time, as `j2c --list-externals` shows) |
| `Player` (1) | `realize`, `prefetch`, `start`, `stop`, `close`, `deallocate`, `getState`, `setLoopCount`, `getDuration`, `getMediaTime` |
| `Player` (2) | `setMediaTime`, `addPlayerListener`, `removePlayerListener`, `getContentType`, `getControl`, `getControls` |
| states | `UNREALIZED` 100, `REALIZED` 200, `PREFETCHED` 300, `STARTED` 400, `CLOSED` 0 as in MMAPI 1.1; a closed player throws `IllegalStateException` |
| `getControl` | `IllegalStateException` before `realize` |
| `setLoopCount(n)` | `n` plays, `-1` for ever, `0` is an `IllegalArgumentException`, a started player an `IllegalStateException` |
| `PlayerListener` | `started`, `stopped`, `endOfMedia`, `closed` are delivered on the **game thread** (section 4); the event data is `null` |
| `VolumeControl` | `setLevel`, `getLevel`, `setMute`, `isMuted`; level L (0..100) scales the output by L / 100 |

`start()` on a player that reached its end plays it again from the beginning: this is what a game does in
`endOfMedia` to loop its music by hand (Tower Bloxx does so for the menu music).

## 2. Architecture

```
SMF bytes --smf.c--> SmfSong (events in µs) --seq.c--> Seq --synth_tsf.c--> TinySoundFont --mixer.c--> audio_sdl.c
                                                         ^ one Seq and one synthesizer instance per player
```

| Module (`port/src/media/`) | Task |
|---|---|
| `smf.c` | MIDI file reader: formats 0, 1, 2; tempo map and SMPTE converted once to a timeline in µs; a damaged file is a `MediaException` |
| `seq.c` | sample-accurate sequencer: event times in frames, so timing does not depend on the buffer size; passes, soft reset per loop, 2 s tail |
| `synth_tsf.c` | General MIDI synthesizer on TinySoundFont: 16 channels, channel 9 drums, 64 voices, −3 dB; one `tsf_copy` per player sharing the samples |
| `synth_none.c` | used when `tsf.h` is not present at build time: no sound, but the music keeps time and ends |
| `mixer.c` | sums the running sequencers (at most 16 players) and keeps the end-of-media reports; owns the audio lock |
| `audio_sdl.c` / `audio_null.c` | SDL2 output (float, stereo, 44100 Hz, 1024-frame buffer) or no device |
| `media_font.c` | finds and loads the SoundFont |
| `media_manager.c`, `media_player.c`, `media_events.c` | the Java classes, the state machine and the delivery of events |
| `ott.c`, `tone.c`, `nokia_sound.c` | Nokia ringing tones (section 8) |

### Threads

SDL calls the mixer from its own audio thread. The game runs on its cooperative thread. They meet at one
lock (`mixer_lock`, `SDL_LockAudioDevice`): every function of the player that touches the sequencer takes
it, and the audio thread holds it while it renders. The audio thread never calls Java and never allocates
Java objects: when a sequence ends it only marks the player.

### Without an audio device

When no device can be opened (no sound card, a test run, a build without SDL2), `mixer_pump` renders into a
scratch buffer at the pace of the wall clock once per `Thread.sleep`. Players therefore keep time, loop and
deliver `endOfMedia` as with a device; only nothing is heard. The headless tests rely on this.

## 3. The SoundFont

The synthesizer needs a General MIDI SoundFont (a `.sf2` file). It is **not** part of the repository (it is
32 MB, and the repository keeps no data files); a built game gets a copy with only the samples it plays
(below). The engine uses *GeneralUser GS* by S. Christian Collins.

| | |
|---|---|
| Version | GeneralUser GS v2.0 (commit `684543d5e5efaef08d02be50dcda8d552478fa60` of `mrbumpy409/GeneralUser-GS`) |
| URL | `https://raw.githubusercontent.com/mrbumpy409/GeneralUser-GS/684543d5e5efaef08d02be50dcda8d552478fa60/GeneralUser-GS.sf2` |
| Size | 32,319,396 bytes |
| SHA-256 | `9575028c7a1f589f5770fccc8cff2734566af40cd26ed836944e9a5152688cfe` |
| License | GeneralUser GS License v2.0 (free to use, also in commercial software; the license text must stay with redistributed copies) |

`tools\setup_tools.bat build` (also run by `build.bat` when a file is missing) downloads it after asking, checks the
SHA-256 and stores it as `tools/soundfont/GeneralUser-GS.sf2` (git-ignored).

**Lookup order** (`media_font.c`), first file that loads wins:

1. the file named by the environment variable `J2ME_SOUNDFONT`;
2. `GeneralUser-GS.sf2` in the folder of the program: the reduced one that the build made for the game. It comes before
   the build tools so that the PC that builds a game plays the same file as every other PC;
3. `soundfont/GeneralUser-GS.sf2` in the folder named by `J2ME_TOOLS` (the build tools folder);
4. `GeneralUser-GS.sf2`, then `tools/soundfont/GeneralUser-GS.sf2`, then `engine/tools/soundfont/GeneralUser-GS.sf2`, each
   relative to the current folder, the folder of the program, its parent and its grandparent.

### The SoundFont of a built game

A game plays a handful of songs, and they use a small part of the 920 samples. `build.bat` therefore does not copy the
SoundFont next to the game's `.exe`: `port/tools/j2sf2` writes it there with only the samples in use, under the same name
(`j2me_game_soundfont` in `cmake/j2me.cmake`). It also takes less memory: 28 MB instead of 84 MB for a running Tower Bloxx.

| | Whole | Tower Bloxx 1.5.22 | Pyramid Bloxx 1.0.40 |
|---|---|---|---|
| MIDI files in the JAR | | 6 | 5 |
| samples with data | 920 | 56 | 75 |
| size (bytes) | 32,319,396 | 3,509,902 | 5,190,796 |

- **Which samples.** The tool looks for MIDI files (`MThd`) in every entry of the JAR, also in the middle of an entry, reads
  them with `smf.c`, sends their events to `synth_tsf.c` and keeps the sample of every voice that starts. Loops and seeks add
  nothing: `synth_soft_reset` puts the presets back each time, and only preset, key and velocity select a sample.
- **What changes in the file.** Only the sample data, and the positions in the sample headers. Presets, instruments and the
  `INFO` chunk (with the license text of GeneralUser GS) stay as they are; unused samples keep an empty header.
- **When in doubt, the whole file.** A JAR without a MIDI file that plays, a SoundFont with another layout (compressed
  samples), or an engine built without `tsf.h` gives the whole SoundFont. Not detected: a game that has MIDI files in
  its JAR and also makes others while it runs, or keeps some compressed inside an entry; notes with a missing sample
  would be silent (then copy the whole SoundFont next to the `.exe`, or name it in `J2ME_SOUNDFONT`).
- **The sound.** Not bit for bit the same, but the difference (at most 8e-7 of full scale for Tower Bloxx, 6e-6 for
  Pyramid Bloxx) is under half a step of 16-bit audio (1.5e-5). It comes from the new positions alone: TinySoundFont adds
  the pitch step to an absolute position in the sample data, which rounds differently at another offset. With the unused
  samples overwritten where they are, and nothing moved, every song of both games renders bit for bit as with the whole file.

If none loads, the music is silent but keeps time (one line on `stderr`). Setting `J2ME_MEDIA_TRACE` prints
one line per player event (`start`, `started`, `stopped`, `endOfMedia`, `closed`) and says whether the
SoundFont was loaded.

### TinySoundFont

`port/third_party/tsf.h` (MIT) is compiled unmodified by `src/media/tsf_impl.c`. It is not committed:
`tools\setup_tools.bat build` downloads it (version, URL and SHA-256 in
[port/third_party/README.md](../port/third_party/README.md)). Without it CMake prints a warning and builds
`synth_none.c` (silent synthesizer).

## 4. Events on the game thread

`PlayerListener.playerUpdate` must run where MIDP callbacks run: on the game thread, never inside the audio
callback. `media_events.c` registers a pump with `rt_add_sleep_pump` (`jl.h`): at every `Thread.sleep` and
`Thread.yield` of the game thread the pump asks the mixer for finished sequences, queues the events and calls
the listeners one by one. A listener may call `start()`, `stop()` or `close()` on the same player.

- The event names are interned strings, so a game that compares with `==` (`event == PlayerListener.END_OF_MEDIA`)
  works.
- A player that is playing is kept alive by the registry even if the game dropped its last reference, so that
  `endOfMedia` still arrives; it is forgotten when the player is closed.
- Fixed capacities: 32 queued events, 4 listeners per player, 16 playing players (`media.h`).

## 5. Build options

| Option | Effect |
|---|---|
| `J2ME_AUDIO_SDL` (CMake, default ON) | audio output through SDL2 when `find_package(SDL2)` succeeds |
| `port/third_party/tsf.h` present | TinySoundFont synthesizer, else silent |

## 6. Limits

| Limit | Status |
|---|---|
| content | MIDI only; no tone sequences, WAV or video players; no `Manager.playTone` |
| `PlayerListener` data | always `null` (MMAPI passes a `Long` with the media time; the runtime has no `Long`) |
| `RateControl`, `MIDIControl` | not provided: only the interfaces exist, so that a game naming them links; `getControl` returns `null` |
| Nokia `SoundListener` | only the interface exists, so that a game whose classes implement it links; the Nokia `Sound` class is not provided |
| `MetaEventControl`, `TempoControl` | not there at all (a game naming them fails at link time); `getControl` returns `null` for them |
| players at once | 16 |
| volume curve | level / 100, linear; the loudness of a phone is not reproduced |
| SP-MIDI | played as ordinary MIDI (channel priorities ignored) |

## 7. Tests

- `port/tests/native/` (`run-native-tests.ps1`): SMF parser (tempo changes, SMPTE, running status, two tracks,
  format 2, damaged files); the `j2sf2` tool on a JAR, songs and a SoundFont built by the test (samples kept,
  layout, sound); sequencer timing, passes, pause, seek and the mixer queue; RMS store, limit, file
  round trip, missing and damaged files, names, listing. `midirender` renders a MIDI file to a WAV; `compare_audio
  <game.jar> <whole.sf2> <reduced.sf2>` plays every song of a game with both SoundFonts and prints the differences
  quoted in section 3.
- `port/tests/device/` (`run-device-tests.ps1`): Java programs translated with `j2c` and run. `MidiTest`: a MIDI
  file built in the test through `Manager`, states, exceptions, `setLoopCount`, `endOfMedia` on the game thread,
  restart from the listener, `VolumeControl`. `RmsTest`: records, exceptions, a game-style save, and a second
  process that reads what the first one wrote.

## 8. Nokia ringing tones

`com.nokia.mid.sound.Sound` (Nokia UI API 1.1) plays the sounds of the first Nokia MIDlets: a ringing tone in the binary
format of the *Smart Messaging* specification (`FORMAT_TONE`, files `.ott`) or one note of a given frequency and length.

- `ott.c` reads the bits of the tone (patterns and their repeats; notes, scale, style, tempo, volume) into a list of notes;
  data that is not a tone is an `IllegalArgumentException`. `tone.c` plays the list on one voice, a square wave like the
  buzzer of those phones, mixed with the music; no SoundFont is needed.
- One `Sound` plays at a time: `play(n)` stops the one before; `n` = 0 repeats for ever. `getState`, `stop`, `resume` (from the
  start), `release`, `init`, `setGain` work; `FORMAT_WAV` is refused, `setSoundListener` is not provided.
- Own choices, not measured on a phone: the timbre and level of the voice, the silence that ends a note of "natural" (1/16) and
  "staccato" (1/2) style, a linear gain.
- `J2ME_MEDIA_TRACE=1` prints each tone that starts. Test: `port/tests/native/tone_test.c`.

A port of a game without MIDI music sets `GAME_MUSIC=none` in its `build.bat`: `setup_tools` does not ask for the SoundFont and
`tsf.h`, no SoundFont is put next to the game, and the executable has no MIDI synthesizer (`J2ME_MIDI=OFF`).
