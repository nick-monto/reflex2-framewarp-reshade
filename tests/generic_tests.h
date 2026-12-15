#pragma once
#include <cassert>
#include <cmath>
#include <cstdio>

static uint32_t passthrough_constants(const sl::Constants &, const sl::FrameToken &, const sl::ViewportHandle &)
{
	return 0;
}

// Generic Streamline game: no game-specific hooks, no markers, Y-up world.
static void test_generic_streamline()
{
	const auto saved_set_constants = g_set_constants;
	const bool saved_sim_marker = g_sim_marker_seen.exchange(false);
	const bool saved_present_marker = g_present_marker_seen.exchange(false);
	g_world_up.clear();
	g_set_constants = passthrough_constants;
	g_look_hooked = false;
	g_axis[0] = Axis{};
	g_axis[1] = Axis{};
	g_checks[0] = g_checks[1] = Checks{};
	g_built = Built{};
	g_camera_seen.store(false);
	g_marker_fallback_said.store(false);
	g_mouse_x.store(0);
	g_mouse_y.store(0);
	g_game_took.store(0);
	EnterCriticalSection(&g_lock);
	for (Frame &frame : g_frames)
		frame = Frame{};
	LeaveCriticalSection(&g_lock);

	sl::ViewportHandle viewport = {};
	cap_tests::Token token;
	Axes axes{{1, 0, 0}, {0, 1, 0}, {0, 0, -1}};  // Y-up, looking along -Z
	const double step_x = 0.12, step_y = 0.05;
	const int frames = 14;
	for (int i = 0; i < frames; i++)
	{
		if (i != 0)
			axes = turned_about(axes, {0, 1, 0}, step_x, step_y);
		sl::Constants c = {};
		const float right[3] = {static_cast<float>(axes.right.x), static_cast<float>(axes.right.y), static_cast<float>(axes.right.z)};
		const float up[3] = {static_cast<float>(axes.up.x), static_cast<float>(axes.up.y), static_cast<float>(axes.up.z)};
		const float fwd[3] = {static_cast<float>(axes.fwd.x), static_cast<float>(axes.fwd.y), static_cast<float>(axes.fwd.z)};
		memcpy(c.camera_right, right, sizeof(right));
		memcpy(c.camera_up, up, sizeof(up));
		memcpy(c.camera_fwd, fwd, sizeof(fwd));
		c.camera_fov = 1.f;
		c.camera_pos[0] = c.camera_pos[1] = c.camera_pos[2] = 0;
		g_mouse_x.store(100 * i);
		g_mouse_y.store(50 * i);
		token.id = static_cast<uint32_t>(i + 10);
		on_set_constants(c, token, viewport);
		const Frame &frame = g_frames[token.id & 63];
		assert(frame.has_camera && frame.has_mouse);
	}
	assert(g_world_up.fixed() && g_world_up.get().y == 1);
	assert(g_axis[0].known && g_axis[1].known);
	assert(std::fabs(g_axis[0].per_count - step_x / 100.0) < 1e-5);
	assert(std::fabs(g_axis[1].per_count - step_y / 50.0) < 1e-5);
	assert(std::fabs(g_axis[0].per_count - g_axis[1].per_count) > 1e-4);
	assert(g_marker_fallback_said.load());
	assert(g_camera_seen.load());

	// Restore defaults for the adapter-specific tests that follow.
	g_set_constants = saved_set_constants;
	g_sim_marker_seen.store(saved_sim_marker);
	g_present_marker_seen.store(saved_present_marker);
	g_world_up.clear();
	g_axis[0] = Axis{};
	g_axis[1] = Axis{};
	g_checks[0] = g_checks[1] = Checks{};
	g_built = Built{};
	g_camera_seen.store(false);
	g_marker_fallback_said.store(false);
	g_mouse_x.store(0);
	g_mouse_y.store(0);
	g_game_took.store(0);
	EnterCriticalSection(&g_lock);
	for (Frame &frame : g_frames)
		frame = Frame{};
	LeaveCriticalSection(&g_lock);
	puts("PASS generic Streamline: Y-up detection, mouse fallback without markers, yaw/pitch learning");
}
