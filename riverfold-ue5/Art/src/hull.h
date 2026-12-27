// Riverfold: rounded bodies of road vehicles, and panes, bands and arches that follow their shape. Not for the game itself.
#pragma once
#include "kit.h"

namespace rv::art {

/** One outline of a body, seen from above: a rectangle with round corners. */
struct Level { double z, front, back, half, round; };

/** A body made of outlines, from low to high. x points forward and y to the left. */
class Hull {
public:
	std::vector<Level> levels;

	/** A quarter of an ellipse on top: `rise` high, and `inset` further in at its end. */
	void Top(double rise, double inset, int steps = 6, double ends = 1);

	Level At(double z) const;
	/** `t` goes from the middle of the front (0) over corner (1 to 2), side (2 to 3) and corner (3 to 4) to the middle of the back (5). `k` is 1 on the left and -1 on the right. */
	V3 P(double t, double z, double k) const;
	V3 Out(double t, double z, double k) const;
	double OnSide(double x, double z) const;           ///< `t` for a place on the side.
	double OnEnd(double u, double z, bool back) const; ///< `t` for a distance along the outline, from the middle of an end.

	void Skin(Shape &s, const std::function<Paint(double z)> &paint) const;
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
	void Pane(Shape &s, const std::function<double(double u, double z)> &t, const std::function<double(double u)> &side, double u0, double u1, double z0, double z1, double corner, double lift, const Paint &paint) const;
};

void Facing(Shape &s, V3 a, V3 b, V3 c, V3 d, V3 na, V3 nb, V3 nc, V3 nd, const Paint &paint); ///< Quad whose front is where its normals point.
/** Curved mudguard over a wheel with its middle at (x, y, z), between two angles; 0 is forward and Pi / 2 up. */
void Fender(Shape &s, V3 at, double r, double width, double a0, double a1, const Paint &paint);
void RoundLamp(Shape &s, V3 at, double r, double deep, const Paint &shell, const Paint &glass, bool back = false); ///< Looks along x.
void PlateNumber(Shape &s, V3 at, bool back);
Frame FaceForward(const Frame &f); ///< Axes for round things that lie along x: z of the new frame is x of the old one.

} // namespace rv::art
