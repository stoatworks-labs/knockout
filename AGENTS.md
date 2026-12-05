# AGENTS.md — knockout

The why. `CLAUDE.md` has the commands.

Built 2026-11-02 at Allan's request, from a showmode session: "new resolume plugin that
creates user defined text as a mask over other content". Nothing more was specified, so
the choices below are mine and open to his veto: one effect (not a source), Inside and
Outside, any installed font, and a mask exact enough to zoom into.

Released at **v0.1.0** on 2026-11-02. **v0.1.1** adds six Arena-native presets (below) and
the fixes under "Found for v0.1.1". On macOS, Arena 7.29 has loaded v0.1.1 over its REST
API, listed and recalled every preset and drawn each as a still; nothing more of v0.1.1 has
met Resolume. v0.1.1 on Windows: Arena 7.27.1 on win-lab (Mesa llvmpipe) loaded it with every control as declared and listed and recalled all 6 presets exactly; the gate passed 8 checks and failed none (1 skipped), though the gate couldn't exercise the controls (nothing loaded into Font File).

## The one idea

A glyph is a few dozen quadratic curves. Each pixel of a glyph's quad works out, from those
curves alone, whether it is inside the glyph and its distance to the nearest edge; the
mask is a one-pixel ramp of that signed distance. Nothing is rasterised ahead of time, so
there is no resolution to run out of: Zoom 1000 is the same shader on smaller numbers.

- **Inside** is the non-zero winding number of a ray to +x over every piece, half-open in
  y so a ray through a join counts once and a ray grazing a top or bottom counts none.
  Every piece is monotonic in y (Outline.cpp splits them so), so a piece crosses a row at
  most once. Even-odd is the negative control: it empties X's middle.
- **Distance** is to the boundary pieces only, exact: the minimum of |B(t) − q| by
  splitting [0, 1] where the derivative cubic turns, bisecting each rise, then Newton.
  Not the closed-form cubic, which divides by |p0 − 2p1 + p2|² and goes wrong on the gently
  curved pieces most of a font is made of. A piece is skipped when its control box is
  further than the nearest so far.
- **The mask** is `clamp(0.5 + (sd·UnitPx + GrowPx) / Ramp)`, Ramp = 1 px + Feather; an
  Outline folds it to `0.5 + (Outline/2 − |sd|) / Ramp`. Grow, Feather and Outline are the
  same function of one distance, and `--edge` holds all of them to the README's formula.

## Decisions, and why

- **No atlas.** A signed-distance atlas (polyhedral's `Typeface`) rounds corners when you
  zoom in and has a fixed resolution; a mask people zoom into must come from the curves.
  Per-pixel cost is the glyph's piece count, culled by control box: a frame that draws the
  mask takes about 0.7 ms at 4K for the defaults on an M4 Max, 1.55 ms at Zoom 1000 into a
  stroke. From v0.1.1 the mask is drawn only when it changes (below), so a held frame is
  about 0.35 ms at 4K whatever the text.
- **Overlaps are resolved on the CPU, once per face.** Variable fonts' default instances
  (SF, New York, most Google variable fonts) draw letters as overlapping strokes. The
  winding handles the fill, but the distance would see the edge of one stroke inside the
  other: a seam when filled, a stroke through the crossbar when outlined. So every piece
  is split where another crosses it (subdivision, then Newton on A(t) = B(s)), and each
  split piece is classified by the winding just either side of its middle: inside on both
  sides means internal. Internal pieces still count for the winding and not for the
  distance (`--overlap`; the negative controls that leave them in or measure to them).
- **The anchor.** Glyph coordinates at Zoom 1000 are large numbers that differ in their
  last bits; float loses them. So the CPU works out, in double, where the frame's centre
  is in each glyph's own units (c_g), rounds that to a float (the anchor), and keeps what
  the rounding left (rest = c_g − anchor, small). The shader subtracts the anchor from
  every piece and adds `rest` to the pixel's offset from the frame's centre: every number
  it handles is as big as the pixel's distance from the middle of the screen, whatever the
  zoom. The 1000× case at the end of a long line at 4K is 0.0018 with it and 0.037 with a
  float centre (`--zoom`; `kTestFloatCentre` is the negative control).
- **CFF cubics become quadratics** within 2e-5 em: each candidate's control is where the
  cubic's end tangents meet (smooth joins, which a least-squares fit doesn't give), it is
  sampled at 32 points and accepted at 0.8 of the tolerance, since the worst deviation
  falls between samples; `--offline` measures 2000 random cubics at 513 points. Split at
  t = ½ otherwise, ten deep at most.
- **R16F mask, MAX blending.** Glyph quads overlap (kerned AV, negative Tracking); each
  glyph is its own mask and the picture is their maximum, so two letters touching don't
  sum their ramps into a dark seam. Where two letters' ink overlaps, the coverage is the
  larger of the two, not their union: an edge pixel shared by A and V can be up to half a
  pixel's coverage light. Accepted. `GLState.h` (the fleet's `HostGLState`, from v0.1.1)
  saves and restores the blend equation with everything else, because a host that finds
  MAX left behind draws everything wrong.
- **The composite** reads clip and mask texel for texel (`texelFetch`), all premultiplied:
  scaling a premultiplied colour by a coverage is masking it. Mix 0 hands back the clip
  bit for bit (`--composite`).
- **Hairlines get heavier, not fainter.** A stroke w < 1 px under the one-pixel ramp draws
  (1 + w)²/4 px of ink. A box filter would draw w, but would need a second ramp for
  Outline only; one ramp for everything was kept, and the behaviour is measured
  (`--edge`) and in the README's limits.
- **Choosing a face** is CSS Fonts 4 §5.2: the family, then style, then the nearest weight.
  The Font list is whatever families this machine has when the plugin loads, so a position
  in it means nothing on another machine (see the next point). **Font Name wins**: setting
  it (any case) beats the list; moving the list alone writes the family into Font Name; a
  typed name that isn't installed is kept as typed and the default drawn. A composition
  restore sets both, and the name wins (`--fonts`).
- **The Font list's element values are `FamilyValue`, never positions.** Arena 7.28.1 saves
  an option as its element value (`<ParamChoice name="Font" value="3837474">` is Didot) and
  never reads back a Font Name the plugin fills in: it keeps its own copy, and Resolume
  ignores `FF_EVENT_FLAG_VALUE` (afterglow's AGENTS.md). With positions as values, a picked
  family reopened as whatever sat at that position elsewhere. The value is FNV-1a of the
  lowered name folded to 24 bits (exact in a float); a taken value moves up one, so only a
  clashing pair depends on what else is installed. Checked in Arena on 2 November 2026 by
  reopening on a six-family `KNOCKOUT_FONT_DIR`: Didot came back; a missing Copperplate drew
  the default, and Arena kept its value through a re-save.
- **Left out of the list:** families whose names start with "." (Apple's mark for faces
  apps shouldn't list; Font File reaches them), faces whose glyphs are bitmaps (`sbix`,
  `CBDT`: Apple Color Emoji's `glyf` is placeholder boxes), and CFF2, which stb_truetype
  doesn't parse. Variable fonts give their default instance only, so a single-file
  variable family (SF) has one face and Weight can't vary it.
- **No shaping.** Advances and kerning pairs only. HarfBuzz would be the way to do it
  properly (MIT, but a large dependency and a font-loading rewrite); until someone asks
  for Arabic or Devanagari it isn't worth it.
- **Limits that protect the GPU:** 4096 codepoints (5000 drawn in 2 ms on the CPU is the
  test); the piece table checked against `GL_MAX_TEXTURE_BUFFER_SIZE` before upload.
- **Reveal:** glyph k at rank r_k of R steps fades in over σ = 1 + Spread·(R − 1) steps,
  alpha = clamp((Reveal·(R − 1 + σ) − r_k) / σ). Random's ranks are a PCG shuffle with a
  fixed seed, the same in every instance and every run.

## Found for v0.1.1

Each was a real defect or cost in v0.1.0, and each has a check.

- **The host's GL state.** Up to v0.1.0 only ProcessOpenGL was guarded (radar's
  `SavedGLState`), and not wholly: a draw left the program at 0, units 0 and 1 empty and
  the read framebuffer at the host's FBO; InitGL wasn't guarded at all, and building the
  screen quad left the host's vertex array and array buffer at 0. With a host pixel-unpack
  buffer bound, the mask's `glTexImage2D` read from the host's buffer and failed (GL error
  0x0502), so the picture came out wrong. **`GLState.h` is now the fleet's `HostGLState`**,
  round InitGL, every draw and DeInitGL, early failures included; it also sets what the
  passes assume (no blend, depth, scissor or cull, all channels written, unit 0 active, no
  pack or unpack buffer). `--state` dirties a host with its own bindings, runs it with and
  without an unpack buffer, and compares every item and the picture (16 checks).
- **The mask is cached.** Resolume draws each instant two or more times (preview, output,
  thumbnails), and text mostly holds still, and the glyph pass is most of a frame. It now
  runs only when the instances, the piece table, the raster or the glyph pass's uniforms
  change: `uniforms[]` in `ProcessOpenGL` is the key, compared with `maskUniforms`.
  **A new uniform the glyph shader reads must go into `uniforms[]` and the size of
  `maskUniforms`**, or the mask goes stale when only that changes (a `static_assert` keeps
  the two sizes equal, not their contents). Composite-only controls (Mask, Background,
  Colour, Mix) reuse the mask. `--cache` compares every step with a fresh instance, and the
  24th mutant (`==` → `!=` on the instance comparison) must be caught by it.
- **On Apple's software renderer a running instance and a fresh one differ** by up to
  ~2e-5 after some changes, with or without the cache (v0.1.0 does it too, drawing every
  frame). So `--cache`'s picture gate is 1e-4 there; on the GPU it is bit-exact. Don't
  tighten the software gate to "fix" it, and don't loosen the GPU one.
- **The log folder** was `mkdir -p` through `std::system`: a shell forked inside the host
  (3–8 ms), and a quote in `$HOME` ended its quoting, so no folder and no log. It is
  mkdir(2) one component at a time now. `--construct` makes the folder through a path with
  quotes in it.
- **The first constructor** reads the installed fonts' names for the Font list, the only
  place a dropdown can be declared, so it can't be deferred. Reading each face's `name`
  table once (it was read twice) and taking directory entries by `d_type` (a stat of every
  file was a third of the time) took it from ~18 ms to 12–15 ms on this Mac, once per
  process. Inside Resolume that constructor also installs the bundled presets, which
  touches the disk: never write that the constructor touches none. Constructors after the
  first are under 1 ms. `--construct` must run in its own process, so the first timed is the
  process's first.
- **The demo's buffer-texture shim needs `HostGLState`'s restore order**: unbind the buffer
  target, then 2D, then the buffer texture. The shim (`demo/wasm/gl_shim.cpp`) puts each
  buffer texture on its unit's 2D slot, since WebGL2 has no buffer textures, and throws
  if a 2D texture is bound on a unit a buffer texture holds. Change `HostGLState`'s restore
  and the demo must be rebuilt and checked with it.
- **The bench is GPU timer queries, held and moving.** It used to report wall-clock time
  with the GPU finished, which let the driver fold frames nobody read into one. Held
  redraws an unchanged frame (the cache's case); moving nudges Rotation every frame.

## Invariants

- **Parameter order is append-only** (before the About block). Hosts store parameters by
  index; a reorder breaks every saved composition.
- **Never hand the shader absolute glyph coordinates in float.** Everything goes through
  the anchor. A new pass or a new per-glyph quantity follows the same scheme.
- **Winding over every piece, distance over boundary pieces only.** Mixing those up is the
  seam bug, and two negative controls exist to catch it.
- **The harness never asks the plugin for the answer.** `--coverage` predicts from the
  test fonts' own description (polygons, and the C's eight quadratics worked out from
  `make-test-font.py`'s recipe with a brute-force distance, `quadSd`); `--stb` and
  `--real` compare with stb_truetype's rasteriser; placement comes from the README's
  formula (`placementFor`). The offline checks that do call `Outline.cpp` measure it
  against brute force. A check that reused the plugin's code would pass its bugs.
- **Two empty frames agree perfectly.** Every coverage case asserts it has edge pixels on
  screen; the 4K zoom case asserts its corner is on screen before zooming. A new case must
  do the same.
- **The test fonts are generated.** `tools/fixtures/*.ttf` are what
  `tools/make-test-font.py` writes, byte for byte; verify.sh checks. Change the script and
  rerun it, never the fonts.
- **Slug.** Eric Lengyel's GPU font renderer covers much the same ground and has been
  under a US patent. Nothing here comes from it. Don't add its band structures or its
  root-classification scheme to speed this up without checking the patent's current
  status and claims first.
- **`source/StoatworksAbout.h`, `ATTRIBUTIONS.md` and `.github/{FUNDING.yml,ISSUE_TEMPLATE}`
  are generated** by stoatworks-backend's syncs (registered 2 November 2026). Change the
  masters there; a hand edit here is overwritten by the next sync.
- **Private API: none.** Everything is FFGL 2.1 and GL 4.1 core.

## Arena-native presets (v0.1.1)

Six presets in Resolume's own preset menu, written by the fleet kit
(`~/Projects/infrastructure/stoatworks-backend/resolume-presets/`): Stencil Black, Neon
Outline, Soft Glow, Paper Cut, Poster Italic and Thin Wide. Each sets Mask, Background,
Weight, Italic, Grow, Feather, Outline, Tracking and Colour (the default orange in all six).
Ledger keyed `KO01`.

- **There is no Preset control, so every preset is Arena-only and `presets/arena.json` is
  written by hand.** Edit it, then run
  `python3 ~/Projects/infrastructure/stoatworks-backend/resolume-presets/arena_presets.py build <worktree>`,
  which writes `presets/arena/**.xml`. `cmake/ArenaPresets.cmake`
  (`arena_presets_embed(knockout_core … KO01)`) compiles that in, so commit both: the build
  needs nothing but CMake. verify.sh's "Arena presets" step runs the kit's `build . --check`
  and fails if the XML is stale; it is skipped loudly when the kit is missing
  (`ARENA_PRESETS_KIT` overrides the path).
- **Values are the host's 0..1**, not ems: Grow 0.5 is the font as drawn, Tracking 0.25 is
  0 em, Feather is squared. Choices are written by option NAME ("Outside", "Extra Bold"),
  looked up in `presets/arena-schema.json`, never by position.
- **`keep` (no preset touches them):** Font, the framing (Fit, Size, Margin, Position X/Y,
  Rotation, Zoom, Zoom X/Y), Align, Line Spacing, the reveal (Reveal, Reveal Spread, Reveal
  Order), Mix and Arena's Opacity. Text, Font Name and Font File are strings and never
  carried, nor is the About block.
- **Weight and Italic pick the nearest face the family has**, so Thin Wide on a family with
  one heavy face stays heavy. Colour only shows with Background Colour.
- **Against a running Arena:** `arena_presets.py harvest <worktree>` re-reads the control
  list into `presets/arena-schema.json` (redo it when a control changes); `check` and
  `shots` need Arena restarted on the new build, because it reads the preset folder once,
  at startup.
- **The install:** the constructor calls `installBundled` once per process, only inside
  Arena or Avenue, logging through `presetLog`, which opens the log itself because it can
  run before InitGL. It replaces only a preset it wrote and the user hasn't edited, and
  never deletes one, so a renamed or dropped preset stays on users' disks: keep the names
  stable. `STOATWORKS_ARENA_PRESETS=off` stops it. `source/ArenaPresets.{h,cpp}` and
  `cmake/ArenaPresets.cmake` are vendored by the kit's `sync.sh`: fix the master, never
  here.
- **The demo** links `demo/wasm/arena_presets_stub.cpp` in place of the installer, and
  `demo/tools/check_shaders.py` leaves `source/ArenaPresets.cpp` out of the wasm's manifest
  as it does `EffectPlugin.cpp`.
- In Arena 7.29 on macOS all six were listed, recalled exactly and drawn as stills, never
  watched moving.

## Not done

- v0.1.0 loaded into Arena on one Mac and driven over REST only (the README's Status says
  what was checked), and through the fleet's Arena gate on win-lab, on software rendering.
  v0.1.1 loaded in Arena 7.29 on the same Mac for its presets only; `HostGLState`, the
  cached mask and the log folder are proven by the harness, not watched in Arena. v0.1.1 on
  Windows: Arena 7.27.1 on win-lab (Mesa llvmpipe) loaded it with every control as declared and listed and recalled all 6 presets exactly; the gate passed 8 checks and failed none (1 skipped), though the gate couldn't exercise the controls (nothing loaded into Font File). Never in Avenue, never played by hand, never on a Windows GPU,
  never timed inside Resolume.
- No Preset control (the six presets are Arena-only) and no OpenFX port.
