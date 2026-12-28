# Glitches to recreate

Players love some of the original games' engine quirks, and the games feel
wrong without them. Rukus's goal is to reproduce the physics ones as they
were, not fix them. Each entry below is meant to become a test: a set-up
(map, spot, what the player or object does) and a pass condition, run
against the game on Rukus.

Each entry has a status:

- **listed**: known, no test yet;
- **test, not reproduced**: a test sets it up and measures what Rukus does
  today, and Rukus does not do it yet;
- **test, passes**: Rukus does it, and a test holds it there.

Numbers marked *to measure* still have to be taken from the original game
(watched and measured on the Xbox game or the Master Chief Collection, never
from proprietary engine code). What the games' own code and files say about
each is in the behavior page of the title ([Halo 2](BEHAVIOR-H2.md)).

Where a glitch is not physics (input timing, weapon state), it belongs to
the title's own game code with its retail timing, not to Rukus. Those are
listed too, so the list is complete, and marked **game code**.

## How an entry becomes a test

1. Find the spot and the inputs in the original game; record them (map,
   position, facing, speed, inputs per tick).
2. Measure the result there (launch speed or height, where the player or
   object ends up, how often it works).
3. Write the test at the smallest size that shows it: in Rukus alone where
   the shapes and numbers are enough (`tests/h2_glitches.c`), in the game on
   Rukus where the level is needed.
4. Compare with the measured result, within a tolerance noted in the entry.

## Halo 2

Tests in Rukus alone are in `tests/h2_glitches.c` (run by `ctest`, name
`h2_glitches`); it prints one line per measurement. Lengths below are in
the game's world units.

### H2-1 Super bounce

- **Kind:** Rukus. **Status:** test, not reproduced.
- **What players see:** after a set-up (crouch-walk under a low edge and let
  go of crouch there), landing from a height on a seam between two of the
  level's polygons throws the player far up. Xbox game only: the later PC
  version and the Master Chief Collection do not do it.
- **Known spots to start with** (from players' guides; positions *to
  measure*): Lockout, beside the door of the battle rifle tower, and by the
  hatch near the sniper tower; Ascension, the large tower; then Beaver
  Creek, Zanzibar, Relic.
- **Test now:** the standing player's pill (radius 0.175, 0.725 tall,
  125 kg, no friction) on a seam between two slabs, flat and ridged:
  started 0 to 0.2 inside the level, and landing at 2, 4 and 8 a second.
  Measured: how far it rises above where it stands.
- **Rukus today:** it never rises above where it stands. An overlap is
  corrected by moving the body, which adds no speed, so nothing is thrown;
  started 0.2 inside a flat seam it stays stuck there (each slab's nearest
  way out is through the seam).
- **Holds either way (checked):** standing on a seam throws nobody; a plain
  landing does not bounce; the same run twice gives the same numbers.
- **Pass when:** with the set-up, the player leaves the spot at the speed
  measured on the Xbox game (*to measure*; far above a jump's 1.086 apex),
  from each known spot, and not from ordinary ground.
- **Needed first:** how fast the original pushes an overlapping body out,
  by depth (BEHAVIOR-H2, section 4); the level as separate polygons with
  real seams; the player as a body in the world.

### H2-2 Crouch and seam launches (smaller bounces)

- **Kind:** Rukus. **Status:** test, not reproduced (the same test as H2-1,
  its small depths).
- **What players see:** small, inconsistent hops when crouching or landing
  on some edges.
- **Pass when:** the same seams hop (*to measure*); flat ground does not.

### H2-3 Grenade jump

- **Kind:** Rukus and game code. **Status:** listed.
- **What players see:** a grenade under the player throws them up and away.
- **Test:** a frag and a plasma grenade at 0, 0.25 and 0.5 from a standing
  and a jumping player; the game's rule is a change of velocity of the
  blast's push, halved for a living player, lifted by 0.15.
- **Pass when:** the apex is within *to measure* of the original.

### H2-4 Vehicle launches from explosions

- **Kind:** Rukus. **Status:** listed.
- **Test:** Warthog (3794 kg) and Ghost (907 kg), a frag and a rocket at
  set points around the hull; read the hull's speed and spin on the next
  tick, and where it lands.
- **Pass when:** it turns over and travels as far as in the original (*to
  measure*).
- **In the game today** (a frag at the rear left wheel on Zanzibar's flat,
  the game's probe, both engines; Halo 2 mode's `halo2.physics_engine`):
  the Warthog rises 0.92 on classic and 0.83 on Rukus, reaches up.z about
  -0.55 on both and lands on its wheels; Rukus spins it faster about z
  (130 against 80 degrees a second). The Ghost rises 0.55 and 0.50. The
  Scorpion barely moves on either.

### H2-5 Props pushed, tipped and rolled

- **Kind:** Rukus. **Status:** test, passes (in Rukus alone; the distances
  against the original are *to measure*).
- **Test now:** a 55 gallon drum (16-sided, radius 0.139, 0.45 tall,
  186.1 kg, friction 0.9) struck at its top edge by a frag's push (4.5 a
  second); a packing crate (0.45 a side, 592.3 kg) struck through its
  middle (3.375 a second).
- **Rukus today:** the drum tips, rolls 12.7 on its side and sleeps after
  246 ticks; the crate slides 1.42 upright and sleeps after 39.
- **Pass when (checked):** the drum ends on its side, on the ground,
  asleep; the crate stays upright, slides between 0.3 and 3 and sleeps;
  both sleep untouched.
- **In the game:** the same on Lockout's and Zanzibar's props, by the
  game's own props test.

### H2-6 Midship platform jiggle

- **Kind:** Rukus and game code (the holding volume's law is the game's).
  **Status:** test in the game, passes.
- **Test now:** a frag under the platform at a set tick.
- **Today:** it dips 0.03, swings 0.04 above its place, comes back level
  to its placed height and sleeps after about 130 ticks.
- **Pass when:** the time of a swing and the ticks to rest are within *to
  measure* of the original.

### H2-7 Ghost and Banshee boosting off geometry

- **Kind:** Rukus. **Status:** listed. Spots *to measure*.
- **In the game today:** the Ghost (and the Spectre and the Wraith) ride
  Rukus hulls under the game's switch; the Banshee does not yet (on Rukus
  an empty one falls, and one on the ground does not lift off in level
  flight).

### H2-8 Sword flying

- **Kind:** game code. **Status:** listed. The lunge's own timing and
  target rules, from the game; happens with the original inputs.

### H2-9 BXR, BXB, double shot, double melee

- **Kind:** game code. **Status:** listed. Inputs per tick, from the
  original; the same results with the same inputs.

### H2-10 Quick camo

- **Kind:** game code. **Status:** listed.

### H2-11 Super jumps (campaign)

- **Kind:** to sort. **Status:** listed. Each known spot *to measure*;
  first decide whether physics or game code causes it.

## Later titles

Halo 3 and the later Havok-era games get their own sections when their
physics is on Rukus (each title with its own tuning).

Halo 3's candidates, with where each sits in the game's own code, are
listed in [halo3-game-physics.md](halo3-game-physics.md), section 14. They
become entries here as their tests are written.

## Not here

Halo 1's physics is the game's own retail code and already behaves as it
did; it does not run on Rukus (only its ragdolls, which are a picture only
and never touch gameplay).
