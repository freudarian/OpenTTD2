// Riverfold: special parts of larger town buildings: columns, towers, signs and the market hall.
#include "kit.h"
#include "rvart/town.h"

namespace rv::art {

namespace {

using namespace colour;

const Paint Stone = Made(Surface::Stone, 0xF1E6D0, .85), Block = Made(Surface::Stone, 0xFFFFFF, .88, true), Lead = Made(Surface::Metal, 0x6E7C84, .5), Copper = Made(Surface::Metal, 0x6FB3A0, .6), Gilt = Made(Surface::Metal, 0xE0AC45, .3), Cast = Made(Surface::Metal, 0xFFFFFF, .5, true), Dark = Made(Surface::Plain, 0x2A2420, .95);

/** Round column with grooves, a foot and a head. */
void Column(Shape &s, V3 at, double q, double high)
{
	s.Box(at + V3{-q * 1.45, -q * 1.45, 0}, at + V3{q * 1.45, q * 1.45, q * .5}, Stone, .02);
	s.Lathe(at + V3{0, 0, q * .5}, {{q * 1.3, 0}, {q * 1.36, q * .15}, {q * 1.3, q * .3}, {q * 1.08, q * .38}, {q * 1.12, q * .55}, {q, q * .62}}, 24, Stone);
	constexpr int N = 40;
	const double z0 = q * 1.1, z1 = high - q * 1.2;
	for (int i = 0; i < N; i++) for (int k = 0; k < 4; k++) {
		auto on = [&](int n, int m) { const double t = 2 * Pi * n / N, u = m / 4.0, g = q * (1 - .14 * u * u) * (n % 2 == 0 ? 1 : .93); return at + V3{g * std::cos(t), g * std::sin(t), z0 + (z1 - z0) * u}; };
		s.Quad(on(i, k), on(i + 1, k), on(i + 1, k + 1), on(i, k + 1), Stone);
	}
	s.Lathe(at + V3{0, 0, z1}, {{q * .86, 0}, {q * .98, q * .08}, {q * .90, q * .2}, {q * .92, q * .4}, {q * 1.25, q * .8}}, 24, Stone);
	for (double k : {-1.0, 1.0}) for (double x : {-1.0, 1.0}) s.Bar(at + V3{x * q * .75, k * q * 1.05, z1 + q * .55}, at + V3{x * q * 1.25, k * q * 1.05, z1 + q * .55}, q * .34, q * .34, 14, Stone);
	s.Box(at + V3{-q * 1.4, -q * 1.4, z1 + q * .8}, at + V3{q * 1.4, q * 1.4, high}, Stone, .02);
}

void Post(Shape &s, V3 at, double high)
{
	for (int i = 0; i < 1; i++) s.Lathe(at, {{.075, 0}, {.05, .06}, {.085, .20}, {.075, .30}, {.04, high * .74}, {.07, high * .9}, {.07, high}}, 10, Stone);
}

/** Porch of 5.6 m wide and 2.4 m deep with a balcony on it, as high as a ground floor. */
void Porch(Shape &s)
{
	for (double k : {-1.0, 1.0}) for (double y : {1.35, 2.45}) Column(s, {2.0, k * y, 0}, .23, 3.45);
	s.Box({-.02, -2.85, 3.45}, {2.4, 2.85, 3.80}, Stone, .03);
	s.Box({-.02, -2.95, 3.80}, {2.52, 2.95, 4.0}, Stone, .03);
	for (int i = 0; i < 18; i++) { const double y = -2.7 + i * 5.4 / 17; s.Box({2.38, y - .07, 3.62}, {2.46, y + .07, 3.79}, Stone, .01); }
	for (double y : {-2.68, 2.68, -.95, .95}) s.Box({2.08, y - .16, 4.0}, {2.42, y + .16, 4.98}, Stone, .025);
	s.Box({2.12, -2.6, 4.90}, {2.38, 2.6, 5.02}, Stone, .02);
	for (int i = 0; i < 19; i++) { const double y = -2.38 + i * 4.76 / 18; if (std::abs(std::abs(y) - .95) > .22) Post(s, {2.25, y, 3.98}, .93); }
	for (double k : {-1.0, 1.0}) {
		s.Box({.02, k * 2.68 - .13, 4.90}, {2.1, k * 2.68 + .13, 5.02}, Stone, .02);
		for (int i = 0; i < 8; i++) Post(s, {.18 + i * .25, k * 2.68, 3.98}, .93);
		Lantern(s, {1.2, k * 1.9, 3.45}, 1.1);
	}
}

/** Row of six tall columns with a gable on top: 13 m wide, 3.4 m deep and 7.4 m to the beam. */
void Portico(Shape &s)
{
	for (int i = 0; i < 6; i++) Column(s, {2.75, -5.75 + i * 2.3, 0}, .40, 6.5);
	s.Box({-.02, -6.4, 6.5}, {3.3, 6.4, 7.0}, Stone, .03);
	s.Box({-.02, -6.46, 7.0}, {3.38, 6.46, 7.12}, Stone, .02);
	s.Box({-.02, -6.4, 7.12}, {3.3, 6.4, 7.5}, Stone, .02);
	s.Box({-.02, -6.75, 7.5}, {3.68, 6.75, 7.72}, Stone, .04);
	for (int i = 0; i < 34; i++) { const double y = -6.2 + i * 12.4 / 33; s.Box({3.28, y - .10, 7.34}, {3.42, y + .10, 7.49}, Stone, .012); }
	const V3 gable[] = {{0, -6.2, 7.72}, {0, 6.2, 7.72}, {0, 0, 9.75}};
	s.Plate(gable, .0, 3.15, Stone.Times(.93));
	for (double k : {-1.0, 1.0}) {
		s.Beam({1.75, k * 6.72, 7.80}, {1.75, 0, 9.98}, {1, 0, 0}, 3.9, .24, Stone, .03);
		s.Beam({1.70, k * 6.90, 7.95}, {1.70, 0, 10.16}, {1, 0, 0}, 4.0, .06, Lead, .02);
	}
	/* Sun and laurels in the gable. */
	s.Bar({3.14, 0, 8.55}, {3.26, 0, 8.55}, .52, .50, 32, Stone);
	s.Bar({3.25, 0, 8.55}, {3.30, 0, 8.55}, .36, .34, 28, Gilt);
	for (int i = 0; i < 16; i++) { const double t = 2 * Pi * i / 16; s.Beam({3.20, .56 * std::cos(t), 8.55 + .56 * std::sin(t)}, {3.20, .74 * std::cos(t), 8.55 + .74 * std::sin(t)}, {1, 0, 0}, .05, .05, Gilt, .008); }
	for (double k : {-1.0, 1.0}) for (int i = 0; i < 9; i++) { const double y = k * (1.1 + i * .34); s.Blob({3.17, y, 8.12 + .22 * std::sin(i * .9) * (1 - i * .08)}, {.07, .19, .10}, 10, Stone); }
	s.Lathe({1.9, 0, 10.1}, {{.34, 0}, {.34, .2}, {.20, .3}, {.34, .6}, {.38, .8}, {.2, 1.0}, {.1, 1.25}, {0, 1.35}}, 18, Stone);
	for (double k : {-1.0, 1.0}) Lantern(s, {1.7, k * 2.3, 6.4}, 2.0);
}

/** Steps of 8 m wide that go down 1.5 m, with a low wall on each side. x = 0 lies at the upper end. */
void GrandSteps(Shape &s)
{
	Random r(12030);
	for (int i = 0; i < 9; i++) for (int k = 0; k < 4; k++) s.Box({-.4, -4 + k * 2.0 + .003, -(i + 1) / 6.0 - (i == 8 ? .6 : 0)}, {i * .34, -4 + k * 2.0 + 1.997, -i / 6.0 - .001 * i}, Vary(Stone.Times(.93), r, .04), .02);
	for (double k : {-1.0, 1.0}) {
		s.Box({-.4, k * 4.35 - .36, -2.2}, {2.0, k * 4.35 + .36, .20}, Stone, .04);
		s.Box({1.9, k * 4.35 - .42, -2.2}, {2.9, k * 4.35 + .42, -.55}, Stone, .04);
		s.Box({-.4, k * 4.35 - .42, .20}, {2.08, k * 4.35 + .42, .32}, Stone, .03);
		s.Lathe({2.42, k * 4.35, -.55}, {{.22, 0}, {.12, .10}, {.36, .34}, {.44, .55}, {.42, .60}, {.34, .58}}, 20, Stone);
		for (int i = 0; i < 90; i++) { const double t = r.In(0, 6.28), up = r.In(.15, 1); const V3 way = Norm({std::cos(t), std::sin(t), up}); Leaf(s, V3{2.42, k * 4.35, .0} + way * r.In(.1, .34), way, {0, 0, 1}, .2, .08, Vary(Green, r, .18)); }
		for (int i = 0; i < 22; i++) { const double t = r.In(0, 6.28), up = r.In(.4, 1); const V3 way = Norm({std::cos(t), std::sin(t), up}); Bloom(s, V3{2.42, k * 4.35, .0} + way * .46, way, .09, Made(Surface::Leaf, i % 3 == 0 ? 0xF6E7C8 : 0xE2574C, .7)); }
	}
}

/** Stone gable with a place for a clock, on the edge of a roof: 5 m wide. The clock goes at (.12, 0, 1.75). */
void ClockGable(Shape &s)
{
	s.Box({-.7, -2.3, 0}, {.05, 2.3, .55}, Stone, .03);
	s.Box({-.6, -1.45, .55}, {.02, 1.45, 2.6}, Stone, .03);
	for (double k : {-1.0, 1.0}) {
		std::vector<V3> curl;
		for (int i = 0; i <= 14; i++) { const double t = i / 14.0; curl.push_back({-.29, k * (1.5 + .75 * std::pow(1 - t, 2.2)), .62 + 1.7 * t}); }
		s.Tube(curl, .26, .15, 12, Stone);
		s.Bar({-.62, k * 2.1, .78}, {.04, k * 2.1, .78}, .26, .26, 18, Stone);
		s.Box({-.5, k * 1.25 - .13, .7}, {.08, k * 1.25 + .13, 2.5}, Stone, .02);
	}
	s.Box({-.7, -1.75, 2.6}, {.16, 1.75, 2.78}, Stone, .03);
	std::vector<V3> cap;
	for (int i = 0; i <= 16; i++) { const double t = Pi * i / 16; cap.push_back({0, 1.62 * std::cos(t), 2.78 + .70 * std::sin(t)}); }
	s.Plate(cap, -.6, .10, Stone);
	s.Lathe({-.25, 0, 3.42}, {{.2, 0}, {.12, .1}, {.25, .32}, {.25, .45}, {.1, .62}, {.05, .9}, {0, .92}}, 16, Gilt);
	s.Bar({.0, 0, 1.75}, {.07, 0, 1.75}, .92, .90, 40, Stone);
	s.Bar({.06, 0, 1.75}, {.10, 0, 1.75}, .80, .80, 40, Gilt);
}

/** Tower of a town hall, from the roof up: 4.4 m wide and 17 m high. Clocks go at 2.24 m from its middle, at a height of 4.6 m. */
void Spire(Shape &s)
{
	Random r(12050);
	constexpr double W = 2.1;
	/* Shaft of blocks. */
	s.Box({-W + .04, -W + .04, -3.2}, {W - .04, W - .04, 6.4}, Block.Times(.8), .01);
	for (int side = 0; side < 4; side++) {
		const Placed placed(s, s.at.Turned(side * Pi / 2));
		for (int row = 0; row < 15; row++) for (int i = 0; i < 5; i++) {
			const double z = -.2 + row * .44, a = std::max(-1.6, -1.6 + (i - (row % 2) * .5) * .8), b = std::min(1.6, -1.6 + (i + 1 - (row % 2) * .5) * .8);
			if (b - a > .1) s.Box({W - .1, a + .006, z + .006}, {W + .02, b - .006, z + .434}, Vary(Block, r, .05), .022);
		}
		s.Box({W - .5, W - .5, -.3}, {W + .10, W + .10, 6.4}, Block.Times(1.04), .03);
		s.Box({W - .05, -.55, .5}, {W + .08, .55, 2.6}, Stone, .03);
		s.Box({W + .05, -.40, .65}, {W + .10, .40, 2.45}, Glass, .01);
		for (double z : {1.25, 1.85}) s.Box({W + .08, -.40, z - .03}, {W + .13, .40, z + .03}, White, .006);
		s.Box({W + .08, -.03, .65}, {W + .13, .03, 2.45}, White, .006);
		/* Ring for the clock. */
		s.Bar({W - .1, 0, 4.6}, {W + .10, 0, 4.6}, 1.15, 1.12, 44, Stone);
		s.Bar({W + .09, 0, 4.6}, {W + .13, 0, 4.6}, 1.02, 1.02, 44, Gilt);
		const double e = side % 2 == 0 ? 0 : .44;
		s.Box({W - .1, -W - .32 + e, 6.4}, {W + .34, W + .32 - e, 6.62}, Stone, .03);
		s.Box({W - .1, -W - .20 + e, 6.18}, {W + .20, W + .20 - e, 6.4}, Stone, .03);
		/* Room of the bell, open on all sides. */
		for (double k : {-1.0, 1.0}) s.Box({W - .50, k * 1.72 - .28, 6.62}, {W - .05, k * 1.72 + .28, 9.3}, Stone, .03);
		for (double k : {-1.0, 1.0}) s.Lathe({W - .32, k * .55, 7.45}, {{.14, 0}, {.10, .08}, {.095, 1.0}, {.15, 1.12}}, 12, Stone);
		s.Box({W - .52, -1.5, 8.55}, {W - .12, 1.5, 9.3}, Stone, .02);
		s.Box({W - .48, -1.46, 7.30}, {W - .14, 1.46, 7.45}, Stone, .02);
		for (int i = 0; i < 9; i++) if (std::abs(i - 4) > 0) Post(s, {W - .30, -1.3 + i * .325, 6.60}, .70);
		s.Lathe({W + .02, W + .02, 9.45}, {{.22, 0}, {.12, .1}, {.24, .3}, {.24, .44}, {.08, .62}, {.03, 1.1}, {0, 1.12}}, 14, Stone);
	}
	s.Box({-1.55, -1.55, 6.55}, {1.55, 1.55, 6.70}, Lead, .02);
	s.Lathe({0, 0, 7.45}, {{.62, 0}, {.60, .08}, {.46, .3}, {.38, .75}, {.28, .95}, {.08, 1.02}}, 24, Gilt);
	s.Bar({0, 0, 8.4}, {0, 0, 9.35}, .06, .06, 8, Iron);
	s.Box({-W - .28, -W - .28, 9.28}, {W + .28, W + .28, 9.48}, Stone, .04);
	/* Roof of old copper with eight sides, and a small lantern. */
	constexpr int N = 8;
	const Shape::Ring rings[] = {{2.35, 9.48}, {2.30, 9.62}, {1.95, 10.3}, {1.80, 11.0}, {1.45, 11.7}, {.80, 12.3}, {.62, 12.5}};
	for (int k = 0; k < 6; k++) for (int i = 0; i < N; i++) {
		auto at = [&](int n, int m) { const double t = 2 * Pi * (n + .5) / N; return V3{rings[m].r * std::cos(t) * 1.02, rings[m].r * std::sin(t) * 1.02, rings[m].z}; };
		s.Quad(at(i, k), at(i + 1, k), at(i + 1, k + 1), at(i, k + 1), Vary(Copper, r, .06));
		s.Bar(at(i, k), at(i, k + 1), .05, .05, 6, Copper.Times(1.1));
	}
	for (int i = 0; i < N; i++) { const double t = 2 * Pi * i / N; s.Bar({.5 * std::cos(t), .5 * std::sin(t), 12.5}, {.5 * std::cos(t), .5 * std::sin(t), 13.6}, .06, .06, 8, Stone); }
	s.Lathe({0, 0, 12.5}, {{.62, 0}, {.62, .1}, {.3, .12}}, 24, Copper);
	s.Blob({0, 0, 13.05}, {.24, .24, .36}, 14, Light);
	s.Lathe({0, 0, 13.6}, {{.66, 0}, {.70, .08}, {.45, .5}, {.22, 1.1}, {.08, 2.0}, {.05, 2.6}}, 20, Copper);
	s.Blob({0, 0, 16.3}, {.20, .20, .20}, 16, Gilt);
	s.Bar({0, 0, 16.4}, {0, 0, 17.4}, .025, .02, 8, Gilt);
	const V3 arrow[] = {{0, -.65, 17.05}, {0, .3, 17.02}, {0, .75, 17.12}, {0, .3, 17.22}, {0, -.65, 17.19}};
	s.Plate(arrow, -.015, .015, Gilt);
}

void FlagPole(Shape &s)
{
	/* 6 m. The flag hangs at the top. */
	s.Bar({0, 0, -.3}, {0, 0, 6}, .055, .035, 12, White);
	s.Blob({0, 0, 6.08}, {.10, .10, .10}, 14, Gilt);
	s.Lathe({0, 0, 0}, {{.18, 0}, {.16, .08}, {.07, .14}}, 14, Iron);
}

void Flag(Shape &s)
{
	/* 2.1 m along x, 1.3 m high, from the pole at 0. Two bands in the colour of the instance, and one white with a star. */
	constexpr int N = 16, M = 6;
	auto at = [](int i, int k) { const double u = static_cast<double>(i) / N; return V3{.05 + 2.1 * u, .16 * std::sin(u * 8 + k * .22) * u, -1.3 + 1.3 * k / M - .10 * u * u}; };
	for (int i = 0; i < N; i++) for (int k = 0; k < M; k++) {
		const V3 a = at(i, k), b = at(i + 1, k), c = at(i + 1, k + 1), d = at(i, k + 1), n = Norm(Cross(b - a, d - a)) * .004;
		const Paint p = k == 2 || k == 3 ? Made(Surface::Cloth, 0xFBF3E2, .9) : Made(Surface::Cloth, 0xFFFFFF, .9, true);
		s.Tri(a + n, b + n, c + n, p); s.Tri(a + n, c + n, d + n, p);
		s.Tri(c - n, b - n, a - n, p); s.Tri(d - n, c - n, a - n, p);
	}
}

/** Dome of glass and copper on a ring with windows: 6.4 m wide. */
void Dome(Shape &s)
{
	Random r(12080);
	s.Lathe({0, 0, -.6}, {{3.0, 0}, {3.2, .1}, {3.2, .55}, {3.0, .7}, {3.0, 2.2}, {3.25, 2.4}, {3.3, 2.6}, {3.0, 2.7}}, 48, Stone);
	for (int i = 0; i < 12; i++) {
		const Placed placed(s, s.at.Turned(2 * Pi * i / 12));
		s.Box({2.8, -.42, .35}, {3.04, .42, 1.45}, Glass, .01);
		for (double k : {-1.0, 1.0}) s.Box({2.8, k * .48 - .07, .25}, {3.10, k * .48 + .07, 1.55}, Stone, .015);
		s.Box({2.9, -.03, .35}, {3.07, .03, 1.45}, White, .006);
	}
	constexpr int N = 24, M = 9;
	auto at = [](double n, double m) { const double t = 2 * Pi * n / N, a = Pi / 2 * m / M * .94; return V3{2.95 * std::cos(a) * std::cos(t), 2.95 * std::cos(a) * std::sin(t), 2.05 + 3.1 * std::sin(a)}; };
	for (int k = 0; k < M; k++) for (int i = 0; i < N; i++) {
		s.Quad(at(i, k), at(i + 1, k), at(i + 1, k + 1), at(i, k + 1), i % 3 == 1 && k > 0 && k < 7 ? Vary(Glass, r, .2) : Vary(Copper, r, .05));
		if (i % 3 != 2) s.Bar(at(i, k), at(i, k + 1), .045, .045, 6, i % 3 == 0 ? Copper.Times(1.15) : Copper);
	}
	s.Lathe({0, 0, 5.05}, {{.62, 0}, {.62, .15}, {.42, .2}, {.42, .95}, {.66, 1.02}, {.40, 1.35}, {.12, 1.7}, {.05, 2.5}, {0, 2.52}}, 24, Gilt);
}

void HornSign(Shape &s)
{
	/* Oval board with a letter and a horn, on an iron arm. For the post office. */
	s.Bar({.0, 0, .75}, {1.0, 0, .75}, .025, .02, 8, Iron);
	for (double x : {.30, .80}) s.Bar({x, 0, .55}, {x, 0, .75}, .01, .01, 5, Iron);
	const Placed placed(s, s.at.Moved({.55, 0, .12}).Turned(Pi / 2));
	std::vector<V3> oval;
	for (int i = 0; i < 28; i++) { const double t = 2 * Pi * i / 28; oval.push_back({0, .52 * std::cos(t), .42 * std::sin(t)}); }
	s.Plate(oval, -.03, .03, Made(Surface::Plain, 0xF0B53C, .5));
	for (double k : {-1.0, 1.0}) {
		std::vector<V3> horn;
		for (int i = 0; i <= 20; i++) { const double t = i / 20.0 * 6.6; horn.push_back({k * .055, .02 + (.13 + .012 * i / 2) * std::cos(t), .02 + (.13 + .006 * i) * std::sin(t)}); }
		s.Tube(horn, .012, .045, 8, Made(Surface::Plain, 0x2F4F86, .4));
	}
}

void CareSign(Shape &s)
{
	/* White board with a green heart and a leaf, for the hospital. Lit at night. */
	s.Box({0, -1.1, -.55}, {.14, 1.1, .55}, White, .03);
	const Paint g = Made(Surface::Lamp, 0x58B890, .4);
	for (double k : {-1.0, 1.0}) s.Bar({.13, k * .155, .10}, {.17, k * .155, .10}, .20, .20, 24, g);
	const V3 heart[] = {{0, -.325, .02}, {0, 0, -.38}, {0, .325, .02}, {0, .10, .12}, {0, -.10, .12}};
	s.Plate(heart, .13, .168, g);
	for (double k : {-1.0, 1.0}) for (int i = 0; i < 3; i++) s.Box({.13, k * .75 - .24 + i * .03, .28 - i * .22}, {.16, k * .75 + .24 - i * .03, .36 - i * .22}, Made(Surface::Plain, 0x3E7F78, .5), .01);
}

void PostBox(Shape &s)
{
	const Paint red = Made(Surface::Metal, 0xD8452F, .4);
	s.Lathe({0, 0, -.1}, {{.27, 0}, {.27, .22}, {.24, .25}, {.24, 1.28}, {.29, 1.32}, {.29, 1.42}, {.20, 1.53}, {0, 1.58}}, 24, red);
	s.Box({.21, -.13, 1.02}, {.27, .13, 1.07}, Dark, .008);
	s.Box({.22, -.10, .62}, {.255, .10, .88}, White, .008);
	s.Blob({.0, 0, 1.52}, {.05, .05, .07}, 10, Gilt);
}

/** Small house on a flat roof, over the stairs. */
void RoofHut(Shape &s)
{
	Random r(12120);
	s.Box({-1.3, -1.7, -.05}, {1.3, 1.7, 2.35}, Block, .03);
	s.Box({-1.45, -1.85, 2.35}, {1.45, 1.85, 2.5}, Lead, .03);
	s.Box({1.28, -.95, .02}, {1.34, .0, 2.05}, Made(Surface::Plain, 0x4E7A6A, .5), .015);
	s.Box({1.28, .45, 1.0}, {1.34, 1.35, 1.8}, Glass, .01);
	for (double y : {.42, .90, 1.38}) s.Box({1.29, y - .03, .95}, {1.37, y + .03, 1.85}, White, .006);
	for (int i = 0; i < 2; i++) { s.Lathe({-.6 + i * .8, .9, 2.5}, {{.14, 0}, {.14, .5}, {.24, .55}, {.24, .7}, {0, .82}}, 14, Zinc); }
	s.Bar({-.9, -1.2, 2.5}, {-.9, -1.2, 4.6}, .025, .02, 6, Zinc);
	for (int i = 0; i < 5; i++) s.Bar({-.9, -1.2 - .55 + i * .03, 3.4 + i * .25}, {-.9, -1.2 + .55 - i * .03, 3.4 + i * .25}, .012, .012, 5, Zinc);
}

/** Water tank of wood on legs, for a flat roof. */
void RoofTank(Shape &s)
{
	Random r(12130);
	for (int i = 0; i < 4; i++) { const double t = Pi / 4 + i * Pi / 2, u = t + Pi / 2; s.Bar({1.05 * std::cos(t), 1.05 * std::sin(t), -.1}, {.95 * std::cos(t), .95 * std::sin(t), 1.5}, .06, .06, 8, Iron); s.Bar({1.05 * std::cos(t), 1.05 * std::sin(t), .15}, {.96 * std::cos(u), .96 * std::sin(u), 1.4}, .02, .02, 6, Iron); }
	s.Lathe({0, 0, 1.45}, {{0, 0}, {1.3, 0}, {1.3, .1}, {1.2, .1}}, 28, Oak);
	for (int i = 0; i < 28; i++) { const Placed placed(s, s.at.Turned(2 * Pi * i / 28)); s.Box({1.08, -.132, 1.55}, {1.20 + r.Around(.008), .132, 3.45}, Vary(Pine, r, .12), .012); }
	for (double z : {1.8, 2.4, 3.0}) s.Lathe({0, 0, z}, {{1.21, 0}, {1.235, .01}, {1.235, .05}, {1.21, .06}}, 28, Iron);
	s.Lathe({0, 0, 3.42}, {{1.36, 0}, {1.36, .05}, {.7, .5}, {.08, .85}, {0, .86}}, 28, Slate);
}

/* The market hall: iron arches and glass. Bays are 4 m, and the hall is 16 m wide and 10 m high. */
constexpr double SPAN = 8, SPRING = 4.6, RISE = 4.4;
V3 OnArch(double t, double grow = 0) { return {0, (SPAN + grow) * std::cos(t), SPRING + (RISE + grow) * std::sin(t)}; }

/** Side wall of a bay: a low brick wall, windows and iron columns. x points out. */
void MarketSide(Shape &s)
{
	Random r(12140);
	s.Quad({-.25, 2, -.1}, {-.25, -2, -.1}, {-.25, -2, SPRING}, {-.25, 2, SPRING}, Dark);
	s.Box({-.2, -2, -.05}, {.04, 2, 1.05}, RedBrick.Times(.8), .001);
	for (int row = 0; row < 7; row++) for (int i = 0; i < 11; i++) { const double a = std::max(-2.0, -2 + (i - (row % 2) * .5) * .4), b = std::min(2.0, -2 + (i + 1 - (row % 2) * .5) * .4); if (b - a > .05) s.Box({.0, a + .006, .06 + row * .14 + .006}, {.065, b - .006, .06 + row * .14 + .134}, Vary(RedBrick, r, .11), .01); }
	s.Box({-.2, -2, 1.05}, {.13, 2, 1.17}, Stone, .02);
	for (int i = 0; i < 4; i++) {
		const double a = -1.86 + i * .93, b = a + .93;
		for (int k = 0; k < 4; k++) s.Quad({.0, a, 1.17 + k * .72}, {.0, b, 1.17 + k * .72}, {.0, b, 1.17 + (k + 1) * .72}, {.0, a, 1.17 + (k + 1) * .72}, Vary(Glass, r, .22));
		if (i > 0) s.Box({-.02, a - .03, 1.17}, {.06, a + .03, 4.05}, Cast, .008);
		const double c = (a + b) / 2;
		std::vector<V3> bow;
		for (int n = 0; n <= 8; n++) { const double t = Pi * n / 8; bow.push_back({.035, c + .44 * std::cos(t), 3.55 + .44 * std::sin(t)}); }
		s.Tube(bow, .022, .022, 6, Cast);
	}
	for (int k = 1; k < 4; k++) s.Box({-.02, -1.86, 1.17 + k * .72 - .025}, {.055, 1.86, 1.17 + k * .72 + .025}, Cast, .008);
	s.Box({-.2, -2, 4.05}, {.10, 2, SPRING + .05}, Cast, .02);
	for (int i = 0; i < 8; i++) { const double y = -1.75 + i * .5; s.Bar({.09, y, 4.32}, {.13, y, 4.32}, .14, .14, 14, Cast.Times(1.12)); }
	/* Half a column at each end; the next bay has the other half. */
	for (double k : {-1.0, 1.0}) s.Box({-.05, k > 0 ? 1.86 : -2, 0}, {.17, k > 0 ? 2 : -1.86, SPRING + .05}, Cast, .02);
	s.Box({-.02, -2, SPRING + .05}, {.40, 2, SPRING + .16}, Cast, .03);
	s.Box({.30, -2, SPRING + .14}, {.42, 2, SPRING + .30}, Lead, .02);
}

/** Front of the market hall, 16 m wide, with a fan of glass over three doors. */
void MarketFront(Shape &s)
{
	Random r(12150);
	constexpr int N = 28;
	/* Closed at the back. */
	for (int i = 0; i < N; i++) { const V3 a = OnArch(Pi * i / N), b = OnArch(Pi * (i + 1) / N), x{-.3, 0, 0}; s.Tri(x + V3{0, 0, SPRING}, x + b, x + a, Dark); }
	s.Quad({-.3, SPAN, -.1}, {-.3, -SPAN, -.1}, {-.3, -SPAN, SPRING}, {-.3, SPAN, SPRING}, Dark);
	/* Brick at both sides, with stone bands. */
	for (double k : {-1.0, 1.0}) {
		const double a = k < 0 ? -SPAN : 5.6, b = k < 0 ? -5.6 : SPAN;
		s.Box({-.25, a, -.1}, {.10, b, SPRING + .1}, RedBrick.Times(.75), .001);
		for (int row = 0; row < 33; row++) for (int i = 0; i < 7; i++) { const double u = std::max(a, a + (i - (row % 2) * .5) * .4), v = std::min(b, a + (i + 1 - (row % 2) * .5) * .4), z = .02 + row * .138; if (v - u > .05) s.Box({.05, u + .006, z + .006}, {.135, v - .006, z + .132}, Vary(row % 11 == 9 ? PaleBrick : RedBrick, r, .10), .01); }
		s.Box({-.25, a - .05, -.1}, {.22, b + .05, .6}, Stone, .03);
		s.Box({-.25, a - .10, SPRING}, {.30, b + .10, SPRING + .28}, Stone, .03);
		s.Bar({.12, k * 6.8, 2.9}, {.20, k * 6.8, 2.9}, .62, .60, 32, Stone);
		s.Bar({.19, k * 6.8, 2.9}, {.23, k * 6.8, 2.9}, .46, .46, 28, Made(Surface::Plain, k < 0 ? 0xE9A13B : 0x4FA08A, .5));
		if (k < 0) { s.Blob({.24, k * 6.8, 2.86}, {.10, .24, .22}, 14, Made(Surface::Plain, 0xD8452F, .4)); Leaf(s, {.30, k * 6.8, 3.05}, {0, .7, .7}, {1, 0, 0}, .3, .14, Green); }
		else { s.Blob({.24, k * 6.8, 2.88}, {.07, .28, .13}, 14, Made(Surface::Plain, 0xF3E7CB, .4)); const V3 tail[] = {{0, 7.02, 2.88}, {0, 7.2, 2.74}, {0, 7.2, 3.02}}; s.Plate(tail, .22, .27, Made(Surface::Plain, 0xF3E7CB, .4)); }
		s.Lathe({-.05, k * 7.6, SPRING + .28}, {{.30, 0}, {.30, .8}, {.38, .9}, {.38, 1.0}, {.18, 1.1}, {.30, 1.35}, {.30, 1.5}, {.1, 1.75}, {0, 1.8}}, 18, Stone);
	}
	/* Three doors of glass below an iron beam. */
	for (int d = 0; d < 3; d++) {
		const double mid = -3.75 + d * 3.75, w = 1.62;
		s.Quad({-.08, mid - w, 0}, {-.08, mid + w, 0}, {-.08, mid + w, 3.9}, {-.08, mid - w, 3.9}, Glass);
		for (int i = 0; i <= 4; i++) { const double y = mid - w + i * w / 2; s.Box({-.10, y - (i % 4 == 0 ? .06 : .035), 0}, {.02, y + (i % 4 == 0 ? .06 : .035), 3.9}, Cast, .01); }
		for (double z : {.06, .95, 2.45, 3.86}) s.Box({-.10, mid - w, z - .05}, {.01, mid + w, z + .05}, Cast, .01);
		for (int i = 0; i < 4; i++) s.Box({-.09, mid - w + i * w / 2 + .05, .12}, {-.04, mid - w + (i + 1) * w / 2 - .05, .88}, Cast.Times(.85), .015);
		for (double k : {-1.0, 1.0}) s.Bar({.05, mid + k * .09, 1.1}, {.05, mid + k * .09, 1.5}, .016, .016, 8, Gilt);
	}
	for (double y : {-5.55, -1.88, 1.88, 5.55}) { s.Bar({.12, y, .5}, {.12, y, 3.9}, .11, .09, 16, Cast); s.Lathe({.12, y, -.1}, {{.20, 0}, {.20, .4}, {.13, .55}, {.13, .65}}, 16, Cast); s.Lathe({.12, y, 3.7}, {{.10, 0}, {.20, .2}, {.20, .28}}, 16, Cast); }
	s.Box({-.2, -5.7, 3.9}, {.28, 5.7, SPRING}, Cast, .02);
	for (int i = 0; i < 25; i++) { const double y = -5.4 + i * .45; s.Bar({.27, y, 4.25}, {.31, y, 4.25}, .15, .15, 14, Cast.Times(1.12)); }
	/* The fan. */
	for (int i = 0; i < N; i++) for (int k = 0; k < 4; k++) {
		auto at = [&](int n, double u) { const V3 p = OnArch(Pi * n / N); return V3{-.05, p.y * u, SPRING + (p.z - SPRING) * u}; };
		const double u0 = k / 4.0, u1 = (k + 1) / 4.0;
		const Paint glass = k == 3 && i % 2 == 0 ? Made(Surface::Glass, 0x5C8F7A, .1) : Vary(Glass, r, .22);
		if (k == 0) s.Tri(at(i, 0), at(i, u1), at(i + 1, u1), glass); else s.Quad(at(i, u0), at(i, u1), at(i + 1, u1), at(i + 1, u0), glass);
	}
	for (int i = 1; i < 14; i++) { const V3 p = OnArch(Pi * i / 14); s.Beam({0, p.y * .15, SPRING + (p.z - SPRING) * .15}, {0, p.y * .98, SPRING + (p.z - SPRING) * .98}, {1, 0, 0}, .08, .06, Cast, .01); }
	for (double u : {.25, .5, .75, 1.0}) { std::vector<V3> bow; for (int i = 0; i <= 36; i++) { const V3 p = OnArch(Pi * i / 36); bow.push_back({.02, p.y * u, SPRING + (p.z - SPRING) * u}); } s.Tube(bow, u > .9 ? .16 : .045, u > .9 ? .16 : .045, 10, Cast); }
	for (int i = 1; i < 20; i++) { const V3 p = OnArch(Pi * i / 20, .32); s.Lathe({0, p.y, p.z - .1}, {{.05, 0}, {.09, .12}, {.05, .22}, {.02, .38}, {0, .40}}, 8, Gilt); }
	s.Box({-.05, -1.6, SPRING + .1}, {.22, 1.6, SPRING + .85}, Made(Surface::Plain, 0x2F5A50, .5), .03);
	for (int i = 0; i < 6; i++) { const double y = -1.2 + i * .48; s.Box({.215, y - .14, SPRING + .28}, {.25, y + .14, SPRING + (i % 2 == 0 ? .68 : .62)}, Gilt, .03); }
}

/** Roof of a bay: slates below, and glass above. y lies along the hall. */
void MarketRoof(Shape &s)
{
	Random r(12160);
	constexpr int N = 24;
	auto at = [](double i, double y, double grow) { const V3 p = OnArch(Pi * i / N, grow); return V3{-p.y, y, p.z}; };
	for (int i = 0; i < N; i++) {
		const bool glass = i >= 7 && i < 17;
		const V3 a = at(i, 2, .02), b = at(i + 1, 2, .02), c = at(i + 1, -2, .02), d = at(i, -2, .02);
		s.Quad(a, b, c, d, Pine); // Seen from below, through the glass.
		if (glass) { for (int k = 0; k < 5; k++) s.Quad(at(i, -2 + k * .8, .12), at(i + 1, -2 + k * .8, .12), at(i + 1, -1.2 + k * .8, .12), at(i, -1.2 + k * .8, .12), Vary(Glass, r, .25)); continue; }
		for (int k = 0; k < 12; k++) for (int half = 0; half < 2; half++) {
			const double y0 = -2 + k / 3.0, y1 = y0 + 1 / 3.0 - .008, u0 = i + half * .5, u1 = u0 + .56, out = i < 12 ? .0 : .035, in = i < 12 ? .035 : .0;
			const Paint p = Vary(Slate, r, .13);
			s.Quad(at(u0, y0, .15 + in), at(u1, y0, .15 + out), at(u1, y1, .15 + out), at(u0, y1, .15 + in), p);
		}
	}
	for (int k = 0; k <= 5; k++) { std::vector<V3> bar; for (int i = 7; i <= 17; i++) bar.push_back(at(i, std::clamp(-2 + k * .8, -1.96, 1.96), .14)); s.Tube(bar, .035, .035, 6, Cast); }
	for (int i : {7, 9, 11, 13, 15, 17}) s.Bar(at(i, -2, .15), at(i, 2, .15), .04, .04, 6, Cast);
	/* Raised part along the top, with slats. */
	s.Box({-1.2, -2, SPRING + RISE - .1}, {1.2, 2, SPRING + RISE + .75}, Cast.Times(.8), .01);
	for (double k : {-1.0, 1.0}) for (int i = 0; i < 4; i++) s.Beam({k * 1.24, -2, SPRING + RISE + .18 + i * .15}, {k * 1.24, 2, SPRING + RISE + .18 + i * .15}, {1, 0, 0}, .12, .03, Cast, .006);
	for (double k : {-1.0, 1.0}) s.Beam({k * .75, -2, SPRING + RISE + 1.0}, {k * .75, 2, SPRING + RISE + 1.0}, Norm({k, 0, -.42}), 1.62, .07, Lead, .02);
	s.Bar({0, -2, SPRING + RISE + 1.34}, {0, 2, SPRING + RISE + 1.34}, .07, .07, 8, Lead);
}

/** Market stall with a striped roof: 2.6 m wide. x is the side for customers. */
void Stall(Shape &s)
{
	Random r(12170);
	for (double x : {-.85, .85}) for (double k : {-1.0, 1.0}) s.Bar({x, k * 1.22, -.05}, {x, k * 1.22, x > 0 ? 2.15 : 2.45}, .035, .035, 8, Pine);
	constexpr int N = 12;
	for (int i = 0; i < N; i++) {
		const double a = -1.38 + i * 2.76 / N, b = a + 2.76 / N;
		const Paint p = i % 2 == 0 ? Made(Surface::Cloth, 0xFFFFFF, .9, true) : Made(Surface::Cloth, 0xFBF3E2, .9);
		const V3 q[] = {{1.25, a, 2.02}, {1.25, b, 2.02}, {.2, b, 2.55}, {.2, a, 2.55}, {-1.0, b, 2.40}, {-1.0, a, 2.40}}, d{0, 0, -.02};
		s.Quad(q[0], q[1], q[2], q[3], p); s.Quad(q[3], q[2], q[4], q[5], p);
		s.Quad(q[3] + d, q[2] + d, q[1] + d, q[0] + d, p.Times(.8)); s.Quad(q[5] + d, q[4] + d, q[2] + d, q[3] + d, p.Times(.8));
		/* Round edge that hangs down. */
		const double m = (a + b) / 2;
		s.Tri({1.255, a, 2.02}, {1.255, a + .02, 1.86}, {1.255, m, 2.02}, p); s.Tri({1.255, m, 2.02}, {1.255, a + .02, 1.86}, {1.255, m, 1.80}, p); s.Tri({1.255, m, 2.02}, {1.255, m, 1.80}, {1.255, b - .02, 1.86}, p); s.Tri({1.255, m, 2.02}, {1.255, b - .02, 1.86}, {1.255, b, 2.02}, p);
	}
	s.Box({.05, -1.25, .55}, {1.0, 1.25, .62}, Pine, .01);
	for (double x : {.12, .92}) for (double k : {-1.0, 1.0}) s.Box({x - .04, k * 1.12 - .04, -.05}, {x + .04, k * 1.12 + .04, .55}, Pine, .008);
	constexpr uint32_t GOODS[] = {0xE0452F, 0xF0A32E, 0x7DB548, 0x8E3B6E, 0xF3DB68, 0xC9743A};
	for (int i = 0; i < 4; i++) for (int k = 0; k < 2; k++) {
		const double y = -.92 + i * .615, x = .30 + k * .46, z = .66 + (1 - k) * .16;
		s.Box({x - .20, y - .27, z - .04}, {x + .20, y + .27, z + .10}, Vary(Pine, r, .1), .008);
		const Paint p = Made(Surface::Plain, GOODS[(i * 2 + k * 3) % 6], .55);
		for (int n = 0; n < 24; n++) { const double gx = x - .13 + (n % 4) * .087, gy = y - .20 + (n / 4) * .08; s.Blob({gx, gy, z + .12 + r.In(0, .03)}, {.05, .05, .048}, 8, Vary(p, r, .12)); }
	}
	s.Box({-.7, -1.0, -.02}, {-.25, -.4, .4}, Vary(Oak, r, .1), .015);
	s.Lathe({-.5, .6, 0}, {{.22, 0}, {.26, .3}, {.20, .5}, {.10, .55}, {.13, .62}, {0, .60}}, 14, Made(Surface::Cloth, 0xCDB489, .95));
}

} // namespace

void MakeCityPart(Shape &s, int i)
{
	switch (i) {
		case piece::STONE_PORCH: Porch(s); break;
		case piece::PORTICO: Portico(s); break;
		case piece::GRAND_STEPS: GrandSteps(s); break;
		case piece::CLOCK_GABLE: ClockGable(s); break;
		case piece::TOWN_SPIRE: Spire(s); break;
		case piece::FLAG_POLE: FlagPole(s); break;
		case piece::FLAG: Flag(s); break;
		case piece::DOME: Dome(s); break;
		case piece::HORN_SIGN: HornSign(s); break;
		case piece::CARE_SIGN: CareSign(s); break;
		case piece::POST_BOX: PostBox(s); break;
		case piece::ROOF_HUT: RoofHut(s); break;
		case piece::ROOF_TANK: RoofTank(s); break;
		case piece::MARKET_SIDE: MarketSide(s); break;
		case piece::MARKET_FRONT: MarketFront(s); break;
		case piece::MARKET_ROOF: MarketRoof(s); break;
		default: Stall(s); break;
	}
}

} // namespace rv::art
