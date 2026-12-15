#pragma once
#include <cassert>
#include <cmath>
#include <cstdio>

// Camera maths used by the generic path must not depend on a Z-up world.
static void test_orientation()
{
	UpAxis up;
	assert(!up.fixed());
	assert(up.get().z == 1);  // fallback until a clear camera_up is seen
	assert(!up.observe({0, 0, 0}));
	assert(!up.observe(unit({1, 1, 1})));  // too diagonal to trust
	assert(up.observe({0, 1, 0}));
	assert(up.fixed() && up.get().y == 1);
	assert(!up.observe({0, 0, 1}));  // already fixed

	const Axes zup{{1, 0, 0}, {0, 0, 1}, {0, 1, 0}};
	{
		g_world_up.clear();
		const Axes a = turned(zup, 0.17, 0.11);
		assert(std::fabs(yaw_between(zup, a, {0, 0, 1}) - 0.17) < 1e-9);
		assert(std::fabs(pitch_between(zup, a, {0, 0, 1}) - 0.11) < 1e-9);
	}
	{
		const Axes yup{{1, 0, 0}, {0, 1, 0}, {0, 0, -1}};
		const Vec3 axis = up.get();
		const Axes a = turned_about(yup, axis, 0.17, 0.11);
		assert(std::fabs(yaw_between(yup, a, axis) - 0.17) < 1e-9);
		assert(std::fabs(pitch_between(yup, a, axis) - 0.11) < 1e-9);
		const Axes pitched = turned_about(yup, axis, 0.4, 0.3);
		const Axes next = turned_about(pitched, axis, -0.12, 0.08);
		assert(std::fabs(yaw_between(pitched, next, axis) + 0.12) < 1e-9);
		assert(std::fabs(pitch_between(pitched, next, axis) - 0.08) < 1e-9);
	}
	// Pitch clamp works in either handedness and with draw-ahead lead.
	for (const Axes &base : {Axes{{1, 0, 0}, {0, 0, 1}, {0, 1, 0}}, Axes{{1, 0, 0}, {0, 1, 0}, {0, 0, -1}}})
	{
		const Vec3 axis = dot(base.up, {0, 0, 1}) > 0.5 ? Vec3{0, 0, 1} : Vec3{0, 1, 0};
		const Axes high = turned_about(base, axis, 0, 1.2);
		const double lead = 0.4;
		const double clamped = clamp_turn_pitch(high, axis, lead, 1.0, 1.4);
		const Axes aim = turned_about(high, axis, 0, clamped);
		const double sign = pitch_toward_up(high, axis);
		const double game = elevation_of(high.fwd, axis) - sign * lead;
		const double wanted = std::clamp(game + sign * 1.0, -1.4, 1.4);
		assert(std::fabs(elevation_of(aim.fwd, axis) - wanted) < 1e-9);
	}
	g_world_up.clear();
	puts("PASS generic camera orientation: axis detection, Z-up and Y-up turns, pitch clamp");
}
