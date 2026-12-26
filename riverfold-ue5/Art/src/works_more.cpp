// Riverfold: tanks, pumps, cranes, and things of wood and stone for industries.
#include "kit.h"
#include "rvart/industry.h"

namespace rv::art {

namespace {

using namespace colour;

const Paint Steel = Made(Surface::Metal, 0xFFFFFF, .5, true), Black = Made(Surface::Metal, 0x3A3D42, .5), Rope = Made(Surface::Cloth, 0x8A6E4A, .9), Stuff = Made(Surface::Stone, 0xFFFFFF, .88, true), Cut = Made(Surface::Wood, 0xE2BC84, .8), Turf = Made(Surface::Leaf, 0x6E9A42, .9), Yellow = Made(Surface::Metal, 0xE8B23A, .5);

/** Round log along y, with its bark and its pale ends with rings. */
void Log(Shape &s, V3 a, V3 b, double r0, double r1, Random &r)
{
	s.Bar(a, b, r0, r1, 14, Vary(Bark, r, .16));
	const V3 d = Norm(b - a);
	const Paint end = Vary(Cut, r, .10);
	s.Bar(a - d * .012, a + d * .05, r0 * .90, r0 * .90, 14, end);
	s.Bar(b - d * .05, b + d * .012, r1 * .90, r1 * .90, 14, end);
	s.Bar(a - d * .018, a, r0 * .42, r0 * .42, 10, end.Times(.82));
	s.Bar(b, b + d * .018, r1 * .42, r1 * .42, 10, end.Times(.82));
}

void Wheel(Shape &s, V3 at, V3 axis, double radius, const Paint &p)
{
	/* Hand wheel of a valve. */
	const V3 u = Norm(Cross(axis, std::abs(axis.z) > .8 ? V3{1, 0, 0} : V3{0, 0, 1})), v = Cross(axis, u);
	std::vector<V3> ring;
	for (int i = 0; i <= 18; i++) ring.push_back(at + u * (radius * std::cos(2 * Pi * i / 18)) + v * (radius * std::sin(2 * Pi * i / 18)));
	s.Tube(ring, radius * .11, radius * .11, 6, p);
	for (int i = 0; i < 4; i++) s.Bar(at, ring[static_cast<size_t>(i * 4.5)], radius * .07, radius * .07, 5, p, false);
	s.Bar(at - axis * (radius * .9), at + axis * (radius * .1), radius * .10, radius * .10, 6, p);
}

/* ---- Tanks. ---- */

void Tank(Shape &s, bool large)
{
	/* 12 m wide or 8, and 9 m high. x points to where people come from. */
	const double R = large ? 5.55 : 3.55, WALL = large ? 7.4 : 7.0, TOP = 8.5;
	s.Lathe({0, 0, -1.2}, {{R + .38, 0}, {R + .38, 1.32}, {R + .30, 1.40}, {0, 1.40}}, 48, Rubble);
	s.Lathe({0, 0, .18}, {{R, 0}, {R, WALL - .18}, {R + .06, WALL - .18}, {R + .06, WALL - .06}, {R * .52, TOP - .45}, {.5, TOP - .18}, {0, TOP - .18}}, 64, Steel);
	/* Sheets: rings with seams, and rivets along them. */
	const int rings = 4, sheets = large ? 12 : 8;
	for (int k = 0; k < rings; k++) {
		const double z = .2 + (WALL - .2) * k / rings, z1 = .2 + (WALL - .2) * (k + 1) / rings;
		s.Lathe({0, 0, z}, {{R, 0}, {R + .035, 0}, {R + .035, .14}, {R, .14}}, 64, Steel.Times(.93));
		for (int i = 0; i < sheets; i++) {
			const double t = 2 * Pi * (i + (k % 2) * .5) / sheets;
			const Placed placed(s, s.at.Turned(t));
			s.Box({R - .03, -.07, z + .13}, {R + .025, .07, z1}, Steel.Times(.95), .006);
		}
		for (int i = 0; i < 96; i++) { const double t = 2 * Pi * (i + .5) / 96, c = std::cos(t), q = std::sin(t); s.Bar({(R + .03) * c, (R + .03) * q, z + .07}, {(R + .055) * c, (R + .055) * q, z + .07}, .022, .012, 5, Steel); }
	}
	/* A band in a warm colour, and a door for people that clean it. */
	s.Lathe({0, 0, WALL * .70}, {{R + .005, 0}, {R + .045, .02}, {R + .045, .48}, {R + .005, .50}}, 64, Made(Surface::Metal, 0xC2622E, .5));
	s.Bar({R - .05, -1.7, 1.15}, {R + .14 - .3, -1.7, 1.15}, .46, .46, 20, Steel.Times(.9));
	/* Rail along the edge of the roof, and a vent with a hat. */
	const int posts = large ? 24 : 16;
	std::vector<V3> rail, low;
	for (int i = 0; i <= posts * 2; i++) { const double t = Pi * i / posts, c = (R - .12) * std::cos(t), q = (R - .12) * std::sin(t); rail.push_back({c, q, WALL + 1.0}); low.push_back({c, q, WALL + .52}); }
	s.Tube(rail, .032, .032, 6, White);
	s.Tube(low, .020, .020, 6, White);
	for (int i = 0; i < posts; i++) { const V3 p = rail[i * 2]; s.Bar({p.x, p.y, WALL - .05}, p, .026, .026, 6, White, false); }
	s.Lathe({0, 0, TOP - .25}, {{.30, 0}, {.30, .42}, {.52, .44}, {.44, .58}, {0, .72}}, 18, Black);
	/* Stairs that climb around it, or a ladder. */
	if (large) {
		constexpr int STEPS = 34;
		std::vector<V3> hand, edge;
		for (int i = 0; i <= STEPS; i++) {
			const double t = -.35 + i * 2.35 / STEPS, z = .35 + (WALL - .3) * i / STEPS;
			const Placed placed(s, s.at.Turned(t));
			s.Box({R - .02, -.17, z - .04}, {R + .85, .17, z + .02}, Oak, .008);
			if (i % 3 == 0) s.Bar({R + .82, 0, z}, {R + .82, 0, z + 1.0}, .022, .022, 6, White, false);
			hand.push_back({(R + .82) * std::cos(t), (R + .82) * std::sin(t), z + 1.0});
			edge.push_back({(R + .86) * std::cos(t), (R + .86) * std::sin(t), z - .10});
		}
		s.Tube(hand, .03, .03, 6, White);
		s.Tube(edge, .07, .07, 6, Steel.Times(.85));
	} else {
		for (double y : {1.0, 1.5}) s.Bar({R + .16, y, .1}, {R + .16, y, WALL + 1.0}, .03, .03, 6, Black);
		for (int i = 0; i < 24; i++) s.Bar({R + .16, 1.0, .4 + i * .3}, {R + .16, 1.5, .4 + i * .3}, .018, .018, 5, Black, false);
	}
	/* Pipe with a valve. */
	const V3 pipe[] = {{R - .1, .15, .75}, {R + .5, .15, .75}, {R + .72, .15, .62}, {R + .78, .15, .35}, {R + .78, .15, -.3}};
	if (!large) { s.Tube(pipe, .14, .14, 10, Black); s.Bar({R + .24, .15, .75}, {R + .30, .15, .75}, .24, .24, 12, Black); Wheel(s, {R + .42, .15, 1.18}, {0, 0, 1}, .22, Made(Surface::Metal, 0xC23B2E, .5)); }
	else { const Placed placed(s, s.at.Turned(-.75)); s.Tube(pipe, .16, .16, 10, Black); s.Bar({R + .24, .15, .75}, {R + .30, .15, .75}, .27, .27, 12, Black); Wheel(s, {R + .42, .15, 1.22}, {0, 0, 1}, .26, Made(Surface::Metal, 0xC23B2E, .5)); }
}

/* ---- Pump for oil. ---- */

void Pumpjack(Shape &s)
{
	/* Along x: the well at x = 3.5, the beam turns at (.3, 0, 5.7) and the wheels at (-2.8, 0, 2.3). */
	Random r(8510);
	s.Box({-4.3, -1.25, -1.4}, {2.2, 1.25, .14}, Limestone.Times(.93), .05);
	for (double k : {-1.0, 1.0}) s.Box({-4.2, k * .75 - .14, .13}, {2.0, k * .75 + .14, .40}, Steel.Times(.9), .015);
	for (double x : {-3.9, -1.6, 1.7}) s.Box({x - .1, -.88, .16}, {x + .1, .88, .36}, Steel.Times(.85), .012);
	/* Two pairs of legs. */
	for (double k : {-1.0, 1.0}) {
		const V3 top{.3, k * .26, 5.45};
		for (double x : {-1.0, 1.65}) s.Beam({x, k * .80, .38}, top + V3{x < 0 ? -.10 : .10, 0, 0}, {0, 1, 0}, .15, .20, Steel, .012);
		for (double t : {.32, .62}) s.Beam(Mix(V3{-1.0, k * .80, .38}, top, t), Mix(V3{1.65, k * .80, .38}, top, t), {0, 1, 0}, .07, .10, Steel.Times(.93), .008);
	}
	for (double t : {.32, .62}) for (double x : {-1.0, 1.65}) { const V3 a = Mix(V3{x, .80, .38}, V3{.3, .26, 5.45}, t); s.Bar(a, {a.x, -a.y, a.z}, .04, .04, 6, Steel, false); }
	s.Box({.02, -.42, 5.38}, {.58, .42, 5.52}, Steel.Times(.9), .02);
	s.Bar({.3, -.46, 5.7}, {.3, .46, 5.7}, .10, .10, 12, Black);
	for (double k : {-1.0, 1.0}) s.Box({.12, k * .34 - .07, 5.50}, {.48, k * .34 + .07, 5.86}, Black, .03);
	for (int i = 0; i < 15; i++) s.Bar({.62 + (1.05 - i * .068), -.12, .7 + i * .32}, {.62 + (1.05 - i * .068), .38, .7 + i * .32}, .016, .016, 5, Black); // Ladder.
	/* Gear box between the wheels, and an engine under a small roof. */
	s.Box({-3.3, -.30, .38}, {-2.3, .30, 2.62}, Steel.Times(.8), .06);
	s.Bar({-2.8, -.98, 2.3}, {-2.8, .98, 2.3}, .13, .13, 12, Black);
	s.Box({-4.15, -.42, .38}, {-3.55, .42, 1.15}, Black, .05);
	s.Bar({-3.85, .1, 1.1}, {-3.85, .1, 1.9}, .06, .06, 8, Iron);
	for (double k : {-1.0, 1.0}) s.Bar({-4.28, k * .5, .2}, {-4.28, k * .5, 2.0}, .035, .035, 6, Pine);
	/* The well: pipes, valves, and the rod that goes up and down in it. */
	s.Lathe({3.5, 0, -1.2}, {{.62, 0}, {.62, 1.32}, {.30, 1.34}, {.30, 1.5}, {.20, 1.52}, {.20, 1.9}, {.30, 1.92}, {.30, 2.0}, {.16, 2.02}, {.16, 2.35}, {.22, 2.37}, {.22, 2.44}, {0, 2.48}}, 18, Black);
	s.Bar({3.5, 0, 1.2}, {3.5, 0, 4.4}, .035, .035, 8, Zinc);
	s.Box({3.42, -.20, 4.36}, {3.58, .20, 4.46}, Black, .01);
	for (double k : {-1.0, 1.0}) s.Bar({3.5, k * .16, 4.42}, {3.5, k * .16, 5.75}, .018, .018, 6, Rope, false);
	const V3 pipe[] = {{3.5, 0, .75}, {3.5, .55, .75}, {3.5, .85, .66}, {3.5, .92, .4}, {3.5, .92, -.4}};
	s.Tube(pipe, .09, .09, 10, Black);
	Wheel(s, {3.5, .42, 1.06}, {0, 0, 1}, .18, Made(Surface::Metal, 0xC23B2E, .5));
	/* Low rail around the wheels. */
	for (double k : {-1.0, 1.0}) { for (double x : {-4.2, -2.8, -1.4}) s.Bar({x, k * 1.18, .1}, {x, k * 1.18, 1.1}, .025, .025, 6, Yellow); for (double z : {.6, 1.08}) s.Bar({-4.2, k * 1.18, z}, {-1.4, k * 1.18, z}, .022, .022, 6, Yellow); }
	for (int i = 0; i < 5; i++) { const double x = r.In(2.4, 3.1), y = r.Around(1.0), size = r.In(.05, .12); s.Blob({x, y, .02}, {size, size, size * .7}, 8, Rubble); }
}

void PumpjackBeam(Shape &s)
{
	/* Turns around y at the origin. The head hangs over the well at x = 3.2. */
	for (double z : {-.24, .24}) s.Box({-3.25, -.16, z - .035}, {2.75, .16, z + .035}, Steel, .01);
	s.Box({-3.22, -.05, -.22}, {2.72, .05, .22}, Steel.Times(.95), .01);
	for (double x : {-2.0, -.9, .9, 2.0}) for (double k : {-1.0, 1.0}) s.Box({x - .03, k * .10 - .05, -.21}, {x + .03, k * .10 + .05, .21}, Steel, .006);
	s.Box({-.25, -.20, -.30}, {.25, .20, -.20}, Black, .02);
	/* Head: a curve around the origin. */
	constexpr double R = 3.2;
	std::vector<V3> outer;
	for (int i = 0; i <= 12; i++) { const double t = -.62 + i * 1.0 / 12; outer.push_back({R * std::cos(t), 0, R * std::sin(t)}); }
	for (size_t i = 0; i + 1 < outer.size(); i++) {
		const V3 a = outer[i], b = outer[i + 1], in{2.35, 0, std::clamp((a.z + b.z) / 2, -.75, .6)};
		s.Beam(Mix(in, a, .5) + V3{0, 0, 0}, Mix(a, b, .5), {0, 1, 0}, .20, Len(b - a) * .99, Steel.Times(i % 2 == 0 ? 1 : .985), .004);
		s.Beam(a, b, {0, 1, 0}, .46, .07, Black, .006);
	}
	s.Box({2.30, -.13, -1.05}, {2.62, .13, .78}, Steel, .02);
	s.Beam({2.4, 0, -.95}, {1.3, 0, -.24}, {0, 1, 0}, .14, .10, Steel, .01);
	/* Rods down to the wheels, on both sides of the gear box. */
	s.Bar({-3.1, -.62, -.12}, {-3.1, .62, -.12}, .09, .09, 10, Black);
	for (double k : {-1.0, 1.0}) s.Beam({-3.1, k * .55, -.12}, {-3.1, k * .55, -3.35}, {1, 0, 0}, .09, .14, Steel.Times(.9), .01);
	s.Box({-3.3, -.18, .2}, {-2.6, .18, .52}, Black, .03);
}

void PumpjackCrank(Shape &s)
{
	/* Turns around x: two plates with heavy weights. */
	for (double k : {-1.0, 1.0}) {
		std::vector<V3> o;
		for (int i = 0; i <= 14; i++) { const double t = -.95 + i * 1.9 / 14; o.push_back({0, 1.62 * std::sin(t), -1.62 * std::cos(t)}); }
		o.push_back({0, .30, .42});
		o.push_back({0, -.30, .42});
		s.Plate(o, k * .80 - .10, k * .80 + .10, Steel);
		s.Bar({k * .67, 0, 0}, {k * 1.0, 0, 0}, .28, .28, 18, Black);
		for (double y : {-.55, .55}) s.Bar({k * .80 - .15, y, -1.08}, {k * .80 + .15, y, -1.08}, .22, .22, 14, Black);
	}
}

/* ---- Cranes. ---- */

void CraneFoot(Shape &s)
{
	/* 1.2 m high. */
	s.Box({-2.2, -2.2, -1.5}, {2.2, 2.2, .22}, Limestone.Times(.92), .06);
	for (double x : {-1.0, 1.0}) for (double y : {-1.0, 1.0}) {
		s.Beam({x * 1.75, y * 1.75, .20}, {x * .68, y * .68, 1.2}, {x, -y, 0}, .20, .20, Steel, .02);
		s.Box({x * 1.75 - .26, y * 1.75 - .26, .20}, {x * 1.75 + .26, y * 1.75 + .26, .30}, Black, .02);
		s.Box({x * .68 - .11, y * .68 - .11, .21}, {x * .68 + .11, y * .68 + .11, 1.2}, Steel, .015);
	}
	for (int side = 0; side < 4; side++) { const Placed placed(s, s.at.Turned(side * Pi / 2)); s.Box({.62, -.6, 1.02}, {.74, .6, 1.18}, Steel, .01); }
}

void CraneMast(Shape &s)
{
	/* 3 m of a square tower with a ladder inside. */
	for (double x : {-.68, .68}) for (double y : {-.68, .68}) s.Box({x - .09, y - .09, 0}, {x + .09, y + .09, 3}, Steel, .012);
	for (int side = 0; side < 4; side++) {
		const Placed placed(s, s.at.Turned(side * Pi / 2));
		s.Box({.63, -.60, 2.90}, {.73, .60, 2.995}, Steel, .008);
		for (int i = 0; i < 2; i++) { const double z = .02 + i * 1.44; for (double k : {-1.0, 1.0}) s.Beam({.68 + k * .025, -.62 * k, z}, {.68 + k * .025, .62 * k, z + 1.44}, {1, 0, 0}, .045, .08, Steel.Times(.96), .006); }
	}
	for (double y : {-.2, .2}) s.Bar({-.42, y, 0}, {-.42, y, 3}, .022, .022, 6, Black, false);
	for (int i = 0; i < 10; i++) s.Bar({-.42, -.2, .15 + i * .3}, {-.42, .2, .15 + i * .3}, .015, .015, 5, Black, false);
}

void Hook(Shape &s, V3 from, double down)
{
	for (double k : {-1.0, 1.0}) s.Bar(from + V3{0, k * .10, 0}, from + V3{0, k * .10, -down}, .018, .018, 5, Black, false);
	const V3 q = from - V3{0, 0, down};
	s.Box(q + V3{-.12, -.17, -.42}, q + V3{.12, .17, .04}, Yellow, .03);
	const V3 hook[] = {q + V3{0, 0, -.42}, q + V3{0, 0, -.62}, q + V3{.14, 0, -.78}, q + V3{.05, 0, -.96}, q + V3{-.13, 0, -.92}, q + V3{-.19, 0, -.76}};
	s.Tube(hook, .045, .025, 8, Black);
}

void CraneTop(Shape &s)
{
	/* Turns around z. The house of the driver, a slanted arm to (9.6, 0, 5.6), and a weight behind. */
	s.Lathe({0, 0, 0}, {{1.05, 0}, {1.12, .04}, {1.12, .22}, {1.0, .26}, {0, .26}}, 28, Black);
	s.Box({-2.7, -1.15, .26}, {1.5, 1.15, .46}, Steel.Times(.85), .03);
	s.Box({-2.0, -1.05, .46}, {.55, 1.05, 2.30}, Steel, .05);
	/* Curved roof. */
	constexpr int N = 10;
	for (int i = 0; i < N; i++) { auto at = [&](int k) { const double t = -1 + 2.0 * k / N; return V3{0, 1.22 * t, 2.30 + .42 * (1 - t * t)}; }; const V3 a = at(i), b = at(i + 1); s.Beam({-2.15, (a.y + b.y) / 2, (a.z + b.z) / 2}, {.70, (a.y + b.y) / 2, (a.z + b.z) / 2}, b - a, Len(b - a) * 1.02, .06, Slate, .004); }
	for (double x : {-1.98, .53}) { std::vector<V3> o; for (int i = 0; i <= N; i++) { const double t = -1 + 2.0 * i / N; o.push_back({0, 1.04 * t, 2.28 + .38 * (1 - t * t)}); } s.Plate(o, x - .02, x + .02, Steel); }
	/* Windows. */
	for (double k : {-1.0, 1.0}) for (double x : {-1.5, -.45}) { s.Box({x, k * 1.05 - .03, 1.15}, {x + .80, k * 1.05 + .03, 2.0}, White, .012); s.Box({x + .07, k * 1.055 - .035, 1.22}, {x + .73, k * 1.055 + .035, 1.93}, Glass, .004); }
	for (double y : {-.62, .62}) { s.Box({.53, y - .32, 1.05}, {.59, y + .32, 2.05}, White, .012); s.Box({.54, y - .26, 1.11}, {.60, y + .26, 1.99}, Glass, .004); }
	s.Box({-3.3, -1.0, .30}, {-2.05, 1.0, 1.75}, Black, .08); // The weight.
	/* Arm of four bars that come together. */
	const V3 tip{9.6, 0, 5.6};
	for (double y : {-.55, .55}) for (double z : {.62, 1.42}) s.Beam({1.0 + (z < 1 ? .35 : -.15), y * .75, z}, tip + V3{0, y * .28, (z - 1) * .35}, {0, 1, 0}, .09, .09, Steel, .01);
	const V3 low{1.35, 0, .62}, high{.85, 0, 1.42};
	constexpr int BAYS = 9;
	for (int i = 0; i < BAYS; i++) {
		const double t = (i + .15) / BAYS, u = (i + 1.0) / BAYS;
		auto at = [&](double q, double y, bool up) { return Mix(up ? V3{high.x, y * .41, high.z} : V3{low.x, y * .41, low.z}, tip + V3{0, y * .154, up ? .15 : -.13}, q); };
		for (double y : {-1.0, 1.0}) s.Bar(at(t, y, i % 2 == 0), at(u, y, i % 2 != 0), .025, .025, 5, Steel, false);
		s.Bar(at(t, i % 2 == 0 ? -1 : 1, true), at(u, i % 2 == 0 ? 1 : -1, true), .025, .025, 5, Steel, false);
		s.Bar(at(t, i % 2 == 0 ? -1 : 1, false), at(u, i % 2 == 0 ? 1 : -1, false), .025, .025, 5, Steel, false);
	}
	/* Frame above the house, with the ropes that hold the arm. */
	for (double y : {-.7, .7}) { s.Beam({.2, y, 2.4}, {-1.0, y * .4, 4.6}, {0, 1, 0}, .10, .12, Steel, .01); s.Beam({-2.4, y, .5}, {-1.0, y * .4, 4.6}, {0, 1, 0}, .08, .10, Steel, .01); s.Bar({-1.0, y * .4, 4.6}, tip + V3{-.25, y * .15, .12}, .02, .02, 5, Black, false); }
	s.Bar({-1.0, -.34, 4.6}, {-1.0, .34, 4.6}, .10, .10, 10, Black);
	s.Bar(tip - V3{0, .24, 0}, tip + V3{0, .24, 0}, .32, .32, 20, Yellow);
	Hook(s, tip + V3{.30, 0, 0}, 6.2);
	/* Lamp at the front of the house. */
	s.Box({.60, -.14, 2.12}, {.74, .14, 2.30}, Black, .02);
	s.Box({.735, -.10, 2.15}, {.755, .10, 2.27}, Light, .004);
}

void Derrick(Shape &s)
{
	/* Post of wood with stays, 9 m high. The arm turns around it. */
	Random r(8560);
	s.Box({-.75, -.75, -1.3}, {.75, .75, .25}, Rubble, .05);
	s.Bar({0, 0, .2}, {0, 0, 8.7}, .21, .16, 14, Vary(Oak, r, .08));
	s.Bar({0, 0, 8.68}, {0, 0, 8.95}, .20, .20, 12, Iron);
	for (double z : {.55, 2.6, 5.2}) s.Bar({0, 0, z}, {0, 0, z + .12}, .235, .235, 14, Iron);
	for (int i = 0; i < 3; i++) {
		const double t = Pi + (i - 1) * 1.15;
		const V3 foot{3.1 * std::cos(t), 3.1 * std::sin(t), 0};
		s.Bar({.1 * std::cos(t), .1 * std::sin(t), 8.8}, foot + V3{0, 0, .35}, .022, .022, 6, Rope);
		s.Box(foot + V3{-.28, -.28, -.8}, foot + V3{.28, .28, .22}, Rubble, .04);
		s.Bar(foot + V3{0, 0, .2}, foot + V3{0, 0, .38}, .06, .05, 8, Iron);
	}
}

void DerrickTop(Shape &s)
{
	Random r(8570);
	const V3 foot{.36, 0, 1.05}, tip{4.9, 0, 7.4};
	s.Bar({0, 0, .84}, {0, 0, 1.24}, .27, .27, 14, Iron);
	s.Box({.18, -.16, .86}, {.50, .16, 1.10}, Iron, .02);
	s.Bar(foot, tip, .15, .10, 12, Vary(Pine, r, .08));
	for (double t : {.12, .5, .92}) { const V3 a = Mix(foot, tip, t), b = Mix(foot, tip, t + .015); s.Bar(a, b, .165, .165, 12, Iron); }
	for (double y : {-.09, .09}) s.Bar(tip + V3{-.05, y, .05}, {.1, y * .5, 8.55}, .016, .016, 5, Rope, false);
	s.Bar({0, 0, 8.45}, {0, 0, 8.62}, .22, .22, 12, Iron);
	s.Bar(tip - V3{0, .12, 0}, tip + V3{0, .12, 0}, .16, .16, 14, Iron);
	/* Drum with two handles. */
	for (double k : {-1.0, 1.0}) s.Box({.28, k * .42 - .04, 1.25}, {.62, k * .42 + .04, 2.0}, Oak, .015);
	s.Bar({.05, -.44, 1.42}, {.05, .44, 1.42}, .06, .06, 8, Iron);
	s.Bar({.46, -.38, 1.75}, {.46, .38, 1.75}, .15, .15, 14, Rope);
	for (double k : {-1.0, 1.0}) { s.Bar({.46, k * .42, 1.75}, {.46, k * .60, 1.75}, .025, .025, 6, Iron); s.Bar({.46, k * .58, 1.75}, {.70, k * .58, 1.95}, .02, .02, 6, Iron); s.Bar({.70, k * .56, 1.95}, {.70, k * .80, 1.95}, .03, .03, 8, Oak); }
	for (double k : {-1.0, 1.0}) s.Bar({.25, k * .42, 1.42}, {.02, k * .30, 1.10}, .03, .03, 6, Iron);
	s.Bar({.56, 0, 1.88}, tip + V3{-.1, 0, .16}, .014, .014, 5, Rope, false);
	Hook(s, tip + V3{.14, 0, 0}, 3.4);
}

/* ---- Wood. ---- */

void LogStack(Shape &s)
{
	/* 12 m along x, 6 m deep and 3 m high: logs across, between posts. */
	Random r(8580);
	for (int bay = 0; bay < 2; bay++) {
		const double x0 = -5.8 + bay * 6.0, x1 = x0 + 5.6;
		int row = 0;
		for (double z = .36; z < 2.75; z += .50, row++) {
			for (double x = x0 + .32 + (row % 2) * .29; x < x1 - .28; x += .585) {
				const double size = r.In(.262, .288), back = r.Around(.22), front = r.Around(.22), lift = r.Around(.012);
				if (z > 2.3 && r.Chance(.35)) continue;
				Log(s, {x, -2.7 + back, z + lift}, {x, 2.7 + front, z + lift}, size, size * .93, r);
			}
		}
		for (double y : {-1.7, 1.7}) s.Box({x0, y - .14, -.2}, {x1, y + .14, .10}, Vary(DarkOak, r, .1), .02);
		for (double x : {x0 - .02, x1 + .02}) for (double y : {-1.7, 1.7}) s.Bar({x, y, -.6}, {x + r.Around(.05), y, 3.0 + r.Around(.15)}, .10, .08, 10, Vary(Oak, r, .12));
	}
	/* Bark that fell off, and a ladder against the front. */
	for (int i = 0; i < 40; i++) { const double x = r.Around(5.7), y = (r.Chance(.5) ? 1 : -1) * r.In(2.95, 3.3), t = r.In(0, 3); const V3 way{std::cos(t) * .12, std::sin(t) * .12, 0}; s.Beam(V3{x, y, .02} - way, V3{x, y, .03} + way, {0, 0, 1}, .02, .06, Vary(Bark, r, .2), .003); }
}

void Planks(Shape &s)
{
	/* 4 m along x, 1.5 m deep and 1.9 m high. Thin sticks let the wind through. */
	Random r(8590);
	for (double x : {-1.5, 0.0, 1.5}) s.Box({x - .10, -.72, -.15}, {x + .10, .72, .16}, Vary(DarkOak, r, .1), .015);
	for (int row = 0; row < 14; row++) {
		const double z = .17 + row * .118;
		for (int i = 0; i < 6; i++) { const double y = -.74 + i * .25, a = r.Around(.07), b = r.Around(.07); s.Box({-2 + a, y + .008, z}, {2 + b, y + .236, z + .062}, Vary(Cut, r, .12), .005); }
		if (row < 13) for (double x : {-1.6, 0.0, 1.6}) s.Box({x - .03, -.73, z + .062}, {x + .03, .74, z + .118}, Pine.Times(.75), .004);
	}
	/* A roof of loose boards against the rain. */
	for (int i = 0; i < 5; i++) { const double y = -.95 + i * .40; s.Beam({-2.15, y + .2, 1.90 + i * .035}, {2.15, y + .2, 1.90 + i * .035 + r.Around(.02)}, {0, 1, .06}, .42, .03, Vary(Pine.Times(.7), r, .15), .005); }
}

void Rollers(Shape &s)
{
	/* 4 m along y, .7 m high, for logs. */
	Random r(8600);
	for (double k : {-1.0, 1.0}) {
		s.Box({k * .55 - .06, -1.998, .52}, {k * .55 + .06, 1.998, .70}, Steel, .012);
		for (double y : {-1.4, .6}) { s.Box({k * .55 - .08, y - .08, -.6}, {k * .55 + .08, y + .08, .53}, Vary(Oak, r, .1), .015); s.Beam({k * .55, y, .15}, {k * .55, y + .55, .52}, {1, 0, 0}, .07, .08, Oak, .01); }
	}
	for (int i = 0; i < 8; i++) { const double y = -1.75 + i * .5; s.Bar({-.60, y, .66}, {.60, y, .66}, .035, .035, 8, Black); s.Bar({-.42, y, .66}, {-.02, y, .66}, .12, .075, 14, Zinc); s.Bar({.02, y, .66}, {.42, y, .66}, .075, .12, 14, Zinc); }
}

void OneLog(Shape &s)
{
	/* 4 m along y. */
	Random r(8610);
	Log(s, {0, -2, 0}, {.03, 2, .01}, .30, .27, r);
	for (int i = 0; i < 4; i++) { const double y = r.Around(1.6), t = r.In(0, 6.2); const V3 way{std::cos(t), 0, std::sin(t)}; s.Bar(V3{0, y, 0} + way * .24, V3{0, y + .05, 0} + way * .36, .06, .045, 8, Vary(Cut, r, .1)); }
}

void SawBench(Shape &s)
{
	/* A log on two crosses, half sawn, with a long saw, an axe in a block, and fresh wood on the ground. */
	Random r(8620);
	for (double x : {-1.1, 1.1}) { for (double k : {-1.0, 1.0}) s.Beam({x + k * .05, -.55 * k, -.05}, {x + k * .05, .50 * k, 1.12}, {1, 0, 0}, .09, .10, Vary(Oak, r, .1), .012); }
	s.Bar({-1.1, 0, .42}, {1.1, 0, .42}, .04, .04, 8, Oak);
	{ const Placed placed(s, s.at.Turned(Pi / 2)); Log(s, {0, -1.9, .88}, {0, 1.8, .88}, .24, .21, r); }
	const V3 saw[] = {{0, -.95, 1.02}, {0, -.5, .96}, {0, .5, .96}, {0, .95, 1.02}, {0, .5, 1.20}, {0, -.5, 1.20}};
	{ const Placed placed(s, s.at.Moved({.35, 0, 0})); s.Plate(saw, -.006, .006, Zinc); for (double k : {-1.0, 1.0}) s.Bar({0, k * .95, .92}, {0, k * .95, 1.34}, .025, .025, 8, Pine); }
	s.Bar({2.6, .9, -.1}, {2.6, .9, .52}, .30, .27, 14, Bark);
	s.Bar({2.6, .9, .515}, {2.6, .9, .53}, .25, .25, 14, Cut);
	s.Bar({2.58, .92, .60}, {2.0, 1.25, 1.12}, .022, .028, 8, Pine);
	{ const Placed placed(s, s.at.Moved({2.6, .9, .52}).Turned(-.5)); const V3 axe[] = {{0, -.05, -.05}, {0, .05, -.05}, {0, .10, .24}, {0, -.04, .16}}; s.Plate(axe, -.012, .012, Zinc); }
	for (int i = 0; i < 16; i++) { const double x = 2.7 + r.Around(.75), y = -.7 + r.Around(.5), z = .10 + (i > 9 ? .17 : 0), t = r.In(0, 3); const V3 way{std::cos(t) * .22, std::sin(t) * .22, 0}; s.Bar(V3{x, y, z} - way, V3{x, y, z} + way, .10, .10, 7, Vary(i % 3 == 0 ? Bark : Cut, r, .15)); }
	for (int i = 0; i < 26; i++) { const double x = .35 + r.Around(.4), y = r.Around(.5), size = r.In(.02, .05); s.Blob({x, y, .01}, {size * 1.6, size, size * .6}, 6, Cut); }
}

/* ---- Stone. ---- */

void RockFace(Shape &s)
{
	/* 4 m along y. x = 0 is the foot, and it goes up in two steps to 5 m at x = -4. Behind it the land slopes down. */
	Random r(8630);
	constexpr double DEEP[] = {0, .25, .45, 1.9, 2.15}, HIGH[] = {0, 1.05, 2.0, 2.45, 3.6, 4.75};
	for (int row = 0; row < 5; row++) {
		for (double y = -2; y < 1.98;) {
			double end = y + r.In(.55, 1.5);
			if (2 - end < .5) end = 2;
			const double out = DEEP[row] + r.In(-.12, .22), z0 = row == 0 ? -1.4 : HIGH[row] - .02;
			s.Box({-4.4, y + .012, z0}, {-out, end - .012, HIGH[row + 1] - r.In(0, .06)}, Vary(Stuff.Times(row % 2 == 0 ? 1 : .93), r, .10), .07);
			/* Marks of drills. */
			if (r.Chance(.5)) for (double q = y + .15; q < end - .1; q += .16) s.Box({-out - .02, q - .012, HIGH[row + 1] - .65}, {-out + .012, q + .012, HIGH[row + 1] - .12}, Stuff.Times(.62), .002);
			y = end;
		}
	}
	/* Turf on top, and a slope of grass behind. */
	constexpr int N = 8;
	auto top = [&](double x, int k) { const double y = -2 + 4.0 * k / N, bend = std::sin(Pi * k / N); return V3{x, y, 0} + V3{0, 0, bend * .14}; };
	const double xs[] = {-2.0, -2.3, -3.4, -4.4, -6.0, -7.6}, zs[] = {4.74, 4.95, 5.05, 4.85, 2.7, -.5};
	for (int i = 0; i < 5; i++) for (int k = 0; k < N; k++) {
		const V3 a = top(xs[i], k) + V3{0, 0, zs[i]}, b = top(xs[i], k + 1) + V3{0, 0, zs[i]}, c = top(xs[i + 1], k + 1) + V3{0, 0, zs[i + 1]}, d = top(xs[i + 1], k) + V3{0, 0, zs[i + 1]};
		s.Quad(a, b, c, d, Vary(Turf, r, .06));
	}
	for (int end : {0, N}) for (int i = 0; i < 5; i++) { const V3 a = top(xs[i], end) + V3{0, 0, zs[i]}, b = top(xs[i + 1], end) + V3{0, 0, zs[i + 1]}, d{a.x, a.y, i < 3 ? 4.5 : -1.4}, e{b.x, b.y, i < 3 ? 4.5 : -1.4}; if (end == 0) s.Quad(a, b, e, d, Turf.Times(.9)); else s.Quad(d, e, b, a, Turf.Times(.9)); }
	for (int i = 0; i < 90; i++) { const double y = r.Around(1.9), x = -2.05 - r.In(0, 2.2), size = r.In(.10, .26), t = r.In(0, 6); Leaf(s, {x, y, 4.93}, {std::cos(t) * .5, std::sin(t) * .5, 1}, {std::cos(t), std::sin(t), 0}, size, .035, Vary(Turf, r, .15)); }
	/* Broken stones at the foot. */
	for (int i = 0; i < 14; i++) { const double y = r.Around(1.8), x = r.In(-.1, .7), size = r.In(.08, .26), t = r.In(0, 3); const Placed placed(s, s.at.Moved({x, y, size * .3}).Turned(t).Tipped(t * .1)); s.Box({-size, -size * .8, -size}, {size, size * .7, size * .7}, Vary(Stuff, r, .12), size * .25); }
}

void Stones(Shape &s)
{
	/* Blocks that are cut and ready, about 3 x 2 m. */
	Random r(8640);
	for (int i = 0; i < 4; i++) for (int k = 0; k < 2; k++) { const double x = -1.5 + i * .78, y = -.95 + k * 1.0, a = r.Around(.03), high = r.In(.50, .54); s.Box({x + a, y + r.Around(.03), .07}, {x + .70 + a, y + .92, .07 + high}, Vary(Stuff, r, .08), .03); }
	for (int i = 0; i < 2; i++) { const double x = -1.35 + i * .95; s.Box({x, -.75 + i * .2, .64}, {x + .85, .30 + i * .2, 1.15}, Vary(Stuff, r, .08), .03); }
	for (double y : {-.6, .5}) s.Box({-1.7, y - .06, -.1}, {1.75, y + .06, .08}, DarkOak, .01);
	/* Ring of iron in the top one, and tools. */
	s.Bar({-.9, -.2, 1.14}, {-.9, -.2, 1.20}, .03, .03, 6, Iron);
	std::vector<V3> ring;
	for (int i = 0; i <= 12; i++) ring.push_back({-.9 + .10 * std::cos(Pi * i / 6), -.2, 1.28 + .10 * std::sin(Pi * i / 6)});
	s.Tube(ring, .018, .018, 6, Iron);
	s.Bar({1.72, .2, .03}, {1.52, .1, 1.0}, .02, .024, 8, Pine);
	s.Box({1.64, .02, .02}, {1.80, .38, .14}, Iron, .02);
}

/** Ground without grass, about 10 m wide, with a ragged edge, wheel tracks and small stones. It lies up to 5 cm high. */
void Worn(Shape &s)
{
	Random r(8650);
	constexpr int N = 64, ROWS = 9;
	auto reach = [](double t) { return 4.55 + .30 * std::sin(t * 3 + .7) + .22 * std::sin(t * 7 + 2) + .13 * std::sin(t * 17); };
	auto high = [&](double x, double y, double q) { return .045 * (1 - q * q) + .008 * std::sin(x * 2.3 + y) * std::sin(y * 1.9) - (std::abs(std::abs(x + .3 * std::sin(y * .5)) - .75) < .16 ? .014 : 0) - (q > .999 ? .06 : 0); };
	std::vector<std::vector<V3>> p(ROWS + 1);
	for (int row = 0; row <= ROWS; row++) for (int i = 0; i < N; i++) { const double t = 2 * Pi * i / N, q = static_cast<double>(row) / ROWS, x = q * reach(t) * std::cos(t), y = q * reach(t) * std::sin(t); p[row].push_back({x, y, high(x, y, q)}); }
	for (int row = 0; row < ROWS; row++) for (int i = 0; i < N; i++) {
		const int k = (i + 1) % N;
		const Paint paint = Vary(Made(Surface::Plain, 0xFFFFFF, .95, true).Times(row == ROWS - 1 ? .86 : .92), r, .035);
		const V3 up{0, 0, 1};
		s.Tri(p[row][i], p[row + 1][i], p[row + 1][k], up, up, up, paint);
		if (row > 0) s.Tri(p[row][i], p[row + 1][k], p[row][k], up, up, up, paint);
	}
	for (int i = 0; i < 110; i++) { const double t = r.In(0, 2 * Pi), q = std::sqrt(r.Unit()) * .98, size = r.In(.02, .065), x = q * reach(t) * std::cos(t), y = q * reach(t) * std::sin(t); s.Blob({x, y, .03}, {size, size * .8, size * .6}, 6, Vary(Stuff.Times(.8), r, .15)); }
	for (int i = 0; i < 150; i++) { const double t = r.In(0, 2 * Pi), q = reach(t) * r.In(.93, 1.03), a = r.In(0, 6), size = r.In(.10, .24); Leaf(s, {q * std::cos(t), q * std::sin(t), -.01}, {std::cos(a) * .5, std::sin(a) * .5, 1}, {std::cos(a), std::sin(a), 0}, size, .03, Vary(Turf, r, .15)); }
}

void TimberCart(Shape &s)
{
	/* Two axles with a long pole, and three logs on them. Along x. */
	Random r(8660);
	for (double x : {-1.7, 1.5}) {
		s.Bar({x, -.82, .52}, {x, .82, .52}, .06, .06, 8, DarkOak);
		s.Box({x - .10, -.72, .56}, {x + .10, .72, .74}, Vary(Oak, r, .1), .015);
		for (double k : {-1.0, 1.0}) {
			s.Beam({x, k * .66, .70}, {x, k * .74, 1.42}, {1, 0, 0}, .08, .07, Oak, .01);
			std::vector<V3> rim;
			for (int i = 0; i <= 20; i++) rim.push_back({x + .47 * std::cos(Pi * i / 10), k * .86, .52 + .47 * std::sin(Pi * i / 10)});
			s.Tube(rim, .05, .05, 6, Made(Surface::Wood, 0xA8483A, .7));
			for (int i = 0; i < 10; i++) s.Bar({x, k * .86, .52}, rim[i * 2], .028, .022, 6, Made(Surface::Wood, 0xA8483A, .7), false);
			s.Bar({x, k * .78, .52}, {x, k * .97, .52}, .10, .08, 10, DarkOak);
		}
	}
	s.Bar({-1.8, 0, .50}, {1.7, 0, .50}, .06, .06, 8, Oak);
	for (double k : {-1.0, 1.0}) s.Bar({1.6, k * .35, .50}, {3.7, k * .42, .38}, .045, .035, 8, Pine);
	{
		const Placed placed(s, s.at.Turned(Pi / 2));
		Log(s, {-.31, -2.7, 1.0}, {-.31, 2.4, 1.0}, .27, .25, r);
		Log(s, {.31, -2.5, 1.0}, {.31, 2.55, 1.0}, .28, .25, r);
		Log(s, {0, -2.6, 1.47}, {0, 2.5, 1.47}, .26, .23, r);
	}
	for (double x : {-1.2, 1.0}) { const V3 chain[] = {{x, -.70, .85}, {x, -.60, 1.30}, {x, -.18, 1.74}, {x, .18, 1.74}, {x, .60, 1.30}, {x, .70, .85}}; s.Tube(chain, .02, .02, 6, Iron); }
}

} // namespace

void MakeWorksMore(Shape &s, int i)
{
	switch (i) {
		case piece::TANK: Tank(s, true); break;
		case piece::TANK_SMALL: Tank(s, false); break;
		case piece::PUMPJACK: Pumpjack(s); break;
		case piece::PUMPJACK_BEAM: PumpjackBeam(s); break;
		case piece::PUMPJACK_CRANK: PumpjackCrank(s); break;
		case piece::CRANE_FOOT: CraneFoot(s); break;
		case piece::CRANE_MAST: CraneMast(s); break;
		case piece::CRANE_TOP: CraneTop(s); break;
		case piece::DERRICK: Derrick(s); break;
		case piece::DERRICK_TOP: DerrickTop(s); break;
		case piece::LOG_STACK: LogStack(s); break;
		case piece::PLANKS: Planks(s); break;
		case piece::ROLLERS: Rollers(s); break;
		case piece::LOG: OneLog(s); break;
		case piece::SAW_BENCH: SawBench(s); break;
		case piece::ROCK_FACE: RockFace(s); break;
		case piece::STONES: Stones(s); break;
		case piece::WORN: Worn(s); break;
		default: TimberCart(s); break;
	}
}

} // namespace rv::art
