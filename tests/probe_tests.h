#pragma once
#include <cassert>
#include <cstdio>

static uint32_t passthrough_tag_for_frame(const sl::FrameToken &, const sl::ViewportHandle &, const sl::ResourceTag *, uint32_t, void *)
{
	return 23;
}

// Offline checks for the signals a probe/heuristic sees on games without adapters.
static void test_probe_fallbacks_and_formats()
{
	// Dynamic Streamline lookup stores the real entry point and returns our hook; unknown names pass through.
	SetConstants *const saved_constants = g_set_constants;
	SetTagForFrame *const saved_tag_for_frame = g_set_tag_for_frame;
	g_set_constants = nullptr;
	g_set_tag_for_frame = nullptr;
	const FARPROC fake_constants = reinterpret_cast<FARPROC>(&passthrough_constants);
	const FARPROC fake_tag_for_frame = reinterpret_cast<FARPROC>(&passthrough_tag_for_frame);
	assert(streamline_dynamic_hook("slSetConstants", fake_constants) == reinterpret_cast<FARPROC>(&on_set_constants));
	assert(reinterpret_cast<void *>(g_set_constants) == reinterpret_cast<void *>(fake_constants));
	assert(streamline_dynamic_hook("slSetTagForFrame", fake_tag_for_frame) == reinterpret_cast<FARPROC>(&on_set_tag_for_frame));
	assert(reinterpret_cast<void *>(g_set_tag_for_frame) == reinterpret_cast<void *>(fake_tag_for_frame));
	assert(streamline_dynamic_hook("unrelatedFunction", fake_constants) == fake_constants);
	// Streamline's frame-based tag API forwards through the same tag handling.
	g_set_tag_for_frame = passthrough_tag_for_frame;
	cap_tests::Token token;
	sl::ViewportHandle viewport = {};
	assert(on_set_tag_for_frame(token, viewport, nullptr, 0, nullptr) == 23);
	g_set_tag_for_frame = saved_tag_for_frame;
	g_set_constants = saved_constants;
	// Present markers win over the latest camera hand-off.
	assert(resolve_present_index(true, 12, 13, 13) == 12);
	assert(resolve_present_index(true, 15, 16, 14) == 15);
	// Without present markers, use the newest camera; token zero is valid.
	assert(resolve_present_index(false, NO_FRAME, 17, NO_FRAME) == 17);
	assert(resolve_present_index(false, 7, 8, 7) == 8);
	assert(resolve_present_index(false, 4, 0, 4) == 0);
	// If neither marker nor camera is known yet, keep the previous present index.
	assert(resolve_present_index(false, NO_FRAME, NO_FRAME, NO_FRAME) == NO_FRAME);
	assert(resolve_present_index(false, 8, NO_FRAME, 8) == 8);
	// A marker arriving after a camera fallback takes over on the next present.
	assert(resolve_present_index(false, 0, 18, 0) == 18);
	assert(resolve_present_index(true, 19, 20, 18) == 19);

	// Back-buffer formats the warp can write; everything else falls back to no warp.
	assert(warp_format(DXGI_FORMAT_R8G8B8A8_UNORM) == DXGI_FORMAT_R8G8B8A8_UNORM);
	assert(warp_format(DXGI_FORMAT_R8G8B8A8_UNORM_SRGB) == DXGI_FORMAT_R8G8B8A8_UNORM);
	assert(warp_format(DXGI_FORMAT_R10G10B10A2_UNORM) == DXGI_FORMAT_R10G10B10A2_UNORM);
	assert(warp_format(DXGI_FORMAT_R16G16B16A16_FLOAT) == DXGI_FORMAT_R16G16B16A16_FLOAT);
	assert(warp_format(DXGI_FORMAT_B8G8R8A8_UNORM) == DXGI_FORMAT_UNKNOWN);
	assert(warp_format(DXGI_FORMAT_B8G8R8A8_UNORM_SRGB) == DXGI_FORMAT_UNKNOWN);
	assert(warp_format(DXGI_FORMAT_R16G16B16A16_TYPELESS) == DXGI_FORMAT_UNKNOWN);
	assert(warp_format(DXGI_FORMAT_UNKNOWN) == DXGI_FORMAT_UNKNOWN);

	assert(hud_format(DXGI_FORMAT_R8G8B8A8_UNORM_SRGB) == DXGI_FORMAT_R8G8B8A8_UNORM);
	assert(hud_format(DXGI_FORMAT_R10G10B10A2_UNORM) == DXGI_FORMAT_R10G10B10A2_UNORM);
	assert(hud_format(DXGI_FORMAT_R16G16B16A16_FLOAT) == DXGI_FORMAT_UNKNOWN);
	puts("PASS present/camera fallback ordering and warp format mapping");
}
