# Mission runtime integration

The original executable fixtures establish the behaviour of individual routines.
The mission integration tests exercise their connections using the shipped data.
Complete-world comparisons still require the remaining systems listed below.

## Connected

- `mission_motion` drives walking and contacts using the scene's terrain,
  structure volumes and rendered joint poses.
- `mission_pilot` applies the player's controls, torso animation and firing to
  that same instance, after movement as in the original tick order.
- `mission_combat` owns each actor's health, shields and mounted weapons. It
  preserves actor identity while collision and detection sweeps follow original
  structure/HERC/flyer allocation order.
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

## Still to connect

- Fixed-capacity effect-pool allocation and cross-class recycled memory, plus
  effect construction and RNG consumption. The current event sink records requests; it does not construct the
  explosion, fire and debris effects. Complete combat RNG comparisons must wait
  for those constructors.
- The live mission driver, flying actor AI, result accounting and modal alerts.
  The walking AI adapter runs in integration tests; the SDL application still
  needs these connections.
- Flying actor motion, target-point selection, player weapon-chain management,
  equipment pods and cockpit controls.
- Original cockpit/HUD drawing, sounds, recorded demo playback and an SDL mission
  loop. Launching a mission still opens the inspection view.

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
repeating its coordinates. Flying HERCs, turbo-pod use, player firing-line
avoidance and squad-console commands remain to be connected.
