/*
filter_sleep.c: who meets whom (32 layers, system groups, the allow
callback, a layer's mask changed) and sleep (the listener's news, a body's
own stillness, a veto, the groups of touching bodies).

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

#define TICK (1.f / 30.f)

enum
{
	LEVEL = 20,
	MOVING = 31,
};

static int allow_rejects_12(void *context, struct rukus_body_info const *a, struct rukus_body_info const *b)
{
	(void)context;
	return a->surface != 12 && b->surface != 12;
}

static rukus_world *world_new(int with_allow)
{
	struct rukus_world_desc desc;

	rukus_world_desc_init(&desc);
	desc.max_bodies = 64;
	desc.gravity[2] = -9.81f;
	desc.collides[LEVEL] = 1u << MOVING;
	desc.collides[MOVING] = (1u << LEVEL) | (1u << MOVING);
	desc.broad[MOVING] = 1;
	if (with_allow)
		desc.allow = allow_rejects_12;
	return rukus_world_create(&desc);
}

/* a floor at z 0: x < 0 is surface 11, x > 0 surface 12; friction as
given */
static int floor_add(rukus_world *world, float friction)
{
	static const float vertices[] = { -20, -20, 0, 0, -20, 0, 0, 20, 0, -20, 20, 0, 20, -20, 0, 20, 20, 0 };
	static const int triangles[] = { 0, 1, 2, 0, 2, 3, 1, 4, 5, 1, 5, 2 };
	static const unsigned int keys[] = { 11, 11, 12, 12 };
	struct rukus_mesh_options options;
	struct rukus_body_desc desc;

	memset(&options, 0, sizeof(options));
	options.surface = keys;
	rukus_body_desc_init(&desc);
	desc.shape = rukus_shape_mesh(vertices, 6, triangles, 4, &options);
	desc.layer = LEVEL;
	desc.friction = friction;
	int body = rukus_body_create(world, &desc);
	rukus_shape_release(desc.shape);
	return body;
}

static int box_add(rukus_world *world, float x, float y, float z, unsigned int system_group, int flags)
{
	float half[3] = { 0.5f, 0.5f, 0.5f };
	struct rukus_body_desc desc;

	rukus_body_desc_init(&desc);
	desc.shape = rukus_shape_box(half, 0.05f, NULL);
	desc.motion = RUKUS_DYNAMIC;
	desc.layer = MOVING;
	desc.flags = RUKUS_BODY_START_ACTIVE | flags;
	desc.system_group = system_group;
	desc.position[0] = x;
	desc.position[1] = y;
	desc.position[2] = z;
	int body = rukus_body_create(world, &desc);
	rukus_shape_release(desc.shape);
	return body;
}

static float height(rukus_world *world, int body)
{
	float at[3], turn[4];

	rukus_body_get_transform(world, body, at, turn);
	return at[2];
}

static void steps(rukus_world *world, int count)
{
	for (int tick = 0; tick < count; tick++)
		rukus_world_step(world, TICK, 1);
}

static void filter(void)
{
	rukus_world *world = world_new(1);
	int low, high, same_low, same_high, over_12;

	floor_add(world, 0.5f);
	/* (layers past the sixteenth meet; two of other system groups stack) */
	low = box_add(world, -5, 0, 0.5f, 1, 0);
	high = box_add(world, -5, 0, 1.6f, 2, 0);
	/* (two of one system group pass through each other) */
	same_low = box_add(world, -10, 0, 0.5f, 7, 0);
	same_high = box_add(world, -10, 0, 1.6f, 7, 0);
	/* (over surface 12, which the allow callback says no to) */
	over_12 = box_add(world, 5, 0, 0.5f, 0, 0);
	steps(world, 60);
	CHECK(fabsf(height(world, low) - 0.5f) < 0.05f, "on the floor: %.3f", height(world, low));
	CHECK(fabsf(height(world, high) - 1.5f) < 0.05f, "stacked: %.3f", height(world, high));
	CHECK(fabsf(height(world, same_high) - height(world, same_low)) < 0.05f, "one system group passes through: %.3f, %.3f",
		height(world, same_high), height(world, same_low));
	CHECK(height(world, over_12) < -1.f, "surface 12 let through: %.3f", height(world, over_12));
	printf("filter: stacked %.2f, one group %.2f and %.2f, over 12 %.2f\n", height(world, high),
		height(world, same_low), height(world, same_high), height(world, over_12));

	/* the upper of one group moved to its own: it climbs out on top, or at
	least stops sharing the lower's place */
	rukus_body_set_system_group(world, same_high, 8);
	rukus_body_activate(world, same_high);
	rukus_body_activate(world, same_low);
	steps(world, 60);
	CHECK(fabsf(height(world, same_high) - height(world, same_low)) > 0.5f, "apart once in two groups: %.3f, %.3f",
		height(world, same_high), height(world, same_low));

	/* the level's mask changed: nothing meets it, and the low box falls */
	CHECK(rukus_body_layer(world, low) == MOVING, "the layer: %d", rukus_body_layer(world, low));
	rukus_world_set_collides(world, LEVEL, 0);
	rukus_world_set_collides(world, MOVING, 1u << MOVING);
	rukus_body_activate(world, low);
	rukus_body_activate(world, high);
	steps(world, 30);
	CHECK(height(world, low) < 0.f, "the floor let go: %.3f", height(world, low));
	rukus_world_destroy(world);
}

struct heard
{
	int awake, asleep;
	int last_body;
};

static void on_activation(void *context, int body, unsigned int user, int awake)
{
	struct heard *h = (struct heard *)context;

	(void)user;
	if (awake)
		h->awake++;
	else
		h->asleep++;
	h->last_body = body;
}

/* a box sliding without friction at speed keeps going: does it sleep? */
static int sleeps_sliding(float speed, float scale, int allowed)
{
	rukus_world *world = world_new(0);
	float velocity[3] = { speed, 0, 0 }, still[3] = { 0, 0, 0 };
	int box, asleep;

	floor_add(world, 0.f);
	box = box_add(world, -15, 0, 0.5f, 0, 0);
	rukus_body_set_sleep_scale(world, box, scale);
	if (!allowed)
		rukus_body_set_sleep_allowed(world, box, 0);
	/* (settled on the floor first, then let slide) */
	steps(world, 5);
	rukus_body_set_velocity(world, box, velocity, still);
	rukus_body_activate(world, box);
	steps(world, 90);
	asleep = !rukus_body_active(world, box);
	rukus_world_destroy(world);
	return asleep;
}

static void sleep(void)
{
	rukus_world *world = world_new(0);
	struct heard h;
	struct rukus_listener listener;
	int box;

	memset(&h, 0, sizeof(h));
	memset(&listener, 0, sizeof(listener));
	listener.context = &h;
	listener.activation = on_activation;
	rukus_world_set_listener(world, &listener);
	floor_add(world, 0.5f);
	box = box_add(world, -5, 0, 1.f, 0, 0);
	steps(world, 90);
	CHECK(h.awake == 1 && h.asleep == 1 && h.last_body == box, "woke once and slept once: %d, %d, body %d", h.awake,
		h.asleep, h.last_body);
	rukus_body_activate(world, box);
	steps(world, 1);
	CHECK(h.awake == 2, "woken between steps: told after the next: %d", h.awake);
	rukus_world_destroy(world);

	/* (the world's stillness: 0.03 m/s) */
	CHECK(sleeps_sliding(0.02f, 1.f, 1), "slow enough sleeps");
	CHECK(!sleeps_sliding(0.02f, 0.05f, 1), "a scale of 0.05 keeps it awake");
	CHECK(!sleeps_sliding(0.08f, 1.f, 1), "too fast stays awake");
	CHECK(sleeps_sliding(0.08f, 4.f, 1), "a scale of 4 lets it sleep");
	CHECK(!sleeps_sliding(0.f, 1.f, 0), "not allowed: never sleeps");
}

static void groups(void)
{
	rukus_world *world = world_new(0);
	int a, b, c, alone, count, in[8];

	floor_add(world, 0.5f);
	a = box_add(world, -5, 0, 0.5f, 0, RUKUS_BODY_NEVER_SLEEP);
	b = box_add(world, -5, 0, 1.5f, 0, RUKUS_BODY_NEVER_SLEEP);
	c = box_add(world, -5, 0, 2.5f, 0, RUKUS_BODY_NEVER_SLEEP);
	alone = box_add(world, -12, 0, 0.5f, 0, RUKUS_BODY_NEVER_SLEEP);
	steps(world, 30);
	count = rukus_world_group_count(world);
	CHECK(count == 2, "two groups: %d", count);
	CHECK(rukus_body_group(world, a) >= 0 && rukus_body_group(world, a) == rukus_body_group(world, b) &&
			rukus_body_group(world, b) == rukus_body_group(world, c),
		"the stack is one group: %d %d %d", rukus_body_group(world, a), rukus_body_group(world, b),
		rukus_body_group(world, c));
	CHECK(rukus_body_group(world, alone) >= 0 && rukus_body_group(world, alone) != rukus_body_group(world, a),
		"the lone box its own: %d", rukus_body_group(world, alone));
	CHECK(rukus_world_group_bodies(world, rukus_body_group(world, a), in, 8) == 3, "three in the stack");
	CHECK(rukus_body_group(world, 0) == -1, "the level in none");
	rukus_world_destroy(world);
}

int main(void)
{
	rukus_init(NULL);
	filter();
	sleep();
	groups();
	if (failures)
	{
		printf("%d failed\n", failures);
		return 1;
	}
	printf("filter_sleep: all passed\n");
	return 0;
}
