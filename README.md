# Earthsiege 2 C++

A C++26 reconstruction of Dynamix's Earthsiege 2, using the original English
Windows 95 v1.1 data. The companion analysis lives in `earthsiege2-reverse`.

The implementation includes bounded resource readers, original archive priority
rules, bitmap/font decoding, complete model hierarchies and animation, the
indexed software renderer, terrain generation and drawing, the mission compiler
and a visible SDL window. The application
currently displays the original shell backdrops; game integration is in
progress. Left/right change the preview and Escape exits.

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

## Validation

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

The fixtures are retained in `tests/fixtures`; normal builds do not require Python or the
analysis repository. Fixture regeneration uses
`scripts/export_resource_fixtures.py` with the analysis environment.

Original executable comparisons, remaining integration work and evidence
boundaries are recorded in the analysis's `docs/ANALYSIS_STATUS.md`. CI is
intentionally deferred while game integration is under development.

See [NOTICE.md](NOTICE.md) and
[assets/README.md](assets/README.md) for resource provenance and attribution.
