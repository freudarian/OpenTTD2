// Riverfold: models for mines of gold and gems, water, fruit and rubber.
#include "kit.h"
#include "rvart/industry.h"

namespace rv::art {

namespace {

using namespace colour;

const Paint Steel = Made(Surface::Metal, 0xFFFFFF, .5, true), Boards = Made(Surface::Wood, 0xFFFFFF, .75, true), Water = Made(Surface::Glass, 0xFFFFFF, .05, true), Foam = Made(Surface::Glass, 0xE6F4F6, .2), Orange = Made(Surface::Plain, 0xF08A24, .45), Latex = Made(Surface::Cloth, 0xE9DDBE, .6);

void Pond(Shape &s)
{
	/* 14 x 10 m, with stones around it. The water lies at z = .38, so the land needs no hole. */
	Random r(8910);
	constexpr int N = 72, ROWS = 6;
	auto edge = [](double t) { const double c = std::cos(t), q = std::sin(t), k = 1 + .05 * std::sin(t * 3 + 1) + .03 * std::sin(t * 5); return V3{6.1 * c * k, 4.2 * q * k, 0}; };
	for (int row = 0; row < ROWS; row++) for (int i = 0; i < N; i++) {
		auto at = [&](int q, int n) { const double t = 2 * Pi * n / N; const V3 e = edge(t) * (static_cast<double>(q) / ROWS); return e + V3{0, 0, .38 + .012 * std::sin(e.x * 2.1 + e.y) * std::sin(e.y * 2.6)}; };
		const V3 a = at(row, i), b = at(row + 1, i), c = at(row + 1, i + 1), d = at(row, i + 1);
		const Paint p = Water.Times(row == ROWS - 1 ? 1.25 : 1 - .06 * (ROWS - 1 - row));
		s.Tri(a, b, c, p);
		if (row > 0) s.Tri(a, c, d, p);
	}
	for (int ring = 0; ring < 2; ring++) for (double t = 0; t < 2 * Pi - .04;) {
		const double wide = r.In(.09, .15), mid = t + wide / 2, size = r.In(.85, 1.15), up = r.In(.42, .66) - ring * .22;
		const V3 e = edge(mid), way = Norm(edge(mid + .02) - edge(mid - .02)), out{way.y, -way.x, 0};
		Frame f;
		f.o = e + out * (ring * .50 + .05);
		f.x = out; f.y = way;
		const Placed placed(s, Frame{s.at.At(f.o), s.at.Way(f.x), s.at.Way(f.y), s.at.Way(f.z)});
		const double along = Len(edge(t + wide) - edge(t)) * .52;
		s.Box({-.34 * size, -along, -.5}, {.34 * size, along, up}, Vary(r.Chance(.2) ? Limestone.Times(.9) : Rubble, r, .13), .10);
		t += wide;
	}
	/* Reeds, water lilies, and pans that people left. */
	for (int i = 0; i < 70; i++) { const double t = r.In(.4, 1.3), q = r.In(.80, .95), size = r.In(.6, 1.3), a = r.In(0, 6); Leaf(s, edge(t) * q + V3{0, 0, .33}, Norm(V3{r.Around(.2), r.Around(.2), 1}), {std::cos(a), std::sin(a), 0}, size, .045, Vary(Green, r, .2)); }
	for (int i = 0; i < 9; i++) { const double t = r.In(.3, 1.9), q = r.In(.45, .75), size = r.In(.16, .28); const V3 p = edge(t) * q + V3{0, 0, .40 + i * .002}; s.Bar(p, p + V3{0, 0, .012}, size, size, 14, Vary(DeepGreen.Times(1.3), r, .15)); if (i % 3 == 0) Bloom(s, p + V3{0, 0, .05}, {0, 0, 1}, .13, Made(Surface::Leaf, 0xF6D9E2, .6)); }
	for (int i = 0; i < 2; i++) { const V3 p = edge(4.4 + i * .5) * 1.17 + V3{0, 0, .02}; s.Lathe(p, {{.16, 0}, {.36, .10}, {.38, .11}, {.36, .13}, {.15, .04}, {0, .04}}, 20, Zinc); for (int k = 0; k < 6; k++) { const double a = r.In(0, 6), q = r.In(0, .12), size = r.In(.02, .035); s.Blob(p + V3{q * std::cos(a), q * std::sin(a), .05}, {size, size, size}, 6, Brass); } }
}

void WheelStand(Shape &s)
{
	/* Stands for a wheel that turns around x at (0, .4, 2.55), and a channel along y that lets water fall on it. */
	Random r(8920);
	for (double x : {-.75, .75}) {
		for (double y : {-.85, 1.65}) s.Beam({x, y, -.2}, {x, .4, 2.62}, {1, 0, 0}, .16, .20, Vary(Oak, r, .1), .02);
		s.Beam({x, -.35, 1.2}, {x, 1.15, 1.2}, {1, 0, 0}, .10, .14, Vary(Oak, r, .1), .015);
		s.Box({x - .12, .22, 2.45}, {x + .12, .58, 2.75}, Iron, .02);
	}
	/* Channel at z = 4.85, from y = -5.2 to .1. */
	for (int i = 0; i < 3; i++) s.Box({-.42 + i * .285, -5.3, 4.80}, {-.15 + i * .285, .10, 4.87}, Vary(Pine, r, .1), .008);
	for (double k : {-1.0, 1.0}) s.Box({k * .45 - .04, -5.3, 4.80}, {k * .45 + .04, .10, 5.22}, Vary(Pine, r, .1), .01);
	s.Box({-.40, -5.25, 4.95}, {.40, .06, 5.05}, Made(Surface::Glass, 0x7FBFCC, .05), .005);
	for (double y : {-4.9, -2.9, -1.3}) {
		for (double k : {-1.0, 1.0}) s.Beam({k * .85, y, -.3}, {k * .42, y, 4.80}, {0, 1, 0}, .14, .14, Vary(Oak, r, .12), .015);
		s.Box({-.62, y - .08, 4.64}, {.62, y + .08, 4.81}, Vary(Oak, r, .1), .012);
		s.Beam({-.75, y + .08, 1.0}, {.52, y + .08, 4.2}, {0, 1, 0}, .05, .12, Vary(Pine, r, .12), .008);
	}
	/* Falling water. */
	const V3 fall[] = {{0, .04, 5.0}, {0, .22, 4.96}, {0, .34, 4.84}, {0, .40, 4.68}};
	for (int i = 0; i < 3; i++) s.Beam(fall[i], fall[i + 1], {1, 0, 0}, .66, .05, Foam, .01);
	/* The box where the water comes from. */
	s.Box({-.7, -6.2, 4.7}, {.7, -5.25, 5.6}, Boards, .03);
	for (double k : {-.6, .6}) s.Bar({k, -5.75, -.3}, {k, -5.75, 4.72}, .10, .09, 8, Oak);
	s.Bar({0, -5.75, -.2}, {0, -5.75, 4.72}, .10, .10, 10, Iron);
}

void WaterWheel(Shape &s)
{
	/* Turns around x. 4 m across. */
	Random r(8930);
	constexpr int N = 16;
	for (double x : {-.48, .48}) {
		std::vector<V3> rim, inner;
		for (int i = 0; i <= 32; i++) { const double t = Pi * i / 16; rim.push_back({x, 2.0 * std::cos(t), 2.0 * std::sin(t)}); inner.push_back({x, 1.62 * std::cos(t), 1.62 * std::sin(t)}); }
		for (int i = 0; i < 32; i++) s.Beam(Mix(inner[i], rim[i], .5), Mix(inner[i + 1], rim[i + 1], .5), {1, 0, 0}, .07, .40, Vary(Oak, r, .08), .008);
		for (int i = 0; i < 8; i++) { const double t = 2 * Pi * (i + .5) / 8; s.Beam({x, .12 * std::cos(t), .12 * std::sin(t)}, {x, 1.66 * std::cos(t), 1.66 * std::sin(t)}, {1, 0, 0}, .08, .12, Vary(Pine, r, .1), .01); }
	}
	for (int i = 0; i < N; i++) {
		const double t = 2 * Pi * i / N;
		const V3 a{0, 1.62 * std::cos(t), 1.62 * std::sin(t)}, b{0, 2.02 * std::cos(t + .14), 2.02 * std::sin(t + .14)};
		s.Beam(a, b, {1, 0, 0}, .92, .04, Vary(Pine.Times(.85), r, .1), .006);
	}
	s.Bar({-1.0, 0, 0}, {1.0, 0, 0}, .13, .13, 14, DarkOak);
	for (double x : {-.5, .5}) s.Bar({x - .06, 0, 0}, {x + .06, 0, 0}, .24, .24, 16, Steel);
}

void Watchtower(Shape &s)
{
	/* 5 x 5 m and 11 m high: a lookout on four legs, with a bell. x is its front. */
	Random r(8940);
	auto leg = [](double x, double y, double z) { const double k = 1.95 - z * .085; return V3{x * k, y * k, z}; };
	for (double x : {-1.0, 1.0}) for (double y : {-1.0, 1.0}) { s.Beam(leg(x, y, -.6), leg(x, y, 7.0), {1, 0, 0}, .20, .20, Vary(Oak, r, .1), .02); s.Box(leg(x, y, 0) + V3{-.32, -.32, -.8}, leg(x, y, 0) + V3{.32, .32, .22}, Rubble, .04); }
	for (int side = 0; side < 4; side++) {
		const Placed placed(s, s.at.Turned(side * Pi / 2));
		for (int i = 0; i < 2; i++) { const double z0 = .6 + i * 3.1, z1 = z0 + 3.0; for (double k : {-1.0, 1.0}) s.Beam(leg(1, -k, z0) + V3{.04 * k, 0, 0}, leg(1, k, z1) + V3{.04 * k, 0, 0}, {1, 0, 0}, .07, .15, Vary(Pine, r, .12), .01); s.Beam(leg(1, -1, z1), leg(1, 1, z1), {1, 0, 0}, .12, .18, Vary(Oak, r, .1), .012); }
	}
	for (int i = 0; i < 10; i++) s.Box({-2.0 + i * .4, -2.0, 7.0}, {-1.615 + i * .4, 2.0, 7.08}, Vary(Pine, r, .12), .008);
	for (int side = 0; side < 4; side++) {
		const Placed placed(s, s.at.Turned(side * Pi / 2));
		s.Box({1.90, -1.98, 7.9}, {1.99, 1.98, 8.0}, Pine, .012);
		for (int i = 0; i < 8; i++) s.Box({1.92, -1.95 + i * .4875 - .03, 7.06}, {1.97, -1.95 + i * .4875 + .03, 7.92}, Vary(Pine, r, .1), .006);
		/* The cabin. */
		for (int i = 0; i < 8; i++) { const double y = -1.2 + i * .3; const bool open = std::abs(y + .15) < .62; for (int half = 0; half < 2; half++) { if (half == 1 && !open) continue; s.Box({1.17, y + .006, half == 0 ? 7.08 : 9.25}, {1.24, y + .294, half == 0 ? (open ? 8.15 : 9.6) : 9.6}, Vary(Boards, r, .07), .008); } }
		s.Box({1.16, -.72, 8.10}, {1.30, .72, 8.20}, White, .012);
		s.Box({1.16, -.72, 9.20}, {1.28, .72, 9.29}, White, .012);
		s.Box({1.14, 1.12, 7.08}, {1.27, 1.26, 9.65}, White, .012);
	}
	for (int side = 0; side < 4; side++) {
		const Placed placed(s, s.at.Turned(side * Pi / 2));
		TilePlane(s, {1.85, -1.85, 9.45}, {1.85, 1.85, 9.45}, {.06, .06, 10.75}, {.06, -.06, 10.75}, Cover::Pantile, r);
	}
	s.Lathe({0, 0, 10.65}, {{.16, 0}, {.16, .12}, {.05, .2}, {.05, .32}, {0, .36}}, 12, Brass);
	/* Ladder, bell and lamp. */
	for (double y : {-.25, .25}) s.Beam({2.5, y, -.1}, {2.02, y, 7.95}, {0, 1, 0}, .06, .09, Pine, .008);
	for (int i = 0; i < 23; i++) { const double z = .3 + i * .32; s.Bar({2.5 - z * .0596, -.25, z}, {2.5 - z * .0596, .25, z}, .022, .022, 6, Pine, false); }
	s.Bar({1.6, 1.55, 7.05}, {1.6, 1.55, 9.0}, .05, .04, 8, Oak);
	s.Bar({1.6, 1.55, 8.95}, {1.6, 1.15, 8.95}, .03, .03, 6, Oak);
	s.Lathe({1.6, 1.25, 8.42}, {{.20, 0}, {.17, .06}, {.13, .28}, {.07, .40}, {0, .42}}, 16, Brass);
	s.Blob({1.6, 1.25, 8.42}, {.04, .04, .06}, 8, Iron);
	Lantern(s, {0, 0, 9.55}, 1.1);
}

void TownTank(Shape &s)
{
	/* Water tower of a town: 11 m wide and 24 m high. A round tank on eight legs of steel, with a house for the pump below. */
	Random r(8950);
	constexpr double LEG = 13.2, R = 4.7;
	auto leg = [](int i, double z) { const double t = 2 * Pi * (i + .5) / 8, q = 5.0 - z * .075; return V3{q * std::cos(t), q * std::sin(t), z}; };
	for (int i = 0; i < 8; i++) {
		const V3 foot = leg(i, 0);
		s.Box(foot + V3{-.5, -.5, -1.4}, foot + V3{.5, .5, .30}, Limestone, .05);
		s.Bar(leg(i, .2), leg(i, LEG), .20, .17, 12, Steel.Times(.9));
		for (int k = 0; k < 3; k++) {
			const double z0 = .6 + k * 4.2, z1 = z0 + 4.1;
			s.Bar(leg(i, z0), leg(i + 1, z1), .035, .035, 6, Iron, false);
			s.Bar(leg(i + 1, z0), leg(i, z1), .035, .035, 6, Iron, false);
			s.Beam(leg(i, z1), leg(i + 1, z1), {0, 0, 1}, .16, .14, Steel.Times(.9), .012);
		}
	}
	/* The tank: a round bottom, walls with bands, and a roof like a hat. */
	s.Lathe({0, 0, LEG - 1.9}, {{.6, 0}, {2.4, .35}, {3.9, 1.1}, {R, 2.2}, {R, 8.3}, {R + .28, 8.35}, {R + .28, 8.55}, {3.0, 10.35}, {1.1, 11.35}, {.75, 11.4}}, 56, Steel);
	s.Lathe({0, 0, LEG - 1.9 + 8.52}, {{R + .30, 0}, {3.02, 1.86}, {1.1, 2.88}, {.75, 2.92}, {.75, 3.35}, {.95, 3.38}, {.5, 3.75}, {.08, 3.95}, {.06, 4.4}, {0, 4.42}}, 56, Made(Surface::Metal, 0x46708A, .5));
	for (double z : {LEG + .4, LEG + 2.0, LEG + 3.6, LEG + 5.2}) { s.Lathe({0, 0, z}, {{R - .05, 0}, {R + .08, .02}, {R + .08, .20}, {R - .05, .22}}, 56, Steel.Times(.86)); for (int i = 0; i < 56; i++) { const double t = 2 * Pi * i / 56; const V3 p{std::cos(t), std::sin(t), 0}; s.Bar(p * (R + .07) + V3{0, 0, z + .11}, p * (R + .11) + V3{0, 0, z + .11}, .03, .02, 5, Steel); } }
	/* Two waves in blue around it. */
	for (int k = 0; k < 2; k++) { std::vector<V3> wave; for (int i = 0; i <= 160; i++) { const double t = 2 * Pi * i / 160; wave.push_back({(R + .035) * std::cos(t), (R + .035) * std::sin(t), LEG + 2.75 + k * .42 + .16 * std::sin(t * 12)}); } s.Tube(wave, .07, .07, 6, Made(Surface::Metal, k == 0 ? 0x3F7FA6 : 0x7FBFD6, .4)); }
	/* A walk around it with a rail. */
	constexpr int N = 40;
	std::vector<V3> hand, knee;
	for (int i = 0; i <= N; i++) { const double t = 2 * Pi * i / N; const V3 p{std::cos(t), std::sin(t), 0}; hand.push_back(p * 5.38 + V3{0, 0, LEG + 1.05}); knee.push_back(p * 5.38 + V3{0, 0, LEG + .55}); }
	s.Lathe({0, 0, LEG - .08}, {{R - .2, 0}, {5.45, 0}, {5.45, .10}, {R - .2, .10}}, 56, Oak);
	s.Tube(hand, .035, .035, 6, White);
	s.Tube(knee, .022, .022, 6, White);
	for (int i = 0; i < N; i += 2) s.Bar(hand[i] - V3{0, 0, 1.05}, hand[i], .028, .028, 6, White, false);
	/* Pipe in the middle, and a small round house. */
	s.Bar({0, 0, 0}, {0, 0, LEG - 1.8}, .42, .42, 20, Steel.Times(.9));
	constexpr int AROUND = 30;
	for (int row = 0; row < 15; row++) for (int i = 0; i < AROUND; i++) {
		const double t = 2 * Pi * (i + (row % 2) * .5) / AROUND, z = .1 + row * .2, turn = std::remainder(t, 2 * Pi);
		if (std::abs(turn) < .26 && z < 2.3) continue;
		if (std::abs(std::abs(turn) - 1.6) < .22 && z > .95 && z < 2.2) continue;
		const Placed placed(s, s.at.Turned(t));
		s.Box({2.0, -.232, z + .006}, {2.40 + r.Around(.012), .232, z + .194}, Vary(PaleBrick, r, .10), .012);
	}
	s.Lathe({0, 0, -1.2}, {{2.55, 0}, {2.55, 1.32}, {2.45, 1.38}, {0, 1.38}}, 40, Limestone);
	s.Lathe({0, 0, 3.08}, {{2.40, 0}, {2.62, .06}, {2.62, .22}, {.45, 1.1}}, 40, Slate);
	s.Box({2.15, -.55, .16}, {2.28, .55, 2.35}, Made(Surface::Wood, 0x3F7A9A, .6), .02);
	for (int i = 0; i < 4; i++) s.Box({2.27, -.50 + i * .26, .22}, {2.30, -.27 + i * .26, 2.28}, Made(Surface::Wood, 0x4F8AAA, .6), .008);
	s.Blob({2.33, .40, 1.2}, {.04, .04, .04}, 8, Brass);
	s.Box({2.05, -.75, 2.30}, {2.50, .75, 2.52}, Limestone, .02);
	for (double k : {-1.0, 1.0}) { const Placed placed(s, s.at.Turned(k * 1.6)); s.Box({2.18, -.44, .98}, {2.26, .44, 2.30}, White, .012); for (double y : {-.20, .20}) s.Box({2.20, y - .17, 1.06}, {2.275, y + .17, 2.22}, Glass, .004); }
	/* Ladder up one leg with hoops. */
	const V3 a = leg(3, 0), b = leg(3, LEG), away = Norm({a.x, a.y, 0}), along{-away.y, away.x, 0};
	for (double k : {-.2, .2}) s.Bar(a + away * .32 + along * k, b + away * .32 + along * k, .025, .025, 6, Iron);
	for (int i = 0; i < 40; i++) { const V3 p = Mix(a, b, (i + .5) / 40) + away * .32; s.Bar(p - along * .2, p + along * .2, .015, .015, 5, Iron, false); }
	s.Bar({3.4, 1.6, -.4}, {3.4, 1.6, .9}, .09, .09, 10, Made(Surface::Metal, 0xC23B2E, .5)); // Tap for the fire brigade.
	s.Lathe({3.4, 1.6, .85}, {{.13, 0}, {.13, .06}, {.08, .16}, {0, .2}}, 12, Made(Surface::Metal, 0xC23B2E, .5));
	s.Bar({3.4, 1.41, .62}, {3.4, 1.79, .62}, .06, .06, 8, Brass);
}

/* ---- Fruit and rubber. ---- */

void Citrus(Shape &s, bool fruit)
{
	/* Small round tree, 3.4 m high. */
	Random r(8960);
	const Paint bark = Made(Surface::Wood, 0x8A7360, .95);
	const V3 trunk[] = {{0, 0, -.4}, {0, .02, .3}, {.03, 0, .7}, {0, 0, 1.1}};
	Trunk(s, trunk, .15, .11, 4, bark, r);
	std::vector<Lobe> lobes{{{0, 0, 2.45}, {.95, .95, .80}}};
	for (int i = 0; i < 6; i++) { const double a = i * 1.047 + r.Around(.2), z = r.In(1.75, 2.25), size = r.In(.60, .74); lobes.push_back({{.72 * std::cos(a), .72 * std::sin(a), z}, {size, size, size * .85}}); }
	std::vector<V3> forks;
	for (const Lobe &l : lobes) { const V3 to = l.c - V3{0, 0, l.r.z * .3}; Branch(s, trunk[3] - V3{0, 0, .08}, to, .07, .025, .10, 6, bark, r); forks.push_back(to); }
	Foliage(s, lobes, forks, {Made(Surface::Leaf, 0x24582F, .7), Made(Surface::Leaf, 0x3F8A3A, .55), Made(Surface::Leaf, 0x7DB23E, .55), 1.3, 3.2, .15, .08, .30, 20}, bark, r);
	for (int i = 0; i < 90; i++) {
		const Lobe &on = lobes[r.Below(static_cast<int>(lobes.size()))];
		const double a = r.In(0, 2 * Pi), z = r.In(-.8, .7), m = std::sqrt(1 - z * z), size = r.In(.070, .088);
		const V3 p = on.c + V3{on.r.x * m * std::cos(a), on.r.y * m * std::sin(a), on.r.z * z} * 1.06;
		bool inside = false;
		for (const Lobe &q : lobes) { const V3 e = p - q.c; inside |= e.x * e.x / (q.r.x * q.r.x) + e.y * e.y / (q.r.y * q.r.y) + e.z * e.z / (q.r.z * q.r.z) < .9; }
		if (inside) continue;
		if (fruit) s.Blob(p, {size, size, size}, 10, Vary(Orange, r, .10)); else if (i % 2 == 0) Bloom(s, p, Norm(p - on.c), .06, Made(Surface::Leaf, 0xFBF6EA, .6));
	}
	if (fruit) for (int i = 0; i < 6; i++) { const double a = r.In(0, 6.2), q = r.In(.5, 1.3); s.Blob({q * std::cos(a), q * std::sin(a), .06}, {.078, .078, .076}, 10, Vary(Orange, r, .10)); }
}

void FruitBoxes(Shape &s)
{
	/* About 2.6 x 1.8 m: boxes with oranges, lemons and red fruit, a basket, and a ladder that lies beside them. */
	Random r(8970);
	const Paint fruit[] = {Orange, Made(Surface::Plain, 0xF6CF3A, .45), Made(Surface::Plain, 0xD9483A, .45)};
	auto box = [&](V3 at, double turn, int kind) {
		const Placed placed(s, s.at.Moved(at).Turned(turn));
		const Paint wood = Vary(Pine, r, .12);
		s.Box({-.40, -.27, 0}, {.40, .27, .03}, wood, .005);
		for (double k : {-1.0, 1.0}) { for (int i = 0; i < 2; i++) { s.Box({-.40, k * .26 - .012, .04 + i * .13}, {.40, k * .26 + .012, .15 + i * .13}, wood, .005); s.Box({k * .39 - .012, -.246, .04 + i * .13}, {k * .39 + .012, .246, .15 + i * .13}, wood.Times(.92), .005); } for (double q : {-1.0, 1.0}) s.Box({k * .36 - .02, q * .23 - .02, .03}, {k * .36 + .02, q * .23 + .02, .33}, wood.Times(.85), .005); }
		if (kind < 0) return;
		for (int i = 0; i < 5; i++) for (int n = 0; n < 3; n++) { const double size = r.In(.074, .084); s.Blob({-.30 + i * .15 + r.Around(.01), -.16 + n * .16 + r.Around(.01), .25 + r.In(0, .03)}, {size, size, size}, 10, Vary(fruit[kind], r, .09)); }
		for (int i = 0; i < 6; i++) { const double x = r.Around(.22), y = r.Around(.12); s.Blob({x, y, .37}, {.078, .078, .078}, 10, Vary(fruit[kind], r, .09)); }
	};
	for (int i = 0; i < 3; i++) box({-.85, -.30, i * .30}, r.Around(.05), i == 2 ? 0 : -1);
	for (int i = 0; i < 2; i++) box({.02, -.32, i * .30}, r.Around(.05), i == 1 ? 1 : -1);
	box({-.42, .42, 0}, .1, 0);
	box({.88, -.25, 0}, -.15, 2);
	s.Lathe({.62, .50, 0}, {{.22, 0}, {.30, .30}, {.33, .32}, {.29, .33}, {.27, .24}, {0, .24}}, 18, Made(Surface::Wood, 0xB98A52, .9));
	for (int i = 0; i < 12; i++) { const double a = i * 2.4, q = .055 * std::sqrt(i); s.Blob({.62 + q * std::cos(a), .50 + q * std::sin(a), .33 + .06 * (1 - i / 12.0)}, {.076, .076, .076}, 10, Vary(fruit[0], r, .09)); }
	for (double y : {.95, 1.30}) s.Bar({-1.3, y, .05}, {1.4, y, .05}, .035, .03, 6, Pine);
	for (int i = 0; i < 8; i++) s.Bar({-1.1 + i * .33, .95, .05}, {-1.1 + i * .33, 1.30, .05}, .02, .02, 6, Pine, false);
}

void RubberTree(Shape &s)
{
	/* 7.5 m high: a pale straight trunk with a slanted cut around it and a cup. */
	Random r(8980);
	const Paint bark = Made(Surface::Wood, 0xA89C86, .9);
	const V3 trunk[] = {{0, 0, -.4}, {.02, 0, 1.2}, {-.03, .04, 2.6}, {.02, 0, 4.2}};
	Trunk(s, trunk, .20, .13, 5, bark, r);
	std::vector<Lobe> lobes{{{0, 0, 6.3}, {1.25, 1.25, 1.05}}};
	for (int i = 0; i < 6; i++) { const double a = i * 1.047 + r.Around(.25), z = r.In(4.7, 5.8), size = r.In(.72, .95); lobes.push_back({{1.15 * std::cos(a), 1.15 * std::sin(a), z}, {size, size, size * .75}}); }
	std::vector<V3> forks;
	for (const Lobe &l : lobes) { const V3 to = l.c - V3{0, 0, l.r.z * .3}; Branch(s, trunk[3] - V3{0, 0, .1}, to, .09, .03, .15, 6, bark, r); forks.push_back(to); }
	Foliage(s, lobes, forks, {Made(Surface::Leaf, 0x2A6034, .7), Made(Surface::Leaf, 0x4F9440, .55), Made(Surface::Leaf, 0x9CC04A, .55), 4.2, 7.2, .24, .10, .44, 21}, bark, r);
	/* Cuts that go down around the trunk, a small spout, and a cup with milk. */
	for (int k = 0; k < 4; k++) { std::vector<V3> cut; for (int i = 0; i <= 8; i++) { const double t = -1.5 + i * .33; cut.push_back({.200 * std::cos(t), .200 * std::sin(t), 1.72 - i * .055 - k * .09}); } s.Tube(cut, .016, .016, 5, k == 3 ? Latex : Made(Surface::Wood, 0x7A5A42, .9)); }
	s.Bar({.10, .19, .98}, {.10, .19, 1.02}, .02, .02, 6, Iron);
	s.Lathe({.10, .28, .70}, {{.06, 0}, {.10, .16}, {.11, .17}, {.09, .17}, {.08, .11}, {0, .11}}, 14, Made(Surface::Tile, 0xB4573A, .5));
	s.Bar({.10, .28, .81}, {.10, .28, .83}, .082, .082, 14, Latex);
	s.Bar({.10, .20, 1.0}, {.10, .28, .84}, .006, .008, 5, Latex);
}

void RubberSheets(Shape &s)
{
	/* 3.6 m along x: sheets of rubber that dry over poles. */
	Random r(8990);
	for (double x : {-1.75, 1.75}) for (double y : {-.4, .4}) s.Bar({x, y, -.4}, {x, y, 1.75}, .05, .045, 8, Vary(Oak, r, .1));
	for (double y : {-.4, .4}) {
		s.Bar({-1.95, y, 1.68}, {1.95, y, 1.68}, .035, .035, 8, Pine);
		for (int i = 0; i < 6; i++) {
			const double x = -1.38 + i * .55, long0 = r.In(.7, 1.0), long1 = r.In(.5, .8);
			const Paint p = Vary(Latex, r, .08);
			const V3 hang[] = {{x, y - .055, 1.72 - long0}, {x, y - .050, 1.60}, {x, y - .035, 1.71}, {x, y, 1.735}, {x, y + .035, 1.71}, {x, y + .050, 1.60}, {x, y + .055, 1.72 - long1}};
			for (int k = 0; k < 6; k++) s.Beam(hang[k], hang[k + 1], {1, 0, 0}, .48, .016, p, .003);
		}
	}
	s.Lathe({1.2, 1.1, 0}, {{.22, 0}, {.25, .38}, {.27, .40}, {.23, .40}, {.21, .30}, {0, .30}}, 18, Zinc);
	s.Bar({1.2, 1.1, .29}, {1.2, 1.1, .31}, .215, .215, 18, Latex);
}

} // namespace

void MakeWorksWarm(Shape &s, int i)
{
	switch (i) {
		case piece::POND: Pond(s); break;
		case piece::WHEEL_STAND: WheelStand(s); break;
		case piece::WATER_WHEEL: WaterWheel(s); break;
		case piece::WATCHTOWER: Watchtower(s); break;
		case piece::TOWN_TANK: TownTank(s); break;
		case piece::CITRUS: Citrus(s, true); break;
		case piece::CITRUS_GREEN: Citrus(s, false); break;
		case piece::FRUIT_BOXES: FruitBoxes(s); break;
		case piece::RUBBER_TREE: RubberTree(s); break;
		default: RubberSheets(s); break;
	}
}

} // namespace rv::art
