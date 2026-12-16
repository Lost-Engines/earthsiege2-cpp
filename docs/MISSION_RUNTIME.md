# Mission runtime integration

Original instruction fixtures check individual routines. Integration tests use
the shipped data. Complete-process comparisons cover 59 controlled v1.1
mission runs, a v1.0 prefix and the three shipped demos. The demo cases retain
two explicitly documented departures from pointer-derived original state.
See [the latest comparisons](#campaign-and-cockpit-comparisons) for totals and departures.

## Complete original-process comparisons

`original_mission_test` compares the C++ runtime with raw memory snapshots from
complete original DBSIM processes under Wine. Only the timestep (81) and device
input block are supplied in the unmodified runs. The separately labelled
`training-8-extended` run also bounds-checks one confirmed original component
read, as described below. The original loads and runs its terrain, actors,
animation, collision, AI, sensors, combat and rendering itself. The fixture is
exported exclusively from those captures, with no C++-generated expected values.

The retained runs are the first campaign mission's 1,024-tick drive/fire
encounter, a 512-tick movement/turret/fire sequence, a 768-tick four-member
squad/destruction run, five missile runs, a 768-tick Razor flight, the first
four training missions through success at ticks 4,341, 7,689, 7,317 and 3,969,
a separate 4,000-tick flight with a boundary warning, and the
first 328 ticks of the same combat controls in v1.0. Defence training adds an unmodified 1,936-tick prefix and a separately guarded
6,000-tick run. Assault, escort and reconnaissance add 11,722 snapshots,
including escort failure at tick 5,209 and player death at tick 4,110. With the additional reconnaissance effect-pool capture,
these fixed-input runs check 59,122 snapshots and 279,168,059 values. Actor ordering, position/orientation, AI state and timers,
HERC node matrices and torso state, components, shields, weapon supply/refire,
locks, selection, radar/contacts/LOS, projectile state, mission flags and every
simulation RNG word agree. The extended defence battle covers 237.3 simulated seconds; the four completed training runs match their original success dialogs and
all result-file bytes. Squad, missile
and flight runs also check firing lines and debris. The Razor capture adds its
complete flight state, including the initial identity cache.

The extended defence trace exposed three update-order details now preserved:
combat completion is checked after shooting, delayed shots execute during
weapon charging before LOS/lock updates, and the shared projectile pool keeps
its missile-warning latch through bullet and beam reuse. The last correction
is checked against every shipped projectile constructor in all four builds.
The tactical fixture adds 48 post-fire completion cases per build. The defence
capture has not reached an ending dialog at its final tick.

The older build first disagrees at tick 329: a building-to-HERC terrain ray
reports a hit without an intersection point, where v1.1 reports none. Radar and
LOS caches change, then the sensor RNG draw count differs on tick 330. The exact
captured ray has been replayed through all four supplied executable families.
The port follows v1.1; the complete v1.0 capture is retained in the analysis,
while its regression case ends before this known behavioural difference.

The comparisons exposed and corrected these integration errors:

- The live object list is authored HERCs, player squad, flyers, then structures.
  Renderer filing uses its separate order.
- Startup resamples all HERC heights after building-pad flattening, including
  undeployed actors and the Razor's ride height.
- Weapon selection and gauge exchange run after the systems pass. The gauge's
  quantisation and two dirty flags can reduce target charge by one. A separate
  native fixture checks 6,144 gauge updates in each retail build.
- Torso commands seek animation cursors. Movement evaluates those channels on
  the next pass, including blocked-step retries and ramming. Initial evaluation
  also includes the parked torso channels.
- Component aim points round separately in bone and world space. AI lead narrows
  its distance term before multiplying, preserving native signed overflow.
- Player firing publishes the original 4,096-unit avoidance points for the next
  squad update. Obstacle probes use the HERC's sampled ground height and rebuild
  their endpoint from the original quantised angle and approximate length.
- Building and terrain intersections at distance zero remain hits. Their
  adapters preserve the native hit flag separately from the distance.
- Building-collapse debris uses the component fire/debris attachment point.
  Using its component centre changed later ground-contact and child-burst timing.
- Avoidance sees the newly expired reversing timer, rather than its previous
  copy in the walking state.
- Cockpit target changes reach the HERC after weapon selection and gauge exchange.
  The nearest-target command leaves selection unchanged if no candidate qualifies.
- Mobile structure-class vehicles retain the base class's all-direction sight arc.
- Destruction transforms component anchors through composed matrices; targeting
  rounds the bone and world transformations separately.
- Objectives and orders resolve group-zero roster aliases to the actual squad.
  Missing this mapping prevented the first training and campaign patrol objectives
  completing; ten missions contain squad-referencing objectives.
- Formation offsets use the XY portion of the leader's full rotation, including
  pitch and bank, while retaining the original vertical offset.

Missile component indices are checked only with a target: the original does not
initialize or read that word on targetless rounds, and recycled bullet bytes can
remain there. Raw captures preserve it. The fixture's supplied inputs replace
already-built device packets, so the C++ diagnostic bypasses device trigger-latch
filtering at that boundary. Native input fixtures separately check the latch.

The analysis tools are `trace_original_mission.py`, `compare_mission_traces.py`,
`export_cpp_mission_traces.py` and `check_original_trace_versions.py`. The C++
`mission_trace` diagnostic emits the corresponding runtime observations. These
runs establish the first four training successes alongside the battle excerpts.
Defence training exposed a second flyer's altitude fallback running before its
formation offset, and its formation tracker using heading alone. Both now
follow the original ordering and full leader rotation.

At tick 1,937 the original AI aims at a building whose last component has just
died. Its selector returns -1 and the position getter reads three words before
the component array. The reconstruction uses the building origin. A separate
original run with only this negative-index guard agrees on every captured field
through tick 6,000. Its fixture is labelled `training-8-extended`; the unmodified
fixture stops immediately before the bad read. Four-build instruction checks
confirm the defect. This deliberate fix is not hidden by ignoring turret fields.

Further mission outcomes, moving battle-frame pixels, all effect-pool internals,
battle presentation RNG and final host audio remain separate comparisons.

## Training settings

The mission constructor reads difficulty and the two practice options from the
original SCRIPT.DAT header. Both flags require the value 1. Player protection
blocks component damage but leaves shields and enemy targeting active. Unlimited
ammunition preserves player rounds and refunds player weapon-charging energy;
AI machines retain their normal costs. Windowed play and headless tests now use
the same settings path.

Original instruction checks cover 28 flag/difficulty/player-context cases in
all four builds. The joined `training_options` test checks 16 combinations
through real mission health, shield, charging and firing paths. Test opponents
carry a controlled laser loadout so their energy spending can be checked.

## Connected

- `mission_motion` drives walking and contacts using the scene's terrain,
  structure volumes and rendered joint poses.
- `mission_pilot` applies the player's controls, torso animation and firing to
  that same instance, after movement as in the original tick order.
- `mission_combat` owns each actor's health, shields and mounted weapons. It
  preserves actor identity while collision and detection sweeps follow original
  authored-HERC/squad/flyer/structure live-object order.
- Collision clusters use posed nodes. HERC shields intercept incoming rays before
  armour. Structures use their collision spheres or heightfield as appropriate.
  Undeployed groups are excluded from projectile and blast sweeps.
- Building collapse changes model, cells and collision volume together. Delayed
  dependent destruction uses the original component records. A wreck replacement
  invalidates the old model rig, so the renderer's replacement callback also
  updates movement before the next contact probe.
- Bullets, rockets and beam segments share a creation-order pool. Expired entries
  are queued until the frame flush. Shot requests carry live owner speed; plasma
  preserves its pre-blast damage for building-volume intersections. Homing uses
  the target's posed component or aim node, and sensor rays use their separate
  sight-height convention.
- Per-instance sensor caches, target holder counts, weapon capacitors and locks
  survive between ticks. Damage and effects publish ordered events for the world.

- `mission_rules` binds each actor's engagement and defeat actions separately.
  Original one-shot counters, area triggers and timers drive group deployment.
  Orders retain their first route and track completed slots; objectives read live
  health, threats, engagement and route state. Mission messages and delayed status
  alerts use separate state from the objective counter latches.
- The ECM action gate belongs to the selected target. It survives until detection
  clears it, independently of the missile-lock spoof result. Shot engagement is
  recorded on the shooter. Plain structures and radar installations start disarmed.

- Drop pods use the original ten-slot pool, trajectory, impact blast and opening
  sequence. A successful opening releases the waiting group. Placement updates
  both the actor and its walking state, so its first step retains the landing
  position. Ground marks and impact sounds are emitted for the effect/audio sink.

## Remaining verification and integration

- Wider joined combat comparisons, including pool exhaustion alongside actor
  damage. The underlying effect constructors and RNG now have native fixtures.
- Further battle frames and tactical-map interactions. Two hundred and three idle,
  movement, view-change, assault, campaign and death-camera frames now match every pixel and palette entry, as
  detailed below.
- Complete frame scheduling, including original coarse-clock interaction with
  playback. Cockpit node bob, hit shake, footstep kicks and palettes are connected.
- Additional sound-enabled scenarios can extend the 5,612-event campaign patrol
  and its four full-frame/presentation-RNG comparisons. Positional camera
  scheduling and the original map-camera leak have separate process checks.
  The WAV-length difference is verified and deliberately fixed.
  The static scene inspection view remains available with `--preview`.

## Checks

`mission_combat_test` uses the compiled mission and squad captured for the native
walking trajectory test. It joins 120 movement/control/system ticks, tests actual
posed HERC hits with and without shields, verifies waiting actors cannot be hit,
then follows a travelling bullet into the target, checks beam segmentation and
deferred deletion, destroys a real building and draws its replacement wreck. Fifty structure
instances from that mission also pass the idle tick. The original instruction
fixtures for the underlying damage, hits, movement and collapse routines remain
separate tests. Another 24 original missile dispatch captures vary walker and
Razor speeds, including signed overflow, so the fixture's original speed scalar
of 123 is no longer inadvertently used as a fixed launch-speed value.

`mission_rules_test` compares 675 out-of-action counter writes, 942 objective
cases (including repeat polls and mixed success/failure requirements), 720 action
cases and 882 area-edge tests with the original v1.1 executable. Group, route and
threat predicates are explicit boundaries in the objective captures; the live
adapter is exercised separately with TRAIN8. That test destroys the actual wave
leaders, verifies delayed deployment and one-shot drop-pod launches, flies both pods
through landing and opening, then checks
that the defended base remains threatened until the two aircraft are destroyed.
A separate `drop_pod_test` compares 96 original launches and 5,836 falling,
landing and opening updates, including obstruction, sounds, release callbacks
and complete RNG state. Model allocation, terrain height and blast recipients
are controlled boundaries in that instruction capture.

Unknown objective conditions retain the preceding record's answer, as in the
executable. For an unsupported first record the C++ reducer starts from false;
the original inherits a caller register. Authored valid conditions do not use
that fallback.

The HERC combat policy now matches 10,240 original decisions: retreat, component
aiming, combat reassessment and reactions to incoming fire. The capture compares
target reference counts, decision state, timers, ordered callbacks and complete
RNG state. Acquisition and recursive group dispatch are observed boundaries;
the live AI adapter now supplies them. AI commitment is a descriptor flag, separate
from the persistent mission engagement flag at object offset `+0x9e`.

Walking HERCs now connect those decisions to authored orders and routes, formation
movement, obstacle avoidance, damaged locomotion, turret tracking, weapon selection
and projectile delivery. `mission_ai_test` follows the authored TRAIN8 opening,
then places two of its HERCs in a controlled encounter on actual terrain. The AI
acquires, turns, aims and fires until its projectiles damage the target. This is
an integration check, not a complete-world original-executable comparison.

Further captures compare 3,360 world-point aiming steps, 1,344 combat ratings and
640 ramming movements. Aiming preserves the two separate inverse transforms and
rounding steps used by the original. Ramming compares animation, every posed
node and the height/feet/contact callback order. Ratings retain the original
cache: an intercepted direct shot invalidates it, even if the shield absorbs
all damage, and the systems pass refreshes it. Ammunition depletion alone does
not invalidate that cache. The earlier analysis name `flee_hold` for byte `+0x94`
was incorrect; it is the rating-valid flag.

The scanner activation flag also remains separate from the radar visibility
flag. Patrol loops close by repeating a waypoint reference, not simply by
repeating its coordinates. Player firing-line avoidance is connected and checked
in the original squad process trace. Squad commands are described below.
Turbo-pod use is connected, as described below.

## Live mission driver and aircraft

`mission_runtime` now drives the connected world through `run_mission_tick`.
The same object is available to the GLFW host and deterministic tests. Actor pools,
group deployment, movement, player controls, actions, sensor passes and per-HERC
systems retain their original order. Expired ordnance and drop pods are flushed
at drawing, after the simulation passes.

`mission_aircraft` connects the shared flight model to both airframe classes.
The Razor integrates velocity and checks individual airframe contacts. Landskimmers
add their flight displacement directly each tick and steer away from terrain
without taking contact damage. Their seven-state AI follows routes and formation
stations, acquires targets, makes attack passes and launches missiles and paired
bullets. The shared behaviour-install jitter counter advances across both classes.
A configured throttle lever also affects the Landskimmer's zero throttle command,
as in the original.

The player think advances waypoints, announces designated targets and performs
the four-stage data link. Persistent original-code fixtures and all eight
authored transfer missions are covered in the waypoint section below.
The data-transfer delay retains the executable's negative third delay.

`mission_runtime_test` runs 3,000 updates through TRAIN1, TRAIN8, C1_01, C1_04 and
C5_10, each with a ground HERC and a Razor. It checks player and enemy aircraft
movement, live shots, frozen world positions and cockpit-node camera attachment,
and draws intermediate scenes. The underlying flight-control fixture compares
11,264 original decisions and 254 generated shot requests. The existing movement
and physics captures remain separate tests, with terrain and hit boundaries
controlled explicitly.

`mission_visuals` submits live bullets, rockets, beams and pods into the same
terrain cells as the actors. Beam ribbons preserve the original Q11 screen-space
perpendicular, four-pixel width floor, opaque texture copy and the ELF muzzle
stub. A further 1,024 original beam draws compare clipped endpoint projection,
corner coordinates and UVs, including 703 visible ribbons. World-to-view input
and polygon submission are controlled boundaries in that capture; the software
rasterizer has its own original-output tests.

## Live window and first cockpit instruments

Live missions wait at least 40 ms between updates. The original Win95 v1.1
pacer at `0x4678c0` measures the full interval once, advances one simulation
step and draws one frame. The conversion at `0x467894` divides milliseconds
times 256 by 125, truncates and clamps the signed word to 64 through 450.
A 120 ms stall gives a single update of 245 units. Catching up with three
updates would run AI, collisions and random draws three times. Polling early
does not update panels or cameras. The cockpit uses a separate timer at
`0x467828`, measured in 16 ms increments from initialisation.

`--frames` and fixed comparisons use 81 units per frame. Playback takes
the recorded delta from the demo. These controlled paths retain the
repeatable presentation clock. The analysis tree's `check_live_clock.py`
executes both timer routines in four builds. An additional Wine run through
256 variable intervals from 40 to 500 ms matched all 257 state snapshots.

The canopy and viewport use HB0, HD0 and VUE. The high resolution canvas remains
640 by 480 with square pixels. COCKPIT.DPL supplies the selected 24-colour scheme;
shield palette entries follow actual charge divided by the base shield capacity.
The energy meter receives the reactor pool as a Q10 fraction of 10,000. The
original compass, throttle sprites and torso rotation indicator are drawn at
their device-pixel positions. The weapon console, scanner and F1/F5 status pages
are connected as described below, together with all six MFD modes. Startup and
sensor damage use the lifecycle implementation described at the end of this document.

`cockpit_test` compares 324 complete LED framebuffer CRCs, 234 throttle positions,
2,049 shield palettes and 2,048 compass positions with v1.1 original instructions.
It also loads and draws all nine high resolution cockpits from the shipped data.
`keyboard_axes_test` covers every one of the 16,384 fourteen-key combinations in
the original axis builder. Host scancode mapping, device bindings and complete
widget repaint order are separate from those captures.

Pause and mission-status panels use GNL_ALRT, ALERT, the original fonts and
STR text. Keyboard and pointer input can dismiss them. Button flash timing and
full panel lifecycle still need comparison. Mission results now return to the
shell as described below.

## Weapon console and scanner

The console uses the GL record's fire-chain row, independently of its loadout
slot. Its labels and sprites use the original device positions and font advance
trim. Selected and linked weapons, fire-group membership, readiness, ammunition,
energy charge, pod toggles and shield allocation come from the live machine.

The scanner uses the original actor order, visibility filters, ground-plane
range approximation, Q14 rotation and integer plot scale. Its target distance
persists when the target stops plotting. The dish, rotating turret wedge and
range ring use indexed sprites and raster walks. `instruments_test` compares
384 native scanner states, 160 complete ellipse rasters and 128 complete rotated
wedge rasters. The captures own the object records and framebuffer, and omit UI
button latch notifications.

Weapon cycling respects three fire groups and linked pairs. Clicking or pressing
a number selects single-weapon fire; W returns to chain cycling. `fire_chain_test`
compares 4,096 original decisions, including empty groups and unavailable mounts.
The player now uses the existing verified torso tracking and convergence routines
for ATT. Manual torso movement overrides tracking for that tick; centring clears
ATT, and losing the target starts its original idle timer. EO missile handover
is connected below. Full cockpit timing and widget repaint order need further comparisons.

Turbo pods now start with 2,000 charge, require more than 600 to engage, consume
35 per systems tick and request up to 20 from the reactor during the same tick.
The existing damage-scaled gait bonus reads that state. `turbo_test` checks 2,048
native charge updates, including depleted reactor budgets and disabled pods.

## Mission results and campaign return

The live runtime writes the original result layout: success, salvage, recovered
weapons and each squad member's 33 condition words and three kill tallies. It
reevaluates objectives before writing counters and visits wrecks in reverse
HERC-pool order. New HERCs enter the pool at its head, so salvage visits them
in creation order and preserves each wreck's mount order. The C++ results match 968 complete
original result files, including 128 mixed squads with equipped enemy wrecks.
The fixture owns the actor records, private files and clear-of-threats answer.

Kill credit now reaches the shooter through actual hit delivery. The scoring
fixture covers 2,048 original cases, including immobilised targets, friendly
kills, squad radio requests and signed tally wrapping. A joined combat check
fires through real model geometry and verifies that a disabled opponent is
credited once. Ground vehicles retain a fourth tally that the original result
file does not export.

Direct hits that cross a damage band can knock off a weapon mount. The roll,
chassis gate, side-dependent odds, recovered condition and final component/RNG
state match 2,048 original paths. Removed guns disappear from the rendered
model; all equipped chassis also pass a removal comparison against their bare
models. Lost mounted weapons now become debris at the original destruction
point, before later condition rolls consume random numbers.

The shell reloads its pre-sortie save, consumes simulator counters and performs
the existing verified accounting. The report shows the flown mission while the
next mission's script and briefing are prepared. Leaving the report for another
tab exposes that new briefing. A dead pilot or lost war gets the original replay
dialog. Accepting restores the pre-sortie hangar and the same compiled layout;
the failed attempt's simulator counters persist. Loading a sortie clears slots
10 and 20 through 42, as in DBSim_LoadScriptDat. Declining saves the terminal
career, and Continue Game displays End of Game. A completed campaign queues
Victory and Credits; a surviving training sortie returns to the menu.

`mission_return_test` exercises live result generation, the next briefing, death,
replay, counter reset/persistence, terminal saves and training returns through the
shell's actual controls. UI captures are kept in the companion analysis under
`analysis/cpp/mission-return`. The layout uses original screen coordinates and
the independently verified widget paints. Full debrief-screen native framebuffer
comparison and button flash timing are still separate work.

## Destruction effects and lighting

`mission_effects` owns the original three effect pools. Their entries retain
stable slots and allocation order. Finished entries stay allocated until the
draw flush. A debris burst can append new pieces during its own pool pass;
traversal obtains the next link after the callback, matching the original
scheduler. The light flush precedes the explosion flush, keeping a final flash
through the frame after its owning explosion finishes.

Full debris construction draws the timer before bearing, pitch and spin.
Weighted group selection still consumes its draw when the pool is full; piece
construction does not. Missing authored orientation leaves the launch yaw.
The C++ fixtures compare all these paths against original instructions, rather
than adopting the different ordering in the attributed reference implementation.

Component wreckage uses the component's composed frame; missing `.DMG` debris
indices select default group 2. Structure debris above index 5 also throws
BASE_DEB groups 10 and 12. Landskimmer wreckage inherits its flight displacement.
A gun knocked off by the direct-hit roll falls as a plain piece; a gun destroyed
by its condition notification bursts into group 2 and explosion 20. Both use
weapon model index 2 from the template and the hardpoint's stored throw pitch.

Fire construction runs one update immediately. Flames follow the collision
cluster's centre through its animated model node. The ten-entry pool replaces
the fire with fewest loops remaining, with the Moon filter applied after that
selection. Fire sound requests retain the original wrapping distance calculation.
Audio playback now consumes these events; sound counter cleanup differs as documented
in the top-level README.

Dynamic lighting preserves per-object point/directional selection, attenuation,
ramp overreads into adjacent table fields and the existing model-node light
restore behaviour. Zero-intensity ramp entries skip selection in the original,
so a slot can retain the renderer light made for a preceding object. The native
fixtures include those transitions. Terrain keeps its precomputed lighting.

`mission_effects_test` also checks capacity, settled/secondary debris, attachment
movement, fire eviction, Moon filtering, deferred light release and rendered
HERC destruction. Captures are in the analysis's `analysis/cpp/destruction`.
The full suite currently has 87 passing tests. Isolated native comparisons and
the joined C++ checks are distinct from a complete original battle replay.

## Armed structures and convoys

`mission_structures` joins gun/missile towers, the landed transport and ground
vehicles to the shared combat, pose, ordnance, route and movement systems.
Tower acquisition uses the live object list. Seeks update the real barrel node
before either muzzle is transformed. Gun lead reads the target's current travel
speed. The transport retains three independent targets and nine firing clocks;
only its rocket dispatch temporarily installs a shared object target.

Damage and collapse still run before the class-specific update. Plain buildings
keep their idle animation; armed buildings use the turret's flash sequence. The
initial flash timer comes from BASES.DAT, so a turret with a nonzero interval can
play that sequence once before its first shot.

Vehicles select the first surviving mobile member of the first four group slots.
The leader follows the authored route. Followers use BFORMS offsets, rotated by
the original first member's attitude even after another member takes over.
Movement samples the ground at four points using the previous full attitude.
A blocked step restores position and all angles from before navigation, then
starts reverse recovery. Vehicle contacts bump other objects or check building
volumes; they do not use the walking HERC's terrain-normal and contact-damage path.

The authored Mobile Missile placements belong to groups led by missile towers.
The original class gate therefore gives them the plain building update: they
stay parked and do not fire. The integration test checks this C2_01 case alongside
firing and damage for gun towers, missile towers and the landed transport. Both
C1_06 convoys move toward their destinations and replace destroyed leaders.

`structure_weapons_test` compares 4,096 tower and 4,096 transport updates, including
RNG, target references, animation seeks and shot frames. `vehicle_routes_test`
compares 4,096 full convoy updates and 2,048 contact tests. The original navigation,
leader selection, formation calculation and terrain-query coordinates execute in
these captures. Waypoint storage, terrain heights and collision answers remain
supplied boundaries. The joined tests use the real mission stores and terrain.

## Target HUD and gunsight

The forward cockpit draws the original reticle states, target pips and brackets,
locked colours and off-screen direction triangles. The target box is masked by
the canopy cutout; the reticle and arrow use the cockpit canvas. Box height uses
the horizontal distance from the player's origin, while the arrow's unusual
up-axis check uses approximate 3D distance from the camera eye. These two origins
must not be combined. Sizing still clamps to 25-75 device pixels in both video
scales. At exact horizontal coincidence the reconstruction guards the original
zero divisor, as documented in README.

Waypoint diamonds and arrows follow the group's next route point. Alt+D drops
the separate nav marker. It arms only after moving more than 10,000 units away,
and clears on returning strictly inside that range, posting WAYPOINT REACHED.
The compass labels use the original quantized metres. The clock advances once
when its unsigned coarse-time deadline expires and wraps at 99:59. It does not
catch up multiple seconds after a missed redraw. The speed readout uses the
normalized walking profile or the Razor's separate ceiling-rounded scaling.

Independent v1.1 captures compare 4,096 target draw sequences, 2,048 waypoint
polygons/captions, 8,192 clock updates, 2,048 speed calculations and 2,048 marker
updates. Original projection and arrow rotation execute in the target captures;
the world-to-camera result, UI contexts and final raster endpoints are explicit
boundaries. Existing raster fixtures cover polygon and bitmap drawing. The live
desktop input check still passes movement, turret/fire, console controls and pause/exit,
and its composed cockpit capture was inspected. The complete-frame regression
below now covers 174 idle, moving, view-change, squad-command, Razor, assault and
death-camera samples. Further battles and interactive camera controls still need
comparison.


## MFD status and target pages

F1 and F5 share the original status painter. The player and squadmate pages use
pilot names; other HERCs use their type names. Buildings and vehicles use the
BASES/VEHICLES silhouette and string-table index; flyers use FLYERS frame 0.
The initial squad roster persists after casualties. SELECT advances that roster
or the live target list, with the original brief scrambled readouts.

All 21 chassis PDGs are decoded, including each view and its hardpoint placements.
The compact status diagram averages the correct armour components for each
limb. Internal damage drives OK/SHIELDS DN/INT DAMAGE/CRITICAL/DESTROYED labels.
Friendly subjects show integrity; Cybrids show the v1.1 three-dimensional range
in metres. The name font is changed for HERCs and empty targets; a building or
flyer retains the preceding font, as the original does. The tint walk replaces
only the region's palette-key pixels. Overlay and additive modes are also
implemented for the later full damage page.

The status screens retain an unavailable destroyed or immobile subject for 300
coarse ticks. A new subject does not clear the existing hold latch. Refresh and
selection scramble use strict unsigned deadline comparisons. The MFD body is
clipped to its inset; mode buttons sit outside that clip. Cockpit button actions
now use left-release matching and right-release hit tests, with momentary button
feedback and cancellation on release outside.

`mfd_status_test` compares 2,048 original paint dispatches and label sets across
all 21 real diagrams, 1,024 retention steps, 2,048 complete component-readout
arrays, 1,024 scramble updates and 128 full pixel recolouring walks. The original
v1.1 painter executes; object records, damage-query virtuals and final draw/label
sinks are explicit boundaries. These are not whole original cockpit captures.
`mfd_live_test` draws the target pages from four compiled missions, exercising
37 distinct resource bindings and a four-member player squad. The desktop input check covers F1, F5 and SELECT hold/cancel.
Component selection and highlighting use the targeting pod described below. Other MFD/HDD pages and startup/dropout sequencing are described below.

## Navigation map

F3 renders the mission's flattened height grid. The bounds are the entire compiled
coordinate list, grown by 60000 units, not the visible actors or their routes.
The map builder executes the two original contour triangles per cell, retaining
the last unused row/column and palette indices 16-31. The live panel uses the
original 200000-unit scale, player hull heading and five-pixel centre cross.

`navigation_map_test` compares 32 whole terrain rasters, 2048 projected placements
and 128 rotated/clipped frames with original x86 captures from both retail builds.
The two builds agree on all these cases. `mfd_live_test` checks real terrain and
rotation in four missions. A completely flat area can remain visually unchanged
when rotated, so the integration check requires changes on the varied maps.

The source builder admits last-column linear wrapping and reads one row past its
allocation on the top edge. The 122-compilation audit reaches the latter only in
C2_08 and C3_09. Out-of-allocation samples use transparent zero rather than heap
contents. This small rendering repair is documented in the README.


## Flash Comm and squad orders

F2 now paints the original six-order panel, hotkeys, selection outline and XMIT
feedback. Mouse selection, double-click transmission, keyboard navigation and
Alt shortcuts call the live squad receiver. Replies enter the gameplay
event stream and the squad communication channel described below.

The receiver preserves refusal conditions, tactical-state changes, radar and
fire latches, target selection, guard destinations and reply suppression. The
broadcaster ranks available squadmates and stops after the first acceptance for
ATTACK MY TARGET and HELP ME. Even a refused repeated GUARD, PATROL or GOTO
request updates its stored destination, matching the original.

`squad_commands_test` compares 4,096 original receiver cases and 2,048 broadcast
sequences. Acquisition and state-entry callbacks are controlled boundaries in
these captures. `flash_comm_test` checks 1,024 verb/toggle cases and 256 native
paint plans. The live test applies radar, fire, movement and join orders to a
four-member squad. The desktop input check selects F2, sends SCAN and EMCON, and verifies
XMIT press/release feedback. JOIN ON ME's undefined ranking value is repaired as
described in the README.


## Computer message port

The live cockpit consumes computer warnings, paints the original red marquee
and plays its recorded CVM clip and selected alert tone. Radar and automatic
tracking changes withdraw their two opposing announcements before posting the
new mode. Walking HERCs announce power-up after 200 coarse ticks, reading the
first ten internal systems. Flyers do not make that announcement. Leaving the
mission releases its speech and tone voices; `--no-audio` also applies here.

`message_port_test` compares 10,240 steps in 80 persistent histories with both
retail executables. It covers posting, delay, expiry, queue order, withdrawal,
minimum/maximum display time, duplicate suppression, disabled-player and
external-view gates, speech and tone choice. Clock and output devices are
supplied boundaries. `message_paint_test` compares 512 native plans for frame,
text position, baseline, blinking and clipping. Complete original cockpit-frame comparisons remain a separate task.

The full-queue and priority-insertion defects are repaired as described in the
README. Separate checks exercise those repaired paths. The sample test decodes
all English archive speech and the four message/static tones. The Desktop input
check exercises the ticker in the live cockpit; its ACTIVE RADAR MODE capture
was inspected. The squad and training channel is now connected as described
below. Positional battle audio is connected as described below.


## Squad radio and training instructions

Squad callouts and Flash Comm acknowledgements use the pilot's original voice
bank, name, portrait and SNC mouth animation. A reply opens with static, speaks
and closes with static. Its subtitle waits for the portrait to start. The MFD
shows the transmitting pilot in place of its current page, clipped to the inset;
portrait offsets remain in device pixels while the bitmap doubles. Pilot names
use their assigned slot colours. The death scream alternates frame 27 with
static and leaves the lost pilot's radio on static when its script ends.

Speakerless mission warnings use COMMAND0 and the HQ caption. TRAIN1 through
TRAIN4 use their numbered command tables, join every sentence of an instruction
and play its loose TM recording. The CD's 65 English instructor files are
included byte for byte under `assets/game/SIMVOICE`, with a hash manifest.
`--data` also locates that directory beside a selected VOL directory. Archive
priorities remain separate from these loose recordings.

Native comparisons cover 8,192 three-box service cases, 1,112 persistent portrait
histories (41,149 observations in each of two retail builds), 512 pilot-caption
paint plans and all 65 training blocks at both original line limits. The radio
service captures control speech and paint callbacks; the timeline check executes
the original start, decoder and global service. The caption check supplies font
metrics and framebuffer sinks. These component checks do not establish an entire
original cockpit frame or a full battle's presentation-RNG history.

The real-resource integration check exercises 117 replies across all three voice
banks, three death screams, 65 instructor messages and the HQ warning. Audio
checks decode all 213 English archive voices and 65 instructor recordings. Review
captures are generated under `build/radio-captures`. The original scheduler's
concurrent-slot overwrite is repaired as documented in the README.

The heads-down squad panel, in-flight message preferences, external views and
positional battle sounds are connected as described below.


## Missile camera and EO guidance

F6 now draws the original missile display. Selecting an EO launcher automatically
saves the current page and opens it. A manual page choice lasts until the EO
condition ends, when the saved page returns. The original holding flag also gates
radio portraits, even when the pilot manually chooses another page. Starting with
F6 already selected preserves the original saved-mode/holding corner case.

The camera follows the last rocket fired by the player, regardless of subtype.
It adds the original signed Q14 500-unit offset along the round's horizontal
right axis and copies all three angles. The inset uses focal shift 7, near plane
128, no horizon, and the original flat terrain writer. It retains the rightmost
background column, black cross and radius-30 ring. The idle page uses the
launcher ammunition sum and original READY TO / LAUNCH / NONE / LOCK labels.
The dirty byte retains the preceding image when no refresh is requested. The
unidentified screen enable field is kept at its default zero; no additional
runtime writer has been established.

Holding the trigger steers an EO round and consumes the movement axes and fire
byte before the player's input pass. Release permanently changes the round to
unguided subtype 0. The weapon chain stays on its current launcher through the
release tick. A guided impact latches fire until release. Only the currently
tracked rocket can raise the flash; older player rockets no longer trigger it.
The camera keeps its stale handle after pool removal until the painter finishes
the 30-coarse-tick flash and detects the missing round.

`missile_camera_test` matches 8,192 native mode transitions, 4,096 paint plans
and 256 dirty-byte updates. Rendering and widget calls are explicit boundaries
in those captures. `untextured_terrain_test` compares 512 complete original
rasters. `missile_scenes` matches eleven full terrain/actor frames at the actual
195 by 121 inset size, including all ten theaters. The native fixture supplies
model resource storage and verified distance-ramp bindings, with the same
controlled poses and bank packing as the normal scene comparisons.

The final two-pixel discrepancy in a distant quad exposed a winding-order error:
`0x4841af` tests the projected polygon's signed area before viewport clipping,
and reverses it when the area is nonpositive. The flat terrain pass now follows
that order. Rounding can reverse a thin projected quad even with correct 3D
facing. Main model painters retain their separately verified authored winding. The
navigation map title now paints after its map image too, following the original
MFD repaint order.

`mission_missile_test` exercises launch, both steering axes, consumed controls,
release, camera draws, manual page overrides, older-round impacts and the
post-impact trigger latch in a real mission. Desktop input checks additionally use actual
keyboard events for F6, weapon selection, held-fire guidance and page overrides.
These checks do not establish full original cockpit repaint scheduling or a
complete battle's input/RNG history.


## Heads-down cockpit and side views

F7/F8 now connect the command map and damage detail to the live mission. The map
uses the same native terrain raster as F3, with the original mission-border
margin, zoom bounds, integer pan steps, grid, markers, route and dropped nav
point. The selected pilot blinks and draws the saved/current order link. Selecting
a unit frames its last drawn map position, including the original retained box
when a contact stops being visible. Pilot selection, order keys, map clicks,
Tab, XMIT and CANCEL feed the existing verified squad-command receiver.

Damage detail follows the selected player, squadmate or target, using that
chassis's PDG region order, hardpoint slots, weapon pictures and live damage.
The original first-13-row limit is retained; no input binding for the unused
paging functions has been established. Structural cockpit halves share their
mean tint, while retaining individual percentages. Weapon-view recolouring
reads the current raster; structural tint mode 0 restores pixels from the clean
chassis art. Caption drawing precedes the doll and can be partly recoloured by
an overlapping view rectangle. Percentages align left within their reserved
column. Text receives the constructor's original (0,-1) offset.

Squad boxes show the current portrait/static frame or five idle labels. Idle
condition uses the mean of 19 structural readings, despite the original text's
references to shields and internal damage. The order line follows the native
behaviour descriptor and standing-order overrides. Both video states retain
the pilot's name plate. Empty slots are flooded inside their bezel.

F9/F10 use the original left/right canvas origins, projection centres and clip
masks. HB2 is mirrored for the left view. HB0 is installed after HB1, preserving
the forward image's nontransparent pixels in the six-row overlap. View commands pass the original queue gates;
transitions scroll by 10 vertical or 20 horizontal pixels per presentation step.
Heads-down arrows belong to the map/damage panel, with movement input disabled.
The Razor's heads-down viewport retains its visible world corners.

Validation consists of 257 original damage rasters, 2,048 marker plans, 8,192
persistent map state observations and 360 command gates. The damage capture runs
DBSIM's constructors, icon placement, tint choices and pixel walks; its resource
records, allocators, text metrics, glyph output and sprite blits are supplied.
The marker captures supply projected positions and distances, then record the
original sprite/box/ellipse calls. Existing map/raster fixtures test their lower
layers. The nine-layout integration test exercises actual resource bindings and
orders; Desktop input tests cover the visible controls and forward/side transitions.
Regeneration tools are `export_cpp_hdd_state.py`, `export_cpp_hdd_paint.py` and
`export_cpp_hdd_markers.py` in the analysis repository. The three repairs to empty
weapon names and hidden click regions are recorded in the top-level README.

Preferences are connected as described below. Complete original cockpit-frame
comparisons now cover map/damage entry and return; further interactive map
operations remain to be checked. Current battle comparisons are listed above.


## Cockpit power-up and damaged sensors

Walking HERCs now start with empty weapon rows, dark shield rings and the
original growing scanner dish. Rows arm at strict 20-tick intervals, energy
and Turbo bars ramp, shields fill one unit per coarse tick, and the compass
winds from north. The Razor bypasses this sequence. The original compass
branch can finish immediately for headings past half a turn; that behaviour
is retained. Startup completion reports damaged systems only below the
original 90-percent condition threshold.

Sensor-array damage independently interrupts weapon rows, HUD, MFD and HDD.
The original sprite sequences run through their final frame before returning
to idle. Weapon rows wipe off and back on; the MFD retains its shipped
sequence-selection quirk, using the same wipe in both directions. HDD pages
remain selectable while dark, other buttons retain one pending press, and
a later press replaces it. The HUD and HDD keep servicing their timers when
offscreen; weapon rows and the MFD use their original visibility gates.

`tools/export_cpp_panel_lifecycle.py` captures 2,048 power ramps, 4,096 compass
inputs, 2,048 arming observations, 32,768 coupled dropout/animation states and
6,144 scanner steps. The C++ comparison also checks the complete presentation
random state after each history. Another 2,048 coupled states agree between
both retail executables. Clock, sprite output, dependent-damage reads and
message delivery are explicit native harness boundaries. Compass tests enter
the isolated wind-up block with supplied heading and widget state.

The live display samples the 16 ms wall clock for these coarse timers. Radio and display faults now share a presentation random stream,
separate from simulation decisions. Sound variation and cockpit shake also
consume this stream. A complete original-process presentation history still
needs comparison. The original accepts a sprite
sequence index equal to its count and reads outside its array; the C++ helper
rejects that invalid index. No shipped valid sequence is removed.


## Targeting Pod

Tab cycles the selected target's surviving components while the forward cockpit
is open. The HUD uses the component point and its small aiming pip; F5 outlines
the matching region in the compact damage diagram. Heads-down Tab retains its
map function. Automatic turret tracking continues to use the ordinary aim node.
The pod is consulted only inside 30,000 world units (180 metres), with an
exclusive upper boundary. Beyond that distance the whole-target box returns.

A target change resets the rotation cursor but retains the last component id.
Damage above 104 starts the lock-decay counter; at 155 it disables component
targeting. Decay advances only when the close-range resolver runs, and the
expiring frame still reports its component. Missing parts advance the rotation.
The original skip-before-test walk can lose a lock when only its current slot
remains. Selecting a structure initially disables the lock, but Tab calls that
structure's own sequential component walk and can re-enable it. This path is
present in both retail builds, despite the reference notes calling it unreachable.
Flyers without a HERC chassis have no targetable components.

Native fixtures cover 8,192 histories through the reset, cycling, occupancy and
resolver functions in both retail builds. The geometry getters are explicit
boundaries. Another 7,560 status-painter cases cover every component id, side and
scramble state across all 21 compact diagrams. Highlighting is absent while the
status page scrambles its name, even though damage tints continue. The live
mission test checks the range boundary, part loss, decay, reselection and F5
resource composition. These are separate from a complete original battle replay.

When the last eligible part disappears, the original resolver requests component
-1 for one frame. Its HERC position getter indexes before the component array.
The C++ getter returns the object's origin for an invalid index, while retaining
the original one-frame component flag and subsequent loss of lock. This prevents
an out-of-bounds read without inventing another target component.


## External camera

V opens the outside view and V or Escape returns to the cockpit. Arrow/stick
axes orbit the selected HERC; holding the trigger changes the vertical axis to
zoom. Enter and Tab alternate camera and HERC control. N visits squadmates,
which always retain camera control. Each HERC keeps its own distance, angles
and rates, including after returning to the cockpit. Hidden cockpit widgets
reject their keys and clicks while outside. The player's death opens and locks
the original walker or Razor orbit until the existing death countdown completes.

`view_camera_test` compares 9,216 persistent steering and update states in both
retail executables, including 9,292 ordered terrain queries. It covers free,
orbit and chase modes, signed wrapping, pitch/range limits, ground rollback,
rate damping and all 50 chase-history entries. Terrain heights and normals are
supplied boundaries; matrix math and interpolation execute in the original.
The chase path retains the original one-frame interval mismatch. Its all-zero
history guard returns the newest position instead of looping forever; normal
entry is gated until 50 frames have elapsed.

Four native caption plans verify the shipped font metrics, viewport band,
identity labels and control labels. A real-mission test checks input routing,
squad camera retention, free movement, chase gating and death-camera locking.
Desktop input testing additionally checks eleven keyboard/window interactions, with captures in
`analysis/cpp/live-external`. These are independent camera and integration
checks, rather than a complete recorded original battle.

Developer camera selection is connected as described below. The live camera
runs on the same fixed simulation steps as the current GLFW host.


## In-mission preferences

F12 and Alt+P open the original bottom strip with a circling view of the player.
Mission time stops. Closing it restores the selected camera and control owner,
including another squadmate's outside view. CONTROLS opens over a frozen copy
of the preferences picture. Both panels use the original plates, fonts, label
alignment, mouse hit boxes, focus warps and 160 ms key-press feedback. Tab,
Shift+Tab and Insert all move forward, as in the original command-mask path.

The nine preferences connect to message modes, audio category switches, terrain
range/textures, HERC LOD, structure/flyer detail and destruction effects. Thrown
weapons retain the HERC detail bias from their creation. Sound settings grey
out without an audio device; absent SIMVOICE resources force both message modes
to text. The original voice gate is retained: PILOT MESSAGES set to TEXT ONLY
also suppresses computer speech. Preferences save nine named bytes by merging
with the current 54-byte file. Controls save their own thirteen-byte span only
when a joystick is present, preserving unrelated settings in either case.

`preferences_test` matches 4,704 state observations and 96 complete indexed
panel images from the v1.0 executable. The original constructors, event loops,
click handlers, option-list logic and painters execute in the harness. Device
capabilities, allocation, resource reads, glyph writes, bitmap blits and file
output are controlled boundaries. This does not compare hardware enumeration
or establish the complete moving cockpit's pixels. The exported corpus is
`analysis/cockpits/cpp-preferences.json`, regenerated by
`tools/export_cpp_preferences.py` in the analysis tree.

Native click traces establish that each walking button has its own action list;
they are not a single alternating pair as the reference notes suggest. The
recommended binding can name an action absent from that row's list. The
original then chooses the first available entry, so walking BUTTON 6 receives
LINK WEAPON rather than NEXT WEAPON. Both details are preserved.

Sixteen desktop input checks cover panel entry, pointer/keyboard interaction, frozen
controls background, disk persistence and restoration of a squadmate's camera.
The mission camera test also verifies that twelve preview updates leave its
retained pose, orbit and rates unchanged. The preview advances per rendered
pass, like the original, with an 8 ms host wait. Joystick controls are connected
as described below; without a device the controls rows appear disabled.


## Joysticks and original input bindings

The GLFW mission now accepts a joystick, throttle, rudder and cardinal POV hat.
CONTROLS edits the original walking and Razor bindings. First connection seeds
and saves the original defaults; later changes preserve unrelated preference
bytes. A second device can supply missing throttle/rudder axes and extra buttons,
up to eight in total. Unplugging a device immediately restores keyboard control.
On Linux, named flight controls distinguish a twist grip from a throttle even
when their host axis numbers differ from the old Windows API. The host matches
GLFW device identities to Linux evdev metadata and maps named throttle/rudder
axes to their original roles.

The response curve, dead zone, axis priorities, keyboard remapping, direction
reversal, hat modes and held-button latches follow the original input builder.
The FIRE lookup retains its original use of the walking binding block even in
the Razor. Only the first pressed action button is dispatched on a tick. Modal
panels use those same latches, so a held fire button does not immediately close
a newly opened panel. Chase view, ATT, shield balance, target/weapon selection,
fire groups and the original HDD-button quirk are connected. Backslash centres
the legs under the torso; Backspace centres the torso on the legs.

The shipped `DATA/KEYJOY.CFG` supplies Tilt, Backturn, Missile and Rudder reversal
settings. A `keyjoy.cfg` in the user save directory overrides it. Each setting
accepts the original `Default` or `Reverse` value. GLFW's normalised axis range is
converted to the original unsigned 16-bit response input; Windows device
calibration and driver enumeration are outside the native comparison.

`joystick_input_test` compares every one of the 65,536 raw axis values, 16,384
button/hat packets, 8,192 persistent binding states and 4,096 leg-centring
calculations against both retail builds. The harness executes the original
response, input builder, latch updates, one-button dispatcher and fixed-point
centring arithmetic. OS polling/capabilities, outgoing action recipients and
C runtime memory routines are supplied boundaries. The fixture digest and
scope are in `analysis/gameplay/cpp-joystick.json`; regeneration uses
`tools/export_cpp_joystick.py` in the analysis tree.

Injected controller snapshots additionally check two-device merging, hats, latches,
disconnection, first-time preference writes and an actual CONTROLS interaction
that changes and saves a button binding. Those tests exclude physical devices
so a connected controller cannot change their results. Recipient actions are
covered by their simulation tests and live integration checks; these fixtures
do not establish a complete original mission trace.


## Pause, status and objectives panels

F11 now opens the original objectives panel, using the compiled mission's block
13 text. Q uses the current objective evaluation, including the first unfinished
mandatory objective's three authored lines. The fourth line is empty in the
original loader. The shell supplies its compiled text directly; a standalone
`--script` launch reads `mission.str` beside the script when present.

Pause and exit retain their smaller plate. The layouts preserve the original
mismatch between declared sizes and bitmap extents, the five-pixel offset in
the objectives body, transparent corners, and measured title placement. Status
bodies stop at their first empty line and place a single line on row one;
objectives skip empty lines and show at most seven. A space is still a line.

The panels freeze mission time, focus the first button by moving the pointer,
and restore its old position on exit. Tab, Shift+Tab and Insert advance focus.
Return or the trigger activates it; Escape always activates button zero.
F11 again does nothing while objectives are open. Keyboard repeat follows the
original event path. A keyboard/controller close paints its pressed button on
the extra modal pass, replacing the earlier arbitrary 96 ms hold. Left-button
presses cancel when dragged off the button. A right-button release selects the
button beneath the pointer, independently of where it was pressed. Preferences
and controls use those same mouse rules.

`alert_panel_test` matches 80 complete indexed panel images and 1,840 constructor,
input and close-state observations from v1.0 DBSIM. The original constructors,
key handler, focus calculation, button receivers, flash servicing and painters
execute in the harness. Resource reads, allocation, pointer warps, glyph/bitmap
writes and the clock are supplied boundaries. The corpus includes all twenty
status rows, unused canned rows, objective gaps, one-line bodies and held-button
images. See `analysis/cockpits/cpp-alerts.json` and `tools/export_cpp_alerts.py`.

Twenty live Desktop input checks exercise the panels, frozen background, pointer returns,
Tab/Insert navigation and exit cancellation. The F11 and Q text pixels in the
live mission match the original painters using that mission's actual text.
Captures are in `analysis/cpp/live-alerts`. This establishes these overlays;
a comparison of the entire moving cockpit remains separate work.


## Developer camera selection

`--developer` (also `-SPRUNKNOWN`) enables the original Ctrl+F, Ctrl+N, Ctrl+P
and Ctrl+T camera commands. Ctrl+F cycles through outside, free and attached
views. The last step rides the selected object's eye: a HERC's animated camera
node, a building's aim height, or a flyer's origin. The cockpit overlay still
belongs to the player. V clears that selection for its next cockpit return;
Escape retains the original follow-chosen flag.

Ctrl+N/P visit the live-object list in its original order, skipping positions
below -99000. Ordinary N keeps its different squad and nonnegative-height
filter. Ctrl+T changes input ownership. In a player orbit, the next view-chain
pass restores the Enter/Tab preference, so Ctrl+T's change does not persist
there. Captions follow the original redraw latch; free-camera entry and Ctrl+T
can leave the displayed control label unchanged.

Camera storage has as many retained slots as the player's group has members,
plus one reusable spare. A slot can be claimed by the first enemy or building
visited, too. Re-selecting an object on the spare reattaches and resets its orbit.
The chase entry gate counts presented frames. Camera motion still updates on
the GLFW host's fixed simulation ticks. While the camera owns input, an absolute
throttle lever cannot change the HERC's throttle, and its fire receiver is skipped.

`view_chain_test` compares 23,040 state observations across 7,680 commands in
both retail executables. The dispatcher, object-list iteration, view-chain
application, camera copying and attachment all execute in the native harness.
Widget handling, view-command queuing, caption painting and the object-specific
attachment points are supplied boundaries. The fixture includes unavailable
objects, locked cameras, developer mode disabled and repeated pool reuse. See
`analysis/cockpits/cpp-view-chain.json` and `tools/export_cpp_view_chain.py`.

Twelve Desktop input checks exercise the full cycle, selecting another object's eye,
returning to the player and retaining the caption. Captures are under
`analysis/cpp/live-developer-camera`. Broader mission and presentation traces
remain separate work.


## Battle audio and CD soundtrack

The live driver now passes weapon, hit, footstep, flyby, fire and engine events
to the sound catalogue. Local control tones, fire-loop starts and flybys have
separate non-positional events. Positional sounds use the current attached or
external camera transform. Fire updates move the shared loop; the Razor updates
its engine loop's pitch and position. Walking HERCs play START3 at power-up;
the Razor instead starts HERCENG1 at pitch 42000/65536.

Catalogue calls retain original variation draws, FastMagnitude distance,
angle-table panning, category gates and integer truncation. At the exact camera
position the native pan is zero, hard left. Rolloff divides by the authored
maximum distance, not the difference between maximum and minimum. Setting the
category scale to zero still permits the native positional play decision;
muting the category suppresses that play. Local muted sounds still start.
8,192 request traces agree with both retail executables, including the complete
presentation RNG state after each history. The raster transform and SFX
operations are supplied boundaries in this comparison.

A repeated play starts another copy. Each catalogue record retains only the
latest handle, so its subsequent volume/pan/pitch/stop changes reach that copy.
Earlier copies finish independently. Warning ids 23-25 repeat five times. Fire
and Razor engine samples loop continuously. Native explosion construction first
discards a bounded-50 presentation RNG result when its sound is enabled; the
new event retains that draw before playing the impact sound.

Speech has five filename-keyed slots. A miss closes the least recently used
resource, with equal timestamps choosing the lowest slot. Replaying a cached
clip layers another copy; later eviction stops only the most recent one. Native
execution confirms that slot offsets +0 and +0x3e both receive the opened SFX
resource handle. The original SNC constructor copies the latter into the former.
4,096 persistent acquisitions and playback starts agree in both builds. SNC
file reads and SFX open/cache/close/start are boundaries; lookup, eviction,
clock comparisons and handle copies execute as original instructions. Portrait
scheduling remains covered by the earlier speech tests.

Ordinary modal panels leave audio playing. Focus loss stops current catalogue
and speech handles; returning restarts only the continuous effects, retaining
their last volume, pan and pitch. Mission exit releases every host voice owned
by the session, including older overlapping copies. This last cleanup prevents
sounds leaking into the shell.

CD tracks stream through FFmpeg on a separate decode thread, with approximately
one second of buffered PCM. The miniaudio callback mixes already decoded samples.
All six bundled tracks decode exactly to the reference disc's INDEX 01 sectors:
167,507,088 bytes. EOF loops the selected track. The launch counter belongs to
the running shell, starts at zero and advances on every mission launch, including
training. The track is launch_count % 5 + 2; a nonzero training number disables
CD music. Both original simulators match across 360 selection cases. Native
mute/unmute and focus suspend/resume captures also verify saved-position use.
The C++ stream retains exact sample position instead of quantising it through
MCI's CD-frame time format.

The default data includes CD/track02.flac through track07.flac. Their file hashes
and provenance are in CD/manifest.json. Track 7 is not selected by DBSIM. Custom
data can supply the same names as WAV, Ogg or MP3. No matching music file leaves
the mission silent. --no-audio skips opening both the device and music decoder.

### Remaining audio boundaries

The catalogue and CD PCM are verified at the boundaries above. Host mixing is
signed 16-bit stereo at 44100 Hz, with miniaudio WAV conversion for effects, linear balance,
Q16 nearest-frame pitch stepping and 128 concurrent playback slots. HMI SOS's
channel allocation, conversion and final mixing have not been reproduced bit
for bit. The host caches decoded samples without the original memory budget.
It plays complete WAV payloads. Original-instruction checks across four builds
confirm that the original incorrectly subtracts the 44-byte header from the
already header-free data length. All 638 retained recordings lose 44 PCM bytes
in the original, about 1-4 ms; the port deliberately keeps those samples.
Positional sounds use the preceding world draw's camera, matching their location
in the original simulation loop. The heads-down map is deliberately prevented
from replacing that listener: an original sound-enabled process demonstrates
that it can otherwise suppress a nearby shot. The 68-event comparison below
checks this scheduling. Host PCM output and presentation RNG over a whole
sound-enabled battle remain outside that comparison.

All 124 CTests pass after this integration. The desktop preferences regression
also passes, including music/effects changes and returning to the live mission.


## Recorded demo integration

The shell reads TAPES/DEMOLIST.STR and selects `time() % count`, matching the
original attract-mode choice. Each launch increments the simulator CD counter.
The command-line `--demo FILE` selects a tape directly for repeatable checks.
Both use the seven bundled starting files without copying them over user data.
SCRIPT.DAT is read as recorded, including its stale trailing bytes; RESTORE.DAT
is not used to recompile the mission. It names the wrong mission in all three
retail tapes. Mission text is absent from the bundle and is left empty here.

`prepare_demo` merges only preferences 0-3 and 8-10 from the live configuration.
The recorded graphics/effects and control bindings remain. Live KEYJOY.CFG and
hardware capabilities still apply, as in the original. Recorded capabilities
do not create a virtual joystick. Preference edits during playback stay local
and the shell reloads its live settings on return.

`demo_playback` shares a cursor across simulation and nested panels. Queued
commands and mouse events drain while building input; the main command word
runs at the beginning of the player's input phase, after group updates and
before movement/firing. Button actions retain their later position. Modal
polls preserve the initiating frame's device block and do not advance mission
time. AlertPanel_Enter's pointer-focus adoption consumes one further input;
changing to a numbered button does not. A new original-code probe checks 36
focus cases at 00454c7c in v1.0. Mouse double-click intervals use the recorded
release timestamps. Live mouse input is ignored during demos; a live key or
window-close request returns to the shell, including from a dialog.

All 7,060 packets are tested for bundle inheritance and complete queue delivery,
in addition to the existing 8,084 original device-block comparisons. Desktop input tests
exercise recorded clicks, DEMO1's actual closing-panel mouse records, nested
preferences/controls, EOF and live abort. Three full demo regression runs reach
an ending. A real-window check opens and aborts two demos, compares the returned
menu pixels and hashes the settings/campaign sentinel before and after.

## Complete original demo comparisons

The three shipped tapes now run through the live C++ mission path against
complete v1.1 DBSIM captures. The original loads each tape itself; this probe
supplies neither gameplay inputs nor a fixed simulation delta. The live
preferences and KEYJOY file are retained, and both sides have no joystick.
Ending dialogs are acknowledged with Tab/Enter so an earlier death cannot
leave playback waiting for a recorded click intended for a later screen.

| Tape | Simulation ticks | Records consumed | Time units | Ending |
|---|---:|---:|---:|---|
| DEMO1 | 921 | 952 | 240941 | Player death, status 2 |
| DEMO2, component guard | 857 | 889 | 262068 | Player death, status 2 |
| DEMO3 | 3350 | 3660 | 786879 | Q mission exit, status 4 |

Time units are 125/256 milliseconds and include simulation updates only.
These are controlled retail-playback outcomes. The historical panel positions
in the tape analysis describe the recording, whose first two battles outlast
these retail playbacks. They are not interchangeable with these measured runs.

DEMO2 reaches the known destroyed-building component-index bug on tick 670.
Its unmodified regression stops at tick 669. A separate original capture bounds
that one read and continues to death at tick 857. The guard also fires on ticks
701, 717, 762 and 857; all other simulation instructions remain unchanged.
DEMO1 and DEMO3 need no component guard.

`original_demos` retains 5,801 snapshots, 11,030,867 field observations and
93,992,696 values across the three complete runs and DEMO2's unmodified prefix.
Actor order, positions, flight state, AI, components, shields, weapon state,
sensors, projectile/debris/explosion/fire pools, flags, input packets and RNG
agree except for two explicitly recorded timer departures described below.
The fixture retains the original values and checks each permitted replacement;
it does not omit those fields or accept arbitrary differences.

The first-divergence traces established several missing connections:

- Shield allocation buttons latch until the cockpit update, after recharge.
  Front takes priority when both directions are pending.
- Releasing an owner's fire marks its entries for the draw-phase deletion
  pass. Moon-filtered fire also occupies a pending slot until that pass.
- A direct hit on an already dead flyer creates literal explosion type 10,
  rather than entry 10 in the projectile's effect table. The impact fixture now
  uses non-identity effect tables, which expose that distinction.
- Combat steering reads a gun tower's turret direction through the same
  virtual getter used for a HERC's torso. The geometry fixture now includes
  the real building getter.
- Pending cockpit views affect target validation before drawing. Camera input
  ownership changes after the current player-input update. Applying Tab or a
  view transition early diverted one frame of Razor steering.
- Q can end the mission, but `Sim_PollPlayerInput` still finishes the current
  control update before returning that decision. The dispatcher stores the
  decision at `0x460799` and returns it at `0x460f96`.

### Why the 60 fps comparisons look slow

The two players show each world update until the next recorded deadline.
A single 450-unit update lasts 220 ms, enough to fill 13 frames of a 60 fps
capture. The input tapes contain no intermediate poses. The figures below
use the simulation clock from the paced English v1.1 captures under Wine.
Loading screens and time spent in dialogs are excluded.

| Playback | World updates | Simulation seconds | Updates/s | Updates at the 450-unit limit |
| --- | ---: | ---: | ---: | ---: |
| DEMO1 | 921 | 117.65 | 7.83 | 76 |
| DEMO2, unmodified | 948 | 147.72 | 6.42 | 220 |
| DEMO3 | 3,350 | 384.22 | 8.72 | 51 |

The two versions reach different outcomes in the second comparison. The
unmodified executable first reads outside the destroyed building's component
table at tick 670, about 98.5 seconds in. In this recording the player lasts
another 49 seconds. With just that lookup guarded, the same executable reaches
the C++ ending at tick 857 (127.96 seconds). Shifting either video won't bring
the last part of the fight back into sync.

DEMO3 also catches a presentation error in early C++ builds. At about 19
seconds the red `JAMMING ENGAGED` message should scroll over a black panel.
The equipment state changed, but the cockpit hadn't received the message.
Selecting the row with the mouse or keyboard now posts entry 42 or 43 from
`SYSTEM.STR` when the state changes. The demo regression checks for red text
inside the panel, excluding its border.

### Pointer-derived rocket animation timer

At DEMO3 tick 2,959, two new rockets inherit timer 246 from recycled homing
bullet slots. Rocket timer `+0x5d` overlaps the upper half of the bullet target
pointer at `+0x5b`. The preceding bullets point to `0x00f6a539`, and the rocket
constructor never initializes this timer. All four executable families reproduce
that alias in 120 bullet-to-rocket constructor combinations per build.

The C++ pool initializes a rocket's timer to zero after a non-rocket occupant.
It retains a previous rocket's timer and the separately established warning
latch. This avoids an animation delay determined by native heap addresses.
The regression records both original 246 values and requires zero in C++.
The next update expires both timers and all later observations agree. This
particular recording therefore shows no later simulation divergence from the fix.

The capture report is `analysis/replays/cpp-original-demos.json`; raw captures
are under `analysis/reference/tick-traces/cd_v1_1_1997_09_win95_e/demo*-*playback`.
`demo_trace`, `compare_demo_traces.py` and `export_cpp_demo_traces.py` reproduce
the comparison. `demo_trace_departures.py` identifies the permitted alias from
its actual previous pool occupant and target pointer, rather than allowing a
particular number at an arbitrary tick. The constructor evidence is retained
in `analysis/combat/native-projectile-pool.json`.


## Cockpit impact flashes and footstep kicks

The motion adapter now distinguishes footstep kicks from hit/landing shake
events. The player camera still rides the animated model node. Footsteps add
the original ten-value projection curve behind the fixed canopy; hits alternate
normal/impact palettes and scroll the whole indexed image. Click coordinates
follow the moved widgets. View changes clear the band and retain the original
slide rearming latch.

`cockpit_motion_test` compares 12,288 persistent native states and complete
presentation RNG histories. `cockpit_composition_test` adds 3,072 original
frame/projection states and 2,880 paired-palette histories across every world
and cockpit scheme. Native fixtures come from v1.0 and v1.1 DBSIM through
`export_cpp_cockpit_motion.py` and `export_cpp_cockpit_composition.py` in the
analysis tree. Host clock, raster output and widget translation are explicit
boundaries. The second fixture executes the original frame and cockpit-update
ordering, including projection installation, rather than arranging the two
effect ticks independently.

The frame saves the shake offset before updating it. Consequently the canopy
uses the new offset while the world projection uses the old one. Repeated hits
disarm the band without clearing the flash timer; the saved palette phase
determines whether alternation continues. Passing the step deadline without
visiting it exactly can retain the last kick. These are native branches, not
fitted visual effects. Each world/impact palette also retains its own shield
ring colours, updated only by the gauge's dirty/repaint path.

The ordinary twenty-interaction desktop cockpit test passes. The complete-frame
regression below covers forward-view movement, side-view restoration and
heads-down transitions. Original launch timing and battle frames remain
separate from the verified motion arithmetic.

The lift-start and separate death-flash code identified in the reference are
unused Earthsiege 1 leftovers whose required artwork does not ship. They are
not additional retail features to implement. Drop-pod deployment and the real
death camera already run in the mission.

## Waypoint and data-transfer verification

`player_objectives_test` compares 12,288 persistent original-code observations
from each retail Windows build. It covers leader-only arrival, the closed-route
exception, target announcement, strict range and angular boundaries, interrupted
transfers and completion latches. The native harness supplies resolved route
and order pointers; distance/bearing math, countdowns and message order execute
inside the original routine. Its fixture comes from the analysis tree's
`tools/export_cpp_player_objectives.py`.

`mission_data_link_test` adds complete simulation ticks for all eight authored
transfer missions, using practice/career launches and explicit prior outcomes.
The test places the player relative to the live subject, including C2_04's moving
vehicle, interrupts by aim and range, then completes the link. It also carries
C1_08's resulting flag 321 into C1_09 and C1_10. The latter retains its four allied
HERCs whether C1_09 is won or lost.

The original delay table's third entry is signed -25536, so the last two stages
are decided on consecutive ticks after two 5000-unit waits. An uninterrupted
link takes 126 calls at delta 81. The displayed TRANSFERRING DATA message has its
own ten-second minimum; simulation completion does not wait for that text.
Completed links stay latched. These transfer cases combine native subsystem
comparisons with joined C++ mission tests; their entire original mission runs
have not yet been compared.

## Complete original cockpit frames

`original_cockpit` runs the live compositor with the first campaign handoff,
idle, moving and view-command input, with a fixed simulation delta of 81. The
original process uses the same coarse clock, `1 + floor(elapsed / 32)`. Five idle
frames, twenty-five movement frames through tick 511 and forty-two view-change
frames, thirty-three map-control frames, thirty-two squad-command frames and
eight Razor flight frames and thirteen assault frames match all 48,537,600
indexed pixels and all 158 RGB6 palettes. The fixture contains original process bytes, with no
masked or ignored regions.

This comparison corrected scaled HUD spacing, capacitor colours, the MFD clip
rectangle and the message viewport's translated glyph origin. It also found
three world-rendering issues: clipping the VUE rectangle before projection,
wrapping texture writes into the next visible row instead of native row padding,
and using distance-adjusted raster ramps for flat-shaded faces that read the
original DPL ramps. The two eleven-view isolated scene fixtures were regenerated
with separate ramp tables. Building construction also now leaves animation
threads unapplied until the original update path steps them.

`cockpit_trace resources fixture` performs the regression. Its diagnostic mode
accepts `resources handoff preferences output-directory ticks [inputs [capture-tick...]]` and
writes indexed frames, palettes and a `.presentation` file with the random
state and panel diagnostics. The image exporter is `tools/export_cpp_cockpit_frames.py`.
`tools/export_cpp_cockpit_random.py` checks the pixel and palette hashes for
each capture and writes `cockpit-random.bin` beside the frame fixtures.
The test looks up each saved random state by case name and tick.
Battle effects and further tactical-map interactions require additional
complete-frame captures.


The moving captures added three corrections:

- Footstep and hit callbacks retain the coarse time from inside the simulation
  tick. Processing their queued events after advancing the clock moved the
  projection kick across a curve boundary one frame too early or late.
- The throttle slider paints its previous value. The original cockpit update
  runs before the player-to-gauge copy, so even the first acceleration frame
  still shows the centred knob. Sixteen consecutive acceleration/reversal
  samples verify this order.
- Ground vehicles have render tag 10, although they share the structure pool.
  Treating them as tag 5 buildings incorrectly raised the render distance's
  origin to their aim point and applied building-specific shading. At tick 511,
  the supply transport's correct distance is 125438 instead of 125063, crossing
  from RMP fog slice 0 to 1. The pixels now match without a special-case offset.


### Side views and heads-down transitions

The `cockpit-view-presented` original-process run records 42 displayed frames
while entering and leaving both side glances, the tactical map and the damage
page. The probe captures the last `Screen_PresentFrame` call in each simulation
tick. Transition loops can present several intermediate frames; a buffer read
at the next tick entry can instead contain an unpresented viewport change.
The fixture records this capture boundary in its provenance.

These comparisons established the following details:

- Side-view sky bands use the cockpit canvas origin as well as the projection
  centre. Omitting it left narrow strips of the previous view.
- The shield gauge has a zero-sized rectangle at canvas (0,0). The original's
  inclusive visibility check still updates it on the edge of the left glance,
  but not the right glance or heads-down page. Right-view entry also repaints
  its current shield values; startup values are zeroed by the player's update.
- The tactical map fits the mission box without an extra margin, then invokes
  one zoom-in step. Grid offsets multiply the line number by the projected
  span before shifting by four. Rounding the step first accumulates error.
- Map entry has two repaint phases. Later marker refreshes use a strict
  30-coarse-tick deadline. Repainting on every frame moved a convoy marker
  before the original updated it.
- The MAP/damage title has a black backing. XMIT/CANCEL labels use a 54-by-20
  rectangle offset one pixel upward. Hidden magnifier widgets retain their
  previous pixels outside the damage page's drawing area.
- Computer messages are not painted during a view transition. When a message
  expires, its erasure paints a black box after the world draw for that frame.

The capture inputs use ordinary view commands and leave the mission data
unchanged. All captured indices and palette entries match without masks.
Additional captures below cover map controls and squad orders.


### Map keys, warning prompts and button flashes

A further 33 complete frames in `cockpit-map-controls` match the original after
XMIT with no selected pilot, zooming both ways, panning, recentering, and changing
pages. The warning row starts empty. An invalid XMIT request calls
`HddCommandScreen_SetMessageRow` (`0x44dc44`) with six refresh periods remaining;
`HddCommandScreen_BlinkTick` (`0x44d348`) counts those down. The captured SELECT
PILOT label and its background disappear on the same refresh in both programs.

A keyboard press calls `WidgetRoot_FlashPress` (`0x453078`) with a deadline ten
coarse ticks ahead. The flash service follows widget painting, so the pressed
image appears on the following frame. The arrows, magnifiers and XMIT now keep
that order. Mouse presses still follow the pointer's held state.

Keypad 5 only zeroes the pan offsets in `HddCommandScreen_KeyDispatch`
(`0x44cc40`). It does not request a repaint. Forcing an immediate repaint moved
a convoy marker one frame earlier than the original. The next timed map update
now installs the new offsets. Squad-order selection and transmission are
covered by the next comparison.

### Completed training comparisons

The first three original training handoffs now reach the same success ticks:
4,341, 7,689 and 7,317. Their result files match all 80, 92 and 128 bytes. The
third run includes reinforcement deployment, destroyed and immobilised HERCs,
four kills and twelve recovered weapons. Ordinary recorded steering, targeting
and firing inputs drive these runs; the mission data is unchanged.

That run corrected the automatic turret's lost-target timer, which advances in
the post-input cockpit update, and salvage ordering. The original pool prepends
new HERCs, then visits wrecks backwards, giving creation order. The permanent
whole-process fixture checks both the delayed return to centre and the final
ordered salvage records.

### Squad orders and radio portraits

The `cockpit-squad-controls` capture adds 32 exact full frames. Its ordinary
keyboard recording selects Jones and Ortega, designates the player as a defend
target, transmits DEFEND POSITION and SCAN FOR HOSTILES, changes pages during
replies, and returns to the forward cockpit while Ortega is talking. Together
with the earlier captures, the fixture compares 137 frames and 42,086,400
palette indices, plus every RGB6 palette component.

The original instructions explain the differences found in this sequence:

- `HddCommandScreen_Update` (`0x44c960`) caches the map between its timed
  refreshes. Pilot/order selection and Tab do not force a map refresh.
- `HddCommandScreen_DrawMap` (`0x44e30c`) draws the chosen unit's outline after
  all markers. Drawing it beside that unit instead allowed other markers to
  cover the outline.
- The selected order keeps its red hotkey. `RefreshOrders` (`0x44ddec`)
  redraws the labels; the next ordinary update erases the old selection outline
  through the previous-order field. A selected row's plate covers its small
  yellow selection bar where they overlap.
- Portraits use `Bitmap_BlitRotatedUnpacked` (`0x481750`) at twice their native
  size, with colour zero transparent. Its integer texture sampling differs from
  repeating each source pixel in a two-by-two block.
- `CockpitView_PerFrameUpdate` (`0x4327ac`) visits the MFD before the HDD. The
  MFD therefore consumes the preceding published portrait or static frame;
  the HDD shows the newly serviced frame. The message port then sees the new
  speech state, matching the caption's start and end.
- During the heads-down slide, the original restores the old caption background
  and redraws the current caption at a fixed screen position. The C++ slide now
  does the same rather than scrolling or hiding the caption.

Every captured pixel and palette entry matches. The final image of each slide
is part of this comparison; intermediate slide presentations are not yet a
separate pixel fixture.

### Reused mission text files

`FileRWStream_Open` does not truncate existing files. The original shell opens
`DATA/MISSION.STR` with flags `0x8102`, writes a length-prefixed resource, and
leaves any older tail in place. For example, the captured flight-training text
occupies 163 bytes of an 866-byte file. DBSIM reads the declared extent, so the
remaining 703 bytes do not belong to that mission's text.

The C++ mission-text reader now accepts that original handoff. It still checks
that the declared resource is present and complete; a shorter physical file is
rejected. The shared string-bank decoder keeps its strict extent check. A
regression writes a short mission over a longer one and verifies both this tail
handling and rejection of a truncated resource.


### Razor training and cockpit regions

The unmodified fourth training handoff now succeeds at tick 3,969 with every
captured simulation field and result byte matching the original process. A
second input recording flies out of bounds and continues through tick 4,000.
The boundary dialog has one Continue button; the diagnostic helper previously
selected a nonexistent second button. The live game window already handled it
correctly. The two recordings add 7,971 snapshots to the regression fixture.

Eight complete Razor cockpit frames, sampled from tick 1 through tick 3,968,
match every index and palette component. The checks exposed several rendering
details:

- `Gunsight_PaintAltitudeScale` (`0x43dd70`) paints the aircraft and ground
  markers against the terrain maximum plus 5,000 units. The original clips its
  separate tick tape entirely after translating the drawing context; the port
  preserves the visible result.
- `ThrottleSlider_PaintV` (`0x44819c`) mirrors the lever when its track is right
  of the centre. The Razor uses that arrangement.
- Cockpit masks contain both rectangular and per-row span regions. The 2D sky
  path clips polygons to each rectangle before generating their edges. Span
  regions instead clip the resulting rows. Flattening both into one mask
  changed edge rounding and the rightmost visible column. The 3D polygon path
  retains its separately verified region bounds.
- Original startup blits HB1, then HB0, skipping colour zero. A direct
  `Bitmap_Blit` (`0x48159c`) trace in `razor-startup` confirms that sixteen
  transparent pixels along the bottom retain the preceding canopy artwork.
- Ammunition rows use a separate rolling counter in 256ths of a round. The
  assault comparison below establishes its exact decay and paint timing.
- Computer messages keep the event's timestamp from inside `Sim_MainTick`,
  before elapsed time is committed. Using the following clock value delayed
  the waypoint message's scroll.

Addresses above refer to the v1.0 Win95 reference and are mapped to v1.1 for
process captures. Fixed timing removes presentation-clock drift from this
comparison. Input recordings enter after native device and trigger-latch
filtering; the C++ diagnostic uses the same boundary. Ordinary input retains
its normal latch handling. These samples cover flight, scenery, messages and
ammunition readouts; they do not establish all battle-effect ordering.


## Assault, escort and reconnaissance comparisons

The additional `original_training` fixture contains 11,722 snapshots from three
original processes. Assault matches all 2,401 states in the recorded battle;
escort reaches status 3 at tick 5,209 and reconnaissance reaches the player-death
ending at tick 4,110. Both completed runs also match every result-file byte.
These are coverage of those recordings, not successful completion of all three
training scenarios.

The comparisons corrected the tower muzzle offset (the in-memory type has a
two-byte prefix), flyer velocity inheritance for destruction debris, radar
updates during lethal movement damage, and the nominal flyer speed used for
weapon lead. A disabled player still runs the inert behaviour before the
separate pilot-input pass. During death the automatic camera takes the device
axes, while the pilot update continues with zero axes and retained throttle.
Removing the pilot update altogether stopped the wreck differently.

Thirteen complete assault cockpit frames now match every index and palette
component, including the presentation RNG. Weapon widgets paint their saved
values before exchanging the next state. The ammunition display accumulator
is a 32-bit value at mount `+0x7d`; `WeaponMount_PushAmmoGaugeState` (`0x40f330`)
subtracts the integrated rate 250 and clamps to `rounds << 8`. The gauge fixture
adds 3,072 native counter updates to the existing 6,144 energy updates. The lit
TRACK button uses the DARK font. Target brackets retain the preceding aim
block, project through the rebuilt view angles and use winding-aware arrow
fills. The squad sighting handler keeps a per-enemy report latch and advances
its shared rate limiter on each call-in, even when no report is sent.

### Ground shapes

The remaining two assault-frame differences were missing HERC shadows. Shadow
anchors and damage removal had been decoded, but the runtime did not submit
their flat shapes. `FlatObj_Draw` (`0x40991c`) now has a connected counterpart:
shadows and permanent drop-pod marks enter pool 0, tag 9, and draw after their
terrain cell, before its sorted actors. They keep the cell's fog slice; their
textures bypass lighting and fog. The shape's pitch, roll and height are fitted
to four terrain probes on every draw, retaining that orientation for the next
view. Removed leg shadows also stop that foot's footfall checks.

`ground_shapes` compares 48 full original frames, all 192 terrain probes and
persistent transforms. Both retail executables produce identical fixture bytes
for all four `FLAT2.DTS` roots, three theater palettes, four slopes and multiple
fog slices. The ring root is retained for inspection; none of the retail
explosion rows requests it. All shipped world descriptors select `flat2`.
The original crashes on a full 150-entry ground pool; this implementation
reports an explicit error instead of dereferencing a failed allocation.

Entry-point leads came from Herculan's `docs/retail/simulation/ground-shapes.md`
at commit `efaf7b1e25b1dd0536730d789ab6c3f677430603`. The native fixture executes
the original terrain fit and raster code, with host storage and height samples
supplied at their boundaries.


## Death-sequence rendering checks

The reconnaissance recording reaches its original death result at tick 4,110.
Sixteen sampled pictures now exercise the live rendering path through lethal
damage, cockpit shake and the automatic outside camera. Every indexed pixel and
palette entry now matches; `original_death_camera` retains the complete frames.

The corrected scene passes its raised render-entry centre to effect-light
selection. Using the actor's ground position incorrectly turned nearby point
lights into directional approximations. Ground shapes and objects outside the
terrain grid bypass that selection, retaining the active lights. These paths
follow `ObjList_DrawEntryRender` (`0x42876c`) and `FlatObj_Draw` (`0x40991c`).

The compositor keeps its backing surface before translating it for cockpit
shake. The exposed strips retain their original source pixels. On first entering
the outside view, the original clears the caption band after its initial paint;
the caption appears on the next update. Subsequent outside frames retain the
backing surface.

The separate `model_lights` test checks 108 complete frames, including posed
and equipped models under several lights. Both retail executables agree. It
also exposed writes beyond a textured polygon's returned edge count: later
polygons can read those rows. The shared texture workspace now retains them.
Addresses refer to the v1.0 Win95 binary; the capture tool maps them to v1.1.


The last two differences came from whole-model visibility and shared texture
storage. `TSBounds_ScreenVisibility` (`0x47613c`) rejects the shape before its
billboards are visited. Several explosion roots have zero stored radius, so a
sprite may overlap the viewport while its shape is rejected. The reconstruction
now uses the same projected bounding square, near-plane condition and three-pixel
margin. `model_bounds` checks 990 original answers from both retail builds.

The original packs BASETEX, VEHTEX, BULLETS, BEAMTEX, WPNTEX, all seven HERC
banks, the world's terrain bank and FLAT2 into shared 256x256 pages in that order.
A later bank can fill an earlier page's unused spaces. One clipped building
polygon samples those spaces through a retained edge row; keeping a private
atlas for each model produced fifteen wrong pixels. `scene_textures` compares
4,400 descriptors and 290 page checksums across all ten worlds. The snow-world
placements and affected page also match the untouched original process.
Standalone model tests keep their explicitly supplied isolated banks.

`EXPLOS.DAT`'s final type word is a flag, mapped by `Explosion_Construct`
(`0x407f1c`) to render class 2 or 8. It is not itself the class number.
`original_effect_pools` retains 3,867 complete process snapshots, including
explosion/fire owners, render classes, radii, animation frames, timers, loop
counts and pending deletion. All interpreted fields agree. With the earlier
captures, the process corpus contains 59,122 snapshots, 40,535,703 named fields
and 279,168,059 values.

The visibility entry point was identified in Herculan's
`docs/retail/rendering/dts-node-posing.md`; the effect-class and atlas rules were
checked instruction by instruction and against live process memory. The pinned
reference revision remains `efaf7b1e25b1dd0536730d789ab6c3f677430603`.


## Validation after the full-demo comparison

All 146 CTests pass, including `original_demos`, the fixed-input process fixtures
and all 174 complete cockpit frames. Impact and tactical fixtures were
regenerated from original instructions with non-identity effect tables and
armed-building turret getters. No expected gameplay values come from C++ output.


## Full fire-pool histories

`fire_pool` compares 128 original allocation histories, totaling 8,192 operations.
The real native free list and oldest-first iterator establish LIFO reuse,
least-lived replacement, oldest-entry tie breaking and unchanged creation order
on replacement. All four original builds produce the same decisions. The live
fire spawner uses the tested `effect_pool::allocate_or_replace` operation.

The original constructors additionally confirm sound-count inflation on a full
pool and a queued deletion retaining a pointer after its occupant is replaced.
Our occupancy counter and cancellation of that stale deletion are intentional
fixes. Filtered Moon slots use clean inactive state until flushing. These
exceptions are documented in the README and the analysis combat notes.


## Assault collision and retained cockpit selection

The longer TRAIN5 assault exposed an invisible CONDUIT footprint. Movement
was consulting the structure's initial condition instead of its current death
and collapse state. At tick 5,135 that made an enemy reverse and consume an extra
RNG value. `scene_actor` now carries the live destroyed flag and the first
component's destruction counter, updated with combat state.

Movement and AI probes also use different filters. Movement omits a destroyed
single-component structure with no hulk immediately. The AI ray query retains
it until its visual destruction sequence moves it out of the ray. An animated
structure switches from sphere to volume only after its first destruction
counter falls below 2. The `structure_collision_state` fixture checks 1,560
cases agreed by all four original builds. Pool traversal and final geometry are
explicit boundaries in that fixture; the assault exercises both queries live.

The cockpit retains its selected object independently of the player HERC.
Destruction clears the HERC's target, but the next display pass publishes the
retained selection again, including during the death view. The targeting-pod
integration test now selects through that cockpit path and completes the display
pass instead of directly modifying the HERC target.


`original_outcomes` retains an unchanged 5,924-snapshot assault prefix and a
separately guarded 6,056-snapshot complete run. The guard handles the same
negative building-component lookup already documented for TRAIN8 and DEMO2.
The unmodified assault differs in sixteen turret observations on ticks
5,924-5,939, then converges again. All other captured fields agree. The guarded
original and reconstruction agree in every field, including death on tick 6,055
and the exact 184-byte result file.

With the earlier fixed-input and demo fixtures, this is 76,903 complete process
snapshots, 63,810,671 field observations and 436,053,156 values. The original
captured bytes remain the source of every regression expectation. The additional
fixture is 41,069,756 bytes with SHA-256
`be0f58d6e9bf93e5ccc626af21c53d3e498c8a2474d359693ec29a6182dbbd5c`.


## Developer simulation controls

The live input dispatcher also routes the original freeze, single-step, local
movement, yaw, step-size and damage commands. `developer_controls` compares
6,144 command events captured independently from each retail Win95 simulator.
The original dispatcher, HERC handler, object search, distance test and transform
execute in that harness; UI handling and the final damage recipient are explicit
boundaries. The C++ fixture contains only those original results.

`developer_live` then drives three 44-tick sessions through the GLFW mission
window: ordinary input, disabled diagnostic input, and enabled commands. It
checks frozen-state persistence, one-step timing, actor/walker/combat pose
synchronization, selected step size and actual component health changes. Disabled
commands leave the complete simulation snapshots identical to ordinary input.
An invalid component changes neither health nor RNG. The live test uses the
existing real mission/squad fixture, with player protection disabled explicitly
for its damage-delivery check.

Damage remains attributed to the player. Ctrl+Alt+N selects the first deployed,
live side-1 object within a fast 3D distance of 100000, in original object order;
it does not select the nearest one. Movement and step-size commands belong to
HERCs; structures and flyers ignore them. Movement uses the full local rotation,
including pitch and roll, and updates the walking controller's retained pose.

The original component selector includes index 29, beyond the HERC's 29-element
array. `Herc_ApplyDamage` at v1.0 `0x417de4` reads that index without a count check
at `0x417e1d`. The port bounds-checks diagnostic damage, as recorded in the
README's deliberate fixes. Valid component damage still reaches the ordinary
combat path. Analysis details are in `docs/EXECUTABLES_AND_CONTROLS.md` in the
analysis tree.


## Assault success and debrief after played battles

The original training invulnerability option supplies a complete assault victory
on tick 7,317. Both implementations write the same 212-byte result file. The
unmodified original reaches its documented negative building-component read in
two short aiming sequences; the separately labelled guarded run matches all
7,318 snapshots, including fire, explosion and debris pools. The regression
retains an unmodified prefix plus that full guarded capture, without replacing
original expected values. The four outcome cases total 22,065 snapshots.

`played_debriefs` then compares complete saved state and shell RNG after eleven
actual original battle outcomes. Each original shell launch is recreated and
checked before its result file and final mission flags are delivered. The cases
include successful training, assault success/death, escort failure and
reconnaissance and defence death, campaign C5_04 disablement and an opening campaign patrol victory. These supplement the 100 consecutive shell missions whose
battle results are explicitly supplied. The new fixture contains the original
shell's before/after state and RNG, not values generated by C++.

At that stage the gameplay corpus covered 30 captures, 94,906 snapshots and
532,716,112 values. The campaign additions below extend that coverage.


## Complete defence outcome

The guarded original TRAIN8 process reaches player death on tick 7,917. The
regression checks all 7,918 snapshots, 43,375,858 values and the exact 112 result
bytes. Its existing negative building-component guard is recorded explicitly.
The original shell's resulting saved pilot and RNG form the ninth played-debrief
case. Expected state comes from the original programs.

This capture exposed a delayed aircraft death transition. `Flyer_ComponentDamageWrite`
installs the dead descriptor within the damage call, after its report and defeat
action, then stops any latched flyby sound. The adapter now makes that transition
immediately. A separate original-instruction check covers 48 cases in each of
four executable builds. The headless input adapter also now respects the
original cockpit widget gate for radar after the death camera opens; the live
window already did so. Weapon cycling and nearest-target selection keep their
separate global command path.

All 153 CTests pass after these corrections, including the existing 174 complete
cockpit frames.


## Later campaign checks

C2_10, C4_10 and C5_10 now have 1,536-tick original-process comparisons. C2_10
retains an unchanged prefix and a separately labelled negative-component guard.
The original shell generated the handoffs after supplied prior outcomes; the
new captures exercise their openings, not complete campaigns. They exposed
animated structures incorrectly exempted from the shared sight transform and
the message-status history starting at zero instead of -1. Both adapters now
follow the original instructions and observed memory.

`original_late_campaign` checks four cases, 5,502 snapshots and 43,247,838 values,
including unarmed HERCs' empty weapon collections. Thirteen more complete
images match; two tick-128 images retain the documented native queue-overflow
departure. The total is 34 process cases, 100,408 snapshots and 575,963,950 values,
plus 187 exact cockpit frames. All 155 tests pass after fixing the fixture
encoder's empty-collection representation; the other 154 passed the preceding
full run. The analysis tree retains before/after reports and raw original data.


## Lunar deployment and campaign return

C5_04 now runs from its original shell handoff to the disabled-player ending on
tick 3,349. The original shell reached that handoff after 43 supplied successful
outcomes; those preceding battles were not played. The simulator then runs with
ordinary recorded controls, fixed timestep/clock and no component-lookup guard.
Enemy groups activate on ticks 612 and 1,238, and the approached base activates
on tick 1,154. Three other waiting bases are not reached before the ending.

All 3,350 snapshots, 48,224,053 values and the 80-byte RESULTS.DAT match. Four
complete cockpit images before and after base activation and during combat also
match every pixel and palette entry. The result and final mission flags then
pass through the original campaign shell: complete saved state and shell RNG
agree with C++, including the player's 44th recorded mission. The debrief
fixture now records campaign mode explicitly instead of assuming training mode.

The combined process corpus covers 35 cases, 103,758 snapshots, 96,791,395 named
fields and 624,188,003 values. Rendering covers 191 exact complete frames and
58,675,200 pixels, plus the two documented message-queue departures. All 157
configured checks have passed: the prior 155, both new deployment checks and the
updated ten-outcome debrief check. No gameplay change was needed for C5_04.

Selected complete gameplay fixtures and all 191 exact cockpit frames also pass
AddressSanitizer and UndefinedBehaviorSanitizer with leak detection enabled.
The sanitizer pass covers seven gameplay fixtures and ten actual battle debriefs;
it does not cover every test or the original-demo fixture. Build flags, tested
revisions, commands and retained logs are in the analysis report
`analysis/verification/cpp-sanitizers.json`.


## Opening campaign patrol through victory

The initial career's three available squadmates join the player through the
original shell's squad assignment and mission export. No earlier battle results
are supplied. A separate route-following plan supplies ordinary controls; the
player does not fire or use invulnerability. Expected states come from the
original simulator, which reaches success on tick 10,417 with all four squad
members alive. The player reaches the final waypoint before the mission succeeds; the squad
is still engaged during the intervening ticks.

All 10,418 snapshots, 17,920,495 named fields and 149,729,811 integer values match
C++. The complete 308-byte RESULTS.DAT also matches, SHA-256
`5ef2c605997e7c50da2809ea65b5f561e1a5cde68e0ba9bbd1190580c1170555`.
The original uses no component-lookup guard or gameplay patch in this capture.
Frames 1,000, 3,100, 6,000 and 10,400 match every pixel and palette entry.

Returning these actual results and final flags to the original shell produces
an identical 4,698-byte C++ save and RNG state. The save hash is
`eddb9762ea4be74f413d1c071374c271481bd2a718e255c7423be27aecf54654`.
This is the eleventh actual-battle debrief fixture. The earlier 100-mission shell
journeys remain separate checks with supplied battle outcomes.

The combined corpus now covers 36 process cases, 114,176 snapshots,
114,711,890 named fields and 773,917,814 integer values. The 195 exact full-frame
comparisons cover 59,904,000 pixels, alongside two separately documented
message-queue departures. Both new patrol checks and the updated eleven-outcome
debrief check pass. Together with the preceding passes, all 159 configured
checks have passed. No gameplay changes were needed for the patrol.


## Positional audio camera scheduling

A 300-tick original v1.1 process drives, fires and changes cockpit views with
sound enabled. The debugger records every camera installation, positional sound
call and original transformed point. `original_sound_camera` reproduces all 68
sound events through the live mission window. It checks source positions and
listener-relative coordinates, preserving both original and world-camera data.

The original plays these sounds inside `Sim_MainTick`, using the preceding
render's transform. C++ previously advanced the listener after that tick. On the
first shot its coordinates were (-1, 500, 275), against the original
(-1, 493, 315). The listener now advances when the world view is drawn.

One original call uses the heads-down map's transform instead. The map does not
restore the prior raster camera. In simulation tick 191, sound 18 receives
(-158830, 1332031, 1155), outside the audible radius, instead of the world-view
(-522, 967, -2). Executing the original placement arithmetic yields volume zero
and no start for the former; the latter yields volume 89, pan 22456 and a start.
C++ keeps the world listener across map redraws. The fixture retains this as one
explicit repair alongside 67 exact original placements. No original records
are overwritten or omitted. Host sample mixing is not part of this check.

The capture, original instruction check and fixture exporter are in
`tools/trace_original_mission.py --sound-camera`, `tools/export_cpp_sound_camera.py`
and `analysis/audio/native-sound-camera.json` in the analysis tree.

The completed patrol, its four full frames and all eleven actual debriefs also
pass address, undefined-behavior and leak checks. This extends the retained
sanitizer coverage to eight gameplay fixtures and 195 exact frames; the report
records the build and binary hashes. That pass predates the listener correction.

The sound-camera, catalogue and mission-audio checks pass, as does the existing
158-frame cockpit regression after this scheduling change. There are now 160
configured checks; the other checks retain their preceding recorded passes.


## Two consecutive campaign battles

`campaign-2-carried` starts C1_02 by returning the actual C1_01 patrol result
and flags to the original shell, accepting its debrief and launching the next
mission with the same four-member squad. The saved handoff and preceding result
hashes are checked. No earlier success, ammunition use or damage is invented.
The retained squad records happen to start this mission with the same ammunition
and condition values as the first launch.

The unchanged original reaches the known negative building-component lookup
on tick 4,174. Its local component coordinates come from bytes before the array,
so its later aiming and battle outcome cannot be used as an oracle for the
port's documented bounds repair. The regression retains that unchanged prefix
through tick 4,173 and a separately labelled guarded original process. The guard
only substitutes the building origin for that invalid component lookup.

The guarded mission reaches failure alert 6 on tick 11,533. The two fixtures
compare 15,708 snapshots, 28,072,959 named fields and 227,100,324 integer values.
The complete guarded capture also writes the same 300 result bytes, SHA-256
`28c4367dbae1e2efd33a45f4136987499ec7ef7de5567c0cdd7bac5ac297ce28`.
Frames 1,000, 4,000, 8,000 and 11,000 match in full, including their palettes.
Returning that result and the final flags to the original shell produces the
same 4,716-byte save and RNG state as C++, with two recorded player missions.
The save SHA-256 is
`ed2690cd17b082a20e89ce13247aa13f1a25553da3ac340c1ad9e14be1196c2b`.

This exposed an integration error in contact damage. The walking controller
calculated collisions at the attempted step position, but damage still read
the actor's preceding position. Five shield observations therefore selected
the wrong front/rear side. The original walking routine writes the trial pose
before invoking contact response. C++ now publishes that pose at the same
boundary and refreshes the damage position before applying the blast. The
walking caller publishes the final pose again after any rejected-step rollback.
The correction removes all five differences without changing the observations.

At that checkpoint the gameplay corpus contained 38 cases, 129,884 snapshots, 142,784,849 named
fields and 1,001,018,138 integer values. This includes 33 fixed-input v1.1 cases,
one v1.0 prefix and four recorded-demo cases. Twelve actual battle debriefs
compare complete saves and RNG; these remain separate from the broader shell
journeys that supply synthetic battle outcomes.


## Sound-enabled campaign patrol

`original_sound_patrol` replays 10,416 ticks of the same four-member opening
patrol with sound enabled in the original process. It stops one tick before the
already verified victory dialog. All 5,612 positional calls match their order,
IDs, source positions, listener transforms and transformed points. Four complete
frames and palettes at ticks 1,000, 3,100, 6,000 and 10,400 match exactly, along
with the full presentation RNG at those boundaries. This adds four independent
sound-enabled frame observations, bringing the complete-frame total to 203
and 62,361,600 indexed pixels. The two message-queue departures remain separate.

Three adapter errors emerged from this longer capture and the existing silent
regressions:

- Explosion table sound indices start after the catalogue's ten music slots.
  The original constructor adds ten at v1.1 `0x4080c5`, then consumes its existing
  bounded-50 presentation RNG draw before calling positional playback. The port
  omitted that offset, requesting an explosion instead of the ricochet at the
  first observed mismatch.
- A missing original sound device bypasses sound-variation RNG. Category mute
  does not. Both retail entrypoints confirm this distinction. The port now
  skips catalogue playback when no device exists, retaining the explosion
  constructor's separate RNG draw. This also preserves the original `-s`
  death-camera frames.
- Footstep range checks use the camera position retained by the preceding view
  update, including the chassis eye offset. Recomputing the current animated
  joint position admitted a neighbouring HERC one tick early at the 15,000-unit
  threshold. The movement adapter now receives the same saved camera position
  used by other simulation consumers.

The fixture stores every observed call and both original/world transforms.
Its test supplies the final sample-output boundary without playing PCM, and
reports no voices still playing. It checks the game-facing requests and selected
render/RNG results; it does not compare HMI mixing, voice duration or resampling.
The separate 68-event view-changing fixture still checks the documented repair
for the heads-down map leaking its camera into sound placement.

A fresh complete CTest run after these corrections passes all 163 configured
checks. The analysis tree retains the full log, source-file hashes and fixture
hashes in `analysis/verification/cpp-campaign-sound-verification.json`.

The new campaign states, campaign frames, both sound-camera fixtures, the
16-frame death sequence and all twelve actual debriefs also pass AddressSanitizer
and UndefinedBehaviorSanitizer with leak detection. The two long frame checks
initially exceeded CTest's release-speed limits and were rerun directly to
completion with the same binaries. The retained sanitizer report includes both
the timeout logs and successful reruns. Across the recorded stages, sanitizer
coverage now spans nine gameplay fixtures and 203 complete frames; earlier
checks retain their original source revisions.


## Recovery from a campaign loss and the Razor loan

The complete-process campaign history now extends through C1_04. Each launch
comes from the original shell after it consumes the preceding captured battle's
actual `RESULTS.DAT` and mission flags. Save hashes, squad handoffs and final RNG
are checked at each transition. No successful battle result is supplied for
these four missions.

| Mission | Original outcome | Final tick | Starting state |
|---|---|---|---|
| C1_01 | Success | 10,417 | Initial career and three assigned squadmates |
| C1_02 | Failure | 11,533 | Actual patrol result and debrief |
| C1_03 | Success | 5,209 | Actual failed C1_02 result and surviving inventory |
| C1_04 | Success | 3,969 | Loaned Razor, armed from the earned inventory |

C1_02 retains its explicitly documented negative building-component guard.
Neither new battle applies that guard. `original_campaign_recovery` compares
9,180 snapshots, 8,095,739 named fields and 50,022,515 integer values across
C1_03 and C1_04. `original_campaign_recovery_frames` compares six complete
indexed images and RGB6 palettes. Both completed outcomes are also included in
`played_debriefs`.

The Razor arrives with empty hardpoints. The normal shell refuses to launch an
unarmed machine, so the fixture prepares it through `Herc_FitMount`, using the
two plasma cannons already in inventory and the two sockets allowed by
`ARM_RAZR.DAT`. Original armed/deployable checks then accept it. The separate
`played_campaign_loadouts` fixture compares the entire saved state before and
after each fit, including the stock counts dropping from two to one to zero.
An earlier diagnostic attempt bypassed that launch check and reached a null
weapon-art pointer before tick zero. It is retained as an excluded setup error
in the analysis tree and contributes no gameplay observations.

`mission_trace --recon-route` follows authored waypoints, enables radar and
cycles contacts without pursuing or firing at them. It only produces ordinary
control packets for a separate original run. Expected states, frames and result
files all come from that original process.

The combined corpus contains 40 cases: 35 fixed-input v1.1 cases, one v1.0
prefix and four recorded-demo cases. It contains 139,064 snapshots,
150,880,588 named fields and 1,051,040,653 integer values. There are 209 exact
complete cockpit frames, covering 64,204,800 pixels, and fourteen actual battle
debriefs. The two documented message-queue frame departures remain separate.
Further campaign histories, equipment choices and tactical interactions can
extend this coverage.

Linux CI builds the C++26 application and every test with GCC 16 on Ubuntu 24.04,
then runs the full CTest suite against the retained original fixtures. The first
clean build exposed a missing direct `<climits>` include in the audio adapter;
that is fixed. Build caches and test reports are retained, and no release is
published automatically.


## Rescue victory and difficult nighttime escort

The actual campaign now reaches C1_05 through five consecutive played battles.
Its rescue succeeds on tick 6,697 with the original pilot and armed Razor intact.
All 6,698 snapshots, 11,057,749 fields and 91,626,018 values agree, along with
the complete 80-byte result and the subsequent 4,766-byte shell save and RNG.
Frames 1,200, 4,000 and 6,600 match every index and palette entry. The original
needs no gameplay guard for this capture.

A separate practice escort uses the Ogre, difficulty 3, night conditions and
the original AI squadmate. It ends in player death on tick 3,421. Its 3,422
snapshots, 2,795,191 fields, 15,144,678 values, 156 result bytes and complete
debrief save match. The three frames at ticks 300, 1,600 and 3,300 also match
without masks or an original-code guard.

The crew fixture now retains a legal switch from the loaned Razor to the
existing Outlaw using the original crew-screen assignment routine. Both saves
around the change agree with C++. The earlier two earned plasma-cannon fits
remain in the same fixture. Only the crew-label refresh is a supplied boundary.

These additions bring the retained process corpus to 42 cases and 149,184
snapshots, with 215 exact complete frames and sixteen actual-battle debriefs.
This includes prefixes and repeated missions under different conditions.


## Interrupted turns, Arachnitron detonations and incomplete returns

The next three original-process runs bring the corpus to 45 cases: 40 controlled
v1.1 cases, one v1.0 prefix and four recorded-demo cases. Every captured field is
compared on all 165,525 snapshots: 192,104,802 named fields and 1,357,011,355 integer
values. Complete image checks now cover 223 frames and 68,505,600 pixels, plus
all their RGB6 palette entries. The two documented message-queue image departures
remain separate. Nineteen actual battle outputs have exact original-shell debrief
save and RNG comparisons.

| Capture | Outcome and tick | Snapshots | Integer values | Exact frames |
|---|---|---:|---:|---:|
| C1_08 data-link attempt | Player disabled, 3,969 | 3,970 | 16,906,461 | 3 |
| C1_06 carried Outlaw | Return with objective unfinished, 6,000 | 6,001 | 107,511,489 | 3 |
| C5_10 lunar finale | Player death, 6,369 | 6,370 | 74,782,056 | 2 |

C1_06 continues the five actual campaign battles above. The original crew screen
assigns the pilot to the owned Outlaw; the fitted Razor stays in the hangar. The
last recorded input is the ordinary Q mission-status command, followed by the
original dialog's exit choice. Player input still completes on that tick. The
sixth result, debrief save and shell RNG match. The crew fixture now covers two
assignments and the two earlier weapon fits, using whole saves before and after
each operation.

C1_08 and C5_10 use supplied earlier shell outcomes to reach those missions. The
C1_08 player is disabled before completing the data link, and the final-mission
run ends in death. Their victory paths remain useful further comparisons. None
of these three captures needs an original gameplay bounds guard. A requested
finale image at tick 7,000 was never reached; the capture ended at 6,369. The
exporter records that fact and retains only the two images actually captured.

The comparisons found three implementation errors:

- **Pivot-stop animation.** At C1_06 tick 4,083 an AI HERC briefly stops turning
  after having resumed a turn with an earlier stop still pending. Original
  `0x4172a0..0x4172d6` skips a duplicate animation target request but always resets
  the exit rate to +100 or -100. C++ incorrectly skipped both. It also needed to
  preserve the original zeroing of the turn input at `0x416d2e`. A new fixture
  runs 13,400 interrupted-stop steps across all twenty walking chassis; it fails
  against the earlier implementation and matches after the correction.
- **Arachnitron self-destruction.** At finale tick 2,243, `Mech_RamMove` at
  `0x41e488` enters the detonation branch at `0x41e506`. The 3,000-radius,
  2,000-damage blast excludes the rammer. It then applies 32,000 damage to each
  remaining active component with the rammer itself as attacker. C++ had included
  it in the blast and then used an anonymous attacker, changing debris and RNG.
  The Arachnitron's transition into limbo also needs to publish its hidden
  Z=-100,000 position to movement before shared state is synchronized again.
- **Disabled weapon rows.** C1_08 tick 3,800 initially differed by 1,106 pixels.
  `ChainedWeaponSelectGadget` uses PWEAPONS frame 6, a grey OFFLINE caption centred
  across the extended label area, and hidden charge/ammunition meters. The
  native branch begins at `0x442772`; `WeaponSlider` also checks the disabled
  widget state at `0x442b7b`. The corrected three frames match without masks.

The finale also exposed a test-harness omission. After player death, the headless
adapter kept validating targets as though the cockpit were visible. The window
already switched to the locked outside view. The adapter now applies that same
post-tick gate before `prepare_draw`, preserving the original selected target.
All 6,370 states and the final result then agree. These addresses refer to the
reference v1.1 Win95 English DBSIM executable, SHA-256
`8561aa47e5bb1bf1f837044b08e5d807e8de492784331708a7ddeabf6d44c4ad`.

The added CTest fixtures are `original_campaign_datalink`,
`original_campaign_return`, `original_campaign_finale`, their three frame
companions, and `pivot_stops`. Together with the earlier rescue and nighttime
escort additions, the suite contains 177 checks. Expected fixture contents come
from the original instructions or original Wine process, independently of the
C++ control planner.


## Campaign and cockpit comparisons

The full Linux run checks 59 v1.1 cases, a v1.0 prefix and four comparisons
of the three demos. Together they contain 251,232 tick snapshots, 290,490,330
field observations and 1,998,171,880 values. This includes the two demo timer
departures described above. We also check 505 cockpit pictures and nine
sound-enabled pictures, totalling 157,900,800 indexed pixels and the palette
of each frame. All 514 also match the 56 random words and both tap positions
used by the display and sound. We exclude five whole images, two affected by the message
queue repair and three by the listening post. No pixels are masked.

The first ten missions use the pilot's actual results throughout. The Windows
game and C++ run in separate processes against the same input packets. The
shell tests feed the results and flags back into the career. At 16 of the
launches the C++ test starts from its own preceding debrief, repeats any
crew assignment and hangar work, then compares the script, squad, all 1,000
flags, save and random state. Reprocessing one patrol under both repair
settings gives 34 debriefs from 33 distinct battle outputs.

| CTest | Recorded outcome | Snapshots | Exact images |
|---|---|---:|---:|
| `original_campaign_lander` | C1_07 success with two squad members | 5,583 | 6 |
| `original_campaign_link` | C1_08 data link completed | 3,723 | 5 with sound |
| `original_escort_success` | Training 6 at night, Apocalypse, skill 2, protection on, finite ammunition | 13,022 | 4 |
| `original_finale_win` | C5_10 victory with an additional hangar fitting after 49 supplied wins | 4,164 | 0 |
| `original_mixed_clock` | 256 updates at 12 different intervals | 257 | 0 |
| `original_campaign_upload` | C1_09 death on the direct route and successful upload via a detour | 5,586 | 11 |
| `original_alpha_prefix` | C1_10 with the damage from C1_02, before the invalid lookup | 1,350 | 0 |
| `original_alpha_defence` | Base lost on tick 2,605 with the component guard | 2,606 | 6 |
| `original_alpha_refit` | Same history with a hangar refit, disabled on tick 3,845 with the guard | 3,846 | 65 |
| `original_alpha_victory_prefix` | Separate intact base after nine supplied wins, before the invalid lookup | 2,125 | 0 |
| `original_chapter_transfer` | Guarded C1_10 victory and unguarded C2_01 patrol and early return | 5,523 | 17 from the unguarded games |
| `original_escort_options` | Same night escort at skill 3 or with protection off | 26,044 | 10 |
| `original_omicron` | C3_03 download after 22 supplied wins | 5,335 | 11 |
| `original_omicron_return` | C3_04 withdrawal, both C3_05 returns and damage panel checks | 6,543 | 49 |

Image counts refer to companion frame tests. Some use additional display
inputs, including 26 C3_05 damage views. Two further tests check 40 pictures
of squad and map commands and 52 during scanner and page changes.

### Damage that lasts eight missions

The C1_02 loss sets flags 111 and 114 through 120. In C1_10 they leave eight
of the ten buildings in group 16 destroyed. The ratio is 819 on a scale of
1,024. The game writes off a friendly group at 650. Win95 1.1 `0x412c8c` and
`0x413280` therefore give the same decision with both extremes of component
damage. Contact delays the failure until the area clears. Refitting the
player's HERC cannot restore the base.

The separate intact-base history reaches victory at tick 3,721. We compare
the unmodified process through tick 2,124. At 2,125, on the destruction of
building 26, the original call from `0x41ead9` requests component -1.
The out-of-bounds local Z of 2,570 changes actor 9's pitch. Substituting the
building origin at this one call gives a complete simulation match. Both
Windows runs have identical 104-byte results, 2,000-byte flag files and nine
sampled frames. The unmodified result feeds the C2_01 launch and its return
on tick 1,800.

### Repairs in Omicron

After C3_03 the pilot has 646,436 salvage. The C3_04 patrol returns in
contact on tick 4,040. Preference byte 44 selects automatic repairs (0)
or manual work (1). The original leaves 590,748 or 596,436 respectively.
Both versions lose the same mount. Thirteen condition values differ in
`PLAYER.MEC` and the other three launch files are identical. Eight forward
views look the same, yet F1 differs by 546 pixels and the damage display by
3,141. Both C3_05 flights return early on tick 1,250. With automatic repair
on that return, both balances reach 540,748.

### What the controls exposed

- T switches the widget immediately. Enabling tracking takes effect after
  the current pilot input. Disabling it takes effect at once. C1_09 exposed
  this when a target was already selected on tick 1,841.
- While the MFD shows another page, Win95 1.1 `0x43f2d8` draws contacts
  again on the windscreen. The circle has a radius of 46 pixels. The origin
  is the GAU coordinate pair at byte 1196. The two rays follow turret twist.
- F3 centres the cross on the hull but rotates the map around the projected
  pilot camera. In the Apocalypse this shifts the pivot by one pixel and
  the top left corner by two. F2 highlights shortcut letters on the same
  baseline as the label. F5 keeps white lettering when Select is pressed.
- When a squadmate is hit, the victim's own reply can pre-empt the generic
  warning. On the refitted Alpha run, an impact takes its random draw before
  a radio portrait. The scanner surround retains the offset from its repaint
  at transmission end until it is invalidated again.
- At the tactical map boundary, a blocked pan leaves the saved image valid.
  Selecting a pilot queues the acknowledgement for the next update. Issuing
  an order can cancel the pending reply or clear the caption of one in progress.
- The order reply in `squad-map-sequence` samples the updated clock on tick
  427 (1.1 `0x420acd`, `0x435d03`, `0x434ed2`). Waiting for the clock to
  exceed 1,141 starts the static on tick 451 and the portrait on tick 459.
  Using the earlier combat timestamp started the portrait one frame early.
- At death, the HUD schedules a final dropout on the way to the external
  camera. The call at `0x43d785` reaches the random draw at `0x438d84`.
  The HUD deadline is 9,971 on tick 3,864 in training 7 and 6,500 on tick
  2,484 of the direct route in C1_09. The pictures already matched without
  this draw. The next random state gave it away.
- Changing only the night escort skill first affects an enemy's turret
  on tick 2,767. Switching off protection instead first changes player
  components on tick 2,893. Both recordings end in play on tick 13,021.

### What the new traces caught

- In the Win95 v1.1 executable, `0x4678c0` consumes the full interval once
  at least 40 ms have elapsed. Scaling by 256/125 and clamping to 64 through
  450 gives the simulation delta. `0x467828` reads elapsed milliseconds
  shifted right four bits. The ES2RUN03 comparison format records individual
  intervals, including 219, 220, 250 and 500 ms. ES2RUN02 keeps its 40 ms default.
- The cockpit paints the last published shield levels and radar button
  before publishing the newly computed state. Shield recharge can take
  several seconds to expose the one-frame discrepancy.
- A horizontal return repaints the clock at `0x43d68b` before the next tick.
  The normal paint at `0x43d939` follows it. The extra pass can move the next
  deadline by a tick. Returning from the map uses only the normal call.
  `original_squad_slides` checks 15 complete images through both side views
  and the map. The edge strips follow the translated rectangles at `0x433968`.
- A wall hit and a collapse both play sample 41. The wall paths at `0x41a4ab`
  and `0x4195ab` play it locally. The collapse at `0x416e4a` gives it a world
  position. `original_link_sound` checks 1,496 positional calls including
  listener transforms and five frames with presentation RNG.

### Undefined input in the world and effect pool

At C1_08 tick 1,210, five distant BSP planes on the listening post select
transform 2 from an array with only entries 0 and 1. The C++ renderer uses
object space. Replaying that draw on its own reproduces all 29 differing
pixels in the final frame. The original adjacent memory was outside the
captured array. The same root and detail level affect object 62 in C1_09.
Three pixels survive compositing on the direct route at tick 920 and nine
on the upload route at tick 781. All three frames stay outside the exact count.

At C5_10 tick 2,482 the original rejects a lunar fire before assigning its
derived fields. The slot still has the tag, owner, timer and loop count
from tick 2,135. The comparison retains the pending release, zero position,
frame, radius and removal, omitting those four uninitialised values for
that one slot. The C++ pool clears them. All subsequent states and final
result bytes agree.
