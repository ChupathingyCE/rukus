/*
profiles.c: the titles' profiles. Their tables (who meets whom, both ways),
and a world made from Halo 2's applying its rules: the caps on speed and
spin, a small crate passing through a player, two very unequal masses
evened out, and a player thrown off a moving vehicle.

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

#define MEETS(p, a, b) ((((p).collides[a]) >> (b)) & 1u)

static struct rukus_profile h2;

static void tables(void)
{
	struct rukus_profile h3, none;
	int a, b, symmetric = 1;

	CHECK(rukus_profile_get(RUKUS_TITLE_HALO2, &h2) == 1, "Halo 2's");
	CHECK(rukus_profile_get(RUKUS_TITLE_HALO3, &h3) == 1, "Halo 3's");
	CHECK(rukus_profile_get(RUKUS_TITLE_ODST, &none) == 0, "ODST's: not yet");
	CHECK(rukus_profile_get(RUKUS_TITLE_REACH, &none) == 0, "Reach's: not yet");
	CHECK(fabsf(h2.metres_per_unit - 3.048f) < 1e-6f && fabsf(h2.top_speed - 304.8f) < 1e-3f && h2.top_spin == 50.f,
		"Halo 2's units and caps");

	for (a = 0; a < RUKUS_LAYERS; a++)
		for (b = 0; b < RUKUS_LAYERS; b++)
			if (MEETS(h2, a, b) != MEETS(h2, b, a) || MEETS(h3, a, b) != MEETS(h3, b, a))
				symmetric = 0;
	CHECK(symmetric, "both tables both ways");

	/* Halo 2 (BEHAVIOR-H2 1.2) */
	CHECK(!MEETS(h2, RUKUS_H2_CRATE_SMALL, RUKUS_H2_BIPED), "a small crate passes a player");
	CHECK(!MEETS(h2, RUKUS_H2_CRATE_SMALL, RUKUS_H2_VEHICLE), "and a vehicle");
	CHECK(MEETS(h2, RUKUS_H2_CRATE_MEDIUM, RUKUS_H2_BIPED), "a medium crate stops a player");
	CHECK(!MEETS(h2, RUKUS_H2_CREATURE, RUKUS_H2_CREATURE) && !MEETS(h2, RUKUS_H2_CREATURE, RUKUS_H2_BIPED), "creatures");
	CHECK(h2.collides[RUKUS_H2_DEAD_AT_REST] == (1u << RUKUS_H2_LEVEL), "a body at rest meets only the level");
	CHECK(!MEETS(h2, RUKUS_H2_DEAD, RUKUS_H2_BIPED) && MEETS(h2, RUKUS_H2_DEAD, RUKUS_H2_LEVEL) &&
			MEETS(h2, RUKUS_H2_DEAD, RUKUS_H2_CRATE_HUGE),
		"a dead body");
	CHECK(!MEETS(h2, RUKUS_H2_MACHINE_NO_LEVEL, RUKUS_H2_LEVEL) && !MEETS(h2, RUKUS_H2_VEHICLE_NO_LEVEL, RUKUS_H2_LEVEL),
		"not with the level");
	CHECK(!MEETS(h2, RUKUS_H2_MACHINE_ANIMATED, RUKUS_H2_MACHINE_ANIMATED) &&
			MEETS(h2, RUKUS_H2_MACHINE_ANIMATED, RUKUS_H2_BIPED),
		"animated machines");
	CHECK(h2.collides[RUKUS_H2_LEVEL_ONLY] == ((1u << RUKUS_H2_LEVEL) | (1u << RUKUS_H2_LEVEL_ONLY)), "level only");

	/* Halo 3 (halo3-game-physics.md 4.2) */
	CHECK(!MEETS(h3, RUKUS_H3_MACHINE, RUKUS_H3_LEVEL) && !MEETS(h3, RUKUS_H3_MACHINE, RUKUS_H3_MACHINE_FLAGGED),
		"machines meet neither the level nor each other");
	CHECK(h3.collides[RUKUS_H3_PROXY] == (1u << RUKUS_H3_DEBRIS_LARGE), "a proxy meets only large debris");
	CHECK(h3.collides[RUKUS_H3_DEBRIS_SMALL] == (1u << RUKUS_H3_DEFAULT), "small debris only the default");
	CHECK(h3.collides[RUKUS_H3_RELAXED_BIPED] == (1u << RUKUS_H3_LEVEL), "a relaxed biped only the level");
	CHECK(!MEETS(h3, RUKUS_H3_WEAPON, RUKUS_H3_WEAPON) && !MEETS(h3, RUKUS_H3_WEAPON, RUKUS_H3_BIPED), "weapons");
	CHECK(MEETS(h3, RUKUS_H3_DEAD, RUKUS_H3_CRATE_LARGE) && !MEETS(h3, RUKUS_H3_DEAD, RUKUS_H3_BIPED), "dead bodies");
}

static rukus_world *world_h2(void)
{
	struct rukus_world_desc desc;

	rukus_world_desc_init(&desc);
	rukus_world_desc_from_profile(&desc, &h2);
	desc.max_bodies = 64;
	CHECK(desc.gravity[2] == 0.f && desc.profile == &h2, "the desc from the profile");
	return rukus_world_create(&desc);
}

static int body_add(rukus_world *world, rukus_shape *shape, int motion, int layer, float mass, float x, float z)
{
	struct rukus_body_desc desc;

	rukus_body_desc_init(&desc);
	desc.shape = shape;
	desc.motion = motion;
	desc.layer = layer;
	desc.flags = RUKUS_BODY_START_ACTIVE | RUKUS_BODY_NEVER_SLEEP;
	desc.friction = 0.f;
	desc.restitution = 0.f;
	desc.linear_damping = desc.angular_damping = 0.f;
	if (mass > 0.f)
	{
		desc.mass_mode = RUKUS_MASS_GIVEN;
		desc.mass = mass;
	}
	desc.position[0] = x;
	desc.position[2] = z;
	int body = rukus_body_create(world, &desc);
	rukus_shape_release(shape);
	return body;
}

static void caps(void)
{
	rukus_world *world = world_h2();
	int ball = body_add(world, rukus_shape_sphere(0.3f, NULL), RUKUS_DYNAMIC, RUKUS_H2_CRATE_MEDIUM, 10.f, 0, 0);
	float fast[3] = { 1000.f, 0, 0 }, spin[3] = { 0, 0, 200.f }, linear[3], angular[3];

	rukus_body_set_velocity(world, ball, fast, spin);
	rukus_world_step(world, h2.tick, 1);
	rukus_body_get_velocity(world, ball, linear, angular);
	CHECK(linear[0] <= h2.top_speed + 0.01f, "the top speed: %.1f m/s (%.1f wu/s)", linear[0], linear[0] / h2.metres_per_unit);
	CHECK(angular[2] <= h2.top_spin + 0.01f, "the top spin: %.1f", angular[2]);
	rukus_world_destroy(world);
}

/* a crate slid at a standing player: a small one passes through, a medium
one stops at it */
static float slide_through(int crate_layer)
{
	rukus_world *world = world_h2();
	float half[3] = { 0.3f, 0.3f, 0.3f }, slide[3] = { 4.f, 0, 0 }, none[3] = { 0, 0, 0 }, at[3], turn[4];
	int crate, tick;

	body_add(world, rukus_shape_capsule(0.6f, 0.5f, NULL), RUKUS_DYNAMIC, RUKUS_H2_BIPED, 125.f, 2.f, 0);
	crate = body_add(world, rukus_shape_box(half, 0.05f, NULL), RUKUS_DYNAMIC, crate_layer, 20.f, 0, 0);
	rukus_body_set_velocity(world, crate, slide, none);
	for (tick = 0; tick < 30; tick++)
		rukus_world_step(world, h2.tick, 1);
	rukus_body_get_transform(world, crate, at, turn);
	rukus_world_destroy(world);
	return at[0];
}

/* a heavy crate slid into a light one: the speed it keeps */
static float heavy_keeps(int with_profile)
{
	struct rukus_world_desc desc;
	rukus_world *world;
	float half[3] = { 0.5f, 0.5f, 0.5f }, slide[3] = { 5.f, 0, 0 }, none[3] = { 0, 0, 0 }, linear[3];
	int heavy, tick;

	rukus_world_desc_init(&desc);
	if (with_profile)
		rukus_world_desc_from_profile(&desc, &h2);
	else
	{
		desc.collides[RUKUS_H2_CRATE_MEDIUM] = 1u << RUKUS_H2_CRATE_MEDIUM;
		desc.broad[RUKUS_H2_CRATE_MEDIUM] = 1;
	}
	desc.max_bodies = 16;
	world = rukus_world_create(&desc);
	heavy = body_add(world, rukus_shape_box(half, 0.05f, NULL), RUKUS_DYNAMIC, RUKUS_H2_CRATE_MEDIUM, 3794.f, 0, 0);
	body_add(world, rukus_shape_box(half, 0.05f, NULL), RUKUS_DYNAMIC, RUKUS_H2_CRATE_MEDIUM, 10.f, 1.5f, 0);
	rukus_body_set_velocity(world, heavy, slide, none);
	for (tick = 0; tick < 15; tick++)
		rukus_world_step(world, 1.f / 30.f, 1);
	rukus_body_get_velocity(world, heavy, linear, NULL);
	rukus_world_destroy(world);
	return linear[0] / 5.f;
}

/* a player dropped onto a vehicle's roof, the vehicle moving sideways at
speed: the most the player rises after landing (the game adds its
gravity each tick) */
static float thrown_off(float vehicle_speed)
{
	rukus_world *world = world_h2();
	float half[3] = { 40.f, 2.f, 0.5f }, along[3] = { vehicle_speed, 0, 0 }, none[3] = { 0, 0, 0 };
	float fall[3] = { 0, 0, -h2.gravity * h2.tick }, linear[3], most = 0.f;
	int vehicle, player, tick;

	vehicle = body_add(world, rukus_shape_box(half, 0.05f, NULL), RUKUS_KEYFRAMED, RUKUS_H2_VEHICLE, 0.f, 0, 0);
	rukus_body_set_velocity(world, vehicle, along, none);
	player = body_add(world, rukus_shape_sphere(0.3f, NULL), RUKUS_DYNAMIC, RUKUS_H2_BIPED, 125.f, 0, 1.5f);
	for (tick = 0; tick < 20; tick++)
	{
		rukus_body_add_velocity(world, player, fall);
		rukus_world_step(world, h2.tick, 1);
		rukus_body_get_velocity(world, player, linear, NULL);
		if (linear[2] > most)
			most = linear[2];
	}
	rukus_world_destroy(world);
	return most;
}

int main(void)
{
	float small, medium, evened, plain, still, moving;

	rukus_init(NULL);
	tables();
	caps();
	small = slide_through(RUKUS_H2_CRATE_SMALL);
	medium = slide_through(RUKUS_H2_CRATE_MEDIUM);
	printf("a crate slid at a player: small to %.2f m, medium to %.2f m\n", small, medium);
	CHECK(small > 3.f, "the small crate passed: %.2f", small);
	CHECK(medium < 2.5f, "the medium crate stopped at the player: %.2f", medium);
	evened = heavy_keeps(1);
	plain = heavy_keeps(0);
	printf("a 3794 kg crate into a 10 kg one keeps %.3f of its speed (%.3f without the mass rule)\n", evened, plain);
	CHECK(plain > 0.99f, "without the rule the heavy one barely slows: %.3f", plain);
	CHECK(evened < 0.97f && evened > 0.85f, "evened out at 16 to 1: %.3f", evened);
	still = thrown_off(0.f);
	moving = thrown_off(3.f * h2.metres_per_unit);
	printf("a player landing on a vehicle rises at %.2f m/s when it is still, %.2f when it moves\n", still, moving);
	CHECK(still < 0.5f, "a still vehicle: no bounce: %.2f", still);
	CHECK(moving > 2.f, "a moving vehicle throws the player off: %.2f", moving);
	if (failures)
	{
		printf("%d failed\n", failures);
		return 1;
	}
	printf("profiles: all passed\n");
	return 0;
}
