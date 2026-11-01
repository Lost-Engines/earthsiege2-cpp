# Earthsiege 2 C++

A C++26 reconstruction of Dynamix's Earthsiege 2, using the original English
Windows 95 v1.1 data. The companion analysis lives in `earthsiege2-reverse`.

The implementation includes bounded resource readers, original archive priority
rules, bitmap/font decoding, complete model hierarchies and animation, the
indexed software renderer, terrain generation and drawing, the mission compiler
and a visible SDL window. The shell controller includes registration, practice settings, preferences, native save
slots, campaign briefings, the route map, crew assignment, weapon fitting,
component repairs, chassis construction and the armory. Its input flow is tested separately
while it is being connected to the application. The application currently displays the original shell
backdrops; game integration is in progress. Left/right change the preview and
Escape exits. An assembled mission preview draws the original sky, terrain,
buildings and equipped HERCs together.

## Build and run

Requires CMake 3.30 or newer, a compiler with C++26 mode and SDL 2.0.18 or newer.
On Linux, install the SDL2 development package, then run:

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
./build/earthsiege2
```

Original resources are included in `assets/game`. `--data DIRECTORY` selects an
alternate installation or a directory containing its VOL files. Launching with
no options opens a window. The canvas uses square pixels, integer scaling and
black borders when a resized window does not match its aspect ratio.

`--scale N` chooses the initial integer scale. `--inspect` lists the effective
resources and their source archives. `--frames N --screenshot output.ppm` runs a
bounded window capture for automation.

An original compiled mission can be inspected with:

```sh
./build/earthsiege2 --script /path/to/SCRIPT.DAT --squad /path/to/PLAYER.MEC
```

In this inspection mode, WASD moves the camera, Q/E changes height, Shift speeds
up movement and holding the right mouse button turns the view. Actors retain
their initial poses; this mode does not yet simulate a battle.

## Validation

The shell widget paints match 84 original v1.1 reference cases, including clipped text, accented characters, pressed captions, caret placement, panel hatching and palette remapping. The harness runs the original widget and string-placement instructions with host adapters for elementary raster operations, glyph blits and the window context.

```sh
ctest --test-dir build --output-on-failure
```

Resource fixtures come from the independent Python analysis readers, including
all effective payload checksums and decoded image/font/palette/string contents.
The model comparison covers every hierarchy field, material, BSP node and
animation table. Integer tests include 256 rotations captured from the original
executables, 4,096 transform compositions, 4,096 arithmetic boundary sets and
8,192 original-generator draws. The mission compiler matches 156 original
compilations, including 34 campaign continuity cases, and 400 debrief selections
with their exact text, flags and final random-generator states. Another 1,536
frame comparisons cover solid polygons, lines, palette contours, affine textures
and perspective textures, including the high-resolution path. Complete model
rendering matches 483 polygon frames and 599 billboard frames. Animation matches
27,487 original snapshots across all 29 animation lists, including transitions,
reverse playback and root movement. Texture packing matches 20 original layouts
covering 872 frames and 47 pages. Another 420 complete frames check bare and
equipped HERCs across all chassis, joint remapping and ten distance/detail
combinations. Empty hardpoints remove the original placeholder geometry.
Terrain checks cover all 39 grids, 10,296 original height queries and 22 pad/flattening
cases. Environment checks include 120 original sky frames, all ten palette-range
tables and 1,024 fog selections. All 60 visibility regions and 8,674 cell visits
match, as do 60 complete ground frames and their 11,622 draw commands. Mission
assembly matches 123 analysis snapshots with 4,179 actor placements, including
base footprints, shared group members and the captured original starting squad.
Another 256 original cases cover mixed-object filing and per-cell drawing order.
Distance shading matches 8,580 original band selections. Eleven assembled
frames match every indexed pixel, covering all ten environments at both native
resolutions, 78 object draws and 2,629 ground polygons. These use explicit
mission snapshots, default actor poses and controlled texture-bank packing;
they do not yet include live simulation, the cockpit or effects.

Campaign checks compare sixteen generated careers across startup seeds and
skill settings, including complete saves, pilot rosters, stock, mission scripts,
briefings and PLAYER.MEC. Another 33 original save restorations check stock order
and stale tails; eight exports cover sparse loadouts and all squad sizes. All
420 campaign decision cases and 11,264 promotion results match the original
shell. The three replay squads also round-trip without adding an unlock trailer.
Post-mission accounting matches 80 complete original debriefs and their final
random states, including repairs, salvage, construction, pilot losses and campaign
endings. Two consecutive fifty-mission histories match every compiled mission
and resulting save. These histories supply battle results explicitly. Another
36 launch comparisons cover all practice missions, all chassis and difficulties,
day/night and ammo/damage choices, and the three instant-action missions.
Crew editing matches 240 complete original save-state changes. Component repairs
match 2,535 original cases across every chassis and all repair-band boundaries.
The shell workflow test covers fitting and returning stock, crew reassignment,
purchases and refunds, scrap confirmation, launch refusal and saving an
unassigned player without changing the last simulator handoff.

The fixtures are retained in `tests/fixtures`; normal builds do not require Python or the
analysis repository. Fixture regeneration uses
`scripts/export_resource_fixtures.py` with the analysis environment.

Original executable comparisons, remaining integration work and evidence
boundaries are recorded in the analysis's `docs/ANALYSIS_STATUS.md`. CI is
intentionally deferred while game integration is under development.

## Deliberate fixes

Shell captions are repainted once per frame. The original can repaint a button's
child label separately at a different baseline, leaving both impressions visible
(for example, `ACCEPT` after entering a pilot name). The new shell preserves the
original widget geometry and readout baselines without retaining stale caption
pixels. The original registration refresh paths are `0043bdee` and `0043bfe1`
in v1.0; the equivalent v1.1 widget paints are covered by the reference fixtures.


An incomplete HERC's bay picture can ask for a frame beyond its construction
artwork bank. The original reads beyond the frame table. Here the missing piece
is omitted; the surrounding construction artwork and build state are preserved.

Four building roots in `BASES_AN.DTS` contain 18 BSP records whose transform
indices exceed the model's transform array. The original renderer reads beyond
that array at some distant detail levels. Guarded original-code fixtures
reproduce five invalid reads in twelve views in each of four supplied builds.
The scene renderer treats only those invalid references as object-space planes,
using the format's existing `-1` sentinel. Archive data and valid references
remain intact. Details and original traces are in the analysis's
`docs/ENVIRONMENT_AND_RENDERING.md` and `analysis/rendering/native-invalid-bsp.json`.

The campaign reward loop stops at its 22 valid weapon-table entries. The
original continues seven entries into adjacent executable data; no supplied
mission writes those seven flags. The native comparison covers those inputs
and verifies that they are safely ignored here. See the analysis's
`docs/CAMPAIGN.md` for the original defect and its scope.

See [NOTICE.md](NOTICE.md) and
[assets/README.md](assets/README.md) for resource provenance and attribution.
