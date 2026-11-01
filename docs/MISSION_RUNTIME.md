# Mission runtime integration

The original executable fixtures establish the behaviour of individual routines.
The mission integration tests exercise their connections using the shipped data.
A passing integration test is not a claim of complete original-world agreement.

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

## Still to connect

- Fixed-capacity effect-pool allocation and cross-class recycled memory, plus
  effect construction and RNG consumption. The current event sink records requests; it does not construct the
  explosion, fire and debris effects. Complete combat RNG comparisons must wait
  for those constructors.
- Group orders, deployment, actor AI, reactions, objectives and mission results.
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
