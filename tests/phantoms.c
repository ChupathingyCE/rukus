/*
phantoms.c: volumes that know what is inside them. A gravity lift is made
as a game would: the phantom tells who is inside, and the game's own rule
(here: up to 7 wu/s at 7 wu/s^2, gravity given back) changes their
velocity.

Writes lift.csv (tick, x, z, axis_x, axis_z, inside) when given a folder.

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

enum
{
	LEVEL = 0,
	MOVING = 1,
	VOLUME = 5,
};

static const char *folder = NULL;

struct heard
{
	int entered, left;
	int last_phantom, last_body;
};

static void on_enter(void *context, int phantom, int body)
{
	struct heard *h = (struct heard *)context;

	h->entered++;
	h->last_phantom = phantom;
	h->last_body = body;
}

static void on_leave(void *context, int phantom, int body)
{
	struct heard *h = (struct heard *)context;

	h->left++;
	h->last_phantom = phantom;
	h->last_body = body;
}

static rukus_world *world_new(struct heard *h)
{
	struct rukus_world_desc desc;
	struct rukus_listener listener;

	rukus_world_desc_init(&desc);
	desc.max_bodies = 64;
	desc.gravity[2] = -GRAVITY;
	desc.collides[LEVEL] = 1u << MOVING;
	desc.collides[MOVING] = (1u << LEVEL) | (1u << MOVING) | (1u << VOLUME);
	desc.collides[VOLUME] = 1u << MOVING;
	desc.broad[MOVING] = desc.broad[VOLUME] = 1;
	rukus_world *world = rukus_world_create(&desc);
	memset(&listener, 0, sizeof(listener));
	listener.context = h;
	listener.phantom_enter = on_enter;
	listener.phantom_leave = on_leave;
	rukus_world_set_listener(world, &listener);
	{
		float half[3] = { 50.f, 50.f, 1.f };
		struct rukus_body_desc floor;

		rukus_body_desc_init(&floor);
		floor.shape = rukus_shape_box(half, 0.f, NULL);
		floor.position[2] = -1.f;
		rukus_body_create(world, &floor);
		rukus_shape_release(floor.shape);
	}
	return world;
}

static int box_add(rukus_world *world, float x, float z, unsigned int system_group)
{
	float half[3] = { 0.3f, 0.3f, 0.3f };
	struct rukus_body_desc desc;

	rukus_body_desc_init(&desc);
	desc.shape = rukus_shape_box(half, 0.05f, NULL);
	desc.motion = RUKUS_DYNAMIC;
	desc.layer = MOVING;
	desc.flags = RUKUS_BODY_START_ACTIVE;
	desc.system_group = system_group;
	desc.mass_mode = RUKUS_MASS_GIVEN;
	desc.mass = 50.f;
	desc.position[0] = x;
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

static void lift(void)
{
	struct heard h;
	rukus_world *world;
	struct rukus_phantom_desc desc;
	int column, box, inside[4], count, tick, rose = 0;
	float top = 0.f;
	FILE *strip = NULL;

	memset(&h, 0, sizeof(h));
	world = world_new(&h);
	/* a column 2 m across from the floor to 6 m up, at x 0 */
	rukus_phantom_desc_init(&desc);
	desc.low[0] = desc.low[1] = -1.f;
	desc.high[0] = desc.high[1] = 1.f;
	desc.low[2] = 0.f;
	desc.high[2] = 6.f;
	desc.layer = VOLUME;
	column = rukus_phantom_create(world, &desc);
	CHECK(column >= 0 && rukus_body_is_phantom(world, column), "the lift");
	/* a box resting beside it, then slid in */
	box = box_add(world, -3.f, 0.3f, 0);
	for (tick = 0; tick < 30; tick++)
		rukus_world_step(world, TICK, 1);
	CHECK(rukus_phantom_overlaps(world, column, inside, 4) == 0, "nothing inside yet");
	CHECK(h.entered == 0, "none entered");
	if (folder)
	{
		char path[512];

		snprintf(path, sizeof(path), "%s/phantoms-lift.csv", folder);
		strip = fopen(path, "w");
		if (strip)
			fprintf(strip, "tick,x,z,axis_x,axis_z,inside\n");
	}
	{
		float slide[3] = { 5.f, 0, 0 }, still[3] = { 0, 0, 0 };

		rukus_body_set_velocity(world, box, slide, still);
		rukus_body_activate(world, box);
	}
	for (tick = 0; tick < 150; tick++)
	{
		float at[3], turn[4], velocity[3];

		count = rukus_phantom_overlaps(world, column, inside, 4);
		rukus_body_get_transform(world, box, at, turn);
		if (strip)
			fprintf(strip, "%d,%.4f,%.4f,%.4f,%.4f,%d\n", tick, at[0] / WU, at[2] / WU,
				2.f * (turn[0] * turn[2] + turn[3] * turn[1]), 1.f - 2.f * (turn[0] * turn[0] + turn[1] * turn[1]), count);
		/* the game's push: each body inside, gravity given back, up toward 7
		wu/s by at most 7 wu/s^2 a tick, held to the column's axis */
		if (count == 1 && inside[0] == box)
		{
			rukus_body_get_velocity(world, box, velocity, NULL);
			float up = velocity[2] + GRAVITY * TICK, aim = 7.f * WU, step = 7.f * WU * TICK;
			up = up + (aim - up > step ? step : aim - up);
			velocity[2] = up;
			velocity[0] *= 0.8f;
			velocity[1] *= 0.8f;
			rukus_body_set_velocity(world, box, velocity, NULL);
			rose = 1;
		}
		rukus_world_step(world, TICK, 1);
		if (height(world, box) > top)
			top = height(world, box);
	}
	if (strip)
		fclose(strip);
	printf("lift: entered %d, left %d, top %.2f m\n", h.entered, h.left, top);
	CHECK(rose, "the box was inside");
	CHECK(h.entered >= 1 && h.last_phantom == column, "it came in: %d", h.entered);
	CHECK(top > 6.f, "carried up out of the top: %.2f", top);
	CHECK(h.left >= 1, "it left at the top: %d", h.left);

	/* a box asleep inside stays inside */
	{
		float at[3] = { 0, 0, 0.3f }, turn[4] = { 0, 0, 0, 1 };
		int sleeping = box_add(world, 20.f, 0.3f, 0);

		for (tick = 0; tick < 60; tick++)
			rukus_world_step(world, TICK, 1);
		CHECK(!rukus_body_active(world, sleeping), "asleep on the floor");
		/* the lift moved over it: it is seen, asleep */
		at[0] = 20.f;
		at[2] = 0.f;
		rukus_body_set_transform(world, column, at, turn, 0);
		rukus_world_step(world, TICK, 1);
		rukus_world_step(world, TICK, 1);
		count = rukus_phantom_overlaps(world, column, inside, 4);
		CHECK(count == 1 && inside[0] == sleeping, "seen asleep: %d", count);
		CHECK(!rukus_body_active(world, sleeping), "and not woken by it");
		for (tick = 0; tick < 30; tick++)
			rukus_world_step(world, TICK, 1);
		CHECK(rukus_phantom_overlaps(world, column, inside, 4) == 1, "still inside while it sleeps");
		int left_before = h.left;
		rukus_body_destroy(world, sleeping);
		CHECK(h.left == left_before + 1 && h.last_body == sleeping, "left when destroyed");
		CHECK(rukus_phantom_overlaps(world, column, inside, 4) == 0, "none inside");
	}

	/* a phantom of one system group does not see its own */
	{
		int own, other;

		desc.system_group = 9;
		desc.position[0] = -20.f;
		int volume = rukus_phantom_create(world, &desc);
		own = box_add(world, -20.f, 3.f, 9);
		other = box_add(world, -20.5f, 3.f, 0);
		for (tick = 0; tick < 3; tick++)
			rukus_world_step(world, TICK, 1);
		count = rukus_phantom_overlaps(world, volume, inside, 4);
		CHECK(count == 1 && inside[0] == other, "only the other: %d", count);
		(void)own;
	}
	rukus_world_destroy(world);
}

int main(int count, char **arguments)
{
	if (count > 1)
		folder = arguments[1];
	rukus_init(NULL);
	lift();
	if (failures)
	{
		printf("%d failed\n", failures);
		return 1;
	}
	printf("phantoms: all passed\n");
	return 0;
}
