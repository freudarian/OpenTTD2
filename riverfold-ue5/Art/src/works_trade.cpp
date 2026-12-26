// Riverfold: models for ports, building yards, banks and paper.
#include "kit.h"
#include "rvart/industry.h"

namespace rv::art {

namespace {

using namespace colour;

const Paint Steel = Made(Surface::Metal, 0xFFFFFF, .5, true), Black = Made(Surface::Metal, 0x3A3D42, .5), Sand = Made(Surface::Stone, 0xFFFFFF, .85, true), Canvas = Made(Surface::Cloth, 0xFFFFFF, .9, true), Paper = Made(Surface::Cloth, 0xF7F1E2, .8), Yellow = Made(Surface::Metal, 0xE8B23A, .5), Rope = Made(Surface::Cloth, 0xC9A26A, .95), NewBrick = Made(Surface::Brick, 0xC9704C, .9);

/* ---- Port. ---- */

void PortLegs(Shape &s)
{
	/* 10 x 10 m and 9 m high, with room for a train along y between the legs. */
	for (double x : {-1.0, 1.0}) {
		for (double y : {-1.0, 1.0}) {
			s.Beam({x * 4.4, y * 4.2, .75}, {x * 2.5, y * 2.0, 8.2}, {0, 1, 0}, .55, .62, Steel, .03);
			/* Wheels on a rail. */
			s.Box({x * 4.4 - .34, y * 4.2 - .85, .42}, {x * 4.4 + .34, y * 4.2 + .85, .95}, Steel.Times(.85), .05);
			for (double k : {-.48, .48}) s.Bar({x * 4.4 - .16, y * 4.2 + k, .34}, {x * 4.4 + .16, y * 4.2 + k, .34}, .30, .30, 18, Black);
			s.Box({x * 4.4 - .37, y * 4.95 - .10, .30}, {x * 4.4 + .37, y * 4.95 + .10, .80}, Yellow, .03);
		}
		s.Beam({x * 3.88, -3.6, 2.8}, {x * 3.88, 3.6, 2.8}, {0, 0, 1}, .34, .30, Steel, .02);
		s.Beam({x * 3.8, -3.5, 3.0}, {x * 2.75, 2.2, 7.4}, {1, 0, 0}, .16, .20, Steel.Times(.95), .012);
		s.Beam({x * 3.76, 3.5, 3.0}, {x * 2.70, -2.2, 7.4}, {1, 0, 0}, .16, .20, Steel.Times(.95), .012);
		s.Box({x * 4.4 - .8, -5.0, -1.4}, {x * 4.4 + .8, 5.0, -.02}, Limestone.Times(.93), .04);
		s.Box({x * 4.4 - .05, -5.0, -.03}, {x * 4.4 + .05, 5.0, .07}, Zinc, .01);
	}
	for (double y : {-2.0, 2.0}) s.Box({-2.9, y - .25, 7.9}, {2.9, y + .25, 8.5}, Steel, .03);
	for (double x : {-2.45, 2.45}) s.Box({x - .26, -2.4, 7.92}, {x + .26, 2.4, 8.48}, Steel, .03);
	s.Box({-3.2, -2.9, 8.5}, {3.2, 2.9, 8.64}, Black, .02);
	s.Lathe({0, 0, 8.62}, {{1.9, 0}, {1.9, .22}, {1.7, .38}, {0, .38}}, 32, Steel.Times(.85));
	/* Rail around the floor. */
	for (double x : {-3.12, 3.12}) for (int i = 0; i <= 4; i++) s.Bar({x, -2.82 + i * 1.41, 8.6}, {x, -2.82 + i * 1.41, 9.6}, .025, .025, 6, Yellow);
	for (double y : {-2.82, 2.82}) for (int i = 1; i < 4; i++) s.Bar({-3.12 + i * 1.56, y, 8.6}, {-3.12 + i * 1.56, y, 9.6}, .025, .025, 6, Yellow);
	for (double z : {9.12, 9.6}) { const V3 loop[] = {{-3.12, -2.82, z}, {3.12, -2.82, z}, {3.12, 2.82, z}, {-3.12, 2.82, z}}; for (int i = 0; i < 4; i++) s.Bar(loop[i], loop[(i + 1) % 4], .028, .028, 6, Yellow); }
	/* Stairs up one leg. */
	for (int i = 0; i < 24; i++) { const double t = (i + .5) / 24; s.Box({4.75 - 1.75 * t, -3.0 + 4.4 * t - .13, .4 + 7.9 * t}, {5.0 - 1.75 * t + .35, -3.0 + 4.4 * t + .13, .45 + 7.9 * t}, Black, .006); }
	s.Bar({5.25, -3.0, 1.4}, {3.5, 1.4, 9.3}, .025, .025, 6, Yellow);
	for (double k : {-1.0, 1.0}) s.Blob({0, k * 1.0, 7.85}, {.20, .20, .12}, 12, Light);
}

void Bollard(Shape &s)
{
	/* With a rope around it. */
	s.Lathe({0, 0, -.3}, {{.42, 0}, {.42, .34}, {.24, .42}, {.20, .72}, {.24, .84}, {.34, .92}, {.34, 1.0}, {.22, 1.08}, {0, 1.10}}, 20, Iron);
	std::vector<V3> turns;
	for (int i = 0; i <= 44; i++) turns.push_back({.265 * std::cos(i * .45), .265 * std::sin(i * .45), .16 + i * .0062});
	s.Tube(turns, .032, .032, 6, Rope);
	turns.clear();
	for (int i = 0; i <= 26; i++) turns.push_back({.95 + (.38 - i * .007) * std::cos(-2.2 + i * .5), .35 + (.38 - i * .007) * std::sin(-2.2 + i * .5), .035 + i * .0045});
	s.Tube(turns, .032, .032, 6, Rope);
}

void Cargo(Shape &s)
{
	/* About 4.2 x 2.8 x 2.5 m: large boxes, half under a sheet. */
	Random r(8810);
	auto box = [&](V3 low, V3 high) {
		const Paint wood = Vary(Pine, r, .10);
		s.Box(low + V3{.04, .04, .04}, high - V3{.04, .04, .04}, wood, .01);
		for (int side = 0; side < 4; side++) {
			const bool along = side % 2 == 1;
			const double a = along ? low.x + .052 : low.y, b = along ? high.x - .052 : high.y, face = side == 0 ? high.x : side == 1 ? high.y : side == 2 ? low.x : low.y, out = side < 2 ? 1 : -1;
			auto slat = [&](double u0, double u1, double z0, double z1) { const V3 p = along ? V3{u0, face - out * .05, z0} : V3{face - out * .05, u0, z0}, q = along ? V3{u1, face, z1} : V3{face, u1, z1}; s.Box({std::min(p.x, q.x), std::min(p.y, q.y), z0}, {std::max(p.x, q.x), std::max(p.y, q.y), z1}, wood.Times(.86), .006); };
			slat(a, b, low.z, low.z + .12);
			slat(a, b, high.z - .12, high.z);
			slat(a, a + .11, low.z + .12, high.z - .12);
			slat(b - .11, b, low.z + .12, high.z - .12);
			slat((a + b) / 2 - .05, (a + b) / 2 + .05, low.z + .12, high.z - .12);
		}
	};
	for (double x : {-1.5, 0.0, 1.5}) s.Box({x - .08, -1.3, -.06}, {x + .08, 1.3, .08}, DarkOak, .01);
	box({-2.1, -1.25, .08}, {-.75, .05, 1.35});
	box({-2.05, .12, .08}, {-.8, 1.3, 1.25});
	box({-1.95, -.7, 1.36}, {-.95, .5, 2.4});
	/* The sheet: soft, with ropes. */
	constexpr int N = 22, M = 16;
	auto at = [](int i, int k) {
		const double u = -1 + 2.0 * i / N, v = -1 + 2.0 * k / M, e = std::max(std::pow(std::abs(u), 5), std::pow(std::abs(v), 5));
		const double x = .78 + 1.38 * std::clamp(u * 1.35, -1.0, 1.0) * (1 + .05 * std::sin(v * 7) * e), y = 1.33 * std::clamp(v * 1.35, -1.0, 1.0) * (1 + .05 * std::sin(u * 8) * e);
		const double over = std::max({std::abs(u) - .74, std::abs(v) - .74, 0.0}) / .26;
		return V3{x, y, 1.95 - over * 1.90 + .05 * std::sin(u * 4) * std::cos(v * 3)};
	};
	for (int i = 0; i < N; i++) for (int k = 0; k < M; k++) { if (std::abs(-1 + 2.0 * (i + .5) / N) > .76 && std::abs(-1 + 2.0 * (k + .5) / M) > .76) continue; const V3 a = at(i, k), b = at(i + 1, k), c = at(i + 1, k + 1), d = at(i, k + 1); const Paint p = Vary(Canvas, r, .03); if (Len(Cross(b - a, c - a)) > 1e-7) s.Tri(a, b, c, p); if (Len(Cross(c - a, d - a)) > 1e-7) s.Tri(a, c, d, p); }
	for (double x : {.15, 1.4}) { const V3 rope[] = {{x, -1.42, .3}, {x, -1.40, 1.6}, {x, -1.15, 2.02}, {x, 0, 2.05}, {x, 1.15, 2.02}, {x, 1.40, 1.6}, {x, 1.42, .3}}; s.Tube(rope, .022, .022, 6, Rope); }
}

/* ---- Building yard. ---- */

void TowerJib(Shape &s)
{
	/* Turns around z on the top of a mast. A long arm along x at z = 2.4, to x = 17, and a weight behind. 5 m high. */
	s.Lathe({0, 0, 0}, {{.95, 0}, {1.0, .04}, {1.0, .30}, {.85, .34}, {0, .34}}, 24, Black);
	for (double x : {-.55, .55}) for (double y : {-.55, .55}) s.Beam({x, y, .3}, {x * .15, y * .4, 5.0}, {x, -y, 0}, .11, .11, Steel, .012);
	/* House of the driver on the side. */
	s.Box({.35, -1.75, .55}, {1.75, -.65, 2.15}, Steel, .04);
	s.Box({1.70, -1.65, 1.0}, {1.79, -.75, 1.95}, White, .012);
	s.Box({1.72, -1.58, 1.07}, {1.80, -.82, 1.88}, Glass, .005);
	s.Box({.65, -1.79, 1.0}, {1.45, -1.70, 1.95}, White, .012);
	s.Box({.72, -1.80, 1.07}, {1.38, -1.71, 1.88}, Glass, .005);
	s.Box({.28, -1.82, 2.14}, {1.82, -.58, 2.22}, Slate, .02);
	/* Arm with three bars and a zigzag. */
	auto bars = [&](double from, double to, int bays) {
		for (double y : {-.5, .5}) s.Beam({from, y, 2.4}, {to, y, 2.4}, {0, 1, 0}, .09, .09, Steel, .008);
		s.Beam({from, 0, 3.25}, {to - (to > 0 ? .8 : -.8), 0, 3.25}, {0, 1, 0}, .10, .10, Steel, .008);
		for (int i = 0; i < bays; i++) {
			const double a = from + (to - from) * i / bays, b = from + (to - from) * (i + 1) / bays, m = (a + b) / 2;
			for (double y : {-.5, .5}) { s.Bar({a, y, 2.4}, {m, 0, 3.25}, .028, .028, 5, Steel, false); s.Bar({m, 0, 3.25}, {b, y, 2.4}, .028, .028, 5, Steel, false); }
			s.Bar({a, -.5, 2.4}, {b, .5, 2.4}, .022, .022, 5, Steel, false);
			s.Bar({b, -.5, 2.4}, {b, .5, 2.4}, .025, .025, 5, Steel, false);
		}
	};
	bars(.5, 17, 12);
	bars(-.5, -6.2, 4);
	for (double x : {5.5, 12.0}) s.Bar({0, 0, 5.0}, {x, 0, 3.3}, .025, .025, 6, Black, false);
	s.Bar({0, 0, 5.0}, {-5.6, 0, 3.3}, .025, .025, 6, Black, false);
	for (int i = 0; i < 3; i++) s.Box({-6.1 + i * .62, -.75, 1.0}, {-5.54 + i * .62, .75, 2.38}, Limestone.Times(.85), .04);
	/* Cat with the hook. */
	s.Box({9.4, -.62, 2.18}, {10.4, .62, 2.36}, Black, .02);
	for (double k : {-1.0, 1.0}) s.Bar({9.9 + k * .15, 0, 2.2}, {9.9 + k * .05, 0, -5.2}, .016, .016, 5, Black, false);
	s.Box({9.72, -.14, -5.65}, {10.08, .14, -5.2}, Yellow, .03);
	const V3 hook[] = {{9.9, 0, -5.65}, {9.9, 0, -5.85}, {10.05, 0, -6.02}, {9.95, 0, -6.2}, {9.76, 0, -6.15}, {9.72, 0, -6.0}};
	s.Tube(hook, .045, .025, 8, Black);
	s.Blob({0, 0, 5.12}, {.11, .11, .13}, 10, Made(Surface::Lamp, 0xFF5A48, .3));
	{ const V3 flag[] = {{0, 0, 0}, {0, .9, .12}, {0, .9, .55}, {0, 0, .6}}; const Placed placed(s, s.at.Moved({16.6, 0, 3.0}).Turned(-Pi / 2)); s.Bar({0, 0, -.6}, {0, 0, .75}, .02, .02, 6, White); s.Plate(flag, -.01, .01, Made(Surface::Cloth, 0xD9483A, .9)); }
}

void HouseFrame(Shape &s)
{
	/* A house of 9 x 7 m that is half done: walls that go up, beams of the roof, and poles with floors around it. */
	Random r(8820);
	constexpr double W = 4.2, D = 3.2;
	s.Box({-W - .2, -D - .2, -1.4}, {W + .2, D + .2, .18}, Rubble, .04);
	s.Box({-W + .3, -D + .3, .17}, {W - .3, D - .3, .24}, Pine.Times(.85), .01);
	auto wall = [&](V3 a, V3 way, double length, int side) {
		const double tall[] = {4.2, 3.4, 2.6, 4.2};
		for (int row = 0; row * .20 < tall[side]; row++) for (double u = (row % 2) * -.25; u < length; u += .5) {
			const double z = .2 + row * .20, u0 = std::max(u, 0.0) + .008, u1 = std::min(u + .5, length) - .008;
			if (u1 - u0 < .06) continue;
			/* Openings, and a top edge that is not finished. */
			bool open = false;
			for (double m : {length * .27, length * .73}) if (std::abs((u0 + u1) / 2 - m) < .55 && ((z > 1.0 && z < 2.3) || (side == 0 && m < length / 2 && z < 2.4))) open = true;
			if (open || z > .2 + tall[side] - .9 * std::abs(std::sin(u * .9 + side * 1.7))) continue;
			const V3 p = a + way * u0, q = a + way * u1, in{-way.y, way.x, 0};
			s.Beam(p + in * .14 + V3{0, 0, z + .095}, q + in * .14 + V3{0, 0, z + .095}, in, .26 + r.In(0, .02), .18, Vary(side % 2 == 0 ? NewBrick : NewBrick.Times(.96), r, .12), .012);
		}
		for (double m : {length * .27, length * .73}) { const V3 c = a + way * m, in{-way.y, way.x, 0}; if (tall[side] > 2.7) s.Beam(c - way * .75 + in * .14 + V3{0, 0, 2.42}, c + way * .75 + in * .14 + V3{0, 0, 2.42}, in, .30, .14, Oak, .01); }
	};
	wall({-W, -D, 0}, {1, 0, 0}, 2 * W, 0);
	wall({W, -D, 0}, {0, 1, 0}, 2 * D, 1);
	wall({W, D, 0}, {-1, 0, 0}, 2 * W, 2);
	wall({-W, D, 0}, {0, -1, 0}, 2 * D, 3);
	/* Posts inside, beams of the floor, and the first pairs of the roof. */
	for (double x : {-3.6, -1.2, 1.2, 3.6}) { for (double y : {-2.7, 2.7}) s.Box({x - .08, y - .08, .2}, {x + .08, y + .08, 4.3}, Vary(Pine, r, .1), .01); s.Box({x - .07, -3.0, 4.28}, {x + .07, 3.0, 4.5}, Vary(Pine, r, .1), .01); }
	for (double y : {-2.7, 2.7}) s.Box({-3.9, y - .08, 4.48}, {3.9, y + .08, 4.64}, Vary(Pine, r, .1), .01);
	for (int i = 0; i < 4; i++) { const double x = -3.6 + i * .9; for (double k : {-1.0, 1.0}) s.Beam({x, k * 3.2, 4.45}, {x, 0, 7.3}, {1, 0, 0}, .09, .16, Vary(Pine, r, .1), .008); s.Beam({x, -1.4, 5.95}, {x, 1.4, 5.95}, {1, 0, 0}, .05, .12, Vary(Pine, r, .1), .006); }
	s.Beam({-3.8, 0, 7.32}, {-.7, 0, 7.32}, {0, 1, 0}, .08, .16, Pine, .008);
	/* A small tree on the top, as builders do. */
	s.Bar({-3.6, 0, 7.3}, {-3.6, 0, 8.5}, .03, .02, 6, Bark);
	for (int i = 0; i < 90; i++) { const double z = r.In(7.65, 8.6), t = r.In(0, 6.2), q = (8.75 - z) * .32; Leaf(s, {-3.6 + q * .3 * std::cos(t), q * .3 * std::sin(t), z}, {std::cos(t), std::sin(t), -.25}, {0, 0, 1}, q + .06, .05, Vary(DeepGreen, r, .15)); }
	for (int i = 0; i < 4; i++) { const V3 a{-3.6, 0, 8.1}; const double t = i * 1.6; s.Bar(a, a + V3{.35 * std::cos(t), .35 * std::sin(t), -.35}, .012, .012, 4, Made(Surface::Cloth, i % 2 == 0 ? 0xD9483A : 0xF0B83C, .8)); }
	/* Poles and floors outside, along the front and one end. */
	for (double x : {-4.6, -1.6, 1.6, 4.6}) for (double y : {-D - .35, -D - 1.35}) s.Bar({x, y, -.2}, {x, y, 5.4}, .045, .045, 8, Zinc);
	for (double z : {2.1, 4.1}) {
		for (double y : {-D - .35, -D - 1.35}) s.Bar({-4.8, y, z - .06}, {4.8, y, z - .06}, .035, .035, 6, Zinc);
		for (double x : {-4.6, -1.6, 1.6, 4.6}) s.Bar({x, -D - .2, z - .06}, {x, -D - 1.5, z - .06}, .035, .035, 6, Zinc);
		for (int i = 0; i < 4; i++) s.Box({-4.8 + r.Around(.06), -D - 1.40 + i * .26, z}, {4.8 + r.Around(.06), -D - 1.40 + i * .26 + .24, z + .045}, Vary(Pine, r, .12), .006);
		s.Bar({-4.7, -D - 1.35, z + 1.0}, {4.7, -D - 1.35, z + 1.0}, .030, .030, 6, Zinc);
	}
	s.Bar({-4.5, -D - 1.4, .1}, {-1.7, -D - 1.4, 2.0}, .025, .025, 6, Zinc);
	s.Bar({1.7, -D - 1.4, .1}, {4.5, -D - 1.4, 2.0}, .025, .025, 6, Zinc);
	for (double k : {-.22, .22}) s.Beam({2.2 + k, -D - 2.3, .0}, {2.2 + k, -D - 1.42, 3.1}, {1, 0, 0}, .05, .08, Pine, .008);
	for (int i = 0; i < 10; i++) { const double t = (i + .5) / 10; s.Bar({1.98, -D - 2.3 + .88 * t, 3.1 * t}, {2.42, -D - 2.3 + .88 * t, 3.1 * t}, .02, .02, 6, Pine, false); }
	/* Bricks and a bucket on the floor. */
	for (int i = 0; i < 12; i++) s.Box({-3.4 + (i % 4) * .26, -D - 1.1 + (i / 8) * .02, 2.15 + (i / 4) * .11}, {-3.17 + (i % 4) * .26, -D - .75, 2.25 + (i / 4) * .11}, Vary(NewBrick, r, .1), .008);
	s.Lathe({.4, -D - .9, 2.15}, {{.12, 0}, {.17, .30}, {.15, .30}, {.11, .05}, {0, .05}}, 14, Zinc);
}

void Mixer(Shape &s)
{
	/* Drum for concrete on two wheels, a heap of sand with a shovel, and bags. */
	Random r(8830);
	for (double k : {-1.0, 1.0}) { std::vector<V3> rim; for (int i = 0; i <= 18; i++) rim.push_back({.42 * std::cos(Pi * i / 9), k * .62, .42 + .42 * std::sin(Pi * i / 9)}); s.Tube(rim, .05, .05, 6, Black); for (int i = 0; i < 6; i++) s.Bar({0, k * .62, .42}, rim[i * 3], .02, .02, 5, Steel, false); }
	s.Bar({0, -.68, .42}, {0, .68, .42}, .04, .04, 8, Black);
	for (double k : {-1.0, 1.0}) { s.Beam({-.9, k * .46, .32}, {.75, k * .46, .60}, {0, 1, 0}, .07, .09, Steel.Times(.85), .01); s.Beam({.1, k * .48, .45}, {.1, k * .58, 1.32}, {1, 0, 0}, .07, .08, Steel.Times(.85), .01); }
	{ const Placed placed(s, s.at.Moved({.1, 0, 1.30}).Tipped(.75)); s.Lathe({0, 0, -.62}, {{0, 0}, {.30, .02}, {.52, .30}, {.54, .62}, {.30, 1.18}, {.33, 1.22}, {.25, 1.22}, {.22, 1.05}, {0, .9}}, 24, Steel); s.Lathe({0, 0, -.05}, {{.53, 0}, {.60, .02}, {.60, .10}, {.53, .12}}, 24, Black); }
	s.Box({-.95, -.28, .45}, {-.45, .28, .95}, Steel.Times(.9), .04);
	for (int row = 0; row < 7; row++) for (int i = 0; i < 26; i++) {
		auto at = [&](int q, int n) { const double t = 2 * Pi * n / 26, k = q / 7.0, wide = 1.15 + .12 * std::sin(t * 3); return V3{2.2 + k * wide * std::cos(t), .3 + k * wide * std::sin(t), q == 7 ? -.15 : .72 * (1 - std::pow(k, 1.4))}; };
		const V3 a = at(row, i), b = at(row + 1, i), c = at(row + 1, i + 1), d = at(row, i + 1);
		const Paint p = Vary(Made(Surface::Plain, 0xDDBF86, .95), r, .05);
		s.Tri(a, b, c, p);
		if (row > 0) s.Tri(a, c, d, p);
	}
	s.Bar({2.0, .2, .55}, {1.55, -.15, 1.55}, .02, .02, 8, Pine);
	s.Bar({1.45, -.05, 1.60}, {1.64, -.26, 1.54}, .022, .022, 8, Pine);
	for (int i = 0; i < 5; i++) { const double z = .10 + (i / 2) * .19; s.Box({-.35 + (i % 2) * .62, -1.75, z - .09}, {.23 + (i % 2) * .62, -1.38, z + .09}, Vary(Made(Surface::Cloth, 0xD8D0C0, .9), r, .05), .07); }
}

/* ---- Bank. ---- */

void Column(Shape &s, V3 foot, double high)
{
	s.Box(foot + V3{-.52, -.52, 0}, foot + V3{.52, .52, .16}, Sand, .015);
	s.Lathe(foot + V3{0, 0, .16}, {{.48, 0}, {.50, .08}, {.44, .16}, {.42, .20}}, 24, Sand);
	/* Grooves. */
	constexpr int N = 16;
	for (int i = 0; i < N; i++) for (int k = 0; k < 4; k++) {
		auto at = [&](double t, double z) { const double w = std::abs(std::sin(t * N / 2)), q = (.41 - .055 * z) - .035 * w; return foot + V3{q * std::cos(t), q * std::sin(t), .36 + z * (high - 1.02)}; };
		const double t0 = 2 * Pi * i / N, step = 2 * Pi / N / 4;
		s.Quad(at(t0 + k * step, 0), at(t0 + (k + 1) * step, 0), at(t0 + (k + 1) * step, 1), at(t0 + k * step, 1), Sand);
	}
	s.Lathe(foot + V3{0, 0, high - .68}, {{.35, 0}, {.42, .04}, {.36, .08}, {.50, .40}, {.56, .46}}, 24, Sand);
	for (int i = 0; i < 8; i++) { const double t = 2 * Pi * i / 8; const V3 p = foot + V3{.42 * std::cos(t), .42 * std::sin(t), high - .52}; s.Blob(p, {.11, .11, .19}, 10, Sand.Times(1.03)); }
	s.Box(foot + V3{-.56, -.56, high - .22}, foot + V3{.56, .56, high}, Sand, .015);
}

void BankFront(Shape &s)
{
	/* 20 m wide: a porch 12 m wide with six columns on steps, a gable with a coin, a door of bronze and two lamps. x = 0 is the wall, and it comes 3.2 m out. */
	Random r(8840);
	constexpr double WIDE = 6.0, OUT = 2.35, HIGH = 6.6, FLOOR = .75;
	s.Box({-.2, -WIDE - .6, -1.5}, {OUT + .1, WIDE + .6, FLOOR}, Limestone, .03);
	for (int i = 0; i < 4; i++) s.Box({OUT, -WIDE + .3, -1.4 + .001 * i}, {OUT + .85 - i * .21, WIDE - .3, FLOOR - .15 - (3 - i) * .15 + .001}, Vary(Limestone, r, .03), .02);
	for (double k : {-1.0, 1.0}) {
		s.Box({OUT, std::min(k * (WIDE - .3), k * (WIDE + .6)), -1.4}, {OUT + .85, std::max(k * (WIDE - .3), k * (WIDE + .6)), FLOOR + .02}, Limestone, .03);
		/* Round lamps on iron posts. */
		const V3 foot{OUT + .42, k * (WIDE + .15), FLOOR};
		s.Lathe(foot, {{.26, 0}, {.26, .10}, {.12, .16}, {.07, .5}, {.06, 1.6}, {.12, 1.66}, {.12, 1.74}, {0, 1.76}}, 14, Iron);
		s.Blob(foot + V3{0, 0, 2.0}, {.27, .27, .28}, 18, Light);
	}
	for (int i = 0; i < 6; i++) Column(s, {OUT - .65, -WIDE + .65 + i * (2 * WIDE - 1.3) / 5, FLOOR}, HIGH - FLOOR);
	/* Beam with blocks, and the gable. */
	s.Box({.01, -WIDE - .05, HIGH}, {OUT, WIDE + .05, HIGH + .75}, Sand, .02);
	s.Box({.01, -WIDE - .25, HIGH + .74}, {OUT + .22, WIDE + .25, HIGH + .98}, Sand, .03);
	for (int i = 0; i < 30; i++) { const double y = -WIDE + .05 + i * (2 * WIDE - .3) / 29; s.Box({OUT - .02, y, HIGH + .58}, {OUT + .13, y + .20, HIGH + .75}, Sand.Times(1.03), .01); }
	const V3 gable[] = {{0, -WIDE - .1, HIGH + .97}, {0, WIDE + .1, HIGH + .97}, {0, 0, HIGH + 2.95}};
	s.Plate(gable, .01, OUT - .25, Sand.Times(.96));
	for (double k : {-1.0, 1.0}) s.Beam({(OUT + .25) / 2, k * (WIDE + .3), HIGH + 1.02}, {(OUT + .25) / 2, 0, HIGH + 3.10}, {1, 0, 0}, OUT + .22, .26, Sand, .03);
	/* A large coin between leaves. */
	const double z = HIGH + 1.75;
	s.Bar({OUT - .27, 0, z}, {OUT - .12, 0, z}, .56, .56, 32, Brass);
	s.Bar({OUT - .13, 0, z}, {OUT - .08, 0, z}, .46, .43, 32, Brass.Times(1.1));
	for (int i = 0; i < 6; i++) { const double t = Pi / 2 + i * Pi / 3; s.Beam({OUT - .06, .08 * std::cos(t), z + .08 * std::sin(t)}, {OUT - .06, .33 * std::cos(t), z + .33 * std::sin(t)}, {1, 0, 0}, .05, .09, Brass, .01); }
	for (double k : {-1.0, 1.0}) for (int i = 0; i < 12; i++) { const double y = k * (.85 + i * .22), up = z - .42 + i * .012; for (double q : {-1.0, 1.0}) s.Blob({OUT - .20, y, up + q * .11}, {.05, .15, .065}, 8, Sand.Times(1.05)); }
	/* Door of bronze in a frame of stone, with a round window above it. */
	s.Box({-.02, -1.55, FLOOR}, {.24, 1.55, 5.05}, Sand, .03);
	s.Box({.18, -1.75, 4.95}, {.42, 1.75, 5.22}, Sand, .03);
	const Paint bronze = Made(Surface::Metal, 0x7A5A34, .4);
	s.Box({.20, -1.15, FLOOR + .01}, {.27, 1.15, 4.35}, DarkOak, .01);
	for (double k : {-1.0, 1.0}) {
		s.Box({.25, std::min(k * .02, k * 1.12), FLOOR + .03}, {.32, std::max(k * .02, k * 1.12), 4.3}, bronze, .012);
		for (int row = 0; row < 4; row++) for (int i = 0; i < 2; i++) { const double y0 = k * (.12 + i * .50), y1 = k * (.52 + i * .50), z0 = FLOOR + .20 + row * .84; s.Box({.31, std::min(y0, y1), z0}, {.35, std::max(y0, y1), z0 + .68}, bronze.Times(1.12), .02); s.Blob({.355, (y0 + y1) / 2, z0 + .34}, {.03, .07, .07}, 10, Brass); }
		s.Tube(std::vector<V3>{{.34, k * .16, 2.0}, {.44, k * .16, 2.05}, {.44, k * .16, 2.75}, {.34, k * .16, 2.8}}, .03, .03, 8, Brass);
	}
	/* Bushes in tubs, beside the porch. */
	for (double k : {-1.0, 1.0}) for (double y : {7.6, 9.0}) {
		s.Lathe({.9, k * y, -.05}, {{.36, 0}, {.42, .05}, {.48, .55}, {.52, .58}, {.52, .66}, {.42, .66}, {.40, .56}, {0, .56}}, 20, Limestone);
		s.Bar({.9, k * y, .5}, {.9, k * y, 1.1}, .04, .04, 6, Bark);
		s.Blob({.9, k * y, 1.45}, {.46, .46, .48}, 16, DeepGreen);
		for (int i = 0; i < 160; i++) { const double t = r.In(0, 2 * Pi), up = r.Around(1), q = std::sqrt(1 - up * up); const V3 n{q * std::cos(t), q * std::sin(t), up}; Leaf(s, V3{.9, k * y, 1.45} + n * .44, n + V3{r.Around(.5), r.Around(.5), r.Around(.5)}, n, r.In(.08, .14), .07, Vary(Green, r, .18)); }
	}
	/* A flag above the door. */
	s.Bar({OUT - .1, 0, HIGH + 3.1}, {OUT - .1, 0, HIGH + 5.6}, .045, .03, 8, White);
	s.Blob({OUT - .1, 0, HIGH + 5.65}, {.08, .08, .08}, 10, Brass);
	const V3 flag[] = {{0, 0, 0}, {0, 1.5, .06}, {0, 1.5, .92}, {0, 0, .95}};
	{ const Placed placed(s, s.at.Moved({OUT - .1, .04, HIGH + 4.55})); s.Plate(flag, -.012, .012, Made(Surface::Cloth, 0x3F6E9A, .9)); s.Bar({-.02, .75, .48}, {.02, .75, .48}, .24, .24, 20, Brass); }
}

/* ---- Paper. ---- */

void Rolls(Shape &s)
{
	/* About 4.4 x 2.6 m: rolls of paper that lie in two rows, and some that stand. */
	Random r(8850);
	auto roll = [&](V3 a, V3 b, double q) {
		const V3 d = Norm(b - a);
		s.Bar(a, b, q, q, 28, Vary(Paper, r, .04));
		for (V3 end : {a - d * .006, b}) { s.Bar(end, end + d * .006, q * .74, q * .74, 24, Paper.Times(.88)); }
		for (V3 end : {a - d * .012, b}) { s.Bar(end, end + d * .012, q * .20, q * .20, 14, Pine.Times(.6)); }
		s.Bar(Mix(a, b, .46), Mix(a, b, .54), q + .008, q + .008, 28, Made(Surface::Plain, 0x3F7A9A, .6));
	};
	for (double y : {-.65, .55}) s.Box({-2.1, y - .07, -.04}, {.9, y + .07, .07}, DarkOak, .01);
	for (int i = 0; i < 3; i++) roll({-1.6 + i * 1.02, -.85 + r.Around(.05), .57}, {-1.6 + i * 1.02, .75, .57}, .50);
	for (int i = 0; i < 2; i++) roll({-1.09 + i * 1.02, -.82 + r.Around(.05), 1.44}, {-1.09 + i * 1.02, .72, 1.44}, .50);
	for (int i = 0; i < 2; i++) roll({1.65, -.65 + i * 1.12, .02}, {1.65, -.65 + i * 1.12, 1.45}, .50);
	/* Wedges. */
	for (double x : {-2.12, .98}) for (double y : {-.6, .5}) s.Box({x - .08, y - .06, .06}, {x + .08, y + .06, .24}, Oak, .02);
	/* Parcels of finished sheets with string. */
	for (int i = 0; i < 4; i++) { const double x = 1.35 + (i % 2) * .62, z = (i / 2) * .32; s.Box({x - .28, .95, z}, {x + .28, 1.40, z + .31}, Vary(Made(Surface::Cloth, 0xC9A878, .9), r, .06), .02); s.Box({x - .012, .945, z - .003}, {x + .012, 1.405, z + .316}, White, .002); s.Box({x - .285, 1.16, z - .003}, {x + .285, 1.185, z + .318}, White, .002); }
}

void RoofVent(Shape &s)
{
	/* Turns around x, which points up in the game. A ball of blades, 1 m high. */
	s.Bar({-.35, 0, 0}, {.12, 0, 0}, .24, .24, 16, Zinc);
	s.Bar({.10, 0, 0}, {.14, 0, 0}, .36, .36, 18, Zinc);
	constexpr int N = 14;
	for (int i = 0; i < N; i++) {
		auto at = [&](double k, double twist) { const double t = 2 * Pi * i / N + twist, q = .16 + .24 * std::sin(Pi * std::clamp(k * .82 + .14, 0.0, 1.0)); return V3{.14 + .58 * k, q * std::cos(t), q * std::sin(t)}; };
		for (int k = 0; k < 5; k++) {
			const V3 a = at(k / 5.0, 0), b = at((k + 1) / 5.0, 0), c = at((k + 1) / 5.0, .34), d = at(k / 5.0, .34);
			auto in = [](V3 p, double f) { return V3{p.x, p.y * f, p.z * f}; };
			s.Quad(a, in(d, .86), in(c, .86), b, Zinc);
			s.Quad(b, in(c, .85), in(d, .85), a, Zinc.Times(.7));
		}
	}
	{ const Placed placed(s, [&] { Frame f = s.at; const V3 x = f.x; f.x = f.z * -1.0; f.z = x; return f; }()); s.Lathe({0, 0, .70}, {{.30, 0}, {.32, .03}, {.18, .10}, {0, .14}}, 18, Zinc); }
}

} // namespace

void MakeWorksTrade(Shape &s, int i)
{
	switch (i) {
		case piece::PORT_LEGS: PortLegs(s); break;
		case piece::BOLLARD: Bollard(s); break;
		case piece::CARGO: Cargo(s); break;
		case piece::TOWER_JIB: TowerJib(s); break;
		case piece::HOUSE_FRAME: HouseFrame(s); break;
		case piece::MIXER: Mixer(s); break;
		case piece::BANK_FRONT: BankFront(s); break;
		case piece::PAPER_ROLLS: Rolls(s); break;
		default: RoofVent(s); break;
	}
}

} // namespace rv::art
