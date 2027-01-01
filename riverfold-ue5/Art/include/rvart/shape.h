// Riverfold: shapes of models, made by code. Units are metres. Nothing here knows about a game engine.
#pragma once
#include "rvart/safe.h"
#include <cmath>
#include <cstdint>
#include <initializer_list>
#include <span>
#include <vector>

namespace rv::art {

constexpr double Pi = 3.14159265358979323846;

struct V3 {
	double x = 0, y = 0, z = 0;
	constexpr V3 operator+(V3 o) const { return {x + o.x, y + o.y, z + o.z}; }
	constexpr V3 operator-(V3 o) const { return {x - o.x, y - o.y, z - o.z}; }
	constexpr V3 operator*(double s) const { return {x * s, y * s, z * s}; }
	constexpr V3 operator-() const { return {-x, -y, -z}; }
};
constexpr double Dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
constexpr V3 Cross(V3 a, V3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
inline double Len(V3 a) { return std::sqrt(Dot(a, a)); }
inline V3 Norm(V3 a) { const double l = Len(a); return l > 1e-12 ? a * (1 / l) : V3{0, 0, 1}; }
constexpr V3 Mix(V3 a, V3 b, double t) { return a + (b - a) * t; }

/** Repeatable random numbers. Draw one number for each statement: compilers differ in the order within one. */
class Random {
public:
	explicit Random(uint64_t seed) : state(seed) { this->Bits(); }
	uint64_t Bits()
	{
		uint64_t v = this->state += 0x9E3779B97F4A7C15ull;
		v = (v ^ (v >> 30)) * 0xBF58476D1CE4E5B9ull;
		v = (v ^ (v >> 27)) * 0x94D049BB133111EBull;
		return v ^ (v >> 31);
	}
	double Unit() { return static_cast<double>(this->Bits() >> 11) * 0x1p-53; }
	double In(double low, double high) { return low + (high - low) * this->Unit(); }
	double Around(double size) { return this->In(-size, size); }
	int Below(int count) { return static_cast<int>(this->Bits() % static_cast<uint64_t>(count)); }
	bool Chance(double p) { return this->Unit() < p; }

private:
	uint64_t state;
};

/** What something is made of. The material in the engine adds fine grain from it. */
enum class Surface : uint8_t { Plain, Plaster, Brick, Stone, Wood, Tile, Metal, Glass, Leaf, Lamp, Cloth, End };

struct Paint {
	V3 rgb{1, 1, 1};    ///< Linear light.
	double rough = .8;
	Surface surface = Surface::Plain;
	bool tinted = false; ///< The colour of the instance multiplies this one.
	bool second = false; ///< The second colour of a company does, see BothPaints. Without one it stays as it is.

	Paint Times(double f) const { Paint p = *this; p.rgb = p.rgb * f; return p; }
};
/**
 * Two colours in the three numbers of Placement::tint, for the vehicles of a company that has chosen two. One colour alone stays as it is, and M_Art tells them
 * apart: 2, 4, 6... is added for the second one.
 */
V3 BothPaints(V3 first, V3 second);
V3 FirstOf(V3 tint);
V3 SecondOf(V3 tint); ///< White for one colour alone.
/** Colour written as in a paint program. */
V3 Rgb(uint32_t hex);
Paint Made(Surface surface, uint32_t hex, double rough = .8, bool tinted = false);

/** Axes to build in. For things on a wall: x points out of the wall, y along it and z up. */
struct Frame {
	V3 o, x{1, 0, 0}, y{0, 1, 0}, z{0, 0, 1};
	V3 At(V3 p) const { return this->o + this->Way(p); }
	V3 Way(V3 d) const { return this->x * d.x + this->y * d.y + this->z * d.z; }
	Frame Moved(V3 by) const { Frame f = *this; f.o = this->At(by); return f; }
	Frame Turned(double yaw) const; ///< Around z, from x to y.
	Frame Tipped(double angle) const; ///< Around y, so that x goes down.
	Frame Rolled(double angle) const; ///< Around x, from y to z.
};

struct Triangle {
	V3 p[3], n[3]; ///< (p1 - p0) x (p2 - p0) points outwards.
	Paint paint;
};

/** Collects triangles. */
class Shape {
public:
	std::vector<Triangle> triangles;
	Frame at;
	SafeFunction<V3(V3)> warp; ///< Moves each corner at the end, for things that sag or lean.

	void Tri(V3 a, V3 b, V3 c, const Paint &paint);
	void Tri(V3 a, V3 b, V3 c, V3 na, V3 nb, V3 nc, const Paint &paint);
	void Quad(V3 a, V3 b, V3 c, V3 d, const Paint &paint);
	void Quad(const V3 (&p)[4], const V3 (&n)[4], const Paint &paint);
	/** Box with bevelled edges, so that they catch the light. */
	void Box(V3 low, V3 high, const Paint &paint, double bevel = .012);
	/** Beam from one place to another. `side` is the way of its width. */
	void Beam(V3 a, V3 b, V3 side, double width, double height, const Paint &paint, double bevel = .012);
	void Bar(V3 a, V3 b, double r0, double r1, int sides, const Paint &paint, bool caps = true);
	/** Bent bar through several places. */
	void Tube(std::span<const V3> points, double r0, double r1, int sides, const Paint &paint);
	struct Ring { double r, z; };
	/** Round shape around a vertical line, from low to high. */
	void Lathe(V3 foot, std::initializer_list<Ring> rings, int sides, const Paint &paint);
	void Blob(V3 middle, V3 radius, int sides, const Paint &paint);
	/** Flat shape in y and z, with a thickness from x0 to x1. It must be convex. */
	void Plate(std::span<const V3> outline, double x0, double x1, const Paint &paint);
};

} // namespace rv::art
