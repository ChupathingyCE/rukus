# Rukus

Rukus is Chupathingy's physics module: rigid bodies, constraints, vehicle
hulls and ragdolls for every game the engine plays. It's an open
re-creation of the physics behavior those games shipped with, so things
tip, roll, sway and fall the way players remember (glitches included: see
`Docs/glitches.md`).

Status: early. The engine is Jolt Physics with a C interface on top; the
games' own behavior is being built on it.

## Lineage

**Jolt Physics** by Jorrit Rouwe and contributors -> **Rukus**, by
Milenko x Horrible Dev.

- This repository is Jolt Physics' own history up to its release
  **v5.5.0** (upstream commit `23dadd0e603f1b321142d4c74df07fce85064989`,
  https://github.com/jrouwe/JoltPhysics), with Rukus's commits on top.
  `git log v5.5.0..` lists everything Rukus changed. Jolt's README is kept
  as `README-Jolt.md`; its MIT notice stays in `LICENSE`.
- `Jolt/` is v5.5.0's, unchanged. Each change made to it will be listed
  here.
- `include/rukus.h` and `src/rukus.cpp` are Rukus's: the C interface a
  game calls (worlds, shapes, bodies, ragdoll rigs, joints, ray queries).
  No game calls Jolt directly.
- **Halo tuning by BirchWood.** The way Chupathingy's games use this engine
  (Halo 1's ragdolls; Halo 2's props, vehicle hulls and ragdoll rigs) was
  built and tuned to the games' own numbers over many test rounds by
  BirchWood (BirchWoodGod). That tuning lives in the games' code and is
  what Rukus's interface was shaped around.
- **Behavior** is reproduced from the games' own data (each object's mass,
  inertia, friction, restitution, damping and constraint limits) and from
  watching the games play. No code from any proprietary physics engine is
  used.

To follow upstream:

    git remote add upstream https://github.com/jrouwe/JoltPhysics.git
    git fetch upstream --tags

## Building

    cmake -S . -B build
    cmake --build build
    ctest --test-dir build

builds `librukus` (Jolt and the C interface, one static library) and its
smoke test (`tests/smoke.c`). A game can also compile the same sources
into its own build: every `Jolt/**/*.cpp` and `src/rukus.cpp`, C++17,
without exceptions or run-time types, `-ffp-contract=off`, with `.` and
`include/` on the include path. Jolt's own build (`Build/`, its samples
and unit tests) is untouched.

## The interface

`include/rukus.h`. Only ints, floats and pointers cross it (no doubles,
64-bit integers, longs or structures by value), so a game built with an
old console's or a 32-bit ABI can call it. Units are the caller's;
rotations are quaternions x y z w. A world's contacts can be adjusted by
the game (`rukus_contact_callback`): that is where each game's friction
and bounce rules go.

## Plan

1. Jolt brought in with its history and notice. (done)
2. A C interface for the engine. (done: what the games use today)
3. Rigid bodies from object data: barrels and crates that tip and roll.
4. Constraints: hinged and sprung parts (platforms that sway).
5. Vehicle hulls and ragdolls for every title, with each title's tuning.
6. The glitch list (`Docs/glitches.md`) as tests.

## License

MIT. See `LICENSE`.
