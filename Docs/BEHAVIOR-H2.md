# Halo 2: the behavior Rukus has to match

Halo 2 moves its crates, vehicles, bodies and players with a licensed
physics library. Rukus replaces that library with open code. This page
says what the replacement has to do: what the game asks of its physics
each tick, which numbers in the game's files feed it, and which behaviors
count, each with a way to measure it.

Rukus holds none of the original library's code, and this page describes
none of its insides. What is here comes from four places only:

- **the game's own code** around the library: what it passes in, what it
  reads back and when (read from the community decompilation of the Xbox
  game, game code only);
- **the game's files**: the physics data in the tags, read from the Xbox
  maps and from the Master Chief Collection's maps;
- **measurement**: the original game run on the Xbox (in an emulator) and
  in the Master Chief Collection, watched and timed;
- **public papers** on rigid body simulation.

Where the library's own answer matters (how hard it pushes two
overlapping shapes apart, when it lets a body sleep), this page says
"to measure" and how. Nothing is assumed from the library's code.

Every value is marked: **seen** (in the game's code or files),
**inferred** (fits what was seen, not confirmed), **to measure**.

Units: world units (wu), kilograms, seconds, 30 ticks a second. The games
built on Rukus take 1 wu = 3.048 m when they hand lengths to it.

## 1. The game's side of the physics

### 1.1 One world for each level piece

- The world is made when a structure BSP loads and thrown away when it is
  left. Rigid bodies are not saved in a saved game: they are made again
  from the objects. (seen)
- The world's own gravity is zero. The game adds gravity itself, to each
  body, as a change of velocity each tick (1.5). (seen)
- One step a tick, 1/30 s. The game runs no smaller steps of its own;
  whether the library splits the step inside is **to measure** (a fast
  small body against a thin wall). (seen)
- Collision tolerance 0.0328 wu (0.1 m at the game's 0.328 wu to the
  metre). The game uses the same number as its own margin all over:
  shrinking a test capsule, waking neighbours, offsetting an impact
  point. (seen)
- Other numbers the game hands over when it makes the world: two solver
  values 0.6 and 1.0, a count of 8, a distance of -0.00984 wu, a factor
  0.995. Their meaning is **inferred** at best (stiffness and damping of
  the correction, iterations, allowed overlap); what they do is **to
  measure** (section 4, "overlap").
- The world's bounds are the level's, 64 wu wider each way. Six large
  volumes sit outside the six faces; a body that enters one is handled as
  out of the world. (seen)
- Limits: 512 objects with bodies, 850 bodies in the world (at 850 the
  game removes bodies until 846 are left, sleeping ones and expendable
  crates first), and a group of touching bodies of more than 24 sheds one.
  (seen)

### 1.2 Who meets whom

Each body carries a layer and a group. The group is its object, so the
bodies of one object can be told apart from another's. Everything meets
everything except the pairs below. (seen; that the listed pairs are the
ones switched off is inferred, and no other reading fits)

| Layer | Who |
|---|---|
| 1 | the level and any fixed body |
| 2 | a body flagged "meets the level only" in its tag |
| 3, 4, 5 | a crate, by its size: medium, small, huge |
| 6, 7, 8 | a machine: moving freely, "not with the level", moved by its animation |
| 9 | a living biped; a ragdoll's parts |
| 10, 11 | a dead biped; a dead biped come to rest |
| 12, 14 | a vehicle; a vehicle body "not with the level" |
| 15 | a creature |

Pairs that do not meet:

- small crates (4) with living bipeds, creatures and vehicles: by this
  table a small crate's body neither stops a player nor slows a Warthog
  (**to measure** in play: section 3.1);
- creatures with each other and with living bipeds;
- dead bipeds (10) with bipeds, creatures, vehicles and small and medium
  crates; a dead biped at rest (11) with everything but the level;
- "not with the level" bodies (7, 14) with the level; animated machines
  (8) with each other and with the level;
- "level only" bodies (2) with everything but the level and each other.

### 1.3 The level

- The level is one fixed body. Each collision surface of the structure is
  its own convex polygon with a rounding of 0.01 wu, made when something
  comes near; so are the surfaces of instanced geometry. (seen) **The
  seams between surfaces are real polygon edges to the collision test.**
  This matters for the super bounce (section 5).
- Scenery placed by the level is part of the same body, each piece with
  its physics model's shape (or its collision model's when it has none).
  Scenery never moves. (seen)
- A breakable surface is left out once broken, and everything touching it
  is woken, so a thing resting on glass falls when the glass goes. (seen)

### 1.4 Which objects have bodies

- Bipeds, vehicles, machines, crates and creatures. (seen)
- Weapons, equipment, grenades, projectiles and debris have none: the game
  moves them itself as points with its own collision tests. Rukus does
  not move them. (seen)
- A crate, a vehicle or a machine is built from its **physics model**
  (section 2): one body for each rigid body in the tag, with bodies joined
  by an unbroken rigid link merged into one. Breaking a part of the object
  (a damage section) builds the bodies again without that link, and the
  pieces come apart. (seen)
- A machine's bodies follow its animation: each tick the game asks for
  the pose its node has and the body is taken there within the step,
  pushing what it meets. (seen)
- An object that is not active (far from play) is in the world as a fixed
  body. (seen)

### 1.5 Each tick

In this order (seen):

1. **Objects update.** Bipeds choose their velocity (section 3.4),
   vehicles add their forces, lifts and holding volumes push what is in
   them (1.7), damage pushes what it struck (1.6).
2. For each object with a body awake: every body's speed is capped at
   **100 wu/s** and its spin at **50 radians a second**; then gravity is
   added to its velocity (g x 1/30 down), except on living bipeds, whose
   own code adds it.
3. **One world step.**
4. **Back to the objects.** The object's place and facing come from its
   main body; its other bodies place its nodes. An object none of whose
   bodies is awake is marked asleep and costs nothing.
5. **Late update.** Bipeds find their ground among the step's contacts
   and jump; hard contacts become collision damage (1.8); impact sounds
   and effects are chosen.

Gravity is not in any tag: Halo 2 sets 4.1712594 wu/s^2 in its code.
(Measured on the Xbox game: a standing jump leaves at 2.941 wu/s after its
first tick and loses 0.139 wu/s each tick.)

### 1.6 Pushes

Everything the game does to a body is a **change of velocity**, the same
whatever the body's mass. (seen)

- **Damage.** A blow pushes by the damage effect's *instantaneous
  acceleration* times the object's *acceleration scale*. Crates, vehicles,
  machines, bipeds and creatures ignore a push of 0.3 wu/s or less. A
  direct hit pushes along the shot, at the point struck, so the body turns
  as well. An explosion pushes away from its centre, lifted by 0.15, on
  every body of the object. The push is not scaled by the damage done.
  Melee and bullets have no other push than this.
- A push on a part of an object is scaled by the root's acceleration
  scale over the part's.
- A living biped takes half the push. Over 1.4 wu/s counts as a strong
  hit.
- Nothing in the game pushes a crate when a player walks into it: that
  is the solver's doing alone, the biped being a body like any other
  (3.4). Where two moving bodies' masses differ by more than 16 to 1, the
  game evens the contact out so the heavy one does not crush the light
  one. (seen)

### 1.7 Lifts and holding volumes ("phantoms")

A physics model may hold a volume that pushes what is inside it: a gravity
lift, the unseen volume that holds Midship's
platform up. The volume's *phantom type* (section 2.3) says how. For each
body inside, each tick, with `dt` = 1/30 (seen):

- A term acts only if both its acceleration and its top speed are set.
- **Centre:** toward the volume's marker. **Axis:** toward the line
  through the marker along its forward. **Direction:** along the marker's
  forward, without end (the lift's push).
- Each term changes the body's speed along its direction by at most
  `acceleration x dt` a tick, never past the term's top speed, and brakes
  so the body arrives at rest: within stopping distance the speed aimed at
  is `sqrt(2 x acceleration x dt x distance)`. With a *Hooke's law
  exponent* e the acceleration is first multiplied by `distance ^ e`.
  Inside the *dead radius* a term does nothing.
- Outside the dead radius the centre and axis terms also take away
  sideways speed, at most `acceleration x dt` a tick. This is what damps a
  swing.
- **Negates gravity:** the tick's gravity is given back, so the body
  hangs.
- **Alignment:** the same law on angles: the body is turned toward the
  alignment marker's frame, by the alignment acceleration, top speed and
  exponent.
- A type acts only on bodies whose size is between its smallest and
  largest size, and may ignore players, other bipeds, vehicles or dead
  bipeds.
- A machine's volumes act by its power: a lift switched off pushes
  nothing.

### 1.8 Contacts

For each pair of touching bodies the game is told when the contact
begins, each time the solver has worked on it, and when it ends. (seen)

- **Friction and restitution** are not the bodies': they are looked up
  for each side at the point touched (the level surface's material; the
  shape's own values, section 2.2; a living biped's friction is 0) and
  combined as **the square root of the product**, for both.
- A biped against a vehicle moving faster than 1 wu/s: no friction, full
  bounce, so a moving vehicle throws a player off instead of dragging
  them. (seen; which of the two values is which is inferred)
- The game keeps up to 28 contacts for an object, each with its point,
  normal, depth and the solver's impulse over the body's mass (a speed).
  Over 0.4 wu/s it is a **hard contact** and the object is looked at for
  collision damage.
- **Collision damage** uses the object's tag values: damage to itself
  when it hits something that cannot move, above a speed; damage from a
  moving object by that object's collision damage scale. The one who
  threw or drove the object is credited.
- **Conveyors:** a level surface may move (Elongation's belts,
  Colossus's). A body resting only on moving surfaces is carried at 2.5
  times the surface's speed (a biped or a ragdoll at 1 times) and is not
  let sleep; resting on both, it is pushed toward 0.6 of it.
- Sounds: a contact is a hit, a slide or a roll by its impulse and its
  speed along the surface, chosen by the pair of materials. No gameplay.

### 1.9 Sleep

- The library puts a body to sleep when it has been still; the game only
  says no in a few cases (on a conveyor, a biped still busy, a vehicle
  with input). The stillness thresholds are **to measure**. (seen)
- A physics model may scale them: two *deactivation scales*, for slow and
  for quick movement (Midship's platform: 0.05 and 0.05, twenty times
  harder to keep awake). (seen)
- Everything a level places starts asleep where it was placed. (seen)

### 1.10 Joints

Six kinds, each between two bodies or a body and the world (seen):

| Kind | Holds | Tag values |
|---|---|---|
| hinge | one axis free | the two frames |
| limited hinge | one axis, between two angles | the frames, smallest and largest angle, friction |
| ragdoll | a twist and two swings, each limited | twist, cone and plane angles, friction |
| ball and socket | a point | the two pivots |
| stiff spring | two points a length apart | the pivots, the length |
| prismatic | sliding along an axis | the frames, smallest and largest, friction |

- No joint is driven: nothing in Halo 2 has a motor. (seen)
- A joint breaks when its damage section is destroyed (the bodies are
  built again without it). (seen)
- A joint to the world is pinned where the body is when it is made. (seen)

### 1.11 Ragdolls

- A dead biped's body is one sphere until its death animation lets go;
  then, if fewer than three ragdolls are live, its physics model's bodies
  and joints take over. (seen)
- At the start each part is checked against the level along a ray from
  the biped's middle, and pulled back inside if a wall is between. (seen)
- The joints start loose: limits and friction 2 to 3 times the tag's
  (by the object), easing to the tag's over 1.25 s. (seen)
- A death by a blow pushes the parts by their distance from the body's
  middle along the blow, the struck part twice, with a random lift of
  0.75 to 1.5 wu/s. (seen)
- When every part sleeps, the ragdoll is frozen as it lies and becomes
  one sphere again. A strong hit wakes it into a ragdoll again. (seen)

### 1.12 Vehicles

The hull is one rigid body. Everything that makes it a vehicle is the
game's: the rays under an anti-gravity vehicle, the wheels' springs and
grip, engine and gears, the brake, turning over when on its back. Each is
a change of the hull's velocity before the step. Rukus gives the hull, its
contacts and rays against the world; the vehicle model stays game code.
(seen)

### 1.13 What the game asks the world

- Rays for a vehicle's wheels and hover points.
- "Does this shape overlap anything here" for a biped standing up from a
  crouch, a body placed after a teleport, a dead biped's sphere growing.
- The closest points between two objects, for an explosion's distance.
- Bullets, grenades, line of sight and a biped's probe for the ground do
  **not** go to the physics: they use the game's own collision tests.
  (seen)

### 1.14 Network

A crate or a vehicle is sent as one place, facing, velocity and spin for
the object (not for each body), with an "at rest" bit for items. The host
decides; a client snaps or blends by how far off it is. Rukus is stepped
by the machine that runs the game. (seen)

## 2. The tags that feed it

The physics model (`phmo`) is the same in the Xbox maps and the Master
Chief Collection's maps, field for field, but every element that holds a
shape is larger in the Collection's (the header in front of each shape is
16 bytes on the Xbox and 32 in the Collection). A reader written for one
reads garbage from the other. Of 173 physics models shared by twelve
multiplayer maps, 160 are equal in every value and 13 differ in the sixth
digit of a number.

### 2.1 Rigid bodies

Element 0x90 bytes (Xbox), 0xA0 (Collection).

| Field | Xbox | Collection | Notes |
|---|---|---|---|
| node | 0x00 | 0x00 | the body sits on this node of the model; its shapes and centre of mass are in the node's frame |
| region, permutation | 0x02, 0x04 | same | only the bodies of the permutation shown are made |
| flags | 0x18 | same | "does not meet its own object", "meets the level only", and more |
| motion type | 0x1A | same | 0..3 moving (the four differ in how the inertia is treated), 4 moved by animation, 5 fixed |
| size | 0x1E | same | 1 to 6; the crate's layer and which volumes act on it |
| inertia tensor scale | 0x20 | same | 1.4 on the Warthog and the Ghost |
| linear, angular damping | 0x24, 0x28 | same | 0 and 0.05 on most |
| shape type, index | 0x38, 0x3A | same | 0 sphere, 1 pill, 2 box, 4 polyhedron, 6 phantom, 14 list, 15 a tree over a list |
| mass | 0x3C | 0x40 | kg |
| centre of mass | 0x40 | 0x50 | in the node's frame |
| inertia tensor | 0x50 | 0x60 | three rows, kg wu^2 |

The root holds the mass of all bodies of all permutations at 0x04 (the
Ghost: 1526 kg, though the hull in play is 907 kg) and the two
deactivation scales.

### 2.2 Shapes

Every shape starts with: name, material, relative mass scale, **friction
(0x0C), restitution (0x10)**, volume, mass, phantom index. The friction
and restitution equal the shape's global material's; the mass is the
volume times that material's density.

| Shape | Xbox | Collection | Values |
|---|---|---|---|
| sphere | 0x80 | 0xA0 | radius 0x2C / 0x38, centre 0x70 / 0x90 |
| pill | 0x50 | 0x60 | radius 0x2C / 0x38, bottom 0x30 / 0x40, top 0x40 / 0x50 |
| box | 0x90 | 0xB0 | half extents 0x30 / 0x40, rotation and centre 0x50 / 0x70 |
| polyhedron | 0x100 | 0x120 | vertices four to a block, planes; a rounding radius (0 in every one seen) |
| list | 0x38 | 0x68 | up to four children inside, more in the list shapes block (8 / 16 bytes each) |
| tree over a list | 0x14 | 0x28 | the child's type and index at 0x0C / 0x18 |
| phantom | 0x20 | 0x40 | the child's type and index at 0x0C / 0x18 |

### 2.3 Phantom types (0x68 bytes, the same in both)

Flags (negates gravity, ignores players, ignores other bipeds, ...),
smallest and largest size, marker and alignment marker, Hooke's law
exponent, dead radius, then acceleration and top speed for centre, axis
and direction, then the alignment's exponent, acceleration and top speed
(radians).

### 2.4 Joints (the same in both)

Each: node a, node b (-1 the world), and for each side forward, left, up
and position. Then: a ragdoll's twist, cone and plane angles and friction
torque (0x94 bytes, root block 0xB8); a limited hinge's friction and two
angles (0x84, block 0xE8); a ball and socket has nothing more (0x78, block
0xF0). Angles are in degrees.

### 2.5 Other tags

- **Object:** acceleration scale (0x14), and the collision damage
  speeds and amounts.
- **Biped:** standing and crouching height, radius, mass, the living and
  dead materials, two pills (standing, crouching) and three spheres for
  the dead, the steepest slope, the jump velocity, the landing speeds.
- **Vehicle:** its kind, ground friction and depth, anti-gravity points,
  friction points (wheels), engine and gears.
- **Damage effect:** instantaneous acceleration, radius.
- **Globals:** each material's friction, restitution and density.
- **Structure:** conveyor surfaces.

### 2.6 Real values

The same in both kinds of map.

| Object | Mass kg | Shape | Friction, restitution | Acceleration scale | Notes |
|---|---|---|---|---|---|
| Fusion coil | 186.1 | cylinder of 16 vertices, radius 0.139, height 0.45 | 0.9, 0.6 | 3 | inertia 4.09, 4.09, 1.89; spin damping 0.05; its blast pushes by 4 |
| 55 gallon drum | 186.1 | the same cylinder | 0.9, 0.6 | 2 | motion type 3 |
| Packing crate | 592.3 | box, 0.225 half each way | 0.9, 0.6 | 1.5 | |
| Lockout's power module | 318.6 | polyhedron of 16 vertices | 0.9, 0.6 | 1 | |
| Midship's platform | 600 | five boxes and three polyhedra | 0.9, 0.6 (the walkway 0.2, 0.8) | 0.75 | on a node 1.08 under its root; spin damping 0.3; deactivation 0.05 |
| Warthog hull | 3794 | polyhedron of 20 vertices | 0.9, 0.6 | 0.75 | inertia scale 1.4; bumper on a limited hinge, -20 to 20 degrees |
| Ghost hull | 907 | two polyhedra | 0.9, 0.6 | 1 | three anti-gravity points |
| Spartan, ragdoll | 200 | nine pills and a box (the pelvis, 86 kg) | 0.8, 0.4 | | five ragdoll joints, four limited hinges (knee -80 to 7.5, elbow -70 to 25), friction 0.25 |
| Spartan, alive | 125 | pill: radius 0.175, 0.725 tall, 0.5 crouched | 0 friction | | jump 3.08 wu/s; steepest slope 50 degrees |

Midship's platform has no joint and no volume of its own. A second,
unseen crate placed above it holds it: a fixed pill of radius 6 whose
phantom type negates gravity, acts only on bodies of size 6 (the
platform's), ignores players and bipeds, pulls toward its marker (centre
acceleration 8, top speed 10) and turns the platform level (alignment
exponent 1, acceleration 34.9, top speed 22.3).

## 3. What must match, and how each is measured

A measurement is taken the same way on the original and on Rukus: the same
map, the same object, the same blow at the same tick, and the object's
place read each tick. On the Xbox game the place is read from the emulator;
in the Collection from a recording against the level's known geometry.

### 3.1 Loose props

| Behavior | Measure |
|---|---|
| A frag beside a drum throws it at 2.25 x 2 = 4.5 wu/s, a coil at 6.75, a packing crate at 3.4; a bullet whose push is 0.3 or less moves nothing | the speed on the first tick after the blast |
| A drum struck high tips over, rolls on its side and stops; a crate slides and stops without rolling | the distance travelled and the ticks until it sleeps, from a set blow on flat ground |
| It rests where it stops: no creeping, no jitter, and sleeps | place at 1 s and 10 s after it stops |
| A drum on a slope rolls down; a crate stays up to the slope its friction 0.9 holds | the steepest slope each stays on |
| Bounce: restitution 0.6 against a level surface's material | the height of the first bounce from a 2 wu drop |
| A player cannot push a 592 kg crate fast, and walks through a small crate | walking speed against each for 2 s |
| A Warthog throws drums and tires, and is not slowed by small crates | the hull's speed before and after |
| A fusion coil thrown hard enough explodes (collision damage) | the lowest speed into a wall that sets it off |
| Props stacked or leaning settle and sleep | three drums stacked, 10 s |

### 3.2 Midship's platform

| Behavior | Measure |
|---|---|
| Untouched, it hangs where the level put it, asleep | its place for 30 s |
| A grenade under it makes it dip, tilt and swing, and it comes back level to the same place | height, tilt, the time between swings and the ticks until it sleeps |
| A player landing on it makes it dip; standing on it, it holds them | the dip for a jump from the upper ring |
| It never falls to the floor, whatever hits it | rockets from below |

### 3.3 Joints and ragdolls

| Behavior | Measure |
|---|---|
| A hanging light swings on its ball and dies down | the time of a swing and the swings until still, from a shot |
| The Warthog's bumper flaps inside 20 degrees | the angle over a jump |
| A ragdoll falls loose and stiffens over 1.25 s; at most three at once | video, frame by frame, of a death on stairs |
| A ragdoll comes to rest and stays; a rocket beside it throws it again | place at rest; speed after the blast |

### 3.4 Players

A living biped is a real moving body in the world: a pill that cannot
turn, with no friction, the mass in its tag. Each tick the game reads the
body's velocity as the step left it, changes it, and the step moves the
body. It does not sweep the pill ahead to find a wall: the solver stops
it. (seen)

- **In the air:** sideways speed moves toward the stick by the airborne
  acceleration; the fall gains g each tick. **Nothing else limits the
  speed up or down** but the cap of 100 wu/s.
- **On the ground:** speed toward the stick along the ground, by the walk
  acceleration; then the body is pressed into the ground by 0.234 wu/s
  each tick so it follows slopes down.
- **The ground** is chosen after the step from the contacts: a contact
  counts only if it is at the pill's bottom sphere, between 0.1 inside and
  0.2 outside it (0.1 outside when in the air), and the surface is not
  steeper than the tag's slope. A contact deeper than 0.1 is not ground.
- **A jump** sets the speed up to at least the tag's jump velocity (it
  does not add), and contacts are ignored for 0.16 s after.
- **Crouching** swaps the body for the crouched pill and back: the body
  is taken out and made again. Standing up is allowed when a pill 0.034 wu
  thinner than the standing one fits, so the real one may start a little
  inside the level.
- **In the air, crouching moves the feet, not the head:** while the
  crouch is changing, (standing height - crouching height) x 30 x the
  change is added to the speed up before the step and taken away after it.
- **Landing** is soft or hard by the speed into the ground and the tag's
  landing speeds; falling damage starts at the globals' speed.

| Behavior | Measure |
|---|---|
| Jump height 1.086 wu standing; the same each time | the apex over 20 jumps (done on the Xbox game) |
| Walking into a wall stops without sticking or climbing | speed along a wall at 45 degrees |
| Standing on a moving Warthog or the platform carries the player | drift over 10 s |
| Stairs and small steps are walked up without a jump | the tallest step climbed |

## 4. Overlap: the answers only measuring gives

These decide the feel and the glitches, and none can be read from the
game's side:

| Question | How to measure |
|---|---|
| How fast two overlapping bodies are pushed apart, by depth | place a drum a known depth into the floor (a script can), read its speed on the next ticks, for depths from 0.01 to 0.3 wu |
| The same for a player's pill in the level | stand up under a low edge, read the speed |
| How deep a body sinks at rest (the allowed overlap) | a crate at rest: its height over the floor |
| The stillness that lets a body sleep | a drum rolling to a stop: the speed on its last awake tick |
| Whether the step is split for fast bodies | a drum thrown at a thin wall at rising speeds |
| What a seam between two level surfaces gives as a normal | a drum dropped on a seam, the direction it leaves |

Until these are measured Rukus uses its own solver's defaults, and each
title's numbers go in that title's profile when they are known.

### 4.1 The bench

The Xbox game, run in [xemu](https://xemu.app) from your own disc, watched
from outside with a debugger. Nothing in the game is changed on disk, and
the physics library is treated as a closed box: values are found by what
they hold, read each tick, and sometimes written. Its code is not read.

- **Game:** the NTSC disc, first with no title update (the bounce is in
  every Xbox version). Write the game's version and xemu's version at the
  top of every result file.
- **Start xemu** with its debugger open, on this machine only: `xemu -s`
  (xemu takes QEMU's options; `-s` is the GDB server on port 1234). Add
  `-monitor stdio` for QEMU's monitor in the terminal.
- **Snapshots:** every run starts from a saved state (xemu's snapshots, or
  `savevm name` / `loadvm name` on the monitor), so a run can be repeated
  and compared tick for tick. One snapshot per starting point below.
- **One sample a tick:** the game runs 30 ticks a second. Put a write
  watchpoint on the game's tick counter (`watch *(int *)ADDRESS` in GDB);
  each time it stops, read the values and continue. A small GDB Python
  script does this and writes one CSV line a tick. Reading on a timer
  instead gives torn and doubled samples; do not.
- **Results:** one CSV per run in `Docs/measurements/h2/`, named
  `<run>-<map>-<n>.csv`, the columns given for each run below, lengths in
  world units, speeds in world units a second (the game stores a tick's
  worth: times 30). The addresses found stay in the bench's own notes, not
  in this repository.

### 4.2 Finding the values

All by the values themselves, with the game stopped. To search, write a
range of the game's memory to a file: `dump binary memory FILE START END`
in GDB, or `memsave` on the monitor.

1. **The tick counter:** a 32-bit count that goes up by 30 a second in a
   game and stands still while the game is paused from its menu. Three
   saves a second apart leave few candidates; the watchpoint confirms it
   (one stop a tick, never two).
2. **The object table and the players table:** the game keeps its tables
   as named arrays, each under a header that starts with its name as text
   (`object`, `players`) and carries the element size, the count, and a
   pointer to the first element. Search for the names.
3. **The player's object:** the player's entry in the players table holds
   the handle of its unit; the object table's entry for that handle points
   at the object. In it, find the **position** (three floats that match
   where the player stands: walk to a wall along one axis and see one
   change) and the **velocity** beside it (zero at rest; the third goes to
   the jump speed on the tick of a jump and falls by gravity / 30 each
   tick after).
4. **In the air or not, and the crouch:** one byte or bit in the same
   object that changes on the tick of a jump and back on landing, and a
   float that runs 0 to 1 as the crouch goes down. Find each with two
   saves that differ only in that.
5. **The body's own copy:** a moving object's position is held a second
   time by the physics library, in metres or world units (check which) at
   the body's centre of mass. Search for the object's position plus the
   offset to its centre of mass; the copy that keeps changing on the same
   ticks is it, with the turn (four floats of length 1) and the two
   velocities near it. A written position must be written to both copies.
6. **A prop:** the same, from the object table: pick the object whose
   position matches the prop walked up to.

Check each address across a level reload before trusting it: the tables
are made at the same place every time, the objects inside them are not.

### 4.3 The runs

Depths are 0.01, 0.02, 0.05, 0.1, 0.2 and 0.3 wu unless a run says
otherwise. Every run three times from its snapshot; if the three differ,
note it and run ten.

**A. A prop pushed out of the floor.** A small loose crate or drum at rest
in the middle of a large flat polygon, far from any seam. Stop; lower the
written height by the depth (both copies), zero both velocities; continue
for 60 ticks. Columns: `tick, z, vz, awake`. Read from it: the speed up on
the first ticks for each depth (is it depth times a constant, capped, or a
fixed speed), the tick it stops rising, and how far over its rest height
it ends.

**B. The player pushed out of the floor.** The same with the standing
player, not moving, at four spots: (1) the middle of a flat polygon, (2) a
seam between two polygons in one plane, (3) a ridge or valley seam where
two polygons meet at an angle, (4) a point where three or more polygons
meet. Columns: `tick, x, y, z, vx, vy, vz, in_air, crouch`. Read from it:
the same as A, and for 2 to 4 whether the speed is larger than at 1 for
the same depth and whether it leans sideways. This is the number the
bounce most likely comes from.

**C. Rest depth.** A crate and the player at rest on flat floor: the
height of the bottom over the floor's plane, 30 ticks each. Columns:
`tick, z`. The floor's height comes from the level file.

**D. Falling asleep.** A drum knocked over by a melee hit, left to roll to
a stop. Columns: `tick, x, y, z, vx, vy, vz, wx, wy, wz`. Read from it:
the speeds on the last tick anything changes, and how many ticks they
stayed under that before.

**E. Fast bodies and thin walls.** A drum 2 wu from a thin wall (a
railing panel or a door leaf of known thickness). Stop; write its speed
toward the wall as 5, 10, 20, 40 and 80 wu a second; continue for 30
ticks. Columns: `tick, x, y, z, vx, vy, vz`. Read from it: the speed at
which it first passes through, if any.

**F. A seam's normal.** A drum or ball written 1 wu over a ridge seam, at
rest, at five places across the seam (0.02 and 0.01 to each side, and on
it). Columns as E. Read from it: the direction it leaves on the tick after
it touches, against each polygon's own normal.

**G. What the set-up leaves behind.** Two snapshots at the same spot on
Lockout, standing still in the open: one fresh, one after the set-up
(crouch-walk under the low edge, let go of crouch there, walk back out).
For each, save the whole player object, the player's entry in the players
table, and the body's copy. Compare the two saves byte for byte. What
differs, beyond the position's last digits, is what the set-up left.

**H. The landing.** From each of G's two snapshots: write the player 3 wu
over a known bounce seam, at rest, and let go; then the same over the
middle of a flat polygon. 90 ticks. Columns as B. Read from it: the speed
up on the tick after the first contact, the deepest the pill got (the
lowest z against the floor's height), and whether `in_air` ever cleared.
A bounce is a speed up above the jump's. Four cases: set-up or not, seam
or not.

**I. Height and bounce.** Run H with the set-up on the seam from 1, 2, 3,
5 and 8 wu. Read from it: speed up against speed down at contact.

### 4.4 What the numbers become

| From | Goes to |
|---|---|
| A, B | the push-out rule of the title's profile: speed by depth, for a body and for the player's pill |
| C | the allowed overlap |
| D | the sleep speeds and time |
| E | whether fast bodies are swept, and from what speed |
| F | how a seam's contact normal is chosen |
| G, H, I | the super bounce test's pass numbers in [glitches.md](glitches.md), and whether the cause is the one inferred in section 5 |

A profile changes only what was measured. Everything else stays the
engine's.

## 5. The glitches

The list, with a test for each, is in [glitches.md](glitches.md). The best
known one is the **super bounce**. As players describe it: crouch-walk
under a low edge and let go of crouch there, so the Spartan stays pressed
under it; from then on, landing from a height on a seam between two of the
level's polygons (or where seams cross) throws the player far up. A miss
does not undo the set-up. It works on the Xbox game only: the later PC
version and the Master Chief Collection do not do it.

What the game's side shows about it:

1. A player's speed next tick starts from what the step left in the body,
   whatever the solver did to it.
2. In the air the speed up is never limited or damped.
3. A player stays "in the air" until a contact is accepted as ground, and
   a contact deeper than 0.1 wu is not accepted. So a player pushed out of
   deep overlap keeps the push.
4. Crouching makes the body again, and standing up may start it inside
   the level by up to 0.034 wu, more at a seam where two surfaces meet at
   an angle.
5. In the air, the crouch's change of height is added to the speed before
   the step and taken away after, whatever happened between.
6. The level is separate polygons with real edges; at a seam the normal
   the solver sees need not be either surface's.

So the bounce is most likely the solver pushing an overlapping pill out at
a seam, at a speed that grows with the depth, kept by 1 to 3. That is
**inferred**. The set-up under a low edge fits 4 (standing up where the
standing pill does not quite fit); what it leaves behind that lasts until
the landing is not found yet and is the first thing to measure. The
numbers (which depth, which speed) are the first rows of section 4, and
the tests in glitches.md are the check.

## 6. Where Rukus stands

| | Now |
|---|---|
| Rigid bodies with the tag's shapes, mass, centre of mass, inertia, damping | in, through the C interface |
| Friction and restitution per shape, combined by the square root of the product | in (the contact callback) |
| The level as a mesh of its collision surfaces | in. Polygons given their own vertices keep real seams between them; a body made with edge removal does not feel them, one made without does |
| What a contact tells the game | the point, the normal, the closing speed and the depth |
| Joints outside a ragdoll (hinge, limited hinge, ball, swing-twist, spring, slider) | in |
| Ragdoll rigs | in |
| Lifts and holding volumes | the game's code, on the body's velocity |
| Layers and the pairs that do not meet | 16 layers with a mask each; Halo 2's table is the game's to fill |
| Halo 2's own overlap response, sleep thresholds, seams | to measure, then a per-title profile |
| The player as a body in the world | a pill beside the game's own player, for measuring (it does not move the player yet): the push-out rule comes first, section 4 |
