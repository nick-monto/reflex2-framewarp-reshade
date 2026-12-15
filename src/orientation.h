#pragma once
// Camera direction maths shared by the generic warp path and game adapters.
// Nothing here assumes which world axis points up. A game adapter may fix the
// world up axis; otherwise it is detected from camera_up as the game runs.
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>

struct Vec3
{
	double x, y, z;
};

static Vec3 vec(const float *v)
{
	return {v[0], v[1], v[2]};
}
static double dot(const Vec3 &a, const Vec3 &b)
{
	return a.x * b.x + a.y * b.y + a.z * b.z;
}
static Vec3 cross(const Vec3 &a, const Vec3 &b)
{
	return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
static Vec3 scaled(const Vec3 &a, double by)
{
	return {a.x * by, a.y * by, a.z * by};
}
static Vec3 added(const Vec3 &a, const Vec3 &b)
{
	return {a.x + b.x, a.y + b.y, a.z + b.z};
}
static Vec3 unit(const Vec3 &v)
{
	const double length = std::sqrt(dot(v, v));
	return length > 1e-12 ? Vec3{v.x / length, v.y / length, v.z / length} : Vec3{0, 0, 1};
}

// A camera's three directions in the world.
struct Axes
{
	Vec3 right, up, fwd;
};

// The world's up axis, or the axis best supported by the camera's up so far.
struct UpAxis
{
	// 0..5: +X, -X, +Y, -Y, +Z, -Z. -1: not known yet (falls back to +Z).
	std::atomic<int> code{-1};

	static Vec3 vector(int c)
	{
		static const Vec3 vectors[6] = {
			{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}};
		return c >= 0 && c < 6 ? vectors[c] : Vec3{0, 0, 1};
	}
	static const char *label(int c)
	{
		static const char *labels[6] = {"+X", "-X", "+Y", "-Y", "+Z", "-Z"};
		return c >= 0 && c < 6 ? labels[c] : "unknown";
	}
	bool fixed() const { return code.load(std::memory_order_relaxed) >= 0; }
	void clear() { code.store(-1, std::memory_order_relaxed); }
	void fix(const Vec3 &up)
	{
		const Vec3 u = unit(up);
		int best = 4;
		double most = -2;
		for (int c = 0; c < 6; c++)
		{
			const double d = dot(vector(c), u);
			if (d > most)
			{
				most = d;
				best = c;
			}
		}
		code.store(best, std::memory_order_relaxed);
	}
	// True when this call newly fixed the axis.
	bool observe(const Vec3 &camera_up)
	{
		int current = code.load(std::memory_order_acquire);
		if (current >= 0 || dot(camera_up, camera_up) < 1e-12)
			return false;
		const Vec3 u = unit(camera_up);
		int best = -1;
		double most = -2;
		for (int c = 0; c < 6; c++)
		{
			const double d = dot(vector(c), u);
			if (d > most)
			{
				most = d;
				best = c;
			}
		}
		// A rolled or steeply pitched camera can point its up vector between
		// axes; wait for a clear view instead of guessing.
		if (most < 0.8 || !code.compare_exchange_strong(current, best, std::memory_order_acq_rel))
			return false;
		return true;
	}
	Vec3 get() const { return vector(code.load(std::memory_order_acquire)); }
	const char *name() const { return label(code.load(std::memory_order_acquire)); }
};
inline UpAxis g_world_up;

// `part` of the way from camera `a` to camera `b`, which are not far apart.
static Axes partway(const Axes &a, const Axes &b, double part)
{
	const double rest = 1.0 - part;
	const auto less = [](const Vec3 &v, const Vec3 &along) {
		const double by = dot(v, along);
		return Vec3{v.x - along.x * by, v.y - along.y * by, v.z - along.z * by};
	};
	const auto mix = [&](const Vec3 &u, const Vec3 &v) { return Vec3{u.x * rest + v.x * part, u.y * rest + v.y * part, u.z * rest + v.z * part}; };
	Axes mid;
	mid.fwd = unit(mix(a.fwd, b.fwd));
	mid.right = unit(less(mix(a.right, b.right), mid.fwd));
	mid.up = unit(less(less(mix(a.up, b.up), mid.fwd), mid.right));
	return mid;
}

// Rodrigues rotation of `v` about unit `axis`.
static Vec3 rotated(const Vec3 &v, const Vec3 &axis, double angle)
{
	const double c = std::cos(angle), s = std::sin(angle);
	return added(added(scaled(v, c), scaled(cross(axis, v), s)), scaled(axis, dot(axis, v) * (1 - c)));
}

// The camera turned by `heading` about `up` and then by `pitch` about its
// own right (radians).
static Axes turned_about(const Axes &a, const Vec3 &up, double heading, double pitch)
{
	const Vec3 u = unit(up);
	const Vec3 right = rotated(a.right, u, heading);
	const Vec3 yawed_up = rotated(a.up, u, heading);
	const Vec3 yawed_fwd = rotated(a.fwd, u, heading);
	const Vec3 r = unit(right);
	return {right, rotated(yawed_up, r, pitch), rotated(yawed_fwd, r, pitch)};
}

// The same turn about the detected world up axis.
static Axes turned(const Axes &a, double heading, double pitch)
{
	return turned_about(a, g_world_up.get(), heading, pitch);
}

// Signed heading change around `up` between two forward directions.
static double yaw_between(const Axes &from, const Axes &to, const Vec3 &up)
{
	const Vec3 u = unit(up);
	const auto flat_vector = [&](const Vec3 &v) { return added(v, scaled(u, -dot(v, u))); };
	const Vec3 a = flat_vector(from.fwd), b = flat_vector(to.fwd);
	if (dot(a, a) < 1e-12 || dot(b, b) < 1e-12)
		return 0;
	const Vec3 an = unit(a), bn = unit(b);
	return std::atan2(dot(u, cross(an, bn)), dot(an, bn));
}

// Signed elevation above the horizon along `up`.
static double elevation_of(const Vec3 &fwd, const Vec3 &up)
{
	return std::asin(std::clamp(dot(unit(fwd), unit(up)), -1.0, 1.0));
}
static double pitch_between(const Axes &from, const Axes &to, const Vec3 &up)
{
	const double yaw = yaw_between(from, to, up);
	const Axes mid = turned_about(from, up, yaw, 0);
	return std::atan2(dot(cross(mid.fwd, to.fwd), mid.right), dot(mid.fwd, to.fwd));
}

// Sign of elevation change for a positive `turned_about` pitch. +1 when
// rotating forward about right raises it toward up, -1 on the other handedness.
static double pitch_toward_up(const Axes &a, const Vec3 &up)
{
	return dot(cross(a.right, a.fwd), unit(up)) >= 0 ? 1.0 : -1.0;
}

// Clamp a pitch turn so the aimed camera stays below `steepest` elevation
// both before and after a draw-ahead offset.
static double clamp_turn_pitch(const Axes &a, const Vec3 &up, double lead_pitch, double turn_pitch, double steepest)
{
	const double elevation = elevation_of(a.fwd, up);
	const double sign = pitch_toward_up(a, up);
	const double game_elevation = elevation - sign * lead_pitch;
	if (std::fabs(game_elevation) >= steepest)
		return turn_pitch;
	const double wanted = std::clamp(game_elevation + sign * turn_pitch, -steepest, steepest);
	return sign * (wanted - elevation);
}

// Legacy absolute heading/pitch for game adapters that hand over cameras in a
// world whose Z axis is up (Cyberpunk 2077).
static double heading_of(const Vec3 &fwd)
{
	return std::atan2(fwd.y, fwd.x);
}
static double pitch_of(const Vec3 &fwd)
{
	return std::asin(std::clamp(fwd.z, -1.0, 1.0));
}
static double wrapped(double angle)
{
	const double pi = 3.14159265358979323846;
	while (angle > pi)
		angle -= 2 * pi;
	while (angle < -pi)
		angle += 2 * pi;
	return angle;
}
static double between(const Vec3 &a, const Vec3 &b)
{
	return std::acos(std::clamp(dot(a, b), -1.0, 1.0));
}

// World to view for a camera at the origin (the warp turns, it does not
// move, so both cameras are put there): rows are the world's axes, columns
// the camera's right, up and forward.
static void world_to_view(const Axes &a, float out[16])
{
	const float m[16] = {
		static_cast<float>(a.right.x), static_cast<float>(a.up.x), static_cast<float>(a.fwd.x), 0,
		static_cast<float>(a.right.y), static_cast<float>(a.up.y), static_cast<float>(a.fwd.y), 0,
		static_cast<float>(a.right.z), static_cast<float>(a.up.z), static_cast<float>(a.fwd.z), 0,
		0, 0, 0, 1};
	memcpy(out, m, sizeof(m));
}

// The same for a camera that stands `at` from where the world is counted from.
static void world_to_view_at(const Axes &a, const double at[3], float out[16])
{
	world_to_view(a, out);
	out[12] = static_cast<float>(-(at[0] * a.right.x + at[1] * a.right.y + at[2] * a.right.z));
	out[13] = static_cast<float>(-(at[0] * a.up.x + at[1] * a.up.y + at[2] * a.up.z));
	out[14] = static_cast<float>(-(at[0] * a.fwd.x + at[1] * a.fwd.y + at[2] * a.fwd.z));
}

// From one place to another, if that is a step: not nothing (a tenth of a millimetre) and not a jump (a metre).
static bool stepped(const double from[3], const double to[3], double out[3])
{
	const double step[3] = {to[0] - from[0], to[1] - from[1], to[2] - from[2]};
	const double far_off = std::sqrt(step[0] * step[0] + step[1] * step[1] + step[2] * step[2]);
	const bool is = far_off > 1e-4 && far_off < 1.0;
	for (int i = 0; i < 3; i++)
		out[i] = is ? step[i] : 0.0;
	return is;
}
