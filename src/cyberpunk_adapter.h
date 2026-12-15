#pragma once
// Cyberpunk 2077 PC 2.51 adapter: finds the game's camera hand-over, look code
// and render-plane camera maker by their instruction prologues and hooks them.
// Included by framewarp.cpp after the core callbacks and divert() exist.
// Only installed when the process executable is Cyberpunk2077.exe.

// The game's function is found by its first instructions (once in the whole
// program, or it is left alone), and made to begin with a jump to ours; ours
// calls a copy of those instructions that jumps back into the rest.
static void hook_frame_camera()
{
	static bool tried = false;
	if (tried)
		return;
	tried = true;
	static const uint8_t first[] = {0x40, 0x53, 0x48, 0x83, 0xEC, 0x40, 0x48, 0x8B, 0xD9, 0x48, 0x81, 0xC1, 0x30, 0x03, 0x00, 0x00, 0xE8};
	static const uint8_t after[] = {0x48, 0x8B, 0x93, 0xB8, 0x06, 0x00, 0x00, 0x48, 0x85, 0xD2};
	const size_t whole = sizeof(first) + 4 + sizeof(after), moved = 16;
	const auto base = reinterpret_cast<uint8_t *>(GetModuleHandleW(nullptr));
	const auto dos = reinterpret_cast<const IMAGE_DOS_HEADER *>(base);
	if (dos->e_magic != IMAGE_DOS_SIGNATURE)
		return;
	const auto nt = reinterpret_cast<const IMAGE_NT_HEADERS *>(base + dos->e_lfanew);
	const IMAGE_SECTION_HEADER *section = IMAGE_FIRST_SECTION(nt);
	uint8_t *target = nullptr;
	int found = 0;
	for (unsigned i = 0; i < nt->FileHeader.NumberOfSections; i++, section++)
	{
		if ((section->Characteristics & IMAGE_SCN_MEM_EXECUTE) == 0 || section->Misc.VirtualSize < whole)
			continue;
		uint8_t *const begin = base + section->VirtualAddress, *const end = begin + section->Misc.VirtualSize - whole;
		for (uint8_t *at = begin; at <= end; at++)
		{
			at = static_cast<uint8_t *>(memchr(at, first[0], end - at + 1));
			if (at == nullptr)
				break;
			if (memcmp(at, first, sizeof(first)) == 0 && memcmp(at + sizeof(first) + 4, after, sizeof(after)) == 0)
			{
				target = at;
				found++;
			}
		}
	}
	if (found != 1)
	{
		say("Frame Warp: this game's hand-over of its camera is not known (%d places like Cyberpunk 2077's): no drawing ahead", found);
		return;
	}
	const bool written = divert(target, moved, reinterpret_cast<void *>(&on_set_frame_camera), reinterpret_cast<void **>(&g_set_frame_camera));
	say("Frame Warp: the game's hand-over of its camera to the frame it draws (Cyberpunk 2077's, at +0x%llX) %s", static_cast<unsigned long long>(target - base),
		written ? "now passes through the add-on: frames can be drawn ahead (framewarp-ahead.txt)" : "could not be changed: no drawing ahead");
}

// The look code is found the same way, by how it begins (up to its first call), and listened to.
static void hook_look_turn()
{
	static bool tried = false;
	if (tried)
		return;
	tried = true;
	static const uint8_t first[] = {
		0x4C, 0x89, 0x4C, 0x24, 0x20, 0x4C, 0x89, 0x44, 0x24, 0x18, 0x55, 0x56, 0x41, 0x54, 0x41, 0x55, 0x41, 0x56, 0x41, 0x57, 0x48, 0x8D,
		0x6C, 0x24, 0x98, 0x48, 0x81, 0xEC, 0x68, 0x01, 0x00, 0x00, 0x44, 0x0F, 0x29, 0x9C, 0x24, 0x00, 0x01, 0x00, 0x00, 0x4C, 0x8B, 0xE2,
		0x44, 0x0F, 0x29, 0xA4, 0x24, 0xF0, 0x00, 0x00, 0x00, 0x48, 0x8B, 0xF1, 0x44, 0x0F, 0x29, 0xAC, 0x24, 0xE0, 0x00, 0x00, 0x00, 0xE8};
	const size_t moved = 16;
	const auto base = reinterpret_cast<uint8_t *>(GetModuleHandleW(nullptr));
	const auto dos = reinterpret_cast<const IMAGE_DOS_HEADER *>(base);
	if (dos->e_magic != IMAGE_DOS_SIGNATURE)
		return;
	const auto nt = reinterpret_cast<const IMAGE_NT_HEADERS *>(base + dos->e_lfanew);
	const IMAGE_SECTION_HEADER *section = IMAGE_FIRST_SECTION(nt);
	uint8_t *target = nullptr;
	int found = 0;
	for (unsigned i = 0; i < nt->FileHeader.NumberOfSections; i++, section++)
	{
		if ((section->Characteristics & IMAGE_SCN_MEM_EXECUTE) == 0 || section->Misc.VirtualSize < sizeof(first))
			continue;
		uint8_t *const begin = base + section->VirtualAddress, *const end = begin + section->Misc.VirtualSize - sizeof(first);
		for (uint8_t *at = begin; at <= end; at++)
		{
			at = static_cast<uint8_t *>(memchr(at, first[0], end - at + 1));
			if (at == nullptr)
				break;
			if (memcmp(at, first, sizeof(first)) == 0)
			{
				target = at;
				found++;
			}
		}
	}
	if (found != 1)
	{
		say("Frame Warp: this game's look code is not known (%d places like Cyberpunk 2077's): what the mouse turns is worked out from the camera", found);
		return;
	}
	g_look_hooked = divert(target, moved, reinterpret_cast<void *>(&on_look_turn), reinterpret_cast<void **>(&g_look_turn));
	say("Frame Warp: the game's look code (Cyberpunk 2077's, at +0x%llX) %s", static_cast<unsigned long long>(target - base),
		g_look_hooked ? "now passes through the add-on: what the mouse turns, and by how much, is taken from it" : "could not be changed: that is worked out from the camera");
}

// Where in the program something that begins like this is, and in how many places.
static uint8_t *find_code(const uint8_t *first, size_t size, int &found)
{
	found = 0;
	const auto base = reinterpret_cast<uint8_t *>(GetModuleHandleW(nullptr));
	const auto dos = reinterpret_cast<const IMAGE_DOS_HEADER *>(base);
	if (dos->e_magic != IMAGE_DOS_SIGNATURE)
		return nullptr;
	const auto nt = reinterpret_cast<const IMAGE_NT_HEADERS *>(base + dos->e_lfanew);
	const IMAGE_SECTION_HEADER *section = IMAGE_FIRST_SECTION(nt);
	uint8_t *target = nullptr;
	for (unsigned i = 0; i < nt->FileHeader.NumberOfSections; i++, section++)
	{
		if ((section->Characteristics & IMAGE_SCN_MEM_EXECUTE) == 0 || section->Misc.VirtualSize < size)
			continue;
		uint8_t *const begin = base + section->VirtualAddress, *const end = begin + section->Misc.VirtualSize - size;
		for (uint8_t *at = begin; at <= end; at++)
		{
			at = static_cast<uint8_t *>(memchr(at, first[0], end - at + 1));
			if (at == nullptr)
				break;
			if (memcmp(at, first, size) == 0)
			{
				target = at;
				found++;
			}
		}
	}
	return target;
}

// The maker of the planes' cameras and the camera's own update, found by how they begin: the first passes through
// the add-on from here on, the second is only called.
static void hook_plane_cameras()
{
	static bool tried = false;
	if (tried)
		return;
	tried = true;
	static const uint8_t maker[] = {
		0x48, 0x8B, 0xC4, 0x48, 0x89, 0x50, 0x10, 0x48, 0x89, 0x48, 0x08, 0x55, 0x53, 0x56, 0x57, 0x41, 0x54, 0x41, 0x55, 0x41, 0x56, 0x41, 0x57, 0x48,
		0x8D, 0xA8, 0xF8, 0xF6, 0xFF, 0xFF, 0x48, 0x81, 0xEC, 0xC8, 0x09, 0x00, 0x00, 0x0F, 0x29, 0x70, 0xA8, 0x4D, 0x8D, 0xA0, 0xE0, 0x00, 0x00, 0x00};
	static const uint8_t update[] = {
		0x4C, 0x8B, 0xDC, 0x49, 0x89, 0x5B, 0x10, 0x57, 0x48, 0x81, 0xEC, 0xF0, 0x00, 0x00, 0x00, 0x41, 0x0F, 0x29, 0x73, 0xE8, 0x4C, 0x8D, 0x49, 0x40,
		0x41, 0x0F, 0x29, 0x7B, 0xD8, 0x4C, 0x8D, 0x41, 0x44, 0x45, 0x0F, 0x29, 0x43, 0xC8, 0x49, 0x8D, 0x43, 0x08, 0x45, 0x0F, 0x29, 0x4B, 0xB8, 0x48};
	const auto base = reinterpret_cast<uint8_t *>(GetModuleHandleW(nullptr));
	int found = 0, found_update = 0;
	uint8_t *const target = find_code(maker, sizeof(maker), found), *const camera_update = find_code(update, sizeof(update), found_update);
	if (found != 1)
	{
		say("Frame Warp: this game's maker of its planes' cameras is not known (%d places like Cyberpunk 2077's)", found);
		return;
	}
	if (found_update == 1)
		g_camera_update = reinterpret_cast<CameraUpdate *>(camera_update);
	g_planes_hooked = divert(target, 15, reinterpret_cast<void *>(&on_plane_cameras), reinterpret_cast<void **>(&g_plane_cameras));
	if (!g_planes_hooked)
		g_camera_update = nullptr;
	say("Frame Warp: the maker of the game's planes' cameras (Cyberpunk 2077's, at +0x%llX) %s; the camera's own update (at +0x%llX) %s", static_cast<unsigned long long>(target - base),
		g_planes_hooked ? "now passes through the add-on" : "could not be changed",
		static_cast<unsigned long long>(found_update == 1 ? camera_update - base : 0),
		g_camera_update != nullptr ? "is known: the gun is drawn with the game's own camera in a frame drawn ahead" :
			"is not known: the gun is left as it is");
}

static void install_cyberpunk_adapter()
{
	// Cyberpunk's handed-over cameras are in a world whose Z axis is up.
	g_world_up.fix(Vec3{0, 0, 1});
	hook_frame_camera();
	views::install();
	hook_look_turn();
	hook_plane_cameras();
}
