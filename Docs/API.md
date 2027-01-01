# The game-facing API: what Rukus offers a Havok-era game

Halo 2, Halo 3, ODST and Reach were written against a licensed physics
library. Their game code asks that library for a small, steady set of
things: a world with a collision filter, bodies built from the physics
model, contacts after each step, volumes that know what is inside them,
six kinds of joint, and a handful of queries. This page is that set, as
Rukus's C interface (`include/rukus.h`) answers it. A game keeps its own
code and calls these through a thin layer of its own.

What the games ask is taken from [BEHAVIOR-H2.md](BEHAVIOR-H2.md) and
[halo3-game-physics.md](halo3-game-physics.md). Nothing here comes from
the original library: no code, no headers, no names. Where the original
library's own answer matters (how hard overlap is pushed out, when a body
sleeps), Rukus uses its engine's answer until a measurement says
otherwise, and a title's profile carries the measured numbers.

## Rules

- Only ints, unsigned ints, floats and pointers cross the interface (and
  `size_t` in the memory hooks). No structure is passed or returned by
  value.
- Lengths are metres inside Rukus. A title's profile says how many metres
  a world unit is (Halo 2: 3.048); the game converts its tag values.
- Bodies, joints and rigs are ints, >= 0; -1 means none. Phantoms are
  bodies.
- Events (contacts added and removed, bodies waking and sleeping, a
  phantom's enter and leave) are delivered after the step, on the caller's
  thread, in the order they happened. Changing the world from an event
  handler is allowed.
- Values that come from a game's tags (mass, inertia, friction,
  restitution, damping, joint limits, phantom sizes) are always passed in
  by the game. Rukus holds no game's data.

## 1. The world and the collision filter

| The game needs | Rukus |
|---|---|
| A world per level piece, stepped once a tick | `rukus_world_create`, `rukus_world_step` |
| Who meets whom: a table of groups | 32 layers (`RUKUS_LAYERS`), each with a mask of the layers it meets (`rukus_world_desc.collides`), changed at run time with `rukus_world_set_collides` |
| An object's own bodies never meet; all dead bodies never meet each other | a body's `system_group`: two bodies of the same nonzero system group never meet |
| A body moves between groups (alive, dead, at rest) | `rukus_body_set_layer`, `rukus_body_set_system_group` |
| The game's own rules per pair (a surface switched off, a volume's size rule) | `rukus_world_desc.allow`: asked for each new pair of touching parts, nonzero to let them meet |

## 2. Sleeping groups

| The game needs | Rukus |
|---|---|
| To know when a body wakes or sleeps | the `activation` listener |
| To say no to sleep (a vehicle with input, a biped in the air) | `rukus_body_set_sleep_allowed` |
| A physics model's deactivation scale (Midship's platform: 0.05) | `rukus_body_desc.sleep_scale`: the stillness a body must reach to sleep, times the world's |
| Groups of touching bodies (cull a pile over 24) | after each step, `rukus_body_group`, `rukus_world_group_count`, `rukus_world_group_bodies`; waking one body of a sleeping pile wakes what it touches |

## 3. Contacts

| The game needs | Rukus |
|---|---|
| To set each contact's friction and restitution while the step runs | `rukus_contact_callback` (the pair's values and each side's shape material come in) |
| A body's contacts after the step: point, normal, depth, the other body, the surface touched | `RUKUS_BODY_KEEP_CONTACTS`, then `rukus_body_contacts` |
| When a pair starts and stops touching, with the speed of the hit | the `contact_added` and `contact_removed` listeners |
| When a body leaves the world | the `body_removed` listener |
| The level's surface under a contact | a mesh's triangles carry the game's surface key (`rukus_mesh_options.surface`); a model's parts carry the game's part key |

## 4. Bodies

| The game needs | Rukus |
|---|---|
| Fixed, keyframed (moved by animation) and moving bodies | `RUKUS_STATIC`, `RUKUS_KEYFRAMED` (= `RUKUS_KINEMATIC`), `RUKUS_DYNAMIC` |
| A body from its physics model: spheres, pills, rounded boxes, polyhedra, lists, with the model's mass, centre of mass and inertia | `rukus_shape_model` and `rukus_body_desc` (`RUKUS_MASS_AND_INERTIA_GIVEN`) |
| Several spheres as one shape (a dead biped) | `rukus_shape_spheres` |
| The level as a tree over its surfaces | `rukus_shape_mesh` |
| A top speed and a top spin | `max_linear_velocity`, `max_angular_velocity` |
| A body that cannot turn (a living biped's pill) | `RUKUS_BODY_NO_TURNING` |
| Velocity at a point; pushes at a point | `rukus_body_point_velocity`, `rukus_body_add_impulse`, `rukus_body_add_velocity_at`, `rukus_body_add_force` |
| Taken to a pose within a step | `rukus_body_move_kinematic` (keyframed), `rukus_body_drive` (moving) |
| Reads: motion, centre of mass, inverse inertia, bounds, active, the game's value | `rukus_body_motion`, `rukus_body_center_of_mass`, `rukus_body_inverse_inertia`, `rukus_body_bounds`, `rukus_body_active`, `rukus_body_user` |

## 5. Phantoms

| The game needs | Rukus |
|---|---|
| A volume (a lift, a man cannon, a holding volume) that knows what is inside it | `rukus_phantom_create`: a shape or a box, the layers it sees |
| Who is inside, each tick | `rukus_phantom_overlaps` |
| Who came in and who left | the `phantom_enter` and `phantom_leave` listeners |

How a volume pushes what is inside it (BEHAVIOR-H2 §1.7) is the game's
rule: it stays in the game and changes the bodies' velocities.

## 6. Joints

The six kinds of BEHAVIOR-H2 §1.10, each between two bodies or a body
and the world. None is driven.

| Kind | Rukus | Tag values |
|---|---|---|
| hinge | `RUKUS_JOINT_HINGE`, `limited` 0 | the two frames |
| limited hinge | `RUKUS_JOINT_LIMITED_HINGE` | frames, smallest and largest angle, friction |
| ragdoll | `RUKUS_JOINT_RAGDOLL` | twist range, cone, plane range, friction |
| ball and socket | `RUKUS_JOINT_BALL` | the two pivots |
| stiff spring | `RUKUS_JOINT_STIFF_SPRING` | the pivots, the length |
| prismatic | `RUKUS_JOINT_PRISMATIC` | frames, smallest and largest, friction |

Also: a joint to the world pinned where the body is (`pin`); limits and
friction scaled at run time (`rukus_joint_scale`: a ragdoll starts loose
and stiffens); the two bodies and the two pivots read back
(`rukus_joint_bodies`, `rukus_joint_pivots`). A joint breaks when the game
destroys it.

## 7. Queries

| The game needs | Rukus |
|---|---|
| A ray with its hit: fraction, point, normal, body, surface | `rukus_world_ray_hit` (a filter: layers, one body left out, a system group left out) |
| A shape moved along a path (a shape cast) | `rukus_world_cast` |
| "Does this shape overlap anything here" (standing up, a teleport, a dead sphere growing) | `rukus_world_overlap` |
| The closest points between two bodies (an explosion's distance) | `rukus_body_closest` |
| Every body in a box, woken (after the level changes) | `rukus_world_bodies_in_box` |

## 8. Title profiles

A profile is one title's way of using the engine: its layer table and
who meets whom, how two sides' friction and restitution combine, the caps
on speed and spin, the mass ratio past which contacts are evened out, the
solver's iterations and the stillness that lets a body sleep. A world made
from a profile applies its rules itself; the game still passes every
value its tags hold.

| Title | Profile |
|---|---|
| Halo 2 | `RUKUS_TITLE_HALO2`: BEHAVIOR-H2 §1.2 (layers, `RUKUS_H2_*`), §1.5 (caps), §1.6 (mass ratio), §1.8 (friction and restitution, a biped against a moving vehicle); iterations and sleep as Halo 2 mode runs them |
| Halo 3 | `RUKUS_TITLE_HALO3`: halo3-game-physics.md §4 (groups and pairs, `RUKUS_H3_*`); caps and the friction rule as Halo 2's (§15); the mass and vehicle rules off until known |
| ODST, Reach | not yet |

## 9. Tests

Each area has its own test in `tests/`, and the glitch list
([glitches.md](glitches.md)) is `tests/h2_glitches.c`. `ctest` runs all
of them.
