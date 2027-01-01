// Riverfold: colours and parts that many trains share. Not for the game itself.
#pragma once
#include "kit.h"

namespace rv::art {

class Hull;

namespace rail {
	inline const Paint Livery = Made(Surface::Metal, 0xFFFFFF, .38, true), Black = Made(Surface::Metal, 0x2B2C2F, .5), Lining = Second(Made(Surface::Plain, 0xF0D9A0, .5)), Signal = Made(Surface::Plain, 0xB8372C, .5), Copper = Made(Surface::Metal, 0xC97B4A, .3), Steel = Made(Surface::Metal, 0xB9B6AE, .28), Pale = Second(Made(Surface::Plain, 0xF4EAD2, .5)), Night = Made(Surface::Plain, 0x1E1B1A, .9), Stuff = Made(Surface::Stone, 0xFFFFFF, .85, true), Roofing = Made(Surface::Cloth, 0xD8D2C4, .8);
}

/** Axes for a round thing that lies along x, or along y. */
Frame AlongX(const Frame &g);
/** Smooth sheet that follows places in y and z, from right to left over the top, from x0 to x1. It has a thickness. */
void Sheet(Shape &s, const std::vector<V3> &line, double x0, double x1, double thick, const Paint &paint, const Paint &below);
/** Half round roof over a width, as places for Sheet. */
std::vector<V3> Arc(double half, double foot, double rise, int parts);
/** Thin painted lines around a panel on a side. `k` is 1 on the left and -1 on the right. */
void Lined(Shape &s, double k, double y, double x0, double x1, double z0, double z1, const Paint &paint = rail::Lining, double wide = .022);
void Rivets(Shape &s, V3 a, V3 b, V3 out, int count, const Paint &paint);
/** Buffers, a hook and a hose at an end of a vehicle. `end` is where the buffers of two vehicles touch. */
void Ends(Shape &s, double end, double beam, bool red);
/** Lamp on a stand, with a glass that looks forward. */
void HeadLamp(Shape &s, V3 at, double k);
/** Someone at work: a head, a cap and a coat. */
void Person(Shape &s, V3 at, double yaw, uint32_t coat, uint32_t cap);
/** Lumps or grain on a surface of 2 * hx by 2 * hy that is highest in the middle. z = 0 is its edge. */
void Mound(Shape &s, double hx, double hy, double rise, int lumps, double size, const Paint &paint, bool ripples, uint64_t seed);
/** Long beams below a wagon, with rods that hold them straight. */
void Under(Shape &s, double beam, double pivot);
/** Two wheels on an axle along y. `crank` is the reach of its cranks, or 0. The left crank points up and the right one forward. */
void Axle(Shape &s, double radius, int spokes, double crank, const Paint &paint);
/** Joins the three cranks on the left side, `step` apart. Its middle pin is at x = 0. */
void Coupling(Shape &s, double step);
/** From the crank pin at 0 to the cross head at x = length. It fits on both sides. */
void Rod(Shape &s, double length);
/** Cross head at x = 0, with its rod into the cylinder. */
void Piston(Shape &s, double reach);
/** Cylinder of a steam engine that begins at x, and the bars from `bars` that lead its cross head. `top` is the deck above it. */
void Cylinder(Shape &s, double k, double x, double length, double z, double bars, double top);

/* Parts of train_power.cpp and train_wagons.cpp that train_new.cpp uses too. */
namespace railyard {
	void Below(Shape &s, double beam, double floor, double tank, double low, const Paint &paint);
	void Vent(Shape &s, const Hull &h, double k, double x0, double x1, double z0, double z1, const Paint &slat);
	void CabDoor(Shape &s, const Hull &h, double k, double x, double low, double high, const Paint &paint, const Paint &rim, double foot = .45);
	void Horns(Shape &s, V3 at);
	void Fan(Shape &s, double x, double y, double z, double r);
	void Lights(Shape &s, const Hull &h, bool back, double u, double z, double r, const Paint &shell, bool pairs);
	void Plough(Shape &s, double x, const Paint &paint);
	void RoofLine(Shape &s, double x0, double x1, double z);
	void RoofPath(Shape &s, double x, double y, double z);
	void Ladder(Shape &s, double x, double y0, double y1, double z0, double z1);
	void Corner(Shape &s, double beam);
	void Tanks(Shape &s);
	void Pen(Shape &s, double hx, double hy, double floor, double eaves, int posts, double door, const Paint &rail_paint, const Paint &post, std::initializer_list<double> decks, uint64_t seed);
	void Passage(Shape &s, double x, const Paint &door);
}

} // namespace rv::art
