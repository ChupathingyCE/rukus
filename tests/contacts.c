/*
contacts.c: what the contact callback is told. A ball started a known depth
inside a floor is reported at that depth. Beside a seam between two level polygons that
share no vertices the far polygon's edge is felt (its contact leans), unless
the body was made with edge removal; polygons that share the seam's vertices
are one surface.

SPDX-FileCopyrightText: 2026 Milenko x Horrible Dev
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

enum
{
	LAYER_LEVEL = 0,
	LAYER_MOVING = 1,
};

static struct
{
	int count;
	float depth[16], normal[16][3];
} seen;

static void on_contact(void *context, struct rukus_contact const *contact, float *friction, float *restitution)
{
	(void)context;
	(void)friction;
	(void)restitution;
	if (seen.count < 16)
	{
		/* (the normal out of the level, whichever side the level is) */
		float sign = contact->a.layer == LAYER_LEVEL ? 1.f : -1.f;

		seen.depth[seen.count] = contact->depth;
		seen.normal[seen.count][0] = sign * contact->normal[0];
		seen.normal[seen.count][1] = sign * contact->normal[1];
		seen.normal[seen.count][2] = sign * contact->normal[2];
		seen.count++;
	}
}

static rukus_world *world_new(void)
{
	struct rukus_world_desc desc;

	rukus_world_desc_init(&desc);
	desc.max_bodies = 16;
	desc.collides[LAYER_LEVEL] = 1 << LAYER_MOVING;
	desc.collides[LAYER_MOVING] = 1 << LAYER_LEVEL;
	desc.broad[LAYER_MOVING] = 1;
	desc.contact = on_contact;
	return rukus_world_create(&desc);
}

static void level(rukus_world *world, float const *vertices, int vertex_count, int const *triangles, int triangle_count)
{
	rukus_shape *mesh = rukus_shape_mesh(vertices, vertex_count, triangles, triangle_count, NULL);
	struct rukus_body_desc desc;

	CHECK(mesh != NULL, "mesh");
	rukus_body_desc_init(&desc);
	desc.shape = mesh;
	desc.layer = LAYER_LEVEL;
	CHECK(rukus_body_create(world, &desc) >= 0, "level");
	rukus_shape_release(mesh);
}

static int ball(rukus_world *world, float z, int flags)
{
	rukus_shape *shape = rukus_shape_sphere(0.5f, NULL);
	struct rukus_body_desc desc;
	int body;

	rukus_body_desc_init(&desc);
	desc.shape = shape;
	desc.motion = RUKUS_DYNAMIC;
	desc.layer = LAYER_MOVING;
	desc.flags = RUKUS_BODY_START_ACTIVE | flags;
	desc.position[2] = z;
	body = rukus_body_create(world, &desc);
	CHECK(body >= 0, "ball");
	rukus_shape_release(shape);
	return body;
}

int main(void)
{
	struct rukus_hooks hooks = { 0 };

	CHECK(rukus_init(&hooks) == 1, "init");

	/* a ball of radius 0.5 with its centre 0.4 over a floor: 0.1 inside */
	{
		float vertices[] = { -20, -20, 0, 20, -20, 0, 20, 20, 0, -20, 20, 0 };
		int triangles[] = { 0, 1, 2, 0, 2, 3 };
		rukus_world *world = world_new();

		CHECK(world != NULL, "world");
		level(world, vertices, 4, triangles, 2);
		ball(world, 0.4f, 0);
		memset(&seen, 0, sizeof(seen));
		rukus_world_step(world, 1.f / 30.f, 1);
		CHECK(seen.count >= 1, "a contact");
		CHECK(fabsf(seen.depth[0] - 0.1f) < 0.02f, "depth %g, started 0.1 inside", seen.depth[0]);
		CHECK(seen.normal[0][2] > 0.99f, "normal up: %g %g %g", seen.normal[0][0], seen.normal[0][1], seen.normal[0][2]);
		printf("contacts: started 0.1 inside a floor: depth %.3f\n", seen.depth[0]);
		rukus_world_destroy(world);
	}

	/* a flat floor of two polygons that meet along Y at x 0. The ball's
	centre is 0.1 to one side of the seam and 0.45 up: 0.05 inside the floor.
	The far polygon's nearest point is its edge on the seam, so its contact
	leans toward the ball, if that edge is real:
	0: each polygon its own vertices (a real seam);
	1: the same, the body made with edge removal;
	2: the polygons share the seam's vertices (one surface). */
	for (int kind = 0; kind < 3; kind++)
	{
		float apart[] = {
			0, -20, 0, 0, 20, 0, -20, 20, 0, -20, -20, 0,
			0, -20, 0, 20, -20, 0, 20, 20, 0, 0, 20, 0,
		};
		int apart_triangles[] = { 0, 1, 2, 0, 2, 3, 4, 5, 6, 4, 6, 7 };
		float joined[] = { 0, -20, 0, 0, 20, 0, -20, 20, 0, -20, -20, 0, 20, -20, 0, 20, 20, 0 };
		int joined_triangles[] = { 0, 1, 2, 0, 2, 3, 0, 4, 5, 0, 5, 1 };
		char const *names[] = { "a real seam", "a real seam, edge removal", "one surface" };
		rukus_world *world = world_new();
		float most_lean = 0.f, at[3] = { -0.1f, 0.f, 0.45f }, turn[4] = { 0, 0, 0, 1 };
		int body;

		CHECK(world != NULL, "world");
		if (kind == 2)
			level(world, joined, 6, joined_triangles, 4);
		else
			level(world, apart, 8, apart_triangles, 4);
		body = ball(world, 0.45f, kind == 1 ? RUKUS_BODY_EDGE_REMOVAL : 0);
		rukus_body_set_transform(world, body, at, turn, 1);
		memset(&seen, 0, sizeof(seen));
		rukus_world_step(world, 1.f / 30.f, 1);
		CHECK(seen.count >= 1, "a contact by the seam");
		for (int k = 0; k < seen.count; k++)
			most_lean = fmaxf(most_lean, fabsf(seen.normal[k][0]));
		printf("contacts: 0.05 inside a floor, 0.1 from %s: %d told, normals lean at most %.3f\n", names[kind], seen.count,
			most_lean);
		if (kind == 0)
			CHECK(most_lean > 0.1f, "a real seam's edge is felt: lean %g", most_lean);
		else
			CHECK(most_lean < 0.01f, "%s: no lean, got %g", names[kind], most_lean);
		rukus_world_destroy(world);
	}

	if (failures)
	{
		printf("%d failed\n", failures);
		return 1;
	}
	printf("contacts: ok\n");
	return 0;
}
