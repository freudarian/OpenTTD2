// Riverfold: pieces of bridges that open. x lies along the bridge into the gap, y to the left, and z = 0 is the top of the road.
#include "hull.h"
#include "rail_kit.h"
#include "rvart/leaf.h"

namespace rv::art {

namespace {

using namespace colour;
const Paint Steel = Made(Surface::Metal, 0xFFFFFF, .5, true), Bare = Made(Surface::Metal, 0x9A9B99, .4), Dark = Made(Surface::Metal, 0x3A3F45, .5), Asphalt = Made(Surface::Stone, 0x8D867C, .95, true), Boards = Made(Surface::Wood, 0xB08B62, .85), Chalk = Made(Surface::Plain, 0xF1EEE4, .8), Yellow = Made(Surface::Plain, 0xE9B53A, .6), Red = Made(Surface::Plain, 0xC8402F, .5), Heavy = Made(Surface::Stone, 0xA79E90, .9), Tar = Made(Surface::Wood, 0x54473B, .9);

/** Follows places in x and z with a flat bar: `wide` across, and up by `high`. */
void Flat(Shape &s, const std::vector<V3> &p, double y, double wide, double high, const Paint &paint)
{
	const double a = y - wide / 2, b = y + wide / 2;
	auto at = [&](size_t i, double yy, double z) { return V3{p[i].x, yy, p[i].z + z}; };
	const size_t n = p.size() - 1;
	for (size_t i = 0; i < n; i++) {
		s.Quad(at(i, a, high), at(i + 1, a, high), at(i + 1, b, high), at(i, b, high), paint);
		s.Quad(at(i, b, 0), at(i + 1, b, 0), at(i + 1, a, 0), at(i, a, 0), paint);
		s.Quad(at(i, a, 0), at(i + 1, a, 0), at(i + 1, a, high), at(i, a, high), paint);
		s.Quad(at(i + 1, b, 0), at(i, b, 0), at(i, b, high), at(i + 1, b, high), paint);
	}
	s.Quad(at(0, b, 0), at(0, a, 0), at(0, a, high), at(0, b, high), paint);
	s.Quad(at(n, a, 0), at(n, b, 0), at(n, b, high), at(n, a, high), paint);
}

void LeafGirder(Shape &s)
{
	/* 22 m, deep at the hinge and light at the tip. It is made longer or shorter. */
	constexpr int N = 22;
	auto deep = [](double x) { return .92 + 1.38 * std::pow(1 - x / N, 1.6); };
	std::vector<V3> top, low;
	for (int i = 0; i <= N; i++) { top.push_back({static_cast<double>(i), 0, -.21}); low.push_back({static_cast<double>(i), 0, -deep(i)}); }
	Flat(s, top, 0, .44, .06, Steel);
	Flat(s, low, 0, .44, .06, Steel);
	for (int i = 0; i < N; i++) for (double k : {-1.0, 1.0}) {
		const V3 a{static_cast<double>(i), k * .025, -deep(i) + .05}, b{i + 1.0, k * .025, -deep(i + 1) + .05}, c{i + 1.0, k * .025, -.20}, d{static_cast<double>(i), k * .025, -.20};
		if (k < 0) s.Quad(a, b, c, d, Steel.Times(.96)); else s.Quad(d, c, b, a, Steel.Times(.96));
	}
	for (int i = 0; i <= N; i++) {
		const double x = i == 0 ? .05 : i == N ? N - .05 : i, z = -deep(x) + .055;
		for (double k : {-1.0, 1.0}) {
			s.Box({x - .035, std::min(k * .02, k * .17), z}, {x + .035, std::max(k * .02, k * .17), -.205}, Steel, .008);
			for (double q : {-.09, .09}) if (x + q > .02 && x + q < N - .02) { const int count = static_cast<int>((-.32 - z) / .22); for (int j = 0; j < count; j++) s.Bar({x + q, k * .02, z + .12 + j * .22}, {x + q, k * .045, z + .12 + j * .22}, .022, .014, 6, Steel, true); }
		}
	}
	/* Long ribs that keep the plate flat where it is deep. */
	for (double k : {-1.0, 1.0}) s.Box({.09, k > 0 ? .02 : -.10, -1.12}, {8.96, k > 0 ? .10 : -.02, -1.06}, Steel, .006);
}

void LeafCross(Shape &s)
{
	/* 4 m of the floor from below, 4.4 m across. */
	s.Box({-2, -2.2, -.15}, {2, 2.2, -.05}, Steel.Times(.9), .001);
	for (double x : {-1.0, 1.0}) {
		s.Box({x - .02, -2.05, -.74}, {x + .02, 2.05, -.15}, Steel, .004);
		s.Box({x - .13, -2.05, -.78}, {x + .13, 2.05, -.73}, Steel, .008);
		for (double y : {-1.65, -.55, .55, 1.65}) for (double k : {-1.0, 1.0}) s.Box({k > 0 ? x + .015 : x - .11, y + .05, -.73}, {k > 0 ? x + .11 : x - .015, y + .08, -.15}, Steel, .004);
	}
	for (double y : {-1.65, -.55, .55, 1.65}) { s.Box({-1.999, y - .015, -.42}, {1.999, y + .015, -.145}, Steel, .002); s.Box({-1.998, y - .07, -.45}, {1.998, y + .07, -.415}, Steel, .005); }
	/* Bars from corner to corner. */
	for (double k : {-1.0, 1.0}) s.Beam({-.86, k * -1.95, -.68 + k * .025}, {.86, k * 1.95, -.68 + k * .025}, {0, 0, 1}, .04, .12, Steel, .005);
}

void LeafTail(Shape &s)
{
	/* The arm behind the hinge that holds the weight. */
	const V3 inner[] = {{0, 0, -.62}, {0, 0, -2.15}, {-2.0, 0, -1.72}, {-2.0, 0, -.62}}, outer[] = {{-1.98, 0, -.62}, {-1.98, 0, -1.72}, {-4.3, 0, -1.72}, {-4.3, 0, -.62}};
	const Placed placed(s, s.at.Turned(-Pi / 2)); // Now -y is x of the bridge.
	for (const auto &o : {std::span<const V3>(inner), std::span<const V3>(outer)}) { std::vector<V3> p; for (const V3 &q : o) p.push_back({0, q.x, q.z}); s.Plate(p, -.14, .14, Steel.Times(.92)); }
	for (double k : {-1.0, 1.0}) { s.Bar({k * .13, -.75, -1.15}, {k * .20, -.75, -1.15}, .34, .34, 24, Dark); s.Bar({k * .19, -.75, -1.15}, {k * .25, -.75, -1.15}, .16, .14, 18, Brass); for (int i = 0; i < 8; i++) { const double t = Pi * i / 4; s.Bar({k * .19, -.75 + .26 * std::cos(t), -1.15 + .26 * std::sin(t)}, {k * .225, -.75 + .26 * std::cos(t), -1.15 + .26 * std::sin(t)}, .03, .025, 6, Bare); } }
}

void LeafWeight(Shape &s)
{
	/* 1 m across, and made as wide as the bridge. */
	s.Box({-4.28, -.5, -1.70}, {-2.12, .5, -.64}, Heavy, .02);
	for (double x : {-3.9, -3.2, -2.5}) s.Box({x - .06, -.499, -1.73}, {x + .06, .499, -.61}, Steel.Times(.9), .006);
}

void LeafTip(Shape &s)
{
	/* The end that meets the other one, 4.4 m across. x = 0 is its face. */
	s.Box({-.24, -2.2, -.90}, {-.03, 2.2, -.14}, Steel, .015);
	s.Box({-.05, -2.18, -.30}, {0, 2.18, -.18}, Dark, .006); // Rubber.
	for (int i = 0; i < 10; i++) { const double y = -1.98 + i * .44; s.Box({-.04, y - .19, -.80}, {-.015, y + .19, -.64}, i % 2 ? Red : Chalk, .004); }
	for (double y : {-1.3, 1.3}) { s.Box({-.05, y - .10, -.56}, {-.005, y + .10, -.38}, Bare, .01); s.Bar({-.02, y, -.47}, {-.001, y, -.47}, .05, .05, 14, Dark); }
}

void LeafRoad(Shape &s)
{
	/* 4 m of road, 2 m across: a thin layer, with seams where the plates below it end. */
	s.Box({-2, -1, -.08}, {2, 1, 0}, Asphalt, .001);
	for (double x : {-1.0, 1.0}) s.Box({x - .02, -.995, -.02}, {x + .02, .995, .003}, Dark, .001);
}

void LeafWalk(Shape &s)
{
	/* 4 m of boards, 1 m across. z = 0 is their top. */
	Random r(9100);
	s.Box({-2, -.49, -.22}, {2, .49, -.05}, Steel.Times(.6), .002);
	for (int i = 0; i < 16; i++) s.Box({-2 + i * .25 + .008, -.498, -.055}, {-1.75 + i * .25 - .008, .498, 0}, Vary(Boards, r, .13), .008);
}

void LeafTram(Shape &s)
{
	for (double k : {-1.0, 1.0}) { s.Box({-2, k * .77 - .035, -.05}, {2, k * .77 + .035, .012}, Bare, .002); s.Box({-2, k * .7125 - .0225, -.05}, {2, k * .7125 + .0225, .006}, Dark, .001); s.Box({-2, k * .86 - .05, -.05}, {2, k * .86 + .05, .005}, Dark.Times(1.5), .001); }
}

void LeafRails(Shape &s)
{
	/* 4 m of track on timbers, without stones: they would fall off. */
	Random r(9110);
	const Paint rail = Made(Surface::Metal, 0x9A9590, .35), plate = Made(Surface::Metal, 0x7C8285, .5);
	for (int i = 0; i < 6; i++) { const double x = -2 + (i + .5) * 4 / 6; s.Box({x - .13, -1.32, -.16}, {x + .13, 1.32, -.015}, Vary(Tar, r, .12), .015); }
	for (double k : {-1.0, 1.0}) {
		s.Box({-2, k * .75 - .07, -.012}, {2, k * .75 + .07, .012}, rail.Times(.8), .003); s.Box({-2, k * .75 - .012, .01}, {2, k * .75 + .012, .11}, rail.Times(.8), .001); s.Box({-2, k * .75 - .036, .10}, {2, k * .75 + .036, .15}, rail, .010);
		s.Box({-2, k * .50 - .03, -.012}, {2, k * .50 + .03, .12}, rail.Times(.75), .006); // Holds the wheels, should they ever come off.
		/* A path of steel beside it. */
		s.Box({-1.99, k * 1.86 - .48, -.14}, {1.99, k * 1.86 + .48, -.09}, plate, .004);
		for (int i = 0; i < 14; i++) for (int j = 0; j < 3; j++) { const double x = -1.85 + i * .285, y = k * 1.86 - .3 + j * .3, d = (i + j) % 2 ? .05 : -.05; s.Beam({x - .06, y - d, -.088}, {x + .06, y + d, -.088}, {0, 0, 1}, .012, .025, plate.Times(1.25), .002); }
		for (int i = 0; i < 6; i++) { const double x = -2 + (i + .5) * 4 / 6; for (double e : {-.10, .10}) s.Lathe({x, k * .75 + e, -.02}, {{.022, 0}, {.022, .045}, {0, .05}}, 6, Dark); }
	}
}

void LeafGlide(Shape &s)
{
	/* 4 m of guideway in steel. z = 0 is its top. */
	const Paint deck = Made(Surface::Metal, 0xCFD6D6, .45);
	s.Box({-2, -1.32, -.22}, {2, 1.32, 0}, deck, .012);
	for (double k : {-1.0, 1.0}) {
		s.Box({-2, k * 1.18 - .02, -.02}, {2, k * 1.18 + .02, .006}, Made(Surface::Lamp, 0x9FE3E6, .35), .001);
		for (int i = 0; i < 6; i++) { const double x = -2 + (i + .5) * 4 / 6; s.Box({x - .29, k * .79 - .25, -.02}, {x + .29, k * .79 + .25, .004}, Dark.Times(1.25), .003); for (double e : {-1.0, 1.0}) { s.Box({x - .22, k * .79 + e * .185 - .014, 0}, {x + .22, k * .79 + e * .185 + .014, .0065}, Made(Surface::Metal, 0xD08350, .3), .001); s.Box({x + e * .206 - .014, k * .79 - .17, 0}, {x + e * .206 + .014, k * .79 + .17, .0065}, Made(Surface::Metal, 0xD08350, .3), .001); } }
	}
}

void LeafJoint(Shape &s)
{
	/* Fingers of steel at the end of the road, 4.4 m across. x = 0 is the gap. */
	s.Box({-.40, -2.2, -.05}, {-.22, 2.2, .010}, Bare, .003);
	for (int i = 0; i < 22; i++) { const double y = -2.1 + i * .2; s.Box({-.23, y - .055, -.05}, {-.005, y + .055, .009}, Bare.Times(.9), .003); }
}

void LeafSill(Shape &s)
{
	/* The end of a pavement, 1 m across. x = 0 is the gap. */
	s.Box({-.45, -.5, -.19}, {-.004, .5, .008}, Bare, .006);
	for (int i = 0; i < 3; i++) s.Box({-.38 + i * .13, -.49, .006}, {-.34 + i * .13, .49, .015}, Bare.Times(.8), .002);
}

void LeafWall(Shape &s)
{
	/* The side of a pier: 8.4 m along the bridge, 1.1 m thick and 3 m high. */
	Random r(9120);
	constexpr double L = 4.2, T = .55;
	s.Box({-L, -T, 0}, {L, T, PIER_TALL}, Mortar, .001);
	constexpr int ROWS = 7;
	for (int row = 0; row < ROWS; row++) {
		const double z0 = row * PIER_TALL / ROWS, z1 = z0 + PIER_TALL / ROWS - .016;
		for (double k : {-1.0, 1.0}) {
			double x = -L;
			while (x < L - .02) { double end = x + r.In(.5, 1.05); if (L - end < .35) end = L; const double out = T + .03 + r.In(0, .03); if (k > 0) s.Box({x + .008, T - .05, z0}, {end - .008, out, z1}, Vary(x < -L + .01 || end == L ? Limestone.Times(.95) : Rubble, r, .13), .03); x = end; }
			for (int i = 0; i < 2; i++) { const double out = L + .03 + r.In(0, .03); s.Box({std::min(k * (L - .05), k * out), -T + i * T + .008, z0}, {std::max(k * (L - .05), k * out), i * T - .008, z1}, Vary(Limestone.Times(.95), r, .08), .03); }
		}
	}
}

void LeafCoping(Shape &s)
{
	/* What people walk on, on that wall. z = 0 is its top. */
	Random r(9130);
	s.Box({-4.2, -.55, -.50}, {4.2, .55, -.02}, Limestone.Times(.9), .001);
	for (int i = 0; i < 7; i++) { const double x0 = -4.24 + i * 8.48 / 7; s.Box({x0 + .006, -.545, -.24}, {x0 + 8.48 / 7 - .006, .66, 0}, Vary(Limestone, r, .06), .03); }
	for (int i = 0; i < 10; i++) { const double x = -3.8 + i * .844; s.Box({x - .14, .50, -.50}, {x + .14, .63, -.23}, Vary(Limestone.Times(.95), r, .07), .025); }
}

void LeafFender(Shape &s)
{
	/* Piles before a pier, 2.4 m across. y points away from the ship, and z = 0 is the water. */
	Random r(9140);
	for (int i = 0; i < 3; i++) { const double x = -.8 + i * .8; s.Bar({x, -.20, -2.5}, {x, -.20, 1.42}, .17, .155, 12, Vary(Tar, r, .12)); s.Lathe({x, -.20, 1.41}, {{.165, 0}, {.165, .06}, {.08, .11}, {0, .12}}, 12, Bare); s.Bar({x, -.20, -.12}, {x, -.20, .22}, .178, .176, 12, Made(Surface::Leaf, 0x5E7146, .8)); }
	for (double z : {.35, 1.0}) s.Box({-1.2, -.46, z - .13}, {1.2, -.31, z + .13}, Vary(Oak, r, .12), .02);
	for (int i = 0; i < 3; i++) for (double z : {.35, 1.0}) s.Bar({-.8 + i * .8, -.48, z}, {-.8 + i * .8, -.45, z}, .04, .05, 8, Dark);
}

void LeafLight(Shape &s)
{
	/* Lamps for ships, that look along x. Their lenses go at z = 1.02 and 1.38, x = .165. */
	s.Lathe({0, 0, -.03}, {{.16, 0}, {.16, .05}, {.07, .10}, {.055, .16}, {.05, 1.80}, {.08, 1.82}, {.08, 1.86}, {.03, 1.92}, {.03, 2.0}, {.06, 2.05}, {0, 2.11}}, 14, Dark);
	s.Box({.03, -.30, .74}, {.055, .30, 1.66}, Chalk, .02);
	s.Box({.05, -.25, .79}, {.075, .25, 1.61}, Dark, .015);
	for (double z : {1.02, 1.38}) {
		s.Bar({.06, 0, z}, {.165, 0, z}, .165, .165, 22, Dark);
		for (int i = 0; i < 12; i++) { const double t = Pi * (i - .5) / 11, u = Pi * (i + .5) / 11, q = .165; const V3 a{.16, q * std::cos(t), z + q * std::sin(t)}, b{.16, q * std::cos(u), z + q * std::sin(u)}, l{.16, 0, -.015}; s.Quad(a, a + l, b + l, b, Dark); s.Quad(b, b + l, a + l, a, Dark.Times(.7)); }
	}
}

void LeafWarn(Shape &s)
{
	/* For who waits, along x: a sign with a bridge that opens, and two lamps at z = 2.25, x = .09 and y = -.17 and .17. */
	s.Box({-.14, -.14, -.02}, {.14, .14, .05}, Rubble, .02);
	for (int i = 0; i < 6; i++) s.Bar({0, 0, .04 + i * .47}, {0, 0, .04 + (i + 1) * .47}, .04, .04, 12, i % 2 ? Red : Chalk, i == 5);
	s.Box({.03, -.36, 2.06}, {.055, .36, 2.44}, Chalk, .02); s.Box({.05, -.33, 2.09}, {.075, .33, 2.41}, Dark, .015);
	for (double y : {-.17, .17}) s.Bar({.06, y, 2.25}, {.09, y, 2.25}, .135, .135, 20, Dark);
	const V3 rim[] = {{0, -.40, -.30}, {0, .40, -.30}, {0, 0, .40}}, face[] = {{0, -.30, -.245}, {0, .30, -.245}, {0, 0, .285}};
	const Placed placed(s, s.at.Moved({.045, 0, 1.66}));
	s.Plate(rim, 0, .02, Red); s.Plate(face, .01, .026, Yellow);
	for (double k : {-1.0, 1.0}) { s.Beam({.03, k * .17, -.16}, {.03, k * .035, .04}, {1, 0, 0}, .012, .035, Dark, .001); s.Box({.02, k * .19 - .025, -.22}, {.036, k * .19 + .025, -.12}, Dark, .001); }
}

void Windows(Shape &s, double half, double z0, double z1, int panes)
{
	/* On the side that looks along x, in the frame of `s`. */
	s.Box({-.03, -half, z0}, {.02, half, z1}, White, .01);
	for (int i = 0; i < panes; i++) { const double a = -half + .06 + i * (2 * half - .06) / panes, b = a + (2 * half - .06) / panes - .06; s.Box({.0, a, z0 + .07}, {.028, b, z1 - .36}, Glass, .003); s.Box({.0, a, z1 - .31}, {.028, b, z1 - .07}, Glass, .003); }
	s.Box({-.02, -half - .08, z0 - .08}, {.13, half + .08, z0 - .01}, White, .015);
}

void LeafHouse(Shape &s, bool wood)
{
	/* The bridge keeper sees road and water. x points to the bridge, where the door is. */
	Random r(wood ? 9160 : 9150);
	const Paint wall = wood ? Made(Surface::Wood, 0xFFFFFF, .75, true) : Cream, green = Made(Surface::Plain, 0x3E7468, .5);
	constexpr double W = 1.38, H = 2.62;
	s.Box({-W + .02, -W + .02, -.1}, {W - .02, W - .02, H}, wall.Times(.97), .01);
	if (wood) for (int side = 0; side < 4; side++) { const Placed placed(s, s.at.Turned(side * Pi / 2)); for (int i = 0; i < 16; i++) s.Beam({W + .005, -W, .10 + i * .16}, {W + .005, W, .10 + i * .16}, {1, 0, 0}, .035, .15, Vary(wall, r, .07), .008); }
	for (double x : {-1.0, 1.0}) for (double y : {-1.0, 1.0}) {
		if (wood) s.Box({x * W - .07, y * W - .07, 0}, {x * W + .07, y * W + .07, H}, White, .015);
		else for (int i = 0; i < 9; i++) { const double q = i % 2 ? .20 : .30, p = i % 2 ? .30 : .20; s.Box({x > 0 ? W - q : -W - .04, y > 0 ? W - p : -W - .04, i * .29}, {x > 0 ? W + .04 : -W + q, y > 0 ? W + .04 : -W + p, i * .29 + .28}, Vary(Limestone, r, .06), .02); }
	}
	s.Box({-W - .07, -W - .07, -.05}, {W + .07, W + .07, .16}, wood ? Rubble : Limestone, .03);
	/* Windows on three sides, and beside the door. */
	for (int side = 1; side < 4; side++) { const Placed placed(s, s.at.Turned(side * Pi / 2).Moved({W + .02, 0, 0})); Windows(s, .93, 1.02, 2.28, 3); }
	{ const Placed placed(s, s.at.Moved({W + .02, .52, 0})); Windows(s, .42, 1.02, 2.28, 1); }
	s.Box({W - .02, -.95, .10}, {W + .045, -.08, 2.26}, White, .015);
	s.Box({W + .02, -.87, .14}, {W + .065, -.16, 2.18}, green, .012);
	s.Box({W + .055, -.77, 1.25}, {W + .075, -.26, 2.05}, Glass, .01);
	for (double z : {.28, .74}) s.Box({W + .055, -.77, z}, {W + .078, -.26, z + .36}, green.Times(1.2), .015);
	s.Bar({W + .06, -.25, 1.10}, {W + .11, -.25, 1.10}, .025, .03, 10, Brass);
	s.Box({W, -1.0, -.02}, {W + .42, -.02, .08}, Limestone, .02);
	Lantern(s, {W + .24, -.98, 2.56}, .75);
	/* Lifebelt, a boat hook and a bell. */
	{
		const Placed placed(s, s.at.Turned(-Pi / 2).Moved({W + .09, .0, .56}));
		constexpr int N = 24;
		for (int q = 0; q < 4; q++) { std::vector<V3> ring; for (int i = 0; i <= N / 4; i++) { const double t = 2 * Pi * (q * N / 4 + i) / N; ring.push_back({0, .26 * std::cos(t), .26 * std::sin(t)}); } s.Tube(ring, .065, .065, 10, White); const double t = Pi * q / 2; std::vector<V3> band; for (int i = -1; i <= 1; i++) band.push_back({0, .26 * std::cos(t + i * .22), .26 * std::sin(t + i * .22)}); s.Tube(band, .071, .071, 10, Red); }
	}
	s.Bar({W + .10, 1.26, .20}, {W + .10, 1.26, 2.45}, .02, .02, 8, Oak); s.Beam({W + .10, 1.26, 2.40}, {W + .10, 1.12, 2.30}, {1, 0, 0}, .02, .03, Iron, .003);
	/* Flowers below the window to the water. */
	{
		const Placed placed(s, s.at.Turned(Pi).Moved({W + .14, 0, .78}));
		s.Box({-.10, -.85, -.10}, {.14, .85, .10}, green, .02);
		for (int i = 0; i < 42; i++) { const double y = r.Around(.78), a = r.In(0, 2 * Pi), l = r.In(.10, .20); const V3 at{.03 + r.Around(.07), y, .08}; Leaf(s, at, Norm(V3{std::cos(a) * .7 + .4, std::sin(a) * .7, .9}), {std::cos(a), std::sin(a), 0}, l, .05, i % 3 ? Green : DeepGreen); if (i % 2) Bloom(s, at + V3{.06, 0, l * .9}, Norm(V3{1, r.Around(.4), .8}), .055, i % 4 == 1 ? Red : i % 8 == 3 ? Yellow : White); }
	}
	/* Roof with a small lantern on top. */
	const Cover cover = wood ? Cover::Slate : Cover::Pantile;
	constexpr double E = 1.78, T = .34, Z0 = 2.60, Z1 = 3.98;
	s.Box({-E + .06, -E + .06, Z0 - .07}, {E - .06, E - .06, Z0 + .02}, White, .02);
	for (int side = 0; side < 4; side++) {
		const Placed placed(s, s.at.Turned(side * Pi / 2));
		s.Quad({E - .04, -E + .04, Z0}, {E - .04, E - .04, Z0}, {T, T, Z1 - .03}, {T, -T, Z1 - .03}, Slate.Times(.6));
		TilePlane(s, {E, -E, Z0 + .02}, {E, E, Z0 + .02}, {T, T, Z1}, {T, -T, Z1}, cover, r);
		RidgeTiles(s, {E, E, Z0 + .06}, {T, T, Z1 + .04}, cover, r);
	}
	s.Box({-.36, -.36, Z1 - .15}, {.36, .36, Z1 + .10}, White, .02);
	for (double x : {-.29, .29}) for (double y : {-.29, .29}) s.Box({x - .04, y - .04, Z1 + .08}, {x + .04, y + .04, Z1 + .52}, White, .008);
	s.Box({-.25, -.25, Z1 + .08}, {.25, .25, Z1 + .52}, Light, .01);
	s.Lathe({0, 0, Z1 + .51}, {{.46, 0}, {.46, .04}, {.30, .16}, {.12, .34}, {.05, .46}, {.03, .60}, {.06, .66}, {.03, .72}, {.015, 1.25}, {0, 1.26}}, 8, Made(Surface::Metal, 0x5E9484, .4));
	/* A fish that turns with the wind. */
	{ const Placed placed(s, s.at.Moved({0, 0, Z1 + 1.58}).Turned(.7)); const V3 fish[] = {{0, -.26, 0}, {0, -.10, -.09}, {0, .10, -.08}, {0, .22, 0}, {0, .10, .08}, {0, -.10, .09}}, fin[] = {{0, .19, 0}, {0, .38, -.10}, {0, .38, .10}}; s.Plate(fish, -.012, .012, Brass); s.Plate(fin, -.010, .010, Brass); }
}

} // namespace

void MakeLeaf(Shape &s, int i)
{
	switch (i) {
		case piece::LEAF_ROAD: LeafRoad(s); break;
		case piece::LEAF_WALK: LeafWalk(s); break;
		case piece::LEAF_LINE: s.Box({-2, -.06, -.02}, {2, .06, .007}, Chalk, .001); break;
		case piece::LEAF_TRAM: LeafTram(s); break;
		case piece::LEAF_RAILS: LeafRails(s); break;
		case piece::LEAF_GLIDE: LeafGlide(s); break;
		case piece::LEAF_GIRDER: LeafGirder(s); break;
		case piece::LEAF_CROSS: LeafCross(s); break;
		case piece::LEAF_TAIL: LeafTail(s); break;
		case piece::LEAF_WEIGHT: LeafWeight(s); break;
		case piece::LEAF_TIP: LeafTip(s); break;
		case piece::LEAF_JOINT: LeafJoint(s); break;
		case piece::LEAF_SILL: LeafSill(s); break;
		case piece::LEAF_WALL: LeafWall(s); break;
		case piece::LEAF_COPING: LeafCoping(s); break;
		case piece::LEAF_PIT: s.Box({-4.1, -.5, 0}, {4.1, .5, .2}, Made(Surface::Stone, 0x6B645A, .95), .001); break;
		case piece::LEAF_FENDER: LeafFender(s); break;
		case piece::LEAF_LIGHT: LeafLight(s); break;
		case piece::LEAF_WARN: LeafWarn(s); break;
		default: LeafHouse(s, i == piece::LEAF_HOUSE_WOOD); break;
	}
}

} // namespace rv::art
