# Rukus

Rukus is Chupathingy's physics module: rigid bodies, constraints, vehicle
hulls and ragdolls for every game the engine plays. It's an open
re-creation of the physics behavior those games shipped with, so things
tip, roll, sway and fall the way players remember.

Status: a placeholder. Nothing is here yet.

## Lineage

- **Jolt Physics** by Jorrit Rouwe and contributors (MIT), release v5.5.0,
  is Rukus's starting point. Its code comes in with its copyright and
  license notice kept, and each change from it will be listed here.
- **Behavior** is reproduced from the games' own data (each object's mass,
  inertia, friction, restitution, damping and constraint limits) and from
  watching the games play. No code from any proprietary physics engine is
  used.

## Plan

1. Bring in Jolt's code, unchanged, with its notice.
2. A C interface for the engine (bodies, shapes, constraints, stepping).
3. Rigid bodies from object data: barrels and crates that tip and roll.
4. Constraints: hinged and sprung parts (platforms that sway).
5. Vehicle hulls and ragdolls (replacing the engine's current ragdoll
   physics).

## License

MIT. See `LICENSE`.
