/*
bodies.c: bodies as a physics model gives them (parts, centre of mass,
inertia), and what a game reads and does to a body: velocity at a point,
pushes that are a change of velocity, forces, caps, a body that cannot
turn, and its reads.

Writes a frame strip's numbers (bodies-drum.csv: tick, x, z, the drum's
axis) when given a folder as its first argument.

SPDX-FileCopyrightText: 2027 Milenko x Horrible Dev
SPDX-License-Identifier: MIT
*/

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "rukus.h"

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

#define WU 3.048f
#define TICK (1.f / 30.f)
#define GRAVITY (4.1712594f * WU)

static const char *folder = NULL;

static rukus_world *world_new(float gravity)
{
	struct rukus_world_desc desc;

	rukus_world_desc_init(&desc);
	desc.max_bodies = 64;
	desc.gravity[2] = -gravity;
	desc.collides[0] = 1 << 1;
	desc.collides[1] = (1 << 0) | (1 << 1);
	desc.broad[1] = 1;
	return rukus_world_create(&desc);
}

static void floor_add(rukus_world *world, float friction)
{
	float half[3] = { 50.f, 50.f, 1.f };
	struct rukus_body_desc desc;

	rukus_body_desc_init(&desc);
	desc.shape = rukus_shape_box(half, 0.f, NULL);
	desc.position[2] = -1.f;
	desc.friction = friction;
	rukus_body_create(world, &desc);
	rukus_shape_release(desc.shape);
}

static int body_add(rukus_world *world, rukus_shape *shape, float mass, float const inertia[9], int flags)
{
	struct rukus_body_desc desc;

	rukus_body_desc_init(&desc);
	desc.shape = shape;
	desc.motion = RUKUS_DYNAMIC;
	desc.layer = 1;
	desc.flags = RUKUS_BODY_START_ACTIVE | flags;
	desc.friction = 0.9f;
	desc.restitution = 0.6f;
	desc.angular_damping = 0.05f;
	if (inertia)
	{
		desc.mass_mode = RUKUS_MASS_AND_INERTIA_GIVEN;
		memcpy(desc.inertia, inertia, sizeof(desc.inertia));
	}
	else
		desc.mass_mode = RUKUS_MASS_GIVEN;
	desc.mass = mass;
	int body = rukus_body_create(world, &desc);
	rukus_shape_release(shape);
	return body;
}

/* the 55 gallon drum of BEHAVIOR-H2 2.6, as its physics model gives it: a
hull of 16 sides, 0.139 wu across, 0.45 wu tall, 186.1 kg, its inertia
(4.09, 4.09, 1.89 kg wu^2), struck half way up its top half by a frag's push of 4.5
wu/s: it tips over and rolls */
static void drum(void)
{
	rukus_world *world = world_new(GRAVITY);
	float radius = 0.139f * WU, half_height = 0.225f * WU, points[32 * 3];
	float inertia[9] = { 0 }, centre[3] = { 0, 0, 0 };
	struct rukus_model_shape part;
	float at[3], turn[4], point[3], push[3] = { 4.5f * WU, 0, 0 }, axis_z = 1.f;
	FILE *strip = NULL;
	int i, body;

	floor_add(world, 0.9f);
	for (i = 0; i < 16; i++)
	{
		float angle = (float)i * (6.2831853f / 16.f);

		points[i * 6 + 0] = points[i * 6 + 3] = radius * cosf(angle);
		points[i * 6 + 1] = points[i * 6 + 4] = radius * sinf(angle);
		points[i * 6 + 2] = -half_height;
		points[i * 6 + 5] = half_height;
	}
	memset(&part, 0, sizeof(part));
	part.type = RUKUS_MODEL_HULL;
	part.points = points;
	part.point_count = 32;
	part.material.friction = 0.9f;
	part.material.restitution = 0.6f;
	part.key = 3;
	inertia[0] = inertia[4] = 4.09f * WU * WU;
	inertia[8] = 1.89f * WU * WU;
	body = body_add(world, rukus_shape_model(&part, 1, centre), 186.1f, inertia, 0);
	CHECK(body >= 0, "the drum");
	{
		float low[3], high[3];

		rukus_body_bounds(world, body, low, high);
		CHECK(fabsf((high[2] - low[2]) - 0.45f * WU) < 0.02f, "the drum's height: %.3f wu", (high[2] - low[2]) / WU);
	}
	at[0] = at[1] = 0.f;
	at[2] = half_height;
	turn[0] = turn[1] = turn[2] = 0.f;
	turn[3] = 1.f;
	rukus_body_set_transform(world, body, at, turn, 1);
	for (i = 0; i < 30; i++)
		rukus_world_step(world, TICK, 1);
	if (folder)
	{
		char path[512];

		snprintf(path, sizeof(path), "%s/bodies-drum.csv", folder);
		strip = fopen(path, "w");
		if (strip)
			fprintf(strip, "tick,x,z,axis_x,axis_z\n");
	}
	rukus_body_get_transform(world, body, at, turn);
	point[0] = at[0];
	point[1] = at[1];
	point[2] = at[2] + 0.5f * half_height;
	rukus_body_add_velocity_at(world, body, push, point);
	for (i = 0; i < 240; i++)
	{
		rukus_body_get_transform(world, body, at, turn);
		/* (the drum's own axis in the world) */
		float axis_x = 2.f * (turn[0] * turn[2] + turn[3] * turn[1]);
		axis_z = 1.f - 2.f * (turn[0] * turn[0] + turn[1] * turn[1]);
		if (strip)
			fprintf(strip, "%d,%.4f,%.4f,%.4f,%.4f\n", i, at[0] / WU, at[2] / WU, axis_x, axis_z);
		rukus_world_step(world, TICK, 1);
	}
	if (strip)
		fclose(strip);
	rukus_body_get_transform(world, body, at, turn);
	axis_z = 1.f - 2.f * (turn[0] * turn[0] + turn[1] * turn[1]);
	printf("drum: %.2f wu along, its axis %.2f up\n", at[0] / WU, axis_z);
	CHECK(fabsf(axis_z) < 0.2f, "the drum tipped over: %.2f", axis_z);
	CHECK(at[0] / WU > 0.3f, "the drum went somewhere: %.2f", at[0] / WU);
	rukus_world_destroy(world);
}

static void model(void)
{
	rukus_world *world = world_new(0.f);
	struct rukus_model_shape parts[2];
	float centre[3] = { 0.5f, 0, 0 }, got[3], low[3], high[3];
	int body;

	/* two spheres at x -1 and 1, the centre of mass given at 0.5 */
	memset(parts, 0, sizeof(parts));
	parts[0].type = parts[1].type = RUKUS_MODEL_SPHERE;
	parts[0].radius = parts[1].radius = 0.25f;
	parts[0].a[0] = -1.f;
	parts[1].a[0] = 1.f;
	body = body_add(world, rukus_shape_model(parts, 2, centre), 10.f, NULL, 0);
	rukus_body_center_of_mass(world, body, got);
	CHECK(fabsf(got[0] - 0.5f) < 1e-4f, "the model's centre of mass: %.4f", got[0]);
	rukus_body_bounds(world, body, low, high);
	CHECK(fabsf(low[0] + 1.25f) < 0.01f && fabsf(high[0] - 1.25f) < 0.01f, "the shape where it was: %.3f..%.3f", low[0],
		high[0]);

	/* a rounded box: a core of 0.2 and a rounding of 0.025 reach 0.225 */
	memset(parts, 0, sizeof(parts));
	parts[0].type = RUKUS_MODEL_BOX;
	parts[0].half[0] = parts[0].half[1] = parts[0].half[2] = 0.2f;
	parts[0].radius = 0.025f;
	parts[0].rotation[3] = 1.f;
	parts[0].position[2] = 3.f;
	/* a pill whose ends meet is a sphere */
	parts[1].type = RUKUS_MODEL_PILL;
	parts[1].radius = 0.1f;
	parts[1].a[0] = parts[1].b[0] = 5.f;
	body = body_add(world, rukus_shape_model(parts, 2, NULL), 10.f, NULL, 0);
	rukus_body_bounds(world, body, low, high);
	CHECK(fabsf(high[2] - 3.225f) < 0.01f, "the rounded box's top: %.3f", high[2]);
	CHECK(fabsf(high[0] - 5.1f) < 0.01f, "the pill as a sphere: %.3f", high[0]);

	/* nothing to make */
	memset(parts, 0, sizeof(parts));
	parts[0].type = RUKUS_MODEL_HULL;
	parts[0].point_count = 2;
	CHECK(rukus_shape_model(parts, 1, NULL) == NULL, "a hull of two points is none");

	/* spheres as one */
	{
		float centres[9] = { 0, 0, 0, 0, 0, 1, 0, 0, 2 }, radii[3] = { 0.3f, 0.2f, 0.1f };

		body = body_add(world, rukus_shape_spheres(centres, radii, 3, NULL), 5.f, NULL, 0);
		rukus_body_bounds(world, body, low, high);
		CHECK(fabsf(low[2] + 0.3f) < 0.01f && fabsf(high[2] - 2.1f) < 0.01f, "the spheres: %.2f..%.2f", low[2], high[2]);
	}
	rukus_world_destroy(world);
}

static void reads_and_pushes(void)
{
	rukus_world *world = world_new(0.f);
	float half[3] = { 0.5f, 1.f, 1.5f }, zero[3] = { 0, 0, 0 };
	float spin[3] = { 0, 0, 1 }, point[3] = { 1, 0, 0 }, got[3], inverse[9], linear[3], angular[3];
	int light, heavy, pill, capped, keyframed;

	light = body_add(world, rukus_shape_box(half, 0.05f, NULL), 10.f, NULL, RUKUS_BODY_NEVER_SLEEP);
	heavy = body_add(world, rukus_shape_sphere(0.5f, NULL), 1000.f, NULL, RUKUS_BODY_NEVER_SLEEP);
	{
		float away[3] = { 0, 30.f, 0 }, turn[4] = { 0, 0, 0, 1 };

		rukus_body_set_transform(world, heavy, away, turn, 1);
	}

	/* velocity at a point: spinning about z at the origin */
	rukus_body_set_velocity(world, light, zero, spin);
	rukus_body_point_velocity(world, light, point, got);
	CHECK(fabsf(got[1] - 1.f) < 1e-4f && fabsf(got[0]) < 1e-4f, "the point's velocity: %.3f %.3f", got[0], got[1]);
	rukus_body_set_velocity(world, light, zero, zero);

	/* a push is a change of velocity whatever the mass */
	{
		float change[3] = { 2.f, 0, 0 };

		rukus_body_add_velocity_at(world, light, change, NULL);
		rukus_body_add_velocity_at(world, heavy, change, NULL);
		rukus_body_get_velocity(world, light, linear, NULL);
		CHECK(fabsf(linear[0] - 2.f) < 1e-4f, "the light one: %.3f", linear[0]);
		rukus_body_get_velocity(world, heavy, linear, NULL);
		CHECK(fabsf(linear[0] - 2.f) < 1e-4f, "the heavy one: %.3f", linear[0]);
		/* at a point off the centre it turns as well */
		float at[3], turn[4];
		rukus_body_get_transform(world, light, at, turn);
		at[2] += 1.f;
		rukus_body_add_velocity_at(world, light, change, at);
		rukus_body_get_velocity(world, light, linear, angular);
		CHECK(fabsf(linear[0] - 4.f) < 1e-4f && fabsf(angular[1]) > 0.1f, "turned: %.3f, spin %.3f", linear[0], angular[1]);
	}

	/* the inverse inertia of a box of 10 kg: 12 / (m (b^2 + c^2)) about x */
	rukus_body_set_velocity(world, light, zero, zero);
	rukus_body_inverse_inertia(world, light, inverse);
	{
		float ix = 10.f * (4.f * (1.f * 1.f + 1.5f * 1.5f)) / 12.f;

		CHECK(fabsf(inverse[0] - 1.f / ix) < 0.02f / ix, "the inverse inertia about x: %.4f (%.4f)", inverse[0], 1.f / ix);
	}

	/* a force for one step: v = F / m dt */
	{
		float force[3] = { 0, 300.f, 0 };

		rukus_body_set_velocity(world, light, zero, zero);
		rukus_body_add_force(world, light, force, NULL);
		rukus_world_step(world, TICK, 1);
		rukus_body_get_velocity(world, light, linear, NULL);
		CHECK(fabsf(linear[1] - 300.f / 10.f * TICK) < 0.01f, "the force's change: %.3f", linear[1]);
		rukus_world_step(world, TICK, 1);
		rukus_body_get_velocity(world, light, got, NULL);
		/* (less the damping) */
		CHECK(fabsf(got[1] - linear[1]) < 0.01f, "for one step only: %.3f", got[1]);
	}

	/* a pill that never turns */
	{
		struct rukus_body_desc desc;
		float change[3] = { 1.f, 0, 0 }, top[3] = { 0, 0, 0.5f };

		rukus_body_desc_init(&desc);
		desc.shape = rukus_shape_capsule(0.5f, 0.2f, NULL);
		desc.motion = RUKUS_DYNAMIC;
		desc.layer = 1;
		desc.flags = RUKUS_BODY_NO_TURNING | RUKUS_BODY_START_ACTIVE;
		desc.position[0] = 10.f;
		top[0] = 10.f;
		pill = rukus_body_create(world, &desc);
		rukus_shape_release(desc.shape);
		rukus_body_add_velocity_at(world, pill, change, top);
		rukus_world_step(world, TICK, 1);
		rukus_body_get_velocity(world, pill, linear, angular);
		CHECK(fabsf(angular[0]) + fabsf(angular[1]) + fabsf(angular[2]) < 1e-5f, "the pill never turns: %.4f %.4f %.4f",
			angular[0], angular[1], angular[2]);

		/* a body's top spin */
		desc.shape = rukus_shape_sphere(0.3f, NULL);
		desc.flags = RUKUS_BODY_START_ACTIVE | RUKUS_BODY_NEVER_SLEEP;
		desc.max_angular_velocity = 2.f;
		desc.position[0] = -10.f;
		capped = rukus_body_create(world, &desc);
		rukus_shape_release(desc.shape);
		float fast[3] = { 0, 0, 10.f };
		rukus_body_set_velocity(world, capped, zero, fast);
		rukus_world_step(world, TICK, 1);
		rukus_body_get_velocity(world, capped, NULL, angular);
		CHECK(angular[2] <= 2.001f, "the top spin: %.3f", angular[2]);

		/* a keyframed body, its user value */
		desc.shape = rukus_shape_sphere(0.3f, NULL);
		desc.motion = RUKUS_KEYFRAMED;
		desc.flags = 0;
		desc.user = 17;
		desc.position[0] = 20.f;
		keyframed = rukus_body_create(world, &desc);
		rukus_shape_release(desc.shape);
		CHECK(rukus_body_motion(world, keyframed) == RUKUS_KEYFRAMED, "keyframed");
		CHECK(rukus_body_motion(world, light) == RUKUS_DYNAMIC, "dynamic");
		CHECK(rukus_body_user(world, keyframed) == 17, "the user value");
		rukus_body_set_user(world, keyframed, 99);
		CHECK(rukus_body_user(world, keyframed) == 99, "the user value changed");
		CHECK(rukus_body_motion(world, 500) == -1, "no body");
	}
	rukus_world_destroy(world);
}

int main(int count, char **arguments)
{
	if (count > 1)
		folder = arguments[1];
	rukus_init(NULL);
	drum();
	model();
	reads_and_pushes();
	if (failures)
	{
		printf("%d failed\n", failures);
		return 1;
	}
	printf("bodies: all passed\n");
	return 0;
}
