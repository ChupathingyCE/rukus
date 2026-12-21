# Glitches to recreate

Players love some of the original games' engine quirks, and the games feel
wrong without them. Rukus's goal is to reproduce the physics ones as they
were, not fix them. Each entry below is meant to become a test: a set-up
(map, spot, what the player or object does) and a pass condition, run
against the game on Rukus.

Status of everything here: **listed only**. Nothing is implemented or
tested yet. Spots and timings marked *to measure* still have to be taken
from the original game (watched and measured on the retail or MCC build,
never from proprietary engine code).

Where a glitch is not physics (input timing, weapon state), it belongs to
the title's own game code with its retail timing, not to Rukus. Those are
listed too, so the list is complete, and marked **game code**.

## How an entry becomes a test

1. Find the spot and the inputs in the original game; record them (map,
   position, facing, speed, inputs per tick).
2. Measure the result there (launch speed or height, where the player or
   object ends up, how often it works).
3. Write the test: replay the same set-up on Rukus (tick by tick, the
   game's 30 Hz) and compare with the measured result, within a tolerance
   noted in the entry.
4. Mark the entry *tested* and link the test.

## Halo 2

| # | Glitch | Kind | What players see | Test set-up | Pass when |
|---|--------|------|------------------|-------------|-----------|
| H2-1 | Super bounce | Rukus | Walking or jumping onto certain seams and edges of the level throws the player far up into the air. Works at known spots on many maps (Lockout, Ascension, Zanzibar, campaign levels). | Each known spot: *to measure*. The player's collision shape against the level's seam, as the original game builds both. | The player is launched from the same spots, about as high (*to measure*), and not from ordinary ground. |
| H2-2 | Crouch and seam launches (smaller bounces) | Rukus | Small, inconsistent launches when crouching or landing on some edges. | *to measure* | Same spots launch; flat ground does not. |
| H2-3 | Grenade jump | Rukus | A grenade under or beside the player pushes them up and away, used to reach high spots. | Frag and plasma at set distances under a standing and a jumping player. | Height and distance within *to measure* of the original. |
| H2-4 | Vehicle launches from explosions | Rukus | Grenades and rockets flip and throw vehicles (Warthog, Ghost, Banshee) and their drivers. | Each vehicle, a frag and a rocket at set points around it. | The vehicle turns over and travels about as far as in the original. |
| H2-5 | Props pushed and stood on | Rukus | Barrels, crates and batteries tip, roll and slide when shot, meleed or run into; a player can stand on and ride them. | Lockout barrels, Midship and campaign crates: a shot, a melee, a walk into each. | They move the same way (direction, about the same distance) and come to rest. |
| H2-6 | Midship platform jiggle | Rukus | The hanging platform sways when hit or jumped on. | Grenade and jump on the platform. | It sways and settles within *to measure* of the original. |
| H2-7 | Ghost and Banshee boosting off geometry | Rukus | Boosting into rocks and ramps launches the vehicle. | *to measure* | Same launches at the same spots. |
| H2-8 | Sword flying | game code | A sword lunge at the right moment carries the player across the map or up into the air. | The lunge's own timing and target rules, from the game. | Happens with the original inputs. |
| H2-9 | BXR, BXB, double shot, double melee | game code | Button combinations cancel a melee or a reload into a quicker kill. | Inputs per tick, from the original. | Same results with the same inputs. |
| H2-10 | Quick camo | game code | A combination that keeps the player invisible while firing. | Inputs per tick, from the original. | Same result with the same inputs. |
| H2-11 | Super jumps (campaign) | to sort | Known jumps far past normal height at certain spots. | Each known spot: *to measure*; first decide whether physics or game code causes it. | Same spots, same height. |

## Later titles

Halo 3 and the later Havok-era games get their own sections when their
physics is on Rukus (each title with its own tuning).

## Not here

Halo 1's physics is the game's own retail code and already behaves as it
did; it does not run on Rukus (only its ragdolls, which are a picture only
and never touch gameplay).
