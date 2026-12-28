# Halo 3: the game's side of the physics, and what Rukus must provide

Halo 3 moves its crates, vehicles, bodies and players with a licensed
physics library. Rukus replaces that library with open code. This page is
the Halo 3 counterpart of [BEHAVIOR-H2.md](BEHAVIOR-H2.md): it lists what
the game asks of its physics library, which tag fields feed each call, what
the game reads back, and the physics the game does on its own on top. It
ends with the quirks that have a plausible source in that game code, and
with what Rukus is missing today.

**Source.** The game side of Halo 3 (Xbox 360), as read in the Halo 3
decompilation by Aaron Summers (summers-aaron), commit `f0728e3`. Thanks
to Aaron for it. Only Bungie's own code that sits on top of the library
was read: the `havok_*`, `physics_*`, `character_physics_*`, collision
definition, water, impact, breakable surface and soft ceiling units of
`blamlibxbox`; the vehicle, damage, biped motor and object units of
`objectslibxbox`; and Bungie's own headers. The library's own units in that decompilation were not opened.
This page describes what the game asks for and what it does with the
answer. It says nothing about how the library computes anything, and it
holds no code from either.

**How to read it.** Each item names the decompilation's unit and function
(for example `havok.cpp: havok_update`). Values are marked:

- **seen**: in the game's code or headers;
- **inferred**: fits what was seen, not confirmed;
- **to measure**: only running the game can say.

Field names are the decompilation's. A few are misnamed there; where the
use shows another meaning, this page says so.

Units: world units (wu), kilograms, seconds. One wu is 3.048 m. The game
runs 30 ticks a second; many of its numbers are written per tick or in
ticks per second. Many library-facing constants are a metric default times
0.328 (about 1/3.048): Bungie converting the library's meters into wu.

## 1. The world

### 1.1 Making the world (`havok.cpp: havok_initialize_havok_world`)

What the game hands over when it makes the world (seen):

- **Gravity zero.** The game adds gravity itself, as a change of velocity
  each tick (1.3). Same as Halo 2.
- **Bounds:** plus and minus 2000 wu each way, with 64 wu more on every
  side (2064). A body past them is not stopped or removed. The game marks
  it and stops recording its contacts (`havok_listeners.cpp:
  c_broad_phase_border`). Halo 2 also adds 64 wu, around the level's own
  bounds.
- **Collision tolerance 0.0328 wu** (the constants' `minimum_radius`, 0.1 m).
  Same number as Halo 2. The game uses it all over as its own margin.
- **Solver:** the library's 8-iteration "soft" preset.
- **Continuous simulation** (time of impact for fast bodies), with an
  expected top linear speed of 60 wu/s and an early-out distance of
  0.00328 wu for the casts.
- **Contact resting velocity: the largest float.** Every contact counts as
  resting, so the library adds no bounce from restitution (inferred from
  the field's name; to measure: a crate dropped on the floor should not
  bounce at all). The game's own impulse estimate also uses no restitution
  (`havok_component.cpp: calculate_impulse`).
- Sleep reference distance 0.02 wu. Moving a body does not wake others.
- Edge welding on the level is on (`weld_environment`).
- Contact points: the library's "reject many" mode.
- One custom collision filter (section 4), checking whole worlds and the
  parts of compound shapes.
- The library's error 0xad000061 and a fixed list of warnings are muted.

The constants block `g_havok_constants` (`havok.cpp`) also sets: sweep
shapes on, back stepping on, impact effects on, inactive contact agents
cleaned, deactivation allowed.

### 1.2 Stepping (`havok.cpp: havok_update`)

- **One step a tick**, `game_tick_length()` long (1/30 s). The game runs
  no smaller steps of its own. (seen)
- Around the step the game locks its memory and the level's shape cache,
  and defers contact removals until the step is done.
- After the step, in order: impacts for every active body and for bodies
  that just went to sleep (`havok_post_process_simulating_entities`),
  large-island cleanup, culling (1.5), memory clean-up.

### 1.3 Before each step (`havok_component.cpp: pre_simulation_update`)

For each object with an active, connected body (seen):

1. Gravity as a change of velocity: `-tick x 4.1712594` wu/s on z
   (`physics_constants.cpp: physics_constants_reset`; same value as
   Halo 2).
   - A vehicle's gravity is times its tag `gravity_scale`, only while its
     `throttle_scale` is not zero. Then the vehicle type may change it
     (2.9).
   - Items and the game engine each have their own hook
     (`item_adjust_gravity`, `adjust_object_gravity`).
   - A living character's body gets none here: its own code adds it
     (section 6).
2. For each body that is not keyframed: speed capped at **100 wu/s**, spin
   at **50 rad/s** (same as Halo 2). The velocity is stored as the
   "pre-simulation" velocity. Then gravity is added if the body is active
   and dynamic.

Other physics constants (`physics_constants.cpp`, seen): water density
1.0, air density 0.0011, slip surface maximum k = cos 35 degrees. In
game mode 2 the slip limit reads 1.0, so every surface counts as a slip
surface there (seen; which mode 2 is, to check).

### 1.4 Limits

- 1500 components (objects with bodies). (seen)
- At 1700 bodies in the world the game makes room by culling down to 1696
  (`havok.cpp: havok_make_space_for_connected_rigid_bodies`). (seen)
- At most 60 stored contacts per body (2.6). (seen)
- 16 player proxies (4.4). (seen)

### 1.5 Culling big piles (`havok.cpp: havok_cull_objects`)

An active island whose working memory grows past 64 KB loses objects, the
most constrained first, with a `large_island_cull_effect` where each goes
(seen). The filter by level (`havok_cull_objects_filter_rigid_body`):
level 0 takes only non-players (unless the island is all players); later
levels never take the protected root or a predicted object; recycling
objects may always go; crates from level 2, items 3, creatures 4,
multiplayer objects 5, non-player units 6. Rukus needs island membership
and a per-island size to do the same.

### 1.6 Loading a level piece (`havok.cpp: havok_initialize_for_new_structure_bsp`)

The level's fixed bodies go in first (up to 16, one per structure BSP),
then every object's bodies, then a batch re-add in groups of up to 448.
Objects with physics flag bit 9 start active, the rest asleep. Every island
is then split and the constraints re-added. An island starts asleep only
if every object in it has flag bit 9 clear (`havok_set_initial_simulation_island_activity`). (seen)

## 2. Bodies

### 2.1 Which objects have bodies (`havok_component.cpp: havok_component_construct`)

Crates, scenery, bipeds, creatures, machines, vehicles, weapons and
equipment, giants (the Scarab), and some projectiles (2.8). Each type has
its own builder. After building, the object's velocities are put on the
bodies. (seen)

### 2.2 Bodies from the physics model (`build_physics_model_component`, `build_physics_model_rigid_body_for_node`, `build_physics_model_rigid_body_shape`)

The physics model tag (`phmo`) holds the library's shape structures,
serialized, fixed up in place on load (`physics_model_definitions.cpp:
physics_model_fixup`). From it (seen):

- One body per tag rigid body. Nodes joined by an edge with no constraint,
  or by a constraint flagged rigid, are merged into one body: a list of
  the shapes, with combined mass properties.
- A lone tag rigid body uses the tag's own shape, mass, center of mass and
  inertia tensor as they are.
- **Mass** at least 0.001.
- **Motion type** from the tag: 0 sphere inertia, 1 stabilized sphere,
  2 box, 3 stabilized box, 4 keyframed, 5 fixed
  (`rigid_body_motion_type_to_havok_motion_type`).
- **Friction 1, restitution 0 on the body.** The real values come per
  contact from the shape part touched (2.6).
- **Damping:** the tag rigid body's linear and angular damping.
- Rigid body flag bit 6: infinite inertia (no turning) for motion types
  1 to 5. Bit 2: no impact effects. Bit 3: does not meet the level.
- A body constrained to the world is made fixed. If the object's ultimate
  parent is not active (and it is not a machine), every body is fixed.
- Machines and giants keyframe every node not flagged with node flag
  bit 0.
- The **controlling body** (whose pose places the object) is the one at
  node -1, else the lowest node (`postprocess_physics_model_havok_component`).
- If the object's `scripted_timeout_ticks` field is not zero, the inertia
  is scaled by it times 0.05 (seen; why, unknown).
- Physics flag 20 makes a fixed body dynamic (box inertia; group 24 for
  scenery, 3 for the rest). Flag 6, or no convex part, makes it fixed.

### 2.3 Quality and allowed overlap (`havok_component_compute_deactivation_params`)

Each body gets a quality class and an **allowed penetration depth**: how
far it may sink into something before the library pushes it out hard.
This decides how overlapping bodies come apart, which is where bounces
come from (section 8). (seen)

| Body | Quality | Allowed depth |
|---|---|---|
| fixed or keyframed | none | 0.4 x size |
| dynamic (default) | critical | 0.4 x size (at least 0.1 in game mode 1) |
| living biped | character | 0.2 x size |
| weapon, equipment | critical | 0.4 x size |
| vehicle | critical | 0.4 x size; 0.025 when the vehicle tag's flag bit 11 is set |
| debris (groups 17, 18; physics flag 23) | debris | 0.4 x size |

"Size" is the largest bounding sphere radius of the body's parts
(`calculate_havok_shape_bounding_sphere_radius`). The depth is then times
the physics model's `maximum_penetration_depth_scale` (1 when zero or not
a number) and never below 0.01. So a large crate or vehicle may sink far
before it is pushed out. A dead biped's solver deactivation class is the
strongest; everyone else's is medium.

### 2.4 Character bodies (`build_character_component`)

Bipeds, creatures and giants (seen):

- **Shape:** the character physics definition's pill (standing or
  crouching, or crouching during a big melee), or one of its spheres; a
  dead biped uses its dead spheres (6.6). (`character_physics_definitions.cpp:
  character_physics_definition_get_shape`)
- **Motion:** stabilized box while the object is active, else fixed.
- **No turning:** inverse inertia zero.
- **Mass:** the definition's `mass`; 8000 for a "very heavy" character.
- **Friction 0 alive, 1 dead.** Restitution 0. Since contacts combine by
  the geometric mean (2.6), **every contact with a living biped has no
  friction**. Same as Halo 2.
- Group: living biped 11, dead 12, ragdoll 2; giant and creature 21.
- While alive, the body is flagged so the pre-step adds no gravity.

### 2.5 Other builders

- **Scenery without a physics model** (`build_creature_component`, misnamed
  in the decompilation): one fixed body per visible collision permutation,
  on the collision model's tree. A scaled object gets a scaled tree.
  Friction 1, restitution 1, group 1. (seen)
- **Vehicles** (`build_vehicle_component`): the physics model's bodies plus
  two volumes in group 15: a shape volume from the vehicle physics
  shapes, and a box volume used to limit the hover rays (7.1). (seen)
- **Projectiles** (`build_projectile_component`): only those whose
  `targeting_flags` bit 10 is set; a sphere volume of the bounding radius,
  group 22. Ordinary bullets and grenades are not bodies (inferred from
  this; to check in the projectile code).

### 2.6 Contacts (`havok_listeners.cpp`, `havok_component.cpp`)

The game listens on every body that is not fixed. On bodies that are
neither fixed nor keyframed it also listens to contacts, with the
library's contact callback delay set to 3 (`connect_to_havok_world`). The
level bodies' listeners do nothing. (seen)

What the game does in each callback (seen):

- **Contact added** (`contact_point_added_callback` then
  `add_contact_point_to_havok_component`): ignored for a body past the
  world's bounds, or when the other side is neither the level nor an
  object. Each side's friction and restitution are looked up at the point
  touched (`havok_utilities.cpp: calculate_havok_shape_properties`):
  - a level surface: its global material's friction and restitution
    (1 and 0 when it has none);
  - a shape part of a physics model: the part's own values;
  - a character: its body's, with the living or dead material;
  - anything else: 1 and 0.

  The pair's values are **the square root of the product**, for friction
  and for restitution. The contact is stored (at most 60 a body; when full,
  a biped without a physics model drops the unreferenced contact whose
  normal points least up).
- **Each solver pass** (`contact_process_callback`, `process_contact_point`,
  `c_havok_contact_point::update`, `update_contact_point_properties`):
  the stored contact takes the new distance, point and normal, and then
  **the game writes the friction and restitution back into the contact
  every step**:
  - friction stored as a whole number of 1/256ths, restitution of
    1/128ths (the quantizing is the game's);
  - a vehicle with tag flag bit 0 has friction 0 while it has a driver (or
    its unit flag bit 1 is set);
  - vehicle type 6 (the turret) always has friction 1;
  - a contact on a slip surface (surface flag bit 6) has friction 0.

  This is done only when the callback comes from the contact's first side.
  From the other side the library's own values stay (seen; whether that
  makes a pair behave differently by order is to measure).
- **Contact removed:** the stored contact goes, with its impact (deferred
  during the step).
- **Body went to sleep:** queued for impacts after the step.

What a stored contact holds, as the game reads it later (character ground,
impacts, collision damage): point, normal, the surface's own normal,
distance (negative inside), the other object, component and body, the
level's surface material and flags (physics only, climbable, slip,
breakable, conveyor), and whether the other side is moving
(`include/physics/havok_contact_point.h`, read by the contact iterator).

**The game's impulse estimate** (`calculate_impulse`): it averages the
contacts with one other object (up when there are none), and works out
the change of speed a plastic hit would need from the two bodies'
pre-step velocities: impulse over mass, a speed. Impacts and collision
damage use this (section 9), not the solver's impulses.

## 3. Shapes

### 3.1 Physics model shapes (`physics_model_definitions.cpp: physics_model_fixup`)

The kinds in a physics model, with the game's numbering (seen): 0 sphere
(placed by a translating wrapper), 1 capsule (pill), 2 box (placed by a
transforming wrapper), 3 triangle, 4 convex hull (built from the tag's
vertex and plane blocks), 5 multi-sphere (up to 4 spheres), 6 phantom
volume, 14 list, 15 tree over a list.

- Each shape's user data points at its tag primitive record, which holds:
  name, material index and runtime material type, relative mass scale,
  friction, restitution, volume, mass, mass distribution index, phantom
  index, and a **proxy collision group** (255 none).
- **Convex radius:** the tag's own value. Only tags older than version 1
  get the default radius times 0.328 on boxes, triangles and hulls.
- A list gets a tree unless the model's flag bit 0 is set.
- A phantom is a bounding shape of any kind paired with the game's volume
  callback; its user data is the phantom's index.

Rukus must keep, per part of a compound: the material (friction,
restitution, material index), the primitive's index, the phantom index
and the proxy group.

### 3.2 The level (`havok.cpp: havok_build_environment_surface_mopp`, `havok_shapes.cpp`, `havok_runtime_pool.cpp`)

- Each structure BSP is one fixed body (group 1, no system group) holding
  a tree shape over a compound of the BSP's collision surfaces. The tree's
  code comes from the BSP tag's `structure_physics`. (seen)
- **Each surface is its own convex polygon**, 3 to 8 of the surface's
  vertices, rounded by the default radius times 0.328. Polygons are made
  when something comes near and kept in a cache of 512. **The seams
  between surfaces are real polygon edges**, as in Halo 2, though the
  level's edges are welded (1.1). (seen)
- **Shape key:** bits 0 to 15 an index, 16 to 28 a sub-index, 29 to 31 a
  type (`include/physics/havok_shape_key.h`). Type 1: a BSP surface (the
  sub-index is its soft-sink class, 3.3). Type 2: an instanced geometry
  piece, placed by a transform over the piece's own collision tree. Type 3:
  a surface inside a piece. Pieces with more than 8192 surfaces are left
  out. (seen)
- **Surfaces switched off** (`havok_runtime_pool_is_surface_enabled`): a
  breakable surface once broken; a surface on a BSP seam whose neighboring
  BSP is loaded. Rays and the filter skip them too. When surfaces change,
  the game tells the library (`havok_notify_static_geometry_modfied`). (seen)
- Surface flags used: 0x10 invalid, bit 5 conveyor (reported in hits),
  bit 6 slip.
- Collision models of scenery and instanced geometry get the same pair:
  a compound of surfaces and a tree (`collision_bsp_physics_definitions.cpp`,
  `collision_model_definitions.cpp`).

### 3.3 Soft surfaces (sinking into snow and mud)

A BSP surface whose vertices carry sink values is given five keys, one per
sink class. In each, every vertex is lowered by 0.2 times its sink value
(out of 32767), at most the scenario's `soft_surfaces[class]` depth. The
filter lets a body touch only the key of its own class
(`havok_collision_filter.cpp: havok_group_soft_surface_sink_class_get`):
living bipeds 1; dead and ragdoll bipeds 2; medium and large crates and
vehicles 3; small crates, weapons and creatures 4; all others 0 (the
surface as made). (seen)

So a Spartan sinks into snow a little, a Warthog more or less, and each
sees a different floor. Rukus needs either per-class copies of such
surfaces or a filter callback that sees the shape key (4.3).

## 4. Who meets whom

### 4.1 Groups (`havok_utilities.cpp: havok_get_object_collision_group`, `havok_component.cpp: havok_component_get_collision_group`)

The filter word of each body is (system group << 16) | group. The system
group is the object's index + 1, so **an object's own bodies never meet
each other**. All dead bipeds share one system group (0x802), so **dead
bipeds never meet each other**. (seen)

| Group | Who |
|---|---|
| 0 | default (meets everything) |
| 1 | the level and any fixed body |
| 2 | a relaxed biped (ragdoll) |
| 3 | a medium crate (size 2 to 4); terminals |
| 4 | a small crate (size up to 1) |
| 5 | a large crate (size 5 and up) |
| 6, 7 | weapons and equipment; 7 with definition flag bit 3 |
| 8 | equipment with flag bit 1 (deployables such as the gravity lift, inferred) |
| 9, 10 | machines and giants; 10 with physics flag bit 0 |
| 11 | a living biped |
| 12 | a dead biped |
| 13 | a biped that just died |
| 14 | a ragdoll biped |
| 15 | a vehicle, and the vehicle's volumes |
| 16 | a vehicle with tag flag bit 11 |
| 17, 18 | debris, large and small |
| 19 | a player proxy (4.4) |
| 20, 23 | not assigned in the files read |
| 21 | a creature's or giant's character body |
| 22 | a projectile's volume |
| 24 | scenery made dynamic |

### 4.2 Pairs that do not meet (`havok_initialize_collision_filter`)

Everything meets everything, then (seen):

- small crates (4) do not meet small crates, creatures (21), living
  bipeds (11), vehicles (15), group 20, or weapons (6);
- creatures (21) do not meet creatures, living bipeds or weapons;
- dead bipeds (12) meet only the level (1), large crates (5), machines
  (9, 10) and group 16 vehicles; just-dead bipeds (13) the level, machines
  and 16; ragdoll bipeds (14) the level, 10 and 16; relaxed bipeds (2)
  the level only;
- **machines (9, 10) do not meet the level or each other**;
- weapons (6) do not meet weapons, living bipeds or vehicles;
- projectile volumes (22) meet only 3, 5 to 10, 15 and 16;
- deployable equipment (8) also meets 5, 9, 10 and 16;
- proxies (19) meet only large debris (17) and the other way round; small
  debris (18) meets nothing but group 0;
- group 23 meets only the level, itself and 16.

Halo 2's table is close in spirit (small crates pass through players and
vehicles; dead bodies ignore most things; machines ignore the level), but
the numbers differ. Rukus has 16 layers; Halo 3 needs 25 groups plus the
system group.

### 4.3 The game's own filter rules (`havok_collision_filter.cpp: allows_collision`)

Checked in order, per pair of shape parts (seen):

1. A level tree never meets another tree.
2. Deployable equipment's (8) non-volume parts meet only 1, 5, 9, 10, 16.
3. A level surface key of the wrong soft-sink class (3.3), or a switched
   off surface (3.2), meets nothing.
4. A phantom volume against a body: allowed only for objects that take
   phantoms, by owner type.
5. A phantom's bounding shape never meets the level.
6. A part with its own proxy collision group (3.1) uses that group instead
   of the body's.
7. A phantom of another object against a fixed or keyframed body: no; and
   only bodies whose size is inside the phantom type's smallest and largest
   size, and whose object type the phantom does not exclude.
8. Otherwise the group table.

Between whole bodies: a body flagged "does not meet the level" meets no
fixed or keyframed body. Rays drop wrong-class soft keys and switched off
surfaces the same way.

### 4.4 Player proxies (`havok_proxies.cpp`)

Up to 16 proxies: a copy of an active unit's controlling body, for units
with physics flag 7 that are alive. Group 19, friction and restitution 0.
Each tick the proxy is hard-keyframed toward where the unit will be next
tick, with its change limited to 1 wu/s a tick, its speed to 3 wu/s plus
the unit's forward speed, its spin change to 0.75 pi and its spin to pi
rad/s (`havok_proxies_apply_hard_key_frame`). Since 19 meets only large
debris, a proxy is how a moving player shoves debris (inferred). A proxy
older than 1 s goes when fewer than 2 are free, unless a player controls
the unit. (seen)

## 5. Queries the game asks

All seen in `havok_utilities.cpp` and `havok.cpp` unless noted.

| Query | Who asks | Input | Read back |
|---|---|---|---|
| Ray in the world (`havok_ray_cast_in_world`) | various | from, to, a filter word | closest hit facing the ray only (normal against the ray), skipping one component; fraction, normal, object, surface flags |
| Ray inside a box volume (`havok_ray_cast_in_aabb_phantom`) | hover points (7.2) | the ray clipped to the vehicle's box volume, its filter | as above |
| Does this shape overlap anything (`havok_world_shape_collides`) | un-crouching (6.2), dead spheres growing (6.6) | a shape, a transform, a group (no system group) | yes or no; phantoms and the same object ignored |
| Batched spheres under a volume (`havok_calculate_features_in_simple_shape_phantom`) | vehicle wheels (7.3) | the vehicle's shape volume, a minimum normal k, a list of spheres, a cache | per sphere: hit, distance, material, point, normal, surface flags, object, body, "on a moving object", contact velocity |
| A free spot for a shape (`calculate_shape_fixed_position`) | teleports, exits, spawns | a shape, up to 27 directions (18 without the 9 downward) | the first spot with no overlap, optionally in sight by a ray |
| A free spot for a sphere (`havok_try_and_get_sphere_fixed_position`) | flyer exits (`vehicle_type_human_plane_find_exit_point`) | radius, doubled each try | a point |
| Nudge an object out (`simple_fix_havok_object_position`) | stuck objects | 2 passes of 4 tries, step max(bounding radius, 0.075) x try | a new position |
| Step a pill up along z (`rigid_body_calculate_fixed_position_along_z`, `havok_component.cpp`) | bipeds | the pill shrunk by 4 x tolerance (at least 0.0328) | a z |
| Distance between two convex shapes (`havok_convex_shapes_collide`) | explosions, tests | two shapes and transforms | distance less both radii, against a tolerance |
| Sphere against triangle (`havok_calculate_sphere_vs_triangle_collision`) | soft ceilings (10) | a sphere and a triangle, the triangle rounded by the tolerance | contact point and normal |
| Bodies in a box (`havok_update_bodies_in_bounds`) | after changes to the level | a box | wakes every body there the filter allows |
| Placement probe (`havok_ray_cast`, `havok_component.cpp`) | objects | body 0's shape as a volume, at 0, 1/3 and 2/3 of an offset | blocked or not |

Rukus today has one of these: a ray that returns a fraction.

## 6. Characters

Halo 3's players are **library rigid bodies**: a pill (or sphere) that
cannot turn, with no friction, moved by the game setting its velocity.
The game does not use the library's character controller. (seen in the
files read: no character proxy calls; the proxies of 4.4 are something
else.)

Each tick (`character_physics.cpp: c_character_physics_component::update`
then `::move`): `update` works out the velocity the character should have
by its mode, and gives it to the body (or, for definitions with flag bit 5,
"no rigid body", moves the object itself). The world steps. `move` then
reads the body's contacts and decides ground or air. (seen)

### 6.1 Modes (`character_physics.cpp: set_mode`)

0 none, 1 ground, 2 flying, 3 dead, 4 posture (bunkering, perching; named
"sentinel" in the decompilation), 5 climbing, 6 melee lunge. **Airborne is
not a mode**: it is a flag inside ground mode. Entering or leaving dead,
posture or climbing rebuilds the body (`havok_object_rebuild`). Leaving a
lunge clamps the velocity (6.7). (seen)

How a biped picks (`objectslibxbox/bipeds.cpp`): ground by default, flying
for definitions with flag bit 4, dead when dead
(`biped_enter_default_physics`, `biped_enter_dead_physics`); a lunge first
limits the speed to 1.5 and then starts (`biped_start_melee_dash`).

### 6.2 The pill (`bipeds.cpp: biped_get_physics_pill_from_definition`)

From the character physics definition (`include/physics/character_physics_definition_types.h`,
seen): `height_standing`, `height_crouching`, `radius`, `mass`.

- The bottom sphere's center is the origin plus `radius` on z, so **the feet
  stay put and crouching lowers the head**.
- The middle segment is the crouch-blended height less twice the radius
  (at least 0).
- When a tag holds a `pills` block, the library capsule baked there is used
  directly.

**Changing shape** (crouch, stand up): the game first tests a capsule of
the same ends with its radius less twice `minimum_radius` (at least
`minimum_radius`), raised by `minimum_radius`, with "does this shape
overlap anything" (5). Only when it is clear may the shape change. That is
what holds a crouching player under a low ceiling. Spheres always pass.
(seen in `update`)

**The swap** (`objectslibxbox/motor_system_biped.cpp: biped_physics_update_crouch`,
seen): the pill is either standing or crouching, nothing between. Pressing
crouch sets the crouched flag and **rebuilds the body at once**
(`havok_object_rebuild`). Letting go rebuilds it standing only when the
test above said the shape may change; until then the player stays
crouched. The crouch amount the animation shows moves separately, at the
definition's `crouch_velocity` a second.

**Crouching in the air moves the feet, not the head** (same as Halo 2,
seen): while airborne (or in a crouched lunge) and the crouch amount is
changing, (standing height - crouching height) x 30 x the tick's change
is added to the velocity up before the step
(`biped_physics_update_crouch`) and taken away after it
(`motor_system_biped_move`, through `biped_calculate_crouch_velocity_delta`).
Whatever the solver did in between is kept.

### 6.3 Ground mode: the velocity (`character_physics_mode_ground.cpp: update_internal`)

Player numbers come from the globals' `player_information`
(`character_physics_update_input_datum_initialize_ground`, seen): run
forward, backward and sideways speeds, sneak speeds blended in by crouch,
the run and sneak accelerations, and the airborne acceleration. The stick
is normalized to at most 1, and an axis past 0.92 snaps to full. Sprint
uses `walking_speed` forward with no strafe. Crouch counts as 0 in the air.

- **In the air:** the wanted sideways velocity is the stick's, turned by
  the facing. The change toward it is in x and y only, at most
  `airborne_acceleration x dt` a tick. **Vertical speed is left alone**,
  except under the `limit_upward` input, which removes all upward speed in
  one tick. Then gravity: z speed less g x dt. With `limit_upward` and a
  change over 0.8 against the current motion, the cap grows (a small
  "boost" term). (seen)
- **On the ground:** the wanted velocity is laid in the ground plane. Up
  and down slopes it is scaled by the definition's downhill and uphill
  scales between the k limits. The change toward it is in full 3D, at most
  the run acceleration x dt a tick. Gravity is added only when that limit
  was hit and the player is not snapped to the ground: that is the
  "slipping" state, with sliding sounds after 0.1 s over speed 1. (seen)
- **Adhesion:** with no ground contact, after the adhesion's switched-off
  window, the velocity is pressed into the ground normal by
  clamp(0.468 x speed x 0.4545, 0.24, 0.468); 0.12 to 0.234 when reduced;
  times the definition's `ground_adhesion_velocity_scale` when set. Halo 2
  presses by 0.234 a tick. (seen)
- **Stunned:** horizontal speed times (1 - ground friction).
- **Not a player:** the tick's change is also limited to the animation's
  change plus the previous outside velocity, plus 0.5.

Nothing here zeroes speed into or out of the ground. **The speed the
solver left in the body is where the next tick starts.** (seen)

### 6.4 Ground mode: riding things (`character_physics_mode_ground.cpp: update`, `update_ground_velocity`)

- A player standing on a body takes the body's velocity at the player's
  position, spin included (`get_rigid_body_linear_velocity_at_point`).
  The support is the contact below the player's center whose normal is
  within 30 degrees of the ground plane. **The velocity is taken only when
  the support is the same body as last tick**: one tick of lag. The
  support's turn also turns the player's facing. (seen)
- A stopped Warthog, Scorpion or Chopper (its stop counter full) carries
  no one. An AI standing on a biped is not carried. (seen)
- The game takes the support's velocity off, works in that frame, and puts
  it back. Moving level parts ("early movers") go by a separate path. (seen)

### 6.5 Ground mode: finding the ground (`character_physics_mode_ground.cpp: move`, `calculate_ground_contact`, `build_composite_ground_plane`)

After the step, from the body's stored contacts (2.6) (seen):

- **Not tried** while interpolating, at rest on the ground, **within 0.16 s
  of a jump** (same as Halo 2), or after a phantom pushed the character.
- A contact counts if its normal agrees with the surface's own normal
  (dot over -0.002) and the body moves into it, or the other side moves.
  The level is preferred to objects, ground to non-ground, then the fastest
  approach.
- Otherwise up to 3 contacts are clipped against the motion direction
  (each with a dot under -0.025): one plane takes away the motion into it;
  two leave the motion along their crease. **The ground plane is then built
  from the planes**: one plane its normal; two, from the crease and the
  lower normal; three, the lowest pushed up.
- Ground when that plane's k is over the definition's `minimum_normal_k`.
- **Slip surfaces** (surface flag bit 6, or inside a slip volume) whose k
  is under the slip limit (cos 35 degrees) raise the minimum to just above
  their own k: they can never be stood on.
- The landing speed is the largest speed into a contact below the bottom
  sphere's center.

Two oddities in the code as shipped (seen): when on the ground, a compare
against 0 where -1 was likely meant makes the clip's direction always
straight down; and the downhill scale's blend can never run (both tests
use the same k).

### 6.6 Jumping and landing (`objectslibxbox/biped_ground_motor_program.cpp`)

- **Coyote time:** the biped starts to fall after 0.18 s x the
  definition's `airborne_reaction_time_scale` in the air
  (`biped_ground_can_fall`). (seen)
- **A jump** needs 0.16 s since the last; a held button counts for 0.3 s.
  The jump's speed is the tag's `jump_velocity`, lowered by a stun penalty
  for players. The speed up is **raised to** that, not added to; a faster
  upward speed is left alone. Only moving level parts are subtracted
  first, not vehicles under the player (`biped_jump`). Same rule as
  Halo 2. (seen)
- **Landing** is soft or hard by the tag's landing speeds and recovery
  times (`biped_start_landing`). The landing "damage" there is a camera
  shake.
- **Falling damage** (`motor_system_biped.cpp: biped_falling_damage`,
  seen): in ground mode, when the speed down (less the air crouch's term
  and a moving level part's speed) is past the globals'
  `runtime_maximum_falling_velocity` times the definition's
  `ground.gravity_scale` (1 when not set), the globals' `distance_damage`
  effect is applied. Skipped for units flagged for it, invulnerable or
  dead ones, bipeds riding something, and **in game mode 2**. Mode 2 is
  inferred to be multiplayer (the game variant is read only in mode 2).
  With multiplayer bipeds also exempt from absolute collision damage
  (9.2), **a fall does no damage in multiplayer** by these two paths (to
  check in play). A non-player flagged for it is deleted on such a fall.

### 6.7 Other modes

- **Flying** (`character_physics_mode_flying.cpp`, `character_physics_utilities.cpp:
  character_physics_flying_update_turning`): velocity toward stick x
  top speed, at most the acceleration (or deceleration) x dt a tick; bank
  toward `bank_angle` over the apply and decay times; turn limited by the
  definition's angular limits. (seen)
- **Dead** (`character_physics_mode_dead.cpp`): the body is one sphere,
  grown through the dead spheres when "does this shape overlap anything"
  allows, rebuilt each time. On the ground it slows by 2 a second. It is at
  rest under 0.05 sideways and within 0.05 of a tick's gravity up and down,
  touching no other object. Ragdolls: a dead biped builds its physics model
  (bodies and joints) when relaxed. (seen)
- **Posture and climbing:** velocity from the animation's motion, its
  change limited to 0.5 x dt unless the animation changed. (seen)
- **Melee lunge** (`character_physics_mode_melee.cpp`): toward the
  predicted target, at most 12 x dt more a tick; at most 30 ticks; re-aims
  within 5 wu. On leaving, the velocity is held to the starting speed plus
  0.8, at most 1.2 off the starting velocity, at most 0.3 more upward
  (`character_physics_mode_melee_clamp_velocity`). For 0.3 s after, the
  biped takes no collision damage. (seen)

## 7. Vehicles

### 7.1 The model

**The vehicle model is Bungie's, not the library's vehicle kit.** Each tick
the game works out forces itself, integrates them, and **sets** the hull's
velocity and spin (`havok_vehicle_physics.cpp: havok_vehicle_physics_update`).
The library gives the hull body, its contacts, and the queries of section
5. Same split as Halo 2. (seen)

Per tick (`vehicle_motor_program.cpp: vehicle_program_update`, seen):
controls, then turning over (7.7), then the impulse hook, then (when awake
or the type wants it) the vehicle instance (`havok_vehicle_physics_instance_new`:
body 0's mass, center of mass and inertia; the hover and friction point
markers) and the type's physics, then joining a moving support, the
engine's sound scales, the suspension's look (rays along the hull's up;
animation only), and the airborne count.

Remote vehicles update less often (`maximum_remote_update_period`), with
the wheel tests cached between, staggered by object.

### 7.2 Hover points (`havok_vehicle_physics_compute`)

For each anti-gravity point on the root node, not when upside down (seen):

- The point's velocity is the hull's at the point, less a moving level
  part's.
- A ray from the marker **straight down in the world** (not the hull's
  down), length radius + height, inside the vehicle's box volume.
- compression = 1 - distance / height (1 when inside the radius).
- force = strength x the point's `antigrav_strength` x a slope factor
  (`antigrav_normal_k0`, `_k1`) x mass x (g x compression squared - the
  point's damping x speed along the hit normal), along the hit normal, at
  the point (so it turns the hull).
- Turning and throttle tilt the hull: radius and height are scaled by
  1 + a modulation x `anti_gravity_modulation`.
- Damage wobble: the force is lowered by up to 45 to 100 percent on a
  periodic curve.

### 7.3 Wheels and treads (friction points, same function)

- **No wheel bodies.** Each wheel is a sphere test in one batched query
  (5). compression = clamp(radius - distance, 0.001, radius).
- **Spring:** normal force = mass x (g x compression / k - damping x speed
  along the normal), with k = `spring_constant` x the current radius / the
  tag radius. **`spring_constant` acts as a compliance**: the force equals
  the weight when compression = k. **The force is not clamped at zero**, so
  a wheel leaving the ground fast pulls the hull down. (seen)
- **Pushing what is under a wheel:** when the ground is a dynamic body, it
  gets a change of velocity along -normal of ((normal k + 1) / 2 x force /
  mass) **squared**, the other's mass held within 1/16 and 16 times the
  vehicle's, at most max(speed in x 30, 8) a tick. (seen)
- **Grip:** in the ground plane, along the wheel's forward. A powered wheel
  pulls the ground speed toward the wheel's speed; an unpowered one only
  stops sideways slip; braking locks it. Under the slide speed the force
  is proportional to the slip (sqrt(static x 0.9)); over it, a constant
  sliding force (sqrt(dynamic x 0.9)); both times the wheel's share of the
  mass, the normal force (capped by `maximum_friction_acceleration`) and a
  slope factor. The handbrake uses the wheel's own e-brake values. (seen)
- No friction on slip surfaces when the type asks.
- The force along powered wheels goes back to the engine as load (7.6).
- The vehicle is "grounded" when more than half its wheels grip, it is not
  on a moving object, and it is upright past `minimum_k`.

### 7.4 Integration (`havok_vehicle_physics_update`)

- Velocity += force / mass x dt; spin += world inverse inertia x torque x
  dt (body 0's). A type may add its own force and torque, and move the
  hover lever point.
- A stopping damping when asked: -(damping / dt) x velocity, z left alone,
  capped at 270; on spin, yaw only, capped at 18. Not when not grounded.
- A moving level part's velocity is taken off before and put back after.
- The hull is woken, and its velocity and spin are **set**, not pushed.
  (seen)

### 7.5 Gravity on slopes (`vehicle_type_component.cpp: adjust_gravity`)

When more than half the wheels grip, the part of gravity along the ground
is scaled by the type's `gravity_adjust`. The Scorpion uses its own up;
the Warthog the plane through its first three grounded wheels. **This is
why Warthogs and Scorpions hold on slopes.** The Banshee's gravity is times
(1 - throttle scale x lift scale). (seen)

### 7.6 Per type (`vehicle_type_*.cpp`)

The decompilation names types, not vehicles; which vehicle is which is
inferred from their fields.

| Type | Likely | What its physics does (seen) |
|---|---|---|
| human jeep | Warthog, Mongoose | engine and gears to a wheel speed on every wheel; steered wheels turned by the turn value; braking for 0.5 s or while held; stop damping |
| human tank | Scorpion | stick against the camera; turns in place by tread speeds, left and right from the differential; odd wheels right, even left |
| chopper | Chopper | jeep-like engine; a sideways anti-skid force at a marker (yaw only kept); leans by shrinking the inner wheels' radius; **boost sets the velocity directly** (forward x boost x dt a tick, past mass and contacts); roll damping by rpm |
| alien scout | Ghost | wanted velocity from the stick by forward, reverse, left and right speeds; accelerates toward it limited by the tag's rates; quadratic drag; turning torque from the inertia; air control and self-righting when off the ground; **trick button at speed: nose up and lift 3.6 x mass x speed fraction; airborne, more forward 1.8 and up 0.9 fading over 1 s** |
| alien fighter | Banshee | cruise floor on throttle; lift by speed between `full_gravity_speed` and `zero_gravity_speed`; target orientation with a torque toward it; **tricks: roll and loop with set curves and a cooldown, gravity off and boost forced during them** |
| vtol | Hornet | holds a target altitude; lift from two side markers; drag; upright torque; rotor damping |
| human plane | a dropship-type flyer | wanted velocity per axis; crouch down, jump up; bank from strafe |
| guardian | a hovering AI type | sets spin directly toward the camera's yaw; Ghost-like speeds; hover lever raised |
| mantis | a cut walker | legs by walker physics (keyframed powered chains); velocity corrected when legs are planted |
| turret | turrets | no vehicle forces |

Scarab: animation and joints only (`giant_scarab_motor_program.cpp`).

### 7.7 Engine (`vehicle_engine.cpp`)

Torque curves per gear (start, peak at a fraction of top rpm, an exponent
to the end, an overrun past top rpm), one for throttle and one for coast,
blended by the engine's throttle. The rpm rises by (torque + gear ratio x
load) x dt / `engine_moment`, at least 5 percent of top. Neutral loses 5
percent a tick. Up and down shifts by time and rpm fraction; a short
throttle cut while shifting. The wheel's speed is rpm x ratio; the ground's
pull back on the wheels slows the rpm. (seen)

### 7.8 Turning over, stalls and riders (`vehicles.cpp`, `vehicle_motor_program.cpp`)

- **Flipped** when up k is under cos(90 degrees - the globals'
  `vehicle_flip_angle`) (`vehicle_is_flipped`).
- **A player's flip** (`vehicle_flip_submit`): end over end when the nose
  points steeply up or down, else a roll away from the player. **The
  player becomes the damage owner.** (seen)
- **While flipping** (`vehicle_update_flipping`), up to 2 s and until up k
  is over 0.9: every body's spin is **set** along the flip axis, between the
  tag's minimum and maximum flipping speeds (x 0.3), and its velocity
  **set** to that turn about the shared center of mass. Gravity and the
  previous motion are thrown away; obstacles are not checked. The
  Scorpion's velocity is kept along its forward. (seen)
- **Stopping:** no throttle, a wheel gripping, speed 1.75 or less; after
  0.45 s the stop damping ramps in over 0.8 s.
- **Stun:** flyers and hovers lose their physics while damage flag bit 2
  is set; ground vehicles never do. Most forces are times the unit's
  throttle scale, so no driver or an EMP likely drops them (inferred).
- **Terminal speed:** some types hurt their riders when falling faster
  than the globals' falling speed.
- **Riders' mass plays no part**: only body 0's mass and inertia are used.
- A vehicle on a moving support for more than half its wheels joins that
  support's frame; after 5 still ticks on a moving level part it is
  attached to it (`object_early_movers.cpp`).
- **Seat impulse** (`bipeds.cpp: biped_impulse_vehicle_seat`): getting in
  or out pushes the hull by the tag's seat impulse x dt x g x (biped mass /
  hull mass), fading out between 2 and 4 wu/s, at the seat.
- **Impulse hook** (`vehicle_impulse_update`, vehicle flag bit 12): up to 3
  wu/s a tick along the hull's up from a change in a driver value (rising
  x 35, falling x 20, decay 0.9, 0.25 in the air). What that value is, to
  check.

## 8. Phantoms: lifts, man cannons, holding volumes (`havok_component.cpp: update_phantom`, `havok_utilities.cpp: calculate_acceleration_magnitude`)

A physics model phantom is a volume with a phantom type from the tag's
`phantom_types`. Bodies entering it are counted in (the volume's enter and
leave events). Each tick, for each body inside, the game changes its
velocity (seen):

- by up to four terms: toward the marker; toward its forward axis; along
  its forward without end (a target of 10000; flag bit 31 reverses it); and
  a turn toward the alignment marker;
- each by acceleration x |distance| ^ exponent (when the exponent is over
  0.001), optionally over the body's mass, braking to arrive at rest
  (sqrt(2 x distance x acceleration)), with a dead zone, never past the
  type's top speed, and at most acceleration x tick a tick;
- sideways speed damped toward zero by the same limit;
- with flags: by mass (1), giving back the tick's gravity (2), skipping
  players (3) or non-players (4), instant (25, 26), skipping dead bipeds
  (27), both ways (28), not along forward (29), keeping inactive bodies
  (30).

A unit inside has its last-phantom time set; a biped's ground test is
skipped while a phantom pushes it (6.5). A phantom's power fades in and
out over half a second. This is the same law as Halo 2's (BEHAVIOR-H2,
1.7).

Rukus needs volumes with enter and leave events (or an overlap list per
tick), filtered by the phantom rules of 4.3.

## 9. Impacts and collision damage

### 9.1 Impacts: sounds and effects only (`impacts.cpp`)

From each new contact the game makes or joins an "impact": within 0.5 wu,
or within 4 wu with normals close. **The closeness test is cos(45) with
45 read as radians**, so about 0.525, not 0.707 (seen; a real quirk of the
shipped code, for sound grouping only). A hit fires when the speed over
the last 3 ticks passes 0.5 (or the spin pi/2) and the impulse estimate
(2.6) passes a minimum: characters 0.3 to 2.0, vehicles 0.6 to 4.0,
dynamic against dynamic 0.05 to 0.5. Rolling and sliding sounds by the
speed along the surface. No gameplay. (seen)

### 9.2 Collision damage (`havok_collision_damage.cpp: havok_collision_damage_update_object`)

Per object with an active body, from its stored contacts, one entry per
other object (seen):

- the impulse estimate times this body's share of the object's mass;
- a fixed or keyframed other side counts as the level (crates excepted);
- the faster object becomes the damage owner;
- off for 3 ticks after the body is made.

The tag's collision damage block (blank fields from the globals' own),
names inferred: an enemy scale and an ally scale; a "game" speed range
and damage range; an "absolute" speed range and damage range. The object's
`collision_damage_scale` (a byte, x 0.05) scales the speed ranges. A
boosting vehicle uses the globals' `boost_collision_damage`.

- **Object against object** (ramming, splatter;
  `havok_collision_damage_apply_impact_damage`): skipped when both are
  under 1.5 wu/s. The impact is the relative impulse x (the other's speed /
  the faster one's) x the other's enemy or ally scale. The damage is the
  damage range, blended by where the impact sits in the speed range. A
  biped hit by a vehicle is stunned; a biped killed by it is thrown as a
  ragdoll by the impulse + 1.6, held to the other's speed.
- **Against the level** (falls and walls): only when this object moves over
  4 wu/s, by the absolute ranges.
- **Not between:** bipeds in multiplayer; a biped in a lunge; a biped in
  posture or climbing; a biped within 0.3 s of a lunge. No absolute damage
  for multiplayer bipeds.
- **Crushing:** a keyframed body (a machine) overlapping by more than
  0.125 wu: after 0.125 s, absolute damage at twice the top speed; after
  0.5 s **the object is deleted**. A body stuck more than 0.075 wu in the
  level for 0.1 s is rebuilt as debris quality (clears after 2 s free).
- **Breakable surfaces:** a contact on a breakable surface with an impulse
  over 0.4 breaks the surfaces within 0.2 wu at once
  (`havok_collision_damage_apply_breakable_surface_damage`,
  `breakable_surfaces.cpp`). Breaking pushes nothing; the level's surfaces
  change (3.2) and bodies there are woken.

### 9.3 Pushes from damage (`objectslibxbox/damage.cpp: damage_handle_acceleration`, `objects.cpp: object_apply_acceleration_info`, `object_clamp_acceleration`, `motor_tasks_common.cpp: biped_accelerate`)

Everything damage does to motion is a change of velocity, the same
whatever the mass. In order (seen):

1. **Size:** the damage effect's `instantaneous_acceleration` times the
   object's `acceleration_scale` (the parent's, for an attached object that
   takes it from its parent). Not when the scale is 0.001 or less. A unit
   with unit flag 18 is not pushed. One skull doubles pushes on everything
   but players and vehicles with riders.
2. **Direction:** a direct hit pushes along the shot. **An explosion pushes
   from its center toward the object's center of mass, raised** by 0.75 of
   half the physics box's height when the object touches anything (any
   stored contact, physics flag 9 or 4, or a braking vehicle), else by
   0.05 of it (`area_of_effect_cause_damage`).
3. **Too small to count:** a biped ignores 0.3 or less; other units,
   crates, machines, weapons and other listed types ignore 0.05 or less.
4. **The cap** (`object_clamp_acceleration`): the push is cut so the speed
   along its direction ends no higher than max(8, the push) for a biped,
   max(20, the push) for anything else. A push on something already moving
   that way adds less, or nothing.
5. **By type** (`object_apply_acceleration_info`): vehicles, machines and
   crates at the point struck (or the whole object); weapons and equipment
   on the ground at the center; projectiles by their own code; creatures
   by theirs; **bipeds through the motor system**.
6. **A biped** (`biped_accelerate`): a definition may be immune (unit flag
   bit 20). A living biped takes **half**. Unless it is a ragdoll, the
   direction is **tilted up**: 0.45 is added to the unit direction's z,
   which is normalized again, keeping the size. A push over 1.4 (before
   halving), or any push on a ragdoll, **forces the airborne state**. Dead,
   flying, or flagged bipeds also get a random spin of up to 0.3. A dead
   biped not yet a ragdoll, struck hard, is turned to face the push.
7. The change goes to the bodies (`havok_object_apply_acceleration`; an
   angular push is scaled by mass, H3-22).

Halo 2's rule is close: half for a living biped, a lift of 0.15 (Halo 3:
0.45), over 1.4 a strong hit.

## 10. Soft ceilings (`scenario_soft_ceilings.cpp`)

Each BSP's design tag holds soft ceiling triangles in groups, under a tree
(key = group << 16 | triangle). The scenario switches groups on and off by
name. Group types (seen): 0 a push-back ceiling; 1 a soft kill (units only);
2 a slip surface (trigger distance 0.2). Flags (names inferred): ignore
bipeds, vehicles, the camera, huge vehicles.

The game queries them itself: triangles within a sphere (up to 256), a
contact normal by the same 3-plane clip as the ground (6.5), and pushing a
point out (the camera) with "sphere against triangle" (5): along the
triangle when the contact is steeper than 85 degrees, else along the
normal. Player bipeds not in a flying vehicle are checked each tick.

**The push-back** (`objectslibxbox/objects.cpp: object_update_soft_ceiling`,
seen). It acts on the object's ultimate parent, so a player in a vehicle
pushes the vehicle back. Not for objects with damage flag bit 2 (dead).

| | Biped | Anything else |
|---|---|---|
| push acceleration | 30 | 20 |
| damping of speed along the ceiling | 2 a second | 1 a second |
| damping of speed along the normal | 8 a second | 4 a second |
| query radius | 1 to 6 | 3 to 10 |

- The query sphere sits at the center of mass. Its radius is twice the
  distance to the tested point, or twice a tick's travel if more, held
  inside the range above; while already touching a ceiling it is the top
  of the range.
- When a push normal is found (and the opposite, "pull" side does not win
  by more triangles or less depth), the velocity gains normal x dt x
  acceleration x the depth into the ceiling. Then the part along the
  normal is times (1 - dt x normal damping) and the rest times
  (1 - dt x along damping). The result is **set** on the object.
- The object's physics flag 19 remembers "touching a ceiling" for the next
  tick.
- **Soft kill** (type 1): the first touch starts a clock. Touching again
  between 3 and 6 s after that start kills the unit (damage flag 64) and
  wakes it. After 6 s the clock starts again.
- **Slip** (type 2): a biped in ground mode is told it is in a slip volume
  (6.5).

The physics library is used here only for the tree query and the sphere
and triangle test, so Rukus needs a tree query over game-owned triangles,
or the game keeps its own.

## 11. Water (`water_physics.cpp`)

All game math, applied as changes of velocity at points (seen):

- Water is found by a tree query over the design tag's water volumes, each
  a convex set of planes. A sphere's share under water is
  clamp((depth / r + 1) / 2). The flow comes from the volume's direction
  and speed.
- Each body is 1 sphere, or 4 for a physics model body over 0.2 in size
  (sized by the model's `water_physics_bounds`).
- **Buoyancy:** up, by the share under water x dt x g over the object's
  water density and the sphere's share of the volume. The density is the
  object tag's `water_density` class looked up in the globals' water
  material (default 1000). **After 10 s in water the class rises one step
  every 3 s: objects slowly sink.**
- **Drag:** against the speed relative to the flow, (speed x k) ^ e x dt x
  the share x q.
- Updated every tick in water, else five times a second, staggered.

Rukus needs only "add velocity at a point" and the body's velocity at a
point for this.

## 12. Joints (`havok_component.cpp: create_constraint`, `build_constraints`, `build_motor_from_motor_reference`, `build_powered_chain_constraints`)

All seen:

| Kind | Tag values | Notes |
|---|---|---|
| hinge | two frames | axis = the frame's third column |
| limited hinge | frames, min and max angle (degrees), friction | the limits are negated; friction at least 0.01 (an edge may override); **may have a motor** |
| ragdoll | twist min and max, cone, plane min and max, friction | cone uses the larger of min and max; plane negated; friction at least 0.01; **twist, cone and plane motors** |
| ball and socket | two pivots | |
| stiff spring | two pivots, `spring_length` | |
| prismatic | frames, min and max, friction force | |

- A joint is skipped when its edge flag bit 2 is set, it is broken, both
  sides are fixed or keyframed, or it is part of a powered chain.
- A joint to the world clears the controlling body.
- **Motors** (new against Halo 2, which has none): a spring-damper (spring,
  damper, top force) or a position motor (top force, tau, damping, two
  recovery speeds). The game scales a motor's force between its min and
  max (`scale_constraint_motor`).
- **Powered chains**: three motors per link, the link's target turn set by
  the game each tick (`walker_physics.cpp`, `keyframe_powered_chain_link`).
  Walker legs (and so the mantis) use them.

## 13. Sleep (`havok_component.cpp: connect_to_havok_world`, `deactivator_update_in_local_space`)

- Every moving body gets the game's own deactivator. Its quick-motion
  thresholds are times the physics model's `deactivator_scale_a`, its
  slow-motion thresholds times `deactivator_scale_b`. (seen; the base
  thresholds are the library's, to measure)
- **The game vetoes sleep** when deactivation is switched off, when a
  biped that is not relaxed is airborne, or when the vehicle type asks
  (gear in, moving, throttle, hover). (seen)
- On a moving frame the thresholds are three times larger, and a body with
  no contacts never sleeps. The local frame's reference is turned using
  **the linear velocity** as axis and angle; the angular velocity is not
  used (seen; a shipped bug, to keep).
- Waking a body clears its counters and wakes its island.

## 14. Quirks with a source in the game code

Players love some of these; Rukus must make the same happen, not fix them.
The glitch list ([glitches.md](glitches.md)) gets a Halo 3 section from
this.

| # | Quirk | Where in the game code | Status |
|---|---|---|---|
| H3-1 | **Super bounces** (fewer in Halo 3 than Halo 2, by players' accounts) | ground mode never cancels speed the solver added (6.3): the change is capped at run acceleration x dt a tick, vertical not at all in the air; ground ignored for 0.16 s after a jump (6.5); a character may sink 0.2 x its size before being pushed out hard (2.3); the level is separate polygons with real seams (3.2), though welded; seam creases give tilted ground planes (6.5) | the game's side **confirmed**: nothing damps a push-out. That the push-out is the cause is a **hypothesis**, as for Halo 2; the push-out's speed by depth is to measure |
| H3-2 | **Ghost ramp launches** | Ghost trick button at speed: lift 3.6 x mass x speed fraction and nose-up torque; once airborne, forward 1.8 and up 0.9 fading over 1 s (7.6) | **confirmed** |
| H3-3 | **Banshee flips and rolls** | trick selection and set roll and loop curves; gravity off and boost forced during the trick (7.6) | **confirmed** |
| H3-4 | **Chopper boost rams and launches** | boost writes velocity straight into the hull past mass and contacts (7.6) | mechanism **confirmed**; launches a **hypothesis** |
| H3-5 | **Vehicle flips shoving things** | flipping sets velocity and spin for up to 2 s, obstacles ignored (7.8) | mechanism **confirmed**; shoving a **hypothesis** |
| H3-6 | **Riding a vehicle and jumping off it carries you** | full point velocity of the support, spin included, after one tick (6.4); the jump raises up-speed and keeps the rest; a vehicle's velocity is not subtracted (6.6) | **confirmed** |
| H3-7 | **Warthog bounces and launches** | wheel springs are a sphere overlap with a linear law, not clamped at zero (7.3); stop damping off when not grounded; explosions push the hull, then the game's own forces act on top | **hypothesis** |
| H3-8 | **Vehicles launching what they drive over** | wheels push dynamic bodies under them with a squared term, mass held within 16 to 1, at most max(speed x 30, 8) a tick (7.3) | mechanism **confirmed**; launches a **hypothesis** |
| H3-9 | **Ghost and Mongoose popping at ledges** | hover rays are straight down in the world from root markers only; the response is compression squared (7.2) | **hypothesis** |
| H3-10 | **Warthogs and Scorpions that do not slide on slopes** | gravity along the ground scaled when more than half the wheels grip (7.5) | **confirmed** |
| H3-11 | **Sliding down steep or slip surfaces** | ground needs k over the minimum; slip surfaces raise the minimum above their own k (6.5); gravity only when the change is capped | **confirmed** |
| H3-12 | **Coyote time** (a jump just off a ledge) | 0.18 s x the reaction scale before falling starts (6.6) | **confirmed** |
| H3-13 | **Grenade jumps** | the blast aims at a point raised by 0.75 of the body's half height when it touches anything (so a player on the ground is pushed up as well as away); a living biped takes half the push, tilted up by 0.45, and a push over 1.4 forces the airborne state; the push is held so the speed along it is at most max(8, the push); after that, nothing in the air damps it (6.3, 9.3) | **confirmed** (the launch's size, to measure) |
| H3-14 | **Crouch jump height** | crouching in the air adds (standing - crouching height) x 30 x the change up before the step and takes it off after (6.2); the pill swaps at once while the feet stay put | mechanism **confirmed** (same as Halo 2); the gain to measure |
| H3-24 | **Teabag ragdolls** | a player on the ground crouching or standing up within 0.4 of a dead biped's marker forces the nearest corpse into a ragdoll, if one may be made (`biped_physics_update_crouch`) | **confirmed** |
| H3-25 | **Soft ceilings that bounce vehicles back** | the push acts on the ultimate parent at 20 x depth, with the velocity set (10) | **confirmed** |
| H3-26 | **No falling deaths in multiplayer** | falling damage skipped in game mode 2; absolute collision damage off for multiplayer bipeds (6.6, 9.2) | **confirmed** in code; that mode 2 is multiplayer is inferred |
| H3-15 | **Edge standing and ledge clipping** | the bottom sphere's edge contacts give tilted normals; two-plane creases; small slacks (0.025, 0.002) accept marginal edges (6.5) | **hypothesis** |
| H3-16 | **Lunge flying** | lunge at most 12 x dt more a tick; on leaving, held only to the start speed + 0.8 and + 0.3 up (6.7) | limits **confirmed** |
| H3-17 | **Crates do not bounce** | contact resting velocity set to the largest float; the game's own estimate uses no restitution (1.1) | **hypothesis** (to measure) |
| H3-18 | **Players pass through small crates; dead bodies pile through each other** | the group table (4.2) and the shared dead system group (4.1) | **confirmed** |
| H3-19 | **Machines crushing and deleting things** | keyframed overlap: damage at 0.125 s, deleted at 0.5 s (9.2) | **confirmed** |
| H3-20 | **Objects sinking in water over time** | the density class rises every 3 s after 10 s (11) | **confirmed** |
| H3-21 | **Snow and mud sinking by object kind** | five sink classes, each its own floor (3.3) | **confirmed** |
| H3-22 | **Spin from a push scales with mass, not inertia** | angular "acceleration" is applied as mass x the value (`havok.cpp: havok_object_apply_acceleration`) | **confirmed**; what players see, to measure |
| H3-23 | **Sleeping on moving frames** | the local-frame deactivator uses linear velocity as the turn (13) | **confirmed**; effect to measure |

Shipped code oddities that change only sound or AI (cos 45 in radians in
impacts; the dead downhill blend; the always-down ground probe) are kept
as they are too.

## 15. Halo 2 against Halo 3

Where Halo 2 likely matches, by its page ([BEHAVIOR-H2.md](BEHAVIOR-H2.md))
against this one:

| | Halo 2 | Halo 3 |
|---|---|---|
| gravity added by the game, 4.1712594 | yes | yes |
| speed caps 100 wu/s, 50 rad/s before each step | yes | yes |
| collision tolerance 0.0328 | yes | yes |
| world bounds + 64 wu | the level's | fixed, 2000 |
| level as separate convex polygons | yes | yes, welded |
| friction combined by sqrt of product, living biped friction 0 | yes | yes; restitution too, and the game rewrites both each step |
| player a non-turning pill moved by velocity | yes | yes |
| jump raises up-speed to the tag's; ground ignored 0.16 s after | yes | yes |
| ground found from contacts after the step | by depth window | by a 3-plane clip and a composite plane |
| phantoms' law | yes | the same law, more flags |
| vehicle model in game code, hull set by velocity | yes | yes; wheels are a batched sphere query, Ghost and Banshee tricks |
| joints | six kinds, no motors | the same six, with motors and powered chains |
| ragdolls | sphere until let go, max 3 live | sphere set grows; physics model when relaxed (limit not read) |
| bullets and grenades in physics | no | not as bodies (inferred) |
| soft surfaces (sinking) | not described | five sink classes |
| collision damage from the solver's impulse | yes | from the game's own estimate |
| damage push on a living biped | half, lifted 0.15 | half, tilted up 0.45, capped at max(8, the push) along it |
| crouching in the air moves the feet | yes | yes |

## 16. What Rukus is missing for Halo 3

Against `include/rukus.h` (version 0.2) and what the game's ports call
today. Today a Halo 3 level in Chupathingy runs on the Halo 2 engine: its
crates have their own small solver (not Rukus), its vehicles can ride the
Halo 2 Rukus hulls, and its players and water are game code with Halo 3
rules on top. None of the Halo 3 behavior above runs on Rukus yet.

Ranked by what players would feel first:

1. **Contacts after the step, per body.** The character's ground (6.5), the
   rider's support (6.4), impacts (9.1) and collision damage (9.2) all read
   a body's list of contacts: point, normal, the surface's own normal,
   distance, the other body and its part, the level's surface material and
   flags. Rukus gives a callback during the step with one point and no
   surface data, and no "removed" event.
2. **How overlap is pushed out, per body.** An allowed depth per body (2.3)
   and the quality classes (critical, character, debris). This decides
   super bounces and how stuck things come free. Rukus has one world
   setting for the solver and nothing per body.
3. **Shape queries.** "Does this shape overlap anything" with a filter
   (un-crouch, dead spheres, spawns), the batched sphere query for wheels,
   a ray that returns the normal, the body, the part and the surface flags,
   a ray limited to a box, a free-spot search, a convex distance, sphere
   against triangle. Rukus has a ray that returns a fraction only.
4. **The filter.** 25 groups (Rukus has 16 layers), a system group per
   object (own bodies and all dead bipeds never meet), a group override per
   shape part, and a callback that sees the shape key: soft-sink classes,
   switched-off surfaces, phantom size and type rules (4.3).
5. **The level as Halo 3 builds it.** Per-surface keys that carry the
   surface index, material and flags (slip, conveyor, breakable, physics
   only, climbable); surfaces switched off at run time (broken glass, BSP
   seams) with the bodies there woken; instanced geometry as placed pieces
   with their own trees; the five soft-sink copies. Rukus's mesh has no
   data per triangle and cannot change after it is made.
6. **Contact changes each step.** Rewriting a contact's friction and
   restitution every solver pass (2.6) works through the callback today,
   but Rukus also needs: no bounce from restitution when Halo 3's resting
   rule asks (1.1), contacts kept between steps with a "removed" event,
   and the option to turn a contact off.
7. **Phantoms.** Volumes with enter and leave events, or an overlap list
   per tick, for lifts, man cannons and vehicle volumes (8). None in Rukus.
8. **Motors and powered chains.** Spring-damper and position motors on
   limited hinges and ragdoll joints, scaled each tick, and chains whose
   link targets the game sets (walkers, mantis). Rukus's joints have
   friction but no motors.
9. **Sleep the game controls.** Per-body threshold scales (two, quick and
   slow), a veto callback (airborne bipeds, vehicles with input), island
   membership and size for culling (1.5) and "islands of players only".
   Rukus has one world sleep speed and time.
10. **Body reads and writes the game uses.** Velocity at a point;
    pre-step velocity; inverse inertia and center of mass reads; "add
    velocity at a point"; infinite inertia (no turning) by flag; a hard
    keyframe to a pose in one tick; a per-body top spin (Rukus has top
    speed only); the body past the world's bounds as an event. Several of
    these are near what `rukus_body_drive` and `rukus_body_add_impulse`
    do, but not the same.

Also needed, lower: the contact callback delay; 60 contacts kept per body;
the world's continuous mode with an expected top speed; a stable order for
the same results on host and client.

## 17. Slope limits

The character definition holds the slope angles (`maximum_slope_angle`,
downhill and uphill falloff and cutoff angles, radians) and, beside them,
the cosine limits the ground code compares against (`minimum_normal_k`,
`downhill_k0`, `_k1`, `uphill_k0`, `_k1`;
`include/physics/character_physics_definition_types.h`). **Nothing in the
retail game writes the `_k` fields**: no unit sets them, so the tag tools
computed them when the maps were built and they ship in the map. Rukus and
the port should read them from the map, not work them out. That each is
the cosine of its angle is inferred; to check against the map's values.
The angle itself is read at run time only by the foot placement, which
holds the ground normal inside a cone of `maximum_slope_angle`
(`bipeds.cpp`).
