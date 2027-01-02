// Riverfold: the cabs around the driver. Only for making the pieces, not for the game itself.
// Each one is drawn as the driver sees it on the screen, in the axes of one vehicle, with y to the left. At the end it is turned over: see CabPlan.
#include "cab_plan.h"
#include "hull.h"
#include <algorithm>
#include <array>
#include <cmath>

namespace rv::art {

using namespace colour;
using namespace vehicle;

namespace {

const Paint Lining = Made(Surface::Metal, 0xEFE3C8, .6), Walnut = Made(Surface::Wood, 0x8A5A38, .5), Bakelite = Made(Surface::Plain, 0x2A2422, .35), Face = Made(Surface::Lamp, 0xF7EFD8, .5), Ink = Made(Surface::Plain, 0x1E1C1C, .6), Needle = Made(Surface::Plain, 0xC8321E, .4), Leather = Made(Surface::Cloth, 0x6E4630, .7), Padding = Made(Surface::Plain, 0x3A3D42, .85);

Frame On(const Shape &s, const Frame &f) { return {s.at.At(f.o), s.at.Way(f.x), s.at.Way(f.y), s.at.Way(f.z)}; }

struct Hole { double u0, u1, v0, v1, round = .08; };
/** Wall in y and z with openings beside each other, .05 m thick, with round corners and a seal around each. */
void Wall(Shape &s, const Frame &f, double u0, double u1, double v0, double v1, std::vector<Hole> holes, const Paint &paint, const Paint &seal, double thick = .05)
{
	const Placed p(s, On(s, f));
	std::sort(holes.begin(), holes.end(), [](const Hole &a, const Hole &b) { return a.u0 < b.u0; });
	double from = u0;
	for (const Hole &h : holes) {
		s.Box({-thick, from, v0}, {0, h.u0, v1}, paint, .004);
		s.Box({-thick, h.u0, v0}, {0, h.u1, h.v0}, paint, .004); s.Box({-thick, h.u0, h.v1}, {0, h.u1, v1}, paint, .004);
		from = h.u1;
		std::vector<V3> ring;
		for (int c = 0; c < 4; c++) {
			const double cu = c == 0 || c == 3 ? h.u1 : h.u0, cv = c < 2 ? h.v1 : h.v0, mu = cu + (cu == h.u1 ? -h.round : h.round), mv = cv + (cv == h.v1 ? -h.round : h.round);
			V3 before;
			for (int i = 0; i <= 8; i++) {
				const double a = Pi / 2 * (c + i / 8.0); const V3 q{0, mu + h.round * std::cos(a), mv + h.round * std::sin(a)};
				ring.push_back({-thick, q.y, q.z});
				if (i) { const V3 o[] = {{0, cu, cv}, before, q}; s.Plate(o, -thick, 0, paint); }
				before = q;
			}
		}
		ring.push_back(ring[0]); ring.push_back(ring[1]);
		s.Tube(ring, .016, .016, 8, seal);
	}
	s.Box({-thick, from, v0}, {0, u1, v1}, paint, .004);
}
/** Shape in x and z, drawn out along y. */
void Along(Shape &s, std::initializer_list<V3> outline, double y0, double y1, const Paint &paint)
{
	Frame f; f.x = {0, 1, 0}; f.y = {-1, 0, 0};
	std::vector<V3> o; for (V3 p : outline) o.push_back({0, -p.x, p.z});
	const Placed p(s, On(s, f));
	s.Plate(o, y0, y1, paint);
}
/** Round face, with the needle when that one never moves. */
void Dial(Shape &s, const CabPlan::Dial &d, const Paint &rim, const Paint &face = Face, const Paint &ink = Ink)
{
	const double r = d.r; const Placed p(s, On(s, d.at));
	s.Lathe({0, 0, 0}, {{r * 1.14, -.02}, {r * 1.14, .012}, {r * 1.05, .022}, {r, .016}, {r, .006}}, 40, rim);
	s.Lathe({0, 0, .0}, {{r * 1.01, .006}, {0, .0061}}, 40, face);
	for (int i = 0; i <= 10; i++) { const double a = Pi * (1.25 - 1.5 * i / 10), c = std::cos(a), q = std::sin(a), l = i % 5 ? .84 : .74; s.Beam({c * r * l, q * r * l, .008}, {c * r * .94, q * r * .94, .008}, {-q, c, 0}, r * (i % 5 ? .03 : .055), .002, ink, 0); }
	if (d.shows != Shows::Rest) return; // Its needle is a piece of its own.
	const double a = Pi * (1.25 - 1.5 * d.rest);
	s.Beam({-std::cos(a) * r * .18, -std::sin(a) * r * .18, .012}, {std::cos(a) * r * .8, std::sin(a) * r * .8, .012}, {-std::sin(a), std::cos(a), 0}, r * .06, .003, Needle, 0);
	s.Lathe({0, 0, .01}, {{r * .11, 0}, {r * .1, .008}, {0, .009}}, 16, rim);
}
/** Sky above and land below. They stay, and the small wings before them lean as the aircraft does: a needle to each side, see PoseCab. */
void Horizon(Shape &s, const CabPlan::Dial &d)
{
	const Placed p(s, On(s, d.at));
	const double r = d.r;
	const Paint land = Made(Surface::Lamp, 0x9A6B3E, .4);
	s.Lathe({0, 0, 0}, {{r * 1.14, -.02}, {r * 1.14, .012}, {r, .016}, {r, .006}}, 32, Bakelite);
	s.Lathe({0, 0, 0}, {{r * 1.01, .006}, {0, .0061}}, 32, Made(Surface::Lamp, 0x6FB7E8, .4));
	for (int i = 0; i < 16; i++) { const double a = Pi + Pi * i / 16, b = Pi + Pi * (i + 1) / 16; s.Tri({0, 0, .0072}, {r * std::cos(a), r * std::sin(a), .0072}, {r * std::cos(b), r * std::sin(b), .0072}, land); }
}
void Ring(Shape &s, const Frame &f, double r, double thick, const Paint &paint)
{
	const Placed p(s, On(s, f));
	std::vector<V3> ring; for (int i = 0; i <= 40; i++) ring.push_back({r * std::cos(2 * Pi * i / 40), r * std::sin(2 * Pi * i / 40), 0}); ring.push_back((ring[0] + ring[1]) * .5); // It overlaps a little, so that the seam is round too.
	s.Tube(ring, thick, thick, 12, paint);
}
/** Steering wheel on its column. The angles of the spokes are in turns, 0 is to the right. */
void Wheel(Shape &s, const Frame &f, double r, double thick, std::initializer_list<double> spokes, const Paint &rim, const Paint &spoke, const Paint &hub, double column = .25)
{
	Ring(s, f, r, thick, rim);
	const Placed p(s, On(s, f));
	for (double t : spokes) s.Beam({std::cos(2 * Pi * t) * .03, std::sin(2 * Pi * t) * .03, -.035}, {std::cos(2 * Pi * t) * r, std::sin(2 * Pi * t) * r, 0}, {-std::sin(2 * Pi * t), std::cos(2 * Pi * t), 0}, .032, .012, spoke, .004);
	s.Lathe({0, 0, -.05}, {{.065, 0}, {.07, .02}, {.055, .04}, {.03, .047}, {0, .048}}, 24, hub);
	s.Bar({0, 0, -.05}, {0, 0, -.05 - column}, .03, .035, 14, Bakelite);
}
void Lever(Shape &s, V3 foot, V3 top, const Paint &rod, const Paint &knob, double r = .03)
{
	s.Bar(foot, top, .011, .010, 10, rod); s.Blob(top, {r, r, r}, 16, knob);
	s.Lathe({foot.x, foot.y, foot.z - .005}, {{.045, 0}, {.04, .015}, {.015, .02}, {0, .02}}, 18, Bakelite);
}
/** Lamps and switches in a row, from left to right. */
void Row(Shape &s, const Frame &f, double step, std::initializer_list<uint32_t> lamps, double r = .012)
{
	const Placed p(s, On(s, f)); double x = 0;
	for (uint32_t c : lamps) { s.Lathe({x, 0, 0}, {{r * 1.5, 0}, {r * 1.4, .006}, {r, .007}}, 16, Chrome); s.Blob({x, 0, .006}, {r, r, r * .7}, 12, Made(Surface::Lamp, c, .3)); x += step; }
}
/** Screen with bars instead of words. */
void Screen(Shape &s, const Frame &f, double w, double h, std::initializer_list<std::array<double, 4>> bars, uint32_t back = 0x12303A)
{
	const Placed p(s, On(s, f));
	s.Box({-w / 2 - .015, -h / 2 - .015, -.02}, {w / 2 + .015, h / 2 + .015, .008}, Bakelite, .006); s.Box({-w / 2, -h / 2, .0}, {w / 2, h / 2, .010}, Made(Surface::Lamp, back, .2), .001);
	int i = 0; for (const auto &b : bars) { static const uint32_t C[] = {0x8FE0D0, 0xF3C65A, 0xF4EEE0, 0x6FB7E8}; s.Box({b[0] * w, b[1] * h, .010}, {b[2] * w, b[3] * h, .0115}, Made(Surface::Lamp, C[i++ % 4], .3), 0); }
}
/** A flower in a small vase. */
void Vase(Shape &s, V3 at)
{
	s.Lathe(at, {{.016, 0}, {.026, .02}, {.022, .05}, {.011, .075}, {.015, .085}}, 16, Made(Surface::Plain, 0x4F8FA8, .25));
	for (int i = 0; i < 3; i++) { const V3 top = at + V3{.01 * i - .01, .035 * (i - 1), .15 + .018 * (i % 2)}; s.Bar(at + V3{0, 0, .08}, top, .0025, .002, 6, colour::Green); Bloom(s, top, {-.5, .25 * (i - 1), .7}, .030, Made(Surface::Plain, i == 1 ? 0xF2C53D : 0xE8674E, .6)); }
}
void Mug(Shape &s, V3 at, uint32_t rgb) { const Paint p = Made(Surface::Plain, rgb, .35); s.Lathe(at, {{.036, 0}, {.040, .01}, {.040, .09}, {.035, .09}, {.034, .07}, {0, .07}}, 24, p); s.Lathe(at, {{.034, .072}, {0, .0721}}, 20, Made(Surface::Plain, 0x6B3F22, .2)); const V3 ear[] = {at + V3{0, .038, .075}, at + V3{0, .068, .07}, at + V3{0, .07, .035}, at + V3{0, .038, .02}}; s.Tube(ear, .006, .006, 8, p); }
/** Wall beside the driver, from `front` back. `k`: 1 left, -1 right. Its windows are given by how far they begin and end behind `front`. */
void Side(Shape &s, double k, double y, double front, double low, double back, double high, std::vector<Hole> holes, const Paint &paint, const Paint &seal)
{
	Frame f; f.o = {front, k * (y + .008), low}; f = f.Turned(k * Pi / 2); // A little outside, so that no edge lies exactly in one of another wall.
	if (k < 0) for (Hole &h : holes) { std::swap(h.u0, h.u1); h.u0 = -h.u0; h.u1 = -h.u1; }
	Wall(s, f, k > 0 ? 0 : -back, k > 0 ? back : 0, 0, high, std::move(holes), paint, seal);
}
/** Wall behind the driver, with a door and a small window in it. */
void Back(Shape &s, double x, double half, double low, double high, const Paint &paint, const Paint &door, const Paint &seal)
{
	Frame f; f.o = {x, 0, low}; f = f.Turned(Pi);
	const double top = high - low;
	Wall(s, f, -half, half, 0, top, {{-.28, .28, top * .58, top * .86, .08}}, paint, seal);
	s.Box({x, -.40, low}, {x + .03, .40, low + top * .54}, door, .01);
	s.Blob({x + .05, .32, low + top * .48}, {.025, .025, .025}, 10, Brass);
}
void Lid(Shape &s, double x0, double x1, double half, double z, const Paint &paint) { s.Box({x0, -half, z}, {x1, half, z + .06}, paint, .01); }
/** For who looks down: under the whole cab, from wall to wall. Its top is at z. */
void Floor(Shape &s, double x0, double x1, double half, double z, const Paint &paint) { s.Box({x0, -half, z - .03}, {x1, half, z}, paint, 0); }

const Paint Grey = Made(Surface::Plain, 0xD2D2CA, .6), Dark = Made(Surface::Plain, 0x34383E, .7), Ceiling = Made(Surface::Wood, 0xC99A63, .6), Smoked = Made(Surface::Plain, 0x191A1C, .5), Glow = Made(Surface::Lamp, 0xF7EFD8, .4), Tomato = Made(Surface::Metal, 0xD2372A, .4);

/** Of an old truck, a charabanc or a biplane: no walls at all. */
void BrassCab(Shape &s, const CabPlan &p)
{
	const Paint cloth = Made(Surface::Cloth, 0xE6D8B8, .9);
	for (double y : {-.84, 0.0, .84}) s.Bar({-1.50, y, 1.40}, {-1.50, y, 2.46}, .019, .019, 12, Brass);
	for (double z : {1.52, 2.10, 2.45}) s.Bar({-1.50, -.84, z}, {-1.50, .84, z}, z == 2.10 ? .012 : .019, .018, 12, Brass);
	s.Box({-3.1, -.95, 2.50}, {-1.30, .95, 2.53}, cloth, .01); for (double x : {-1.45, -1.9, -2.5, -3.05}) s.Bar({x, -.94, 2.48}, {x, .94, 2.48}, .02, .02, 10, Oak);
	for (double k : {-1.0, 1.0}) s.Bar({-3.05, k * .9, 1.2}, {-3.05, k * .9, 2.48}, .018, .018, 10, Brass);
	for (int i = 0; i < 9; i++) s.Box({-1.315, -.94 + i * .21, 2.40}, {-1.30, -.94 + i * .21 + .17, 2.52}, cloth, .006);
	s.Box({-1.64, -.86, 1.02}, {-1.58, .86, 1.50}, Walnut, .02);
	s.Bar({-1.655, -.86, 1.50}, {-1.655, .86, 1.50}, .016, .016, 10, Brass);
	Dial(s, p.dials[0], Brass); Dial(s, p.dials[1], Brass); Row(s, DeskAt({-1.655, .62, 1.38}, .15), .06, {0xE0A83A, 0xD8452E}, .014);
	{ const V3 horn[] = {{-1.66, -.80, 1.66}, {-1.60, -.86, 1.74}, {-1.45, -.90, 1.78}, {-1.25, -.90, 1.78}}; s.Tube(horn, .012, .018, 12, Brass); const Placed q(s, FaceForward(s.at.Moved({-1.25, -.90, 1.78}))); s.Lathe({0, 0, 0}, {{.018, 0}, {.03, .07}, {.075, .13}, {.07, .13}, {.02, .06}}, 24, Brass); }
	s.Blob({-1.70, -.79, 1.62}, {.05, .045, .045}, 16, Leather);
	Lever(s, {-1.80, -.98, 1.0}, {-1.86, -1.0, 1.72}, Brass, Walnut);
	Mug(s, {-1.60, .55, 1.50}, 0xE9E2D0);
	Floor(s, -3.1, -1.30, .95, .80, Walnut);
	/* The bench. */
	s.Box({-3.05, -.88, 1.00}, {-2.35, .88, 1.28}, Leather, .05); s.Box({-3.12, -.88, 1.20}, {-2.95, .88, 1.85}, Leather, .05);
}

/** Of a bus or a truck of the middle of the century. */
void RoundCab(Shape &s, const CabPlan &p)
{
	Wall(s, Lean({-.16, 0, 1.28}, .26), -1.24, 1.24, 0, 1.30, {{-1.10, -.035, .15, 1.08, .14}, {.035, 1.10, .15, 1.08, .14}}, Lining, Rubber);
	Floor(s, -3.0, -.10, 1.24, .62, Walnut);
	Lid(s, -3.0, -.35, 1.25, 2.50, Lining);
	for (double k : {-1.0, 1.0}) { Side(s, k, 1.24, -.28, .6, 2.72, 1.92, {{.16, 1.16, .84, 1.70, .12}, {1.30, 2.56, .84, 1.70, .12}}, Lining, Rubber); s.Box({-2.98, k * 1.20 - .02, .6}, {-.35, k * 1.20 + .02, 1.34}, Livery, .01); }
	Back(s, -3.0, 1.24, .6, 2.52, Lining, Walnut, Rubber);
	Along(s, {{-.10, 0, .6}, {-.10, 0, 1.40}, {-.52, 0, 1.42}, {-.66, 0, 1.30}, {-.66, 0, .6}}, -1.22, 1.22, Livery);
	s.Bar({-.60, -1.22, 1.375}, {-.60, 1.22, 1.375}, .012, .012, 10, Chrome);
	/* Hood over the instruments. */
	Along(s, {{-.25, 0, 1.38}, {-.34, 0, 1.64}, {-.56, 0, 1.64}, {-.60, 0, 1.38}}, .12, .72, Lining);
	for (const CabPlan::Dial &d : p.dials) Dial(s, d, Chrome);
	const Frame d = p.dials[0].at;
	Row(s, d.Moved({-.235, -.07, 0}), .045, {0x58C26A, 0xF0B43C}); Row(s, d.Moved({.19, -.07, 0}), .045, {0xE0503A, 0x5AA9E0});
	/* Where the money goes, and a flower. */
	s.Box({-.60, -.42, 1.40}, {-.36, -.14, 1.56}, Bakelite, .02); for (int i = 0; i < 4; i++) s.Bar({-.56, -.37 + i * .06, 1.56}, {-.56, -.37 + i * .06, 1.66}, .022, .022, 14, Chrome);
	Vase(s, {-.44, -.72, 1.41});
	for (double y : {-.55, .58}) { const Placed v(s, On(s, Lean({-.45, y, 2.33}, .1))); s.Box({-.05, -.30, .04}, {-.035, .30, .16}, Made(Surface::Cloth, 0x7FA06A, .8), .01); }
}

/** Of a bus or a truck of our time. */
void ModernCab(Shape &s, const CabPlan &p)
{
	const Paint grey = Made(Surface::Plain, 0xC9CDCB, .6), dark = Made(Surface::Plain, 0x3B3F45, .75);
	Wall(s, Lean({-.12, 0, 1.00}, .24), -1.24, 1.24, 0, 1.72, {{-1.14, 1.14, .18, 1.34, .18}}, grey, Rubber);
	Floor(s, -3.0, -.14, 1.24, .62, dark);
	Lid(s, -3.0, -.35, 1.25, 2.56, grey);
	for (double k : {-1.0, 1.0}) Side(s, k, 1.24, -.26, .6, 2.74, 1.98, {{.14, 1.34, .62, 1.72, .14}, {1.46, 2.60, .62, 1.72, .14}}, grey, Rubber);
	Back(s, -3.0, 1.24, .6, 2.58, grey, dark, Rubber);
	Along(s, {{-.14, 0, .6}, {-.16, 0, 1.14}, {-.40, 0, 1.26}, {-.66, 0, 1.24}, {-.74, 0, 1.12}, {-.74, 0, .6}}, -1.22, 1.22, dark);
	Along(s, {{-.30, 0, 1.22}, {-.40, 0, 1.56}, {-.62, 0, 1.54}, {-.68, 0, 1.18}}, -.02, .84, dark);
	s.Box({-.76, -1.20, 1.10}, {-.73, 1.20, 1.15}, Livery, .01);
	for (const CabPlan::Dial &d : p.dials) if (d.shows == Shows::Hour) Dial(s, d, Chrome); else Dial(s, d, Chrome, Smoked, Face);
	const Frame d = p.dials[0].at.Moved({.125, 0, 0});
	Screen(s, d, .11, .13, {{-.3, .1, .3, .35}, {-.3, -.3, .1, -.15}}); Row(s, d.Moved({-.33, .05, 0}), .05, {0x58C26A, 0xF0B43C}); Row(s, d.Moved({.27, .05, 0}), .05, {0xE0503A, 0x5AA9E0});
	Screen(s, DeskAt({-.62, -.28, 1.48}, .15).Turned(-.2), .26, .18, {{-.4, -.35, -.25, .3}, {-.1, .1, .4, .3}, {-.1, -.2, .3, -.05}}); s.Bar({-.56, -.28, 1.22}, {-.58, -.28, 1.42}, .018, .018, 10, Bakelite);
	s.Box({-.62, -.84, 1.20}, {-.40, -.58, 1.46}, Made(Surface::Plain, 0xE0A83A, .5), .03); s.Box({-.635, -.80, 1.32}, {-.615, -.62, 1.42}, Made(Surface::Lamp, 0x8FE0D0, .3), .004);
	Vase(s, {-.45, .98, 1.25});
}

/** Of a tram until the sixties: oak and brass. */
void TramCab(Shape &s, const CabPlan &p)
{
	/* Three windows, the outer ones turned around the corner. */
	Wall(s, Lean({-.28, 0, 1.20}, .10), -.46, .46, 0, 1.45, {{-.37, .37, .28, 1.17, .10}}, Oak, Brass, .07);
	for (double k : {-1.0, 1.0}) { Wall(s, Lean({-.50, k * .80, 1.20}, .10).Turned(k * .56), -.43, .43, 0, 1.45, {{-.34, .34, .28, 1.17, .10}}, Oak, Brass, .07); Side(s, k, 1.13, -.72, .6, 1.98, 2.02, {{.14, .94, .88, 1.76, .10}, {1.06, 1.84, .88, 1.76, .10}}, Oak, Brass); }
	Floor(s, -2.7, -.25, 1.13, .62, Oak); for (double k : {-1.0, 1.0}) s.Box({-.74, k * 1.13 - .05, .6}, {-.25, k * 1.13 + .03, 1.30}, Oak, 0);
	Lid(s, -2.7, -.2, 1.15, 2.60, Ceiling); for (int i = -4; i <= 4; i++) s.Box({-2.7, i * .24 - .012, 2.585}, {-.25, i * .24 + .012, 2.61}, Oak, .004);
	Back(s, -2.7, 1.13, .6, 2.62, Oak, Walnut, Brass);
	Along(s, {{-.25, 0, .6}, {-.25, 0, 1.42}, {-.66, 0, 1.44}, {-.66, 0, .6}}, -1.08, 1.08, Walnut); s.Bar({-.66, -1.08, 1.45}, {-.66, 1.08, 1.45}, .016, .016, 10, Brass);
	/* The controller: a drum with a crank. */
	s.Box({-1.08, .22, .6}, {-.70, .58, 1.50}, Livery, .04); s.Lathe({-.89, .40, 1.50}, {{.17, 0}, {.17, .03}, {.15, .05}, {.06, .06}, {.05, .09}, {0, .10}}, 32, Brass);
	for (int i = 0; i < 9; i++) { const double a = .4 + i * .5; s.Blob({-.89 + .135 * std::cos(a), .40 + .135 * std::sin(a), 1.548}, {.011, .011, .006}, 8, Ink); }
	/* The wheel of the brake, a bell, and the cord of another one. */
	{ Frame w; w.o = {-.95, -.42, 1.56}; Ring(s, w, .21, .016, Brass); for (int i = 0; i < 5; i++) { const double a = 2 * Pi * i / 5; s.Bar({-.95, -.42, 1.53}, {-.95 + .21 * std::cos(a), -.42 + .21 * std::sin(a), 1.56}, .010, .010, 8, Brass); } s.Bar({-.95, -.42, .6}, {-.95, -.42, 1.56}, .025, .025, 14, Iron); s.Bar({-1.13, -.52, 1.57}, {-1.13, -.52, 1.68}, .02, .024, 14, Walnut); }
	for (const CabPlan::Dial &d : p.dials) Dial(s, d, Brass);
	s.Box({-.60, -.12, 1.42}, {-.54, .06, 1.60}, Walnut, .01);
	s.Lathe({-.75, -.86, 1.45}, {{.10, .02}, {.095, .06}, {.07, .09}, {.02, .11}, {.02, .13}, {0, .135}}, 28, Brass);
	{ const V3 cord[] = {{-.9, .78, 2.60}, {-.9, .78, 2.32}, {-.9, .78, 2.24}}; s.Tube(cord, .006, .006, 6, Leather); s.Blob({-.9, .78, 2.22}, {.02, .02, .03}, 12, Oak); }
}

/** Of a steam locomotive: open at the back. */
void SteamCab(Shape &s, const CabPlan &p)
{
	const Paint body = Livery.Times(.9), iron = Made(Surface::Metal, 0x33363A, .45);
	/* Front wall with a window on each side of the boiler. */
	{ Frame f; f.o = {-1.95, 0, 1.7}; Wall(s, f, -1.36, 1.36, 0, 2.05, {{-1.26, -.34, .98, 1.88, .30}, {.34, 1.26, .98, 1.88, .30}}, body, Brass, .06); }
	{
		std::vector<V3> o; for (int i = 0; i <= 18; i++) { const double t = Pi * i / 18; o.push_back({0, 1.45 * std::cos(t), 3.44 + .50 * std::pow(std::sin(t), .75)}); }
		for (size_t i = 0; i + 1 < o.size(); i++) { const V3 a = o[i], b = o[i + 1]; s.Quad({-3.9, a.y, a.z}, {-1.6, a.y, a.z}, {-1.6, b.y, b.z}, {-3.9, b.y, b.z}, Made(Surface::Plain, 0xF4EAD2, .5)); s.Quad({-3.9, b.y, b.z + .03}, {-1.6, b.y, b.z + .03}, {-1.6, a.y, a.z + .03}, {-3.9, a.y, a.z + .03}, Ink); }
	}
	for (double k : {-1.0, 1.0}) { Side(s, k, 1.36, -1.95, 1.7, 1.95, 1.78, {{.50, 1.90, .94, 1.66, .14}}, body, Brass); s.Box({-3.86, k * 1.33 - .05, 2.62}, {-2.4, k * 1.33 + .03, 2.68}, Oak, .015); }
	Floor(s, -3.95, -1.95, 1.36, 1.72, Made(Surface::Wood, 0x6A4A34, .8));
	/* The back of the boiler, with its gauges, pipes, the glass for the water, and the door of the fire. */
	{ const Placed q(s, FaceForward(s.at.Moved({-2.30, 0, 2.48}))); s.Lathe({0, 0, 0}, {{0, 0}, {.60, 0}, {.68, .05}, {.70, .12}, {.70, .36}}, 40, iron); for (int i = 0; i < 20; i++) { const double t = 2 * Pi * i / 20; s.Blob({.63 * std::cos(t), .63 * std::sin(t), .0}, {.018, .018, .014}, 8, Iron); } }
	s.Box({-2.36, -.24, 2.02}, {-2.28, .24, 2.30}, Iron, .03); s.Box({-2.37, -.17, 2.07}, {-2.35, .17, 2.25}, Made(Surface::Lamp, 0xF59A3C, .4), .01);
	for (const CabPlan::Dial &d : p.dials) Dial(s, d, Brass);
	for (double y : {-.14, .14}) { const V3 pipe[] = {{-2.15, y, 3.28}, {-2.16, y * .8, 3.16}, {-2.22, y * .5, 3.08}, {-2.3, y * .5, 2.9}}; s.Tube(pipe, .014, .014, 10, Made(Surface::Metal, 0xC97B4A, .28)); }
	for (double y : {-.36, .44}) { s.Bar({-2.40, y, 2.62}, {-2.40, y, 2.96}, .010, .010, 12, Made(Surface::Glass, 0x8FC7C4, .1)); for (double z : {2.60, 2.97}) s.Box({-2.44, y - .03, z - .025}, {-2.28, y + .03, z + .025}, Brass, .008); }
	s.Bar({-2.38, 0, 2.66}, {-2.32, 0, 2.66}, .05, .05, 20, Brass);
	{ Frame w; w.o = {-2.42, -.18, 2.80}; w.z = {-1, 0, 0}; w.x = {0, -1, 0}; w.y = {0, 0, 1}; Ring(s, w, .07, .010, Tomato); s.Bar({-2.42, -.18, 2.80}, {-2.3, -.18, 2.80}, .012, .012, 10, Brass); for (int i = 0; i < 3; i++) { const double t = i * Pi / 3; s.Bar({-2.42, -.18 - .066 * std::cos(t), 2.80 - .066 * std::sin(t)}, {-2.42, -.18 + .066 * std::cos(t), 2.80 + .066 * std::sin(t)}, .006, .006, 8, Tomato); } }
	{ const V3 cord[] = {{-2.2, .62, 3.78}, {-2.6, .62, 3.70}, {-3.0, .62, 3.74}}; s.Tube(cord, .008, .008, 8, Leather); }
}

/** Of diesel and electric trains, and of trams of our time. */
void DeskCab(Shape &s, const CabPlan &p)
{
	Wall(s, Lean({9.26, 0, 2.06}, .48), -1.42, 1.42, 0, 1.55, {{-1.20, -.03, .30, 1.27, .12}, {.03, 1.20, .30, 1.27, .12}}, Grey, Rubber, .07);
	Floor(s, 6.3, 9.25, 1.42, 1.32, Dark);
	Lid(s, 6.3, 8.75, 1.42, 3.36, Grey); for (double y : {-.6, .6}) s.Box({7.4, y - .25, 3.345}, {7.8, y + .25, 3.365}, Made(Surface::Lamp, 0xFFF6DE, .3), .004);
	for (double k : {-1.0, 1.0}) { Side(s, k, 1.42, 9.0, 1.3, 2.7, 2.08, {{.62, 1.56, 1.08, 1.92, .12}}, Grey, Rubber); s.Box({6.3, k * 1.38 - .02, 1.3}, {8.5, k * 1.38 + .02, 2.24}, Dark, .01); }
	Back(s, 6.3, 1.42, 1.3, 3.38, Grey, Dark, Rubber);
	Along(s, {{9.25, 0, 1.3}, {9.15, 0, 2.38}, {8.85, 0, 2.44}, {8.42, 0, 2.30}, {8.40, 0, 1.3}}, -1.38, 1.38, Dark);
	s.Box({8.36, -1.38, 2.27}, {8.44, 1.38, 2.32}, Livery, .02);
	Screen(s, DeskAt({8.72, .25, 2.56}, .22), .48, .22, {}, 0x17191C);
	Screen(s, DeskAt({8.72, -.17, 2.56}, .22), .28, .21, {{-.42, .22, .42, .34}, {-.42, .0, .18, .12}, {-.42, -.22, .30, -.10}, {.26, .0, .42, .12}});
	Screen(s, DeskAt({8.72, .74, 2.55}, .22), .24, .19, {{-.36, -.3, .36, -.2}, {-.36, -.02, .1, .08}, {-.36, .22, .24, .32}}, 0x1C2733);
	for (const CabPlan::Dial &d : p.dials) Dial(s, d, Chrome, Smoked, Glow);
	Row(s, DeskAt({8.56, .12, 2.365}, .85), .055, {0x58C26A, 0xF0B43C, 0xF4EEE0, 0xF4EEE0, 0xE0503A}, .015);
	{ const V3 neck[] = {{8.80, -.72, 2.42}, {8.74, -.72, 2.60}, {8.62, -.72, 2.68}}; s.Tube(neck, .008, .007, 8, Ink); s.Blob({8.61, -.72, 2.685}, {.022, .018, .018}, 12, Ink); }
	Mug(s, {8.66, -.95, 2.40}, 0xE0A83A);
}

/** A compass in its stand, with a ball of iron on each side. */
void Compass(Shape &s, V3 foot, double high)
{
	s.Lathe(foot, {{.20, 0}, {.17, .1}, {.15, high - .15}, {.19, high - .08}, {.20, high}, {.19, high + .02}}, 32, Walnut); s.Lathe(foot + V3{0, 0, high}, {{.19, 0}, {.19, .05}, {.17, .06}, {.165, .05}}, 32, Brass); s.Lathe(foot + V3{0, 0, high + .04}, {{.165, 0}, {0, .001}}, 32, Face);
	const V3 m = foot + V3{0, 0, high + .045}; s.Beam(m + V3{-.12, -.03, 0}, m + V3{.12, .03, 0}, {0, 1, 0}, .03, .004, Needle, 0);
	for (double k : {-1.0, 1.0}) s.Blob(foot + V3{0, k * .27, high + .1}, {.07, .07, .07}, 18, k > 0 ? Made(Surface::Metal, 0xB43328, .4) : Made(Surface::Metal, 0x2F8F55, .4));
}
/** The telegraph to the engine room. */
void Telegraph(Shape &s, V3 foot, double high)
{
	s.Lathe(foot, {{.16, 0}, {.10, .1}, {.07, .25}, {.07, high - .31}, {.12, high - .21}}, 28, Brass);
	const Placed p(s, On(s, DeskAt(foot + V3{0, 0, high}, .0)));
	s.Lathe({0, 0, -.08}, {{.19, 0}, {.20, .02}, {.20, .14}, {.18, .16}, {.17, .15}}, 40, Brass); s.Lathe({0, 0, .066}, {{.172, 0}, {0, .001}}, 40, Face);
	for (int i = 0; i < 7; i++) { const double t = Pi * (.5 + (i - 3) * .26); s.Beam({.06 * std::cos(t), .06 * std::sin(t), .07}, {.165 * std::cos(t), .165 * std::sin(t), .07}, {-std::sin(t), std::cos(t), 0}, .006, .002, Ink, 0); }
	s.Beam({0, 0, .085}, {.10, .25, .085}, {1, -.4, 0}, .022, .01, Brass, .003); s.Blob({.11, .27, .085}, {.03, .03, .03}, 14, Walnut);
}

/** Of a small ship: one person fills it. */
void WheelhouseCab(Shape &s, const CabPlan &p)
{
	const Paint white = Made(Surface::Metal, 0xF3EEDF, .5);
	{ Frame f; Wall(s, f, -1.5, 1.5, 0, 2.3, {{-1.37, -.52, 1.14, 1.94, .10}, {-.42, .42, 1.14, 1.94, .10}, {.52, 1.37, 1.14, 1.94, .10}}, white, Brass, .06); }
	for (double k : {-1.0, 1.0}) Side(s, k, 1.5, 0, 0, 2.5, 2.3, {{.18, 1.08, 1.14, 1.94, .10}, {1.22, 2.30, 1.14, 1.94, .10}}, white, Brass);
	Back(s, -2.5, 1.5, 0, 2.3, white, Walnut, Brass);
	Floor(s, -2.5, 0, 1.5, .03, Ceiling);
	Lid(s, -2.5, .1, 1.5, 2.24, Ceiling); for (int i = -3; i <= 3; i++) s.Box({-2.5, i * .42 - .03, 2.18}, {0, i * .42 + .03, 2.25}, white, .01);
	Along(s, {{-.05, 0, 0}, {-.05, 0, 1.06}, {-.44, 0, 1.03}, {-.52, 0, .95}, {-.52, 0, 0}}, -1.45, 1.45, Walnut); s.Bar({-.52, -1.45, 1.0}, {-.52, 1.45, 1.0}, .018, .018, 12, Brass);
	s.Box({-.51, -.80, 1.02}, {-.30, -.34, 1.24}, Walnut, .02);
	s.Box({-.78, -.08, 0}, {-.56, .08, 1.05}, Walnut, .02);
	for (const CabPlan::Dial &d : p.dials) Dial(s, d, Brass);
	Telegraph(s, {-.80, 1.10, 0}, 1.12); Compass(s, {-.30, .62, .55}, .50);
	Mug(s, {-.30, -1.05, 1.05}, 0x2E5E93);
	/* A ring to swim with. */
	{ Frame r; r.o = {-2.42, -.98, 1.45}; r.z = {1, 0, 0}; r.x = {0, 1, 0}; r.y = {0, 0, 1}; Ring(s, r, .25, .05, Tomato); }
}

/** Of a large ship. */
void BridgeCab(Shape &s, const CabPlan &p)
{
	const Paint white = Made(Surface::Metal, 0xF3EEDF, .5);
	Wall(s, Lean({-27.45, 0, 12.9}, -.10), -4.4, 4.4, 0, 2.95, {{-4.0, -2.80, 1.28, 2.42, .12}, {-2.65, -.90, 1.28, 2.42, .12}, {-.75, .75, 1.28, 2.42, .12}, {.90, 2.65, 1.28, 2.42, .12}, {2.80, 4.0, 1.28, 2.42, .12}}, white, Brass, .07);
	for (double k : {-1.0, 1.0}) Side(s, k, 4.4, -27.3, 12.9, 4.6, 2.85, {{.35, 2.1, 1.28, 2.42, .12}, {2.3, 4.1, 1.28, 2.42, .12}}, white, Brass);
	Back(s, -31.9, 4.4, 12.9, 15.7, white, Walnut, Brass);
	Floor(s, -31.9, -27.3, 4.4, 12.94, Ceiling);
	Lid(s, -31.9, -27.1, 4.4, 15.68, Ceiling); for (int i = -8; i <= 8; i++) s.Box({-31.9, i * .5 - .05, 15.60}, {-27.25, i * .5 + .05, 15.69}, white, .01);
	Along(s, {{-27.5, 0, 12.9}, {-27.5, 0, 14.02}, {-27.95, 0, 14.0}, {-28.05, 0, 13.9}, {-28.05, 0, 12.9}}, -4.3, 4.3, Walnut); s.Bar({-28.04, -4.3, 13.97}, {-28.04, 4.3, 13.97}, .022, .022, 12, Brass);
	s.Box({-28.40, 1.62, 12.9}, {-28.15, 1.82, 14.05}, Walnut, .02);
	Telegraph(s, {-28.45, 2.64, 12.9}, 1.16); Compass(s, {-28.5, .80, 12.9}, 1.0);
	for (const CabPlan::Dial &d : p.dials) Dial(s, d, Brass);
	Mug(s, {-27.78, .25, 14.02}, 0x2E5E93);
	/* A table with the chart. */
	s.Box({-31.8, 1.6, 12.9}, {-30.9, 3.6, 13.85}, Walnut, .03); s.Box({-31.7, 1.8, 13.85}, {-31.0, 3.3, 13.862}, Made(Surface::Plain, 0xDDE9E4, .8), 0); { const V3 coast[] = {{-31.6, 2.0, 13.865}, {-31.4, 2.3, 13.865}, {-31.45, 2.7, 13.865}, {-31.2, 3.1, 13.865}}; s.Tube(coast, .01, .01, 6, Made(Surface::Plain, 0xB9A36A, .8)); }
}

/** Of an aircraft. */
void CockpitCab(Shape &s, const CabPlan &p)
{
	const Paint green = Made(Surface::Metal, 0xB4C4AC, .6), panel = Made(Surface::Plain, 0x2C2F33, .6), glare = Made(Surface::Cloth, 0x24262A, .95);
	Wall(s, Lean({10.15, 0, 3.40}, .42), -.92, .92, 0, 1.25, {{-.84, -.03, .22, 1.02, .10}, {.03, .84, .22, 1.02, .10}}, green, Rubber, .05);
	for (double k : {-1.0, 1.0}) { Wall(s, Lean({9.90, k * 1.12, 3.40}, .30).Turned(k * 1.02), -.42, .42, 0, 1.25, {{-.36, .36, .22, 1.00, .10}}, green, Rubber, .05); Side(s, k, 1.30, 9.55, 2.6, 1.95, 2.0, {{.12, .80, 1.10, 1.74, .12}}, green, Rubber); }
	Back(s, 7.6, 1.30, 2.6, 4.6, green, panel, Rubber);
	Floor(s, 7.6, 9.95, 1.30, 2.62, panel); for (double k : {-1.0, 1.0}) s.Box({9.50, k * 1.20 - .12, 2.6}, {9.62, k * 1.20 + .12, 3.50}, green, 0);
	Lid(s, 7.6, 9.70, 1.3, 4.56, green);
	{ const Frame f = DeskAt({9.35, 0, 4.48}, -.35); const Placed q(s, On(s, f)); s.Box({-.36, -.10, -.03}, {.36, .12, .01}, panel, .01); for (int i = 0; i < 9; i++) s.Bar({-.29 + i * .072, .03, .01}, {-.29 + i * .072, .03 + (i % 3 ? .02 : -.02), .05}, .007, .009, 8, Chrome); }
	/* Panel below a hood, with the same instruments for both pilots. */
	Along(s, {{9.95, 0, 3.66}, {9.95, 0, 3.76}, {9.56, 0, 3.80}, {9.53, 0, 3.765}, {9.64, 0, 3.66}}, -1.12, 1.12, glare);
	Along(s, {{9.95, 0, 2.6}, {9.90, 0, 3.70}, {9.64, 0, 3.76}, {9.56, 0, 2.6}}, -1.10, 1.10, panel);
	s.Box({9.53, -1.10, 3.30}, {9.60, 1.10, 3.34}, Livery, .01);
	for (const CabPlan::Dial &d : p.dials) if (d.shows == Shows::Bank) Horizon(s, d); else Dial(s, d, Bakelite, Smoked, Glow);
	for (double k : {-1.0, 1.0}) { const double y = k * .46; s.Bar({9.5, y, 2.7}, {9.23, y, 3.44}, .025, .022, 14, panel); s.Box({8.3, y - .25, 2.6}, {8.75, y + .25, 3.0}, Leather, .05); s.Box({8.15, y - .25, 2.9}, {8.3, y + .25, 3.65}, Leather, .05); }
	s.Box({9.0, -.15, 2.6}, {9.55, .15, 3.30}, panel, .03); for (int i = 0; i < 4; i++) Lever(s, {9.32, -.105 + i * .07, 3.30}, {9.24 + (i % 2) * .05, -.105 + i * .07, 3.47}, Chrome, i < 2 ? Made(Surface::Plain, 0xF0ECE0, .4) : Made(Surface::Plain, 0xD2372A, .4), .022);
	s.Blob({9.72, 0, 3.80}, {.045, .045, .05}, 18, Bakelite);
}

/** Of everything in the toy world: painted wood, large knobs and a key to wind it up. */
void ToyCab(Shape &s, const CabPlan &p)
{
	const Paint cream = Made(Surface::Wood, 0xFBEBC8, .5), yellow = Made(Surface::Plain, 0xF6C445, .35), blue = Made(Surface::Plain, 0x4FA3D8, .35), red = Made(Surface::Plain, 0xE8503C, .3), mint = Made(Surface::Plain, 0x7CCBA2, .35);
	{ Frame f; f.o = {-.10, 0, .5}; Wall(s, f, -1.12, 1.12, 0, 1.78, {{-.95, -.04, .70, 1.42, .30}, {.04, .95, .70, 1.42, .30}}, cream, red, .07); }
	for (double k : {-1.0, 1.0}) Side(s, k, 1.12, -.10, .5, 2.1, 1.78, {{.30, 1.0, .70, 1.40, .33}, {1.2, 1.9, .70, 1.40, .33}}, k > 0 ? mint : blue, red);
	Back(s, -2.2, 1.12, .5, 2.28, cream, yellow, red);
	Floor(s, -2.2, -.10, 1.12, .52, yellow);
	Lid(s, -2.2, -.05, 1.12, 2.22, blue); for (int i = 0; i < 11; i++) s.Blob({-.16, -1.0 + i * .2, 2.17}, {.035, .035, .035}, 12, std::array{red, yellow, mint}[i % 3]);
	Along(s, {{-.12, 0, .5}, {-.12, 0, 1.12}, {-.50, 0, 1.12}, {-.62, 0, 1.0}, {-.62, 0, .5}}, -1.08, 1.08, Livery); s.Bar({-.57, -1.08, 1.07}, {-.57, 1.08, 1.07}, .035, .035, 14, yellow);
	Along(s, {{-.20, 0, 1.10}, {-.26, 0, 1.38}, {-.46, 0, 1.38}, {-.50, 0, 1.10}}, -.46, .46, yellow);
	for (const CabPlan::Dial &d : p.dials) Dial(s, d, red);
	for (int i = 0; i < 3; i++) s.Blob({-.40, .62 + i * .15, 1.13}, {.05, .05, .045}, 18, std::array{red, mint, blue}[i]);
	Vase(s, {-.30, -.62, 1.12}); Mug(s, {-.34, -.86, 1.12}, 0xE8503C);
	/* The key. */
	{ const Placed q(s, On(s, DeskAt({-.52, 0, 1.02}, .1))); s.Bar({0, 0, 0}, {0, 0, .07}, .018, .018, 12, Brass); for (double k : {-1.0, 1.0}) { Frame r; r.o = {k * .055, 0, .09}; Ring(s, r, .045, .013, Brass); } }
}

} // namespace

Shape MakeCab(int i)
{
	Shape s;
	if (i >= piece::DRIVER_HOOD) {
		/* Only what looks at the driver, and nothing of what stands where the cab does. */
		const rv::art::Seat &seat = SeatOfHood(i);
		no_wipers = true; // Those of the cab move.
		const Shape body = MakePiece(BodyOfHood(i));
		no_wipers = false;
		for (const Triangle &t : body.triangles) {
			if (Dot(Cross(t.p[1] - t.p[0], t.p[2] - t.p[0]), seat.eye - t.p[0]) <= 0) {
				/* A boiler wider than the place beside it: its far side closes the hole, seen from within. */
				if (seat.cab == Cab::Steam && std::min({t.p[0].y, t.p[1].y, t.p[2].y}) > -.3 && std::min({t.p[0].x, t.p[1].x, t.p[2].x}) > seat.at.x - 1) s.Tri(t.p[0], t.p[2], t.p[1], -t.n[0], -t.n[2], -t.n[1], t.paint);
				continue;
			}
			if (InCab(seat, t.p[0], .12) && InCab(seat, t.p[1], .12) && InCab(seat, t.p[2], .12)) continue;
			s.triangles.push_back(t);
		}
		return s;
	}
	if (i <= piece::CAB_TOY) {
		const Cab cab = static_cast<Cab>(i - piece::CAB_BRASS + static_cast<int>(Cab::Brass));
		const CabPlan &p = PlanOf(cab);
		{
			const Placed home(s, Frame{}.Moved(-p.origin));
			switch (cab) {
				case Cab::Brass: BrassCab(s, p); break;
				case Cab::Round: RoundCab(s, p); break;
				case Cab::Modern: ModernCab(s, p); break;
				case Cab::Tram: TramCab(s, p); break;
				case Cab::Steam: SteamCab(s, p); break;
				case Cab::Desk: DeskCab(s, p); break;
				case Cab::Wheelhouse: WheelhouseCab(s, p); break;
				case Cab::Bridge: BridgeCab(s, p); break;
				case Cab::Cockpit: CockpitCab(s, p); break;
				default: ToyCab(s, p); break;
			}
		}
		/* The game counts y the other way. */
		for (Triangle &t : s.triangles) { for (V3 &v : t.p) v.y = -v.y; for (V3 &n : t.n) n.y = -n.y; std::swap(t.p[1], t.p[2]); std::swap(t.n[1], t.n[2]); }
		return s;
	}
	/* What moves: z looks at the driver, and both sides of x = 0 are the same. */
	const Frame f;
	switch (i) {
		case piece::CAB_NEEDLE: {
			const Paint paint = Made(Surface::Plain, 0xFFFFFF, .4, true);
			s.Beam({0, -.18, .13}, {0, .80, .13}, {1, 0, 0}, .07, .03, paint, 0); s.Lathe({0, 0, .11}, {{.11, 0}, {.1, .08}, {0, .09}}, 16, paint); break;
		}
		case piece::CAB_WHEEL_BRASS: Wheel(s, f, .25, .017, {0, .25, .5, .75}, Oak, Brass, Brass, .5); break;
		case piece::CAB_WHEEL_ROUND: Wheel(s, f, .27, .016, {.25, .58, .92}, Made(Surface::Plain, 0xF3EBD6, .3), Chrome, Chrome); break;
		case piece::CAB_WHEEL_MODERN: Wheel(s, f, .275, .018, {0, .5, .75}, Bakelite, Made(Surface::Plain, 0x3B3F45, .75), Livery); break;
		case piece::CAB_WHEEL_TOY: Wheel(s, f, .26, .032, {.25, .58, .92}, Made(Surface::Plain, 0xE8503C, .3), Made(Surface::Plain, 0xF6C445, .35), Made(Surface::Plain, 0x4FA3D8, .35)); break;
		case piece::CAB_HELM:
			Ring(s, f, .36, .026, Walnut); Ring(s, f, .28, .010, Brass);
			for (int k = 0; k < 8; k++) { const double t = Pi / 4 * k; s.Bar({.05 * std::cos(t), .05 * std::sin(t), 0}, {.42 * std::cos(t), .42 * std::sin(t), 0}, .016, .018, 12, Walnut); s.Bar({.42 * std::cos(t), .42 * std::sin(t), 0}, {.53 * std::cos(t), .53 * std::sin(t), 0}, .019, .024, 12, Walnut); }
			s.Lathe({0, 0, -.04}, {{.08, 0}, {.085, .05}, {.05, .09}, {0, .10}}, 28, Brass); break;
		case piece::CAB_CRANK: s.Beam({0, -.03, .01}, {0, .22, .02}, {1, 0, 0}, .035, .03, Brass, .006); s.Bar({0, .22, .02}, {0, .22, .15}, .020, .026, 14, Walnut); break;
		case piece::CAB_REGULATOR: s.Beam({0, -.05, .02}, {0, .38, .04}, {1, 0, 0}, .04, .02, Tomato, .006); s.Bar({0, .38, .04}, {0, .38, .13}, .020, .022, 14, Brass); break;
		case piece::CAB_LEVER: s.Bar({0, 0, 0}, {0, .20, 0}, .011, .010, 10, Chrome); s.Blob({0, .20, 0}, {.035, .035, .035}, 16, Tomato); s.Blob({0, 0, 0}, {.04, .03, .04}, 14, Bakelite); break;
		default: { // CAB_YOKE
			const V3 horn[] = {{-.17, .15, 0}, {-.18, .03, 0}, {-.10, -.03, 0}, {.10, -.03, 0}, {.18, .03, 0}, {.17, .15, 0}};
			s.Tube(horn, .017, .017, 12, Bakelite); s.Lathe({0, -.03, -.02}, {{.04, 0}, {.04, .04}, {0, .045}}, 16, Chrome);
		}
	}
	return s;
}

} // namespace rv::art
