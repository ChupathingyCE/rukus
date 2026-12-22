/*
h2_glitches.c: the Halo 2 entries of Docs/glitches.md that can be set up in
Rukus alone, each with the numbers of the game's files (Docs/BEHAVIOR-H2.md).
Lengths in metres: a world unit of the game is 3.048 m. Z is up, 30 ticks a
second. The player's gravity is added to its velocity by the caller, as the
game does; the props fall by the world's.

An entry the engine does not reproduce yet is measured and printed, not
failed: the checks are what must hold either way.

SPDX-FileCopyrightText: 2026 Milenko x Horrible Dev
SPDX-License-Identifier: MIT
*/

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#include "rukus.h"

#define WU 3.048f
#define TICK (1.f / 30.f)
#define GRAVITY (4.1712594f * WU)

static int failures = 0;

#define CHECK(condition, ...) \
	do \
	{ \
		if (!(condition)) \
		{ \
			printf("FAIL %s:%d: ", __FILE__, __LINE__); \
			printf(__VA_ARGS__); \
			printf("\n"); \
			failures++; \
		} \
	} while (0)

enum
{
	LAYER_LEVEL = 0,
	LAYER_MOVING = 1,
};

/* the game's rule: both from the two sides, the square root of the product */
static void on_contact(void *context, struct rukus_contact const *contact, float *friction, float *restitution)
{
	(void)context;
	*friction = sqrtf(contact->a.friction * contact->b.friction);
	*restitution = sqrtf(contact->a.restitution * contact->b.restitution);
}

static rukus_world *world_new(float gravity)
{
	struct rukus_world_desc desc;

	rukus_world_desc_init(&desc);
	desc.max_bodies = 64;
	desc.gravity[2] = -gravity;
	desc.collides[LAYER_LEVEL] = 1 << LAYER_MOVING;
	desc.collides[LAYER_MOVING] = (1 << LAYER_LEVEL) | (1 << LAYER_MOVING);
	desc.broad[LAYER_MOVING] = 1;
	desc.contact = on_contact;
	return rukus_world_create(&desc);
}

/* a slab of the level: its top face at z 0 along the edge x 0, falling away
from it by slope (rise over run), on the side given (-1 or 1) */
static void slab(rukus_world *world, float side, float slope, float friction, float restitution)
{
	float half[3] = { 60.f, 60.f, 5.f }, axis[3] = { 0, 1, 0 }, turn[4], at[3];
	float angle = side * atanf(slope);
	rukus_shape *box = rukus_shape_box(half, 0.f, NULL);
	struct rukus_body_desc desc;

	rukus_quat_rotation(axis, angle, turn);
	/* the top face's edge at x 0 stays at z 0 */
	at[0] = side * (60.f * cosf(angle)) + 5.f * sinf(angle);
	at[1] = 0.f;
	at[2] = -side * 60.f * sinf(angle) - 5.f * cosf(angle);
	rukus_body_desc_init(&desc);
	desc.shape = box;
	desc.layer = LAYER_LEVEL;
	desc.friction = friction;
	desc.restitution = restitution;
	desc.position[0] = at[0];
	desc.position[1] = at[1];
	desc.position[2] = at[2];
	desc.rotation[0] = turn[0];
	desc.rotation[1] = turn[1];
	desc.rotation[2] = turn[2];
	desc.rotation[3] = turn[3];
	CHECK(rukus_body_create(world, &desc) >= 0, "slab");
	rukus_shape_release(box);
}


/* H2-1, H2-2: a standing Spartan's pill (radius 0.175, 0.725 tall, 125 kg, no
friction, never turns) started depth world units inside the level at a seam,
or landing on it at speed. The most it rises above where it stands at rest,
in world units */
static float pill_rise(float slope, float depth, float fall_speed)
{
	rukus_world *world = world_new(0.f);
	float radius = 0.175f * WU, height = 0.725f * WU;
	rukus_shape *capsule, *standing;
	float axis[3] = { 1, 0, 0 }, turn[4], none[3] = { 0, 0, 0 };
	struct rukus_body_desc desc;
	float position[3], rotation[4], velocity[3] = { 0, 0, 0 }, fall[3] = { 0, 0, -GRAVITY * TICK }, highest;
	int pill, i;

	slab(world, -1.f, slope, 1.f, 0.f);
	slab(world, 1.f, slope, 1.f, 0.f);
	capsule = rukus_shape_capsule(height * 0.5f - radius, radius, NULL);
	rukus_quat_rotation(axis, 1.5707963f, turn);
	standing = rukus_shape_transformed(capsule, none, turn);
	rukus_shape_release(capsule);
	rukus_body_desc_init(&desc);
	desc.shape = standing;
	desc.motion = RUKUS_DYNAMIC;
	desc.layer = LAYER_MOVING;
	desc.flags = RUKUS_BODY_START_ACTIVE | RUKUS_BODY_NEVER_SLEEP;
	desc.friction = 0.f;
	desc.restitution = 0.f;
	desc.mass_mode = RUKUS_MASS_AND_INERTIA_GIVEN;
	desc.mass = 125.f;
	desc.inertia[0] = desc.inertia[4] = desc.inertia[8] = 1.e9f;
	desc.position[2] = height * 0.5f - depth * WU;
	pill = rukus_body_create(world, &desc);
	rukus_shape_release(standing);
	CHECK(pill >= 0, "pill");
	velocity[2] = -fall_speed * WU;
	rukus_body_set_velocity(world, pill, velocity, none);
	highest = -1.e9f;
	for (i = 0; i < 90; i++)
	{
		rukus_body_add_velocity(world, pill, fall);
		rukus_world_step(world, TICK, 1);
		rukus_body_get_transform(world, pill, position, rotation);
		CHECK(isfinite(position[2]), "pill place");
		if (i > 0 && position[2] > highest)
			highest = position[2];
	}
	rukus_world_destroy(world);
	return (highest - height * 0.5f) / WU;
}

static void super_bounce(void)
{
	static float const depths[] = { 0.f, 0.01f, 0.034f, 0.05f, 0.1f, 0.2f };
	static float const speeds[] = { 2.f, 4.f, 8.f };
	/* a standing jump's apex, measured on the original */
	float const jump = 1.086f;
	float most = 0.f;
	int slope, i;

	for (slope = 0; slope < 2; slope++)
	{
		float rise_over_run = slope ? 0.18f : 0.f;

		for (i = 0; i < 6; i++)
		{
			float rise = pill_rise(rise_over_run, depths[i], 0.f);
			float again = pill_rise(rise_over_run, depths[i], 0.f);

			printf("h2-1 %s seam, started %.3f inside: rises %.3f\n", slope ? "ridge" : "flat", depths[i], rise);
			CHECK(rise == again, "the same twice: %g %g", rise, again);
			if (rise > most)
				most = rise;
			if (depths[i] == 0.f)
				CHECK(rise < 0.02f, "standing on a seam throws nobody: %g", rise);
		}
		for (i = 0; i < 3; i++)
		{
			float rise = pill_rise(rise_over_run, 0.f, speeds[i]);

			printf("h2-1 %s seam, landing at %.1f: rises %.3f\n", slope ? "ridge" : "flat", speeds[i], rise);
			CHECK(rise < 0.05f, "a plain landing does not bounce: %g", rise);
			if (rise > most)
				most = rise;
		}
	}
	printf("h2-1 super bounce: %s (most %.3f; a jump is %.3f)\n", most > jump ? "REPRODUCED" : "not reproduced yet", most,
		jump);
}

/* H2-5: a 55 gallon drum (16-sided, as in the game's file; radius
0.139, 0.45 tall, 186.1 kg, friction 0.9, restitution 0.6) on ground of
friction 0.9, struck at its top edge by a frag's push (2.25 x its
acceleration scale 2); a packing crate (0.45 a side, 592.3 kg, scale 1.5)
struck through its middle */
static void props(void)
{
	rukus_world *world = world_new(GRAVITY);
	float radius = 0.139f * WU, half_height = 0.225f * WU, half[3];
	rukus_shape *standing, *box;
	float points[32 * 3];
	struct rukus_body_desc desc;
	int bodies[2], i, drum_asleep = -1, crate_asleep = -1;
	float position[3], rotation[4], impulse[3], point[3], velocity[3], spin[3], up_z, drum_far = 0.f;

	slab(world, -1.f, 0.f, 0.9f, 0.35f);
	slab(world, 1.f, 0.f, 0.9f, 0.35f);

	for (i = 0; i < 16; i++)
	{
		float angle = (float)i * (6.2831853f / 16.f);

		points[i * 6 + 0] = points[i * 6 + 3] = radius * cosf(angle);
		points[i * 6 + 1] = points[i * 6 + 4] = radius * sinf(angle);
		points[i * 6 + 2] = -half_height;
		points[i * 6 + 5] = half_height;
	}
	standing = rukus_shape_hull(points, 32, 0.02f, NULL);
	rukus_body_desc_init(&desc);
	desc.shape = standing;
	desc.motion = RUKUS_DYNAMIC;
	desc.layer = LAYER_MOVING;
	desc.flags = RUKUS_BODY_START_ACTIVE;
	desc.friction = 0.9f;
	desc.restitution = 0.6f;
	desc.angular_damping = 0.05f;
	desc.mass_mode = RUKUS_MASS_GIVEN;
	desc.mass = 186.146f;
	desc.position[0] = -3.f;
	desc.position[2] = half_height;
	bodies[0] = rukus_body_create(world, &desc);
	rukus_shape_release(standing);

	half[0] = half[1] = half[2] = 0.225f * WU;
	box = rukus_shape_box(half, 0.02f, NULL);
	desc.shape = box;
	desc.mass = 592.31f;
	desc.position[0] = 3.f;
	desc.position[1] = 4.f;
	desc.position[2] = half[2];
	bodies[1] = rukus_body_create(world, &desc);
	rukus_shape_release(box);
	CHECK(bodies[0] >= 0 && bodies[1] >= 0, "props");

	/* at rest first */
	for (i = 0; i < 60; i++)
		rukus_world_step(world, TICK, 1);
	rukus_body_get_transform(world, bodies[0], position, rotation);
	CHECK(fabsf(position[2] - half_height) < 0.03f, "the drum stands on the ground: %g", position[2] - half_height);
	CHECK(!rukus_body_active(world, bodies[0]) && !rukus_body_active(world, bodies[1]), "both asleep untouched");

	/* the blows: a change of velocity, so the impulse is that times the mass */
	impulse[0] = 4.5f * WU * 186.146f;
	impulse[1] = impulse[2] = 0.f;
	point[0] = position[0];
	point[1] = position[1];
	point[2] = position[2] + half_height;
	rukus_body_activate(world, bodies[0]);
	rukus_body_add_impulse(world, bodies[0], impulse, point);
	rukus_body_get_transform(world, bodies[1], position, rotation);
	impulse[0] = 0.f;
	impulse[1] = 3.375f * WU * 592.31f;
	rukus_body_activate(world, bodies[1]);
	rukus_body_add_impulse(world, bodies[1], impulse, position);
	rukus_body_get_velocity(world, bodies[1], velocity, spin);
	CHECK(fabsf(velocity[1] - 3.375f * WU) < 0.01f, "the crate leaves at the push's speed: %g", velocity[1] / WU);

	for (i = 0; i < 600; i++)
	{
		rukus_world_step(world, TICK, 1);
		if (drum_asleep < 0 && !rukus_body_active(world, bodies[0]))
			drum_asleep = i + 1;
		if (crate_asleep < 0 && !rukus_body_active(world, bodies[1]))
			crate_asleep = i + 1;
	}
	rukus_body_get_transform(world, bodies[0], position, rotation);
	/* the drum's own axis (its z) in the world: z of it */
	up_z = 1.f - 2.f * (rotation[0] * rotation[0] + rotation[1] * rotation[1]);
	drum_far = (position[0] + 3.f) / WU;
	printf("h2-5 drum: %.2f along, its axis %.2f up, asleep after %d ticks\n", drum_far, up_z, drum_asleep);
	CHECK(fabsf(up_z) < 0.2f, "the drum lies on its side: %g", up_z);
	CHECK(drum_far > 0.3f, "the drum went somewhere: %g", drum_far);
	CHECK(drum_asleep > 0, "the drum comes to rest");
	CHECK(fabsf(position[2] - radius) < 0.05f, "the drum lies on the ground: %g", position[2] - radius);

	rukus_body_get_transform(world, bodies[1], position, rotation);
	up_z = 1.f - 2.f * (rotation[0] * rotation[0] + rotation[1] * rotation[1]);
	printf("h2-5 crate: %.2f along, its top %.2f up, asleep after %d ticks\n", (position[1] - 4.f) / WU, up_z, crate_asleep);
	CHECK(up_z > 0.99f, "the crate slides and stays upright: %g", up_z);
	CHECK(position[1] - 4.f > 0.3f * WU && position[1] - 4.f < 3.f * WU, "the crate slides a little way: %g",
		(position[1] - 4.f) / WU);
	CHECK(crate_asleep > 0, "the crate comes to rest");
	rukus_world_destroy(world);
}

static void log_line(const char *line)
{
	printf("rukus: %s\n", line);
}

int main(void)
{
	struct rukus_hooks hooks = { 0 };

	hooks.log = log_line;
	CHECK(rukus_init(&hooks) == 1, "init");
	super_bounce();
	props();
	printf(failures ? "h2 glitches: %d FAILED\n" : "h2 glitches: ok\n", failures);
	return failures ? 1 : 0;
}
