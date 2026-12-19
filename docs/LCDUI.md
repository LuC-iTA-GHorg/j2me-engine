# LCDUI – window, loop, keys, drawing and HD images

The module `port/src/lcdui/` implements the MIDP 2.0 `javax.microedition.lcdui` classes a full-screen game uses
(`Display`, `Displayable`, `Canvas`, `Graphics`, `Image`, `Font`, `Command`) and Nokia's `com.nokia.mid.ui.FullCanvas`,
on SDL2. It follows the native ABI of [ENGINE.md](ENGINE.md) (section 10) and replaces the former `stub_lcdui.c` and
`stub_graphics.c`. It is built into the static library `j2me_midp` (section 2 of ENGINE.md) together with the MIDlet
life cycle, the remaining stubs and the M3G module.

## 1. Files

| File | Content |
|---|---|
| `lcdui.h` | shared declarations: configuration, surfaces, raster, graphics, fonts, keys, window, loop, script |
| `lcd_config.c` | command-line options (section 2) |
| `lcd_window.c` | SDL window, streaming texture, integer scaling, F11, event translation |
| `lcd_loop.c` | the platform loop on the sleep hook, `setCurrent`, repaints, closing, screenshots |
| `lcd_display.c` | `Display` (with `callSerially`, `vibrate`), `Displayable`, `Canvas`, `FullCanvas`, `Command` |
| `lcd_gamecanvas.c` | MIDP 2.0 `GameCanvas`: off-screen buffer, `getGraphics`, `flushGraphics`, default `paint` |
| `lcd_form.c` | `Screen`, `Form`, `Item`, `StringItem`, `TextField`, `CommandListener`, commands of a `Displayable` (not drawn, section 10) |
| `lcd_region.c` | `Graphics.drawRegion` (8 transforms) and `Image.getRGB` |
| `lcd_graphics.c`, `lcd_raster.c` | `Graphics` and the pixel operations behind it |
| `lcd_image.c`, `lcd_hd.c` | `Image` (PNG decoding, mutable images) and the HD replacements |
| `lcd_font.c`, `lcd_glyphs.c` | `Font` and the built-in bitmap font |
| `lcd_keys.c` | key codes, PC mapping, `getGameAction`/`getKeyCode` |
| `lcd_mouse.c` | the mouse turned into phone keys |
| `lcd_icon.c` | window icon: the icon of the JAR enlarged to 64 px, unless the executable has its own (below) |
| `lcd_script.c` | timed test scripts (keys, screenshots, quit) |

PNG decoding and Scale2x come from the M3G module (`m3g_png.c`, `m3g_scale2x.c`), so the engine has one decoder.

**Window title and icon.** The title is `MIDlet-Name` of the manifest (`src/jar/manifest.c`, which joins continuation
lines). The icon is the one the manifest names (`MIDlet-Icon`, else the icon field of `MIDlet-1`). On Windows a game
executable carries that icon as a resource in several sizes (`port/tools/j2icon`) and SDL gives it to the window class
(`GetClassLongPtr(GCLP_HICON)` is not null: checked on Tower Bloxx); then `lcd_icon.c` keeps it. Otherwise it calls
`SDL_SetWindowIcon` with the icon enlarged to 64 x 64 with Scale2x (`src/icon/icon_image.c`).

## 2. Options

Options are `--name value` pairs on the game's command line, read through `rt_option` (`rt_main.c`); an option nobody
reads stops the program with a message. Paths come only from the command line: a launcher reads them from its own
settings.

| Option | Meaning | Default |
|---|---|---|
| `--screen WxH` | logical screen size reported by `getWidth`/`getHeight` | `240x320` |
| `--hd-scale 1\|2` | pixels per logical pixel of the drawing target | `2` |
| `--window-scale N` | initial window size in multiples of the logical size | `2` |
| `--fullscreen 0\|1` | start in full screen (F11 toggles) | `0` |
| `--hidden 0\|1\|2` | 1: no visible window; 2: minimized and not activated | `0` |
| `--fps N` | frames presented per second at most | `60` |
| `--hd <folder>` | folder of HD replacement images (section 6) | none |
| `--scale2x 0\|1` | images without an HD file are enlarged with Scale2x (1) or by pixel copies (0) | `1` |
| `--mouse 0|1` | the mouse acts as phone keys (section 4) | `1` |
| `--letter-keys 0|1` | the PC letters A–Z are the digit keys of the phone keypad (section 4) | `1` |
| `--script <file>` | test script (section 9) | none |

**Screen size.** A MIDP 1.0 game that draws on a Nokia `FullCanvas` has no fixed size in its bytecode or manifest: it
asks `getWidth`/`getHeight` and lays itself out. 240×320 is the size of the common phones of the time with that
layout and of the emulator used for comparisons; any other size can be set with `--screen`.

## 3. Loop architecture

There is no event thread. The runtime is cooperative (ENGINE.md, section 9), so the game thread runs everything.
`midp_platform_init` (called by `midlet.c` before the MIDlet class is initialized) reads the options, creates the
screen surface and the window and installs a sleep hook with `rt_set_sleep_hook`; the previous hook (the plain sleep,
or the `--run-ms` deadline) is kept and called in turn. At every `Thread.sleep`/`yield` the hook:

1. delivers the pending SDL events to the current `Canvas`: `keyPressed`, `keyRepeated`, `keyReleased`, and
   `hideNotify`/`showNotify` when the window is minimized or restored;
2. runs the steps of the test script that are due;
3. paints the current `Canvas` if a repaint is pending, as an event thread would;
4. runs the `Runnable`s queued by `Display.callSerially` before this cycle (those they queue run at the next one);
5. if something was painted, waits for the next frame slot (`--fps`), runs the previous hook and presents the frame.

A game whose loop is made of `callSerially` calls (it re-queues itself at the end of `run`) has no thread of its own:
after `startApp` returns, `midlet.c` keeps calling the hook while serial calls are pending, as an event thread would.
While a serial `Runnable` runs the event thread is busy, so a sleep inside it only presents frames: no events,
repaints or other serial calls. `GameCanvas.flushGraphics` copies its buffer to the screen surface (only while the
canvas is shown) and the hook presents it like a painted frame.

`serviceRepaints` paints at once, in the caller, as MIDP requires. `Display.setCurrent` calls `hideNotify` on the old
`Canvas` and `showNotify` on the new one synchronously and asks for a repaint. `paint` always receives the same
`Graphics` on the persistent screen surface, reset to the state MIDP defines for a new paint (origin 0,0, full clip,
black, default font, solid stroke), so what the game does not redraw stays on screen. Exceptions thrown by a
callback are printed and dropped, as an event thread would.

Closing the window calls `destroyApp(true)` once. The program exits on `notifyDestroyed`, on a second close, or 3
seconds later if the game thread does not end.

## 4. Keys

Key codes are those of a Nokia phone: digits `'0'..'9'` (48–57), `*` (42), `#` (35), arrows −1 up, −2 down, −3 left,
−4 right, −5 select (centre of the joystick), −6 left soft key, −7 right soft key, −8 clear. `getGameAction` maps
2/4/6/8 and the arrows to UP/LEFT/RIGHT/DOWN, 5 and select to FIRE, 7/9/`*`/`#` to GAME_A..D, and returns 0 for any
other key, as Nokia phones do. `getKeyCode` returns the arrow or select code of an action.

| PC key | Phone key | Why |
|---|---|---|
| arrows | −1..−4 | the joystick; games read them through `getGameAction` |
| Enter, keypad Enter, Space | −5 (select, action FIRE) | games accept FIRE wherever they accept `5`; a `5` would type a letter on name entry screens |
| `0`–`9`, keypad `0`–`9` | `'0'`..`'9'` | the phone keypad, unchanged |
| `A`–`Z` | `'2'`..`'9'`, ITU E.161 (ABC=2 DEF=3 GHI=4 JKL=5 MNO=6 PQRS=7 TUV=8 WXYZ=9) | codes typed as words work (`MANHATTAN`); `--letter-keys 0`: off |
| keypad `*`, `*` | `*` | |
| keypad `/`, `#` | `#` | next to keypad `*`, as on a phone |
| F1 | −6 (left soft key) | the first function key for the left button |
| F2, Esc | −7 (right soft key) | phones put Back and Exit on the right soft key, Esc is the PC habit for both |
| Backspace, Delete | −8 (clear) | deletes a character on name entry screens |
| F11 | — | toggles full screen (desktop resolution, integer scale) |

Key repeat comes from the operating system and is delivered as `keyRepeated` (`hasRepeatEvents` is true). Pointer
events are not delivered (`hasPointerEvents` is false).

**Mouse.** The game has no pointer code (no `pointerPressed`, `hasPointerEvents` is false), so the mouse is turned into
phone keys by `lcd_mouse.c` and the game sees only keys. `--mouse 0` ignores the mouse. Window coordinates are mapped to
logical pixels with the same integer zoom and centring as the presentation, so window size and F11 do not matter;
clicks on the black bars are ignored. Press and release are real: the key goes down with the button and up when the
button is released, wherever the pointer is then.

| Mouse | Phone key |
|---|---|
| left click (anywhere except the strip corners below) | −5 select (FIRE): drops the block in a game, confirms in menus |
| left click in the bottom strip (24 logical pixels), left third | −6 left soft key |
| left click in the bottom strip, right third | −7 right soft key |
| right click | −7 right soft key (back) |
| wheel up / down | −1 / −2, press and release at once (menus) |

The strip is where the game draws the labels of its commands (`class_12.method_208`: small bold font height + 6 pixels, the
left label at the left corner, the right one at the right corner). The middle third of the strip is still select.

## 5. Drawing

The screen is an ARGB surface (`LcdSurface`) of `--hd-scale` × the logical size: 480×640 for a 240×320 game. Every
`Graphics` works in logical coordinates and draws on its target at that scale, so lines and rectangles are crisp
2×2 blocks and images and text can use the extra resolution. Implemented: colour, `fillRect`, `drawRect` (covers
w+1 × h+1 pixels), `drawLine` (Bresenham; `DOTTED` stroke draws every other pixel), `translate`, `setClip`, `clipRect`,
`drawImage` with all valid anchors (others throw `IllegalArgumentException`), `drawString`, `drawChar`, alpha
blending of images. Mutable images (`Image.createImage(w, h)`) have their own surface at the same scale and their own
`Graphics`. Not implemented, because MIDP 1.0 full-screen games do not call them: `drawRegion`, `drawRGB`, arcs,
triangles, `copyArea`, high-level screens (`Form`, `List`, `Alert`, `TextBox`).

The window shows the surface through a streaming texture, centred with the largest integer zoom that fits;
nearest-neighbour filtering when the zoom is a multiple of the HD scale, linear otherwise.

## 6. Images and HD replacements

`Image.createImage(String)` and `createImage(byte[], int, int)` decode PNG (all colour types and depths, palette
transparency; not interlaced). At HD scale 2 each image gets a 2× version:

1. an HD file from the `--hd` folder, used only if it is exactly twice the original size (otherwise a warning);
2. otherwise Scale2x of the original (`--scale2x 1`), or plain 2×2 pixel copies (`--scale2x 0`).

**Names of HD files.** Many games keep their images inside data files rather than as `.png` entries, so the engine
identifies an image by its bytes. At start it scans the JAR entries (not `.class`, not `META-INF/`) for embedded PNG
streams, in order. The PNG streams of the first data file are named `00`, `01`, … (their ordinal); those of later data
files `<entry>_00`, `<entry>_01`, …; a standalone `.png` entry is named by its path with `/` replaced by `_`. When the
game creates an image, its bytes are matched by length and CRC-32 against that list. The HD file is
`<folder>/<name>_scale2x.png` or `<folder>/<name>.png`. Images the game builds by other means (mutable images, images
from unknown bytes) have no name and use Scale2x.

## 7. Fonts

`Font` uses a built-in bitmap font of the engine's own design (`lcd_glyphs.c`, under the engine's licence): glyphs 12
rows high with the baseline at row 10, ASCII 32–126 and Latin-1 160–255 (accented letters composed from a base
letter and a mark), `?` for anything else. At HD scale the glyphs are refined with a Scale2x-like rule; bold adds one
pixel of width; italic is drawn upright; underline is a line under the baseline. Line metrics follow the phones of
the target size (screens below 220 pixels use the smaller set):

| Size | Proportional (≥220 / <220): height, baseline | Monospace (≥220 / <220): height, baseline, advance |
|---|---|---|
| SMALL | 18, 14 / 16, 13 | 18, 14, 8 / 17, 13, 7 |
| MEDIUM | 20, 16 / 18, 14 | 21, 16, 9 / 18, 14, 8 |
| LARGE | 23, 18 / 20, 16 | 24, 18, 10 / 21, 16, 9 |

`FACE_MONOSPACE` gives every character the same advance with the glyph centred in it (bold does not change it). Soft
key labels and commands are drawn by the game itself on a `FullCanvas`; `Command` objects are kept but never shown.

## 8. 3D: how `Graphics3D.bindTarget(Graphics)` gets its target

`port/src/m3gbind/m3gb_graphics3d.c` ([M3G.md](M3G.md), section «Java binding»):

1. takes `LCD_GR(g)->target`, the `LcdSurface` of the screen or of a mutable image: `w`, `h` in device pixels, `scale`,
   `px` as ARGB8888;
2. wraps it in an `SDL_Surface` (`SDL_CreateRGBSurfaceWithFormatFrom`) and an SDL software renderer
   (`SDL_CreateSoftwareRenderer`), kept while the same surface is bound again (the game binds only the screen); a
   different surface gets a new renderer, after the texture caches of every loaded M3G file are dropped, because
   SDL frees the textures of a renderer with it;
3. calls `m3g_bind_target(r, x, y, w, h, scale)` with the `Graphics` clip in logical pixels (`lcd_graphics_clip`:
   translation applied, intersected with the surface), so the 3D frame respects clip and translation;
   `releaseTarget` calls `m3g_release_target`, which draws into `px` directly. The next `present` shows it with the
   2D drawing. HD textures follow the lcdui options: folder `--hd`, Scale2x on unless `--scale2x 0`.

## 9. Test scripts and screenshots

`--script <file>` replays timed input, one step per line, times in milliseconds from the start:

```
1000 key fire        press and release (80 ms later) a key
2000 down soft1      press only; "up" releases
1500 click 120 160     left click at a logical position, released 80 ms later (add "right" for the right button)
1600 wheel down       one notch of the wheel (down or up)
9000 shot menu.png   save the screen surface as PNG (in the current folder unless the path says otherwise)
9100 quit            close as the window's close button would
```

Clicks and wheel notches are real SDL events pushed to the window (position mapped back to window pixels), so they test the whole
mouse path; they are ignored with `--mouse 0`. Key names: `up down left right fire select soft1 soft2 clear star pound
0`–`9`. With `--hidden 1` no window appears
and the run does not disturb the desktop; `--hidden 2` opens the real window minimized and not activated (a phone
in the background: the game receives `hideNotify` and may pause). `--hd-scale 1` gives screenshots at the logical
size, for comparison with an emulator.

## 10. High-level screens

`Form`, `TextField` and `StringItem` keep their contents and commands for the game to read, and `Connector.open`
throws `ConnectionNotFoundException` (ENGINE.md, section 11), but nothing draws a `Form` yet: while one is current the
screen keeps the last frame of the canvas and keys are not delivered. `GameCanvas.getKeyStates` is not provided.
`Image.getRGB` returns, for each logical pixel, the top left pixel of its cell at `--hd-scale 2`: exact for fills,
lines and copies of scale-1 images, the HD pixel at that corner for HD or Scale2x images.
