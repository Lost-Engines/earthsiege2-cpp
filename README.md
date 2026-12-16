# Earthsiege 2 C++

A C++26 reconstruction of Dynamix's Earthsiege 2, using the original English
Windows 95 v1.1 data. The companion analysis lives in `earthsiege2-reverse`.

The implementation includes bounded resource readers, original archive priority
rules, bitmap/font decoding, complete model hierarchies and animation, the
indexed software renderer, terrain generation and drawing, the mission compiler
and a GLFW application. Normal startup plays the introduction and opens the
original shell. Registration, practice settings, preferences, save slots, campaign
briefings, the route map, crew assignment, weapon fitting, component repairs,
chassis construction and the armory are interactive. The original recorded shell
music, click sounds, AVI presentations and illustrated manual are included.

Launching a mission opens a live cockpit. Walking and flying movement, AI,
weapons, collisions, reinforcements and mission rules run together. The cockpit
displays the original canopy, compass, energy, throttle, shield gauges, weapon
console and scanner, target brackets and direction arrows, speed, clock and
waypoint markers. Returning from a mission settles damage, salvage and kills,
shows the debrief and prepares the next mission. Death and campaign defeat offer
a replay from the pre-mission autosave. Explosions cast dynamic lights; destroyed
components throw their original wreckage and gun models, with attached fires.
Gun and missile towers and landed transports fire their weapons. Convoys follow
routes and formations, with surviving vehicles taking over a lost leader.
Computer warnings use the original scrolling ticker, recorded voice and alert
tones. Squadmates answer with their recorded speech, animated portraits and
subtitles. Training difficulty, unlimited ammunition and player protection follow the
original shell settings. Protection still allows shield damage.
Training missions display the original instructions and play the
instructor recordings. Weapons, impacts, footsteps, fire loops and cockpit tones
use the original sound catalogue. CD music streams from the included lossless
tracks. Footsteps move the world projection behind the canopy; hits shake the
cockpit and flash the original impact palette. We compare the simulator against 59 controlled
v1.1 runs, including repeat visits and short prefixes. The three shipped demos also have
complete-process comparisons, with two documented departures from an original
pointer-derived animation timer. In 514 complete cockpit frames, the pixels, palette
and presentation random state match the original during idle, movement, side glances,
heads-down view changes, Razor flight, assault combat, lunar deployment, the first ten campaign missions, sound-enabled combat and
the death camera. Further missions can extend the retained comparison coverage.

## Download and run

[GitHub Releases](https://github.com/Lost-Engines/earthsiege2-cpp/releases/latest)
provides archives for Linux x86-64, Windows x86-64 and Apple Silicon Macs.
Extract the whole folder and run `earthsiege2` (`earthsiege2.exe` on Windows).
Keep the game, manual and shared libraries together. Saves live in your user
profile. `SHA256SUMS` covers all three archives.

Every code change on master builds Debug and Release on all three platforms.
CI runs the regression suite on each platform and exercises a real GLFW
window and audio callback on Linux. It also unpacks each archive and plays
the start of a demo from outside the game folder. Only the Release archives
go on the release page. Debug archives are available from the workflow run.

To reproduce the portable build, run `scripts/build-ffmpeg.sh "$PWD/build-av"`,
set `PKG_CONFIG_PATH="$PWD/build-av/lib/pkgconfig"` in the environment and
add `-DEARTHSIEGE2_FFMPEG_ROOT="$PWD/build-av"` to the CMake configure command.
Use a fresh build directory. `cmake --install build --component Runtime --prefix
"$PWD/package/earthsiege2-cpp"` stages the files.

## Build and run

Requires CMake 3.30 or newer, a compiler with C++26 mode, OpenGL, pkg-config
and FFmpeg development libraries (`libavformat`, `libavcodec`, `libavutil`,
`libswscale`, `libswresample`). CMake builds GLFW from upstream `master`. It also downloads miniaudio.
GLFW handles windows, keyboard, mouse and joysticks; miniaudio handles WAV
conversion and audio output. FFmpeg still decodes movies and streamed music.

On Debian-based systems, install the development packages with:

```sh
sudo apt install libgl1-mesa-dev libxrandr-dev libxinerama-dev libxcursor-dev \
  libxi-dev libwayland-dev wayland-protocols libxkbcommon-dev pkg-config \
  libavformat-dev libavcodec-dev libavutil-dev libswscale-dev libswresample-dev
```

Then run:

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
bounded window capture for automation. `--skip-intro` starts directly at the
menu; `--no-movies` disables all AVI presentations and `--no-audio` leaves the
audio device closed. Saves and preferences use the per-user data directory
(on Linux, normally `~/.local/share/lost-engines/earthsiege2`). `--save-dir PATH`
selects another directory. Original game resources are never used for saves.

Mission music follows the original launch order: tracks 2, 3, 4, 5, 6, then 2
again. Training missions have no music. `assets/game/CD` contains all six
reference CD tracks as verified FLAC files; track 7 is retained for listening but
is not selected by the simulator. Alternate installations can provide a `CD`
folder containing `track02.flac` through `track06.flac`; WAV, Ogg and MP3 are also
accepted. Music mutes and resumes from the same position. Ordinary pause panels
leave audio playing; focus loss suspends it. No ROMs or external synthesizer are
needed for Earthsiege 2's recorded soundtrack and voices.

Esc, Space or a mouse click skips a playing movie. Skipping either introduction
part also skips the remaining part. The Online Manual button opens the bundled
illustrated manual in the default browser.

An original compiled mission and its squad can be run directly with:

```sh
./build/earthsiege2 --script /path/to/SCRIPT.DAT --squad /path/to/PLAYER.MEC
```

In a live mission, arrows or the keypad drive, J/K turn the torso, I/M tilt it,
Backspace centres it, keypad 5 stops, and Space fires. W selects the next weapon
(Alt+W the previous); L toggles linked fire. Enter cycles forward targets,
apostrophe selects the nearest and semicolon clears selection. R toggles radar.
Alt+D drops a nav marker at the current position. P pauses, Q opens mission
status and Ctrl+Q asks to exit. In the Razor, the
movement pair controls roll and pitch; J/K control rudder and keypad +/- throttle.

The live forward cockpit now includes weapon rows, ammo and capacitor gauges,
shield allocation labels and the scanner. Number keys select weapon rows;
Alt plus a number toggles membership of the current fire group. The backtick key
cycles the three groups, W and Alt+W cycle their weapons, and L links matching
paired weapons. T toggles automatic turret tracking. Brackets adjust shield
allocation, and plus/minus adjust weapon power. Alt+R cycles scanner range;
R changes passive/active radar. The corresponding console and scanner buttons
also accept clicks. F1 shows player/squad status, F2 opens Flash Comm, F3 shows
the rotating navigation map, F4 restores the scanner, and F5 shows the selected
target. F6 opens the missile camera. On all pages except F4 a small scanner
on the windscreen shows contacts and the direction of the turret.
Arming an EO launcher selects the camera automatically. Hold Space and use the arrow keys to guide the missile. Releasing Space leaves
the missile flying straight. SELECT cycles the F1 roster or the F5 targets.
Status pages include the original damage diagrams, condition labels and
selection scramble. Left clicks activate on release over the pressed control;
releasing outside cancels. Right clicks act on the release position.

Click the left or right edge of the forward cockpit to glance sideways.
Click the opposite edge to return. The bottom edge opens the heads-down
map and the top of that display returns to the forward view.

In Flash Comm, click an order or select it with A/G/H/O/C/E/F. Comma and period
move through the list; X or XMIT sends it. Double-clicking an order also sends it.
Alt plus its letter sends an order from other screens. SCAN/EMCON and
FIRE AT WILL/HOLD FIRE change after an accepted transmission. Squad members
apply these orders, with the original voices, portraits and captions.
F7 opens the heads-down command map; F8 opens damage detail. On the map, arrows
pan, +/- zoom, and keypad 5 recentres. Select a squadmate with 1-3 or its portrait,
choose an order, pick its target or location if required, and press X to transmit.
Backspace cancels. S, I and W select structural, internal and weapon damage;
left/right select the inspected HERC and up/down change category. F1-F6 return to
the forward cockpit. Escape toggles forward/heads-down. F9 and F10 look left and
right; Escape returns forward. V opens the outside view. Arrows orbit, with
Space held to zoom; Enter or Tab alternates camera and HERC control. N visits
squadmates, and V or Escape returns inside. Each HERC retains its own camera.
Ctrl+F from outside opens the free camera.

F11 shows the mission objectives. Q reports mission status and the first
unfinished objective. P pauses; Ctrl+Q opens the exit confirmation. Return
activates the focused button, Tab or Insert moves focus, and Escape cancels.

F12 or Alt+P opens in-mission preferences. Music, effects, message modes, terrain
range/textures and HERC/structure/effect detail apply immediately. The mission
pauses while the preview orbits the player; CONTROLS freezes that background.
Closing the panel restores the previous view and saves only its own settings,
preserving unrelated preferences. The controls panel reproduces the original
walking and Razor bindings. Joysticks, throttles, rudders and POV hats work
through GLFW, including button actions and chase view. Backslash centres the legs
under the torso; Backspace centres the torso on the legs. Axis reversal settings
come from the original `DATA/KEYJOY.CFG`, with an optional `keyjoy.cfg` override
in the user save directory.

Add `--preview` for the static inspection camera. WASD moves, Q/E changes height,
Shift speeds up movement and right drag turns the camera. Escape exits inspection.
Omitting `--squad` also selects inspection, since there is no player to control.
Interactive flight waits for at least 40 ms between updates. A slow frame
produces a single longer simulation step, with the same cap as the Windows
game. The presentation clock runs separately. `--frames` uses repeatable
fixed steps for inspection and recorded demos keep their own timing.

## Mission integration

The mission world now joins component damage, shields, articulated collision,
weapon charging and locks, radar contacts, and staged building destruction to
shared model poses. Wreck replacement updates both the renderer and movement
collision. An integration check walks the captured opening mission, fires through
an enemy's actual geometry, checks shield interception and undeployed actors,
follows travelling bullets and beam lifetimes, and completes a building collapse.
Walking AI follows authored orders, acquires targets, aims and fires into live
collision geometry. Native captures additionally cover world-point aiming,
combat ratings and ramming movement. The launch-speed connection matches 24
original dispatch captures covering
walkers and flying HERCs. The live mission driver now advances ground and aircraft
AI, movement, weapons, reinforcements and mission rules together. Five authored
missions run with both player chassis classes in integration tests. The GLFW host
uses this same driver. Remaining connections are tracked in [Mission runtime](docs/MISSION_RUNTIME.md).

Armed structures use their original acquisition, aiming, barrel transforms and
firing windows. The transport tracks three independent stations and loses their
weapons as its components are destroyed. Convoys retain the original terrain
alignment, formation offsets, collision rollback and reverse recovery. Comparisons
cover 4,096 tower updates, 4,096 transport updates, 4,096 complete convoy updates
and 2,048 vehicle contact tests against the v1.1 executable. Live checks also
exercise firing, hits and leader replacement in authored missions.

## Effects

Live damage uses the original forty-explosion, 150-debris and ten-fire pools.
Wreckage retains authored orientation, mass, child bursts and texture bindings.
Lost guns use the separate `MECHWPN2.DTS` library. Fire follows the damaged model
attachment and respects the Moon's restrictions. Explosions contribute up to
three dynamic lights, selected and attenuated separately for each drawn object.
Finished effects release their slots during drawing; an explosion's light stays
for one additional draw, as in the original.

Native instruction captures check 2,048 full debris group constructions, 1,024
weapon losses, 2,048 velocity launches, 2,048 debris updates, 2,048 attached-fire
updates, 176 explosion lifecycles and 8,192 light selections. They retain RNG
state where the original uses the simulation generator. Pool/model allocation,
terrain queries and audio output are explicit fixture boundaries. The joined
check fills the pools, follows lifecycles, moves fire attachments and renders a
real mission HERC's destruction. Full original battle-frame comparisons also
check these effects in the live compositor, as described below.

## Validation

A further 108 original model frames check Outlaw and Samson with standing,
walking and death poses, bare and fitted weapons, multiple headings and up to
three lights. Both retail Win95 executables produce the same expected images.
The test preserves the original saved-node lighting behaviour and texture-edge
history between polygons.

All 93 bundled AVIs decode to 15,323 source RGB frames and 178,935,528 bytes of
44,100 Hz stereo PCM matching independent FFmpeg captures. Decoding is streamed;
AVI timestamp gaps hold the preceding picture. The audio test accepts two
complete sets of checksums because FFmpeg's SIMD and portable resamplers
round differently. Both have identical sample counts. These comparisons establish
agreement with FFmpeg, not with the original Windows codec implementations.
Desktop input checks cover registration, hangar tabs, mission inspection,
returning to the shell and closing the application. Separate window checks cover
intro skipping, credits, the campaign location sequence and mission briefing films.

All 7,060 input records in the three original demos round-trip byte for byte.
Their device packets and 1,024 synthetic steering/latch cases match the original
input routine. Mission orchestration matches 2,048 original tick traces, including
freeze, single-step, deferred effect removal, group deployment and ending dialogs.
The subsystem callbacks are controlled in those tests. Separate complete-process
captures now compare 251,232 tick snapshots and 1,998,171,880 values, including the full demo runs. They cover actor ordering,
movement, AI, skeletons, combat, sensors, projectiles, flags and simulation RNG.
The 59 controlled v1.1 cases cover driving and turret control, four-member squads,
building and HERC destruction, all four missile ammunition types and Razor
flight, plus the first four training missions through their success dialogs
and byte-exact original `RESULTS.DAT` files. Assault, escort and reconnaissance
recordings add live battles, escort failure and player death. A second reconnaissance
capture checks explosion and fire pools on every tick, including ownership,
render class, frame timers and delayed removal. Defence training adds a further unmodified prefix and
separately labelled original runs with the destroyed-building bounds guard,
including a complete defence outcome on tick 7,917. Later campaign openings
C2_10, C4_10 and C5_10 add radar-mast LOS, boundary-status initialization and
lunar terrain. C5_04 adds delayed base and enemy deployment through a disabled-player
ending on tick 3,349, with identical result bytes and a matching campaign debrief.
Their earlier shell progression uses supplied battle outcomes;
these are not complete played campaigns.
The long assault adds a death outcome at tick 6,055, identical result bytes and
its own unchanged-prefix/guarded-run pair.
The ten Alpha missions carry one pilot's results through the original shell.
A failure in C1_02 leaves only two buildings standing at Alpha base. The pilot
recovers, flies the loaned Razor, switches back to the Outlaw, completes the
listening post upload and comes home to defend the base. The earlier losses
already exceed the limit for the last mission. Both C1_02 and C1_10 need the
documented bounds check in the original simulator.

For a separate chapter transfer we gave the shell nine wins and played C1_10
with the base intact. The next launch into Delta and its return also match.
In Omicron we processed the same patrol twice, with and without automatic
repairs, then played both versions of the next mission. The 5,688-unit
difference in salvage and the damage on the cockpit displays agree with
the Windows game. Across 33 completed battles we check 34 debriefs and
16 launches from earlier results, including the crew, inventory, mission
flags, compiled script, save bytes and random state.

The protected Apocalypse finishes the night escort on tick 13,021. With
skill raised one step or protection switched off, the same input ends while
the mission is still in progress. The separate C5_10 victory follows 49
supplied wins and reaches the campaign ending on tick 4,163.
[The runtime notes](docs/MISSION_RUNTIME.md#campaign-and-cockpit-comparisons)
describe the histories, controls and five images outside the exact count.

These longer runs exposed and fixed an interrupted pivot-stop animation error,
Arachnitron blast ownership and self-destruction ordering, and disabled weapon
rows that incorrectly retained their ammo or charge meters.
The Landskimmer profile audit found only three active `SKIMMER.DAT` fields:
nominal speed, bank limit and target name. Mutating its other fifteen numeric
words in four original builds did not change the checked constructor or control
paths. Several retain names from Earthsiege 1's older movement system; ES2 uses
the separate `SKIMMER.FM` flight model. The existing implementation already reads
the active fields.

The missile runs include acquisition, EO steering and release. A v1.0 run matches through tick 328; its next visibility
check differs because of the documented older terrain-ray bug. The reference
remains v1.1. See [process comparisons](docs/MISSION_RUNTIME.md#complete-original-process-comparisons).

Walking control matches 11,100 original gait snapshots across all twenty walking
chassis. Another 13,400 steps check pivot stops interrupted by renewed turning or
walking, including the original exit-rate reset when a stop is already pending. A further 23,040 snapshots cover slopes, damage limits, turbo assistance,
recovery timers and collapse, including 3,620 ordered effect requests. Another
11,466 cases check throttle handling and all 21 normalized
chassis profiles. Complete root motion and blocked-step recovery match 3,200
original snapshots, including every joint pose, collision call and random state.
Acceleration uses the original per-update steps; animation integrates elapsed
time. Terrain-contact answers are controlled in the recovery fixtures; the complete
process runs separately check movement against the actual mission terrain. Contact responses
separately match 1,536 original cases covering object order, collision momentum,
sliding and landing damage. Footstep and shadow handling match 3,200 cases,
including 4,640 shadow placements, 367 sounds and 516 cockpit kicks. Shadows now
render in their terrain cells, and landed drop pods leave their ground marks.
An additional 48 original ground-shape frames check every pixel and the
persistent four-probe terrain fits in both retail builds. Ground
probes match 2,566 v1.1 terrain rays and 2,893 normals across eleven grids.
Collision geometry matches 758 derived cluster bounds, 11,520 articulated rays,
5,856 building-height queries and 5,996 building-volume rays. These tests use
all authored collision families, including weapon shapes. The Razor and
Landskimmer flight controller matches 5,660 original snapshots over 130
trajectories. Their movement and contact handling match another 3,072 cases
and 28,136 ordered terrain, damage, debris, sound and convergence calls.
Terrain answers and damage outcomes are supplied at the boundaries of those
movement tests; the complete-process Razor run separately checks 768 airborne
updates and the squadmates following its pitch and bank.

Route following, formation placement and navigation dispatch match 5,288 original
decisions, including 512 formations with pitched and banked leaders. Obstacle avoidance matches another 1,536 cases, including all 1,106
probe endpoints and the original friendly firing-line and backing-bias rules.
Their terrain and shape answers are supplied inputs. The mission AI adapter
now connects these decisions to live walking, collision, aiming and combat.

Sensor and target-selection checks match 17,180 original gates, 896 cockpit
cycling steps and 3,980 AI acquisitions, including 5,764 candidate scores and
complete RNG state. The six combat steering states match 4,912 original
decisions and their range checks, timers, completion flags and aim requests.
These tests observe movement and firing commands before world integration.

Complete detection histories match 1,280 original ticks, 4,289 terrain rays,
2,092 engagement actions and 1,746 sighting calls. The histories include HERC
torso direction; their aim-node height and radio delivery are controlled
boundaries. AI scheduling matches all 29 descriptors, 203 state installs,
1,015 tick counts, 2,436 dispatch traces and 70 initial order mappings. Actual
behavior bodies are called through explicit boundaries in the scheduler test.

Armor and shields match 180 original writes, 3,050 component readouts, 3,660
weighted internal spills, 652 consecutive cascade hits and 2,400 shield
transitions across all supplied damage tables. Weapon consumers match 53
constructors, 276 range boundaries, 4,400 readiness cases, 2,400 capacitor
updates, 2,048 AI choices and 3,968 condition notifications. The cascade test
isolates destruction visuals. Whole-HERC health matches another 2,016 hits,
15,925 ordered effects and 4,819 component destructions. These checks cover
loss of mobility, reactor damage, shield capacity, mount notifications, death,
target release and kill credit, with complete RNG and AI-state jitter. Weapon
notification and visual creation calls are captured at their boundaries.

Saved squad health now matches 504 original restorations, and 273 damaged
spawns match all component values, mobility flags, shield values and final RNG
states across all 21 chassis. Loadouts supply the damage and collision records
used by each instance. Destruction visuals remain a separate callback boundary.

Torso twist, pitch and centring match 9,660 original control steps across all
21 chassis. Structure health, delayed collapse, dependent destruction and idle
animation match 3,120 hits and 12,808 ticks across all 65 structure types.
These fixtures capture visual effect requests before effect allocation.

Power allocation and missile-lock histories match 3,200 original updates,
3,008 LOS queries and 107 cockpit tone requests. The checks include charging
priority, shield recharge, radar locks, ECM spoofing, targeting-pod damage and
unlimited-ammunition behavior. LOS answers and clock values are supplied.
Jammer updates retain the original per-HERC order.

Firing matches 1,600 direct dispatches, 1,024 linked triggers and 6,336 held
fire/recharge updates, including all 2,520 shot requests and muzzle transforms.
Projectile checks match 1,484 bullet spawns, 13,653 bullet ticks, 1,517 missile
spawns and 16,097 missile ticks, with 32,683 ordered sound, collision and blast
requests. They cover component aiming, homing, manual EO guidance, ECM,
proximity fuzes, animation and expiry. Hit answers are supplied at the collision
boundary. Moving-world delivery and projectile drawing are exercised separately
by the mission integration tests.

Shot delivery separately matches 2,052 original object sweeps and 1,024 blast
sweeps, with 14,972 ordered calls. HERC recipients match 2,048 shield
intersections, 2,688 blasts and 4,032 direct body hits, including the damage
core, 13,620 effect requests and 1,325 destructions. Building/flyer recipients
match 6,144 cases and 8,643 calls. Beam construction matches 768 original
shots, 1,050 tracers, all 4,046 vertices and 10,500 lifetime updates. Recipient
tests supply collision results and component positions; these establish the
combat consumers without claiming a complete battle replay.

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
Distance shading matches 8,580 original band selections. Flat-shaded faces
retain the DPL ramps; Gouraud faces use the separate distance-adjusted raster
ramps. Eleven assembled
frames match every indexed pixel, covering all ten environments at both native
resolutions, 78 object draws and 2,629 ground polygons. These use explicit
mission snapshots, default actor poses and the original mission-wide texture packing;
they use isolated scene state. A separate live-compositor regression compares
514 complete original cockpit frames, spanning idle and moving views, cockpit
page transitions, tactical-map controls, squad commands, Razor flight, combat,
deployment, campaign returns and the death camera. All 157,900,800 pixels and every
palette entry match, including scrolling messages and their erasure, radio
portraits, moving target brackets, ground shadows, lethal damage, cockpit shake
and disabled weapon rows. Further battles and map interactions can extend this
coverage.

Mission-wide texture packing matches 4,400 original frame descriptors and all
290 page checksums across ten worlds in both retail builds. The loading order
and the affected live page also match captures from the untouched process.
Another 990 original checks cover whole-model visibility at the near plane and
screen edges, including the zero-radius explosion shapes.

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
analysis repository. `scripts/export_resource_fixtures.py` regenerates the reader
checksums and manifest using the analysis environment. Original-process fixtures
come from separate capture/export tools described in the analysis repository
under `docs/ORIGINAL_PROCESS_TRACES.md`.

Original executable comparisons, remaining integration work and evidence
boundaries are recorded in the analysis's `docs/ANALYSIS_STATUS.md`. [Linux CI](https://github.com/Lost-Engines/earthsiege2-cpp/actions/workflows/build.yml)
builds the C++26 Release configuration with GCC 16 and runs the full CTest suite
on pushes and pull requests. It uses the checked-in original-game fixtures,
including complete cockpit frames, continued campaign battles and sound event
comparisons. Each run retains its test report and failure logs for 14 days.
It can also be started manually from the Actions page.

The deterministic mission and interface tests use `EARTHSIEGE2_HEADLESS=1`,
which skips host windows, audio devices and physical controllers. This is a test
setting; normal startup opens the GLFW window. CI also enables
`-DEARTHSIEGE2_TEST_WINDOW=ON` and runs a real OpenGL window under Xvfb. That
check compares every presented pixel, including borders, across window resizes
and canvas changes,
and checks cursor coordinates, text input, double-clicks and focus loss.
`EARTHSIEGE2_IGNORE_JOYSTICKS=1` isolates window tests from attached controllers.
CI enables `-DEARTHSIEGE2_TEST_AUDIO_DEVICE=ON` too, using an ALSA null output
to exercise miniaudio's real callback thread, voice completion and shutdown
without needing a sound card. Local runs of that test require an available audio
output.

The GLFW/miniaudio migration keeps the software renderer, simulation, original
input command words, mixer and saved-game paths. WAV conversion checks cover
PCM levels, channel ordering and resampled duration. Joystick tests cover axis
roles, a second controller supplying throttle/rudder, POV hats and disconnects.
On Wayland, keyboard navigation still changes the selected control, but cannot
reposition the desktop pointer because the compositor forbids cursor warping.

The mission rule interpreter now joins real actor health to group orders,
reinforcement triggers and objective state. Native fixtures cover the counter and
objective decisions; a TRAIN8 integration check follows its reinforcement waves
and base-defense objective. Player waypoint and transfer rules match 12,288
persistent native observations. All eight transfer missions have joined tests,
including C1_08's effect on later allied reinforcements. The GLFW mission host
runs the connected world and recorded demos. View-transition pixels now match retained original frames. Additional
original-process mission outcomes remain in progress. Drop pods follow
their original trajectories and opening sequence, including obstructed arrivals;
96 launches and 5,836 updates match original-executable captures.

The Targeting Pod now drives Tab component selection, the HUD aiming pip and
F5 body-region outlines. Its original range, damage decay, retained selection
and missing-part rules are covered by 8,192 cross-build state observations and
7,560 native display plans. Automatic turret tracking keeps its separate aim
point. Details and test boundaries are in [MISSION_RUNTIME.md](docs/MISSION_RUNTIME.md).

Outside views now use the original fixed-point camera. V opens the view, arrows
orbit, Space plus Up/Down zooms, Enter or Tab swaps camera/HERC control, and N
visits the squad. V or Escape returns inside. Camera angles and distance are
retained separately for each squadmate. The walker and Razor death cameras
are connected. Native tests cover 9,216 camera updates in both retail builds. External-view
requests wait for the next simulation tick before the host displays the new
view. This also fixes a host-loop bug, present before the GLFW migration, where
a redraw between ticks could discard a camera change before applying it.
Joystick chase selection is connected. With `--developer` (or `-SPRUNKNOWN`),
Ctrl+F cycles outside/free/attached views, Ctrl+N/P selects objects and Ctrl+T
changes camera input ownership. The attached view can ride a squadmate, enemy
or building while keeping the player's cockpit overlay.

The remaining original developer controls are connected too. Alt+S freezes or
resumes the simulation, and Alt+keypad + advances one step. Alt+arrows move the
viewed HERC along its own axes; Ctrl+Left/Right changes its yaw. Ctrl+Alt+1 through
9 selects the movement and turn step. Ctrl+Alt+comma/period selects a component,
Ctrl+Alt+D damages it, and Ctrl+Alt+N damages the first nearby deployed Cybrid in
the original object order. These controls require `--developer`, except that
Alt+S is also available during tape playback. The selected component starts at 0.

Ten completed battle outcomes also pass through the original shell for debrief
comparison. The reconstruction produces identical saved state and shell RNG for
success, escort failure, death and campaign disablement, including the longer
assault and defence runs and C5_04. The
protected assault uses the game's existing training option and succeeds on tick
7,317 with identical result bytes.

## Deliberate fixes

WAV playback keeps the complete declared PCM payload. The original loader
subtracts its 44-byte header twice, skipping those bytes at the start and then
shortening the data length as well. Original-instruction checks confirm the
lost 44 PCM bytes for all 638 retained recordings across four executable builds.
The difference is about 1-4 milliseconds; the original audio files are unchanged.

Developer damage ignores a component outside the viewed object's component
array. The original selector permits 0-29 even though HERC arrays contain only
29 entries, and the damage routine indexes the array without checking its size.
Valid selections keep the original damage and attacker rules.

A rocket allocated from a former bullet or beam slot starts its animation timer
at zero. The original rocket constructor leaves that word untouched; after a
homing bullet it contains half a target pointer. DEMO3 exposes two such delays.
The regression keeps the original values and separately checks our safe zero
values. It does not recreate an animation delay tied to original heap addresses.
A preceding rocket's timer and the shared missile-warning latch are retained.

The input layer clears an absent joystick instead of retaining the original
freed-object pointer. Keyboard controls therefore keep their normal meaning
when no device is present. Hotplug support also releases absolute throttle mode
on disconnection.

An exhausted Targeting Pod component list uses the target's origin for its
one-frame invalid component request. The original HERC position getter indexes
before its component array. The lock's timing and subsequent loss are retained. The AI also
uses the building origin when its last component has died. The original forwards
component -1 to the structure position getter and reads before its array. This
occurs during defence training; the documented guarded-original comparison
isolates its effect from other gameplay differences.

Empty weapon slots stay blank in the heads-down damage list. The original reuses
name pointers from a previous subject, allowing an empty slot to inherit a
weapon name. Occupied pilot boxes also remain clickable after changing pages;
the original visibility table hides them from mouse selection. The damage page
does not queue clicks for the invisible map underneath it.

The message queue keeps distinct owned records when full and when inserting a
higher-priority message. The original frees the wrong record after a full queue
has reused slots, and its priority insertion loses the last waiting message.
The retail message tables all use equal priorities, but the full-queue defect
can occur with ordinary data. Queue capacity, deadlines and suppression rules
are preserved; native fixtures cover the defined paths. The C4_10 and C5_10
openings demonstrate this repair with ordinary data: two retained tick-128
images differ only in the message text, so they are documented separately
from the 514 exact full-frame comparisons.

Five planes on a distant listening post request a third transform in a model
that supplies two. Drawing those planes in object space avoids reading beyond
the array. This changes 29 pixels in one C1_08 image and 3 and 9 pixels in
two C1_09 images. The count excludes all three frames.

Positional sound keeps the preceding world view as its listener. The original
heads-down map can overwrite that camera and make a nearby weapon sound seem
out of range. A sound-enabled original-process capture confirms this; the port
keeps the world listener across map redraws. The regression checks 68 positional
calls, with this one map-camera repair recorded separately.

The original JOIN ON ME broadcast ranks recipients using an uninitialized stack
value. Here each eligible recipient starts with a neutral score, so distance
determines the order. Other broadcasts keep their original state-based ranking.

Target-box sizing uses a one-unit divisor if the target and player have identical
horizontal coordinates. The original divides by zero in that case. The normal
distance calculation, sizing limits and canopy clipping remain as authored.


Replacing a fire in a full pool keeps the shared fire-sound count tied to the
actual live entries. The original overwrites the least-lived fire and increments
its sound counter without decrementing the old instance. After the last fire
ends, that excess count can keep the shared loop alive. The replacement uses
owned slots and stops the loop when the last live entry is released.
Replacing a slot also cancels any deletion queued for its old fire. The original
queue retains the pointer and can delete the new fire on the next flush.
Moon-filtered replacement slots have clean inactive fields instead of carrying
an old owner's timer and loop count. They still occupy the pool until flushing.
Original allocator checks cover 8,192 operations, including 3,012 replacements,
in each of the four supplied executable families.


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

A player stepping onto ground with no surface normal is blocked. The original
can dereference a null normal while attempting to slide off-map. Valid terrain
normal handling is unchanged and covered by the contact fixtures.

A reinforcement placement search stops with a diagnostic after 4,096 failed
probes. The original retries forever if the search runs off the north or south
edge of its terrain. Successful searches preserve the original probe order and
west/east cell wrapping.

See [NOTICE.md](NOTICE.md) and
[assets/README.md](assets/README.md) for resource provenance and attribution.

The joined walking actor also matches 3,440 original movement/control steps
and 43,344 joint poses across twenty chassis. Its persistent histories cover
turns, reversals and blocked-step recovery, with controlled contact inputs.

Shared simulation/render poses now pass 2,700 original-code movement steps
(32,400 joint poses) on the captured first-mission terrain, including 21 blocked
steps. Another 3,360 probes match the original building-footprint consumer.
Other actors remain static in this capture; damage recipients and presentation
are boundaries, and the RNG starts from an explicit reset state.

The F3 navigation map uses the original height-index contours, fixed 200000-unit
view scale and hull-heading rotation. Its raster and nearest-texel placement are
checked against complete original frames. The original builder reads beyond its
height-colour table at the north edge in C2_08 and C3_09. Those undefined samples
are transparent zero here; the map's remaining indexing and coverage are preserved.


The original portrait scheduler can overwrite a pending callback when another
pilot starts speaking. A native two-slot probe leaves the first face stuck on
frame 1 after the second reply ends. Each C++ portrait owns its timer. Normal
single-speaker timing matches both retail executables, including exact event
boundaries and frames skipped during a delayed update. Overlapping replies can
therefore both finish. The original reply-selection weighting is retained: for
three-recording replies, a nonzero roll still selects recording two.


The missile camera preserves the original 128-pixel focal length, side-mounted
viewpoint, untextured ground, crosshair and impact flash. Eleven assembled
missile-view frames match the original renderer across all ten theaters.
Keyboard and mission tests cover guidance, trigger release, impact latching,
automatic display switching and manual display overrides. These checks use
explicit scene snapshots; a complete original cockpit run is a separate check.

The heads-down damage renderer matches 257 complete indexed page images across
all 21 chassis, three categories, mixed damage and missing weapons. Native
constructors and tint loops supply these results; allocation, glyph writes and
bitmap blits are explicit harness boundaries. Another 8,192 pan/zoom updates,
360 view-command gates and 2,048 marker paint plans match original instructions.
Real-resource tests cover all nine cockpit layouts and squad-command delivery.
These subsystem checks are supplemented by the complete cockpit captures above.
The cockpit tests also compare all 56 random words and both tap positions
at each recorded picture. The separate simulation checks run every tick.


Cockpit startup and sensor damage now use the original staged arming, charge
ramps, scanner animation and dropout sequences. Their native fixtures cover
47,104 observations, with 2,048 additional coupled states agreeing across both
retail builds. The Razor starts with its instruments ready. Mission-clock
timing keeps automated runs repeatable; the complete cockpit regression checks
startup and movement with a controlled original clock. Radio and display faults share the presentation RNG without
changing simulation rolls.

The sprite sequencer rejects an index equal to its sequence count. The original
accepts it and reads beyond its array. Valid sequence timing and the shipped
MFD wipe-selection quirk are preserved.

## Mission audio evidence

Sound placement and variation match 8,192 original-code requests in both retail
executables. Speech eviction matches 4,096 requests through the original
five-slot cache. Another 360 native captures establish CD selection and its
training, preference and audio-device gates. CD decoding is compared against all
167,507,088 bytes of original INDEX 01 PCM, including the otherwise unused track.

Repeated effects overlap. Changing a catalogue sound's pan, volume or pitch
updates its most recent copy, while earlier copies finish independently. The
normal HMI sample bank is used rather than the low-memory HMX bank. Warning
samples retain their five-play repeat count, and the engine loop belongs to the
Razor. Explosions advance the presentation random generator before choosing a
sound variation; simulation randomness is separate.

The host PCM mixer does not emulate HMI's audio device. Its sample-rate
conversion, balance law, pitch stepping and 128-voice limit are implementation
choices; final mixed output has not been shown to match the original driver
sample for sample. The complete camera/audio scheduling order also needs a
joined trace. [Mission runtime](docs/MISSION_RUNTIME.md) records these boundaries.


## Recorded demos

VIEW DEMO plays one of the three shipped input tapes. To pick the lunar
scouting flight and play it at its recorded simulation speed, run

```sh
./build/earthsiege2 --demo 3 --paced --scale 1
```

Choose `1` for the Apocalypse escort or `2` for the Ogre base defence.
Numbers use the tapes from the selected game directory. You can also pass
`--demo path/to/recording.tap`. A key stops the replay. A demo started from
the menu returns there. Direct playback exits the program.

Without `--paced` playback runs as fast as the machine allows. Both modes
accept `--frames` and `--screenshot`. For instance, to compare a specific
frame you can use `--demo 3 --frames 60 --screenshot lunar.ppm`.

The bundled mission, squad and flags stay in memory. Playback leaves saved
campaigns and preferences alone. Controls, commands, mouse events and simulation
deltas come from the tape. Dialogs share its input cursor without advancing
the mission clock. Timed playback adds up the world updates at 2,048 units per
second and waits for each deadline. It keeps every input if the host falls
behind. This gives about 1m58s, 2m08s and 6m24s of gameplay respectively with
the reference settings. Loading and dialogs take extra time. For side-by-side
footage, line up the first moving frames. DEMO3 runs through the recorded exit
in both versions.

The original seven live preference overrides, live KEYJOY switches and
persistent playback button latches are retained. Controlled original-process
captures now compare all three demos
through their ending: death on ticks 921 and 857, then Q exit on tick 3350 in
the Razor recording. DEMO2's full run uses the documented component-index guard,
with its unchanged prefix retained separately. The 5,801 snapshots check
93,992,696 values. Only two pointer-derived rocket timers intentionally differ;
all other observed state agrees. See [demo evidence](docs/MISSION_RUNTIME.md#complete-original-demo-comparisons).

Running the recordings exposed a crash in our laser renderer: the unshaded
texture path incorrectly required a palette translation table. Fullbright laser
draws now work without one. The native ribbon and raster comparisons still pass,
and a regression test covers the complete laser draw.


Cockpit motion now matches 12,288 original effect states, 3,072 joined
frame/projection states and 2,880 persistent normal/impact palette pairs in both
retail Win95 builds. The frame-order check executes the original simulator draw
loop around its cockpit update, with scene and widget drawing isolated. It
preserves the one-frame difference between canopy and world shake offsets.
Shield rings keep their own colours in each palette and follow the original
two-pass dirty flag. The compositor includes adjacent canopy rows during a
forward/heads-down shake. Forward-view motion is covered by the complete-frame
regression; side-view strip restoration still needs comparison. See
[Mission runtime](docs/MISSION_RUNTIME.md) for the detailed boundaries.
