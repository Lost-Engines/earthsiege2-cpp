# Acknowledgements and provenance

The resource readers and platform code build on Lost Engines' Earthsiege C++
project. Earthsiege 2-specific work follows the independent
analysis and native executable comparisons in `../earthsiege2-reverse`.

Format and function leads were cross-checked with the MIT-licensed Open Siege
and Herculan research. The pinned Herculan revision is
`efaf7b1e25b1dd0536730d789ab6c3f677430603`. The analysis repository's
`reference_sources/README.md` records the sources and their scope. The mission compiler also adapts the loading, merge and export rules in
Herculan's `MissionGenerator.cs`; its MIT notice is retained in
[licenses/HERCULAN-LICENSE.txt](licenses/HERCULAN-LICENSE.txt). Its output is
compared independently with captures from the original VSHELL executable.
Terrain height queries, frustum clipping and the polygon cell walk also adapt
Herculan's `HeightGrid`, `TerrainVisibleRegion` and documented cell-walk rules.
Original DBSIM instruction traces and full-frame fixtures verify these paths.
The shell save layouts, campaign catalogs and campaign consumer addresses also
use that research, checked against the supplied VSHELL binaries.

Original Earthsiege 2 artwork, sound, recordings and game data belong to their
respective rights holders.

The shell widget implementation also uses the MIT-licensed Herculan shell documentation and `ShellChrome.cs` as references. Its drawing rules were checked against the original v1.1 executable with the separately maintained `native_shell_paint.py` harness.

The hangar implementation also adapts Herculan's `ShellBayPictures`,
`ShellRepairDiagrams`, crew, armory and hangar consumers. Crew mutations and
component-repair accounting are compared independently with the original v1.1
executable. The retained MIT notice applies to these references and adaptations.

Shell movie IDs, placement, startup ordering and sound-selection rules also use
Herculan's attributed shell research. Movie and music decoding use FFmpeg shared
libraries. The release packages include FFmpeg 8.1.2 under LGPL 2.1 or later.
See `licenses/FFmpeg-LGPL-2.1.txt` and `source/` in the package for the
licence, unmodified source archive and build script. You can replace the shared
libraries in `lib/` (beside the executable on Windows) with ABI-compatible
builds. Source builds normally use the system FFmpeg libraries. The illustrated
manual was exported by the analysis's attributed WinHelp extraction tools.

Walking control and recovery also adapt the MIT-licensed Herculan
`MechObject.Locomotion` research. Original instruction comparisons cover the
resulting C++ state. Herculan's optional per-tick acceleration scaling is not
used: the retail game applies those acceleration increments directly.

Terrain ray and slope traversal also adapt Herculan's `HeightGrid.RayWalk`.
The C++ comparisons use original v1.1 instruction captures, preserving its
failed-intersection handling and the original diagonal-plane arithmetic.

AI state mapping and sensor virtual-function roles also use Herculan's
`BehaviourState`, `MechObject.Ai` and `Detection` research as references. The
independent analysis and original executable fixtures establish the port's
integer behavior, including original LOS cache and shared-transform quirks.

Windowing and input use GLFW; PCM output and WAV decoding use miniaudio.
CMake pins source downloads and verifies their hashes. Their upstream licence
notices remain in the downloaded dependency sources. The GLFW presentation,
viewport and user-directory helpers are adapted from Earthsiege C++.
