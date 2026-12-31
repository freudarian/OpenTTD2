// Riverfold: things in gardens, along pavements and before shops that make each place its own.
#include "kit.h"

namespace rv::art {

namespace {

using namespace colour;

V3 Around(Random &r, double rise) { const double a = r.In(0, 2 * Pi); return Norm({std::cos(a), std::sin(a), rise}); }

/** Bunch of leaves that grows from one point. */
void Tuft(Shape &s, V3 at, int count, double length, double width, double rise, const Paint &p, Random &r)
{
	for (int i = 0; i < count; i++) Leaf(s, at + V3{r.Around(.02), r.Around(.02), 0}, Around(r, r.In(.5, 1.5) * rise), {0, 0, 1}, length * r.In(.75, 1.15), width, Vary(p, r, .18));
}

/** Upright boards from -w to w, in the plane at x. */
void Boards(Shape &s, double x, double w, double low, double high, double wide, const Paint &p, Random &r, double jag = 0)
{
	const int count = std::max(1, static_cast<int>(std::lround(2 * w / wide)));
	for (int i = 0; i < count; i++) {
		const double y = -w + 2 * w * i / count;
		s.Box({x - .012, y + .004, low}, {x + .012, y + 2 * w / count - .004, high + r.Around(jag)}, Vary(p, r, .08), .005);
	}
}

/** Its door looks along x. */
void Shed(Shape &s)
{
	Random r(2101);
	constexpr double X = .95, Y = 1.25, LOW = 1.85, HIGH = 2.35;
	const Paint wood = Made(Surface::Wood, 0xFFFFFF, .8, true), roof = Made(Surface::Plain, 0x5C6660, .95);
	s.Box({-X - .02, -Y - .02, -.6}, {X + .02, Y + .02, .06}, Rubble, .02);
	Boards(s, X, Y, .06, HIGH - .06, .16, wood, r);
	Boards(s, -X, Y, .06, LOW - .04, .16, wood, r);
	for (double k : {-1.0, 1.0}) {
		constexpr int N = 11;
		for (int i = 0; i < N; i++) { // The sides rise to the front.
			const double a = -X + 2 * X * i / N, b = a + 2 * X / N, top = LOW + (HIGH - LOW) * i / N - .04;
			s.Box({a + .004, k * Y - .012, .06}, {b - .004, k * Y + .012, top + .03}, Vary(wood, r, .08), .005);
		}
	}
	s.Box({-X + .02, -Y + .02, .06}, {X - .02, Y - .02, LOW - .1}, DarkOak.Times(.5), 0);
	s.Beam({-X - .18, 0, LOW - .03}, {X + .28, 0, HIGH + .04}, {0, 1, 0}, 2 * Y + .36, .05, roof, .012);
	for (int i = 0; i <= 5; i++) { const double y = -Y - .16 + i * (2 * Y + .32) / 5; s.Beam({-X - .18, y, LOW + .005}, {X + .28, y, HIGH + .075}, {0, 1, 0}, .045, .03, roof.Times(.8), .006); }
	const Paint door = Made(Surface::Wood, 0xF5EDDC, .7);
	for (int i = 0; i < 5; i++) s.Box({X + .012, -.95 + i * .17, .10}, {X + .034, -.95 + i * .17 + .163, 1.92}, Vary(door, r, .05), .005);
	for (double z : {.35, 1.05, 1.68}) s.Box({X + .034, -.93, z - .05}, {X + .052, -.12, z + .05}, door.Times(.92), .006);
	for (double z : {.35, 1.68}) s.Box({X + .05, -.95, z - .02}, {X + .06, -.55, z + .02}, Iron, .003);
	s.Blob({X + .075, -.17, 1.02}, {.025, .025, .025}, 8, Iron);
	/* A small window with a pot on its sill. */
	s.Box({X + .012, .22, 1.10}, {X + .022, .92, 1.70}, Glass, 0);
	for (double y : {.22, .57, .92}) s.Box({X + .012, y - .03, 1.06}, {X + .045, y + .03, 1.74}, door, .006);
	for (double z : {1.10, 1.42, 1.72}) s.Box({X + .012, .19, z - .03}, {X + .045, .95, z + .03}, door, .006);
	s.Box({X, .15, 1.0}, {X + .17, .99, 1.04}, door, .008);
	for (double y : {.34, .74}) { s.Lathe({X + .10, y, 1.04}, {{0, 0}, {.045, 0}, {.06, .1}, {.05, .1}, {0, .09}}, 10, Clay); Tuft(s, {X + .10, y, 1.13}, 9, .12, .035, 1, Green, r); Bloom(s, {X + .10, y, 1.27}, {.3, 0, 1}, .04, Made(Surface::Leaf, 0xE4572E, .6)); }
	/* A rake and a spade lean beside the door. */
	s.Bar({X + .30, 1.08, .02}, {X + .03, 1.14, 1.50}, .014, .014, 6, Pine);
	for (int i = 0; i < 7; i++) s.Bar({X + .03, .99 + i * .05, 1.50}, {X + .12, .99 + i * .05, 1.47}, .006, .006, 4, Iron);
	s.Bar({X + .03, .97, 1.50}, {X + .03, 1.31, 1.50}, .010, .010, 5, Iron);
}

/** Of glass, with its door along x. */
void Greenhouse(Shape &s)
{
	Random r(2107);
	constexpr double X = 1.5, Y = 1.05, EAVES = 1.45, TOP = 2.25;
	const Paint frame = Made(Surface::Metal, 0xF2F4EE, .45), pane = Made(Surface::Glass, 0x9CC4C0, .08);
	s.Box({-X - .05, -Y - .05, -.6}, {X + .05, Y + .05, .30}, RedBrick, .02);
	s.Box({-X + .07, -Y + .07, .28}, {X - .07, Y - .07, .32}, Soil, 0);
	auto bar = [&](V3 a, V3 b) { s.Bar(a, b, .022, .022, 6, frame); };
	/* Panes cover the lower part and every second one of the roof stands open or is left out, so that the plants show. */
	for (double k : {-1.0, 1.0}) {
		for (int i = 0; i <= 5; i++) { const double x = -X + 2 * X * i / 5; bar({x, k * Y, .3}, {x, k * Y, EAVES}); bar({x, k * Y, EAVES}, {x, 0, TOP}); }
		bar({-X, k * Y, EAVES}, {X, k * Y, EAVES});
		bar({-X, k * Y, .32}, {X, k * Y, .32});
		for (double x : {-X, X}) { bar({x, k * .38, .3}, {x, k * .38, 1.95}); }
		for (int i = 0; i < 5; i++) {
			const double a = -X + 2 * X * i / 5 + .02, b = a + 2 * X / 5 - .04;
			const V3 p{a, k * Y, EAVES}, q{b, k * Y, EAVES}, u{b, 0, TOP}, v{a, 0, TOP};
			if (i == 3 && k > 0) { const V3 h = {0, k * .30, .32}; s.Beam((v + u) * .5, (p + q) * .5 + h, {1, 0, 0}, b - a, .02, pane, 0); continue; }
			if (i % 2 == 0) s.Beam((v + u) * .5, (p + q) * .5, {1, 0, 0}, b - a, .012, pane, 0);
			if (i % 2 == 1) s.Box({a, k * Y - .006, .34}, {b, k * Y + .006, EAVES}, pane, 0);
		}
	}
	bar({-X, 0, TOP}, {X, 0, TOP});
	for (double x : {-X, X}) { bar({x, -Y, EAVES}, {x, Y, EAVES}); }
	for (double x : {-X, X}) for (double k : {-1.0, 1.0}) s.Box({x - .006, std::min(k * .4, k * Y) + .02, .34}, {x + .006, std::max(k * .4, k * Y) - .02, EAVES}, pane, 0);
	for (double k : {-1.0, 1.0}) for (int i = 0; i < 9; i++) { // Tomatoes on canes.
		const V3 foot{-X + .25 + i * .32, k * .68, .3};
		const double high = r.In(.75, 1.1);
		s.Bar(foot, foot + V3{0, 0, high + .1}, .008, .008, 4, Pine);
		for (int j = 0; j < 14; j++) Leaf(s, foot + V3{0, 0, high * (j + 1) / 14.0}, Around(r, .3), {0, 0, 1}, r.In(.14, .22), .09, Vary(Green, r, .2));
		for (int j = 0; j < 5; j++) s.Blob(foot + V3{r.Around(.08), r.Around(.08), high * r.In(.25, .9)}, {.035, .035, .033}, 7, Vary(Made(Surface::Plain, 0xD93A25, .4), r, .15));
	}
}

/** Raised bed, along y. */
void VegetableBed(Shape &s, int kind)
{
	Random r(2111 + kind);
	constexpr double X = .55, Y = 1.45;
	for (double k : {-1.0, 1.0}) { s.Box({k * X - .03, -Y, -.4}, {k * X + .03, Y, .24}, Vary(Pine, r, .08), .01); s.Box({-X, k * Y - .03, -.4}, {X, k * Y + .03, .24}, Vary(Pine, r, .08), .01); }
	s.Box({-X + .02, -Y + .02, -.3}, {X - .02, Y - .02, .18}, Soil, 0);
	if (kind == 0) {
		for (int row = 0; row < 3; row++) for (int i = 0; i < 7; i++) {
			const V3 at{-.34 + row * .34, -1.25 + i * .415 + r.Around(.03), .17};
			if (row == 1) { Tuft(s, at, 14, .30, .035, 1.6, Green, r); s.Blob(at + V3{0, 0, .01}, {.03, .03, .035}, 8, Made(Surface::Plain, 0xE8792A, .6)); continue; } // Carrots.
			const Paint p = row == 0 ? Made(Surface::Leaf, 0x8DBE74, .7) : Made(Surface::Leaf, 0x7A4A78, .7); // Cabbages, green and red.
			s.Blob(at + V3{0, 0, .09}, {.085, .085, .08}, 10, p);
			for (int j = 0; j < 13; j++) Leaf(s, at + V3{0, 0, .02}, Around(r, j < 7 ? .55 : 1.5), {0, 0, 1}, r.In(.17, .23), .16, Vary(p.Times(.85), r, .14));
		}
	} else {
		/* Beans climb up poles that lean together. */
		for (int i = 0; i < 6; i++) {
			const double y = -1.25 + i * .5;
			for (double k : {-1.0, 1.0}) {
				const V3 a{k * .36, y, .1}, b{-k * .05, y + .02, 1.75};
				s.Bar(a, b, .012, .010, 5, Pine);
				for (int j = 0; j < 24; j++) { const double t = r.In(.04, .93); Leaf(s, Mix(a, b, t), Around(r, .1), {0, 0, 1}, r.In(.12, .19), .11, Vary(Green, r, .2)); if (j % 6 == 0) Bloom(s, Mix(a, b, t) + Around(r, 0) * .07, Around(r, .3), .035, Made(Surface::Leaf, 0xE8452F, .6)); }
			}
		}
		s.Bar({0, -1.35, 1.69}, {0, 1.35, 1.69}, .013, .013, 5, Pine);
	}
}

/** 1.5 m of a high closed fence. */
void Planks(Shape &s)
{
	Random r(2129);
	const Paint wood = Made(Surface::Wood, 0xFFFFFF, .85, true);
	s.Box({-.05, -.80, -.7}, {.05, -.70, 1.74}, wood.Times(.85), .012);
	s.Box({-.065, -.815, 1.74}, {.065, -.685, 1.78}, wood.Times(.85), .012);
	for (double z : {.25, 1.35}) s.Box({-.055, -.72, z}, {-.015, .75, z + .09}, wood.Times(.8), .008);
	Boards(s, .0, .74, .05, 1.58, .148, wood, r, .025);
}

/** 1.5 m of a low brick wall. */
void GardenWall(Shape &s)
{
	Random r(2131);
	s.Box({-.11, -.752, -.7}, {.11, .752, .90}, Mortar.Times(.8), 0);
	for (int row = 0; row < 12; row++) for (int i = 0; i < 7; i++) {
		const double shift = row % 2 * .1075, y0 = std::max(-.75, -.75 + i * .215 - shift), y1 = std::min(.75, -.75 + (i + 1) * .215 - shift);
		if (y1 - y0 < .05) continue;
		s.Box({-.12, y0 + .005, .075 * row + .004}, {.12, y1 - .005, .075 * row + .070}, Vary(RedBrick, r, .16), .004);
	}
	s.Box({-.16, -.752, .90}, {.16, .752, .97}, Limestone, .02);
}

/** 1.5 m of flat stones in the grass, along x. */
void Flags(Shape &s)
{
	Random r(2137);
	for (int i = 0; i < 3; i++) {
		const double x = -.5 + i * .5, y = r.Around(.05);
		std::vector<V3> o;
		for (int k = 0; k < 8; k++) { const double a = 2 * Pi * (k + .5) / 8, q = r.In(.88, 1.06); o.push_back({x + .235 * q * std::cos(a) * 1.05, y + .36 * q * std::sin(a), .045}); }
		const Paint p = Vary(Limestone, r, .12);
		for (int k = 1; k < 7; k++) s.Tri(o[0], o[k], o[k + 1], p);
		for (int k = 0; k < 8; k++) { const V3 down{0, 0, -.35}; s.Quad(o[k] + down, o[(k + 1) % 8] + down, o[(k + 1) % 8], o[k], p.Times(.8)); }
	}
}

/** Floor of slabs, 2.4 m along x and 3 m along y. */
void Patio(Shape &s)
{
	Random r(2141);
	s.Box({-1.2, -1.5, -.8}, {1.2, 1.5, .03}, Mortar.Times(.7), .01);
	for (int i = 0; i < 4; i++) {
		double y = -1.5;
		while (y < 1.45) {
			double w = r.Chance(.4) ? .9 : .6;
			if (y + w > 1.3) w = 1.5 - y;
			s.Box({-1.2 + i * .6 + .008, y + .008, 0}, {-1.2 + (i + 1) * .6 - .008, y + w - .008, .055 + r.Around(.004)}, Vary(r.Chance(.25) ? Made(Surface::Stone, 0xD9B99A, .9) : Limestone, r, .09), .01);
			y += w;
		}
	}
}

/** A fruit tree that is bound flat against a wall, and a trellis with roses. */
void OnWall(Shape &s, bool roses)
{
	Random r(2143 + roses);
	if (!roses) {
		const V3 stem[] = {{.10, 0, -.4}, {.10, .02, 1.0}, {.09, 0, 2.5}};
		s.Tube(stem, .045, .02, 7, Bark);
		for (int row = 0; row < 4; row++) for (double k : {-1.0, 1.0}) {
			const double z = .75 + row * .55, w = 1.45 - row * .08;
			const V3 arm[] = {{.10, 0, z - .14}, {.10, k * .25, z}, {.09, k * w, z + .03}};
			s.Tube(arm, .024, .010, 6, Bark);
			for (int i = 0; i < 40; i++) Leaf(s, {.10, k * r.In(.12, w), z + r.Around(.06)}, Norm({r.In(.2, 1), r.Around(1), r.In(-.4, 1)}), {1, 0, .3}, r.In(.10, .15), .075, Vary(r.Chance(.4) ? DeepGreen : Green, r, .2));
			for (int i = 0; i < 4; i++) s.Blob({.17, k * r.In(.3, w), z - .06 + r.Around(.03)}, {.048, .048, .046}, 9, Vary(Made(Surface::Plain, 0xE0B13A, .45), r, .12));
		}
		return;
	}
	const Paint lath = Made(Surface::Wood, 0xFBF7EA, .7);
	for (int i = 0; i < 6; i++) s.Box({.03, -.75 + i * .3 - .015, .1}, {.05, -.75 + i * .3 + .015, 2.5}, lath, .004);
	for (int i = 0; i < 8; i++) s.Box({.05, -.80, .25 + i * .3 - .015}, {.07, .80, .25 + i * .3 + .015}, lath, .004);
	const V3 stems[][4] = {{{.10, -.2, -.3}, {.11, -.35, .7}, {.10, -.15, 1.5}, {.09, -.45, 2.4}}, {{.10, .1, -.3}, {.11, .35, .8}, {.10, .15, 1.6}, {.09, .5, 2.3}}};
	for (const auto &stem : stems) {
		s.Tube(stem, .022, .010, 6, Bark);
		for (int i = 0; i < 150; i++) {
			const double t = r.In(.35, 2.999), u = t - std::floor(t);
			const int j = static_cast<int>(t);
			const V3 at = Mix(stem[j], stem[j + 1], u) + V3{r.In(0, .08), r.Around(.34), r.Around(.12)};
			if (at.z < .1) continue;
			Leaf(s, at, Norm({r.In(.2, 1), r.Around(1), r.Around(1)}), {1, 0, .3}, r.In(.09, .14), .07, Vary(Green, r, .22));
			if (i % 5 == 0) Bloom(s, at + V3{.05, 0, 0}, Norm({1, r.Around(.5), r.Around(.5)}), r.In(.05, .075), Vary(Made(Surface::Leaf, 0xE05A7A, .6), r, .12));
		}
	}
}

void Compost(Shape &s)
{
	Random r(2161);
	for (int i = 0; i < 4; i++) {
		const double z = .03 + i * .19;
		for (double k : {-1.0, 1.0}) { s.Box({k * .5 - .015, -.52, z}, {k * .5 + .015, .52, z + .15}, Vary(Pine, r, .12), .006); if (k < 0 || i < 2) s.Box({-.52, k * .5 - .015, z}, {.52, k * .5 + .015, z + .15}, Vary(Pine, r, .12), .006); }
	}
	for (double x : {-.47, .47}) for (double y : {-.47, .47}) s.Box({x - .035, y - .035, -.4}, {x + .035, y + .035, .84}, DarkOak, .008);
	s.Blob({0, 0, .35}, {.45, .45, .28}, 14, Soil);
	for (int i = 0; i < 90; i++) { const double a = r.In(0, 2 * Pi), q = r.In(0, .4); Leaf(s, {q * std::cos(a), q * std::sin(a), .36 + .27 * std::sqrt(std::max(0.0, 1 - q * q * 5))}, Around(r, .3), {0, 0, 1}, .13, .06, Vary(r.Chance(.5) ? Made(Surface::Leaf, 0xB07A35, .8) : Green, r, .2)); }
}

/** Small house on a post for birds. */
void BirdTable(Shape &s)
{
	s.Bar({0, 0, -.4}, {0, 0, 1.35}, .035, .03, 8, Pine);
	s.Box({-.26, -.26, 1.35}, {.26, .26, 1.385}, Pine, .008);
	for (double x : {-.2, .2}) for (double y : {-.2, .2}) s.Box({x - .012, y - .012, 1.38}, {x + .012, y + .012, 1.64}, White, .003);
	for (double k : {-1.0, 1.0}) s.Beam({k * .32, 0, 1.60}, {0, 0, 1.86}, {0, 1, 0}, .62, .022, Clay, .005);
	for (int i = 0; i < 3; i++) { // Sparrows.
		const V3 at{i == 2 ? .0 : .19 - i * .3, i == 1 ? .2 : -.15, i == 2 ? 1.875 : 1.385};
		s.Blob(at + V3{0, 0, .035}, {.028, .045, .03}, 8, Made(Surface::Plain, 0x9A6B45, .8)); s.Blob(at + V3{0, .038, .07}, {.022, .022, .022}, 8, Made(Surface::Plain, 0x7A5236, .8));
		s.Bar(at + V3{0, -.03, .035}, at + V3{0, -.10, .05}, .014, .006, 5, Made(Surface::Plain, 0x6B4A32, .8));
	}
}

/** Iron plate with openings around the foot of a street tree, and rods that guard it. */
void TreeGrate(Shape &s)
{
	Random r(2179);
	s.Box({-.62, -.62, -.4}, {.62, .62, .025}, Soil, 0);
	for (double k : {-1.0, 1.0}) { s.Box({k * .65 - .05, -.7, -.3}, {k * .65 + .05, .7, .07}, Limestone, .012); s.Box({-.6, k * .65 - .05, -.3}, {.6, k * .65 + .05, .07}, Limestone, .012); }
	for (int i = 0; i < 16; i++) { const double a = 2 * Pi * i / 16; s.Beam({.27 * std::cos(a), .27 * std::sin(a), .045}, {.58 * std::cos(a), .58 * std::sin(a), .045}, {0, 0, 1}, .022, .07, Iron, .004); }
	for (int i = 0; i < 26; i++) { const double a = r.In(0, 2 * Pi), q = r.In(.3, .55); Tuft(s, {q * std::cos(a), q * std::sin(a), .03}, 4, .12, .02, 1.6, Green, r); }
	for (int i = 0; i < 6; i++) { const double a = 2 * Pi * i / 6; s.Bar({.30 * std::cos(a), .30 * std::sin(a), .03}, {.27 * std::cos(a), .27 * std::sin(a), 1.25}, .010, .010, 5, Iron); }
	for (double z : {.55, 1.22}) { std::vector<V3> ring; for (int i = 0; i <= 18; i++) { const double a = 2 * Pi * i / 18; ring.push_back({.285 * std::cos(a), .285 * std::sin(a), z}); } s.Tube(ring, .011, .011, 5, Iron); }
}

void Bin(Shape &s)
{
	const Paint body = Made(Surface::Metal, 0xFFFFFF, .5, true);
	s.Lathe({0, 0, 0}, {{0, 0}, {.17, 0}, {.17, .05}, {.20, .08}, {.225, .72}, {.24, .74}, {.24, .79}, {.20, .79}, {.20, .70}, {0, .69}}, 18, body);
	for (int i = 0; i < 12; i++) { const double a = 2 * Pi * i / 12; s.Bar({.205 * std::cos(a), .205 * std::sin(a), .1}, {.228 * std::cos(a), .228 * std::sin(a), .70}, .012, .012, 5, body.Times(.8)); }
	for (double y : {-.21, .21}) s.Bar({0, y, .75}, {0, y, 1.0}, .012, .012, 6, Iron);
	s.Lathe({0, 0, .98}, {{.26, 0}, {.26, .025}, {.15, .10}, {0, .13}}, 18, body);
}

void BikeStand(Shape &s)
{
	for (double y : {-.8, 0.0, .8}) {
		std::vector<V3> hoop{{-.36, y, -.2}, {-.36, y, .55}};
		for (int i = 1; i < 8; i++) { const double a = Pi - Pi * i / 8; hoop.push_back({.36 * std::cos(a), y, .55 + .26 * std::sin(a)}); }
		hoop.push_back({.36, y, .55}); hoop.push_back({.36, y, -.2});
		s.Tube(hoop, .024, .024, 8, Zinc);
	}
}

/** Other cloths above shop windows, in the place of the striped one. */
void AwningPlain(Shape &s)
{
	constexpr double W = 1.42, D = 1.25, HIGH = .36, DROP = .55;
	const Paint cloth = Made(Surface::Cloth, 0xFFFFFF, .85, true), trim = Made(Surface::Cloth, 0xFFF6E3, .85);
	auto on = [&](double y, double t) { return V3{.04 + D * t, y, HIGH - DROP * t - .05 * std::sin(Pi * t)}; };
	const V3 down{-.02, 0, -.025};
	for (int k = 0; k < 6; k++) {
		const double t = k / 6.0, u = (k + 1) / 6.0;
		s.Quad(on(-W, t), on(-W, u), on(W, u), on(W, t), cloth);
		s.Quad(on(-W, t) + down, on(W, t) + down, on(W, u) + down, on(-W, u) + down, cloth.Times(.6));
		for (double q : {-1.0, 1.0}) { const V3 a = on(q * W, t), b = on(q * W, u), c{b.x, b.y, HIGH - DROP - .05}, d{a.x, a.y, c.z}; if (q > 0) { s.Quad(a, b, c, d, cloth.Times(.9)); s.Quad(d, c, b, a, cloth.Times(.6)); } else { s.Quad(d, c, b, a, cloth.Times(.9)); s.Quad(a, b, c, d, cloth.Times(.6)); } }
	}
	constexpr int SCALLOPS = 9;
	const V3 e = on(0, 1);
	for (int i = 0; i < SCALLOPS; i++) {
		const double a = -W + 2 * W * i / SCALLOPS, b = a + 2 * W / SCALLOPS;
		std::vector<V3> flap{{0, a, e.z}}, edge;
		for (int k = 0; k <= 8; k++) { const double t = Pi * k / 8; flap.push_back({0, (a + b) / 2 - (b - a) / 2 * std::cos(t), e.z - .13 - .10 * std::sin(t)}); edge.push_back({e.x + .005, flap.back().y, flap.back().z}); }
		flap.push_back({0, b, e.z});
		s.Plate(flap, e.x - .02, e.x, cloth);
		s.Tube(edge, .013, .013, 5, trim);
	}
	s.Bar({.05, -W, HIGH + .02}, {.05, W, HIGH + .02}, .05, .05, 12, Iron);
}

void AwningRound(Shape &s)
{
	constexpr double W = 1.36, D = .85, H = .78;
	constexpr int RIBS = 8, ARC = 7;
	const Paint cloth = Made(Surface::Cloth, 0xFFFFFF, .85, true), trim = Made(Surface::Cloth, 0xFFF6E3, .85);
	/* A quarter of a ball that is stretched along the window. */
	auto on = [&](int i, int k) { const double a = Pi * i / RIBS, t = Pi / 2 * k / ARC; return V3{.03 + D * std::cos(t) * std::sin(a), -W * std::cos(a) * std::cos(t), -.16 + H * std::sin(t)}; };
	for (int i = 0; i < RIBS; i++) {
		const Paint &p = i == 0 || i == RIBS - 1 ? cloth : cloth;
		for (int k = 0; k < ARC; k++) {
			const V3 a = on(i, k), b = on(i + 1, k), c = on(i + 1, k + 1), d = on(i, k + 1);
			s.Quad(a, b, c, d, p);
			s.Quad(d * .97, c * .97, b * .97, a * .97, p.Times(.6));
		}
		std::vector<V3> rib;
		for (int k = 0; k <= ARC; k++) rib.push_back(on(i, k) + V3{.004, 0, .004});
		if (i > 0) s.Tube(rib, .012, .012, 5, trim);
		const V3 a = on(i, 0), b = on(i + 1, 0), down{0, 0, -.14};
		s.Quad(a + down, b + down, b, a, trim);
		s.Quad(a, b, b + down, a + down, trim.Times(.7));
	}
}

/** Straight and flat, with a board that has pictures instead of words: later shops. */
void AwningBoard(Shape &s)
{
	const Paint board = Made(Surface::Plain, 0xFFFFFF, .5, true), pale = Made(Surface::Plain, 0xFFF6E3, .5);
	s.Box({0, -1.45, .02}, {.16, 1.45, .56}, board, .02);
	s.Box({.0, -1.45, -.03}, {1.05, 1.45, .03}, board.Times(.85), .015);
	for (double y : {-1.25, 1.25}) s.Bar({.10, y, .52}, {.95, y, .03}, .012, .012, 6, Iron);
	for (int i = 0; i < 5; i++) { // Dots and rings.
		const double y = -1.0 + i * .5;
		std::vector<V3> o;
		for (int k = 0; k < 18; k++) { const double a = 2 * Pi * k / 18; o.push_back({0, y + (i % 2 ? .09 : .16) * std::cos(a), .29 + (i % 2 ? .09 : .16) * std::sin(a)}); }
		s.Plate(o, .16, .185, i % 2 ? pale.Times(.9) : pale);
	}
	for (double y : {-.95, 0.0, .95}) s.Lathe({.75, y, -.055}, {{0, 0}, {.07, 0}, {.07, .03}, {0, .03}}, 12, Light);
}

/** Four parts in a row, 6 m: a quarter of the pieces for the game. */
void Row(Shape &s, int piece, int count, double step)
{
	for (int i = 0; i < count; i++) { const Placed placed(s, s.at.Moved({0, (i - (count - 1) / 2.0) * step, 0})); if (piece >= piece::GARDEN_SHED) MakeYard(s, piece); else MakeGarden(s, piece); }
}

/** 3 m of flowers and low bushes along a fence or a wall. */
void Border(Shape &s)
{
	Random r(2203);
	s.Box({-.34, -1.5, -.4}, {.34, 1.5, .05}, Soil, .04);
	constexpr uint32_t PETALS[] = {0xF2C230, 0xE4572E, 0xF7F2E8, 0xB565C9, 0xF08BAA, 0x7F9BE0};
	for (int clump = 0; clump < 16; clump++) {
		const double y = -1.36 + clump * .182, x = (clump % 2 ? .13 : -.13) + r.Around(.06), high = clump % 2 ? r.In(.2, .34) : r.In(.42, .75);
		const Paint petals = Made(Surface::Leaf, PETALS[r.Below(6)], .6);
		Tuft(s, {x, y, .04}, 16, high * .7, .05, 1.3, clump % 3 ? Green : DeepGreen, r);
		for (int i = 0; i < 7; i++) { const V3 top{x + r.Around(.12), y + r.Around(.12), .05 + high * r.In(.75, 1.1)}; s.Bar({x, y, .04}, top, .005, .004, 4, Green, false); Bloom(s, top, Norm({r.Around(.5), r.Around(.5), 1}), r.In(.045, .07), Vary(petals, r, .1)); }
	}
}

void FlowerStand(Shape &s)
{
	Random r(2207);
	for (int row = 0; row < 3; row++) { s.Box({-.1 - row * .24 + .26, -.8, .16 + row * .24}, {.14 - row * .24 + .26, .8, .19 + row * .24}, Vary(Pine, r, .1), .008); }
	for (double y : {-.76, .76}) s.Beam({.42, y, .0}, {-.26, y, .70}, {0, 1, 0}, .04, .06, DarkOak, .008);
	for (double y : {-.76, .76}) s.Box({-.28, y - .02, 0}, {-.24, y + .02, .68}, DarkOak, .006);
	constexpr uint32_t PETALS[] = {0xF2C230, 0xE4572E, 0xF7F2E8, 0xB565C9, 0xF08BAA};
	for (int row = 0; row < 3; row++) for (int i = 0; i < 6; i++) {
		const V3 at{.28 - row * .24, -.66 + i * .264, .19 + row * .24};
		s.Lathe(at, {{0, 0}, {.06, 0}, {.085, .13}, {.07, .13}, {0, .11}}, 10, i % 2 ? Clay : Zinc);
		const Paint petals = Made(Surface::Leaf, PETALS[r.Below(5)], .6);
		Tuft(s, at + V3{0, 0, .11}, 8, .15, .04, 1.4, Green, r);
		for (int k = 0; k < 6; k++) Bloom(s, at + V3{r.Around(.08), r.Around(.08), r.In(.2, .28)}, Norm({.5, r.Around(.4), 1}), .045, Vary(petals, r, .1));
	}
}

void BookCart(Shape &s)
{
	Random r(2209);
	const Paint wood = Made(Surface::Wood, 0xFFFFFF, .7, true);
	s.Box({-.3, -.7, .42}, {.3, .7, .46}, wood, .01);
	for (double y : {-.68, .68}) s.Box({-.3, y - .02, .46}, {.3, y + .02, .78}, wood, .008);
	s.Box({-.02, -.66, .46}, {.02, .66, .86}, wood, .008);
	for (double x : {-.16, .16}) for (double y = -.62; y < .62; y += .05) { if (r.Chance(.08)) continue; constexpr uint32_t ALL[] = {0xB8473A, 0x3F6F9E, 0x4E7F5A, 0xD9A441, 0x7A5AA0, 0xE3D6BE}; s.Box({x - .09, y - .02, .46}, {x + .09, y + .02, .46 + r.In(.2, .28)}, Vary(Made(Surface::Cloth, ALL[r.Below(6)], .7), r, .12), .004); }
	for (double x : {-.26, .26}) for (double y : {-.62, .62}) { s.Box({x - .025, y - .025, .16}, {x + .025, y + .025, .42}, DarkOak, .006); s.Bar({x - .015, y, .09}, {x + .015, y, .09}, .09, .09, 14, Iron); }
}

/** A round table with two chairs, for the pavement. */
void CafeSet(Shape &s)
{
	const Paint top = Made(Surface::Stone, 0xF1ECE0, .4), chair = Made(Surface::Metal, 0xFFFFFF, .5, true);
	s.Lathe({0, 0, 0}, {{0, 0}, {.20, 0}, {.20, .02}, {.03, .05}, {.03, .70}, {.10, .72}, {0, .725}}, 14, Iron);
	s.Lathe({0, 0, .72}, {{0, 0}, {.32, 0}, {.335, .012}, {.32, .03}, {0, .03}}, 22, top);
	for (double k : {-1.0, 1.0}) {
		const Placed placed(s, s.at.Moved({0, k * .62, 0}).Turned(k > 0 ? -Pi / 2 : Pi / 2));
		s.Lathe({0, 0, .43}, {{0, 0}, {.19, 0}, {.20, .015}, {.19, .03}, {0, .03}}, 16, chair);
		for (double x : {-.13, .13}) for (double y : {-.13, .13}) s.Bar({x, y, .43}, {x * 1.35, y * 1.35, 0}, .011, .011, 6, chair);
		const V3 back[] = {{-.17, -.14, .45}, {-.23, -.17, .72}, {-.25, 0, .88}, {-.23, .17, .72}, {-.17, .14, .45}};
		s.Tube(back, .012, .012, 6, chair);
		s.Bar({-.175, 0, .45}, {-.25, 0, .88}, .009, .009, 6, chair);
	}
	for (double k : {-1.0, 1.0}) { s.Lathe({k * .08, k * .14, .75}, {{0, 0}, {.05, 0}, {.055, .008}, {.03, .012}, {.032, .05}, {.028, .05}, {0, .04}}, 12, White); }
	s.Lathe({.05, -.02, .75}, {{0, 0}, {.03, 0}, {.035, .06}, {.015, .09}, {0, .09}}, 10, Glass); Bloom(s, {.05, -.02, .88}, {0, 0, 1}, .04, Made(Surface::Leaf, 0xE4572E, .6));
}

/** A folding board with drawings in chalk: a cup and a cake. */
void MenuBoard(Shape &s)
{
	const Paint wood = Made(Surface::Wood, 0xFFFFFF, .7, true), slate = Made(Surface::Plain, 0x2F3A38, .9), chalk = Made(Surface::Plain, 0xF4F0E4, .9);
	for (double k : {-1.0, 1.0}) {
		const Placed placed(s, s.at.Turned(k > 0 ? 0 : Pi).Moved({.20, 0, 0}).Tipped(-.20));
		s.Box({-.02, -.29, .04}, {.0, .29, .92}, slate, 0);
		for (double y : {-.29, .29}) s.Box({-.025, y - .025, 0}, {.012, y + .025, .95}, wood, .005);
		for (double z : {.06, .93}) s.Box({-.025, -.265, z - .025}, {.011, .265, z + .025}, wood, .005);
		const V3 cup[] = {{0, -.13, .72}, {0, -.10, .56}, {0, .06, .56}, {0, .09, .72}, {0, -.13, .72}}, ear[] = {{0, .08, .69}, {0, .15, .66}, {0, .07, .60}}, cake[] = {{0, -.12, .20}, {0, -.12, .32}, {0, .12, .40}, {0, .12, .20}, {0, -.12, .20}}, cream[] = {{0, -.12, .27}, {0, .12, .30}};
		for (std::span<const V3> line : {std::span<const V3>(cup), std::span<const V3>(ear), std::span<const V3>(cake), std::span<const V3>(cream)}) for (size_t i = 0; i + 1 < line.size(); i++) s.Bar(line[i], line[i + 1], .007, .007, 5, chalk);
	}
}

void Grill(Shape &s)
{
	const Paint pot = Made(Surface::Metal, 0xB23A32, .35);
	for (int i = 0; i < 3; i++) { const double a = 2 * Pi * i / 3; s.Bar({.12 * std::cos(a), .12 * std::sin(a), .58}, {.27 * std::cos(a), .27 * std::sin(a), 0}, .013, .013, 6, Iron); }
	s.Lathe({0, 0, .5}, {{0, 0}, {.14, .02}, {.24, .10}, {.285, .23}, {.29, .24}, {.27, .24}, {0, .20}}, 20, pot);
	for (int i = -4; i <= 4; i++) { const double y = i * .055, x = std::sqrt(.26 * .26 - y * y); s.Bar({-x, y, .745}, {x, y, .745}, .005, .005, 4, Zinc); }
	for (int i = 0; i < 4; i++) { const Placed placed(s, s.at.Moved({-.1 + i % 2 * .2, -.08 + i / 2 * .16, .77}).Turned(i)); s.Blob({}, {.075, .025, .025}, 8, Made(Surface::Plain, 0x9A4A2C, .5)); }
	const Placed placed(s, s.at.Moved({-.30, 0, .78}).Tipped(-1.15)); s.Lathe({0, 0, 0}, {{.29, 0}, {.27, .10}, {.17, .20}, {0, .235}}, 20, pot); s.Bar({0, 0, .235}, {0, 0, .29}, .02, .03, 8, Iron);
}

void Trampoline(Shape &s)
{
	constexpr int N = 24;
	const Paint pad = Made(Surface::Cloth, 0xFFFFFF, .7, true), mat = Made(Surface::Cloth, 0x2C3033, .9);
	auto on = [](double q, int i, double z) { const double a = 2 * Pi * i / N; return V3{q * std::cos(a), q * std::sin(a), z}; };
	for (int i = 0; i < N; i++) {
		s.Tri({0, 0, .62}, on(1.18, i, .66), on(1.18, i + 1, .66), mat); s.Tri({0, 0, .60}, on(1.18, i + 1, .64), on(1.18, i, .64), mat);
		s.Quad(on(1.18, i, .665), on(1.45, i, .69), on(1.45, i + 1, .69), on(1.18, i + 1, .665), pad); s.Quad(on(1.45, i, .69), on(1.45, i, .60), on(1.45, i + 1, .60), on(1.45, i + 1, .69), pad.Times(.9)); s.Quad(on(1.18, i + 1, .64), on(1.45, i + 1, .60), on(1.45, i, .60), on(1.18, i, .64), pad.Times(.5));
	}
	for (int i = 0; i < 6; i++) { const V3 foot = on(1.42, i * 4, 0), top = on(1.46, i * 4, 2.0); s.Bar(foot - V3{0, 0, .2}, top, .022, .022, 7, Zinc); s.Blob(top, {.04, .04, .04}, 8, pad); }
	for (double z : {1.05, 1.5, 1.96}) { std::vector<V3> ring; for (int i = 0; i <= N; i++) ring.push_back(on(1.455, i, z)); s.Tube(ring, z > 1.9 ? .012 : .005, z > 1.9 ? .012 : .005, 4, Iron); }
}

void PaddlingPool(Shape &s)
{
	constexpr uint32_t RINGS[] = {0x3F8FD0, 0xF5F0E2, 0xE8553F};
	for (int k = 0; k < 3; k++) { std::vector<V3> ring; for (int i = 0; i <= 26; i++) { const double a = 2 * Pi * i / 26; ring.push_back({(.92 - k * .015) * std::cos(a), (.92 - k * .015) * std::sin(a), .07 + k * .125}); } s.Tube(ring, .075, .075, 9, Made(Surface::Plain, RINGS[k], .35)); }
	s.Lathe({0, 0, .28}, {{.88, 0}, {0, .001}}, 26, Made(Surface::Glass, 0x5FB9D6, .06));
	s.Blob({.2, .3, .31}, {.10, .07, .05}, 10, Made(Surface::Plain, 0xF3C22E, .4)); s.Blob({.27, .3, .385}, {.045, .04, .045}, 10, Made(Surface::Plain, 0xF3C22E, .4)); s.Blob({.32, .3, .38}, {.025, .02, .01}, 6, Made(Surface::Plain, 0xE8792A, .4));
}

void Sled(Shape &s)
{
	/* Leans against a wall behind it. */
	const Placed placed(s, s.at.Moved({.34, 0, 0}).Tipped(-.28));
	const Paint red = Made(Surface::Wood, 0xB23A32, .5);
	for (double y : {-.19, .19}) { const V3 run[] = {{.0, y, .02}, {.0, y, .85}, {.05, y, 1.0}, {.14, y, 1.05}}; s.Tube(run, .014, .014, 6, Zinc); for (double z : {.2, .75}) s.Bar({0, y, z}, {-.12, y * .85, z}, .014, .014, 6, red); }
	for (double y : {-.15, -.05, .05, .15}) s.Box({-.14, y - .04, .05}, {-.12, y + .04, .95}, red, .005);
}

/** Of clay, for water and oil. */
void ClayJars(Shape &s)
{
	Random r(2239);
	struct { double x, y, k; } all[] = {{0, 0, 1}, {.12, .46, .72}, {.32, .18, .5}, {-.05, -.42, .62}};
	for (const auto &[x, y, k] : all) s.Lathe({x, y, 0}, {{0, 0}, {.13 * k, 0}, {.24 * k, .22 * k}, {.27 * k, .42 * k}, {.21 * k, .64 * k}, {.11 * k, .74 * k}, {.11 * k, .80 * k}, {.15 * k, .84 * k}, {.11 * k, .84 * k}, {0, .70 * k}}, 18, Vary(Made(Surface::Tile, 0xC07A4C, .85), r, .16));
}

/** Low seats with cushions around a carpet, below a cloth on poles. */
void ShadeSeat(Shape &s)
{
	Random r(2243);
	const Paint cloth = Made(Surface::Cloth, 0xFFFFFF, .85, true), pale = Made(Surface::Cloth, 0xF6E9CE, .9);
	constexpr double X = 1.3, Y = 1.5;
	constexpr int NX = 6, NY = 10;
	auto at = [&](int i, int k) { const double u = i * 2.0 / NX - 1, v = k * 2.0 / NY - 1; return V3{u * X, v * Y, 2.25 + .22 * u * v - .16 * (1 - u * u) - .16 * (1 - v * v)}; };
	for (int i = 0; i < NX; i++) for (int k = 0; k < NY; k++) { const Paint &p = k / 2 % 2 ? cloth : pale; s.Quad(at(i, k), at(i + 1, k), at(i + 1, k + 1), at(i, k + 1), p); const V3 d{0, 0, -.015}; s.Quad(at(i, k + 1) + d, at(i + 1, k + 1) + d, at(i + 1, k) + d, at(i, k) + d, p.Times(.75)); }
	for (int i : {0, NX}) for (int k : {0, NY}) { const V3 top = at(i, k); s.Bar({top.x * 1.03, top.y * 1.03, -.4}, top + V3{0, 0, .08}, .032, .026, 7, Pine); }
	s.Box({-1.0, -1.2, -.2}, {1.0, 1.2, .025}, Made(Surface::Cloth, 0xA8392F, .95), .006);
	for (int i = 0; i < 5; i++) s.Box({-.8 + i * .36, -1.0, .02}, {-.66 + i * .36, 1.0, .031}, Made(Surface::Cloth, i % 2 ? 0xE0A63A : 0x2F6B7A, .95), 0);
	constexpr uint32_t ALL[] = {0xE0A63A, 0x2F7F8A, 0xD9604C, 0x7A4A8A, 0xF0E0C0};
	for (int i = 0; i < 5; i++) { s.Box({-1.05, -1.15 + i * .47, .02}, {-.62, -.72 + i * .47, .20}, Vary(Made(Surface::Cloth, ALL[i], .9), r, .1), .06); s.Box({-1.14, -1.13 + i * .47, .18}, {-.98, -.74 + i * .47, .52}, Vary(Made(Surface::Cloth, ALL[(i + 2) % 5], .9), r, .1), .06); }
	s.Lathe({.1, 0, .03}, {{0, 0}, {.26, 0}, {.26, .22}, {.36, .24}, {.36, .27}, {0, .27}}, 18, Brass); s.Lathe({.1, .05, .30}, {{0, 0}, {.06, 0}, {.085, .06}, {.05, .13}, {.02, .17}, {0, .18}}, 12, Zinc);
}

/** 3 m of a wall of dried earth, with a soft top. */
void MudWall(Shape &s)
{
	Random r(2251);
	const Paint mud = Made(Surface::Plaster, 0xFFFFFF, .95, true);
	constexpr int N = 12;
	auto high = [](int i) { return 1.45 + .035 * std::sin(i * 2 * Pi / N * 2) + .02 * std::cos(i * 2 * Pi / N * 3); };
	constexpr double RIM[][2] = {{.21, -.7}, {.17, 0}, {.13, -.10}, {.08, -.03}, {0, 0}, {-.08, -.03}, {-.13, -.10}, {-.17, 0}, {-.21, -.7}};
	auto on = [&](int i, int k) { const double y = -1.5 + 3.0 * i / N; const bool foot = k == 0 || k == 8, low = k == 1 || k == 7; return V3{RIM[k][0], y, foot ? -.7 : low ? .1 : high(i) + RIM[k][1]}; };
	for (int i = 0; i < N; i++) for (int k = 0; k < 8; k++) s.Quad(on(i, k), on(i + 1, k), on(i + 1, k + 1), on(i, k + 1), Vary(mud, r, .03));
	for (int e : {0, N}) for (int k = 1; k < 8; k++) if (e == 0) s.Tri(on(e, 0), on(e, k), on(e, k + 1), mud); else s.Tri(on(e, 0), on(e, k + 1), on(e, k), mud);
}

/** Floor of coloured tiles, as large as a patio. */
void Mosaic(Shape &s)
{
	Random r(2267);
	s.Box({-1.2, -1.5, -.8}, {1.2, 1.5, .03}, Mortar, .01);
	constexpr uint32_t ALL[] = {0x2F7F9A, 0xF4EBD6, 0xE0A63A, 0xC9583C};
	for (int i = 0; i < 8; i++) for (int k = 0; k < 10; k++) { const int edge = std::min({i, k, 7 - i, 9 - k}); const uint32_t c = edge == 0 ? ALL[0] : edge == 1 ? ALL[1] : (i + k) % 2 ? ALL[1] : ALL[(i / 2 + k / 2) % 2 + 2]; s.Box({-1.2 + i * .3 + .006, -1.5 + k * .3 + .006, 0}, {-.9 + i * .3 - .006, -1.2 + k * .3 - .006, .05}, Vary(Made(Surface::Tile, c, .4), r, .10), .005); }
}

/** An old pump with a stone trough, for a corner of the street. */
void WaterPump(Shape &s)
{
	const Paint iron = Made(Surface::Metal, 0xFFFFFF, .5, true);
	s.Lathe({0, 0, -.4}, {{.75, 0}, {.75, .44}, {.70, .47}, {0, .48}}, 8, Limestone);
	s.Lathe({0, 0, .07}, {{.17, 0}, {.17, .12}, {.11, .17}, {.10, 1.05}, {.14, 1.10}, {.14, 1.16}, {.11, 1.2}, {.11, 1.38}, {.06, 1.5}, {.03, 1.56}, {.045, 1.61}, {0, 1.66}}, 14, iron);
	const V3 spout[] = {{.08, 0, .95}, {.24, 0, .97}, {.36, 0, .92}, {.38, 0, .80}}, arm[] = {{-.08, 0, 1.3}, {-.22, 0, 1.36}, {-.36, 0, 1.15}, {-.42, 0, .72}};
	s.Tube(spout, .035, .028, 9, iron); s.Tube(arm, .02, .016, 8, iron); s.Blob({-.42, 0, .70}, {.035, .035, .035}, 8, Brass);
	s.Lathe({.42, 0, .07}, {{0, 0}, {.20, 0}, {.25, .26}, {.21, .26}, {.18, .06}, {0, .06}}, 16, Rubble); s.Lathe({.42, 0, .07}, {{.205, .20}, {0, .201}}, 16, Glass);
}

/** Round bed with a stone rim, 1.6 m wide. */
void FlowerRing(Shape &s)
{
	Random r(2273);
	for (int i = 0; i < 18; i++) { const double a = 2 * Pi * i / 18; const Placed placed(s, s.at.Turned(a).Moved({.80, 0, 0})); s.Box({-.08, -.13, -.3}, {.08, .13, .15 + r.Around(.01)}, Vary(Limestone, r, .1), .025); }
	s.Lathe({0, 0, -.2}, {{.73, 0}, {.73, .27}, {.4, .33}, {0, .36}}, 20, Soil);
	constexpr uint32_t PETALS[] = {0xE4572E, 0xF2C230, 0xF7F2E8, 0xB565C9};
	for (int ring = 0; ring < 4; ring++) { const double q = .64 - ring * .19; const int count = std::max(1, static_cast<int>(q * 26)); for (int i = 0; i < count; i++) { const double a = 2 * Pi * i / count + ring; const V3 foot{q * std::cos(a), q * std::sin(a), .08 + ring * .03}, top = foot + V3{r.Around(.03), r.Around(.03), r.In(.2, .28) + ring * .06}; s.Bar(foot, top, .006, .005, 4, Green, false); Tuft(s, foot, 4, .16, .04, 1.2, Green, r); Bloom(s, top, Norm({r.Around(.4), r.Around(.4), 1}), .06, Vary(Made(Surface::Leaf, PETALS[ring], .6), r, .1)); } }
}

/** On a slim post, with a face on both sides. */
void StreetClock(Shape &s)
{
	s.Lathe({0, 0, -.2}, {{.24, 0}, {.24, .28}, {.17, .36}, {.15, .75}, {.11, .82}, {.075, .95}, {.06, 2.9}, {.10, 2.96}, {.10, 3.04}, {.05, 3.1}, {.05, 3.25}}, 16, Iron);
	s.Bar({-.13, 0, 3.52}, {.13, 0, 3.52}, .56, .56, 36, Iron);
	for (int k = 0; k < 2; k++) {
		const Frame face = s.at.Turned(k * Pi).Moved({.12, 0, 3.52});
		{ const Placed placed(s, face); MakeStation(s, piece::WALL_CLOCK); }
		{ const Placed placed(s, face.Moved({.14, 0, 0}).Rolled(-5.3)); MakeStation(s, piece::HAND_HOUR); }
		{ const Placed placed(s, face.Moved({.16, 0, 0}).Rolled(-1.05)); MakeStation(s, piece::HAND_MINUTE); }
	}
	s.Lathe({0, 0, 4.04}, {{.07, 0}, {.05, .06}, {.075, .13}, {.045, .20}, {0, .24}}, 12, Brass);
	for (double k : {-1.0, 1.0}) { const V3 curl[] = {{0, k * .06, 2.62}, {0, k * .20, 2.70}, {0, k * .24, 2.86}, {0, k * .12, 2.94}}; s.Tube(curl, .018, .014, 8, Iron); }
}

/** Trough of pale stone with a clipped hedge and a line of flowers, 1.6 m along y. */
void BoxPlanter(Shape &s)
{
	Random r(2311);
	const Paint stone = Made(Surface::Stone, 0xE4DED2, .8), foot = Iron;
	s.Box({-.24, -.72, -.1}, {.24, .72, .07}, foot, .01);
	s.Box({-.31, -.80, .07}, {.31, .80, .50}, stone, .03);
	s.Box({-.26, -.75, .45}, {.26, .75, .515}, Soil, .01);
	s.Box({-.19, -.66, .50}, {.13, .66, .92}, DeepGreen.Times(.7), .05);
	for (int i = 0; i < 620; i++) { // The hedge: leaves on its sides and its top.
		const double pick = r.Unit(), y = r.In(-.68, .68), z = r.In(.55, .96);
		const V3 out = pick < .4 ? V3{0, 0, 1} : pick < .62 ? V3{1, 0, .3} : pick < .84 ? V3{-1, 0, .3} : V3{0, y < 0 ? -1. : 1., .3};
		const V3 at = pick < .4 ? V3{r.In(-.20, .14), y, .93} : pick < .62 ? V3{.13, y, z} : pick < .84 ? V3{-.19, y, z} : V3{r.In(-.18, .12), y < 0 ? -.66 : .66, z};
		Leaf(s, at, Norm(out + Around(r, .4) * .9), {0, 0, 1}, r.In(.06, .10), .045, Vary(i % 3 ? Green : DeepGreen, r, .16));
	}
	const Paint petals[] = {Made(Surface::Leaf, 0xF7F2E8, .6), Made(Surface::Leaf, 0xE4572E, .6)};
	for (int i = 0; i < 17; i++) { const V3 at{.20 + r.Around(.03), -.68 + i * .085, .51}; Tuft(s, at, 6, .10, .03, 1, Green, r); Bloom(s, at + V3{.02, r.Around(.02), r.In(.10, .15)}, Norm({.6, r.Around(.3), 1}), .05, Vary(petals[i % 5 == 2], r, .08)); }
}

/** Half a barrel full of flowers. */
void FlowerTub(Shape &s)
{
	Random r(2317);
	constexpr int N = 16;
	for (int i = 0; i < N; i++) { const Placed placed(s, s.at.Turned(2 * Pi * i / N)); s.Beam({.27, 0, -.06}, {.325, 0, .42}, {0, 1, 0}, .125, .03, Vary(Oak, r, .12), .006); }
	for (double z : {.08, .32}) s.Lathe({0, 0, z}, {{.292 + z * .11, 0}, {.318 + z * .11, 0}, {.323 + z * .11, .045}, {.30 + z * .11, .045}}, 24, Iron);
	s.Lathe({0, 0, .33}, {{.31, 0}, {.2, .05}, {0, .06}}, 18, Soil);
	constexpr uint32_t PETALS[] = {0xE4572E, 0xF2C230, 0xF7F2E8, 0xB565C9, 0xF08BAA};
	for (int i = 0; i < 26; i++) {
		const double a = i * 2.4, q = .055 * std::sqrt(i + .3);
		const V3 at{q * std::cos(a), q * std::sin(a), .37};
		Tuft(s, at, 9, .20, .045, i < 12 ? 1.6 : .7, i % 3 ? Green : DeepGreen, r);
		const Paint petals = Made(Surface::Leaf, PETALS[i % 5], .6);
		for (int k = 0; k < 4; k++) { const V3 top = at + V3{r.Around(.09) + .25 * q * std::cos(a), r.Around(.09) + .25 * q * std::sin(a), r.In(.12, .32) - .25 * q}; s.Bar(at, top, .005, .004, 4, Green, false); Bloom(s, top, Norm({std::cos(a) * q * 2, std::sin(a) * q * 2, 1}), r.In(.045, .065), Vary(petals, r, .1)); }
	}
}

/** Three cans on a low stand at the side of the road, for who fetches the milk. */
void MilkCans(Shape &s)
{
	Random r(2323);
	for (int i = 0; i < 4; i++) s.Box({-.27 + i * .137, -.72, .30}, {-.143 + i * .137, .72, .335}, Vary(Pine, r, .12), .006);
	for (double y : {-.6, .6}) { s.Box({-.25, y - .04, .23}, {.26, y + .04, .30}, DarkOak, .008); for (double x : {-.20, .21}) s.Box({x - .035, y - .035, -.1}, {x + .035, y + .035, .23}, DarkOak, .008); }
	for (int i = 0; i < 3; i++) {
		const V3 at{r.Around(.05), -.42 + i * .42, .335};
		const Paint tin = Vary(Zinc.Times(1.25), r, .08);
		s.Lathe(at, {{.13, 0}, {.145, .015}, {.145, .34}, {.135, .40}, {.075, .47}, {.075, .53}, {.095, .54}, {.095, .575}, {.05, .60}, {0, .605}}, 20, tin);
		for (double k : {-1.0, 1.0}) { const V3 grip[] = {at + V3{0, k * .13, .37}, at + V3{0, k * .185, .43}, at + V3{0, k * .16, .50}, at + V3{0, k * .08, .50}}; s.Tube(grip, .010, .010, 7, tin); }
	}
}

/** Two posts and a small roof over the news of the village. It is read from the side of x. */
void NoticeBoard(Shape &s)
{
	Random r(2329);
	for (double k : {-1.0, 1.0}) s.Box({-.05, k * .62 - .05, -.35}, {.05, k * .62 + .05, 1.98}, Oak, .01);
	Boards(s, 0, .57, .92, 1.80, .15, Pine, r);
	for (double z : {.90, 1.80}) s.Box({-.035, -.60, z - .04}, {.04, .60, z + .04}, Oak, .008);
	for (double k : {-1.0, 1.0}) for (int i = 0; i < 9; i++) for (int row = 0; row < 3; row++) { const double y = -.76 + i * .17; s.Beam({k * (.02 + row * .10), y + .083, 2.22 - row * .075}, {k * (.16 + row * .10), y + .083, 2.115 - row * .075}, {0, 1, 0}, .158, .022, Vary(Clay, r, .12), .005); }
	s.Box({-.30, -.70, 1.96}, {.30, .70, 1.985}, DarkOak, .005);
	constexpr uint32_t PAPER[] = {0xFBF6EA, 0xF6E3A8, 0xBFD8E0, 0xF2C6B8, 0xFBF6EA, 0xE4EBCF};
	for (int i = 0; i < 6; i++) {
		const double y = -.40 + i % 3 * .38 + r.Around(.03), z = 1.20 + i / 3 * .36 + r.Around(.02), w = r.In(.10, .14), h = r.In(.12, .15);
		s.Box({.012, y - w, z - h}, {.018, y + w, z + h}, Made(Surface::Plain, PAPER[i], .9), 0);
		s.Box({.018, y - w * .75, z + h * .45}, {.0195, y + w * .75, z + h * .75}, Made(Surface::Plain, i % 2 ? 0x9C4438 : 0x3F5A73, .9), 0);
		for (int k = 0; k < 4; k++) s.Box({.018, y - w * .75, z + h * (.2 - k * .27)}, {.019, y + w * r.In(.2, .75), z + h * (.25 - k * .27)}, Made(Surface::Plain, 0x6B6660, .9), 0);
		s.Blob({.022, y, z + h * .88}, {.012, .012, .012}, 6, Brass);
	}
	for (double k : {-1.0, 1.0}) Tuft(s, {.02, k * .62, -.02}, 9, .22, .03, 1.5, Green, r);
}

/** Baskets full of flowers on both sides of a post, along the street. */
void FlowerBaskets(Shape &s)
{
	Random r(2333);
	s.Lathe({0, 0, -.05}, {{.075, 0}, {.085, .02}, {.085, .08}, {.075, .10}}, 14, Iron);
	constexpr uint32_t PETALS[] = {0xE4572E, 0xF7F2E8, 0xB565C9, 0xF08BAA, 0xF2C230};
	for (double k : {-1.0, 1.0}) {
		const V3 bar[] = {{0, k * .06, .0}, {0, k * .25, .05}, {0, k * .44, .04}, {0, k * .50, -.03}}, brace[] = {{0, k * .06, -.16}, {0, k * .16, -.12}, {0, k * .24, .0}, {0, k * .26, .045}};
		s.Tube(bar, .013, .010, 8, Iron); s.Tube(brace, .009, .009, 7, Iron);
		const V3 hook{0, k * .44, .035}, low{0, k * .44, -.34};
		for (int i = 0; i < 3; i++) { const double a = i * 2 * Pi / 3; s.Bar(hook, low + V3{.17 * std::cos(a), .17 * std::sin(a), 0}, .004, .004, 4, Iron, false); }
		s.Lathe(low + V3{0, 0, -.16}, {{0, 0}, {.09, .015}, {.155, .07}, {.18, .16}, {.165, .16}, {0, .15}}, 18, Pine.Times(.62));
		for (int i = 0; i < 26; i++) {
			const double a = i * 2.4, q = .034 * std::sqrt(i + .3);
			const V3 out{std::cos(a), std::sin(a), 0}, at = low + out * q + V3{0, 0, -.01};
			const bool edge = i > 13;
			Tuft(s, at, 7, .15, .04, edge ? .5 : 1.5, i % 3 ? Green : DeepGreen, r);
			/* Those at the edge hang down. */
			const Paint petals = Made(Surface::Leaf, PETALS[(i + (k > 0 ? 2 : 0)) % 5], .6);
			for (int n = 0; n < 3; n++) { const double fall = edge ? r.In(-.20, .10) : r.In(.08, .19); const V3 tip = at + out * (edge ? r.In(.05, .11) : r.In(0, .05)) + V3{r.Around(.03), r.Around(.03), fall}; Leaf(s, tip, Norm(out + V3{0, 0, fall * 3}), {0, 0, 1}, .07, .04, Vary(Green, r, .15)); Bloom(s, tip, Norm(out * (edge ? 1.0 : .4) + V3{0, 0, .7}), r.In(.04, .058), Vary(petals, r, .1)); }
		}
	}
}

/** Bars across on a thin mast of 2.1 m. */
void RoofAerial(Shape &s)
{
	s.Bar({0, 0, -.1}, {0, 0, 2.1}, .028, .024, 8, Zinc);
	s.Bar({-.45, 0, 1.95}, {.62, 0, 1.95}, .018, .018, 6, Zinc);
	for (int i = 0; i < 8; i++) { const double x = -.42 + i * .145, half = .36 - i * .024; s.Bar({x, -half, 1.95}, {x, half, 1.95}, .012, .012, 5, Zinc); }
	for (double z : {1.80, 1.88, 2.02, 2.10}) s.Bar({-.45, -.30, z}, {-.45, .30, z}, .011, .011, 5, Zinc);
	s.Bar({-.45, 0, 1.78}, {-.45, 0, 2.12}, .015, .015, 5, Zinc);
	s.Bar({0, 0, 1.45}, {.30, 0, 1.45}, .016, .016, 6, Zinc);
	for (double x : {.12, .28}) s.Bar({x, -.42, 1.45}, {x, .42, 1.45}, .012, .012, 5, Zinc);
}

/** A bowl of .66 m that looks up along x, on an arm from the chimney. */
void RoofDish(Shape &s)
{
	const Paint bowl = Made(Surface::Plain, 0xE9E6DE, .6);
	s.Bar({-.12, 0, -.12}, {.26, 0, -.12}, .02, .02, 8, Zinc); s.Bar({.26, 0, -.14}, {.26, 0, .06}, .02, .02, 8, Zinc);
	const Placed placed(s, s.at.Moved({.28, 0, .06}).Tipped(-.45));
	constexpr int N = 24, RINGS = 4;
	const auto at = [](int ring, int i, double back) { const double q = .33 * ring / RINGS, a = 2 * Pi * i / N; return V3{q * q * .85 - back, q * std::cos(a), q * std::sin(a)}; };
	for (int ring = 0; ring < RINGS; ring++) for (int i = 0; i < N; i++) {
		s.Quad(at(ring, i, 0), at(ring + 1, i, 0), at(ring + 1, i + 1, 0), at(ring, i + 1, 0), bowl);
		s.Quad(at(ring, i + 1, .012), at(ring + 1, i + 1, .012), at(ring + 1, i, .012), at(ring, i, .012), bowl);
	}
	for (int i = 0; i < N; i++) s.Quad(at(RINGS, i, 0), at(RINGS, i, .012), at(RINGS, i + 1, .012), at(RINGS, i + 1, 0), bowl);
	const V3 arm[] = {{.09, 0, -.32}, {.24, 0, -.20}, {.34, 0, -.04}};
	s.Tube(arm, .010, .010, 7, Zinc);
	s.Bar({.29, 0, -.01}, {.40, 0, -.03}, .035, .03, 10, White);
}

} // namespace

void MakeYard(Shape &s, int index)
{
	switch (index) {
		case piece::GARDEN_SHED: Shed(s); break;
		case piece::GLASS_HOUSE: Greenhouse(s); break;
		case piece::VEGETABLES: VegetableBed(s, 0); break;
		case piece::BEANS: VegetableBed(s, 1); break;
		case piece::PLANK_FENCE: Planks(s); break;
		case piece::GARDEN_WALL: GardenWall(s); break;
		case piece::STONE_PATH: Flags(s); break;
		case piece::PATIO: Patio(s); break;
		case piece::WALL_FRUIT: OnWall(s, false); break;
		case piece::WALL_ROSES: OnWall(s, true); break;
		case piece::COMPOST: Compost(s); break;
		case piece::BIRD_TABLE: BirdTable(s); break;
		case piece::TREE_GRATE: TreeGrate(s); break;
		case piece::LITTER: Bin(s); break;
		case piece::BIKE_STAND: BikeStand(s); break;
		case piece::AWNING_PLAIN: AwningPlain(s); break;
		case piece::AWNING_ROUND: AwningRound(s); break;
		case piece::AWNING_BOARD: AwningBoard(s); break;
		case piece::HEDGE_LONG: Row(s, piece::HEDGE, 4, 1.5); break;
		case piece::PICKETS_LONG: Row(s, piece::PICKETS, 4, 1.5); break;
		case piece::PLANK_LONG: Row(s, piece::PLANK_FENCE, 4, 1.5); break;
		case piece::WALL_LONG: Row(s, piece::GARDEN_WALL, 4, 1.5); break;
		case piece::BORDER: Border(s); break;
		case piece::SHUTTERS_BOX: MakeFitting(s, piece::SHUTTERS); MakeFitting(s, piece::FLOWER_BOX); break;
		case piece::SHOP_FLOWERS: case piece::SHOP_HATS: case piece::SHOP_BOOKS: case piece::SHOP_TOYS: ShopWindow(s, index - piece::SHOP_FLOWERS + 1); break;
		case piece::FLOWER_STAND: FlowerStand(s); break;
		case piece::BOOK_CART: BookCart(s); break;
		case piece::CAFE_SET: CafeSet(s); break;
		case piece::MENU_BOARD: MenuBoard(s); break;
		case piece::GRILL: Grill(s); break;
		case piece::TRAMPOLINE: Trampoline(s); break;
		case piece::PADDLING_POOL: PaddlingPool(s); break;
		case piece::SLED: Sled(s); break;
		case piece::CLAY_JARS: ClayJars(s); break;
		case piece::SHADE_SEAT: ShadeSeat(s); break;
		case piece::MUD_WALL: MudWall(s); break;
		case piece::MOSAIC: Mosaic(s); break;
		case piece::WATER_PUMP: WaterPump(s); break;
		case piece::FLOWER_RING: FlowerRing(s); break;
		case piece::STREET_CLOCK: StreetClock(s); break;
		case piece::BOX_PLANTER: BoxPlanter(s); break;
		case piece::FLOWER_TUB: FlowerTub(s); break;
		case piece::MILK_CANS: MilkCans(s); break;
		case piece::NOTICE_BOARD: NoticeBoard(s); break;
		case piece::FLOWER_BASKETS: FlowerBaskets(s); break;
		case piece::ROOF_AERIAL: RoofAerial(s); break;
		case piece::ROOF_DISH: RoofDish(s); break;
		default: break;
	}
}

} // namespace rv::art
