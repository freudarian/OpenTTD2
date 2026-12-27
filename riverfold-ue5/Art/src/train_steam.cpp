// Riverfold: steam locomotives after the first one. x points forward, y to the left, and z = 0 is the top of the rails.
#include "hull.h"
#include "rail_kit.h"

namespace rv::art {

namespace {

using namespace colour;
using namespace rail;

/** Round body along x, from places with a radius. */
void Along(Shape &s, V3 at, std::initializer_list<Shape::Ring> rings, int sides, const Paint &paint) { const Placed along(s, AlongX(s.at.Moved(at))); s.Lathe({0, 0, 0}, rings, sides, paint); }

/** Part of a circle around the x axis, from right to left over the top. */
std::vector<V3> Bow(double r, double z, double from, double to, int parts)
{
	std::vector<V3> o;
	for (int i = 0; i <= parts; i++) { const double t = from + (to - from) * i / parts; o.push_back({0, r * std::cos(t), z + r * std::sin(t)}); }
	return o;
}

/** Door of a smoke box that ends at x, with its bolts and handle. */
void SmokeDoor(Shape &s, double x, double z, double r)
{
	Along(s, {x, 0, z}, {{r, 0}, {r * .98, .04}, {r * .85, .05}, {r * .84, .08}, {r * .77, .12}, {r * .48, .19}, {0, .22}}, 44, Black);
	for (int i = 0; i < 28; i++) { const double t = 2 * Pi * i / 28; s.Bar({x + .03, r * .92 * std::cos(t), z + r * .92 * std::sin(t)}, {x + .065, r * .92 * std::cos(t), z + r * .92 * std::sin(t)}, .015, .01, 6, Black.Times(1.5)); }
	Along(s, {x + .21, 0, z}, {{.07, 0}, {.07, .06}, {0, .07}}, 14, Steel);
	for (int i = 0; i < 2; i++) { const double t = i * 1.9 + .5; s.Bar({x + .29, 0, z}, {x + .30, r * .36 * std::cos(t), z + r * .36 * std::sin(t)}, .016, .02, 7, Steel); }
	for (double u : {-.38, .38}) s.Box({x + .06, .0, z + u * r - .03}, {x + .21, r * .86, z + u * r + .03}, Black.Times(1.4), .01);
}

struct Room { double front, back, deck, waist, eaves, half, rise = .46; };
/** Cab with open sides to lean out of, a bent roof and round windows. */
void Cab(Shape &s, const Room &c, bool closed_back, double look = .80)
{
	for (double k : {-1.0, 1.0}) {
		auto side = [&](double x0, double x1, double z0, double z1, const Paint &p) { s.Box({x0, k * (c.half - .025) - .025, z0}, {x1, k * (c.half - .025) + .025, z1}, p, .012); };
		side(c.back, c.front, c.deck, c.waist, Livery);
		side(c.back, c.back + .28, c.waist - .02, c.eaves, Livery);
		side(c.front - .28, c.front, c.waist - .02, c.eaves, Livery);
		side(c.back, c.front, c.eaves - .12, c.eaves + .06, Livery);
		side(c.back + .26, c.front - .26, c.waist - .03, c.waist + .03, Oak);
		Lined(s, k, c.half, c.back + .12, c.front - .12, c.deck + .13, c.waist - .12);
		const double mid = (c.front + c.back) / 2;
		s.Box({mid - .38, std::min(k * (c.half - .01), k * (c.half + .02)), c.waist - .56}, {mid + .38, std::max(k * (c.half - .01), k * (c.half + .02)), c.waist - .32}, Brass, .01);
		for (double x : {c.back - .05, c.front + .05}) { s.Bar({x, k * (c.half + .02), c.deck + .15}, {x, k * (c.half + .02), c.waist + .25}, .018, .018, 8, Steel); for (double z : {c.deck + .18, c.waist + .22}) s.Bar({x, k * (c.half + .02), z}, {x + (x > mid ? -.07 : .07), k * (c.half - .03), z}, .014, .014, 6, Steel); }
	}
	for (double x : {c.front - .03, c.back + .03}) {
		if (x < c.front - .1 && !closed_back) continue;
		const Placed placed(s, s.at.Moved({x, 0, 0}));
		const double y = c.half - .05;
		std::vector<V3> o{{0, -y, c.deck}, {0, y, c.deck}, {0, y, c.eaves}};
		for (int i = 1; i < 12; i++) { const double t = Pi * i / 12; o.push_back({0, y * std::cos(t), c.eaves + (c.rise - .03) * std::pow(std::sin(t), .75)}); }
		o.push_back({0, -y, c.eaves});
		s.Plate(o, -.025, .025, Livery.Times(.92));
		for (double u : {-look, look}) { const Placed glass(s, AlongX(s.at.Moved({0, u, c.eaves - .10}))); s.Lathe({0, 0, 0}, {{0, -.034}, {.17, -.034}, {.21, -.045}, {.225, -.02}, {.225, .02}, {.21, .045}, {.17, .034}, {0, .034}}, 24, Brass); s.Bar({0, 0, -.045}, {0, 0, .045}, .165, .165, 24, Glass); }
	}
	Sheet(s, Arc(c.half + .10, c.eaves + .02, c.rise + .05, 18), c.back - .28, c.front + .28, .05, Roofing, Pale);
	for (double x : {c.back - .1, (c.front + c.back) / 2, c.front + .1}) { std::vector<V3> rib = Arc(c.half + .08, c.eaves + .04, c.rise + .06, 14); for (V3 &p : rib) p.x = x; s.Tube(rib, .02, .02, 6, Roofing.Times(.8)); }
	s.Box({c.back, -c.half + .06, c.deck - .02}, {c.front, c.half - .06, c.deck + .04}, Oak, .01);
	Along(s, {c.front - .14, 0, (c.deck + c.eaves) / 2}, {{0, -.12}, {.50, -.12}, {.60, -.04}, {.60, .05}}, 30, Black);
	for (double y : {-.26, 0.0, .26}) { s.Bar({c.front - .30, y, (c.deck + c.eaves) / 2 + .28}, {c.front - .25, y, (c.deck + c.eaves) / 2 + .28}, .085, .085, 14, Brass); s.Bar({c.front - .31, y, (c.deck + c.eaves) / 2 + .28}, {c.front - .295, y, (c.deck + c.eaves) / 2 + .28}, .068, .068, 14, Pale); }
	Person(s, {c.front - .95, c.half - .50, c.deck + .32}, .25, 0x35506E, 0x2A3140);
	Person(s, {c.back + .45, -c.half + .62, c.deck + .30}, 2.6, 0x7A5236, 0x4E3627);
}

/** Steps to climb up, from the deck down. */
void Steps(Shape &s, double k, double x, double deck)
{
	for (double u : {-.17, .17}) s.Box({x + u - .015, k * 1.30 - .02, .50}, {x + u + .015, k * 1.30 + .02, deck - .04}, Black, .006);
	for (double z : {.50, (.50 + deck) / 2}) s.Box({x - .19, k * 1.27 - .12, z}, {x + .19, k * 1.27 + .12, z + .03}, Oak, .008);
}

void Chimney(Shape &s, double x, double low, double high, double r, const Paint &cap)
{
	const double h = high - low;
	s.Lathe({x, 0, low}, {{r * 1.6, 0}, {r * 1.28, .08}, {r * 1.05, .18}, {r * .96, .28}, {r, h - .18}}, 28, Black);
	s.Lathe({x, 0, high - .20}, {{r, 0}, {r * 1.22, .04}, {r * 1.36, .10}, {r * 1.36, .15}, {r * 1.18, .20}, {r * .88, .20}, {r * .8, .05}, {r * .8, -.3}}, 28, cap);
	s.Bar({x, 0, high - .5}, {x, 0, high - .45}, r * .8, r * .8, 20, Night);
}
void Dome(Shape &s, double x, double z, double r, double h, const Paint &p) { s.Lathe({x, 0, z}, {{r * 1.36, 0}, {r * 1.1, .08}, {r, .17}, {r, h * .62}, {r * .87, h * .80}, {r * .52, h * .95}, {0, h}}, 30, p); }
void Valves(Shape &s, double x, double z) { s.Lathe({x, 0, z}, {{.20, 0}, {.15, .05}, {.15, .14}, {.18, .16}, {.18, .20}, {0, .21}}, 20, Brass); for (double y : {-.08, .08}) s.Lathe({x, y, z + .19}, {{.045, 0}, {.045, .14}, {.06, .15}, {.06, .18}, {.02, .22}, {0, .23}}, 12, Copper); }
void Whistle(Shape &s, double x, double y, double z) { s.Lathe({x, y, z}, {{.025, 0}, {.025, .22}, {.05, .23}, {.05, .37}, {.02, .40}, {0, .42}}, 12, Brass); }

void Molehill(Shape &s)
{
	/* Small, round and proud, with its water in a saddle over the boiler. */
	constexpr double END = 4.8, BEAM = 4.37, DECK = 1.34, Z = 2.10, R = .60, TANK = .92;
	for (double k : {-1.0, 1.0}) {
		s.Box({-4.25, k * .60 - .03, .52}, {4.25, k * .60 + .03, 1.28}, Black, .01);
		for (double x : {-1.6, 0.0, 1.6}) s.Box({x - .16, k * .60 - .05, .36}, {x + .16, k * .60 + .05, .80}, Black.Times(1.3), .015);
		for (double x : {-.8, .8}) for (int i = 0; i < 4; i++) s.Box({x - .42 + i * .07, k * .56 - .03, .88 + i * .035}, {x + .42 - i * .07, k * .56 + .03, .91 + i * .035}, Black.Times(1.5), .004);
		s.Box({-4.33, k * 1.02 - .36, DECK - .055}, {4.20, k * 1.02 + .36, DECK}, Livery.Times(.85), .012);
		s.Box({-4.33, k * 1.37 - .018, DECK - .15}, {4.20, k * 1.37 + .018, DECK + .005}, Signal, .01);
		Cylinder(s, k, 2.62, 1.02, .56, 1.50, DECK);
		Steps(s, k, -2.45, DECK);
		Steps(s, k, 3.98, DECK);
		for (double x : {-2.35, 2.35}) { const V3 pipe[] = {{x * .8, k * .84, 1.30}, {x * .93, k * .78, .95}, {x * .97, k * .75, .4}, {x * .955, k * .75, .10}}; s.Tube(pipe, .020, .018, 7, Copper); }
		/* A box for tools, and a rail along the tank. */
		s.Box({.10, k * 1.12 - .19, DECK}, {1.15, k * 1.12 + .19, DECK + .36}, Livery, .03);
		s.Box({.07, k * 1.12 - .21, DECK + .36}, {1.18, k * 1.12 + .21, DECK + .40}, Oak, .012);
		for (double x : {.35, .9}) s.Box({x - .03, k * 1.31 - .015, DECK + .28}, {x + .03, k * 1.31 + .015, DECK + .37}, Brass, .004);
		const V3 grip[] = {{-1.0, k * .92, 2.42}, {-.9, k * .99, 2.42}, {2.4, k * .99, 2.42}, {2.5, k * .92, 2.42}};
		s.Tube(grip, .018, .018, 8, Brass);
		/* Name on the tank, on a small plate that follows its round side. */
		const Placed plate(s, s.at.Moved({.75, 0, 0}));
		std::vector<V3> bow = k > 0 ? Bow(TANK + .012, Z + .06, .02, .27, 5) : Bow(TANK + .012, Z + .06, Pi - .27, Pi - .02, 5);
		Sheet(s, bow, -.62, .62, .02, Brass, Brass);
		bow = k > 0 ? Bow(TANK + .020, Z + .06, .05, .24, 5) : Bow(TANK + .020, Z + .06, Pi - .24, Pi - .05, 5);
		Sheet(s, bow, -.58, .58, .02, Signal, Signal);
	}
	s.Box({-4.2, -.62, .92}, {4.2, .62, 1.27}, Black.Times(.8), .02);
	Ends(s, END, BEAM, true);
	/* Boiler with brass bands, and the saddle. */
	Along(s, {0, 0, Z}, {{R, -1.6}, {R, 3.0}}, 44, Livery.Times(.9));
	Along(s, {2.72, 0, Z}, {{R - .002, -.03}, {R + .014, -.03}, {R + .014, .03}, {R - .002, .03}}, 44, Brass);
	Along(s, {3.0, 0, Z}, {{R, -.02}, {R + .04, 0}, {R + .04, .72}, {R, .75}}, 44, Black);
	SmokeDoor(s, 3.74, Z, R);
	s.Box({3.05, -.45, 1.25}, {3.68, .45, 1.75}, Black, .04);
	s.Box({-1.35, -.52, 1.25}, {-.2, .52, 1.95}, Black, .03);
	constexpr double A = -1.05, B = 2.55, LOW = -.42;
	Sheet(s, Bow(TANK, Z + .06, LOW, Pi - LOW, 40), A, B, .05, Livery, Livery.Times(.6));
	{ std::vector<V3> o = Bow(TANK - .02, Z + .06, LOW, Pi - LOW, 40); s.Plate(o, A + .03, B - .03, Livery.Times(.92)); }
	for (double x : {A + .06, B - .06}) Sheet(s, Bow(TANK + .012, Z + .06, LOW, Pi - LOW, 40), x - .035, x + .035, .02, Brass, Brass);
	for (double x : {A + .20, B - .20}) Sheet(s, Bow(TANK + .006, Z + .06, LOW + .04, Pi - LOW - .04, 40), x - .012, x + .012, .012, Lining, Lining);
	s.Bar({1.5, 0, Z + TANK + .02}, {1.5, 0, Z + TANK + .16}, .20, .18, 20, Livery.Times(.85));
	s.Lathe({1.5, 0, Z + TANK + .15}, {{.22, 0}, {.22, .03}, {.05, .07}, {.04, .11}, {0, .12}}, 20, Brass);
	Chimney(s, 3.36, Z + R - .02, 4.0, .21, Copper);
	Dome(s, -.62 + .02, Z + TANK + .02, .22, .46, Brass);
	Valves(s, -1.28, Z + R - .02);
	Whistle(s, -1.40, .30, Z + .50);
	{ const V3 pipe[] = {{-1.3, .52, 2.42}, {-1.12, .58, 2.30}, {-.9, .60, 1.72}, {.6, .60, 1.66}, {2.9, .62, 1.70}, {3.2, .66, 1.8}}; s.Tube(pipe, .024, .024, 8, Copper); }
	s.Lathe({2.86, 0, Z + R - .02}, {{.15, 0}, {.12, .05}, {.12, .30}, {.16, .33}, {.17, .42}, {.10, .55}, {.04, .60}, {0, .61}}, 20, Brass); // A bell-shaped valve.
	/* Cab, and a box with coal behind it. */
	Cab(s, {-1.55, -3.30, DECK, 2.32, 3.10, 1.34}, true);
	for (double k : {-1.0, 1.0}) { s.Box({-4.22, k * 1.28 - .03, DECK}, {-3.29, k * 1.28 + .03, 2.45}, Livery, .015); s.Box({-4.26, k * 1.30 - .035, 2.43}, {-3.30, k * 1.30 + .035, 2.50}, Livery.Times(.8), .015); Lined(s, k, 1.31, -4.12, -3.42, DECK + .13, 2.30); }
	s.Box({-4.25, -1.28, DECK}, {-4.19, 1.28, 2.45}, Livery, .012);
	s.Box({-4.21, -1.26, 2.0}, {-3.3, 1.26, 2.06}, Night, .01);
	{ const Placed heap(s, s.at.Moved({-3.76, 0, 2.38})); Mound(s, .42, 1.24, .30, 240, .09, Made(Surface::Stone, 0x2A2B2E, .85), false, 7110); }
	for (double y : {-.92, .92}) { HeadLamp(s, {4.18, y, 1.42}, 1); HeadLamp(s, {-4.30, y, 1.52}, -1); }
	for (double k : {-1.0, 1.0}) { s.Box({3.95, k * .92 - .06, 1.30}, {4.25, k * .92 + .06, 1.37}, Black, .01); s.Box({-4.38, k * .92 - .06, 1.32}, {-4.2, k * .92 + .06, 1.39}, Black, .01); }
	/* A bucket and a lamp that somebody hung up. */
	s.Lathe({-4.33, .35, 1.86}, {{.09, 0}, {.12, .22}, {.105, .22}, {.08, .02}}, 16, Zinc);
	{ const V3 grip[] = {{-4.33, .24, 2.07}, {-4.33, .28, 2.20}, {-4.33, .35, 2.24}, {-4.33, .42, 2.20}, {-4.33, .46, 2.07}}; s.Tube(grip, .008, .008, 5, Black); }
	s.Bar({-4.18, .35, 2.24}, {-4.36, .35, 2.24}, .012, .012, 6, Black);
}

/** Frame, cylinders and deck of one of the two engines below a Badger. Its middle is the place where it turns. */
void BadgerWorks(Shape &s)
{
	constexpr double DECK = 1.42;
	for (double k : {-1.0, 1.0}) {
		s.Box({-2.45, k * .60 - .03, .56}, {2.92, k * .60 + .03, 1.36}, Black, .01);
		for (double x : {-1.80, -.35, 1.10}) s.Box({x - .17, k * .60 - .05, .42}, {x + .17, k * .60 + .05, .88}, Black.Times(1.3), .015);
		for (double x : {-1.075, .375}) for (int i = 0; i < 4; i++) s.Box({x - .42 + i * .07, k * .56 - .03, .96 + i * .035}, {x + .42 - i * .07, k * .56 + .03, .99 + i * .035}, Black.Times(1.5), .004);
		s.Box({-2.50, k * 1.02 - .36, DECK - .055}, {2.94, k * 1.02 + .36, DECK}, Livery.Times(.85), .012);
		s.Box({-2.50, k * 1.37 - .018, DECK - .16}, {2.94, k * 1.37 + .018, DECK + .005}, Signal, .01);
		Cylinder(s, k, 1.98, .95, .62, .84, DECK);
		Steps(s, k, -2.28, DECK);
		const V3 pipe[] = {{-2.45, k * .30, 1.05}, {-1.2, k * .45, 1.15}, {1.2, k * .50, 1.15}, {2.2, k * .62, 1.05}}; s.Tube(pipe, .06, .06, 10, Black.Times(1.6));
	}
	s.Box({-2.40, -.60, 1.26}, {2.9, .60, DECK - .01}, Black.Times(.8), .02);
	s.Lathe({0, 0, 1.0}, {{0, 0}, {.30, 0}, {.30, .26}, {0, .27}}, 20, Steel);
}

/** Buffers on the outer end only. */
void OneEnd(Shape &s, double end, double beam)
{
	/* `Ends` makes both, around x = 0, so it runs on its own shape and only the front half stays. */
	Shape both;
	Ends(both, 20 + end, 20 + beam, true);
	const Placed moved(s, s.at.Moved({-20, 0, 0}));
	for (const Triangle &t : both.triangles) if (t.p[0].x > 0) { Triangle u = t; for (int i = 0; i < 3; i++) { u.p[i] = s.at.At(t.p[i]); u.n[i] = s.at.Way(t.n[i]); } s.triangles.push_back(u); }
}

void BadgerFront(Shape &s)
{
	constexpr double DECK = 1.42, A = -1.95, B = 2.60, TOP = 3.05, HALF = 1.36;
	BadgerWorks(s);
	OneEnd(s, 3.40, 2.97);
	/* Water tank with round edges. */
	Hull tank;
	tank.levels = {{DECK, B, A, HALF, .22}, {2.62, B, A, HALF, .22}};
	tank.Top(TOP - 2.62, .42, 7);
	tank.Skin(s, [](double) { return Livery; });
	for (double z : {DECK + .10, 2.50}) tank.Band(s, z, z + .05, .012, z < 2 ? Black : Brass);
	for (double k : {-1.0, 1.0}) {
		Lined(s, k, HALF, A + .30, B - .30, DECK + .26, 2.40);
		Lined(s, k, HALF, A + .36, B - .36, DECK + .32, 2.34, Signal, .012);
		s.Box({-.45, std::min(k * (HALF - .01), k * (HALF + .02)), 1.90}, {1.05, std::max(k * (HALF - .01), k * (HALF + .02)), 2.10}, Brass, .008);
		s.Box({-.42, std::min(k * (HALF + .01), k * (HALF + .028)), 1.925}, {1.02, std::max(k * (HALF + .01), k * (HALF + .028)), 2.075}, Signal, .003);
		const V3 grip[] = {{A + .3, k * .92, TOP - .02}, {A + .35, k * .96, TOP + .16}, {B - .35, k * .96, TOP + .16}, {B - .3, k * .92, TOP - .02}};
		s.Tube(grip, .016, .016, 7, Steel);
	}
	for (double x : {-1.1, 1.6}) { s.Bar({x, 0, TOP - .04}, {x, 0, TOP + .12}, .26, .24, 22, Livery.Times(.85)); s.Lathe({x, 0, TOP + .11}, {{.27, 0}, {.27, .03}, {.06, .08}, {0, .09}}, 22, Black); s.Box({x - .30, -.03, TOP + .10}, {x + .30, .03, TOP + .21}, Black, .008); }
	s.Box({B - .02, -.34, 1.62}, {B + .02, .34, 1.80}, Brass, .006);
	for (double y : {-.95, .95}) { s.Box({B - .05, y - .06, 1.60}, {B + .32, y + .06, 1.66}, Black, .01); HeadLamp(s, {B + .20, y, 1.70}, 1); }
	HeadLamp(s, {B - .30, 0, TOP - .10}, 1);
	for (double y : {-.2, .2}) s.Bar({B + .06, y + .55, 1.45}, {B + .06, y + .55, TOP - .25}, .014, .014, 6, Steel);
	for (int i = 0; i < 5; i++) s.Bar({B + .06, .35, 1.62 + i * .26}, {B + .06, .75, 1.62 + i * .26}, .012, .012, 6, Steel);
}

void BadgerBack(Shape &s)
{
	constexpr double DECK = 1.42, A = -1.95, B = 2.60, TOP = 3.02, HALF = 1.36;
	BadgerWorks(s);
	OneEnd(s, 3.40, 2.97);
	const Paint coal = Made(Surface::Stone, 0x2A2B2E, .85);
	s.Box({A, -HALF + .03, DECK}, {B, HALF - .03, 2.38}, Livery.Times(.95), .03);
	for (double k : {-1.0, 1.0}) {
		s.Box({A, k * (HALF - .03) - .03, DECK}, {B, k * (HALF - .03) + .03, TOP}, Livery, .02);
		s.Box({A - .03, k * (HALF - .02) - .05, TOP - .02}, {B + .03, k * (HALF - .02) + .05, TOP + .05}, Livery.Times(.8), .02);
		Lined(s, k, HALF, A + .18, B - .18, DECK + .26, 2.40);
		Lined(s, k, HALF, A + .24, B - .24, DECK + .32, 2.34, Signal, .012);
		Rivets(s, {A + .1, k * HALF, 2.52}, {B - .1, k * HALF, 2.52}, {0, k, 0}, 44, Livery);
		Rivets(s, {A + .1, k * HALF, 2.90}, {B - .1, k * HALF, 2.90}, {0, k, 0}, 44, Livery);
	}
	for (double x : {A + .03, B - .03}) s.Box({x - .03, -HALF + .05, 2.36}, {x + .03, HALF - .05, TOP + .02}, Livery, .012);
	{ const Placed heap(s, s.at.Moved({(A + B) / 2, 0, 2.86})); Mound(s, (B - A) / 2 - .08, HALF - .08, .46, 1000, .11, coal, false, 7120); }
	for (double y : {-.95, .95}) { s.Box({B - .02, y - .06, 1.60}, {B + .32, y + .06, 1.66}, Black, .01); HeadLamp(s, {B + .20, y, 1.70}, 1); }
	for (double y : {-.2, .2}) s.Bar({B + .06, y, 1.45}, {B + .06, y, TOP + .02}, .016, .016, 6, Steel);
	for (int i = 0; i < 6; i++) s.Bar({B + .06, -.2, 1.58 + i * .26}, {B + .06, .2, 1.58 + i * .26}, .014, .014, 6, Steel);
	/* A shovel that leans in a corner. */
	s.Bar({B - .25, 1.0, 2.95}, {B - .05, 1.12, 3.75}, .018, .018, 8, Oak);
}

void Badger(Shape &s)
{
	/* Boiler and cab, which hang between two engines. */
	constexpr double Z = 2.36, R = .93, FLOOR = 1.40, A = -.10, B = 2.45;
	for (double k : {-1.0, 1.0}) {
		s.Box({-6.2, k * .38 - .09, .98}, {6.2, k * .38 + .09, 1.24}, Black, .02);
		s.Box({-3.62, k * 1.16 - .20, FLOOR - .16}, {3.42, k * 1.16 + .20, FLOOR - .08}, Livery.Times(.85), .012);
		s.Box({-3.62, k * 1.37 - .018, FLOOR - .28}, {3.42, k * 1.37 + .018, FLOOR - .06}, Signal, .01);
		s.Box({-3.5, k * .85 - .06, .92}, {3.4, k * .85 + .06, FLOOR - .15}, Black, .02);
		for (double x : {-3.2, 3.0}) Steps(s, k, x, FLOOR);
		for (double x : {-1.0, .6, 2.2}) s.Box({x - .05, k * .75 - .32, FLOOR - .10}, {x + .05, k * .75 + .32, 1.75}, Black, .012);
		const V3 grip[] = {{-1.1, k * .86, 2.90}, {-.9, k * .93, 2.93}, {3.1, k * .93, 2.93}, {3.3, k * .84, 2.93}};
		s.Tube(grip, .018, .018, 8, Steel);
		for (double x : {.0, 1.2, 2.4}) s.Bar({x, k * .74, 2.88}, {x, k * .93, 2.93}, .014, .018, 6, Steel);
		/* Pipes that bring steam to both engines, with a bend. */
		const V3 pipe[] = {{3.05, k * .90, 2.10}, {3.08, k * 1.06, 1.75}, {3.0, k * 1.06, 1.50}, {2.6, k * 1.06, 1.42}, {-2.6, k * 1.06, 1.42}, {-3.3, k * .85, 1.25}};
		s.Tube(pipe, .055, .055, 10, Copper);
		{ const Placed along(s, AlongX(s.at.Moved({.4, k * 1.12, 1.62}))); s.Lathe({0, 0, 0}, {{0, 0}, {.12, .02}, {.16, .08}, {.16, 1.22}, {.12, 1.28}, {0, 1.30}}, 18, Black.Times(1.3)); for (double x : {.25, 1.05}) s.Lathe({0, 0, x}, {{.158, -.02}, {.17, -.02}, {.17, .02}, {.158, .02}}, 18, Brass); }
	}
	s.Box({-3.5, -.60, 1.10}, {3.3, .60, 1.36}, Black.Times(.8), .02);
	Along(s, {0, 0, Z}, {{R, A}, {R, B}}, 52, Livery);
	for (double x : {A + .05, .85, 1.65, B - .02}) Along(s, {x, 0, Z}, {{R - .002, -.03}, {R + .014, -.03}, {R + .014, .03}, {R - .002, .03}}, 52, x > 2 || x < .1 ? Brass : Lining);
	Along(s, {B, 0, Z}, {{R, -.01}, {R + .04, .01}, {R + .04, .88}, {R, .92}}, 52, Black);
	SmokeDoor(s, 3.36, Z, R);
	s.Box({2.55, -.62, 1.3}, {3.25, .62, 1.75}, Black, .04);
	/* Square firebox with round edges, and an ash pan below. */
	Hull fire;
	fire.levels = {{1.44, .0, -1.60, .96, .06}, {1.9, .0, -1.60, 1.06, .06}, {2.9, .0, -1.60, 1.08, .06}};
	fire.Top(.44, .40, 7, .1);
	fire.Skin(s, [](double) { return Livery; });
	for (double k : {-1.0, 1.0}) for (int i = 0; i < 3; i++) Rivets(s, {-1.32, k * 1.07, 2.1 + i * .28}, {-.12, k * 1.075, 2.1 + i * .28}, {0, k, 0}, 10, Livery);
	fire.Band(s, 1.95, 2.0, .012, Brass);
	Chimney(s, 2.88, Z + R - .01, 4.12, .27, Copper);
	Dome(s, 1.25, Z + R - .04, .34, .56, Brass);
	s.Lathe({2.05, 0, Z + R - .04}, {{.36, 0}, {.30, .07}, {.28, .14}, {.28, .34}, {.31, .35}, {.31, .39}, {.10, .45}, {0, .47}}, 26, Livery);
	s.Lathe({.40, 0, Z + R - .04}, {{.36, 0}, {.30, .07}, {.28, .14}, {.28, .34}, {.31, .35}, {.31, .39}, {.10, .45}, {0, .47}}, 26, Livery);
	Valves(s, -.7, 3.32);
	Whistle(s, -1.15, .45, 3.24);
	Cab(s, {-1.45, -3.45, FLOOR, 2.55, 3.36, 1.395, .52}, true, 1.10);
}

constexpr double MG_DECK = 2.08; ///< Above the large wheels of Marigold.
const Paint Ivory = Made(Surface::Metal, 0xF7EDD6, .36);

void Marigold(Shape &s)
{
	/* Smooth and fast. Its middle lies 3.2 m before that of the whole vehicle. */
	constexpr double END = 6.70, BEAM = 6.27, HALF = 1.38;
	for (double k : {-1.0, 1.0}) {
		s.Box({-5.7, k * .60 - .03, .86}, {6.2, k * .60 + .03, 1.96}, Black, .01);
		for (double x : {-2.25, -.15, 1.95}) s.Box({x - .19, k * .60 - .05, .74}, {x + .19, k * .60 + .05, 1.24}, Black.Times(1.3), .015);
		for (double x : {-1.2, .9}) for (int i = 0; i < 4; i++) s.Box({x - .52 + i * .08, k * .56 - .03, 1.36 + i * .035}, {x + .52 - i * .08, k * .56 + .03, 1.39 + i * .035}, Black.Times(1.5), .004);
		s.Box({-5.65, k * 1.02 - .36, MG_DECK - .055}, {4.9, k * 1.02 + .36, MG_DECK - .004}, Livery.Times(.85), .012);
		/* Skirt that shows most of the wheels, with a stripe. */
		s.Box({-3.40, k * (HALF - .02) - .02, 1.70}, {3.30, k * (HALF - .02) + .02, MG_DECK}, Livery, .014);
		s.Box({-3.36, std::min(k * (HALF - .01), k * (HALF + .012)), 1.76}, {3.30, std::max(k * (HALF - .01), k * (HALF + .012)), 1.82}, Ivory, .006);
		Cylinder(s, k, 3.32, 1.16, .98, 2.00, 1.86);
		Steps(s, k, -5.35, MG_DECK);
		for (double x : {-1.2, .9}) { const V3 pipe[] = {{x, k * .84, 1.95}, {x - .04, k * .78, 1.55}, {x - .02, k * .75, .7}, {x + .02, k * .75, .12}}; s.Tube(pipe, .022, .02, 7, Copper); }
		/* Frame of the wheel below the cab. */
		s.Box({-5.1, k * .98 - .035, .62}, {-3.5, k * .98 + .035, .78}, Black, .012);
		s.Box({-4.45, k * 1.0 - .09, .36}, {-4.15, k * 1.0 + .09, .74}, Black.Times(1.25), .025);
		s.Box({3.0, k * .98 - .03, .52}, {5.65, k * .98 + .03, .64}, Black, .012); // And of those in front.
		for (double x : {3.25, 5.35}) s.Box({x - .12, k * 1.0 - .08, .34}, {x + .12, k * 1.0 + .08, .60}, Black.Times(1.25), .025);
	}
	s.Box({-5.6, -.62, 1.35}, {5.5, .62, 1.94}, Black.Times(.8), .02);
	OneEnd(s, END, BEAM);
	/* Lower nose, round when seen from above. */
	Hull low;
	low.levels = {{.96, 6.05, 4.10, 1.30, .92}, {1.10, 6.16, 4.10, 1.36, .97}, {1.50, 6.24, 4.10, HALF, .99}, {MG_DECK, 6.22, 4.10, HALF, .99}};
	low.Skin(s, [](double) { return Livery; });
	low.Band(s, 1.76, 1.82, .014, Ivory);
	low.Band(s, 1.66, 1.69, .012, Ivory);
	low.Band(s, 1.00, 1.05, .012, Black);
	/* Casing of the boiler. Its nose leans back. */
	Hull b;
	constexpr double BACK = -3.30;
	b.levels = {{MG_DECK, 6.20, BACK, 1.20, 1.16}, {2.20, 6.18, BACK, 1.12, 1.08}, {2.45, 6.10, BACK, 1.06, 1.02}, {2.75, 5.96, BACK, 1.04, 1.0}, {3.02, 5.76, BACK, 1.02, .98}};
	b.Top(.86, .98, 14, 1.15);
	b.Skin(s, [](double) { return Livery; });
	for (double z : {2.62, 2.73}) b.Band(s, z, z + .045, .010, Ivory);
	b.Band(s, 2.10, 2.15, .012, Brass);
	for (double k : {-1.0, 1.0}) {
		for (int i = 0; i < 5; i++) { const double x = -2.6 + i * 1.5; b.Side(s, k, x - .26, x + .26, 2.26, 2.48, .05, .010, Livery.Times(.86)); }
		b.Side(s, k, -.2, 1.5, 2.84, 3.02, .03, .018, Brass); b.Side(s, k, -.16, 1.46, 2.865, 2.995, .02, .026, Signal);
		const V3 grip[] = {{-3.0, k * .98, 3.18}, {-2.9, k * 1.06, 3.22}, {4.4, k * 1.06, 3.22}, {4.6, k * .95, 3.18}};
		s.Tube(grip, .016, .016, 7, Steel);
	}
	/* The lamp in the middle of the nose, and wings of brass beside it. */
	{ const V3 at = b.P(0, 2.92, 1); RoundLamp(s, at + V3{.02, 0, 0}, .20, .22, Brass, Light); }
	for (double k : {-1.0, 1.0}) {
		RoundLamp(s, low.P(low.OnEnd(k * .88, 1.42, false), 1.42, k) + V3{.05, 0, 0}, .13, .16, Brass, Light);
		for (int i = 0; i < 4; i++) { const double u = k * (.30 + i * .02), z = 2.98 - i * .065; const double a = b.OnEnd(std::abs(u), z, false), c = b.OnEnd(1.05 - i * .13, z + .05, false); const V3 p = b.P(a, z, k) + V3{.012, 0, 0}, q = b.P((a + c) / 2, z + .02, k) + b.Out((a + c) / 2, z + .02, k) * .014, r = b.P(c, z + .05, k) + b.Out(c, z + .05, k) * .012; const V3 wing[] = {p, q, r}; s.Tube(wing, .018, .008, 6, Brass); }
	}
	/* Chimney and dome are low, inside a cowl. */
	Hull cowl;
	cowl.levels = {{3.70, 4.75, .10, .34, .33}, {3.90, 4.62, .40, .32, .31}};
	cowl.Top(.10, .24, 5, 1.6);
	cowl.Skin(s, [](double) { return Livery.Times(.92); });
	s.Lathe({4.10, 0, 3.90}, {{.28, 0}, {.26, .10}, {.27, .16}, {.23, .19}, {.19, .17}, {.19, .0}}, 26, Copper);
	s.Bar({4.10, 0, 3.88}, {4.10, 0, 4.01}, .188, .188, 20, Night);
	Whistle(s, 2.4, .20, 3.93);
	Valves(s, -1.6, 3.84);
	/* Cab, with windows that lie in the wind. */
	Hull cab;
	cab.levels = {{MG_DECK - .10, -3.18, -5.70, 1.40, .10}, {2.90, -3.18, -5.70, 1.42, .10}, {3.55, -3.42, -5.70, 1.38, .10}};
	cab.Top(.52, 1.0, 9, .12);
	cab.Skin(s, [](double z) { return z > 3.58 ? Roofing : Livery; });
	cab.Band(s, 2.62, 2.665, .010, Ivory);
	cab.Band(s, 2.73, 2.775, .010, Ivory);
	for (double k : {-1.0, 1.0}) {
		cab.Window(s, k, -4.42, -3.62, 2.92, 3.46, .10, Brass);
		cab.Side(s, k, -5.58, -4.62, 2.05, 3.50, .06, .006, Night); // Open, to climb in.
		for (double x : {-5.64, -4.56}) s.Bar({x, k * 1.44, 2.15}, {x, k * 1.44, 3.2}, .018, .018, 8, Brass);
		cab.Side(s, k, -4.35, -3.70, 2.22, 2.44, .03, .02, Brass);
		cab.EndWindow(s, false, k > 0 ? 1.12 : -1.34, k > 0 ? 1.34 : -1.12, 2.92, 3.42, .05, Brass);
		Person(s, {-5.15, k * .95, MG_DECK + .30}, k > 0 ? .3 : 2.8, k > 0 ? 0x35506E : 0x7A5236, 0x2A3140);
	}
	cab.End(s, true, -.95, .95, 2.15, 3.50, .10, .006, Night);
	Sheet(s, Arc(1.40, 3.56, .54, 18), -6.05, -5.62, .04, Roofing, Pale);
}

void MarigoldTender(Shape &s)
{
	/* From x = -3.6, where its buffers touch the next vehicle, to 3.5 behind the cab. */
	constexpr double HALF = 1.40, A = -3.12, B = 3.30, LOW = 1.02, TOP = 3.16;
	for (double k : {-1.0, 1.0}) s.Box({A, k * 1.12 - .05, .96}, {B, k * 1.12 + .05, LOW + .12}, Black, .015);
	for (double x : {-2.0, 2.0}) s.Box({x - .28, -1.12, .94}, {x + .28, 1.12, LOW + .1}, Black, .02);
	{ const Placed back(s, s.at.Turned(Pi)); OneEnd(s, 3.60, 3.17); }
	Hull t;
	t.levels = {{LOW, B, A, HALF - .06, .12}, {1.14, B, A, HALF, .12}, {2.72, B, A, HALF, .12}};
	t.Top(TOP - 2.72, .24, 6, .4);
	t.Skin(s, [](double) { return Livery; });
	for (double z : {1.76, 2.62, 2.73}) t.Band(s, z, z + .05, .010, Ivory);
	t.Band(s, 1.20, 1.25, .010, Black);
	for (double k : {-1.0, 1.0}) {
		t.Side(s, k, -1.2, 1.4, 2.02, 2.32, .04, .016, Brass);
		t.Side(s, k, -1.15, 1.35, 2.05, 2.29, .03, .024, Signal); // The game writes the name of the company here.
		Rivets(s, {A + .2, k * HALF, 2.50}, {B - .2, k * HALF, 2.50}, {0, k, 0}, 54, Livery);
		Steps(s, k, 3.05, 1.2);
		s.Box({-1.0, k * .92 - .03, TOP - .06}, {3.1, k * .92 + .03, TOP + .24}, Livery.Times(.9), .015); // Boards that hold the coal.
	}
	for (double x : {-1.0, 3.1}) s.Box({x - .03, -.95, TOP - .06}, {x + .03, .95, TOP + .24}, Livery.Times(.9), .015);
	{ const Placed heap(s, s.at.Moved({1.05, 0, TOP + .10})); Mound(s, 1.98, .87, .44, 800, .11, Made(Surface::Stone, 0x2A2B2E, .85), false, 7130); }
	s.Bar({-2.05, 0, TOP - .04}, {-2.05, 0, TOP + .10}, .28, .26, 22, Livery.Times(.85));
	s.Lathe({-2.05, 0, TOP + .09}, {{.29, 0}, {.29, .03}, {.06, .08}, {0, .09}}, 22, Black);
	/* Folds that keep the wind out behind the cab. */
	for (int i = 0; i < 3; i++) s.Box({B + .02 + i * .07, -1.15, 1.5}, {B + .06 + i * .07, 1.15, 3.1 + .02 * i}, Night.Times(1.6), .015);
	const Placed back(s, s.at.Turned(Pi));
	for (double y : {-.95, .95}) { HeadLamp(s, {3.24, y, 1.62}, 1); s.Box({3.05, y - .06, 1.52}, {3.32, y + .06, 1.58}, Black, .01); }
	for (double y : {-.2, .2}) s.Bar({3.20, y, 1.3}, {3.20, y, 3.1}, .016, .016, 6, Steel);
	for (int i = 0; i < 6; i++) s.Bar({3.20, -.2, 1.42 + i * .28}, {3.20, .2, 1.42 + i * .28}, .014, .014, 6, Steel);
}

} // namespace

void MakeSteam(Shape &s, int i)
{
	switch (i) {
		case piece::MOLEHILL: Molehill(s); break;
		case piece::MOLEHILL_AXLE: Axle(s, .56, 10, .25, Livery); break;
		case piece::MOLEHILL_COUPLING: Coupling(s, 1.6); break;
		case piece::MOLEHILL_ROD: Rod(s, 2.0); break;
		case piece::BADGER: Badger(s); break;
		case piece::BADGER_FRONT: BadgerFront(s); break;
		case piece::BADGER_BACK: BadgerBack(s); break;
		case piece::BADGER_AXLE: Axle(s, .62, 11, .28, Livery); break;
		case piece::BADGER_COUPLING: Coupling(s, 1.45); break;
		case piece::BADGER_ROD: Rod(s, 1.75); break;
		case piece::SHORT_PISTON: Piston(s, 1.0); break;
		case piece::MARIGOLD: Marigold(s); break;
		case piece::MARIGOLD_TENDER: MarigoldTender(s); break;
		case piece::MARIGOLD_AXLE: Axle(s, .98, 18, .34, Livery); break;
		case piece::MARIGOLD_COUPLING: Coupling(s, 2.1); break;
		case piece::MARIGOLD_ROD: Rod(s, 2.75); break;
		default: Piston(s, 1.2); break;
	}
}

} // namespace rv::art
