// Riverfold: round bodies, wings and engines of aircraft. Not for the game itself.
#pragma once
#include "rvart/safe.h"
#include "hull.h"
#include "plane_plan.h"

namespace rv::art {

namespace air {
	inline const Paint Livery = Made(Surface::Metal, 0xFFFFFF, .34, true), White = Made(Surface::Metal, 0xF9F5EA, .34), Trim = Second(White), Silver = Made(Surface::Metal, 0xC3C8CB, .24), Belly = Made(Surface::Metal, 0xB4BBC0, .4), Dark = Made(Surface::Plain, 0x1B1A1C, .9), Black = Made(Surface::Metal, 0x2B2C31, .5), Cream = Made(Surface::Metal, 0xF3E6C8, .4), Cloth = Made(Surface::Cloth, 0xF3E6C8, .75), Rubber = Made(Surface::Plain, 0x232122, .9);
}

/** A body with round cuts. Angles: 0 is the left side, Pi / 2 up, Pi the right side and -Pi / 2 down. */
class Fuselage {
public:
	double length, wide, tall; ///< `wide` and `tall` are half its size.
	double z;                  ///< Of its middle.
	double nose, tail;         ///< Length of the parts that get narrow.
	double droop = .25;        ///< How far the nose lies below the middle, as a part of `tall`.
	double lift = .7;          ///< How far the tail lies above it.
	double blunt = .6;         ///< Shape of the nose: less is rounder.
	double end = .08;          ///< Size of the tail at its end.
	double hump0 = 0, hump1 = 0, hump = 0; ///< A second floor from x = hump0 to hump1, so much higher, as a part of `tall`.
	double square = 2;         ///< Of its cut: 2 is an ellipse, and more is more like a box.
	double waist = 0, waist_x = 0; ///< So much thinner around this x, as a part of its size.
	double cut = 1e9;          ///< Nothing before this x,
	bool closed = false;       ///< With a wall there,
	double from = -1e9;        ///< and nothing behind this one.
	SafeFunction<bool(int part, double x)> hole; ///< Where the skin is open.

	V3 P(double x, double a) const;
	V3 Out(double x, double a) const;
	/** Colours change at the angles in `lines`, the same on both sides. `paint` gets the number of the part from below to above. */
	void Skin(Shape &s, std::initializer_list<double> lines, const SafeFunction<Paint(int part, double x)> &paint) const;
	/** Pane between four corners on the skin, on both sides or on one. */
	void Patch(Shape &s, double xa, double aa, double xb, double ab, double xc, double ac, double xd, double ad, double lift, const Paint &paint, int sides = 0) const;
	void Window(Shape &s, double x, double a, double half_wide, double half_high, const Paint &frame, int sides = 0) const; ///< With round corners.
	void Windows(Shape &s, double x0, double x1, double step, double a, double half_wide, double half_high, const Paint &frame) const;
	void Door(Shape &s, double x, double low, double wide, double high, const Paint &paint, int sides = 0) const; ///< `low`: height of its sill.
	void Cockpit(Shape &s, double x, double deep, const Paint &frame) const; ///< Six panes around the nose.
	double AngleAt(double x, double z) const; ///< On the left side.
private:
	double Size(double x, double &shift) const;
};

struct Slice { V3 at; double chord, thick; }; ///< Front edge of a cut through a wing.
/** Wing through all slices. `up` is the direction of its thickness. */
void Wing(Shape &s, std::span<const Slice> slices, V3 up, const Paint &top, const Paint &below, const Paint &front, const Paint &tip);
void BothWings(Shape &s, std::vector<Slice> left, const Paint &top, const Paint &below, const Paint &front, const Paint &tip);

/** Blade of a propeller that turns around x. `turn` is its place, and the twists are from flat to the wind to along it. */
void Blade(Shape &s, double turn, double r0, double r1, double chord, double thick, double twist0, double twist1, const Paint &paint, const Paint &end);
void JetEngine(Shape &s, const Jet &jet, const Paint &shell, const Paint &lip);
void Pylon(Shape &s, const Jet &jet, double top, double back, const Paint &paint); ///< From the engine up to the wing.
void Nacelle(Shape &s, V3 front, double r, double length, const Paint &shell, bool radial); ///< Engine of a propeller, from its front to the back.
void MakePlaneNew(Shape &s, int index); ///< Those behind the Whirligig and their parts.
void Lamp(Shape &s, V3 at, double r, uint32_t rgb);
void Emblem(Shape &s, V3 at, double r, double thick); ///< Round sign on both sides of the fin.

} // namespace rv::art
