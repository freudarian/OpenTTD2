// Riverfold: rounded bodies of road vehicles, and panes, bands and arches that follow their shape. Not for the game itself.
#pragma once
#include "rvart/safe.h"
#include "kit.h"

namespace rv::art {

/** One outline of a body, seen from above: a rectangle with round corners. */
struct Level { double z, front, back, half, round; };

/** A body made of outlines, from low to high. x points forward and y to the left. */
class Hull {
public:
	std::vector<Level> levels;
	double step = .12; ///< Width of the parts of a pane. Large where a body is flat.

	/** A quarter of an ellipse on top: `rise` high, and `inset` further in at its end. */
	void Top(double rise, double inset, int steps = 6, double ends = 1);

	Level At(double z) const;
	/** `t` goes from the middle of the front (0) over corner (1 to 2), side (2 to 3) and corner (3 to 4) to the middle of the back (5). `k` is 1 on the left and -1 on the right. */
	V3 P(double t, double z, double k) const;
	V3 Out(double t, double z, double k) const;
	double OnSide(double x, double z) const;           ///< `t` for a place on the side.
	double OnEnd(double u, double z, bool back) const; ///< `t` for a distance along the outline, from the middle of an end.

	void Skin(Shape &s, const SafeFunction<Paint(double z)> &paint) const;
	/** Raised piece on the side, such as a window. `corner` is the radius of its corners. */
	void Side(Shape &s, double k, double x0, double x1, double z0, double z1, double corner, double lift, const Paint &paint) const;
	/** The same on an end. u goes to the left, and may go around the corners. */
	void End(Shape &s, bool back, double u0, double u1, double z0, double z1, double corner, double lift, const Paint &paint) const;
	void Band(Shape &s, double z0, double z1, double lift, const Paint &paint) const; ///< All around.
	/** Dark arch over a wheel, with a lip. */
	void Arch(Shape &s, double k, double x, double wheel, double r, const Paint &lip) const;
	/** Window with a frame. */
	void Window(Shape &s, double k, double x0, double x1, double z0, double z1, double corner, const Paint &frame) const;
	void EndWindow(Shape &s, bool back, double u0, double u1, double z0, double z1, double corner, const Paint &frame) const;
private:
	void Pane(Shape &s, const SafeFunction<double(double u, double z)> &t, const SafeFunction<double(double u)> &side, double u0, double u1, double z0, double z1, double corner, double lift, const Paint &paint) const;
};

void Facing(Shape &s, V3 a, V3 b, V3 c, V3 d, V3 na, V3 nb, V3 nc, V3 nd, const Paint &paint); ///< Quad whose front is where its normals point.
/** Curved mudguard over a wheel with its middle at (x, y, z), between two angles; 0 is forward and Pi / 2 up. */
void Fender(Shape &s, V3 at, double r, double width, double a0, double a1, const Paint &paint);
void RoundLamp(Shape &s, V3 at, double r, double deep, const Paint &shell, const Paint &glass, bool back = false); ///< Looks along x.
void PlateNumber(Shape &s, V3 at, bool back);
Frame FaceForward(const Frame &f); ///< Axes for round things that lie along x: z of the new frame is x of the old one.

/** Paint on the sides of a body: lines, spots and animals that follow its shape, the same on the left and on the right. Places are {x, height, 0}. */
class Painting {
public:
	SafeFunction<V3(double x, double z, double k, V3 *out)> on; ///< Place on the body and the way that it looks there. `k` is 1 on the left and -1 on the right.
	double step = .3;                                           ///< Longest side of a triangle. Smaller where the body is round.
	double lift = .014;
	void Spot(Shape &s, V3 at, double rx, double rz, const Paint &paint, double lean = 0, int sides = 18) const;
	/** Shape around its middle. Every corner must be seen from there. */
	void Patch(Shape &s, V3 middle, std::span<const V3> corners, const Paint &paint) const;
	void Line(Shape &s, std::span<const V3> path, const Paint &paint) const; ///< {x, height, half of its width}.
	/* Animals that look forward. `at` is the middle and `size` about the length. */
	void Bison(Shape &s, V3 at, double size, const Paint &paint) const;
	void Swift(Shape &s, V3 at, double size, double lean, const Paint &paint) const;    ///< Flies.
	void Wagtail(Shape &s, V3 at, double size, const Paint &paint, const Paint &breast) const; ///< Stands.
	void Stork(Shape &s, V3 at, double size, const Paint &paint, const Paint &bill, const Paint &cloth) const; ///< Flies, with a bundle.
private:
	void Tri(Shape &s, double k, V3 a, V3 b, V3 c, const Paint &paint, int deep = 0) const;
};
Painting PaintingOn(const Hull &h, double step = .3);

/* Colours and parts that many vehicles share. */
namespace vehicle {
	inline const Paint Livery = Made(Surface::Metal, 0xFFFFFF, .34, true), Ivory = Second(Made(Surface::Metal, 0xF7EDD6, .36)), Black = Made(Surface::Metal, 0x26272B, .5), Rubber = Made(Surface::Plain, 0x232122, .9), Chrome = Made(Surface::Metal, 0xDDE0E0, .16), Night = Made(Surface::Plain, 0x241E1A, .95), Red = Made(Surface::Lamp, 0xE8402E, .3), Amber = Made(Surface::Lamp, 0xF6A02C, .3), Seat = Made(Surface::Cloth, 0x9A5B3A, .85), Floor = Made(Surface::Wood, 0xA8784C, .8), Silver = Made(Surface::Metal, 0xB9BEC2, .35);
}
Frame AlongY(const Frame &g); ///< Axes for a round thing that lies along y.
/** Dark opening behind a door, with a step. `k` as in Hull. */
void Doorway(Shape &s, const Hull &h, double k, double x, double wide, double low, double high);
/** Board above the windscreen that says where the bus goes. Its letters are only shapes, so that it fits every language. */
void Board(Shape &s, const Hull &h, bool back, double half, double z0, double z1, const Paint &letters, const Paint &frame);
extern thread_local bool no_wipers; ///< Set while the hood that a driver sees is made.
void Wiper(Shape &s, const Hull &h, double u, double z, double lean, double high = .42);
void Mirror(Shape &s, V3 at, double k, double size);
/** Person that sits, with the seat at the origin, looking along x. */
void Person(Shape &s, V3 at, const Paint &coat, const Paint &hat, bool cap);
/** An empty seat on an open deck, for who comes on board: see board.h. `at` is where Person would sit, and `way` 1 or -1 along x. */
void OpenSeat(const Shape &s, V3 at, double way = 1);
extern thread_local std::vector<Frame> *open_seats; ///< Where OpenSeat writes them down, while FindBoard looks.
/* Of trucks and vans. */
void Letter(Shape &s, const Hull &h, double k, double x, double z, double size);
void BackDoors(Shape &s, const Hull &h, double half, double z0, double z1, const Paint &paint, bool windows);
void Radiator(Shape &s, double x, double half, double z0, double z1, const Paint &shell);
void Chassis(Shape &s, double x0, double x1, double z, double half, std::initializer_list<double> axles, double wheel);
/** Bench along y, for two or more. It looks along x when `way` is 1. */
void Bench(Shape &s, V3 at, double half, double way);

} // namespace rv::art
