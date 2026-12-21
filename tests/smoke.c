/*
smoke.c: rukus.h from C, end to end: a level, things dropped on it, a ray,
a ragdoll rig, contacts. Z is up, as in the games Rukus was made for.

SPDX-FileCopyrightText: 2026 Milenko x Horrible Dev
SPDX-License-Identifier: MIT
*/

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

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
	LAYER_STATIC = 0,
	LAYER_MOVING = 1,
};

static int contacts_added = 0;
static int material_seen = 0;

static void on_contact(void *context, struct rukus_contact const *contact, float *friction, float *restitution)
{
	(void)context;
	if (contact->added)
		contacts_added++;
	if (contact->a.has_material || contact->b.has_material)
		material_seen = 1;
	/* (a level of friction 0.6 and no bounce) */
	if (contact->a.layer == LAYER_STATIC || contact->b.layer == LAYER_STATIC)
	{
		struct rukus_body_info const *other = contact->a.layer == LAYER_STATIC ? &contact->b : &contact->a;
		*friction = sqrtf(other->friction * 0.6f);
		*restitution = 0.f;
	}
}

static void log_line(const char *line)
{
	printf("rukus: %s\n", line);
}

static int finite3(float const *v)
{
	return isfinite(v[0]) && isfinite(v[1]) && isfinite(v[2]);
}

int main(void)
{
	struct rukus_hooks hooks = { 0 };
	struct rukus_world_desc world_desc;
	rukus_world *world;
	float gravity_z = -9.81f;

	hooks.log = log_line;
	CHECK(rukus_init(&hooks) == 1, "init");
	CHECK(rukus_initialized(), "initialized");

	rukus_world_desc_init(&world_desc);
	world_desc.max_bodies = 256;
	world_desc.gravity[2] = gravity_z;
	world_desc.collides[LAYER_STATIC] = 1 << LAYER_MOVING;
	world_desc.collides[LAYER_MOVING] = (1 << LAYER_STATIC) | (1 << LAYER_MOVING);
	world_desc.broad[LAYER_MOVING] = 1;
	world_desc.contact = on_contact;
	world = rukus_world_create(&world_desc);
	CHECK(world != NULL, "world");
	if (!world)
		return 1;

	/* the level: a 40 m square of two triangles, made in two pieces */
	{
		float vertices[] = { -20, -20, 0, 20, -20, 0, 20, 20, 0, -20, 20, 0 };
		int triangles[] = { 0, 1, 2, 0, 2, 3 };
		struct rukus_mesh_options options = { 1, NULL, NULL };
		rukus_shape *mesh = rukus_shape_mesh(vertices, 4, triangles, 2, &options);
		struct rukus_body_desc desc;

		CHECK(mesh != NULL, "mesh");
		CHECK(rukus_shape_mesh_last_pieces() == 2, "mesh pieces %d", rukus_shape_mesh_last_pieces());
		rukus_body_desc_init(&desc);
		desc.shape = mesh;
		desc.layer = LAYER_STATIC;
		CHECK(rukus_body_create(world, &desc) >= 0, "level body");
		rukus_shape_release(mesh);
	}

	/* a barrel (a capsule between two points, standing), a crate with its
	own material and given mass, a hull */
	int barrel, crate, hull;
	{
		float a[3] = { 0, 0, -0.4f }, b[3] = { 0, 0, 0.4f }, at[3], turn[4];
		struct rukus_material steel = { 0.4f, 0.3f };
		rukus_shape *capsule = rukus_shape_capsule_between(a, b, 0.3f, &steel, at, turn);
		rukus_shape *placed = rukus_shape_transformed(capsule, at, turn);
		struct rukus_body_desc desc;

		CHECK(capsule && placed, "capsule");
		CHECK(fabsf(turn[0]) > 0.5f, "capsule turned onto Z: %g %g %g %g", turn[0], turn[1], turn[2], turn[3]);
		rukus_shape_release(capsule);
		rukus_body_desc_init(&desc);
		desc.shape = placed;
		desc.motion = RUKUS_DYNAMIC;
		desc.layer = LAYER_MOVING;
		desc.flags = RUKUS_BODY_LINEAR_CAST | RUKUS_BODY_START_ACTIVE | RUKUS_BODY_SHAPE_MATERIALS;
		desc.position[2] = 3.f;
		desc.mass_mode = RUKUS_MASS_GIVEN;
		desc.mass = 30.f;
		barrel = rukus_body_create(world, &desc);
		CHECK(barrel >= 0, "barrel");
		rukus_shape_release(placed);
	}
	{
		float half[3] = { 0.5f, 0.5f, 0.5f }, inertia[9], center[3], offset[3];
		rukus_shape *box = rukus_shape_box(half, 0.05f, NULL), *moved;
		struct rukus_compound_part parts[2] = {
			{ box, { 0, 0, 0 }, { 0, 0, 0, 1 } },
			{ box, { 1, 0, 0 }, { 0, 0, 0, 1 } },
		};
		rukus_shape *compound = rukus_shape_compound(parts, 2);
		struct rukus_body_desc desc;

		CHECK(compound != NULL, "compound");
		rukus_shape_release(box);
		rukus_shape_center_of_mass(compound, center);
		CHECK(fabsf(center[0] - 0.5f) < 1e-4f, "compound centre %g", center[0]);
		offset[0] = -center[0];
		offset[1] = offset[2] = 0.f;
		moved = rukus_shape_offset_center_of_mass(compound, offset);
		CHECK(moved != NULL, "offset centre of mass");
		rukus_shape_release(compound);
		rukus_shape_inertia(moved, 50.f, inertia);
		CHECK(inertia[0] > 0.f && inertia[4] > 0.f && inertia[8] > 0.f, "inertia");
		rukus_body_desc_init(&desc);
		desc.shape = moved;
		desc.motion = RUKUS_DYNAMIC;
		desc.layer = LAYER_MOVING;
		desc.flags = RUKUS_BODY_START_ACTIVE | RUKUS_BODY_EDGE_REMOVAL;
		desc.position[0] = 4.f;
		desc.position[2] = 2.f;
		desc.mass_mode = RUKUS_MASS_AND_INERTIA_GIVEN;
		desc.mass = 50.f;
		for (int k = 0; k < 9; k++)
			desc.inertia[k] = inertia[k];
		crate = rukus_body_create(world, &desc);
		CHECK(crate >= 0, "crate");
		CHECK(fabsf(rukus_body_mass(world, crate) - 50.f) < 1e-3f, "crate mass %g", rukus_body_mass(world, crate));
		rukus_shape_release(moved);
	}
	{
		float points[] = { -1, -1, 0, 1, -1, 0, 0, 1, 0, 0, 0, 1 };
		rukus_shape *shape = rukus_shape_hull(points, 4, 0.02f, NULL);
		struct rukus_body_desc desc;

		CHECK(shape != NULL, "hull");
		rukus_body_desc_init(&desc);
		desc.shape = shape;
		desc.motion = RUKUS_DYNAMIC;
		desc.layer = LAYER_MOVING;
		desc.flags = RUKUS_BODY_START_ACTIVE;
		desc.position[0] = -4.f;
		desc.position[2] = 1.f;
		hull = rukus_body_create(world, &desc);
		CHECK(hull >= 0, "hull body");
		rukus_shape_release(shape);
	}

	/* a two-part rig: a trunk and a limb on a hinge */
	int rig;
	{
		float half[3] = { 0.2f, 0.2f, 0.4f };
		rukus_shape *trunk = rukus_shape_box(half, 0.02f, NULL);
		rukus_shape *limb = rukus_shape_capsule(0.2f, 0.08f, NULL);
		struct rukus_rig_part parts[2] = { 0 };
		struct rukus_rig_desc desc = { parts, 2, 0, 0, 2 };

		parts[0].parent = -1;
		parts[0].shape = trunk;
		parts[0].position[0] = 8.f;
		parts[0].position[2] = 2.f;
		parts[0].rotation[3] = 1.f;
		parts[0].mass = 40.f;
		parts[0].friction = 0.8f;
		parts[0].linear_damping = parts[0].angular_damping = 0.05f;
		parts[0].layer = LAYER_MOVING;
		parts[1] = parts[0];
		parts[1].parent = 0;
		parts[1].joint = RUKUS_JOINT_HINGE;
		parts[1].shape = limb;
		parts[1].position[2] = 1.4f;
		parts[1].mass = 8.f;
		parts[1].parent_axes[0] = parts[1].axes[0] = 1.f;
		parts[1].parent_axes[4] = parts[1].axes[4] = 1.f;
		parts[1].limits[0] = -1.f;
		parts[1].limits[1] = 1.f;
		parts[1].joint_friction = 1.f;
		rig = rukus_rig_create(world, &desc);
		CHECK(rig >= 0, "rig");
		CHECK(rukus_rig_part_count(world, rig) == 2, "rig parts");
		rukus_shape_release(trunk);
		rukus_shape_release(limb);
	}

	rukus_world_optimize(world);
	CHECK(rukus_world_body_count(world) == 6, "bodies %d", rukus_world_body_count(world));

	/* a kick to the barrel, then three seconds at 30 ticks a second */
	{
		float impulse[3] = { 60.f, 0.f, 0.f };
		rukus_body_add_impulse(world, barrel, impulse, NULL);
	}
	for (int tick = 0; tick < 90; tick++)
		rukus_world_step(world, 1.f / 30.f, 1);

	{
		float position[3], rotation[4], linear[3];

		rukus_body_get_transform(world, barrel, position, rotation);
		CHECK(finite3(position), "barrel position");
		CHECK(position[2] > 0.f && position[2] < 1.f, "barrel on the ground: z %g", position[2]);
		CHECK(position[0] > 0.1f, "barrel kicked along x: %g", position[0]);
		rukus_body_get_transform(world, crate, position, rotation);
		CHECK(fabsf(position[2] - 0.5f) < 0.1f, "crate resting: z %g", position[2]);
		rukus_body_get_velocity(world, crate, linear, NULL);
		CHECK(finite3(linear), "crate velocity");
		rukus_body_get_transform(world, rukus_rig_body(world, rig, 0), position, rotation);
		CHECK(finite3(position) && position[2] < 2.f, "rig fell: z %g", position[2]);
	}
	CHECK(contacts_added > 0, "contacts");
	CHECK(material_seen, "the barrel's own material in its contacts");

	/* a ray straight down hits the level 10 m down */
	{
		float origin[3] = { -10.f, -10.f, 10.f }, direction[3] = { 0.f, 0.f, -20.f };
		float fraction = rukus_world_ray(world, origin, direction);
		CHECK(fabsf(fraction - 0.5f) < 1e-3f, "ray fraction %g", fraction);
	}

	/* disabled bodies leave the world; destroyed ones are gone */
	rukus_body_set_enabled(world, hull, 0);
	CHECK(!rukus_body_enabled(world, hull), "hull disabled");
	rukus_body_set_enabled(world, hull, 1);
	rukus_body_destroy(world, hull);
	CHECK(rukus_body_mass(world, hull) == 0.f, "hull gone");
	rukus_rig_destroy(world, rig);
	CHECK(rukus_rig_body(world, rig, 0) < 0, "rig gone");
	rukus_world_destroy(world);

	if (failures)
	{
		printf("%d failed\n", failures);
		return 1;
	}
	printf("ok\n");
	return 0;
}
