#pragma once
#include <cassert>
#include <cstdio>

// Offline checks for the signals a probe/heuristic sees on games without adapters.
static void test_probe_fallbacks_and_formats()
{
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
