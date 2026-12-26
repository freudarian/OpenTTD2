// Riverfold: small vector helpers. Units are metres. Nothing here knows about a game engine.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace rv {

struct Vec2 {
	double x = 0, y = 0;
	Vec2 operator+(Vec2 o) const { return {x + o.x, y + o.y}; }
	Vec2 operator-(Vec2 o) const { return {x - o.x, y - o.y}; }
	Vec2 operator*(double s) const { return {x * s, y * s}; }
	double Dot(Vec2 o) const { return x * o.x + y * o.y; }
	double Cross(Vec2 o) const { return x * o.y - y * o.x; }
	double Length() const { return std::sqrt(x * x + y * y); }
	Vec2 Unit() const { double l = Length(); return l > 1e-12 ? Vec2{x / l, y / l} : Vec2{1, 0}; }
	Vec2 Left() const { return {-y, x}; } ///< A quarter turn from x towards y.
};

struct Vec3 {
	double x = 0, y = 0, z = 0;
	Vec2 XY() const { return {x, y}; }
};

inline double Clamp01(double v) { return std::clamp(v, 0.0, 1.0); }
inline double Lerp(double a, double b, double t) { return a + (b - a) * t; }
inline double SmoothStep(double lo, double hi, double v) { double t = Clamp01((v - lo) / (hi - lo)); return t * t * (3 - 2 * t); }

inline uint32_t Hash(int32_t x, int32_t y, uint32_t seed)
{
	uint32_t h = seed + uint32_t(x) * 0x9E3779B1u + uint32_t(y) * 0x85EBCA77u;
	h ^= h >> 15; h *= 0x2C1B3C6Du;
	h ^= h >> 12; h *= 0x297A2D39u;
	return h ^ (h >> 15);
}
inline double Hash01(int32_t x, int32_t y, uint32_t seed) { return Hash(x, y, seed) * (1.0 / 4294967296.0); }

/** Smooth noise from -1 to 1, about one hill for each unit. */
double Noise(double x, double y, uint32_t seed);

} // namespace rv
