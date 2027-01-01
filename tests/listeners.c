/*
listeners.c: a body's contacts after the step, the surfaces they touch,
and the listener's news (a pair begins touching, stops, a body goes).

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

struct heard
{
	int added, removed, gone;
	int added_a, added_b;
	float added_speed;
	int removed_a, removed_b;
	int gone_body;
	unsigned int gone_user;
};

static void on_added(void *context, struct rukus_contact const *contact)
{
	struct heard *h = (struct heard *)context;

	h->added++;
	h->added_a = contact->a.body;
	h->added_b = contact->b.body;
	h->added_speed = contact->closing_speed;
}

static void on_removed(void *context, int a, int b)
{
	struct heard *h = (struct heard *)context;

	h->removed++;
	h->removed_a = a;
	h->removed_b = b;
}

static void on_gone(void *context, int body, unsigned int user)
{
	struct heard *h = (struct heard *)context;

	h->gone++;
	h->gone_body = body;
	h->gone_user = user;
}

static rukus_world *world_new(void)
{
	struct rukus_world_desc desc;

	rukus_world_desc_init(&desc);
	desc.max_bodies = 64;
	desc.gravity[2] = -9.81f;
	desc.collides[0] = 1 << 1;
	desc.collides[1] = (1 << 0) | (1 << 1);
	desc.broad[1] = 1;
	return rukus_world_create(&desc);
}

/* a floor of two triangles at z 0, keyed 11 and 12 (x < 0 and x > 0
halves: 11 for the triangle holding -x, 12 for +x) */
static int floor_add(rukus_world *world)
{
	static const float vertices[] = { -10, -10, 0, 10, -10, 0, 10, 10, 0, -10, 10, 0 };
	static const int triangles[] = { 0, 1, 3, 1, 2, 3 };
	static const unsigned int keys[] = { 11, 12 };
	struct rukus_mesh_options options;
	struct rukus_body_desc desc;

	memset(&options, 0, sizeof(options));
	options.surface = keys;
	rukus_body_desc_init(&desc);
	desc.shape = rukus_shape_mesh(vertices, 4, triangles, 2, &options);
	desc.layer = 0;
	int body = rukus_body_create(world, &desc);
	rukus_shape_release(desc.shape);
	return body;
}

static void landing(void)
{
	rukus_world *world = world_new();
	struct heard h;
	struct rukus_listener listener = { &h, on_added, on_removed, on_gone };
	float half[3] = { 0.5f, 0.5f, 0.5f };
	struct rukus_body_desc desc;
	struct rukus_body_contact contacts[8];
	int ground, box, count = 0, tick, touched = -1;

	memset(&h, 0, sizeof(h));
	rukus_world_set_listener(world, &listener);
	ground = floor_add(world);
	rukus_body_desc_init(&desc);
	desc.shape = rukus_shape_box(half, 0.05f, NULL);
	rukus_shape_set_key(desc.shape, 77);
	CHECK(rukus_shape_key(desc.shape) == 77, "a shape's key: %u", rukus_shape_key(desc.shape));
	desc.motion = RUKUS_DYNAMIC;
	desc.layer = 1;
	desc.flags = RUKUS_BODY_KEEP_CONTACTS | RUKUS_BODY_START_ACTIVE;
	desc.user = 4242;
	/* (over the -x half: triangle 11) */
	desc.position[0] = -3.f;
	desc.position[1] = -3.f;
	desc.position[2] = 2.f;
	box = rukus_body_create(world, &desc);
	rukus_shape_release(desc.shape);

	for (tick = 0; tick < 60; tick++)
	{
		rukus_world_step(world, 1.f / 30.f, 1);
		count = rukus_body_contacts(world, box, contacts, 8);
		if (count > 0 && touched < 0)
			touched = tick;
	}
	CHECK(touched > 0, "the box never touched the floor");
	CHECK(h.added == 1, "one pair began: %d", h.added);
	CHECK((h.added_a == box && h.added_b == ground) || (h.added_a == ground && h.added_b == box),
		"the pair: %d and %d", h.added_a, h.added_b);
	/* (a fall of about 1.5 m: some 5 m/s into the floor) */
	CHECK(h.added_speed > 3.f, "the hit's speed: %.2f", h.added_speed);
	/* the box at rest: its contacts kept while it is awake */
	rukus_body_activate(world, box);
	rukus_world_step(world, 1.f / 30.f, 1);
	count = rukus_body_contacts(world, box, contacts, 8);
	CHECK(count >= 1, "the box at rest has contacts: %d", count);
	if (count >= 1)
	{
		CHECK(contacts[0].other == ground, "the other: %d", contacts[0].other);
		CHECK(contacts[0].surface == 77, "the box's surface: %u", contacts[0].surface);
		CHECK(contacts[0].other_surface == 11, "the floor's surface: %u", contacts[0].other_surface);
		CHECK(contacts[0].normal[2] > 0.99f, "the normal out of the floor: %.3f", contacts[0].normal[2]);
		CHECK(contacts[0].point[2] < 0.05f, "the point on the box's bottom: %.3f", contacts[0].point[2]);
		CHECK(contacts[0].added == 0, "a kept contact is not new");
		CHECK(fabsf(contacts[0].friction - 0.2f) < 1e-4f, "the friction: %.3f", contacts[0].friction);
	}
	printf("landing: touched at tick %d, %.2f m/s, %d contacts at rest\n", touched, h.added_speed, count);

	/* lifted off: the pair apart */
	{
		float up[3] = { -3.f, -3.f, 5.f }, turn[4] = { 0, 0, 0, 1 };

		rukus_body_set_transform(world, box, up, turn, 1);
		rukus_world_step(world, 1.f / 30.f, 1);
		CHECK(h.removed == 1, "the pair apart: %d", h.removed);
		CHECK(rukus_body_contacts(world, box, contacts, 8) == 0, "no contacts in the air");
	}

	/* down on the +x half, then destroyed: apart at once, then gone */
	{
		float down[3] = { 3.f, 3.f, 0.5f }, turn[4] = { 0, 0, 0, 1 };

		rukus_body_set_transform(world, box, down, turn, 1);
		rukus_world_step(world, 1.f / 30.f, 1);
		count = rukus_body_contacts(world, box, contacts, 8);
		CHECK(count >= 1 && contacts[0].other_surface == 12, "the other triangle: %u",
			count >= 1 ? contacts[0].other_surface : 0);
		CHECK(h.added == 2, "the pair began again: %d", h.added);
		rukus_body_destroy(world, box);
		CHECK(h.removed == 2, "apart when destroyed: %d", h.removed);
		CHECK(h.gone == 1 && h.gone_body == box && h.gone_user == 4242, "gone: %d, body %d, user %u", h.gone,
			h.gone_body, h.gone_user);
		rukus_world_step(world, 1.f / 30.f, 1);
		CHECK(h.removed == 2, "told apart once: %d", h.removed);
	}
	rukus_world_destroy(world);
}

/* the parts of a compound keep their keys: only the part that touches is
told */
static void parts(void)
{
	rukus_world *world = world_new();
	struct rukus_compound_part part[2];
	struct rukus_body_desc desc;
	struct rukus_body_contact contacts[8];
	int body, count, tick;

	floor_add(world);
	memset(part, 0, sizeof(part));
	part[0].shape = rukus_shape_sphere(0.25f, NULL);
	part[1].shape = rukus_shape_sphere(0.25f, NULL);
	rukus_shape_set_key(part[0].shape, 5);
	rukus_shape_set_key(part[1].shape, 6);
	part[0].rotation[3] = part[1].rotation[3] = 1.f;
	/* (one low, one high: the low one lands) */
	part[0].position[2] = -1.f;
	part[1].position[2] = 1.f;
	rukus_body_desc_init(&desc);
	desc.shape = rukus_shape_compound(part, 2);
	rukus_shape_release(part[0].shape);
	rukus_shape_release(part[1].shape);
	desc.motion = RUKUS_DYNAMIC;
	desc.layer = 1;
	desc.flags = RUKUS_BODY_KEEP_CONTACTS | RUKUS_BODY_START_ACTIVE | RUKUS_BODY_NEVER_SLEEP;
	/* (it cannot tip over: it stands on its low sphere) */
	desc.angular_damping = 1.f;
	desc.position[2] = 1.5f;
	body = rukus_body_create(world, &desc);
	rukus_shape_release(desc.shape);
	for (tick = 0; tick < 20; tick++)
		rukus_world_step(world, 1.f / 30.f, 1);
	count = rukus_body_contacts(world, body, contacts, 8);
	CHECK(count >= 1, "the compound landed: %d", count);
	if (count >= 1)
		CHECK(contacts[0].surface == 5, "the low part's key: %u", contacts[0].surface);
	rukus_world_destroy(world);
}

int main(void)
{
	rukus_init(NULL);
	landing();
	parts();
	if (failures)
	{
		printf("%d failed\n", failures);
		return 1;
	}
	printf("listeners: all passed\n");
	return 0;
}
