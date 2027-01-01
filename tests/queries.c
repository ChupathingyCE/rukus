/*
queries.c: what a game asks the world: a ray and its hit, a shape moved
along a path, "does this shape fit here", every body in a box (woken), and
the closest points of two bodies; each with a filter.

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

#define NEAR(a, b) (fabsf((a) - (b)) < 2e-3f)

static const float no_turn[4] = { 0, 0, 0, 1 };

static int body_add(rukus_world *world, rukus_shape *shape, float x, float z, int layer, unsigned int user,
	unsigned int system_group)
{
	struct rukus_body_desc desc;

	rukus_body_desc_init(&desc);
	desc.shape = shape;
	desc.motion = RUKUS_DYNAMIC;
	desc.layer = layer;
	desc.user = user;
	desc.system_group = system_group;
	desc.position[0] = x;
	desc.position[2] = z;
	int body = rukus_body_create(world, &desc);
	rukus_shape_release(shape);
	return body;
}

int main(void)
{
	static const float vertices[] = { -20, -20, 0, 0, -20, 0, 0, 20, 0, -20, 20, 0, 20, -20, 0, 20, 20, 0 };
	static const int triangles[] = { 0, 1, 2, 0, 2, 3, 1, 4, 5, 1, 5, 2 };
	static const unsigned int keys[] = { 11, 11, 12, 12 };
	struct rukus_world_desc world_desc;
	struct rukus_mesh_options options;
	struct rukus_body_desc floor_desc;
	struct rukus_query_filter filter;
	struct rukus_hit hit;
	float half[3] = { 0.5f, 0.5f, 0.5f };
	int floor, box, ball, near_ball, phantom, found[8], count;

	rukus_init(NULL);
	rukus_world_desc_init(&world_desc);
	world_desc.max_bodies = 64;
	/* (no gravity: the bodies stay where they are put) */
	world_desc.collides[0] = (1u << 1) | (1u << 2);
	world_desc.collides[1] = (1u << 0) | (1u << 1) | (1u << 2) | (1u << 5);
	world_desc.collides[2] = (1u << 0) | (1u << 1) | (1u << 2);
	world_desc.collides[5] = 1u << 1;
	world_desc.broad[1] = world_desc.broad[2] = world_desc.broad[5] = 1;
	rukus_world *world = rukus_world_create(&world_desc);

	memset(&options, 0, sizeof(options));
	options.surface = keys;
	rukus_body_desc_init(&floor_desc);
	floor_desc.shape = rukus_shape_mesh(vertices, 6, triangles, 4, &options);
	floor = rukus_body_create(world, &floor_desc);
	rukus_shape_release(floor_desc.shape);
	box = body_add(world, rukus_shape_box(half, 0.05f, NULL), -3.f, 1.f, 1, 5, 3);
	ball = body_add(world, rukus_shape_sphere(0.5f, NULL), 5.f, 1.f, 2, 6, 0);
	near_ball = body_add(world, rukus_shape_sphere(0.5f, NULL), -1.f, 1.f, 2, 7, 0);
	{
		struct rukus_phantom_desc desc;

		rukus_phantom_desc_init(&desc);
		desc.low[0] = desc.low[1] = desc.low[2] = -1.f;
		desc.high[0] = desc.high[1] = desc.high[2] = 1.f;
		desc.position[0] = -10.f;
		desc.position[2] = 2.f;
		desc.layer = 5;
		phantom = rukus_phantom_create(world, &desc);
	}

	/* a ray down onto the box: its top, the normal up, its body and user */
	{
		float from[3] = { -3.f, 0, 10.f }, down[3] = { 0, 0, -20.f };

		CHECK(rukus_world_ray_hit(world, from, down, NULL, &hit), "the ray hit");
		CHECK(NEAR(hit.fraction, 8.5f / 20.f) && NEAR(hit.point[2], 1.5f), "at the box's top: %.4f, z %.3f", hit.fraction,
			hit.point[2]);
		CHECK(hit.body == box && hit.user == 5 && hit.normal[2] > 0.99f, "the box, up: body %d user %u n %.2f", hit.body,
			hit.user, hit.normal[2]);
		CHECK(NEAR(rukus_world_ray(world, from, down), hit.fraction), "rukus_world_ray the same");

		/* past the box, the floor's surface 11 */
		rukus_query_filter_init(&filter);
		filter.ignore_body = box;
		CHECK(rukus_world_ray_hit(world, from, down, &filter, &hit) && hit.body == floor && hit.surface == 11,
			"the floor past the box: body %d surface %u", hit.body, hit.surface);
		rukus_query_filter_init(&filter);
		filter.ignore_system_group = 3;
		CHECK(rukus_world_ray_hit(world, from, down, &filter, &hit) && hit.body == floor, "the box's group left out");
		rukus_query_filter_init(&filter);
		filter.layers = 1u << 2;
		CHECK(!rukus_world_ray_hit(world, from, down, &filter, &hit), "only layer 2: nothing there");

		/* through the phantom, unless asked for */
		from[0] = -10.f;
		CHECK(rukus_world_ray_hit(world, from, down, NULL, &hit) && hit.body == floor, "through the phantom");
		rukus_query_filter_init(&filter);
		filter.phantoms = 1;
		CHECK(rukus_world_ray_hit(world, from, down, &filter, &hit) && hit.body == phantom, "the phantom when asked");

		/* the floor's other half */
		from[0] = 7.f;
		CHECK(rukus_world_ray_hit(world, from, down, NULL, &hit) && hit.surface == 12, "surface 12: %u", hit.surface);
	}

	/* a sphere dropped onto the ball: it stops with the centres 1 apart */
	{
		rukus_shape *probe = rukus_shape_sphere(0.5f, NULL);
		float from[3] = { 5.f, 0, 10.f }, down[3] = { 0, 0, -20.f };

		CHECK(rukus_world_cast(world, probe, from, no_turn, down, NULL, &hit), "the cast hit");
		CHECK(NEAR(hit.fraction, 0.4f) && hit.body == ball, "on the ball: %.4f, body %d", hit.fraction, hit.body);
		CHECK(hit.normal[2] > 0.99f && NEAR(hit.point[2], 1.5f), "its top, up: n %.3f, z %.3f", hit.normal[2], hit.point[2]);
		rukus_shape_release(probe);
	}

	/* does a pill fit here */
	{
		rukus_shape *pill = rukus_shape_capsule(0.2f, 0.3f, NULL);
		float in_box[3] = { -3.f, 0, 1.f }, on_floor[3] = { 15.f, 0, 0.2f }, clear[3] = { 15.f, 0, 3.f };

		count = rukus_world_overlap(world, pill, in_box, no_turn, NULL, found, 8);
		CHECK(count == 1 && found[0] == box, "in the box: %d", count);
		count = rukus_world_overlap(world, pill, on_floor, no_turn, NULL, found, 8);
		CHECK(count == 1 && found[0] == floor, "in the floor: %d", count);
		CHECK(rukus_world_overlap(world, pill, clear, no_turn, NULL, found, 8) == 0, "fits in the clear");
		rukus_shape_release(pill);
	}

	/* every body in a box, woken */
	{
		float low[3] = { -4.f, -1.f, 0.2f }, high[3] = { -2.f, 1.f, 2.f };

		rukus_body_deactivate(world, box);
		CHECK(!rukus_body_active(world, box), "the box asleep");
		count = rukus_world_bodies_in_box(world, low, high, NULL, found, 8, 1);
		CHECK(count == 1 && found[0] == box, "the box in the box: %d", count);
		CHECK(rukus_body_active(world, box), "and woken");
	}

	/* closest points: the box's side at -2.5, the ball's at -1.5 */
	{
		float a[3], b[3], distance;

		distance = rukus_body_closest(world, box, near_ball, 5.f, a, b);
		CHECK(NEAR(distance, 1.f), "a metre apart: %.4f", distance);
		CHECK(NEAR(a[0], -2.5f) && NEAR(b[0], -1.5f), "the points: %.3f, %.3f", a[0], b[0]);
		CHECK(rukus_body_closest(world, box, near_ball, 0.5f, a, b) > 0.5f, "further than asked");
		CHECK(rukus_body_closest(world, box, ball, 50.f, a, b) > 0.f, "the far ball");
	}
	rukus_world_destroy(world);
	if (failures)
	{
		printf("%d failed\n", failures);
		return 1;
	}
	printf("queries: all passed\n");
	return 0;
}
