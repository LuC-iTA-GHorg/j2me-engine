# M3G (JSR-184) module

The module lives in `port/src/m3g/`. It is a standalone C library (`m3g`) with its own C API (`m3g.h`). It does not depend on the
Java runtime: the Java classes of `javax.microedition.m3g` bind to these functions. Dependencies: SDL2 and the DEFLATE decoder
of the engine (`src/jar/inflate.c`).

Source of truth: the JSR-184 v1.1 specification. Nothing is copied from any game.

## What it does

1. **Loader** (`m3g_load`): reads M3G files, versions 1.0 and 1.1.
2. **Renderer**: draws meshes in software through `SDL_RenderGeometry`, between `m3g_bind_target` and `m3g_release_target`.
3. **HD textures**: optional replacement of textures by Scale2x files.

## Loader

| Part | Status |
| --- | --- |
| Header, 12-byte identifier, file size check | supported |
| Sections: uncompressed (scheme 0) and zlib (scheme 1), Adler-32 checked | supported (the inflate decoder of the engine, no zlib dependency) |
| External references (type 255) | read and skipped |
| Object3D (userID), Transformable, Node base data | supported |
| Image2D: all formats (ALPHA, LUMINANCE, LUMINANCE_ALPHA, RGB, RGBA), palettes | supported, decoded to RGBA |
| Texture2D, Appearance, CompositingMode, PolygonMode, Material, Fog | supported |
| VertexArray (8 and 16 bit, raw and delta), VertexBuffer (scale and bias) | supported |
| TriangleStripArray: explicit, implicit, 8/16/32 bit indices | supported, expanded to an index list |
| Mesh, Group, World, Camera, Background, Light | supported |
| AnimationController, AnimationTrack, KeyframeSequence, Sprite3D, MorphingMesh, SkinnedMesh | read and skipped (index, type, userID kept) |

`m3g_find` implements `Object3D.find`. Roots of the file are the objects nobody references (`M3GFile.roots`).

## Renderer

Triangles are transformed, clipped, culled and queued; `m3g_release_target` sorts the queue and draws it.

* **Camera**: perspective and parallel projection, `Camera.getProjection` semantics.
* **`render(Node, Transform)`**: exact spec semantics. The node's own transformation and those of its ancestors are ignored
  and replaced by the given transform; descendants use their own transforms; alpha factors multiply down the tree.
* **Depth**: SDL has no depth buffer, so triangles are sorted back to front (painter's algorithm) per layer.
  Inside a layer opaque and blended triangles are sorted together by depth, as a depth buffer would show them (a blended
  part behind an opaque face stays hidden).
* **Clipping**: Sutherland-Hodgman against the six clip planes (the near plane included). A crossing edge is always
  interpolated from its inside vertex, so two triangles sharing it get the same point and no crack opens between them.
* **Culling**: back, front or none, from `PolygonMode`; triangle strips alternate their winding.
* **Texturing**: Texture2D functions REPLACE (vertex color ignored) and MODULATE (texture times vertex color and alpha).
  DECAL, BLEND and ADD are read but drawn as MODULATE. Wrapping modes are read, but coordinates outside 0..1 are not tiled
  (a texture is mapped once). Nearest and linear filtering. `CompositingMode.alphaThreshold` is baked into the texture alpha.
* **Compositing**: REPLACE and ALPHA are exact; ALPHA_ADD is additive; MODULATE and MODULATE_X2 use the SDL modulate blend
  mode (approximation: MODULATE_X2 is not doubled).
* **Clip rectangle**: the current clip of the 2D Graphics given to `m3g_bind_target` is respected.
* **Resolution**: the API works in logical pixels (for example 240x320). The `scale` argument (1, or 2 for the HD target)
  is the number of physical pixels per logical pixel.

### Limits

* SDL maps textures affinely. When `PolygonMode.perspectiveCorrection` is set, steep triangles are subdivided in clip space
  (up to 4 levels) to approximate perspective-correct mapping. With the camera very close to a large textured surface, the
  texture can still differ slightly from a true perspective-correct renderer.
* No per-pixel depth test: interpenetrating triangles are not resolved, only ordered per triangle.
* No lighting: Material is ignored and meshes are drawn with their vertex colors (or REPLACE texels). The game this module was
  written for removes the Material from every appearance, so nothing is lost there.
* No fog, no sprites, no morphing or skinning, no animation. They are parsed (or skipped) but not drawn or evaluated.
* No multitexturing (a single texture unit, as most M3G devices).
* SDL floors vertex coordinates, so a constant 0.5 pixel bias is added to get round-to-nearest.

## HD textures

`m3g_set_hd(r, dir, enable)` sets a folder with files named `tex_NNN_WxH_scale2x.png`:

* `NNN` is the **object index of the Image2D in the M3G file** (1-based, three digits);
* `WxH` is the size of the original image.

The files are used only when the bound target has `scale >= 2`. A texture without a file is enlarged at run time with
Scale2x (AdvMAME2x, edges replicated), which gives byte-identical results to the files produced by the same algorithm.
The folder is the lcdui option `--hd` in a game (`settings/hd-path.txt` in `m3gview`), never a path in the code.

## API summary

See `m3g.h` for the full list.

```c
M3GFile *file; char err[128];
m3g_load(data, size, &file, err, sizeof err);

M3GRenderer *r = m3g_renderer_create(sdl_renderer);   /* sdl_renderer: the SDL_Renderer of the target */
m3g_set_hd(r, "path/to/hd", 1);

M3GCamera *cam = m3g_camera_create();
m3g_camera_set_perspective(cam, 55.0f, 240.0f / 320.0f, 10.0f, 10000.0f);

m3g_bind_target(r, 0, 0, 240, 320, 1);                /* current clip of the 2D Graphics, scale */
m3g_set_camera(r, cam, &cam_to_world);
m3g_clear(r, NULL);
m3g_render(r, (const M3GNode *)mesh, &mesh_to_world);
m3g_release_target(r);                                /* sorts and draws */
```

Java binding map: `Loader.load` -> `m3g_load`; `Object3D.find` -> `m3g_find`; `Graphics3D.bindTarget/releaseTarget` ->
`m3g_bind_target/m3g_release_target`; `setCamera` -> `m3g_set_camera`; `clear` -> `m3g_clear`; `render(Node, Transform)` ->
`m3g_render`; `Camera.setPerspective` -> `m3g_camera_set_perspective`; `Appearance.setMaterial`, `setCompositingMode`,
`Texture2D.setBlending`, `setWrapping` -> the setters of `m3g.h`.

## Java binding (`port/src/m3gbind/`)

The classes of `javax.microedition.m3g` are native classes of the runtime (ABI: [ENGINE.md](ENGINE.md), section 10) on
top of this module. Provided: every member that `j2c --list-externals` reports for the target game, plus
`Object3D.getUserID`.

| Java | Native |
| --- | --- |
| `Loader.load(String)` | JAR resource, `m3g_load`; root-level objects (`M3GFile.roots`); `IOException` if missing or malformed |
| `Object3D.find`, `getUserID` | `m3g_find`, `user_id` |
| `Mesh.getSubmeshCount`, `getAppearance` | `nsub`, `sub[i].appearance` (`IndexOutOfBoundsException` outside 0..n-1) |
| `Appearance.getTexture`, `setMaterial` | `tex[i]`, `m3g_appearance_set_material` |
| `Appearance.getCompositingMode`, `setCompositingMode` | `compositing`, `m3g_appearance_set_compositing`; the object set is kept in `link_cm` |
| `CompositingMode()`, `set/getBlending`, `set/getAlphaThreshold`, `setDepthTest/WriteEnable` | `m3g_compositing_create`; see below |
| `Texture2D.setBlending`, `setWrapping` | the setters of `m3g.h`; values outside the constants: `IllegalArgumentException` |
| `Camera()`, `setPerspective`, `getProjection` | `m3g_camera_create`, `_set_perspective`, `m3g_camera_projection`; returns the type |
| `Background()`, `setColorClearEnable`, `setDepthClearEnable` | `m3g_background_create`, the two flags |
| `Image2D(format, width, height)` | `m3g_image_create`: opaque white pixels; `IllegalArgumentException` for a bad format or size |
| `Texture2D(Image2D)` | `m3g_texture_create` with the API defaults; sides must be powers of two up to 256 (the minimum `maxTextureDimension`) |
| `Transform` | a 4x4 matrix (`m3g_math.c`): `set`, `setIdentity`, `invert`, `transform(float[])`, `postRotate`, `postTranslate` |
| `Graphics3D` `bindTarget`, `clear`, `setCamera`, `render`, `releaseTarget` | lcdui surface ([LCDUI.md](LCDUI.md), §8), `m3g_*` calls |
| `Graphics3D.resetLights` | nothing to do: lights are not provided |

`CompositingMode()` has the defaults of JSR-184 (REPLACE, threshold 0, depth test and write on). The threshold is stored as
round(t * 255), the byte of the file format; blending outside ALPHA..REPLACE or a threshold outside [0, 1] throws
`IllegalArgumentException`. The depth flags are only stored: the renderer has no depth buffer.

**Objects under the GC.** Every `Object3D` is a wrapper `{holder, link, link_cm, obj}`. The objects of a loaded file belong to its
`M3GFile`; a hidden holder object owns the file and an `Object3D[]` with one wrapper per object, made on first use, so a
native object always gives the same Java object (`==`, `Hashtable` keys). Every wrapper points to its holder: the file is
freed by the holder's finalizer when no wrapper of it is reachable. `Camera`, `Background`, `CompositingMode`, `Image2D` and `Texture2D`
made with `new` own their native object and free it in the finalizer. `link` keeps alive an object set by the API (`setMaterial`,
the image of a new `Texture2D`); `Graphics3D`
keeps the bound `Graphics` and the current `Camera`.

**Not provided** (the target game does not use them): `Image2D` as a render target, `setViewport`, lights, picking,
animation, the getters and setters not listed above, `Loader.load(byte[], int)`. `MorphingMesh` and `SkinnedMesh` are
read as nodes only, so they have no submeshes here. `bindTarget` uses the clip of the `Graphics` as viewport; for the target game,
whose clip is the whole screen, this is the same as a full-surface viewport.

## Files

| File | Role |
| --- | --- |
| `m3g_inflate.c` | zlib wrapper and Adler-32 on the DEFLATE decoder and encoder of the engine (`src/jar/`, library `j2me_inflate`) |
| `m3g_png.c` | PNG reader (all color types and depths) and writer (compressed RGBA) |
| `m3g_load.c`, `m3g_parse_*.c` | file structure and per-class parsers |
| `m3g_scene.c`, `m3g_math.c` | scene helpers, 4x4 matrices |
| `m3g_render.c`, `m3g_mesh.c`, `m3g_clip.c`, `m3g_draw.c` | renderer: target, scene walk, clipping, sorted drawing |
| `m3g_texture.c`, `m3g_scale2x.c` | texture cache, HD files, Scale2x |

## Tool: m3gview

`port/tools/m3gview/` is a standalone program to check the module against a real file. It reads the game JAR path from
`settings/*.txt` (see its header comment) or the command line; no path is hard-coded.

| Command | What it does |
| --- | --- |
| `dump` | prints the object tree of the M3G file |
| `render` | renders every mesh to PNG, original and HD, plus a contact sheet |
| `textures` | writes the textures and checks the HD file names against run-time Scale2x |
| `scene FILE OUT.png` | renders a scene description (camera, meshes, clip) |
| `diff`, `side`, `zoom`, `bbox` | compare two PNGs: difference image, side by side, enlarged crop, silhouette box |
| `selftest` | zlib section, matrix inverse and clipped shared edges (no cracks) |

Build (MSVC, SDL2 2.30):

```
cmake -S port/tools/m3gview -B build/m3gview -DSDL2_DIR=<sdl2>/cmake
cmake --build build/m3gview --config Release
```

The tool renders on an SDL software renderer with the `dummy` video driver, so it needs no window.
