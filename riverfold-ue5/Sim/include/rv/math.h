// Riverfold: small vector helpers. Units are metres. Nothing here knows about a game engine.
#pragma once
#include <algorithm>
#include <cmath>
#include <vector>
#include <cfloat>
#include <cstdint>

/*
 * Every computer must get exactly the same numbers. So:
 * - No fused multiply-add and no extra digits: see also the options in CMakeLists.txt and Riverfold.Build.cs.
 * - Only + - * / std::sqrt std::floor std::ceil std::abs std::fmod std::lround and std::ldexp are the same everywhere.
 *   Use Sin, Cos, Atan2, Acos, Tan and Exp from here in place of those in std.
 */
#if defined(_MSC_VER) && !defined(__clang__)
#pragma fp_contract(off)
#elif defined(__clang__)
#pragma STDC FP_CONTRACT OFF
#endif
static_assert(FLT_EVAL_METHOD == 0, "The rules need plain 64-bit floating point");

namespace rv {

constexpr double PI = 3.14159265358979323846;
double Sin(double x); ///< For angles up to about 100,000.
double Cos(double x);
double Tan(double x);
double Atan2(double y, double x);
double Acos(double x);
double Exp(double x);

/**
 * The sides of the world, decided here for all texts, names, the sun and the sea. North is +y. In the picture, who looks along +y has +x at the LEFT, so east is -x.
 * For the same reason Vec2::Left(), a turn from x towards y, lies at the right hand of who looks along the vector.
 */
constexpr double EAST = -1; ///< Times x: metres to the east.

struct Vec2 {
	double x = 0, y = 0;
	bool operator==(const Vec2 &) const = default;
	Vec2 operator+(Vec2 o) const { return {x + o.x, y + o.y}; }
	Vec2 operator-(Vec2 o) const { return {x - o.x, y - o.y}; }
	Vec2 operator*(double s) const { return {x * s, y * s}; }
	double Dot(Vec2 o) const { return x * o.x + y * o.y; }
	double Cross(Vec2 o) const { return x * o.y - y * o.x; }
	double Length() const { return std::sqrt(x * x + y * y); }
	Vec2 Unit() const { double l = Length(); return l > 1e-12 ? Vec2{x / l, y / l} : Vec2{1, 0}; }
	Vec2 Left() const { return {-y, x}; } ///< A quarter turn from x towards y. In the picture that is at the right hand: see EAST.
};

struct Vec3 {
	double x = 0, y = 0, z = 0;
	bool operator==(const Vec3 &) const = default;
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

/** Random numbers that are part of the world. Use each number in its own statement, because C++ does not fix the order within one. */
struct Random {
	uint64_t state = 0;
	uint32_t Next() { this->state += 0x9E3779B97F4A7C15ull; uint64_t z = this->state; z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull; z = (z ^ (z >> 27)) * 0x94D049BB133111EBull; return uint32_t(z >> 32); }
	uint32_t Below(uint32_t limit) { return uint32_t((uint64_t(this->Next()) * limit) >> 32); }
};

/** Smooth noise from -1 to 1, about one hill for each unit. */
double Noise(double x, double y, uint32_t seed);
/** Exactly Noise(x / size, y / size, seed) for the corners of a square metre: (x, y), (x + 1, y), (x, y + 1) and (x + 1, y + 1). */
void NoiseCorners(int x, int y, double size, uint32_t seed, double *out);
/** Exactly the same as Noise(x / size, y / size, seed) for a row of whole x, but quicker. */
class NoiseRow {
public:
	NoiseRow(int x0, int count, double size, uint32_t seed);
	void Fill(double y, double *out) const;
private:
	struct At { int32_t i; double u, su; };
	double size;
	uint32_t seed;
	std::vector<At> at;
};

} // namespace rv
