/*
joints.c: rukus.h's joints from C: a hinged sign, a hanging lamp on a ball,
a rod, a rail, a swing-twist, two joined bodies that do not meet, what
happens to a joint when its body goes, the Warthog's bumper on a limited
hinge (pinned, scaled loose), and a ragdoll's joint from its tag's angles.
Z is up.

SPDX-FileCopyrightText: 2026-2027 Milenko x Horrible Dev
SPDX-License-Identifier: MIT
*/

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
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
	LAYER_STATIC = 0,
	LAYER_MOVING = 1,
};

#define TICK (1.f / 30.f)

static void log_line(const char *line)
{
	printf("rukus: %s\n", line);
}

static rukus_world *new_world(void)
{
	struct rukus_world_desc desc;

	rukus_world_desc_init(&desc);
	desc.max_bodies = 64;
	desc.gravity[2] = -9.81f;
	desc.collides[LAYER_STATIC] = 1 << LAYER_MOVING;
	desc.collides[LAYER_MOVING] = (1 << LAYER_STATIC) | (1 << LAYER_MOVING);
	desc.broad[LAYER_MOVING] = 1;
	return rukus_world_create(&desc);
}

/* a box of half extents half and mass at x y z, awake, never asleep */
static int new_box(rukus_world *world, float hx, float hy, float hz, float mass, float x, float y, float z)
{
	float half[3];
	struct rukus_body_desc desc;
	rukus_shape *shape;
	int body;

	half[0] = hx, half[1] = hy, half[2] = hz;
	shape = rukus_shape_box(half, 0.01f, NULL);
	rukus_body_desc_init(&desc);
	desc.shape = shape;
	desc.motion = RUKUS_DYNAMIC;
	desc.layer = LAYER_MOVING;
	desc.flags = RUKUS_BODY_START_ACTIVE | RUKUS_BODY_NEVER_SLEEP;
	desc.position[0] = x, desc.position[1] = y, desc.position[2] = z;
	desc.mass_mode = RUKUS_MASS_GIVEN;
	desc.mass = mass;
	desc.linear_damping = desc.angular_damping = 0.f;
	body = rukus_body_create(world, &desc);
	rukus_shape_release(shape);
	return body;
}

/* where a point of the body's frame is in the world */
static void body_point(rukus_world *world, int body, float const local[3], float out[3])
{
	float p[3], q[4], t[3];

	rukus_body_get_transform(world, body, p, q);
	/* v + 2 q.xyz x (q.xyz x v + w v) */
	t[0] = q[1] * local[2] - q[2] * local[1] + q[3] * local[0];
	t[1] = q[2] * local[0] - q[0] * local[2] + q[3] * local[1];
	t[2] = q[0] * local[1] - q[1] * local[0] + q[3] * local[2];
	out[0] = p[0] + local[0] + 2.f * (q[1] * t[2] - q[2] * t[1]);
	out[1] = p[1] + local[1] + 2.f * (q[2] * t[0] - q[0] * t[2]);
	out[2] = p[2] + local[2] + 2.f * (q[0] * t[1] - q[1] * t[0]);
}

static float distance(float const a[3], float const b[3])
{
	float x = a[0] - b[0], y = a[1] - b[1], z = a[2] - b[2];

	return sqrtf(x * x + y * y + z * z);
}

/* a sign hung from the world on a hinge along Y at its top edge: struck, it
swings both ways inside its limits, its top edge stays where it hangs, and
the joint's friction brings it to rest hanging down */
static void hinged_sign(void)
{
	rukus_world *world = new_world();
	int sign = new_box(world, 0.05f, 0.5f, 0.5f, 20.f, 0.f, 0.f, 4.5f);
	struct rukus_joint_desc desc;
	float top[3] = { 0.f, 0.f, 0.5f }, anchor[3] = { 0.f, 0.f, 5.f }, at[3];
	float kick[3] = { 20.f, 0.f, 0.f }, low[3] = { 0.f, 0.f, 4.f };
	float least = 0.f, most = 0.f, slip = 0.f, angle;
	int joint, tick;

	rukus_joint_desc_init(&desc);
	desc.kind = RUKUS_JOINT_HINGE;
	desc.body_a = sign;
	memcpy(desc.pivot_a, top, sizeof(top));
	memcpy(desc.pivot_b, anchor, sizeof(anchor));
	desc.axis_a[0] = 0.f, desc.axis_a[1] = 1.f;
	desc.axis_b[0] = 0.f, desc.axis_b[1] = 1.f;
	desc.normal_a[1] = 0.f, desc.normal_a[2] = 1.f;
	desc.normal_b[1] = 0.f, desc.normal_b[2] = 1.f;
	desc.limited = 1;
	desc.limits[0] = -0.6f;
	desc.limits[1] = 0.6f;
	desc.friction = 4.f;
	joint = rukus_joint_create(world, &desc);
	CHECK(joint >= 0, "hinge made");
	CHECK(rukus_joint_enabled(world, joint), "hinge enabled");
	rukus_body_add_impulse(world, sign, kick, low);
	for (tick = 0; tick < 30 * 30; tick++)
	{
		rukus_world_step(world, TICK, 1);
		angle = rukus_joint_position(world, joint);
		if (angle < least) least = angle;
		if (angle > most) most = angle;
		body_point(world, sign, top, at);
		if (distance(at, anchor) > slip) slip = distance(at, anchor);
	}
	CHECK(least < -0.1f && most > 0.1f, "the sign swung both ways: %g .. %g", least, most);
	CHECK(least > -0.65f && most < 0.65f, "inside its limits: %g .. %g", least, most);
	CHECK(slip < 0.02f, "its top edge held: %g m off at most", slip);
	CHECK(fabsf(rukus_joint_position(world, joint)) < 0.05f, "at rest hanging down: %g", rukus_joint_position(world, joint));

	/* let go, it falls */
	rukus_joint_set_enabled(world, joint, 0);
	CHECK(!rukus_joint_enabled(world, joint), "hinge let go");
	for (tick = 0; tick < 30; tick++)
		rukus_world_step(world, TICK, 1);
	body_point(world, sign, top, at);
	CHECK(at[2] < 2.f, "let go, the sign fell: z %g", at[2]);
	rukus_world_destroy(world);
}

/* a lamp hung on a ball: struck sideways it swings on both axes and its
hanging point holds */
static void hanging_lamp(void)
{
	rukus_world *world = new_world();
	int lamp = new_box(world, 0.15f, 0.15f, 0.15f, 5.f, 0.f, 0.f, 4.f);
	struct rukus_joint_desc desc;
	float hang[3] = { 0.f, 0.f, 1.f }, anchor[3] = { 0.f, 0.f, 5.f }, at[3], p[3], q[4];
	float kick[3] = { 6.f, 4.f, 0.f };
	float slip = 0.f, far_x = 0.f, far_y = 0.f;
	int joint, tick;

	rukus_joint_desc_init(&desc);
	desc.body_a = lamp;
	memcpy(desc.pivot_a, hang, sizeof(hang));
	memcpy(desc.pivot_b, anchor, sizeof(anchor));
	joint = rukus_joint_create(world, &desc);
	CHECK(joint >= 0, "ball made");
	rukus_body_add_impulse(world, lamp, kick, NULL);
	for (tick = 0; tick < 150; tick++)
	{
		rukus_world_step(world, TICK, 1);
		body_point(world, lamp, hang, at);
		if (distance(at, anchor) > slip) slip = distance(at, anchor);
		rukus_body_get_transform(world, lamp, p, q);
		if (fabsf(p[0]) > far_x) far_x = fabsf(p[0]);
		if (fabsf(p[1]) > far_y) far_y = fabsf(p[1]);
	}
	CHECK(slip < 0.02f, "the lamp's hanging point held: %g", slip);
	CHECK(far_x > 0.1f && far_y > 0.05f, "it swung on both axes: %g %g", far_x, far_y);
	CHECK(rukus_joint_position(world, joint) == 0.f, "a ball has no position");
	rukus_world_destroy(world);
}

/* a weight on a rod from the world keeps its length; on a soft spring it
bobs about it */
static void rod_and_spring(void)
{
	rukus_world *world = new_world();
	int weight = new_box(world, 0.1f, 0.1f, 0.1f, 2.f, 1.f, 0.f, 5.f);
	int bob = new_box(world, 0.1f, 0.1f, 0.1f, 2.f, 10.f, 0.f, 4.f);
	struct rukus_joint_desc desc;
	float anchor[3] = { 0.f, 0.f, 5.f }, anchor2[3] = { 10.f, 0.f, 5.f }, zero[3] = { 0.f, 0.f, 0.f }, at[3];
	float worst = 0.f, least = 10.f, most = 0.f;
	int tick;

	rukus_joint_desc_init(&desc);
	desc.kind = RUKUS_JOINT_SPRING;
	desc.body_a = weight;
	memcpy(desc.pivot_b, anchor, sizeof(anchor));
	desc.limits[0] = desc.limits[1] = 1.f;
	CHECK(rukus_joint_create(world, &desc) >= 0, "rod made");
	desc.body_a = bob;
	memcpy(desc.pivot_b, anchor2, sizeof(anchor2));
	desc.frequency = 1.f;
	desc.damping = 0.05f;
	CHECK(rukus_joint_create(world, &desc) >= 0, "spring made");
	for (tick = 0; tick < 90; tick++)
	{
		float length;

		rukus_world_step(world, TICK, 1);
		body_point(world, weight, zero, at);
		length = distance(at, anchor);
		if (fabsf(length - 1.f) > worst) worst = fabsf(length - 1.f);
		body_point(world, bob, zero, at);
		length = distance(at, anchor2);
		if (length < least) least = length;
		if (length > most) most = length;
	}
	CHECK(worst < 0.02f, "the rod kept its length: %g off", worst);
	body_point(world, weight, zero, at);
	CHECK(at[2] < 4.9f, "the weight swung down on it: z %g", at[2]);
	CHECK(most > 1.1f && most < 2.f, "the spring stretched under the weight: %g", most);
	CHECK(most - least > 0.1f, "and bobbed: %g .. %g", least, most);
	rukus_world_destroy(world);
}

/* a block on a rail straight down slides to the rail's end and stops,
without turning or leaving the rail */
static void rail(void)
{
	rukus_world *world = new_world();
	int block = new_box(world, 0.2f, 0.2f, 0.2f, 10.f, 0.f, 0.f, 5.f);
	struct rukus_joint_desc desc;
	float p[3], q[4], spin[3] = { 0.f, 0.f, 30.f }, side[3] = { 20.f, 0.f, 0.f };
	int joint, tick;

	rukus_joint_desc_init(&desc);
	desc.kind = RUKUS_JOINT_SLIDER;
	desc.body_a = block;
	desc.pivot_b[2] = 5.f;
	desc.axis_a[0] = 0.f, desc.axis_a[2] = 1.f;
	desc.axis_b[0] = 0.f, desc.axis_b[2] = 1.f;
	desc.limited = 1;
	/* (the world's side from the block's, along the axis: the block going
	down is the world going up) */
	desc.limits[0] = -0.5f;
	desc.limits[1] = 2.f;
	joint = rukus_joint_create(world, &desc);
	CHECK(joint >= 0, "slider made");
	rukus_body_add_angular_impulse(world, block, spin);
	rukus_body_add_impulse(world, block, side, NULL);
	for (tick = 0; tick < 90; tick++)
		rukus_world_step(world, TICK, 1);
	rukus_body_get_transform(world, block, p, q);
	CHECK(fabsf(p[2] - 3.f) < 0.05f, "the block at the rail's end: z %g", p[2]);
	CHECK(fabsf(rukus_joint_position(world, joint) - 2.f) < 0.05f, "the slider says so: %g", rukus_joint_position(world, joint));
	CHECK(fabsf(p[0]) < 0.02f && fabsf(p[1]) < 0.02f, "on the rail: %g %g", p[0], p[1]);
	CHECK(fabsf(q[3]) > 0.999f, "not turned: w %g", q[3]);
	rukus_world_destroy(world);
}

/* a limb on a swing-twist from a fixed trunk stays inside its limits */
static void swing_twist(void)
{
	rukus_world *world = new_world();
	int limb = new_box(world, 0.4f, 0.1f, 0.1f, 4.f, 0.4f, 0.f, 5.f);
	struct rukus_joint_desc desc;
	float end[3] = { -0.4f, 0.f, 0.f }, tip[3] = { 0.4f, 0.f, 0.f }, anchor[3] = { 0.f, 0.f, 5.f }, at[3];
	float spin[3] = { 0.3f, 0.f, 0.f }, kick[3] = { 0.f, 2.f, 0.f };
	float slip, low = 0.f, side = 0.f;
	int tick;

	rukus_joint_desc_init(&desc);
	desc.kind = RUKUS_JOINT_SWING_TWIST;
	desc.body_a = limb;
	memcpy(desc.pivot_a, end, sizeof(end));
	memcpy(desc.pivot_b, anchor, sizeof(anchor));
	desc.limits[0] = -0.3f, desc.limits[1] = 0.3f;
	desc.limits[2] = -0.5f, desc.limits[3] = 0.5f;
	desc.limits[4] = -0.5f, desc.limits[5] = 0.5f;
	desc.friction = 0.5f;
	CHECK(rukus_joint_create(world, &desc) >= 0, "swing-twist made");
	rukus_body_add_angular_impulse(world, limb, spin);
	rukus_body_add_impulse(world, limb, kick, tip);
	for (tick = 0; tick < 300; tick++)
	{
		rukus_world_step(world, TICK, 1);
		body_point(world, limb, tip, at);
		if (5.f - at[2] > low) low = 5.f - at[2];
		if (fabsf(at[1]) > side) side = fabsf(at[1]);
	}
	/* (0.8 m long, 0.5 radians: its tip rests 0.8 sin 0.5 = 0.38 m under its
	line; falling onto the limit it passes it for a tick or two) */
	CHECK(low < 0.6f, "it fell to its limit and little further: %g", low);
	CHECK(side > 0.05f && side < 0.5f, "it swung aside, inside its limit: %g", side);
	body_point(world, limb, end, at);
	slip = distance(at, anchor);
	CHECK(slip < 0.02f, "at rest the limb's end is held: %g", slip);
	body_point(world, limb, tip, at);
	/* (in the pyramid's corner, swung aside as well, a little lower than that;
	let go it would hang 0.8 under) */
	CHECK(5.f - at[2] > 0.3f && 5.f - at[2] < 0.5f, "at rest it hangs at its limit: %g under", 5.f - at[2]);
	rukus_world_destroy(world);
}

/* two boxes joined where they overlap do not push each other apart; set to
meet, they do; a body destroyed takes its joint with it */
static void joined_pair(void)
{
	rukus_world *world = new_world();
	int a = new_box(world, 0.3f, 0.3f, 0.3f, 5.f, 0.f, 0.f, 5.f);
	int b = new_box(world, 0.3f, 0.3f, 0.3f, 5.f, 0.3f, 0.f, 5.f);
	int c = new_box(world, 0.3f, 0.3f, 0.3f, 5.f, 10.f, 0.f, 5.f);
	int d = new_box(world, 0.3f, 0.3f, 0.3f, 5.f, 10.3f, 0.f, 5.f);
	struct rukus_joint_desc desc;
	float pa[3], pb[3], q[4];
	int joint, joint2, tick;

	rukus_joint_desc_init(&desc);
	desc.kind = RUKUS_JOINT_HINGE;
	desc.body_a = a;
	desc.body_b = b;
	desc.pivot_a[0] = 0.15f;
	desc.pivot_b[0] = -0.15f;
	joint = rukus_joint_create(world, &desc);
	CHECK(joint >= 0, "pair joined");
	desc.body_a = c;
	desc.body_b = d;
	desc.collide = 1;
	joint2 = rukus_joint_create(world, &desc);
	CHECK(joint2 >= 0 && joint2 != joint, "second pair joined");
	for (tick = 0; tick < 15; tick++)
		rukus_world_step(world, TICK, 1);
	rukus_body_get_transform(world, a, pa, q);
	rukus_body_get_transform(world, b, pb, q);
	CHECK(fabsf(distance(pa, pb) - 0.3f) < 0.02f, "the joined pair stayed as placed: %g apart", distance(pa, pb));
	CHECK(fabsf(pa[0]) < 0.05f, "and fell straight: x %g", pa[0]);

	/* a joint with a body that is not there */
	desc.body_b = 99;
	CHECK(rukus_joint_create(world, &desc) < 0, "no joint to no body");
	desc.body_b = c;
	CHECK(rukus_joint_create(world, &desc) < 0, "no joint of a body to itself");

	rukus_body_destroy(world, b);
	CHECK(!rukus_joint_enabled(world, joint), "the joint went with its body");
	for (tick = 0; tick < 15; tick++)
		rukus_world_step(world, TICK, 1);
	rukus_joint_destroy(world, joint2);
	rukus_joint_destroy(world, joint2);
	CHECK(!rukus_joint_enabled(world, joint2), "joint destroyed");
	/* (its number is used again) */
	desc.body_a = a;
	desc.body_b = -1;
	desc.collide = 0;
	CHECK(rukus_joint_create(world, &desc) >= 0, "a joint to the world after");
	for (tick = 0; tick < 15; tick++)
		rukus_world_step(world, TICK, 1);
	rukus_world_destroy(world);
}

/* the Warthog's bumper (BEHAVIOR-H2 2.6): a limited hinge of -20 to 20
degrees, pinned to the world where the bumper hangs. Struck, it flaps
inside 20 degrees; scaled loose (as a ragdoll starts), it flaps further.
Writes joints-bumper.csv (tick, angle) when given a folder. */
static const char *folder = NULL;

static float bumper_swing(float scale, FILE *strip)
{
	rukus_world *world = new_world();
	int bumper = new_box(world, 0.05f, 0.6f, 0.3f, 30.f, 0.f, 0.f, 3.f);
	struct rukus_joint_desc desc;
	float kick[3] = { 25.f, 0.f, 0.f }, low[3] = { 0.f, 0.f, 2.7f }, most = 0.f;
	float pivot_a[3], pivot_b[3];
	int joint, tick, a, b;

	rukus_joint_desc_init(&desc);
	desc.kind = RUKUS_JOINT_LIMITED_HINGE;
	desc.body_a = bumper;
	desc.pivot_a[2] = 0.3f;
	desc.axis_a[0] = 0.f, desc.axis_a[1] = 1.f;
	desc.normal_a[1] = 0.f, desc.normal_a[2] = 1.f;
	desc.pin = 1;
	desc.limits[0] = -20.f * 3.14159265f / 180.f;
	desc.limits[1] = 20.f * 3.14159265f / 180.f;
	desc.friction = 2.f;
	joint = rukus_joint_create(world, &desc);
	CHECK(joint >= 0 && rukus_joint_kind(world, joint) == RUKUS_JOINT_LIMITED_HINGE, "the bumper's hinge");
	rukus_joint_bodies(world, joint, &a, &b);
	CHECK(a == bumper && b == -1, "its bodies: %d, %d", a, b);
	rukus_joint_pivots(world, joint, pivot_a, pivot_b);
	CHECK(fabsf(pivot_a[2] - 3.3f) < 1e-3f && distance(pivot_a, pivot_b) < 1e-3f, "pinned where it hangs: %.3f, %.4f",
		pivot_a[2], distance(pivot_a, pivot_b));
	if (scale != 1.f)
		rukus_joint_scale(world, joint, scale, 1.f);
	rukus_body_add_impulse(world, bumper, kick, low);
	for (tick = 0; tick < 90; tick++)
	{
		float angle = rukus_joint_position(world, joint);

		if (strip)
			fprintf(strip, "%d,%.4f\n", tick, angle);
		if (fabsf(angle) > most)
			most = fabsf(angle);
		rukus_world_step(world, TICK, 1);
	}
	rukus_world_destroy(world);
	return most * 180.f / 3.14159265f;
}

static void bumper(void)
{
	FILE *strip = NULL;
	float tight, loose;

	if (folder)
	{
		char path[512];

		snprintf(path, sizeof(path), "%s/joints-bumper.csv", folder);
		strip = fopen(path, "w");
		if (strip)
			fprintf(strip, "tick,angle\n");
	}
	tight = bumper_swing(1.f, strip);
	if (strip)
		fclose(strip);
	loose = bumper_swing(2.f, NULL);
	printf("bumper: %.1f degrees at most, %.1f scaled loose\n", tight, loose);
	CHECK(tight > 15.f && tight < 22.f, "inside 20 degrees: %.1f", tight);
	CHECK(loose > tight + 5.f && loose < 44.f, "loose, further: %.1f", loose);
}

/* a ragdoll's joint from its tag's angles: a limb hung below its pivot,
struck hard sideways, swings no further than its cone */
static void ragdoll_joint(void)
{
	rukus_world *world = new_world();
	int limb = new_box(world, 0.1f, 0.1f, 0.4f, 10.f, 0.f, 0.f, 3.6f);
	struct rukus_joint_desc desc;
	float kick[3] = { 0.f, 15.f, 0.f }, foot[3] = { 0.f, 0.f, 3.2f }, most = 0.f;
	int joint, tick;

	rukus_joint_desc_init(&desc);
	desc.kind = RUKUS_JOINT_RAGDOLL;
	desc.body_a = limb;
	desc.pin = 1;
	/* (forward along the limb, down from the pivot at its top) */
	desc.pivot_a[2] = 0.4f;
	desc.axis_a[0] = 0.f, desc.axis_a[2] = -1.f;
	desc.normal_a[1] = 0.f, desc.normal_a[0] = 1.f;
	desc.limits[0] = -0.3f;
	desc.limits[1] = 0.3f;
	desc.limits[2] = 0.5f;
	desc.limits[3] = -0.4f;
	desc.limits[4] = 0.4f;
	desc.friction = 0.25f;
	joint = rukus_joint_create(world, &desc);
	CHECK(joint >= 0, "the ragdoll joint");
	rukus_body_add_impulse(world, limb, kick, foot);
	for (tick = 0; tick < 60; tick++)
	{
		float p[3], q[4], down_z;

		rukus_world_step(world, TICK, 1);
		rukus_body_get_transform(world, limb, p, q);
		/* (the limb's own z in the world, against straight down) */
		down_z = 1.f - 2.f * (q[0] * q[0] + q[1] * q[1]);
		float swing = acosf(fminf(1.f, fmaxf(-1.f, down_z)));
		if (swing > most)
			most = swing;
	}
	printf("ragdoll joint: swung %.2f rad at most (cone 0.5)\n", most);
	CHECK(most > 0.2f && most < 0.56f, "inside the cone: %.2f", most);
	rukus_world_destroy(world);
}

int main(int count, char **arguments)
{
	struct rukus_hooks hooks = { 0 };

	if (count > 1)
		folder = arguments[1];
	hooks.log = log_line;
	CHECK(rukus_init(&hooks) == 1, "init");
	CHECK(RUKUS_JOINT_STIFF_SPRING == RUKUS_JOINT_SPRING && RUKUS_JOINT_PRISMATIC == RUKUS_JOINT_SLIDER, "the tags' names");
	hinged_sign();
	hanging_lamp();
	rod_and_spring();
	rail();
	swing_twist();
	joined_pair();
	bumper();
	ragdoll_joint();
	if (failures)
	{
		printf("%d failed\n", failures);
		return 1;
	}
	printf("ok\n");
	return 0;
}
