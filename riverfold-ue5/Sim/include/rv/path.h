// Riverfold: lines made of straight parts and parts of circles, and gentle heights along them.
#pragma once
#include "rv/math.h"
#include <map>
#include <vector>

namespace rv {

struct Arc {
	Vec2 start, dir;       ///< The direction has length 1.
	double curve = 0;      ///< One divided by the radius. Above 0 it bends from x towards y.
	double length = 0;
	Vec2 At(double s) const;
	Vec2 Direction(double s) const;
	template <class S, class A> static void Fields(S &s, A &a) { a(s.start.x, s.start.y, s.dir.x, s.dir.y, s.curve, s.length); }
};

class Path {
public:
	std::vector<Arc> arcs;
	double length = 0;

	Vec2 At(double s) const;
	Vec2 Direction(double s) const;
	double Curve(double s) const;
	double SmallestRadius() const; ///< 1e9 for a straight line.
	double Turn() const;           ///< All bends together, in radians.
	Path Part(double from, double to) const;
	Path Reversed() const;
	Path Beside(double left) const; ///< At the same distance everywhere, to the left. Empty when a bend is too tight for it.
	void Append(const Path &other) { for (const Arc &a : other.arcs) this->Add(a); }
	std::vector<Vec2> Points(int count) const; ///< At equal distances, with both ends.

	static Path Straight(Vec2 a, Vec2 b);
	static Path Bend(Vec2 a, Vec2 dir, Vec2 b);             ///< One arc that leaves a in a direction and reaches b.
	static Path Join(Vec2 a, Vec2 dir_a, Vec2 b, Vec2 dir_b); ///< Two arcs with the given direction of travel at each end.
	/** The same with two bends of this radius and a straight part between them: the shortest one. Often fits where Join is too tight. Empty when it is not possible. */
	static Path Round(Vec2 a, Vec2 dir_a, Vec2 b, Vec2 dir_b, double radius);

private:
	size_t Find(double &s) const;
	void Add(const Arc &arc);
};

/** What the height along a line must do. */
struct ProfileWish {
	double spacing;                      ///< Metres between the values.
	std::vector<double> ground;          ///< The heights to follow where possible.
	std::map<int, double> fixed;         ///< Values that must be met. The first and the last are needed.
	bool has_start = false, has_end = false;
	double start = 0, end = 0;           ///< Slope at the ends, in the direction of the line.
	double limit;                        ///< Steepest slope.
	double soft;                         ///< Metres over which the slope changes.
};

/** Heights along a line. Where the fixed values are too far apart the result is steeper than the limit. */
std::vector<double> Profile(const ProfileWish &wish);

} // namespace rv
