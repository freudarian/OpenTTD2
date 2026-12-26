// Riverfold: models for the industries of the toy world.
#include "kit.h"
#include "rvart/industry.h"

namespace rv::art {

namespace {

using namespace colour;

const Paint Lacquer = Made(Surface::Plain, 0xFFFFFF, .4, true), Wool = Made(Surface::Cloth, 0xFFFFFF, .95, true), Fur = Made(Surface::Cloth, 0xFFFFFF, 1, true), Ivory = Made(Surface::Plain, 0xFBF1DC, .45);

Paint Painted(int i, double rough = .35)
{
	constexpr uint32_t ALL[] = {0xE9566A, 0xF5B93A, 0x4FB3A6, 0x5A8FE0, 0xA66FD0, 0xF08A3C, 0x7CC45A, 0xF29AC0};
	return Made(Surface::Plain, ALL[static_cast<unsigned>(i) % 8], rough);
}

/** Round button with a rim and four holes, flat around z. */
void Button(Shape &s, const Frame &at, double radius, const Paint &p, int sides)
{
	const Placed placed(s, Frame{s.at.At(at.o), s.at.Way(at.x), s.at.Way(at.y), s.at.Way(at.z)});
	const double h = radius * .26;
	s.Lathe({0, 0, -h / 2}, {{radius * .85, 0}, {radius, h * .3}, {radius, h * .8}, {radius * .92, h}, {radius * .80, h}, {radius * .72, h * .72}, {0, h * .72}}, sides, p);
	for (int i = 0; i < 4; i++) { const double t = Pi / 4 + i * Pi / 2; const V3 c{radius * .27 * std::cos(t), radius * .27 * std::sin(t), h * .22}; s.Bar(c, c + V3{0, 0, h * .02 + .002}, radius * .12, radius * .12, 6, p.Times(.25)); }
}

void Buttons(Shape &s)
{
	/* 14 x 13 m and 7 m high. */
	Random r(9010);
	auto high = [](double x, double y) { const double a = 6.9 - std::sqrt(x * x + y * y + .5) * 1.0, b = 4.4 - std::sqrt((x - 2.6) * (x - 2.6) + (y + 1.6) * (y + 1.6) + .4) * .95; return std::log(std::exp(a * 1.8) + std::exp(b * 1.8)) / 1.8; };
	constexpr int N = 48, ROWS = 14;
	auto edge = [&](double t) { double q = 3; while (q < 6.4 && high(q * std::cos(t), q * std::sin(t)) > .1) q += .05; return q; };
	for (int row = 0; row < ROWS; row++) for (int i = 0; i < N; i++) {
		auto at = [&](int k, int n) { const double t = 2 * Pi * n / N, q = edge(t) * .92 * k / ROWS, x = q * std::cos(t), y = q * std::sin(t); return V3{x, y, k == ROWS ? -.8 : high(x, y) - .24}; };
		const V3 a = at(row, i), b = at(row + 1, i), c = at(row + 1, i + 1), d = at(row, i + 1);
		const Paint p = Painted(r.Below(8), .6).Times(.55);
		s.Tri(a, b, c, p);
		if (row > 0) s.Tri(a, c, d, p);
	}
	/* The last ones lie against the foot of the hill. */
	for (int i = 0; i < 1150; i++) {
		const bool foot = i >= 1000;
		const double t = foot ? i * 2 * Pi / 75 + r.Around(.03) : r.In(0, 2 * Pi), q = foot ? edge(t) * (i % 2 == 0 ? .95 : .98) : std::sqrt((i + .5) / 1000) * edge(t), x = q * std::cos(t), y = q * std::sin(t), size = r.In(.32, .52), turn = r.In(0, 6), lean = r.Around(.5), roll = r.Around(.5);
		const V3 n = Norm({high(x - .2, y) - high(x + .2, y), high(x, y - .2) - high(x, y + .2), .4});
		Frame f;
		f.o = {x, y, foot ? (i % 2 == 0 ? .42 : .12) : std::max(.06, high(x, y) - .02)};
		f.z = foot ? Norm({std::cos(t), std::sin(t), .5}) : n;
		f.x = Norm(Cross({0, 1, .01}, f.z));
		f.y = Cross(f.z, f.x);
		Button(s, f.Turned(turn).Tipped(lean).Rolled(roll), size, Vary(Painted(r.Below(8)), r, .08), i % 3 == 0 ? 16 : 12);
	}
	/* One very large button leans against the hill, with thread through it. */
	Frame lean;
	lean.o = {5.2, 2.6, 1.55};
	lean = lean.Turned(.46).Tipped(1.12);
	Button(s, lean, 1.65, Painted(3), 40);
}

void YarnBall(Shape &s)
{
	/* 9 m wide and 7 m high: a large ball, a small one, and two needles. Threads lie in bundles that cross. */
	Random r(9020);
	auto ball = [&](V3 c, double q, const Paint &p, int bundles) {
		s.Blob(c, {q * .97, q * .97, q * .97}, 36, p.Times(.8));
		for (int b = 0; b < bundles; b++) {
			const double up = r.Around(1), t = r.In(0, 2 * Pi), m = std::sqrt(1 - up * up);
			const V3 axis{m * std::cos(t), m * std::sin(t), up}, u = Norm(Cross(axis, std::abs(axis.z) > .9 ? V3{1, 0, 0} : V3{0, 0, 1})), v = Cross(axis, u);
			const Paint shade = Vary(p, r, .10);
			const double lift = r.In(.985, 1.02);
			for (int k = -3; k <= 3; k++) {
				const double off = k * .052, ring = std::sqrt(1 - off * off);
				std::vector<V3> line;
				for (int i = 0; i <= 40; i++) { const double a = 2 * Pi * i / 40; line.push_back(c + (u * (ring * std::cos(a)) + v * (ring * std::sin(a)) + axis * off) * (q * lift)); }
				s.Tube(line, q * .027, q * .027, 5, shade);
			}
		}
	};
	ball({-.8, .4, 3.0}, 3.15, Wool, 24);
	ball({2.7, -2.4, 1.15}, 1.22, Made(Surface::Cloth, 0xF6E6C4, .95), 14);
	/* A loose end on the ground. */
	std::vector<V3> loose;
	for (int i = 0; i <= 40; i++) { const double t = i / 40.0; loose.push_back({-2.6 + t * 5.6, -2.3 - std::sin(t * 9) * .55 - t * 1.0, .09 + (i < 3 ? (3 - i) * .30 : 0)}); }
	s.Tube(loose, .085, .085, 8, Wool);
	/* Needles with round heads. */
	const V3 a0{-3.2, -1.9, 6.9}, a1{2.2, 2.6, .5}, b0{2.2, -1.6, 6.8}, b1{-3.4, 2.4, .8};
	for (int k = 0; k < 2; k++) { const V3 p = k == 0 ? a0 : b0, q = k == 0 ? a1 : b1; s.Bar(q, p, .10, .16, 14, Pine); s.Blob(p, {.36, .36, .36}, 18, Painted(k * 3)); }
}

void ToyMill(Shape &s)
{
	/* 8 m wide and 16 m high, like a wooden toy. x is its front, and the sails turn at (2.35, 0, 11.2). */
	Random r(9030);
	s.Lathe({0, 0, -1.2}, {{3.35, 0}, {3.35, 1.55}, {3.2, 1.65}, {0, 1.65}}, 40, Limestone);
	constexpr int BANDS = 6;
	auto wide = [](double z) { return 2.95 - (z - .4) * .105; };
	for (int k = 0; k < BANDS; k++) { const double z0 = .4 + k * 1.55, z1 = z0 + 1.55; s.Lathe({0, 0, z0}, {{wide(z0) - .04, 0}, {wide(z0), .05}, {wide(z1), 1.50}, {wide(z1) - .04, 1.55}}, 48, k % 2 == 0 ? Lacquer : Ivory); }
	/* A walk with a fence. */
	s.Lathe({0, 0, 4.9}, {{2.4, 0}, {3.55, .02}, {3.60, .10}, {3.55, .18}, {2.4, .18}}, 40, Pine);
	std::vector<V3> hand;
	for (int i = 0; i <= 36; i++) { const double t = Pi * i / 18; hand.push_back({3.45 * std::cos(t), 3.45 * std::sin(t), 5.95}); }
	s.Tube(hand, .06, .06, 8, Ivory);
	for (int i = 0; i < 36; i++) { s.Bar(hand[i] - V3{0, 0, .9}, hand[i], .045, .045, 6, i % 2 == 0 ? Ivory : Painted(0)); if (i % 3 == 0) s.Blob(hand[i] + V3{0, 0, .10}, {.09, .09, .09}, 10, Painted(1)); }
	for (int i = 0; i < 12; i++) { const double t = Pi * (i + .5) / 6; s.Beam({2.5 * std::cos(t), 2.5 * std::sin(t), 4.0}, {3.4 * std::cos(t), 3.4 * std::sin(t), 4.9}, {-std::sin(t), std::cos(t), 0}, .10, .12, Pine, .012); }
	/* Cap like an acorn. */
	s.Lathe({0, 0, 9.65}, {{2.05, 0}, {2.45, .12}, {2.50, .35}, {2.42, 1.1}, {2.15, 2.1}, {1.55, 3.2}, {.8, 4.0}, {.3, 4.35}, {.18, 4.7}, {.42, 5.05}, {.44, 5.3}, {.28, 5.6}, {0, 5.7}}, 44, Painted(0));
	s.Bar({.6, 0, 11.2}, {2.2, 0, 11.2}, .30, .26, 18, DarkOak);
	/* Door, round windows, and steps. */
	s.Box({2.55, -.62, .42}, {2.98, .62, 2.55}, Ivory, .05);
	s.Box({2.75, -.50, .46}, {3.03, .50, 2.40}, Painted(3), .04);
	s.Blob({3.05, .34, 1.35}, {.06, .06, .06}, 10, Brass);
	for (int i = 0; i < 3; i++) s.Box({3.0, -.85 + i * .08, -.4}, {3.95 - i * .28, .85 - i * .08, .12 + i * .13}, Vary(Limestone, r, .04), .03);
	for (double t : {-1.1, 1.1, 2.4, -2.4}) { const Placed placed(s, s.at.Turned(t)); const double q = wide(3.0); s.Bar({q - .15, 0, 3.0}, {q + .10, 0, 3.0}, .48, .48, 24, Ivory); s.Bar({q + .06, 0, 3.0}, {q + .115, 0, 3.0}, .36, .36, 24, Glass); s.Box({q + .10, -.36, 2.97}, {q + .13, .36, 3.03}, Ivory, .006); s.Box({q + .10, -.03, 2.64}, {q + .13, .03, 3.36}, Ivory, .006); }
	for (double t : {0.0, 2.1, -2.1}) { const Placed placed(s, s.at.Turned(t)); const double q = wide(7.2); s.Bar({q - .15, 0, 7.2}, {q + .09, 0, 7.2}, .40, .40, 24, Ivory); s.Bar({q + .06, 0, 7.2}, {q + .105, 0, 7.2}, .30, .30, 24, Glass); }
}

void ToySails(Shape &s)
{
	/* Turns around x. Four sails, 9 m across. */
	s.Bar({-.35, 0, 0}, {.30, 0, 0}, .42, .42, 24, DarkOak);
	s.Blob({.32, 0, 0}, {.24, .36, .36}, 18, Painted(1));
	for (int i = 0; i < 4; i++) {
		const Placed placed(s, s.at.Rolled(i * Pi / 2));
		s.Beam({0, 0, .2}, {0, 0, 4.5}, {1, 0, 0}, .13, .16, Pine, .02);
		const Paint cloth = i % 2 == 0 ? Lacquer : Ivory;
		s.Box({-.05, .10, 1.0}, {.02, 1.15, 4.35}, cloth, .02);
		for (int k = 0; k < 6; k++) s.Box({-.02, .06, 1.0 + k * .67}, {.07, 1.20, 1.09 + k * .67}, Pine, .015);
		s.Box({-.02, 1.12, 1.0}, {.07, 1.22, 4.44}, Pine, .015);
	}
}

void BreezeBody(Shape &s)
{
	/* 14 m wide and 38 m high: a tower with a twisted stripe, and a house below. The pinwheel turns at (2.3, 0, 30). */
	Random r(9040);
	s.Lathe({0, 0, -1.3}, {{6.3, 0}, {6.3, 1.6}, {6.15, 1.75}, {0, 1.75}}, 48, Limestone);
	/* House around the foot. */
	s.Lathe({0, 0, .4}, {{4.9, 0}, {4.9, 3.6}, {4.8, 3.7}}, 48, Ivory);
	for (int i = 0; i < 12; i++) {
		const double t = 2 * Pi * (i + .5) / 12;
		const Placed placed(s, s.at.Turned(t));
		s.Box({4.72, -.10, .42}, {5.02, .10, 4.0}, Lacquer, .03);
	}
	for (int i = 1; i < 12; i++) { const Placed placed(s, s.at.Turned(2 * Pi * i / 12)); s.Bar({4.7, 0, 2.3}, {5.0, 0, 2.3}, .62, .62, 28, Painted(i)); s.Bar({4.95, 0, 2.3}, {5.03, 0, 2.3}, .48, .48, 28, Glass); s.Box({5.02, -.48, 2.27}, {5.05, .48, 2.33}, Ivory, .006); s.Box({5.02, -.03, 1.82}, {5.05, .03, 2.78}, Ivory, .006); }
	s.Box({4.5, -1.0, .42}, {5.15, 1.0, 3.2}, Ivory, .05);
	for (double k : {-1.0, 1.0}) { s.Box({5.0, std::min(k * .02, k * .82), .46}, {5.21, std::max(k * .02, k * .82), 2.95}, Painted(3), .04); s.Blob({5.23, k * .16, 1.65}, {.06, .06, .06}, 10, Brass); }
	for (int i = 0; i < 3; i++) s.Box({5.0, -1.4 + i * .1, -.4}, {6.9 - i * .32, 1.4 - i * .1, .12 + i * .13}, Limestone, .03);
	/* Its roof, with scallops. */
	s.Lathe({0, 0, 4.0}, {{5.35, 0}, {5.45, .12}, {4.9, .9}, {3.6, 2.0}, {2.5, 2.7}, {2.3, 2.75}}, 48, Painted(0));
	for (int i = 0; i < 36; i++) { const double t = 2 * Pi * i / 36; s.Blob({5.38 * std::cos(t), 5.38 * std::sin(t), 4.0}, {.30, .30, .26}, 10, i % 2 == 0 ? Ivory : Painted(1)); }
	/* Tower with a stripe that climbs. */
	constexpr int AROUND = 48, ROWS = 46;
	auto at = [](double i, double k) { const double z = 6.4 + k * 22.6 / ROWS, t = 2 * Pi * i / AROUND, q = 2.35 - (z - 6.4) * .046; return V3{q * std::cos(t), q * std::sin(t), z}; };
	for (int k = 0; k < ROWS; k++) for (int i = 0; i < AROUND; i++) {
		const int stripe = (((i + k) % 24) + 24) % 24;
		const Paint p = stripe < 12 ? Lacquer : Ivory;
		const V3 a = at(i, k), b = at(i + 1, k), c = at(i + 1, k + 1), d = at(i, k + 1);
		auto n = [](V3 v) { return Norm({v.x, v.y, .05}); };
		s.Quad({a, b, c, d}, {n(a), n(b), n(c), n(d)}, p);
	}
	/* Balcony and a round room with windows, and a hat. */
	s.Lathe({0, 0, 21.3}, {{1.5, 0}, {2.9, .25}, {2.95, .40}, {1.5, .40}}, 40, Pine);
	std::vector<V3> hand;
	for (int i = 0; i <= 28; i++) { const double t = Pi * i / 14; hand.push_back({2.8 * std::cos(t), 2.8 * std::sin(t), 22.7}); }
	s.Tube(hand, .05, .05, 8, Ivory);
	for (int i = 0; i < 28; i++) s.Bar(hand[i] - V3{0, 0, 1.02}, hand[i], .04, .04, 6, Painted(i % 2 == 0 ? 0 : 3));
	s.Lathe({0, 0, 28.6}, {{1.35, 0}, {2.0, .4}, {2.05, .6}, {2.05, 2.9}, {2.0, 3.0}}, 40, Ivory);
	for (int i = 1; i < 6; i++) { const Placed placed(s, s.at.Turned(2 * Pi * i / 6)); s.Bar({1.9, 0, 30.4}, {2.10, 0, 30.4}, .55, .55, 24, Painted(3)); s.Bar({2.05, 0, 30.4}, {2.12, 0, 30.4}, .42, .42, 24, Light); }
	s.Lathe({0, 0, 31.5}, {{2.0, 0}, {2.55, .05}, {2.60, .22}, {1.7, 1.6}, {.8, 3.2}, {.22, 4.6}, {.14, 4.9}}, 40, Painted(0));
	s.Bar({0, 0, 36.3}, {0, 0, 37.2}, .08, .06, 8, Brass);
	s.Blob({0, 0, 37.4}, {.36, .36, .36}, 18, Painted(1));
	s.Bar({1.6, 0, 30}, {2.25, 0, 30}, .34, .30, 20, DarkOak);
	for (double z : {10.0, 15.0, 25.0}) { const double q = 2.35 - (z - 6.4) * .046; const Placed placed(s, s.at.Turned(z * .8)); s.Bar({q - .12, 0, z}, {q + .10, 0, z}, .46, .46, 24, Painted(3)); s.Bar({q + .06, 0, z}, {q + .12, 0, z}, .35, .35, 24, Glass); }
	for (int i = 0; i < 40; i++) { const double t = r.In(.35, 5.9), q = r.In(5.35, 5.9); s.Blob({q * std::cos(t), q * std::sin(t), .55}, {.22, .22, .20}, 9, Vary(Green, r, .15)); Bloom(s, {q * std::cos(t), q * std::sin(t), .76}, {0, 0, 1}, .13, Painted(i, .6)); }
}

void Pinwheel(Shape &s)
{
	/* Turns around x: eight folded wings, 13 m across. */
	constexpr int N = 8;
	for (int i = 0; i < N; i++) {
		const double step = 2 * Pi / N;
		auto at = [&](double q, double t, double x) { const double a = i * step + t * step; return V3{x, q * std::cos(a), q * std::sin(a)}; };
		/* A wing bends from the flat edge back to the middle. */
		constexpr int M = 8;
		for (int k = 0; k < M; k++) {
			auto edge = [&](double u) { return at(6.5 - 1.2 * u, .02 + .62 * u, .05 + 1.15 * std::sin(u * Pi * .62)); };
			auto root = [&](double u) { return at(.35 + 1.2 * u, .02 + .40 * u, .04 + .42 * u); };
			const double u0 = static_cast<double>(k) / M, u1 = (k + 1.0) / M;
			const V3 a = root(u0), b = edge(u0), c = edge(u1), d = root(u1), n = Norm(Cross(b - a, d - a)) * .02;
			const Paint p = Painted(i), back = p.Times(.75);
			s.Tri(a + n, b + n, c + n, p); s.Tri(a + n, c + n, d + n, p);
			s.Tri(c - n, b - n, a - n, back); s.Tri(d - n, c - n, a - n, back);
		}
		s.Bar(at(.2, .02, 0), at(6.4, .02, 0), .07, .05, 8, Ivory);
	}
	s.Bar({-.3, 0, 0}, {.55, 0, 0}, .5, .5, 28, Ivory);
	s.Blob({.6, 0, 0}, {.32, .44, .44}, 20, Painted(1));
}

void PaintPond(Shape &s)
{
	/* 14 x 10 m: thick paint with rings in it, in a round edge of painted stones, and a brush. */
	Random r(9050);
	constexpr int N = 72, ROWS = 16;
	auto edge = [](double t) { const double k = 1 + .05 * std::sin(t * 3 + 1) + .03 * std::sin(t * 5); return V3{6.1 * std::cos(t) * k, 4.2 * std::sin(t) * k, 0}; };
	auto high = [](double q, double t) { return .40 + .035 * std::sin(q * 22 + t * 2) * (1 - q); };
	for (int row = 0; row < ROWS; row++) for (int i = 0; i < N; i++) {
		auto at = [&](int k, int n) { const double t = 2 * Pi * n / N, q = static_cast<double>(k) / ROWS; const V3 e = edge(t) * q; return V3{e.x, e.y, high(q, t)}; };
		const V3 a = at(row, i), b = at(row + 1, i), c = at(row + 1, i + 1), d = at(row, i + 1);
		const int swirl = static_cast<int>(row * 1.0 + i * 16.0 / N) % 8;
		const Paint p = Made(Surface::Plain, 0xFFFFFF, .12, true).Times(swirl < 2 ? 1.12 : swirl < 4 ? 1 : .94);
		s.Tri(a, b, c, p);
		if (row > 0) s.Tri(a, c, d, p);
	}
	for (double t = 0; t < 2 * Pi - .06;) {
		const double wide = r.In(.12, .18), size = r.In(.9, 1.15), up = r.In(.45, .62);
		const V3 e = edge(t + wide / 2) * 1.03;
		s.Blob(e + V3{0, 0, .14}, {.50 * size, .50 * size, up}, 14, r.Chance(.35) ? Lacquer : Vary(Limestone, r, .08));
		t += wide;
	}
	for (int i = 0; i < 10; i++) { const double t = r.In(0, 6.2), q = r.In(.15, .8), size = r.In(.10, .26); const V3 e = edge(t) * q; s.Blob({e.x, e.y, .42}, {size, size, size * .7}, 14, Made(Surface::Plain, 0xFFFFFF, .12, true)); }
	/* A large brush leans on the edge. */
	const V3 tip{2.6, -2.9, .55}, end{4.4, -5.0, 2.7}, way = Norm(end - tip);
	s.Bar(tip + way * 1.0, end, .13, .09, 14, Pine);
	s.Blob(end, {.12, .12, .12}, 10, Painted(0));
	s.Bar(tip + way * .72, tip + way * 1.12, .20, .17, 16, Zinc);
	for (int i = 0; i < 40; i++) { const V3 d{r.Around(.13), r.Around(.13), r.Around(.13)}; s.Bar(tip + way * .75 + d * .9, tip + d * .7, .035, .02, 5, i % 2 == 0 ? Oak : Made(Surface::Plain, 0xFFFFFF, .2, true)); }
	/* Splashes on the ground. */
	for (int i = 0; i < 14; i++) { const double t = r.In(0, 6.2), size = r.In(.10, .34), q = r.In(1.14, 1.24); const V3 e = edge(t) * q; s.Lathe({e.x, e.y, .02 + i * .002}, {{size, 0}, {size * .8, .03}, {0, .035}}, 14, Made(Surface::Plain, 0xFFFFFF, .12, true)); }
}

void Moonberry(Shape &s)
{
	/* Bush of 1.5 m with round berries that shine a little at night. */
	Random r(9060);
	const Paint bark = Made(Surface::Wood, 0x6B5A7A, .9);
	std::vector<Lobe> lobes{{{0, 0, .95}, {.62, .62, .50}}};
	for (int i = 0; i < 5; i++) { const double a = i * 1.257 + r.Around(.2), size = r.In(.38, .48); lobes.push_back({{.48 * std::cos(a), .48 * std::sin(a), r.In(.55, .85)}, {size, size, size * .85}}); }
	std::vector<V3> forks;
	for (const Lobe &l : lobes) { const V3 to = l.c - V3{0, 0, l.r.z * .3}; Branch(s, {0, 0, -.2}, to, .05, .02, .08, 6, bark, r); forks.push_back(to); }
	Foliage(s, lobes, forks, {Made(Surface::Leaf, 0x2F6A6A, .7), Made(Surface::Leaf, 0x4FA08A, .6), Made(Surface::Leaf, 0xA0DDB0, .6), .4, 1.5, .13, .08, .27, 18}, bark, r);
	for (int i = 0; i < 46; i++) {
		const Lobe &on = lobes[r.Below(static_cast<int>(lobes.size()))];
		const double a = r.In(0, 2 * Pi), z = r.In(-.5, .95), m = std::sqrt(1 - z * z), size = r.In(.060, .085);
		const V3 p = on.c + V3{on.r.x * m * std::cos(a), on.r.y * m * std::sin(a), on.r.z * z} * 1.10;
		bool inside = false;
		for (const Lobe &q : lobes) { const V3 e = p - q.c; inside |= e.x * e.x / (q.r.x * q.r.x) + e.y * e.y / (q.r.y * q.r.y) + e.z * e.z / (q.r.z * q.r.z) < .95; }
		if (!inside) s.Blob(p, {size, size, size}, 10, i % 3 == 0 ? Made(Surface::Lamp, 0xB9C8FF, .3) : Made(Surface::Plain, i % 3 == 1 ? 0x6E5BD0 : 0x8F7CF0, .25));
	}
}

void ToyTower(Shape &s)
{
	/* 8 m wide and 24 m high: painted rings that get smaller, as a child stacks them. */
	Random r(9070);
	s.Lathe({0, 0, -1.2}, {{3.9, 0}, {3.9, 1.5}, {3.75, 1.62}, {0, 1.62}}, 44, Limestone);
	double z = .4;
	for (int i = 0; i < 6; i++) {
		const double q = 3.2 - i * .27, h = 2.45;
		s.Lathe({0, 0, z}, {{q - .35, 0}, {q - .08, .12}, {q, .45}, {q, h - .45}, {q - .08, h - .12}, {q - .35, h}}, 48, Painted(i * 3, .4));
		for (int k = 0; k < 6; k++) { const double t = 2 * Pi * (k + (i % 2) * .5) / 6; if (i == 0 && k == 0) continue; const Placed placed(s, s.at.Turned(t)); s.Bar({q - .12, 0, z + h / 2}, {q + .06, 0, z + h / 2}, .44, .44, 24, Ivory); s.Bar({q + .02, 0, z + h / 2}, {q + .08, 0, z + h / 2}, .33, .33, 24, (k + i) % 3 == 0 ? Light : Glass); }
		z += h;
	}
	/* Balcony where the kites start. */
	s.Lathe({0, 0, z}, {{1.5, 0}, {3.1, .2}, {3.15, .36}, {1.5, .36}}, 40, Pine);
	std::vector<V3> hand;
	for (int i = 0; i <= 30; i++) { const double t = Pi * i / 15; hand.push_back({3.0 * std::cos(t), 3.0 * std::sin(t), z + 1.4}); }
	s.Tube(hand, .055, .055, 8, Ivory);
	for (int i = 0; i < 30; i++) s.Bar(hand[i] - V3{0, 0, 1.06}, hand[i], .04, .04, 6, i % 2 == 0 ? Ivory : Painted(3));
	s.Lathe({0, 0, z + .34}, {{1.55, 0}, {1.55, 2.5}}, 36, Ivory);
	for (int i = 0; i < 4; i++) { const Placed placed(s, s.at.Turned(i * Pi / 2 + .4)); s.Box({1.45, -.42, z + .40}, {1.60, .42, z + 2.4}, Painted(i), .03); s.Box({1.58, -.30, z + 1.2}, {1.63, .30, z + 2.2}, Glass, .01); }
	s.Lathe({0, 0, z + 2.8}, {{1.5, 0}, {2.3, .05}, {2.35, .22}, {1.5, 1.5}, {.6, 3.2}, {.16, 4.5}}, 40, Lacquer);
	s.Blob({0, 0, z + 7.45}, {.34, .34, .34}, 18, Painted(1));
	/* Door. */
	s.Box({2.75, -.75, .42}, {3.25, .75, 2.75}, Ivory, .05);
	s.Box({3.0, -.60, .46}, {3.31, .60, 2.58}, Painted(2), .04);
	s.Blob({3.33, .42, 1.45}, {.07, .07, .07}, 10, Brass);
	for (int i = 0; i < 3; i++) s.Box({3.1, -1.05 + i * .1, -.4}, {4.5 - i * .3, 1.05 - i * .1, .12 + i * .13}, Vary(Limestone, r, .04), .03);
}

void Kite(Shape &s)
{
	/* At the end of a line that starts at the origin and goes up along x. */
	const V3 c{5.6, 0, 4.4};
	std::vector<V3> line;
	for (int i = 0; i <= 10; i++) { const double t = i / 10.0; line.push_back({c.x * t, 0, c.z * std::pow(t, 1.35)}); }
	s.Tube(line, .014, .014, 4, White);
	/* Four cloths around a cross. */
	const V3 up = c + V3{.35, 0, 1.0}, down = c + V3{-.55, 0, -1.35}, left = c + V3{.12, .85, .25}, right = c + V3{.12, -.85, .25}, mid = c + V3{-.10, 0, .22};
	const V3 corner[] = {up, left, down, right};
	for (int i = 0; i < 4; i++) {
		const V3 a = corner[i], b = corner[(i + 1) % 4], n = Norm(Cross(a - mid, b - mid)) * .008;
		const Paint p = i % 2 == 0 ? Made(Surface::Cloth, 0xFFFFFF, .8, true) : Made(Surface::Cloth, 0xFBF1DC, .8);
		s.Tri(mid + n, a + n, b + n, p);
		s.Tri(b - n, a - n, mid - n, p);
	}
	s.Bar(up, down, .018, .018, 5, Pine);
	s.Bar(left, right, .018, .018, 5, Pine);
	/* Tail with bows. */
	std::vector<V3> tail;
	for (int i = 0; i <= 18; i++) { const double t = i / 18.0; tail.push_back(down + V3{.3 * t + .10 * std::sin(t * 9), .28 * std::sin(t * 11), -2.3 * t}); }
	s.Tube(tail, .012, .012, 4, White);
	for (int i = 1; i < 6; i++) { const V3 p = tail[i * 3]; const Paint bow = Painted(i * 3 + 1, .7); for (double k : {-1.0, 1.0}) { const V3 a = p + V3{0, k * .20, .09}, b = p + V3{0, k * .20, -.09}, n{.006, 0, 0}; if (k > 0) { s.Tri(p + n, a + n, b + n, bow); s.Tri(b - n, a - n, p - n, bow); } else { s.Tri(p + n, b + n, a + n, bow); s.Tri(a - n, b - n, p - n, bow); } } }
}

/** Short hair on a round part. */
void Hair(Shape &s, V3 c, V3 q, int count, const Paint &p, Random &r)
{
	s.Blob(c, q, 26, p);
	for (int i = 0; i < count; i++) { const double up = r.Around(1), t = r.In(0, 2 * Pi), m = std::sqrt(1 - up * up); const V3 n{m * std::cos(t), m * std::sin(t), up}, at = c + V3{n.x * q.x, n.y * q.y, n.z * q.z} * .985; const V3 way = Norm(n + V3{r.Around(.5), r.Around(.5), -.35 + r.Around(.4)}); Leaf(s, at, way, n, r.In(.10, .17), .045, Vary(p, r, .10)); }
}

void Bear(Shape &s)
{
	/* Sits with its back to the wall and looks along x. 4.6 m high with its head, which is a piece of its own at z = 3.05. */
	Random r(9080);
	s.Lathe({0, 0, -.6}, {{2.1, 0}, {2.1, .72}, {2.0, .80}, {0, .80}}, 40, Limestone);
	const V3 up{0, 0, .2};
	Hair(s, up + V3{-.15, 0, 1.45}, {1.05, 1.12, 1.35}, 1500, Fur, r);
	s.Blob(up + V3{.38, 0, 1.40}, {.68, .72, .92}, 24, Made(Surface::Cloth, 0xF0DDB4, 1));
	for (double k : {-1.0, 1.0}) {
		Hair(s, up + V3{.85, k * .78, .46}, {1.0, .46, .46}, 620, Fur, r);
		s.Blob(up + V3{1.62, k * .84, .50}, {.28, .44, .48}, 20, Made(Surface::Cloth, 0xF0DDB4, 1));
		for (int i = 0; i < 3; i++) s.Blob(up + V3{1.86, k * .84 + (i - 1) * .20, .74 - std::abs(i - 1) * .05}, {.06, .075, .075}, 10, Made(Surface::Cloth, 0x8A5A3A, 1));
		s.Blob(up + V3{1.88, k * .84, .44}, {.06, .16, .14}, 12, Made(Surface::Cloth, 0x8A5A3A, 1));
		Hair(s, up + V3{.42, k * 1.12, 1.62}, {.42, .36, .80}, 480, Fur, r);
	}
	/* Bow tie and buttons, and a seam. */
	for (double k : {-1.0, 1.0}) s.Blob(up + V3{.72, k * .34, 2.56}, {.13, .34, .24}, 16, Painted(0, .7));
	s.Blob(up + V3{.80, 0, 2.56}, {.14, .13, .15}, 14, Painted(1, .7));
	for (double z : {1.05, 1.5, 1.95}) { Frame f; f.o = up + V3{1.09 - std::abs(z - 1.45) * .22, 0, z}; f.x = {0, 0, -1}; f.z = {1, 0, 0}; f.y = Cross(f.z, f.x); Button(s, f, .15, Painted(3), 20); }
	/* Presents beside it. */
	s.Box({.7, 1.5, .18}, {1.3, 2.0, .68}, Painted(2), .03);
	s.Box({.97, 1.49, .175}, {1.03, 2.01, .69}, Painted(1), .01);
	s.Blob({1.0, 1.75, .74}, {.12, .12, .08}, 10, Painted(1));
}

void BearHead(Shape &s)
{
	Random r(9090);
	const V3 up{.05, 0, .62};
	Hair(s, up, {.84, .92, .82}, 1200, Fur, r);
	s.Blob(up + V3{.68, 0, -.18}, {.44, .42, .33}, 20, Made(Surface::Cloth, 0xF0DDB4, 1));
	s.Blob(up + V3{1.10, 0, -.02}, {.10, .17, .12}, 14, Made(Surface::Plain, 0x2E2926, .3));
	for (double k : {-1.0, 1.0}) {
		Hair(s, up + V3{-.05, k * .72, .66}, {.20, .34, .34}, 220, Fur, r);
		s.Blob(up + V3{.10, k * .72, .66}, {.10, .21, .21}, 14, Made(Surface::Cloth, 0xF0DDB4, 1));
		s.Blob(up + V3{.77, k * .33, .22}, {.08, .11, .12}, 14, Made(Surface::Plain, 0x2E2926, .15));
		s.Blob(up + V3{.835, k * .33 - .035, .27}, {.025, .035, .035}, 8, White);
	}
	const V3 smile[] = {up + V3{1.02, -.20, -.28}, up + V3{1.09, -.11, -.35}, up + V3{1.12, 0, -.32}, up + V3{1.09, .11, -.35}, up + V3{1.02, .20, -.28}};
	s.Tube(smile, .022, .022, 6, Made(Surface::Cloth, 0x5A3A2A, 1));
}

void JamJar(Shape &s)
{
	/* 9 m wide and 12 m high. x is its front. The jam is tinted, with whole berries at the glass. */
	Random r(9100);
	s.Lathe({0, 0, -1.2}, {{4.35, 0}, {4.35, 1.42}, {4.2, 1.52}, {0, 1.52}}, 48, Limestone);
	s.Lathe({0, 0, .3}, {{3.5, 0}, {3.85, .15}, {3.95, .5}, {3.95, 7.6}, {3.7, 8.2}, {3.3, 8.55}, {3.3, 8.7}}, 64, Made(Surface::Plain, 0xFFFFFF, .10, true));
	for (int i = 0; i < 170; i++) { const double t = r.In(0, 2 * Pi), z = r.In(.9, 7.6), size = r.In(.20, .34); if (std::abs(std::remainder(t, 2 * Pi)) < .85 && z > 2.0 && z < 6.4) continue; s.Blob({(3.95 - size * .55) * std::cos(t), (3.95 - size * .55) * std::sin(t), z}, {size, size, size}, 12, Made(Surface::Plain, 0xFFFFFF, .12, true).Times(r.In(.6, 1.35))); }
	/* Rim of glass, and a cloth with a rope. */
	s.Lathe({0, 0, 8.9}, {{3.3, 0}, {3.5, .05}, {3.5, .30}, {3.3, .35}}, 56, Made(Surface::Glass, 0xDCECF0, .08));
	constexpr int N = 96;
	auto at = [](int i, int k) {
		const double t = 2 * Pi * i / N, wave = std::sin(t * 16);
		const double q[] = {0, 1.6, 3.0, 3.52, 3.60, 3.95 + .16 * wave, 4.12 + .28 * wave}, z[] = {10.55, 10.45, 10.05, 9.55, 9.25, 8.75, 8.15 - .10 * wave};
		return V3{q[k] * std::cos(t), q[k] * std::sin(t), z[k]};
	};
	for (int k = 0; k < 6; k++) for (int i = 0; i < N; i++) { const V3 a = at(i, k), b = at(i, k + 1), c = at(i + 1, k + 1), d = at(i + 1, k); const Paint p = ((i / 4) % 2 == 0) != (k % 2 == 0) ? Painted(0, .9) : Made(Surface::Cloth, 0xFBF1DC, .9); s.Tri(a, b, c, p); if (k > 0) s.Tri(a, c, d, p); }
	std::vector<V3> rope;
	for (int i = 0; i <= 64; i++) { const double t = Pi * i / 32; rope.push_back({3.68 * std::cos(t), 3.68 * std::sin(t), 9.25}); }
	s.Tube(rope, .11, .11, 8, Made(Surface::Cloth, 0xC9A26A, .95));
	for (double k : {-1.0, 1.0}) { std::vector<V3> bow; for (int i = 0; i <= 16; i++) { const double t = Pi * i / 8; bow.push_back({3.80 + .10 * (1 - std::cos(t)), k * (.05 + .45 * (1 - std::cos(t))), 9.27 + .26 * std::sin(t)}); } s.Tube(bow, .08, .08, 8, Made(Surface::Cloth, 0xC9A26A, .95)); }
	/* A spoon stands in it. */
	s.Bar({-.9, .8, 9.9}, {-1.5, 1.35, 11.7}, .13, .11, 12, Zinc);
	s.Blob({-1.52, 1.37, 11.72}, {.30, .30, .24}, 14, Zinc);
	/* Label with berries. */
	auto on = [](double y, double z, double out) { const double t = y / 3.95; return V3{(3.95 + out) * std::cos(t), (3.95 + out) * std::sin(t), z}; };
	constexpr int W = 20;
	for (int i = 0; i < W; i++) for (int k = 0; k < 2; k++) { const double in = k * .22, y0 = -2.7 + in, y1 = 2.7 - in, z0 = 2.3 + in, z1 = 6.1 - in, a = y0 + (y1 - y0) * i / W, b = y0 + (y1 - y0) * (i + 1) / W, o = .03 + k * .02; s.Quad(on(a, z0, o), on(b, z0, o), on(b, z1, o), on(a, z1, o), k == 0 ? Painted(1, .6) : Ivory); }
	for (int i = 0; i < 9; i++) { const double y = -.55 + (i % 3) * .55 + (i / 3 % 2) * .27, z = 3.4 + (i / 3) * .50; s.Blob(on(y, z, .06), {.10, .31, .31}, 14, Made(Surface::Plain, 0xFFFFFF, .2, true).Times(1.1)); s.Blob(on(y + .09, z + .11, .15), {.03, .06, .06}, 8, White); }
	for (double k : {-1.0, 1.0}) { const V3 p = on(k * .62, 5.25, .06); Leaf(s, on(0, 5.0, .08), Norm(p - on(0, 5.0, .06)), {1, 0, 0}, 1.15, .55, Green); }
}

void YarnPlant(Shape &s)
{
	/* Five stalks with a soft ball on each, .9 m high. */
	Random r(9110);
	for (int i = 0; i < 5; i++) {
		const double t = i * 1.257 + r.Around(.3), q = i == 0 ? .05 : r.In(.25, .42), high = r.In(.62, .92), size = r.In(.13, .18);
		const V3 foot{q * std::cos(t), q * std::sin(t), -.1}, top{q * 1.25 * std::cos(t), q * 1.25 * std::sin(t), high};
		s.Bar(foot, top, .022, .016, 5, Green);
		for (int k = 0; k < 3; k++) { const double a = r.In(0, 6); Leaf(s, Mix(foot, top, .25 + k * .2), Norm({std::cos(a), std::sin(a), .6}), {0, 0, 1}, .24, .07, Vary(Green, r, .15)); }
		s.Blob(top, {size, size, size}, 10, Wool);
		for (int k = 0; k < 26; k++) { const double up = r.Around(1), a = r.In(0, 6.28), m = std::sqrt(1 - up * up); const V3 n{m * std::cos(a), m * std::sin(a), up}; Leaf(s, top + n * (size * .92), Norm(n + V3{r.Around(.6), r.Around(.6), r.Around(.6)}), n, .06, .035, Vary(Wool, r, .10)); }
	}
}

} // namespace

void MakeWorksToy(Shape &s, int i)
{
	switch (i) {
		case piece::BUTTONS: Buttons(s); break;
		case piece::YARN_BALL: YarnBall(s); break;
		case piece::TOY_MILL: ToyMill(s); break;
		case piece::TOY_SAILS: ToySails(s); break;
		case piece::BREEZE_BODY: BreezeBody(s); break;
		case piece::PINWHEEL: Pinwheel(s); break;
		case piece::PAINT_POND: PaintPond(s); break;
		case piece::MOONBERRY: Moonberry(s); break;
		case piece::TOY_TOWER: ToyTower(s); break;
		case piece::KITE: Kite(s); break;
		case piece::BEAR: Bear(s); break;
		case piece::BEAR_HEAD: BearHead(s); break;
		case piece::JAM_JAR: JamJar(s); break;
		default: YarnPlant(s); break;
	}
}

} // namespace rv::art
