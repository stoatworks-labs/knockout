# knockout

User-defined text as a mask over the clip, for Resolume Arena/Avenue: one FFGL effect,
drawn per pixel from the font's own curves. C++/GLSL, CMake MODULE → universal `.bundle`
(macOS) and an x64 `.dll` (Windows, built by CI and `release.yml`). MIT.

| | id | display name | bundle | type |
| --- | --- | --- | --- | --- |
| text as a mask: Inside, Outside, on any Background | `KO01` | `SW Knockout` | `Knockout.bundle`, `com.stoatworks.ffgl.knockout` | effect |

Read `AGENTS.md` before touching the anchor arithmetic (`ProcessOpenGL`'s per-glyph
centre and the shader's `glyphAnchor`), the boundary/internal split in `Outline.cpp`,
the cubic tolerance, or the order of the parameters (hosts store them by index).

## Commands (CMake)
- Configure: `cmake -B build -DCMAKE_BUILD_TYPE=Release`
- Fast dev build: add `-DCMAKE_OSX_ARCHITECTURES=arm64`
- Build: `cmake --build build -j8`
- Install to Resolume: `cmake --install build` (into Arena's Extra Effects)
- Render offline: `./build/kotest --system-fonts --out /tmp/frame.png`. Without
  `--system-fonts` the harness sees only the test fonts in `tools/fixtures`.
- Settings: `--set "Text=Last\\nOrders" --set "Font Name=Didot" --set "Italic=1"
  --set "Mask=Outside" --set "Background=Colour"`; numbers are the host's 0..1
- List parameters (and every dropdown's elements): `./build/kotest --list`
- Press something later: `--at 30 "Reveal=0.5"`; several frames: `--frames 60`
- A clip through it: `ffmpeg -i in.mov -vf scale=1280:720 -f rawvideo -pix_fmt rgba - |
  ./build/kotest --system-fonts --pipe --size 1280x720 --script cues | ffmpeg -f rawvideo
  -pix_fmt rgba -s 1280x720 -i - out.mp4` (cue sheet: `frame Name value` lines)
- Remake the test fonts: `python3 tools/make-test-font.py` (verify.sh fails if the
  committed TTFs differ from what it writes)

## Verify
- Everything: `tools/verify.sh` (`OXBOW=` points at an oxbow binary if
  `~/Projects/resolume/oxbow/build/oxbow` isn't built).
- **No GL** (`--offline`): the control mappings invert, the ends and middles are where
  `Controls.h` says, CSS weight matching, 2000 random cubics within tolerance of their
  quadratics, every fixture piece monotonic in y, the CPU winding and distance against
  the polygons, the disc's distance against brute force, overlap resolution, text
  decoding, shader pieces under 15 000 bytes, parameter names and ranges, the About line.
- **The mask against the shapes**: `--coverage` (every pixel against the test fonts'
  polygons and, for the C, its eight quadratics, at two rasters, 0.005 tolerance),
  `--zoom` (an edge at 10×/100×/1000×, and 1000× at the far end of a line at 4K),
  `--edge` (Grow, Feather, Outline; hairlines), `--overlap`, `--winding`, `--stb`
  (against stb_truetype's rasteriser).
- **Where the text goes**: `--layout` (advances, kerning, tracking, lines, alignment),
  `--fit`, `--transform`, `--reveal`.
- **The rest**: `--composite` (Inside/Outside × four Backgrounds × Mix), `--state` (16
  checks: a host with its own program, vertex array, buffers and textures bound, with and
  without a pixel-unpack buffer, through InitGL, every draw and DeInitGL; every item handed
  back and the picture a clean context's), `--resize`, `--fonts` (choosing a face),
  `--text` (escapes, limits), `--controls` (no dead control), `--cache` (4 checks: an
  unchanged frame keeps the mask; each of 19 changes redraws it only if it should, and the
  picture equals a fresh instance's, bit for bit on the GPU, within 1e-4 on software).
- **Load cost**: `--construct` (4 checks; must run in a process of its own, so the first
  constructor timed is the process's first): the first constructor, the five after it
  under 1 ms, no folder made by a constructor, InitGL making the log folder through a path
  with quotes. `--system-fonts --construct` times this Mac's fonts (verify.sh's "Load cost").
- **This Mac's fonts**: `--system-fonts --real` (real TrueType, CFF and variable faces
  against stb_truetype), `--system-fonts --bench` (GPU timer-query time per frame, held
  and moving: held redraws an unchanged frame, moving nudges Rotation every frame).
- The checks can fail: `./build/kotest --negative` (8 wrong models), `tools/mutate.sh`
  (24 mutants, ~40 s: one copy, one build, each mutant recompiles one file).
- `KOTEST_RENDERER=software` runs any of it on Apple's software renderer.
- `KOTEST_DUMP=<folder>` makes `--stb` and `--real` write their masks and stb's as PNGs.
- The Arena presets are current: verify.sh's "Arena presets" step runs the kit's
  `arena_presets.py build . --check` (path overridable with `ARENA_PRESETS_KIT`; skipped
  loudly without the backend checkout).
- The demo's shaders and wasm are still the plugin's: `python3 demo/tools/check_shaders.py`
  (it leaves `EffectPlugin.cpp` and `ArenaPresets.cpp` out of the wasm's manifest; the
  wasm links `demo/wasm/arena_presets_stub.cpp` in place of the installer).

## Arena presets
- SW Knockout (`presets/arena/Video Effects/SW Knockout/`) has six, all Arena-only (there
  is no Preset control): Stencil Black, Neon Outline, Soft Glow, Paper Cut, Poster Italic,
  Thin Wide. Ledger `KO01` (`arena_presets_embed(knockout_core … KO01)`).
- **`presets/arena.json` is hand-written.** Edit it, then
  `python3 ~/Projects/infrastructure/stoatworks-backend/resolume-presets/arena_presets.py build <worktree>`
  for `presets/arena/**.xml`, compiled in by `cmake/ArenaPresets.cmake`. Commit both: the
  build only embeds the XML. Choices are by option NAME, looked up in
  `presets/arena-schema.json`; values are the host's 0..1.
- `keep`: Font, Fit, Size, Margin, Position X/Y, Rotation, Zoom, Zoom X/Y, Reveal, Reveal
  Spread, Reveal Order, Align, Line Spacing, Mix, Opacity. Text, Font Name and Font File are
  strings and the About block is text and buttons: never carried.
- `presets/arena-schema.json` is `arena_presets.py harvest <worktree>` against a running
  Arena; redo it when a control changes. `check` and `shots` need Arena restarted on the
  new build (it reads the preset folder once, at startup).
- `source/ArenaPresets.{h,cpp}` and `cmake/ArenaPresets.cmake` are vendored by the kit's
  `sync.sh`; edit the master. The constructor calls `installBundled`, which writes only
  inside Arena/Avenue, once per process, and never deletes: keep preset names stable once
  shipped. `STOATWORKS_ARENA_PRESETS=off` stops it.

## Notes
- **Two passes.** Glyph: one instanced quad per glyph into an R16F mask, MAX blending,
  per pixel the winding over all the glyph's pieces and the distance to its boundary
  pieces. Composite: the clip, the mask and the Background, texel for texel.
- **Pieces** are y-monotonic quadratics (a straight piece flagged), two RGBA32F texels
  each in a texture buffer, uploaded once per face and text. Instances are three texels
  each, rebuilt every frame on the CPU in double.
- **The mask is cached.** The glyph pass runs only when the instances, the piece table,
  the raster or the uniforms in `uniforms[]` change (`maskUniforms` is the key). A new
  uniform the glyph shader reads must go into both, or the mask goes stale. Mask,
  Background, Colour and Mix are composite-only and reuse it.
- **`GLState.h` is the fleet's `HostGLState`**, round InitGL, every ProcessOpenGL and
  DeInitGL, early returns included.
- **Fonts**: the scan reads only each face's `name`, `OS/2` and `head` tables (the `name`
  table once per face; directory entries by `d_type`, a stat only for links); stb_truetype
  parses the outlines and kerning of the one face in use. `KNOCKOUT_FONT_DIR` replaces the
  OS font directories (the harness points it at `tools/fixtures`). The scan runs in the
  first constructor (12–15 ms, once per process); inside Resolume that constructor also
  installs the presets, so never write that it touches no disk.
- All host parameters are 0..1 and mapped in `Controls.cpp`; options hold the element
  index -- except Font, whose elements hold `FamilyValue` (a hash of the family's name).
  Arena saves an option's element value and never reads back the Font Name the plugin fills
  in (Resolume ignores `FF_EVENT_FLAG_VALUE`), so that value is what carries a picked family
  to another machine. Never give the Font list positions as values again.
- GLSL reserved words (`patch sample input output filter common active half layout flat
  packed smooth`, `noise1`–`noise4`) must not be identifiers; `verify.sh` greps for them.
  Every shader piece stays under 15 000 bytes (MSVC C2026).
- Override `SetTextParameter` to return `FF_SUCCESS` for the About block, or no host can
  instantiate the plugin.
- `knockout_core` is an OBJECT library: the plugin registers itself from a file-scope
  constructor nothing references.
- The macOS build must be universal. Check with `lipo`, never the build log.
- **Generated, do not edit:** `source/StoatworksAbout.h` (`stoatworks-backend/scripts/sync-about.py`,
  from the website's `projects.json`), `ATTRIBUTIONS.md` (`sync-attributions.py`),
  `.github/FUNDING.yml` and `.github/ISSUE_TEMPLATE/` (the backend's sync scripts). Edit the
  masters there.
- **Releasing:** a `v*` tag runs `release.yml` (universal `.bundle` + `.dmg`, x64 `.dll` +
  NSIS installer, zips); a dispatch builds the same and publishes nothing, which is the DLL
  to gate in Arena on win-lab. `wincheck.ps1 -Params` counts the controls plus the About
  block's text and four buttons (35); change it when either changes.
