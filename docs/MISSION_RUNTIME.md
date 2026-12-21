# Mission runtime

Earthsiege 2 divides a sortie between two programs. `VSHELL` compiles the
mission, assigns the squad and manages the campaign. `DBSIM` runs the
battle and returns the result. The C++ game keeps both in one process.
In the [Alpha campaign](#damage-that-lasts-eight-missions), eight buildings
lost in the second mission are still in ruins when the squad returns in
the tenth. The mission flags carry that damage from battle to battle.

- [Launch files and training options](#mission-launch)
- [Clocks and update order](#one-simulation-tick)
- [Movement, weapons and damage](#movement-and-combat)
- [Objectives, reinforcements and data links](#mission-rules)
- [Cockpit, controls and cameras](#cockpit-and-controls)
- [Terrain, shadows and lighting](#drawing-the-world)
- [Speech, sound and music](#battle-audio-and-cd-soundtrack)
- [Results and campaign state](#mission-results-and-campaign-return)
- [Recorded demos](#recorded-demos)
- [Comparisons with the Windows game](#complete-original-process-comparisons)

For key bindings and launch options see the [README](../README.md).
The reference executable is the English Windows 95 v1.1 release. Code
addresses refer to that build unless a different version is given.

The software renderer draws a 640 × 480 image. Window scaling happens
after the cockpit and the world have been combined.

## Mission launch

The [mission compiler](../src/resources/mission_compiler.cpp) resolves the
campaign flags and random choices before the pilot enters the cockpit.
The outcome of an earlier battle can change which groups deploy and
which buildings survive. To reproduce a battle, keep the compiled
mission, the pilot's loadout and the flags together.

| File | What the simulator reads |
| --- | --- |
| `SCRIPT.DAT` | The world, actors, groups, routes, actions, timers and objectives chosen for this sortie |
| `PLAYER.MEC` | The pilots and their HERCs, including weapons and component condition |
| `MISSION.VAR` | 1,000 signed 16-bit counters shared with the shell |
| `MISSION.STR` | Briefing and objective text. F11 reads block 13. |

`VSHELL` can write a shorter `MISSION.STR` over a longer file without
truncating it. One flight lesson uses just 163 bytes of an 866-byte file.
The [reader](../src/resources/mission.cpp) follows the declared length and
rejects a file that ends before that point.

A direct launch with `--script FILE --squad FILE` starts with zeroed flags
and looks for `mission.str` beside the script. Omit the squad or add
`--preview` to inspect the scene without running the battle. To reproduce
a recorded starting state, use [the tape](#recorded-demos).

### Training settings

The [mission constructor](../src/simulation/mission_runtime.cpp) reads
difficulty from `SCRIPT.DAT` header word 7 and limits it to 0 through 3.
Word 5 enables unlimited ammunition and word 6 protects the player. Each
switch requires the value 1. Protection prevents component damage while
shields still take hits and enemies still target the player. Unlimited
ammunition also refunds the reactor energy spent charging weapons.
AI pilots pay the usual costs.

### Actors and terrain

The [scene loader](../src/simulation/mission_scene.cpp) flattens building
pads before taking the final ground heights for all HERCs, including
waiting reinforcements and the Razor. Collision and detection visit the
script's HERCs first, then the player squad, flyers and structures. Drawing
has its own [ordering rules](../src/render/scene_order.cpp).

The player squad occupies group zero. The simulator appends the actual
machines to the HERC roster and maps group zero's scripted member numbers
to those entries. Ten missions use these references in their objectives.
A HERC can belong to several groups. Its own group number records the last
assignment, while the other groups retain their references to it.

## One simulation tick

[`run_mission_tick`](../src/simulation/mission_tick.cpp) sets the order.
[`mission_runtime`](../src/simulation/mission_runtime.cpp) supplies the
actors and the operations for each pass. A tick is one visit to this loop.

1. Read the controls. During playback the recorded input also supplies the
   time step.
2. Visit explosions, smoke balls, smoke, fires, debris, drop pods and
   projectiles in that order. Within each pool, visit the oldest entry
   first. Mark expired entries for removal.
3. Update deployed structures. Visit groups in file order. A waiting group
   checks for deployment. An active group follows its orders and updates
   its HERCs and aircraft.
4. Process the pilot's command, movement and firing. A command such as
   `Q` can end the mission. The pilot finishes this update before the
   dispatcher returns the decision.
5. Advance action timers, evaluate triggers and update the view. Run
   detection, then service the systems on each living, deployed HERC.
6. Check objectives or advance the death camera. Mission status 3 applies
   outnumbered damage before opening the dialog. If that kills the pilot,
   the game shows alert 18 but uses the exit buttons for status 3.
7. [Prepare the frame](../src/simulation/mission_runtime.cpp). Exchange
   weapon and gauge values, publish the cockpit's target to the HERC,
   update tracking and release expired effects, projectiles and pods.

A group that deploys in step 3 waits until the next tick for its first
orders. Its structures have missed their turn, but its HERCs can recharge
in step 5. Likewise, a projectile that expires in step 2 occupies its slot
while the player fires in step 4. Headless runs perform the same cleanup
even when they skip drawing.

### Clocks

The [live clock](../src/simulation/mission_clock.h) waits for at least
40 ms, then takes one step using the entire elapsed interval. A 120 ms
stall gives the pilot and AI one turn of 245 units. Three short turns would
give them three chances to fire, collide or change course.

| Mode | Simulation step | Cockpit clock |
| --- | --- | --- |
| Interactive | Elapsed milliseconds × 256 / 125, truncated and limited to 64 through 450 | Elapsed milliseconds divided by 16, rounded down |
| Fixed capture with `--frames` | 81 units | `1 + floor(simulation units / 32)` |
| Demo, including `--frames` | Delta in the input record | Same calculation as fixed capture |

One second is 2,048 simulation units. The elapsed time and scaled result
both pass through signed 16-bit registers in the Windows game. See
`0x4678c0` for the wait, `0x467894` for conversion and `0x467828` for the
cockpit clock. A **coarse tick** below refers to one unit of that cockpit
clock. The simulation and presentation also have separate random number
generators. Radio portraits, sounds and instrument faults share the
presentation generator.

### Freeze and single step

With `--developer`, Alt+S freezes the world and Alt+keypad + advances it.
A single step sets freeze again between group updates and pilot input.
Unless another command releases it, action timers, detection and HERC
systems stay frozen. Pilot input, view selection and status checks still
run. The death countdown waits for the simulation to resume.

## Movement and combat

### Walking and collisions

[Walking](../src/simulation/mission_motion.cpp), hit detection and drawing
share the same articulated model. A torso command sets an animation
position. Movement evaluates the joints on the following pass, including
when retrying a blocked step. Acceleration changes once per update, while
animation advances with elapsed time.

A collision uses the attempted position to decide which shield takes the
hit. A blocked HERC then returns to its previous position.

During a turn, a repeated request to
stop can leave the animation target unchanged and still reset the exit rate
to +100 or -100. This occurs at C1_06 tick 4,083 (`0x4172a0` to `0x4172d6`).

Movement and sight also treat ruins differently. A destroyed single-part
structure without a hulk stops blocking movement immediately. The AI can
still see it in a ray test until the collapse moves it out of the way.
Animated structures switch from a collision sphere to a volume when the
first component's destruction counter falls below 2. Replacing a model
with a wreck updates the collision geometry before the next step.

### Pilots and formations

[HERC pilots](../src/simulation/mission_herc_ai.cpp) follow a patrol loop
when its last waypoint refers back to the first. Two distinct points at
the same coordinates do not close the loop. Formation positions use the
horizontal part of the leader's full rotation, including pitch and bank,
and keep the vertical offset. Firing publishes a 4,096-unit line for
squadmates to avoid on their next update.

A direct hit invalidates the AI's cached combat rating even if shields
absorb all the damage. Running out of ammunition alone leaves it valid.
The systems pass refreshes the rating. Byte `+0x94` holds its validity
flag. The behaviour descriptor controls commitment to combat, while
`+0x9e` records engagement for the mission script.

The [Razor and Landskimmer](../src/simulation/mission_aircraft.cpp) share
a flight controller. The Razor integrates velocity and checks individual
airframe contacts. The Landskimmer adds its displacement each tick and
steers away from terrain without taking contact damage. A gunner leading
a Landskimmer uses its nominal speed. Debris from the same aircraft
inherits its actual displacement. The active `SKIMMER.DAT` fields are
nominal speed, bank limit and target name. `SKIMMER.FM` supplies the
flight model.

### Armed structures and convoys

[Towers](../src/simulation/mission_structures.cpp) move the barrel before
calculating either muzzle position. A nonzero flash timer in `BASES.DAT`
can play the firing animation before the first shot. The landed transport
tracks three targets and nine firing clocks. It briefly sets a shared
target when launching a rocket.

A convoy chooses the first surviving mobile member among the first four
slots. The replacement leader follows the route, but the followers rotate
their `BFORMS` offsets using the **original** first member's attitude.
Vehicles take four ground samples using the previous attitude. A blocked
step restores position and angles before the vehicle reverses. Both C1_06
convoys can change leaders. In C2_01 the Mobile Missile units belong to
groups led by missile towers. The game treats those units as buildings,
so they stay parked and never fire.

### Power, weapons and targets

The [systems pass](../src/simulation/systems.cpp) adds reactor output,
reserves 500 energy units, charges the weapons and spends the remaining
budget on shields. The reactor pool holds up to 10,000 units. Delayed
shots fire during charging, before line of sight and locks update. Combat
completion is checked after shooting. Shield allocation buttons take
effect after recharge, with the front button first if both are pending.

A turbo pod starts at 2,000 charge and needs more than 600 to engage.
It consumes 35 per systems tick and can request up to 20 from the reactor
during that same tick. Damage reduces the resulting gait bonus.

The cockpit and HERC keep separate target selections. A cockpit command
changes the displayed selection first. The HERC receives it after weapon
selection and the gauges update. Destruction can clear the HERC's target
while the cockpit retains it. The nearest-target command keeps the old
selection when no candidate qualifies.

`T` changes the automatic turret tracking indicator immediately. Enabling
tracking affects steering after the current pilot input. Disabling it
takes effect at once. Manual torso movement overrides tracking for one
tick. Centring clears it. The lost-target timer runs during the cockpit
update.

### Damage and projectiles

[Combat](../src/simulation/mission_combat.cpp) checks shields before
armour. Waiting groups are outside projectile and blast tests. A terrain
or building hit at distance zero still counts. Component aim points round
first in bone space and again in world space. Destruction uses the
combined transform to place the debris.

Bullets, rockets and beam segments share a [pool](../src/simulation/mission_ordnance.cpp).
The missile-warning flag survives reuse by a bullet or beam. A targetless
rocket can also retain a component number from a previous occupant. The
game reads that number only when it has a target.

When an Arachnitron detonates, the initial blast has radius 3,000 and
damage 2,000. It excludes the Arachnitron itself. The machine then deals
32,000 damage to each of its own remaining active components, with itself
as the attacker. That attribution determines the debris sequence. Its
position moves to Z = -100,000 when it leaves play. See C5_10 tick 2,243
and `Mech_RamMove` at `0x41e488` and `0x41e506`.

A lethal hit on an aircraft runs its report and defeat action, installs
the dead behaviour and stops the flyby sound within the damage call.
Another direct hit on the wreck selects explosion type 10 directly,
bypassing the projectile's effect table.

## Mission rules

[Orders and objectives](../src/simulation/mission_rules.cpp) refer to
groups, actors and places. A group can finish a route while its mission
objective stays open. On the opening campaign patrol the squad reaches
the final waypoint while still in combat. Success waits until the threat
clears.

An actor has separate actions for engagement and defeat. Shooting marks
the shooter as engaged and can trigger the target's engagement action.
Electronic countermeasures (ECM) can hold that action on the selected
target until detection clears it. Missile spoofing gets a separate roll.
Destruction, immobilisation or loss of all weapons can trigger defeat.
Only destruction and immobilisation count for the out-of-action report.

An action marks itself as spent before applying its ten counter and message
slots. Areas have strict edges. Rectangles ignore height and circles use
approximate horizontal distance. A timer starts when its primary action
fires, or immediately if there is no prerequisite. An unknown objective
condition reuses the preceding answer. C++ starts with false for an invalid
first condition. The Windows routine inherits a register value there.

### Reinforcements in Scramble

In TRAIN8 the HERC in group 2 can bring in groups 3 and 4 by entering
a circle or by being destroyed. Destroying either HERC in group 3 brings
in group 5. Losing either member of group 5 calls a
[drop pod](../src/simulation/mission_drop_pods.cpp)
for each of groups 6 and 7.

A launch uses one of ten slots and consumes the request even if allocation
fails. The group waits until its pod lands and opens. A HERC under the pod
can absorb the entire blast with its shields and still prevent delivery.
Even after the last Cybrid HERC falls, two aircraft can keep the base under
threat.

### Waypoints and data transfer

Only the leader advances the group's route. A waypoint requires less than
10,000 units of horizontal separation. A data link requires the live,
deployed subject within 10,000 units in **three dimensions** and inside
the aiming cone. The unsigned test is
`(bearing - heading + twist + 8192) < 16384` with 16-bit wraparound.
It includes one 45-degree edge and excludes the other. The pilot can keep
moving. Losing aim or range resets an unfinished transfer to stage zero.

The four delays are `5000, 5000, -25536, 0`. Reading 40,000 as a signed
16-bit word gives the negative third delay. The last two stages therefore
finish on consecutive ticks. At a step of 81 an uninterrupted transfer
takes 126 updates, about five seconds. The cockpit holds
`TRANSFERRING DATA` for at least ten seconds. Once the objective registers
completion, leaving the area cannot undo it.

Eight missions use the link. The C2_04 subject is a moving vehicle.
In C1_08 completion sets flag 321, which carries into C1_09 and C1_10.
The four allied HERCs in C1_10 remain available after either C1_09 outcome.

## Cockpit and controls

[The mission window](../src/platform/mission_window.cpp) reads input,
runs the simulation and composes the cockpit. The forward canopy comes
from `HB0`, its glass mask from `HD0` and its layout from `VUE`.
`COCKPIT.DPL` supplies the selected 24-colour scheme. Coordinates and
pixel sizes in this section refer to the original 640 × 480 cockpit.

### Instruments and sensor damage

A walking HERC powers up with empty weapon rows, dark shield rings and a
growing scanner dish. Rows arm at 20-tick intervals. Shields gain one unit
per coarse tick, energy and turbo bars rise and the compass winds from
north. At headings past half a turn the compass can finish immediately.
The power-up report checks the first ten internal systems against a 90%
condition threshold. The Razor starts with its instruments ready.

The [panel timers](../src/render/panel_lifecycle.cpp) handle sensor damage
independently for the weapon rows, head-up display (HUD), multifunction
display (MFD) and heads-down display. A dark heads-down panel still accepts
page changes. Other controls remember a single pending press, which a
second press replaces. The HUD and heads-down timers run offscreen. The
weapon rows and MFD depend on visibility. The MFD uses the same wipe in
both directions.

A weapon's row comes from its fire chain, independently of its hardpoint.
Number keys select one weapon. W returns to chain cycling across three
groups and linked pairs. An offline row uses frame 6 from `PWEAPONS` and a
centred grey label with no charge or ammunition meter. The ammunition
counter at mount `+0x7d` measures 256ths of a round. The gauge routine
(v1.0 `0x40f330`) applies a decay rate of 250 and clamps the counter to
the actual ammunition.

The throttle slider, gauges and radar button paint their last published
values. On the first acceleration frame the slider is still centred.
The energy gauge can even change a weapon's target charge by one unit
during conversion to the gauge scale. Shield colours derive from the
current charge and base capacity. Each normal and impact palette holds
its own copy.

### Targets and tracking

The [target box](../src/render/hud_target.cpp) scales from 25 to 75 pixels
using horizontal distance from the player's origin. Its offscreen arrow
uses approximate three-dimensional distance from the camera. The canopy
clips the box. The arrow and reticle use the full cockpit canvas.

Tab cycles surviving components through the
[Targeting Pod](../src/simulation/targeting_pod.cpp).
Inside 30,000 world units (180 metres), a pip marks the selected component
and F5 outlines it. At the limit the whole-target box returns. Automatic
tracking always aims at the ordinary aim node. A destroyed component
advances the selection. Cycling considers the other slots before returning
to the starting point, so a target with one remaining part can lose lock.
A structure starts with the lock off. Tab can enable it using the
structure's own part list. Flyers without a HERC chassis have no such list.

Pod damage above 104 starts the lock countdown, which advances only inside
the targeting range. The last tick still reports the component. Damage of
155 disables component targeting. If the last part disappears, the Windows
getter can receive index -1 for a frame. C++ uses the target origin during
that frame and keeps the original timing of lock loss.

Alt+D drops a separate navigation marker. Move more than 10,000 units away
to arm it and return strictly inside that distance to hear `WAYPOINT REACHED`.
The waypoint diamonds follow the next scripted route point.

### Displays

| Key | Page | Behaviour |
| --- | --- | --- |
| F1 | Pilot and squad | SELECT steps through the original roster, including casualties. |
| F2 | Flash Comm | X or XMIT sends the highlighted order. A double click also sends it. |
| F3 | Navigation | The map turns with the hull. The cross marks the hull and the map pivots around the pilot's camera. |
| F4 | Scanner | Range and contacts use the ground plane. Other pages leave a small scanner on the windscreen. |
| F5 | Target | SELECT cycles live targets. The diagram shows friendly integrity or Cybrid range. |
| F6 | Missile | The camera follows the player's most recent rocket. |
| F7 | Tactical map | Select a pilot and order, then choose a target or position if required. |
| F8 | Damage | Inspect structural, internal and weapon damage on the selected machine. |

F1 and F5 share a [status painter](../src/render/mfd_status.cpp).
It reads all 21 HERC diagrams and uses separate silhouettes for buildings,
vehicles and flyers. A destroyed or immobile subject can stay on screen
for 300 coarse ticks. During the name scramble the damage tint remains
visible but the component outline disappears.

F8 displays up to 13 rows. The two cockpit halves share an average tint
and keep individual percentages. Weapon tinting reads the displayed image,
while structural tinting can restore pixels from clean chassis art. The
squad panel's condition figure averages 19 structural readings.

Radar visibility and scanner activation are separate
flags. The [scanner](../src/render/cockpit_instruments.cpp) keeps the last
distance when a contact stops plotting. Its HUD repeater has a 46-pixel
radius. The two rays follow turret twist. The origin comes from the pair
of coordinates at byte 1,196 of the GAU record.

The [navigation map](../src/render/navigation_map.cpp) uses the full list
of compiled coordinates plus a 60,000-unit margin. Each terrain cell
contributes two contour triangles in palette entries 16 to 31. F3 uses a
200,000-unit scale. The pilot camera and hull can project a pixel apart
in the Apocalypse. At the north edge of C2_08 and C3_09 the original
samples beyond its allocation. The C++ map uses transparent zero there.

F7 starts by fitting the mission box, then zooms in one step. The
[tactical map](../src/render/heads_down_display.cpp) caches its image
between marker updates. The timed refresh waits until more than 30 coarse
ticks have passed. Selecting a pilot, hitting the pan limit or pressing
keypad 5 to reset pan leaves the image in place until the next refresh.
The unit outline draws after all markers. XMIT without a pilot flashes
`SELECT PILOT` for six refresh periods.

### Missile camera and EO guidance

Selecting an electro-optical (EO) launcher saves the current page and opens
F6. A manual page choice lasts until the launcher's holding state clears.
The saved page then returns. The holding flag also suppresses radio
portraits while another page is visible.

The [missile camera](../src/render/missile_camera.cpp) sits 500 units to
the rocket's right and copies all three angles. Its 195 × 121 inset has a
128-pixel focal length, a near plane at 128, a black cross and a 30-pixel
ring. It draws flat terrain without a horizon. A narrow projected polygon
can reverse winding through rounding. The terrain routine tests signed
area before clipping and reverses polygons whose signed area is zero or
negative (v1.0 `0x4841af`).

Holding the trigger routes the steering axes and fire input to the EO
missile before the pilot update. Release switches the missile permanently
to unguided flight and leaves the launcher selected through that tick.
After a guided impact the pilot must release the trigger before firing
again. Only the tracked rocket can start the 30-coarse-tick flash.

### Squad orders and radio

The [squad receiver](../src/simulation/squad_commands.cpp) ranks eligible
pilots. ATTACK MY TARGET and HELP ME stop at the first acceptance. Even a
refusal of a repeated GUARD, PATROL or GOTO order updates the destination.
For JOIN ON ME, C++ gives eligible recipients the same initial score and
lets distance determine their order. The Windows code reads an uninitialised
score from the stack.

A selection can queue an acknowledgement for the next update. Sending
an order can cancel that reply or clear a caption already on screen.
A squadmate's own distress call can interrupt the generic warning.
The [radio](../src/render/squad_communications.cpp) starts with static,
plays the pilot's voice and closes with static. The subtitle starts with
the portrait. The MFD paints before the heads-down display, so the two
can show adjacent portrait frames. Each speaker has a separate animation
timer in C++ so overlapping replies can both finish.

The radio reads the clock after the simulation update. In
`squad-map-sequence` the order at tick 427 sees coarse time 1,081. Static
starts when the clock passes 1,141 at tick 451. The portrait appears at
tick 459. The relevant v1.1 calls are `0x420acd`, `0x435d03` and `0x434ed2`.

Computer messages have their own [queue](../src/simulation/message_port.cpp).
Changing radar, tracking or jamming mode withdraws the opposing
announcements. In DEMO3, key 7 at record 179 engages the jammer. Around
00:19 the red `JAMMING ENGAGED` text scrolls over a black panel alongside
the spoken warning. `SYSTEM.STR` entries 42 and 43 cover the two states.
The cockpit suppresses the ticker during a view change.

### Side views and cockpit motion

F9 and F10 look left and right. The left view mirrors `HB2`. At startup
the game draws `HB1` before `HB0`. Transparent pixels in their six-row
overlap reveal the panel beneath, including sixteen pixels on the Razor.
The sky uses both the view's origin and its projection centre. Rectangular
masks clip polygons before edge generation, while span masks clip the rows
after rasterisation.

The original view change moves 20 pixels horizontally or 10 vertically
per presentation. Radio captions stay in place. Returning from a side
view repaints the clock once before its normal update. Returning from the
map skips that extra pass. The clock advances a single second each time
its deadline expires, wrapping at 99:59.

[Footsteps and impacts](../src/render/cockpit_motion.cpp) move different
parts of the image. A step shifts the world behind the canopy along a
ten-value curve. An impact alternates palettes and scrolls the cockpit,
including the mouse hit boxes. The world projects with the offset saved
at the start of the frame. The canopy uses the updated offset. Repeated
hits can disarm the scroll while the palette timer keeps running.

The Razor's altitude scale uses the highest terrain plus 5,000 units.
Its throttle lever faces the opposite way because the track lies to the
right of centre. The heads-down display leaves small corners of the
outside world visible.

### External camera

V opens the [outside view](../src/render/mission_camera.cpp). Each HERC
keeps its orbit, distance and rates. N changes squadmates. Enter and Tab
switch between controlling the camera and the player's HERC. The change
takes effect after the current pilot input. A squadmate's camera always
owns the controls. The chase view keeps 50 positions and waits for that
history to fill.

Death locks the outside camera on the wreck. The pilot update continues
with zero axes and retained throttle while the camera consumes the input.
The HUD can schedule a final sensor dropout on the way out. In Training 7
at tick 3,864, `0x43d785` calls the random generator at `0x438d84` and
sets deadline 9,971. This affects the next presentation state even though
the HUD has disappeared by the time the picture is shown.

With `--developer` or `-SPRUNKNOWN`, Ctrl+F cycles outside, free and
attached views. An attached camera uses a HERC's eye node, a building's
aim height or a flyer's origin. Ctrl+N and Ctrl+P follow the live object
list, skipping positions below -99,000. Ctrl+T changes input ownership.
The player orbit reapplies the Enter/Tab preference on the next view
update. V clears the object selection for cockpit return. Escape retains
the follow flag.

Developer movement follows the selected HERC's local axes, including
pitch and roll. Ctrl+Alt+N damages the first deployed, living side-1
object within 100,000 units in list order. The component selector allows
29, one past the last HERC component. C++ ignores damage to that invalid
selection. The v1.0 damage routine reads it at `0x417e1d`.

### Dialogs and controls

F11 displays up to seven objective lines. Q shows status and the first
unfinished mandatory objective. P pauses and Ctrl+Q asks to leave.
Dialogs freeze mission time, focus the first button and restore the
pointer on exit. Tab, Shift+Tab and Insert all advance focus. Return
activates the focused button and Escape activates button zero.
A left press cancels when released outside the button. A right release
activates the button under the pointer.

F12 or Alt+P opens preferences over an orbiting preview. CONTROLS
freezes that picture. Closing preferences restores the selected camera,
even when watching a squadmate. Preferences merge nine bytes into the
54-byte settings file. With a joystick attached, CONTROLS writes its
own thirteen-byte range. Walking buttons have individual action lists.
When a recommended action is absent, the first available entry wins.
For walking button 6 that gives LINK WEAPON.

[Joystick input](../src/simulation/joystick_input.cpp) can combine a
second device's throttle, rudder and buttons with the first, up to eight
buttons in total. On Linux, named evdev axes distinguish a twist grip
from a throttle. The Razor uses the walking binding for FIRE. Only the
first pressed action button runs each tick. Holding FIRE while opening a
dialog leaves the button latched until release. Unplugging the device
returns control to the keyboard. A `keyjoy.cfg` in the save directory
overrides `DATA/KEYJOY.CFG` for Tilt, Backturn, Missile and Rudder reversal.

## Drawing the world

The [scene renderer](../src/render/scene_renderer.cpp) files objects in
terrain cells. It draws a cell's ground, then its flat shapes, then the
sorted actors. A vehicle occupies a structure slot in the simulation but
draws with tag 10. Its distance comes from its position. A building uses
its raised aim point. That height difference can move a model into the
next fog band.

HERC shadows and permanent pod marks share pool 0, tag 9. Four terrain
probes set the pitch, roll and height each time a shape draws.
The shape keeps its cell's fog band while its texture bypasses lighting
and fog. Removing a leg shadow also disables that foot's
footfall checks. All worlds use `FLAT2.DTS`. Its ring goes unused by the
shipped explosions. A full 150-entry ground pool produces a diagnostic in
C++ instead of a null dereference.

[Texture packing](../src/render/scene_textures.cpp) starts with
`BASETEX`, `VEHTEX`, `BULLETS`, `BEAMTEX` and `WPNTEX`, then the seven HERC
banks, the terrain bank and `FLAT2`. A later bank can occupy a gap on an
earlier 256 × 256 page. This matters on a clipped building polygon that
samples such a gap through an edge row left by another polygon. The
texture workspace survives between polygons.

The [model bounds test](../src/render/model_bounds.cpp)
checks a projected square, the near plane and a three-pixel margin
before visiting a model's billboards. Several explosion roots have zero
radius. Their centres can fail the test even when part of a sprite would
be visible. Flat faces read the original DPL ramps. Gouraud faces read
the distance-adjusted ramps. Fullbright laser ribbons copy the texture
directly and have a minimum width of four pixels.

Up to three **explosion lights** affect an object. The renderer
uses the centre of its draw entry to select point or directional lighting.
A zero-intensity ramp entry skips selection, so a slot can retain the
preceding object's light. Terrain uses precomputed lighting. Ground marks
and objects outside the grid bypass light selection.

### Destruction effects

[The effect pools](../src/simulation/mission_effects.cpp) hold 40 explosions,
150 pieces of debris and 10 fires. `EXPLOS.DAT` ends each record with a
flag selecting render class 2 or 8. The light removal pass precedes the
explosion removal pass, leaving the last flash visible for one more draw.

Debris construction draws a timer before bearing, pitch and spin. Even
a full pool consumes the random draw that selects a debris group. A burst
can append pieces during traversal. The iterator reads the next link
after the callback so those pieces can move in the same tick.

A shot can throw a weapon clear of its mount. A weapon lost to the
direct-hit roll falls as a single piece. A weapon destroyed through its
condition update produces debris group 2 and explosion 20. Both use the
hardpoint's throw pitch and weapon model 2 from the template.

Fire follows the centre of an animated collision cluster. A full pool
replaces the fire with the fewest loops left, breaking ties by age. This
choice precedes the Moon's filter. C++ cancels a pending deletion for
the replaced fire and counts only live fires for the shared sound loop.
The Windows queue can delete the replacement. Its sound counter can also
keep the loop playing after the last fire goes out.

## Battle audio and CD soundtrack

[Mission audio](../src/media/mission_audio.cpp) places a sound relative
to the camera from the **preceding world draw**. When the pilot turns,
the next simulation tick fires shots before the renderer installs the
new camera. Footsteps use that saved eye position for the 15,000-unit
range check. A wall hit and a falling HERC both play sample 41.
The wall hit plays locally. The falling HERC has a position in the world.

In the Windows game the tactical map can leave its own camera installed.
At tick 191 in `original_sound_camera` the map places a nearby shot at
`(-158830, 1332031, 1155)`, outside audible range. The world camera gives
`(-522, 967, -2)`, volume 89 and pan 22,456. C++ keeps the world listener
across map redraws. This accounts for one of the 68 calls in that test.
The other 67 match the Windows coordinates.

### Effects and voices

The [sound catalogue](../src/simulation/sound_catalog.cpp) uses approximate
distance, angle-table panning and integer truncation. A sound exactly at
the listener pans hard left. The attenuation calculation divides by the
authored maximum distance. Setting a category's volume to zero still
allows a positional play request. Muting the category suppresses it.

Explosion sounds start after ten music slots. When sound is enabled,
the constructor consumes a random value below 50 before playing the
effect (`0x4080c5`). A missing device skips catalogue variation draws.
A muted category still takes them. This can affect the timing of a later
instrument fault because the two share a random generator.

Repeated effects overlap. Pitch, pan, volume and stop commands act on the
latest copy. Warnings 23 to 25 play five times. Walking HERCs start with
`START3`. The Razor's `HERCENG1` loop starts at pitch 42,000/65,536 and
follows the aircraft. The fire loop follows the active fires. Dialogs
leave sound playing. Losing focus stops the current effects and speech.
Only continuous effects restart on return.

Speech uses five slots keyed by filename. A cache miss evicts the least
recently used slot, with ties going to the lowest index. Eviction stops
only the newest copy. The archive contains 213 English voices. The 65
loose instructor recordings in `SIMVOICE` accompany TRAIN1 through TRAIN4.
HQ messages use `COMMAND0`. Setting PILOT MESSAGES to TEXT ONLY silences
the cockpit computer as well.

### Soundtrack selection

The shell counts simulator launches from zero. Each launch advances the
counter, including demos and training. Training suppresses music. Other
missions use `(launch number % 5) + 2`, cycling through tracks 2 to 6.
Track 7 is present on the disc and never selected by this rule.

The [music player](../src/media/music.cpp) loops the selected track.
For each `CD/trackNN` the game tries FLAC, WAV, Ogg and MP3 in that order.
FFmpeg decodes ahead on a worker thread. Mute and focus changes preserve
the sample position. All six bundled FLACs decode to the disc's INDEX 01
audio, 167,507,088 bytes in total.

### Mixer and sample lengths

The Windows WAV loader subtracts the 44-byte header from the length of
an already header-free payload. This shortens all 638 recordings by about
1 to 4 ms. C++ plays each complete payload. The host mixer uses miniaudio,
44,100 Hz signed 16-bit stereo, linear balance, Q16 pitch stepping and
128 voices. The Windows comparisons cover the game's requests, listener
coordinates and decoded CD samples. The final HMI SOS mix depends on its
own channel allocation and resampling.

## Mission results and campaign return

[`mission_runtime::results`](../src/simulation/mission_runtime.cpp)
reevaluates the objectives. Status 9 counts as success. The
[results writer](../src/simulation/mission_results.cpp) records salvage,
recovered weapons and 33 condition words per squad member. Those words
cover 13 armour regions, ten internal systems and ten mounts. The three
kill counts cover HERCs, bases and flyers. The vehicle tally stays in
the simulator.

A disabled or destroyed enemy can yield salvage. The original HERC pool
inserts at the head and walks wrecks backwards, so recovery follows
creation order. Mounts keep their order within each wreck. A mount with
a damage reading below 128 can yield its weapon. The simulator scales
the total wreck value by 2,500/1,024 and adds 25,000 per point in
counter 20.

The [shell](../src/shell/frontend.cpp) writes `RESULTS.DAT` and
`MISSION.VAR`, restores the pre-sortie save and applies the battle's
results and flags. The report describes the mission just flown. Changing
tabs reveals the next briefing. On death or campaign defeat, accepting
a replay restores the pre-sortie hangar and compiled mission. The
simulator counters persist. Mission load clears slot 10 and slots 20
through 42. Declining a replay saves the career with the game marked as
over. A campaign win queues Victory and Credits.

## Recorded demos

The three TAP files contain starting data and pilot input. To watch the
lunar reconnaissance flight from the project root, run

```sh
./build/earthsiege2 --demo 3 --paced
```

Without `--paced` the same inputs run as fast as the machine allows.
VIEW DEMO chooses a tape from `TAPES/DEMOLIST.STR` using the current Unix
time modulo the list length. A key ends playback, even in a dialog.

[`prepare_demo`](../src/simulation/demo_playback.cpp) takes the compiled
script, squad and flags from the recording. `RESTORE.DAT` names the wrong
mission in all three tapes. Loading `SCRIPT.DAT` directly preserves the
recorded choices. The bundled files stay in memory. Live preference bytes
0 to 3 and 8 to 10 override the tape. `KEYJOY.CFG` and connected hardware
also affect input, so a comparison needs the same settings on both sides.

The simulator and dialogs read from the same cursor. A dialog can consume
several records while the world stands still. Opening an alert with the
mouse active consumes an extra record when it takes focus. Changing the
focused button does not. This is why the tape's record number and the
simulation tick differ.

### The camera over Williams

With the joystick bindings intact, DEMO2 completes the base defence at
tick 1,437. The tape selects **Continue** while the camera follows
Williams. Taking focus consumes record 1,438 and the dialog reads another
53 records. The game keeps running for 97 more updates.

It's easy to miss the dialog entirely. The Windows panel checks its
buttons on every poll but waits for the next 16 ms clock tick before
drawing. Pressing a button restarts that wait. In the Win95 v1.1 capture
the first press arrived before the deadline, then the tape held the
trigger for eleven polls. The dialog closed without a single redraw.

That leaves the pilot's trigger latched. The external camera and guided
missiles take the first two axes directly, bypassing the latch
(`DBSIM.EXE` at `0x45b5b8`). Record 1,492 starts the pitch change.
The view pulls back from 6,500 to 19,300 units and swings around Williams.
The [demo test](../tests/demo_trace.cpp) checks the recorded inputs and
the camera position on the last turn against the Windows run.

### Why the 60 fps comparisons look slow

At 60 fps a single long simulation step can occupy 13 video frames. A
450-unit step lasts about 220 ms. The tape has no intermediate poses.
Paced playback waits for the cumulative recorded deadline and resets
that deadline after a stall longer than 200 ms, keeping all the inputs.

These measurements use the unmodified English v1.1 game under Wine,
where the simulator detected no joystick.
The times exclude loading and dialogs.

| Tape | Mission | Updates | Seconds | Updates/s | Steps at the 450-unit limit |
| --- | --- | ---: | ---: | ---: | ---: |
| DEMO1 | C2_05, Apocalypse escort | 921 | 117.65 | 7.83 | 76 |
| DEMO2 | C3_10, Ogre base defence | 948 | 147.72 | 6.42 | 220 |
| DEMO3 | C5_02, Razor reconnaissance | 3,350 | 384.22 | 8.72 | 51 |

The two DEMO2 runs diverge at tick 670, about 98.5 seconds into the fight.
An AI gunner aims at a destroyed building. Its component selector returns
`-1`. The Windows game reads a position from just before the component
array. In this recording the pilot survives until tick 948. C++ aims at the
building origin. With that single change to the Windows executable,
both games reach player death at tick 857, or
127.96 seconds. A time offset cannot align the rest of the fight.

## Complete original demo comparisons

The [demo test](../tests/demo_trace.cpp) compares all three playbacks with
captures of `DBSIM` reading the tapes itself. The tests use the same live
preferences, `KEYJOY.CFG` and no joystick. Tab and Enter acknowledge end
dialogs so an early death does not leave the game waiting for a recorded
click on a different screen.

| Playback | Last tick | Records read | Simulation units | Ending |
| --- | ---: | ---: | ---: | --- |
| DEMO1 | 921 | 952 | 240,941 | Pilot killed, status 2 |
| DEMO2 with the component check | 857 | 889 | 262,068 | Pilot killed, status 2 |
| DEMO3 | 3,350 | 3,660 | 786,879 | Pilot exits with Q, status 4 |

The fourth case stops the unmodified DEMO2 at tick 669. The component
check intervenes on ticks 670, 701, 717, 762 and 857 in the full run.
Together the four cases cover 5,801 snapshots and 93,992,696 values.
The only two differing values are the rocket timers below. A separate
check counts red glyph pixels inside the DEMO3 message panel between
ticks 185 and 205, excluding the border.

### Pointer-derived rocket animation timer

At DEMO3 tick 2,959 two rockets reuse slots that held homing bullets.
The rocket animation timer at `+0x5d` overlaps the upper half of the
bullet's target pointer at `+0x5b`. Both bullets pointed to `0x00f6a539`.
The Windows rocket constructor leaves the word untouched, giving each
rocket a delay of `0x00f6`, or 246. The delay depends on where Windows
placed the target in memory.

C++ starts that timer at zero after a bullet or beam and retains the
timer when a rocket follows a rocket. The test requires 246 in both
original records and zero in both C++ records. On the next update the
original timers expire and the states agree again.

## Complete original-process comparisons

The reference captures come from `DBSIM.EXE` under Wine. The English
Windows 95 v1.1 executable used for the campaign runs has SHA-256
`8561aa47e5bb1bf1f837044b08e5d807e8de492784331708a7ddeabf6d44c4ad`.

For a controlled battle, the Windows process receives device packets and
elapsed times. It runs the terrain, actors, collision, AI, weapons and
renderer itself. [The C++ test](../tests/original_mission_test.cpp) reads
the same inputs and compares the [state after each tick](../tests/support/mission_snapshot.h)
and the result bytes at mission end. These packets have already passed
through the device and trigger filters. `replay_inputs` and `joystick_input`
test those filters separately. In the demo cases the Windows game reads
the TAP itself.

Most captures use 81 simulation units per tick. `original_mixed_clock`
runs 256 updates at twelve different intervals from 40 to 500 ms.
The original timer performs the conversion. The first snapshot precedes
the first input, giving 257 snapshots in that case.

### Reading the results

| Comparison | Coverage |
| --- | --- |
| Simulation | 59 controlled v1.1 cases, one v1.0 prefix and four demo cases. The 64 cases include repeats and partial runs. |
| State | 251,232 snapshots containing 290,490,330 field observations and 1,998,171,880 values |
| Display | 505 regular and nine sound-enabled frames match all 157,900,800 indexed pixels, every RGB6 palette entry and the presentation generator's 56 words and two tap positions. |
| Campaign | 33 battle outputs, 34 debriefs and 16 launches from a preceding C++ debrief. One patrol uses both repair settings. |

[`cockpit_trace`](../tests/cockpit_trace.cpp) checks the last picture
presented in a sampled tick. A cockpit turn can present several intermediate
images. Reading memory at the start of the next tick can pick up a change
that never reached the display. The comparison uses the last actual
presentation. It covers the end of the turn, leaving intermediate slide
images outside the pixel comparison.

Five other frames differ. The count excludes each of these frames in full.
Every pixel in the matching frames is checked.

| Mission and tick | Visible difference | Cause |
| --- | --- | --- |
| C4_10 and C5_10, tick 128 in both | A radar message and a boundary warning differ | The Windows message queue reuses a waiting record when full. C++ gives each message its own record. |
| C1_08, tick 1,210 | 29 pixels on a distant listening post | Five BSP planes request transform 2. Only 0 and 1 exist. C++ draws the planes in object space. |
| C1_09, direct route tick 920 and upload route tick 781 | 3 and 9 pixels respectively | The same planes on object 62 remain partly visible after the other objects draw. |

An isolated draw of the C1_08 listening post reproduces all 29 pixels.
The Windows capture does not include the memory beyond the transform
array. See [Deliberate fixes](../README.md#deliberate-fixes) for the
other model and message cases.

### Which executable and which inputs?

The v1.0 drive-and-fire case stops at tick 328. On tick 329 a ray from
a building to a HERC reports a terrain hit without an intersection point.
Version 1.1 reports a miss. The radar and line-of-sight caches change and
the sensor code draws a different number of random values on tick 330.

A **guarded** run changes one lookup in the Windows process. When a
building loses its last component, the selector can return -1. The
guard uses the building origin in place of the three words before the
component array. The unmodified recordings cover the lead-up to the read.
The guarded recordings compare the subsequent battle, including turret
angles and final results when available. This affects TRAIN5, TRAIN8,
C1_02, C1_10, C2_10 and DEMO2.

Two other details affect the state comparisons. The
[rocket timer](#pointer-derived-rocket-animation-timer)
test checks both Windows values and their C++ replacements. At C5_10
tick 2,482 a lunar fire is rejected before the original constructor writes
its tag, owner, timer or loop count. The slot holds bytes from tick 2,135.
The comparison omits those four uninitialised fields for that slot and
checks the position, frame, radius and pending removal. C++ clears the
fields. Subsequent states and the 80-byte result agree.

## Campaign and cockpit comparisons

### Damage that lasts eight missions

Losing C1_02 sets flags 111 and 114 through 120. At the start of C1_10
they leave eight of the ten buildings in group 16 destroyed. The game
computes `floor(8 × 1024 / 10) = 819`. A friendly group reaches the loss
threshold at 650. Enemy contact delays the failure until the area clears.
Refitting the player's HERC can change how long the pilot survives, but
the damage to Alpha base predates the launch.

The following history passes each battle's result and flags through the
shell. Rows with two outcomes use the same starting save for both attempts.

| Mission | Outcome | Last tick | CTest |
| --- | --- | ---: | --- |
| C1_01 | Four pilots complete the patrol. The player never fires. | 10,417 | `original_patrol` |
| C1_02 | The base falls. The first invalid component lookup occurs on tick 4,174. | 11,533 | `original_campaign_continuation` |
| C1_03 | The surviving squad wins the next mission. | 5,209 | `original_campaign_recovery` |
| C1_04 | The crew fits both plasma cannons from stock to the loaned Razor and completes reconnaissance. | 3,969 | `original_campaign_recovery` |
| C1_05 | The armed Razor completes the rescue. | 6,697 | `original_campaign_rescue` |
| C1_06 | The pilot switches to the Outlaw and returns with the objective unfinished. | 6,000 | `original_campaign_return` |
| C1_07 | Two squad members complete the landing craft objective. | 5,582 | `original_campaign_lander` |
| C1_08 | A solo pilot completes the listening post link. | 3,722 | `original_campaign_link` |
| C1_09 | The direct approach kills the pilot. A detour allows the virus upload. | 2,730 / 2,854 | `original_campaign_upload` |
| C1_10 | The base falls. On a second attempt with a refit, the pilot is disabled. | 2,605 / 3,845 | `original_alpha_defence`, `original_alpha_refit` |

An independent run starts C1_10 with an intact base after nine supplied
wins. When building 26 falls at tick 2,125, the call from `0x41ead9`
requests component -1. The invalid local height of 2,570 changes actor
9's pitch. The guarded and unmodified Windows runs agree on the 104-byte
result, the 2,000 bytes of flags and nine sampled pictures. A victory
at tick 3,721 opens Delta. `original_chapter_transfer` follows the
unmodified result into C2_01 and an early return on tick 1,800.

### Repairs in Omicron

The pilot enters C3_03 after 22 supplied wins. Completing the download
leaves 646,436 salvage. The C3_04 patrol returns under fire on tick
4,040. Preference byte 44 determines what the shell does with the damage.

| Setting | Balance after C3_04 | Balance after C3_05 with automatic repairs |
| --- | ---: | ---: |
| 0, automatic | 590,748 | 540,748 |
| 1, manual | 596,436 | 540,748 |

Both crews lose the same mount. Thirteen condition values differ in
`PLAYER.MEC`. The other three launch files agree. Eight forward views
look identical, but F1 differs by 546 pixels and the damage page by 3,141.
The two pilots return early on tick 1,250. `original_omicron_return`
checks each branch against its own Windows run.

### Training and lunar missions

| Scenario | What the Windows recordings establish |
| --- | --- |
| TRAIN1 to TRAIN4 | Success on ticks 4,341, 7,689, 7,317 and 3,969. A separate Razor flight reaches the boundary warning and continues to tick 4,000. |
| TRAIN5 assault | Death at tick 6,055 or victory with training protection at tick 7,317. The results occupy 184 and 212 bytes. |
| TRAIN6 escort | Failure at tick 5,209. A night flight with an Ogre at skill 3 ends in death at tick 3,421. |
| TRAIN7 reconnaissance | Death at tick 4,110. Sixteen frames cover damage, shake and the outside camera. |
| TRAIN8 defence | The unmodified comparison reaches tick 1,936. The guarded run reaches death at tick 7,917. |
| C5_04 | After 43 supplied wins, enemy groups activate on ticks 612 and 1,238 and a base on tick 1,154. The player is disabled at tick 3,349. |
| C5_10 | After 49 supplied wins the pilot dies at tick 6,369. A separate loadout with an extra fitting wins at tick 4,163. The shell accepts the result and ends the career. |

A controlled TRAIN6 comparison holds the Apocalypse, night conditions,
finite ammunition and all 13,021 input packets constant. Skill 2 with
protection wins. At skill 3 the first change is an enemy turret turn
on tick 2,767. Keeping skill 2 and turning protection off first changes
the player's components on tick 2,893. Both variants are still in combat
when the inputs end.

### Sound and display timing

`original_sound_patrol` follows 10,416 ticks of C1_01 with 5,612 positional
calls. It checks the pictures at ticks 1,000, 3,100, 6,000 and 10,400.
`original_link_sound` checks 1,496 calls and five pictures during C1_08.
Both compare source coordinates, listener transforms, transformed points
and call order with the sound-enabled Windows process.

The display tests include 40 tactical and squad command pictures, 52
scanner and page changes and 15 pictures of cockpit turns. The comparison
checks the presentation random state even on visually identical frames.
The simulation generator is checked separately at every recorded tick.

## Running the comparisons

Use a build configured with `BUILD_TESTING=ON`. From the project root,
these commands run the three demos, the cockpit comparison and the
campaign debrief checks, then the full suite.

```sh
ctest --test-dir build -j --output-on-failure -R '^(original_demos|original_cockpit|played_debriefs)$'
ctest --test-dir build -j --output-on-failure
```

The [fixtures](../tests/fixtures) come with the repository. A test of
one Windows routine can supply terrain heights, device input or the
answers to other routines. A complete process capture runs those systems
together. For example, the trajectory test checks the flight of a drop pod.
The mission test checks whether an occupied landing site prevents a
reinforcement from entering the battle.

| Question | CTest names |
| --- | --- |
| Which passes run while frozen or during deployment? | `mission_tick_order`, `original_mixed_clock` |
| Did contact or a damaged joint change the gait? | `walking_contacts`, `pivot_stops`, `mission_motion` |
| Why did a HERC acquire a target or decline to fire? | `detection`, `tactical_decisions`, `herc_policy`, `power_and_locks` |
| Did the building change from solid to passable? | `structure_collision_state`, `mission_structures` |
| Did a missile consume the pilot's input? | `mission_missile`, `missile_camera`, `missile_scenes` |
| Did a full fire pool evict the correct entry? | `fire_pool`, `mission_effects`, `original_effect_pools` |
| Did a wave deploy or a transfer finish? | `mission_rules`, `drop_pods`, `player_objectives`, `mission_data_link` |
| Is the displayed value a tick behind the simulation? | `energy_gauge`, `cockpit_composition`, `original_cockpit` |
| Did the next launch use the right crew and inventory? | `played_campaign_loadouts`, `played_debriefs`, `campaign_journeys` |

For capture and export instructions see `docs/ORIGINAL_PROCESS_TRACES.md`,
`docs/PLAYTESTING.md` and `docs/REPLAYS.md` in `earthsiege2-reverse`.
`analysis/verification/cpp-playtesting.json` lists the cases, counts,
guarded runs and excluded frames. The two 50-mission histories in
`campaign_journeys` supply battle results to exercise the shell. The
[played debriefs](../tests/played_debrief_test.cpp) use results from
recorded Windows battles.

Herculan's `docs/retail/simulation/ground-shapes.md` and
`docs/retail/rendering/dts-node-posing.md` identify the ground-shape and
visibility routines. [NOTICE.md](../NOTICE.md) records the source revision
and other research credits.
